// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only

import Foundation
@testable import Mast
import MastKit
import Testing

@Suite("The interface's texts and colours")
@MainActor
struct InterfaceTests {
    static let app = URL(filePath: #filePath).deletingLastPathComponent().deletingLastPathComponent().deletingLastPathComponent()

    static func words(_ language: String, _ file: String = "Localizable") throws -> [String: String] {
        let url = app.appending(path: "Resources/\(language).lproj/\(file).strings")
        return try #require(NSDictionary(contentsOf: url) as? [String: String], "no texts for \(language)")
    }
    static func places(_ text: String) -> [String] { text.matches(of: /\{\d\}/).map { String($0.output) }.sorted() }
    static func sources() throws -> String {
        let folder = app.appending(path: "Sources/Mast")
        return try FileManager.default.contentsOfDirectory(at: folder, includingPropertiesForKeys: nil)
            .filter { $0.pathExtension == "swift" }.map { try String(contentsOf: $0, encoding: .utf8) }.joined(separator: "\n")
    }

    @Test("Each language has every text, with the same places for names and numbers")
    func complete() throws {
        let english = try Self.words("en"), info = try Self.words("en", "InfoPlist")
        #expect(Language.all.count >= 10)
        for (language, _) in Language.all {
            let words = try Self.words(language)
            #expect(Set(words.keys) == Set(english.keys), "\(language)")
            for (key, text) in english {
                let other = words[key] ?? ""
                #expect(!other.trimmingCharacters(in: .whitespaces).isEmpty, "\(language): \(key)")
                #expect(Self.places(other) == Self.places(text), "\(language): \(key)")
            }
            #expect(Set(try Self.words(language, "InfoPlist").keys) == Set(info.keys), "\(language)")
        }
        // And there is no folder that the app doesn't offer.
        let folders = try FileManager.default.contentsOfDirectory(atPath: Self.app.appending(path: "Resources").path).filter { $0.hasSuffix(".lproj") }
        #expect(Set(folders) == Set(Language.all.map { $0.id + ".lproj" }))
    }

    @Test("No sentence was left in English")
    func translated() throws {
        let english = try Self.words("en")
        for (language, _) in Language.all where language != "en" {
            let words = try Self.words(language)
            // Names such as D3DMetal and short words may be the same, sentences not.
            let same = english.filter { $0.value.split(separator: " ").count > 3 && words[$0.key] == $0.value }.keys
            #expect(same.isEmpty, "\(language): \(same.sorted())")
        }
    }

    @Test("Every text that the sources ask for exists, and every text is asked for")
    func used() throws {
        let sources = try Self.sources(), english = try Self.words("en")
        for match in sources.matches(of: /\bL\("([^"\\]+)"/) { #expect(english[String(match.1)] != nil, "\(match.1)") }
        // Some names are put together, as L("theme.\(theme.rawValue)").
        let made = sources.matches(of: /\bL\("([a-z.]+)\\\([^)]*\)([a-z.]*)"/).map { (String($0.1), String($0.2)) }
        let unused = english.keys.filter { key in
            !sources.contains("\"\(key)\"") && !made.contains { key.hasPrefix($0.0) && key.hasSuffix($0.1) }
        }
        #expect(unused.isEmpty, "nothing shows \(unused.sorted())")
        for theme in Preferences.Theme.allCases { #expect(english["theme.\(theme.rawValue)"] != nil) }
        for kind in ShaderCaches.Kind.allCases { #expect(english["cache.\(kind.rawValue).text"] != nil) }
        for section in Section.allCases { #expect(english["section.\(section.rawValue)"] != nil) }
        for group in GamePage.Group.allCases { #expect(english["group.\(group.rawValue).text"] != nil) }
        for build in [Build.arm64, .x86_64] { #expect(english["updates.build.\(build.rawValue)"] != nil) }
    }

    @Test("Names and numbers go in their places")
    func replaced() {
        #expect(Language.text("{1} and {0}", ["a", "b"]) == "b and a")
    }

    /// WCAG's contrast of two colours.
    static func contrast(_ a: UInt32, _ b: UInt32) -> Double {
        func light(_ hex: UInt32) -> Double {
            let parts = [hex >> 16, hex >> 8, hex].map { part -> Double in
                let value = Double(part & 0xFF) / 255
                return value <= 0.04045 ? value / 12.92 : pow((value + 0.055) / 1.055, 2.4)
            }
            return 0.2126 * parts[0] + 0.7152 * parts[1] + 0.0722 * parts[2]
        }
        let (x, y) = (light(a), light(b))
        return (max(x, y) + 0.05) / (min(x, y) + 0.05)
    }

    @Test("Text can be read in every theme, light and dark", arguments: Preferences.Theme.allCases, [false, true])
    func readable(theme: Preferences.Theme, dark: Bool) {
        let palette = Palette.of(theme, dark: dark)
        for paper in [palette.paper, palette.shade] {
            #expect(Self.contrast(palette.ink, paper) >= 7)
            #expect(Self.contrast(palette.soft, paper) >= 4.5)
            #expect(Self.contrast(palette.path, paper) >= 4.5)
        }
        // The text on a filled button.
        #expect(Self.contrast(palette.paper, palette.path) >= 4.5)
    }
}
