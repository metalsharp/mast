// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only

import Darwin
import Foundation

/// A version as semver.org orders them: 0.2.0-alpha.1 comes before 0.2.0.
public struct Version: Sendable, Comparable, CustomStringConvertible {
    let numbers: [Int]
    let before: [String]
    public let description: String
    public var isPrerelease: Bool { !before.isEmpty }
    /// Whoever has a version from before 1.0 is told of other early ones too.
    var takesPrereleases: Bool { isPrerelease || (numbers.first ?? 0) == 0 }

    public init?(_ text: String) {
        var rest = Substring(text)
        if rest.first == "v" || rest.first == "V" { rest = rest.dropFirst() }
        description = String(rest)
        rest = rest.prefix { $0 != "+" }
        let parts = rest.split(separator: "-", maxSplits: 1, omittingEmptySubsequences: false)
        guard let first = parts.first else { return nil }
        let words = first.split(separator: ".", omittingEmptySubsequences: false), numbers = words.compactMap { Int($0) }
        guard (1...4).contains(words.count), numbers.count == words.count, numbers.allSatisfy({ $0 >= 0 }) else { return nil }
        self.numbers = numbers + Array(repeating: 0, count: 4 - numbers.count)
        before = parts.count > 1 ? parts[1].split(separator: ".").map(String.init) : []
    }

    public static func == (a: Version, b: Version) -> Bool { !(a < b) && !(b < a) }

    public static func < (a: Version, b: Version) -> Bool {
        if a.numbers != b.numbers { return a.numbers.lexicographicallyPrecedes(b.numbers) }
        if a.before.isEmpty || b.before.isEmpty { return !a.before.isEmpty && b.before.isEmpty }
        for (x, y) in zip(a.before, b.before) where x != y {
            switch (Int(x), Int(y)) {
            case (let m?, let n?): return m < n
            case (_?, nil): return true
            case (nil, _?): return false
            default: return x < y
            }
        }
        return a.before.count < b.before.count
    }
}

/// A release as GitHub's API describes it. Only what the app uses is read.
public struct Release: Sendable, Equatable, Decodable {
    public struct Asset: Sendable, Equatable, Decodable {
        public let name: String
        public let size: Int64
        public let browser_download_url: URL
        /// "sha256:" and the digest, for files that GitHub has made one of.
        public let digest: String?
    }
    public let tag_name: String
    public let body: String?
    public let draft: Bool
    public let prerelease: Bool
    public let assets: [Asset]

    public var version: Version? { Version(tag_name) }
    /// The app in a zip file, `Mast-0.2.zip`.
    public var archive: Asset? { assets.first { $0.name.lowercased().hasPrefix("mast") && $0.name.lowercased().hasSuffix(".zip") } }

    /// The newest of a list that is newer than `current` and has the app in it.
    public static func newest(of releases: [Release], after current: Version) -> Release? {
        releases.filter { release in
            guard let version = release.version, !release.draft, release.archive != nil, version > current else { return false }
            return current.takesPrereleases || !(release.prerelease || version.isPrerelease)
        }.max { $0.version! < $1.version! }
    }
}

public enum UpdateProblem: Error, Equatable, Sendable {
    case offline, download, damaged, wrongSignature, wrongApp, unsigned, notWritable, translocated, gameRunning, notStarted, files
}

/// Asks where the releases are. There is no token: a private repository looks as if it had no release.
public struct ReleaseFeed: Sendable {
    public static let github = URL(string: "https://api.github.com/repos/aaf2tbz/mast/releases?per_page=20")!
    public let url: URL
    public init(_ url: URL = Self.github) { self.url = url }

    static func allowed(_ url: URL) -> Bool {
        url.scheme == "https" || (url.scheme == "http" && ["localhost", "127.0.0.1"].contains(url.host() ?? ""))
    }

    static let session: URLSession = {
        let plan = URLSessionConfiguration.ephemeral
        plan.timeoutIntervalForRequest = 20
        plan.httpAdditionalHeaders = ["User-Agent": "Mast"]
        return URLSession(configuration: plan)
    }()

    /// The releases, or none if nothing is published.
    public func releases() async throws -> [Release] {
        guard Self.allowed(url) else { throw UpdateProblem.offline }
        var request = URLRequest(url: url)
        request.setValue("application/vnd.github+json", forHTTPHeaderField: "Accept")
        guard let (data, answer) = try? await Self.session.data(for: request), let code = (answer as? HTTPURLResponse)?.statusCode else { throw UpdateProblem.offline }
        if code == 404 || code == 401 { return [] }
        guard code == 200, let all = try? JSONDecoder().decode([Release].self, from: data) else { throw UpdateProblem.offline }
        return all
    }

    /// Loads a file to `place`. What came is compared with the size and the digest that the release has.
    public func download(_ asset: Release.Asset, to place: URL, progress: @escaping @Sendable (Double) -> Void) async throws {
        guard Self.allowed(asset.browser_download_url) else { throw UpdateProblem.download }
        try FileManager.default.createDirectory(at: place.deletingLastPathComponent(), withIntermediateDirectories: true)
        let holder = TaskHolder()
        let code: Int = try await withTaskCancellationHandler {
            try await withCheckedThrowingContinuation { continuation in
                let task = Self.session.downloadTask(with: asset.browser_download_url) { file, answer, _ in
                    holder.watching = nil
                    // The file is gone after this returns.
                    guard let file, let code = (answer as? HTTPURLResponse)?.statusCode else { return continuation.resume(throwing: UpdateProblem.download) }
                    try? FileManager.default.removeItem(at: place)
                    do { try FileManager.default.moveItem(at: file, to: place) } catch { return continuation.resume(throwing: UpdateProblem.files) }
                    continuation.resume(returning: code)
                }
                holder.watching = task.progress.observe(\.fractionCompleted) { now, _ in progress(now.fractionCompleted) }
                holder.task = task
                task.resume()
            }
        } onCancel: { holder.task?.cancel() }
        let size = (try? FileManager.default.attributesOfItem(atPath: place.path)[.size] as? Int64) ?? -1
        let wanted = asset.digest.flatMap { $0.hasPrefix("sha256:") ? String($0.dropFirst(7)).lowercased() : nil }
        guard code == 200, size == asset.size, try wanted == nil || Files.digest(ofFile: place) == wanted else {
            try? FileManager.default.removeItem(at: place)
            throw code == 200 ? UpdateProblem.damaged : UpdateProblem.download
        }
    }

    private final class TaskHolder: @unchecked Sendable {
        var task: URLSessionDownloadTask?
        var watching: NSKeyValueObservation?
    }
}

/// The app that runs, and what a new version of it has to be.
public struct InstalledApp: Sendable {
    public let bundle: URL
    public let identifier: String
    public let version: Version
    /// A requirement of code signing, or nil if the app can't say who may update it.
    public let requirement: String?

    public init(bundle: URL, identifier: String, version: Version, requirement: String?) {
        self.bundle = bundle
        self.identifier = identifier
        self.version = version
        self.requirement = requirement
    }

    public init?(running bundle: Bundle) {
        guard let identifier = bundle.bundleIdentifier, let version = Self.version(of: bundle.bundleURL) else { return nil }
        self.init(bundle: bundle.bundleURL, identifier: identifier, version: version,
                  requirement: Signature.team(of: bundle.bundleURL).map(Signature.requirement(team:)))
    }

    static func info(_ bundle: URL) -> [String: Any] {
        (try? Data(contentsOf: bundle.appending(path: "Contents/Info.plist")))
            .flatMap { try? PropertyListSerialization.propertyList(from: $0, format: nil) as? [String: Any] } ?? [:]
    }
    static func version(of bundle: URL) -> Version? { (info(bundle)["CFBundleShortVersionString"] as? String).flatMap(Version.init) }
}

/// Puts a new version in the app's place. What it is doing is in a file, so that the next start can go on after a crash or
/// a power cut. The app's place has a whole app at every moment.
public struct Installer: Sendable {
    struct Journal: Codable, Equatable {
        enum Phase: String, Codable { case ready, exchanging, exchanged, started }
        var phase: Phase
        var version: String
        var previous: String
        var app: String
        /// The new app before the exchange, and the old one after it.
        var other: String
    }

    public enum Recovery: Equatable, Sendable {
        case nothing
        /// A version is loaded and checked, and waits to be put in place.
        case ready(String)
        /// This is the new version, which has started for the first time.
        case updated(from: String, to: String)
        /// The new version was put in place and this is the old one again.
        case wentBack(String)
    }

    let places: Places
    public let app: InstalledApp

    public init(places: Places, app: InstalledApp) { self.places = places; self.app = app }

    var journalFile: URL { places.updates.appending(path: "state.json") }
    func journal() -> Journal? { (try? Data(contentsOf: journalFile)).flatMap { try? JSONDecoder().decode(Journal.self, from: $0) } }
    func write(_ journal: Journal) throws { try Files.write(JSONEncoder().encode(journal), to: journalFile) }

    /// Where a release's archive is loaded to.
    public func archive(_ version: Version) -> URL { places.updates.appending(path: "Mast-\(version).zip") }

    public func canUpdate() throws {
        guard app.requirement != nil else { throw UpdateProblem.unsigned }
        if app.bundle.path.contains("/AppTranslocation/") { throw UpdateProblem.translocated }
        let parent = app.bundle.deletingLastPathComponent().path
        guard access(parent, W_OK) == 0, access(app.bundle.path, W_OK) == 0 else { throw UpdateProblem.notWritable }
    }

    /// Unpacks an archive and checks the app in it. Nothing in the app's place changes, and none of the new code runs.
    public func prepare(_ archive: URL, version: Version) throws {
        try canUpdate()
        let folder = places.updates.appending(path: "New-\(UUID().uuidString)")
        do {
            try FileManager.default.createDirectory(at: folder, withIntermediateDirectories: true)
            let result = try Command.run("/usr/bin/ditto", ["-x", "-k", archive.path, folder.path])
            guard result.code == 0 else { throw UpdateProblem.damaged }
            let apps = Files.names(in: folder).filter { $0.hasSuffix(".app") }
            guard apps.count == 1 else { throw UpdateProblem.wrongApp }
            let new = folder.appending(path: apps[0])
            try check(new, version: version)
            // Beside the app, so that the exchange is a rename on one volume.
            let beside = app.bundle.deletingLastPathComponent().appending(path: ".Mast-\(UUID().uuidString).app")
            do {
                if rename(new.path, beside.path) != 0 {
                    try Files.copyWhole(new, to: beside)
                    try check(beside, version: version)
                }
                if let old = journal(), old.phase == .ready { removeOther(old) }
                try write(Journal(phase: .ready, version: version.description, previous: app.version.description, app: app.bundle.path, other: beside.path))
            } catch {
                try? FileManager.default.removeItem(at: beside)
                throw error
            }
        } catch {
            try? FileManager.default.removeItem(at: folder)
            try? FileManager.default.removeItem(at: archive)
            throw error as? UpdateProblem ?? .files
        }
        try? FileManager.default.removeItem(at: folder)
        try? FileManager.default.removeItem(at: archive)
    }

    func check(_ new: URL, version: Version) throws {
        guard let requirement = app.requirement else { throw UpdateProblem.unsigned }
        guard (try? Signature.check(new, requirement: requirement)) != nil else { throw UpdateProblem.wrongSignature }
        guard InstalledApp.info(new)["CFBundleIdentifier"] as? String == app.identifier, let has = InstalledApp.version(of: new), has == version,
              has > app.version else { throw UpdateProblem.wrongApp }
    }

    public var ready: String? { journal().flatMap { $0.phase == .ready && $0.app == app.bundle.path ? $0.version : nil } }

    /// Puts the version that waits in the app's place, and the old one where that was. It is checked once more, as it may have waited long.
    public func exchange(isRunning: (URL) -> Bool = Processes.gameRuns(in:)) throws {
        guard var journal = journal(), journal.phase == .ready, let version = Version(journal.version) else { throw UpdateProblem.files }
        try canUpdate()
        if isRunning(app.bundle) { throw UpdateProblem.gameRunning }
        let new = URL(filePath: journal.other)
        do { try check(new, version: version) } catch {
            discardReady()
            throw error
        }
        journal.phase = .exchanging
        try write(journal)
        do { try Files.exchange(new, with: app.bundle) } catch {
            journal.phase = .ready
            try? write(journal)
            throw UpdateProblem.files
        }
        journal.phase = .exchanged
        try? write(journal)
    }

    /// Puts the old version back, for when the new one doesn't start.
    public func goBack() throws {
        guard let journal = journal(), journal.phase == .exchanged || journal.phase == .exchanging else { return }
        let old = URL(filePath: journal.other)
        if InstalledApp.version(of: old)?.description == journal.previous { try Files.exchange(old, with: URL(filePath: journal.app)) }
        removeOther(journal)
        try? FileManager.default.removeItem(at: journalFile)
    }

    /// Whether the new version has said that it runs.
    public var hasStarted: Bool { journal().map { $0.phase == .started } ?? true }

    /// For each start of the app, when its window is there. The old version goes only here, once the new one runs.
    public func recover() -> Recovery {
        guard var journal = journal() else { sweep(keeping: nil); return .nothing }
        let running = app.version.description
        guard journal.app == app.bundle.path else { return .nothing }   // another copy of the app is at it
        switch journal.phase {
        case .ready where running == journal.previous && Files.isFolder(URL(filePath: journal.other)):
            sweep(keeping: journal.other)
            return .ready(journal.version)
        case .exchanging, .exchanged, .started:
            if running == journal.version {
                journal.phase = .started
                try? write(journal)
                removeOther(journal)
                try? FileManager.default.removeItem(at: journalFile)
                sweep(keeping: nil)
                return .updated(from: journal.previous, to: running)
            }
            // Before the exchange, and so still ready; or the old one was put back.
            if journal.phase == .exchanging, running == journal.previous, InstalledApp.version(of: URL(filePath: journal.other))?.description == journal.version {
                journal.phase = .ready
                try? write(journal)
                return .ready(journal.version)
            }
            fallthrough
        default:
            let back = journal.phase != .ready
            discardReady()
            return back ? .wentBack(journal.version) : .nothing
        }
    }

    public func discardReady() {
        if let journal = journal() { removeOther(journal) }
        try? FileManager.default.removeItem(at: journalFile)
        sweep(keeping: nil)
    }

    /// Only ever a folder with the name that `prepare` gives.
    private func removeOther(_ journal: Journal) {
        let other = URL(filePath: journal.other)
        guard Self.isOurs(other.lastPathComponent), other.path != app.bundle.path else { return }
        try? FileManager.default.removeItem(at: other)
    }
    static func isOurs(_ name: String) -> Bool {
        name.hasPrefix(".Mast-") && name.hasSuffix(".app") && UUID(uuidString: String(name.dropFirst(6).dropLast(4))) != nil
    }

    /// Removes what downloads and unpacking left that were cut short.
    private func sweep(keeping: String?) {
        for name in Files.names(in: places.updates) where name.hasPrefix("New-") || (name.hasPrefix("Mast-") && name.hasSuffix(".zip")) {
            try? FileManager.default.removeItem(at: places.updates.appending(path: name))
        }
        let parent = app.bundle.deletingLastPathComponent()
        for name in (try? FileManager.default.contentsOfDirectory(atPath: parent.path)) ?? [] where Self.isOurs(name) {
            let place = parent.appending(path: name)
            if place.path != keeping { try? FileManager.default.removeItem(at: place) }
        }
    }
}

public enum Processes {
    /// Whether a Windows program runs with the framework in this bundle. Exchanged now, it would get the engines of another version.
    public static func gameRuns(in bundle: URL) -> Bool {
        var ids = [pid_t](repeating: 0, count: 8192)
        let count = Int(proc_listallpids(&ids, Int32(ids.count * MemoryLayout<pid_t>.size)))
        let start = Files.real(bundle).path + "/Contents/Frameworks/"
        var path = [CChar](repeating: 0, count: 4 * Int(MAXPATHLEN))
        for id in ids.prefix(max(count, 0)) where id > 0 {
            let n = proc_pidpath(id, &path, UInt32(path.count))
            if n > 0, String(decoding: path.prefix(Int(n)).map { UInt8(bitPattern: $0) }, as: UTF8.self).hasPrefix(start) { return true }
        }
        return false
    }
}
