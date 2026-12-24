// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only

import Foundation

public struct Game: Sendable, Identifiable, Equatable {
    public enum State: Sendable, Equatable { case installed, updating, missing }
    /// Steam's number of the game, which stays the same when the game moves to another library. For any other game a name of the app's.
    public let app: String
    public let name: String
    public let folder: URL
    public let size: Int64
    public let state: State
    /// Whose it is; `nil` for a game without a store.
    public var store: Launcher? = .steam
    /// The store's own name for it, and the program to start, a path from the folder on. Both are for games that aren't Steam's.
    public var number = ""
    public var program: String?
    /// A launcher in Mast installed it, so that launcher knows it.
    public var byLauncher = false
    public var id: String { folder.path }
    public var isSteams: Bool { store == .steam }
}

extension Game {
    /// One that a launcher in one of Mast's containers installed.
    public init(_ game: StoreGame) {
        self.init(app: "\(game.store?.rawValue ?? "own")-\(game.number)", name: game.name, folder: game.folder, size: 0, state: .installed,
                  store: game.store, number: game.number, program: game.program, byLauncher: true)
    }
    /// One that the person added or took over.
    public init(_ own: OwnGame) {
        let folder = URL(filePath: own.folder)
        self.init(app: own.id, name: own.name, folder: folder, size: 0, state: Files.isFolder(folder) ? .installed : .missing, store: own.store, number: own.number, program: own.program)
    }
}

public struct SteamLibrary: Sendable, Identifiable, Equatable {
    /// The folder that has `steamapps` in it.
    public let folder: URL
    public let games: [Game]
    public let onOtherDrive: Bool
    public var id: String { folder.path }
    public var steamapps: URL { folder.appending(path: "steamapps") }
    public var common: URL { folder.appending(path: "steamapps/common") }
}

/// Finds Steam's libraries and what is installed in them, by Steam's own files. It reads only `libraryfolders.vdf` and
/// `appmanifest_*.acf`, and of those only a game's number, name, folder, size and state.
public struct Steam: Sendable {
    public let places: Places
    /// Libraries that the person named.
    public let added: [URL]

    public init(places: Places, added: [URL] = []) { self.places = places; self.added = added }

    /// Not games: what Steam installs for others to use.
    static let tools: Set<String> = ["228980", "1070560", "1391110", "1628350", "1493710", "2180100", "250820"]
    static let installs = ["Program Files (x86)/Steam", "Program Files/Steam", "Steam"]

    public struct Found: Sendable, Equatable {
        public var libraries: [SteamLibrary] = []
        /// The folders whose changes can change this answer.
        public var watched: [URL] = []
        /// Where Steam itself is installed, whose cache has the games' pictures.
        public var installs: [URL] = []
        /// The libraries that Steam's own list has. Others are on a drive or were added in the app.
        public var known: Set<String> = []
        /// The launchers in Mast, and the games that those but Steam have installed.
        public var launchers: [Launcher.Installed] = []
        public var others: [Game] = []
        public init() {}
    }

    public func find() -> Found {
        var found = Found(), seen = Set<String>()
        func add(_ folder: URL, always: Bool = false) {
            let real = Files.real(folder)
            guard Files.isFolder(real.appending(path: "steamapps")), !seen.contains(real.path) else { return }
            guard let library = library(at: real, always: always) else { return }
            seen.insert(real.path)
            found.libraries.append(library)
            found.watched.append(library.steamapps)
        }
        for container in Files.names(in: places.containers) {
            let root = places.containers.appending(path: container)
            for install in Self.installs {
                let steam = root.appending(path: install)
                guard Files.isFolder(steam) else { continue }
                add(steam, always: true)
                found.watched.append(steam)
                found.installs.append(steam)
                let drives = Self.drives(ofContainer: root)
                for list in ["steamapps/libraryfolders.vdf", "config/libraryfolders.vdf"] {
                    for path in Self.folders(inList: steam.appending(path: list)) {
                        if let folder = Self.macFolder(path, container: root, drives: drives) { add(folder, always: true) }
                    }
                }
            }
        }
        found.known = seen
        for folder in added { add(folder, always: true) }
        for folder in onDrives() { add(folder) }
        if Files.isFolder(places.containers) { found.watched.append(places.containers) }
        found.launchers = Launcher.installed(in: places)
        for root in Set(found.launchers.filter { $0.launcher != .steam }.map(\.root)).sorted(by: { $0.path < $1.path }) {
            found.others += Stores.games(in: WindowsRoot(container: root)).map(Game.init)
        }
        return found
    }

    /// Where a library usually is on a drive: at most two folders down, so that no drive is searched through.
    func onDrives() -> [URL] {
        Files.names(in: places.volumes).flatMap { name -> [URL] in
            let drive = places.volumes.appending(path: name)
            if Files.real(drive).path == "/" { return [] }
            return ["", "SteamLibrary", "Steam", "Games/SteamLibrary", "Games/Steam"].map { $0.isEmpty ? drive : drive.appending(path: $0) }
        }
    }

    /// A folder that a person picked: the library itself, its `steamapps`, or the folder around it. `nil` if there is none.
    public static func libraryFolder(from picked: URL) -> URL? {
        if picked.lastPathComponent.caseInsensitiveCompare("steamapps") == .orderedSame { return picked.deletingLastPathComponent() }
        for inside in ["", "SteamLibrary", "Steam"] {
            let folder = inside.isEmpty ? picked : picked.appending(path: inside)
            if Files.isFolder(folder.appending(path: "steamapps")) { return folder }
        }
        return nil
    }

    /// The Windows paths in a `libraryfolders.vdf`, of the newer form with a block for each and of the older one.
    public static func folders(inList url: URL) -> [String] {
        guard let root = VDF.read(url)?["libraryfolders"] else { return [] }
        return root.entries.compactMap { entry in
            guard Int(entry.name) != nil else { return nil }
            return entry.value["path"]?.string ?? entry.value.string
        }
    }

    public struct Drive: Sendable, Equatable {
        public let folder: URL
        /// The folder shows under its own name on the drive, as `F:\SteamLibrary`.
        public let named: Bool
        /// Its letter is a small one in the list.
        public var readOnly = false
    }

    /// A container's `.mast.grants`: a letter, one tab or two, and the Mac's path. Two mean that the folder has its name on the drive.
    public static func drives(ofContainer root: URL) -> [Character: Drive] {
        guard let data = Files.data(root.appending(path: ".mast.grants"), limit: 1 << 20) else { return [:] }
        var drives: [Character: Drive] = [:]
        for line in String(decoding: data, as: UTF8.self).split(separator: "\n") {
            let parts = line.split(separator: "\t", maxSplits: 2, omittingEmptySubsequences: false)
            guard parts.count >= 2, parts[0].count == 1, let letter = parts[0].uppercased().first else { continue }
            let named = parts[1].isEmpty && parts.count == 3
            let path = named ? parts[2] : line[line.index(line.startIndex, offsetBy: 2)...]
            if path.hasPrefix("/"), drives[letter] == nil { drives[letter] = Drive(folder: URL(filePath: String(path)), named: named, readOnly: parts[0].first?.isLowercase == true) }
        }
        return drives
    }

    public static func macFolder(_ path: String, container: URL, drives: [Character: Drive]) -> URL? {
        if path.hasPrefix("/") { return URL(filePath: path) }
        let parts = path.split(whereSeparator: { $0 == "\\" || $0 == "/" }).map(String.init)
        guard let drive = parts.first, drive.count == 2, drive.last == ":", let letter = drive.uppercased().first else { return nil }
        var rest = Array(parts.dropFirst())
        guard !rest.contains("..") else { return nil }
        let base: URL
        if letter == "C" {
            base = container
        } else if let granted = drives[letter] {
            base = granted.folder
            if granted.named {
                guard let first = rest.first, first.caseInsensitiveCompare(base.lastPathComponent) == .orderedSame else { return nil }
                rest.removeFirst()
            }
        } else {
            return nil
        }
        return rest.reduce(base) { $0.appending(path: $1) }
    }

    func library(at folder: URL, always: Bool) -> SteamLibrary? {
        let steamapps = folder.appending(path: "steamapps")
        let names = Files.names(in: steamapps)
        var games: [Game] = [], seen = Set<String>()
        for name in names where name.hasPrefix("appmanifest_") && name.hasSuffix(".acf") {
            if let game = Self.game(manifest: steamapps.appending(path: name), common: steamapps.appending(path: "common")),
               seen.insert(game.app).inserted { games.append(game) }
        }
        let marked = Files.isFile(folder.appending(path: "libraryfolder.vdf")) || names.contains("libraryfolders.vdf")
        guard always || marked || !games.isEmpty else { return nil }
        games.sort { $0.name.localizedStandardCompare($1.name) == .orderedAscending }
        let other = folder.path.hasPrefix(places.volumes.path + "/")
        return SteamLibrary(folder: folder, games: games, onOtherDrive: other)
    }

    public static func game(manifest: URL, common: URL) -> Game? {
        guard let state = VDF.read(manifest)?["AppState"], let app = state["appid"]?.string, UInt32(app) != nil, !tools.contains(app),
              let folder = state["installdir"]?.string, !folder.isEmpty, !folder.contains("/"), !folder.contains("\\"), folder != "..", folder != "."
        else { return nil }
        let place = common.appending(path: folder)
        let flags = state["StateFlags"]?.string.flatMap { Int($0) } ?? 0
        // 4 alone is a game that is whole. Any other bit is an update, a move or a repair that isn't done.
        let how: Game.State = !Files.isFolder(place) ? .missing : flags == 4 ? .installed : .updating
        let name = state["name"]?.string ?? ""
        return Game(app: app, name: name.isEmpty ? folder : name, folder: place, size: state["SizeOnDisk"]?.string.flatMap { Int64($0) } ?? 0, state: how)
    }
}
