// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only

import Darwin
import Foundation

/// The Steam bridge: `Resources/steambridge.exe`, a Windows program. For a game that Mast runs with a Linux process beside it, the
/// host copy runs in Steam's container beside Steam and the fake copy in the game's own container around the game. The two are
/// joined over 127.0.0.1, see docs/steam-bridge.md.
public struct SteamBridge: Sendable {
    public let framework: Framework
    public init(_ framework: Framework) { self.framework = framework }
    public var program: URL { framework.folder.appending(path: "Resources/steambridge.exe") }
    public var exists: Bool { Files.isFile(program) }
}

/// What starts for a game in the bridge: the host beside Steam, the fake around the game, and the port between them.
public struct BridgeStarts: Sendable {
    public let host: Start
    public let fake: Start
    public let port: Int
}

extension SteamBridge {
    /// The program that starts: the person's choice if it is one for Windows, else the anti-cheat's launcher if the game has one (as
    /// Easy Anti-Cheat's `start_protected_game.exe` or `RocketLeague_EAC.exe`), else the likeliest of the folder.
    public static func program(of game: Game, choice: GameChoice) -> String? {
        let programs = GameFiles(in: game.folder).programs.filter(GameFiles.canStart)
        if let named = choice.start, named.lowercased().hasSuffix(".exe"), programs.contains(named) { return named }
        if Stores.hasAntiCheat(game.folder), let launcher = programs.first(where: { path in
            let name = path.lowercased()
            return name.contains("start_protected_game") || name.contains("eac")
        }) { return launcher }
        return choice.start ?? game.program ?? Stores.program(in: game.folder)
    }

    /// The starts for a game of Steam's: the host in Steam's container, the fake in the game's own. The game's container is granted
    /// the library that the game is in, `steam_appid.txt` is put beside the game's program, and a port is picked.
    public func starts(steam: Launcher.Installed, game: Game, library: SteamLibrary, choice: GameChoice, places: Places) -> BridgeStarts? {
        guard exists, let path = Self.program(of: game, choice: choice) else { return nil }
        let program = Files.real(game.folder).appending(path: path)
        guard Files.isFile(program), let id = framework.container(of: program) else { return nil }
        let container = places.containers.appending(path: id)
        guard Steam.grant(library.folder, to: container) != nil, let windows = Steam.windowsPath(program, container: container), let port = Self.freePort() else { return nil }
        // Steam's own file for the game, so that SteamAPI_RestartAppIfNecessary doesn't hand the game back to Steam.
        try? Files.write(Data(game.app.utf8), to: program.deletingLastPathComponent().appending(path: "steam_appid.txt"))
        let host = Start(program: self.program, container: steam.container, arguments: ["host", String(port), "--once"])
        let fake = Start(program: self.program, container: id, arguments: ["fake", "127.0.0.1:\(port)", "--appid", game.app, "--", windows] + (choice.arguments.map(Start.words) ?? []))
        return BridgeStarts(host: host, fake: fake, port: port)
    }

    /// A port on 127.0.0.1 that is free now.
    static func freePort() -> Int? {
        let fd = socket(AF_INET, SOCK_STREAM, 0)
        guard fd >= 0 else { return nil }
        defer { close(fd) }
        var addr = sockaddr_in()
        addr.sin_len = UInt8(MemoryLayout<sockaddr_in>.size)
        addr.sin_family = sa_family_t(AF_INET)
        addr.sin_addr.s_addr = in_addr_t(0x7F00_0001).bigEndian
        var size = socklen_t(MemoryLayout<sockaddr_in>.size)
        let bound = withUnsafePointer(to: &addr) { $0.withMemoryRebound(to: sockaddr.self, capacity: 1) { bind(fd, $0, size) } }
        guard bound == 0 else { return nil }
        let named = withUnsafeMutablePointer(to: &addr) { $0.withMemoryRebound(to: sockaddr.self, capacity: 1) { getsockname(fd, $0, &size) } }
        guard named == 0, addr.sin_port != 0 else { return nil }
        return Int(UInt16(bigEndian: addr.sin_port))
    }
}
