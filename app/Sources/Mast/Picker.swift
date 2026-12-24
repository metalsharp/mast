// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only

import SwiftUI

/// A list to choose from that is open over the page. The window draws it, as macOS's own menus are glass.
struct PickerRequest {
    struct Option: Identifiable {
        let id: String
        let title: String
        var text: String?
        var enabled = true
    }
    let options: [Option]
    let selected: String
    let frame: CGRect
    let choose: (String) -> Void
}

/// The button that opens such a list.
struct PickerButton: View {
    @Environment(\.paint) private var paint
    @Environment(Model.self) private var model
    let label: String
    let options: [PickerRequest.Option]
    let selected: String
    var soft = false
    let choose: (String) -> Void
    @Held private var frame = CGRect.zero

    private var title: String { options.first { $0.id == selected }?.title ?? "" }
    var body: some View {
        Button { model.picker = PickerRequest(options: options, selected: selected, frame: frame, choose: choose) } label: {
            HStack(spacing: 10) {
                Text(verbatim: title).font(Face.text).foregroundStyle(soft ? paint.soft : paint.ink).lineLimit(1).truncationMode(.tail)
                Spacer(minLength: 0)
                Path { p in p.move(to: CGPoint(x: 0, y: 0)); p.addLine(to: CGPoint(x: 4, y: 4)); p.addLine(to: CGPoint(x: 8, y: 0)) }
                    .stroke(paint.path, lineWidth: 1.5).frame(width: 8, height: 4)
            }
            .padding(.horizontal, 10).padding(.vertical, 6)
            .framed(paint.line)
        }
        .buttonStyle(PlainPress())
        .onGeometryChange(for: CGRect.self) { $0.frame(in: .named("window")) } action: { frame = $0 }
        .accessibilityLabel(Text(verbatim: label))
        .accessibilityValue(Text(verbatim: title))
    }
}

struct PickerLayer: View {
    @Environment(\.paint) private var paint
    @Environment(\.layoutDirection) private var direction
    @Environment(Model.self) private var model
    let request: PickerRequest
    @Held private var at: String?
    @Held private var size = CGSize.zero
    @FocusState private var focused: Bool

    var body: some View {
        GeometryReader { window in
            // A button, as a tap gesture gets no clicks below a view that can have the focus.
            Button(action: close) { Color.clear.contentShape(Rectangle()) }.buttonStyle(BarePress()).accessibilityHidden(true)
            ViewThatFits(in: .vertical) {
                list
                ScrollViewReader { reader in
                    ScrollView { list }.onChange(of: at) { if let at { reader.scrollTo(at) } }
                }
            }
            .frame(width: max(request.frame.width, 270))
            .background(paint.paper)
            .framed(paint.ink)
            .onGeometryChange(for: CGSize.self) { $0.size } action: { size = $0 }
            // No higher than the window: a longer list scrolls.
            .frame(height: max(window.size.height - 16, 0), alignment: .top)
            .offset(x: left(window.size), y: top(window.size))
            .opacity(size == .zero ? 0 : 1)
        }
        .focusable().focused($focused).focusEffectDisabled()
        .onAppear { focused = true; at = request.selected }
        .onKeyPress(.escape) { close(); return .handled }
        .onKeyPress(.upArrow) { move(-1); return .handled }
        .onKeyPress(.downArrow) { move(1); return .handled }
        .onKeyPress(.return) { if let option = request.options.first(where: { $0.id == at }) { choose(option) }; return .handled }
    }

    private var list: some View {
        VStack(spacing: 0) {
            ForEach(request.options) { option in
                Button { choose(option) } label: {
                    HStack(alignment: .firstTextBaseline, spacing: 10) {
                        MarkView(option.id == request.selected ? .full : .empty)
                        Words(title: option.title, text: option.text)
                        Spacer(minLength: 0)
                    }
                    .padding(.horizontal, 12).padding(.vertical, 8)
                    .background(option.id == at ? paint.shade : .clear)
                    .opacity(option.enabled ? 1 : 0.45)
                }
                .buttonStyle(PlainPress())
                .disabled(!option.enabled)
                .accessibilityAddTraits(option.id == request.selected ? .isSelected : [])
            }
        }
    }

    /// At the button's far edge, and inside the window. Offsets count from the leading side, frames from the left.
    private func left(_ window: CGSize) -> CGFloat {
        let wide = max(request.frame.width, 270)
        let end = direction == .rightToLeft ? window.width - request.frame.minX : request.frame.maxX
        return min(max(end - wide, 8), max(window.width - wide - 8, 8))
    }
    private func top(_ window: CGSize) -> CGFloat {
        let below = request.frame.maxY + 4
        return below + size.height > window.height - 8 ? max(request.frame.minY - size.height - 4, 8) : below
    }
    private func close() { model.picker = nil }
    private func choose(_ option: PickerRequest.Option) {
        guard option.enabled else { return }
        close()
        if option.id != request.selected { request.choose(option.id) }
    }
    private func move(_ by: Int) {
        let ids = request.options.filter(\.enabled).map(\.id)
        guard !ids.isEmpty else { return }
        let now = at.flatMap { ids.firstIndex(of: $0) } ?? 0
        at = ids[min(max(now + by, 0), ids.count - 1)]
    }
}

/// Short options in one or more lines, all in sight. The chosen one is filled.
struct Chips: View {
    let label: String
    let options: [PickerRequest.Option]
    let selected: String
    let choose: (String) -> Void
    var body: some View {
        Flow(gap: 8) {
            ForEach(options) { option in
                Button { if option.id != selected { choose(option.id) } } label: { Text(verbatim: option.title) }
                    .buttonStyle(ChipLook(chosen: option.id == selected))
                    .disabled(!option.enabled)
                    .accessibilityLabel(Text(verbatim: "\(label): \(option.title)"))
                    .accessibilityAddTraits(option.id == selected ? .isSelected : [])
            }
        }
    }
}

private struct ChipLook: ButtonStyle {
    let chosen: Bool
    func makeBody(configuration: Configuration) -> some View { Look(configuration: configuration, chosen: chosen) }
    private struct Look: View {
        @Environment(\.paint) private var paint
        @Environment(\.isEnabled) private var enabled
        let configuration: Configuration
        let chosen: Bool
        @Held private var over = false
        var body: some View {
            configuration.label
                .font(chosen ? Face.title : Face.text).foregroundStyle(chosen ? paint.paper : over ? paint.path : paint.ink)
                .padding(.horizontal, 11).padding(.vertical, 6)
                .background(chosen ? paint.path : over ? paint.shade : .clear)
                .framed(chosen || over ? paint.path : paint.line)
                .opacity(enabled ? 1 : 0.45)
                .contentShape(Rectangle())
                .onHover { over = $0 }
        }
    }
}

/// A few options side by side, or below each other where there is no room.
struct Cells: View {
    @Environment(\.paint) private var paint
    let options: [PickerRequest.Option]
    let selected: String
    var least: CGFloat = 150
    let choose: (String) -> Void
    var body: some View {
        LazyVGrid(columns: [GridItem(.adaptive(minimum: least), spacing: 12, alignment: .top)], alignment: .leading, spacing: 12) {
            ForEach(options) { option in
                Button { choose(option.id) } label: {
                    HStack(alignment: .firstTextBaseline, spacing: 10) {
                        MarkView(option.id == selected ? .full : .empty)
                        Words(title: option.title, text: option.text)
                        Spacer(minLength: 0)
                    }
                    .padding(12)
                    .frame(maxHeight: .infinity, alignment: .top)
                    .framed(option.id == selected ? paint.path : paint.line, width: option.id == selected ? 1.5 : 1)
                }
                .buttonStyle(PlainPress())
                .accessibilityAddTraits(option.id == selected ? .isSelected : [])
            }
        }
    }
}
