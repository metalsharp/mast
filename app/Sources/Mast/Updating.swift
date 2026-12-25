// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only

import AppKit
import MastKit

// New versions of Mast: the app with the framework, its engines and all else that is in it, and then what is outside and belongs to it.
extension Model {
    private var feed: ReleaseFeed { ReleaseFeed(environment["MAST_APP_FEED"].flatMap(URL.init(string:)) ?? ReleaseFeed.github) }

    func afterUpdate() {
        guard let installer else { return }
        Task {
            let found = (try? await Command.aside { installer.recover() }) ?? .nothing
            switch found {
            case .updated(_, let to): updated = to
            case .ready(let version): update = .ready(version)
            case .wentBack: update = .failed(.notStarted)
            case .nothing: break
            }
            // Loaded and checked while the app ran before. Now is when it disturbs least.
            if case .ready = found {
                if settings.automaticUpdates { await install(asked: false) }
                return
            }
            await renewSurroundings()
            if case .wentBack = found { return }
            if settings.automaticUpdates { await checkForUpdates(quiet: true) }
        }
    }

    /// Pictures and tests with a folder of their own leave the person's alone.
    private var hasSurroundings: Bool { environment["MAST_APP_SUPPORT"] == nil }

    func renewSurroundings() async {
        guard hasSurroundings, let app = installer?.app else { return }
        let surroundings = Surroundings(places: places, app: app), named = settings.framework
        guard let result = try? await Command.aside({ surroundings.isNeeded ? surroundings.renew(named: named) : nil }) else { return }
        around = result
        if case .leftBehind = result.outside { settings.framework = nil } else if result.outside != nil { findFramework() }
        guard !result.waitsFor.isEmpty, let named else { return }
        let users = Processes.users(of: URL(filePath: named)).map(\.id)
        ends = ProcessWatcher(users) { [weak self] in Task { @MainActor in await self?.renewSurroundings() } }
    }

    func checkForUpdates(quiet: Bool = false) async {
        guard let installer, let current = Version(appVersion) else { return }
        switch update { case .asking, .loading, .checking, .installing, .ready, .waiting: return; default: break }
        update = .asking
        do {
            let all = try await feed.releases()
            guard let new = Release.newest(of: all, after: current, for: installer.app.build) else { update = all.isEmpty ? .noRelease : .newest; return }
            release = new
            update = .found(new)
            // A build that can't replace itself says so at the button, and loads nothing.
            if quiet, settings.automaticUpdates, (try? installer.canUpdate()) != nil { load(new) }
        } catch { update = quiet ? .idle : .offline }
    }

    /// `then` puts it in place at once, for a person who has asked for the update.
    func load(_ release: Release, thenInstall: Bool = false) {
        guard let installer, let version = release.version else { return }
        do { try installer.canUpdate() } catch { update = .failed(error as? UpdateProblem ?? .files); return }
        update = .loading(0)
        let feed = feed, place = installer.image(version)
        loading = Task {
            do {
                try await feed.download(release, for: installer.app.build, to: place) { done in
                    Task { @MainActor in
                        // A bar needs no more steps than this.
                        if case .loading(let shown) = self.update, done - shown >= 0.01 || done >= 1 { self.update = .loading(done) }
                    }
                }
                update = .checking
                try await Command.aside { try installer.prepare(place, version: version) }
                update = .ready(version.description)
                if thenInstall { await install() }
            } catch { update = Task.isCancelled ? .found(release) : .failed(error as? UpdateProblem ?? .files) }
        }
    }

    func stopLoading() { loading?.cancel() }

    /// Puts the new version in place, starts it, and ends this one only when that one says that it runs. If it doesn't, this one goes back.
    /// Windows programs keep the version that they started with: a person who `asked` sees which ones it waits for.
    func install(asked: Bool = true) async {
        let version: String
        switch update { case .ready(let it), .waiting(let it, _): version = it; default: return }
        guard let installer else { return }
        ends = nil
        let bundle = installer.app.bundle
        func wait() async {
            guard asked, let users = try? await Command.aside({ Processes.users(of: bundle) }), !users.isEmpty else { update = .ready(version); return }
            update = .waiting(version, Processes.names(users))
            ends = ProcessWatcher(users.map(\.id)) { [weak self] in Task { @MainActor in await self?.install() } }
        }
        if (try? await Command.aside({ Processes.users(of: bundle).isEmpty })) == false { await wait(); return }
        update = .installing(version)
        do { try await Command.aside { try installer.exchange() } } catch {
            let problem = error as? UpdateProblem ?? .files
            if problem == .gameRunning { await wait() } else { update = .failed(problem) }
            return
        }
        let (events, tell) = AsyncStream.makeStream(of: Bool.self)
        let watcher = FolderWatcher(pause: 0.1) { if installer.hasStarted { tell.yield(true) } }
        watcher.watch([places.updates])
        let plan = NSWorkspace.OpenConfiguration()
        plan.createsNewApplicationInstance = true
        plan.environment = environment.filter { $0.key.hasPrefix("MAST_") }
        let new = try? await NSWorkspace.shared.openApplication(at: bundle, configuration: plan)
        let ended = new?.observe(\.isTerminated) { app, _ in if app.isTerminated { tell.yield(false) } }
        let limit = Task { try await Task.sleep(for: .seconds(45)); tell.yield(false) }
        var started = false
        if new != nil { for await answer in events { started = answer; break } }
        limit.cancel()
        ended?.invalidate()
        withExtendedLifetime(watcher) {}
        if started { NSApp.terminate(nil); return }
        new?.forceTerminate()
        _ = try? await Command.aside { try installer.goBack() }
        update = .failed(.notStarted)
    }

    /// Only from a button that names the programs.
    func endProgramsAndInstall() {
        guard case .waiting = update, let bundle = installer?.app.bundle else { return }
        ends = nil
        Task {
            _ = try? await Command.aside { Processes.end(usersOf: bundle) }
            await install()
        }
    }

    func stopWaitingForPrograms() {
        ends = nil
        if case .waiting(let version, _) = update { update = .ready(version) }
    }
}
