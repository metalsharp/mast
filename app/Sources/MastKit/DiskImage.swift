// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only

import Foundation

/// A disk image of Apple's kind (UDIF), read without mounting it.
public struct DiskImage: Sendable, Equatable {
    public let url: URL

    public struct Licence: Sendable, Equatable {
        /// The text as the image has it.
        public let text: Data
        public let isRTF: Bool
        public init(text: Data, isRTF: Bool) { self.text = text; self.isRTF = isRTF }
    }

    /// Whether there is a licence to accept, and its text if that is one that can be shown.
    public enum Terms: Sendable, Equatable { case none, licence(Licence), unreadable }

    public enum Problem: Error, Equatable { case notAnImage, refused(String) }

    public init(_ url: URL) { self.url = url }

    /// The image's list of resources, from the property list that its last 512 bytes point to.
    func resources() throws -> [String: Any] {
        guard let file = try? FileHandle(forReadingFrom: url), let size = try? file.seekToEnd(), size >= 512 else { throw Problem.notAnImage }
        defer { try? file.close() }
        try file.seek(toOffset: size - 512)
        guard let end = try file.read(upToCount: 512), end.count == 512, end.prefix(4).elementsEqual(Data("koly".utf8)) else { throw Problem.notAnImage }
        func number(_ at: Int) -> UInt64 { end[(end.startIndex + at)..<(end.startIndex + at + 8)].reduce(0) { $0 << 8 | UInt64($1) } }
        let from = number(0xD8), length = number(0xE0)
        guard length > 0, length < 64 << 20, from < size, from + length <= size else { throw Problem.notAnImage }
        try file.seek(toOffset: from)
        guard let data = try file.read(upToCount: Int(length)),
              let list = try? PropertyListSerialization.propertyList(from: data, format: nil) as? [String: Any] else { throw Problem.notAnImage }
        return list["resource-fork"] as? [String: Any] ?? [:]
    }

    /// Reads the licence. That neither mounts the image nor accepts anything.
    public func terms() throws -> Terms {
        let resources = try resources()
        guard resources["LPic"] != nil else { return .none }
        for (kind, isRTF) in [("RTF ", true), ("TEXT", false)] {
            let all = resources[kind] as? [[String: Any]] ?? []
            let english = all.first { ($0["Name"] as? String)?.localizedCaseInsensitiveContains("English") == true }
            if let text = (english ?? all.first)?["Data"] as? Data, !text.isEmpty { return .licence(Licence(text: text, isRTF: isRTF)) }
        }
        return .unreadable
    }

    /// Mounts the image where Finder doesn't show it, in a folder of its own inside `place`. `accepted` is the person's own answer to
    /// the licence; without it an image that has one isn't mounted at all, as `hdiutil` may do so without asking.
    public func mount(accepted: Bool, in place: URL = FileManager.default.temporaryDirectory) throws -> MountedImage {
        // `diskutil image` came with macOS 26.
        if #available(macOS 26, *) { return try mount(accepted: accepted, in: place, byDiskutil: true) }
        return try mount(accepted: accepted, in: place, byDiskutil: false)
    }

    func mount(accepted: Bool, in place: URL = FileManager.default.temporaryDirectory, byDiskutil: Bool) throws -> MountedImage {
        guard try accepted || terms() == .none else { throw Problem.refused("licence") }
        let folder = place.appending(path: "Mast-\(UUID().uuidString)")
        try FileManager.default.createDirectory(at: folder, withIntermediateDirectories: true)
        let result = byDiskutil
            ? try Command.run("/usr/sbin/diskutil", ["image", "attach", "--readOnly", "--nobrowse", "--mountPoint", folder.path, url.path], input: accepted ? "Y\n" : nil)
            : try Command.run("/usr/bin/hdiutil", ["attach", "-readonly", "-nobrowse", "-noautoopen", "-mountpoint", folder.path, url.path], input: accepted ? "Y\n" : nil)
        guard result.code == 0 else {
            rmdir(folder.path)
            throw Problem.refused(result.errors)
        }
        return MountedImage(folder: folder)
    }
}

public final class MountedImage: Sendable {
    public let folder: URL
    init(folder: URL) { self.folder = folder }
    /// The folder is gone once it was unmounted.
    deinit { if Files.isFolder(folder) { eject() } }

    /// Unmounts it. It is tried again for a while, as Spotlight or a scanner may look at a new volume.
    public func eject() {
        for wait in [0.0, 0.3, 1.0, 2.0] {
            Thread.sleep(forTimeInterval: wait)
            if let result = try? Command.run("/usr/sbin/diskutil", ["eject", folder.path]), result.code == 0 { break }
        }
        rmdir(folder.path)
    }
}
