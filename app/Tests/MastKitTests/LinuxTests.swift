// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only

import Foundation
import Testing
@testable import MastKit

@Suite struct LinuxTests {
    static func elf(bits: UInt8 = 2, kind: UInt8 = 3, machine: UInt8 = 62) -> Data { Data([0x7F, 0x45, 0x4C, 0x46, bits, 1, 1] + [UInt8](repeating: 0, count: 9) + [kind, 0, machine, 0]) + Data(count: 44) }

    @Test func knowsLinuxPrograms() throws {
        let stand = try Stand()
        func isOne(_ data: Data) throws -> Bool {
            let file = stand.places.support.appending(path: "a program")
            try Files.write(data, to: file)
            return LinuxPrograms.isOne(file)
        }
        #expect(try isOne(Self.elf()))
        #expect(try isOne(Self.elf(kind: 2)))
        // 32 bits, a part of a program, one for ARM64, one for Windows, and too little of one.
        #expect(try !isOne(Self.elf(bits: 1)))
        #expect(try !isOne(Self.elf(kind: 1)))
        #expect(try !isOne(Self.elf(machine: 183)))
        #expect(try !isOne(Data("MZ".utf8) + Data(count: 62)))
        #expect(try !isOne(Self.elf().prefix(12)))
        #expect(!LinuxPrograms.isOne(stand.places.support))
    }

    @Test func findsTheLinuxVersionOfAGame() throws {
        let stand = try Stand(), folder = stand.places.support.appending(path: "G")
        func put(_ path: String, _ data: Data) throws { try Files.write(data, to: folder.appending(path: path)) }
        try put("game.exe", Data("MZ".utf8))
        let game = Game(OwnGame(name: "G", folder: folder.path, program: "game.exe"))
        var choice = GameChoice()
        choice.arguments = "-a \"two words\""
        #expect(GameFiles(in: folder).linux.isEmpty)
        #expect(Start(linux: game, choice: choice) == nil)
        // The largest that isn't something beside the game. Libraries aren't programs.
        try put("BinLinux/Game.x64", Self.elf() + Data(count: 500))
        try put("BinLinux/console.x64", Self.elf() + Data(count: 900))
        try put("BinLinux/libbig.so", Self.elf() + Data(count: 5000))
        try put("BinLinux/small", Self.elf())
        #expect(GameFiles(in: folder).linux == ["BinLinux/Game.x64", "BinLinux/small", "BinLinux/console.x64"])
        #expect(GameFiles(in: folder).programs == ["game.exe"])
        let start = try #require(Start(linux: game, choice: choice))
        #expect(start.program.lastPathComponent == "Game.x64" && start.arguments == ["-a", "two words"])
        // What the person chose, but not a program for Windows.
        choice.start = "BinLinux/small"
        #expect(Start(linux: game, choice: choice)?.program.lastPathComponent == "small")
        choice.start = "game.exe"
        #expect(Start(linux: game, choice: choice)?.program.lastPathComponent == "Game.x64")
    }

    @Test func startsWithTheSystemThatIsThere() throws {
        let stand = try Stand(), folder = stand.root.appending(path: "mast.framework")
        try Files.write(Data(), to: folder.appending(path: "Helpers/mast"))
        try FileManager.default.setAttributes([.posixPermissions: 0o700], ofItemAtPath: folder.appending(path: "Helpers/mast").path)
        let framework = try #require(Framework(folder))
        let start = Start(program: URL(filePath: "/G/bin/game"), arguments: ["-x"])
        #expect(framework.linuxProcess(for: start, places: stand.places).arguments == ["run", "-linux", "/G/bin/game", "-x"])
        try Files.write(Data([1]), to: stand.places.linux.appending(path: "usr/lib/x86_64-linux-gnu/libc.so.6"))
        let process = framework.linuxProcess(for: start, places: stand.places)
        #expect(process.arguments == ["run", "-linux", "--root", stand.places.linux.path, "/G/bin/game", "-x"])
        #expect(process.currentDirectoryURL?.path == "/G/bin")
    }

    @Test func whatAProgramSaysIsKeptButNotAllOfIt() async throws {
        let stand = try Stand(), file = stand.places.logs.appending(path: "linux-game.log")
        let pipe = try LinuxPrograms.keep(file, most: 1000), said = pipe.fileHandleForWriting
        // More than fits, and more than a pipe holds: nobody has to wait.
        for _ in 0..<50 { try said.write(contentsOf: Data(repeating: 0x61, count: 10_000)) }
        try said.close()
        for _ in 0..<50 where try Data(contentsOf: file).count < 1000 { try await Task.sleep(for: .milliseconds(100)) }
        #expect(try Data(contentsOf: file).count == 1000)
        try Files.write(Data("one\nno libnspr4.so\n\n".utf8), to: file)
        #expect(LinuxPrograms.lastWords(file) == "no libnspr4.so")
        try Files.write(Data(), to: file)
        #expect(LinuxPrograms.lastWords(file) == nil)
    }

    @Test func theSwitchIsKept() throws {
        var settings = Preferences(), choice = GameChoice()
        choice.linux = true
        #expect(!choice.isEmpty)
        settings.games["own-1"] = choice
        let stand = try Stand(), file = PreferencesFile(stand.places.settings)
        try file.save(settings)
        #expect(file.load() == settings)
    }

    /// A game with only a version for Windows gets its Linux half by the choices, as Steam starts it. Others have none of it.
    @Test func theSwitchReachesTheCore() throws {
        let stand = try Stand()
        var settings = Preferences(), on = GameChoice(folder: "/lib/On"), off = GameChoice(folder: "/lib/Off")
        on.linux = true
        off.metalHUD = true
        settings.games = ["1": on, "2": off]
        func words(_ runsLinux: Bool) throws -> [LineFile.Line] {
            try Choices.write(settings, to: stand.places, runsLinux: runsLinux)
            return try #require(LineFile(contentsOf: stand.places.choices)).lines.filter { ["game", "linux"].contains($0.word) }
        }
        #expect(try words(true).allSatisfy { $0.word == "game" })      // no Linux system yet
        try Files.write(Data([1]), to: stand.places.linux.appending(path: "usr/lib/x86_64-linux-gnu/libc.so.6"))
        #expect(try words(false).allSatisfy { $0.word == "game" })
        #expect(try words(true) == [.init("game"), .init("game", "/lib/On"), .init("linux", stand.places.linux.path), .init("game", "/lib/Off")])
    }
}
