// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only

import AppKit
import MastKit
import SwiftUI

/// The games as large pictures over the whole screen, see BigPicture.swift. All sizes follow the window's height, as it is read from the
/// other end of a room. A keyboard does what a controller does, and a pointer works too.
struct BigPictureView: View {
    @Environment(\.paint) private var paint
    @Environment(\.accessibilityReduceMotion) private var still
    @Environment(Model.self) private var model
    let big: BigPicture
    @FocusState private var focused: Bool

    var body: some View {
        GeometryReader { room in
            let size = Sizes(room.size)
            VStack(spacing: 0) {
                BigHead(big: big, size: size).padding(.horizontal, size.edge).padding(.top, size.unit * 5).padding(.bottom, size.unit * 2.5)
                if model.libraries == nil { Loading(text: L("games.looking")).frame(maxWidth: .infinity, maxHeight: .infinity) }
                else if big.open.games.isEmpty { none(size) }
                else { pictures(size) }
                BigFoot(big: big, size: size).padding(.horizontal, size.edge).padding(.vertical, size.unit * 2.5).background(paint.shade).overlay(alignment: .top) { Line() }
            }
            .accessibilityHidden(big.panel != nil)
            if let panel = big.panel { BigPanel(big: big, size: size).id(name(panel)).transition(.opacity) }
        }
        .background(paint.paper)
        .animation(still ? nil : .easeOut(duration: 0.12), value: big.panel)
        .focusable().focused($focused).focusEffectDisabled()
        .onAppear { focused = true }
        .onKeyPress(phases: [.down, .repeat]) { press in
            // Held down, only the arrows go on.
            guard let command = Self.command(press), press.phase == .down || [.up, .down, .left, .right].contains(command) else { return .ignored }
            big.act(command)
            return .handled
        }
    }

    /// Keys that are in the same place and called the same in every language.
    private static func command(_ press: KeyPress) -> PadCommand? {
        switch press.key {
        case .upArrow: .up
        case .downArrow: .down
        case .leftArrow: .left
        case .rightArrow: .right
        case .return: .choose
        case .escape: .back
        case .space: .options
        case .delete, .deleteForward: .stop
        case .tab: press.modifiers.contains(.shift) ? .previous : .next
        // What Shift makes of Tab.
        case KeyEquivalent("\u{19}"): .previous
        default: nil
        }
    }
    private func name(_ panel: BigPicture.Panel) -> String { String(describing: panel) }

    private func none(_ size: Sizes) -> some View {
        VStack(spacing: size.unit) {
            Text(verbatim: L("store.none")).font(size.font(3.4, .semibold)).foregroundStyle(paint.ink)
            Text(verbatim: L("big.none")).font(size.font(2.2)).foregroundStyle(paint.soft).multilineTextAlignment(.center)
        }
        .padding(size.edge).frame(maxWidth: .infinity, maxHeight: .infinity)
    }

    private func pictures(_ size: Sizes) -> some View {
        let games = big.open.games, chosen = big.game?.id
        return ScrollViewReader { reader in
            ScrollView {
                LazyVGrid(columns: Array(repeating: GridItem(.fixed(size.picture.width), spacing: size.between, alignment: .top), count: size.columns), alignment: .leading, spacing: size.gap) {
                    ForEach(games) { game in BigTile(big: big, game: game, chosen: game.id == chosen, size: size).id(game.id) }
                }
                .padding(.horizontal, size.edge)
                // Room for the frame of the chosen one, which is larger.
                .padding(.vertical, size.unit * 2.5)
            }
            .scrollIndicators(.never)
            .plainEdges()
            .onAppear { big.columns = size.columns; if let chosen { reader.scrollTo(chosen, anchor: .center) } }
            .onChange(of: size.columns) { big.columns = size.columns }
            .onChange(of: chosen) { if let chosen { withAnimation(still ? nil : .easeOut(duration: 0.18)) { reader.scrollTo(chosen, anchor: .center) } } }
        }
        // Another shelf begins where it was left, without a way there.
        .id(big.open.id)
    }

    /// What everything is measured by: a hundredth of the window's height, within reason for a small window.
    struct Sizes: Equatable {
        let unit: CGFloat, edge: CGFloat, gap: CGFloat, picture: CGSize, columns: Int
        /// Between two pictures side by side, so that the last one ends where the title's line does.
        let between: CGFloat
        init(_ room: CGSize) {
            unit = max(min(room.height, room.width * 0.7) / 100, 5.6)
            edge = unit * 6
            gap = unit * 3
            let height = (unit * 36).rounded()
            picture = CGSize(width: (height * 2 / 3).rounded(), height: height)
            columns = max(Int((room.width - 2 * edge + gap) / (picture.width + gap)), 1)
            between = columns > 1 ? max((room.width - 2 * edge - CGFloat(columns) * picture.width) / CGFloat(columns - 1), gap) : gap
        }
        func font(_ units: CGFloat, _ weight: Font.Weight = .regular) -> Font { .system(size: max(unit * units, 12), weight: weight) }
    }
}

/// The shelves, and the buttons that go from one to the next.
private struct BigHead: View {
    @Environment(\.paint) private var paint
    let big: BigPicture
    let size: BigPictureView.Sizes
    var body: some View {
        let shelves = big.shelves, open = big.open.id
        HStack(spacing: size.unit * 2.5) {
            SmallMark(size: size.unit * 5)
            if shelves.count > 1 {
                BigSign(button: .left, size: size).neverMirrored()
                ScrollViewReader { reader in
                    ScrollView(.horizontal) {
                        HStack(spacing: size.unit * 4) { ForEach(shelves) { shelf in tab(shelf, shelf.id == open).id(shelf.id) } }
                    }
                    .scrollIndicators(.never).plainEdges().fixedSize(horizontal: false, vertical: true)
                    .onChange(of: open) { reader.scrollTo(open, anchor: .center) }
                }
                BigSign(button: .right, size: size)
            } else {
                Text(verbatim: shelves[0].title).font(size.font(3, .semibold)).foregroundStyle(paint.ink).accessibilityAddTraits(.isHeader)
                Spacer(minLength: 0)
            }
        }
    }
    private func tab(_ shelf: BigPicture.Shelf, _ chosen: Bool) -> some View {
        Button { big.open(shelf.id) } label: {
            HStack(spacing: size.unit) {
                Text(verbatim: shelf.title).font(size.font(2.7, chosen ? .semibold : .regular)).foregroundStyle(chosen ? paint.ink : paint.soft)
                Text(verbatim: shelf.games.count.asNumber).font(size.font(2)).foregroundStyle(chosen ? paint.path : paint.soft)
            }
            .fixedSize().padding(.vertical, size.unit)
            .overlay(alignment: .bottom) { if chosen { paint.path.frame(height: max(size.unit * 0.35, 2)) } }
        }
        .buttonStyle(BarePress())
        .accessibilityAddTraits(chosen ? .isSelected : [])
    }
}

private struct BigTile: View {
    @Environment(\.paint) private var paint
    @Environment(\.accessibilityReduceMotion) private var still
    @Environment(Model.self) private var model
    let big: BigPicture
    let game: Game
    let chosen: Bool
    let size: BigPictureView.Sizes
    var body: some View {
        let runs = big.isRunning(game)
        // The first click chooses, and the second plays, as with a controller.
        Button { if chosen { big.play(game) } else { big.choose(game) } } label: {
            VStack(spacing: size.unit * 1.6) {
                ArtView(game: game, width: size.picture.width, height: size.picture.height)
                    // Its picture is read in the size that it has here.
                    .id(size.picture.width)
                    .opacity(game.state == .missing ? 0.45 : 1)
                    .overlay(alignment: .topLeading) { if runs || model.isStarting(game) { state(runs) } }
                    .overlay { if chosen { Rectangle().strokeBorder(paint.path, lineWidth: max(size.unit * 0.5, 3)).padding(-size.unit) } }
                    .scaleEffect(chosen ? 1.04 : 1)
                    .animation(still ? nil : .easeOut(duration: 0.14), value: chosen)
                Text(verbatim: game.name).font(size.font(2, chosen ? .semibold : .regular)).foregroundStyle(chosen ? paint.ink : paint.soft).lineLimit(1)
                    .padding(.top, size.unit * 0.4)
            }
            .frame(width: size.picture.width)
        }
        .buttonStyle(BarePress())
        .accessibilityLabel(Text(verbatim: runs ? "\(game.name), \(L("running.title"))" : game.name))
        .accessibilityAddTraits(chosen ? .isSelected : [])
    }
    private func state(_ runs: Bool) -> some View {
        HStack(spacing: size.unit) {
            if runs { MarkView(.full) } else { Spinner(size: size.unit * 1.8) }
            if runs { Text(verbatim: L("running.title")).font(size.font(1.8, .semibold)).foregroundStyle(paint.ink).lineLimit(1) }
        }
        .padding(size.unit).background(paint.paper).framed(paint.line).padding(size.unit)
    }
}

/// The chosen game, what goes on, and what the buttons do.
private struct BigFoot: View {
    @Environment(\.paint) private var paint
    @Environment(Model.self) private var model
    let big: BigPicture
    let size: BigPictureView.Sizes
    var body: some View {
        HStack(spacing: size.unit * 3) {
            VStack(alignment: .leading, spacing: size.unit * 0.6) {
                if let starting = model.starting {
                    line(L("starting.title", starting.name), starting.text)
                } else if let game = big.game {
                    line(game.name, [model.isFavourite(game) ? L("games.favourite") : nil, model.choice(game).engine.map(model.name), big.ending.contains(game.id) ? L("running.stopping") : big.isRunning(game) ? L("running.title") : game.stateText]
                        .compactMap { $0 }.filter { !$0.isEmpty }.joined(separator: " · "))
                }
            }
            .frame(maxWidth: .infinity, minHeight: size.unit * 8, alignment: .leading)
            HStack(spacing: size.unit * 3) {
                if big.panel == nil {
                    if let game = big.game {
                        if big.isRunning(game) { hint(.a, "big.show") } else if model.canPlay(game) { hint(.a, "play") }
                        if big.isRunning(game) { hint(.x, "stop.button") } else if model.isStarting(game) { hint(.x, model.starting?.phase == .signIn ? "cancel" : "starting.hide") }
                        hint(.y, "big.options")
                    }
                    hint(.menu, "big.menu")
                }
            }
            .fixedSize()
        }
    }
    private func line(_ title: String, _ text: String) -> some View {
        Group {
            Text(verbatim: title).font(size.font(3, .semibold)).foregroundStyle(paint.ink).lineLimit(1)
            Text(verbatim: text).font(size.font(2)).foregroundStyle(paint.soft).lineLimit(2)
        }
    }
    private func hint(_ button: PadState.Button, _ word: String) -> some View { BigHint(button: button, word: L(word), size: size) }
}

/// A button's drawing and what it does. With the pointer it is that button.
private struct BigHint: View {
    @Environment(\.paint) private var paint
    @Environment(Model.self) private var model
    let button: PadState.Button
    let word: String
    let size: BigPictureView.Sizes
    var body: some View {
        Button { model.big?.act(command) } label: {
            HStack(spacing: size.unit) {
                BigSign(button: button, size: size)
                Text(verbatim: word).font(size.font(2)).foregroundStyle(paint.ink).lineLimit(1)
            }
        }
        .buttonStyle(BarePress())
    }
    private var command: PadCommand {
        switch button { case .a: .choose; case .b: .back; case .x: .stop; case .y: .options; default: .menu }
    }
}

/// How a button looks on the controller that was used last, or the key that does the same.
private struct BigSign: View {
    @Environment(\.paint) private var paint
    @Environment(Model.self) private var model
    let button: PadState.Button
    let size: BigPictureView.Sizes
    var body: some View {
        Group {
            if let sign = model.pads.signs[button] { Image(systemName: sign).font(size.font(3.2)) } else {
                Text(verbatim: key).font(size.font(1.8, .medium)).padding(.horizontal, size.unit * 0.9).padding(.vertical, size.unit * 0.4).framed(paint.line)
            }
        }
        .foregroundStyle(paint.path).fixedSize().accessibilityHidden(true)
    }
    private var key: String {
        switch button { case .a: "↩"; case .x: "⌫"; case .y: "␣"; case .left: "⇧⇥"; case .right: "⇥"; default: "esc" }
    }
}

/// What is open over the games: a title, a text and lines to choose from.
private struct BigPanel: View {
    @Environment(\.paint) private var paint
    let big: BigPicture
    let size: BigPictureView.Sizes
    var body: some View {
        let items = big.items, at = min(big.line, items.count - 1)
        ZStack {
            Button(action: big.close) { paint.paper.opacity(0.82).contentShape(Rectangle()) }.buttonStyle(BarePress()).accessibilityHidden(true)
            VStack(alignment: .leading, spacing: size.unit * 2.4) {
                VStack(alignment: .leading, spacing: size.unit) {
                    Text(verbatim: big.title).font(size.font(3.6, .semibold)).foregroundStyle(paint.ink).lineLimit(2).accessibilityAddTraits(.isHeader)
                    if let text = big.text { Text(verbatim: text).font(size.font(2.1)).foregroundStyle(paint.soft).lineSpacing(3).fixedSize(horizontal: false, vertical: true) }
                }
                Table { ForEach(Array(items.enumerated()), id: \.element.id) { n, item in line(item, chosen: n == at) } }
                HStack(spacing: size.unit * 3) {
                    BigHint(button: .a, word: L("big.choose"), size: size)
                    BigHint(button: .b, word: L("big.back"), size: size)
                }
                .frame(maxWidth: .infinity, alignment: .trailing)
            }
            .padding(size.unit * 4).frame(width: size.unit * 88)
            .background(paint.paper).framed(paint.ink)
        }
        .accessibilityAddTraits(.isModal)
    }

    private func line(_ item: BigPicture.Item, chosen: Bool) -> some View {
        Button { big.point(at: item); big.press(item) } label: {
            HStack(spacing: size.unit * 2) {
                Text(verbatim: item.title).font(size.font(2.5, chosen ? .semibold : .regular)).foregroundStyle(chosen ? paint.ink : paint.soft).lineLimit(1).fixedSize()
                Spacer(minLength: size.unit)
                if let value = item.value {
                    if chosen { Chevron(back: true) }
                    Text(verbatim: value).font(size.font(2.3)).foregroundStyle(chosen ? paint.path : paint.soft).lineLimit(1)
                    if chosen { Chevron() }
                }
            }
            .padding(.horizontal, size.unit * 2.4).frame(height: size.unit * 7.5)
            .background(chosen ? paint.shade : .clear)
            .overlay(alignment: .leading) { if chosen { paint.path.frame(width: max(size.unit * 0.5, 3)) } }
            .opacity(item.enabled ? 1 : 0.45)
            .contentShape(Rectangle())
        }
        .buttonStyle(BarePress())
        .accessibilityValue(Text(verbatim: item.value ?? ""))
        .accessibilityAddTraits(chosen ? .isSelected : [])
    }
}

/// Makes the window as large as the screen while `on`, and as it was before afterwards. A window that a person made so, or made small
/// again meanwhile, stays as they have it.
struct FullScreen: NSViewRepresentable {
    let on: Bool
    func makeCoordinator() -> Coordinator { Coordinator() }
    func makeNSView(context: Context) -> NSView { NSView() }
    func updateNSView(_ view: NSView, context: Context) {
        let coordinator = context.coordinator
        guard on != coordinator.on else { return }
        coordinator.on = on
        DispatchQueue.main.async { if let window = view.window { coordinator.settle(window) } }
    }

    @MainActor final class Coordinator {
        var on = false
        /// This made it large, so this makes it small.
        private var ours = false
        private var moving = false
        private var watchers: [any NSObjectProtocol] = []

        func settle(_ window: NSWindow) {
            // Not a window that is only drawn into a picture. While macOS moves it, it takes no other order.
            guard window.isVisible, !moving else { return }
            let full = window.styleMask.contains(.fullScreen)
            guard on ? !full : full && ours else { if !on { ours = false }; return }
            listen(window)
            (moving, ours) = (true, on)
            window.toggleFullScreen(nil)
        }
        private func listen(_ window: NSWindow) {
            guard watchers.isEmpty else { return }
            for name in [NSWindow.didEnterFullScreenNotification, NSWindow.didExitFullScreenNotification] {
                watchers.append(NotificationCenter.default.addObserver(forName: name, object: window, queue: .main) { [weak self, weak window] _ in
                    MainActor.assumeIsolated {
                        guard let self, let window, self.moving else { return }
                        self.moving = false
                        // It may have been left while the window was still on its way.
                        if !self.on { self.settle(window) }
                    }
                })
            }
        }
    }
}
