// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only

import Foundation

/// How a game is started: which program, in which container, with which arguments.
public struct Start: Sendable, Equatable {
    public var program: URL
    /// `nil` is the container that the core has for this program.
    public var container: String?
    public var arguments: [String] = []

    /// A program of a launcher's: itself, or one of its games.
    public init(_ launcher: Launcher.Installed, arguments: [String] = []) {
        program = launcher.program
        container = launcher.container
        self.arguments = arguments
    }

    /// A game that isn't Steam's. One that a launcher in Mast installed is started by that launcher where it has a way for it. Any other
    /// is started itself, beside its launcher if that is in Mast. The core leaves the options `start` and `arguments` out for a
    /// program that a person names, so they are put in here. `nil` if there is no program to start.
    public init?(_ game: Game, choice: GameChoice, launchers: [Launcher.Installed]) {
        // The core knows the container and the arguments of each program of a folder that has several.
        if game.own?.shared != nil {
            guard let program = game.program.map({ game.folder.appending(path: $0) }), Files.isFile(program) else { return nil }
            self.init(program: program, container: nil, arguments: [])
            return
        }
        let launcher = launchers.first { $0.launcher == game.store }
        if let launcher, game.byLauncher, choice.start == nil, let own = launcher.launcher.startArguments(game.number) {
            self.init(launcher, arguments: own)
            return
        }
        guard let path = choice.start ?? game.program ?? Stores.program(in: game.folder), GameFiles.canStart(path) else { return nil }
        let program = game.folder.appending(path: path)
        guard Files.isFile(program) else { return nil }
        self.init(program: program, container: launcher?.container, arguments: choice.arguments.map(Self.words) ?? [])
    }
    public init(program: URL, container: String? = nil, arguments: [String]) { self.program = program; self.container = container; self.arguments = arguments }

    /// A line of arguments as Windows programs take it apart: at spaces, but not between quotes. Backslashes count only before a quote:
    /// two are one, and one that is left over makes the quote a letter. So `"D:\Mods\\" -x` is two words.
    public static func words(_ line: String) -> [String] {
        var words: [String] = [], word = "", open = false, any = false
        var rest = line[...]
        while let c = rest.popFirst() {
            if c == "\\" {
                var count = 1
                while rest.first == "\\" { rest.removeFirst(); count += 1 }
                let quote = rest.first == "\""
                word += String(repeating: "\\", count: quote ? count / 2 : count)
                if quote, count % 2 == 1 { word.append(rest.removeFirst()) }
                any = true
            } else if c == "\"" { open.toggle(); any = true } else if !open, c == " " || c == "\t" {
                if any { words.append(word); (word, any) = ("", false) }
            } else { word.append(c); any = true }
        }
        return any ? words + [word] : words
    }
}

/// Whether Steam runs in a container and somebody is signed in. A game that is asked for before that isn't started.
public struct SteamState: Sendable {
    public let steam: Launcher.Installed
    public init(_ steam: Launcher.Installed) { self.steam = steam }

    public var registry: URL { steam.root.appending(path: ".mast.registry") }

    public func runs() -> Bool {
        let folder = Files.real(steam.program.deletingLastPathComponent()).path + "/", program = Files.real(steam.program).path
        let root = Files.real(steam.root).path + "/"
        // A game that Steam started has Steam's arguments, and may still run when Steam doesn't.
        let known = folder.hasPrefix(root) ? "c:\\" + folder.dropFirst(root.count).replacingOccurrences(of: "/", with: "\\").lowercased() : nil
        return Hosts.running(in: steam.root, id: steam.container).contains { host in
            if let known, let runs = Hosts.program(of: host.id)?.lowercased() { return runs.hasPrefix(known) && !runs.hasPrefix(known + "steamapps\\") }
            if (host.files ?? []).contains(where: { $0.hasPrefix(folder) && !$0.hasPrefix(folder + "steamapps/") }) { return true }
            return Hosts.arguments(of: host.id).contains { $0.caseInsensitiveCompare(program) == .orderedSame }
        }
    }

    /// What runs in Steam's container: Steam, or any other program with a file open in it or started from it.
    public func use() -> SteamLibraries.Use {
        if runs() { return .steam }
        return Hosts.use(steam.root, id: steam.container) ? .other : .none
    }

    /// Quits Steam and what else runs in its container. It takes up to half a minute, so it isn't for the main thread.
    public func quit() -> Bool { Hosts.quit(in: steam.root, id: steam.container) }

    /// Steam writes the number of who is signed in to the registry, and 0 when nobody is. Only whether there is one is looked at. One that
    /// was there before `date` can be from a Steam that was stopped.
    public func isSignedIn(since date: Date? = nil) -> Bool { Files.data(registry, limit: 64 << 20).map { Self.isSignedIn($0, since: date) } ?? false }

    static func isSignedIn(_ hive: Data, since date: Date? = nil) -> Bool {
        // The registry's clock counts tenths of microseconds from 1601 on.
        let from = date.map { UInt64(max(0, ($0.timeIntervalSince1970 + 11_644_473_600) * 10_000_000)) } ?? 0
        var signedIn = false
        Registry.walk(hive) { record in
            guard record.name.caseInsensitiveCompare("ActiveUser") == .orderedSame, record.path.lowercased().hasSuffix("\\valve\\steam\\activeprocess") else { return }
            signedIn = record.kind == 2 && record.time >= from && record.text.map { $0 != "0" } ?? false
        }
        return signedIn
    }
}

extension Framework {
    /// The process for a start. The variables are the command's own, as `process(for:…)` says.
    public func process(for start: Start, settings: Preferences, places: Places, environment: [String: String] = ProcessInfo.processInfo.environment) -> Process {
        let process = process(for: start.program, settings: settings, places: places, container: start.container, environment: environment)
        process.arguments? += start.arguments
        return process
    }
}
