// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only

import MastKit
import SwiftUI

/// A row with a list to choose from. For a game its first entry is what all games have.
struct ChoiceRow<Value: Equatable>: View {
    let title: String
    var text: String?
    let values: [(value: Value, name: String)]
    let value: Value?
    let general: Value
    let forGame: Bool
    let set: (Value?) -> Void

    private func name(_ value: Value) -> String { values.first { $0.value == value }?.name ?? "" }
    var body: some View {
        Row(title: title, text: text) {
            PickerButton(label: title, options: (forGame ? [.init(id: "", title: L("as.all", name(general)))] : []) + values.enumerated().map { .init(id: String($0.offset), title: $0.element.name) },
                         selected: value.flatMap { chosen in values.firstIndex { $0.value == chosen }.map(String.init) } ?? (forGame ? "" : values.firstIndex { $0.value == general }.map(String.init) ?? ""),
                         soft: forGame && value == nil) { id in set(Int(id).map { values[$0].value }) }
                .frame(width: 264)
        }
    }
}

/// The settings that engines have besides, for all games or for one. What belongs to Mullion alone is shown when it is asked for.
struct MoreRows: View {
    @Environment(Model.self) private var model
    /// What all games have, if this is for one.
    let general: More?
    let more: More
    let set: ((inout More) -> Void) -> Void

    static var onOff: [(value: Bool, name: String)] { [(true, L("on")), (false, L("off"))] }
    static var limits: [(value: Int, name: String)] { [(0, L("limit.none"))] + More.limits.map { ($0, L("limit.frames", $0.asNumber)) } }
    static var factors: [(value: Double, name: String)] {
        [(0, L("off"))] + More.factors.map { ($0, $0.formatted(.number.precision(.fractionLength(0...2)).locale(Language.locale)) + "×") }
    }
    static var reflexes: [(value: More.Reflex, name: String)] { [(.game, L("reflex.game")), (.on, L("on")), (.boost, L("reflex.boost")), (.off, L("off"))] }
    static var huds: [(value: More.HUD, name: String)] { [(.usual, L("hud.usual")), (.rate, L("hud.rate")), (.memory, L("hud.memory")), (.everything, L("hud.everything"))] }

    var body: some View {
        let one = general != nil
        ChoiceRow(title: L("hud.shows"), values: Self.huds, value: more.hud, general: general?.hud ?? .usual, forGame: one) { v in set { $0.hud = v } }
        ChoiceRow(title: L("limit.title"), values: Self.limits, value: more.frameLimit, general: general?.frameLimit ?? 0, forGame: one) { v in set { $0.frameLimit = v } }
        ChoiceRow(title: "MetalFX", text: L("metalfx.text"), values: Self.factors, value: more.metalFX, general: general?.metalFX ?? 0, forGame: one) { v in set { $0.metalFX = v } }
        ChoiceRow(title: "Metal Reflex", text: L("reflex.text"), values: Self.reflexes, value: more.reflex, general: general?.reflex ?? .game, forGame: one) { v in set { $0.reflex = v } }
    }
}

struct MullionRows: View {
    let general: More?
    let more: More
    let set: ((inout More) -> Void) -> Void
    var body: some View {
        let one = general != nil
        ChoiceRow(title: L("saver.title"), text: L("saver.text"), values: MoreRows.onOff, value: more.saver, general: general?.saver ?? false, forGame: one) { v in set { $0.saver = v } }
        ChoiceRow(title: L("ready.title"), text: L("ready.text"), values: MoreRows.onOff, value: more.ready, general: general?.ready ?? true, forGame: one) { v in set { $0.ready = v } }
        ChoiceRow(title: L("log.title"), text: L("log.text"), values: MoreRows.onOff, value: more.log, general: general?.log ?? false, forGame: one) { v in set { $0.log = v } }
    }
}

/// What few people need, behind a line of text.
struct Fold<Content: View>: View {
    let title: String
    @Held private var open: Bool
    let content: Content
    /// It opens by itself when something in it gets a value, and never closes by itself.
    private let filled: Bool
    init(title: String, open: Bool = false, @ViewBuilder content: () -> Content) { self.title = title; filled = open; _open = Held(wrappedValue: open); self.content = content() }
    var body: some View {
        VStack(alignment: .leading, spacing: 12) {
            Button { open.toggle() } label: {
                HStack(spacing: 10) { Chevron(open: open); Text(verbatim: title) }
            }
            .buttonStyle(SkeletonButton(kind: .quiet))
            .accessibilityValue(Text(verbatim: L(open ? "on" : "off")))
            if open { content }
        }
        .frame(maxWidth: .infinity, alignment: .leading)
        .onChange(of: filled) { if filled { open = true } }
    }
}

struct Chevron: View {
    @Environment(\.paint) private var paint
    var open = false
    var body: some View {
        Path { p in p.move(to: CGPoint(x: 0, y: 0)); p.addLine(to: CGPoint(x: 4, y: 4)); p.addLine(to: CGPoint(x: 0, y: 8)) }
            .stroke(paint.path, lineWidth: 1.5).frame(width: 4, height: 8).rotationEffect(.degrees(open ? 90 : 0)).flipsForRightToLeftLayoutDirection(!open)
            .accessibilityHidden(true)
    }
}

/// A button for what can't be taken back: the first click asks, the second does it.
struct SureButton: View {
    let title: String
    let sure: String
    let action: () -> Void
    @Held private var asked = false
    var body: some View {
        Button(asked ? sure : title) { if asked { asked = false; action() } else { asked = true } }
            .buttonStyle(SkeletonButton(kind: asked ? .main : .normal))
            .onHover { if !$0 { asked = false } }
    }
}

/// The shader caches by engine, each with its size and a button.
struct CacheTable: View {
    @Environment(\.paint) private var paint
    @Environment(Model.self) private var model
    var game: Game?

    var body: some View {
        if let programs = model.caches {
            let kinds = ShaderCaches.Kind.allCases.filter { kind in game == nil || programs.contains { $0.sizes[kind] != nil } }
            if kinds.isEmpty { Note(title: L("cache.none")) } else {
                Table {
                    ForEach(kinds) { kind in
                        let there = programs.contains { $0.sizes[kind] != nil }
                        Row(title: Self.name(kind), text: L("cache.\(kind.rawValue).text"), mark: there ? .full : .empty) {
                            size(programs.reduce(0) { $0 + ($1.sizes[kind] ?? 0) })
                            SureButton(title: L("cache.clear"), sure: L("cache.sure")) { model.clear([kind], of: game) }.accessibilityLabel(Text(verbatim: L("cache.clear") + ", " + Self.name(kind))).disabled(!there || model.clearing)
                        }
                    }
                }
                SureButton(title: L("cache.all"), sure: L("cache.sure")) { model.clear(Set(ShaderCaches.Kind.allCases), of: game) }.disabled(programs.isEmpty || model.clearing)
            }
        } else { Loading(text: L("cache.counting")) }
    }
    private func size(_ bytes: Int64) -> some View { Text(verbatim: bytes.asSize).font(Face.mono).foregroundStyle(paint.soft).fixedSize() }

    static func name(_ kind: ShaderCaches.Kind) -> String {
        switch kind { case .mullion: "Mullion"; case .d3dmetal: "D3DMetal"; case .vulkan: "DXVK, Vulkan"; case .opengl: "OpenGL"; case .opencl: "OpenCL"; case .metal: "Metal" }
    }
}

/// What the last clearing did.
struct Said: View {
    @Environment(Model.self) private var model
    var body: some View { if let said = model.said { Note(title: said) } }
}
