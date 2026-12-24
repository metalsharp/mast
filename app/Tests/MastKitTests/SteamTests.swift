// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only

import Foundation
import Testing
@testable import MastKit

@Suite struct VDFTests {
    @Test func readsBlocksEscapesAndComments() throws {
        let v = try VDF.parse("\u{FEFF}// a comment\n\"A\" { \"path\" \"C:\\\\Games\\\\\\\"x\\\"\" [$WIN32]\n plain word \"B\" { } }")
        #expect(v["a"]?["PATH"]?.string == "C:\\Games\\\"x\"")
        #expect(v["A"]?["plain"]?.string == "word")
        #expect(v["A"]?["B"]?.entries.isEmpty == true)
    }
    @Test(arguments: ["\"A\" { \"b\" \"c\"", "\"A\" {", "\"A", "\"A\"", "}", "{ }", "\"A\" }"])
    func refusesWhatIsHalfWritten(_ text: String) { #expect(throws: VDF.Problem.self) { try VDF.parse(text) } }
    @Test func refusesEndlessDepth() { #expect(throws: VDF.Problem.tooDeep) { try VDF.parse(String(repeating: "a {", count: 5000)) } }
    @Test func neverFailsBadlyOnNoise() {
        var random = SystemRandomNumberGenerator()
        let letters = Array("\"{}\\/ \nab[]\u{E9}")
        for _ in 0..<3000 { _ = try? VDF.parse(String((0..<40).map { _ in letters.randomElement(using: &random)! })) }
    }
}

@Suite struct SteamTests {
    @Test func findsLibrariesOfAContainer() throws {
        let stand = try Stand()
        let steam = "Support/Containers/abc/Program Files (x86)/Steam"
        try stand.manifest(steam, app: "10", name: "Inside", folder: "Inside")
        try stand.manifest("Volumes/Games/SteamLibrary", app: "20", name: "Outside", folder: "Outside Game")
        try stand.manifest("Elsewhere", app: "30", name: "Plain Drive", folder: "Plain")
        // F: shows its folder by name, G: is the folder itself.
        try stand.file("Support/Containers/abc/.mast.grants", "F\t\t\(stand.root.path)/Volumes/Games/SteamLibrary\ng\t\(stand.root.path)/Elsewhere\nH\t/half")
        try stand.file("\(steam)/steamapps/libraryfolders.vdf", """
            "libraryfolders" { "contentstatsid" "1"
              "0" { "path" "C:\\\\Program Files (x86)\\\\Steam" "apps" { "10" "1000" } }
              "1" { "path" "F:\\\\SteamLibrary" }
              "2" "G:\\\\"
              "3" { "path" "Q:\\\\Gone" } }
            """)
        let found = Steam(places: stand.places).find()
        #expect(found.libraries.map { $0.games.map(\.name) } == [["Inside"], ["Outside Game"].map { _ in "Outside" }, ["Plain Drive"]])
        #expect(found.libraries.map(\.onOtherDrive) == [false, true, false])
        #expect(found.watched.contains { $0.path.hasSuffix("Volumes/Games/SteamLibrary/steamapps") })
    }

    @Test func findsALibraryOnADriveOnce() throws {
        let stand = try Stand()
        try stand.manifest("Volumes/Stick/SteamLibrary", app: "20", name: "Game", folder: "Game")
        _ = try stand.folder("Volumes/Empty/steamapps")
        try FileManager.default.createSymbolicLink(at: stand.places.volumes.appending(path: "Mac"), withDestinationURL: URL(filePath: "/"))
        let added = stand.places.volumes.appending(path: "Stick/SteamLibrary")
        let found = Steam(places: stand.places, added: [added]).find()
        #expect(found.libraries.count == 1)
        #expect(found.libraries.first?.games.first?.folder.lastPathComponent == "Game")
    }

    @Test func saysHowEachGameIs() throws {
        let stand = try Stand()
        try stand.manifest("L", app: "1", name: "Whole", folder: "Whole")
        try stand.manifest("L", app: "2", name: "Updating", folder: "Updating", flags: 1026)
        try stand.manifest("L", app: "3", name: "Gone", folder: "Gone", installed: false)
        try stand.manifest("L", app: "228980", name: "Steamworks Common Redistributables", folder: "Steamworks Shared")
        try stand.manifest("L", app: "5", name: "Escapes", folder: "..")
        try stand.file("L/steamapps/appmanifest_6.acf", "\"AppState\" { \"appid\" \"6\" \"name\"")
        let games = Steam(places: stand.places, added: [stand.root.appending(path: "L")]).find().libraries[0].games
        #expect(Dictionary(uniqueKeysWithValues: games.map { ($0.name, $0.state) }) == ["Whole": .installed, "Updating": .updating, "Gone": .missing])
    }

    @Test func takesWhatAPersonPicks() throws {
        let stand = try Stand()
        _ = try stand.folder("Drive/SteamLibrary/steamapps")
        let library = stand.root.appending(path: "Drive/SteamLibrary")
        for picked in ["Drive", "Drive/SteamLibrary", "Drive/SteamLibrary/steamapps"] {
            #expect(Steam.libraryFolder(from: stand.root.appending(path: picked))?.path == library.path)
        }
        #expect(Steam.libraryFolder(from: stand.places.support) == nil)
    }

    @Test func mapsWindowsPaths() {
        let c = URL(filePath: "/c"), drives: [Character: Steam.Drive] = ["F": .init(folder: URL(filePath: "/v/Lib"), named: true)]
        #expect(Steam.macFolder("c:\\A\\B", container: c, drives: drives)?.path == "/c/A/B")
        #expect(Steam.macFolder("F:\\lib\\x", container: c, drives: drives)?.path == "/v/Lib/x")
        #expect(Steam.macFolder("F:\\other", container: c, drives: drives) == nil)
        #expect(Steam.macFolder("C:\\..\\x", container: c, drives: drives) == nil)
        #expect(Steam.macFolder("Z:\\x", container: c, drives: drives) == nil)
    }

    @Test(.timeLimit(.minutes(1))) func hearsOfANewGame() async throws {
        let stand = try Stand()
        try stand.manifest("L", app: "1", name: "One", folder: "One")
        let (heard, tell) = AsyncStream.makeStream(of: Void.self)
        let watcher = FolderWatcher(pause: 0.05) { tell.yield() }
        watcher.watch([stand.root.appending(path: "L/steamapps")])
        try await Task.sleep(for: .milliseconds(100))
        try stand.manifest("L", app: "2", name: "Two", folder: "Two")
        for await _ in heard { break }
        #expect(Steam(places: stand.places, added: [stand.root.appending(path: "L")]).find().libraries[0].games.count == 2)
    }
}
