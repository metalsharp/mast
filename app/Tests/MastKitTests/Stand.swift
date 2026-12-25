// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only

import Foundation
import Network
import Testing
@testable import MastKit

/// A folder of a test's own, which goes with the test. Nothing outside it is written.
final class Stand: Sendable {
    let root: URL
    let places: Places

    init() throws {
        root = Files.real(FileManager.default.temporaryDirectory).appending(path: "mast-test-\(UUID().uuidString)")
        places = Places(support: root.appending(path: "Support"), volumes: root.appending(path: "Volumes"))
        for folder in [places.support, places.volumes] { try FileManager.default.createDirectory(at: folder, withIntermediateDirectories: true) }
    }
    deinit { try? FileManager.default.removeItem(at: root) }

    @discardableResult
    func file(_ path: String, _ text: String) throws -> URL { try file(path, Data(text.utf8)) }
    @discardableResult
    func file(_ path: String, _ data: Data) throws -> URL {
        let url = root.appending(path: path)
        try FileManager.default.createDirectory(at: url.deletingLastPathComponent(), withIntermediateDirectories: true)
        try data.write(to: url)
        return url
    }
    func folder(_ path: String) throws -> URL {
        let url = root.appending(path: path)
        try FileManager.default.createDirectory(at: url, withIntermediateDirectories: true)
        return url
    }
    func has(_ url: URL) -> Bool { FileManager.default.fileExists(atPath: url.path) }

    /// The start of a Windows file, as far as it is looked at.
    static func windows(machine: UInt16, library: Bool = true) -> Data {
        var bytes = [UInt8](repeating: 0, count: 256)
        bytes[0] = 0x4D; bytes[1] = 0x5A; bytes[60] = 0x80
        bytes[0x80] = 0x50; bytes[0x81] = 0x45
        bytes[0x84] = UInt8(machine & 0xFF); bytes[0x85] = UInt8(machine >> 8)
        bytes[0x97] = library ? 0x20 : 0
        return Data(bytes)
    }

    func manifest(_ library: String, app: String, name: String, folder: String, flags: Int = 4, installed: Bool = true) throws {
        try file("\(library)/steamapps/appmanifest_\(app).acf",
                 "\"AppState\"\n{\n\t\"appid\"\t\t\"\(app)\"\n\t\"name\"\t\t\"\(name)\"\n\t\"StateFlags\"\t\t\"\(flags)\"\n\t\"installdir\"\t\t\"\(folder)\"\n\t\"SizeOnDisk\"\t\t\"1000\"\n}\n")
        if installed { _ = try self.folder("\(library)/steamapps/common/\(folder)") }
    }

    func run(_ program: String, _ arguments: [String]) throws {
        let result = try Command.run(program, arguments)
        try #require(result.code == 0, "\(program) \(arguments): \(result.errors)")
    }
}

/// Answers GET requests on this Mac with what it was given.
final class Server: @unchecked Sendable {
    private let listener: NWListener
    private let queue = DispatchQueue(label: "test server")
    private var pages: [String: (Int, Data, Int?)] = [:]
    var port: UInt16 { listener.port!.rawValue }

    init() async throws {
        let parameters = NWParameters.tcp
        parameters.requiredLocalEndpoint = .hostPort(host: "127.0.0.1", port: .any)
        listener = try NWListener(using: parameters)
        listener.newConnectionHandler = { [weak self] connection in
            guard let self else { return }
            connection.start(queue: self.queue)
            connection.receive(minimumIncompleteLength: 1, maximumLength: 65536) { data, _, _, _ in
                let path = String(decoding: data ?? Data(), as: UTF8.self).split(separator: " ").dropFirst().first.map(String.init) ?? ""
                let (code, body, promised) = self.pages[path] ?? (404, Data("{}".utf8), nil)
                let head = "HTTP/1.1 \(code) X\r\nContent-Length: \(promised ?? body.count)\r\nConnection: close\r\n\r\n"
                connection.send(content: Data(head.utf8) + body, completion: .contentProcessed { _ in connection.cancel() })
            }
        }
        await withCheckedContinuation { (done: CheckedContinuation<Void, Never>) in
            listener.stateUpdateHandler = { if case .ready = $0 { done.resume() } }
            listener.start(queue: queue)
        }
    }
    deinit { listener.cancel() }

    /// `promised` is a length that the answer names and doesn't keep, as when a connection breaks.
    @discardableResult
    func page(_ path: String, _ data: Data, code: Int = 200, promised: Int? = nil) -> URL {
        queue.sync { pages[path] = (code, data, promised) }
        return URL(string: "http://127.0.0.1:\(port)\(path)")!
    }
}

/// For tests that wait for other programs or check signatures: two at a time. macOS checks a signature with threads of the same pool
/// that the tests run on, and with each of those waiting, none would be left for it.
struct TwoAtATime: TestTrait, SuiteTrait, TestScoping {
    var isRecursive: Bool { true }

    private actor Gate {
        static let shared = Gate()
        private var free = 2
        private var waiting: [CheckedContinuation<Void, Never>] = []
        func enter() async {
            if free > 0 { free -= 1 } else { await withCheckedContinuation { waiting.append($0) } }
        }
        func leave() { if waiting.isEmpty { free += 1 } else { waiting.removeFirst().resume() } }
    }

    func provideScope(for test: Test, testCase: Test.Case?, performing function: @Sendable () async throws -> Void) async throws {
        // A suite goes through here too, without a case of its own.
        guard testCase != nil else { return try await function() }
        await Gate.shared.enter()
        do { try await function() } catch { await Gate.shared.leave(); throw error }
        await Gate.shared.leave()
    }
}

extension Trait where Self == TwoAtATime { static var twoAtATime: Self { Self() } }
