// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only

import CryptoKit
import Darwin
import Foundation

public enum Files {
    public static func isFolder(_ url: URL) -> Bool {
        var folder: ObjCBool = false
        return FileManager.default.fileExists(atPath: url.path, isDirectory: &folder) && folder.boolValue
    }

    public static func isFile(_ url: URL) -> Bool {
        var folder: ObjCBool = false
        return FileManager.default.fileExists(atPath: url.path, isDirectory: &folder) && !folder.boolValue
    }

    /// The names in a folder, without hidden ones; none if it can't be read.
    public static func names(in folder: URL) -> [String] {
        ((try? FileManager.default.contentsOfDirectory(atPath: folder.path)) ?? []).filter { !$0.hasPrefix(".") }.sorted()
    }

    /// A file's text, if it isn't larger than `limit`.
    public static func data(_ url: URL, limit: Int) -> Data? {
        guard let file = try? FileHandle(forReadingFrom: url) else { return nil }
        defer { try? file.close() }
        guard let data = try? file.read(upToCount: limit + 1), data.count <= limit else { return nil }
        return data
    }

    /// Writes under another name and renames, so that a reader has the old file or the new one. It leaves a file alone that has
    /// the same bytes by now, and says whether it wrote.
    @discardableResult
    public static func write(_ data: Data, to url: URL) throws -> Bool {
        if let old = try? Data(contentsOf: url), old == data { return false }
        try FileManager.default.createDirectory(at: url.deletingLastPathComponent(), withIntermediateDirectories: true)
        try data.write(to: url, options: .atomic)
        return true
    }

    /// Puts `new` in the place of `old` in one step of the file system. If there was an `old`, it is where `new` was afterwards.
    public static func exchange(_ new: URL, with old: URL) throws {
        let flags = FileManager.default.fileExists(atPath: old.path) ? UInt32(RENAME_SWAP) : UInt32(RENAME_EXCL)
        if renamex_np(new.path, old.path, flags) == 0 { return }
        let code = errno
        guard code == ENOTSUP || code == EINVAL, flags == UInt32(RENAME_SWAP) else { throw POSIXError(POSIXErrorCode(rawValue: code) ?? .EIO) }
        // A volume whose format can't exchange, such as ExFAT: three renames, of which each that fails is taken back.
        let aside = new.deletingLastPathComponent().appending(path: ".Mast-\(UUID().uuidString).app")
        func move(_ from: URL, _ to: URL) throws { if rename(from.path, to.path) != 0 { throw POSIXError(POSIXErrorCode(rawValue: errno) ?? .EIO) } }
        try move(old, aside)
        do { try move(new, old) } catch { try? move(aside, old); throw error }
        try move(aside, new)
    }

    /// How many bytes a file or a folder takes on its disk.
    public static func size(_ url: URL) -> Int64 {
        let keys: Set<URLResourceKey> = [.totalFileAllocatedSizeKey, .isRegularFileKey]
        func one(_ url: URL) -> Int64 {
            guard let values = try? url.resourceValues(forKeys: keys), values.isRegularFile == true else { return 0 }
            return Int64(values.totalFileAllocatedSize ?? 0)
        }
        guard isFolder(url) else { return one(url) }
        let all = FileManager.default.enumerator(at: url, includingPropertiesForKeys: Array(keys))
        var sum: Int64 = 0
        while let next = all?.nextObject() as? URL { sum += one(next) }
        return sum
    }

    /// How much fits on the disk of a folder, or of the nearest one above it that is there. nil if macOS doesn't say.
    public static func free(at folder: URL) -> Int64? {
        var place = folder
        while !isFolder(place), place.path != "/" { place.deleteLastPathComponent() }
        guard let values = try? place.resourceValues(forKeys: [.volumeAvailableCapacityForImportantUsageKey, .volumeAvailableCapacityKey]) else { return nil }
        // Only the Mac's own format knows what it could make free.
        if let important = values.volumeAvailableCapacityForImportantUsage, important > 0 { return important }
        return values.volumeAvailableCapacity.map(Int64.init)
    }

    /// Whether a place is on a disk that can only be read, as a disk image is.
    public static func isReadOnly(_ url: URL) -> Bool {
        var info = statfs()
        return statfs(url.path, &info) == 0 && info.f_flags & UInt32(MNT_RDONLY) != 0
    }

    /// A folder as it is: links stay links, and nothing is left out.
    public static func copyWhole(_ from: URL, to: URL) throws {
        let flags = copyfile_flags_t(COPYFILE_ALL | COPYFILE_RECURSIVE | COPYFILE_NOFOLLOW | COPYFILE_EXCL)
        guard copyfile(from.path, to.path, nil, flags) == 0 else {
            throw POSIXError(POSIXErrorCode(rawValue: errno) ?? .EIO)
        }
    }

    public static func digest(ofFile url: URL) throws -> String {
        let file = try FileHandle(forReadingFrom: url)
        defer { try? file.close() }
        var hash = SHA256()
        while let part = try autoreleasepool(invoking: { try file.read(upToCount: 1 << 20) }), !part.isEmpty { hash.update(data: part) }
        return hash.finalize().map { String(format: "%02x", $0) }.joined()
    }

    /// One digest of a folder's names, links and contents: the same for a copy that misses nothing.
    public static func digest(ofFolder folder: URL) throws -> String {
        let manager = FileManager.default
        var hash = SHA256()
        for name in try manager.subpathsOfDirectory(atPath: folder.path).sorted() {
            let url = folder.appending(path: name)
            let kind = try manager.attributesOfItem(atPath: url.path)[.type] as? FileAttributeType
            hash.update(data: Data("\(name)\0\(kind?.rawValue ?? "")\0".utf8))
            if kind == .typeSymbolicLink {
                hash.update(data: Data(try manager.destinationOfSymbolicLink(atPath: url.path).utf8))
            } else if kind == .typeRegular {
                hash.update(data: Data(try digest(ofFile: url).utf8))
            }
        }
        return hash.finalize().map { String(format: "%02x", $0) }.joined()
    }

    public static func real(_ url: URL) -> URL {
        guard let path = realpath(url.path, nil) else { return url.standardizedFileURL }
        defer { Darwin.free(path) }
        return URL(filePath: String(cString: path))
    }
}

/// A program of the Mac's that is run to its end.
public enum Command {
    public struct Result: Sendable {
        public let code: Int32
        public let output: Data
        public let errors: String
    }

    /// Blocks its thread, so it isn't for the main one, and needs no other: with `Foundation.Process` and a second thread for the
    /// errors, calls from all of Swift's threads at once waited for each other forever. Without `input` the program has nothing to
    /// read, and so gets no answer to a question that it asks.
    public static func run(_ program: String, _ arguments: [String], input: String? = nil) throws -> Result {
        func good(_ code: Int32) throws { if code != 0 { throw POSIXError(POSIXErrorCode(rawValue: code) ?? .EIO) } }
        var output: [Int32] = [-1, -1], answer: [Int32] = [-1, -1]
        // The errors go to a file without a name, which holds any amount while the output is read.
        var name = Array((NSTemporaryDirectory() + "mast-XXXXXX").utf8CString)
        let errors = mkstemp(&name)
        guard errors >= 0 else { throw POSIXError(.EIO) }
        unlink(name)
        defer { close(errors) }
        try good(pipe(&output) == 0 ? 0 : errno)
        defer { close(output[0]) }
        var actions: posix_spawn_file_actions_t?, attributes: posix_spawnattr_t?
        posix_spawn_file_actions_init(&actions)
        posix_spawnattr_init(&attributes)
        defer { posix_spawn_file_actions_destroy(&actions); posix_spawnattr_destroy(&attributes) }
        // Nothing else that is open here goes along.
        posix_spawnattr_setflags(&attributes, Int16(POSIX_SPAWN_CLOEXEC_DEFAULT))
        if let input {
            guard pipe(&answer) == 0 else { close(output[1]); throw POSIXError(.EIO) }
            // An answer is a few bytes, which fit into the pipe before anyone reads.
            _ = input.withCString { Darwin.write(answer[1], $0, strlen($0)) }
            close(answer[1])
            posix_spawn_file_actions_adddup2(&actions, answer[0], 0)
        } else {
            posix_spawn_file_actions_addopen(&actions, 0, "/dev/null", O_RDONLY, 0)
        }
        posix_spawn_file_actions_adddup2(&actions, output[1], 1)
        posix_spawn_file_actions_adddup2(&actions, errors, 2)
        var words: [UnsafeMutablePointer<CChar>?] = ([program] + arguments).map { strdup($0) } + [nil]
        defer { for word in words { free(word) } }
        var id: pid_t = 0
        let code = posix_spawn(&id, program, &actions, &attributes, &words, environ)
        close(output[1])
        if answer[0] >= 0 { close(answer[0]) }
        try good(code)
        var data = Data(), part = [UInt8](repeating: 0, count: 65536)
        while true {
            let n = read(output[0], &part, part.count)
            if n > 0 { data.append(contentsOf: part[..<n]) } else if n == 0 || errno != EINTR { break }
        }
        var status: Int32 = 0
        while waitpid(id, &status, 0) < 0 && errno == EINTR {}
        let size = lseek(errors, 0, SEEK_END)
        var said = [UInt8](repeating: 0, count: Int(min(max(size, 0), 1 << 20)))
        let n = pread(errors, &said, said.count, 0)
        let ended = status & 0x7F == 0 ? (status >> 8) & 0xFF : 128 + (status & 0x7F)
        return Result(code: ended, output: data, errors: String(decoding: said.prefix(max(n, 0)), as: UTF8.self))
    }

    /// Runs work that blocks on a thread that isn't one of Swift's few.
    public static func aside<T: Sendable>(_ work: @escaping @Sendable () throws -> T) async throws -> T {
        try await withCheckedThrowingContinuation { continuation in
            queue.async { continuation.resume(with: Swift.Result { try work() }) }
        }
    }
    private static let queue = DispatchQueue(label: "framework.mast.app.work", qos: .userInitiated, attributes: .concurrent)
}
