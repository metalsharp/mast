// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only

import Foundation

/// Another app that runs Windows games with Wine, whose games Mast can take over. Its folders are only ever read.
public enum OldApp: Sendable, Hashable {
    case metalSharp, crossOver
    /// Any other prefix of Wine's, by the folder that the person chose.
    case folder(URL)

    /// Where the app has its data.
    func home(_ places: Places) -> URL {
        switch self {
        case .metalSharp: places.home.appending(path: ".metalsharp")
        case .crossOver: places.home.appending(path: "Library/Application Support/CrossOver/Bottles")
        case .folder(let url): url
        }
    }

    public enum Presence: Sendable, Equatable { case none, away(String), there(Int) }

    /// Whether the app has any prefixes. MetalSharp's folder can be a link to a drive that isn't connected.
    public func presence(_ places: Places) -> Presence {
        let home = home(places)
        if !Files.isFolder(home), let link = try? FileManager.default.destinationOfSymbolicLink(atPath: home.path) {
            let parts = link.split(separator: "/")
            return .away(parts.count > 1 && parts[0] == "Volumes" ? String(parts[1]) : link)
        }
        let count = prefixes(places).count
        return count == 0 ? .none : .there(count)
    }

    /// The prefixes: folders with a `drive_c`.
    func prefixes(_ places: Places) -> [URL] {
        let home = home(places)
        guard Files.isFolder(home) else { return [] }
        let real = Files.real(home)
        var all = [real] + Files.names(in: real).map { real.appending(path: $0) }
        if self == .metalSharp { all += Files.names(in: real.appending(path: "bottles")).map { real.appending(path: "bottles/\($0)/prefix") } }
        // A person can also point at `drive_c` itself.
        if case .folder = self, real.lastPathComponent == "drive_c" { all.append(real.deletingLastPathComponent()) }
        var seen = Set<String>()
        return all.filter { Files.isFolder($0.appending(path: "drive_c")) && seen.insert(Files.real($0).path).inserted }
    }
}

/// A game in another app.
public struct OldGame: Sendable, Equatable, Identifiable {
    public let name: String
    public let folder: URL
    public let size: Int64
    /// `nil` for a program without a store.
    public let store: Launcher?
    /// Steam's number, or the store's own name for it.
    public let number: String
    public let program: String?
    /// It lies in the old app's own folder. Mast must change nothing there, so only a copy can be played.
    public let inside: Bool
    public let hasAntiCheat: Bool
    /// The old app's settings for it as Mast's, if it has some, and the names of those that Mast has nothing for.
    public let choice: GameChoice?
    public let left: [String]
    /// Steam's file about it.
    var manifest: URL?
    public var id: String { folder.path }
    /// What its choice is kept under.
    public var key: String { store == .steam ? number : "\(store?.rawValue ?? "own")-\(number)" }
}

/// All that another app has: Steam's libraries, and the games of other stores or none.
public struct OldGames: Sendable, Equatable {
    public struct Library: Sendable, Equatable, Identifiable {
        public let folder: URL
        public let games: [OldGame]
        public let inside: Bool
        public var id: String { folder.path }
        public var size: Int64 { games.reduce(0) { $0 + $1.size } }
    }
    public var libraries: [Library] = []
    public var others: [OldGame] = []
    /// Where Windows programs of that app keep saves: the folders of its Windows users, and Steam's of saves.
    public var saves: [URL] = []
    public var isEmpty: Bool { libraries.allSatisfy(\.games.isEmpty) && others.isEmpty }
    public var all: [OldGame] { libraries.flatMap(\.games) + others }

    /// Looks through the app's folders. It opens Steam's lists of libraries and games, the stores' lists, the registry's keys about
    /// installed games and MetalSharp's settings, and never what is about accounts. It isn't for the main thread.
    public init(in app: OldApp, places: Places) {
        let home = Files.real(app.home(places)), prefixes = app.prefixes(places)
        let settings = app == .metalSharp ? MetalSharpSettings(home: home) : nil
        var seen = Set<String>()
        func isInside(_ folder: URL) -> Bool {
            ([home] + prefixes.map(Files.real)).contains { folder.path == $0.path || folder.path.hasPrefix($0.path + "/") }
        }
        func game(_ name: String, _ folder: URL, _ store: Launcher?, _ number: String, program: String? = nil, size: Int64? = nil, manifest: URL? = nil) -> OldGame {
            let (choice, left) = settings?.choice(store: store, number: number, folder: folder) ?? (nil, [])
            return OldGame(name: name, folder: folder, size: size ?? Self.size(folder), store: store, number: number, program: program, inside: isInside(folder),
                           hasAntiCheat: Stores.hasAntiCheat(folder), choice: choice, left: left, manifest: manifest)
        }
        for prefix in prefixes {
            let root = WindowsRoot(prefix: prefix)
            for install in Steam.installs {
                let steam = root.c.appending(path: install)
                guard Files.isFolder(steam) else { continue }
                if Files.isFolder(steam.appending(path: "userdata")) { saves.append(steam.appending(path: "userdata")) }
                let listed = ["steamapps/libraryfolders.vdf", "config/libraryfolders.vdf"].flatMap { Steam.folders(inList: steam.appending(path: $0)) }.compactMap(root.mac)
                for folder in [steam] + listed {
                    let real = Files.real(folder), steamapps = real.appending(path: "steamapps")
                    guard Files.isFolder(steamapps), seen.insert(real.path).inserted else { continue }
                    let games = Files.names(in: steamapps).filter { $0.hasPrefix("appmanifest_") && $0.hasSuffix(".acf") }.compactMap { file -> OldGame? in
                        let manifest = steamapps.appending(path: file)
                        guard let found = Steam.game(manifest: manifest, common: steamapps.appending(path: "common")), found.state == .installed else { return nil }
                        return game(found.name, found.folder, .steam, found.app, size: found.size, manifest: manifest)
                    }
                    libraries.append(Library(folder: real, games: games.sorted(by: Self.byName), inside: isInside(real)))
                }
            }
            for found in Stores.games(in: root) where seen.insert(found.folder.path).inserted {
                others.append(game(found.name, found.folder, found.store, found.number, program: found.program))
            }
            let users = root.c.appending(path: "users")
            if Files.isFolder(users) { saves.append(users) }
        }
        for found in settings?.programs(places) ?? [] where seen.insert(found.folder.path).inserted {
            others.append(game(found.name, found.folder, found.store, found.number, program: found.program))
        }
        others.sort(by: Self.byName)
        libraries.removeAll { $0.games.isEmpty }
    }

    private static func byName(_ a: OldGame, _ b: OldGame) -> Bool { a.name.localizedStandardCompare(b.name) == .orderedAscending }

    static func size(_ folder: URL) -> Int64 {
        guard let walk = FileManager.default.enumerator(at: folder, includingPropertiesForKeys: [.fileSizeKey, .isRegularFileKey]) else { return 0 }
        var size: Int64 = 0
        for case let url as URL in walk { if let v = try? url.resourceValues(forKeys: [.fileSizeKey, .isRegularFileKey]), v.isRegularFile == true { size += Int64(v.fileSize ?? 0) } }
        return size
    }
}

/// What MetalSharp keeps about each game, as Mast's choices: `config/game-tuning`, `config/game-executables` and `bottles`.
struct MetalSharpSettings {
    let home: URL

    /// MetalSharp's own names for the stores.
    private func provider(_ store: Launcher?) -> String {
        switch store { case .epic: "epic"; case .gog: "gog"; case nil: "windows"; case let store?: store.rawValue }
    }

    func choice(store: Launcher?, number: String, folder: URL) -> (GameChoice?, [String]) {
        // Epic's number has the catalog's names before the game's.
        let number = store == .epic ? number.split(separator: ":").last.map(String.init) ?? number : number
        guard !number.isEmpty, number.utf8.count <= 128, !number.hasPrefix("."), !number.contains("/") else { return (nil, []) }
        var choice = GameChoice(), left: [String] = []
        let provider = provider(store)
        if store == .steam, let bottle = Stores.json(home.appending(path: "bottles/steam_\(number)/bottle.json")) as? [String: Any], let lane = bottle["preferred_pipeline"] as? String {
            choice.engine = Self.engine(lane)
        } else if store != .steam {
            // The others' folders have a number of MetalSharp's own in their names, and the game's folder in the file.
            for name in Files.names(in: home.appending(path: "bottles")) where name.hasPrefix(provider) {
                guard let bottle = Stores.json(home.appending(path: "bottles/\(name)/bottle.json")) as? [String: Any], let place = bottle["game_install_path"] as? String,
                      Files.real(URL(filePath: place)).path == folder.path, let lane = bottle["preferred_pipeline"] as? String else { continue }
                choice.engine = Self.engine(lane)
            }
        }
        if let data = Files.data(home.appending(path: "config/game-executables/\(provider)/\(number).txt"), limit: 4096) {
            let path = Files.real(URL(filePath: String(decoding: data, as: UTF8.self).trimmingCharacters(in: .whitespacesAndNewlines))).path
            if path.hasPrefix(folder.path + "/") { choice.start = Stores.inside(String(path.dropFirst(folder.path.count + 1)), folder) }
        }
        if let own = Stores.json(home.appending(path: "config/game-tuning/\(provider)/\(number).json")) as? [String: Any] { left = Self.read(own, into: &choice) }
        return (choice.isEmpty ? nil : choice, left)
    }

    static func engine(_ lane: String) -> Engine? {
        switch lane.lowercased() {
        case "dxmt", "dxmt_32", "m10", "m11", "m10_32", "m11_32", "metalvr": .mullion
        case "d3dmetal", "d3dmetal_native", "m13", "gptk", "steam_d3dmetal": .d3dMetal
        case "vkd3d", "vkd3d_proton", "dxvk", "dxvk_32", "d3d9", "d3d9_32", "m9", "m12", "d3d12", "dx12": .dxvk
        default: nil
        }
    }

    /// Gives the names of what Mast has nothing for.
    static func read(_ own: [String: Any], into choice: inout GameChoice) -> [String] {
        var left: [String] = []
        for entry in own["env"] as? [String] ?? [] where !choice.more.add(entry) { left.append(String(entry.prefix { $0 != "=" })) }
        if let text = own["dllOverrides"] as? String, !text.isEmpty {
            // One by one, as Mast keeps some DLLs to itself.
            for part in text.split(separator: ";") {
                if let orders = Overrides.typed(String(part)) { choice.overrides.merge(orders) { _, new in new } } else { left.append(String(part)) }
            }
        }
        if let text = own["launchArgs"] as? String { choice.arguments = GameChoice.arguments(text) }
        let versions: [String: Options.Windows] = ["winxp": .xp, "winxp64": .xp, "vista": .vista, "win7": .w7, "win8": .w8, "win81": .w81, "win10": .w10, "win11": .w11]
        choice.more.options.windows = (own["windowsVersion"] as? String).flatMap { versions[$0] }
        if let cores = own["cpuCores"] as? Int, (1...64).contains(cores) { choice.more.options.cores = cores }
        if own["lowPriority"] as? Bool == true { choice.more.options.low = true }
        switch own["retina"] as? String { case "on": choice.more.options.retina = .yes; case "off": choice.more.options.retina = .no; default: break }
        if let shape = own["aspectRatio"] as? String, shape != "default", !shape.isEmpty { left.append(shape) }
        if own["openglRenderer"] as? String == "zink" { left.append("Zink") }
        if own["vulkanRenderer"] as? String == "kosmickrisp" { left.append("KosmicKrisp") }
        if own["eac"] as? Bool == true { left.append("EAC") }
        return left
    }

    /// Programs that the person added to MetalSharp, and GOG's games, which it installs itself.
    func programs(_ places: Places) -> [StoreGame] {
        var games: [StoreGame] = []
        for item in Stores.json(home.appending(path: "sharp-library/library.json")) as? [[String: Any]] ?? [] {
            guard let id = item["id"] as? String, let name = item["name"] as? String, let program = path(item["exe_path"], places), Files.isFile(program) else { continue }
            var folder = Files.real(program.deletingLastPathComponent())
            if let named = path(item["install_dir"], places), Files.isFolder(named), Files.real(program).path.hasPrefix(Files.real(named).path + "/") { folder = Files.real(named) }
            // A program that lies among others, as in Downloads, isn't a folder to take over.
            guard folder.path != Files.real(places.home).path, !["Downloads", "Desktop", "Documents", "drive_c"].contains(folder.lastPathComponent) else { continue }
            games.append(StoreGame(store: nil, number: id, name: name, folder: folder, program: Stores.inside(String(Files.real(program).path.dropFirst(folder.path.count + 1)), folder)))
        }
        var shelves = [places.home.appending(path: "Games/MetalSharp GOG Games")]
        let locations = Stores.json(home.appending(path: "config/library-locations.json")) as? [String: Any]
        if let place = path((locations?["gog"] as? [String: Any])?["path"], places) { shelves.append(place) }
        for shelf in shelves {
            for name in Files.names(in: shelf) {
                let folder = Files.real(shelf.appending(path: name))
                guard Files.isFolder(folder), let info = Stores.gog(folder) else { continue }
                games.append(StoreGame(store: .gog, number: info.number, name: info.name ?? name, folder: folder, program: info.program.flatMap { Stores.inside($0, folder) }))
            }
        }
        return games
    }
    private func path(_ value: Any?, _ places: Places) -> URL? {
        guard let text = value as? String, !text.isEmpty else { return nil }
        if text.hasPrefix("~/") { return places.home.appending(path: String(text.dropFirst(2))) }
        return text.hasPrefix("/") ? URL(filePath: text) : nil
    }
}
