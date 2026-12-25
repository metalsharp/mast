// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only

import MastKit
import SwiftUI

/// Without the framework nothing runs, which the way to it is said with. An app of a release has it inside.
struct MissingFramework: View {
    @Environment(Model.self) private var model
    var body: some View {
        if model.framework == nil {
            StateCard(title: L("framework.none"), text: L("framework.none.text"), sign: .mark(.empty), lit: true) {
                Button(L("choose")) { model.chooseFramework() }.buttonStyle(SkeletonButton(kind: .main))
            }
        }
    }
}

/// Says that a choice is kept and does nothing yet, for as long as that is so.
struct Honest: View {
    @Environment(Model.self) private var model
    var body: some View {
        MissingFramework()
        if let framework = model.framework, !framework.readsChoices { Note(title: L("honest.title"), text: L("honest.text")) }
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
            Honest()
            chain
            Part(title: L("graphics.all"), text: L("graphics.all.text")) {
                Cells(options: model.choices.map { .init(id: $0.id, title: model.name($0), text: model.problem($0) ?? L($0.text)) }, selected: model.settings.engine.id, least: 280) {
                    if let engine = Engine(id: $0) { model.settings.engine = engine }
                }
                if let problem = model.problem(model.settings.engine) {
                    Note(title: L("graphics.cannot", model.name(model.settings.engine)), text: problem)
                    if model.settings.engine == .d3dMetal { Button(L("start.toolkit.show")) { model.open(.toolkit) }.buttonStyle(SkeletonButton(kind: .main)) }
                } else if case .own = model.settings.engine, let framework = model.framework, !framework.readsEngines {
                    Note(title: L("honest.engine"), text: L("honest.engine.text"))
                }
                Text(verbatim: L("graphics.auto") + ". " + L("graphics.auto.text")).font(Face.small).foregroundStyle(paint.soft).lineSpacing(2).fixedSize(horizontal: false, vertical: true)
            }
            VStack(spacing: 10) {
                fold("switches", L("graphics.switches"), L("group.graphics.text"), changed: speedChanges) {
                    Table {
                        ChoiceRow(title: L("limit.title"), values: MoreRows.limits, value: model.settings.more.frameLimit, general: 0, forGame: false) { v in change { $0.frameLimit = v } }
                        MoreRows(general: nil, more: model.settings.more, set: change)
                        Toggle(isOn: $model.settings.rayTracing) { Words(title: L("rt.title"), text: L("rt.text")) }.padding(14)
                        Toggle(isOn: $model.settings.metalHUD) { Words(title: L("hud.title"), text: L("hud.text")) }.padding(14)
                        if model.settings.metalHUD { HUDRow(general: nil, more: model.settings.more, set: change) }
                    }
                    .toggleStyle(SkeletonToggle())
                }
                fold("mullion", L("more.mullion"), L("group.mullion.text"), changed: [more.saver == true, more.ready == false, more.log == true]) {
                    Table { MullionRows(general: nil, more: model.settings.more, set: change) }
                }
                fold("screen", L("options.screen"), L("group.screen.text"), changed: [(options.screen ?? .display) != .display, (options.display ?? .game) != .game, (options.retina ?? .usual) != .usual, options.log == true]) {
                    ScreenRows(general: nil, options: options, set: option)
                }
                fold("system", L("options.system"), L("group.system.text"), changed: [(options.windows ?? .w11) != .w11, (options.cores ?? 0) != 0, options.low == true]) {
                    SystemRows(general: nil, options: options, set: option)
                    if let framework = model.framework, !framework.readsOptions, options != Options() { Note(title: L("honest.engine"), text: L("honest.options.text")) }
                }
                fold("once", L("once.title"), L("once.text"), changed: [model.settings.next != nil]) {
                    Chips(label: L("once.title"), options: [.init(id: "", title: L("once.none"))] + model.choices.map { .init(id: $0.id, title: model.name($0), enabled: model.problem($0) == nil) },
                          selected: model.settings.next?.engine.id ?? "") { id in model.settings.next = Engine(id: id).map { NextGame(engine: $0) } }
                }
                if let last = model.lastGame, model.framework?.tellsLastGame == true {
                    Fold(id: "last", title: L("last.title"), text: [URL(filePath: last.program).lastPathComponent, last.got].compactMap { $0 }.joined(separator: " · ")) { lastPart(last) }
                }
            }
        }
    }

    private var more: More { model.settings.more }
    private var speedChanges: [Bool] { [model.settings.metalHUD, !model.settings.rayTracing, (more.frameLimit ?? 0) != 0, (more.metalFX ?? 0) != 0, (more.reflex ?? .game) != .game] }
    private func fold(_ id: String, _ title: String, _ text: String, changed: [Bool], @ViewBuilder content: () -> some View) -> some View {
        let count = changed.count { $0 }
        return Fold(id: id, title: title, text: text, note: count > 0 ? L("tab.changed", count.asNumber) : nil, content: content)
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
        Table {
            Row(title: L("last.program")) { Text(verbatim: URL(filePath: last.program).lastPathComponent).font(Face.mono).foregroundStyle(paint.soft) }
            Row(title: L("last.got")) { Text(verbatim: last.got ?? "–").font(Face.mono).foregroundStyle(paint.path) }
            if !last.problems.isEmpty { Row(title: L("last.problems"), text: last.problems.joined(separator: "\n")) {} }
        }
    }
}
