// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only

import CoreServices
import Foundation

/// The small app beside the framework that Finder opens .exe and .msi files with: host/app.m. Launch Services doesn't look for apps
/// inside of others by itself.
public enum Opener {
    public static func place(in app: URL) -> URL { app.appending(path: "Contents/Frameworks/Mast.app") }

    /// The programs and installer packages among files that a person dropped on the app.
    public static func programs(in files: [URL]) -> [URL] { files.filter { $0.isFileURL && ["exe", "msi"].contains($0.pathExtension.lowercased()) } }

    @discardableResult
    public static func register(in app: URL, again: Bool = false) -> Bool {
        let opener = place(in: app)
        return Files.isFolder(opener) && LSRegisterURL(opener as CFURL, again) == noErr
    }
}

/// The mast.framework that the app uses, and what it says that it can do.
public struct Framework: Sendable, Equatable {
    public let folder: URL
    /// The file `Resources/features`, see app/CORE.md: none in a framework from before it.
    public let features: [String: Int]
    public let bridges: [String]

    public var command: URL { folder.appending(path: "Helpers/mast") }
    public var readsChoices: Bool { features["choices"] == 1 }
    public var readsEngines: Bool { features["engines"] == 1 }
    /// Whether an engine of the person's can be a graphics runtime for the Mac.
    public var readsRuntimes: Bool { features["runtimes"] == 1 }
    /// Whether it writes down what the next game does.
    public var watches: Bool { features["watch"] == 1 }
    /// The words for what a game is told and how it is shown.
    public var readsOptions: Bool { features["options"] == 1 }
    /// Mast's own rules for games, and the apps that are made when a person asks for them.
    public var hasRules: Bool { features["rules"] == 1 }
    public var tellsLastGame: Bool { features["last-game"] == 1 }

    public init?(_ folder: URL) {
        guard FileManager.default.isExecutableFile(atPath: folder.appending(path: "Helpers/mast").path) else { return nil }
        self.folder = folder
        bridges = Files.names(in: folder.appending(path: "Bridges"))
        var features: [String: Int] = [:]
        for line in LineFile(contentsOf: folder.appending(path: "Resources/features"))?.lines ?? [] { features[line.word] = Int(line.value) }
        self.features = features
    }

    /// Its version by its Info.plist, without running anything of it.
    static func version(of folder: URL) -> Version? {
        (try? Data(contentsOf: folder.appending(path: "Versions/A/Resources/Info.plist")))
            .flatMap { try? PropertyListSerialization.propertyList(from: $0, format: nil) as? [String: Any] }
            .flatMap { ($0["CFBundleShortVersionString"] as? String).flatMap(Version.init) }
    }

    /// The one that the person named, then the one in the app, then one beside the app or a folder up, as build/app/Mast.app and
    /// build/mast.framework are.
    public static func find(named: String?, app: URL) -> Framework? {
        var places: [URL] = []
        if let named { places.append(URL(filePath: named)) }
        places.append(app.appending(path: "Contents/Frameworks/mast.framework"))
        let folder = app.deletingLastPathComponent()
        places.append(folder.appending(path: "mast.framework"))
        places.append(folder.deletingLastPathComponent().appending(path: "mast.framework"))
        places.append(URL(filePath: "/Library/Frameworks/mast.framework"))
        return places.lazy.compactMap { Framework($0) }.first
    }

    /// What `mast version` says, without the word before it. It runs a program, so it isn't for the main thread.
    public func version() -> String? {
        guard let result = try? Command.run(command.path, ["version"]), result.code == 0 else { return nil }
        let words = String(decoding: result.output, as: UTF8.self).split(whereSeparator: \.isWhitespace)
        return words.count == 2 && words[0] == "mast" ? String(words[1]) : nil
    }

    /// The container that a program gets when it is opened by itself. It asks the command, so it isn't for the main thread.
    public func container(of program: URL) -> String? {
        guard let result = try? Command.run(command.path, ["inspect", program.path]), result.code == 0 else { return nil }
        for line in String(decoding: result.output, as: UTF8.self).split(separator: "\n") {
            let words = line.split(whereSeparator: \.isWhitespace)
            if words.count > 1, words[0] == "container" { return String(words[1]) }
        }
        return nil
    }

    /// How a program is started with a choice. The variables are the command's own, which all that it starts gets; `--env` would
    /// give them to the Windows program, where the engines don't look.
    public func process(for program: URL, settings: Preferences, places: Places, container: String? = nil, environment: [String: String] = ProcessInfo.processInfo.environment) -> Process {
        let process = Process()
        process.executableURL = command
        process.arguments = ["run"] + (container.map { ["--container", $0] } ?? []) + [program.path]
        // Whoever presses Play wants the program to start: what it needs of Microsoft's and lacks comes by itself, see host/addons.m.
        let environment = environment.merging(["MAST_GET_RUNTIMES": "1"]) { given, _ in given }
        process.environment = environment
        // A framework that reads the choices finds them itself, also for the games that this program starts, as Steam does.
        if !readsChoices { process.environment = environment.merging(Choices.environment(for: settings, program: program, logs: places.logs)) { _, new in new } }
        process.standardInput = FileHandle.nullDevice
        process.standardOutput = FileHandle.nullDevice
        process.standardError = FileHandle.nullDevice
        return process
    }
}
