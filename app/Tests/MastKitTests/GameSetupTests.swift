// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only

import Foundation
import Testing
@testable import MastKit

@Suite struct GameSetupTests {
    @Test("Only a game that Mast knows is offered, wherever its program lies")
    func offered() throws {
        let stand = try Stand()
        try stand.file("Volumes/SSD/TFOC/Game/Binaries/TFOC.exe", "x")
        try stand.file("Volumes/SSD/Other/game.exe", "x")
        let game = stand.root.appending(path: "Volumes/SSD/TFOC/Game")
        #expect(GameSetup(game: game, program: nil)?.program == game.appending(path: "Binaries/TFOC.exe"))
        #expect(GameSetup(game: game.appending(path: "Binaries"), program: "TFOC.exe")?.name == "TFOC")
        #expect(GameSetup(game: stand.root.appending(path: "Volumes/SSD/Other"), program: "game.exe") == nil)
    }

    @Test("It is done when ReShade is there and is Mast's, and a no is kept for that game alone")
    func remembered() throws {
        let stand = try Stand()
        let setup = try #require(GameSetup(program: stand.file("Game/TFOC.exe", "x"))), other = try #require(GameSetup(program: stand.file("Other/TFOC.exe", "x")))
        #expect(!setup.isDone)
        try stand.file("Game/dxgi.dll", "x")
        #expect(!setup.isDone)
        try stand.file("Game/mods-installed.json", #"["dxgi.dll"]"#)
        #expect(setup.isDone)
        try setup.refuse(stand.places)
        try setup.refuse(stand.places)
        #expect(setup.isRefused(stand.places) && !other.isRefused(stand.places))
    }

    @Test("The person's own copy is found in the folders over the game, and then in Downloads")
    func own() throws {
        let stand = try Stand()
        let setup = try #require(GameSetup(program: stand.file("SSD/TFOC/Game/Binaries/TFOC.exe", "x"))), downloads = try stand.folder("Downloads")
        #expect(setup.ownEffects(downloads: downloads).isEmpty)
        try stand.file("Downloads/iMMERSE Pro_2412.zip", "x")
        try stand.file("Downloads/iMMERSE-main.zip", "x")
        #expect(setup.ownEffects(downloads: downloads).map(\.lastPathComponent) == ["iMMERSE Pro_2412.zip"])
        try stand.file("SSD/iMMERSE Ultimate_2412.zip", "x")
        try stand.file("SSD/iMMERSE Pro_2412.zip", "x")
        #expect(setup.ownEffects(downloads: downloads).map(\.lastPathComponent) == ["iMMERSE Pro_2412.zip", "iMMERSE Ultimate_2412.zip"])
    }

    @Test("A file that somebody else put there stops it before anything is loaded")
    func taken() async throws {
        let stand = try Stand()
        let setup = try #require(GameSetup(program: stand.file("Game/TFOC.exe", "x")))
        let theirs = try stand.file("Game/dxgi.dll", "theirs")
        await #expect(throws: GameSetup.Problem.taken("dxgi.dll")) { try await setup.run(in: stand.root.appending(path: "Work"), downloads: nil) { _, _ in } }
        #expect(try String(contentsOf: theirs, encoding: .utf8) == "theirs")
        #expect(!stand.has(stand.root.appending(path: "Work")) && !stand.has(stand.root.appending(path: "Game/mods-installed.json")))
    }

    @Test("dgVoodoo's own settings change only where they have to")
    func settings() throws {
        let given = "; a comment\r\nOutputAPI                            = bestavailable\r\nVRAM = 256\r\n;VRAM: memory\r\ndgVoodooWatermark = true\r\n3DfxWatermark = true\r\nResolution = unforced\r\n"
        let made = String(decoding: try GameSetup.dgVoodooSettings(Data(given.utf8)), as: UTF8.self)
        #expect(made == "; a comment\r\nOutputAPI = d3d12_fl12_0\r\nVRAM = 4096\r\n;VRAM: memory\r\ndgVoodooWatermark = false\r\n3DfxWatermark = false\r\nResolution = unforced\r\n")
        #expect(throws: GameSetup.Problem.files) { try GameSetup.dgVoodooSettings(Data("VRAM = 256".utf8)) }
    }

    @Test("Every download is from its maker by HTTPS, with its size and digest, and no path leaves the folder")
    func files() {
        let files = [GameSetup.dgVoodoo, GameSetup.reShade, GameSetup.aeonSR].map(\.file) + [GameSetup.headers, GameSetup.lumenite, GameSetup.radiant, GameSetup.immerse].flatMap { $0.files.map(\.file) }
        #expect(files.count == 44)
        for file in files {
            #expect(file.browser_download_url.scheme == "https" && file.size > 0 && file.digest?.count == 71, "\(file.name)")
            #expect(!file.name.contains("..") && !file.name.hasPrefix("/"))
        }
    }

    @Test("Code that ReShade kept is cleared, and nothing beside it")
    func cleared() throws {
        let stand = try Stand()
        let setup = try #require(GameSetup(program: stand.file("Game/TFOC.exe", "x")))
        let old = try stand.file("C/Users/User/AppData/Local/Temp/ReShade/reshade-RTGI-1.cso", "x"), other = try stand.file("C/Users/User/AppData/Local/Temp/save.dat", "x")
        setup.clearEffects(in: stand.root.appending(path: "C"))
        #expect(!stand.has(old) && stand.has(other))
    }
}
