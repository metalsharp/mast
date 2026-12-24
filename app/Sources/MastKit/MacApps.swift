// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only

import Foundation

/// The Mac's apps of Windows programs in ~/Applications/Mast, by way of `mast apps`.
public struct MacApps: Sendable, Equatable {
    /// Where each is, by what it starts: `steam:620`, or a program's path.
    public private(set) var places: [String: URL] = [:]

    public init(_ framework: Framework) {
        let result = try? Command.run(framework.command.path, ["apps"])
        self.init(result.map { $0.code == 0 ? String(decoding: $0.output, as: UTF8.self) : "" } ?? "")
    }
    init(_ text: String) {
        for line in text.split(separator: "\n") {
            let parts = line.split(separator: "\t", omittingEmptySubsequences: false).map(String.init)
            if parts.count >= 3, parts[2] != "taken away" { places[parts[2]] = URL(filePath: parts[1]) }
        }
    }

    /// What the command calls a game: its number at the launcher, or its program. `nil` for one that can have no app.
    public static func key(_ game: Game) -> String? {
        switch game.store {
        case .steam: return "steam:" + game.app
        case .epic where game.byLauncher: return "epic:" + (game.number.split(separator: ":").last.map(String.init) ?? game.number)
        default:
            guard let path = game.program ?? Stores.program(in: game.folder) else { return nil }
            return Files.real(game.folder.appending(path: path)).path
        }
    }

    /// Gives a game its app, also one whose app was taken away before.
    public static func make(_ key: String, _ framework: Framework) -> Bool { (try? Command.run(framework.command.path, ["apps", "add", key]).code) == 0 }
}
