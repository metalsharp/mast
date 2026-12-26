// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only

import Foundation
import Testing
@testable import MastKit

/// Stand-ins with a made-up licence. Nothing of Apple's is in them.
extension Stand {
    static let licence = Data(#"{\rtf1\ansi A made-up licence for tests.\par}"#.utf8)

    /// A framework laid out as Apple's, with a library of our own, signed ad hoc.
    func framework(in folder: String, version: String = "4.0b9", arch: String = "arm64") throws -> URL {
        let source = try file("d3d-\(UUID().uuidString).c", "int stand_in(void) { return 4; }\n")
        let a = "\(folder)/redist/lib/external/D3DMetal.framework/Versions/A"
        _ = try self.folder(a + "/Resources")
        try run("/usr/bin/clang", ["-dynamiclib", "-target", "\(arch)-apple-macos27.0", source.path, "-o", root.appending(path: a + "/D3DMetal").path])
        try file(a + "/Resources/default.metallib", "shaders")
        let info: [String: Any] = ["CFBundleIdentifier": "test.D3DMetal", "CFBundleExecutable": "D3DMetal", "CFBundleShortVersionString": version, "CFBundlePackageType": "FMWK"]
        try file(a + "/Resources/Info.plist", PropertyListSerialization.data(fromPropertyList: info, format: .xml, options: 0))
        let framework = root.appending(path: "\(folder)/redist/lib/external/D3DMetal.framework")
        for (link, to) in [("Versions/Current", "A"), ("D3DMetal", "Versions/Current/D3DMetal"), ("Resources", "Versions/Current/Resources")] {
            try FileManager.default.createSymbolicLink(atPath: framework.appending(path: link).path, withDestinationPath: to)
        }
        try run("/usr/bin/codesign", ["--force", "--sign", "-", framework.path])
        return framework
    }

    func image(_ name: String, of folder: String, licence: Bool) throws -> URL {
        let url = root.appending(path: name)
        try run("/usr/bin/hdiutil", ["create", "-quiet", "-srcfolder", root.appending(path: folder).path, "-volname", "Stand-in", "-fs", "HFS+", "-format", "UDZO", url.path])
        if licence { try addLicence(to: url) }
        return url
    }

    /// Puts a licence where Apple's images have it: in the property list that the trailer points to.
    func addLicence(to url: URL) throws {
        var data = try Data(contentsOf: url)
        let trailer = data.count - 512
        func number(_ at: Int) -> Int { data[(trailer + at)..<(trailer + at + 8)].reduce(0) { $0 << 8 | Int($1) } }
        let from = number(0xD8), length = number(0xE0)
        var list = try #require(try PropertyListSerialization.propertyList(from: data[from..<from + length], format: nil) as? [String: Any])
        var fork = try #require(list["resource-fork"] as? [String: Any])
        func resource(_ id: Int, _ name: String, _ data: Data) -> [[String: Any]] { [["Attributes": "0x0000", "ID": "\(id)", "Name": name, "Data": data]] }
        let words = ["English", "Agree", "Disagree", "Print", "Save...", "Press Agree to agree."]
        fork["LPic"] = resource(5000, "", Data([0, 0, 0, 1, 0, 0, 0, 2, 0, 0]))
        fork["RTF "] = resource(5002, "English SLA", Self.licence)
        fork["STR#"] = resource(5002, "English", Data([0, UInt8(words.count)]) + words.reduce(Data()) { $0 + [UInt8($1.utf8.count)] + Data($1.utf8) })
        list["resource-fork"] = fork
        let new = try PropertyListSerialization.data(fromPropertyList: list, format: .xml, options: 0)
        var end = Data(data[trailer...])
        let size = withUnsafeBytes(of: UInt64(new.count).bigEndian) { Data($0) }
        end.replaceSubrange(end.startIndex + 0xE0..<end.startIndex + 0xE8, with: size)
        data = data[..<from] + new + end
        try data.write(to: url)
    }
}

@Suite(.twoAtATime) struct ToolkitStateTests {
    @Test func tellsWhatIsThere() throws {
        let stand = try Stand()
        #expect(Toolkit.state(in: stand.places.toolkit) == .absent)
        _ = try stand.framework(in: "new")
        _ = try stand.framework(in: "old", version: "2.1")
        _ = try stand.framework(in: "intel", arch: "x86_64")
        _ = try stand.framework(in: "three", version: "3.0", arch: "x86_64")
        #expect(Toolkit.state(in: stand.root.appending(path: "new")) == .ready(version: "4.0b9"))
        #expect(Toolkit.state(in: stand.root.appending(path: "new/redist")) == .ready(version: "4.0b9"))
        #expect(Toolkit.state(in: stand.root.appending(path: "old")) == .tooOld(version: "2.1"))
        // Apple's before 4.0 beta 4 have code for Intel's processors only, which the build for Rosetta 2 takes.
        for (name, version) in [("intel", "4.0b9"), ("three", "3.0")] {
            #expect(Toolkit.state(in: stand.root.appending(path: name), for: .arm64) == .noArm(version: version))
            #expect(Toolkit.state(in: stand.root.appending(path: name), for: .x86_64) == .ready(version: version))
        }
    }

    @Test func keepsSeveralVersions() throws {
        let stand = try Stand(), places = stand.places
        for version in ["4.0b4", "4.0", "4.1"] {
            _ = try stand.framework(in: "x", version: version)
            try Toolkit.setAside(places)
            _ = try stand.folder("Support")
            try FileManager.default.moveItem(at: stand.root.appending(path: "x"), to: places.toolkit)
        }
        func shown() -> [String] { Toolkit.copies(places).map { $0.version + ($0.used ? "*" : "") } }
        #expect(Set(shown()) == ["4.1*", "4.0", "4.0b4"])
        try Toolkit.use(#require(Toolkit.copies(places).first { $0.version == "4.0b4" }), places)
        #expect(Toolkit.state(in: places.toolkit) == .ready(version: "4.0b4"))
        #expect(Set(shown()) == ["4.1", "4.0", "4.0b4*"])
        // The newest of the others follows one that is removed.
        try Toolkit.remove(#require(Toolkit.copies(places).first { $0.used }), places)
        #expect(shown() == ["4.1*", "4.0"])
        try Toolkit.remove(#require(Toolkit.copies(places).last), places)
        #expect(shown() == ["4.1*"])
    }

    @Test func knowsApplesFileNames() {
        for name in ["Game_Porting_Toolkit_4.0_beta_4.dmg", "Evaluation environment for Windows games 4.0 beta 4.dmg"] { #expect(ToolkitSetup.looksRight(URL(filePath: "/" + name))) }
        for name in ["Game_Porting_Toolkit_4.0.dmg.download", "Other.dmg"] { #expect(!ToolkitSetup.looksRight(URL(filePath: "/" + name))) }
    }
}

@Suite(.twoAtATime) struct ToolkitSetupTests {
    @Test(.timeLimit(.minutes(5))) func fromAnImageInAnImage() throws {
        let stand = try Stand()
        let original = try stand.framework(in: "inner")
        try stand.file("inner/License.rtf", "Apple's place")
        try stand.file("inner/Acknowledgements.rtf", "Thanks")
        _ = try stand.folder("outer")
        _ = try stand.image("outer/Evaluation environment for Windows games 4.0.dmg", of: "inner", licence: true)
        let image = try stand.image("Game_Porting_Toolkit_4.0.dmg", of: "outer", licence: false)

        let setup = ToolkitSetup(places: stand.places, requirement: nil)
        #expect(try setup.open(image) == .licence(.init(text: Stand.licence, isRTF: true)))
        // Without the person's answer nothing is copied, nor mounted.
        #expect(throws: ToolkitSetup.Problem.noLicence) { try setup.install(accepted: false) }
        #expect(!stand.has(stand.places.toolkit))

        #expect(try setup.open(image) != .install)
        try setup.install(accepted: true)
        #expect(Toolkit.state(in: stand.places.toolkit) == .ready(version: "4.0b9"))
        #expect(Files.names(in: stand.places.toolkit) == ["Acknowledgements.rtf", "D3DMetal.framework", "License.rtf"])
        #expect(try Files.digest(ofFolder: original) == Files.digest(ofFolder: stand.places.toolkit.appending(path: "D3DMetal.framework")))
        #expect(try FileManager.default.contentsOfDirectory(atPath: stand.places.support.path) == ["D3DMetal"])
        try Toolkit.remove(#require(Toolkit.copies(stand.places).first), stand.places)
        #expect(Toolkit.state(in: stand.places.toolkit) == .absent)
    }

    @Test(.timeLimit(.minutes(5))) func anImageWithALicenceDoesNotMountUnanswered() throws {
        let stand = try Stand()
        try stand.file("inner/a.txt", "a")
        let image = DiskImage(try stand.image("a.dmg", of: "inner", licence: true))
        #expect(throws: DiskImage.Problem.self) { try image.mount(accepted: false) }
        let open = DiskImage(try stand.image("b.dmg", of: "inner", licence: false))
        #expect(try open.terms() == .none)
        // The program of systems before macOS 26 does the same, and asks as well.
        #expect(throws: DiskImage.Problem.self) { try image.mount(accepted: false, byDiskutil: false) }
        for one in [try open.mount(accepted: false, byDiskutil: false), try image.mount(accepted: true, byDiskutil: false)] {
            #expect(Files.names(in: one.folder).contains("a.txt"))
            one.eject()
            #expect(!stand.has(one.folder))
        }
        #expect(throws: DiskImage.Problem.notAnImage) { try DiskImage(stand.file("c.dmg", "no image, but longer than the trailer" + String(repeating: ".", count: 600))).terms() }
        #expect(throws: ToolkitSetup.Problem.notTheToolkit) { try ToolkitSetup(places: stand.places).open(image.url.deletingLastPathComponent().appending(path: "c.dmg")) }
    }

    @Test func refusesWhatAppleDidNotSignOrWhatWasChanged() throws {
        let stand = try Stand()
        let framework = try stand.framework(in: "volume")
        let setup = ToolkitSetup(places: stand.places)
        #expect(try setup.open(stand.root.appending(path: "volume")) == .install)
        #expect(throws: ToolkitSetup.Problem.wrongSignature) { try setup.install(accepted: false) }
        try Data("changed".utf8).write(to: framework.appending(path: "Versions/A/Resources/default.metallib"))
        let easy = ToolkitSetup(places: stand.places, requirement: nil)
        _ = try easy.open(stand.root.appending(path: "volume"))
        #expect(throws: ToolkitSetup.Problem.wrongSignature) { try easy.install(accepted: false) }
        #expect(!stand.has(stand.places.toolkit))
    }

    @Test func replacesAnEarlierOneOnlyWithAGoodOne() throws {
        let stand = try Stand()
        _ = try stand.framework(in: "first", version: "4.0b4")
        _ = try stand.framework(in: "second", version: "4.1")
        _ = try stand.framework(in: "old", version: "2.0")
        let setup = ToolkitSetup(places: stand.places, requirement: nil)
        func install(_ name: String) throws { _ = try setup.open(stand.root.appending(path: name)); try setup.install(accepted: false) }
        try install("first")
        #expect(throws: ToolkitSetup.Problem.tooOld("2.0")) { try install("old") }
        #expect(Toolkit.state(in: stand.places.toolkit) == .ready(version: "4.0b4"))
        // What a copy that was cut short left goes with the next one.
        _ = try stand.folder("Support/.D3DMetal-cut-short/D3DMetal.framework")
        try install("second")
        #expect(Toolkit.state(in: stand.places.toolkit) == .ready(version: "4.1"))
        #expect(try FileManager.default.contentsOfDirectory(atPath: stand.places.support.path).sorted() == ["D3DMetal", "D3DMetal Versions"])
        #expect(Toolkit.copies(stand.places).map(\.version) == ["4.1", "4.0b4"])
    }
}
