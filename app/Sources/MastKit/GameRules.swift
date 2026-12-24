// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only

import Foundation

/// What Mast itself knows of a game, from the framework's `Resources/games.conf`: see docs/games.md. The core does what it says; the app
/// only shows it.
public struct GameRule: Sendable, Equatable {
    public let name: String
    public internal(set) var numbers: [String] = []
    public internal(set) var programs: [String] = []
    /// It starts without what protects its servers from cheaters, so it plays offline only.
    public internal(set) var offline = false
    /// It needs a protection that only Windows' own kernel can load.
    public internal(set) var antiCheat = false
    public internal(set) var bridges: String?
    /// Whether it says anything but the last two.
    public internal(set) var changes = false

    public var engine: Engine? { [Engine.mullion, .dxvk, .d3dMetal, .openGL].first { $0.bridges == bridges } }

    public static func all(in framework: URL) -> [GameRule] { read(LineFile(contentsOf: framework.appending(path: "Resources/games.conf"))) }

    static func read(_ file: LineFile?) -> [GameRule] {
        guard let file, file.first("games") == "1" else { return [] }
        var all: [GameRule] = []
        for line in file.lines {
            if line.word == "game" { all.append(GameRule(name: line.value)); continue }
            guard !all.isEmpty else { continue }
            let last = all.count - 1
            switch line.word {
            case "steam": all[last].numbers.append(line.value)
            case "program": all[last].programs.append(line.value.lowercased())
            case "offline": all[last].offline = line.value == "yes"
            case "anticheat": all[last].antiCheat = line.value == "yes"
            default:
                all[last].changes = true
                if line.word == "bridges" { all[last].bridges = line.value }
            }
        }
        return all
    }

    /// The first that is for a game, as the core has it.
    public static func of(_ game: Game, in all: [GameRule]) -> GameRule? {
        let program = game.program?.split(separator: "/").last.map { $0.lowercased() }
        return all.first { game.isSteams ? $0.numbers.contains(game.app) : program.map($0.programs.contains) ?? false }
    }
}
