// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only

import Foundation
import Testing
@testable import MastKit

/// All in made-up folders.
@Suite struct CachesTests {
    /// Two programs with the caches of every engine and with what is none.
    static let caches: [(String, ShaderCaches.Kind)] = [
        ("shaders_400.v130.db", .mullion), ("shaders_400.v130.db-wal", .mullion), ("shaders_400.db", .mullion), ("pipelines_400_v1301_0.metallib", .mullion),
        ("game.exe-00c0ffee00c0ffee.mvkpc", .vulkan), ("game.exe-00c0ffee00c0ffee.mvkpc.damaged", .vulkan), ("game.exe.msc/ab.metallib", .vulkan),
        ("game.exe.msc-inflight", .vulkan), ("game.exe-25A1-AppleM4.metalarchive", .vulkan), ("vkd3d-proton", .vulkan), ("vkd3d-proton.write", .vulkan),
        ("dxvk/0011223344556677.dxvk.bin", .vulkan), ("pipelines/game-1-M4-25A1.metallib", .opengl), ("shaders/x", .opengl), ("MetalCL/a.mcl", .opencl),
        ("com.apple.metal/functions.data", .metal),
    ]
    static let others = ["nvngx.dll", "cookies", "game.exe.msc-deny", "game.exe.msc-suspect", "game.exe.run", "shaders_400.db.txt", "savegame.dat", "trace/log.txt",
                         "my.metallib", "Saves/slot1", "mvkpc", "pipelines_old", "shaders_x.db"]

    static func fill(_ stand: Stand, _ program: String) throws {
        for (name, _) in caches { try stand.file("Support/Caches/Bridges/\(program)/\(name)", Data(count: 5000)) }
        for name in others { try stand.file("Support/Caches/Bridges/\(program)/\(name)", "keep") }
    }
    static func left(_ stand: Stand, _ program: String) -> Set<String> {
        Set((try? FileManager.default.subpathsOfDirectory(atPath: stand.places.shaders.appending(path: program).path)) ?? [])
    }

    @Test func clearsOneEngineOfOneGameAndNothingElse() throws {
        let stand = try Stand(), caches = ShaderCaches(places: stand.places) { [] }
        try Self.fill(stand, "Game.exe")
        try Self.fill(stand, "Other.exe")
        let sizes = try #require(caches.programs(named: ["game.exe"]).first).sizes
        #expect(Set(sizes.keys) == Set(ShaderCaches.Kind.allCases) && sizes[.mullion]! >= 20_000)
        let before = Self.left(stand, "Game.exe"), cleared = caches.clear([.mullion], named: ["game.exe"])
        #expect(cleared.freed == sizes[.mullion] && cleared.running.isEmpty && !cleared.failed && !cleared.unsure)
        #expect(before.subtracting(Self.left(stand, "Game.exe")) == Set(Self.caches.filter { $0.1 == .mullion }.map(\.0)))
        #expect(Self.left(stand, "Other.exe") == before)
    }

    @Test func neverTouchesWhatItDoesNotKnow() throws {
        let stand = try Stand(), caches = ShaderCaches(places: stand.places) { [] }
        try Self.fill(stand, "Game.exe")
        try stand.file("Support/Caches/Bridges/.files/Mullion-1-2-64/d3d11.dll", "all programs share it")
        try stand.file("Support/Caches/Translations/x", "another cache")
        _ = caches.clear(Set(ShaderCaches.Kind.allCases))
        #expect(Self.left(stand, "Game.exe") == Set(Self.others + ["trace", "Saves"]))
        #expect(stand.has(stand.places.shaders.appending(path: ".files/Mullion-1-2-64/d3d11.dll")) && stand.has(stand.places.translations.appending(path: "x")))
        #expect(caches.programs().isEmpty)
    }

    @Test func followsOnlyTheHostsOwnLink() throws {
        let stand = try Stand(), caches = ShaderCaches(places: stand.places) { [] }, manager = FileManager.default
        try stand.file("Support/Metal/Game.exe/functions.data", Data(count: 9000))
        try stand.file("elsewhere/precious", "keep")
        for program in ["Game.exe", "Bad.exe", "Worse.exe"] { _ = try stand.folder("Support/Caches/Bridges/\(program)") }
        let bridges = stand.places.shaders
        try manager.createSymbolicLink(at: bridges.appending(path: "Game.exe/com.apple.metal"), withDestinationURL: stand.places.metal.appending(path: "Game.exe"))
        try manager.createSymbolicLink(at: bridges.appending(path: "Bad.exe/com.apple.metal"), withDestinationURL: stand.root.appending(path: "elsewhere"))
        try manager.createSymbolicLink(at: bridges.appending(path: "Worse.exe/dxvk"), withDestinationURL: stand.root.appending(path: "elsewhere"))
        try manager.createSymbolicLink(at: bridges.appending(path: "Linked.exe"), withDestinationURL: stand.root.appending(path: "elsewhere"))
        #expect(caches.programs().map(\.name) == ["Game.exe"])
        #expect(caches.clear(Set(ShaderCaches.Kind.allCases)).freed >= 9000)
        #expect(!stand.has(stand.places.metal.appending(path: "Game.exe/functions.data")) && stand.has(stand.places.metal.appending(path: "Game.exe")))
        #expect(stand.has(stand.root.appending(path: "elsewhere/precious")) && stand.has(bridges.appending(path: "Game.exe/com.apple.metal")))
    }

    @Test func leavesARunningGameAlone() throws {
        let stand = try Stand()
        try Self.fill(stand, "Game.exe")
        try Self.fill(stand, "Other.exe")
        let open = stand.places.shaders.appending(path: "Game.exe/shaders_400.v130.db").path, before = Self.left(stand, "Game.exe")
        let caches = ShaderCaches(places: stand.places) { [.init(id: 1, game: true, files: ["/dev/null", open]), .init(id: 2, game: false, files: ["/x"])] }
        let cleared = caches.clear([.mullion])
        #expect(cleared.running == ["Game.exe"] && cleared.freed > 0)
        #expect(Self.left(stand, "Game.exe") == before && !Self.left(stand, "Other.exe").contains("shaders_400.db"))
        // A game that has no cache open could be any, and so could a process that macOS says nothing about.
        for host in [Hosts.Host(id: 3, game: true, files: ["/x"]), .init(id: 4, game: false, files: nil)] {
            let unsure = ShaderCaches(places: stand.places) { [host] }.clear([.vulkan])
            #expect(unsure.unsure && unsure.freed == 0)
        }
    }

    /// With a real process, called as Mast's is, that has a cache open.
    @Test func findsARealProcessByItsOpenFiles() async throws {
        let stand = try Stand()
        try Self.fill(stand, "Game.exe")
        let source = try stand.file("host.c", "#include <fcntl.h>\n#include <unistd.h>\nint main(int c, char **v) { int f = open(v[1], O_RDONLY); write(1, \"x\", f >= 0); sleep(20); return 0; }\n")
        let program = stand.root.appending(path: "mast.framework/Helpers/mast-host-game.app/Contents/MacOS/mast-host")
        try FileManager.default.createDirectory(at: program.deletingLastPathComponent(), withIntermediateDirectories: true)
        try stand.run("/usr/bin/clang", [source.path, "-o", program.path])
        let process = Process(), said = Pipe()
        process.executableURL = program
        process.arguments = [stand.places.shaders.appending(path: "Game.exe/shaders_400.db").path]
        process.standardOutput = said
        try process.run()
        defer { process.terminate() }
        #expect(try said.fileHandleForReading.read(upToCount: 1) == Data("x".utf8))
        let id = process.processIdentifier
        let host = try #require(Hosts.running().first { $0.id == id })
        #expect(host.game && ShaderCaches(places: stand.places) { [host] }.clear([.mullion]).running == ["Game.exe"])
        // Only those of the framework that it is told.
        #expect(Hosts.stop(in: stand.root.appending(path: "another.framework")) == 0 && process.isRunning)
        #expect(Hosts.stop(in: stand.root.appending(path: "mast.framework")) == 1)
        process.waitUntilExit()
        #expect(process.terminationReason == .uncaughtSignal)
    }

    @Test func keepsTranslationsApart() throws {
        let stand = try Stand(), key = String(repeating: "ab", count: 32)
        for name in ["\(key)-v7", "\(key)-v7-used", "\(key)-v7-busy", "\(key)", "notes.txt"] { try stand.file("Support/Caches/Translations/\(name)", Data(count: 5000)) }
        let busy = ShaderCaches(places: stand.places) { [.init(id: 1, game: false, files: [])] }
        #expect(busy.translationsSize() >= 15_000 && busy.clearTranslations().unsure)
        let free = ShaderCaches(places: stand.places) { [] }
        #expect(free.clearTranslations().freed >= 15_000)
        #expect(Files.names(in: stand.places.translations) == [key, "notes.txt"])
    }

    @Test func knowsAGamesPrograms() throws {
        let stand = try Stand()
        for name in ["Game.exe", "bin/x64/Game-Win64-Shipping.EXE", "data/readme.txt"] { try stand.file("G/\(name)", "x") }
        #expect(ShaderCaches.programs(in: stand.root.appending(path: "G")) == ["game.exe", "game-win64-shipping.exe"])
    }
}
