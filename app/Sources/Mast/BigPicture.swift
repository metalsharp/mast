// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only

import AppKit
import MastKit

/// The view for a controller and a screen that is far away: the games as large pictures, and nothing that needs a pointer or a text to
/// type. This is its state, and what each button does in it; BigPictureView.swift draws it.
@MainActor @Observable
final class BigPicture {
    struct Shelf: Identifiable {
        let id: String
        let title: String
        let games: [Game]
    }
    /// What is open over the games.
    enum Panel: Equatable { case menu, options(String), stop(String), stopAll, trouble }
    /// A line of a panel: something to do, or with `change` something to turn with left and right.
    struct Item: Identifiable {
        let id: String
        let title: String
        var value: String?
        var enabled = true
        var act: () -> Void = {}
        var change: ((Int) -> Void)?
    }

    let model: Model
    private(set) var shelf = "all"
    /// The game that is chosen on each shelf, so that it is found again.
    private var chosen: [String: String] = [:]
    /// How many games are side by side, which the view says.
    var columns = 5
    private var opened: Panel?
    private(set) var line = 0
    /// The processes of games that run, by the games' ids.
    private(set) var running: [String: [pid_t]] = [:]
    private(set) var ending: Set<String> = []
    @ObservationIgnored private var watch: Task<Void, Never>?

    init(model: Model) { self.model = model }

    // The games.

    var shelves: [Shelf] {
        let steam = model.libraries?.flatMap(\.games) ?? [], others = model.others
        var all: [Shelf] = Launcher.allCases.map { launcher in Shelf(id: launcher.rawValue, title: launcher.shortName, games: model.listed(launcher == .steam ? steam : others.filter { $0.store == launcher })) }
        all.append(Shelf(id: GamesPage.other, title: L("others.title"), games: model.listed(others.filter { $0.store == nil })))
        all.removeAll(where: \.games.isEmpty)
        // One shelf alone is all there is.
        if all.count == 1 { return [Shelf(id: "all", title: L("games.title"), games: all[0].games)] }
        let sorted = (steam + others).sorted { $0.name.localizedStandardCompare($1.name) == .orderedAscending }
        return [Shelf(id: "all", title: L("big.all"), games: model.listed(sorted))] + all
    }
    var open: Shelf { let all = shelves; return all.first { $0.id == shelf } ?? all[0] }
    var place: Int { let open = open; return chosen[open.id].flatMap { id in open.games.firstIndex { $0.id == id } } ?? 0 }
    var game: Game? { let games = open.games, place = place; return games.indices.contains(place) ? games[place] : nil }
    func choose(_ game: Game) { chosen[open.id] = game.id }
    func open(_ id: String) { shelf = id }
    private func find(_ id: String) -> Game? { shelves[0].games.first { $0.id == id } }

    func isRunning(_ game: Game) -> Bool { running[game.id] != nil }

    // Panels.

    /// What went wrong comes before everything else.
    var panel: Panel? { model.trouble != nil ? .trouble : opened }
    private func show(_ panel: Panel?) { (opened, line) = (panel, 0) }

    var title: String {
        switch panel {
        case .menu, nil: "Mast"
        case .options(let id): find(id)?.name ?? ""
        case .stop(let id): L("big.stop", find(id)?.name ?? "")
        case .stopAll: L("big.stop.all")
        case .trouble: L("trouble.title")
        }
    }
    var text: String? {
        switch panel {
        case .stop: L("big.stop.text")
        case .stopAll: L("big.stop.all.text")
        case .trouble: model.trouble
        case .options(let id): find(id).flatMap { model.choice($0).engine }.flatMap(model.problem)
        default: nil
        }
    }

    var items: [Item] {
        switch panel {
        case nil: return []
        case .menu:
            let launchers = model.launchers.map { there in
                Item(id: there.launcher.rawValue, title: L("big.open", there.launcher.name), enabled: model.framework != nil) { [self] in show(nil); model.launch(there) }
            }
            let stop = Item(id: "stop", title: L("running.stop")) { [self] in show(.stopAll) }
            return launchers + (model.runs.isEmpty && running.isEmpty ? [] : [stop]) + [Item(id: "leave", title: L("big.leave")) { [self] in model.leaveBigPicture() }]
        case .options(let id): return find(id).map(options) ?? []
        // First what loses nothing.
        case .stop(let id):
            return [Item(id: "keep", title: L("cancel")) { [self] in show(nil) }, Item(id: "stop", title: L("stop.button")) { [self] in show(nil); if let game = find(id) { stop(game) } }]
        case .stopAll:
            return [Item(id: "keep", title: L("cancel")) { [self] in show(nil) }, Item(id: "stop", title: L("running.stop")) { [self] in show(nil); model.stopAll() }]
        case .trouble:
            let close = Item(id: "close", title: L("trouble.close")) { [self] in model.trouble = nil; show(nil) }
            guard let remedy = model.remedy else { return [close] }
            return [Item(id: "remedy", title: remedy.title, enabled: !model.quitsSteam) { [self] in follow(remedy) }, close]
        }
    }

    /// What a person changes between two games. The rest is on the game's page in the window.
    private func options(_ game: Game) -> [Item] {
        let choice = model.choice(game), settings = model.settings
        func turn<T: Equatable>(_ id: String, _ title: String, _ values: [(value: T, name: String)], _ now: T?, _ general: T, _ set: @escaping (T?) -> Void) -> Item {
            let usual = L("as.all", values.first { $0.value == general }?.name ?? "")
            let all: [(value: T?, name: String)] = [(nil, usual)] + values.map { ($0.value, $0.name) }
            let at = all.firstIndex { $0.value == now } ?? 0
            return Item(id: id, title: title, value: all[at].name, change: { by in set(all[(at + by + all.count) % all.count].value) })
        }
        var items: [Item] = []
        if game.isSteams, model.vr.runs { items.append(Item(id: "vr", title: L("vr.play"), enabled: model.canPlay(game)) { [self] in show(nil); model.playInVR(game) }) }
        let engines = model.choices.filter { model.problem($0) == nil || $0 == choice.engine }.map { (value: $0, name: model.name($0)) }
        items.append(turn("engine", L("graphics.engine"), engines, choice.engine, settings.engine) { [self] engine in model.set(game) { $0.engine = engine } })
        items.append(turn("limit", L("limit.title"), MoreRows.limits, choice.more.frameLimit, settings.more.frameLimit ?? 0) { [self] limit in model.set(game) { $0.more.frameLimit = limit } })
        items.append(turn("hud", L("hud.title"), MoreRows.onOff, choice.metalHUD, settings.metalHUD) { [self] on in model.set(game) { $0.metalHUD = on } })
        let favourite = model.isFavourite(game)
        items.append(Item(id: "favourite", title: L("games.favourite"), value: L(favourite ? "on" : "off"), change: { [self] _ in model.mark(game, \.favourites, !favourite) }))
        return items
    }

    private func follow(_ remedy: Remedy) {
        show(nil)
        switch remedy {
        case .engine(let id):
            model.trouble = nil
            if find(id) != nil { show(.options(id)) }
        // Steam is quit and the library added right here.
        case .library, .quitSteam: model.follow(remedy)
        // These need the window, or another app's.
        case .launcher, .framework, .privacy: model.leaveBigPicture(); model.follow(remedy)
        }
    }

    // Buttons.

    func act(_ command: PadCommand) {
        // A pointer that was left lying on the pictures.
        NSCursor.setHiddenUntilMouseMoves(true)
        guard panel == nil else { return actInPanel(command) }
        switch command {
        case .up, .down, .left, .right:
            let games = open.games
            guard !games.isEmpty else { return }
            choose(games[PadGrid.move(turned(command), from: place, columns: columns, count: games.count)])
        case .previous, .next:
            let ids = shelves.map(\.id), now = ids.firstIndex(of: open.id) ?? 0
            shelf = ids[(now + (command == .next ? 1 : ids.count - 1)) % ids.count]
        case .choose: if let game { play(game) }
        case .stop:
            guard let game else { return }
            if isRunning(game) { show(.stop(game.id)) } else if model.isStarting(game) { model.stopWaiting(); model.starting = nil }
        case .options: if let game { show(.options(game.id)) }
        case .back, .menu: show(.menu)
        }
    }

    private func actInPanel(_ command: PadCommand) {
        let items = items, now = min(line, max(items.count - 1, 0))
        guard items.indices.contains(now) else { return show(nil) }
        switch command {
        case .up: line = max(now - 1, 0)
        case .down: line = min(now + 1, items.count - 1)
        case .left: items[now].change?(Language.isRightToLeft ? 1 : -1)
        case .right: items[now].change?(Language.isRightToLeft ? -1 : 1)
        case .choose: press(items[now])
        case .back, .menu: close()
        case .options: if case .options = panel { close() }
        case .stop, .previous, .next: break
        }
    }
    func press(_ item: Item) {
        guard item.enabled else { return }
        if let change = item.change { change(1) } else { item.act() }
    }
    func point(at item: Item) { if let at = items.firstIndex(where: { $0.id == item.id }) { line = at } }
    func close() {
        if panel == .trouble { model.trouble = nil }
        show(nil)
    }
    /// Pictures go the way that the language is read, and a direction means what is seen.
    private func turned(_ command: PadCommand) -> PadCommand {
        guard Language.isRightToLeft else { return command }
        return command == .left ? .right : command == .right ? .left : command
    }

    func play(_ game: Game) {
        if let ids = running[game.id] { bring(ids); return }
        if model.canPlay(game) { model.play(game) }
    }
    /// The game that runs already comes to the front.
    private func bring(_ ids: [pid_t]) {
        // Of its processes, the one that has windows.
        guard let app = ids.lazy.compactMap({ NSRunningApplication(processIdentifier: $0) }).first(where: { $0.activationPolicy == .regular }) else { return }
        NSApp.yieldActivation(to: app)
        app.activate(from: .current)
    }

    private func stop(_ game: Game) {
        ending.insert(game.id)
        Task {
            _ = try? await Command.aside { Hosts.stop(game) }
            await look()
            ending.remove(game.id)
        }
    }

    // What runs.

    /// Looks every other second which games run, for as long as this view is there. When the game that was in front has ended, this comes
    /// to the front again, so that nobody needs the mouse for it.
    func begin() {
        guard watch == nil else { return }
        watch = Task { [weak self] in
            var front = false
            while !Task.isCancelled {
                guard let self else { return }
                let before = Set(self.running.values.joined())
                await self.look()
                let now = Set(self.running.values.joined()), app = NSWorkspace.shared.frontmostApplication?.processIdentifier
                if front, !before.isEmpty, now.isEmpty, !NSApp.isActive { Self.comeBack() }
                front = app.map(now.contains) ?? false
                try? await Task.sleep(for: .seconds(2))
            }
        }
    }
    func end() { watch?.cancel(); watch = nil }

    func look() async {
        let games = (model.libraries?.flatMap(\.games) ?? []) + model.others
        guard let found = try? await Command.aside({ Hosts.running(of: games) }), !Task.isCancelled else { return }
        if found != running { running = found }
    }
    private static func comeBack() {
        NSApp.activate(ignoringOtherApps: true)
        NSApp.windows.first { $0.isVisible && $0.canBecomeMain }?.makeKeyAndOrderFront(nil)
    }
}

extension Model {
    /// Nothing that needs a pointer is in the way of it.
    var canBePicture: Bool { opened && !welcomes && !quitsSteam && moving == nil && { if case .installing = update { false } else { true } }() }

    func enterBigPicture() {
        guard big == nil, canBePicture else { return }
        (picker, said) = (nil, nil)
        let new = BigPicture(model: self)
        if let game = openGame { new.choose(game) }
        big = new
        new.begin()
    }
    func leaveBigPicture() {
        big?.end()
        big = nil
    }

    /// From a controller. In the window only the button for menus does something: it opens the view that is made for one.
    func act(_ command: PadCommand) {
        // A panel to choose a file, or a question, comes first.
        guard NSApplication.shared.modalWindow == nil else { return }
        if let big { big.act(command) } else if command == .menu { enterBigPicture() }
    }
}
