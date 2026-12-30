// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only

import AppKit
import MastKit
import SwiftUI

/// What a person started and what isn't there to see yet.
struct Starting: Equatable, Identifiable {
    /// What is being waited for: somebody to sign in to Steam, Steam to start the game, the program's first window, or longer than usual.
    enum Phase: Equatable { case signIn, steam, window, slow }
    let id = UUID()
    let name: String
    /// The game's page, if it is one.
    var game: String?
    var phase: Phase

    @MainActor var text: String {
        switch phase {
        case .signIn: L("starting.steam")
        case .steam: L("starting.asked")
        case .window: L("starting.program")
        case .slow: L("starting.slow")
        }
    }
}

/// The next step when something failed.
enum Remedy: Equatable {
    case engine(String), launcher(Launcher), library(URL), framework, privacy
    /// Steam and what else runs in its container is quit, and then what it was in the way of goes on.
    case quitSteam(Then)
    enum Then: Equatable { case library(URL), takeOver }

    @MainActor var title: String {
        switch self {
        case .engine: L("trouble.engine")
        case .launcher(let launcher): L("store.absent", launcher.name)
        case .library: L("library.add")
        case .framework: L("framework.choose")
        case .privacy: L("run.allow")
        case .quitSteam: L("library.quit")
        }
    }
}

extension Model {
    /// Shows what goes on from the click until a window of a Windows program is there that wasn't before. For that long, and at most for
    /// three minutes, it is looked twice a second; macOS tells nobody of another program's windows by itself.
    func begins(_ name: String, game: String? = nil, phase: Starting.Phase) {
        let new = Starting(name: name, game: game, phase: phase)
        starting = new
        guard phase != .signIn else { return }
        Task {
            let before = (try? await Command.aside { Hosts.windows() }) ?? []
            let began = ContinuousClock.now
            while starting?.id == new.id {
                try? await Task.sleep(for: .milliseconds(500))
                let now = (try? await Command.aside { Hosts.windows() }) ?? []
                guard starting?.id == new.id else { return }
                if !now.subtracting(before).isEmpty { starting = nil; return }
                let took = ContinuousClock.now - began
                if took > .seconds(180) { starting = nil } else if took > .seconds(45), starting?.phase != .slow { starting?.phase = .slow }
            }
        }
    }

    func isStarting(_ game: Game) -> Bool { starting?.game == game.id || waiting?.game == game }

    func fail(_ text: String, _ next: Remedy? = nil) { (trouble, remedy) = (text, next) }

    func follow(_ remedy: Remedy) {
        if case .quitSteam(let then) = remedy { return quitSteam(then) }
        trouble = nil
        switch remedy {
        case .engine(let id): section = .games; game = id
        case .launcher(let launcher): open(.games); settings.shelf = launcher.rawValue
        case .library(let library): addToSteam(library)
        case .framework: open(.settings); unfolded.insert("settings")
        case .privacy: NSWorkspace.shared.open(URL(string: "x-apple.systempreferences:com.apple.settings.PrivacySecurity.extension?Privacy_FilesAndFolders")!)
        case .quitSteam: break
        }
    }

    /// The message stays until Steam is gone, which takes some seconds.
    private func quitSteam(_ then: Remedy.Then) {
        guard let steam = launcher(.steam), !quitsSteam else { return }
        quitsSteam = true
        stopWaiting()
        Task {
            let gone = (try? await Command.aside { SteamState(steam).quit() }) ?? false
            quitsSteam = false
            guard gone else { return fail(L("library.stays"), .quitSteam(then)) }
            trouble = nil
            switch then {
            case .library(let library): addToSteam(library)
            case .takeOver: takeOver()
            }
        }
    }
}

/// At the window's lower edge, on every page: what is starting, and what is being waited for.
struct StartingBar: View {
    @Environment(\.paint) private var paint
    @Environment(Model.self) private var model
    let starting: Starting

    var body: some View {
        HStack(spacing: 14) {
            Spinner()
            Words(title: L("starting.title", starting.name), text: starting.text)
            Spacer(minLength: 8)
            switch starting.phase {
            case .signIn: Button(L("cancel")) { model.stopWaiting() }.buttonStyle(SkeletonButton())
            case .slow:
                if let game = starting.game { Button(L("trouble.engine")) { model.starting = nil; model.follow(.engine(game)) }.buttonStyle(SkeletonButton()) }
                hide
            default: hide
            }
        }
        .padding(.horizontal, 36).padding(.vertical, 12)
        .background(paint.shade).overlay(alignment: .top) { Line() }
        .accessibilityElement(children: .contain)
    }
    private var hide: some View { Button(L("starting.hide")) { model.starting = nil }.buttonStyle(SkeletonButton(kind: .quiet)) }
}

/// What went wrong and what to do about it, on whichever page the person is.
struct Trouble: View {
    @Environment(Model.self) private var model
    var body: some View {
        if let trouble = model.trouble {
            StateCard(title: L("trouble.title"), text: trouble, sign: .mark(.empty), lit: true) {
                if model.quitsSteam { Spinner() }
                if let remedy = model.remedy { Button(remedy.title) { model.follow(remedy) }.buttonStyle(SkeletonButton(kind: .main)).disabled(model.quitsSteam) }
                Button(L("trouble.close")) { model.trouble = nil }.buttonStyle(SkeletonButton(kind: .light))
            }
        }
    }
}

/// Said when a person begins, and again where they look for help.
struct EarlyNote: View {
    var body: some View {
        StateCard(title: L("early.title"), text: L("early.text"), sign: .mark(.half)) {
            Button(L("trouble.report")) { NSWorkspace.shared.open(Self.issues) }.buttonStyle(SkeletonButton())
        }
    }
    static let issues = URL(string: "https://github.com/metalsharp/mast/issues")!
    static let newIssue = URL(string: "https://github.com/metalsharp/mast/issues/new/choose")!
}
