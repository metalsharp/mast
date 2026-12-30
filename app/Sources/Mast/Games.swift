// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only

import MastKit
import SwiftUI

/// The first steps, once, over the whole window. The app's own pages come after it, and the way there is always in sight.
struct WelcomePage: View {
    @Environment(\.paint) private var paint
    @Environment(\.accessibilityReduceMotion) private var still
    @Environment(Model.self) private var model
    private var count: Int { (model.libraries?.reduce(0) { $0 + $1.games.count } ?? 0) + model.others.count }

    var body: some View {
        VStack(spacing: 0) {
            ScrollView {
                VStack(alignment: .leading, spacing: 30) {
                    HStack(spacing: 18) {
                        SmallMark(size: 54)
                        VStack(alignment: .leading, spacing: 5) {
                            Text(verbatim: L("welcome.title")).font(.system(size: 26, weight: .semibold)).foregroundStyle(paint.ink).accessibilityAddTraits(.isHeader)
                            Text(verbatim: L("welcome.text")).font(Face.text).foregroundStyle(paint.soft).fixedSize(horizontal: false, vertical: true)
                        }
                    }
                    Trouble()
                    VStack(spacing: 0) {
                        Step(number: 1, title: L("welcome.launchers"), text: L("welcome.launchers.text"), mark: model.launchers.isEmpty ? .empty : .full) {
                            LazyVGrid(columns: [GridItem(.adaptive(minimum: 190), spacing: 10)], spacing: 10) { ForEach(Launcher.allCases, content: store) }
                            if !model.fetched.isEmpty { Button(L("launchers.open")) { model.openInstaller() }.buttonStyle(SkeletonButton()).disabled(model.framework == nil) }
                        }
                        Step(number: 2, title: L("start.games"), text: count > 0 ? L("start.games.found", count.asNumber) : L("start.games.text"), mark: count > 0 ? .full : .empty, last: true) {
                            if model.libraries == nil { Loading(text: L("games.looking")) } else {
                                Button(L("games.add")) { model.addLibrary() }.buttonStyle(SkeletonButton())
                            }
                        }
                    }
                    if model.libraries != nil { MissingFramework() }
                    EarlyNote()
                }
                .padding(.horizontal, 48).padding(.top, 56).padding(.bottom, 32)
                .frame(maxWidth: 780, alignment: .leading).frame(maxWidth: .infinity)
            }
            .plainEdges()
            HStack(spacing: 16) {
                Text(verbatim: L("welcome.play.text")).font(Face.text).foregroundStyle(paint.soft).fixedSize(horizontal: false, vertical: true)
                Spacer(minLength: 12)
                Button(L("welcome.go")) { withAnimation(still ? nil : .easeOut(duration: 0.3)) { model.endWelcome() } }.buttonStyle(SkeletonButton(kind: .main)).keyboardShortcut(.defaultAction)
            }
            .padding(.horizontal, 48).padding(.vertical, 16).frame(maxWidth: 780).frame(maxWidth: .infinity)
            .background(paint.shade).overlay(alignment: .top) { Line() }
        }
        .background(paint.paper)
    }

    private func store(_ launcher: Launcher) -> some View {
        let there = model.launcher(launcher) != nil
        return HStack(spacing: 10) {
            if there { MarkView(.full) }
            ViewThatFits(in: .horizontal) { Text(verbatim: launcher.name); Text(verbatim: launcher.shortName) }
                .font(Face.title).foregroundStyle(paint.ink).lineLimit(1)
                .accessibilityElement(children: .ignore).accessibilityLabel(Text(verbatim: launcher.name))
            Spacer(minLength: 4)
            if there { Text(verbatim: L("store.there")).font(Face.small).foregroundStyle(paint.soft).lineLimit(1) } else {
                Button(L("store.get")) { model.getInstaller(launcher) }.buttonStyle(SkeletonButton(kind: .light)).lineLimit(1).fixedSize().accessibilityLabel(Text(verbatim: "\(L("store.get")): \(launcher.name)"))
            }
        }
        .padding(.horizontal, 12).frame(minHeight: 48).framed(paint.line)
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
        let all = games(launcher)
        Page(title: L("games.title"), wide: model.settings.layout == .grid) {
            // It is offered where it is of use. The menu has it always.
            if model.pads.connected { Button(L("big.title")) { model.enterBigPicture() }.buttonStyle(SkeletonButton()) }
            if !all.isEmpty {
                Field(title: L("games.search"), text: $search, finds: true).frame(width: 200)
                LayoutSwitch()
            }
        } content: {
            tabs
            Honest()
            if let libraries = model.libraries {
                if let launcher { store(launcher) } else { others }
                if launcher == .steam {
                    ForEach(libraries) { library in
                        let games = model.listed(library.games, search)
                        if search.isEmpty || !games.isEmpty { shelf(games) { head(library, games.count, alone: libraries.count == 1) } }
                    }
                    if libraries.isEmpty { Note(title: L("games.none"), text: L("games.none.text")) }
                    Button(L("games.add")) { model.addLibrary() }.buttonStyle(SkeletonButton(kind: libraries.isEmpty ? .normal : .light))
                } else {
                    let shown = model.listed(all, search)
                    if !shown.isEmpty { shelf(shown) { head(launcher?.name ?? L("others.title"), nil, shown.count) } }
                    if all.isEmpty, let launcher, model.launcher(launcher) != nil { Note(title: L("store.none"), text: L("store.none.text", launcher.name)) }
                }
            } else {
                Loading(text: L("games.looking"))
                Ghosts(grid: model.settings.layout == .grid)
            }
        }
    }

    private var tabs: some View {
        ViewThatFits(in: .horizontal) {
            HStack(spacing: 0) { tabs(12) }
            HStack(spacing: 0) { tabs(8) }
            Flow(gap: 0) { tabs(8) }
        }
        .frame(maxWidth: .infinity, alignment: .leading)
        .background(alignment: .bottom) { Line() }
    }
    @ViewBuilder private func tabs(_ gap: CGFloat) -> some View {
        ForEach(Launcher.allCases) { tab($0.rawValue, $0.shortName, games($0).count, there: model.launcher($0) != nil, gap) }
        tab(Self.other, L("others.title"), games(nil).count, there: true, gap)
    }
    private func tab(_ id: String, _ name: String, _ count: Int, there: Bool, _ gap: CGFloat) -> some View {
        let chosen = model.settings.shelf == id
        return Button { model.settings.shelf = id; search = "" } label: {
            HStack(spacing: 7) {
                Text(verbatim: name).font(chosen ? Face.title : Face.text).foregroundStyle(chosen ? paint.ink : there || count > 0 ? paint.ink.opacity(0.8) : paint.soft)
                if count > 0 { Text(verbatim: count.asNumber).font(Face.small).foregroundStyle(chosen ? paint.path : paint.soft) }
            }
            .lineLimit(1).fixedSize().padding(.horizontal, gap).frame(height: 38)
            .overlay(alignment: .bottom) { (chosen ? paint.path : paint.line).frame(height: chosen ? 2.5 : 1) }
        }
        .buttonStyle(PlainPress())
        .accessibilityAddTraits(chosen ? .isSelected : [])
    }

    /// The launcher itself: to open, or to get. After its page was opened, the next step is the file that came from there.
    @ViewBuilder private func store(_ launcher: Launcher) -> some View {
        if let there = model.launcher(launcher) {
            HStack(spacing: 14) {
                MarkView(.full)
                Text(verbatim: launcher.name).font(Face.title).foregroundStyle(paint.ink)
                Text(verbatim: L("store.there")).font(Face.text).foregroundStyle(paint.soft).lineLimit(1)
                Spacer(minLength: 8)
                Button(L("store.launch")) { model.launch(there) }.buttonStyle(SkeletonButton()).disabled(model.framework == nil || model.starting?.name == launcher.name)
                    .accessibilityLabel(Text(verbatim: "\(L("store.launch")): \(launcher.name)"))
            }
            .padding(.horizontal, 14)
        } else if model.fetched.contains(launcher) {
            StateCard(title: L("store.fetched"), text: L("store.fetched.text", launcher.name), lit: true) {
                Button(L("launchers.open")) { model.openInstaller() }.buttonStyle(SkeletonButton(kind: .main)).disabled(model.framework == nil)
                Button(L("store.get")) { model.getInstaller(launcher) }.buttonStyle(SkeletonButton(kind: .light))
            }
        } else {
            StateCard(title: L("store.absent", launcher.name), text: L("store.absent.text"), lit: true) {
                Button(L("store.get")) { model.getInstaller(launcher) }.buttonStyle(SkeletonButton(kind: .main))
                Button(L("launchers.open")) { model.openInstaller() }.buttonStyle(SkeletonButton(kind: .light)).disabled(model.framework == nil)
            }
        }
    }
    private var others: some View {
        StateCard(title: L("others.title"), text: L("store.other.text")) {
            Button(L("others.add")) { model.addGame() }.buttonStyle(SkeletonButton(kind: .main))
            Button(L("gamefolder.add")) { model.addFolder() }.buttonStyle(SkeletonButton()).disabled(!model.canAddFolders)
            Button(L("run.button")) { model.runProgram() }.buttonStyle(SkeletonButton()).disabled(model.framework == nil)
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
            LazyVGrid(columns: GameTile.columns, alignment: .leading, spacing: 16) {
                ForEach(games) { GameTile(game: $0) }
            }
        }
    }

    /// Where a library is, is said only to tell it from others.
    private func head(_ library: SteamLibrary, _ count: Int, alone: Bool) -> some View {
        head(L(library.onOtherDrive ? "games.drive" : "games.mac"), library.folder, shows: !alone, count, unknown: model.launcher(.steam) != nil && !model.steamHas(library.id))
    }
    private func head(_ title: String, _ folder: URL?, shows: Bool = false, _ count: Int, unknown: Bool = false) -> some View {
        HStack(spacing: 12) {
            VStack(alignment: .leading, spacing: 3) {
                Text(verbatim: title).font(Face.title).foregroundStyle(paint.ink)
                if shows, let folder {
                    Text(verbatim: folder.path).font(Face.mono).foregroundStyle(paint.soft).lineLimit(1).truncationMode(.middle)
                        .environment(\.layoutDirection, .leftToRight)
                }
            }
            Spacer(minLength: 8)
            if unknown, let folder { Button(L("library.add")) { model.addToSteam(folder) }.buttonStyle(SkeletonButton()) }
            Text(verbatim: L("games.count", count.asNumber)).font(Face.small).foregroundStyle(paint.soft)
        }
        .help(Text(verbatim: folder?.path ?? title))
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
            Button(L("section.settings")) { model.game = game.id }.buttonStyle(SkeletonButton(kind: .light)).accessibilityLabel(Text(verbatim: "\(L("section.settings")): \(game.name)"))
            PlayButton(game: game, small: true)
        }
        .padding(.horizontal, 14).padding(.vertical, 8)
        .background(over ? paint.shade : .clear)
        .overlay(alignment: .leading) { if over { paint.path.frame(width: 2) } }
        .onHover { over = $0 }
    }
}

struct GameTile: View {
    static var columns: [GridItem] { [GridItem(.adaptive(minimum: 156), spacing: 16, alignment: .top)] }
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
                Button { model.game = game.id } label: { Text(verbatim: L("section.settings")).lineLimit(1).frame(maxWidth: .infinity) }.buttonStyle(SkeletonButton(kind: .light))
                    .accessibilityLabel(Text(verbatim: "\(L("section.settings")): \(game.name)"))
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
