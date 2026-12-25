// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only

import CoreServices
import Foundation

/// What is outside Mast.app and belongs to it: a framework that the person named, the Mac's apps of Windows programs, the job that
/// renews those, and which app Finder opens .exe files with. The new version of the app sees to them at its first start, as only that
/// one knows what they have to be. It does so too after the app was moved, got another name, or was replaced by hand.
///
/// Every step can be done again, and what it is done for is written down only at the end. So whatever cuts it short, the next start
/// does the rest.
public struct Surroundings: Sendable {
    struct Stamp: Codable, Equatable {
        var app: String
        var version: String
        /// Tells one framework from another of the same version.
        var framework: String
    }

    public enum Outside: Equatable, Sendable {
        /// It has this app's version now.
        case renewed(String)
        /// It can't be changed, so the app uses its own from now on.
        case leftBehind(String)
        /// Somebody else signed it, so it stays, and the app goes on using it.
        case foreign(String)
    }

    public struct Result: Equatable, Sendable {
        public var outside: Outside?
        /// How many apps of Windows programs were renewed.
        public var apps = 0
        /// The programs that something waits for.
        public var waitsFor: [String] = []
        /// What couldn't be renewed, by name.
        public var failed: [String] = []
        /// Everything is as it has to be.
        public var done = true
        public init() {}
    }

    let places: Places
    let app: InstalledApp
    var register: @Sendable (URL) -> Void = { _ = LSRegisterURL($0 as CFURL, true) }

    public init(places: Places, app: InstalledApp) { self.places = places; self.app = app }

    var inner: URL { app.bundle.appending(path: "Contents/Frameworks/mast.framework") }

    /// The time and the size of a file, as host/bundles.m writes them for the program that an app was made from.
    static func stamp(of file: URL) -> String {
        var info = stat()
        guard stat(file.path, &info) == 0 else { return "" }
        return "\(info.st_mtimespec.tv_sec).\(info.st_mtimespec.tv_nsec).\(info.st_size)"
    }

    private var now: Stamp {
        Stamp(app: app.bundle.path, version: app.version.description, framework: Self.stamp(of: Build.library(in: inner)) + " " + Self.stamp(of: inner.appending(path: "Versions/A/Helpers/mast-stub")))
    }
    private var before: Stamp? { (try? Data(contentsOf: places.place)).flatMap { try? JSONDecoder().decode(Stamp.self, from: $0) } }

    /// Whether the app has changed or moved since the last time. An app that runs from where it was downloaded or from its disk image
    /// has nothing to point to it.
    public var isNeeded: Bool { !app.isPassing && Framework(inner) != nil && before != now }

    /// `named` is the framework that the person named in Settings. It copies and signs, so it isn't for the main thread.
    public func renew(named: String?) -> Result {
        var result = Result()
        guard isNeeded, let own = Framework(inner) else { return result }
        var used = own
        if let named, let framework = Framework(URL(filePath: named)), Files.real(framework.folder) != Files.real(inner) {
            result.outside = renewOutside(framework.folder, &result)
            switch result.outside { case .leftBehind: break; default: used = Framework(framework.folder) ?? own }
        }
        // Another Mast that is still there, and not older, sees to the apps. Which of them does stays as it is.
        if !anotherLooksAfterThem(using: used) {
            renewApps(used, &result)
            // The games' apps, whose list the framework itself brings up to date, and the job of launchd's.
            if (try? Command.run(used.command.path, ["apps", "update"]))?.code != 0 { (result.done, result.failed) = (false, result.failed + ["mast apps"]) }
        }
        Opener.register(in: app.bundle, again: true)
        if result.done { do { try Files.write(JSONEncoder().encode(now), to: places.place) } catch { result.done = false } }
        return result
    }

    // The framework outside.

    private func renewOutside(_ folder: URL, _ result: inout Result) -> Outside? {
        let real = Files.real(folder)
        let theirs = try? Files.digest(ofFile: Build.library(in: real)), ours = try? Files.digest(ofFile: Build.library(in: inner))
        // The same, or a newer one, as someone has who builds Mast.
        if theirs == ours { return nil }
        if let has = Framework.version(of: real), let new = Framework.version(of: inner), has > new { return nil }
        guard let requirement = app.requirement, (try? Signature.check(real, requirement: requirement)) != nil, Build.of(framework: real) == app.build else { return .foreign(folder.path) }
        let users = Processes.users(of: real)
        guard users.isEmpty else {
            result.done = false
            result.waitsFor += Processes.names(users)
            return nil
        }
        do {
            try replace(real, with: inner)
            // The small app that Finder opens .exe files with, if it is beside it.
            let opener = real.deletingLastPathComponent().appending(path: "Mast.app"), new = Opener.place(in: app.bundle)
            if Files.isFolder(new), Files.isFolder(opener), let identifier = InstalledApp.info(new)["CFBundleIdentifier"] as? String,
               InstalledApp.info(opener)["CFBundleIdentifier"] as? String == identifier { try replace(opener, with: new) }
            return .renewed(folder.path)
        } catch { return .leftBehind(folder.path) }
    }

    /// Copies beside it, exchanges in one step, and removes the old one.
    private func replace(_ old: URL, with new: URL) throws {
        let parent = old.deletingLastPathComponent()
        guard access(parent.path, W_OK) == 0, access(old.path, W_OK) == 0 else { throw UpdateProblem.notWritable }
        let beside = parent.appending(path: ".Mast-\(UUID().uuidString).app")
        sweep(parent)
        do {
            try Files.copyWhole(new, to: beside)
            try Files.exchange(beside, with: old)
        } catch {
            try? FileManager.default.removeItem(at: beside)
            throw error
        }
        try? FileManager.default.removeItem(at: beside)
    }

    /// What an earlier one left that was cut short.
    private func sweep(_ folder: URL) {
        for name in (try? FileManager.default.contentsOfDirectory(atPath: folder.path)) ?? [] where Installer.isOurs(name) {
            let place = folder.appending(path: name)
            // The app's own waiting version may be there too.
            if Installer(places: places, app: app).journal()?.other != place.path { try? FileManager.default.removeItem(at: place) }
        }
    }

    // The apps of Windows programs.

    /// Whether the job of launchd's is another living Mast's. It is this one's if that is gone, was this app under its earlier name, or is older.
    func anotherLooksAfterThem(using framework: Framework) -> Bool {
        guard let job = (try? Data(contentsOf: places.job)).flatMap({ try? PropertyListSerialization.propertyList(from: $0, format: nil) as? [String: Any] }),
              let program = (job["ProgramArguments"] as? [String])?.first, FileManager.default.isExecutableFile(atPath: program) else { return false }
        return isOther(program, using: framework)
    }

    /// Whether a file belongs to a Mast that isn't this one and isn't older.
    private func isOther(_ path: String, using framework: Framework) -> Bool {
        let parts = URL(filePath: path).pathComponents
        guard let last = parts.firstIndex(where: { $0.hasSuffix(".app") || $0.hasSuffix(".framework") }) else { return false }
        let bundle = URL(filePath: NSString.path(withComponents: Array(parts[...last])))
        guard Files.isFolder(bundle), ![app.bundle, framework.folder].map(Files.real).contains(Files.real(bundle)) else { return false }
        let version = bundle.pathExtension == "app" ? InstalledApp.version(of: bundle) : Framework.version(of: bundle)
        let mine = bundle.pathExtension == "app" ? app.version : Framework.version(of: inner) ?? app.version
        return version.map { $0 >= mine } ?? false
    }

    private func renewApps(_ framework: Framework, _ result: inout Result) {
        guard let listed = try? Command.run(framework.command.path, ["apps"]), listed.code == 0 else { return }
        let version = Files.real(framework.folder).appending(path: "Versions/A"), stub = version.appending(path: "Helpers/mast-stub")
        guard Files.isFile(stub) else { return }
        for line in String(decoding: listed.output, as: UTF8.self).split(separator: "\n") {
            let parts = line.split(separator: "\t", omittingEmptySubsequences: false).map(String.init)
            guard parts.count >= 2, parts.last != "taken away" else { continue }
            let place = URL(filePath: parts[1])
            var info = InstalledApp.info(place)
            guard let points = info["MastFramework"] as? String, let identifier = info["CFBundleIdentifier"] as? String else { continue }
            if points == version.path, info["MastStub"] as? String == Self.stamp(of: stub) { continue }
            if isOther(points, using: framework) { continue }
            // One that runs is exchanged when it doesn't.
            guard !Processes.runs(from: place) else {
                result.done = false
                result.waitsFor.append(place.deletingPathExtension().lastPathComponent)
                continue
            }
            sweep(place.deletingLastPathComponent())
            let copy = place.deletingLastPathComponent().appending(path: ".Mast-\(UUID().uuidString).app")
            do {
                try Files.copyWhole(place, to: copy)
                let program = copy.appending(path: "Contents/MacOS/mast-stub")
                try FileManager.default.removeItem(at: program)
                try Files.copyWhole(stub, to: program)
                info["MastFramework"] = version.path
                info["MastStub"] = Self.stamp(of: stub)
                try PropertyListSerialization.data(fromPropertyList: info, format: .xml, options: 0).write(to: copy.appending(path: "Contents/Info.plist"))
                // As the core does it, which has no certificate either.
                guard try Command.run("/usr/bin/codesign", ["--force", "--sign", "-", "--identifier", identifier, copy.path]).code == 0 else { throw UpdateProblem.files }
                try Files.exchange(copy, with: place)
                register(place)
                result.apps += 1
            } catch {
                result.done = false
                result.failed.append(place.deletingPathExtension().lastPathComponent)
            }
            try? FileManager.default.removeItem(at: copy)
        }
    }
}
