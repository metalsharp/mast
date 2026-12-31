// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only

import Foundation

/// `choices.conf`, which the core reads when a game starts: see app/CORE.md.
public enum Choices {
    public static let hud = "MTL_HUD_ENABLED"
    public static let rayTracing = "MVK_CONFIG_ENABLE_EXPERIMENTAL_RAY_TRACING"

    /// `linux` is the folder of a Linux system, for the games whose Linux mode is on but which have only a version for Windows.
    public static func file(for settings: Preferences, logs: URL, linux: URL? = nil) -> LineFile {
        var lines = [LineFile.Line("choices", "1")]
        if !settings.makesApps { lines.append(.init("apps", "off")) }
        for library in settings.knownLibraries where canName(library) { lines.append(.init("library", library + "/steamapps/common")) }
        func set(_ all: [String: String]) { for (name, value) in all.sorted(by: { $0.key < $1.key }) { lines.append(.init("set", "\(name)=\(value)")) } }
        // A program's own variables, and those that are taken from it. The engines' are `set` and `unset`.
        func own(_ more: More, over general: More = More()) {
            for name in more.without where !More.isEngines(name) { lines.append(.init("without", name)) }
            for (name, value) in more.variables.sorted(by: { $0.key < $1.key }) where !More.isEngines(name) && general.variables[name] != value {
                lines.append(.init("variable", "\(name)=\(value)"))
            }
        }
        let general = variables(settings, nil, logs: logs)
        lines.append(.init("game"))
        lines.append(.init("bridges", settings.engine.bridges))
        if !settings.rules { lines.append(.init("rules", "off")) }
        set(general)
        own(settings.more)
        lines += settings.more.options.lines()
        for (_, choice) in settings.games.sorted(by: { $0.key < $1.key }) {
            guard !choice.isEmpty, let folder = choice.folder, canName(folder) else { continue }
            lines.append(.init("game", folder))
            if let engine = choice.engine { lines.append(.init("bridges", engine.bridges)) }
            if let rules = choice.rules { lines.append(.init("rules", rules ? "on" : "off")) }
            // Only what is other than for all games: this file is written anew whenever something is chosen.
            let mine = variables(settings, choice, logs: logs)
            set(mine.filter { general[$0.key] != $0.value })
            for name in general.keys.sorted() where mine[name] == nil { lines.append(.init("unset", name)) }
            own(choice.more, over: settings.more)
            lines += choice.more.options.lines(over: settings.more.options)
            for (name, order) in choice.overrides.sorted(by: { $0.key < $1.key }) { lines.append(.init("override", "\(name)=\(order.rawValue)")) }
            if let arguments = choice.arguments { lines.append(.init("arguments", arguments)) }
            if let start = choice.start { lines.append(.init("start", start)) }
            if choice.linux == true, let linux, canName(linux.path) { lines.append(.init("linux", linux.path)) }
        }
        if let next = settings.next {
            lines.append(.init("next", String(next.number)))
            if let engine = next.engine { lines.append(.init("bridges", engine.bridges)) }
            let folder = Logs.folder(next.number, in: logs).path
            if let watch = next.watch, canName(folder) {
                lines.append(.init("logs", folder))
                if let list = watch.list { lines.append(.init("trace", list)) }
                if watch.engine { lines.append(.init("detail", "yes")) }
            }
        }
        return LineFile(lines)
    }

    /// The variables of all games, or of one.
    static func variables(_ settings: Preferences, _ choice: GameChoice?, logs: URL) -> [String: String] {
        let more = choice?.more.over(settings.more) ?? settings.more
        let switches = [hud: choice?.metalHUD ?? settings.metalHUD, rayTracing: choice?.rayTracing ?? settings.rayTracing].mapValues { $0 ? "1" : "0" }
        // What a runtime for headsets needs of Mullion: textures that programs share.
        let vr = settings.vr.on ? ["MULLION_METALVR": "1"] : [:]
        // A variable that the person typed says more than a switch.
        return more.environment(logs: logs).merging(switches.merging(vr) { a, _ in a }) { typed, _ in typed }.filter { !more.without.contains($0.key) }
    }

    static func canName(_ path: String) -> Bool { path.hasPrefix("/") && path != "/" && LineFile.canHold(path) }

    /// Writes the file if it says something else by now.
    /// `runsLinux` is whether the framework in use has the Linux engine.
    public static func write(_ settings: Preferences, to places: Places, runsLinux: Bool = false) throws {
        try Files.write(Data(file(for: settings, logs: places.logs, linux: runsLinux ? places.linuxSystem : nil).text.utf8), to: places.choices)
    }

    /// The same choice as an environment, for a program that the app itself starts: the next game's, that of the game whose folder it is
    /// in, or that of all games.
    public static func environment(for settings: Preferences, program: URL, logs: URL) -> [String: String] {
        let path = Files.real(program).path
        let own = settings.games.values.filter { choice in choice.folder.map { path.hasPrefix(Files.real(URL(filePath: $0)).path + "/") } ?? false }
            .max { ($0.folder?.count ?? 0) < ($1.folder?.count ?? 0) }
        let engine = settings.next?.engine ?? own?.engine ?? settings.engine
        return variables(settings, own, logs: logs).merging(["MAST_BRIDGES": engine.bridges]) { _, bridges in bridges }
    }

    /// The number of the choice for one game that a game has had, by the core's `next-used.conf`.
    public static func used(_ url: URL) -> Int64? {
        guard let file = LineFile(contentsOf: url), file.first("next-used") == "1" else { return nil }
        return file.first("number").flatMap { Int64($0) }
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

    /// Whether what should be at a path is on a drive that isn't there.
    public static func isAway(_ path: String, volumes: URL) -> Bool {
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
