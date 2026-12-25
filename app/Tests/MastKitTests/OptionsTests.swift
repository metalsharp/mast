// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only

import Foundation
import Testing
@testable import MastKit

@Suite struct OptionsTests {
    static let logs = URL(filePath: "/logs")

    /// The words of the core's own test, tests/processes/options.sh.
    @Test func writesTheWordsOfTheCore() throws {
        var s = Preferences()
        s.more.variables = ["OPTION_A": "for all", "OPTION_B": "2"]
        s.more.options.windows = .w7; s.more.options.cores = 4; s.more.options.low = true; s.more.options.log = true; s.more.options.retina = .no
        var own = GameChoice(folder: "/g/One")
        #expect(own.more.add(#"OPTION_A=one = "1""#) && own.more.add("-OPTION_B") && own.more.add("DXVK_TEST=1"))
        own.overrides = ["winhttp.dll": .nativeFirst, "own.dll": .disabled]
        own.arguments = #"-path "C:\My Games" -x"#
        own.start = "bin/other one.exe"
        own.more.options.windows = .w11; own.more.options.cores = 0; own.more.options.low = true; own.more.options.screen = ScreenSize("1600 × 900")
        own.more.options.display = .full; own.more.options.retina = .usual
        s.games["1"] = own
        let text = Choices.file(for: s, logs: Self.logs).text
        #expect(text == #"""
            choices 1
            game
            bridges Mullion
            set MTL_HUD_ENABLED=0
            set MVK_CONFIG_ENABLE_EXPERIMENTAL_RAY_TRACING=1
            variable OPTION_A=for all
            variable OPTION_B=2
            windows 7
            cores 4
            priority low
            retina no
            log yes
            game /g/One
            set DXVK_TEST=1
            without OPTION_B
            variable OPTION_A=one = "1"
            windows default
            cores default
            screen 1600x900
            display full
            retina default
            override own.dll=d
            override winhttp.dll=n,b
            arguments -path "C:\My Games" -x
            start bin/other one.exe

            """#)
        // They come back from the settings as they were.
        #expect(try JSONDecoder().decode(Preferences.self, from: JSONEncoder().encode(s)) == s)
        // The program's own variables aren't for the Mac's process.
        #expect(Choices.environment(for: s, program: URL(filePath: "/x.exe"), logs: Self.logs).keys.allSatisfy { !$0.hasPrefix("OPTION") })
    }

    @Test func aVariableIsAddedOnceAndTakenAway() {
        var s = Preferences()
        s.more.variables = ["MULLION_ASYNC_PSO": "1"]
        var more = More()
        #expect(more.add("Path = C:\\x") && more.add("PATH=C:\\y") && more.variables == ["PATH": "C:\\y"])
        #expect(more.add("-path") && more.variables.isEmpty && more.without == ["path"])
        #expect(more.add("-MULLION_ASYNC_PSO") && more.add("-MTL_HUD_ENABLED"))
        s.games["1"] = GameChoice(more: more, folder: "/g")
        let lines = Choices.file(for: s, logs: Self.logs).lines
        #expect(lines.filter { $0.word == "unset" }.map(\.value) == ["MTL_HUD_ENABLED", "MULLION_ASYNC_PSO"] && lines.filter { $0.word == "without" }.map(\.value) == ["path"])
        more.forget("PATH")
        #expect(more.without == ["MULLION_ASYNC_PSO", "MTL_HUD_ENABLED"])
        for bad in ["", "-", "x", "=1", "-A=1=", "A=b\nset DYLD_X=1", "A\nB=1", String(repeating: "A", count: 101) + "=1", "A=" + String(repeating: "b", count: 2000)] {
            var more = More()
            #expect(!more.add(bad) || more.variables["-A"] != nil, "\(bad)")
        }
    }

    @Test func understandsOverridesAsTheyAreWritten() {
        #expect(Overrides.typed("winhttp=n,b") == ["winhttp.dll": .nativeFirst])
        #expect(Overrides.typed(#"WINEDLLOVERRIDES="WinHTTP,version.dll=native, builtin; dinput8=;xinput1_3=b" %command%"#)
            == ["winhttp.dll": .nativeFirst, "version.dll": .nativeFirst, "dinput8.dll": .disabled, "xinput1_3.dll": .builtin])
        for bad in ["", "winhttp", "=n", "winhttp=x", "winhttp=n,n", "bin/winhttp=n", "kernel32=n", "NTDLL.dll=n,b", "api-ms-win-core-file-l1-1-0=n", "a,,b=n", "..=n"] {
            #expect(Overrides.typed(bad) == nil, "\(bad)")
        }
    }

    @Test func keepsToTheCoresLimits() throws {
        #expect(ScreenSize("1600x900")?.description == "1600x900" && ScreenSize(" 1720 * 720 ")?.width == 1720)
        for bad in ["", "x", "1600", "319x200", "320x199", "16385x900", "1600x900x2", "-1600x900", "1600x900p"] { #expect(ScreenSize(bad) == nil, "\(bad)") }
        for bad in ["", "/x.exe", "../x.exe", "a/../x.exe", "a/..b/x.exe", "a//x.exe", "C:x.exe", "a\\x.exe", "x.exe "] { #expect(!GameFiles.canStart(bad), "\(bad)") }
        #expect(GameFiles.canStart("bin/x64/a game.exe") && GameChoice.arguments("  ") == nil && GameChoice.arguments(" -a ") == "-a" && GameChoice.arguments("a\nb") == nil)
        let read = try JSONDecoder().decode(GameChoice.self, from: Data(#"""
            {"overrides": {"kernel32.dll": "n", "winhttp.dll": "n,b", "x.dll": "q"}, "arguments": "a\nstart x", "start": "../x.exe", "more": {"options": {"windows": "95", "cores": 65,
             "screen": "1x1", "display": "full", "retina": 3}, "without": ["A", "B=1"]}}
            """#.utf8))
        var expected = GameChoice(overrides: ["winhttp.dll": .nativeFirst])
        expected.more.options.display = .full; expected.more.without = ["A"]
        #expect(read == expected)
    }

    @Test func findsAGamesProgramsAndLoaders() throws {
        let stand = try Stand()
        for name in ["Game.exe", "bin/x64/Game-Win64-Shipping.EXE", "bin/x64/WinHTTP.dll", "data/version.dll", "data/readme.txt", ".hidden/x.exe"] { try stand.file("G/\(name)", "x") }
        let files = GameFiles(in: stand.root.appending(path: "G"))
        #expect(files.programs == ["Game.exe", "bin/x64/Game-Win64-Shipping.EXE"], "and no hidden one")
        #expect(files.loaders == ["winhttp.dll"], "only beside a program")
        #expect(ShaderCaches.programs(in: stand.root.appending(path: "G")) == ["game.exe", "game-win64-shipping.exe"])
    }

    @Test func aReportHasNoValuesOfTheProgramsVariables() {
        #expect(Report.hidden("game\nvariable TOKEN=se=cret x\nvariable B=\nset DXVK_HUD=fps\narguments -x") == "game\nvariable TOKEN=…\nvariable B=\nset DXVK_HUD=fps\narguments -x")
    }
}

/// D3DMetal's own place, in made-up folders.
@Suite struct D3DMetalCacheTests {
    static func stand() throws -> Stand {
        let stand = try Stand()
        for name in ["Game.exe", "Other.exe", "mast-host", "OnlyMetalSharp.exe", "Vuplex WebView.vuplex"] {
            try stand.file("Support/d3dm/\(name)/shaders.cache/1/functions.data", Data(count: 9000))
            try stand.file("Support/d3dm/\(name)/keep.txt", "keep")
        }
        try stand.file("Support/Caches/Bridges/Game.exe/shaders_400.db", Data(count: 5000))
        _ = try stand.folder("Support/Caches/Bridges/Other.exe")
        return stand
    }
    static func left(_ stand: Stand) -> [String] { Files.names(in: stand.places.d3dMetal).filter { stand.has(stand.places.d3dMetal.appending(path: "\($0)/shaders.cache")) } }

    @Test func clearsOneGamesOnly() throws {
        let stand = try Self.stand(), caches = ShaderCaches(places: stand.places, hosts: { [] }, opened: { _ in [] })
        #expect(caches.programs(named: ["game.exe"]).first?.sizes[.d3dmetal] ?? 0 >= 9000)
        #expect(caches.clear([.d3dmetal], named: ["game.exe"]).freed >= 9000)
        #expect(Self.left(stand) == ["OnlyMetalSharp.exe", "Other.exe", "Vuplex WebView.vuplex", "mast-host"])
        #expect(stand.has(stand.places.d3dMetal.appending(path: "Game.exe/keep.txt")) && stand.has(stand.places.shaders.appending(path: "Game.exe/shaders_400.db")))
        // A game that is named counts also if only MetalSharp ran it.
        #expect(caches.programs(named: ["onlymetalsharp.exe"]).map(\.name) == ["OnlyMetalSharp.exe"])
    }

    @Test func forAllGamesLeavesWhatMastNeverRan() throws {
        let stand = try Self.stand(), caches = ShaderCaches(places: stand.places, hosts: { [] }, opened: { _ in [] })
        #expect(caches.clear(Set(ShaderCaches.Kind.allCases)).running.isEmpty)
        #expect(Self.left(stand) == ["OnlyMetalSharp.exe", "Vuplex WebView.vuplex"])
    }

    @Test func keepsWhatAnotherProgramHasOpen() throws {
        let stand = try Self.stand(), open = stand.places.d3dMetal.appending(path: "Game.exe/shaders.cache/1/functions.data").path
        // MetalSharp's Wine, say.
        let other = ShaderCaches(places: stand.places, hosts: { [] }, opened: { _ in [open] }).clear([.d3dmetal])
        #expect(other.running == ["Game.exe"] && Self.left(stand).contains("Game.exe") && !Self.left(stand).contains("Other.exe"))
        // A game of Mast's tells which it is by this cache too, but not by the one that all had.
        func clear(_ file: String) -> ShaderCaches.Cleared {
            ShaderCaches(places: stand.places, hosts: { [.init(id: 1, game: true, files: [stand.places.d3dMetal.appending(path: file).path])] }, opened: { _ in [] }).clear([.mullion])
        }
        #expect(clear("Game.exe/shaders.cache/1/functions.data").running == ["Game.exe"])
        #expect(clear("mast-host/shaders.cache/1/functions.data").unsure)
        // This test itself has one open.
        let file = try FileHandle(forReadingFrom: URL(filePath: open))
        #expect(Hosts.opened(below: stand.places.d3dMetal) == [Files.real(URL(filePath: open)).path])
        try file.close()
    }

    @Test func followsNoLink() throws {
        let stand = try Stand(), caches = ShaderCaches(places: stand.places, hosts: { [] }, opened: { _ in [] })
        try stand.file("elsewhere/shaders.cache/x", "keep")
        _ = try stand.folder("Support/d3dm/Game.exe")
        try FileManager.default.createSymbolicLink(at: stand.places.d3dMetal.appending(path: "Game.exe/shaders.cache"), withDestinationURL: stand.root.appending(path: "elsewhere"))
        try FileManager.default.createSymbolicLink(at: stand.places.d3dMetal.appending(path: "Two.exe"), withDestinationURL: stand.root.appending(path: "elsewhere"))
        #expect(caches.clear([.d3dmetal], named: ["game.exe", "two.exe"]).freed == 0 && stand.has(stand.root.appending(path: "elsewhere/shaders.cache/x")))
    }
}
