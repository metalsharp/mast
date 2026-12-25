// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only

import Darwin
import Foundation

/// The C: drives that Mast made: one for each program that was opened by itself, one for a launcher with all of its games, and one for
/// add-ons such as DirectX and Visual C++, which every program sees.
public struct Container: Identifiable, Sendable, Equatable {
    public let id: String
    /// As it is in the folder of containers, where it may be a link.
    public let folder: URL
    /// Its launchers, or else the program that it was made for.
    public let name: String
    public let size: Int64
    /// Its programs left no file in it. They may have kept settings in the registry.
    public let isEmpty: Bool
    /// What is in it is there for every program, see `SHARED` in runtime/src/launch.rt.
    public var isShared: Bool { id == Self.shared }
    static let shared = "shared"

    public static func all(in places: Places) -> [Container] {
        Files.names(in: places.containers).compactMap { id in
            let folder = places.containers.appending(path: id), real = Files.real(folder)
            guard Files.isFolder(real) else { return nil }
            let launchers = Launcher.allCases.filter { Launcher.program(of: $0, in: folder) != nil }.map(\.name)
            let (size, files) = contents(of: real)
            return Container(id: id, folder: folder, name: launchers.isEmpty ? label(of: real) ?? id : launchers.joined(separator: ", "), size: size, isEmpty: files == 0)
        }.sorted { ($0.isEmpty ? 1 : 0, -$0.size, $0.name) < ($1.isEmpty ? 1 : 0, -$1.size, $1.name) }
    }

    /// The name that the core gave it.
    static func label(of folder: URL) -> String? {
        var bytes = [UInt8](repeating: 0, count: 1024)
        let n = getxattr(folder.path, "framework.mast.name", &bytes, bytes.count, 0, 0)
        guard n > 0 else { return nil }
        let name = String(decoding: bytes.prefix(n).prefix { $0 != 0 }, as: UTF8.self)
        return name.isEmpty ? nil : name
    }

    /// The room that it takes, and how many files its programs left. Links aren't followed: they lead to folders of the person's.
    static func contents(of folder: URL) -> (size: Int64, files: Int) {
        let keys: Set<URLResourceKey> = [.isDirectoryKey, .totalFileAllocatedSizeKey]
        guard let all = FileManager.default.enumerator(at: folder, includingPropertiesForKeys: Array(keys), errorHandler: { _, _ in true }) else { return (0, 1) }
        var size: Int64 = 0, files = 0
        while let more = autoreleasepool(invoking: { () -> Bool? in
            guard let url = all.nextObject() as? URL else { return nil }
            // What can't be looked at counts as a file, so that nothing is called empty that may not be.
            guard let values = try? url.resourceValues(forKeys: keys) else { files += 1; return true }
            if values.isDirectory == true { return true }
            size += Int64(values.totalFileAllocatedSize ?? 0)
            let name = url.lastPathComponent
            if !name.hasPrefix(".mast.") && name != ".DS_Store" { files += 1 }
            return true
        }) { _ = more }
        return (size, files)
    }

    /// Whether a program may be running in it.
    public func isInUse() -> Bool { isShared ? !Hosts.running().isEmpty : Hosts.use(folder, id: id) }

    public enum Removed: Sendable, Equatable { case done, inUse, failed }

    /// Into the Trash, from where it can be put back. Nothing may run in it.
    public func remove(by trash: (URL) throws -> Void = { try FileManager.default.trashItem(at: $0, resultingItemURL: nil) }) -> Removed {
        guard !isInUse() else { return .inUse }
        do { try trash(folder); return .done } catch { return .failed }
    }
}
