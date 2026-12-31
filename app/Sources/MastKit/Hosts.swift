// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only

import AppKit
import CoreGraphics
import Darwin
import Foundation

/// The processes that run Windows programs now. Asked for when a person wants something of them, and while something starts.
public enum Hosts {
    public struct Host: Sendable, Equatable {
        public let id: pid_t
        /// It is the one for games, see `image::is_game`.
        public let game: Bool
        /// The files that it has open, or nil if macOS doesn't say.
        public let files: [String]?
        public init(id: pid_t, game: Bool, files: [String]?) { self.id = id; self.game = game; self.files = files }
    }

    /// Which program one runs isn't in its arguments: a process that a program starts has those of the first. So it is told by the
    /// caches that it has open.
    public static func running() -> [Host] {
        var ids = [pid_t](repeating: 0, count: 8192)
        let count = Int(proc_listallpids(&ids, Int32(ids.count * MemoryLayout<pid_t>.size)))
        return ids.prefix(max(count, 0)).filter { $0 > 0 }.compactMap { id in
            guard let path = path(of: id), path.contains("/Helpers/mast-host") else { return nil }
            return Host(id: id, game: path.contains("/mast-host-game.app/") || path.contains("/mast-host-own-game.app/"), files: files(of: id))
        }
    }

    /// The windows of Windows and Linux programs that are on the screen, by their numbers. What is in them isn't asked for, so macOS asks nobody.
    public static func windows() -> Set<Int> {
        let ids = Set(Processes.all().filter { id in path(of: id).map { $0.contains("/Helpers/mast-host") || $0.contains("/Helpers/mast-desktop") } ?? false })
        guard !ids.isEmpty, let all = CGWindowListCopyWindowInfo([.optionOnScreenOnly, .excludeDesktopElements], kCGNullWindowID) as? [[CFString: Any]] else { return [] }
        return Set(all.compactMap { window in
            guard let owner = window[kCGWindowOwnerPID] as? pid_t, ids.contains(owner), let number = window[kCGWindowNumber] as? Int,
                  let bounds = (window[kCGWindowBounds] as? NSDictionary).flatMap({ CGRect(dictionaryRepresentation: $0) }), bounds.width >= 64, bounds.height >= 64 else { return nil }
            return number
        })
    }

    /// Whether a program runs in a container: one with a file open in it, or started from it.
    static func use(_ container: URL, id: String) -> Bool { !running(in: container, id: id).isEmpty }

    static func running(in container: URL, id: String) -> [Host] {
        let root = Files.real(container).path + "/"
        return running().filter { host in
            // Where macOS doesn't say what a process has open, it may be this container's.
            guard let files = host.files else { return true }
            return files.contains { $0.hasPrefix(root) } || arguments(of: host.id).contains { $0.hasPrefix(root) || $0 == id }
        }
    }

    /// The path in Windows of the program that a process runs, from the record that each keeps of itself for the others: `R_PATH` in
    /// runtime/src/peers.rt. A record that an earlier process with the same number left is older than this one.
    static func program(of id: pid_t, in temporary: URL = FileManager.default.temporaryDirectory) -> String? {
        var info = proc_bsdinfo()
        guard proc_pidinfo(id, PROC_PIDTBSDINFO, 0, &info, Int32(MemoryLayout<proc_bsdinfo>.size)) > 0 else { return nil }
        let name = "r" + String(format: "%08x", id), started = info.pbi_start_tvsec
        return Files.names(in: temporary).filter { $0.hasPrefix("mast-") }.compactMap { folder in
            Files.data(temporary.appending(path: "\(folder)/\(name)"), limit: 4096).flatMap { record($0, id: id, started: started) }
        }.first
    }
    static func record(_ data: Data, id: pid_t, started: UInt64) -> String? {
        guard data.count >= 64 else { return nil }
        let word = { (at: Int) in data.dropFirst(at).prefix(8).reversed().reduce(UInt64(0)) { $0 << 8 | UInt64($1) } }
        // Units of 100 ns since 1601. The process that starts another writes its record a moment before.
        guard word(0) == 0x43_5250_5453_414D, word(8) == UInt64(id), word(32) == 0, word(48) / 10_000_000 + 30 >= started + 11_644_473_600 else { return nil }
        let text = data.dropFirst(64).prefix(2 * Int(min(word(56), 1000)))
        return text.isEmpty ? nil : String(data: text, encoding: .utf16LittleEndian)
    }

    static func path(of id: pid_t) -> String? {
        var path = [UInt8](repeating: 0, count: 4 * Int(MAXPATHLEN))
        let n = proc_pidpath(id, &path, UInt32(path.count))
        return n > 0 ? String(decoding: path.prefix(Int(n)), as: UTF8.self) : nil
    }

    /// What a process was started with. It is looked through for a program's path and never kept or shown.
    static func arguments(of id: pid_t) -> [String] {
        var name = [CTL_KERN, KERN_PROCARGS2, id], size = 0
        guard sysctl(&name, 3, nil, &size, nil, 0) == 0, size > 4 else { return [] }
        var bytes = [UInt8](repeating: 0, count: size)
        guard sysctl(&name, 3, &bytes, &size, nil, 0) == 0, size > 4 else { return [] }
        let count = Int(bytes[0]) | Int(bytes[1]) << 8
        // The number of arguments, the program's path, zeroes, and then the arguments. The environment comes after them.
        var rest = bytes[4..<size].drop { $0 != 0 }.drop { $0 == 0 }, words: [String] = []
        while words.count < count, let end = rest.firstIndex(of: 0) {
            words.append(String(decoding: rest[..<end], as: UTF8.self))
            rest = rest[(end + 1)...]
        }
        return words
    }

    static func files(of id: pid_t) -> [String]? {
        let size = proc_pidinfo(id, PROC_PIDLISTFDS, 0, nil, 0)
        guard size > 0 else { return nil }
        // Some more, as it may open others meanwhile.
        var all = [proc_fdinfo](repeating: proc_fdinfo(), count: Int(size) / MemoryLayout<proc_fdinfo>.stride + 64)
        let got = proc_pidinfo(id, PROC_PIDLISTFDS, 0, &all, Int32(all.count * MemoryLayout<proc_fdinfo>.stride))
        guard got > 0 else { return nil }
        return all.prefix(Int(got) / MemoryLayout<proc_fdinfo>.stride).filter { $0.proc_fdtype == UInt32(PROX_FDTYPE_VNODE) }.compactMap { one in
            var info = vnode_fdinfowithpath()
            let n = proc_pidfdinfo(id, one.proc_fd, PROC_PIDFDVNODEPATHINFO, &info, Int32(MemoryLayout<vnode_fdinfowithpath>.size))
            guard n > 0 else { return nil }
            let path = withUnsafeBytes(of: &info.pvip.vip_path) { String(decoding: $0.prefix { $0 != 0 }, as: UTF8.self) }
            return path.isEmpty ? nil : path
        }
    }

    /// The files below a folder that any process of the person's has open, as MetalSharp's Wine may.
    public static func opened(below folder: URL) -> [String] {
        let start = Files.real(folder).path + "/"
        var ids = [pid_t](repeating: 0, count: 8192)
        let count = Int(proc_listallpids(&ids, Int32(ids.count * MemoryLayout<pid_t>.size)))
        return ids.prefix(max(count, 0)).filter { $0 > 0 }.flatMap { files(of: $0) ?? [] }.filter { $0.hasPrefix(start) }
    }

    /// Ends the Windows programs of one framework: asks first, and after two seconds ends what is left. Says how many there were.
    public static func stop(in framework: URL) -> Int {
        let start = Files.real(framework).path + "/"
        // It may run from a copy, beside a link to the framework's libraries: host/home.c.
        func of(_ path: String) -> Bool {
            guard let helpers = path.range(of: "/Helpers/mast-host") else { return false }
            return (Files.real(URL(filePath: path[..<helpers.lowerBound] + "/Libraries")).path + "/").hasPrefix(start)
        }
        // The path is asked for again before each signal, as a number can belong to another process by then.
        func ours(_ id: pid_t) -> Bool { path(of: id).map { of($0) } ?? false }
        return end(running().map(\.id).filter(ours), while: ours)
    }

    /// Quits the programs of a container as the Dock would, so that they can still write what they keep, and ends what is left after a
    /// while. Says whether nothing of it runs any more.
    static func quit(in container: URL, id: String, patience: Int = 26) -> Bool {
        let all = { running(in: container, id: id).map(\.id) }
        for host in all() { NSRunningApplication(processIdentifier: host)?.terminate() }
        for _ in 0..<patience * 5 where !all().isEmpty { usleep(200_000) }
        // One that another starts meanwhile is there at the next look.
        for _ in 0..<3 where !all().isEmpty { _ = end(all()) { path(of: $0)?.contains("/Helpers/mast-host") ?? false } }
        return all().isEmpty
    }

    /// The processes that run programs of these games, by the games' ids. Steam and other launchers are none of theirs.
    public static func running(of games: [Game]) -> [String: [pid_t]] {
        let hosts = running()
        guard !hosts.isEmpty else { return [:] }
        let known = hosts.map { ($0, program(of: $0.id), arguments(of: $0.id)) }
        var all: [String: [pid_t]] = [:]
        for game in games {
            let ids = known.filter { runs($0.1, files: $0.0.files, arguments: $0.2, in: game.folder) }.map(\.0.id)
            if !ids.isEmpty { all[game.id] = ids }
        }
        return all
    }

    /// Whether a process runs a program in a folder. Its own record of the program counts first: a game that Steam started has Steam's
    /// arguments, and Steam has files of a game open while it updates it. The record has the path in Windows, where the folder's drive has
    /// a letter that isn't known here, so the folder and the one around it are looked for. A folder that is a drive of its own has
    /// neither, and is found by what the process was started with.
    static func runs(_ program: String?, files: [String]?, arguments: [String], in folder: URL) -> Bool {
        let real = Files.real(folder), names = real.pathComponents.suffix(2)
        if let program, names.count == 2, !names.contains("/"), program.lowercased().contains("\\" + names.joined(separator: "\\").lowercased() + "\\") { return true }
        let start = real.path + "/"
        if arguments.contains(where: { $0.hasPrefix(start) }) { return true }
        return program == nil && (files ?? []).contains { $0.hasPrefix(start) }
    }

    /// Ends these games' processes: asks them as the Dock would, so that they can still save, and ends what is left after some seconds.
    /// Everything else goes on. Says whether none of them runs any more.
    public static func stop(_ game: Game, patience: Int = 6) -> Bool {
        let ids = { running(of: [game])[game.id] ?? [] }
        for id in ids() { NSRunningApplication(processIdentifier: id)?.terminate() }
        for _ in 0..<patience * 5 where !ids().isEmpty { usleep(200_000) }
        for _ in 0..<3 where !ids().isEmpty { _ = end(ids()) { path(of: $0)?.contains("/Helpers/mast-host") ?? false } }
        return ids().isEmpty
    }

    private static func end(_ ids: [pid_t], while ours: (pid_t) -> Bool) -> Int {
        for id in ids where ours(id) { kill(id, SIGTERM) }
        for _ in 0..<20 where ids.contains(where: ours) { usleep(100_000) }
        for id in ids where ours(id) { kill(id, SIGKILL) }
        return ids.count
    }
}
