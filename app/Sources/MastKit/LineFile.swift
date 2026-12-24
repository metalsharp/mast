// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only

import Foundation

/// The text files that the app and the core share, see app/CORE.md: a word, a space, and a value to the line's end.
public struct LineFile: Sendable, Equatable {
    public struct Line: Sendable, Equatable {
        public let word: String
        public let value: String
        public init(_ word: String, _ value: String = "") { self.word = word; self.value = value }
    }

    public static let limit = 256 * 1024
    public var lines: [Line]

    public init(_ lines: [Line] = []) { self.lines = lines }

    public init(text: String) {
        lines = text.split(whereSeparator: \.isNewline).compactMap { raw in
            var line = raw
            while let last = line.last, last == " " || last == "\t" { line.removeLast() }
            guard let first = line.first, first != "#" else { return nil }
            guard let space = line.firstIndex(of: " ") else { return Line(String(line)) }
            return Line(String(line[..<space]), String(line[line.index(after: space)...]))
        }
    }

    public init?(contentsOf url: URL) {
        guard let data = Files.data(url, limit: Self.limit), let text = String(data: data, encoding: .utf8) else { return nil }
        self.init(text: text)
    }

    public func first(_ word: String) -> String? { lines.first { $0.word == word }?.value }
    public func all(_ word: String) -> [String] { lines.filter { $0.word == word }.map(\.value) }

    /// Whether a value can stand in a line and come back as it was.
    public static func canHold(_ value: String) -> Bool {
        !value.contains(where: \.isNewline) && value.last != " " && value.last != "\t" && !value.contains("\0")
    }

    public var text: String {
        lines.map { $0.value.isEmpty ? $0.word : "\($0.word) \($0.value)" }.joined(separator: "\n") + "\n"
    }
}
