// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only

import MastKit
import SwiftUI

/// A game that Mast has a setup for, and how far that is. `go` starts the game.
struct SettingUp: Identifiable {
    enum Stage: Equatable { case asks, works(GameSetup.Step, Double), failed(String) }
    let id = UUID()
    let setup: GameSetup
    /// The game whose engine the setup chooses, if it is in the list.
    var game: Game?
    var stage = Stage.asks
    /// The person's own copy of iMMERSE; nil while it is looked for.
    var own: [URL]?
    let go: @MainActor () -> Void
}

extension Model {
    /// Asks before the game starts, if there is something to set up. True if `go` is for later.
    func asksToSetUp(_ setup: GameSetup?, game: Game? = nil, go: @escaping @MainActor () -> Void) -> Bool {
        guard let setup, !setup.isDone, !setup.isRefused(places) else { return false }
        guard settingUp == nil else { return true }
        let new = SettingUp(setup: setup, game: game, go: go)
        settingUp = new
        Task {
            let own = (try? await Command.aside { setup.ownEffects() }) ?? []
            if settingUp?.id == new.id { settingUp?.own = own }
        }
        return true
    }

    func setUp() {
        guard let work = settingUp, let framework, settingWork == nil else { return }
        let places = places, setup = work.setup
        settingUp?.stage = .works(.download(GameSetup.firstDownload), 0)
        settingWork = Task {
            defer { settingWork = nil }
            do {
                try await setup.run(in: places.caches.appending(path: "App/Setup")) { step, done in
                    Task { @MainActor in
                        // What comes late doesn't turn it back.
                        guard self.settingUp?.id == work.id, case .works(_, let before) = self.settingUp?.stage, done >= before else { return }
                        self.settingUp?.stage = .works(step, done)
                    }
                }
                _ = try? await Command.aside { if let id = framework.container(of: setup.program) { setup.clearEffects(in: places.containers.appending(path: id)) } }
                // Its Direct3D 12 and AeonSR's second process were tried with this engine.
                if let game = work.game { set(game) { $0.engine = .mullion } }
                guard settingUp?.id == work.id else { return }
                settingUp = nil
                work.go()
            } catch is CancellationError {
                if settingUp?.id == work.id { settingUp = nil }
            } catch {
                let text = switch error as? GameSetup.Problem {
                case .download(let name): L("setup.offline", name)
                case .taken(let file): L("setup.taken", file)
                case .files, nil: L("setup.files")
                }
                if settingUp?.id == work.id { settingUp?.stage = .failed(text) }
            }
        }
    }

    /// The game starts as it is, this time or from now on.
    func playsWithoutSetup(forGood: Bool = false) {
        guard let work = settingUp else { return }
        if forGood { try? work.setup.refuse(places) }
        settingUp = nil
        work.go()
    }

    func stopSettingUp() {
        if let settingWork { settingWork.cancel() } else { settingUp = nil }
    }
}

/// Over the page that it was asked on.
struct SettingUpLayer: View {
    @Environment(\.paint) private var paint
    @Environment(Model.self) private var model
    let work: SettingUp
    @FocusState private var focused: Bool

    var body: some View {
        ZStack {
            paint.paper.opacity(0.75).contentShape(Rectangle()).onTapGesture {}.accessibilityHidden(true)
            VStack(alignment: .leading, spacing: 18) {
                switch work.stage {
                case .asks: asks
                case .works(let step, let done): works(step, done)
                case .failed(let text):
                    Words(title: L("trouble.title"), text: text)
                    Flow(gap: 10) {
                        Button(L("setup.again")) { model.setUp() }.buttonStyle(SkeletonButton(kind: .main)).keyboardShortcut(.defaultAction)
                        Button(L("setup.play")) { model.playsWithoutSetup() }.buttonStyle(SkeletonButton())
                        Button(L("cancel")) { model.stopSettingUp() }.buttonStyle(SkeletonButton(kind: .quiet))
                    }
                }
            }
            .padding(24).frame(width: 500, alignment: .leading)
            .background(paint.paper).framed(paint.ink)
            .accessibilityElement(children: .contain).accessibilityAddTraits(.isModal)
        }
        .focusable().focused($focused).focusEffectDisabled()
        .onAppear { focused = true }
        .onKeyPress(.escape) { model.stopSettingUp(); return .handled }
    }

    @ViewBuilder private var asks: some View {
        VStack(alignment: .leading, spacing: 8) {
            Text(verbatim: L("setup.title", work.setup.name)).font(Face.lead).foregroundStyle(paint.ink)
            Text(verbatim: L("setup.question")).font(Face.lead).foregroundStyle(paint.ink)
            Text(verbatim: L("setup.text", GameSetup.size.formatted(.byteCount(style: .file).locale(Language.locale)))).font(Face.text).foregroundStyle(paint.soft)
            if let own = work.own {
                Text(verbatim: own.isEmpty ? L("setup.free") : L("setup.yours", own[0].lastPathComponent)).font(Face.text).foregroundStyle(paint.soft)
            }
        }
        .lineSpacing(2).fixedSize(horizontal: false, vertical: true)
        ViewThatFits(in: .horizontal) {
            HStack(spacing: 10) { answers }
            VStack(alignment: .leading, spacing: 10) { answers }
        }
    }
    @ViewBuilder private var answers: some View {
        Button(L("setup.go")) { model.setUp() }.buttonStyle(SkeletonButton(kind: .main)).keyboardShortcut(.defaultAction)
        Button(L("setup.play")) { model.playsWithoutSetup() }.buttonStyle(SkeletonButton())
        Button(L("setup.never")) { model.playsWithoutSetup(forGood: true) }.buttonStyle(SkeletonButton(kind: .quiet))
    }

    @ViewBuilder private func works(_ step: GameSetup.Step, _ done: Double) -> some View {
        let text = if case .download(let name) = step { L("setup.loading", name) } else { L("setup.putting") }
        HStack(spacing: 14) {
            Spinner()
            Words(title: L("setup.working", work.setup.name), text: text)
            Spacer(minLength: 8)
            Text(done, format: .percent.precision(.fractionLength(0))).font(Face.text).monospacedDigit().foregroundStyle(paint.soft)
        }
        Bar(done: done)
        Button(L("cancel")) { model.stopSettingUp() }.buttonStyle(SkeletonButton(kind: .quiet))
    }
}
