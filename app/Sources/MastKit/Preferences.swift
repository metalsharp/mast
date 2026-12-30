// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only

import Foundation

/// What draws a game: one of Mast's engines, or one of the person's own.
public enum Engine: Hashable, Sendable, Codable {
    case mullion, dxvk, d3dMetal, openGL
    case own(String)

    public init?(id: String) {
        switch id {
        case "mullion": self = .mullion
        case "dxvk": self = .dxvk
        case "d3dmetal": self = .d3dMetal
        case "opengl": self = .openGL
        default:
            guard id.hasPrefix("user/"), OwnEngine.isID(String(id.dropFirst(5))) else { return nil }
            self = .own(String(id.dropFirst(5)))
        }
    }

    public var id: String {
        switch self {
        case .mullion: "mullion"
        case .dxvk: "dxvk"
        case .d3dMetal: "d3dmetal"
        case .openGL: "opengl"
        case .own(let id): "user/\(id)"
        }
    }

    /// The value of MAST_BRIDGES for it.
    public var bridges: String {
        switch self {
        case .mullion: "Mullion"
        case .dxvk: "DXVK,MetalVulkan"
        case .d3dMetal: "D3DMetal"
        case .openGL: "WineMetalGL"
        case .own(let id): "user/\(id)"
        }
    }

    public init(from decoder: any Decoder) throws {
        let id = try decoder.singleValueContainer().decode(String.self)
        guard let engine = Engine(id: id) else { throw DecodingError.dataCorrupted(.init(codingPath: decoder.codingPath, debugDescription: "no engine")) }
        self = engine
    }

    public func encode(to encoder: any Encoder) throws {
        var container = encoder.singleValueContainer()
        try container.encode(id)
    }
}

/// What a person chose for one game. `nil` is the choice that all games have.
public struct GameChoice: Sendable, Equatable, Codable {
    public var engine: Engine?
    public var metalHUD: Bool?
    public var rayTracing: Bool?
    public var more = More()
    /// Where DLLs come from, by their names in small letters.
    public var overrides: [String: DLLOrder] = [:]
    /// What is added to the command line that Steam starts the game with.
    public var arguments: String?
    /// Another program than the one that Steam starts, a path from the game's folder on.
    public var start: String?
    /// Whether Mast's own rule for the game counts, see docs/games.md.
    public var rules: Bool?
    /// Whether the program runs as a Linux process. Only for one that the person added.
    public var linux: Bool?
    /// Where the game was last. Its drive may be away while the choices are written.
    public var folder: String?

    public init(engine: Engine? = nil, metalHUD: Bool? = nil, rayTracing: Bool? = nil, more: More = More(), overrides: [String: DLLOrder] = [:], folder: String? = nil) {
        self.engine = engine
        self.metalHUD = metalHUD
        self.rayTracing = rayTracing
        self.more = more
        self.overrides = overrides
        self.folder = folder
    }

    public var isEmpty: Bool { engine == nil && metalHUD == nil && rayTracing == nil && more.isEmpty && overrides.isEmpty && arguments == nil && start == nil && rules == nil && linux == nil }

    /// Arguments as they can be kept, or nil if there are none or too many.
    public static func arguments(_ text: String) -> String? {
        let text = text.trimmingCharacters(in: .whitespaces)
        return text.isEmpty || text.utf8.count > 2000 || !LineFile.canHold(text) ? nil : text
    }

    public init(from decoder: any Decoder) throws {
        let c = try decoder.container(keyedBy: CodingKeys.self)
        engine = try? c.decodeIfPresent(Engine.self, forKey: .engine)
        metalHUD = try? c.decodeIfPresent(Bool.self, forKey: .metalHUD)
        rayTracing = try? c.decodeIfPresent(Bool.self, forKey: .rayTracing)
        more = (try? c.decodeIfPresent(More.self, forKey: .more)) ?? More()
        for (name, order) in (try? c.decodeIfPresent([String: String].self, forKey: .overrides)) ?? [:] {
            if let name = Overrides.dll(name), let order = DLLOrder(rawValue: order) { overrides[name] = order }
        }
        arguments = (try? c.decodeIfPresent(String.self, forKey: .arguments)).flatMap(Self.arguments)
        start = (try? c.decodeIfPresent(String.self, forKey: .start)).flatMap { GameFiles.canStart($0) ? $0 : nil }
        rules = try? c.decodeIfPresent(Bool.self, forKey: .rules)
        linux = try? c.decodeIfPresent(Bool.self, forKey: .linux)
        folder = try? c.decodeIfPresent(String.self, forKey: .folder)
    }
}

/// A game that isn't Steam's and that no launcher in Mast installed: the person added it, or took it over from another app.
public struct OwnGame: Sendable, Equatable, Codable, Identifiable {
    public var id: String
    public var name: String
    public var folder: String
    /// What starts it, a path from the folder on, or nil for the likeliest.
    public var program: String?
    public var store: Launcher?
    public var number = ""
    /// The programs of a folder that has several, and their container. Nil for a game that is one program.
    public var shared: SharedFolder?
    public init(id: String = "own-\(UUID().uuidString.lowercased())", name: String, folder: String, program: String? = nil, store: Launcher? = nil, number: String = "", shared: SharedFolder? = nil) {
        self.id = id; self.name = name; self.folder = folder; self.program = program; self.store = store; self.number = number; self.shared = shared
    }

    /// It is no game only without its id, name or folder. A store that this version doesn't know is none.
    public init(from decoder: any Decoder) throws {
        let c = try decoder.container(keyedBy: CodingKeys.self)
        id = try c.decode(String.self, forKey: .id)
        name = try c.decode(String.self, forKey: .name)
        folder = try c.decode(String.self, forKey: .folder)
        program = try? c.decodeIfPresent(String.self, forKey: .program)
        store = try? c.decodeIfPresent(Launcher.self, forKey: .store)
        number = (try? c.decodeIfPresent(String.self, forKey: .number)) ?? ""
        shared = try? c.decodeIfPresent(SharedFolder.self, forKey: .shared)
    }
}

/// One of a list, or nil if it can't be read.
private struct Readable<T: Decodable>: Decodable {
    let value: T?
    init(from decoder: any Decoder) throws { value = try? T(from: decoder) }
}

public struct Preferences: Sendable, Equatable, Codable {
    public enum Theme: String, Sendable, Codable, CaseIterable { case mast, blue, red }
    public enum Layout: String, Sendable, Codable, CaseIterable { case list, grid }
    public enum Appearance: String, Sendable, Codable, CaseIterable { case system, light, dark }

    public var engine: Engine = .mullion
    public var metalHUD = false
    /// Direct3D 12 on Vulkan has feature level 12_2 only with it, and games such as CONTROL Resonant generate no frames without that.
    public var rayTracing = true
    /// Which of the app's defaults the file was saved with. Before 1 ray tracing was off unless somebody turned it on, and the
    /// file doesn't say whether somebody did, so an older file gets the new default once.
    var defaults = 1
    public var more = More()
    /// What is for the next game alone. It goes when a game has had it. Each change is a new choice, see `NextGame.number`.
    public var next: NextGame?
    public var games: [String: GameChoice] = [:]
    /// Games that aren't Steam's, in the order in which they were added.
    public var own: [OwnGame] = []
    /// Games that come first, and games that aren't listed, by Steam's number.
    public var favourites: [String] = []
    public var hidden: [String] = []
    public var showHidden = false
    public var layout: Layout = .list
    /// Whether pictures that aren't on this Mac are loaded from Steam's public addresses.
    public var loadPictures = true
    public var libraries: [String] = []
    /// The libraries that were there last, for the same reason as a game's folder.
    public var knownLibraries: [String] = []
    public var theme: Theme = .mast
    public var appearance: Appearance = .system
    /// A language of the app's, or nil for the Mac's.
    public var language: String?
    public var framework: String?
    public var automaticUpdates = true
    public var openingAnimation = true
    public var started = false
    /// Mast's own rules for games, for all of them.
    public var rules = true
    /// Whether Windows programs get apps of the Mac's by themselves.
    public var makesApps = true
    /// Whether the app offers to run Linux programs, and the folder with the files of a Linux system that they get as their /.
    public var linux = false
    public var linuxRoot: String?
    /// The launcher whose games were shown last.
    public var shelf = "steam"
    public var vr = VRSettings()

    public var nextEngine: Engine? { get { next?.engine } set { if newValue != next?.engine { next = .made(engine: newValue, watch: next?.watch) } } }
    public var nextWatch: Watch? { get { next?.watch } set { if newValue != next?.watch { next = .made(engine: next?.engine, watch: newValue) } } }

    public init() {}

    /// Each value that is missing or that this version can't read has its default. One bad value doesn't cost the others.
    public init(from decoder: any Decoder) throws {
        self.init()
        let c = try decoder.container(keyedBy: CodingKeys.self)
        func get<T: Decodable>(_ key: CodingKeys, _ value: inout T) { if let read = try? c.decodeIfPresent(T.self, forKey: key) { value = read } }
        get(.engine, &engine)
        get(.metalHUD, &metalHUD)
        defaults = 0
        get(.defaults, &defaults)
        if defaults >= 1 { get(.rayTracing, &rayTracing) }
        defaults = max(defaults, 1)
        get(.more, &more)
        next = try? c.decodeIfPresent(NextGame.self, forKey: .next)
        get(.games, &games)
        // Each by itself, so that one that can't be read doesn't cost the others.
        own = ((try? c.decodeIfPresent([Readable<OwnGame>].self, forKey: .own)) ?? []).compactMap(\.value)
        get(.favourites, &favourites)
        get(.hidden, &hidden)
        get(.showHidden, &showHidden)
        get(.layout, &layout)
        get(.loadPictures, &loadPictures)
        get(.libraries, &libraries)
        get(.knownLibraries, &knownLibraries)
        get(.theme, &theme)
        get(.appearance, &appearance)
        language = try? c.decodeIfPresent(String.self, forKey: .language)
        framework = try? c.decodeIfPresent(String.self, forKey: .framework)
        get(.automaticUpdates, &automaticUpdates)
        get(.openingAnimation, &openingAnimation)
        get(.started, &started)
        get(.rules, &rules)
        get(.makesApps, &makesApps)
        get(.linux, &linux)
        linuxRoot = try? c.decodeIfPresent(String.self, forKey: .linuxRoot)
        get(.shelf, &shelf)
        get(.vr, &vr)
    }
}

/// Keeps the settings in a file outside the app. Values that a newer version put there stay when an older one saves.
public struct PreferencesFile: Sendable {
    public let url: URL
    public init(_ url: URL) { self.url = url }

    /// A file that isn't JSON is set aside, not overwritten.
    public func load() -> Preferences {
        guard let data = try? Data(contentsOf: url) else { return Preferences() }
        if let settings = try? JSONDecoder().decode(Preferences.self, from: data) { return settings }
        let aside = url.deletingLastPathComponent().appending(path: "settings-unreadable.json")
        try? FileManager.default.removeItem(at: aside)
        try? FileManager.default.moveItem(at: url, to: aside)
        return Preferences()
    }

    public func save(_ settings: Preferences) throws {
        let new = try JSONSerialization.jsonObject(with: JSONEncoder().encode(settings)) as? [String: Any] ?? [:]
        var whole = (try? Data(contentsOf: url)).flatMap { try? JSONSerialization.jsonObject(with: $0) as? [String: Any] } ?? [:]
        for key in Preferences.names { whole[key] = new[key] }
        try Files.write(JSONSerialization.data(withJSONObject: whole, options: [.prettyPrinted, .sortedKeys]), to: url)
    }
}

extension Preferences {
    static let names = ["engine", "metalHUD", "rayTracing", "defaults", "more", "next", "games", "own", "favourites", "hidden", "showHidden", "layout", "loadPictures", "libraries", "knownLibraries", "theme", "appearance", "language", "framework",
                        "automaticUpdates", "openingAnimation", "started", "rules", "makesApps", "linux", "linuxRoot", "shelf", "vr"]
}
