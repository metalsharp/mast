// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only

import Foundation
import Testing
@testable import MastKit

private let ours = "identifier \"test.mast\" or identifier \"test.framework\""

/// The person's folder with what Mast puts there. The framework's command is a script that lists the apps of the stand and writes down
/// what it was asked for.
extension Stand {
    /// The library is a real one, as its processor is looked at and it is signed.
    @discardableResult
    func mast(_ path: String, version: String, arch: String = "arm64", identifier: String = "test.framework") throws -> URL {
        let a = path + "/Versions/A", url = root.appending(path: path)
        _ = try folder(a + "/Libraries")
        let source = try file("lib-\(UUID().uuidString).c", "int stand_in(void) { return \(version.hash & 0xFFFF); }\n")
        try run("/usr/bin/clang", ["-dynamiclib", "-target", "\(arch)-apple-macos15.0", source.path, "-o", root.appending(path: a + "/Libraries/libmast.dylib").path])
        try file(a + "/mast", "")
        try FileManager.default.removeItem(at: root.appending(path: a + "/mast"))
        try FileManager.default.copyItem(at: root.appending(path: a + "/Libraries/libmast.dylib"), to: root.appending(path: a + "/mast"))
        try file(a + "/Resources/Info.plist", PropertyListSerialization.data(fromPropertyList: ["CFBundleIdentifier": identifier, "CFBundleExecutable": "mast", "CFBundleShortVersionString": version, "CFBundlePackageType": "FMWK"], format: .xml, options: 0))
        try script(a + "/Helpers/mast", "echo \"\(version) $@\" >> '\(root.path)/asked'\n[ \"$2\" = update ] && exit $(cat '\(root.path)/fails' 2>/dev/null || echo 0)\ncat '\(root.path)/listed' 2>/dev/null || true")
        let stub = try file("stub-\(UUID().uuidString).c", "int main(void) { return \(version.hash & 0xFF); }\n")
        try run("/usr/bin/clang", [stub.path, "-o", root.appending(path: a + "/Helpers/mast-stub").path])
        for (link, to) in [("Versions/Current", "A"), ("mast", "Versions/Current/mast"), ("Resources", "Versions/Current/Resources"), ("Helpers", "Versions/Current/Helpers")] {
            try FileManager.default.createSymbolicLink(atPath: url.appending(path: link).path, withDestinationPath: to)
        }
        for name in ["Helpers/mast-stub", "Helpers/mast", "Libraries/libmast.dylib"] { try run("/usr/bin/codesign", ["--force", "--sign", "-", root.appending(path: a + "/" + name).path]) }
        try run("/usr/bin/codesign", ["--force", "--sign", "-", url.path])
        return url
    }
    func script(_ path: String, _ text: String) throws {
        chmod(try file(path, "#!/bin/sh\n" + text + "\n").path, 0o755)
    }
    /// Mast.app with a framework in it.
    @discardableResult
    func whole(_ path: String, version: String) throws -> URL {
        try mast(path + "/Contents/Frameworks/mast.framework", version: version)
        return try app(path, version: version)
    }
    /// The app of a Windows program, which starts it with the framework at `framework`.
    @discardableResult
    func program(_ name: String, kind: String, framework: URL) throws -> URL {
        let place = root.appending(path: "Support/Home/Applications/Mast/\(name).app")
        try file("Support/Home/Applications/Mast/\(name).app/Contents/Info.plist", PropertyListSerialization.data(fromPropertyList: [
            "CFBundleIdentifier": "framework.mast.program.x.\(name)", "CFBundleExecutable": "mast-stub", "CFBundlePackageType": "APPL", "MastProgram": "C:\\\(name).exe",
            "MastFramework": Files.real(framework).path + "/Versions/A", "MastStub": "1.2.3", "MastArguments": ["-a"]], format: .xml, options: 0))
        try file("Support/Home/Applications/Mast/\(name).app/Contents/Resources/icon.icns", "icon")
        try script("Support/Home/Applications/Mast/\(name).app/Contents/MacOS/mast-stub", "exit 0")
        let listed = (try? String(contentsOf: root.appending(path: "listed"), encoding: .utf8)) ?? ""
        try file("listed", listed + "\(kind)\t\(place.path)\tC:\\\(name).exe\n")
        return place
    }
    func job(_ program: String) throws {
        try file("Support/Home/Library/LaunchAgents/framework.mast.apps.plist", PropertyListSerialization.data(fromPropertyList: ["Label": "framework.mast.apps", "ProgramArguments": [program, "--update-apps"]], format: .xml, options: 0))
    }
    func around(_ app: URL, version: String, requirement: String? = ours) -> Surroundings {
        var around = Surroundings(places: places, app: InstalledApp(bundle: app, identifier: "test.mast", version: Version(version)!, requirement: requirement, build: .arm64))
        around.register = { _ in }
        return around
    }
    var asked: [String] { ((try? String(contentsOf: root.appending(path: "asked"), encoding: .utf8)) ?? "").split(separator: "\n").map(String.init) }
}

@Suite struct BuildTests {
    @Test func isKnownByTheFrameworkFirst() throws {
        let stand = try Stand()
        func header(_ cpu: [UInt8]) -> Data { Data([0xCF, 0xFA, 0xED, 0xFE] + cpu + [UInt8](repeating: 0, count: 24)) }
        let arm: [UInt8] = [0x0C, 0, 0, 1], intel: [UInt8] = [0x07, 0, 0, 1]
        let app = try stand.app("Mast.app", version: "0.1", build: "arm64")
        #expect(Build.of(app: app) == .arm64)
        try stand.file("Mast.app/Contents/Frameworks/mast.framework/Versions/A/Libraries/libmast.dylib", header(intel))
        #expect(Build.of(app: app) == .x86_64)
        try stand.file("Mast.app/Contents/Frameworks/mast.framework/Versions/A/Libraries/libmast.dylib", header(arm))
        #expect(Build.of(app: app) == .arm64)
        // One for both and one for none tell nothing.
        #expect(Build.all(in: URL(filePath: "/usr/bin/true")) == [.arm64, .x86_64])
        #expect(Build.all(in: try stand.file("text", "no program at all")).isEmpty)
    }
}

@Suite(.twoAtATime) struct SurroundingsTests {
    @Test(.timeLimit(.minutes(5))) func bringsTheAppsOfProgramsToTheNewVersion() throws {
        let stand = try Stand(), app = try stand.whole("Apps/Mast.app", version: "0.2"), inner = app.appending(path: "Contents/Frameworks/mast.framework")
        let gone = URL(filePath: "/nowhere/Mast.app/Contents/Frameworks/mast.framework")
        let own = try stand.program("Own", kind: "own", framework: inner), shortcut = try stand.program("Shortcut", kind: "shortcut", framework: gone)
        try stand.job(app.path + "/Contents/MacOS/Mast")
        let around = stand.around(app, version: "0.2")
        #expect(around.isNeeded)
        let result = around.renew(named: nil)
        #expect(result.apps == 2 && result.done && result.outside == nil && result.failed == [])
        for place in [own, shortcut] {
            let info = InstalledApp.info(place), stub = inner.appending(path: "Versions/A/Helpers/mast-stub")
            #expect(info["MastFramework"] as? String == Files.real(inner).path + "/Versions/A" && info["MastStub"] as? String == Surroundings.stamp(of: stub))
            #expect(info["MastArguments"] as? [String] == ["-a"] && stand.has(place.appending(path: "Contents/Resources/icon.icns")))
            let identifier = try #require(info["CFBundleIdentifier"] as? String)
            try Signature.check(place, requirement: "identifier \"\(identifier)\"")
        }
        #expect(Files.names(in: own.deletingLastPathComponent()) == ["Own.app", "Shortcut.app"])
        #expect(stand.asked == ["0.2 apps", "0.2 apps update"])
        // Once is enough, until the app changes or gets another place or name.
        #expect(!around.isNeeded && around.renew(named: nil) == .init())
        let renamed = stand.root.appending(path: "Apps/My Mast.app")
        try FileManager.default.moveItem(at: app, to: renamed)
        #expect(stand.around(renamed, version: "0.2").renew(named: nil).apps == 2)
        #expect((InstalledApp.info(own)["MastFramework"] as? String)?.contains("/My Mast.app/") == true)
    }

    @Test(.timeLimit(.minutes(5))) func aCrashInTheMiddleIsMadeGoodAtTheNextStart() throws {
        let stand = try Stand(), app = try stand.whole("Apps/Mast.app", version: "0.2"), around = stand.around(app, version: "0.2")
        let place = try stand.program("Own", kind: "own", framework: app.appending(path: "Contents/Frameworks/mast.framework"))
        // Half a copy from before, and a command that fails.
        try stand.file("Support/Home/Applications/Mast/.Mast-\(UUID().uuidString).app/Contents/Info.plist", "half")
        try stand.file("fails", "1")
        let first = around.renew(named: nil)
        #expect(first.apps == 1 && !first.done && around.isNeeded)
        #expect(try FileManager.default.contentsOfDirectory(atPath: place.deletingLastPathComponent().path) == ["Own.app"])
        try stand.file("fails", "0")
        let second = around.renew(named: nil)
        #expect(second.apps == 0 && second.done && !around.isNeeded)
    }

    @Test(.timeLimit(.minutes(5))) func leavesAnotherMastItsApps() throws {
        let stand = try Stand(), app = try stand.whole("Apps/Mast.app", version: "0.2"), other = try stand.whole("Other/Mast.app", version: "0.2")
        let place = try stand.program("Own", kind: "own", framework: other.appending(path: "Contents/Frameworks/mast.framework"))
        try stand.job(other.path + "/Contents/MacOS/Mast")
        let result = stand.around(app, version: "0.2").renew(named: nil)
        #expect(result.done && result.apps == 0 && stand.asked.isEmpty)
        #expect((InstalledApp.info(place)["MastFramework"] as? String)?.contains("/Other/") == true)
        // An older one gives them up.
        try stand.whole("Old/Mast.app", version: "0.1")
        try stand.job(stand.root.path + "/Old/Mast.app/Contents/MacOS/Mast")
        #expect(!stand.around(app, version: "0.2").anotherLooksAfterThem(using: Framework(app.appending(path: "Contents/Frameworks/mast.framework"))!))
    }

    @Test(.timeLimit(.minutes(5))) func renewsTheFrameworkThatThePersonNamed() throws {
        let stand = try Stand(), app = try stand.whole("Apps/Mast.app", version: "0.2"), around = stand.around(app, version: "0.2")
        let inner = app.appending(path: "Contents/Frameworks/mast.framework")
        // As in /Library/Frameworks, a folder that this person may write to.
        let outside = try stand.mast("Library/Frameworks/mast.framework", version: "0.1")
        #expect(around.renew(named: outside.path).outside == .renewed(outside.path))
        #expect(try Files.digest(ofFolder: outside) == Files.digest(ofFolder: inner))
        #expect(stand.asked.allSatisfy { $0.hasPrefix("0.2 ") } && Files.names(in: outside.deletingLastPathComponent()) == ["mast.framework"])
        try Signature.check(outside, requirement: ours)

        // One in a folder of an administrator's: the app goes over to its own.
        let locked = try stand.mast("Locked/mast.framework", version: "0.1"), folder = locked.deletingLastPathComponent().path
        chmod(folder, 0o555)
        defer { chmod(folder, 0o755) }
        try FileManager.default.removeItem(at: stand.places.place)
        #expect(around.renew(named: locked.path).outside == .leftBehind(locked.path))
        #expect(Framework.version(of: locked)?.description == "0.1")
    }

    @Test(.timeLimit(.minutes(5))) func leavesAFrameworkThatSomebodyBuilt() throws {
        let stand = try Stand(), app = try stand.whole("Apps/Mast.app", version: "0.2"), around = stand.around(app, version: "0.2")
        func renew(_ url: URL) throws -> Surroundings.Outside? {
            try? FileManager.default.removeItem(at: stand.places.place)
            return around.renew(named: url.path).outside
        }
        let foreign = try stand.mast("a/mast.framework", version: "0.1", identifier: "test.stranger"), newer = try stand.mast("b/mast.framework", version: "0.3")
        let intel = try stand.mast("c/mast.framework", version: "0.1", arch: "x86_64")
        #expect(try renew(foreign) == .foreign(foreign.path) && renew(newer) == nil && renew(intel) == .foreign(intel.path))
        #expect([foreign, newer, intel].map { Framework.version(of: $0)?.description } == ["0.1", "0.3", "0.1"])
    }

    @Test func anAppInItsDiskImageLeavesTheMacAlone() throws {
        let stand = try Stand()
        let passing = stand.around(URL(filePath: "/private/var/folders/x/AppTranslocation/1/d/Mast.app"), version: "0.2")
        #expect(!passing.isNeeded && passing.renew(named: nil) == .init() && !stand.has(stand.places.place))
        // Nor does one without a framework in it have anything to give.
        #expect(try !stand.around(stand.app("Mast.app", version: "0.2"), version: "0.2").isNeeded)
    }
}
