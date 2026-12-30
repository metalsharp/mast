// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only

import Darwin
import Foundation

/// Where everything is that has to outlive the app: Mast's folder in Application Support, never the app's bundle.
public struct Places: Sendable, Equatable {
    public let support: URL
    /// Where drives appear, which tests replace.
    public let volumes: URL
    /// Mast's folder in Caches, with the engines' caches, the translations and the app's pictures.
    public let caches: URL
    /// Where Metal's own caches are for programs whose caches are on another disk: see `metal_folder` in host/bridge.c.
    public let metal: URL
    /// Where Apple's D3DMetal keeps shaders for every program that uses it, Mast's or not: a folder with the program's name.
    public let d3dMetal: URL
    public let logs: URL
    /// The person's folder, where other apps have theirs.
    public let home: URL

    /// Without the last five they are in `support`, as tests and pictures have them.
    public init(support: URL, volumes: URL = URL(filePath: "/Volumes"), caches: URL? = nil, metal: URL? = nil, d3dMetal: URL? = nil, logs: URL? = nil, home: URL? = nil) {
        self.support = support
        self.volumes = volumes
        self.caches = caches ?? support.appending(path: "Caches")
        self.metal = metal ?? support.appending(path: "Metal")
        self.d3dMetal = d3dMetal ?? support.appending(path: "d3dm")
        self.logs = logs ?? support.appending(path: "Logs")
        self.home = home ?? support.appending(path: "Home")
    }

    /// MAST_APP_SUPPORT names another folder, for tests and pictures.
    public static func standard(_ environment: [String: String] = ProcessInfo.processInfo.environment) -> Places {
        let volumes = environment["MAST_APP_VOLUMES"].map { URL(filePath: $0) } ?? URL(filePath: "/Volumes")
        if let given = environment["MAST_APP_SUPPORT"], !given.isEmpty { return Places(support: URL(filePath: given), volumes: volumes) }
        let library = FileManager.default.urls(for: .libraryDirectory, in: .userDomainMask)[0]
        var folder = [CChar](repeating: 0, count: Int(PATH_MAX))
        confstr(_CS_DARWIN_USER_CACHE_DIR, &folder, folder.count)
        let own = String(decoding: folder.prefix { $0 != 0 }.map { UInt8(bitPattern: $0) }, as: UTF8.self)
        return Places(support: library.appending(path: "Application Support/Mast"), volumes: volumes, caches: library.appending(path: "Caches/Mast"),
                      metal: URL(filePath: own).appending(path: "Mast"), d3dMetal: URL(filePath: own).appending(path: "d3dm"), logs: library.appending(path: "Logs/Mast"),
                      home: FileManager.default.homeDirectoryForCurrentUser)
    }

    public var settings: URL { support.appending(path: "App/settings.json") }
    public var updates: URL { support.appending(path: "App/Updates") }
    /// Where the app was, and which one, when it last put in order what points to it: Surroundings.swift.
    public var place: URL { support.appending(path: "App/place.json") }
    /// The job of launchd's that renews the apps of Windows programs: host/launchers.m.
    public var job: URL { home.appending(path: "Library/LaunchAgents/framework.mast.apps.plist") }
    public var choices: URL { support.appending(path: "choices.conf") }
    public var lastGame: URL { support.appending(path: "last-game.conf") }
    public var nextUsed: URL { support.appending(path: "next-used.conf") }
    public var shaders: URL { caches.appending(path: "Bridges") }
    public var translations: URL { caches.appending(path: "Translations") }
    /// Pictures of games from Steam, which can be loaded again, and those that the person chose, which can't.
    public var pictures: URL { caches.appending(path: "App/Pictures") }
    /// What Terminal opens for Linux programs.
    public var linux: URL { caches.appending(path: "App/Linux") }
    public var ownPictures: URL { support.appending(path: "App/Pictures") }
    public var engines: URL { support.appending(path: "Engines") }
    /// Games that were taken over from another app and belong to no launcher in Mast.
    public var games: URL { support.appending(path: "Games") }
    /// The D3DMetal that games get, and the others that the person keeps, each in a folder with its version's name.
    public var toolkit: URL { support.appending(path: "D3DMetal") }
    public var toolkits: URL { support.appending(path: "D3DMetal Versions") }
    /// MAST_CONTAINERS names another folder for the core, and so here.
    public var containers: URL {
        if let given = ProcessInfo.processInfo.environment["MAST_CONTAINERS"], !given.isEmpty { return URL(filePath: given) }
        return support.appending(path: "Containers")
    }
    /// The game folders with several programs, where the core looks for them.
    public var folders: URL { containers.deletingLastPathComponent().appending(path: "folders.conf") }
}
