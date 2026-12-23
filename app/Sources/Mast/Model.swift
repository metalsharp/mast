// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only

import AppKit
import MastKit
import SwiftUI
import UniformTypeIdentifiers

enum Section: String, CaseIterable, Identifiable {
    case start, games, graphics, engines, toolkit, updates, settings
    var id: String { rawValue }
    @MainActor var title: String { L("section.\(rawValue)") }
}

enum UpdateState: Equatable {
    case idle, asking, noRelease, newest, offline
    case found(Release), loading(Double), checking, ready(String), installing(String), failed(UpdateProblem)
}

enum ToolkitStep: Equatable {
    case idle, opening, copying, done
    case licence(DiskImage.Licence)
    case finder(URL)
    case failed(ToolkitSetup.Problem)
}

/// Everything that the pages show. It works only when something happens: a click, a change in a watched folder, a drive that comes or
/// goes. There is no timer.
@MainActor @Observable
final class Model {
    let places: Places
    private let file: PreferencesFile
    var settings: Preferences { didSet { if settings != oldValue { settingsChanged(from: oldValue) } } }
    var section = Section.start
    var opened = false

    private(set) var framework: Framework?
    private(set) var version: String?
    private(set) var libraries: [SteamLibrary]?
    private(set) var own: [OwnEngine] = []
    private(set) var toolkit = Toolkit.State.absent
    private(set) var lastGame: LastGame?
    /// What couldn't be saved, or started.
    var trouble: String?
    private(set) var running: String?

    var toolkitStep = ToolkitStep.idle
    private(set) var watchesDownloads = false
    var update = UpdateState.idle
    private(set) var updated: String?
    private(set) var release: Release?

    var picker: PickerRequest?

    @ObservationIgnored private let engines: OwnEngines
    @ObservationIgnored private let setup: ToolkitSetup
    @ObservationIgnored let installer: Installer?
    @ObservationIgnored private var watcher: FolderWatcher?
    @ObservationIgnored private var downloads: FolderWatcher?
    @ObservationIgnored private var handled = Set<String>()
    @ObservationIgnored private var loading: Task<Void, Never>?
    @ObservationIgnored private var looking = false
    @ObservationIgnored private var lookAgain = false

    init(places: Places = .standard()) {
        self.places = places
        file = PreferencesFile(places.settings)
        settings = file.load()
        engines = OwnEngines(places: places)
        setup = ToolkitSetup(places: places)
        installer = InstalledApp(running: .main).map { Installer(places: places, app: $0) }
        Language.use(settings.language)
        section = settings.started ? .games : .start
        if let given = ProcessInfo.processInfo.environment["MAST_APP_SECTION"].flatMap(Section.init) { section = given }
    }

    var environment: [String: String] { ProcessInfo.processInfo.environment }
    var appVersion: String { installer.map { _ in Bundle.main.infoDictionary?["CFBundleShortVersionString"] as? String ?? "" } ?? "" }

    // Starting and staying in step.

    func start() {
        ToolkitSetup.cleanUp(places)
        findFramework()
        let watcher = FolderWatcher { [weak self] in Task { @MainActor in self?.look() } }
        self.watcher = watcher
        look()
        let center = NSWorkspace.shared.notificationCenter
        for name in [NSWorkspace.didMountNotification, NSWorkspace.didUnmountNotification, NSWorkspace.didRenameVolumeNotification] {
            center.addObserver(forName: name, object: nil, queue: .main) { [weak self] note in
                let volume = note.userInfo?[NSWorkspace.volumeURLUserInfoKey] as? URL
                let mounted = note.name == NSWorkspace.didMountNotification
                MainActor.assumeIsolated {
                    guard let self else { return }
                    self.look()
                    // A person who opens Apple's image in Finder has answered its licence there.
                    if mounted, let volume, self.waitsForToolkit, Toolkit.framework(in: volume) != nil { self.openToolkit(volume) }
                }
            }
        }
        afterUpdate()
    }

    func findFramework() {
        framework = Framework.find(named: settings.framework, app: Bundle.main.bundleURL)
        version = nil
        guard let framework else { return }
        Task {
            let version = try? await Command.aside { framework.version() }
            self.version = version ?? nil
        }
    }

    /// Reads again what is on disk, once at a time.
    func look() {
        if looking { lookAgain = true; return }
        looking = true
        let steam = Steam(places: places, added: settings.libraries.map { URL(filePath: $0) })
        let places = places, engines = engines
        Task {
            let result = try? await Command.aside { (steam.find(), engines.list(), Toolkit.state(in: places.toolkit), LastGame(places.lastGame)) }
            if let (found, own, toolkit, last) = result {
                if libraries != found.libraries { libraries = found.libraries }
                if self.own != own { self.own = own }
                if self.toolkit != toolkit { self.toolkit = toolkit }
                if lastGame != last { lastGame = last }
                watcher?.watch(found.watched + [places.support, places.engines].filter(Files.isFolder))
                var changed = settings
                Choices.remember(found.libraries, in: &changed, volumes: places.volumes)
                if changed != settings { settings = changed } else { writeChoices() }
            }
            looking = false
            if lookAgain { lookAgain = false; look() }
        }
    }

    // Preferences.

    private func settingsChanged(from old: Preferences) {
        do {
            try file.save(settings)
            trouble = nil
        } catch { trouble = L("trouble.save") }
        writeChoices()
        if old.libraries != settings.libraries { look() }
        if old.framework != settings.framework { findFramework() }
        if old.appearance != settings.appearance { applyAppearance() }
    }

    private func writeChoices() {
        do { try Choices.write(settings, to: places) } catch { trouble = L("trouble.save") }
    }

    func applyAppearance() {
        NSApp.appearance = switch settings.appearance {
        case .system: nil
        case .light: NSAppearance(named: .aqua)
        case .dark: NSAppearance(named: .darkAqua)
        }
    }

    func setLanguage(_ id: String?) {
        Language.use(id)
        settings.language = id
    }

    // Engines.

    /// The engines that can be chosen, Mast's first.
    var choices: [Engine] { [.mullion, .dxvk, .d3dMetal] + own.map { .own($0.id) } }

    func name(_ engine: Engine) -> String {
        switch engine {
        case .mullion: "Mullion"
        case .dxvk: "DXVK"
        case .d3dMetal: "D3DMetal"
        case .own(let id): own.first { $0.id == id }?.name ?? id
        }
    }

    /// Why a game can't have this engine now, or nil.
    func problem(_ engine: Engine) -> String? {
        switch engine {
        case .d3dMetal:
            if case .ready = toolkit { return nil }
            return L("engine.d3dmetal.absent")
        case .own(let id):
            guard let engine = own.first(where: { $0.id == id }) else { return L("engine.own.gone") }
            return engine.missing.isEmpty ? nil : L("engine.own.missing", engine.missing.joined(separator: ", "))
        default: return nil
        }
    }

    func choice(_ game: Game) -> GameChoice { settings.games[game.app] ?? GameChoice() }
    func set(_ game: Game, _ change: (inout GameChoice) -> Void) {
        var choice = choice(game)
        change(&choice)
        choice.folder = game.folder.path
        settings.games[game.app] = choice.isEmpty ? nil : choice
    }

    /// Changes a person's own engines, and gives what went wrong as a text.
    @discardableResult
    func changeEngines(_ work: @escaping @Sendable (OwnEngines) throws -> Void) async -> String? {
        let engines = engines
        do {
            let own = try await Command.aside { try work(engines); return engines.list() }
            self.own = own
            look()
            return nil
        } catch let refusal as OwnEngines.Refusal {
            return switch refusal {
            case .macLibrary(let name): L("refusal.mac", name)
            case .notADLL(let name): L("refusal.notdll", name)
            case .arm(let name): L("refusal.arm", name)
            case .core(let name): L("refusal.core", name)
            case .copy(let name): L("refusal.copy", name)
            case .nothing: L("refusal.nothing")
            case .name: L("refusal.name")
            case .path: L("refusal.path")
            }
        } catch { return L("trouble.save") }
    }

    func delete(_ engine: OwnEngine) async -> String? {
        let problem = await changeEngines { try $0.delete(engine) }
        guard problem == nil else { return problem }
        // Games that had it get Mast's own again.
        var changed = settings
        if changed.engine == .own(engine.id) { changed.engine = .mullion }
        for (app, choice) in changed.games where choice.engine == .own(engine.id) {
            changed.games[app]?.engine = nil
            if changed.games[app]?.isEmpty == true { changed.games[app] = nil }
        }
        settings = changed
        return nil
    }

    // Programs.

    func runProgram() {
        guard let framework, running == nil else { return }
        let panel = NSOpenPanel()
        panel.allowedContentTypes = ["exe", "msi"].compactMap { UTType(filenameExtension: $0) }
        panel.prompt = L("run.open")
        guard panel.runModal() == .OK, let program = panel.url else { return }
        let process = framework.process(for: program, settings: settings), name = program.lastPathComponent
        process.terminationHandler = { [weak self] ended in
            let code = ended.terminationStatus
            Task { @MainActor in
                self?.running = nil
                if code != 0 { self?.trouble = L("run.ended", name, String(code)) }
            }
        }
        do {
            try process.run()
            trouble = nil
            running = name
        } catch { trouble = L("run.failed", name) }
    }

    func pickFolder() -> URL? {
        let panel = NSOpenPanel()
        panel.canChooseDirectories = true
        panel.canChooseFiles = false
        panel.canCreateDirectories = true
        return panel.runModal() == .OK ? panel.url : nil
    }

    func addLibrary() {
        guard let picked = pickFolder() else { return }
        guard let folder = Steam.libraryFolder(from: picked) else { trouble = L("games.nolibrary", picked.lastPathComponent); return }
        trouble = nil
        if !settings.libraries.contains(folder.path) { settings.libraries.append(folder.path) }
    }

    // D3DMetal.

    private var waitsForToolkit: Bool {
        if case .finder = toolkitStep { return true }
        return watchesDownloads && toolkitStep == .idle
    }

    /// Opens Apple's page, and from then on looks at the Downloads folder whenever something in it changes.
    func getToolkit() {
        NSWorkspace.shared.open(Toolkit.downloads)
        watchesDownloads = true
        let folder = FileManager.default.urls(for: .downloadsDirectory, in: .userDomainMask)[0]
        // What was there before is found too.
        let check: @Sendable () -> Void = { [weak self] in
            let found = Files.names(in: folder).map { folder.appending(path: $0) }.filter { ToolkitSetup.looksRight($0) }
            Task { @MainActor in
                guard let self, self.watchesDownloads, self.toolkitStep == .idle, let image = found.first(where: { !self.handled.contains($0.path) }) else { return }
                self.handled.insert(image.path)
                self.openToolkit(image)
            }
        }
        let watcher = FolderWatcher(pause: 1, changed: check)
        watcher.watch([folder])
        downloads = watcher
        check()
    }

    func chooseToolkit() {
        let panel = NSOpenPanel()
        panel.allowedContentTypes = [.diskImage]
        panel.canChooseDirectories = true
        if panel.runModal() == .OK, let url = panel.url { openToolkit(url) }
    }

    func openToolkit(_ url: URL) {
        guard toolkitStep != .opening, toolkitStep != .copying else { return }
        section = .toolkit
        toolkitStep = .opening
        let setup = setup
        Task {
            do {
                switch try await Command.aside({ try setup.open(url) }) {
                case .licence(let licence): toolkitStep = .licence(licence)
                case .openInFinder(let image): toolkitStep = .finder(image)
                case .install: installToolkit(accepted: false)
                }
            } catch { toolkitStep = .failed(error as? ToolkitSetup.Problem ?? .notMounted) }
        }
    }

    /// `accepted` comes only from the button below Apple's licence.
    func installToolkit(accepted: Bool) {
        toolkitStep = .copying
        let setup = setup
        Task {
            do {
                try await Command.aside { try setup.install(accepted: accepted) }
                toolkitStep = .done
                watchesDownloads = false
                downloads = nil
            } catch { toolkitStep = .failed(error as? ToolkitSetup.Problem ?? .notCopied) }
            look()
        }
    }

    func declineToolkit() {
        let setup = setup
        toolkitStep = .idle
        Task { try? await Command.aside { setup.close() } }
    }

    func removeToolkit() {
        let places = places
        Task {
            try? await Command.aside { try ToolkitSetup.remove(places) }
            toolkitStep = .idle
            look()
        }
    }

    // Updates.

    private var feed: ReleaseFeed { ReleaseFeed(environment["MAST_APP_FEED"].flatMap(URL.init(string:)) ?? ReleaseFeed.github) }

    private func afterUpdate() {
        guard let installer else { return }
        Task {
            switch (try? await Command.aside { installer.recover() }) ?? .nothing {
            case .updated(_, let to): updated = to
            case .ready(let version):
                update = .ready(version)
                // Loaded and checked while the app ran before. Now is when it disturbs least.
                if settings.automaticUpdates { await install() }
                return
            case .wentBack: update = .failed(.notStarted); return
            case .nothing: break
            }
            if settings.automaticUpdates { await checkForUpdates(quiet: true) }
        }
    }

    func checkForUpdates(quiet: Bool = false) async {
        guard let installer, let current = Version(appVersion) else { return }
        switch update { case .asking, .loading, .checking, .installing, .ready: return; default: break }
        update = .asking
        do {
            let all = try await feed.releases()
            guard let new = Release.newest(of: all, after: current) else { update = all.isEmpty ? .noRelease : .newest; return }
            release = new
            update = .found(new)
            // A build that can't replace itself says so at the button, and loads nothing.
            if quiet, settings.automaticUpdates, (try? installer.canUpdate()) != nil { load(new) }
        } catch { update = quiet ? .idle : .offline }
    }

    func load(_ release: Release) {
        guard let installer, let asset = release.archive, let version = release.version else { return }
        do { try installer.canUpdate() } catch { update = .failed(error as? UpdateProblem ?? .files); return }
        update = .loading(0)
        let feed = feed, place = installer.archive(version)
        loading = Task {
            do {
                try await feed.download(asset, to: place) { done in
                    Task { @MainActor in
                        // A bar needs no more steps than this.
                        if case .loading(let shown) = self.update, done - shown >= 0.01 || done >= 1 { self.update = .loading(done) }
                    }
                }
                update = .checking
                try await Command.aside { try installer.prepare(place, version: version) }
                update = .ready(version.description)
            } catch { update = Task.isCancelled ? .found(release) : .failed(error as? UpdateProblem ?? .files) }
        }
    }

    func stopLoading() { loading?.cancel() }

    /// Puts the new version in place, starts it, and ends this one only when that one says that it runs. If it doesn't, this one goes back.
    func install() async {
        guard let installer, case .ready(let version) = update else { return }
        update = .installing(version)
        do { try await Command.aside { try installer.exchange() } } catch {
            update = error as? UpdateProblem == .gameRunning ? .failed(.gameRunning) : .failed(error as? UpdateProblem ?? .files)
            return
        }
        let (events, tell) = AsyncStream.makeStream(of: Bool.self)
        let watcher = FolderWatcher(pause: 0.1) { if installer.hasStarted { tell.yield(true) } }
        watcher.watch([places.updates])
        let plan = NSWorkspace.OpenConfiguration()
        plan.createsNewApplicationInstance = true
        plan.environment = environment.filter { $0.key.hasPrefix("MAST_") }
        let new = try? await NSWorkspace.shared.openApplication(at: installer.app.bundle, configuration: plan)
        let ends = new?.observe(\.isTerminated) { app, _ in if app.isTerminated { tell.yield(false) } }
        let limit = Task { try await Task.sleep(for: .seconds(45)); tell.yield(false) }
        var started = false
        if new != nil { for await answer in events { started = answer; break } }
        limit.cancel()
        ends?.invalidate()
        withExtendedLifetime(watcher) {}
        if started { NSApp.terminate(nil); return }
        new?.forceTerminate()
        _ = try? await Command.aside { try installer.goBack() }
        update = .failed(.notStarted)
    }
}
