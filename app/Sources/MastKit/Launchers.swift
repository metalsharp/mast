// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only

import Foundation

/// The stores' own programs, which install games and start them.
public enum Launcher: String, Sendable, Codable, CaseIterable, Identifiable {
    case steam, ubisoft, ea, epic, battlenet, rockstar, gog
    public var id: String { rawValue }

    public var name: String {
        switch self {
        case .steam: "Steam"
        case .ubisoft: "Ubisoft Connect"
        case .ea: "EA app"
        case .epic: "Epic Games"
        case .battlenet: "Battle.net"
        case .rockstar: "Rockstar Games"
        case .gog: "GOG Galaxy"
        }
    }

    /// For a tab.
    public var shortName: String {
        switch self { case .steam: "Steam"; case .ubisoft: "Ubisoft"; case .ea: "EA"; case .epic: "Epic"; case .battlenet: "Battle.net"; case .rockstar: "Rockstar"; case .gog: "GOG" }
    }

    /// Where its program is on C:, the likeliest first.
    var programs: [String] {
        switch self {
        case .steam: Steam.installs.map { $0 + "/steam.exe" }
        case .ubisoft: ["UbisoftConnect.exe", "upc.exe"].map { "Program Files (x86)/Ubisoft/Ubisoft Game Launcher/" + $0 }
        case .ea: ["EALauncher.exe", "EADesktop.exe"].map { "Program Files/Electronic Arts/EA Desktop/EA Desktop/" + $0 }
        case .epic: ["Program Files/Epic Games/Launcher/Portal/Binaries/Win64", "Program Files (x86)/Epic Games/Launcher/Portal/Binaries/Win64",
                     "Program Files (x86)/Epic Games/Launcher/Portal/Binaries/Win32"].map { $0 + "/EpicGamesLauncher.exe" }
        case .battlenet: ["Program Files (x86)/Battle.net/Battle.net Launcher.exe", "Program Files (x86)/Battle.net/Battle.net.exe"]
        case .rockstar: ["Program Files/Rockstar Games/Launcher/Launcher.exe"]
        case .gog: ["Program Files (x86)/GOG Galaxy/GalaxyClient.exe"]
        }
    }

    /// The store's own address for its Windows installer. A page of theirs would offer a Mac the program for Macs.
    public var installer: URL {
        let address = switch self {
        case .steam: "https://cdn.cloudflare.steamstatic.com/client/installer/SteamSetup.exe"
        case .ubisoft: "https://static3.cdn.ubi.com/orbit/launcher_installer/UbisoftConnectInstaller.exe"
        case .ea: "https://origin-a.akamaihd.net/EA-Desktop-Client-Download/installer-releases/EAappInstaller.exe"
        case .epic: "https://launcher-public-service-prod06.ol.epicgames.com/launcher/api/installer/download/EpicGamesLauncherInstaller.msi"
        case .battlenet: "https://us.battle.net/download/getInstaller?os=win&installer=Battle.net-Setup.exe"
        case .rockstar: "https://gamedownloads.rockstargames.com/public/installer/Rockstar-Games-Launcher.exe"
        case .gog: "https://webinstallers.gog-statics.com/download/GOG_Galaxy_2.0.exe"
        }
        return URL(string: address)!
    }

    /// What starts one of its games, by the launcher's own way for that; `nil` if there is none. A launcher that isn't signed in asks for it.
    public func startArguments(_ id: String) -> [String]? {
        guard !id.isEmpty, id.utf8.allSatisfy({ (48...57).contains($0) || (65...90).contains($0) || (97...122).contains($0) || "-_.:".utf8.contains($0) }) else { return nil }
        switch self {
        case .steam: return UInt32(id) == nil ? nil : ["-applaunch", id]
        case .ubisoft: return UInt32(id) == nil ? nil : ["uplay://launch/\(id)/0"]
        case .epic: return ["com.epicgames.launcher://apps/\(id.replacingOccurrences(of: ":", with: "%3A"))?action=launch&silent=true"]
        case .battlenet, .ea, .rockstar, .gog: return nil
        }
    }

    /// One that is installed in one of Mast's containers.
    public struct Installed: Sendable, Equatable, Identifiable {
        public let launcher: Launcher
        public let program: URL
        /// The container's name, and its folder, which its programs see as C:.
        public let container: String
        public let root: URL
        public var id: String { container + "/" + launcher.rawValue }
    }

    static func program(of launcher: Launcher, in root: URL) -> URL? {
        launcher.programs.lazy.map { root.appending(path: $0) }.first(where: Files.isFile)
    }

    /// Those in Mast's containers, one of each.
    public static func installed(in places: Places) -> [Installed] {
        let containers = Files.names(in: places.containers)
        return allCases.compactMap { launcher in
            containers.lazy.compactMap { name in
                let root = places.containers.appending(path: name)
                return program(of: launcher, in: root).map { Installed(launcher: launcher, program: $0, container: name, root: root) }
            }.first
        }
    }
}
