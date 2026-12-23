// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only

import Darwin
import Foundation

/// What the engines keep of a program's shaders, in `Bridges/PROGRAM.exe` of Mast's caches (`host_cache_folder` in host/bridge.c).
///
/// The same folder has other things: the program's cookies, the `nvngx.dll` that D3DMetal looks for, notes on shaders that crash. So
/// only names that an engine's source gives to a cache count, and everything else stays, whatever it is.
public struct ShaderCaches: Sendable {
    public enum Kind: String, Sendable, CaseIterable, Identifiable {
        case mullion, d3dmetal, vulkan, opengl, opencl, metal
        public var id: String { rawValue }
    }

    public struct Program: Sendable, Equatable {
        /// The file's name of the program, which is all that the folder says.
        public let name: String
        public let sizes: [Kind: Int64]
    }

    public struct Cleared: Sendable, Equatable {
        public var freed: Int64 = 0
        /// Programs that run now, and so keep their caches.
        public var running: [String] = []
        /// A game runs, and which one can't be told.
        public var unsure = false
        public var failed = false
    }

    let places: Places
    let hosts: @Sendable () -> [Hosts.Host]
    let opened: @Sendable (URL) -> [String]
    public init(places: Places, hosts: @escaping @Sendable () -> [Hosts.Host] = { Hosts.running() }, opened: @escaping @Sendable (URL) -> [String] = { Hosts.opened(below: $0) }) {
        self.places = places
        self.hosts = hosts
        self.opened = opened
    }

    // What belongs to which engine.

    /// The engine whose cache a file or folder of this name is, or nil for what isn't known.
    static func kind(_ name: String, isFolder: Bool) -> Kind? {
        if isFolder {
            switch name {
            case "pipelines", "shaders": return .opengl       // WineMetalGL, mast/mast_host.mm
            case "MetalCL": return .opencl                    // MetalCL, src/mast/bridge.mm
            case "dxvk": return .vulkan                       // DXVK, dxvk_shader_cache.cpp
            case "com.apple.metal", "com.apple.metal-old": return .metal
            default: return name.wholeMatch(of: /.+\.msc(\.quarantine)?/) != nil ? .vulkan : nil     // MoltenVK, MVKShaderModule.mm
            }
        }
        // Mullion's store (mullion_shader_cache.cpp, winemetal/unix/cache.c), with SQLite's files beside it, and its pipelines (d3d12_device.cpp).
        if name.wholeMatch(of: /shaders_\d+(\.v\d+)?\.db(-wal|-shm|-journal)?/) != nil { return .mullion }
        if name.wholeMatch(of: /pipelines_\d+_[A-Za-z0-9_]+\.metallib/) != nil { return .mullion }
        // MoltenVK's (MVKDevice.mm), and VKD3D-Proton's (libs/vkd3d/cache.c).
        if name.wholeMatch(of: /.+-[0-9A-Fa-f]{16}\.mvkpc(\.damaged|\.quarantine)?/) != nil { return .vulkan }
        if name.wholeMatch(of: /.+-[A-Za-z0-9_.-]+\.metalarchive(\.quarantine)?/) != nil { return .vulkan }
        if name.wholeMatch(of: /.+\.msc-inflight/) != nil { return .vulkan }
        if name.wholeMatch(of: /vkd3d-proton(\.write|\.merge)?/) != nil { return .vulkan }
        return nil
    }

    private struct Item { let kind: Kind, url: URL, link: Bool }

    /// The caches of one program. A link counts only if it is the one that the host makes for Metal, to where the host makes it.
    private func items(_ program: String) -> [Item] { inBridges(program) + inD3DMetal(program) }

    /// D3DMetal's, which Apple's framework keeps in a place of its own by the process's name. Only `shaders.cache` is one.
    private func inD3DMetal(_ program: String) -> [Item] {
        let folder = places.d3dMetal.appending(path: program), cache = folder.appending(path: "shaders.cache")
        return Self.type(folder) == S_IFDIR && [S_IFDIR, S_IFREG].contains(Self.type(cache)) ? [Item(kind: .d3dmetal, url: cache, link: false)] : []
    }

    /// The folder of all games' shaders from before the host gave D3DMetal the program's name.
    static let shared = "mast-host"

    /// The programs to look at. D3DMetal's folder is for programs of others too: without names only those count that Mast has a folder
    /// for, so that a game that only MetalSharp ran keeps its shaders.
    private func names(_ wanted: Set<String>?) -> [String] {
        let ours = Files.names(in: places.shaders)
        guard let wanted = wanted.map({ Set($0.map { $0.lowercased() }) }) else { return ours + [Self.shared] }
        let known = Set(ours.map { $0.lowercased() })
        return ours.filter { wanted.contains($0.lowercased()) } + Files.names(in: places.d3dMetal).filter { wanted.contains($0.lowercased()) && !known.contains($0.lowercased()) }
    }

    private func inBridges(_ program: String) -> [Item] {
        let folder = places.shaders.appending(path: program)
        guard Self.type(folder) == S_IFDIR else { return [] }
        return ((try? FileManager.default.contentsOfDirectory(atPath: folder.path)) ?? []).compactMap { name in
            let url = folder.appending(path: name)
            switch Self.type(url) {
            case S_IFDIR: return Self.kind(name, isFolder: true).map { Item(kind: $0, url: url, link: false) }
            case S_IFREG: return Self.kind(name, isFolder: false).map { Item(kind: $0, url: url, link: false) }
            case S_IFLNK where name == "com.apple.metal":
                let there = places.metal.appending(path: program)
                guard let to = try? FileManager.default.destinationOfSymbolicLink(atPath: url.path), URL(filePath: to).standardizedFileURL.path == there.standardizedFileURL.path,
                      Self.type(there) == S_IFDIR else { return nil }
                return Item(kind: .metal, url: there, link: true)
            default: return nil
            }
        }
    }

    private static func type(_ url: URL) -> mode_t {
        var info = stat()
        return lstat(url.path, &info) == 0 ? info.st_mode & S_IFMT : 0
    }

    /// What a file or a folder takes on the disk. Links in it aren't followed.
    static func size(_ url: URL) -> Int64 {
        var info = stat()
        guard lstat(url.path, &info) == 0 else { return 0 }
        guard info.st_mode & S_IFMT == S_IFDIR else { return Int64(info.st_blocks) * 512 }
        var words: [UnsafeMutablePointer<CChar>?] = [strdup(url.path), nil]
        defer { free(words[0]) }
        guard let walk = fts_open(&words, FTS_PHYSICAL | FTS_NOCHDIR | FTS_XDEV, nil) else { return 0 }
        defer { fts_close(walk) }
        var total: Int64 = 0
        while let entry = fts_read(walk) {
            if Int32(entry.pointee.fts_info) == FTS_F, let file = entry.pointee.fts_statp { total += Int64(file.pointee.st_blocks) * 512 }
        }
        return total
    }

    /// Every program with a cache, or those of these names.
    public func programs(named names: Set<String>? = nil) -> [Program] {
        self.names(names).compactMap { name in
            var sizes: [Kind: Int64] = [:]
            for item in items(name) { sizes[item.kind, default: 0] += Self.size(item.url) }
            return sizes.isEmpty ? nil : Program(name: name, sizes: sizes)
        }
    }

    // Which run.

    /// The programs that run now, by their caches, and whether a game runs that can't be told.
    func inUse() -> (programs: Set<String>, unsure: Bool) {
        let roots = [places.shaders, places.metal, places.d3dMetal].map { Files.real($0).path + "/" }
        var programs = Set<String>(), unsure = false
        for host in hosts() {
            let names = (host.files ?? []).compactMap { path in
                roots.first { path.hasPrefix($0) }.flatMap { path.dropFirst($0.count).split(separator: "/").first?.lowercased() }
            }
            // The folder for DLLs that all programs share isn't a program's.
            let own = names.filter { !$0.hasPrefix(".") }
            programs.formUnion(own)
            if !own.contains(where: { $0 != Self.shared }), host.game || host.files == nil { unsure = true }
        }
        return (programs, unsure)
    }

    /// Deletes the caches of these engines, of all programs or of those of these names. What runs keeps its own; while a game runs that
    /// can't be told, nothing is deleted.
    public func clear(_ kinds: Set<Kind>, named names: Set<String>? = nil) -> Cleared {
        var result = Cleared()
        let running = inUse()
        guard !running.unsure else { result.unsure = true; return result }
        // D3DMetal's can be open in a program that isn't Mast's.
        let others = kinds.contains(.d3dmetal) ? opened(places.d3dMetal) : [], start = Files.real(places.d3dMetal).path.count + 1
        let elsewhere = Set(others.compactMap { $0.dropFirst(start).split(separator: "/").first?.lowercased() })
        for name in self.names(names) {
            let mine = items(name).filter { kinds.contains($0.kind) }
            guard !mine.isEmpty else { continue }
            if running.programs.contains(name.lowercased()) || (elsewhere.contains(name.lowercased()) && mine.contains { $0.kind == .d3dmetal }) { result.running.append(name); continue }
            for item in mine {
                // The link and its folder stay, as the host made them, and what is in it goes.
                let gone = item.link ? ((try? FileManager.default.contentsOfDirectory(at: item.url, includingPropertiesForKeys: nil)) ?? []) : [item.url]
                for url in gone {
                    let size = Self.size(url)
                    do { try FileManager.default.removeItem(at: url); result.freed += size } catch { result.failed = true }
                }
            }
        }
        return result
    }

    // Translations of the programs' own code: another cache, in another folder, see runtime/src/translations.rt.

    /// The names that host/translations.c counts.
    static func isTranslation(_ name: String) -> Bool { name.wholeMatch(of: /[0-9a-f]{64}-v\d{1,20}([-.].*)?/) != nil }

    private var translationFiles: [URL] {
        guard Self.type(places.translations) == S_IFDIR else { return [] }
        return Files.names(in: places.translations).filter(Self.isTranslation).map { places.translations.appending(path: $0) }.filter { Self.type($0) == S_IFREG }
    }
    public func translationsSize() -> Int64 { translationFiles.reduce(0) { $0 + Self.size($1) } }

    /// Every Windows program uses them, so none may run.
    public func clearTranslations() -> Cleared {
        var result = Cleared()
        guard hosts().isEmpty else { result.unsure = true; return result }
        for url in translationFiles {
            let size = Self.size(url)
            do { try FileManager.default.removeItem(at: url); result.freed += size } catch { result.failed = true }
        }
        return result
    }

    // A game's programs.

    /// The names of the programs in a game's folder, which its caches are named by.
    public static func programs(in game: URL) -> Set<String> {
        Set(GameFiles(in: game).programs.map { $0.split(separator: "/").last.map { $0.lowercased() } ?? "" })
    }
}
