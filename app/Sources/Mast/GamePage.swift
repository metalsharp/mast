// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only

import AppKit
import MastKit
import SwiftUI

/// One game: what it is on top, and below that one group of its settings at a time.
struct GamePage: View {
    @Environment(\.paint) private var paint
    @Environment(Model.self) private var model
    let game: Game
    /// The programs in its folder, once they are looked for.
    @Held private var files: GameFiles?
    @Held private var group = Group.game

    enum Group: String, CaseIterable, Identifiable {
        case game, graphics, screen, system, start, dlls, variables, caches
        var id: String { rawValue }
        @MainActor var title: String {
            switch self {
            case .game: L("tab.this")
            case .graphics: L("section.graphics")
            case .screen: L("options.screen")
            case .system: L("options.system")
            case .start: L("options.start")
            case .dlls: L("dlls.title")
            case .variables: L("vars.title")
            case .caches: L("cache.title")
            }
        }
    }

    var body: some View {
        let choice = model.choice(game)
        Page(title: game.name, text: game.stateText) {
            Button(L("games.back")) { model.game = nil }.buttonStyle(SkeletonButton(kind: .quiet)).keyboardShortcut("[")
            Trouble()
            Said()
            hero(choice)
            Honest()
            LazyVGrid(columns: Array(repeating: GridItem(.flexible(), spacing: 12), count: 4), spacing: 12) { ForEach(Group.allCases) { cell($0, choice) } }
            VStack(alignment: .leading, spacing: 22) { content(choice) }
        }
        .task { await model.countCaches(of: game) }
        .task {
            let folder = game.folder
            files = try? await Command.aside { GameFiles(in: folder) }
            #if DEBUG
            if let given = model.environment["MAST_APP_GROUP"].flatMap(Group.init) { group = given }
            #endif
        }
    }

    private func hero(_ choice: GameChoice) -> some View {
        HStack(alignment: .top, spacing: 22) {
            ArtView(game: game, width: 88, height: 132)
            VStack(alignment: .leading, spacing: 14) {
                HStack(spacing: 14) {
                    PlayButton(game: game)
                    if game.isSteams, model.vr.runs { Button(L("vr.play")) { model.playInVR(game) }.buttonStyle(SkeletonButton()) }
                }
                if let library = model.unknownLibrary(of: game) {
                    if model.trouble == nil { Note(title: L("library.unknown")) }
                    Button(L("library.add")) { model.addToSteam(library) }.buttonStyle(SkeletonButton())
                }
                if let next = model.settings.next { Note(title: L("once.waits", model.name(next.engine)), text: L("once.waits.text")) }
                if let rule = model.rule(game) {
                    if rule.offline, choice.rules != false, model.settings.rules { Note(title: L("rule.offline"), text: L("rule.offline.text")) }
                    else if rule.antiCheat { Note(title: L("rule.anticheat"), text: L("rule.anticheat.text")) }
                }
                LoaderNote(loaders: files?.loaders ?? [], choice: choice, set: set)
            }
            Spacer(minLength: 0)
        }
        .padding(16).frame(maxWidth: .infinity, alignment: .leading).background(paint.shade).framed(paint.line)
    }

    /// How many choices a group has that are the game's own.
    private func count(_ group: Group, _ choice: GameChoice) -> Int {
        let more = choice.more, options = more.options
        let there: [Bool] = switch group {
        case .game: [choice.rules != nil, model.isFavourite(game), model.isHidden(game), model.hasOwnPicture(game)]
        case .graphics: [choice.engine != nil, choice.metalHUD != nil, choice.rayTracing != nil, more.hud != nil, more.frameLimit != nil, more.metalFX != nil, more.reflex != nil, more.saver != nil, more.ready != nil, more.log != nil]
        case .screen: [options.screen != nil, options.display != nil, options.retina != nil, options.log != nil]
        case .system: [options.windows != nil, options.cores != nil, options.low != nil]
        case .start: [choice.start != nil, choice.arguments != nil]
        case .dlls: choice.overrides.map { _ in true }
        case .variables: more.variables.map { _ in true } + more.without.map { _ in true }
        case .caches: []
        }
        return there.count { $0 }
    }

    private func cell(_ one: Group, _ choice: GameChoice) -> some View {
        let chosen = group == one, count = count(one, choice)
        return Button { group = one } label: {
            VStack(alignment: .leading, spacing: 4) {
                Text(verbatim: one.title).font(Face.title).foregroundStyle(chosen ? paint.path : paint.ink).lineLimit(2).multilineTextAlignment(.leading)
                Text(verbatim: one == .caches ? cacheText : count == 0 ? L([.graphics, .screen, .system].contains(one) ? "tab.same" : "tab.none") : L("tab.changed", count.asNumber)).font(Face.small).foregroundStyle(paint.soft).lineLimit(1)
            }
            .padding(12).frame(maxWidth: .infinity, maxHeight: .infinity, alignment: .topLeading)
            .framed(chosen ? paint.path : paint.line, width: chosen ? 1.5 : 1)
        }
        .buttonStyle(PlainPress())
        .accessibilityAddTraits(chosen ? .isSelected : [])
    }
    private var cacheText: String { model.caches.map { $0.reduce(0) { $0 + $1.sizes.values.reduce(0, +) } }.map(\.asSize) ?? "…" }

    @ViewBuilder private func content(_ choice: GameChoice) -> some View {
        let options = choice.more.options, general = model.settings.more
        if [.screen, .system, .start, .dlls, .variables].contains(group), let framework = model.framework, !framework.readsOptions { Note(title: L("honest.engine"), text: L("honest.options.text")) }
        switch group {
        case .game: about(choice)
        case .graphics:
            Part(title: L("graphics.engine")) {
                Cells(options: [.init(id: "", title: L("as.all", model.name(model.settings.engine)))] + model.choices.map {
                    .init(id: $0.id, title: model.name($0), text: model.problem($0) ?? L($0.text), enabled: model.problem($0) == nil || $0 == choice.engine)
                }, selected: choice.engine?.id ?? "", least: 200) { id in model.set(game) { $0.engine = Engine(id: id) } }
                if let engine = choice.engine, let problem = model.problem(engine) { Note(title: model.name(engine), text: problem) }
                else if choice.engine == nil, choice.rules ?? model.settings.rules, let engine = model.rule(game)?.engine { Note(title: L("rule.engine", model.name(engine))) }
            }
            Part(title: L("graphics.switches")) {
                Table {
                    ChoiceRow(title: L("hud.title"), values: MoreRows.onOff, value: choice.metalHUD, general: model.settings.metalHUD, forGame: true) { on in model.set(game) { $0.metalHUD = on } }
                    MoreRows(general: general, more: choice.more, set: change)
                    ChoiceRow(title: L("rt.title"), values: MoreRows.onOff, value: choice.rayTracing, general: model.settings.rayTracing, forGame: true) { on in model.set(game) { $0.rayTracing = on } }
                }
            }
            Part(title: L("more.mullion")) { Table { MullionRows(general: general, more: choice.more, set: change) } }
        case .screen: Part(title: group.title) { ScreenRows(general: general.options, options: options, set: option) }
        case .system: Part(title: group.title) { SystemRows(general: general.options, options: options, set: option) }
        case .start: Part(title: group.title) { StartRows(choice: choice, files: files, set: set) }
        case .dlls: Part(title: group.title) { OverrideRows(all: choice.overrides, set: set) }
        case .variables: Part(title: group.title) { VariableRows(more: choice.more, set: change) }
        case .caches: Part(title: group.title, text: L("cache.game.text")) { CacheTable(game: game) }
        }
    }

    @ViewBuilder private func about(_ choice: GameChoice) -> some View {
        if model.framework?.hasRules == true {
            Part(title: L("app.title"), text: L("app.text")) { AppRow(game: game) }
            if let rule = model.rule(game), rule.changes {
                Part(title: L("rule.title")) {
                    Table {
                        Toggle(isOn: Binding { choice.rules ?? model.settings.rules } set: { on in model.set(game) { $0.rules = on == model.settings.rules ? nil : on } }) {
                            Words(title: L("rule.use"), text: L("rule.text"))
                        }
                        .padding(14)
                    }
                    .toggleStyle(SkeletonToggle())
                }
            }
        }
        Part(title: L("games.place")) {
            Table {
                Toggle(isOn: Binding { model.isFavourite(game) } set: { model.mark(game, \.favourites, $0) }) { Words(title: L("games.favourite"), text: L("games.favourite.text")) }.padding(14)
                Toggle(isOn: Binding { model.isHidden(game) } set: { model.mark(game, \.hidden, $0) }) { Words(title: L("games.hide"), text: L("games.hide.text")) }.padding(14)
                Row(title: L("picture.title"), text: L("picture.text")) {
                    if model.hasOwnPicture(game) { Button(L("picture.reset")) { model.forgetPicture(game) }.buttonStyle(SkeletonButton()) }
                    Button(L("choose")) { model.choosePicture(game) }.buttonStyle(SkeletonButton())
                }
                if model.isOwn(game) {
                    Row(title: L("others.forget"), text: L("others.forget.text")) { Button(L("remove")) { model.forget(game) }.buttonStyle(SkeletonButton()) }
                }
            }
            .toggleStyle(SkeletonToggle())
        }
    }

    private func set(_ work: (inout GameChoice) -> Void) { model.set(game, work) }
    private func change(_ work: (inout More) -> Void) { model.set(game) { work(&$0.more) } }
    private func option(_ work: (inout Options) -> Void) { model.set(game) { work(&$0.more.options) } }
}

/// The game's app on the Mac: to make, to find, to put on the desktop, or to take away.
struct AppRow: View {
    @Environment(\.paint) private var paint
    @Environment(Model.self) private var model
    let game: Game
    var body: some View {
        let place = model.app(of: game)
        HStack(spacing: 12) {
            MarkView(place == nil ? .empty : .full)
            Text(verbatim: place?.lastPathComponent ?? L("app.none")).font(Face.title).foregroundStyle(paint.ink).lineLimit(1)
            Spacer(minLength: 8)
            if let place {
                Button(L("app.desktop")) { model.putOnDesktop(place) }.buttonStyle(SkeletonButton())
                Button(L("app.show")) { NSWorkspace.shared.activateFileViewerSelecting([place]) }.buttonStyle(SkeletonButton())
                Button(L("remove")) { model.removeApp(place) }.buttonStyle(SkeletonButton())
            } else {
                Button(L("app.make")) { model.makeApp(of: game) }.buttonStyle(SkeletonButton(kind: .main)).disabled(model.framework == nil || game.state == .missing)
            }
        }
        .padding(14).framed(paint.line)
    }
}

extension Game {
    @MainActor var stateText: String {
        switch state {
        case .installed: [isSteams ? nil : store?.name, size > 0 ? size.asSize : nil].compactMap { $0 }.joined(separator: " · ")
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
            Part(title: L("containers.title"), text: L("containers.text")) { ContainerTable() }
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
        .task { await model.countContainers() }
    }
    private func size(_ bytes: Int64) -> some View { Text(verbatim: bytes.asSize).font(Face.mono).foregroundStyle(paint.soft).fixedSize() }
}

struct ContainerTable: View {
    @Environment(\.paint) private var paint
    @Environment(Model.self) private var model

    var body: some View {
        if let all = model.containers {
            let empty = all.filter(\.isEmpty)
            if all.isEmpty { Note(title: L("containers.none")) } else {
                Table {
                    ForEach(all) { one in
                        Row(title: one.isShared ? L("containers.shared") : one.name, text: one.isEmpty ? L("containers.empty") : one.isShared ? L("containers.sharing") : nil, mark: one.isEmpty ? .empty : .full) {
                            Text(verbatim: one.size.asSize).font(Face.mono).foregroundStyle(paint.soft).fixedSize()
                            Button(L("folder.open")) { model.show(one.folder) }.buttonStyle(SkeletonButton())
                            SureButton(title: L("containers.remove"), sure: L("containers.sure")) { model.remove([one]) }
                                .accessibilityLabel(Text(verbatim: L("containers.remove") + ", " + (one.isShared ? L("containers.shared") : one.name))).disabled(model.clearing)
                        }
                    }
                }
                SureButton(title: L("containers.clean", empty.count.asNumber), sure: L("containers.sure")) { model.remove(empty) }.disabled(empty.isEmpty || model.clearing)
            }
        } else { Loading(text: L("cache.counting")) }
    }
}
