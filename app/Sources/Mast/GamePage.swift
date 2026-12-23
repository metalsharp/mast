// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only

import MastKit
import SwiftUI

/// One game: its engine, its switches, its caches and its place in the library.
struct GamePage: View {
    @Environment(\.paint) private var paint
    @Environment(Model.self) private var model
    let game: Game
    @Held private var typed = ""
    @Held private var wrong: String?

    var body: some View {
        let choice = model.choice(game)
        Page(title: game.name, text: game.stateText) {
            Trouble()
            HStack(alignment: .top, spacing: 20) {
                ArtView(game: game, width: 96, height: 144)
                VStack(alignment: .leading, spacing: 12) {
                    Text(verbatim: L("graphics.engine")).font(Face.title).foregroundStyle(paint.ink)
                    EnginePicker(engine: choice.engine, general: model.settings.engine, label: L("games.engine", game.name)) { engine in model.set(game) { $0.engine = engine } }.frame(width: 280)
                    if let engine = choice.engine, let problem = model.problem(engine) { Note(title: model.name(engine), text: problem) }
                    if let next = model.settings.next { Note(title: L("once.waits", model.name(next.engine)), text: L("once.waits.text")) }
                    Button(L("games.back")) { model.game = nil }.buttonStyle(SkeletonButton(kind: .quiet)).keyboardShortcut("[")
                }
            }
            Honest()
            Part(title: L("graphics.switches")) {
                Table {
                    ChoiceRow(title: L("hud.title"), values: MoreRows.onOff, value: choice.metalHUD, general: model.settings.metalHUD, forGame: true) { on in model.set(game) { $0.metalHUD = on } }
                    MoreRows(general: model.settings.more, more: choice.more, set: change)
                    ChoiceRow(title: L("rt.title"), values: MoreRows.onOff, value: choice.rayTracing, general: model.settings.rayTracing, forGame: true) { on in model.set(game) { $0.rayTracing = on } }
                }
                Fold(title: L("more.mullion")) { Table { MullionRows(general: model.settings.more, more: choice.more, set: change) } }
                Fold(title: L("vars.title"), open: !choice.more.variables.isEmpty) { variables(choice.more.variables) }
            }
            Part(title: L("cache.title"), text: L("cache.game.text")) {
                Said()
                CacheTable(game: game)
            }
            Part(title: L("games.place")) {
                Table {
                    Toggle(isOn: Binding { model.isFavourite(game) } set: { model.mark(game, \.favourites, $0) }) { Words(title: L("games.favourite"), text: L("games.favourite.text")) }.padding(14)
                    Toggle(isOn: Binding { model.isHidden(game) } set: { model.mark(game, \.hidden, $0) }) { Words(title: L("games.hide"), text: L("games.hide.text")) }.padding(14)
                    Row(title: L("picture.title"), text: L("picture.text")) {
                        if model.hasOwnPicture(game) { Button(L("picture.reset")) { model.forgetPicture(game) }.buttonStyle(SkeletonButton()) }
                        Button(L("choose")) { model.choosePicture(game) }.buttonStyle(SkeletonButton())
                    }
                }
                .toggleStyle(SkeletonToggle())
            }
        }
        .task { await model.countCaches(of: game) }
    }

    private func change(_ work: (inout More) -> Void) { model.set(game) { work(&$0.more) } }

    @ViewBuilder private func variables(_ all: [String: String]) -> some View {
        Text(verbatim: L("vars.text")).font(Face.text).foregroundStyle(paint.soft).lineSpacing(2).fixedSize(horizontal: false, vertical: true)
        if !all.isEmpty {
            Table {
                ForEach(all.keys.sorted(), id: \.self) { name in
                    HStack(spacing: 12) {
                        Text(verbatim: "\(name)=\(all[name] ?? "")").font(Face.mono).foregroundStyle(paint.ink).textSelection(.enabled).fixedSize(horizontal: false, vertical: true)
                            .environment(\.layoutDirection, .leftToRight)
                        Spacer(minLength: 8)
                        Button(L("remove")) { change { $0.variables[name] = nil } }.buttonStyle(SkeletonButton(kind: .quiet))
                    }
                    .padding(.horizontal, 14).padding(.vertical, 9)
                }
            }
        }
        HStack(spacing: 12) {
            Field(title: L("vars.field"), text: $typed).onSubmit(add)
            Button(L("vars.add"), action: add).buttonStyle(SkeletonButton()).disabled(typed.isEmpty)
        }
        if let wrong { Note(title: L("vars.wrong", wrong)) }
    }

    private func add() {
        guard let (name, value) = More.variable(typed) else { wrong = typed; return }
        change { $0.variables[name] = value }
        (typed, wrong) = ("", nil)
    }
}

extension Game {
    @MainActor var stateText: String {
        switch state {
        case .installed: size.asSize
        case .updating: L("games.updating")
        case .missing: L("games.missing")
        }
    }
}

struct StoragePage: View {
    @Environment(\.paint) private var paint
    @Environment(Model.self) private var model
    var body: some View {
        Page(title: L("storage.title"), text: L("storage.text")) {
            Trouble()
            Said()
            Part(title: L("cache.title"), text: L("cache.text")) { CacheTable() }
            Part(title: L("storage.other")) {
                Table {
                    Row(title: L("trans.title"), text: L("trans.text")) {
                        size(model.translations)
                        SureButton(title: L("cache.clear"), sure: L("cache.sure")) { model.clearTranslations() }.disabled(model.translations == 0 || model.clearing)
                    }
                    Row(title: L("pictures.title"), text: L("pictures.text")) {
                        size(model.picturesSize)
                        Button(L("cache.clear")) { model.clearPictures() }.buttonStyle(SkeletonButton()).disabled(model.picturesSize == 0)
                    }
                }
            }
            Part(title: L("folders.title")) {
                Table {
                    Row(title: L("folder.mast"), text: L("folder.mast.text")) { Button(L("folder.open")) { model.show(model.places.support) }.buttonStyle(SkeletonButton()) }
                    Row(title: L("folder.logs"), text: L("folder.logs.text")) { Button(L("folder.open")) { model.show(model.places.logs) }.buttonStyle(SkeletonButton()) }
                }
            }
            Part(title: L("help.title")) {
                Table {
                    Row(title: L("report.title"), text: L("report.text")) { Button(L("report.button")) { model.saveReport() }.buttonStyle(SkeletonButton()) }
                    Row(title: L("stop.title"), text: L("stop.text")) { SureButton(title: L("stop.button"), sure: L("stop.sure")) { model.stopPrograms() }.disabled(model.framework == nil) }
                }
            }
        }
        .task { await model.countCaches() }
    }
    private func size(_ bytes: Int64) -> some View { Text(verbatim: bytes.asSize).font(Face.mono).foregroundStyle(paint.soft).fixedSize() }
}
