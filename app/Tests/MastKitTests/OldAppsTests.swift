// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only

import Foundation
import Testing
@testable import MastKit

/// A made-up MetalSharp and a made-up CrossOver.
private func old(_ stand: Stand) throws {
    let home = "Support/Home/.metalsharp", steam = "\(home)/prefix-steam/drive_c/Program Files (x86)/Steam"
    func link(_ prefix: String, _ letter: String, _ to: String) throws {
        let folder = try stand.folder("\(home)/\(prefix)/dosdevices")
        try FileManager.default.createSymbolicLink(at: folder.appending(path: "\(letter):"), withDestinationURL: stand.root.appending(path: to))
    }
    try stand.manifest(steam, app: "10", name: "Inside", folder: "Inside")
    try stand.file("\(steam)/steamapps/appmanifest_10.acf", "\"AppState\"\n{\n\t\"appid\"\t\t\"10\"\n\t\"name\"\t\t\"Inside\"\n\t\"StateFlags\"\t\t\"4\"\n\t\"installdir\"\t\t\"Inside\"\n\t\"LastOwner\"\t\t\"76500000000000001\"\n\t\"SizeOnDisk\"\t\t\"9\"\n}\n")
    try stand.file("\(steam)/steamapps/common/Inside/bin/Game.exe", "MZ game")
    try stand.file("\(steam)/steamapps/common/Inside/EasyAntiCheat/x.dll", "x")
    try stand.file("\(steam)/steamapps/common/Inside/.metalsharp/launch.env", "x")
    try FileManager.default.createSymbolicLink(at: stand.root.appending(path: "\(steam)/steamapps/common/Inside/link"), withDestinationURL: stand.root)
    for secret in ["config/loginusers.vdf", "config/config.vdf", "ssfn123", "local.vdf"] { try stand.file("\(steam)/\(secret)", "SECRET") }
    try stand.manifest("Volumes/Games/SteamLibrary", app: "20", name: "Outside", folder: "Outside")
    try stand.manifest("Volumes/Games/SteamLibrary", app: "21", name: "Not whole", folder: "NotWhole", flags: 1026)
    try stand.file("\(steam)/steamapps/libraryfolders.vdf", "\"libraryfolders\" { \"0\" { \"path\" \"C:\\\\Program Files (x86)\\\\Steam\" } \"1\" { \"path\" \"D:\\\\SteamLibrary\" } \"2\" { \"path\" \"E:\\\\Away\" } }")
    try link("prefix-steam", "d", "Volumes/Games")
    _ = try stand.folder("\(home)/prefix-steam/drive_c/users/someone/Saved Games")
    // Ubisoft and Battle.net, by the registry.
    try stand.file("Volumes/Games/MetalSharp Ubisoft Games/Isle/Isle.exe", "MZ")
    try stand.file("\(home)/prefix-ubisoft/system.reg", """
        [Software\\\\Wow6432Node\\\\Ubisoft\\\\Launcher\\\\Installs\\\\720] 1
        "InstallDir"="Y:/Isle/"
        [Software\\\\Microsoft\\\\Windows\\\\CurrentVersion\\\\Uninstall\\\\Uplay Install 720] 1
        "DisplayName"="Isle of Birds"
        "InstallLocation"="Y:/Isle/"
        """)
    _ = try stand.folder("\(home)/prefix-ubisoft/drive_c")
    try link("prefix-ubisoft", "y", "Volumes/Games/MetalSharp Ubisoft Games")
    try stand.file("\(home)/prefix-battlenet/drive_c/Program Files (x86)/Battle.net/Battle.net.exe", "MZ")
    try stand.file("\(home)/prefix-battlenet/drive_c/Program Files (x86)/Hollow/Hollow.exe", "MZ")
    try stand.file("\(home)/prefix-battlenet/system.reg", """
        [Software\\\\Wow6432Node\\\\Microsoft\\\\Windows\\\\CurrentVersion\\\\Uninstall\\\\Battle.net] 1
        "DisplayName"="Battle.net"
        "Publisher"="Blizzard Entertainment"
        "InstallLocation"="C:\\\\Program Files (x86)\\\\Battle.net"
        [Software\\\\Wow6432Node\\\\Microsoft\\\\Windows\\\\CurrentVersion\\\\Uninstall\\\\Hollow] 1
        "DisplayName"="Hollow"
        "Publisher"="Blizzard Entertainment"
        "UninstallString"="\\"C:\\\\x\\\\Uninstaller.exe\\" --lang=enUS --uid=hollow --displayname=\\"Hollow\\""
        "InstallLocation"="C:\\\\Program Files (x86)\\\\Hollow"
        """)
    // Epic, by its files.
    let epic = "\(home)/prefix-epiclauncher/drive_c"
    try stand.file("\(epic)/Program Files/Epic Games/Kite/Kite.exe", "MZ")
    try stand.file("\(epic)/ProgramData/Epic/EpicGamesLauncher/Data/Manifests/a.item", #"{"AppName":"Kite1","MainGameAppName":"Kite1","DisplayName":"Kite","InstallLocation":"C:\\Program Files\\Epic Games\\Kite","LaunchExecutable":"Kite.exe","CatalogNamespace":"ns","CatalogItemId":"it"}"#)
    try stand.file("\(epic)/ProgramData/Epic/EpicGamesLauncher/Data/Manifests/b.item", #"{"AppName":"KiteExtra","MainGameAppName":"Kite1","InstallLocation":"C:\\Program Files\\Epic Games\\Kite"}"#)
    // GOG and a program of the person's own.
    try stand.file("Support/Home/Games/MetalSharp GOG Games/Moss/goggame-5.info", #"{"gameId":"5","rootGameId":"5","name":"Moss","playTasks":[{"path":"tool.exe"},{"isPrimary":true,"path":"bin\\Moss.exe"}]}"#)
    try stand.file("Support/Home/Games/MetalSharp GOG Games/Moss/bin/Moss.exe", "MZ")
    try stand.file("Elsewhere/Tool/Tool.exe", "MZ")
    try stand.file("\(home)/sharp-library/library.json", #"[{"id":"sharp_1","name":"Tool","exe_path":"\#(stand.root.path)/Elsewhere/Tool/Tool.exe","install_dir":"\#(stand.root.path)/Elsewhere/Tool"},{"id":"sharp_2","name":"Gone","exe_path":"/gone.exe"}]"#)
    // Settings.
    try stand.file("\(home)/bottles/steam_10/bottle.json", #"{"preferred_pipeline":"vkd3d"}"#)
    try stand.file("\(home)/config/game-executables/steam/10.txt", "\(stand.root.path)/\(steam)/steamapps/common/Inside/bin/Game.exe\n")
    try stand.file("\(home)/config/game-tuning/steam/10.json", #"{"env":["DXVK_HUD=fps","MY_WORD=a b","-GONE"],"dllOverrides":"winhttp=n,b;kernel32=n","launchArgs":"-dx11","windowsVersion":"win81","cpuCores":4,"lowPriority":true,"retina":"off","aspectRatio":"16:9","openglRenderer":"zink","vulkanRenderer":"moltenvk","eac":false}"#)
    try stand.file("\(home)/config/game-tuning/epic/Kite1.json", #"{"env":["A=1"],"windowsVersion":"default","cpuCores":0,"retina":"default"}"#)
    // CrossOver.
    let bottle = "Support/Home/Library/Application Support/CrossOver/Bottles/Games"
    try stand.manifest("\(bottle)/drive_c/Program Files (x86)/Steam", app: "30", name: "Bottled", folder: "Bottled")
}

/// Every file below a folder with what is in it, to see that nothing changed.
private func picture(_ folder: URL) throws -> String { try Files.digest(ofFolder: folder) }

@Suite struct OldAppsTests {
    @Test func findsWhatMetalSharpHas() throws {
        let stand = try Stand()
        try old(stand)
        #expect(OldApp.metalSharp.presence(stand.places) == .there(4))
        let found = OldGames(in: .metalSharp, places: stand.places)
        #expect(found.libraries.map { $0.games.map(\.name) } == [["Inside"], ["Outside"]])
        #expect(found.libraries.map(\.inside) == [true, false])
        #expect(found.others.map(\.name) == ["Hollow", "Isle of Birds", "Kite", "Moss", "Tool"])
        #expect(found.others.map(\.store) == [.battlenet, .ubisoft, .epic, .gog, nil])
        #expect(found.others.map(\.number) == ["hollow", "720", "ns:it:Kite1", "5", "sharp_1"])
        #expect(found.others.map(\.inside) == [true, false, true, false, false])
        #expect(found.others.map(\.program) == [nil, nil, "Kite.exe", "bin/Moss.exe", "Tool.exe"])
        #expect(found.saves.map(\.lastPathComponent) == ["users"])
        #expect(found.all.map(\.hasAntiCheat).filter { $0 }.count == 1)
    }

    @Test func takesTheSettingsThatMastHas() throws {
        let stand = try Stand()
        try old(stand)
        let found = OldGames(in: .metalSharp, places: stand.places), game = try #require(found.libraries.first?.games.first), choice = try #require(game.choice)
        #expect(choice.engine == .dxvk && choice.start == "bin/Game.exe" && choice.arguments == "-dx11" && choice.overrides == ["winhttp.dll": .nativeFirst])
        #expect(choice.more.variables == ["DXVK_HUD": "fps", "MY_WORD": "a b"] && choice.more.without == ["GONE"])
        let options = choice.more.options
        #expect(options.windows == .w81 && options.cores == 4 && options.low == true && options.retina == .no)
        #expect(game.left == ["kernel32=n", "16:9", "Zink"])
        #expect(found.others.first { $0.store == .epic }?.choice?.more.variables == ["A": "1"])
        #expect(found.libraries[1].games[0].choice == nil)
    }

    @Test func findsWhatCrossOverHas() throws {
        let stand = try Stand()
        try old(stand)
        #expect(OldApp.crossOver.presence(stand.places) == .there(1))
        #expect(OldGames(in: .crossOver, places: stand.places).libraries.map { $0.games.map(\.name) } == [["Bottled"]])
        let bottle = stand.places.home.appending(path: "Library/Application Support/CrossOver/Bottles/Games")
        for picked in [bottle, bottle.appending(path: "drive_c")] {
            let found = OldGames(in: .folder(picked), places: stand.places)
            #expect(found.libraries.map(\.inside) == [true])
        }
    }

    @Test func saysWhenNothingIsThere() throws {
        let stand = try Stand()
        #expect(OldApp.crossOver.presence(stand.places) == .none)
        #expect(OldGames(in: .crossOver, places: stand.places).isEmpty)
        _ = try stand.folder("Support/Home")
        try FileManager.default.createSymbolicLink(atPath: stand.places.home.appending(path: ".metalsharp").path, withDestinationPath: "/Volumes/A made-up drive/MetalSharp")
        #expect(OldApp.metalSharp.presence(stand.places) == .away("A made-up drive"))
    }

    @Test func copiesAGameAndChangesNothingOld() throws {
        let stand = try Stand()
        try old(stand)
        let home = stand.places.home, before = try picture(home)
        let steam = try PlayTests.steam(stand), mover = Mover(places: stand.places, steam: steam)
        let found = OldGames(in: .metalSharp, places: stand.places), game = try #require(found.libraries.first?.games.first)
        #expect(throws: Mover.Problem.steamRuns) { try mover.copy(game, steamRuns: true) { _ in true } }
        #expect(throws: Mover.Problem.cancelled) { try mover.copy(game, steamRuns: false) { _ in false } }
        #expect(throws: Mover.Problem.noSteam) { try Mover(places: stand.places, steam: nil).copy(game, steamRuns: false) { _ in true } }
        // What a copy left that was cut off goes, and nothing else.
        let half = "\(PlayTests.container)/Program Files (x86)/Steam/steamapps/common/.mast-"
        _ = try stand.folder(half + UUID().uuidString)
        let other = try stand.folder(half + "mine")
        let target = try mover.copy(game, steamRuns: false) { _ in true }, common = target.folder.deletingLastPathComponent()
        #expect(target.library?.path == steam.program.deletingLastPathComponent().path)
        // The game is whole, without the link, without MetalSharp's folder, and no half copy is left.
        #expect(try FileManager.default.subpathsOfDirectory(atPath: target.folder.path).sorted() == ["EasyAntiCheat", "EasyAntiCheat/x.dll", "bin", "bin/Game.exe"])
        #expect(try FileManager.default.contentsOfDirectory(atPath: common.path).sorted() == [other.lastPathComponent, "Inside"])
        // Steam finds it, and the account's number is gone. Nothing about accounts came along.
        let games = Steam(places: stand.places).find().libraries.flatMap(\.games)
        #expect(games.first { $0.app == "10" }?.state == .installed)
        let manifest = try String(contentsOf: common.deletingLastPathComponent().appending(path: "appmanifest_10.acf"), encoding: .utf8)
        #expect(manifest.contains("\"LastOwner\"\t\t\"0\"") && !manifest.contains("7650"))
        for name in try FileManager.default.subpathsOfDirectory(atPath: stand.places.containers.path) {
            #expect(!["loginusers.vdf", "config.vdf", "ssfn123", "local.vdf", "system.reg"].contains(URL(filePath: name).lastPathComponent))
        }
        #expect(throws: Mover.Problem.there(target.folder.path)) { try mover.copy(game, steamRuns: false) { _ in true } }
        // A game of another store goes to Mast's own folder of games.
        let kite = try #require(found.others.first { $0.store == .epic })
        #expect(try mover.copy(kite, steamRuns: true) { _ in true }.folder.path == stand.places.games.appending(path: "Kite").path)
        // A change in the copy stays there.
        try Data("changed".utf8).write(to: target.folder.appending(path: "bin/Game.exe"))
        #expect(try picture(home) == before)
    }
}
