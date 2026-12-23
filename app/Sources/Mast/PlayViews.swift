// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only

import AppKit
import MastKit
import SwiftUI

/// Side by side, and in the next line where there is no room.
struct Flow: Layout {
    var gap: CGFloat = 12
    func sizeThatFits(proposal: ProposedViewSize, subviews: Subviews, cache: inout ()) -> CGSize {
        let places = lay(subviews, proposal.width ?? .infinity)
        return CGSize(width: proposal.width ?? places.map(\.maxX).max() ?? 0, height: places.map(\.maxY).max() ?? 0)
    }
    func placeSubviews(in bounds: CGRect, proposal: ProposedViewSize, subviews: Subviews, cache: inout ()) {
        for (view, place) in zip(subviews, lay(subviews, bounds.width)) {
            view.place(at: CGPoint(x: bounds.minX + place.minX, y: bounds.minY + place.minY), proposal: ProposedViewSize(place.size))
        }
    }
    private func lay(_ views: Subviews, _ width: CGFloat) -> [CGRect] {
        var at = CGPoint.zero, high: CGFloat = 0
        return views.map { view in
            var size = view.sizeThatFits(.unspecified)
            if size.width > width { size = view.sizeThatFits(ProposedViewSize(width: width, height: nil)) }
            if at.x > 0, at.x + size.width > width { at = CGPoint(x: 0, y: at.y + high + gap); high = 0 }
            defer { at.x += size.width + gap; high = max(high, size.height) }
            return CGRect(origin: at, size: size)
        }
    }
}

struct Triangle: Shape {
    func path(in r: CGRect) -> Path {
        Path { p in p.move(to: r.origin); p.addLine(to: CGPoint(x: r.maxX, y: r.midY)); p.addLine(to: CGPoint(x: r.minX, y: r.maxY)); p.closeSubpath() }
    }
}

/// Starts a game. The small one has only the drawing, for a row or a picture.
struct PlayButton: View {
    @Environment(\.paint) private var paint
    @Environment(Model.self) private var model
    let game: Game
    var small = false
    var body: some View {
        let can = model.canPlay(game)
        Group {
            if small {
                Button { model.play(game) } label: {
                    Triangle().fill(can ? paint.path : paint.line).frame(width: 9, height: 11).padding(.leading, 2).neverMirrored()
                        .frame(width: 30, height: 30).background(paint.paper).framed(can ? paint.path : paint.line)
                }
                .buttonStyle(PlainPress())
            } else {
                Button { model.play(game) } label: {
                    HStack(spacing: 9) { Triangle().frame(width: 8, height: 10).neverMirrored(); Text(verbatim: L("play")) }.padding(.horizontal, 8)
                }
                .buttonStyle(SkeletonButton(kind: .main))
            }
        }
        .disabled(!can)
        .help(Text(verbatim: L("play.game", game.name)))
        .accessibilityLabel(Text(verbatim: L("play.game", game.name)))
    }
}

/// What the app started, and the game that waits for Steam.
struct Running: View {
    @Environment(Model.self) private var model
    var body: some View {
        VStack(alignment: .leading, spacing: 8) {
            ForEach(Array(Set(model.runs.map(\.name))).sorted().prefix(3), id: \.self) { Loading(text: L("run.running", $0)) }
            if let waiting = model.waiting {
                Note(title: L("play.waiting", waiting.game.name))
                Button(L("cancel")) { model.stopWaiting() }.buttonStyle(SkeletonButton(kind: .quiet))
            }
        }
        .frame(maxWidth: .infinity, alignment: .leading)
    }
}

/// A button for each launcher in Mast, and the way to those that aren't.
struct Launchers: View {
    @Environment(\.paint) private var paint
    @Environment(Model.self) private var model
    var body: some View {
        let there = model.launchers, missing = Launcher.allCases.filter { model.launcher($0) == nil }
        VStack(alignment: .leading, spacing: 14) {
            if !there.isEmpty {
                Flow { ForEach(there) { launcher in Button(L("launchers.start", launcher.launcher.name)) { model.launch(launcher) }.buttonStyle(SkeletonButton()) } }
                    .disabled(model.framework == nil)
            }
            if !missing.isEmpty {
                Fold(title: L("launchers.more"), open: there.isEmpty) {
                    Text(verbatim: L("launchers.more.text")).font(Face.text).foregroundStyle(paint.soft).fixedSize(horizontal: false, vertical: true)
                    Flow {
                        ForEach(missing) { launcher in Button(L("launchers.get", launcher.name)) { model.getInstaller(launcher) }.buttonStyle(SkeletonButton()) }
                    }
                    Button(L("launchers.open")) { model.openInstaller() }.buttonStyle(SkeletonButton()).disabled(model.framework == nil)
                }
            }
        }
    }
}

/// The ways to games of other apps, in the settings.
struct MigratePart: View {
    @Environment(Model.self) private var model
    @Held private var found: [OldApp: OldApp.Presence] = [:]
    var body: some View {
        Part(title: L("old.part"), text: L("old.part.text")) {
            Table {
                ForEach([OldApp.metalSharp, .crossOver], id: \.self) { app in
                    let presence = found[app]
                    Row(title: L("old.title", Model.name(app)), text: presence.map(text), mark: isThere(presence) ? .full : .empty) {
                        if isThere(presence) { Button(L("start.games.show")) { model.open(app) }.buttonStyle(SkeletonButton()) }
                    }
                }
                Row(title: L("old.other"), text: L("old.other.text"), mark: .empty) { Button(L("choose")) { model.openOldFolder() }.buttonStyle(SkeletonButton()) }
            }
        }
        .task {
            let places = model.places
            found = (try? await Command.aside { [OldApp.metalSharp: OldApp.metalSharp.presence(places), .crossOver: OldApp.crossOver.presence(places)] }) ?? [:]
        }
    }
    private func isThere(_ presence: OldApp.Presence?) -> Bool { if case .there = presence { true } else { false } }
    private func text(_ presence: OldApp.Presence) -> String {
        switch presence {
        case .none: L("old.none")
        case .away(let drive): L("old.away", drive)
        case .there(let count): L("old.there", count.asNumber)
        }
    }
}

/// What another app has, to choose from.
struct OldPage: View {
    @Environment(\.paint) private var paint
    @Environment(Model.self) private var model
    let app: OldApp

    var body: some View {
        @Bindable var model = model
        Page(title: L("old.title", Model.name(app)), text: L("old.text", Model.name(app))) {
            Trouble()
            if let moving = model.moving {
                VStack(alignment: .leading, spacing: 10) {
                    HStack {
                        Text(verbatim: L("old.copying", moving.name)).font(Face.title).foregroundStyle(paint.ink)
                        Spacer()
                        Button(L("cancel")) { model.stopsMoving.isSet = true }.buttonStyle(SkeletonButton(kind: .quiet))
                    }
                    Bar(done: moving.share)
                }
            } else {
                if let first = model.moved.first { Note(title: first, text: model.moved.count > 1 ? model.moved.dropFirst().joined(separator: "\n") : nil) }
                Button(L("old.back")) { model.old = nil }.buttonStyle(SkeletonButton(kind: .quiet)).keyboardShortcut("[")
            }
            if let found = model.oldGames {
                if found.isEmpty { Note(title: L("old.nothing")) } else {
                    list(found).toggleStyle(SkeletonToggle()).disabled(model.moving != nil)
                    if found.all.contains(where: { $0.choice != nil }) {
                        Table { Toggle(isOn: $model.takesSettings) { Words(title: L("old.settings"), text: L("old.settings.text")) }.padding(14) }.toggleStyle(SkeletonToggle()).disabled(model.moving != nil)
                    }
                    Button(L("old.go")) { model.takeOver() }.buttonStyle(SkeletonButton(kind: .main)).disabled(model.moving != nil || !model.hasPlan)
                }
                left(found)
            } else { Loading(text: L("old.looking")) }
        }
    }

    @ViewBuilder private func list(_ found: OldGames) -> some View {
        let hasSteam = model.launcher(.steam) != nil, outside = found.libraries.filter { !$0.inside }, inside = found.libraries.filter(\.inside).flatMap(\.games)
        if !hasSteam, !found.libraries.isEmpty { Note(title: L("old.steam"), text: L("old.steam.text")) }
        if !outside.isEmpty {
            Part(title: L("old.libraries"), text: L("old.libraries.text")) {
                Table {
                    ForEach(outside) { library in
                        let has = model.steamHas(library.id) && hasSteam
                        row(library.id, title: library.folder.path, words: [L("games.count", library.games.count.asNumber), library.size.asSize, has ? L("old.have") : nil], can: hasSteam && !has)
                    }
                }
            }
        }
        if !inside.isEmpty { Part(title: "Steam") { Table { ForEach(inside) { row($0, can: hasSteam) } } } }
        if !found.others.isEmpty { Part(title: L("others.title")) { Table { ForEach(found.others) { row($0, can: true) } } } }
    }

    private func row(_ game: OldGame, can: Bool) -> some View {
        let has = model.isThere(game), target = model.target(game)
        let how = has ? L("old.have") : !game.inside ? L("old.here") : target.map { $0.isClone ? L("old.clone") : L("old.copy") }
        return row(game.id, title: game.name, words: [game.store.flatMap { $0 == .steam ? nil : $0.name }, game.size.asSize, how, game.hasAntiCheat ? L("old.fair") : nil], can: can && !has)
    }
    private func row(_ id: String, title: String, words: [String?], can: Bool) -> some View {
        Toggle(isOn: Binding { can && model.chosen.contains(id) } set: { if $0 { model.chosen.insert(id) } else { model.chosen.remove(id) } }) {
            Words(title: title, text: words.compactMap { $0 }.joined(separator: " · "))
        }
        .padding(14).disabled(!can)
    }

    private func left(_ found: OldGames) -> some View {
        Part(title: L("old.not")) {
            Table {
                Row(title: L("old.not.signin"), text: L("old.not.signin.text")) {}
                Row(title: L("old.not.saves"), text: L("old.not.saves.text")) {
                    if !found.saves.isEmpty { Button(L("folder.open")) { NSWorkspace.shared.activateFileViewerSelecting(found.saves) }.buttonStyle(SkeletonButton()) }
                }
                Row(title: L("old.not.fair"), text: L("old.not.fair.text")) {}
                Row(title: L("old.not.launchers"), text: L("old.not.launchers.text")) {}
            }
        }
    }
}
