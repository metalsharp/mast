// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only

import Foundation

/// A key of a Windows registry with its texts and numbers, as far as the app reads one: to know which games are installed, and whether
/// Steam is signed in. Nothing is ever written.
public struct RegistryKey: Sendable, Equatable {
    public let path: String
    public var values: [String: String] = [:]
    /// Windows tells no small letters from capitals.
    public subscript(_ name: String) -> String? { values.first { $0.key.caseInsensitiveCompare(name) == .orderedSame }?.value }
}

public enum Registry {
    /// Mast's own, `.mast.registry`: a log of changes, as `runtime/src/registry.rt` in the core has it. The last one counts.
    public static func hive(_ url: URL, limit: Int = 64 << 20, wanted: (String) -> Bool) -> [RegistryKey] {
        guard let data = Files.data(url, limit: limit) else { return [] }
        return hive(data, wanted: wanted)
    }

    static func hive(_ data: Data, wanted: (String) -> Bool) -> [RegistryKey] {
        var keys: [String: RegistryKey] = [:]
        walk(data) { record in
            guard wanted(record.path) else { return }
            let id = record.path.lowercased()
            func forget(_ name: String) {
                let kept = keys[id]?.values.filter { $0.key.caseInsensitiveCompare(name) != .orderedSame }
                keys[id]?.values = kept ?? [:]
            }
            switch record.kind {
            case 1: if keys[id] == nil { keys[id] = RegistryKey(path: record.path) }
            case 2:
                if keys[id] == nil { keys[id] = RegistryKey(path: record.path) }
                forget(record.name)
                if let text = record.text { keys[id]?.values[record.name] = text }
            case 3: forget(record.name)
            default: keys = keys.filter { $0.key != id && !$0.key.hasPrefix(id + "\\") }
            }
        }
        return keys.values.sorted { $0.path < $1.path }
    }

    struct Record {
        let kind: UInt32, path: String, name: String, type: UInt32, time: UInt64, data: Data
        var text: String? {
            switch type {
            case 1, 2: String(decoding: data.units, as: UTF16.self).split(separator: "\0", omittingEmptySubsequences: false).first.map(String.init)
            case 4: data.count >= 4 ? String(data.number(0)) : nil
            default: nil
            }
        }
    }

    static func walk(_ whole: Data, _ each: (Record) -> Void) {
        let data = Data(whole)
        guard data.count >= 16, data.prefix(8).elementsEqual("MASTHIVE".utf8), data.number(8) == 1 else { return }
        var at = 16
        while at + 40 <= data.count {
            let size = Int(data.number(at)), kind = data.number(at + 8)
            let path = 2 * Int(data.number(at + 12)), name = 2 * Int(data.number(at + 16)), length = Int(data.number(at + 24))
            // A part of a record can be left from a program that was stopped. The next whole one counts again.
            guard size >= 40, size % 8 == 0, size <= data.count - at, (1...4).contains(kind), (40 + path + name + length + 7) / 8 * 8 == size,
                  crc(data[(at + 8)..<(at + size)]) == data.number(at + 4) else { at += 1; continue }
            let start = at + 40
            each(Record(kind: kind, path: String(decoding: data[start..<(start + path)].units, as: UTF16.self),
                        name: String(decoding: data[(start + path)..<(start + path + name)].units, as: UTF16.self),
                        type: data.number(at + 20), time: UInt64(data.number(at + 32)) | UInt64(data.number(at + 36)) << 32,
                        data: Data(data[(start + path + name)..<(start + path + name + length)])))
            at += size
        }
    }

    private static let table: [UInt32] = (0..<256).map { n in (0..<8).reduce(UInt32(n)) { c, _ in c & 1 == 1 ? 0xEDB88320 ^ (c >> 1) : c >> 1 } }
    static func crc(_ data: Data) -> UInt32 { ~data.reduce(~0) { table[Int(($0 ^ UInt32($1)) & 0xFF)] ^ ($0 >> 8) } }

    /// The text form that Wine's prefixes have, `system.reg`: a key in brackets with doubled backslashes, then `"name"=value`.
    public static func text(_ url: URL, limit: Int = 128 << 20, wanted: (String) -> Bool) -> [RegistryKey] {
        guard let data = Files.data(url, limit: limit) else { return [] }
        var keys: [RegistryKey] = [], open = false
        for line in data.split(separator: 10) {
            if line.first == 0x5B {
                guard let end = line.lastIndex(of: 0x5D) else { open = false; continue }
                let path = plain(line[(line.startIndex + 1)..<end])
                open = wanted(path)
                if open { keys.append(RegistryKey(path: path)) }
            } else if open, line.first == 0x22 {
                guard let (name, rest) = quoted(line) else { continue }
                guard rest.first == 0x3D else { continue }
                let value = rest.dropFirst()
                if value.first == 0x22 { keys[keys.count - 1].values[name] = quoted(value)?.text }
                if value.starts(with: "dword:".utf8), let number = UInt32(String(decoding: value.dropFirst(6).prefix(8), as: UTF8.self), radix: 16) {
                    keys[keys.count - 1].values[name] = String(number)
                }
            }
        }
        return keys
    }

    /// A text in quotes and what comes after it.
    private static func quoted(_ line: Data) -> (text: String, rest: Data)? {
        var at = line.startIndex + 1
        while at < line.endIndex, line[at] != 0x22 { at += line[at] == 0x5C ? 2 : 1 }
        guard at < line.endIndex else { return nil }
        return (plain(line[(line.startIndex + 1)..<at]), line[(at + 1)...])
    }

    /// Without the escapes: `\\`, `\"` and `\x4e2d`, a UTF-16 unit.
    private static func plain(_ text: Data) -> String {
        guard text.contains(0x5C) else { return String(decoding: text, as: UTF8.self) }
        var units: [UInt16] = [], rest = String(decoding: text, as: UTF8.self)[...]
        while let c = rest.popFirst() {
            guard c == "\\", let next = rest.popFirst() else { units += Array(String(c).utf16); continue }
            let digits = rest.prefix(4).prefix { $0.isHexDigit }
            if next == "x", let unit = UInt16(digits, radix: 16) {
                units.append(unit)
                rest = rest.dropFirst(digits.count)
            } else { units += Array((next == "0" ? "" : String(next)).utf16) }
        }
        return String(decoding: units, as: UTF16.self)
    }
}

private extension Data {
    func number(_ at: Int) -> UInt32 { (0..<4).reduce(0) { $0 | UInt32(self[startIndex + at + $1]) << (8 * UInt32($1)) } }
    var units: [UInt16] { stride(from: startIndex, to: endIndex - 1, by: 2).map { UInt16(self[$0]) | UInt16(self[$0 + 1]) << 8 } }
}
