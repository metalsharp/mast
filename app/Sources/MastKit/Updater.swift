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
    /// The disk image with the app for one build: `Mast-0.2-arm64.dmg`. A file for the other build, or of another version, is none.
    public func image(for build: Build) -> Asset? {
        assets.first {
            let name = $0.name.lowercased(), end = "-\(build.rawValue).dmg"
            guard name.hasPrefix("mast-"), name.hasSuffix(end), name.count > 5 + end.count, let version else { return false }
            return Version(String(name.dropFirst(5).dropLast(end.count))) == version
        }
    }
    /// The file with a disk image's digest, `Mast-0.2-arm64.dmg.sha256`.
    public func checksum(of image: Asset) -> Asset? { assets.first { $0.name == image.name + ".sha256" } }

    /// The newest of a list that is newer than `current` and has the app for `build`.
    public static func newest(of releases: [Release], after current: Version, for build: Build) -> Release? {
        releases.filter { release in
            guard let version = release.version, !release.draft, release.image(for: build) != nil, version > current else { return false }
            return current.takesPrereleases || !(release.prerelease || version.isPrerelease)
        }.max { $0.version! < $1.version! }
    }
}

public enum UpdateProblem: Error, Equatable, Sendable {
    case offline, download, damaged, wrongSignature, wrongApp, unsigned, notWritable, notStarted, files
    /// The app runs from a place that it can only read: the disk image it came in, or the copy that macOS makes of a downloaded app.
    case translocated
    /// Windows programs run with this Mast.
    case gameRunning
    /// The app is for the other build of Mast.
    case wrongBuild
    /// The new version needs a newer macOS than this Mac has: which.
    case needsMacOS(String)
    /// How many bytes have to be free.
    case noSpace(Int64)
    /// Another copy of the app is updating.
    case busy
}

/// Asks where the releases are. There is no token: a private repository looks as if it had no release.
public struct ReleaseFeed: Sendable {
    public static let github = URL(string: "https://api.github.com/repos/metalsharp/mast/releases?per_page=20")!
    /// The same for a person, with the files to load.
    public static let page = URL(string: "https://github.com/metalsharp/mast/releases")!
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

    /// The digest in a file as `shasum` writes it: the digest, and the file's name.
    public func digest(in asset: Release.Asset) async throws -> String {
        guard Self.allowed(asset.browser_download_url), let (data, answer) = try? await Self.session.data(from: asset.browser_download_url),
              (answer as? HTTPURLResponse)?.statusCode == 200 else { throw UpdateProblem.download }
        let word = String(decoding: data.prefix(4096), as: UTF8.self).split(whereSeparator: \.isWhitespace).first?.lowercased() ?? ""
        guard word.count == 64, word.allSatisfy(\.isHexDigit) else { throw UpdateProblem.damaged }
        return word
    }

    /// Loads a release's disk image. The release's own digest of it counts as much as GitHub's.
    public func download(_ release: Release, for build: Build, to place: URL, progress: @escaping @Sendable (Double) -> Void) async throws {
        guard let image = release.image(for: build) else { throw UpdateProblem.wrongBuild }
        // The disk needs room for a while for what comes and for the copy that is made of it.
        if let free = Files.free(at: place.deletingLastPathComponent()), free < image.size + Installer.spare { throw UpdateProblem.noSpace(image.size + Installer.spare) }
        var wanted: String?
        if let file = release.checksum(of: image) { wanted = try await digest(in: file) }
        try await download(image, to: place, progress: progress)
        if let wanted, try Files.digest(ofFile: place) != wanted {
            try? FileManager.default.removeItem(at: place)
            throw UpdateProblem.damaged
        }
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
    public let build: Build

    public init(bundle: URL, identifier: String, version: Version, requirement: String?, build: Build = .running) {
        self.build = build
        self.bundle = bundle
        self.identifier = identifier
        self.version = version
        self.requirement = requirement
    }

    public init?(running bundle: Bundle) {
        guard let identifier = bundle.bundleIdentifier, let version = Self.version(of: bundle.bundleURL) else { return nil }
        self.init(bundle: bundle.bundleURL, identifier: identifier, version: version,
                  requirement: Signature.team(of: bundle.bundleURL).map(Signature.requirement(team:)), build: Build.of(app: bundle.bundleURL) ?? .running)
    }

    static func info(_ bundle: URL) -> [String: Any] {
        (try? Data(contentsOf: bundle.appending(path: "Contents/Info.plist")))
            .flatMap { try? PropertyListSerialization.propertyList(from: $0, format: nil) as? [String: Any] } ?? [:]
    }
    /// Whether the app runs from a place that isn't its own to stay in: nothing of the Mac's may point there.
    public var isPassing: Bool { bundle.path.contains("/AppTranslocation/") || Files.isReadOnly(bundle) }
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

    /// What stays free on a disk in any case.
    static let spare: Int64 = 100 << 20

    let places: Places
    public let app: InstalledApp
    /// Tests have others for these two.
    var free: @Sendable (URL) -> Int64? = Files.free(at:)
    var system = ProcessInfo.processInfo.operatingSystemVersion

    public init(places: Places, app: InstalledApp) { self.places = places; self.app = app }

    var journalFile: URL { places.updates.appending(path: "state.json") }
    func journal() -> Journal? { (try? Data(contentsOf: journalFile)).flatMap { try? JSONDecoder().decode(Journal.self, from: $0) } }
    func write(_ journal: Journal) throws { try Files.write(JSONEncoder().encode(journal), to: journalFile) }

    /// Where a release's disk image is loaded to.
    public func image(_ version: Version) -> URL { places.updates.appending(path: "Mast-\(version)-\(app.build.rawValue).dmg") }

    public func canUpdate() throws {
        guard app.requirement != nil else { throw UpdateProblem.unsigned }
        if app.isPassing { throw UpdateProblem.translocated }
        let parent = app.bundle.deletingLastPathComponent().path
        guard access(parent, W_OK) == 0, access(app.bundle.path, W_OK) == 0 else { throw UpdateProblem.notWritable }
    }

    /// Two copies of the app have one folder for updates, so only one of them works there at a time.
    private func alone<T>(_ work: () throws -> T) throws -> T {
        try FileManager.default.createDirectory(at: places.updates, withIntermediateDirectories: true)
        let file = open(places.updates.appending(path: ".lock").path, O_RDWR | O_CREAT | O_CLOEXEC, 0o600)
        guard file >= 0 else { throw UpdateProblem.files }
        defer { close(file) }
        guard flock(file, LOCK_EX | LOCK_NB) == 0 else { throw UpdateProblem.busy }
        return try work()
    }

    /// Copies the app out of a disk image to beside the one that runs, and checks it there. Nothing in the app's place changes, and
    /// none of the new code runs. The image is gone afterwards in any case.
    public func prepare(_ image: URL, version: Version) throws {
        defer { try? FileManager.default.removeItem(at: image) }
        try canUpdate()
        try alone {
            // Beside the app, so that the exchange is a rename on one volume.
            let beside = app.bundle.deletingLastPathComponent().appending(path: ".Mast-\(UUID().uuidString).app")
            do {
                let disk = DiskImage(image)
                guard (try? disk.terms()) == DiskImage.Terms.none, let mounted = try? disk.mount(accepted: false, in: places.updates) else { throw UpdateProblem.damaged }
                defer { mounted.eject() }
                let apps = Files.names(in: mounted.folder).filter { $0.hasSuffix(".app") && Files.isFolder(mounted.folder.appending(path: $0)) }
                guard apps.count == 1 else { throw UpdateProblem.wrongApp }
                let new = mounted.folder.appending(path: apps[0]), needed = Files.size(new) + Self.spare
                if let free = free(beside.deletingLastPathComponent()), free < needed { throw UpdateProblem.noSpace(needed) }
                do { try Files.copyWhole(new, to: beside) } catch let error as POSIXError where error.code == .ENOSPC { throw UpdateProblem.noSpace(needed) }
                try check(beside, version: version)
                if let old = journal(), old.phase == .ready { removeOther(old) }
                try write(Journal(phase: .ready, version: version.description, previous: app.version.description, app: app.bundle.path, other: beside.path))
            } catch {
                try? FileManager.default.removeItem(at: beside)
                throw error as? UpdateProblem ?? .files
            }
        }
    }

    func check(_ new: URL, version: Version) throws {
        guard let requirement = app.requirement else { throw UpdateProblem.unsigned }
        guard (try? Signature.check(new, requirement: requirement)) != nil else { throw UpdateProblem.wrongSignature }
        guard InstalledApp.info(new)["CFBundleIdentifier"] as? String == app.identifier, let has = InstalledApp.version(of: new), has == version,
              has > app.version else { throw UpdateProblem.wrongApp }
        guard Build.of(app: new) == app.build else { throw UpdateProblem.wrongBuild }
        if let lowest = InstalledApp.info(new)["LSMinimumSystemVersion"] as? String, let needs = Version(lowest),
           needs > Version("\(system.majorVersion).\(system.minorVersion).\(system.patchVersion)")! { throw UpdateProblem.needsMacOS(lowest) }
    }

    public var ready: String? { journal().flatMap { $0.phase == .ready && $0.app == app.bundle.path ? $0.version : nil } }

    /// Puts the version that waits in the app's place, and the old one where that was. It is checked once more, as it may have waited long.
    /// A program that starts while that happens would have a part of each version, so it is looked again right after, and the old one put back.
    public func exchange(isRunning: (URL) -> Bool = { !Processes.users(of: $0).isEmpty }) throws {
        try alone {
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
            func stay(_ problem: UpdateProblem) throws -> Never {
                journal.phase = .ready
                try? write(journal)
                throw problem
            }
            do { try Files.exchange(new, with: app.bundle) } catch { try stay(.files) }
            if isRunning(app.bundle) || isRunning(new) {
                try Files.exchange(new, with: app.bundle)
                try stay(.gameRunning)
            }
            journal.phase = .exchanged
            try? write(journal)
        }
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
        if journal.app != app.bundle.path {
            // Another copy of the app is at it, or this one was moved or got another name since.
            guard !Files.isFolder(URL(filePath: journal.app)) else { return .nothing }
            journal = follow(journal)
        }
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

    /// The journal for the app's new place. What waits beside the old one comes along if that is on the same disk.
    private func follow(_ old: Journal) -> Journal {
        var journal = old
        journal.app = app.bundle.path
        let other = URL(filePath: old.other)
        if Self.isOurs(other.lastPathComponent), !app.isPassing {
            let beside = app.bundle.deletingLastPathComponent().appending(path: other.lastPathComponent)
            if beside.path == other.path || rename(other.path, beside.path) == 0 { journal.other = beside.path }
        }
        try? write(journal)
        return journal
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
        remove(other)
    }
    /// Never while a program still runs from it. The next start tries again.
    private func remove(_ bundle: URL) {
        if Processes.users(of: bundle).isEmpty { try? FileManager.default.removeItem(at: bundle) }
    }
    static func isOurs(_ name: String) -> Bool {
        name.hasPrefix(".Mast-") && name.hasSuffix(".app") && UUID(uuidString: String(name.dropFirst(6).dropLast(4))) != nil
    }

    /// Removes what downloads and unpacking left that were cut short.
    private func sweep(keeping: String?) {
        for name in Files.names(in: places.updates) where UUID(uuidString: String(name.dropFirst(5))) != nil && Files.isFolder(places.updates.appending(path: name)) {
            MountedImage(folder: places.updates.appending(path: name)).eject()
        }
        for name in Files.names(in: places.updates) where name.hasPrefix("Mast-") && name.hasSuffix(".dmg") {
            try? FileManager.default.removeItem(at: places.updates.appending(path: name))
        }
        let parent = app.bundle.deletingLastPathComponent()
        for name in (try? FileManager.default.contentsOfDirectory(atPath: parent.path)) ?? [] where Self.isOurs(name) {
            let place = parent.appending(path: name)
            if place.path != keeping { remove(place) }
        }
    }
}

/// The programs that run with one Mast, wherever their own code is. An update waits for them: exchanged under them, they would get the
/// engines of another version.
public enum Processes {
    public struct User: Sendable, Equatable {
        public let id: pid_t
        /// The Windows program's file, or nil for one of Mast's own.
        public let name: String?
        public init(id: pid_t, name: String?) { self.id = id; self.name = name }
    }

    /// `bundle` is Mast.app, or a framework.
    public static func users(of bundle: URL) -> [User] {
        let place = Files.real(bundle).path, start = bundle.pathExtension == "framework" ? place + "/" : place + "/Contents/Frameworks/"
        return all().filter { $0 != getpid() }.compactMap { id in
            guard let path = Hosts.path(of: id), uses(path, start) else { return nil }
            return User(id: id, name: program(Hosts.arguments(of: id)))
        }
    }

    /// Whether a program of a bundle's own runs.
    static func runs(from bundle: URL) -> Bool {
        let start = Files.real(bundle).path + "/"
        return all().contains { Hosts.path(of: $0)?.hasPrefix(start) == true }
    }

    static func all() -> [pid_t] {
        var ids = [pid_t](repeating: 0, count: 8192)
        let count = Int(proc_listallpids(&ids, Int32(ids.count * MemoryLayout<pid_t>.size)))
        return ids.prefix(max(count, 0)).filter { $0 > 0 }
    }

    /// Whether the program at a path is one of the framework's, a copy of its host, or an app that starts a Windows program with it.
    static func uses(_ path: String, _ start: String) -> Bool {
        if path.hasPrefix(start) { return true }
        // A copy of the host is beside a link to the framework's libraries: host/home.c.
        if let helpers = path.range(of: "/Helpers/mast-host") { return (Files.real(URL(filePath: path[..<helpers.lowerBound] + "/Libraries")).path + "/").hasPrefix(start) }
        if let inside = path.range(of: "/Contents/MacOS/mast-stub"), let framework = InstalledApp.info(URL(filePath: String(path[..<inside.lowerBound])))["MastFramework"] as? String {
            return (Files.real(URL(filePath: framework)).path + "/").hasPrefix(start)
        }
        return false
    }

    static func program(_ arguments: [String]) -> String? {
        arguments.first { let name = $0.lowercased(); return name.hasSuffix(".exe") || name.hasSuffix(".msi") }
            .flatMap { $0.split { $0 == "/" || $0 == "\\" }.last.map(String.init) }
    }

    /// The programs' names, each once.
    public static func names(_ users: [User]) -> [String] { Array(Set(users.compactMap(\.name))).sorted() }

    /// Asks them to end, and after some seconds ends what is left. Only when a person has said so.
    public static func end(usersOf bundle: URL) {
        let users = users(of: bundle)
        // They are looked up again before each signal, as a number can belong to another process by then.
        for one in users { kill(one.id, SIGTERM) }
        for _ in 0..<50 where !self.users(of: bundle).isEmpty { usleep(100_000) }
        for one in self.users(of: bundle) where users.contains(where: { $0.id == one.id }) { kill(one.id, SIGKILL) }
        for _ in 0..<20 where !self.users(of: bundle).isEmpty { usleep(100_000) }
    }
}
