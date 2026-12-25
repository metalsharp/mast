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
    private func id(_ value: Value) -> String? { values.firstIndex { $0.value == value }.map(String.init) }
    var body: some View {
        VStack(alignment: .leading, spacing: 10) {
            Words(title: title, text: text)
            Chips(label: title, options: (forGame ? [.init(id: "", title: L("as.all", name(general)))] : []) + values.enumerated().map { .init(id: String($0.offset), title: $0.element.name) },
                  selected: value.flatMap(id) ?? (forGame ? "" : id(general) ?? "")) { id in set(Int(id).map { values[$0].value }) }
        }
        .padding(.horizontal, 14).padding(.vertical, 12).frame(maxWidth: .infinity, alignment: .leading)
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
        ChoiceRow(title: "MetalFX", text: L("metalfx.text"), values: Self.factors, value: more.metalFX, general: general?.metalFX ?? 0, forGame: one) { v in set { $0.metalFX = v } }
        ChoiceRow(title: "Metal Reflex", text: L("reflex.text"), values: Self.reflexes, value: more.reflex, general: general?.reflex ?? .game, forGame: one) { v in set { $0.reflex = v } }
    }
}

struct HUDRow: View {
    let general: More?
    let more: More
    let set: ((inout More) -> Void) -> Void
    var body: some View {
        ChoiceRow(title: L("hud.shows"), values: MoreRows.huds, value: more.hud, general: general?.hud ?? .usual, forGame: general != nil) { v in set { $0.hud = v } }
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

struct Chevron: View {
    @Environment(\.paint) private var paint
    var open = false
    var back = false
    var body: some View {
        Path { p in p.move(to: CGPoint(x: 0, y: 0)); p.addLine(to: CGPoint(x: 4, y: 4)); p.addLine(to: CGPoint(x: 0, y: 8)) }
            .stroke(paint.path, lineWidth: 1.5).frame(width: 4, height: 8).rotationEffect(.degrees(open ? 90 : back ? 180 : 0)).flipsForRightToLeftLayoutDirection(!open)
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

/// What the engines keep, all at once, and each engine's part in a box of its own.
struct CacheTable: View {
    @Environment(\.paint) private var paint
    @Environment(Model.self) private var model
    var game: Game?

    var body: some View {
        if let programs = model.caches {
            let kinds = ShaderCaches.Kind.allCases.filter { kind in programs.contains { $0.sizes[kind] != nil } }
            Table {
                Row(title: L(game == nil ? "cache.title" : "cache.total"), text: L(game == nil ? "cache.text" : kinds.isEmpty ? "cache.none" : "cache.game.text")) {
                    size(kinds.reduce(0) { $0 + sum($1, programs) })
                    SureButton(title: L("cache.clear"), sure: L("cache.sure")) { model.clear(Set(ShaderCaches.Kind.allCases), of: game) }.disabled(kinds.isEmpty || model.clearing)
                }
            }
            if !kinds.isEmpty {
                Fold(id: game == nil ? "caches" : "game caches", title: L("cache.kinds"), text: L("cache.kinds.text")) {
                    Table {
                        ForEach(kinds) { kind in
                            Row(title: Self.name(kind), text: L("cache.\(kind.rawValue).text")) {
                                size(sum(kind, programs))
                                SureButton(title: L("cache.clear"), sure: L("cache.sure")) { model.clear([kind], of: game) }.accessibilityLabel(Text(verbatim: L("cache.clear") + ", " + Self.name(kind))).disabled(model.clearing)
                            }
                        }
                    }
                }
            }
        } else { Loading(text: L("cache.counting")) }
    }
    private func sum(_ kind: ShaderCaches.Kind, _ programs: [ShaderCaches.Program]) -> Int64 { programs.reduce(0) { $0 + ($1.sizes[kind] ?? 0) } }
    private func size(_ bytes: Int64) -> some View { Text(verbatim: bytes.asSize).font(Face.mono).foregroundStyle(paint.soft).fixedSize() }

    static func name(_ kind: ShaderCaches.Kind) -> String {
        switch kind { case .mullion: "Mullion"; case .d3dmetal: "D3DMetal"; case .vulkan: "VKD3D / DXVK / D7VK"; case .opengl: "OpenGL"; case .opencl: "OpenCL"; case .metal: "Metal" }
    }
}

/// What the last clearing did.
struct Said: View {
    @Environment(Model.self) private var model
    var body: some View { if let said = model.said { Note(title: said).transition(.opacity) } }
}
