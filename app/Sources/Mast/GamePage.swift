// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only

import AppKit
import MastKit
import SwiftUI

/// One game: to play, then its engine, and then a box for each kind of settings.
struct GamePage: View {
    @Environment(\.paint) private var paint
    @Environment(Model.self) private var model
    let game: Game
    /// The programs in its folder, once they are looked for.
    @Held private var files: GameFiles?
    @Held private var container: String?

    enum Group: String, CaseIterable {
        case graphics, mullion, screen, system, start, this, dlls, variables, caches
        /// For mods and for problems, below a heading of their own.
        static let experts: [Group] = [.dlls, .variables, .caches]
        @MainActor var title: String {
            switch self {
            case .this: L("tab.this")
            case .graphics: L("graphics.switches")
            case .mullion: L("more.mullion")
            case .screen: L("options.screen")
            case .system: L("options.system")
            case .start: L("options.start")
            case .dlls: L("dlls.title")
            case .variables: L("vars.title")
            case .caches: L("cache.title")
            }
        }
        var id: String { "game \(rawValue)" }
    }

    var body: some View {
        let choice = model.choice(game)
        Page(title: nil, back: (L("games.back"), { model.open(.games) })) {
            hero(choice)
            if model.framework?.runsLinux == true {
                Table {
                    Toggle(isOn: Binding { choice.linux == true } set: { on in runForLinux(on) }) { Words(title: L("linux.run"), text: L(files?.linux.isEmpty == true ? "linux.none" : "linux.run.text")) }.padding(14)
                }
                .toggleStyle(SkeletonToggle())
            }
            // What follows is about Windows programs, but for these two.
            if isLinux(choice) { VStack(spacing: 10) { ForEach([Group.start, .this], id: \.self) { box($0, choice) } } } else { windows(choice) }
        }
        .task { await model.countCaches(of: game) }
        .task(id: Asked(choice: choice, own: game.own, linux: isLinux(choice))) { container = isLinux(choice) ? nil : await model.container(of: game) }
        .task {
            let folder = game.folder
            files = try? await Command.aside { GameFiles(in: folder) }
            #if DEBUG
            if let given = model.environment["MAST_APP_GROUP"].flatMap(Group.init) { model.unfolded.insert(given.id) }
            #endif
        }
    }

    /// Whether the Linux version is what starts: without one it is the game for Windows, with all that belongs to it.
    private func isLinux(_ choice: GameChoice) -> Bool { choice.linux == true && model.framework?.runsLinux == true && files?.linux.isEmpty == false }

    private func runForLinux(_ on: Bool) {
        set {
            $0.linux = on ? true : nil
            // The program that was chosen for Windows comes back, but one for Linux is nothing without the switch.
            if !on, $0.start?.lowercased().hasSuffix(".exe") == false { $0.start = nil }
        }
    }

    @ViewBuilder private func windows(_ choice: GameChoice) -> some View {
        Honest()
        if let shared = game.own?.shared { FolderPrograms(game: game, shared: shared) }
        Part(title: L("graphics.engine"), text: L("graphics.this.text")) { engines(choice) }
        VStack(spacing: 10) { ForEach(Group.allCases.filter { !Group.experts.contains($0) && ($0 != .start || game.own?.shared == nil) }, id: \.self) { box($0, choice) } }
        Part(title: L("group.experts")) {
            if let container {
                Table {
                    Row(title: L("inside.title"), text: L("inside.text")) {
                        Button(L("choose")) { model.install(into: container, name: game.name) }.buttonStyle(SkeletonButton()).disabled(model.framework == nil)
                    }
                }
            }
            VStack(spacing: 10) { ForEach(Group.experts, id: \.self) { box($0, choice) } }
        }
    }

    /// What decides which container the game has.
    private struct Asked: Equatable { let choice: GameChoice; let own: OwnGame?; let linux: Bool }

    private func hero(_ choice: GameChoice) -> some View {
        VStack(alignment: .leading, spacing: 16) {
            HStack(alignment: .center, spacing: 22) {
                ArtView(game: game, width: 88, height: 132)
                VStack(alignment: .leading, spacing: 16) {
                    VStack(alignment: .leading, spacing: 5) {
                        Text(verbatim: game.name).font(Face.page).foregroundStyle(paint.ink).fixedSize(horizontal: false, vertical: true).accessibilityAddTraits(.isHeader)
                        GameLine(game: game)
                    }
                    HStack(spacing: 14) {
                        PlayButton(game: game)
                        if game.isSteams, model.vr.runs { Button(L("vr.play")) { model.playInVR(game) }.buttonStyle(SkeletonButton()) }
                    }
                }
                Spacer(minLength: 0)
            }
            if model.trouble == nil, let library = model.unknownLibrary(of: game) {
                HStack(spacing: 12) {
                    Note(title: L("library.unknown"))
                    Button(L("library.add")) { model.addToSteam(library) }.buttonStyle(SkeletonButton())
                }
            }
            FolderGone(game: game)
            if let next = model.settings.nextEngine { Note(title: L("once.waits", model.name(next)), text: L("once.waits.text")) }
            if model.settings.nextWatch != nil { Note(title: L("watch.waits"), text: L("watch.waits.text")) }
            if let rule = model.rule(game) {
                if rule.offline, choice.rules != false, model.settings.rules { Note(title: L("rule.offline"), text: L("rule.offline.text")) }
                else if rule.antiCheat { Note(title: L("rule.anticheat"), text: L("rule.anticheat.text")) }
            }
            LoaderNote(loaders: files?.loaders ?? [], choice: choice, set: set)
        }
        .padding(18).frame(maxWidth: .infinity, alignment: .leading).background(paint.shade).framed(paint.line)
    }

    @ViewBuilder private func engines(_ choice: GameChoice) -> some View {
        Cells(options: [.init(id: "", title: L("as.all", model.name(model.settings.engine)), text: L("as.all.text"))] + model.choices.map {
            .init(id: $0.id, title: model.name($0), text: model.problem($0) ?? L($0.text), enabled: model.problem($0) == nil || $0 == choice.engine)
        }, selected: choice.engine?.id ?? "", least: 230) { id in model.set(game) { $0.engine = Engine(id: id) } }
        if let engine = choice.engine, let problem = model.problem(engine) { Note(title: model.name(engine), text: problem) }
        else if choice.engine == nil, choice.rules ?? model.settings.rules, let engine = model.rule(game)?.engine { Note(title: L("rule.engine", model.name(engine))) }
    }

    /// How many choices a group has that are the game's own.
    private func count(_ group: Group, _ choice: GameChoice) -> Int {
        let more = choice.more, options = more.options
        let there: [Bool] = switch group {
        case .this: [choice.rules != nil, model.isFavourite(game), model.isHidden(game), model.hasOwnPicture(game)]
        case .graphics: [choice.metalHUD != nil, choice.rayTracing != nil, more.hud != nil, more.frameLimit != nil, more.metalFX != nil, more.reflex != nil]
        case .mullion: [more.saver != nil, more.ready != nil, more.log != nil]
        case .screen: [options.screen != nil, options.display != nil, options.retina != nil, options.log != nil]
        case .system: [options.windows != nil, options.cores != nil, options.low != nil]
        case .start: [choice.start != nil, choice.arguments != nil]
        case .dlls: choice.overrides.map { _ in true }
        case .variables: more.variables.map { _ in true } + more.without.map { _ in true }
        case .caches: []
        }
        return there.count { $0 }
    }

    private func box(_ one: Group, _ choice: GameChoice) -> some View {
        let count = count(one, choice), size = one == .caches ? model.caches.map { $0.reduce(Int64(0)) { $0 + $1.sizes.values.reduce(0, +) } } : nil
        return Fold(id: one.id, title: one.title, text: L("group.\(one.rawValue).text"), note: size.flatMap { $0 > 0 ? $0.asSize : nil } ?? (count > 0 ? L("tab.changed", count.asNumber) : nil)) { content(one, choice) }
    }

    @ViewBuilder private func content(_ group: Group, _ choice: GameChoice) -> some View {
        let options = choice.more.options, general = model.settings.more
        if [.screen, .system, .start, .dlls, .variables].contains(group), let framework = model.framework, !framework.readsOptions { Note(title: L("honest.engine"), text: L("honest.options.text")) }
        switch group {
        case .this: about(choice)
        case .graphics:
            Table {
                ChoiceRow(title: L("limit.title"), values: MoreRows.limits, value: choice.more.frameLimit, general: general.frameLimit ?? 0, forGame: true) { v in change { $0.frameLimit = v } }
                MoreRows(general: general, more: choice.more, set: change)
                ChoiceRow(title: L("rt.title"), values: MoreRows.onOff, value: choice.rayTracing, general: model.settings.rayTracing, forGame: true) { on in model.set(game) { $0.rayTracing = on } }
                ChoiceRow(title: L("hud.title"), values: MoreRows.onOff, value: choice.metalHUD, general: model.settings.metalHUD, forGame: true) { on in model.set(game) { $0.metalHUD = on } }
                HUDRow(general: general, more: choice.more, set: change)
            }
        case .mullion: Table { MullionRows(general: general, more: choice.more, set: change) }
        case .screen: ScreenRows(general: general.options, options: options, set: option)
        case .system: SystemRows(general: general.options, options: options, set: option)
        case .start:
            // The program that was chosen for Windows is kept, but it isn't this one's.
            if isLinux(choice), choice.start?.lowercased().hasSuffix(".exe") == true { StartRows(choice: { var c = choice; c.start = nil; return c }(), programs: files?.linux, set: set) }
            else { StartRows(choice: choice, programs: isLinux(choice) ? files?.linux : files?.programs, set: set) }
        case .dlls: OverrideRows(all: choice.overrides, set: set)
        case .variables: VariableRows(more: choice.more, set: change)
        case .caches: CacheTable(game: game)
        }
    }

    @ViewBuilder private func about(_ choice: GameChoice) -> some View {
        if model.framework?.hasRules == true, !isLinux(choice) {
            Words(title: L("app.title"), text: L("app.text"))
            AppRow(game: game)
        }
        Table {
            if model.framework?.hasRules == true, let rule = model.rule(game), rule.changes {
                Toggle(isOn: Binding { choice.rules ?? model.settings.rules } set: { on in model.set(game) { $0.rules = on == model.settings.rules ? nil : on } }) {
                    Words(title: L("rule.use"), text: L("rule.text"))
                }
                .padding(14)
            }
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
                Button(L("app.make")) { model.makeApp(of: game) }.buttonStyle(SkeletonButton()).disabled(model.framework == nil || game.state == .missing)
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
            VStack(alignment: .leading, spacing: 10) { CacheTable() }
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
                    Row(title: L("section.logs"), text: L("logs.text")) { Button(L("show")) { model.open(.logs) }.buttonStyle(SkeletonButton()) }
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
                            if !one.isShared {
                                Button(L("containers.run")) { model.install(into: one.id, name: one.name) }.buttonStyle(SkeletonButton()).disabled(model.framework == nil)
                                    .accessibilityLabel(Text(verbatim: L("containers.run") + ", " + one.name))
                            }
                            Button(L("folder.open")) { model.show(one.folder) }.buttonStyle(SkeletonButton())
                            SureButton(title: L("containers.remove"), sure: L("containers.sure")) { model.remove([one]) }
                                .accessibilityLabel(Text(verbatim: L("containers.remove") + ", " + (one.isShared ? L("containers.shared") : one.name))).disabled(model.clearing)
                        }
                    }
                }
                if !empty.isEmpty { SureButton(title: L("containers.clean", empty.count.asNumber), sure: L("containers.sure")) { model.remove(empty) }.disabled(model.clearing) }
            }
        } else { Loading(text: L("cache.counting")) }
    }
}
