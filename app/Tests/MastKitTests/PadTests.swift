// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only

import Foundation
import Testing
@testable import MastKit

@Suite("Controllers in the app")
struct PadTests {
    @Test("A button counts once, when it goes down")
    func buttons() {
        var pad = PadInput()
        #expect(pad.update(PadState([.a]), at: 0) == [.choose])
        #expect(pad.update(PadState([.a]), at: 1) == [])
        #expect(pad.update(PadState([.a, .b]), at: 2) == [.back])
        #expect(pad.update(PadState(), at: 3) == [])
        #expect(pad.update(PadState([.x]), at: 4) == [.stop])
        #expect(pad.update(PadState([.y]), at: 5) == [.options])
        #expect(pad.update(PadState([.left]), at: 6) == [.previous])
        #expect(pad.update(PadState([.right]), at: 7) == [.next])
        #expect(pad.update(PadState([.menu]), at: 8) == [.menu])
        #expect(pad.tick(at: 100) == nil && !pad.holds)
    }

    @Test("A direction that is held comes again, first after a while and then quickly")
    func repeats() {
        var pad = PadInput()
        #expect(pad.update(PadState([.down]), at: 10) == [.down])
        #expect(pad.holds && pad.tick(at: 10.3) == nil)
        #expect(pad.tick(at: 10.43) == .down)
        #expect(pad.tick(at: 10.5) == nil)
        #expect(pad.tick(at: 10.56) == .down)
        // Another direction begins anew.
        #expect(pad.update(PadState([.forward]), at: 10.6) == [.right])
        #expect(pad.tick(at: 10.8) == nil)
        #expect(pad.update(PadState(), at: 11) == [])
        #expect(!pad.holds && pad.tick(at: 20) == nil)
    }

    @Test("The stick has a direction only when it is far out, and keeps it while it is held askew")
    func stick() {
        var pad = PadInput()
        #expect(pad.update(PadState(x: 0.5, y: 0.1), at: 0) == [])
        #expect(pad.update(PadState(x: 0.7, y: 0.1), at: 1) == [.right])
        #expect(pad.update(PadState(x: 0.65, y: 0.72), at: 1.1) == [])
        #expect(pad.update(PadState(x: 0.45, y: 0), at: 1.2) == [])
        #expect(pad.update(PadState(x: 0.3, y: 0), at: 1.3) == [] && !pad.holds)
        #expect(pad.update(PadState(x: -0.2, y: 0.9), at: 2) == [.up])
        // Straight through to the other side.
        #expect(pad.update(PadState(x: 0, y: -0.9), at: 2.1) == [.down])
        #expect(pad.update(PadState(x: -1, y: 0), at: 2.2) == [.left])
        // The cross counts before the stick.
        #expect(pad.update(PadState([.up], x: -1), at: 2.3) == [.up])
    }

    @Test("What was held when the app came to the front counts only after it was let go")
    func begins() {
        var pad = PadInput()
        pad.begin(with: PadState([.b, .down]))
        #expect(pad.update(PadState([.b, .down]), at: 0) == [] && !pad.holds)
        #expect(pad.update(PadState([.b, .down, .a]), at: 0.1) == [.choose])
        #expect(pad.update(PadState(), at: 1) == [])
        #expect(pad.update(PadState([.b, .down]), at: 2) == [.back, .down])
        pad.begin(with: PadState(x: 0, y: 1))
        #expect(pad.update(PadState(x: 0, y: 0.95), at: 3) == [])
        #expect(pad.update(PadState(x: 1, y: 0), at: 3.1) == [.right])
    }

    @Test("In a grid each direction leads to a neighbour, and nowhere at an edge")
    func grid() {
        // 0 1 2 3 / 4 5 6 7 / 8 9
        func go(_ command: PadCommand, _ place: Int) -> Int { PadGrid.move(command, from: place, columns: 4, count: 10) }
        #expect(go(.right, 0) == 1 && go(.right, 3) == 3 && go(.right, 9) == 9)
        #expect(go(.left, 0) == 0 && go(.left, 4) == 4 && go(.left, 9) == 8)
        #expect(go(.up, 2) == 2 && go(.up, 9) == 5)
        #expect(go(.down, 1) == 5 && go(.down, 5) == 9 && go(.down, 9) == 9)
        // The last line has nothing below the third and fourth.
        #expect(go(.down, 7) == 9)
        #expect(go(.choose, 3) == 3)
        // A game went while it was chosen, or there is none.
        #expect(PadGrid.move(.left, from: 30, columns: 4, count: 10) == 8)
        #expect(PadGrid.move(.down, from: 0, columns: 4, count: 0) == 0)
        #expect(PadGrid.move(.down, from: 0, columns: 1, count: 3) == 1)
    }

    @Test("A game's process is told from Steam's and from other games'")
    func processes() throws {
        let stand = try Stand(), common = "Volumes/Games/SteamLibrary/steamapps/common"
        let game = try stand.folder("\(common)/Low Orbit"), other = try stand.folder("\(common)/Low Orbit 2")
        let steam = ["mast", "run", "/c/Program Files (x86)/Steam/steam.exe"]
        // Steam started it: only its own record says what it is.
        #expect(Hosts.runs("F:\\SteamLibrary\\steamapps\\COMMON\\Low Orbit\\bin\\orbit.exe", files: [], arguments: steam, in: game))
        #expect(!Hosts.runs("F:\\SteamLibrary\\steamapps\\common\\Low Orbit\\bin\\orbit.exe", files: [], arguments: steam, in: other))
        #expect(!Hosts.runs("F:\\SteamLibrary\\steamapps\\common\\Low Orbit 2\\orbit.exe", files: [], arguments: steam, in: game))
        // Steam itself, with a file of the game open.
        let file = game.path + "/data.pak"
        #expect(!Hosts.runs("C:\\Program Files (x86)\\Steam\\steam.exe", files: [file], arguments: steam, in: game))
        #expect(Hosts.runs(nil, files: [file], arguments: [], in: game) && !Hosts.runs(nil, files: nil, arguments: [], in: game))
        // One that was started by itself, whose folder is a drive.
        #expect(Hosts.runs("E:\\orbit.exe", files: [], arguments: ["mast-host", game.path + "/orbit.exe"], in: game))
        #expect(!Hosts.runs("E:\\orbit.exe", files: [], arguments: ["mast-host", other.path + "/orbit.exe"], in: game))
    }
}
