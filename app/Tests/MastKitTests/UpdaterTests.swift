// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only

import Foundation
import Testing
@testable import MastKit

@Suite struct VersionTests {
    @Test func areInOrder() throws {
        let order = ["0.1", "0.2.0-alpha", "0.2.0-alpha.1", "0.2.0-alpha.2", "0.2.0-alpha.10", "0.2.0-beta", "0.2", "0.10", "v1.0"].map { Version($0)! }
        for (a, b) in zip(order, order.dropFirst()) { #expect(a < b && !(b < a)) }
        #expect(Version("1.0")! == Version("v1.0.0+build")!)
        for bad in ["", "v", "one", "1..2", "1.-2", "latest"] { #expect(Version(bad) == nil) }
    }

    @Test func theNewestThatFitsIsTaken() throws {
        func release(_ tag: String, pre: Bool = false, draft: Bool = false, file: String? = nil) -> Release {
            Release(tag_name: tag, body: nil, draft: draft, prerelease: pre,
                    assets: [.init(name: file ?? "Mast-\(tag.dropFirst())-arm64.dmg", size: 1, browser_download_url: URL(string: "https://x/y")!, digest: nil)])
        }
        let all = [release("v0.2"), release("v0.3-alpha.1", pre: true), release("v0.9", draft: true), release("v0.8", file: "source.tar.gz"), release("nightly")]
        #expect(Release.newest(of: all, after: Version("0.1")!, for: .arm64)?.tag_name == "v0.3-alpha.1")
        #expect(Release.newest(of: all, after: Version("0.3")!, for: .arm64) == nil)
        #expect(Release.newest(of: all, after: Version("0.1")!, for: .x86_64) == nil)
        #expect(Release.newest(of: [release("v1.1", pre: true), release("v1.0.1")], after: Version("1.0")!, for: .arm64)?.tag_name == "v1.0.1")
    }

    @Test func eachBuildTakesItsOwnFile() throws {
        func release(_ files: [String]) -> Release {
            Release(tag_name: "v0.2", body: nil, draft: false, prerelease: false, assets: files.map { .init(name: $0, size: 1, browser_download_url: URL(string: "https://x/" + $0)!, digest: nil) })
        }
        let all = release(["Mast-0.2-x86_64.dmg", "Mast-0.2-x86_64.dmg.sha256", "Mast-0.2-arm64.tar.gz", "Mast-0.2-arm64.dmg.sha256", "Mast-0.2-arm64.dmg", "Mast.zip"])
        #expect(all.image(for: .arm64)?.name == "Mast-0.2-arm64.dmg" && all.image(for: .x86_64)?.name == "Mast-0.2-x86_64.dmg")
        #expect(all.checksum(of: all.image(for: .x86_64)!)?.name == "Mast-0.2-x86_64.dmg.sha256")
        // With only the other's file, or one of another version, there is nothing for this one.
        #expect(release(["Mast-0.2-x86_64.dmg", "Mast-0.1-arm64.dmg", "Mast-arm64.dmg", "Mast.dmg", "Mast.zip"]).image(for: .arm64) == nil)
        #expect(Release.newest(of: [release(["Mast-0.2-x86_64.dmg"])], after: Version("0.1")!, for: .arm64) == nil)
    }
}

/// Signed ad hoc, as no test can have the release's identity. The requirement then names something else than the team, and all
/// that is done with it is the same.
private let ours = "identifier \"test.mast\""

extension Stand {
    @discardableResult
    func app(_ path: String, version: String, identifier: String = "test.mast", sign: String = "-", build: String = "arm64", system: String = "15.0") throws -> URL {
        let url = root.appending(path: path)
        try file("\(path)/Contents/Info.plist", PropertyListSerialization.data(fromPropertyList: [
            "CFBundleIdentifier": identifier, "CFBundleExecutable": "Mast", "CFBundleShortVersionString": version, "CFBundlePackageType": "APPL",
            "MastBuild": build, "LSMinimumSystemVersion": system], format: .xml, options: 0))
        _ = try folder("\(path)/Contents/MacOS")
        try FileManager.default.copyItem(at: URL(filePath: "/usr/bin/true"), to: url.appending(path: "Contents/MacOS/Mast"))
        try file("\(path)/Contents/Resources/words", "words of \(version)")
        try run("/usr/bin/codesign", ["--force", "--deep", "--sign", sign, url.path])
        return url
    }
    /// A disk image as a release has it: the app, and a link to the folder that it is dragged to.
    func image(with app: URL, _ name: String = "n.dmg") throws -> URL {
        let folder = app.deletingLastPathComponent(), link = folder.appending(path: "Applications"), url = root.appending(path: name)
        if (try? FileManager.default.destinationOfSymbolicLink(atPath: link.path)) == nil { try FileManager.default.createSymbolicLink(atPath: link.path, withDestinationPath: "/nowhere") }
        try run("/usr/bin/hdiutil", ["create", "-quiet", "-ov", "-srcfolder", folder.path, "-volname", "Mast", "-fs", "HFS+", "-format", "UDZO", url.path])
        return url
    }
    /// A small volume of its own, which is there while `work` runs.
    func volume(_ format: String, _ work: (URL) throws -> Void) throws {
        let image = root.appending(path: "volume-\(UUID().uuidString).sparseimage"), place = try folder("volume-\(UUID().uuidString)")
        try run("/usr/bin/hdiutil", ["create", "-quiet", "-type", "SPARSE", "-size", "400m", "-fs", format, "-volname", "TEST", image.path])
        try run("/usr/bin/hdiutil", ["attach", "-quiet", "-nobrowse", "-noautoopen", "-mountpoint", place.path, image.path])
        defer { _ = try? Command.run("/usr/bin/hdiutil", ["detach", "-quiet", "-force", place.path]) }
        try work(place)
    }
    func installer(running version: String = "0.1", requirement: String? = ours) -> Installer {
        Installer(places: places, app: InstalledApp(bundle: root.appending(path: "Apps/Mast.app"), identifier: "test.mast", version: Version(version)!, requirement: requirement))
    }
    var installed: String? { InstalledApp.version(of: root.appending(path: "Apps/Mast.app"))?.description }
    /// What is beside the app, hidden or not.
    var beside: [String] { ((try? FileManager.default.contentsOfDirectory(atPath: root.appending(path: "Apps").path)) ?? []).sorted() }
}

@Suite(.twoAtATime) struct InstallerTests {
    private func never(_: URL) -> Bool { false }

    @Test func putsANewVersionInPlaceAndKeepsWhatAPersonSet() throws {
        let stand = try Stand()
        try stand.app("Apps/Mast.app", version: "0.1")
        try stand.file("Support/App/settings.json", #"{"theme": "red"}"#)
        let archive = try stand.image(with: stand.app("new/Mast.app", version: "0.2"))
        let old = stand.installer()
        try old.prepare(archive, version: Version("0.2")!)
        #expect(stand.installed == "0.1" && old.ready == "0.2" && !stand.has(archive))
        #expect(old.recover() == .ready("0.2"))   // the app was started again before
        try old.exchange(isRunning: never)
        #expect(stand.installed == "0.2" && stand.beside.count == 2 && !old.hasStarted)   // the old one is still there

        let new = stand.installer(running: "0.2")
        #expect(new.recover() == .updated(from: "0.1", to: "0.2"))
        #expect(old.hasStarted && stand.beside == ["Mast.app"] && new.recover() == .nothing)
        #expect(PreferencesFile(stand.places.settings).load().theme == .red)
        try Signature.check(stand.root.appending(path: "Apps/Mast.app"), requirement: ours)
    }

    @Test func goesBackWhenTheNewOneDoesNotStart() throws {
        let stand = try Stand(), app = stand.installer()
        try stand.app("Apps/Mast.app", version: "0.1")
        try app.prepare(stand.image(with: stand.app("new/Mast.app", version: "0.2")), version: Version("0.2")!)
        try app.exchange(isRunning: never)
        try app.goBack()
        #expect(stand.installed == "0.1" && stand.beside == ["Mast.app"] && app.recover() == .nothing)
    }

    @Test func waitsForAGame() throws {
        let stand = try Stand(), app = stand.installer()
        try stand.app("Apps/Mast.app", version: "0.1")
        try app.prepare(stand.image(with: stand.app("new/Mast.app", version: "0.2")), version: Version("0.2")!)
        #expect(throws: UpdateProblem.gameRunning) { try app.exchange { _ in true } }
        #expect(stand.installed == "0.1" && app.ready == "0.2")
    }

    /// Stand-ins for a Windows program: one from the framework in the app, one from the copy that Mast runs its host from when the app is in
    /// /Applications, and the app of a game that starts it.
    @Test(.timeLimit(.minutes(5))) func seesProgramsWhereverTheyRunFrom() throws {
        let stand = try Stand(), bundle = try stand.app("Apps/Mast.app", version: "0.1"), inner = "Apps/Mast.app/Contents/Frameworks/mast.framework/Versions/A"
        let source = try stand.file("wait.c", "#include <unistd.h>\nint main(void) { sleep(50); return 0; }\n")
        func program(_ path: String) throws -> URL {
            let url = stand.root.appending(path: path)
            _ = try stand.folder(url.deletingLastPathComponent().path.replacingOccurrences(of: stand.root.path + "/", with: ""))
            try stand.run("/usr/bin/clang", [source.path, "-o", url.path])
            return url
        }
        _ = try stand.folder(inner + "/Libraries")
        _ = try stand.folder("Support/Host/ab12")
        try FileManager.default.createSymbolicLink(at: stand.root.appending(path: "Support/Host/ab12/Libraries"), withDestinationURL: stand.root.appending(path: inner + "/Libraries"))
        try stand.file("Games/Kite.app/Contents/Info.plist", PropertyListSerialization.data(fromPropertyList: ["MastFramework": stand.root.appending(path: inner).path], format: .xml, options: 0))
        let places = [inner + "/Helpers/mast-host.app/Contents/MacOS/mast-host", "Support/Host/ab12/Helpers/mast-host-game.app/Contents/MacOS/mast-host", "Games/Kite.app/Contents/MacOS/mast-stub"]
        #expect(Processes.users(of: bundle).isEmpty)
        for path in places {
            let process = Process()
            process.executableURL = try program(path)
            process.arguments = ["C:\\Games\\Kite Bound.exe", "-x"]
            try process.run()
            #expect(Processes.names(Processes.users(of: bundle)) == ["Kite Bound.exe"], "\(path)")
            #expect(Processes.users(of: stand.root.appending(path: "Other.app")).isEmpty)
            Processes.end(usersOf: bundle)
            process.waitUntilExit()
            #expect(Processes.users(of: bundle).isEmpty)
        }
    }

    @Test func refusesABadSignatureAndAnotherApp() throws {
        let stand = try Stand(), app = stand.installer()
        try stand.app("Apps/Mast.app", version: "0.1")
        let two = Version("0.2")!
        func refused(_ new: URL, _ problem: UpdateProblem) throws {
            let archive = try stand.image(with: new)
            #expect(throws: problem) { try app.prepare(archive, version: two) }
            #expect(stand.installed == "0.1" && stand.beside == ["Mast.app"] && app.ready == nil && !stand.has(archive))
            #expect(Files.names(in: stand.places.updates).isEmpty)
        }
        let changed = try stand.app("changed/Mast.app", version: "0.2")
        try stand.file("changed/Mast.app/Contents/Resources/words", "other words")
        try refused(changed, .wrongSignature)
        let added = try stand.app("added/Mast.app", version: "0.2")
        try stand.file("added/Mast.app/Contents/Resources/more", "more")
        try refused(added, .wrongSignature)
        let unsigned = try stand.app("unsigned/Mast.app", version: "0.2")
        try FileManager.default.removeItem(at: unsigned.appending(path: "Contents/_CodeSignature"))
        try refused(unsigned, .wrongSignature)
        try refused(stand.app("other/Mast.app", version: "0.2", identifier: "test.other"), .wrongSignature)
        try refused(stand.app("version/Mast.app", version: "0.3"), .wrongApp)
        // Ad hoc is no team at all, so nothing that a stranger signs so gets past the requirement of a release.
        let release = stand.installer(requirement: Signature.requirement(team: "ABCDE12345"))
        let archive = try stand.image(with: stand.app("adhoc/Mast.app", version: "0.2"))
        #expect(throws: UpdateProblem.wrongSignature) { try release.prepare(archive, version: two) }
        #expect(throws: UpdateProblem.unsigned) { try stand.installer(requirement: nil).prepare(archive, version: two) }
        // The app for the other build, and one for a macOS that this Mac doesn't have.
        try refused(stand.app("intel/Mast.app", version: "0.2", build: "x86_64"), .wrongBuild)
        try refused(stand.app("later/Mast.app", version: "0.2", system: "99.0"), .needsMacOS("99.0"))
        #expect(throws: UpdateProblem.damaged) { try app.prepare(stand.file("bad.dmg", "no image"), version: two) }
        #expect(Signature.team(of: stand.root.appending(path: "Apps/Mast.app")) == nil)
    }

    @Test func looksAgainBeforeTheExchange() throws {
        let stand = try Stand(), app = stand.installer()
        try stand.app("Apps/Mast.app", version: "0.1")
        try app.prepare(stand.image(with: stand.app("new/Mast.app", version: "0.2")), version: Version("0.2")!)
        let waiting = try #require(app.journal()?.other)
        try Data("changed since".utf8).write(to: URL(filePath: waiting).appending(path: "Contents/Resources/words"))
        #expect(throws: UpdateProblem.wrongSignature) { try app.exchange(isRunning: never) }
        #expect(stand.installed == "0.1" && stand.beside == ["Mast.app"] && app.ready == nil)
    }

    /// The Mac goes off at each step. Whatever starts next finds a whole app and ends with one.
    @Test func survivesAnInterruptionAtEachStep() throws {
        let stand = try Stand(), app = stand.installer()
        try stand.app("Apps/Mast.app", version: "0.1")
        // While it loads or unpacks:
        try stand.file("Support/App/Updates/Mast-0.2-arm64.dmg", "half a file")
        let stray = "Apps/.Mast-\(UUID().uuidString).app"
        try stand.file("\(stray)/Contents/Info.plist", "half")
        #expect(app.recover() == .nothing)
        #expect(stand.beside == ["Mast.app"] && Files.names(in: stand.places.updates).isEmpty)

        // Written down as exchanging, and not done yet:
        try app.prepare(stand.image(with: stand.app("new/Mast.app", version: "0.2")), version: Version("0.2")!)
        var journal = try #require(app.journal())
        journal.phase = .exchanging
        try app.write(journal)
        #expect(stand.installed == "0.1" && app.recover() == .ready("0.2") && app.ready == "0.2")

        // Exchanged, and not written down:
        try app.exchange(isRunning: never)
        journal.phase = .exchanging
        try app.write(journal)
        #expect(stand.installed == "0.2" && stand.installer(running: "0.2").recover() == .updated(from: "0.1", to: "0.2"))
        #expect(stand.beside == ["Mast.app"])
    }

    @Test func aProgramThatStartsMeanwhileGetsTheOldVersionBack() throws {
        let stand = try Stand(), app = stand.installer()
        try stand.app("Apps/Mast.app", version: "0.1")
        try app.prepare(stand.image(with: stand.app("new/Mast.app", version: "0.2")), version: Version("0.2")!)
        var asked = 0
        #expect(throws: UpdateProblem.gameRunning) { try app.exchange { _ in asked += 1; return asked == 2 } }
        #expect(stand.installed == "0.1" && app.ready == "0.2" && app.recover() == .ready("0.2"))
        try app.exchange(isRunning: never)
        #expect(stand.installed == "0.2")
    }

    @Test func onlyWhereItMayWrite() throws {
        let stand = try Stand(), app = stand.installer()
        try stand.app("Apps/Mast.app", version: "0.1")
        let apps = stand.root.appending(path: "Apps").path
        chmod(apps, 0o555)
        defer { chmod(apps, 0o755) }
        #expect(throws: UpdateProblem.notWritable) { try app.canUpdate() }
        // Where macOS runs a downloaded app from, and a disk image.
        let passing = InstalledApp(bundle: URL(filePath: "/private/var/folders/x/AppTranslocation/1/d/Mast.app"), identifier: "test.mast", version: Version("0.1")!, requirement: ours)
        #expect(throws: UpdateProblem.translocated) { try Installer(places: stand.places, app: passing).canUpdate() }
        let mounted = try DiskImage(stand.image(with: stand.app("new/Mast.app", version: "0.1"))).mount(accepted: false)
        defer { mounted.eject() }
        let inImage = InstalledApp(bundle: mounted.folder.appending(path: "Mast.app"), identifier: "test.mast", version: Version("0.1")!, requirement: ours)
        #expect(throws: UpdateProblem.translocated) { try Installer(places: stand.places, app: inImage).canUpdate() }
    }

    @Test func saysHowMuchRoomItNeeds() throws {
        let stand = try Stand()
        var app = stand.installer()
        try stand.app("Apps/Mast.app", version: "0.1")
        app.free = { _ in 1000 }
        let image = try stand.image(with: stand.app("new/Mast.app", version: "0.2"))
        do { try app.prepare(image, version: Version("0.2")!); Issue.record("it had no room") } catch UpdateProblem.noSpace(let bytes) { #expect(bytes > Installer.spare) }
        #expect(stand.beside == ["Mast.app"] && app.ready == nil && !stand.has(image))
        #expect(try #require(Files.free(at: stand.root.appending(path: "not/there/yet"))) > 0)
    }

    /// On another disk than the person's folder, also one whose format can't exchange two folders in one step, and with another name.
    @Test(.timeLimit(.minutes(5)), arguments: ["APFS", "HFS+", "ExFAT"]) func onAnotherDisk(format: String) throws {
        let stand = try Stand()
        let old = try stand.app("one/Mast.app", version: "0.1"), image = try stand.image(with: stand.app("new/Mast.app", version: "0.2"))
        try stand.volume(format) { disk in
            let place = disk.appending(path: "My Mast.app")
            try Files.copyWhole(old, to: place)
            func app(_ version: String) -> Installer { Installer(places: stand.places, app: InstalledApp(bundle: place, identifier: "test.mast", version: Version(version)!, requirement: ours, build: .arm64)) }
            try app("0.1").prepare(image, version: Version("0.2")!)
            try app("0.1").exchange(isRunning: never)
            #expect(InstalledApp.version(of: place)?.description == "0.2")
            try app("0.1").goBack()
            #expect(InstalledApp.version(of: place)?.description == "0.1")
            try app("0.1").prepare(stand.image(with: stand.root.appending(path: "new/Mast.app")), version: Version("0.2")!)
            try app("0.1").exchange(isRunning: never)
            #expect(app("0.2").recover() == .updated(from: "0.1", to: "0.2"))
            #expect(try FileManager.default.contentsOfDirectory(atPath: disk.path).filter { $0.hasSuffix(".app") && !$0.hasPrefix("._") } == ["My Mast.app"])
            try Signature.check(place, requirement: ours)
        }
    }

    @Test func findsWhatWaitsAfterTheAppWasMoved() throws {
        let stand = try Stand(), app = stand.installer()
        try stand.app("Apps/Mast.app", version: "0.1")
        try app.prepare(stand.image(with: stand.app("new/Mast.app", version: "0.2")), version: Version("0.2")!)
        // Another copy that is started in between leaves it alone.
        let copy = try stand.app("Copy/Mast.app", version: "0.1")
        func at(_ url: URL, _ version: String = "0.1") -> Installer { Installer(places: stand.places, app: InstalledApp(bundle: url, identifier: "test.mast", version: Version(version)!, requirement: ours, build: .arm64)) }
        #expect(at(copy).recover() == .nothing && app.ready == "0.2")
        let moved = try stand.folder("Else").appending(path: "Games.app")
        try FileManager.default.moveItem(at: stand.root.appending(path: "Apps/Mast.app"), to: moved)
        #expect(at(moved).recover() == .ready("0.2") && stand.beside.isEmpty)
        try at(moved).exchange(isRunning: never)
        #expect(InstalledApp.version(of: moved)?.description == "0.2")
        #expect(at(moved, "0.2").recover() == .updated(from: "0.1", to: "0.2"))
        #expect(try FileManager.default.contentsOfDirectory(atPath: stand.root.appending(path: "Else").path) == ["Games.app"])
    }

    @Test func oneAtATime() throws {
        let stand = try Stand(), app = stand.installer()
        try stand.app("Apps/Mast.app", version: "0.1")
        let image = try stand.image(with: stand.app("new/Mast.app", version: "0.2")), lock = try stand.file("Support/App/Updates/.lock", "")
        let other = open(lock.path, O_RDWR)
        flock(other, LOCK_EX)
        #expect(throws: UpdateProblem.busy) { try app.prepare(image, version: Version("0.2")!) }
        close(other)
        #expect(stand.beside == ["Mast.app"])
    }

    @Test func leavesOtherFoldersAlone() throws {
        let stand = try Stand(), app = stand.installer()
        try stand.app("Apps/Mast.app", version: "0.1")
        let precious = try stand.folder("Apps/.Mast-precious.app")
        try app.write(.init(phase: .exchanged, version: "0.2", previous: "0.1", app: stand.root.appending(path: "Apps/Mast.app").path, other: precious.path))
        #expect(app.recover() == .wentBack("0.2"))
        #expect(stand.has(precious))
    }
}

@Suite(.twoAtATime) struct FeedTests {
    @Test(.timeLimit(.minutes(5))) func noReleaseIsQuiet() async throws {
        let server = try await Server()
        #expect(try await ReleaseFeed(server.page("/none", Data(), code: 404)).releases() == [])
        #expect(try await ReleaseFeed(server.page("/empty", Data("[]".utf8))).releases() == [])
        await #expect(throws: UpdateProblem.offline) { try await ReleaseFeed(server.page("/odd", Data("<html>".utf8))).releases() }
        await #expect(throws: UpdateProblem.offline) { try await ReleaseFeed(server.page("/busy", Data(), code: 503)).releases() }
        await #expect(throws: UpdateProblem.offline) { try await ReleaseFeed(URL(string: "http://example.com/x")!).releases() }
    }

    @Test(.timeLimit(.minutes(5))) func fromTheFeedToTheNewVersion() async throws {
        let stand = try Stand(), app = stand.installer(), server = try await Server()
        try stand.app("Apps/Mast.app", version: "0.1")
        let archive = try stand.image(with: stand.app("new/Mast.app", version: "0.2")), data = try Data(contentsOf: archive), name = "Mast-0.2-arm64.dmg"
        let file = server.page("/" + name, data), digest = try Files.digest(ofFile: archive), version = Version("0.2")!, zeroes = String(repeating: "0", count: 64)
        let good = server.page("/good.sha256", Data("\(digest)  \(name)\n".utf8)), other = server.page("/other.sha256", Data("\(zeroes)  \(name)\n".utf8))
        func list(_ url: URL, digest: String, sum: URL) -> Data {
            Data(#"[{"tag_name": "v0.2", "body": "New.", "draft": false, "prerelease": true, "other": 1, "assets": [{"name": "\#(name)", "size": \#(data.count), "browser_download_url": "\#(url)", "digest": "sha256:\#(digest)"}, {"name": "\#(name).sha256", "size": 90, "browser_download_url": "\#(sum)", "digest": null}]}]"#.utf8)
        }
        let feed = ReleaseFeed(server.page("/releases", list(file, digest: digest, sum: good)))
        let release = try #require(Release.newest(of: await feed.releases(), after: Version("0.1")!, for: .arm64))
        let place = app.image(version)
        #expect(place.lastPathComponent == name)
        try await feed.download(release, for: .arm64, to: place) { _ in }
        await #expect(throws: UpdateProblem.wrongBuild) { try await feed.download(release, for: .x86_64, to: place) { _ in } }
        try app.prepare(place, version: version)
        #expect(app.ready == "0.2")

        // A connection that breaks, a digest that is another, a file that isn't there: nothing is kept.
        let cut = server.page("/cut.dmg", data.prefix(data.count / 2), promised: data.count), gone = server.page("/gone", Data(), code: 404)
        let bad: [(URL, String, URL, UpdateProblem)] = [(cut, digest, good, .download), (file, zeroes, good, .damaged), (gone, digest, good, .download), (file, digest, other, .damaged), (file, digest, gone, .download)]
        for (url, digest, sum, problem) in bad {
            let broken = try #require(try JSONDecoder().decode([Release].self, from: list(url, digest: digest, sum: sum)).first)
            await #expect(throws: problem) { try await feed.download(broken, for: .arm64, to: place) { _ in } }
            #expect(!stand.has(place))
        }
    }
}

/// With MAST_IDENTITY set, the same with a real certificate: `MAST_IDENTITY=… app/build.sh test`.
@Suite(.enabled(if: ProcessInfo.processInfo.environment["MAST_IDENTITY"] != nil)) struct RealIdentityTests {
    @Test func theSameTeamAndNobodyElse() throws {
        let identity = ProcessInfo.processInfo.environment["MAST_IDENTITY"]!, stand = try Stand()
        let bundle = try stand.app("Apps/Mast.app", version: "0.1", sign: identity)
        let team = Signature.team(of: bundle) != nil
        #expect(team)
        let app = stand.installer(requirement: Signature.team(of: bundle).map(Signature.requirement(team:)))
        try app.prepare(stand.image(with: stand.app("new/Mast.app", version: "0.2", sign: identity)), version: Version("0.2")!)
        #expect(app.ready == "0.2")
        #expect(throws: UpdateProblem.wrongSignature) { try app.prepare(stand.image(with: stand.app("adhoc/Mast.app", version: "0.3")), version: Version("0.3")!) }
    }
}
