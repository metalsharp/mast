// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only

import SwiftUI

// What the app is drawn with: the parts of Mast's drawings as views. No standard control that macOS draws in glass is used, only the
// behaviour of buttons, toggles and fields, with these looks.

extension View {
    /// A frame as the drawings have it: a thin line and square corners.
    func framed(_ color: Color, width: CGFloat = 1, dash: Bool = false) -> some View {
        overlay { Rectangle().strokeBorder(color, style: StrokeStyle(lineWidth: width, dash: dash ? [4, 4] : [])) }
    }
}

extension View {
    /// Mast's emblem and a tick look the same in languages that go from right to left.
    func neverMirrored() -> some View { environment(\.layoutDirection, .leftToRight) }
}

extension View {
    /// What scrolls keeps the paper up to its edges: from macOS 26 on it would be blurred there.
    @ViewBuilder func plainEdges() -> some View {
        if #available(macOS 26, *) { scrollEdgeEffectHidden(true, for: .all).scrollContentBackground(.hidden) } else { scrollContentBackground(.hidden) }
    }
}

struct Line: View {
    @Environment(\.paint) private var paint
    var vertical = false
    var body: some View { paint.line.frame(width: vertical ? 1 : nil, height: vertical ? nil : 1) }
}

/// A filled circle for what is there, a half one for what is partly there, an empty one for what isn't.
enum Mark { case empty, half, full }

struct MarkView: View {
    @Environment(\.paint) private var paint
    let mark: Mark
    init(_ mark: Mark) { self.mark = mark }
    var body: some View {
        ZStack {
            if mark == .full { Circle().fill(paint.path) }
            if mark == .half { Circle().trim(from: 0.25, to: 0.75).fill(paint.path) }
            Circle().strokeBorder(mark == .empty ? paint.soft : paint.path, lineWidth: 1.5)
        }
        .frame(width: 11, height: 11)
        .accessibilityHidden(true)
    }
}

/// The drawings' arrow, which points with the text's direction.
struct Arrow: Shape {
    func path(in r: CGRect) -> Path {
        Path { p in
            p.move(to: CGPoint(x: r.minX, y: r.midY))
            p.addLine(to: CGPoint(x: r.maxX - 0.5, y: r.midY))
            p.move(to: CGPoint(x: r.maxX - 5, y: r.midY - 4))
            p.addLine(to: CGPoint(x: r.maxX - 0.5, y: r.midY))
            p.addLine(to: CGPoint(x: r.maxX - 5, y: r.midY + 4))
        }
    }
}

struct ArrowView: View {
    @Environment(\.paint) private var paint
    var width: CGFloat = 20
    var body: some View {
        Arrow().stroke(paint.path, lineWidth: 1.5).frame(width: width, height: 10).flipsForRightToLeftLayoutDirection(true).accessibilityHidden(true)
    }
}

struct SkeletonButton: ButtonStyle {
    /// The one that a page is about, one beside it, one for later such as in every row of a list, and one that is only words.
    enum Kind { case main, normal, light, quiet }
    var kind = Kind.normal
    func makeBody(configuration: Configuration) -> some View { Look(configuration: configuration, kind: kind) }

    private struct Look: View {
        @Environment(\.paint) private var paint
        @Environment(\.isEnabled) private var enabled
        let configuration: Configuration
        let kind: Kind
        @Held private var over = false
        var body: some View {
            configuration.label
                .font(kind == .quiet ? Face.text : Face.title)
                .foregroundStyle(ink)
                .multilineTextAlignment(.center)
                .padding(.horizontal, kind == .quiet ? 0 : 14)
                .padding(.vertical, kind == .quiet ? 2 : 7)
                .background { if kind == .main, enabled { paint.path } else if kind != .main, kind != .quiet, over || configuration.isPressed { paint.shade } }
                .overlay(alignment: .bottom) { if kind == .quiet, over { paint.path.frame(height: 1) } }
                .framed(kind == .quiet ? .clear : !enabled ? paint.line : kind == .main || over ? paint.path : kind == .light ? paint.line : paint.ink)
                .opacity(configuration.isPressed ? 0.7 : 1)
                .contentShape(Rectangle())
                .onHover { over = $0 }
        }
        private var ink: Color {
            guard enabled else { return paint.soft }
            return switch kind {
            case .main: paint.paper
            case .normal: paint.ink
            case .light: over ? paint.path : paint.soft
            case .quiet: paint.path
            }
        }
    }
}

/// A button that only acts: neither it nor what is behind it changes below the pointer.
struct BarePress: ButtonStyle {
    func makeBody(configuration: Configuration) -> some View { configuration.label.contentShape(Rectangle()) }
}

/// A row or a cell that is a button: its look is its own, and only the paper behind it changes.
struct PlainPress: ButtonStyle {
    func makeBody(configuration: Configuration) -> some View { Look(configuration: configuration) }
    private struct Look: View {
        @Environment(\.paint) private var paint
        let configuration: Configuration
        @Held private var over = false
        var body: some View {
            configuration.label
                .background(over || configuration.isPressed ? paint.shade : .clear)
                .contentShape(Rectangle())
                .onHover { over = $0 }
        }
    }
}

/// A square switch of lines: the block is at the end and filled when it is on.
struct SkeletonToggle: ToggleStyle {
    func makeBody(configuration: Configuration) -> some View { Look(configuration: configuration) }
    private struct Look: View {
        @Environment(\.paint) private var paint
        @Environment(\.accessibilityReduceMotion) private var still
        @Environment(\.isEnabled) private var enabled
        let configuration: Configuration
        var body: some View {
            Button { withAnimation(still ? nil : .easeOut(duration: 0.15)) { configuration.isOn.toggle() } } label: {
                HStack(spacing: 16) {
                    configuration.label.frame(maxWidth: .infinity, alignment: .leading)
                    ZStack(alignment: configuration.isOn ? .trailing : .leading) {
                        Rectangle().strokeBorder(configuration.isOn ? paint.path : paint.soft, lineWidth: 1.5)
                        Rectangle().fill(configuration.isOn ? paint.path : .clear)
                            .overlay { Rectangle().strokeBorder(configuration.isOn ? paint.path : paint.soft, lineWidth: 1.5) }
                            .frame(width: 14, height: 14).padding(4)
                    }
                    .frame(width: 40, height: 22)
                }
                .contentShape(Rectangle())
            }
            .buttonStyle(PlainPress())
            .opacity(enabled ? 1 : 0.4)
        }
    }
}

/// A row inside a frame, with a title, a text and something at its end.
struct Row<End: View>: View {
    @Environment(\.paint) private var paint
    let title: String
    var text: String?
    var mark: Mark?
    @ViewBuilder let end: End

    var body: some View {
        HStack(alignment: .center, spacing: 14) {
            if let mark { MarkView(mark) }
            Words(title: title, text: text).frame(minWidth: 120, alignment: .leading)
            Spacer(minLength: 8)
            HStack(spacing: 14) { end }.layoutPriority(1)
        }
        .padding(.horizontal, 14).padding(.vertical, 11)
    }
}

struct Words: View {
    @Environment(\.paint) private var paint
    let title: String
    var text: String?
    var body: some View {
        VStack(alignment: .leading, spacing: 3) {
            Text(verbatim: title).font(Face.title).foregroundStyle(paint.ink)
            if let text { Text(verbatim: text).font(Face.text).foregroundStyle(paint.soft).lineSpacing(2) }
        }
        .fixedSize(horizontal: false, vertical: true)
    }
}

/// Rows in one frame with lines between them, like the drawings' tables.
struct Table<Content: View>: View {
    @Environment(\.paint) private var paint
    @ViewBuilder let content: Content
    var body: some View {
        VStack(spacing: 0) {
            Group(subviews: content) { rows in
                ForEach(rows) { row in
                    if row.id != rows.first?.id { Line() }
                    row
                }
            }
        }
        .framed(paint.line)
    }
}

/// A heading and what is below it.
struct Part<Content: View>: View {
    @Environment(\.paint) private var paint
    let title: String
    var text: String?
    @ViewBuilder let content: Content
    var body: some View {
        VStack(alignment: .leading, spacing: 12) {
            VStack(alignment: .leading, spacing: 4) {
                Text(verbatim: title).font(Face.part).foregroundStyle(paint.ink).accessibilityAddTraits(.isHeader)
                if let text { Text(verbatim: text).font(Face.text).foregroundStyle(paint.soft).lineSpacing(2).fixedSize(horizontal: false, vertical: true) }
            }
            content
        }
        .frame(maxWidth: .infinity, alignment: .leading)
    }
}

/// A page: the way back if it has one, its title with a sentence below it and what belongs beside it, what went wrong or was done just
/// now, and then its parts. It scrolls, and loads long lists as they come into view.
struct Page<Content: View, Side: View>: View {
    @Environment(\.paint) private var paint
    let title: String?
    let text: String?
    let back: (title: String, go: () -> Void)?
    @ViewBuilder let side: Side
    @ViewBuilder let content: Content
    /// Lines of text and rows are read across, so a page is only as wide as that is easy. A grid of pictures uses more of a large window.
    var width: CGFloat { wide ? 1240 : 880 }
    let wide: Bool

    init(title: String?, text: String? = nil, back: (title: String, go: () -> Void)? = nil, wide: Bool = false, @ViewBuilder side: () -> Side, @ViewBuilder content: () -> Content) {
        self.wide = wide
        self.title = title; self.text = text; self.back = back
        self.side = side(); self.content = content()
    }

    var body: some View {
        ScrollView {
            LazyVStack(alignment: .leading, spacing: 26) {
                if back != nil || title != nil {
                    VStack(alignment: .leading, spacing: 14) {
                        if let back {
                            Button(action: back.go) {
                                HStack(spacing: 8) { Chevron(back: true); Text(verbatim: back.title) }
                            }
                            .buttonStyle(SkeletonButton(kind: .quiet)).keyboardShortcut("[")
                        }
                        if let title {
                            HStack(alignment: .center, spacing: 16) {
                                Text(verbatim: title).font(Face.page).foregroundStyle(paint.ink).accessibilityAddTraits(.isHeader)
                                Spacer(minLength: 0)
                                side
                            }
                            .frame(minHeight: 32)
                            if let text { Text(verbatim: text).font(Face.text).foregroundStyle(paint.soft).lineSpacing(2).fixedSize(horizontal: false, vertical: true).padding(.top, -6) }
                        }
                    }
                }
                Trouble()
                Said()
                content
            }
            .padding(.horizontal, 36).padding(.top, 40).padding(.bottom, 40)
            .frame(maxWidth: width, alignment: .leading)
            .frame(maxWidth: .infinity, alignment: .top)
        }
        .plainEdges()
    }
}

extension Page where Side == EmptyView {
    init(title: String?, text: String? = nil, back: (title: String, go: () -> Void)? = nil, @ViewBuilder content: () -> Content) {
        self.init(title: title, text: text, back: back, side: { EmptyView() }, content: content)
    }
}

/// What few people need: a box that says what is in it, and that opens below itself. A page's own boxes stay as they were left until
/// the app ends.
struct Fold<Content: View>: View {
    @Environment(\.paint) private var paint
    @Environment(\.accessibilityReduceMotion) private var still
    @Environment(Model.self) private var model
    let id: String
    let title: String
    let text: String
    /// At the end, such as how much of it was changed.
    var note: String?
    @ViewBuilder let content: Content

    var body: some View {
        let open = model.unfolded.contains(id)
        VStack(alignment: .leading, spacing: 0) {
            Button {
                withAnimation(still ? nil : .easeOut(duration: 0.18)) { if open { model.unfolded.remove(id) } else { model.unfolded.insert(id) } }
            } label: {
                HStack(spacing: 14) {
                    Chevron(open: open).frame(width: 9)
                    Words(title: title, text: text)
                    Spacer(minLength: 8)
                    if let note { Text(verbatim: note).font(Face.small).foregroundStyle(paint.path).fixedSize() }
                }
                .padding(.horizontal, 14).padding(.vertical, 12)
                .framed(open ? paint.path : paint.line)
            }
            .buttonStyle(PlainPress())
            .accessibilityAddTraits(.isHeader)
            .accessibilityValue(Text(verbatim: [note, L(open ? "fold.open" : "fold.closed")].compactMap { $0 }.joined(separator: ", ")))
            if open {
                VStack(alignment: .leading, spacing: 14) { content }
                    .padding(.top, 14).padding(.leading, 18).padding(.bottom, 6)
                    .frame(maxWidth: .infinity, alignment: .leading)
                    .overlay(alignment: .leading) { paint.path.frame(width: 1) }
                    .transition(.opacity)
            }
        }
    }
}

/// How something stands, and the next step: the first thing on a page that has one.
struct StateCard<Actions: View>: View {
    enum Sign: Equatable { case mark(Mark), busy, none }
    @Environment(\.paint) private var paint
    let title: String
    var text: String?
    var sign = Sign.none
    /// How far it is, if that is known.
    var done: Double?
    /// It asks for attention.
    var lit = false
    @ViewBuilder let actions: Actions

    var body: some View {
        VStack(alignment: .leading, spacing: 14) {
            ViewThatFits(in: .horizontal) {
                HStack(alignment: .center, spacing: 16) {
                    head.frame(minWidth: 260, maxWidth: .infinity, alignment: .leading)
                    HStack(spacing: 10) { actions }.fixedSize()
                }
                VStack(alignment: .leading, spacing: 12) {
                    head.frame(maxWidth: .infinity, alignment: .leading)
                    Flow(gap: 10) { actions }
                }
            }
            if let done { Bar(done: done) }
        }
        .padding(16).frame(maxWidth: .infinity, alignment: .leading)
        .background(paint.shade).framed(lit ? paint.path : paint.line)
    }

    private var head: some View {
        HStack(alignment: .center, spacing: 14) {
            switch sign {
            case .mark(let mark): MarkView(mark)
            case .busy: Spinner()
            case .none: EmptyView()
            }
            VStack(alignment: .leading, spacing: 4) {
                HStack(spacing: 10) {
                    Text(verbatim: title).font(Face.lead).foregroundStyle(paint.ink)
                    if let done { Text(done, format: .percent.precision(.fractionLength(0))).font(Face.text).monospacedDigit().foregroundStyle(paint.soft).accessibilityHidden(true) }
                }
                if let text { Text(verbatim: text).font(Face.text).foregroundStyle(paint.soft).lineSpacing(2) }
            }
            .fixedSize(horizontal: false, vertical: true)
        }
        .accessibilityElement(children: .combine)
    }
}

extension StateCard where Actions == EmptyView {
    init(title: String, text: String? = nil, sign: Sign = .none, done: Double? = nil, lit: Bool = false) {
        self.init(title: title, text: text, sign: sign, done: done, lit: lit) { EmptyView() }
    }
}

/// Numbered parts beside a line, as in the picture of how Mast works.
struct Step<Content: View>: View {
    @Environment(\.paint) private var paint
    let number: Int
    let title: String
    let text: String
    var mark: Mark
    var last = false
    @ViewBuilder let content: Content
    var body: some View {
        HStack(alignment: .top, spacing: 20) {
            ZStack {
                Circle().fill(mark == .full ? paint.path : .clear)
                Circle().strokeBorder(paint.path, lineWidth: 1.5)
                if mark == .full {
                    Path { p in p.move(to: CGPoint(x: 9, y: 14.5)); p.addLine(to: CGPoint(x: 12.5, y: 18)); p.addLine(to: CGPoint(x: 19, y: 10.5)) }.stroke(paint.paper, lineWidth: 1.5)
                        .neverMirrored()
                } else {
                    Text(verbatim: "\(number)").font(Face.title).foregroundStyle(paint.path)
                }
            }
            .frame(width: 28, height: 28)
            .accessibilityHidden(true)
            VStack(alignment: .leading, spacing: 12) {
                VStack(alignment: .leading, spacing: 4) {
                    Text(verbatim: title).font(Face.part).foregroundStyle(paint.ink).accessibilityAddTraits(.isHeader)
                    Text(verbatim: text).font(Face.text).foregroundStyle(paint.soft).lineSpacing(2).fixedSize(horizontal: false, vertical: true)
                }
                content
            }
            .padding(.top, 4)
            .padding(.bottom, last ? 0 : 28)
            .frame(maxWidth: .infinity, alignment: .leading)
        }
        // Down to the next number, however high the part is.
        .background(alignment: .topLeading) {
            if !last { paint.path.frame(width: 1.5).padding(.top, 28).padding(.leading, 13.25) }
        }
    }
}

/// A note with a line at its side.
struct Note: View {
    @Environment(\.paint) private var paint
    let title: String
    var text: String?
    var body: some View {
        Words(title: title, text: text)
            .padding(.leading, 14).padding(.vertical, 2)
            .frame(maxWidth: .infinity, alignment: .leading)
            .overlay(alignment: .leading) { paint.path.frame(width: 1.5) }
    }
}

struct Field: View {
    @Environment(\.paint) private var paint
    let title: String
    @Binding var text: String
    /// Command-F goes to it.
    var finds = false
    @FocusState private var focused: Bool
    var body: some View {
        TextField("", text: $text)
            .textFieldStyle(.plain).font(Face.text).foregroundStyle(paint.ink).focused($focused).focusEffectDisabled()
            // AppKit's own prompt stays at the left in languages that go from right to left.
            .overlay(alignment: .leading) {
                if text.isEmpty { Text(verbatim: title).font(Face.text).foregroundStyle(paint.soft).allowsHitTesting(false).accessibilityHidden(true) }
            }
            .padding(.horizontal, 10).padding(.vertical, 7)
            .framed(focused ? paint.path : paint.line, width: focused ? 1.5 : 1)
            .background { if finds { Button("") { focused = true }.keyboardShortcut("f").opacity(0).accessibilityHidden(true) } }
            .onKeyPress(.escape) { guard finds, !text.isEmpty else { return .ignored }; text = ""; return .handled }
            .accessibilityLabel(Text(verbatim: title))
    }
}

/// How far something is, as the drawings' bars.
struct Bar: View {
    @Environment(\.paint) private var paint
    @Environment(\.accessibilityReduceMotion) private var still
    let done: Double
    var body: some View {
        GeometryReader { room in paint.path.frame(width: room.size.width * min(max(done, 0), 1)).animation(still ? nil : .linear(duration: 0.2), value: done) }
            .frame(height: 8).framed(paint.path)
            .accessibilityElement().accessibilityValue(Text(done, format: .percent.precision(.fractionLength(0))))
    }
}
