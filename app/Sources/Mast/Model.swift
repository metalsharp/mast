// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only

import AppKit
import MastKit
import SwiftUI
import UniformTypeIdentifiers

enum Section: String, CaseIterable, Identifiable {
    case games, graphics, engines, toolkit, vr, updates, storage, logs, settings
    var id: String { rawValue }
    @MainActor var title: String { L("section.\(rawValue)") }
}

enum UpdateState: Equatable {
    case idle, asking, noRelease, newest, offline
    case found(Release), loading(Double), checking, ready(String), installing(String), failed(UpdateProblem)
    /// The version, and the programs that have to end first.
    case waiting(String, [String])
}

enum ToolkitStep: Equatable {
    case idle, opening, copying, done
    case licence(DiskImage.Licence)
    case finder(URL)
    case failed(ToolkitSetup.Problem)
}

/// Everything that the pages show. It works only when something happens: a click, a change in a watched folder, a drive that comes or
/// goes. Only while something starts does it look by itself, see Starting.swift.
@MainActor @Observable
final class Model {
    let places: Places
    private let file: PreferencesFile
    var settings: Preferences { didSet { if settings != oldValue { settingsChanged(from: oldValue) } } }
    var section = Section.games
    var opened = false
    /// The first steps, over everything else.
    var welcomes = false

    private(set) var framework: Framework?
    private(set) var version: String?
    private(set) var libraries: [SteamLibrary]?
    private(set) var own: [OwnEngine] = []
    /// What Mast knows of single games, and the Mac's apps of Windows programs.
    private(set) var rules: [GameRule] = []
    var apps: MacApps?
    private(set) var toolkits: [Toolkit.Copy] = []
    var vr = Headsets()
    private(set) var toolkit = Toolkit.State.absent
    private(set) var lastGame: LastGame?
    /// What the page Logs shows: the files, the report that was made last with what is in it, and what a program needs.
    private(set) var logs: [Logs.Entry] = []
    private(set) var report: (zip: URL, names: [String])?
    private(set) var reporting = false
    private(set) var needs: [String]?
    /// Where Steam is installed.
    private(set) var steams: [URL] = []
    /// The game whose page is open.
    var game: String?
    /// The folder that is being made one game, or changed.
    var folderWork: FolderWork?
    /// What couldn't be saved, or started, and what helps.
    var trouble: String? { didSet { remedy = nil } }
    var remedy: Remedy?
    var starting: Starting?
    /// A game that Mast offers to set up, or does.
    var settingUp: SettingUp?
    /// Steam is being quit for something that can't be done while it runs.
    var quitsSteam = false
    /// The boxes that a person opened, and the launchers whose installers they went to get.
    var unfolded: Set<String> = []
    var fetched: Set<Launcher> = []
    /// The programs that the app started and that haven't ended.
    var runs: [Run] = []
    /// Programs are being stopped.
    var stopping = false
    /// The Steam game that starts when somebody is signed in to Steam.
    var waiting: Waiting?
    private(set) var launchers: [Launcher.Installed] = []
    private(set) var known: Set<String> = []
    private var stores: [Game] = []
    #if DEBUG
    /// For a picture of the page while games are looked for.
    func looksAgain() { libraries = nil }
    #endif
    /// Everything that the first page shows was looked for.
    var isReady: Bool { libraries != nil }

    /// The app whose games are being taken over, and what it has: nil while it is looked for.
    var old: OldApp?
    var oldGames: OldGames?
    var chosen: Set<String> = []
    var takesSettings = true
    var moving: (name: String, share: Double)?
    var moved: [String] = []

    var toolkitStep = ToolkitStep.idle
    private(set) var watchesDownloads = false
    var update = UpdateState.idle
    var updated: String?
    var release: Release?
    /// What was done for what is outside the app, after an update or a move.
    var around: Surroundings.Result?

    var picker: PickerRequest?
    /// The view for a controller, while it is there.
    var big: BigPicture?
    let pads = Pads()

    /// The engines' caches, counted when a page shows them. `nil` while they are.
    private(set) var caches: [ShaderCaches.Program]?
    /// nil while they are counted.
    private(set) var containers: [Container]?
    private(set) var translations: Int64 = 0
    private(set) var picturesSize: Int64 = 0
    /// What the last clearing did.
    var said: String?
    private(set) var clearing = false

    @ObservationIgnored private let engines: OwnEngines
    @ObservationIgnored private let setup: ToolkitSetup
    @ObservationIgnored let installer: Installer?
    @ObservationIgnored private var watcher: FolderWatcher?
    @ObservationIgnored private var downloads: FolderWatcher?
    @ObservationIgnored var signIn: FolderWatcher?
    @ObservationIgnored let stopsMoving = Flag()
    @ObservationIgnored private var handled = Set<String>()
    @ObservationIgnored var loading: Task<Void, Never>?
    @ObservationIgnored var settingWork: Task<Void, Never>?
    @ObservationIgnored var ends: ProcessWatcher?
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
        welcomes = !settings.started
        if let given = ProcessInfo.processInfo.environment["MAST_APP_SECTION"].flatMap(Section.init) { section = given }
    }

    /// From the sidebar, Games is the list again, not the game that was open.
    func open(_ new: Section) {
        leaveBigPicture()
        (game, folderWork) = (nil, nil)
        old = moving == nil ? nil : old
        (said, trouble) = (nil, nil)
        section = new
        if new == .games { look() }
    }

    var build: Build { installer?.app.build ?? .running }
    var environment: [String: String] { ProcessInfo.processInfo.environment }
    var appVersion: String { installer.map { _ in Bundle.main.infoDictionary?["CFBundleShortVersionString"] as? String ?? "" } ?? "" }

    // Starting and staying in step.

    func start() {
        ToolkitSetup.cleanUp(places)
        let pictures = pictures
        Task { try? await Command.aside { pictures.tidy() } }
        findFramework()
        Opener.register(in: Bundle.main.bundleURL)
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
        lookForServer()
        pads.act = { [weak self] in self?.act($0) }
        pads.start()
    }

    func findFramework() {
        framework = Framework.find(named: settings.framework, app: Bundle.main.bundleURL)
        version = nil
        guard let framework else { return }
        Task {
            let (version, rules) = (try? await Command.aside { (framework.version(), GameRule.all(in: framework.folder)) }) ?? (nil, [])
            self.version = version
            self.rules = rules
        }
    }

    /// Reads again what is on disk, once at a time.
    func look() {
        if looking { lookAgain = true; return }
        looking = true
        let steam = Steam(places: places, added: settings.libraries.map { URL(filePath: $0) })
        let places = places, engines = engines
        Task {
            let result = try? await Command.aside { (steam.find(), engines.list(), Toolkit.state(in: places.toolkit), LastGame(places.lastGame), Choices.used(places.nextUsed), Toolkit.copies(places)) }
            if let (found, own, toolkit, last, used, toolkits) = result {
                if libraries != found.libraries { libraries = found.libraries }
                if steams != found.installs { steams = found.installs }
                if launchers != found.launchers { launchers = found.launchers }
                if known != found.known { known = found.known }
                if stores != found.others { stores = found.others }
                if self.own != own { self.own = own }
                if self.toolkit != toolkit { self.toolkit = toolkit }
                if lastGame != last { lastGame = last }
                if self.toolkits != toolkits { self.toolkits = toolkits }
                watcher?.watch(found.watched + [places.support, places.engines].filter(Files.isFolder))
                var changed = settings
                Choices.remember(found.libraries, in: &changed, volumes: places.volumes)
                // A game has had the choice that was for one.
                if let next = changed.next, used == next.number { changed.next = nil }
                if changed != settings { settings = changed } else { writeChoices() }
            }
            looking = false
            lookForApps()
            if lookAgain { lookAgain = false; look() }
        }
    }

    // Preferences.

    private func settingsChanged(from old: Preferences) {
        do {
            try file.save(settings)
            if trouble == L("trouble.save") { trouble = nil }
        } catch { trouble = L("trouble.save") }
        writeChoices()
        if old.libraries != settings.libraries { look() }
        if old.framework != settings.framework { findFramework() }
        if old.appearance != settings.appearance { applyAppearance() }
    }

    private func writeChoices() {
        // Mullion doesn't make the folder for its log.
        if settings.more.log == true || settings.games.values.contains(where: { $0.more.log == true }) {
            try? FileManager.default.createDirectory(at: places.logs, withIntermediateDirectories: true)
        }
        do { try Choices.write(settings, to: places); try GameFolders.write(settings.own, to: places) } catch { trouble = L("trouble.save") }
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
    var choices: [Engine] { [.mullion, .dxvk] + (offersD3DMetal ? [.d3dMetal] : []) + [.openGL] + own.map { .own($0.id) } }
    /// The build for Rosetta 2 has no bridge to it, and then nothing in the app speaks of it.
    var offersD3DMetal: Bool { Build.running == .arm64 || framework?.bridges.contains("D3DMetal") == true }
    var sections: [Section] { Section.allCases.filter { $0 != .toolkit || offersD3DMetal } }

    func name(_ engine: Engine) -> String {
        switch engine {
        case .mullion: "Mullion"
        case .dxvk: "VKD3D / DXVK / D7VK"
        case .openGL: "OpenGL"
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
    func isFavourite(_ game: Game) -> Bool { settings.favourites.contains(game.app) }
    func isHidden(_ game: Game) -> Bool { settings.hidden.contains(game.app) }
    /// Puts a game's number in a list of the settings, or takes it out.
    func mark(_ game: Game, _ list: WritableKeyPath<Preferences, [String]>, _ on: Bool) {
        var all = Set(settings[keyPath: list])
        if on { all.insert(game.app) } else { all.remove(game.app) }
        settings[keyPath: list] = all.sorted()
    }
    /// Games as they are listed: favourites first, and hidden ones only if the person wants to see them.
    func listed(_ games: [Game], _ search: String = "") -> [Game] {
        let shown = games.filter { (search.isEmpty || $0.name.localizedStandardContains(search)) && (settings.showHidden || !isHidden($0)) }
        return shown.filter(isFavourite) + shown.filter { !isFavourite($0) }
    }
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
            case .runtime(let name): L("refusal.runtime", name, Build.running.rawValue)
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
        if changed.nextEngine == .own(engine.id) { changed.nextEngine = nil }
        for (app, choice) in changed.games where choice.engine == .own(engine.id) {
            changed.games[app]?.engine = nil
            if changed.games[app]?.isEmpty == true { changed.games[app] = nil }
        }
        settings = changed
        return nil
    }

    // Programs.

    /// `folder` is where the panel begins. In a `container` the program finds what is installed there, as a mod's installer has to. `name`
    /// says which one in the panel.
    func runProgram(in folder: URL? = nil, container: String? = nil, name: String? = nil) {
        guard framework != nil else { return }
        let panel = NSOpenPanel()
        panel.allowedContentTypes = ["exe", "msi"].compactMap { UTType(filenameExtension: $0) }
        panel.prompt = L("run.open")
        if let folder { panel.directoryURL = folder }
        if let name { panel.message = L("inside.panel", name) }
        guard panel.runModal() == .OK, let framework, let program = panel.url else { return }
        let start: @MainActor () -> Void = { [self] in
            begins(program.lastPathComponent, phase: .window)
            run(framework.process(for: program, settings: settings, places: places, container: container), name: program.lastPathComponent)
        }
        if let setup = GameSetup(program: program) {
            if !asksToSetUp(setup, go: start) { start() }
            return
        }
        // The opener has the rules for programs that are opened by themselves. In a chosen container it is that one's.
        if container == nil, Opener.open([program]) { return }
        start()
    }

    /// `ended` hears of the end. A launcher's exit code says nothing to a person, but for those of a program that wasn't started.
    func run(_ process: Process, name: String, launcher: Launcher? = nil, game: Game? = nil, ended: (@MainActor () -> Void)? = nil) {
        let run = Run(name: name, launcher: launcher, process: process), began = ContinuousClock.now
        process.terminationHandler = { [weak self] process in
            let code = process.terminationStatus
            // macOS asked once and never does again, so it is said here what is in the way. The program is the first path after `run`.
            let refused = code == 0 ? nil : process.arguments?.first { $0.hasPrefix("/") }.flatMap { Files.refused(URL(filePath: $0)) }
            Task { @MainActor in
                guard let self else { return }
                // `stopAll` has taken it out already, and an end that the person asked for is no failure.
                let stopped = !self.runs.contains { $0.id == run.id }
                self.runs.removeAll { $0.id == run.id }
                if !stopped, let refused {
                    self.fail(L("run.refused", name, FileManager.default.displayName(atPath: refused.path)), .privacy)
                } else if !stopped, launcher == nil ? code != 0 : code == 126 || code == 127 {
                    let early = ContinuousClock.now - began < .seconds(30)
                    self.fail(L(early && game != nil ? "run.early" : "run.ended", name, String(code)), game.map { .engine($0.id) })
                }
                // A launcher hands its order over to the one that runs, and ends.
                if launcher == nil || code != 0, self.starting?.name == name { self.starting = nil }
                // An installer or a launcher may have changed what there is.
                self.look()
                ended?()
            }
        }
        do {
            try process.run()
            trouble = nil
            runs.append(run)
            // The core says for itself when it has used it.
            if framework?.readsChoices == false, settings.next != nil { settings.next = nil }
        } catch {
            starting = nil
            fail(L("run.failed", name), .framework)
        }
    }

    /// The games that aren't Steam's: those that launchers in Mast installed, and those that the person added or took over.
    var others: [Game] {
        let own = settings.own.filter { own in !stores.contains { $0.folder.path == own.folder } }.map(Game.init)
        return (stores + own).sorted { $0.name.localizedStandardCompare($1.name) == .orderedAscending }
    }

    // Pictures.

    var pictures: Pictures {
        let server = environment["MAST_APP_PICTURES"].flatMap(URL.init(string:)) ?? Pictures.steam
        return Pictures(places: places, installs: steams, server: settings.loadPictures ? server : nil)
    }
    /// Counts up when a picture was changed, so that views ask for it again.
    private(set) var pictureChanges = 0

    func choosePicture(_ game: Game) {
        let panel = NSOpenPanel()
        panel.allowedContentTypes = [.image]
        guard panel.runModal() == .OK, let url = panel.url else { return }
        changePicture { try $0.choose(url, for: game.app) }
    }
    func forgetPicture(_ game: Game) { changePicture { try $0.forgetOwn(game.app) } }
    func hasOwnPicture(_ game: Game) -> Bool { _ = pictureChanges; return Files.isFile(pictures.own(game.app)) }
    private func changePicture(_ work: (Pictures) throws -> Void) {
        do { try work(pictures); trouble = nil } catch { trouble = L("picture.not") }
        PictureStore.shared.empty()
        pictureChanges += 1
    }

    // Caches.

    /// Counts what the engines keep, of all programs or of a game's.
    func countCaches(of game: Game? = nil) async {
        let kept = ShaderCaches(places: places), pictures = pictures, folder = game?.folder
        caches = nil
        let result = try? await Command.aside {
            let names = folder.map { ShaderCaches.programs(in: $0) }
            return (kept.programs(named: names), folder == nil ? kept.translationsSize() : 0, folder == nil ? pictures.size() : 0)
        }
        guard !Task.isCancelled else { return }
        (caches, translations, picturesSize) = result ?? ([], 0, 0)
    }

    func clear(_ kinds: Set<ShaderCaches.Kind>, of game: Game? = nil) {
        let kept = ShaderCaches(places: places), folder = game?.folder
        clearing("cache.unsure", again: game) { kept.clear(kinds, named: folder.map { ShaderCaches.programs(in: $0) }) }
    }
    func clearTranslations() {
        let kept = ShaderCaches(places: places)
        clearing("trans.busy", again: nil) { kept.clearTranslations() }
    }
    func clearPictures() {
        pictures.clear()
        PictureStore.shared.empty()
        picturesSize = pictures.size()
        pictureChanges += 1
    }

    private func clearing(_ unsure: String, again game: Game?, _ work: @escaping @Sendable () -> ShaderCaches.Cleared) {
        guard !clearing else { return }
        (clearing, said) = (true, nil)
        Task {
            if let done = try? await Command.aside(work) {
                var words: [String] = []
                if done.unsure { words.append(L(unsure)) } else if done.freed > 0 || done.running.isEmpty { words.append(L("cache.cleared", done.freed.asSize)) }
                if !done.running.isEmpty { words.append(L("cache.running", done.running.joined(separator: ", "))) }
                if done.failed { words.append(L("cache.failed")) }
                said = words.joined(separator: " ")
            }
            clearing = false
            await countCaches(of: game)
        }
    }

    // Containers.

    func countContainers() async {
        let places = places
        let all = try? await Command.aside { Container.all(in: places) }
        if !Task.isCancelled { containers = all ?? [] }
    }
    func remove(_ some: [Container]) {
        guard !clearing else { return }
        (clearing, said) = (true, nil)
        Task {
            let results = (try? await Command.aside { some.map { ($0.name, $0.remove()) } }) ?? []
            var words: [String] = []
            let done = results.filter { $0.1 == .done }.count, busy = results.filter { $0.1 == .inUse }.map(\.0)
            if done > 0 { words.append(L("containers.done", done.asNumber)) }
            if !busy.isEmpty { words.append(L("containers.busy", busy.joined(separator: ", "))) }
            if results.contains(where: { $0.1 == .failed }) { words.append(L("containers.failed")) }
            said = words.joined(separator: " ")
            clearing = false
            await countContainers()
            look()
        }
    }

    // Help.

    func stopPrograms() {
        guard let framework else { return }
        let folder = framework.folder
        Task {
            let count = (try? await Command.aside { Hosts.stop(in: folder) }) ?? 0
            said = L("stop.done", count.asNumber)
        }
    }

    private func cleaner() -> Cleaner { Cleaner(volumes: Cleaner.volumes(places)) }

    /// Makes the zip where the person says. They look into it and give it to somebody themself.
    func saveReport(program: URL?, words: String) {
        let panel = NSSavePanel()
        panel.nameFieldStringValue = Report.name()
        panel.allowedContentTypes = [.zip]
        panel.directoryURL = FileManager.default.urls(for: .desktopDirectory, in: .userDomainMask).first
        guard panel.runModal() == .OK, let zip = panel.url else { return }
        let app = appVersion, framework = framework, places = places, cleaner = cleaner()
        (reporting, report) = (true, nil)
        Task {
            do {
                let names = try await Command.aside { try Report.make(zip, app: app, framework: framework, places: places, program: program, words: words, cleaner: cleaner) }
                report = (zip, names)
            } catch { trouble = L("trouble.save") }
            reporting = false
        }
    }

    /// `mast check`: what the program needs of Windows, and what of it Mast hasn't.
    func lookIntoProgram(_ program: URL?) {
        guard let program, let framework else { return }
        let command = framework.command.path, cleaner = cleaner()
        reporting = true
        Task {
            let said = try? await Command.aside { try Command.run(command, ["check", program.path]) }
            needs = said.map { cleaner.clean(String(decoding: $0.output, as: UTF8.self) + $0.errors).split(separator: "\n", omittingEmptySubsequences: false).map(String.init) }
            reporting = false
        }
    }

    func lookForLogs() async {
        let all = Logs(places: places)
        if let found = try? await Command.aside({ all.list() }), found != logs { logs = found }
    }
    func end(of log: Logs.Entry) async -> [String] {
        let url = log.url, cleaner = cleaner()
        return (try? await Command.aside { Logs.end(of: url, cleaner: cleaner) }) ?? []
    }
    func clearLogs() {
        let all = Logs(places: places)
        Task {
            _ = try? await Command.aside { all.clear() }
            await lookForLogs()
        }
    }

    func pickProgram() -> URL? {
        let panel = NSOpenPanel()
        panel.allowedContentTypes = [UTType(filenameExtension: "exe"), UTType(filenameExtension: "msi")].compactMap { $0 }
        return panel.runModal() == .OK ? panel.url : nil
    }

    func show(_ folder: URL) {
        try? FileManager.default.createDirectory(at: folder, withIntermediateDirectories: true)
        NSWorkspace.shared.open(folder)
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

    /// Which of the versions games get from their next start on.
    func use(_ copy: Toolkit.Copy) { change(copy) { try Toolkit.use($0, $1) } }
    func remove(_ copy: Toolkit.Copy) { change(copy) { try Toolkit.remove($0, $1) } }
    private func change(_ copy: Toolkit.Copy, _ work: @escaping @Sendable (Toolkit.Copy, Places) throws -> Void) {
        let places = places
        Task {
            do { try await Command.aside { try work(copy, places) }; trouble = nil } catch { trouble = L("trouble.save") }
            toolkitStep = .idle
            look()
        }
    }
}
