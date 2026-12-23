// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only

import MastKit
import SwiftUI

/// What went wrong, on whichever page the person is.
struct Trouble: View {
    @Environment(Model.self) private var model
    var body: some View { if let trouble = model.trouble { Note(title: L("trouble.title"), text: trouble) } }
}

/// Says that a choice is kept and does nothing yet, for as long as that is so.
struct Honest: View {
    @Environment(Model.self) private var model
    var body: some View {
        if let framework = model.framework {
            if !framework.readsChoices { Note(title: L("honest.title"), text: L("honest.text")) }
        } else {
            VStack(alignment: .leading, spacing: 10) {
                Note(title: L("framework.none"), text: L("framework.none.text"))
                Button(L("framework.choose")) { model.section = .settings }.buttonStyle(SkeletonButton())
            }
        }
    }
}

struct StartPage: View {
    @Environment(\.paint) private var paint
    @Environment(Model.self) private var model
    private var count: Int { model.libraries?.reduce(0) { $0 + $1.games.count } ?? 0 }
    private var hasToolkit: Bool { if case .ready = model.toolkit { true } else { false } }

    var body: some View {
        Page(title: L("start.title"), text: L("start.text")) {
            Trouble()
            VStack(spacing: 0) {
                Step(number: 1, title: L("start.games"), text: count > 0 ? L("start.games.found", count.asNumber) : L("start.games.text"), mark: count > 0 ? .full : .empty) {
                    if model.libraries == nil { Loading(text: L("games.looking")) } else {
                        Buttons {
                            if count > 0 { Button(L("start.games.show")) { model.section = .games }.buttonStyle(SkeletonButton()) }
                            Button(L("games.add")) { model.addLibrary() }.buttonStyle(SkeletonButton())
                        }
                    }
                }
                Step(number: 2, title: L("start.graphics"), text: L("start.graphics.text", model.name(model.settings.engine)), mark: .full) {
                    Button(L("start.graphics.show")) { model.section = .graphics }.buttonStyle(SkeletonButton())
                }
                Step(number: 3, title: L("start.toolkit"), text: L(hasToolkit ? "start.toolkit.done" : "start.toolkit.text"), mark: hasToolkit ? .full : .empty) {
                    if !hasToolkit { Button(L("start.toolkit.show")) { model.section = .toolkit }.buttonStyle(SkeletonButton()) }
                }
                Step(number: 4, title: L("start.play"), text: L("start.play.text"), mark: .empty, last: true) {
                    Buttons {
                        Button(L("run.button")) { model.runProgram() }.buttonStyle(SkeletonButton(kind: .main)).disabled(model.framework == nil || model.running != nil)
                    }
                }
            }
            Honest()
            Part(title: L("tips.title")) {
                Table {
                    ForEach(["engine", "hud", "game", "drive", "update"], id: \.self) { tip in
                        Row(title: L("tips.\(tip)"), text: L("tips.\(tip).text")) {}
                    }
                }
            }
        }
        .onAppear { if !model.settings.started { model.settings.started = true } }
    }
}

/// Buttons side by side that go to the next line where they have no room.
struct Buttons<Content: View>: View {
    @ViewBuilder let content: Content
    var body: some View {
        ViewThatFits(in: .horizontal) {
            HStack(spacing: 12) { content }
            VStack(alignment: .leading, spacing: 10) { content }
        }
    }
}

struct GamesPage: View {
    @Environment(\.paint) private var paint
    @Environment(Model.self) private var model
    @Held private var search = ""
    @Held private var open: String?

    var body: some View {
        Page(title: L("games.title"), text: L("games.text")) {
            Trouble()
            Honest()
            if let libraries = model.libraries {
                if libraries.contains(where: { !$0.games.isEmpty }) { Field(title: L("games.search"), text: $search) }
                ForEach(libraries) { library in
                    let games = library.games.filter { search.isEmpty || $0.name.localizedStandardContains(search) }
                    if search.isEmpty || !games.isEmpty { shelf(library, games) }
                }
                if libraries.isEmpty { Note(title: L("games.none"), text: L("games.none.text")) }
                Button(L("games.add")) { model.addLibrary() }.buttonStyle(SkeletonButton())
            } else {
                Loading(text: L("games.looking"))
                Ghosts()
            }
        }
    }

    /// A library and its games. The rows are made as they come into view.
    @ViewBuilder private func shelf(_ library: SteamLibrary, _ games: [Game]) -> some View {
        LazyVStack(spacing: 0) {
            HStack(spacing: 12) {
                VStack(alignment: .leading, spacing: 3) {
                    Text(verbatim: L(library.onOtherDrive ? "games.drive" : "games.mac")).font(Face.title).foregroundStyle(paint.ink)
                    Text(verbatim: library.folder.path).font(Face.mono).foregroundStyle(paint.soft).lineLimit(1).truncationMode(.middle)
                        .environment(\.layoutDirection, .leftToRight)
                }
                Spacer(minLength: 8)
                Text(verbatim: L("games.count", library.games.count.asNumber)).font(Face.small).foregroundStyle(paint.soft)
            }
            .padding(.horizontal, 14).padding(.vertical, 11)
            ForEach(games) { game in
                Line()
                GameRow(game: game, open: open == game.id) { open = open == game.id ? nil : game.id }
            }
        }
        .framed(paint.line)
    }
}

struct GameRow: View {
    @Environment(\.paint) private var paint
    @Environment(Model.self) private var model
    let game: Game
    let open: Bool
    let press: () -> Void

    var body: some View {
        let choice = model.choice(game)
        VStack(alignment: .leading, spacing: 0) {
            HStack(spacing: 12) {
                Button(action: press) {
                    HStack(spacing: 12) {
                        Path { p in p.move(to: CGPoint(x: 0, y: 0)); p.addLine(to: CGPoint(x: 4, y: 4)); p.addLine(to: CGPoint(x: 0, y: 8)) }
                            .stroke(paint.path, lineWidth: 1.5).frame(width: 4, height: 8).rotationEffect(.degrees(open ? 90 : 0)).flipsForRightToLeftLayoutDirection(!open)
                        VStack(alignment: .leading, spacing: 2) {
                            Text(verbatim: game.name).font(Face.title).foregroundStyle(paint.ink).lineLimit(1)
                            Text(verbatim: state).font(Face.small).foregroundStyle(paint.soft)
                        }
                        Spacer(minLength: 0)
                    }
                    .padding(.leading, 14).padding(.vertical, 9)
                }
                .buttonStyle(PlainPress())
                .accessibilityHint(Text(verbatim: L("games.more")))
                EnginePicker(engine: choice.engine, general: model.settings.engine, label: L("games.engine", game.name)) { engine in model.set(game) { $0.engine = engine } }
                    .frame(width: 232).padding(.trailing, 14)
            }
            if open {
                VStack(spacing: 0) {
                    switchRow(L("hud.title"), choice.metalHUD, model.settings.metalHUD) { on in model.set(game) { $0.metalHUD = on } }
                    switchRow(L("rt.title"), choice.rayTracing, model.settings.rayTracing) { on in model.set(game) { $0.rayTracing = on } }
                    if let engine = choice.engine, let problem = model.problem(engine) { Note(title: model.name(engine), text: problem).padding(.vertical, 8) }
                }
                .padding(.leading, 30).padding(.trailing, 14).padding(.bottom, 10)
            }
        }
    }

    private var state: String {
        switch game.state {
        case .installed: game.size.asSize
        case .updating: L("games.updating")
        case .missing: L("games.missing")
        }
    }

    private func switchRow(_ title: String, _ value: Bool?, _ general: Bool, set: @escaping (Bool?) -> Void) -> some View {
        HStack(spacing: 12) {
            Text(verbatim: title).font(Face.text).foregroundStyle(paint.soft).fixedSize(horizontal: false, vertical: true)
            Spacer(minLength: 8)
            PickerButton(label: title, options: [
                .init(id: "", title: L("as.all", L(general ? "on" : "off"))), .init(id: "1", title: L("on")), .init(id: "0", title: L("off")),
            ], selected: value.map { $0 ? "1" : "0" } ?? "", soft: value == nil) { set($0.isEmpty ? nil : $0 == "1") }
            .frame(width: 232)
        }
        .padding(.vertical, 5)
    }
}

/// Which engine one game has, or the one of all games.
struct EnginePicker: View {
    @Environment(Model.self) private var model
    let engine: Engine?
    let general: Engine
    let label: String
    let choose: (Engine?) -> Void
    var body: some View {
        PickerButton(label: label, options: [.init(id: "", title: L("as.all", model.name(general)))] + model.choices.map {
            .init(id: $0.id, title: model.name($0), text: model.problem($0) ?? L($0.text), enabled: model.problem($0) == nil || $0 == engine)
        }, selected: engine?.id ?? "", soft: engine == nil) { choose(Engine(id: $0)) }
    }
}

extension Engine {
    /// The name of the text that says what it draws.
    var text: String {
        switch self {
        case .mullion: "engine.mullion"
        case .dxvk: "engine.dxvk"
        case .d3dMetal: "engine.d3dmetal"
        case .own: "engine.own"
        }
    }
}

struct GraphicsPage: View {
    @Environment(\.paint) private var paint
    @Environment(Model.self) private var model

    var body: some View {
        @Bindable var model = model
        Page(title: L("graphics.title"), text: L("graphics.text")) {
            Trouble()
            chain
            Part(title: L("graphics.next"), text: L("graphics.next.text")) {
                Cells(options: model.choices.map { .init(id: $0.id, title: model.name($0), text: model.problem($0) ?? L($0.text)) }, selected: model.settings.engine.id, least: 220) {
                    if let engine = Engine(id: $0) { model.settings.engine = engine }
                }
                if let problem = model.problem(model.settings.engine) {
                    Note(title: L("graphics.cannot", model.name(model.settings.engine)), text: problem)
                    if model.settings.engine == .d3dMetal { Button(L("start.toolkit.show")) { model.section = .toolkit }.buttonStyle(SkeletonButton()) }
                } else if case .own = model.settings.engine, let framework = model.framework, !framework.readsEngines {
                    Note(title: L("honest.engine"), text: L("honest.engine.text"))
                }
                Honest()
            }
            Part(title: L("graphics.switches")) {
                Table {
                    Toggle(isOn: $model.settings.metalHUD) { Words(title: L("hud.title"), text: L("hud.text")) }.padding(14)
                    Toggle(isOn: $model.settings.rayTracing) { Words(title: L("rt.title"), text: L("rt.text")) }.padding(14)
                }
                .toggleStyle(SkeletonToggle())
            }
            if let last = model.lastGame, model.framework?.tellsLastGame == true { lastPart(last) }
        }
    }

    /// The way of the next game's graphics, as Mast's drawings have it.
    private var chain: some View {
        HStack(spacing: 6) {
            box(L("graphics.game"), "Direct3D")
            ArrowView()
            box(model.name(drawing), L("graphics.engine"), chosen: true)
            ArrowView()
            box("Metal", L("graphics.mac"))
        }
        .fixedSize(horizontal: false, vertical: true)
        .accessibilityElement(children: .combine)
    }

    /// The chosen engine, or Mullion for as long as that one can't be used.
    private var drawing: Engine {
        let engine = model.settings.engine
        if case .own = engine, model.framework?.readsEngines != true { return .mullion }
        return model.problem(engine) == nil ? engine : .mullion
    }

    private func box(_ title: String, _ text: String, chosen: Bool = false) -> some View {
        VStack(alignment: .leading, spacing: 3) {
            Text(verbatim: title).font(Face.title).foregroundStyle(chosen ? paint.path : paint.ink).lineLimit(1)
            Text(verbatim: text).font(Face.small).foregroundStyle(paint.soft).fixedSize(horizontal: false, vertical: true)
        }
        .padding(12).frame(maxWidth: .infinity, maxHeight: .infinity, alignment: .topLeading).framed(chosen ? paint.path : paint.line, width: chosen ? 1.5 : 1)
    }

    private func lastPart(_ last: LastGame) -> some View {
        Part(title: L("last.title")) {
            Table {
                Row(title: L("last.program")) { Text(verbatim: URL(filePath: last.program).lastPathComponent).font(Face.mono).foregroundStyle(paint.soft) }
                Row(title: L("last.got")) { Text(verbatim: last.got ?? "–").font(Face.mono).foregroundStyle(paint.path) }
                if !last.problems.isEmpty { Row(title: L("last.problems"), text: last.problems.joined(separator: "\n")) {} }
            }
        }
    }
}

struct UpdatesPage: View {
    @Environment(\.paint) private var paint
    @Environment(Model.self) private var model

    var body: some View {
        @Bindable var model = model
        Page(title: L("updates.title"), text: L("updates.text")) {
            Trouble()
            Table {
                Row(title: L("updates.this"), text: model.updated.map { L("updates.updated", $0) }) {
                    Text(verbatim: model.appVersion).font(Face.mono).foregroundStyle(paint.soft)
                }
                state
                Toggle(isOn: $model.settings.automaticUpdates) { Words(title: L("updates.auto"), text: L("updates.auto.text")) }.toggleStyle(SkeletonToggle()).padding(14)
            }
            if let release = model.release, let body = release.body, !body.isEmpty {
                Part(title: L("updates.new", release.version?.description ?? release.tag_name)) {
                    Text(verbatim: String(body.prefix(4000))).font(Face.text).foregroundStyle(paint.soft).lineSpacing(3).textSelection(.enabled).fixedSize(horizontal: false, vertical: true)
                }
            }
            Part(title: L("updates.keeps")) { Note(title: L("updates.keeps.title"), text: L("updates.keeps.text")) }
        }
    }

    @ViewBuilder private var state: some View {
        switch model.update {
        case .idle: Row(title: L("updates.idle"), mark: .empty) { check }
        case .asking: Loading(text: L("updates.asking")).padding(14).frame(maxWidth: .infinity, alignment: .leading)
        case .noRelease: Row(title: L("updates.none"), text: L("updates.none.text"), mark: .empty) { check }
        case .newest: Row(title: L("updates.newest"), mark: .full) { check }
        case .offline: Row(title: L("updates.offline"), text: L("updates.offline.text"), mark: .empty) { check }
        case .found(let release):
            Row(title: L("updates.found", release.version?.description ?? ""), text: release.archive?.size.asSize, mark: .half) {
                Button(L("updates.load")) { model.load(release) }.buttonStyle(SkeletonButton(kind: .main))
            }
        case .loading(let done):
            VStack(alignment: .leading, spacing: 10) {
                HStack { Text(verbatim: L("updates.loading")).font(Face.title).foregroundStyle(paint.ink); Spacer(); Button(L("cancel")) { model.stopLoading() }.buttonStyle(SkeletonButton(kind: .quiet)) }
                Bar(done: done)
            }
            .padding(14)
        case .checking: Loading(text: L("updates.checking")).padding(14).frame(maxWidth: .infinity, alignment: .leading)
        case .ready(let version):
            Row(title: L("updates.ready", version), text: L("updates.ready.text"), mark: .full) {
                Button(L("updates.install")) { Task { await model.install() } }.buttonStyle(SkeletonButton(kind: .main))
            }
        case .installing(let version): Loading(text: L("updates.installing", version)).padding(14).frame(maxWidth: .infinity, alignment: .leading)
        case .failed(let problem): Row(title: L("updates.failed"), text: L(Self.text(problem)), mark: .empty) { check }
        }
    }

    private var check: some View { Button(L("updates.check")) { Task { await model.checkForUpdates() } }.buttonStyle(SkeletonButton()) }

    static func text(_ problem: UpdateProblem) -> String {
        switch problem {
        case .offline, .download: "problem.download"
        case .damaged: "problem.damaged"
        case .wrongSignature, .wrongApp: "problem.signature"
        case .unsigned: "problem.unsigned"
        case .notWritable, .translocated: "problem.place"
        case .gameRunning: "problem.game"
        case .notStarted: "problem.notstarted"
        case .files: "problem.files"
        }
    }
}
