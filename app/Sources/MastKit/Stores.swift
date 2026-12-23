// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only

import Foundation

/// A Windows folder tree: one of Mast's containers, or a prefix of Wine's.
public struct WindowsRoot: Sendable {
    /// What its programs see as C:.
    public let c: URL
    let drives: @Sendable (String) -> URL?
    let keys: @Sendable ((String) -> Bool) -> [RegistryKey]

    /// One of Mast's.
    public init(container: URL) {
        let granted = Steam.drives(ofContainer: container)
        c = container
        drives = { Steam.macFolder($0, container: container, drives: granted) }
        keys = { Registry.hive(container.appending(path: ".mast.registry"), wanted: $0) }
    }

    /// One of Wine's: `drive_c`, `dosdevices` with a link for each drive, and `system.reg`.
    public init(prefix: URL) {
        let c = prefix.appending(path: "drive_c")
        self.c = c
        drives = { path in
            let parts = path.split(whereSeparator: { $0 == "\\" || $0 == "/" }).map(String.init)
            guard let drive = parts.first?.lowercased(), drive.count == 2, drive.last == ":", !parts.contains("..") else { return nil }
            let link = prefix.appending(path: "dosdevices").appending(path: drive)
            let base = drive == "c:" ? c : Files.isFolder(link) ? Files.real(link) : nil
            return base.map { parts.dropFirst().reduce($0) { $0.appending(path: $1) } }
        }
        keys = { Registry.text(prefix.appending(path: "system.reg"), wanted: $0) }
    }

    /// The Mac's place of a Windows path, or nil if its drive isn't there.
    public func mac(_ path: String) -> URL? { drives(path) }
}

/// A game that a store's launcher installed, or one without a launcher.
public struct StoreGame: Sendable, Equatable {
    public let store: Launcher?
    /// The store's own name for it, which its launcher starts it by.
    public let number: String
    public let name: String
    public let folder: URL
    /// The program to start, a path from the folder on, if the store says so.
    public let program: String?
}

public enum Stores {
    /// The games of all stores but Steam, by what their launchers wrote down.
    public static func games(in root: WindowsRoot) -> [StoreGame] {
        var games: [StoreGame] = [], seen = Set<String>()
        func add(_ store: Launcher, _ number: String, _ name: String?, _ folder: URL?, _ program: String? = nil) {
            guard let folder, Files.isFolder(folder) else { return }
            let real = Files.real(folder)
            // A Steam game can be in another store's list too, and a launcher in its own.
            guard !real.path.lowercased().contains("/steamapps/common/"), Launcher.program(of: store, in: root.c).map({ !$0.path.hasPrefix(folder.path + "/") }) ?? true,
                  seen.insert(real.path).inserted else { return }
            let name = name?.trimmingCharacters(in: .whitespaces) ?? ""
            games.append(StoreGame(store: store, number: number, name: name.isEmpty ? real.lastPathComponent : name, folder: real, program: program.flatMap { inside($0, real) }))
        }
        for item in epic(root) { add(.epic, item.number, item.name, item.folder, item.program) }
        let keys = root.keys { path in
            let path = path.lowercased()
            return path.contains("\\ubisoft\\launcher\\installs\\") || path.contains("\\uninstall\\") || path.contains("\\gog.com\\games\\")
                || path.contains("\\rockstar games\\") || path.contains("\\ea games\\")
        }
        func last(_ path: String) -> String { path.split(separator: "\\").last.map(String.init) ?? "" }
        var titles: [String: String] = [:]
        for key in keys { if let name = key["DisplayName"] { titles[last(key.path).lowercased()] = name } }
        for key in keys {
            let path = key.path.lowercased(), number = last(key.path)
            if path.contains("\\ubisoft\\launcher\\installs\\") {
                add(.ubisoft, number, titles["uplay install \(number)"], key["InstallDir"].flatMap(root.mac))
            } else if path.contains("\\gog.com\\games\\") {
                let folder = key["path"].flatMap(root.mac)
                add(.gog, number, key["gameName"], folder, key["exeFile"] ?? folder.flatMap { gog($0)?.program })
            } else if path.contains("\\ea games\\") {
                add(.ea, number, key["DisplayName"] ?? number, (key["Install Dir"] ?? key["InstallDir"]).flatMap(root.mac))
            } else if path.contains("\\uninstall\\") {
                let publisher = (key["Publisher"] ?? "").lowercased(), folder = key["InstallLocation"].flatMap(root.mac)
                if publisher.contains("blizzard") || publisher.contains("activision") {
                    let words = (key["UninstallString"] ?? "").split(whereSeparator: { $0 == " " || $0 == "\"" })
                    let number = words.first { $0.hasPrefix("--uid=") }.map { String($0.dropFirst(6)) } ?? number
                    if !["battle.net", "bna"].contains(number.lowercased()) { add(.battlenet, number, key["DisplayName"], folder) }
                } else if publisher.contains("rockstar games"), !isRockstars(key["DisplayName"] ?? number) {
                    add(.rockstar, number, key["DisplayName"], folder)
                }
            } else if path.contains("\\rockstar games\\"), !isRockstars(number) {
                add(.rockstar, number, number, key["InstallFolder"].flatMap(root.mac))
            }
        }
        return games.sorted { $0.name.localizedStandardCompare($1.name) == .orderedAscending }
    }

    private static func isRockstars(_ name: String) -> Bool { let name = name.lowercased(); return name.contains("launcher") || name.contains("social club") }

    /// Epic's list: a JSON file for each game.
    private static func epic(_ root: WindowsRoot) -> [(number: String, name: String?, folder: URL?, program: String?)] {
        let folder = root.c.appending(path: "ProgramData/Epic/EpicGamesLauncher/Data/Manifests")
        return Files.names(in: folder).filter { $0.lowercased().hasSuffix(".item") }.compactMap { file in
            guard let item = json(folder.appending(path: file)) as? [String: Any], let app = item["AppName"] as? String, let place = item["InstallLocation"] as? String else { return nil }
            // Neither one that is half installed nor what belongs to another game.
            if item["bIsIncompleteInstall"] as? Bool == true { return nil }
            if let main = item["MainGameAppName"] as? String, !main.isEmpty, main != app { return nil }
            let catalog = [item["CatalogNamespace"], item["CatalogItemId"]].compactMap { $0 as? String }.filter { !$0.isEmpty }
            return ((catalog.count == 2 ? catalog + [app] : [app]).joined(separator: ":"), item["DisplayName"] as? String, root.mac(place), item["LaunchExecutable"] as? String)
        }
    }

    /// GOG's file beside a game says its number, its name and what to start.
    static func gog(_ folder: URL) -> (number: String, name: String?, program: String?)? {
        for file in Files.names(in: folder) where file.lowercased().hasPrefix("goggame-") && file.lowercased().hasSuffix(".info") {
            guard let info = json(folder.appending(path: file)) as? [String: Any], let number = info["gameId"] as? String else { continue }
            if let main = info["rootGameId"] as? String, main != number { continue }
            let tasks = info["playTasks"] as? [[String: Any]] ?? []
            return (number, info["name"] as? String, (tasks.first { $0["isPrimary"] as? Bool == true } ?? tasks.first)?["path"] as? String)
        }
        return nil
    }

    static func json(_ url: URL, limit: Int = 4 << 20) -> Any? { Files.data(url, limit: limit).flatMap { try? JSONSerialization.jsonObject(with: $0) } }

    /// A program's path from the game's folder on, if it is there.
    static func inside(_ path: String, _ folder: URL) -> String? {
        let path = path.split(whereSeparator: { $0 == "\\" || $0 == "/" }).joined(separator: "/")
        return GameFiles.canStart(path) && path.lowercased().hasSuffix(".exe") && Files.isFile(folder.appending(path: path)) ? path : nil
    }

    /// What starts a game that nobody says a program for: the largest one that isn't a helper by its name.
    public static func program(in folder: URL) -> String? {
        let helpers = ["setup", "install", "unins", "crash", "report", "redist", "vcredist", "dxsetup", "dotnet", "easyanticheat", "battleye", "beservice", "helper", "updater", "webhelper", "cefprocess"]
        let all = GameFiles(in: folder).programs.filter { path in
            let path = path.lowercased()
            return GameFiles.canStart(path) && !helpers.contains { path.contains($0) }
        }
        func size(_ path: String) -> Int { (try? folder.appending(path: path).resourceValues(forKeys: [.fileSizeKey]).fileSize) ?? 0 }
        return all.map { ($0, size($0)) }.max { $0.1 < $1.1 }?.0
    }

    /// Programs that keep a game fair and refuse to run where they can't look into the system. By the names of what they install.
    public static func hasAntiCheat(_ folder: URL) -> Bool {
        let names = Files.names(in: folder), marks = ["easyanticheat", "battleye", "start_protected_game.exe", "eaanticheat", "vgk.sys", "xigncode", "gameguard"]
        func marked(_ names: [String]) -> Bool { names.contains { name in marks.contains { name.lowercased().hasPrefix($0) } } }
        return marked(names) || names.prefix(60).contains { marked(Files.names(in: folder.appending(path: $0))) }
    }
}
