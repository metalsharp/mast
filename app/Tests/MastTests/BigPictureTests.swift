// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only

import Foundation
import GameController
@testable import Mast
import MastKit
import Testing

@Suite("The view for controllers", .serialized)
@MainActor
struct BigPictureTests {
    let root = FileManager.default.temporaryDirectory.appending(path: "mast-big-\(UUID().uuidString)")

    /// A person with some games of their own, and nothing of the Mac's real ones.
    private func model(_ names: [String], stores: [String: Launcher] = [:]) throws -> Model {
        let places = Places(support: root.appending(path: "Support"), volumes: root.appending(path: "Volumes"))
        try FileManager.default.createDirectory(at: places.support, withIntermediateDirectories: true)
        let model = Model(places: places)
        model.settings.started = true
        (model.welcomes, model.opened) = (false, true)
        model.settings.own = try names.map { name in
            let folder = root.appending(path: "Games/\(name)")
            try FileManager.default.createDirectory(at: folder, withIntermediateDirectories: true)
            return OwnGame(id: "own-\(name)", name: name, folder: folder.path, store: stores[name])
        }
        return model
    }
    private func done() { try? FileManager.default.removeItem(at: root) }
    private func press(_ model: Model, _ commands: PadCommand...) { commands.forEach(model.act) }

    @Test("The menu button opens it, and its menu leads back to the window")
    func inAndOut() throws {
        defer { done() }
        let model = try model(["A", "B"])
        press(model, .choose, .right, .options)
        #expect(model.big == nil)
        press(model, .menu)
        #expect(model.big != nil && model.big?.panel == nil)
        press(model, .back)
        #expect(model.big?.panel == .menu)
        press(model, .back)
        #expect(model.big?.panel == nil && model.big != nil)
        press(model, .menu)
        let leave = try #require(model.big?.items.firstIndex { $0.id == "leave" })
        for _ in 0..<leave { press(model, .down) }
        press(model, .choose)
        #expect(model.big == nil)
        // Not over the first steps, nor while the app is being replaced.
        model.welcomes = true
        press(model, .menu)
        #expect(model.big == nil)
        (model.welcomes, model.update) = (false, .installing("9"))
        press(model, .menu)
        #expect(model.big == nil)
    }

    @Test("Directions choose a game, shoulders a shelf, and each shelf keeps its game")
    func moves() throws {
        defer { done() }
        let model = try model(["A", "B", "C", "D", "E", "F", "G"], stores: ["B": .gog, "D": .gog, "E": .epic])
        press(model, .menu)
        let big = try #require(model.big)
        big.columns = 3
        #expect(big.shelves.map(\.id) == ["all", "epic", "gog", "other"])
        #expect(big.game?.name == "A")
        press(model, .right, .down)
        #expect(big.game?.name == "E")
        press(model, .down, .down, .right)
        #expect(big.game?.name == "G")
        press(model, .previous)
        #expect(big.open.id == "other" && big.game?.name == "A")
        press(model, .previous, .right)
        #expect(big.open.id == "gog" && big.game?.name == "D")
        press(model, .next, .next)
        #expect(big.open.id == "all" && big.game?.name == "G")
        // A favourite comes first, and the chosen game stays the chosen one.
        press(model, .options)
        let favourite = try #require(big.items.firstIndex { $0.id == "favourite" })
        for _ in 0..<favourite { press(model, .down) }
        press(model, .choose, .back)
        #expect(big.open.games.first?.name == "G" && big.game?.name == "G" && big.place == 0)
        // Games that went: none is chosen that isn't there.
        model.settings.own = []
        #expect(big.game == nil && big.open.games.isEmpty)
        press(model, .right, .choose, .stop, .options, .next)
        #expect(big.panel == nil)
    }

    @Test("A game's options turn with left and right, all the way around, and are the game's own")
    func options() throws {
        defer { done() }
        let model = try model(["A", "B"])
        press(model, .menu, .options)
        let big = try #require(model.big), game = try #require(big.game)
        #expect(big.panel == .options(game.id))
        // Among the engines only those that work now.
        #expect(big.items[0].id == "engine")
        press(model, .right)
        #expect(model.choice(game).engine == .mullion)
        press(model, .left)
        #expect(model.choice(game).engine == nil)
        press(model, .left)
        let last = model.choices.filter { model.problem($0) == nil }.last
        #expect(model.choice(game).engine == last && last != nil)
        press(model, .down, .down, .right, .up)
        #expect(model.choice(game).metalHUD == true && big.line == 1)
        press(model, .right, .right)
        #expect(model.choice(game).more.frameLimit != nil)
        #expect(model.settings.games.keys.sorted() == [game.app])
        // At the ends it stays, and what other buttons do does nothing here.
        press(model, .up, .up, .up, .stop, .next, .previous)
        #expect(big.line == 0 && big.panel == .options(game.id))
        press(model, .options)
        #expect(big.panel == nil)
    }

    @Test("What went wrong comes over everything, and is closed or followed")
    func trouble() throws {
        defer { done() }
        let model = try model(["A", "B"])
        press(model, .menu, .right)
        let big = try #require(model.big), game = try #require(big.game)
        model.fail("x", .engine(game.id))
        #expect(big.panel == .trouble && big.items.map(\.id) == ["remedy", "close"])
        press(model, .choose)
        #expect(model.trouble == nil && big.panel == .options(game.id))
        press(model, .back)
        model.fail("y")
        #expect(big.items.map(\.id) == ["close"])
        press(model, .back)
        #expect(model.trouble == nil && big.panel == nil)
        // What only the window can do goes there.
        model.fail("z", .framework)
        press(model, .choose)
        #expect(model.big == nil && model.section == .settings)
    }

    @Test("A controller's buttons and stick are read as they are")
    func controller() throws {
        // One that is made of values, as GameController offers it for this.
        let pad = try #require(GCController.withExtendedGamepad().extendedGamepad)
        #expect(Pads.state(pad) == PadState())
        pad.buttonA.setValue(1)
        pad.leftShoulder.setValue(1)
        pad.dpad.setValueForXAxis(-1, yAxis: 0)
        pad.leftThumbstick.setValueForXAxis(0.75, yAxis: -0.5)
        #expect(Pads.state(pad) == PadState([.a, .left, .back], x: 0.75, y: -0.5))
        pad.buttonA.setValue(0)
        pad.buttonMenu.setValue(1)
        #expect(Pads.state(pad).down == [.menu, .left, .back])
    }
}
