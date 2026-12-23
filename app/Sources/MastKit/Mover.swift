// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only

import Darwin
import Foundation

/// Takes games over from another app. A game that lies outside that app's folder is used where it is. One inside gets copied, on the same
/// disk: on APFS the copy shares its blocks with the old one, so it takes no time and no room until one of them changes. Nothing old is
/// changed, moved or deleted.
public struct Mover: Sendable {
    public enum Problem: Error, Equatable { case noRoom(Int64), there(String), steamRuns, noSteam, cancelled, failed(String) }

    public let places: Places
    /// The Steam in Mast, if there is one.
    public let steam: Launcher.Installed?
    public init(places: Places, steam: Launcher.Installed?) { self.places = places; self.steam = steam }

    /// The folder that a game would be copied to, and Steam's library that it would be in.
    public struct Target: Sendable, Equatable {
        public let folder: URL
        public let library: URL?
        /// The copy shares the old one's blocks.
        public let isClone: Bool
    }

    /// `nil` for a Steam game if there is no Steam in Mast.
    public func target(for game: OldGame) -> Target? {
        let disk = Self.disk(game.folder), name = game.folder.lastPathComponent
        let clones = (try? game.folder.resourceValues(forKeys: [.volumeSupportsFileCloningKey]).volumeSupportsFileCloning) ?? false
        if game.store == .steam {
            guard let steam else { return nil }
            let own = steam.program.deletingLastPathComponent()
            let library = Self.disk(own) == disk ? own : disk.appending(path: "Mast Games/SteamLibrary")
            return Target(folder: library.appending(path: "steamapps/common").appending(path: name), library: library, isClone: clones)
        }
        let shelf = Self.disk(places.support) == disk ? places.games : disk.appending(path: "Mast Games")
        return Target(folder: shelf.appending(path: name), library: nil, isClone: clones)
    }

    /// The root of the disk that a place is on, also of one that isn't there yet.
    static func disk(_ url: URL) -> URL {
        var url = Files.real(url)
        while !FileManager.default.fileExists(atPath: url.path), url.path != "/" { url = url.deletingLastPathComponent() }
        var info = statfs()
        guard statfs(url.path, &info) == 0 else { return URL(filePath: "/") }
        let mount = withUnsafeBytes(of: &info.f_mntonname) { String(decoding: $0.prefix { $0 != 0 }, as: UTF8.self) }
        // The Mac's own disk has the person's files on a second volume, which shows as one with the first.
        return URL(filePath: mount == "/System/Volumes/Data" ? "/" : mount)
    }

    /// Copies one game, and gives its new place. `done` hears of the share that is copied and says whether to go on.
    public func copy(_ game: OldGame, steamRuns: Bool, done: (Double) -> Bool) throws(Problem) -> Target {
        guard let target = target(for: game) else { throw .noSteam }
        if game.store == .steam, steamRuns { throw .steamRuns }
        let manager = FileManager.default, parent = target.folder.deletingLastPathComponent()
        guard !manager.fileExists(atPath: target.folder.path) else { throw .there(target.folder.path) }
        if !target.isClone {
            let free = (try? Self.disk(parent).resourceValues(forKeys: [.volumeAvailableCapacityForImportantUsageKey]).volumeAvailableCapacityForImportantUsage) ?? 0
            let free2 = free > 0 ? free : Int64((try? Self.disk(parent).resourceValues(forKeys: [.volumeAvailableCapacityKey]).volumeAvailableCapacity) ?? 0)
            // Some room stays free.
            if free2 < game.size + 1 << 30 { throw .noRoom(game.size + 1 << 30 - free2) }
        }
        // Half copies of the app's own, from a time when it was closed in the middle.
        for name in (try? manager.contentsOfDirectory(atPath: parent.path)) ?? [] where name.hasPrefix(".mast-") && UUID(uuidString: String(name.dropFirst(6))) != nil {
            try? manager.removeItem(at: parent.appending(path: name))
        }
        // Whoever looks sees no half game: it gets its name when it is whole.
        let half = parent.appending(path: ".mast-\(UUID().uuidString)")
        do {
            if let library = target.library, library.path != steam?.program.deletingLastPathComponent().path { try SteamLibraries.make(at: library) }
            try manager.createDirectory(at: half, withIntermediateDirectories: true)
            guard try Self.copy(game.folder, to: half, size: game.size, done: done) else {
                try? manager.removeItem(at: half)
                throw Problem.cancelled
            }
            try Files.exchange(half, with: target.folder)
            if let manifest = game.manifest, let library = target.library {
                try Files.write(Data(Self.manifest(manifest).utf8), to: library.appending(path: "steamapps").appending(path: manifest.lastPathComponent))
            }
            return target
        } catch {
            try? manager.removeItem(at: half)
            throw error as? Problem ?? .failed(error.localizedDescription)
        }
    }

    /// Steam's file about a game without the number of the account that installed it, which is no business of the new Steam's.
    static func manifest(_ url: URL) throws -> String {
        guard let data = Files.data(url, limit: 4 << 20), let text = String(data: data, encoding: .utf8), (try? VDF.parse(text)) != nil else { throw CocoaError(.fileReadCorruptFile) }
        return text.replacing(#/("LastOwner"\s+")\d+(")/#.ignoresCase()) { "\($0.output.1)0\($0.output.2)" }
    }

    /// Links are left out, as they lead back to the old folder or anywhere else, and so is MetalSharp's own folder in a game.
    static func copy(_ from: URL, to: URL, size: Int64, done: (Double) -> Bool) throws -> Bool {
        let from = Files.real(from), start = from.path.count + 1, manager = FileManager.default
        var failure: (any Error)?, copied: Int64 = 0, told = -1.0
        guard let walk = manager.enumerator(at: from, includingPropertiesForKeys: [.isDirectoryKey, .isRegularFileKey, .fileSizeKey], options: [], errorHandler: { _, error in failure = error; return false }) else { throw CocoaError(.fileReadUnknown) }
        for case let url as URL in walk {
            if url.lastPathComponent == ".metalsharp" { walk.skipDescendants(); continue }
            let new = to.appending(path: String(url.path.dropFirst(start))), kind = try url.resourceValues(forKeys: [.isDirectoryKey, .isRegularFileKey, .fileSizeKey])
            if kind.isDirectory == true { try manager.createDirectory(at: new, withIntermediateDirectories: false) } else if kind.isRegularFile == true {
                guard copyfile(url.path, new.path, nil, copyfile_flags_t(COPYFILE_ALL | COPYFILE_CLONE | COPYFILE_NOFOLLOW | COPYFILE_EXCL)) == 0 else { throw POSIXError(POSIXErrorCode(rawValue: errno) ?? .EIO) }
                copied += Int64(kind.fileSize ?? 0)
            }
            let share = size > 0 ? min(Double(copied) / Double(size), 1) : 0
            if share - told >= 0.005 || told < 0 { told = share; if !done(share) { return false } }
        }
        if let failure { throw failure }
        return done(1)
    }
}
