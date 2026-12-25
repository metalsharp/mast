// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only

import MastKit
import SwiftUI

/// The colours of a theme, by the names that tools/drawing_kit.py has for them: ink for titles and text, soft for the rest of the
/// text, line for frames, path for what leads on. Paper is what they are drawn on, and shade a second paper.
struct Palette: Equatable, Sendable {
    let paper, shade, ink, soft, line, path: UInt32

    static func of(_ theme: Preferences.Theme, dark: Bool) -> Palette {
        switch (theme, dark) {
        // The drawings' own colours.
        case (.mast, false): Palette(paper: 0xFFFFFF, shade: 0xF7F7F9, ink: 0x16181D, soft: 0x5B606C, line: 0xA9AEBA, path: 0x1A1FB8)
        case (.mast, true): Palette(paper: 0x0E0F12, shade: 0x15171B, ink: 0xE8EAF0, soft: 0x9BA1AF, line: 0x4D5361, path: 0x8F9BFF)
        case (.blue, false): Palette(paper: 0xF3F9FD, shade: 0xE8F2FA, ink: 0x13222E, soft: 0x4C6375, line: 0x9DBBD0, path: 0x1B6CA8)
        case (.blue, true): Palette(paper: 0x0D141A, shade: 0x131D25, ink: 0xE3EEF6, soft: 0x94AABA, line: 0x40586A, path: 0x8CCBF5)
        case (.red, false): Palette(paper: 0xFDF6F5, shade: 0xF9ECEA, ink: 0x2A1718, soft: 0x755558, line: 0xD3AEAC, path: 0xB03A40)
        case (.red, true): Palette(paper: 0x171011, shade: 0x201718, ink: 0xF6E8E7, soft: 0xBA9D9C, line: 0x634646, path: 0xF59C98)
        }
    }

    static func color(_ hex: UInt32) -> Color {
        Color(.sRGB, red: Double(hex >> 16 & 0xFF) / 255, green: Double(hex >> 8 & 0xFF) / 255, blue: Double(hex & 0xFF) / 255)
    }
}

struct Paint: Equatable, Sendable {
    let palette: Palette
    var paper: Color { Palette.color(palette.paper) }
    var shade: Color { Palette.color(palette.shade) }
    var ink: Color { Palette.color(palette.ink) }
    var soft: Color { Palette.color(palette.soft) }
    var line: Color { Palette.color(palette.line) }
    var path: Color { Palette.color(palette.path) }
}

extension EnvironmentValues {
    var paint: Paint {
        get { self[PaintKey.self] }
        set { self[PaintKey.self] = newValue }
    }
    private struct PaintKey: EnvironmentKey { static let defaultValue = Paint(palette: .of(.mast, dark: false)) }
}

/// The drawings' sizes of text.
enum Face {
    static let page = Font.system(size: 22, weight: .semibold)
    static let lead = Font.system(size: 15, weight: .semibold)
    static let part = Font.system(size: 16, weight: .semibold)
    static let title = Font.system(size: 13, weight: .semibold)
    static let text = Font.system(size: 13)
    static let small = Font.system(size: 12)
    static let mono = Font.system(size: 12, design: .monospaced)
    static let monoTitle = Font.system(size: 13, weight: .semibold, design: .monospaced)
}
