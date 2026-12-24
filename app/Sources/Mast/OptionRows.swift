// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only

import MastKit
import SwiftUI

/// How a game is shown, for all games or for one.
struct ScreenRows: View {
    /// What all games have, if this is for one.
    let general: Options?
    let options: Options
    let set: ((inout Options) -> Void) -> Void
    @Held private var typed = ""
    @Held private var wrong: String?

    private var sizes: [(value: ScreenSize, name: String)] {
        let own = [general?.screen, options.screen].compactMap { $0 }.filter { $0 != .display && !ScreenSize.common.contains($0) }
        return [(.display, L("screen.own"))] + (ScreenSize.common + (own.count == 2 && own[0] == own[1] ? [own[0]] : own)).map { ($0, Self.name($0)) }
    }
    /// Kept from left to right in every language.
    private static func name(_ size: ScreenSize) -> String { "\u{2066}\(size.width) × \(size.height)\u{2069}" }

    var body: some View {
        let one = general != nil
        Table {
            ChoiceRow(title: L("screen.title"), text: L("screen.text"), values: sizes, value: options.screen, general: general?.screen ?? .display, forGame: one) { v in set { $0.screen = v } }
            Row(title: L("screen.other")) {
                Field(title: "1600x900", text: $typed).frame(width: 130).onSubmit(add)
                Button(L("save"), action: add).buttonStyle(SkeletonButton()).disabled(typed.isEmpty)
            }
            ChoiceRow(title: L("display.title"), values: [(.game, L("reflex.game")), (.window, L("display.window")), (.full, L("display.full"))],
                      value: options.display, general: general?.display ?? .game, forGame: one) { v in set { $0.display = v } }
            ChoiceRow(title: "Retina", text: L("retina.text"), values: [(.usual, L("retina.usual")), (.yes, L("on")), (.no, L("off"))],
                      value: options.retina, general: general?.retina ?? .usual, forGame: one) { v in set { $0.retina = v } }
            ChoiceRow(title: L("displog.title"), text: L("displog.text"), values: MoreRows.onOff, value: options.log, general: general?.log ?? false, forGame: one) { v in set { $0.log = v } }
        }
        if let wrong { Note(title: L("screen.wrong", wrong)) }
    }
    private func add() {
        guard let size = ScreenSize(typed) else { wrong = typed; return }
        set { $0.screen = size }
        (typed, wrong) = ("", nil)
    }
}

/// What Windows a game is told, and what it gets of the Mac's processor.
struct SystemRows: View {
    let general: Options?
    let options: Options
    let set: ((inout Options) -> Void) -> Void

    private static func name(_ version: Options.Windows) -> String {
        switch version { case .vista: "Windows Vista"; case .xp: "Windows XP"; default: "Windows \(version.rawValue)" }
    }
    private var cores: [(value: Int, name: String)] {
        let all = ProcessInfo.processInfo.processorCount
        let some = Set([1, 2, 4, 6, 8, 12, 16, 24].filter { $0 < all } + [general?.cores, options.cores].compactMap { $0 }.filter { $0 > 0 }).sorted()
        return [(0, L("cores.all"))] + some.map { ($0, $0.asNumber) }
    }
    var body: some View {
        let one = general != nil
        Table {
            ChoiceRow(title: L("windows.title"), text: L("windows.text"), values: Options.Windows.allCases.map { ($0, Self.name($0)) }, value: options.windows, general: general?.windows ?? .w11, forGame: one) { v in
                set { $0.windows = v }
            }
            ChoiceRow(title: L("cores.title"), text: L("cores.text"), values: cores, value: options.cores, general: general?.cores ?? 0, forGame: one) { v in set { $0.cores = v } }
            ChoiceRow(title: L("low.title"), text: L("low.text"), values: MoreRows.onOff, value: options.low, general: general?.low ?? false, forGame: one) { v in set { $0.low = v } }
        }
    }
}

extension Options {
    var hasScreen: Bool { screen != nil || display != nil || retina != nil || log != nil }
    var hasSystem: Bool { windows != nil || cores != nil || low != nil }
}

/// Which program of a game's starts, and with what.
struct StartRows: View {
    @Environment(\.paint) private var paint
    let choice: GameChoice
    let files: GameFiles?
    let set: ((inout GameChoice) -> Void) -> Void
    @Held private var typed: String
    init(choice: GameChoice, files: GameFiles?, set: @escaping ((inout GameChoice) -> Void) -> Void) {
        self.choice = choice; self.files = files; self.set = set
        _typed = Held(wrappedValue: choice.arguments ?? "")
    }

    private var programs: [PickerRequest.Option] {
        let there = (files?.programs ?? []).filter(GameFiles.canStart)
        let all = there + (choice.start.map { there.contains($0) ? [] : [$0] } ?? [])
        return [.init(id: "", title: L("launch.usual"))] + all.map { path in
            let parts = path.split(separator: "/")
            return .init(id: path, title: String(parts.last ?? ""), text: parts.count > 1 ? parts.dropLast().joined(separator: "/") : nil)
        }
    }
    private var changed: Bool { typed.trimmingCharacters(in: .whitespaces) != choice.arguments ?? "" }

    var body: some View {
        Table {
            Row(title: L("launch.program"), text: L("launch.program.text")) {
                PickerButton(label: L("launch.program"), options: programs, selected: choice.start ?? "", soft: choice.start == nil) { path in set { $0.start = path.isEmpty ? nil : path } }.frame(width: 264)
            }
            VStack(alignment: .leading, spacing: 10) {
                Words(title: L("launch.arguments"), text: L("launch.arguments.text"))
                HStack(spacing: 12) {
                    Field(title: "-windowed -path \"C:\\My Games\"", text: $typed).environment(\.layoutDirection, .leftToRight).onSubmit(keep)
                    Button(L("save"), action: keep).buttonStyle(SkeletonButton()).disabled(!changed)
                }
            }
            .padding(.horizontal, 14).padding(.vertical, 11)
        }
        if let start = choice.start, let files, !files.programs.contains(start) { Note(title: L("launch.gone", start)) }
    }
    private func keep() {
        set { $0.arguments = GameChoice.arguments(typed) }
        typed = GameChoice.arguments(typed) ?? ""
    }
}

/// Where a game's DLLs come from.
struct OverrideRows: View {
    @Environment(\.paint) private var paint
    let all: [String: DLLOrder]
    let set: ((inout GameChoice) -> Void) -> Void
    @Held private var typed = ""
    @Held private var order = DLLOrder.nativeFirst
    @Held private var wrong: String?

    private static var orders: [PickerRequest.Option] { DLLOrder.allCases.map { .init(id: $0.rawValue, title: name($0)) } }
    private static func name(_ order: DLLOrder) -> String {
        switch order {
        case .nativeFirst: L("order.game.first")
        case .builtinFirst: L("order.mast.first")
        case .native: L("order.game")
        case .builtin: L("order.mast")
        case .disabled: L("order.none")
        }
    }
    private func picker(_ name: String, _ now: DLLOrder, _ choose: @escaping (DLLOrder) -> Void) -> some View {
        PickerButton(label: name, options: Self.orders, selected: now.rawValue) { id in if let order = DLLOrder(rawValue: id) { choose(order) } }.frame(width: 230)
    }

    var body: some View {
        Text(verbatim: L("dlls.text")).font(Face.text).foregroundStyle(paint.soft).lineSpacing(2).fixedSize(horizontal: false, vertical: true)
        if !all.isEmpty {
            Table {
                ForEach(all.keys.sorted(), id: \.self) { name in
                    HStack(spacing: 12) {
                        Text(verbatim: name).font(Face.mono).foregroundStyle(paint.ink).textSelection(.enabled).lineLimit(1).truncationMode(.middle)
                        Spacer(minLength: 8)
                        picker(name, all[name] ?? .nativeFirst) { order in set { $0.overrides[name] = order } }
                        Button(L("remove")) { set { $0.overrides[name] = nil } }.buttonStyle(SkeletonButton(kind: .quiet))
                    }
                    .padding(.horizontal, 14).padding(.vertical, 9)
                }
            }
        }
        HStack(spacing: 12) {
            Field(title: "winhttp.dll", text: $typed).onSubmit(add)
            // A text that has its order in it needs no other.
            if !typed.contains("=") { picker(L("dlls.order"), order) { order = $0 } }
            Button(L("vars.add"), action: add).buttonStyle(SkeletonButton()).disabled(typed.isEmpty)
        }
        if let wrong { Note(title: L("dlls.wrong", wrong)) }
    }
    private func add() {
        guard let new = Overrides.typed(typed.contains("=") ? typed : "\(typed)=\(order.rawValue)") else { wrong = typed; return }
        set { $0.overrides.merge(new) { _, new in new } }
        (typed, wrong) = ("", nil)
    }
}

/// Offers what a loader of mods beside the program needs.
struct LoaderNote: View {
    let loaders: [String]
    let choice: GameChoice
    let set: ((inout GameChoice) -> Void) -> Void
    var body: some View {
        let open = loaders.filter { choice.overrides[$0] == nil }
        if !open.isEmpty {
            VStack(alignment: .leading, spacing: 10) {
                Note(title: L("loader.title"), text: L("loader.text", open.joined(separator: ", ")))
                Button(L("loader.button")) { set { for name in open { $0.overrides[name] = .nativeFirst } } }.buttonStyle(SkeletonButton())
            }
        }
    }
}

/// The variables of a game: the engines' and its own.
struct VariableRows: View {
    @Environment(\.paint) private var paint
    let more: More
    let set: ((inout More) -> Void) -> Void
    @Held private var typed = ""
    @Held private var wrong: String?

    var body: some View {
        Text(verbatim: L("vars.text")).font(Face.text).foregroundStyle(paint.soft).lineSpacing(2).fixedSize(horizontal: false, vertical: true)
        if !more.variables.isEmpty || !more.without.isEmpty {
            Table {
                ForEach(more.variables.keys.sorted(), id: \.self) { name in row(name, "\(name)=\(more.variables[name] ?? "")") }
                ForEach(more.without, id: \.self) { name in row(name, "-\(name)") }
            }
        }
        HStack(spacing: 12) {
            Field(title: L("vars.field"), text: $typed).environment(\.layoutDirection, .leftToRight).onSubmit(add)
            Button(L("vars.add"), action: add).buttonStyle(SkeletonButton()).disabled(typed.isEmpty)
        }
        if let wrong { Note(title: L("vars.wrong", wrong)) }
    }
    private func row(_ name: String, _ text: String) -> some View {
        HStack(spacing: 12) {
            Text(verbatim: text).font(Face.mono).foregroundStyle(paint.ink).textSelection(.enabled).fixedSize(horizontal: false, vertical: true).environment(\.layoutDirection, .leftToRight)
            Spacer(minLength: 8)
            Button(L("vars.edit")) { (typed, wrong) = (text, nil) }.buttonStyle(SkeletonButton(kind: .quiet))
            Button(L("remove")) { set { $0.forget(name) } }.buttonStyle(SkeletonButton(kind: .quiet))
        }
        .padding(.horizontal, 14).padding(.vertical, 9)
    }
    private func add() {
        var new = more
        guard new.add(typed) else { wrong = typed; return }
        set { $0 = new }
        (typed, wrong) = ("", nil)
    }
}
