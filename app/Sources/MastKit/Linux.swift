// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only

import Foundation

/// Programs for Linux, which `mast run -linux` starts, see docs/linux.md. They are for the command line, so they start in Terminal.
public enum LinuxPrograms {
    /// Whether a file is one: ELF, 64 bits, for x86-64, and a program rather than a part of one.
    public static func isOne(_ program: URL) -> Bool {
        guard Files.isFile(program), let file = try? FileHandle(forReadingFrom: program) else { return false }
        defer { try? file.close() }
        guard let head = try? file.read(upToCount: 20).map([UInt8].init), head.count == 20 else { return false }
        return head[0..<6].elementsEqual([0x7F, 0x45, 0x4C, 0x46, 2, 1]) && [2, 3].contains(head[16]) && head[17] == 0 && head[18] == 62 && head[19] == 0
    }

    static func quoted(_ word: String) -> String { "'" + word.replacingOccurrences(of: "'", with: "'\\''") + "'" }

    /// What Terminal runs: the program in its own folder.
    static func script(_ command: URL, _ start: Start, root: String?) -> String {
        let words = [command.path, "run", "-linux"] + (root.map { ["--root", $0] } ?? []) + [start.program.path] + start.arguments
        return "#!/bin/sh\ncd \(quoted(start.program.deletingLastPathComponent().path)) || exit 1\nclear\nexec \(words.map(quoted).joined(separator: " "))\n"
    }
}

extension Framework {
    /// The build for Rosetta 2 has none of it.
    public var runsLinux: Bool { FileManager.default.isExecutableFile(atPath: folder.appending(path: "Helpers/mast-linux.app/Contents/MacOS/mast-linux").path) }

    /// Writes the file that Terminal opens for a start.
    public func terminal(for start: Start, settings: Preferences, places: Places) throws -> URL {
        let file = places.linux.appending(path: start.program.lastPathComponent + ".command")
        try Files.write(Data(LinuxPrograms.script(command, start, root: settings.linuxRoot).utf8), to: file)
        try FileManager.default.setAttributes([.posixPermissions: 0o700], ofItemAtPath: file.path)
        return file
    }
}
