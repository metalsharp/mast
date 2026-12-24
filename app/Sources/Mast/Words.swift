// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only

import Foundation

/// The app's texts in one language. Only the language in use is in memory.
@MainActor
enum Language {
    /// Each with its own name for itself.
    static let all: [(id: String, name: String)] = [
        ("en", "English"), ("de", "Deutsch"), ("es", "Español"), ("fr", "Français"), ("it", "Italiano"), ("pt-BR", "Português (Brasil)"),
        ("ru", "Русский"), ("ar", "العربية"), ("zh-Hans", "简体中文"), ("zh-Hant", "繁體中文"), ("ja", "日本語"), ("ko", "한국어"),
    ]
    private static var words: [String: String] = [:]
    private(set) static var id = "en"
    static var locale: Locale { Locale(identifier: id) }
    static var isRightToLeft: Bool { id == "ar" }

    /// The person's own choice, or the first of the Mac's languages that the app has.
    static func use(_ chosen: String?) {
        let ids = all.map(\.id)
        let wanted = chosen.flatMap { ids.contains($0) ? $0 : nil }
        // Asked for by way of the global domain: the app's own AppleLanguages has the last choice in it.
        let macs = UserDefaults.standard.persistentDomain(forName: UserDefaults.globalDomain)?["AppleLanguages"] as? [String] ?? Locale.preferredLanguages
        id = wanted ?? Bundle.preferredLocalizations(from: ids, forPreferences: macs).first ?? "en"
        let file = Bundle.main.url(forResource: "Localizable", withExtension: "strings", subdirectory: nil, localization: id)
        words = file.flatMap { NSDictionary(contentsOf: $0) as? [String: String] } ?? [:]
        // The menus and panels that are macOS's own follow at the next start.
        if let wanted { UserDefaults.standard.set([wanted], forKey: "AppleLanguages") } else { UserDefaults.standard.removeObject(forKey: "AppleLanguages") }
    }

    static func text(_ key: String, _ values: [String]) -> String {
        var text = words[key] ?? key
        for (i, value) in values.enumerated() {
            // A name in the other direction stays together, and doesn't turn the words around it.
            text = text.replacingOccurrences(of: "{\(i)}", with: isRightToLeft ? "\u{2068}\(value)\u{2069}" : value)
        }
        // A sentence that begins with a name such as D3DMetal still goes from right to left.
        return isRightToLeft ? "\u{200F}" + text : text
    }
}

/// A text of the app's by its name, with {0}, {1} … replaced.
@MainActor func L(_ key: String, _ values: String...) -> String { Language.text(key, values) }

extension Int64 {
    @MainActor var asSize: String { formatted(ByteCountFormatStyle(style: .file, spellsOutZero: false, locale: Language.locale)) }
}
extension Int {
    @MainActor var asNumber: String { formatted(IntegerFormatStyle<Int>(locale: Language.locale)) }
}
