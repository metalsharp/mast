// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only

import Foundation

/// Programs for Linux, which `mast run -linux` starts, see docs/linux.md.
public enum LinuxPrograms {
    /// Whether a file is one: ELF, 64 bits, for x86-64, and a program rather than a part of one.
    public static func isOne(_ program: URL) -> Bool {
        guard Files.isFile(program), let file = try? FileHandle(forReadingFrom: program) else { return false }
        defer { try? file.close() }
        guard let head = try? file.read(upToCount: 20).map([UInt8].init), head.count == 20 else { return false }
        return head[0..<6].elementsEqual([0x7F, 0x45, 0x4C, 0x46, 2, 1]) && [2, 3].contains(head[16]) && head[17] == 0 && head[18] == 62 && head[19] == 0
    }

    /// Whether a name can be a program's: Linux has no ending for them, but libraries and data have theirs.
    static func canBe(_ name: String) -> Bool {
        guard let dot = name.lastIndex(of: ".") else { return true }
        return ["x86_64", "x86-64", "amd64", "x64", "64", "bin", "linux", "run"].contains(name[name.index(after: dot)...].lowercased())
    }

    /// A pipe whose first megabytes go to a file. A process of its own reads it, as the program may outlive the app: one that is never
    /// silent fills no disk that way, and one whose reader is gone would end.
    public static func keep(_ file: URL, most: Int = 4 << 20) throws -> Pipe {
        try Files.write(Data(), to: file)
        let pipe = Pipe(), reader = Process()
        reader.executableURL = URL(filePath: "/bin/sh")
        reader.arguments = ["-c", "/usr/bin/head -c \(most) > \"$1\"; exec /bin/cat > /dev/null", "sh", file.path]
        reader.standardInput = pipe.fileHandleForReading
        reader.standardOutput = FileHandle.nullDevice
        reader.standardError = FileHandle.nullDevice
        try reader.run()
        return pipe
    }

    /// The last thing that a program said, as the reason why it ended.
    public static func lastWords(_ file: URL) -> String? {
        guard let (text, _) = Logs.read(file, start: 0, end: 4096) else { return nil }
        return text.split(whereSeparator: \.isNewline).last { !$0.allSatisfy(\.isWhitespace) }.map { String($0.prefix(300)) }
    }

    /// Those of a game, the likeliest first. They are near the top of its folder, so it isn't looked deep but at everything there: what
    /// isn't found is said to be missing.
    static func all(in game: URL, deep: Int = 5) -> [String] {
        let start = game.path.count + 1
        var found: [(path: String, size: Int)] = []
        guard let walk = FileManager.default.enumerator(at: game, includingPropertiesForKeys: [.isDirectoryKey, .fileSizeKey], options: [.skipsHiddenFiles]) else { return [] }
        for case let url as URL in walk {
            let values = try? url.resourceValues(forKeys: [.isDirectoryKey, .fileSizeKey])
            if values?.isDirectory == true { if walk.level >= deep { walk.skipDescendants() } } else if canBe(url.lastPathComponent), isOne(url) { found.append((String(url.path.dropFirst(start)), values?.fileSize ?? 0)) }
        }
        return sorted(found)
    }

    /// The likeliest first: the largest that doesn't say it is something beside the game.
    static func sorted(_ programs: [(path: String, size: Int)]) -> [String] {
        func isBeside(_ path: String) -> Bool {
            let name = path.split(separator: "/").last.map { $0.lowercased() } ?? ""
            return ["crash", "report", "helper", "server", "setup", "install", "launcher", "editor", "console", "sandbox", "tool"].contains(where: name.contains)
        }
        return programs.sorted { a, b in
            let (x, y) = (isBeside(a.path), isBeside(b.path))
            return x != y ? y : a.size == b.size ? a.path < b.path : a.size > b.size
        }.map(\.path)
    }
}

extension Start {
    /// The Linux version of a game: the program that the person chose if it is one, or else the likeliest in its folder.
    public init?(linux game: Game, choice: GameChoice) {
        let named = [choice.start, game.program].compactMap { $0 }.first { GameFiles.canStart($0) && LinuxPrograms.isOne(game.folder.appending(path: $0)) }
        guard let path = named ?? GameFiles(in: game.folder).linux.first(where: GameFiles.canStart) else { return nil }
        self.init(program: Files.real(game.folder).appending(path: path), arguments: choice.arguments.map(Self.words) ?? [])
    }
}

extension Places {
    /// What a program said when it last ran.
    public func linuxLog(of start: Start) -> URL { logs.appending(path: "linux-\(start.program.lastPathComponent).log") }

    /// The files of a Linux system, which most programs need, or nil if there is none.
    public var linuxSystem: URL? {
        let root = linux
        return Files.isFile(root.appending(path: "usr/lib/x86_64-linux-gnu/libc.so.6")) ? root : nil
    }
}

extension Framework {
    /// The build for Rosetta 2 has none of it.
    public var runsLinux: Bool { FileManager.default.isExecutableFile(atPath: folder.appending(path: "Helpers/mast-linux.app/Contents/MacOS/mast-linux").path) }

    public func linuxProcess(for start: Start, places: Places) -> Process {
        let process = Process()
        process.executableURL = command
        process.arguments = ["run", "-linux"] + (places.linuxSystem.map { ["--root", $0.path] } ?? []) + [start.program.path] + start.arguments
        process.currentDirectoryURL = start.program.deletingLastPathComponent()
        process.standardInput = FileHandle.nullDevice
        let log = places.linuxLog(of: start), said = (try? LinuxPrograms.keep(log))?.fileHandleForWriting ?? FileHandle.nullDevice
        process.standardOutput = said
        process.standardError = said
        return process
    }
}
