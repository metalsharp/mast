// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only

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
            return Host(id: id, game: path.contains("/mast-host-game.app/"), files: files(of: id))
        }
    }

    /// The windows of Windows programs that are on the screen, by their numbers. What is in them isn't asked for, so macOS asks nobody.
    public static func windows() -> Set<Int> {
        let ids = Set(Processes.all().filter { path(of: $0)?.contains("/Helpers/mast-host") == true })
        guard !ids.isEmpty, let all = CGWindowListCopyWindowInfo([.optionOnScreenOnly, .excludeDesktopElements], kCGNullWindowID) as? [[CFString: Any]] else { return [] }
        return Set(all.compactMap { window in
            guard let owner = window[kCGWindowOwnerPID] as? pid_t, ids.contains(owner), let number = window[kCGWindowNumber] as? Int,
                  let bounds = (window[kCGWindowBounds] as? NSDictionary).flatMap({ CGRect(dictionaryRepresentation: $0) }), bounds.width >= 64, bounds.height >= 64 else { return nil }
            return number
        })
    }

    /// Whether a program runs in a container: one with a file open in it, or started from it.
    static func use(_ container: URL, id: String) -> Bool {
        let root = Files.real(container).path + "/"
        return running().contains { host in
            // Where macOS doesn't say what a process has open, it may be this container's.
            guard let files = host.files else { return true }
            return files.contains { $0.hasPrefix(root) } || arguments(of: host.id).contains { $0.hasPrefix(root) || $0 == id }
        }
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
        let ids = running().map(\.id).filter(ours)
        for id in ids where ours(id) { kill(id, SIGTERM) }
        for _ in 0..<20 where ids.contains(where: ours) { usleep(100_000) }
        for id in ids where ours(id) { kill(id, SIGKILL) }
        return ids.count
    }
}
