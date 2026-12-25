// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only

import Foundation
import Testing
@testable import MastKit

@Suite struct GameRuleTests {
    @Test func readsTheRulesThatTheFrameworkHas() throws {
        // The very file that goes into the framework: .../app/Tests/MastKitTests/GamesTests.swift
        let own = URL(filePath: #filePath).deletingLastPathComponent().appending(path: "../../../resources/games.conf").standardizedFileURL
        let all = GameRule.read(LineFile(contentsOf: own))
        #expect(all.count > 5)
        let ring = try #require(all.first { $0.numbers.contains("1245620") })
        #expect(ring.offline && ring.changes && !ring.antiCheat)
        #expect(all.first { $0.numbers.contains("1888160") }?.engine == .dxvk)
        #expect(all.allSatisfy { !$0.name.isEmpty && !($0.numbers.isEmpty && $0.programs.isEmpty) })
    }

    @Test func readsTheAppsOfTheCommand() {
        let apps = MacApps("Steam\t/a/Steam.app\t/c/Steam.exe\ngame\t/a/Portal 2.app\tsteam:620\ngame\t/a/Gone.app\ttaken away\nbroken\n")
        #expect(apps.places == ["/c/Steam.exe": URL(filePath: "/a/Steam.app"), "steam:620": URL(filePath: "/a/Portal 2.app")])
    }

    @Test func tellsTheCoreWhatIsSwitchedOff() {
        var s = Preferences()
        s.makesApps = false
        s.games["1"] = GameChoice(folder: "/g/One")
        s.games["1"]?.rules = false
        var text = Choices.file(for: s, logs: URL(filePath: "/logs")).text
        #expect(text.hasPrefix("choices 1\napps off\ngame\n") && text.contains("game /g/One\nrules off\n"))
        s.rules = false; s.games["1"]?.rules = true; s.vr.on = true
        text = Choices.file(for: s, logs: URL(filePath: "/logs")).text
        #expect(text.contains("game /g/One\nrules on\n") && text.contains("set MULLION_METALVR=1\n"))
    }
}

@Suite struct MetalVRTests {
    @Test func installsAWholeArchiveOnly() throws {
        let stand = try Stand(), kit = MetalVR(places: stand.places)
        #expect(kit.installed == nil)
        let server = try stand.file("new/metalvr-1/bin/metalvrd", "#!/bin/sh\n")
        try FileManager.default.setAttributes([.posixPermissions: 0o755], ofItemAtPath: server.path)
        try stand.file("new/metalvr-1/lib/metalvr/VERSION", "MetalVR 0.4.0 (abc)\n")
        let archive = stand.root.appending(path: "a.tar.gz")
        func pack() throws { try stand.run("/usr/bin/tar", ["-czf", archive.path, "-C", stand.root.appending(path: "new").path, "metalvr-1"]) }
        try pack()
        #expect(throws: MetalVR.Problem.damaged) { try kit.install(archive) }
        #expect(throws: MetalVR.Problem.damaged) { try kit.install(stand.file("b.tar.gz", "nothing")) }
        #expect(kit.installed == nil && Files.names(in: stand.places.support).isEmpty)
        try stand.file("new/metalvr-1/lib/metalvr/x86_64-windows/metalvr_openxr.dll", "MZ")
        try pack()
        try kit.install(archive)
        try kit.install(archive)
        #expect(kit.installed == "0.4.0")
        #expect(try FileManager.default.contentsOfDirectory(atPath: stand.places.support.path) == ["MetalVR"])
    }

    @Test func tellsTheServerWhichHeadset() throws {
        let kit = MetalVR(places: try Stand().places)
        var s = VRSettings()
        #expect(kit.arguments(s, logo: nil).isEmpty)
        s.headset = .quest3; s.client = "1234.client"
        let quest = kit.arguments(s, logo: URL(filePath: "/l.png"))
        #expect(quest.starts(with: ["--driver", "alvr"]) && quest.contains("quest-3") && quest.contains("1234.client") && quest.contains("/l.png"))
        s.client = "a b; c"
        #expect(!kit.arguments(s, logo: nil).contains("--trust"))
        s.headset = .index
        #expect(!kit.arguments(s, logo: nil).contains("--headset"))
        #expect(kit.displayCommand(.index)?.hasSuffix("/bin/metalvr' display lighthouse") == true && kit.displayCommand(.quest3) == nil)
    }

    @Test func tellsSteamVRAndKeepsWhatItHad() throws {
        let stand = try Stand(), root = try stand.folder("c"), steam = root.appending(path: "Steam/steam.exe")
        #expect(throws: MetalVR.Problem.noSteamVR) { try MetalVR.tellSteamVR(root, program: steam) }
        let paths = try stand.file("c/Users/User/AppData/Local/openvr/openvrpaths.vrpath", #"{"runtime": ["C:\\SteamVR"], "external_drivers": ["C:\\other", "D:\\old\\metalvr"], "version": 1}"#)
        let settings = try stand.file("c/Steam/config/steamvr.vrsettings", #"{"steamvr": {"mine": 3}, "driver_metalvr": {"blocked_by_safe_mode": true}}"#)
        try MetalVR.tellSteamVR(root, program: steam)
        try MetalVR.tellSteamVR(root, program: steam)
        let new = try #require(JSONSerialization.jsonObject(with: Data(contentsOf: paths)) as? [String: Any])
        #expect(new["external_drivers"] as? [String] == [#"C:\other"#, #"C:\Program Files\MetalVR\steamvr\metalvr"#] && new["runtime"] as? [String] == [#"C:\SteamVR"#])
        let now = try #require(JSONSerialization.jsonObject(with: Data(contentsOf: settings)) as? [String: [String: Any]])
        #expect(now["steamvr"]?["mine"] as? Int == 3 && now["steamvr"]?["doNotFadeToGrid"] as? Bool == true && now["dashboard"]?["showDesktop"] as? Bool == false && now["driver_metalvr"] == nil)
        // Set up only when the files are there too.
        #expect(!MetalVR.isSetUp(root))
        try stand.file("c/Program Files/MetalVR/metalvr_openxr.json", "{}")
        #expect(MetalVR.isSetUp(root))
    }

    @Test func readsWhatTheControllersDid() throws {
        #expect(PanelWire.message(PanelWire.hello, PanelWire.helloPayload()).count == 152)
        #expect(PanelWire.openPayload([7, 8, 9]).count == 28)
        let float = { (value: Float) in value.bitPattern }
        let answer = PanelWire.bytes([0, 1, 5, 3, 1, float(10), float(20), 0, 0, 5, float(1), float(2), 0, float(-30), 6, 0, 0, 0, 0])
        let (seen, events) = try PanelWire.events(answer)
        #expect(seen && events == [.move(10, 20), .scroll(1, 2, 0, -30), .back])
        #expect(throws: PanelWire.Failure.self) { try PanelWire.events(answer.prefix(40)) }
        #expect(throws: PanelWire.Failure.self) { try PanelWire.events(PanelWire.bytes([0, 1])) }
    }
}

@Suite struct ContainerTests {
    @Test func listsThemAndRemovesTheRightOne() throws {
        let stand = try Stand(), all = "Support/Containers"
        try stand.file(all + "/aaa/.mast.registry", "x")
        let named = try stand.folder(all + "/aaa")
        #expect(setxattr(named.path, "framework.mast.name", "PuTTY", 5, 0, 0) == 0)
        try stand.file(all + "/bbb/Program Files (x86)/Steam/steam.exe", String(repeating: "x", count: 9000))
        // A launcher's may be a link to another disk. Only the link goes then.
        let far = try stand.folder("far")
        try stand.file("far/Users/save.dat", String(repeating: "x", count: 30000))
        try FileManager.default.createSymbolicLink(at: stand.root.appending(path: all + "/ccc"), withDestinationURL: far)
        let found = Container.all(in: stand.places)
        #expect(found.map(\.id) == ["ccc", "bbb", "aaa"] && found.map(\.isEmpty) == [false, false, true])
        #expect(found[1].name == "Steam" && found[2].name == "PuTTY" && found[0].size >= 30000)
        #expect(found[0].remove { try FileManager.default.removeItem(at: $0) } == .done)
        #expect(Files.isFile(far.appending(path: "Users/save.dat")) && Container.all(in: stand.places).count == 2)
        #expect(found[2].remove { _ in throw CocoaError(.fileWriteUnknown) } == .failed)
        try stand.file(all + "/shared/Windows/System32/d3dx9_43.dll", "x")
        #expect(Container.all(in: stand.places).filter(\.isShared).map(\.id) == ["shared"])
    }
}
