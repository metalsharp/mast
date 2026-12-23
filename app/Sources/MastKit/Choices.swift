// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only

import Foundation

/// `choices.conf`, which the core reads when a game starts: see app/CORE.md.
public enum Choices {
    public static let hud = "MTL_HUD_ENABLED"
    public static let rayTracing = "MVK_CONFIG_ENABLE_EXPERIMENTAL_RAY_TRACING"

    public static func file(for settings: Preferences) -> LineFile {
        var lines = [LineFile.Line("choices", "1")]
        for library in settings.knownLibraries where canName(library) { lines.append(.init("library", library + "/steamapps/common")) }
        lines.append(.init("game"))
        lines.append(.init("bridges", settings.engine.bridges))
        lines.append(.init("set", "\(hud)=\(settings.metalHUD ? 1 : 0)"))
        lines.append(.init("set", "\(rayTracing)=\(settings.rayTracing ? 1 : 0)"))
        for (_, choice) in settings.games.sorted(by: { $0.key < $1.key }) {
            guard !choice.isEmpty, let folder = choice.folder, canName(folder) else { continue }
            lines.append(.init("game", folder))
            if let engine = choice.engine { lines.append(.init("bridges", engine.bridges)) }
            if let on = choice.metalHUD { lines.append(.init("set", "\(hud)=\(on ? 1 : 0)")) }
            if let on = choice.rayTracing { lines.append(.init("set", "\(rayTracing)=\(on ? 1 : 0)")) }
        }
        return LineFile(lines)
    }

    static func canName(_ path: String) -> Bool { path.hasPrefix("/") && path != "/" && LineFile.canHold(path) }

    /// Writes the file if it says something else by now.
    public static func write(_ settings: Preferences, to places: Places) throws {
        try Files.write(Data(file(for: settings).text.utf8), to: places.choices)
    }

    /// The same choice as an environment, for a program that the app itself starts.
    public static func environment(for settings: Preferences) -> [String: String] {
        ["MAST_BRIDGES": settings.engine.bridges, hud: settings.metalHUD ? "1" : "0", rayTracing: settings.rayTracing ? "1" : "0"]
    }

    /// Takes what was found into the settings: where each game with a choice is, and which libraries there are. A library whose drive
    /// is away stays known. One whose drive is there and which is gone doesn't.
    public static func remember(_ libraries: [SteamLibrary], in settings: inout Preferences, volumes: URL) {
        for library in libraries {
            for game in library.games where settings.games[game.app] != nil { settings.games[game.app]?.folder = game.folder.path }
        }
        let now = libraries.map(\.folder.path)
        let away = settings.knownLibraries.filter { path in !now.contains(path) && isAway(path, volumes: volumes) }
        settings.knownLibraries = (now + away).sorted()
    }

    static func isAway(_ path: String, volumes: URL) -> Bool {
        let start = volumes.path + "/"
        guard path.hasPrefix(start), let name = path.dropFirst(start.count).split(separator: "/").first else { return false }
        return !Files.isFolder(volumes.appending(path: String(name)))
    }
}

/// `last-game.conf`, which the core writes when a game's engine has loaded.
public struct LastGame: Sendable, Equatable {
    public let program: String
    public let started: Date?
    public let asked: String?
    public let got: String?
    public let problems: [String]

    public init?(_ url: URL) {
        guard let file = LineFile(contentsOf: url), file.first("last-game") == "1", let program = file.first("program") else { return nil }
        self.program = program
        started = file.first("started").flatMap { Double($0) }.map { Date(timeIntervalSince1970: $0) }
        asked = file.first("asked")
        got = file.first("got")
        problems = file.all("problem")
    }
}
