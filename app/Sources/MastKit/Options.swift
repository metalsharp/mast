// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only

import Foundation

/// A size of the screen that a game is told, `1600x900`. None is the display's own.
public struct ScreenSize: Sendable, Hashable, Codable, CustomStringConvertible {
    public let width: Int, height: Int
    public static let display = ScreenSize(width: 0, height: 0)
    public static let common = [(1280, 720), (1280, 800), (1600, 900), (1920, 1080), (1920, 1200), (2560, 1440), (3440, 1440), (3840, 2160)].map { ScreenSize(width: $0.0, height: $0.1) }

    private init(width: Int, height: Int) { self.width = width; self.height = height }
    /// As a person types it, with an x, a × or a * between the numbers.
    public init?(_ text: String) {
        let parts = text.lowercased().split(omittingEmptySubsequences: false) { "x×*".contains($0) }.map { Int($0.trimmingCharacters(in: .whitespaces)) }
        guard parts.count == 2, let width = parts[0], let height = parts[1], (320...16384).contains(width), (200...16384).contains(height) else { return nil }
        self.init(width: width, height: height)
    }
    public var description: String { self == .display ? "default" : "\(width)x\(height)" }

    public init(from decoder: any Decoder) throws {
        let text = try decoder.singleValueContainer().decode(String.self)
        guard let size = text == "default" ? .display : ScreenSize(text) else { throw DecodingError.dataCorrupted(.init(codingPath: decoder.codingPath, debugDescription: "no size")) }
        self = size
    }
    public func encode(to encoder: any Encoder) throws {
        var container = encoder.singleValueContainer()
        try container.encode(description)
    }
}

/// How a game is shown and what Windows it is told, by the core's own words, see app/CORE.md. `nil` is not chosen, as in `More`.
public struct Options: Sendable, Equatable, Codable {
    public enum Display: String, Sendable, Codable, CaseIterable { case game, window, full }
    public enum Retina: String, Sendable, Codable, CaseIterable { case usual, yes, no }
    /// The first is what Mast says by itself.
    public enum Windows: String, Sendable, Codable, CaseIterable { case w11 = "11", w10 = "10", w81 = "8.1", w8 = "8", w7 = "7", vista, xp }

    public var screen: ScreenSize?
    public var display: Display?
    public var retina: Retina?
    public var windows: Windows?
    /// How many processors the game sees, 0 for all.
    public var cores: Int?
    public var low: Bool?
    /// What happens to the game's windows and the display, in Mast's folder of logs.
    public var log: Bool?

    public init() {}

    /// One bad value doesn't cost the others.
    public init(from decoder: any Decoder) throws {
        let c = try decoder.container(keyedBy: CodingKeys.self)
        screen = try? c.decodeIfPresent(ScreenSize.self, forKey: .screen)
        display = try? c.decodeIfPresent(Display.self, forKey: .display)
        retina = try? c.decodeIfPresent(Retina.self, forKey: .retina)
        windows = try? c.decodeIfPresent(Windows.self, forKey: .windows)
        cores = (try? c.decodeIfPresent(Int.self, forKey: .cores)).flatMap { (0...64).contains($0) ? $0 : nil }
        low = try? c.decodeIfPresent(Bool.self, forKey: .low)
        log = try? c.decodeIfPresent(Bool.self, forKey: .log)
    }

    /// The lines for `choices.conf`: only what is other than for all games, or than what the core does by itself.
    func lines(over general: Options = Options()) -> [LineFile.Line] {
        var lines: [LineFile.Line] = []
        func add<T: Equatable>(_ word: String, _ value: KeyPath<Options, T?>, usual: T, _ text: (T) -> String) {
            guard let own = self[keyPath: value], own != general[keyPath: value] ?? usual else { return }
            lines.append(.init(word, own == usual ? "default" : text(own)))
        }
        add("windows", \.windows, usual: .w11) { $0.rawValue }
        add("cores", \.cores, usual: 0) { String($0) }
        add("priority", \.low, usual: false) { _ in "low" }
        add("screen", \.screen, usual: .display) { $0.description }
        add("display", \.display, usual: .game) { $0.rawValue }
        add("retina", \.retina, usual: .usual) { $0.rawValue }
        add("log", \.log, usual: false) { _ in "yes" }
        return lines
    }
}

/// Where a game's DLL comes from, if a person says it.
public enum DLLOrder: String, Sendable, Codable, CaseIterable {
    case nativeFirst = "n,b", builtinFirst = "b,n", native = "n", builtin = "b", disabled = "d"

    /// With the words that the letters stand for, too. Nothing at all is `d`, as guides for mods write it.
    init?(typed: some StringProtocol) {
        let words = typed.split(separator: ",").map { $0.trimmingCharacters(in: .whitespaces).lowercased() }
        let letters = words.map { ["native": "n", "builtin": "b", "disabled": "d"][$0] ?? $0 }
        self.init(rawValue: letters.isEmpty ? "d" : letters.joined(separator: ","))
    }
}

public enum Overrides {
    /// A DLL's name as it is kept: small letters, with its ending. `nil` for a path and for those that the core never replaces.
    public static func dll(_ text: some StringProtocol) -> String? {
        var name = text.trimmingCharacters(in: .whitespaces).lowercased()
        guard !name.isEmpty, name.utf8.count <= 100, LineFile.canHold(name), !name.contains(where: { "/\\:=,;\"".contains($0) }), !name.hasPrefix(".") else { return nil }
        if !name.contains(".") { name += ".dll" }
        return OwnEngines.isCore(name) ? nil : name
    }

    /// `winhttp=n,b`, or several as guides for mods have them: `WINEDLLOVERRIDES="winhttp,version=n,b;dinput8=n"`.
    public static func typed(_ text: String) -> [String: DLLOrder]? {
        var text = Substring(text.trimmingCharacters(in: .whitespaces))
        if text.hasPrefix("WINEDLLOVERRIDES=") { text = text.dropFirst("WINEDLLOVERRIDES=".count) }
        if text.first == "\"", let end = text.dropFirst().firstIndex(of: "\"") { text = text[text.index(after: text.startIndex)..<end] }
        var all: [String: DLLOrder] = [:]
        for part in text.split(separator: ";") where !part.allSatisfy(\.isWhitespace) {
            guard let equals = part.firstIndex(of: "="), let order = DLLOrder(typed: part[part.index(after: equals)...]) else { return nil }
            for name in part[..<equals].split(separator: ",", omittingEmptySubsequences: false) {
                guard let name = dll(name) else { return nil }
                all[name] = order
            }
        }
        return all.isEmpty ? nil : all
    }
}

/// What a game's folder has in it, as far as the app needs it.
public struct GameFiles: Sendable, Equatable {
    /// Its programs, as paths from the folder on: those nearest to it first.
    public let programs: [String]
    /// Its programs for Linux, the likeliest first.
    public let linux: [String]
    /// DLLs beside them that loaders of mods come as. Mast has its own of these names, which come first unless a person says otherwise.
    public let loaders: [String]

    static let loaderNames: Set<String> = ["winhttp.dll", "version.dll", "dinput8.dll", "winmm.dll", "dwmapi.dll"]

    /// It looks at no more than `most` files.
    public init(in game: URL, most: Int = 20_000) {
        let game = Files.real(game), start = game.path.count + 1
        var programs: [String] = [], found: [(folder: String, name: String)] = [], seen = 0
        if let walk = FileManager.default.enumerator(at: game, includingPropertiesForKeys: nil, options: [.skipsHiddenFiles, .skipsPackageDescendants]) {
            for case let url as URL in walk {
                seen += 1
                if seen > most { break }
                if walk.level > 6 { walk.skipDescendants(); continue }
                let path = String(url.path.dropFirst(start)), name = url.lastPathComponent.lowercased()
                if name.hasSuffix(".exe") { programs.append(path) }
                if Self.loaderNames.contains(name) { found.append((Self.folder(path), name)) }
            }
        }
        linux = LinuxPrograms.all(in: game)
        let folders = Set(programs.map(Self.folder))
        loaders = Set(found.filter { folders.contains($0.folder) }.map(\.name)).sorted()
        self.programs = programs.sorted { a, b in
            let (x, y) = (a.count { $0 == "/" }, b.count { $0 == "/" })
            return x == y ? a.localizedStandardCompare(b) == .orderedAscending : x < y
        }
    }
    private static func folder(_ path: String) -> String { path.lastIndex(of: "/").map { String(path[..<$0]) } ?? "" }

    /// Whether the core takes this path as the program to start.
    public static func canStart(_ path: String) -> Bool {
        !path.isEmpty && !path.hasPrefix("/") && path.utf8.count <= 1024 && LineFile.canHold(path) && !path.contains(where: { $0 == ":" || $0 == "\\" })
            && !path.split(separator: "/", omittingEmptySubsequences: false).contains { $0.isEmpty || $0.hasPrefix("..") }
    }
}
