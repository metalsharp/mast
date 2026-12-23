// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only

import Darwin
import Foundation

/// Makes a folder one of the libraries of the Steam in Mast. Steam knows its libraries by Windows paths, so the folder first gets a drive
/// letter in Steam's container, as the core gives one to a folder that a person picks in Steam, and then a line in Steam's own list.
/// Steam reads that list when it starts and writes it when it ends, so it mustn't run meanwhile.
public struct SteamLibraries: Sendable {
    public enum Problem: Error, Equatable { case running, neverStarted, noLetter, unreadable, notALibrary }
    public let steam: Launcher.Installed
    public init(_ steam: Launcher.Installed) { self.steam = steam }

    private var folder: URL { steam.program.deletingLastPathComponent() }
    private var lists: [URL] { ["config/libraryfolders.vdf", "steamapps/libraryfolders.vdf"].map { folder.appending(path: $0) } }

    /// Whether Steam has this library by now.
    public func has(_ library: URL) -> Bool {
        let real = Files.real(library).path, drives = Steam.drives(ofContainer: steam.root)
        return Files.real(folder).path == real || lists.contains { list in
            Steam.folders(inList: list).contains { Steam.macFolder($0, container: steam.root, drives: drives).map { Files.real($0).path } == real }
        }
    }

    public func add(_ library: URL, running: Bool) throws {
        if running { throw Problem.running }
        let library = Files.real(library)
        guard Files.isFolder(library.appending(path: "steamapps")) else { throw Problem.notALibrary }
        if has(library) { return }
        let there = lists.filter(Files.isFile)
        guard !there.isEmpty else { throw Problem.neverStarted }
        // Everything is made ready before anything is written.
        let path = try letter(for: library)
        let new = try there.map { ($0, try Self.adding(path.path, contentID: Self.contentID(library), to: $0)) }
        if let line = path.line { try append(line) }
        for (list, text) in new { try Files.write(Data(text.utf8), to: list) }
    }

    /// The path that Steam gets, and the line for the container's list of letters, if the folder has none yet.
    func letter(for library: URL) throws -> (path: String, line: String?) {
        let name = library.lastPathComponent, isDrive = library.deletingLastPathComponent().path == "/Volumes"
        let named = !isDrive && Self.isWindowsName(name), drives = Steam.drives(ofContainer: steam.root)
        for (letter, drive) in drives.sorted(by: { $0.key < $1.key }) where !drive.readOnly && drive.named == named && Files.real(drive.folder).path == library.path {
            return (named ? "\(letter):\\\(name)" : "\(letter):\\", nil)
        }
        guard LineFile.canHold(library.path), let free = "FGHIJKLMNOPQRSTUVWXY".first(where: { drives[$0] == nil }) else { throw Problem.noLetter }
        return (named ? "\(free):\\\(name)" : "\(free):\\", "\(free)\t\(named ? "\t" : "")\(library.path)\n")
    }

    /// The core only ever adds to this file, and so does this.
    private func append(_ line: String) throws {
        let file = open(steam.root.appending(path: ".mast.grants").path, O_RDWR | O_APPEND | O_CREAT | O_CLOEXEC, 0o600)
        guard file >= 0 else { throw POSIXError(POSIXErrorCode(rawValue: errno) ?? .EIO) }
        defer { close(file) }
        var last: UInt8 = 10
        let size = lseek(file, 0, SEEK_END)
        if size > 0 { pread(file, &last, 1, size - 1) }
        let bytes = Array(((last == 10 ? "" : "\n") + line).utf8)
        guard write(file, bytes, bytes.count) == bytes.count else { throw POSIXError(.EIO) }
    }

    /// Whether Windows takes it as a folder's name.
    static func isWindowsName(_ name: String) -> Bool {
        let first = name.uppercased().split(separator: ".", omittingEmptySubsequences: false).first.map(String.init) ?? ""
        let devices = ["CON", "PRN", "AUX", "NUL"] + (1...9).flatMap { ["COM\($0)", "LPT\($0)"] }
        return !name.isEmpty && !name.hasSuffix(".") && !name.hasSuffix(" ") && !devices.contains(first) && !name.unicodeScalars.contains { "<>:\"/\\|?*".unicodeScalars.contains($0) || $0.value < 32 }
    }

    /// A library's own number, which Steam checks its list against.
    static func contentID(_ library: URL) -> String {
        let id = VDF.read(library.appending(path: "libraryfolder.vdf"))?["libraryfolder"]?["contentid"]?.string ?? ""
        return !id.isEmpty && id.allSatisfy(\.isNumber) ? id : "0"
    }

    /// Steam's list with one more library at its end. All else stays as it is, byte for byte.
    static func adding(_ path: String, contentID: String, to list: URL) throws -> String {
        guard let data = Files.data(list, limit: 4 << 20), let text = String(data: data, encoding: .utf8), let old = try? VDF.parse(text)["libraryfolders"],
              let end = text.lastIndex(of: "}") else { throw Problem.unreadable }
        let number = (old.entries.compactMap { Int($0.name) }.max() ?? -1) + 1
        let block = "\t\"\(number)\"\n\t{\n\t\t\"path\"\t\t\"\(path.replacingOccurrences(of: "\\", with: "\\\\"))\"\n\t\t\"label\"\t\t\"\"\n\t\t\"contentid\"\t\t\"\(contentID)\"\n\t\t\"totalsize\"\t\t\"0\"\n\t\t\"apps\"\n\t\t{\n\t\t}\n\t}\n"
        let new = String(text[..<end]) + block + String(text[end...])
        // What Steam will read must have the old ones and the new one, and nothing else.
        guard let read = try? VDF.parse(new)["libraryfolders"], read.entries.count == old.entries.count + 1, read[String(number)]?["path"]?.string == path else { throw Problem.unreadable }
        return new
    }

    /// Makes an empty library.
    public static func make(at folder: URL) throws {
        try FileManager.default.createDirectory(at: folder.appending(path: "steamapps/common"), withIntermediateDirectories: true)
        let file = folder.appending(path: "libraryfolder.vdf")
        if !Files.isFile(file) { try Files.write(Data("\"libraryfolder\"\n{\n\t\"contentid\"\t\t\"\(UInt64.random(in: 1 << 60..<1 << 62))\"\n\t\"label\"\t\t\"\"\n}\n".utf8), to: file) }
    }
}
