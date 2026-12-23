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
                        Button(L("run.button")) { model.runProgram() }.buttonStyle(SkeletonButton(kind: .main)).disabled(model.framework == nil)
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

    var body: some View {
        Page(title: L("games.title"), text: L("games.text")) {
            Trouble()
            Said()
            Honest()
            if let libraries = model.libraries {
                Launchers()
                let others = model.others
                if !others.isEmpty || libraries.contains(where: { !$0.games.isEmpty }) {
                    HStack(spacing: 12) { Field(title: L("games.search"), text: $search); LayoutSwitch() }
                }
                ForEach(libraries) { library in
                    let games = model.listed(library.games, search)
                    if search.isEmpty || !games.isEmpty { shelf(games) { head(library, games.count) } }
                }
                let shown = model.listed(others, search)
                if !shown.isEmpty { shelf(shown) { head(L("others.title"), nil, shown.count) } }
                if libraries.isEmpty { Note(title: L("games.none"), text: L("games.none.text")) }
                Buttons {
                    Button(L("games.add")) { model.addLibrary() }.buttonStyle(SkeletonButton())
                    Button(L("others.add")) { model.addGame() }.buttonStyle(SkeletonButton())
                }
            } else {
                Loading(text: L("games.looking"))
                Ghosts()
            }
        }
    }

    /// Games below their head. Rows and pictures are made as they come into view.
    @ViewBuilder private func shelf(_ games: [Game], @ViewBuilder head: () -> some View) -> some View {
        if model.settings.layout == .list {
            LazyVStack(spacing: 0) {
                head().padding(.horizontal, 14).padding(.vertical, 11)
                ForEach(games) { game in
                    Line()
                    GameRow(game: game)
                }
            }
            .framed(paint.line)
        } else {
            head()
            LazyVGrid(columns: [GridItem(.adaptive(minimum: 132), spacing: 16, alignment: .topLeading)], alignment: .leading, spacing: 20) {
                ForEach(games) { GameTile(game: $0) }
            }
        }
    }

    private func head(_ library: SteamLibrary, _ count: Int) -> some View {
        head(L(library.onOtherDrive ? "games.drive" : "games.mac"), library.folder, count, unknown: model.launcher(.steam) != nil && !model.steamHas(library.id))
    }
    private func head(_ title: String, _ folder: URL?, _ count: Int, unknown: Bool = false) -> some View {
        HStack(spacing: 12) {
            VStack(alignment: .leading, spacing: 3) {
                Text(verbatim: title).font(Face.title).foregroundStyle(paint.ink)
                if let folder {
                    Text(verbatim: folder.path).font(Face.mono).foregroundStyle(paint.soft).lineLimit(1).truncationMode(.middle)
                        .environment(\.layoutDirection, .leftToRight)
                }
            }
            Spacer(minLength: 8)
            if unknown, let folder { Button(L("library.add")) { model.addToSteam(folder) }.buttonStyle(SkeletonButton()) }
            Text(verbatim: L("games.count", count.asNumber)).font(Face.small).foregroundStyle(paint.soft)
        }
    }
}

/// Two small drawings: the games as rows or as pictures.
struct LayoutSwitch: View {
    @Environment(\.paint) private var paint
    @Environment(Model.self) private var model
    var body: some View {
        HStack(spacing: 0) { button(.list); Line(vertical: true); button(.grid) }.frame(height: 31).framed(paint.line)
    }
    private func button(_ layout: Preferences.Layout) -> some View {
        let chosen = model.settings.layout == layout
        return Button { model.settings.layout = layout } label: {
            Path { p in
                if layout == .list { for y in [2.0, 7, 12] { p.move(to: CGPoint(x: 0, y: y)); p.addLine(to: CGPoint(x: 14, y: y)) } } else {
                    for x in [0.75, 8.25] { for y in [0.75, 8.25] { p.addRect(CGRect(x: x, y: y, width: 5, height: 5)) } }
                }
            }
            .stroke(chosen ? paint.path : paint.soft, lineWidth: chosen ? 1.8 : 1.2).frame(width: 14, height: 14).padding(.horizontal, 11).frame(maxHeight: .infinity)
        }
        .buttonStyle(PlainPress())
        .help(Text(verbatim: L("games.\(layout.rawValue)")))
        .accessibilityLabel(Text(verbatim: L("games.\(layout.rawValue)")))
        .accessibilityAddTraits(chosen ? .isSelected : [])
    }
}

/// What a row and a picture say below the game's name.
private struct GameLine: View {
    @Environment(\.paint) private var paint
    @Environment(Model.self) private var model
    let game: Game
    var engine = false
    var body: some View {
        let words = [model.isFavourite(game) ? L("games.favourite") : nil, model.isHidden(game) ? L("games.hidden") : nil, engine ? model.choice(game).engine.map(model.name) : nil, game.stateText]
        Text(verbatim: words.compactMap { $0 }.joined(separator: " · ")).font(Face.small).foregroundStyle(paint.soft).lineLimit(engine ? 2 : 1)
    }
}

struct GameRow: View {
    @Environment(\.paint) private var paint
    @Environment(Model.self) private var model
    let game: Game

    var body: some View {
        HStack(spacing: 12) {
            Button { model.game = game.id } label: {
                HStack(spacing: 12) {
                    ArtView(game: game, width: 28, height: 42)
                    VStack(alignment: .leading, spacing: 2) {
                        Text(verbatim: game.name).font(Face.title).foregroundStyle(paint.ink).lineLimit(1)
                        GameLine(game: game)
                    }
                    Spacer(minLength: 0)
                    Chevron()
                }
                .padding(.leading, 14).padding(.trailing, 6).padding(.vertical, 7)
            }
            .buttonStyle(PlainPress())
            .accessibilityHint(Text(verbatim: L("games.more")))
            EnginePicker(engine: model.choice(game).engine, general: model.settings.engine, label: L("games.engine", game.name)) { engine in model.set(game) { $0.engine = engine } }
                .frame(width: 212)
            PlayButton(game: game, small: true).padding(.trailing, 14)
        }
    }
}

struct GameTile: View {
    @Environment(\.paint) private var paint
    @Environment(Model.self) private var model
    let game: Game
    var body: some View {
        Button { model.game = game.id } label: {
            VStack(alignment: .leading, spacing: 3) {
                ArtView(game: game, width: 132, height: 198).padding(.bottom, 5)
                Text(verbatim: game.name).font(Face.title).foregroundStyle(paint.ink).lineLimit(1)
                GameLine(game: game, engine: true)
            }
            .frame(width: 132, alignment: .leading)
        }
        .buttonStyle(PlainPress())
        .accessibilityHint(Text(verbatim: L("games.more")))
        .overlay(alignment: .topTrailing) { PlayButton(game: game, small: true).padding(.top, 160).padding(.trailing, 8) }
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
            Part(title: L("graphics.all"), text: L("graphics.all.text")) {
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
            Part(title: L("once.title"), text: L("once.text")) {
                PickerButton(label: L("once.title"), options: [.init(id: "", title: L("once.none"))] + model.choices.map {
                    .init(id: $0.id, title: model.name($0), text: model.problem($0) ?? L($0.text), enabled: model.problem($0) == nil)
                }, selected: model.settings.next?.engine.id ?? "", soft: model.settings.next == nil) { id in
                    model.settings.next = Engine(id: id).map { NextGame(engine: $0) }
                }
                .frame(width: 280)
            }
            Part(title: L("graphics.switches")) {
                Table {
                    Toggle(isOn: $model.settings.metalHUD) { Words(title: L("hud.title"), text: L("hud.text")) }.padding(14)
                    MoreRows(general: nil, more: model.settings.more, set: change)
                    Toggle(isOn: $model.settings.rayTracing) { Words(title: L("rt.title"), text: L("rt.text")) }.padding(14)
                }
                .toggleStyle(SkeletonToggle())
                Fold(title: L("more.mullion")) { Table { MullionRows(general: nil, more: model.settings.more, set: change) } }
                Fold(title: L("options.screen"), open: options.hasScreen) { ScreenRows(general: nil, options: options, set: option) }
                Fold(title: L("options.system"), open: options.hasSystem) { SystemRows(general: nil, options: options, set: option) }
                if let framework = model.framework, !framework.readsOptions, options != Options() { Note(title: L("honest.engine"), text: L("honest.options.text")) }
            }
            if let last = model.lastGame, model.framework?.tellsLastGame == true { lastPart(last) }
        }
    }

    private func change(_ work: (inout More) -> Void) { work(&model.settings.more) }
    private func option(_ work: (inout Options) -> Void) { work(&model.settings.more.options) }
    private var options: Options { model.settings.more.options }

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
        let engine = model.settings.next?.engine ?? model.settings.engine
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
