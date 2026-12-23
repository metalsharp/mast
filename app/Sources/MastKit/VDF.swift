// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only

import Foundation

/// Steam's text files, `libraryfolders.vdf` and `appmanifest_*.acf`: a name and then a value or a block in braces.
public struct VDF: Sendable {
    public indirect enum Value: Sendable, Equatable {
        case text(String)
        case block([(name: String, value: Value)])

        public static func == (a: Value, b: Value) -> Bool {
            switch (a, b) {
            case (.text(let x), .text(let y)): x == y
            case (.block(let x), .block(let y)): x.count == y.count && zip(x, y).allSatisfy { $0.name == $1.name && $0.value == $1.value }
            default: false
            }
        }

        /// The first entry of this name. Steam doesn't tell capital letters from small ones.
        public subscript(_ name: String) -> Value? { entries.first { $0.name.caseInsensitiveCompare(name) == .orderedSame }?.value }
        public var string: String? { if case .text(let s) = self { s } else { nil } }
        public var entries: [(name: String, value: Value)] { if case .block(let e) = self { e } else { [] } }
    }

    public enum Problem: Error, Equatable { case unfinished, unexpected, tooDeep }

    /// The whole file as a block. A half-written file is an error, not half a list.
    public static func parse(_ text: String) throws -> Value {
        var reader = Reader(bytes: Array(text.utf8))
        return try reader.block(depth: 0)
    }

    public static func read(_ url: URL, limit: Int = 4 << 20) -> Value? {
        guard let data = Files.data(url, limit: limit) else { return nil }
        return try? parse(String(decoding: data, as: UTF8.self))
    }

    private enum Token { case text(String), open, close, end }

    private struct Reader {
        let bytes: [UInt8]
        var at = 0

        mutating func block(depth: Int) throws -> Value {
            guard depth < 32 else { throw Problem.tooDeep }
            var entries: [(name: String, value: Value)] = []
            while true {
                switch try next() {
                case .end:
                    if depth > 0 { throw Problem.unfinished }
                    return .block(entries)
                case .close:
                    if depth == 0 { throw Problem.unexpected }
                    return .block(entries)
                case .open: throw Problem.unexpected
                case .text(let name):
                    switch try next() {
                    case .text(let value): entries.append((name, .text(value)))
                    case .open: entries.append((name, try block(depth: depth + 1)))
                    case .close: throw Problem.unexpected
                    case .end: throw Problem.unfinished
                    }
                }
            }
        }

        mutating func next() throws -> Token {
            while at < bytes.count {
                let c = bytes[at]
                if c == 0x20 || (c >= 9 && c <= 13) || c == 0xEF || c == 0xBB || c == 0xBF { at += 1; continue }
                if c == 0x2F, at + 1 < bytes.count, bytes[at + 1] == 0x2F {   // a comment
                    while at < bytes.count, bytes[at] != 10 { at += 1 }
                    continue
                }
                if c == 0x5B {   // a condition such as [$WIN32], which says nothing here
                    while at < bytes.count, bytes[at] != 0x5D, bytes[at] != 10 { at += 1 }
                    at += 1
                    continue
                }
                break
            }
            guard at < bytes.count else { return .end }
            if bytes[at] == 0x7B { at += 1; return .open }
            if bytes[at] == 0x7D { at += 1; return .close }
            var text: [UInt8] = []
            if bytes[at] == 0x22 {
                at += 1
                while true {
                    guard at < bytes.count else { throw Problem.unfinished }
                    let c = bytes[at]
                    at += 1
                    if c == 0x22 { break }
                    if c == 0x5C, at < bytes.count {
                        let e = bytes[at]
                        at += 1
                        text.append(e == 0x6E ? 10 : e == 0x74 ? 9 : e)
                        continue
                    }
                    text.append(c)
                }
            } else {
                while at < bytes.count, bytes[at] > 0x20, bytes[at] != 0x22, bytes[at] != 0x7B, bytes[at] != 0x7D { text.append(bytes[at]); at += 1 }
            }
            return .text(String(decoding: text, as: UTF8.self))
        }
    }
}
