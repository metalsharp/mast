// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only

import Foundation
import Testing
@testable import MastKit

@Suite struct LinuxTests {
    static func elf(bits: UInt8 = 2, kind: UInt8 = 3, machine: UInt8 = 62) -> Data { Data([0x7F, 0x45, 0x4C, 0x46, bits, 1, 1] + [UInt8](repeating: 0, count: 9) + [kind, 0, machine, 0]) + Data(count: 44) }

    @Test func knowsLinuxPrograms() throws {
        let stand = try Stand()
        func isOne(_ data: Data) throws -> Bool {
            let file = stand.places.support.appending(path: "a program")
            try Files.write(data, to: file)
            return LinuxPrograms.isOne(file)
        }
        #expect(try isOne(Self.elf()))
        #expect(try isOne(Self.elf(kind: 2)))
        // 32 bits, a part of a program, one for ARM64, one for Windows, and too little of one.
        #expect(try !isOne(Self.elf(bits: 1)))
        #expect(try !isOne(Self.elf(kind: 1)))
        #expect(try !isOne(Self.elf(machine: 183)))
        #expect(try !isOne(Data("MZ".utf8) + Data(count: 62)))
        #expect(try !isOne(Self.elf().prefix(12)))
        #expect(!LinuxPrograms.isOne(stand.places.support))
    }

    @Test func aShellTakesEveryWordAsItIs() throws {
        let stand = try Stand(), folder = stand.places.support.appending(path: "It's $HOME `here`")
        try FileManager.default.createDirectory(at: folder, withIntermediateDirectories: true)
        // In place of the command, a program that says its arguments.
        let command = folder.appending(path: "say")
        try Files.write(Data("#!/bin/sh\npwd\nfor a; do echo \"$a\"; done\n".utf8), to: command)
        try FileManager.default.setAttributes([.posixPermissions: 0o700], ofItemAtPath: command.path)
        try Files.write(Self.elf(), to: folder.appending(path: "tool"))
        var choice = GameChoice()
        choice.arguments = "-a \"two words\" $HOME it's"
        let start = try #require(Start(Game(OwnGame(name: "tool", folder: folder.path, program: "tool")), choice: choice, launchers: []))
        let script = LinuxPrograms.script(command, start, root: "/A 'root'").replacingOccurrences(of: "clear\n", with: "")
        let said = try Command.run("/bin/sh", ["-c", script])
        #expect(String(decoding: said.output, as: UTF8.self).split(separator: "\n").dropFirst().map(String.init) == ["run", "-linux", "--root", "/A 'root'", start.program.path, "-a", "two words", "$HOME", "it's"])
    }

    @Test func theSwitchIsOffAndIsKept() throws {
        var settings = Preferences()
        #expect(!settings.linux)
        settings.linux = true
        settings.linuxRoot = "/Volumes/Debian"
        var choice = GameChoice()
        choice.linux = true
        #expect(!choice.isEmpty)
        settings.games["own-1"] = choice
        let stand = try Stand(), file = PreferencesFile(stand.places.settings)
        try file.save(settings)
        #expect(file.load() == settings)
    }
}
