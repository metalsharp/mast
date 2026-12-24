// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only

import Foundation

/// What kind of file a person gave, by its first bytes.
public enum LibraryKind: Sendable, Equatable {
    case windows64, windows32, windowsARM, windowsProgram, mac, other

    public init(_ url: URL) {
        self = .other
        guard let file = try? FileHandle(forReadingFrom: url), let start = try? file.read(upToCount: 4096), start.count >= 8 else { return }
        defer { try? file.close() }
        let magic = start.prefix(4).map { $0 }
        let macs: [[UInt8]] = [[0xCF, 0xFA, 0xED, 0xFE], [0xCE, 0xFA, 0xED, 0xFE], [0xCA, 0xFE, 0xBA, 0xBE], [0xCA, 0xFE, 0xBA, 0xBF]]
        if macs.contains(magic) { self = .mac; return }
        guard magic[0] == 0x4D, magic[1] == 0x5A, start.count >= 64 else { return }
        func number(_ data: Data, _ at: Int, _ size: Int) -> Int { (0..<size).reduce(0) { $0 | Int(data[data.startIndex + at + $1]) << (8 * $1) } }
        let at = number(start, 60, 4)
        guard at < 1 << 28, (try? file.seek(toOffset: UInt64(at))) != nil, let header = try? file.read(upToCount: 24), header.count == 24,
              header.prefix(4).elementsEqual([0x50, 0x45, 0, 0]) else { return }
        guard number(header, 22, 2) & 0x2000 != 0 else { self = .windowsProgram; return }
        switch number(header, 4, 2) {
        case 0x8664: self = .windows64
        case 0x14C: self = .windows32
        case 0xAA64: self = .windowsARM
        default: break
        }
    }
}

/// An engine of the person's own: Windows DLLs in a folder, with an `engine.conf`, see app/CORE.md.
public struct OwnEngine: Sendable, Identifiable, Equatable {
    public let id: String
    public var name: String
    /// It has `x64` and `x86` with the DLLs.
    public var folder: URL
    public var override: Bool
    public var program: [String]
    public var narrow: [String]

    public static func isID(_ id: String) -> Bool {
        (1...40).contains(id.utf8.count) && id.utf8.allSatisfy { (0x61...0x7A).contains($0) || (0x30...0x39).contains($0) || $0 == 0x2D }
    }

    public var file: LineFile {
        LineFile([.init("engine", "1"), .init("name", name), .init("folder", folder.path), .init("override", override ? "yes" : "no")]
            + program.map { .init("program", $0) } + narrow.map { .init("narrow", $0) })
    }

    /// The DLLs that are named and aren't in the folder any more.
    public var missing: [String] {
        program.filter { !Files.isFile(folder.appending(path: "x64/\($0)")) } + narrow.filter { !Files.isFile(folder.appending(path: "x86/\($0)")) }
    }
}

public struct OwnEngines: Sendable {
    public enum Refusal: Error, Equatable, Sendable {
        case macLibrary(String), notADLL(String), arm(String), core(String), nothing, name, path, copy(String)
    }

    let places: Places
    let discard: @Sendable (URL) throws -> Void

    public init(places: Places, discard: @escaping @Sendable (URL) throws -> Void = { try FileManager.default.trashItem(at: $0, resultingItemURL: nil) }) {
        self.places = places
        self.discard = discard
    }

    /// Windows' own DLLs, which an engine can't replace.
    static let core: Set<String> = ["ntdll", "kernel32", "kernelbase", "user32", "win32u", "gdi32", "gdi32full", "advapi32", "sechost", "rpcrt4", "combase",
                                    "ole32", "ucrtbase", "msvcrt", "ws2_32"]
    static func isCore(_ name: String) -> Bool {
        name.hasPrefix("api-ms-win-") || name.hasPrefix("ext-ms-") || core.contains(String(name.dropLast(4)))
    }

    func home(_ id: String) -> URL { places.engines.appending(path: id) }

    public func list() -> [OwnEngine] {
        Files.names(in: places.engines).compactMap(read).sorted { $0.name.localizedStandardCompare($1.name) == .orderedAscending }
    }

    public func read(_ id: String) -> OwnEngine? {
        guard OwnEngine.isID(id), let file = LineFile(contentsOf: home(id).appending(path: "engine.conf")), file.first("engine") == "1",
              let folder = file.first("folder"), folder.hasPrefix("/") else { return nil }
        let good = { (name: String) in !name.contains("/") && !name.contains("\\") && name.hasSuffix(".dll") }
        return OwnEngine(id: id, name: file.first("name") ?? id, folder: URL(filePath: folder), override: file.first("override") == "yes",
                         program: file.all("program").filter(good), narrow: file.all("narrow").filter(good))
    }

    public func save(_ engine: OwnEngine) throws {
        guard !engine.name.isEmpty, LineFile.canHold(engine.name) else { throw Refusal.name }
        guard LineFile.canHold(engine.folder.path) else { throw Refusal.path }
        try Files.write(Data(engine.file.text.utf8), to: home(engine.id).appending(path: "engine.conf"))
    }

    /// A free ID made of the name's letters: `My DXVK 2.4` is `my-dxvk-2-4`.
    func id(for name: String) -> String {
        let plain = name.applyingTransform(.toLatin, reverse: false)?.folding(options: .diacriticInsensitive, locale: nil).lowercased() ?? ""
        let words = plain.split { !($0.isASCII && ($0.isLetter || $0.isNumber)) }
        let start = words.isEmpty ? "engine" : String(words.joined(separator: "-").prefix(32))
        let base = start.hasSuffix("-") ? String(start.dropLast()) : start
        var id = base, n = 2
        while FileManager.default.fileExists(atPath: home(id).path) { id = "\(base)-\(n)"; n += 1 }
        return id
    }

    /// The DLLs among what a person gave: files as they are, and of folders what is up to three deep.
    static func files(in given: [URL]) -> [URL] {
        given.flatMap { url -> [URL] in
            guard Files.isFolder(url) else { return [url] }
            let all = (FileManager.default.enumerator(at: url, includingPropertiesForKeys: nil, options: [.skipsHiddenFiles]))
            var found: [URL] = []
            while let next = all?.nextObject() as? URL {
                if (all?.level ?? 0) > 3 { all?.skipDescendants(); continue }
                if next.pathExtension.lowercased() == "dll" { found.append(next) }
                if found.count > 200 { break }
            }
            return found
        }
    }

    /// Makes an engine. All DLLs are looked at before the first is copied, so a refusal leaves nothing behind.
    public func make(name: String, folder: URL?, from given: [URL], override: Bool = true) throws -> OwnEngine {
        let name = name.trimmingCharacters(in: .whitespacesAndNewlines)
        guard !name.isEmpty, LineFile.canHold(name) else { throw Refusal.name }
        let id = id(for: name)
        let place = folder.map { $0.appending(path: id) } ?? home(id).appending(path: "Programs")
        var engine = OwnEngine(id: id, name: name, folder: place, override: override, program: [], narrow: [])
        guard LineFile.canHold(place.path) else { throw Refusal.path }
        do { try add(given, to: &engine) } catch {
            if !FileManager.default.fileExists(atPath: home(id).appending(path: "engine.conf").path) { try? FileManager.default.removeItem(at: home(id)) }
            throw error
        }
        return engine
    }

    public func add(_ given: [URL], to engine: inout OwnEngine) throws {
        var wide: [(String, URL)] = [], narrow: [(String, URL)] = []
        for file in Self.files(in: given) {
            let name = file.lastPathComponent.lowercased()
            let kind = LibraryKind(file)
            if kind == .mac { throw Refusal.macLibrary(file.lastPathComponent) }
            if kind == .windowsARM { throw Refusal.arm(file.lastPathComponent) }
            guard kind == .windows64 || kind == .windows32, name.hasSuffix(".dll"), LineFile.canHold(name) else { throw Refusal.notADLL(file.lastPathComponent) }
            if Self.isCore(name) { throw Refusal.core(name) }
            if kind == .windows64 { wide.append((name, file)) } else { narrow.append((name, file)) }
        }
        guard !wide.isEmpty || !narrow.isEmpty else { throw Refusal.nothing }
        var changed = engine
        for (list, inside) in [(wide, "x64"), (narrow, "x86")] where !list.isEmpty {
            let folder = engine.folder.appending(path: inside)
            try FileManager.default.createDirectory(at: folder, withIntermediateDirectories: true)
            for (name, file) in list { try Self.copy(file, to: folder.appending(path: name)) }
        }
        changed.program = Set(changed.program + wide.map(\.0)).sorted()
        changed.narrow = Set(changed.narrow + narrow.map(\.0)).sorted()
        try save(changed)
        engine = changed
    }

    static func copy(_ from: URL, to: URL) throws {
        if Files.real(from) == Files.real(to) { return }
        guard let data = try? Data(contentsOf: from, options: .mappedIfSafe) else { throw Refusal.copy(from.lastPathComponent) }
        do { try data.write(to: to, options: .atomic) } catch { throw Refusal.copy(from.lastPathComponent) }
    }

    public func remove(_ dll: String, narrow: Bool, from engine: inout OwnEngine) throws {
        if narrow { engine.narrow.removeAll { $0 == dll } } else { engine.program.removeAll { $0 == dll } }
        try save(engine)
        try? FileManager.default.removeItem(at: engine.folder.appending(path: "\(narrow ? "x86" : "x64")/\(dll)"))
    }

    /// Takes the DLLs to another folder. The old ones go only when the new place is written down.
    public func move(_ engine: inout OwnEngine, to folder: URL) throws {
        let place = folder.appending(path: engine.id)
        guard LineFile.canHold(place.path) else { throw Refusal.path }
        if Files.real(place) == Files.real(engine.folder) { return }
        var changed = engine
        changed.folder = place
        let all = engine.program.map { "x64/\($0)" } + engine.narrow.map { "x86/\($0)" }
        for inside in Set(all.map { String($0.prefix(3)) }) {
            try FileManager.default.createDirectory(at: place.appending(path: inside), withIntermediateDirectories: true)
        }
        for name in all { try Self.copy(engine.folder.appending(path: name), to: place.appending(path: name)) }
        try save(changed)
        for name in all { try? FileManager.default.removeItem(at: engine.folder.appending(path: name)) }
        for inside in ["x64", "x86", ""] { rmdir(inside.isEmpty ? engine.folder.path : engine.folder.appending(path: inside).path) }
        engine = changed
    }

    /// Puts the engine in the Trash. DLLs in a folder that the person chose stay there.
    public func delete(_ engine: OwnEngine) throws { try discard(home(engine.id)) }
}
