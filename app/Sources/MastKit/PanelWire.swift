// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only

import Foundation

/// The part of MetalVR's protocol that a panel in the home needs. All numbers are little-endian, as both sides are on this Mac.
public enum PanelWire {
    public enum Event: Sendable, Equatable { case move(Float, Float), down(Float, Float), up(Float, Float), leave, scroll(Float, Float, Float, Float), back }
    public struct Failure: Error {}

    static let hello: UInt16 = 1, open: UInt16 = 14, poll: UInt16 = 15
    static let width: UInt32 = 2240, height: UInt32 = 1440, scale: Float = 2

    static func bytes(_ words: [UInt32]) -> Data { words.reduce(into: Data()) { data, word in withUnsafeBytes(of: word.littleEndian) { data.append(contentsOf: $0) } } }
    static func message(_ kind: UInt16, _ payload: Data) -> Data { bytes([0x3152_564D, UInt32(kind), UInt32(payload.count)]) + payload }
    static func helloPayload() -> Data {
        let name = Data("Mast".utf8)
        return bytes([2, UInt32(getpid()), 0]) + name + Data(count: 128 - name.count)
    }
    static func openPayload(_ ids: [UInt32]) -> Data { bytes([width, height, scale.bitPattern, UInt32(ids.count)] + ids) }

    static func word(_ data: Data, _ at: Int) -> UInt32? {
        guard at >= 0, at + 4 <= data.count else { return nil }
        return (0..<4).reduce(0) { $0 | UInt32(data[data.startIndex + at + $1]) << (8 * $1) }
    }

    /// Whether the home is on the headset, and what the controllers did.
    static func events(_ answer: Data) throws -> (seen: Bool, events: [Event]) {
        guard let flags = word(answer, 4), let count = word(answer, 12) else { throw Failure() }
        var events: [Event] = []
        for index in 0..<min(Int(count), 16) {
            let at = 16 + 20 * index
            func number(_ field: Int) throws -> Float {
                guard let value = word(answer, at + field).map(Float.init(bitPattern:)), value.isFinite else { throw Failure() }
                return value
            }
            guard let kind = word(answer, at) else { throw Failure() }
            let (x, y) = (try number(4), try number(8))
            switch kind {
            case 1: events.append(.move(x, y))
            case 2: events.append(.down(x, y))
            case 3: events.append(.up(x, y))
            case 4: events.append(.leave)
            case 5: events.append(.scroll(x, y, try number(12), try number(16)))
            case 6: events.append(.back)
            default: break
            }
        }
        return (flags & 1 != 0, events)
    }

    /// Talks with the server until it is gone. `open` gives the pictures, and `frame` draws after some events.
    public static func talk(port: UInt16 = MetalVR.port, open: () -> [UInt32]?, seen: (Bool) -> Void, frame: ([Event]) -> (image: UInt32, serial: UInt32)) throws {
        let socket = Darwin.socket(AF_INET, SOCK_STREAM, 0)
        guard socket >= 0 else { throw Failure() }
        defer { close(socket) }
        var yes: Int32 = 1, limit = timeval(tv_sec: 5, tv_usec: 0)
        setsockopt(socket, SOL_SOCKET, SO_NOSIGPIPE, &yes, socklen_t(MemoryLayout<Int32>.size))
        setsockopt(socket, IPPROTO_TCP, TCP_NODELAY, &yes, socklen_t(MemoryLayout<Int32>.size))
        setsockopt(socket, SOL_SOCKET, SO_RCVTIMEO, &limit, socklen_t(MemoryLayout<timeval>.size))
        var address = sockaddr_in()
        address.sin_family = sa_family_t(AF_INET)
        address.sin_port = port.bigEndian
        address.sin_addr.s_addr = UInt32(0x7F000001).bigEndian
        guard withUnsafePointer(to: &address, { $0.withMemoryRebound(to: sockaddr.self, capacity: 1) { connect(socket, $0, socklen_t(MemoryLayout<sockaddr_in>.size)) } }) == 0 else { throw Failure() }

        func read(_ count: Int) throws -> Data {
            var data = Data(count: count), have = 0
            while have < count {
                let got = data.withUnsafeMutableBytes { recv(socket, $0.baseAddress! + have, count - have, 0) }
                guard got > 0 else { throw Failure() }
                have += got
            }
            return data
        }
        func ask(_ kind: UInt16, _ payload: Data) throws -> Data {
            let message = message(kind, payload)
            guard message.withUnsafeBytes({ send(socket, $0.baseAddress!, message.count, 0) }) == message.count else { throw Failure() }
            let head = try read(12)
            guard word(head, 0) == 0x3152_564D, word(head, 4) == UInt32(kind | 0x8000), let size = word(head, 8), (4...65536).contains(size) else { throw Failure() }
            let answer = try read(Int(size))
            // Each answer begins with 0 when all went well.
            guard word(answer, 0) == 0 else { throw Failure() }
            return answer
        }

        _ = try ask(hello, helloPayload())
        guard let ids = open() else { throw Failure() }
        _ = try ask(Self.open, openPayload(ids))
        var picture = frame([]), wasSeen = false, drawn = Date()
        defer { if wasSeen { seen(false) } }
        while true {
            let (isSeen, events) = try events(ask(poll, bytes([picture.image, picture.serial])))
            if isSeen != wasSeen { seen(isSeen); wasSeen = isSeen }
            guard isSeen else { usleep(150_000); continue }
            // At once after something was done, and else often enough for what moves by itself.
            if !events.isEmpty || Date().timeIntervalSince(drawn) > 0.1 { picture = frame(events); drawn = Date() } else { usleep(9000) }
        }
    }
}
