// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only

import SwiftUI

/// Mast's icon as a line drawing: its square, the strands that hold it, and the M of two parts. In the icon's own 1024 units.
enum Emblem {
    struct Square: Shape {
        func path(in r: CGRect) -> Path { Path(roundedRect: CGRect(x: 292, y: 296, width: 436, height: 432), cornerRadius: 98, style: .continuous).fitted(r) }
    }
    /// The M's part that is in front, and the one behind.
    struct Front: Shape {
        func path(in r: CGRect) -> Path {
            Path { p in
                p.move(to: CGPoint(x: 434, y: 438))
                p.addQuadCurve(to: CGPoint(x: 466, y: 436), control: CGPoint(x: 449, y: 416))
                p.addLine(to: CGPoint(x: 598, y: 588))
                p.addLine(to: CGPoint(x: 536, y: 550))
                p.addQuadCurve(to: CGPoint(x: 484, y: 550), control: CGPoint(x: 510, y: 536))
                p.addLine(to: CGPoint(x: 418, y: 590))
                p.addQuadCurve(to: CGPoint(x: 384, y: 562), control: CGPoint(x: 376, y: 604))
                p.closeSubpath()
            }.fitted(r)
        }
    }
    struct Back: Shape {
        func path(in r: CGRect) -> Path {
            Path { p in
                p.move(to: CGPoint(x: 511, y: 487))
                p.addLine(to: CGPoint(x: 555, y: 435))
                p.addQuadCurve(to: CGPoint(x: 586, y: 438), control: CGPoint(x: 571, y: 416))
                p.addLine(to: CGPoint(x: 636, y: 562))
                p.addQuadCurve(to: CGPoint(x: 598, y: 588), control: CGPoint(x: 644, y: 606))
                p.closeSubpath()
            }.fitted(r)
        }
    }
    /// One of the strands, from its far end to the square.
    struct Strand: Shape {
        let number: Int
        static let count = 7
        func path(in r: CGRect) -> Path {
            func at(_ x: Double, _ y: Double) -> CGPoint { CGPoint(x: x, y: y) }
            return Path { p in
                switch number {
                case 0:
                    p.move(to: at(10, 1020)); p.addCurve(to: at(108, 780), control1: at(30, 930), control2: at(132, 890))
                    p.addCurve(to: at(130, 590), control1: at(66, 720), control2: at(50, 670)); p.addCurve(to: at(296, 372), control1: at(210, 520), control2: at(262, 440))
                case 1:
                    p.move(to: at(50, 1020)); p.addCurve(to: at(108, 770), control1: at(200, 940), control2: at(180, 870)); p.addCurve(to: at(292, 420), control1: at(96, 640), control2: at(236, 530))
                case 2:
                    p.move(to: at(312, 1020)); p.addCurve(to: at(196, 720), control1: at(336, 900), control2: at(206, 830)); p.addCurve(to: at(292, 466), control1: at(192, 640), control2: at(268, 560))
                case 3:
                    p.move(to: at(560, 1020)); p.addCurve(to: at(236, 810), control1: at(470, 900), control2: at(330, 890))
                case 4:
                    p.move(to: at(860, 1020)); p.addCurve(to: at(270, 730), control1: at(640, 900), control2: at(350, 850)); p.addCurve(to: at(292, 512), control1: at(238, 670), control2: at(270, 590))
                case 5:
                    p.move(to: at(1020, 956)); p.addCurve(to: at(400, 742), control1: at(820, 890), control2: at(560, 800)); p.addCurve(to: at(292, 600), control1: at(330, 726), control2: at(290, 680))
                default:
                    p.move(to: at(1020, 822)); p.addLine(to: at(727, 342))
                }
            }.fitted(r)
        }
    }
}

private extension Path {
    func fitted(_ r: CGRect) -> Path {
        let scale = min(r.width, r.height) / 1024
        return applying(CGAffineTransform(translationX: r.midX - 512 * scale, y: r.midY - 512 * scale).scaledBy(x: scale, y: scale))
    }
}

/// The square with the M, small, for the sidebar.
struct SmallMark: View {
    @Environment(\.paint) private var paint
    var size: CGFloat = 26
    var body: some View {
        ZStack {
            Emblem.Square().stroke(paint.ink, lineWidth: 1.2)
            Emblem.Back().fill(paint.ink)
            Emblem.Front().fill(paint.path)
        }
        .frame(width: size * 1024 / 440, height: size * 1024 / 440)
        .frame(width: size, height: size)
        .neverMirrored()
        .accessibilityHidden(true)
    }
}

/// What the app starts with: the strands come in, close to the square, and the M stands in it. It is there for as long as that takes to
/// draw, under a second, and longer only while a new version is put in place, which it says. A click or a key ends it. With Reduce
/// Motion the finished drawing is shown, and goes as soon as the app is ready.
struct Opening: View {
    @Environment(\.paint) private var paint
    @Environment(\.accessibilityReduceMotion) private var still
    /// What is being waited for. Without it nothing is.
    let text: String?
    /// The first page has all that it shows.
    let ready: Bool
    let done: () -> Void
    @Held private var strands: CGFloat = 0
    @Held private var square: CGFloat = 0
    @Held private var letter: CGFloat = 0
    @Held private var filled: Double = 0
    @Held private var drawn = false
    @FocusState private var focused: Bool

    var body: some View {
        ZStack {
            paint.paper
            VStack(spacing: 4) {
                ZStack {
                    ForEach(0..<Emblem.Strand.count, id: \.self) { n in
                        Emblem.Strand(number: n).trim(from: 0, to: strands).stroke(paint.line, style: StrokeStyle(lineWidth: 1.5, lineCap: .round))
                    }
                    Emblem.Square().fill(paint.paper).opacity(filled)
                    Emblem.Square().trim(from: 0, to: square).stroke(paint.ink, style: StrokeStyle(lineWidth: 2, lineCap: .round))
                    Emblem.Back().fill(paint.ink).opacity(filled)
                    Emblem.Front().fill(paint.path).opacity(filled)
                    Emblem.Back().trim(from: 0, to: letter).stroke(paint.ink, lineWidth: 1.5)
                    Emblem.Front().trim(from: 0, to: letter).stroke(paint.path, lineWidth: 1.5)
                }
                .frame(width: 300, height: 300)
                .neverMirrored()
                Text(verbatim: "Mast").font(.system(size: 30, weight: .semibold)).foregroundStyle(paint.ink).opacity(filled)
                ZStack { if let text { Loading(text: text) } }.frame(height: 34)
            }
        }
        .ignoresSafeArea()
        .contentShape(Rectangle())
        .onTapGesture(perform: end)
        .focusable().focused($focused).focusEffectDisabled()
        .onKeyPress { _ in end(); return .handled }
        .accessibilityElement(children: .ignore)
        .accessibilityLabel(Text(verbatim: text ?? "Mast"))
        .onAppear { focused = true }
        .task {
            if still || text != nil { (strands, square, letter, filled, drawn) = (1, 1, 1, 1, true) } else {
                withAnimation(.easeOut(duration: 0.45)) { strands = 1 }
                withAnimation(.easeInOut(duration: 0.4).delay(0.2)) { square = 1 }
                withAnimation(.easeInOut(duration: 0.3).delay(0.4)) { letter = 1 }
                withAnimation(.easeOut(duration: 0.25).delay(0.6)) { filled = 1 }
                try? await Task.sleep(for: .milliseconds(900))
                drawn = true
            }
            if ready { return end() }
            // A drive that is slow to answer is waited for on the page itself, which has placeholders for that.
            try? await Task.sleep(for: .milliseconds(500))
            end()
        }
        .onChange(of: ready) { if ready, drawn { end() } }
        .onChange(of: text) { if text == nil { end() } }
    }

    private func end() { if text == nil { done() } }
}

/// A mark that runs along the edge of a square. With Reduce Motion it fades instead.
struct Spinner: View {
    @Environment(\.paint) private var paint
    @Environment(\.accessibilityReduceMotion) private var still
    var size: CGFloat = 16
    @Held private var turn = false
    var body: some View {
        ZStack {
            Rectangle().stroke(paint.line, lineWidth: 1)
            Runner(at: turn && !still ? 1 : 0).stroke(paint.path, lineWidth: 2).opacity(still && turn ? 0.35 : 1)
        }
        .frame(width: size, height: size)
        .accessibilityHidden(true)
        .onAppear { withAnimation(still ? .easeInOut(duration: 1.2).repeatForever() : .linear(duration: 1.2).repeatForever(autoreverses: false)) { turn = true } }
    }

    /// A quarter of the square's edge, `at` being how far around it is.
    struct Runner: Shape {
        var at: CGFloat
        var animatableData: CGFloat { get { at } set { at = newValue } }
        func path(in rect: CGRect) -> Path {
            let edge = Path(rect), begin = at.truncatingRemainder(dividingBy: 1), end = begin + 0.25
            var path = edge.trimmedPath(from: begin, to: min(end, 1))
            if end > 1 { path.addPath(edge.trimmedPath(from: 0, to: end - 1)) }
            return path
        }
    }
}

/// Something goes on. It is only there while it does.
struct Loading: View {
    @Environment(\.paint) private var paint
    let text: String
    var body: some View {
        HStack(spacing: 12) {
            Spinner()
            Text(verbatim: text).font(Face.text).foregroundStyle(paint.soft)
        }
        .padding(.vertical, 4)
        .accessibilityElement(children: .combine)
    }
}

/// Games that are being looked for, as empty frames in the places that they will have.
struct Ghosts: View {
    @Environment(\.paint) private var paint
    @Environment(\.accessibilityReduceMotion) private var still
    var grid = false
    @Held private var shown = 0.4
    var body: some View {
        Group {
            if grid {
                LazyVGrid(columns: GameTile.columns, alignment: .leading, spacing: 16) {
                    ForEach(0..<8, id: \.self) { n in
                        VStack(alignment: .leading, spacing: 9) {
                            Rectangle().fill(paint.shade).framed(paint.line).frame(width: 132, height: 198).frame(maxWidth: .infinity)
                            bar(n)
                            Rectangle().strokeBorder(paint.line).frame(height: 32)
                        }
                        .padding(12).framed(paint.line)
                    }
                }
            } else {
                Table {
                    ForEach(0..<6, id: \.self) { n in
                        HStack(spacing: 12) {
                            Rectangle().fill(paint.shade).framed(paint.line).frame(width: 32, height: 48)
                            bar(n)
                            Spacer()
                            Rectangle().strokeBorder(paint.line).frame(width: 118, height: 32)
                        }
                        .padding(.horizontal, 14).padding(.vertical, 8)
                    }
                }
            }
        }
        .opacity(shown)
        .accessibilityHidden(true)
        .onAppear { if !still { withAnimation(.easeInOut(duration: 0.9).repeatForever()) { shown = 0.9 } } }
    }
    private func bar(_ n: Int) -> some View { Rectangle().fill(paint.line).frame(width: CGFloat(70 + 34 * (n * 7 % 4) / (grid ? 2 : 1)), height: 8) }
}

/// The sidebar's drawings, each in 16 by 16.
struct Glyph: Shape {
    let section: Section
    func path(in r: CGRect) -> Path {
        Path { p in
            func line(_ x: Double, _ y: Double, _ x2: Double, _ y2: Double) { p.move(to: CGPoint(x: x, y: y)); p.addLine(to: CGPoint(x: x2, y: y2)) }
            func box(_ x: Double, _ y: Double, _ w: Double, _ h: Double) { p.addRect(CGRect(x: x, y: y, width: w, height: h)) }
            func ring(_ x: Double, _ y: Double, _ r: Double) { p.addEllipse(in: CGRect(x: x - r, y: y - r, width: 2 * r, height: 2 * r)) }
            switch section {
            case .games: box(1.5, 1.5, 5.5, 5.5); box(9, 1.5, 5.5, 5.5); box(1.5, 9, 5.5, 5.5); box(9, 9, 5.5, 5.5)
            case .graphics: box(1.5, 1.5, 13, 13); p.move(to: CGPoint(x: 8, y: 4.5)); p.addLine(to: CGPoint(x: 11.8, y: 11)); p.addLine(to: CGPoint(x: 4.2, y: 11)); p.closeSubpath()
            case .engines: box(1.5, 5, 9.5, 9.5); line(5, 5, 5, 1.5); line(5, 1.5, 14.5, 1.5); line(14.5, 1.5, 14.5, 11); line(14.5, 11, 11, 11)
            case .toolkit: line(8, 1.5, 8, 10); line(4.5, 6.8, 8, 10.2); line(11.5, 6.8, 8, 10.2); line(1.5, 10.5, 1.5, 14.5); line(1.5, 14.5, 14.5, 14.5); line(14.5, 14.5, 14.5, 10.5)
            case .vr:
                box(1.5, 4, 13, 8); line(1.5, 6, 0, 6); line(14.5, 6, 16, 6)
                p.move(to: CGPoint(x: 5.5, y: 12)); p.addLine(to: CGPoint(x: 8, y: 9)); p.addLine(to: CGPoint(x: 10.5, y: 12))
            case .updates: box(1.5, 1.5, 13, 13); line(8, 11.8, 8, 4.4); line(4.8, 7.4, 8, 4.2); line(11.2, 7.4, 8, 4.2)
            case .storage: box(1.5, 1.5, 13, 5); box(1.5, 9.5, 13, 5); line(4, 4, 6.5, 4); line(4, 12, 6.5, 12)
            case .settings: line(1.5, 4, 8, 4); ring(10, 4, 2); line(12, 4, 14.5, 4); line(1.5, 12, 4, 12); ring(6, 12, 2); line(8, 12, 14.5, 12)
            }
        }.offsetBy(dx: r.minX, dy: r.minY)
    }
}
