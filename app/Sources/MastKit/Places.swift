// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only

import Foundation

/// Where everything is that has to outlive the app: Mast's folder in Application Support, never the app's bundle.
public struct Places: Sendable, Equatable {
    public let support: URL
    /// Where drives appear, which tests replace.
    public let volumes: URL

    public init(support: URL, volumes: URL = URL(filePath: "/Volumes")) {
        self.support = support
        self.volumes = volumes
    }

    /// MAST_APP_SUPPORT names another folder, for tests and pictures.
    public static func standard(_ environment: [String: String] = ProcessInfo.processInfo.environment) -> Places {
        let volumes = environment["MAST_APP_VOLUMES"].map { URL(filePath: $0) } ?? URL(filePath: "/Volumes")
        if let given = environment["MAST_APP_SUPPORT"], !given.isEmpty { return Places(support: URL(filePath: given), volumes: volumes) }
        let library = FileManager.default.urls(for: .applicationSupportDirectory, in: .userDomainMask)[0]
        return Places(support: library.appending(path: "Mast"), volumes: volumes)
    }

    public var settings: URL { support.appending(path: "App/settings.json") }
    public var updates: URL { support.appending(path: "App/Updates") }
    public var choices: URL { support.appending(path: "choices.conf") }
    public var lastGame: URL { support.appending(path: "last-game.conf") }
    public var engines: URL { support.appending(path: "Engines") }
    public var toolkit: URL { support.appending(path: "D3DMetal") }
    /// MAST_CONTAINERS names another folder for the core, and so here.
    public var containers: URL {
        if let given = ProcessInfo.processInfo.environment["MAST_CONTAINERS"], !given.isEmpty { return URL(filePath: given) }
        return support.appending(path: "Containers")
    }
}
