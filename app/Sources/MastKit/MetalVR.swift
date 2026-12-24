// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only

import Foundation

/// MetalVR, a program of its own that drives headsets: Mast installs it when a person asks for it, starts its server, and shows it to
/// SteamVR and to games. See its own docs/STEAMVR.md for what each setting below is for.
public struct MetalVR: Sendable {
    public enum Problem: Error, Equatable, Sendable { case damaged, notInstalled, steamRuns, noSteam, noSteamVR, didNotStart, registry, files }

    public static let version = "0.4.0"
    public static let release = Release.Asset(
        name: "metalvr-0.4.0-macos-arm64.tar.gz", size: 36_908_316,
        browser_download_url: URL(string: "https://github.com/metalsharp/MetalVR/releases/download/v0.4.0/metalvr-0.4.0-macos-arm64.tar.gz")!,
        digest: "sha256:5b054e0bf8cfb85d94c26a371c50ffb9aac23f539840a1b8aa5fc3e7dae5f42f")
    public static let port: UInt16 = 37913
    /// SteamVR's number at Steam.
    public static let steamVR = "250820"

    let places: Places
    public init(places: Places) { self.places = places }

    public var folder: URL { places.support.appending(path: "MetalVR") }
    var server: URL { folder.appending(path: "bin/metalvrd") }
    public var log: URL { places.logs.appending(path: "metalvr.log") }
    /// `MetalVR 0.4.0 (…)` in its own words, without the first.
    public var installed: String? {
        guard FileManager.default.isExecutableFile(atPath: server.path) else { return nil }
        let text = Files.data(folder.appending(path: "lib/metalvr/VERSION"), limit: 4096).map { String(decoding: $0, as: UTF8.self) } ?? ""
        return text.split(whereSeparator: \.isWhitespace).dropFirst().first.map(String.init) ?? "?"
    }

    // Installing.

    /// Puts what an archive has in place of what was there. The archive was compared with its digest when it was loaded.
    public func install(_ archive: URL) throws {
        let new = places.support.appending(path: ".MetalVR-\(UUID().uuidString)")
        defer { try? FileManager.default.removeItem(at: new) }
        try FileManager.default.createDirectory(at: new, withIntermediateDirectories: true)
        guard let result = try? Command.run("/usr/bin/tar", ["-xzf", archive.path, "-C", new.path]), result.code == 0 else { throw Problem.damaged }
        guard let name = Files.names(in: new).first, FileManager.default.isExecutableFile(atPath: new.appending(path: name + "/bin/metalvrd").path),
              Files.isFile(new.appending(path: name + "/lib/metalvr/x86_64-windows/metalvr_openxr.dll")) else { throw Problem.damaged }
        do { try Files.exchange(new.appending(path: name), with: folder) } catch { throw Problem.files }
    }
    public func remove() throws { try FileManager.default.removeItem(at: folder) }

    // The server.

    /// Whether a server answers, this one or another app's.
    public static func isRunning(port: UInt16 = port) -> Bool {
        let socket = Darwin.socket(AF_INET, SOCK_STREAM, 0)
        guard socket >= 0 else { return false }
        defer { close(socket) }
        var address = sockaddr_in()
        address.sin_family = sa_family_t(AF_INET)
        address.sin_port = port.bigEndian
        address.sin_addr.s_addr = UInt32(0x7F000001).bigEndian
        return withUnsafePointer(to: &address) { $0.withMemoryRebound(to: sockaddr.self, capacity: 1) { connect(socket, $0, socklen_t(MemoryLayout<sockaddr_in>.size)) } } == 0
    }

    /// ALVR's name for a headset, as the headset shows it.
    public static func isClient(_ name: String) -> Bool {
        !name.isEmpty && name.utf8.count < 128 && name.utf8.allSatisfy { (48...57).contains($0) || (65...90).contains($0) || (97...122).contains($0) || "._-".utf8.contains($0) }
    }

    func arguments(_ settings: VRSettings, logo: URL?) -> [String] {
        guard let headset = settings.headset else { return [] }
        var all = ["--driver", headset.driver.rawValue, "--config-dir", folder.deletingLastPathComponent().appending(path: "MetalVR Settings").path]
        if headset.isWireless {
            all += ["--headset", headset.rawValue]
            if Self.isClient(settings.client) { all += ["--trust", settings.client] }
        }
        if let logo { all += ["--home-logo", logo.path] }
        return all + ["--verbose"]
    }

    /// Starts the server and waits until it answers. `logo` is what the home in the headset shows.
    public func start(_ settings: VRSettings, logo: URL?) throws {
        guard installed != nil else { throw Problem.notInstalled }
        if Self.isRunning() { return }
        try? FileManager.default.createDirectory(at: places.logs, withIntermediateDirectories: true)
        _ = FileManager.default.createFile(atPath: log.path, contents: nil)
        let process = Process(), out = try? FileHandle(forWritingTo: log)
        process.executableURL = server
        process.arguments = arguments(settings, logo: logo)
        process.standardInput = FileHandle.nullDevice
        process.standardOutput = out ?? FileHandle.nullDevice
        process.standardError = out ?? FileHandle.nullDevice
        do { try process.run() } catch { throw Problem.didNotStart }
        for _ in 0..<120 {
            if Self.isRunning() { return }
            guard process.isRunning else { break }
            usleep(100_000)
        }
        if process.isRunning { process.interrupt() }
        throw Problem.didNotStart
    }

    /// The server lets go of the headset, and turns its display off, when it is interrupted.
    public func stop() {
        let path = "^" + NSRegularExpression.escapedPattern(for: server.path)
        _ = try? Command.run("/usr/bin/pkill", ["-INT", "-f", path])
        for _ in 0..<50 where Self.isRunning() { usleep(100_000) }
    }

    // SteamVR and games.

    static let inside = "Program Files/MetalVR"
    static let windows = #"C:\Program Files\MetalVR"#

    /// Where SteamVR says what it loads. It is there after SteamVR's first start.
    static func paths(_ root: URL) -> URL { root.appending(path: "Users/User/AppData/Local/openvr/openvrpaths.vrpath") }

    /// Whether SteamVR in this container gets MetalVR's headset.
    public static func isSetUp(_ root: URL) -> Bool {
        guard let paths = json(Self.paths(root)) else { return false }
        return Files.isFile(root.appending(path: inside + "/metalvr_openxr.json")) && drivers(paths).contains { $0.lowercased() == (windows + #"\steamvr\metalvr"#).lowercased() }
    }

    private static func json(_ url: URL) -> [String: Any]? {
        guard var data = Files.data(url, limit: 16 << 20) else { return nil }
        if data.starts(with: [0xEF, 0xBB, 0xBF]) { data = data.dropFirst(3) }
        return (try? JSONSerialization.jsonObject(with: Data(data))) as? [String: Any]
    }
    private static func drivers(_ paths: [String: Any]) -> [String] { paths["external_drivers"] as? [String] ?? [] }
    private static func write(_ json: [String: Any], to url: URL) throws {
        try Files.write(JSONSerialization.data(withJSONObject: json, options: [.prettyPrinted, .sortedKeys, .withoutEscapingSlashes]), to: url)
    }

    /// Gives a container MetalVR's part for Windows programs, tells OpenXR and SteamVR of it, and sets what SteamVR needs with it.
    /// Nothing may run in the container: SteamVR writes its settings when it ends.
    public func setUp(_ steam: Launcher.Installed, framework: Framework) throws {
        guard installed != nil else { throw Problem.notInstalled }
        let root = steam.root
        guard SteamState(steam).use() == .none else { throw Problem.steamRuns }
        guard Self.json(Self.paths(root)) != nil else { throw Problem.noSteamVR }
        let own = root.appending(path: Self.inside), new = root.appending(path: "Program Files/.MetalVR-new")
        try? FileManager.default.removeItem(at: new)
        do {
            try Files.copyWhole(folder.appending(path: "lib/metalvr/x86_64-windows"), to: new)
            // SteamVR takes a driver's name from its folder's.
            try Files.copyWhole(folder.appending(path: "lib/metalvr/steamvr/metalvr"), to: new.appending(path: "steamvr/metalvr"))
            try Files.exchange(new, with: own)
        } catch { throw Problem.files }
        try? FileManager.default.removeItem(at: new)
        let reg = framework.folder.appending(path: "Resources/system/Windows/System32/reg.exe").path
        let arguments = ["run", "--container", steam.container, reg, "add", #"HKLM\Software\Khronos\OpenXR\1"#, "/v", "ActiveRuntime", "/t", "REG_SZ", "/d", Self.windows + #"\metalvr_openxr.json"#, "/f"]
        guard let result = try? Command.run(framework.command.path, arguments), result.code == 0 else { throw Problem.registry }
        try Self.tellSteamVR(root, program: steam.program)
    }

    /// Adds the driver to those that SteamVR loads, and writes the settings it needs. All else in both files stays.
    static func tellSteamVR(_ root: URL, program: URL) throws {
        guard var paths = json(Self.paths(root)) else { throw Problem.noSteamVR }
        let driver = windows + #"\steamvr\metalvr"#
        paths["external_drivers"] = drivers(paths).filter { !$0.lowercased().hasSuffix(#"\metalvr"#) } + [driver]
        do {
            try write(paths, to: Self.paths(root))
            let file = program.deletingLastPathComponent().appending(path: "config/steamvr.vrsettings")
            var settings = json(file) ?? [:]
            func put(_ part: String, _ values: [String: Any]) { settings[part] = (settings[part] as? [String: Any] ?? [:]).merging(values) { _, new in new } }
            // No picture of Windows' desktop in the headset, and no fading to one colour when a frame is late.
            put("dashboard", ["showDesktop": false, "enableWindowView": false, "useNewDesktop": false])
            put("steamvr", ["doNotFadeToGrid": true, "forceFadeOnBadTracking": false, "allowDisplayLockedMode": true])
            // SteamVR keeps out a driver that was loaded when it crashed, until this is gone.
            if var block = settings["driver_metalvr"] as? [String: Any] { block["blocked_by_safe_mode"] = nil; settings["driver_metalvr"] = block.isEmpty ? nil : block }
            try FileManager.default.createDirectory(at: file.deletingLastPathComponent(), withIntermediateDirectories: true)
            try write(settings, to: file)
        } catch { throw Problem.files }
    }

    /// The step that makes macOS show a headset's display, which only an administrator can do: a command for Terminal, or nil if the
    /// headset needs none.
    public func displayCommand(_ headset: Headset) -> String? {
        guard headset.driver == .rift || headset.driver == .lighthouse else { return nil }
        return "'\(folder.appending(path: "bin/metalvr").path.replacingOccurrences(of: "'", with: #"'\''"#))' display \(headset.driver.rawValue)"
    }
}
