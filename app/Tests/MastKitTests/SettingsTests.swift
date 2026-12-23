// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only

import Foundation
import Testing
@testable import MastKit

@Suite struct SettingsTests {
    @Test func comeBackAsTheyWere() throws {
        let stand = try Stand(), file = PreferencesFile(stand.places.settings)
        #expect(file.load() == Preferences())
        var s = Preferences()
        s.engine = .own("my-dxvk"); s.metalHUD = true; s.theme = .red; s.language = "de"; s.automaticUpdates = false
        s.games["20"] = GameChoice(engine: .d3dMetal, rayTracing: true, folder: "/x/y z")
        s.libraries = ["/a b"]
        try file.save(s)
        #expect(file.load() == s)
    }

    @Test func everyValueIsWrittenByName() throws {
        var s = Preferences()
        s.language = "de"; s.framework = "/f"
        let keys = try #require(try JSONSerialization.jsonObject(with: JSONEncoder().encode(s)) as? [String: Any]).keys
        #expect(Set(keys) == Set(Preferences.names))
    }

    @Test func keepsWhatANewerVersionWroteAndSurvivesBadValues() throws {
        let stand = try Stand(), file = PreferencesFile(stand.places.settings)
        try stand.file("Support/App/settings.json", #"{"future": [1, 2], "theme": "neon", "metalHUD": true, "engine": "mullion", "language": "fr"}"#)
        var s = file.load()
        #expect(s.theme == .mast && s.metalHUD && s.language == "fr")
        s.language = nil
        try file.save(s)
        let raw = try #require(try JSONSerialization.jsonObject(with: Data(contentsOf: file.url)) as? [String: Any])
        #expect(raw["future"] as? [Int] == [1, 2])
        #expect(raw["language"] == nil)
    }

    @Test func setsAnUnreadableFileAside() throws {
        let stand = try Stand(), file = PreferencesFile(stand.places.settings)
        try stand.file("Support/App/settings.json", "{ half")
        #expect(file.load() == Preferences())
        #expect(stand.has(stand.places.support.appending(path: "App/settings-unreadable.json")))
    }
}

@Suite struct ChoicesTests {
    @Test func writesTheFormatOfTheCore() throws {
        var s = Preferences()
        s.engine = .dxvk; s.metalHUD = true
        s.knownLibraries = ["/Volumes/Games/SteamLibrary", "/bad\nname"]
        s.games = ["1": GameChoice(engine: .own("mine"), folder: "/Volumes/Games/SteamLibrary/steamapps/common/A Game # 2"),
                   "2": GameChoice(metalHUD: false), "3": GameChoice(folder: "/x")]
        let expected = """
            choices 1
            library /Volumes/Games/SteamLibrary/steamapps/common
            game
            bridges DXVK,MetalVulkan
            set MTL_HUD_ENABLED=1
            set MVK_CONFIG_ENABLE_EXPERIMENTAL_RAY_TRACING=0
            game /Volumes/Games/SteamLibrary/steamapps/common/A Game # 2
            bridges user/mine

            """
        #expect(Choices.file(for: s).text == expected)
        #expect(LineFile(text: expected) == Choices.file(for: s))
        let stand = try Stand()
        try Choices.write(s, to: stand.places)
        #expect(LineFile(contentsOf: stand.places.choices)?.first("bridges") == "DXVK,MetalVulkan")
    }

    @Test func remembersGamesWhoseDriveIsAway() throws {
        let stand = try Stand()
        try stand.manifest("Volumes/Stick/SteamLibrary", app: "20", name: "Game", folder: "Game")
        var s = Preferences()
        s.games["20"] = GameChoice(engine: .dxvk)
        Choices.remember(Steam(places: stand.places).find().libraries, in: &s, volumes: stand.places.volumes)
        #expect(s.games["20"]?.folder?.hasSuffix("common/Game") == true)
        let known = s.knownLibraries
        #expect(known.count == 1)
        try FileManager.default.moveItem(at: stand.places.volumes.appending(path: "Stick"), to: stand.root.appending(path: "away"))
        Choices.remember([], in: &s, volumes: stand.places.volumes)
        #expect(s.knownLibraries == known && s.games["20"]?.folder != nil)
        _ = try stand.folder("Volumes/Stick")   // the drive is back, without the library
        Choices.remember([], in: &s, volumes: stand.places.volumes)
        #expect(s.knownLibraries.isEmpty)
    }

    @Test func readsWhatTheCoreTells() throws {
        let stand = try Stand()
        try stand.file("Support/last-game.conf", "# x\nlast-game 1\r\nprogram /a b/game.exe\nstarted 1798000000\nasked DXVK\ngot Mullion\nproblem one\nproblem two\nfuture 1\n")
        let last = try #require(LastGame(stand.places.lastGame))
        #expect(last.program == "/a b/game.exe" && last.got == "Mullion" && last.problems == ["one", "two"])
        try stand.file("Support/last-game.conf", "last-game 2\nprogram /x\n")
        #expect(LastGame(stand.places.lastGame) == nil)
    }

    @Test func knowsWhatAFrameworkCanDo() throws {
        let stand = try Stand()
        let command = try stand.file("F/mast.framework/Helpers/mast", "#!/bin/sh\n[ \"$1\" = version ] && echo mast 0.1\n[ \"$1\" = run ] && echo \"$MAST_BRIDGES $MTL_HUD_ENABLED $2\" > \"$2.log\"\nexit 0\n")
        chmod(command.path, 0o755)
        let folder = stand.root.appending(path: "F/mast.framework")
        let old = try #require(Framework(folder))
        #expect(!old.readsChoices && !old.readsEngines && old.version() == "0.1")
        try stand.file("F/mast.framework/Resources/features", "choices 1\nengines 2\n")
        let new = try #require(Framework(folder))
        #expect(new.readsChoices && !new.readsEngines && !new.tellsLastGame)
        #expect(Framework.find(named: "/nowhere", app: stand.root.appending(path: "F/Mast.app"))?.folder.lastPathComponent == "mast.framework")
        // build/app/Mast.app and build/mast.framework.
        #expect(Framework.find(named: nil, app: stand.root.appending(path: "F/app/Mast.app"))?.folder.lastPathComponent == "mast.framework")
        var s = Preferences()
        s.engine = .d3dMetal; s.metalHUD = true
        let program = stand.root.appending(path: "a game.exe"), process = new.process(for: program, settings: s)
        try process.run()
        process.waitUntilExit()
        #expect(try String(contentsOf: URL(filePath: program.path + ".log"), encoding: .utf8) == "D3DMetal 1 \(program.path)\n")
    }
}

@Suite struct OwnEngineTests {
    @Test func makesOneFromAFolderOfDLLs() throws {
        let stand = try Stand(), engines = OwnEngines(places: stand.places)
        try stand.file("in/x64/D3D11.dll", Stand.windows(machine: 0x8664))
        try stand.file("in/x64/dxgi.dll", Stand.windows(machine: 0x8664))
        try stand.file("in/x32/d3d11.dll", Stand.windows(machine: 0x14C))
        try stand.file("in/readme.txt", "x")
        var engine = try engines.make(name: " My DXVK 2.4 ", folder: nil, from: [stand.root.appending(path: "in")])
        #expect(engine.id == "my-dxvk-2-4" && engine.override && engine.program == ["d3d11.dll", "dxgi.dll"] && engine.narrow == ["d3d11.dll"])
        #expect(engines.list() == [engine] && engine.missing.isEmpty)
        let text = try String(contentsOf: stand.places.engines.appending(path: "my-dxvk-2-4/engine.conf"), encoding: .utf8)
        #expect(text == "engine 1\nname My DXVK 2.4\nfolder \(engine.folder.path)\noverride yes\nprogram d3d11.dll\nprogram dxgi.dll\nnarrow d3d11.dll\n")
        #expect(Files.isFile(engine.folder.appending(path: "x64/d3d11.dll")))
        engine.override = false
        try engines.save(engine)
        try engines.remove("dxgi.dll", narrow: false, from: &engine)
        #expect(engines.read(engine.id)?.program == ["d3d11.dll"] && engines.read(engine.id)?.override == false)
        #expect(try engines.make(name: "My DXVK 2.4", folder: nil, from: [stand.root.appending(path: "in/x64")]).id == "my-dxvk-2-4-2")
    }

    @Test func refusesWhatCannotWork() throws {
        let stand = try Stand(), engines = OwnEngines(places: stand.places)
        let good = try stand.file("good/d3d11.dll", Stand.windows(machine: 0x8664))
        let cases: [(URL, OwnEngines.Refusal)] = [
            (try stand.file("a/lib.dylib", Data([0xCF, 0xFA, 0xED, 0xFE, 12, 0, 0, 1])), .macLibrary("lib.dylib")),
            (try stand.file("a/fat.dll", Data([0xCA, 0xFE, 0xBA, 0xBE, 0, 0, 0, 2])), .macLibrary("fat.dll")),
            (try stand.file("a/text.dll", "not a library at all"), .notADLL("text.dll")),
            (try stand.file("a/setup.exe", Stand.windows(machine: 0x8664, library: false)), .notADLL("setup.exe")),
            (try stand.file("a/arm.dll", Stand.windows(machine: 0xAA64)), .arm("arm.dll")),
            (try stand.file("a/KERNEL32.dll", Stand.windows(machine: 0x8664)), .core("kernel32.dll")),
            (try stand.file("a/api-ms-win-core-file-l1-1-0.dll", Stand.windows(machine: 0x8664)), .core("api-ms-win-core-file-l1-1-0.dll")),
        ]
        for (file, refusal) in cases {
            #expect(throws: refusal) { try engines.make(name: "x", folder: nil, from: [good, file]) }
        }
        #expect(throws: OwnEngines.Refusal.nothing) { try engines.make(name: "x", folder: nil, from: [stand.folder("empty")]) }
        #expect(throws: OwnEngines.Refusal.name) { try engines.make(name: "  ", folder: nil, from: [good]) }
        #expect(Files.names(in: stand.places.engines).isEmpty)
    }

    @Test func movesToAnotherFolderAndGoesToTheTrash() throws {
        let stand = try Stand()
        let trash = try stand.folder("trash")
        let engines = OwnEngines(places: stand.places) { try FileManager.default.moveItem(at: $0, to: trash.appending(path: $0.lastPathComponent)) }
        let good = try stand.file("good/d3d11.dll", Stand.windows(machine: 0x8664))
        var engine = try engines.make(name: "引擎", folder: nil, from: [good])
        #expect(OwnEngine.isID(engine.id))
        let old = engine.folder
        try engines.move(&engine, to: stand.folder("My Engines"))
        #expect(engine.folder.path.hasSuffix("My Engines/\(engine.id)") && engine.missing.isEmpty && !stand.has(old))
        #expect(engines.list() == [engine])
        try FileManager.default.removeItem(at: engine.folder.appending(path: "x64/d3d11.dll"))
        #expect(engine.missing == ["d3d11.dll"])
        try engines.delete(engine)
        #expect(engines.list().isEmpty && stand.has(trash.appending(path: engine.id)) && stand.has(engine.folder))
    }

    @Test func iDsAreSafe() {
        for bad in ["", "..", "a/b", "A", "é", String(repeating: "a", count: 41)] { #expect(!OwnEngine.isID(bad)) }
        #expect(Engine(id: "user/../x") == nil && Engine(id: "user/my-1") == .own("my-1"))
    }
}
