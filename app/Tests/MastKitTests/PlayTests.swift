// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only

import Foundation
import Testing
@testable import MastKit

/// A registry as the core writes it, a record for each change.
struct Hive {
    var data = Data("MASTHIVE".utf8) + Data([1, 0, 0, 0, 0, 0, 0, 0])
    static let user = "\\Registry\\User\\S-1-5-21-1000-1000-1000-1001"
    static let machine = "\\Registry\\Machine\\Software"

    private static func bytes(_ n: UInt32) -> Data { withUnsafeBytes(of: n.littleEndian) { Data($0) } }
    private static func wide(_ s: String) -> Data { Data(s.utf16.flatMap { [UInt8($0 & 0xFF), UInt8($0 >> 8)] }) }

    mutating func add(kind: UInt32 = 2, _ path: String, _ name: String = "", type: UInt32 = 0, _ value: Data = Data(), at date: Date = Date(timeIntervalSince1970: 0)) {
        let time = UInt64((date.timeIntervalSince1970 + 11_644_473_600) * 10_000_000)
        var body = [kind, UInt32(path.utf16.count), UInt32(name.utf16.count), type, UInt32(value.count), 0, UInt32(time & 0xFFFF_FFFF), UInt32(time >> 32)].map(Self.bytes).reduce(Data(), +)
        body += Self.wide(path) + Self.wide(name) + value
        body += Data(count: (8 - body.count % 8) % 8)
        data += Self.bytes(UInt32(body.count + 8)) + Self.bytes(Registry.crc(body)) + body
    }
    mutating func text(_ path: String, _ name: String, _ value: String) { add(path, name, type: 1, Self.wide(value + "\0")) }
    mutating func number(_ path: String, _ name: String, _ value: UInt32, at date: Date = Date(timeIntervalSince1970: 0)) { add(path, name, type: 4, Self.bytes(value), at: date) }
}

@Suite struct RegistryTests {
    @Test func theLastChangeCounts() {
        var hive = Hive()
        #expect(Registry.crc(Data("123456789".utf8)) == 0xCBF4_3926)
        hive.text("\\A\\B", "Name", "old")
        hive.data += Data([40, 0, 0, 0, 1, 2, 3])   // a part of a record
        hive.text("\\a\\b", "NAME", "new")
        hive.number("\\A\\B", "Count", 7)
        hive.number("\\A\\B\\C", "Gone", 1)
        hive.add(kind: 4, "\\A\\B\\C")
        hive.add(kind: 3, "\\A\\B", "count")
        let keys = Registry.hive(hive.data) { _ in true }
        #expect(keys.map(\.path) == ["\\A\\B"])
        #expect(keys.first?.values == ["NAME": "new"])
        #expect(Registry.hive(Data("something else".utf8)) { _ in true }.isEmpty)
        #expect(Registry.hive(hive.data) { _ in false }.isEmpty)
    }

    @Test func readsTheTextOfAPrefix() throws {
        let stand = try Stand()
        let file = try stand.file("system.reg", """
            WINE REGISTRY Version 2
            ;; a comment

            [Software\\\\Wanted\\\\K\\x00e9y] 1700000000 10
            #time=1
            "Path"="C:\\\\Games\\\\A \\"B\\""
            "Number"=dword:0000001f
            "Other"=hex:01,02
            @="default"
            "A\\"=B"="odd"

            [Software\\\\Not] 1
            "Path"="no"
            """)
        let keys = Registry.text(file) { $0.contains("Wanted") }
        #expect(keys == [RegistryKey(path: "Software\\Wanted\\K\u{E9}y", values: ["Path": "C:\\Games\\A \"B\"", "Number": "31", "A\"=B": "odd"])])
    }

    @Test func neverFailsBadlyOnNoise() throws {
        let stand = try Stand()
        var random = SystemRandomNumberGenerator()
        for _ in 0..<200 {
            let noise = Data((0..<200).map { _ in "\"\\=[]x\nd:0".utf8.randomElement(using: &random)! })
            _ = Registry.text(try stand.file("noise", noise)) { _ in true }
            _ = Registry.hive(Data("MASTHIVE".utf8) + Data([1, 0, 0, 0, 0, 0, 0, 0]) + Data((0..<200).map { _ in UInt8.random(in: 0...50) })) { _ in true }
        }
    }
}

@Suite struct PlayTests {
    static let container = "Support/Containers/launchers"
    static func steam(_ stand: Stand) throws -> Launcher.Installed {
        try stand.file("\(container)/Program Files (x86)/Steam/steam.exe", "MZ")
        return try #require(Launcher.installed(in: stand.places).first { $0.launcher == .steam })
    }

    @Test func findsLaunchers() throws {
        let stand = try Stand()
        try stand.file("\(Self.container)/Program Files (x86)/Ubisoft/Ubisoft Game Launcher/upc.exe", "MZ")
        try stand.file("Support/Containers/other/Program Files/Rockstar Games/Launcher/Launcher.exe", "MZ")
        _ = try Self.steam(stand)
        let all = Launcher.installed(in: stand.places)
        #expect(all.map(\.launcher) == [.steam, .ubisoft, .rockstar])
        #expect(all.map(\.container) == ["launchers", "launchers", "other"])
        #expect(Launcher.allCases.allSatisfy { $0.installer.scheme == "https" })
    }

    @Test func startsSteamsGamesThroughSteam() throws {
        let stand = try Stand(), steam = try Self.steam(stand)
        #expect(Launcher.steam.startArguments("440") == ["-applaunch", "440"])
        #expect(Launcher.steam.startArguments("440 -x") == nil)
        #expect(Launcher.epic.startArguments("a:b:C") == ["com.epicgames.launcher://apps/a%3Ab%3AC?action=launch&silent=true"])
        #expect(Launcher.epic.startArguments("a/../b") == nil)
        let made = try stand.folder("mast.framework/Helpers")
        try stand.file("mast.framework/Helpers/mast", "#!/bin/sh\n")
        try FileManager.default.setAttributes([.posixPermissions: 0o755], ofItemAtPath: made.appending(path: "mast").path)
        let framework = try #require(Framework(stand.root.appending(path: "mast.framework")))
        let process = framework.process(for: Start(steam, arguments: ["-applaunch", "440"]), settings: Preferences(), places: stand.places, environment: [:])
        #expect(process.arguments == ["run", "--container", "launchers", steam.program.path, "-applaunch", "440"])
    }

    @Test func startsOtherGamesWithTheirOptions() throws {
        let stand = try Stand()
        try stand.file("Game/small.exe", "MZ")
        try stand.file("Game/bin/Game.exe", "MZ, larger")
        try stand.file("Game/UnityCrashHandler64.exe", "MZ, the largest of all")
        try stand.file("\(Self.container)/Program Files (x86)/Ubisoft/Ubisoft Game Launcher/upc.exe", "MZ")
        let launchers = Launcher.installed(in: stand.places)
        var own = OwnGame(id: "own-1", name: "Game", folder: stand.root.appending(path: "Game").path), choice = GameChoice()
        let plain = try #require(Start(Game(own), choice: choice, launchers: launchers))
        #expect(plain.program.lastPathComponent == "Game.exe" && plain.container == nil && plain.arguments.isEmpty)
        choice.start = "small.exe"
        choice.arguments = "-a \"b c\" -p=\"C:\\My Games\" \"\""
        own.store = .ubisoft
        own.number = "77"
        let other = try #require(Start(Game(own), choice: choice, launchers: launchers))
        #expect(other.program.lastPathComponent == "small.exe" && other.container == "launchers")
        #expect(other.arguments == ["-a", "b c", "-p=C:\\My Games", ""])
        // One that the launcher in Mast installed is the launcher's to start.
        let known = StoreGame(store: .ubisoft, number: "77", name: "Game", folder: URL(filePath: own.folder), program: nil)
        #expect(try #require(Start(Game(known), choice: GameChoice(), launchers: launchers)).arguments == ["uplay://launch/77/0"])
        choice.start = "gone.exe"
        #expect(Start(Game(own), choice: choice, launchers: launchers) == nil)
    }

    @Test func takesArgumentsApartAsWindowsDoes() {
        #expect(Start.words(#"-mod "D:\Mods\\" -dev"#) == ["-mod", #"D:\Mods\"#, "-dev"])
        #expect(Start.words(#"-say "a \"b\" c" -x"#) == ["-say", #"a "b" c"#, "-x"])
        #expect(Start.words(#"a\\\"b \\server\share\ c"#) == [#"a\"b"#, #"\\server\share\"#, "c"])
    }

    @Test func knowsWhenSteamIsSignedIn() {
        let path = Hive.user + "\\Software\\Valve\\Steam\\ActiveProcess", start = Date(timeIntervalSince1970: 1_800_000_000)
        var hive = Hive()
        #expect(!SteamState.isSignedIn(hive.data))
        hive.number(path, "ActiveUser", 1, at: start - 100)
        #expect(SteamState.isSignedIn(hive.data))
        #expect(!SteamState.isSignedIn(hive.data, since: start))
        hive.number(path, "ActiveUser", 0, at: start + 1)
        #expect(!SteamState.isSignedIn(hive.data))
        hive.number(path, "ActiveUser", 1, at: start + 9)
        hive.number(path, "pid", 0, at: start + 10)
        #expect(SteamState.isSignedIn(hive.data, since: start))
    }

    @Test func addsALibraryToSteamsList() throws {
        let stand = try Stand(), steam = try Self.steam(stand), libraries = SteamLibraries(steam)
        let one = stand.root.appending(path: "Volumes/Games/SteamLibrary"), two = stand.root.appending(path: "Volumes/Games/B\u{FC}cher")
        for folder in [one, two] { try SteamLibraries.make(at: folder) }
        #expect(throws: SteamLibraries.Problem.neverStarted) { try libraries.add(one, use: .none) }
        #expect(throws: SteamLibraries.Problem.running) { try libraries.add(one, use: .steam) }
        #expect(throws: SteamLibraries.Problem.busy) { try libraries.add(one, use: .other) }
        #expect(!stand.has(steam.root.appending(path: ".mast.grants")))
        let list = "\"libraryfolders\"\n{\n\t\"0\"\n\t{\n\t\t\"path\"\t\t\"C:\\\\Program Files (x86)\\\\Steam\"\n\t\t\"apps\"\n\t\t{\n\t\t\t\"10\"\t\t\"1\"\n\t\t}\n\t}\n}\n"
        for place in ["config", "steamapps"] { try stand.file("\(Self.container)/Program Files (x86)/Steam/\(place)/libraryfolders.vdf", list) }
        try stand.file("\(Self.container)/.mast.grants", "f\t\(one.path)\nG\t/elsewhere\nI?\nH\t/half")
        try libraries.add(one, use: .none)
        try libraries.add(two, use: .none)
        try libraries.add(one, use: .none)
        // A letter that may only be read is no good for Steam, a line without its end stays apart, and nothing old is lost.
        let grants = try String(contentsOf: steam.root.appending(path: ".mast.grants"), encoding: .utf8)
        #expect(grants == "f\t\(one.path)\nG\t/elsewhere\nI?\nH\t/half\nJ\t\t\(one.path)\nK\t\t\(two.path)\n")
        let left = try FileManager.default.contentsOfDirectory(atPath: steam.root.path).filter { $0.hasPrefix(".mast.grants") }
        #expect(left == [".mast.grants"])
        // The lists from before the last change are kept: the first library is in them, the second isn't.
        for place in ["config", "steamapps"] {
            let before = try String(contentsOf: steam.program.deletingLastPathComponent().appending(path: "\(place)/libraryfolders.vdf.before-mast"), encoding: .utf8)
            #expect(before.contains("SteamLibrary") && !before.contains("K:"))
        }
        let text = try String(contentsOf: steam.program.deletingLastPathComponent().appending(path: "config/libraryfolders.vdf"), encoding: .utf8)
        #expect(text.hasPrefix(String(list.dropLast(2))) && text.contains("\"path\"\t\t\"J:\\\\SteamLibrary\""))
        #expect(libraries.has(one) && libraries.has(two) && libraries.has(steam.program.deletingLastPathComponent()))
        let found = Steam(places: stand.places).find()
        #expect(found.known.contains(Files.real(one).path))
        try stand.file("\(Self.container)/Program Files (x86)/Steam/config/libraryfolders.vdf", "\"libraryfolders\" {")
        try stand.file("\(Self.container)/Program Files (x86)/Steam/steamapps/libraryfolders.vdf", "\"libraryfolders\" {")
        #expect(throws: SteamLibraries.Problem.unreadable) { try libraries.add(two, use: .none) }
    }

    @Test func givesEachFolderTheRightPath() throws {
        let stand = try Stand(), libraries = SteamLibraries(try Self.steam(stand))
        #expect(try libraries.letter(for: URL(filePath: "/Volumes/Stick")) == ("F:\\", "F\t/Volumes/Stick\n"))
        #expect(try libraries.letter(for: URL(filePath: "/Volumes/Stick/a:b")) == ("F:\\", "F\t/Volumes/Stick/a:b\n"))
        #expect(try libraries.letter(for: URL(filePath: "/Volumes/Stick/Lib")) == ("F:\\Lib", "F\t\t/Volumes/Stick/Lib\n"))
        #expect(["a.", "NUL.x", "a?", "", "b "].allSatisfy { !SteamLibraries.isWindowsName($0) })
    }

    @Test func seesWhatAProcessWasStartedWith() throws {
        let child = Process()
        child.executableURL = URL(filePath: "/bin/sleep")
        child.arguments = ["20"]
        try child.run()
        defer { child.terminate() }
        #expect(Hosts.arguments(of: child.processIdentifier).last == "20")
        #expect(Hosts.arguments(of: -5).isEmpty)
    }

    /// Each process keeps a record of the program that it runs, see runtime/src/peers.rt.
    @Test func readsWhichProgramAProcessRuns() throws {
        func record(_ words: [Int: UInt64], _ path: String) -> Data {
            var data = Data(count: 64)
            for (at, word) in words { for k in 0..<8 { data[at + k] = UInt8(truncatingIfNeeded: word >> (8 * UInt64(k))) } }
            return data + path.data(using: .utf16LittleEndian)! + Data(count: 100)
        }
        let path = "C:\\Program Files (x86)\\Steam\\steam.exe", started: UInt64 = 1_800_000_000, born = (started + 11_644_473_600) * 10_000_000
        let words: [Int: UInt64] = [0: 0x43_5250_5453_414D, 8: 77, 32: 0, 48: born, 56: UInt64(path.utf16.count)]
        #expect(Hosts.record(record(words, path), id: 77, started: started) == path)
        #expect(Hosts.record(record(words, path), id: 78, started: started) == nil)
        // What a process left that had the same number long before, one that ended, and no record.
        #expect(Hosts.record(record(words.merging([48: born - 600_000_000]) { $1 }, path), id: 77, started: started) == nil)
        #expect(Hosts.record(record(words.merging([32: 1]) { $1 }, path), id: 77, started: started) == nil)
        #expect(Hosts.record(Data(count: 4096), id: 0, started: 0) == nil)
        #expect(Hosts.record(Data(), id: 77, started: started) == nil)
    }
}
