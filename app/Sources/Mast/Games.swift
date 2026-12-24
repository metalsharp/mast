// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only

import MastKit
import SwiftUI

/// The first steps, once, over the whole window. The app's own pages come after it.
struct WelcomePage: View {
    @Environment(\.paint) private var paint
    @Environment(\.accessibilityReduceMotion) private var still
    @Environment(Model.self) private var model
    private var count: Int { (model.libraries?.reduce(0) { $0 + $1.games.count } ?? 0) + model.others.count }

    var body: some View {
        ScrollView {
            VStack(alignment: .leading, spacing: 34) {
                HStack(spacing: 18) {
                    SmallMark(size: 58)
                    VStack(alignment: .leading, spacing: 5) {
                        Text(verbatim: L("welcome.title")).font(.system(size: 28, weight: .semibold)).foregroundStyle(paint.ink).accessibilityAddTraits(.isHeader)
                        Text(verbatim: L("welcome.text")).font(Face.text).foregroundStyle(paint.soft).fixedSize(horizontal: false, vertical: true)
                    }
                }
                VStack(spacing: 0) {
                    Step(number: 1, title: L("welcome.launchers"), text: L("welcome.launchers.text"), mark: model.launchers.isEmpty ? .empty : .full) {
                        LazyVGrid(columns: [GridItem(.adaptive(minimum: 160), spacing: 12)], spacing: 12) { ForEach(Launcher.allCases, content: store) }
                    }
                    Step(number: 2, title: L("start.games"), text: count > 0 ? L("start.games.found", count.asNumber) : L("start.games.text"), mark: count > 0 ? .full : .empty) {
                        if model.libraries == nil { Loading(text: L("games.looking")) } else {
                            Buttons {
                                Button(L("games.add")) { model.addLibrary() }.buttonStyle(SkeletonButton())
                                Button(L("run.button")) { model.runProgram() }.buttonStyle(SkeletonButton()).disabled(model.framework == nil)
                            }
                        }
                    }
                    Step(number: 3, title: L("start.play"), text: L("welcome.play.text"), mark: .empty, last: true) {
                        Button(L("welcome.go")) { withAnimation(still ? nil : .easeOut(duration: 0.3)) { model.endWelcome() } }.buttonStyle(SkeletonButton(kind: .main)).keyboardShortcut(.defaultAction)
                    }
                }
                Trouble()
                if model.framework == nil { Note(title: L("framework.none"), text: L("framework.none.text")) }
            }
            .padding(.horizontal, 48).padding(.top, 64).padding(.bottom, 40)
            .frame(maxWidth: 760, alignment: .leading).frame(maxWidth: .infinity)
        }
        .scrollEdgeEffectHidden(true, for: .all).scrollContentBackground(.hidden).background(paint.paper)
    }

    private func store(_ launcher: Launcher) -> some View {
        let there = model.launcher(launcher) != nil
        return Button { if !there { model.getInstaller(launcher) } } label: {
            HStack(spacing: 10) {
                MarkView(there ? .full : .empty)
                Words(title: launcher.name, text: L(there ? "store.there" : "store.get"))
                Spacer(minLength: 0)
            }
            .padding(12).framed(there ? paint.path : paint.line)
        }
        .buttonStyle(PlainPress()).disabled(there)
    }
}

/// One launcher's games at a time, with the launchers side by side on top.
struct GamesPage: View {
    @Environment(\.paint) private var paint
    @Environment(Model.self) private var model
    @Held private var search = ""
    static let other = "other"

    private var launcher: Launcher? { Launcher(rawValue: model.settings.shelf) }
    private func games(_ launcher: Launcher?) -> [Game] {
        launcher == .steam ? model.libraries?.flatMap(\.games) ?? [] : model.others.filter { $0.store == launcher }
    }

    var body: some View {
        Page(title: L("games.title"), text: L("games.text")) {
            tabs
            Trouble()
            Said()
            Honest()
            if let launcher { store(launcher) } else { others }
            if let libraries = model.libraries {
                let all = games(launcher)
                if !all.isEmpty { HStack(spacing: 12) { Field(title: L("games.search"), text: $search); LayoutSwitch() } }
                if launcher == .steam {
                    ForEach(libraries) { library in
                        let games = model.listed(library.games, search)
                        if search.isEmpty || !games.isEmpty { shelf(games) { head(library, games.count) } }
                    }
                    if libraries.isEmpty { Note(title: L("games.none"), text: L("games.none.text")) }
                    Button(L("games.add")) { model.addLibrary() }.buttonStyle(SkeletonButton())
                } else {
                    let shown = model.listed(all, search)
                    if !shown.isEmpty { shelf(shown) { head(launcher?.name ?? L("others.title"), nil, shown.count) } }
                    if all.isEmpty, let launcher, model.launcher(launcher) != nil { Note(title: L("store.none"), text: L("store.none.text", launcher.name)) }
                    if launcher == nil { Button(L("others.add")) { model.addGame() }.buttonStyle(SkeletonButton()) }
                }
            } else {
                Loading(text: L("games.looking"))
                Ghosts()
            }
        }
    }

    private var tabs: some View {
        Flow(gap: 0) {
            ForEach(Launcher.allCases) { tab($0.rawValue, $0.shortName, games($0).count, there: model.launcher($0) != nil) }
            tab(Self.other, L("others.title"), games(nil).count, there: true)
        }
    }
    private func tab(_ id: String, _ name: String, _ count: Int, there: Bool) -> some View {
        let chosen = model.settings.shelf == id
        return Button { model.settings.shelf = id; search = "" } label: {
            HStack(spacing: 7) {
                Text(verbatim: name).font(chosen ? Face.title : Face.text).foregroundStyle(chosen ? paint.ink : there || count > 0 ? paint.ink.opacity(0.8) : paint.soft)
                if count > 0 { Text(verbatim: count.asNumber).font(Face.small).foregroundStyle(chosen ? paint.path : paint.soft) }
            }
            .padding(.horizontal, 12).frame(height: 38)
            .overlay(alignment: .bottom) { (chosen ? paint.path : paint.line).frame(height: chosen ? 2.5 : 1) }
        }
        .buttonStyle(PlainPress())
        .accessibilityAddTraits(chosen ? .isSelected : [])
    }

    /// The launcher itself: to start, or to get.
    private func store(_ launcher: Launcher) -> some View {
        let there = model.launcher(launcher)
        return HStack(spacing: 14) {
            MarkView(there == nil ? .empty : .full)
            Words(title: launcher.name, text: L(there == nil ? "store.absent.text" : "store.there"))
            Spacer(minLength: 8)
            if let there {
                Button(L("store.launch")) { model.launch(there) }.buttonStyle(SkeletonButton(kind: .main)).disabled(model.framework == nil)
            } else {
                Button(L("launchers.open")) { model.openInstaller() }.buttonStyle(SkeletonButton()).disabled(model.framework == nil)
                Button(L("store.get")) { model.getInstaller(launcher) }.buttonStyle(SkeletonButton(kind: .main))
            }
        }
        .padding(16).background(paint.shade).framed(paint.line)
    }
    private var others: some View {
        HStack(spacing: 14) {
            Words(title: L("others.title"), text: L("store.other.text"))
            Spacer(minLength: 8)
            Button(L("run.button")) { model.runProgram() }.buttonStyle(SkeletonButton()).disabled(model.framework == nil)
        }
        .padding(16).background(paint.shade).framed(paint.line)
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
            LazyVGrid(columns: [GridItem(.adaptive(minimum: 156), spacing: 16, alignment: .top)], alignment: .leading, spacing: 16) {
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

struct GameRow: View {
    @Environment(\.paint) private var paint
    @Environment(Model.self) private var model
    let game: Game
    @Held private var over = false

    var body: some View {
        HStack(spacing: 14) {
            Button { model.game = game.id } label: {
                HStack(spacing: 12) {
                    ArtView(game: game, width: 32, height: 48)
                    VStack(alignment: .leading, spacing: 3) {
                        Text(verbatim: game.name).font(Face.title).foregroundStyle(paint.ink).lineLimit(1)
                        GameLine(game: game, engine: true)
                    }
                    Spacer(minLength: 0)
                }
                .contentShape(Rectangle())
            }
            .buttonStyle(BarePress())
            .accessibilityHint(Text(verbatim: L("games.more")))
            Button(L("section.settings")) { model.game = game.id }.buttonStyle(SkeletonButton()).accessibilityLabel(Text(verbatim: "\(L("section.settings")): \(game.name)"))
            PlayButton(game: game, small: true)
        }
        .padding(.horizontal, 14).padding(.vertical, 8)
        .background(over ? paint.shade : .clear)
        .overlay(alignment: .leading) { if over { paint.path.frame(width: 2) } }
        .onHover { over = $0 }
    }
}

struct GameTile: View {
    @Environment(\.paint) private var paint
    @Environment(Model.self) private var model
    let game: Game
    @Held private var over = false
    var body: some View {
        VStack(alignment: .leading, spacing: 0) {
            Button { model.game = game.id } label: {
                VStack(alignment: .leading, spacing: 3) {
                    ArtView(game: game, width: 132, height: 198).frame(maxWidth: .infinity).padding(.bottom, 7)
                    Text(verbatim: game.name).font(Face.title).foregroundStyle(paint.ink).lineLimit(1)
                    GameLine(game: game, engine: true)
                    Spacer(minLength: 0)
                }
                .frame(maxWidth: .infinity, maxHeight: .infinity, alignment: .leading).contentShape(Rectangle())
            }
            .buttonStyle(BarePress())
            .accessibilityHint(Text(verbatim: L("games.more")))
            HStack(spacing: 10) {
                Button { model.game = game.id } label: { Text(verbatim: L("section.settings")).lineLimit(1).frame(maxWidth: .infinity) }.buttonStyle(SkeletonButton())
                PlayButton(game: game, small: true)
            }
            .padding(.top, 10)
        }
        .padding(12)
        .background(over ? paint.shade : .clear)
        .framed(over ? paint.path : paint.line, width: over ? 1.5 : 1)
        .onHover { over = $0 }
    }
}
