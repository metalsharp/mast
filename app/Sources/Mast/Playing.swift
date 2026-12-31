// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only

import AppKit
import MastKit
import os
import UniformTypeIdentifiers

/// A program that the app started.
struct Run: Identifiable, Equatable {
    let id = UUID()
    let name: String
    var launcher: Launcher?
    let process: Process

    static func == (a: Run, b: Run) -> Bool { a.id == b.id }
}

/// A game that waits for Steam. `since` is nil if Steam ran before, as then an earlier sign-in counts too. `bridge`: it starts
/// through the Steam bridge, as a game with the Linux switch on does.
struct Waiting: Equatable {
    let game: Game
    let since: Date?
    var bridge = false
}

/// A yes or no that another thread asks for.
final class Flag: Sendable {
    private let value = OSAllocatedUnfairLock(initialState: false)
    var isSet: Bool { get { value.withLock { $0 } } set { value.withLock { $0 = newValue } } }
}

// Starting games and launchers.
extension Model {
    var openGame: Game? { game.flatMap { id in libraries?.lazy.flatMap(\.games).first { $0.id == id } ?? others.first { $0.id == id } } }
    func launcher(_ launcher: Launcher) -> Launcher.Installed? { launchers.first { $0.launcher == launcher } }

    func launch(_ launcher: Launcher.Installed) {
        guard let framework else { return }
        begins(launcher.launcher.name, phase: .window)
        run(framework.process(for: Start(launcher), settings: settings, places: places), name: launcher.launcher.name, launcher: launcher.launcher)
    }

    func canPlay(_ game: Game) -> Bool { framework != nil && game.state != .missing && !isStarting(game) }

    func play(_ game: Game) {
        guard let framework else { return }
        trouble = nil
        guard choice(game).linux == true, framework.runsLinux else { return playForWindows(game) }
        let choice = choice(game), places = places
        begins(game.name, game: game.id, phase: .window)
        Task {
            // One that has no Linux version of its own starts with a Linux process beside it: Steam's games by the bridge.
            guard let start = (try? await Command.aside { Start(linux: game, choice: choice) }) ?? nil else {
                if game.isSteams { return startInSteam(game, bridge: true) }
                starting = nil
                return playForWindows(game)
            }
            playForLinux(game, start, framework, places)
        }
    }

    private func playForWindows(_ game: Game) {
        guard let framework else { return }
        guard game.isSteams else {
            let choice = choice(game), launchers = launchers
            begins(game.name, game: game.id, phase: .window)
            Task {
                guard let start = (try? await Command.aside { Start(game, choice: choice, launchers: launchers) }) ?? nil else {
                    return explain(game, game.own?.shared == nil ? L("play.noprogram", game.name) : L("gamefolder.nofile", game.program ?? game.name))
                }
                run(framework.process(for: start, settings: settings, places: places), name: game.name, launcher: launchers.first { $0.program == start.program }?.launcher, game: game)
            }
            return
        }
        startInSteam(game)
    }

    /// The game's Linux version, by itself: Steam and other launchers have no part in it.
    private func playForLinux(_ game: Game, _ start: Start, _ framework: Framework, _ places: Places) {
        let process = framework.linuxProcess(for: start, places: places)
        run(process, name: game.name) {
            // Its reason is worth more than the number.
            let said = self.trouble
            guard process.terminationStatus != 0, said != nil else { return }
            Task {
                // What it said last may still be on its way.
                try? await Task.sleep(for: .milliseconds(400))
                if self.trouble == said, let said, let words = LinuxPrograms.lastWords(places.linuxLog(of: start)) { self.fail(said + "\n" + words) }
            }
        }
    }

    /// By way of the program's own entry for headsets, as SteamVR's library does it.
    func playInVR(_ game: Game) {
        guard let framework, let steam = launcher(.steam) else { return }
        begins(game.name, game: game.id, phase: .steam)
        run(framework.process(for: Start(steam, arguments: ["steam://launch/\(game.app)/VR"]), settings: settings, places: places), name: game.name, launcher: .steam)
    }

    private func startInSteam(_ game: Game, bridge: Bool = false) {
        guard let framework else { return }
        guard let steam = launcher(.steam) else { return explain(game, L("play.nosteam"), .launcher(.steam)) }
        guard let library = libraries?.first(where: { $0.games.contains(game) }) else { return }
        guard known.contains(library.folder.path) else { return explain(game, L("library.unknown"), .library(library.folder)) }
        Task {
            let state = SteamState(steam)
            let (runs, signedIn) = (try? await Command.aside { (state.runs(), state.isSignedIn()) }) ?? (false, false)
            if runs, signedIn { return bridge ? launchInBridge(steam, game) : tellSteam(steam, game) }
            // A game that starts together with Steam doesn't find it. So Steam comes first, and the game when somebody is signed in.
            waiting = Waiting(game: game, since: runs ? nil : Date(), bridge: bridge)
            begins(game.name, game: game.id, phase: .signIn)
            let watcher = FolderWatcher(pause: 1) { Task { @MainActor in self.checkSignIn(ended: false) } }
            // The folder too, as the core puts a new file in the old one's place at times.
            watcher.watch([state.registry, steam.root])
            signIn = watcher
            run(framework.process(for: Start(steam), settings: settings, places: places), name: Launcher.steam.name, launcher: .steam) { self.checkSignIn(ended: true) }
        }
    }

    /// Goes to the game's page, where the reason is at the top.
    private func explain(_ game: Game, _ text: String, _ remedy: Remedy? = nil) {
        section = .games
        (self.game, starting) = (game.id, nil)
        fail(text, remedy)
    }

    private func tellSteam(_ steam: Launcher.Installed, _ game: Game) {
        guard let framework, let arguments = Launcher.steam.startArguments(game.app) else { return }
        begins(game.name, game: game.id, phase: .steam)
        run(framework.process(for: Start(steam, arguments: arguments), settings: settings, places: places), name: game.name, launcher: .steam)
    }

    /// A game that the Linux switch starts although its folder has only Windows files: it starts directly, with a Linux process
    /// beside it, and reaches Steam, which runs in Steam's container, through the bridge, see docs/steam-bridge.md.
    private func launchInBridge(_ steam: Launcher.Installed, _ game: Game) {
        guard let framework, let library = libraries?.first(where: { $0.games.contains(game) }) else { return }
        let choice = choice(game), places = places, bridge = SteamBridge(framework)
        begins(game.name, game: game.id, phase: .steam)
        Task {
            guard let starts = (try? await Command.aside { bridge.starts(steam: steam, game: game, library: library, choice: choice, places: places) }) ?? nil else {
                return explain(game, L("play.noprogram", game.name))
            }
            let log = places.logs.appending(path: "steambridge.log")
            let said = (try? LinuxPrograms.keep(log))?.fileHandleForWriting ?? FileHandle.nullDevice
            // The host beside Steam first: the fake looks for it for a while, and ends the game when it is gone.
            let host = framework.process(for: starts.host, settings: settings, places: places)
            (host.standardOutput, host.standardError) = (said, said)
            do { try host.run() } catch { return fail(L("run.failed", game.name), .framework) }
            let process = framework.process(for: starts.fake, settings: settings, places: places)
            (process.standardOutput, process.standardError) = (said, said)
            run(process, name: game.name, game: game) {
                if host.isRunning { host.terminate() }
            }
        }
    }

    private func checkSignIn(ended: Bool) {
        guard let waiting, let steam = launcher(.steam) else { return }
        let state = SteamState(steam)
        signIn?.watch([state.registry, steam.root])
        Task {
            // Steam starts itself again after an update, so the end of the first one says little.
            let (signedIn, runs) = (try? await Command.aside { (state.isSignedIn(since: waiting.since), !ended || state.runs()) }) ?? (false, false)
            guard self.waiting == waiting else { return }
            if signedIn, runs {
                stopWaiting()
                if waiting.bridge { launchInBridge(steam, waiting.game) } else { tellSteam(steam, waiting.game) }
            } else if !runs {
                stopWaiting()
                trouble = L("play.ended", waiting.game.name)
            }
        }
    }

    func stopWaiting() {
        if starting?.phase == .signIn { starting = nil }
        (waiting, signIn) = (nil, nil)
    }

    // Launchers and libraries.

    /// The store's own installer, which the person's browser loads.
    func getInstaller(_ launcher: Launcher) {
        fetched.insert(launcher)
        NSWorkspace.shared.open(launcher.installer)
    }
    private var downloads: URL { FileManager.default.urls(for: .downloadsDirectory, in: .userDomainMask)[0] }
    func openInstaller() { runProgram(in: downloads) }
    /// An installer that has to find what is in a container already.
    func install(into container: String, name: String) { runProgram(in: downloads, container: container, name: name) }
    /// The container of a game that a launcher in Mast has.
    /// The container that a game runs in: its launcher's, or its own if the person added it. Nil if nothing would start it.
    func container(of game: Game) async -> String? {
        if let id = (game.isSteams ? .steam : game.store).flatMap(launcher)?.container { return id }
        guard !game.isSteams, let framework else { return nil }
        let choice = choice(game), launchers = launchers
        return (try? await Command.aside {
            Start(game, choice: choice, launchers: launchers).flatMap { $0.container ?? framework.container(of: $0.program) }
        }) ?? nil
    }

    func steamHas(_ library: String) -> Bool { known.contains(library) }
    /// The game's library, if Mast's Steam is there and doesn't know it yet.
    func unknownLibrary(of game: Game) -> URL? {
        guard game.isSteams, launcher(.steam) != nil, let library = libraries?.first(where: { $0.games.contains(game) }) else { return nil }
        return steamHas(library.id) ? nil : library.folder
    }

    func addToSteam(_ library: URL) {
        guard let steam = launcher(.steam) else { return }
        Task {
            if let running = await steamInTheWay(steam) { return fail(running, .quitSteam(.library(library))) }
            let problem = await giveSteam(library, steam)
            trouble = problem
            if problem == nil { said = L("library.added") }
            look()
        }
    }

    /// What to say if something runs in Steam's container.
    private func steamInTheWay(_ steam: Launcher.Installed) async -> String? {
        switch (try? await Command.aside { SteamState(steam).use() }) ?? .none { case .steam: L("library.running"); case .other: L("library.busy"); case .none: nil }
    }

    /// Gives what went wrong as a text.
    private func giveSteam(_ library: URL, _ steam: Launcher.Installed) async -> String? {
        do {
            try await Command.aside { try SteamLibraries(steam).add(library, use: SteamState(steam).use()) }
            return nil
        } catch let problem as SteamLibraries.Problem {
            return switch problem {
            case .running: L("library.running")
            case .busy: L("library.busy")
            case .neverStarted: L("library.never")
            case .noLetter: L("library.letters")
            case .unreadable: L("library.unreadable")
            case .notALibrary: L("games.nolibrary", library.lastPathComponent)
            }
        } catch { return error.localizedDescription }
    }

    // Games that aren't Steam's.

    func addGame() {
        let panel = NSOpenPanel()
        // Linux programs have no ending by which the Mac knows them.
        let linux = framework?.runsLinux == true
        if !linux { panel.allowedContentTypes = ["exe"].compactMap { UTType(filenameExtension: $0) } }
        guard panel.runModal() == .OK, let program = panel.url.map(Files.real) else { return }
        if linux, program.pathExtension.lowercased() != "exe" { return addLinux(program) }
        let folder = program.deletingLastPathComponent()
        // It is in a folder that is one game already.
        if let around = settings.folderGame(around: program) {
            let path = String(program.path.dropFirst(around.folder.count + 1))
            if around.shared?.programs.contains(where: { $0.path == path }) == true { game = around.id } else { look(into: URL(filePath: around.folder), adding: [path]) }
            return
        }
        let beside = others.filter { $0.folder.path == folder.path }
        if let there = beside.first(where: { $0.own == nil || ($0.own?.program ?? program.lastPathComponent) == program.lastPathComponent }) { game = there.id; return }
        let new = OwnGame(name: program.deletingPathExtension().lastPathComponent, folder: folder.path, program: program.lastPathComponent)
        guard !beside.isEmpty, canAddFolders, let framework else { return add(new) }
        // Two programs of one folder are one game, but not where many lie that have nothing to do with each other.
        Task {
            if (try? await Command.aside { framework.fit(folder) }) == .yes { look(into: folder, adding: [program.lastPathComponent]) } else { add(new) }
        }
    }
    private func addLinux(_ program: URL) {
        guard LinuxPrograms.isOne(program) else { return fail(L("linux.not", program.lastPathComponent)) }
        let folder = program.deletingLastPathComponent().path, name = program.lastPathComponent
        if let there = settings.own.first(where: { $0.folder == folder && $0.program == name }) { game = there.id; return }
        let new = OwnGame(name: name, folder: folder, program: name)
        var choice = GameChoice(folder: folder)
        choice.linux = true
        settings.games[new.id] = choice
        add(new)
    }
    private func add(_ new: OwnGame) {
        settings.own.append(new)
        game = new.id
    }

    func isOwn(_ game: Game) -> Bool { settings.own.contains { $0.id == game.app } }
    /// The files stay.
    func forget(_ game: Game) {
        self.game = nil
        var changed = settings
        changed.own.removeAll { $0.id == game.app }
        changed.games[game.app] = nil
        settings = changed
    }
}

// Taking games over from another app.
extension Model {
    static func name(_ app: OldApp) -> String {
        switch app { case .metalSharp: "MetalSharp-Wine"; case .crossOver: "CrossOver"; case .folder(let url): url.lastPathComponent }
    }

    func open(_ app: OldApp) {
        (section, old, oldGames, moved, trouble) = (.settings, app, nil, [], nil)
        findOld()
    }
    func openOldFolder() { if let folder = pickFolder() { open(.folder(folder)) } }

    private func findOld() {
        guard let app = old else { return }
        let places = places
        Task {
            guard let found = try? await Command.aside({ OldGames(in: app, places: places) }), old == app else { return }
            oldGames = found
            // What costs room is the person's to choose.
            chosen = Set(found.libraries.filter { !$0.inside }.map(\.id) + found.all.filter { game in !isThere(game) && (!game.inside || target(game)?.isClone == true) }.map(\.id))
        }
    }

    private var mover: Mover { Mover(places: places, steam: launcher(.steam)) }
    func target(_ game: OldGame) -> Mover.Target? { mover.target(for: game) }
    /// It is in Mast already, from an earlier time.
    func isThere(_ game: OldGame) -> Bool {
        _ = moved   // The disk says it, and a view looks again only when something of the model's changed.
        if game.inside { return target(game).map { Files.isFolder($0.folder) } ?? false }
        return game.store == .steam ? known.contains { game.folder.path.hasPrefix($0 + "/") } : settings.own.contains { $0.folder == game.folder.path }
    }

    /// Those that would be taken over now.
    private var plan: (libraries: [OldGames.Library], games: [OldGame]) {
        guard let found = oldGames else { return ([], []) }
        let steam = launcher(.steam) != nil
        let libraries = found.libraries.filter { !$0.inside && steam && chosen.contains($0.id) && !known.contains($0.id) }
        let games = (found.libraries.filter(\.inside).flatMap(\.games) + found.others).filter { chosen.contains($0.id) && !isThere($0) && ($0.store != .steam || steam) }
        return (libraries, games)
    }
    var hasPlan: Bool { let plan = plan; return !plan.libraries.isEmpty || !plan.games.isEmpty }

    func takeOver() {
        let (libraries, games) = plan, mover = mover, steam = launcher(.steam), stop = stopsMoving
        stop.isSet = false
        (moved, trouble) = ([], nil)
        moving = ("", 0)
        Task {
            // Asked before anything is copied, so that nothing is done by halves.
            if let steam, !libraries.isEmpty || games.contains(where: { $0.store == .steam }), let running = await steamInTheWay(steam) {
                moving = nil
                return fail(running, .quitSteam(.takeOver))
            }
            var count = 0, notes: [String] = [], changed = settings, own: [OwnGame] = [], added: [String] = []
            @MainActor func keep(_ game: OldGame, _ folder: URL) {
                count += 1
                guard takesSettings else { return }
                var left = game.left
                if var choice = game.choice, changed.games[game.key] == nil {
                    if choice.engine == .d3dMetal, problem(.d3dMetal) != nil { choice.engine = nil; left.append("D3DMetal") }
                    choice.folder = folder.path
                    if !choice.isEmpty { changed.games[game.key] = choice }
                }
                if !left.isEmpty { notes.append(L("old.left", game.name, left.joined(separator: ", "))) }
            }
            for library in libraries {
                guard let steam else { continue }
                if let problem = await giveSteam(library.folder, steam) { notes.append("\(library.folder.lastPathComponent): \(problem)"); continue }
                added.append(library.id)
                for game in library.games { keep(game, game.folder) }
            }
            for game in games {
                if stop.isSet { break }
                var folder = game.folder
                if game.inside {
                    moving = (game.name, 0)
                    do {
                        let target = try await Command.aside {
                            try mover.copy(game, steamRuns: game.store == .steam && steam.map { SteamState($0).runs() } ?? false) { share in
                                Task { @MainActor in if self.moving?.name == game.name { self.moving?.share = share } }
                                return !stop.isSet
                            }
                        }
                        folder = target.folder
                        if let library = target.library, let steam, !SteamLibraries(steam).has(library), let problem = await giveSteam(library, steam) { notes.append(problem) }
                    } catch Mover.Problem.cancelled { break } catch {
                        notes.append("\(game.name): \(text(error))")
                        continue
                    }
                }
                if game.store != .steam {
                    own.append(OwnGame(id: game.key, name: game.name, folder: folder.path, program: game.program, store: game.store, number: game.number))
                }
                keep(game, folder)
            }
            // What the person set meanwhile stays.
            var now = settings
            now.own += own.filter { new in !now.own.contains { $0.id == new.id } }
            now.libraries += added.filter { !now.libraries.contains($0) }
            for (key, choice) in changed.games where now.games[key] == nil { now.games[key] = choice }
            settings = now
            moving = nil
            moved = [L("old.done", count.asNumber)] + notes
            look()
        }
    }

    private func text(_ error: any Error) -> String {
        switch error as? Mover.Problem {
        case .noRoom(let bytes): L("old.noroom", bytes.asSize)
        case .there: L("old.exists")
        case .steamRuns: L("library.running")
        case .noSteam: L("old.steam")
        case .failed(let text): text
        case .cancelled, nil: error.localizedDescription
        }
    }

    /// Ends the programs Mast started and the Windows programs in the framework.
    func stopAll() {
        let processes = runs
        runs.removeAll()
        starting = nil
        waiting = nil
        signIn = nil
        for run in processes where run.process.isRunning { run.process.terminate() }
        let framework = framework
        stopping = true
        Task {
            if let framework { _ = try? await Command.aside { Hosts.stop(in: framework.folder) } }
            stopping = false
        }
    }
}
