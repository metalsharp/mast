// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only

import Foundation

/// What Mast sets up beside a game when the person says yes: dgVoodoo, which makes Direct3D 12 of an old game's Direct3D 9, ReShade with
/// effects that trace light, and AeonSR with DLSS. So far for one game, Transformers: Fall of Cybertron.
///
/// Nothing of the game's is replaced, and nothing that somebody else put there. `mods-installed.json` beside the game names each file that
/// Mast brought: those are brought up to date, and who wants the game as it was takes them away.
public struct GameSetup: Sendable, Equatable {
    public enum Problem: Error, Equatable, Sendable {
        case download(String)
        /// A file of that name is there, and Mast didn't bring it.
        case taken(String)
        case files
    }
    public enum Step: Sendable, Equatable { case download(String), files }

    /// The short name that its players have for it.
    public let name: String
    public let program: URL
    private var folder: URL { program.deletingLastPathComponent() }
    private var list: URL { folder.appending(path: "mods-installed.json") }

    /// Nil if it is no program that Mast has a setup for.
    public init?(program: URL) {
        guard program.lastPathComponent.lowercased() == "tfoc.exe", Files.isFile(program) else { return nil }
        (name, self.program) = ("TFOC", program)
    }
    /// The program may be named, or lie where the game has it.
    public init?(game folder: URL, program: String?) {
        for path in [program, "Binaries/TFOC.exe", "TFOC.exe"].compactMap({ $0 }) { if let found = GameSetup(program: folder.appending(path: path)) { self = found; return } }
        return nil
    }

    public var isDone: Bool { brought.contains("dxgi.dll") && Files.isFile(folder.appending(path: "dxgi.dll")) }
    private var brought: Set<String> { (try? Data(contentsOf: list)).flatMap { try? JSONDecoder().decode(Set<String>.self, from: $0) } ?? [] }

    // Who said no for good.

    private static func refusals(_ places: Places) -> URL { places.support.appending(path: "App/setups-refused.json") }
    private static func refused(_ places: Places) -> [String] { (try? Data(contentsOf: refusals(places))).flatMap { try? JSONDecoder().decode([String].self, from: $0) } ?? [] }
    public func isRefused(_ places: Places) -> Bool { Self.refused(places).contains(program.path) }
    public func refuse(_ places: Places) throws {
        let file = Self.refusals(places)
        try FileManager.default.createDirectory(at: file.deletingLastPathComponent(), withIntermediateDirectories: true)
        try JSONEncoder().encode(Self.refused(places).filter { $0 != program.path } + [program.path]).write(to: file, options: .atomic)
    }

    // iMMERSE Pro and Ultimate are sold, so they come from the person's own copy: a zip, or a folder of them, as they are downloaded.

    /// Looked for beside the game, in the folders over it, and in Downloads. It reads folders, so it isn't for the main thread.
    public func ownEffects(downloads: URL? = FileManager.default.urls(for: .downloadsDirectory, in: .userDomainMask).first) -> [URL] {
        var folders: [URL] = [], at = folder
        while at.path != "/" && at.path != "/Volumes" && folders.count < 8 { folders.append(at); at = at.deletingLastPathComponent() }
        for place in folders + (downloads.map { [$0] } ?? []) {
            let found = ((try? FileManager.default.contentsOfDirectory(at: place, includingPropertiesForKeys: nil)) ?? []).filter {
                let name = $0.lastPathComponent.lowercased()
                return name.contains("immerse") && (name.contains("pro") || name.contains("ultimate")) && ($0.pathExtension.lowercased() == "zip" || Files.isFolder($0))
            }
            // Ultimate has all that Pro has, and goes over it.
            if !found.isEmpty { return found.sorted { $0.lastPathComponent < $1.lastPathComponent } }
        }
        return []
    }

    // Setting it up.

    public static var firstDownload: String { dgVoodoo.name }
    public static var size: Int64 { [dgVoodoo, reShade, aeonSR].reduce(0) { $0 + $1.file.size } + [headers, lumenite, radiant, immerse].reduce(0) { $0 + $1.size } }

    /// Downloads and puts everything beside the game. `work` is a folder for what is only needed meanwhile. `progress` is from 0 to 1.
    public func run(in work: URL, feed: ReleaseFeed = ReleaseFeed(), downloads: URL? = FileManager.default.urls(for: .downloadsDirectory, in: .userDomainMask).first,
                    progress: @escaping @Sendable (Step, Double) -> Void) async throws {
        let manager = FileManager.default
        try? manager.removeItem(at: work)
        defer { try? manager.removeItem(at: work) }
        let own = ownEffects(downloads: downloads)
        // What is in the way is said before anything is loaded.
        for file in ["D3D9.dll", "dxgi.dll", "dgVoodoo.conf", "AeonSR.addon32"] { try free(file) }
        let sets = [Self.headers, Self.lumenite, Self.radiant] + (own.isEmpty ? [Self.immerse] : [])
        let archives = [Self.dgVoodoo, Self.reShade, Self.aeonSR]
        let all = Double(archives.reduce(0) { $0 + $1.file.size } + sets.reduce(0) { $0 + $1.size })
        var had = 0.0
        func load(_ name: String, _ file: Release.Asset, to place: URL) async throws {
            let before = had
            progress(.download(name), 0.9 * before / all)
            do { try await feed.download(file, to: place) { progress(.download(name), 0.9 * (before + Double(file.size) * $0) / all) } }
            catch is CancellationError { throw CancellationError() }
            catch { try Task.checkCancellation(); throw Problem.download(name) }
            try Task.checkCancellation()
            had += Double(file.size)
        }
        for archive in archives { try await load(archive.name, archive.file, to: work.appending(path: archive.file.name)) }
        for set in sets { for (path, file) in set.files { try await load(set.name, file, to: work.appending(path: "effects/\(path)")) } }
        progress(.files, 0.92)
        do { try await Command.aside { try place(from: work, own: own) } } catch let problem as Problem { throw problem } catch { throw Problem.files }
        progress(.files, 1)
    }

    private func free(_ path: String) throws {
        if manager.fileExists(atPath: folder.appending(path: path).path), !brought.contains(path) { throw Problem.taken(path) }
    }
    private var manager: FileManager { .default }

    private func place(from work: URL, own: [URL]) throws {
        func unpack(_ zip: URL, _ to: URL) throws {
            try manager.createDirectory(at: to, withIntermediateDirectories: true)
            // ReShade's installer is a program with a zip after it, of which unzip says with 1 that something comes before.
            let program = zip.pathExtension.lowercased() == "exe"
            let result = try program ? Command.run("/usr/bin/unzip", ["-qq", "-o", zip.path, "-d", to.path]) : Command.run("/usr/bin/ditto", ["-x", "-k", zip.path, to.path])
            guard result.code == 0 || program && result.code == 1 else { throw Problem.files }
        }
        let dg = work.appending(path: "dg"), shade = work.appending(path: "shade"), aeon = work.appending(path: "aeon"), effects = work.appending(path: "effects")
        try unpack(work.appending(path: Self.dgVoodoo.file.name), dg)
        try unpack(work.appending(path: Self.reShade.file.name), shade)
        try unpack(work.appending(path: Self.aeonSR.file.name), aeon)

        // Where each file goes, and from where.
        var plan: [(to: String, from: URL)] = [("D3D9.dll", dg.appending(path: "MS/x86/D3D9.dll")), ("dxgi.dll", shade.appending(path: "ReShade32.dll"))]
        for file in ["AeonSR.addon32", "AeonSR.addonfx", "AeonSRHost.exe", "AeonSRPrebuild.exe"] { plan.append((file, aeon.appending(path: file))) }
        for part in ["runtime", "ngxshim"] { plan += files(in: aeon.appending(path: part)).map { ("\(part)/\($0)", aeon.appending(path: "\(part)/\($0)")) } }
        plan += files(in: effects).map { ("reshade-shaders/\($0)", effects.appending(path: $0)) }
        for (i, item) in own.enumerated() {
            let to = work.appending(path: "own/\(i)")
            if Files.isFolder(item) { try manager.createDirectory(at: to, withIntermediateDirectories: true); for zip in files(in: item) where zip.lowercased().hasSuffix(".zip") { try unpack(item.appending(path: zip), to) } }
            else { try unpack(item, to) }
            // A zip of zips.
            for zip in files(in: to) where zip.lowercased().hasSuffix(".zip") { try unpack(to.appending(path: zip), to) }
            for file in files(in: to) {
                let parts = file.split(separator: "/").map(String.init)
                if let at = parts.firstIndex(where: { ["Shaders", "Textures"].contains($0) }), at + 1 < parts.count, !parts.contains("__MACOSX") {
                    plan.append(("reshade-shaders/" + parts[at...].joined(separator: "/"), to.appending(path: file)))
                } else if file.hasSuffix(".addon32"), !parts.contains("__MACOSX") { plan.append((parts.last!, to.appending(path: file))) }
            }
        }
        // The last one of a name counts.
        let last = Dictionary(plan.map { ($0.to, $0.from) }) { $1 }
        // Without this file the copy was none: then there would be no effect to trace light.
        if !own.isEmpty, last["reshade-shaders/Shaders/MartysMods_LAUNCHPAD.fx"] == nil { throw Problem.files }
        for path in last.keys { try free(path) }
        try free("dgVoodoo.conf")

        var done = brought
        func wrote(_ path: String) throws { done.insert(path); try JSONEncoder().encode(done.sorted()).write(to: list, options: .atomic) }
        func put(_ path: String, _ data: Data) throws {
            let to = folder.appending(path: path)
            try manager.createDirectory(at: to.deletingLastPathComponent(), withIntermediateDirectories: true)
            try data.write(to: to, options: .atomic)
            try wrote(path)
        }
        for (path, from) in last.sorted(by: { $0.key < $1.key }) where path != "dxgi.dll" { try put(path, Data(contentsOf: from, options: .mappedIfSafe)) }
        try put("dgVoodoo.conf", Self.dgVoodooSettings(Data(contentsOf: dg.appending(path: "dgVoodoo.conf"))))
        // What a person may change stays as it is.
        let traces = last["reshade-shaders/Shaders/MartysMods_RTGI.fx"] != nil
        for (path, text) in [("ReShade.ini", Self.reShadeSettings), ("ReShadePreset.ini", Self.preset(tracing: traces)), ("AeonSR.ini", Self.aeonSettings)]
        where !manager.fileExists(atPath: folder.appending(path: path).path) { try put(path, Data(text.utf8)) }
        // ReShade comes last: without it the setup isn't done.
        try put("dxgi.dll", Data(contentsOf: last["dxgi.dll"]!))
    }

    /// The files in a folder, as paths from there.
    private func files(in folder: URL) -> [String] {
        ((try? manager.subpathsOfDirectory(atPath: folder.path)) ?? []).filter { Files.isFile(folder.appending(path: $0)) && !$0.hasSuffix(".DS_Store") }.sorted()
    }

    /// Its own file with Direct3D 12 for what comes out, and without the watermark.
    static func dgVoodooSettings(_ data: Data) throws -> Data {
        var text = String(decoding: data, as: UTF8.self)
        for (key, value) in [("OutputAPI", "d3d12_fl12_0"), ("dgVoodooWatermark", "false"), ("3DfxWatermark", "false"), ("VRAM", "4096")] {
            guard let line = text.range(of: "(?m)^\(key)[ \\t]*=[^\\r\\n]*", options: .regularExpression) else { throw Problem.files }
            text.replaceSubrange(line, with: "\(key) = \(value)")
        }
        return Data(text.utf8)
    }
    private static func lines(_ all: [String]) -> String { all.map { $0 + "\r\n" }.joined() }
    static let reShadeSettings = lines(["[GENERAL]", #"EffectSearchPaths=.\reshade-shaders\Shaders\**"#, #"TextureSearchPaths=.\reshade-shaders\Textures\**"#, #"PresetPath=.\ReShadePreset.ini"#,
        "PreprocessorDefinitions=RESHADE_DEPTH_LINEARIZATION_FAR_PLANE=1000.0,RESHADE_DEPTH_INPUT_IS_UPSIDE_DOWN=0,RESHADE_DEPTH_INPUT_IS_REVERSED=0,RESHADE_DEPTH_INPUT_IS_LOGARITHMIC=0",
        "", "[OVERLAY]", "TutorialProgress=4", "", "[SCREENSHOT]", #"SavePath=.\reshade-screenshots"#, "FileFormat=1"])
    /// RTGI traces light and is in Pro and Ultimate; MXAO is what the free part has for it. The other effects are there to be switched on.
    static func preset(tracing: Bool) -> String {
        lines(["Techniques=" + ["MartysMods_Launchpad@MartysMods_LAUNCHPAD.fx", tracing ? "MartysMods_RTGI@MartysMods_RTGI.fx" : "MartysMods_MXAO@MartysMods_MXAO.fx",
                                "MartysMods_AntiAliasing_Prepass@MartysMods_SMAA.fx", "MartysMods_AntiAliasing@MartysMods_SMAA.fx"].joined(separator: ",")])
    }
    /// DLSS at the game's own resolution.
    static let aeonSettings = lines(["[AeonSR]", "Enabled=1", "Upscaler=0", "UpscaleMode=0"])

    /// ReShade keeps the code of its effects in the container. What Mast's compiler made before it could do RTGI's loops would hang the GPU.
    public func clearEffects(in container: URL) {
        let users = container.appending(path: "Users")
        for user in (try? manager.contentsOfDirectory(atPath: users.path)) ?? [] {
            let kept = users.appending(path: "\(user)/AppData/Local/Temp/ReShade")
            for file in (try? manager.contentsOfDirectory(atPath: kept.path)) ?? [] where file.hasPrefix("reshade-") { try? manager.removeItem(at: kept.appending(path: file)) }
        }
    }
}
