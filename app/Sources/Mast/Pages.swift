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
struct GameLine: View {
    @Environment(\.paint) private var paint
    @Environment(Model.self) private var model
    let game: Game
    var engine = false
    var body: some View {
        let words = [model.isFavourite(game) ? L("games.favourite") : nil, model.isHidden(game) ? L("games.hidden") : nil, engine ? model.choice(game).engine.map(model.name) : nil, game.stateText]
        Text(verbatim: words.compactMap { $0 }.joined(separator: " · ")).font(Face.small).foregroundStyle(paint.soft).lineLimit(engine ? 2 : 1)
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
        case .openGL: "engine.opengl"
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
                Note(title: L("graphics.auto"), text: L("graphics.auto.text"))
            }
            Part(title: L("once.title"), text: L("once.text")) {
                Chips(label: L("once.title"), options: [.init(id: "", title: L("once.none"))] + model.choices.map { .init(id: $0.id, title: model.name($0), enabled: model.problem($0) == nil) },
                      selected: model.settings.next?.engine.id ?? "") { id in model.settings.next = Engine(id: id).map { NextGame(engine: $0) } }
            }
            Part(title: L("graphics.switches")) {
                Table {
                    Toggle(isOn: $model.settings.metalHUD) { Words(title: L("hud.title"), text: L("hud.text")) }.padding(14)
                    MoreRows(general: nil, more: model.settings.more, set: change)
                    Toggle(isOn: $model.settings.rayTracing) { Words(title: L("rt.title"), text: L("rt.text")) }.padding(14)
                }
                .toggleStyle(SkeletonToggle())
            }
            Part(title: L("more.mullion")) { Table { MullionRows(general: nil, more: model.settings.more, set: change) } }
            Part(title: L("options.screen")) { ScreenRows(general: nil, options: options, set: option) }
            Part(title: L("options.system")) {
                SystemRows(general: nil, options: options, set: option)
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
            box(L("graphics.game"), drawing == .openGL ? "OpenGL" : "Direct3D")
            ArrowView()
            box(drawing == .openGL ? "WineMetalGL" : model.name(drawing), L("graphics.engine"), chosen: true)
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
            Row(title: L("updates.found", release.version?.description ?? ""), text: release.image(for: .running)?.size.asSize, mark: .half) {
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
        case .waiting: EmptyView()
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
        case .files, .wrongBuild, .needsMacOS, .noSpace, .busy: "problem.files"
        }
    }
}
