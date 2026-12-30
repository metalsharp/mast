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
        s.language = "de"; s.framework = "/f"; s.linuxRoot = "/r"; s.next = NextGame(engine: .dxvk, number: 1)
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

    @Test func oneAddedGameThatCannotBeReadDoesNotCostTheOthers() throws {
        let stand = try Stand(), file = PreferencesFile(stand.places.settings)
        try stand.file("Support/App/settings.json", #"""
            {"own": [{"id": "own-1", "name": "One", "folder": "/g/One", "number": "", "program": "one.exe"},
                     {"id": "own-2", "name": "Two", "folder": "/g/Two", "number": "7", "store": "a new one"},
                     {"id": "own-3"}, 4]}
            """#)
        let s = file.load()
        #expect(s.own == [OwnGame(id: "own-1", name: "One", folder: "/g/One", program: "one.exe"), OwnGame(id: "own-2", name: "Two", folder: "/g/Two", number: "7")])
        try file.save(s)
        #expect(file.load().own == s.own)
    }

    @Test func rayTracingIsOnUnlessItWasTurnedOffSinceThatIsTheDefault() throws {
        let stand = try Stand(), file = PreferencesFile(stand.places.settings)
        // Saved when off was the default: nobody may have chosen it.
        try stand.file("Support/App/settings.json", #"{"rayTracing": false, "metalHUD": true}"#)
        var s = file.load()
        #expect(s.rayTracing && s.metalHUD)
        s.rayTracing = false
        try file.save(s)
        #expect(!file.load().rayTracing)
    }

    @Test func setsAnUnreadableFileAside() throws {
        let stand = try Stand(), file = PreferencesFile(stand.places.settings)
        try stand.file("Support/App/settings.json", "{ half")
        #expect(file.load() == Preferences())
        #expect(stand.has(stand.places.support.appending(path: "App/settings-unreadable.json")))
    }
}

@Suite struct ChoicesTests {
    static let logs = URL(filePath: "/logs")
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
            set MVK_CONFIG_ENABLE_EXPERIMENTAL_RAY_TRACING=1
            game /Volumes/Games/SteamLibrary/steamapps/common/A Game # 2
            bridges user/mine

            """
        #expect(Choices.file(for: s, logs: Self.logs).text == expected)
        #expect(LineFile(text: expected) == Choices.file(for: s, logs: Self.logs))
        let stand = try Stand()
        try Choices.write(s, to: stand.places)
        #expect(LineFile(contentsOf: stand.places.choices)?.first("bridges") == "DXVK,MetalVulkan")
    }

    @Test func theNextGameThenTheGameThenAll() throws {
        let stand = try Stand(), folder = try stand.folder("lib/A Game")
        var s = Preferences()
        s.engine = .dxvk; s.more.frameLimit = 60; s.more.reflex = .boost; s.more.variables = ["MULLION_ASYNC_PSO": "1"]
        var own = GameChoice(engine: .d3dMetal, folder: folder.path)
        own.more.frameLimit = 0; own.more.metalFX = 1.5; own.more.variables = ["MTL_HUD_ENABLED": "1", "DXVK_CONFIG": "d3d9.shaderModel=3"]
        s.games["1"] = own
        s.next = NextGame(engine: .mullion, number: 42)
        #expect(Choices.file(for: s, logs: Self.logs).text == """
            choices 1
            game
            bridges DXVK,MetalVulkan
            set DXVK_CONFIG=dxvk.maxFrameRate=60
            set METALSHARP_REFLEX=2
            set MTL_HUD_ENABLED=0
            set MULLION_ASYNC_PSO=1
            set MULLION_CONFIG=d3d11.preferredMaxFrameRate=60;d3d12.preferredMaxFrameRate=60
            set MVK_CONFIG_ENABLE_EXPERIMENTAL_RAY_TRACING=1
            set VKD3D_FRAME_RATE=60
            set WINEMETALGL_MAX_FRAME_RATE=60
            game \(folder.path)
            bridges D3DMetal
            set DXVK_CONFIG=d3d11.metalSpatialUpscale=True;d3d9.shaderModel=3
            set MTL_HUD_ENABLED=1
            set MULLION_CONFIG=d3d11.metalSpatialUpscaleFactor=1.5
            set MULLION_METALFX_SPATIAL_SWAPCHAIN=1
            set VKD3D_METALFX_SPATIAL=1
            set WINEMETALGL_METALFX=1.5
            unset VKD3D_FRAME_RATE
            unset WINEMETALGL_MAX_FRAME_RATE
            next 42
            bridges Mullion

            """)
        let inside = try stand.file("lib/A Game/bin/game.exe", "x"), outside = try stand.file("lib/A Game 2/game.exe", "x")
        #expect(Choices.environment(for: s, program: inside, logs: Self.logs)["MAST_BRIDGES"] == "Mullion")
        s.next = nil
        // What is written down of the next game goes with an engine for it, or without one.
        s.nextWatch = Watch(calls: .all, engine: true)
        let watched = Choices.file(for: s, logs: stand.places.logs)
        #expect(watched.first("trace") == "*" && watched.first("detail") == "yes" && watched.first("logs")?.hasPrefix(stand.places.logs.path + "/Watched/") == true)
        #expect(watched.lines.suffix(from: watched.lines.firstIndex { $0.word == "next" }!).allSatisfy { $0.word != "bridges" })
        s.nextEngine = .dxvk
        s.nextWatch = nil
        #expect(s.next?.engine == .dxvk && s.next?.watch == nil)
        s.nextEngine = nil
        #expect(s.next == nil)
        #expect(Choices.environment(for: s, program: inside, logs: Self.logs)["MAST_BRIDGES"] == "D3DMetal")
        #expect(Choices.environment(for: s, program: outside, logs: Self.logs)["MAST_BRIDGES"] == "DXVK,MetalVulkan")
        try stand.file("Support/next-used.conf", "next-used 1\nnumber 42\nprogram /x\n")
        #expect(Choices.used(stand.places.nextUsed) == 42)
    }

    @Test func takesOnlyTheEnginesVariables() throws {
        #expect(More.variable(" MULLION_CONFIG=\"a = 1; b = 2\"").map { "\($0.name)|\($0.value)" } == "MULLION_CONFIG|a = 1; b = 2")
        // Any other name is the Windows program's own, and never gets to the Mac's process.
        for other in ["DYLD_INSERT_LIBRARIES=/x", "PATH=/x", "MULLION_=1", "MULLION_a b=1", "MAST_BRIDGES=x"] {
            var s = Preferences()
            #expect(s.more.add(other) && s.more.environment(logs: Self.logs).isEmpty)
            #expect(Choices.file(for: s, logs: Self.logs).all("variable") == [other])
        }
        for bad in ["DXVK_HUD", "MULLION_X=a\nset DYLD_X=1", "=1"] { #expect(More.variable(bad) == nil) }
        let read = try JSONDecoder().decode(More.self, from: Data(#"{"frameLimit": -4, "metalFX": 99, "reflex": "x", "saver": true, "variables": {"DYLD_X": "1", "DXVK_HUD": "fps"}}"#.utf8))
        var expected = More()
        expected.saver = true; expected.variables = ["DXVK_HUD": "fps", "DYLD_X": "1"]
        #expect(read == expected)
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
        let program = stand.root.appending(path: "a game.exe"), process = new.process(for: program, settings: s, places: stand.places)
        try process.run()
        process.waitUntilExit()
        #expect(try String(contentsOf: URL(filePath: program.path + ".log"), encoding: .utf8) == "  \(program.path)\n", "a framework that reads the choices gets no variables")
        // One that can't read the choices gets them as variables.
        let first = old.process(for: program, settings: s, places: stand.places, container: "0123")
        #expect(first.environment?["MAST_BRIDGES"] == "D3DMetal" && first.environment?["MTL_HUD_ENABLED"] == "1" && first.arguments == ["run", "--container", "0123", program.path])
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

    /// The first bytes of a Mac library for both builds.
    private static let macLibrary = Data([0xCA, 0xFE, 0xBA, 0xBE, 0, 0, 0, 2] + [1, 0, 0, 12] + [UInt8](repeating: 0, count: 16) + [1, 0, 0, 7] + [UInt8](repeating: 0, count: 16))

    @Test func takesAGraphicsRuntimeForTheMac() throws {
        let stand = try Stand()
        let trash = try stand.folder("trash")
        let engines = OwnEngines(places: stand.places) { try FileManager.default.moveItem(at: $0, to: trash.appending(path: $0.lastPathComponent)) }
        try stand.file("in/Theirs/bridge.conf", "# theirs\nlibrary libtheirs.dylib\ndll d3d11.dll dxgi.dll\ndll kernel32.dll\nnarrow yes\n")
        let library = try stand.file("in/Theirs/libtheirs.dylib", Self.macLibrary)
        try stand.file("in/Theirs/shaders/one.metallib", "x")
        // As something that was loaded from the web.
        #expect(setxattr(library.path, "com.apple.quarantine", "0081;0;x;", 9, 0, 0) == 0)
        var engine = try engines.make(name: "Theirs", folder: nil, from: [stand.root.appending(path: "in")])
        #expect(engine.isRuntime && engine.library == "libtheirs.dylib" && engine.program == ["d3d11.dll", "dxgi.dll"] && engine.narrow == engine.program && engine.missing.isEmpty)
        #expect(engines.list() == [engine])
        let text = try String(contentsOf: stand.places.engines.appending(path: "theirs/engine.conf"), encoding: .utf8)
        #expect(text == "engine 1\nname Theirs\nfolder \(engine.folder.path)\noverride yes\nbridge yes\n")
        #expect(stand.has(engine.folder.appending(path: "shaders/one.metallib")))
        #expect(getxattr(engine.folder.appending(path: "libtheirs.dylib").path, "com.apple.quarantine", nil, 0, 0, 0) < 0)
        // The person's own copy is as it was.
        #expect(getxattr(library.path, "com.apple.quarantine", nil, 0, 0, 0) == 9)
        try engines.move(&engine, to: stand.folder("Elsewhere"))
        #expect(engine.missing.isEmpty && engine.folder.path.hasSuffix("Elsewhere/theirs") && engines.list() == [engine])
        try FileManager.default.removeItem(at: engine.folder.appending(path: "libtheirs.dylib"))
        #expect(engine.missing == ["libtheirs.dylib"])
    }

    @Test func refusesARuntimeThatCannotBeLoaded() throws {
        let stand = try Stand(), engines = OwnEngines(places: stand.places)
        for (name, conf, library) in [("none", "library a.dylib\ndll d3d11.dll\n", nil), ("outside", "library ../a.dylib\ndll d3d11.dll\n", Self.macLibrary), ("nothing", "library a.dylib\n", Self.macLibrary),
                                      ("core", "library a.dylib\ndll ntdll.dll\n", Self.macLibrary), ("text", "library a.dylib\ndll d3d11.dll\n", Data("no library".utf8))] as [(String, String, Data?)] {
            try stand.file("\(name)/bridge.conf", conf)
            if let library { try stand.file("\(name)/a.dylib", library) }
            #expect(throws: OwnEngines.Refusal.runtime(name)) { try engines.make(name: "x", folder: nil, from: [stand.root.appending(path: name)]) }
        }
        #expect(Files.names(in: stand.places.engines).isEmpty)
    }

    @Test func iDsAreSafe() {
        for bad in ["", "..", "a/b", "A", "é", String(repeating: "a", count: 41)] { #expect(!OwnEngine.isID(bad)) }
        #expect(Engine(id: "user/../x") == nil && Engine(id: "user/my-1") == .own("my-1"))
    }
}
