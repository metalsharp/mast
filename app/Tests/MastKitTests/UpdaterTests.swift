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
        func release(_ tag: String, pre: Bool = false, draft: Bool = false, file: String = "Mast.zip") -> Release {
            Release(tag_name: tag, body: nil, draft: draft, prerelease: pre,
                    assets: [.init(name: file, size: 1, browser_download_url: URL(string: "https://x/y")!, digest: nil)])
        }
        let all = [release("v0.2"), release("v0.3-alpha.1", pre: true), release("v0.9", draft: true), release("v0.8", file: "source.tar.gz"), release("nightly")]
        #expect(Release.newest(of: all, after: Version("0.1")!)?.tag_name == "v0.3-alpha.1")
        #expect(Release.newest(of: all, after: Version("0.3")!) == nil)
        #expect(Release.newest(of: [release("v1.1", pre: true), release("v1.0.1")], after: Version("1.0")!)?.tag_name == "v1.0.1")
    }
}

/// Signed ad hoc, as no test can have the release's identity. The requirement then names something else than the team, and all
/// that is done with it is the same.
private let ours = "identifier \"test.mast\""

extension Stand {
    @discardableResult
    func app(_ path: String, version: String, identifier: String = "test.mast", sign: String = "-") throws -> URL {
        let url = root.appending(path: path)
        try file("\(path)/Contents/Info.plist", PropertyListSerialization.data(fromPropertyList: [
            "CFBundleIdentifier": identifier, "CFBundleExecutable": "Mast", "CFBundleShortVersionString": version, "CFBundlePackageType": "APPL"], format: .xml, options: 0))
        _ = try folder("\(path)/Contents/MacOS")
        try FileManager.default.copyItem(at: URL(filePath: "/usr/bin/true"), to: url.appending(path: "Contents/MacOS/Mast"))
        try file("\(path)/Contents/Resources/words", "words of \(version)")
        try run("/usr/bin/codesign", ["--force", "--deep", "--sign", sign, url.path])
        return url
    }
    func zip(_ app: URL, _ name: String) throws -> URL {
        let url = root.appending(path: name)
        try run("/usr/bin/ditto", ["-c", "-k", "--keepParent", app.path, url.path])
        return url
    }
    func installer(running version: String = "0.1", requirement: String? = ours) -> Installer {
        Installer(places: places, app: InstalledApp(bundle: root.appending(path: "Apps/Mast.app"), identifier: "test.mast", version: Version(version)!, requirement: requirement))
    }
    var installed: String? { InstalledApp.version(of: root.appending(path: "Apps/Mast.app"))?.description }
    /// What is beside the app, hidden or not.
    var beside: [String] { ((try? FileManager.default.contentsOfDirectory(atPath: root.appending(path: "Apps").path)) ?? []).sorted() }
}

@Suite struct InstallerTests {
    private func never(_: URL) -> Bool { false }

    @Test func putsANewVersionInPlaceAndKeepsWhatAPersonSet() throws {
        let stand = try Stand()
        try stand.app("Apps/Mast.app", version: "0.1")
        try stand.file("Support/App/settings.json", #"{"theme": "red"}"#)
        let archive = try stand.zip(stand.app("new/Mast.app", version: "0.2"), "Mast-0.2.zip")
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
        try app.prepare(stand.zip(stand.app("new/Mast.app", version: "0.2"), "n.zip"), version: Version("0.2")!)
        try app.exchange(isRunning: never)
        try app.goBack()
        #expect(stand.installed == "0.1" && stand.beside == ["Mast.app"] && app.recover() == .nothing)
    }

    @Test func waitsForAGame() throws {
        let stand = try Stand(), app = stand.installer()
        try stand.app("Apps/Mast.app", version: "0.1")
        try app.prepare(stand.zip(stand.app("new/Mast.app", version: "0.2"), "n.zip"), version: Version("0.2")!)
        #expect(throws: UpdateProblem.gameRunning) { try app.exchange { _ in true } }
        #expect(stand.installed == "0.1" && app.ready == "0.2")
        #expect(!Processes.gameRuns(in: stand.root.appending(path: "Apps/Mast.app")))
    }

    @Test func refusesABadSignatureAndAnotherApp() throws {
        let stand = try Stand(), app = stand.installer()
        try stand.app("Apps/Mast.app", version: "0.1")
        let two = Version("0.2")!
        func refused(_ new: URL, _ problem: UpdateProblem) throws {
            let archive = try stand.zip(new, "n.zip")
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
        let archive = try stand.zip(stand.app("adhoc/Mast.app", version: "0.2"), "a.zip")
        #expect(throws: UpdateProblem.wrongSignature) { try release.prepare(archive, version: two) }
        #expect(throws: UpdateProblem.unsigned) { try stand.installer(requirement: nil).prepare(archive, version: two) }
        #expect(throws: UpdateProblem.damaged) { try app.prepare(stand.file("bad.zip", "PK no zip"), version: two) }
        #expect(Signature.team(of: stand.root.appending(path: "Apps/Mast.app")) == nil)
    }

    @Test func looksAgainBeforeTheExchange() throws {
        let stand = try Stand(), app = stand.installer()
        try stand.app("Apps/Mast.app", version: "0.1")
        try app.prepare(stand.zip(stand.app("new/Mast.app", version: "0.2"), "n.zip"), version: Version("0.2")!)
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
        try stand.file("Support/App/Updates/Mast-0.2.zip", "half a file")
        try stand.file("Support/App/Updates/New-1/Mast.app/Contents/Info.plist", "half")
        let stray = "Apps/.Mast-\(UUID().uuidString).app"
        try stand.file("\(stray)/Contents/Info.plist", "half")
        #expect(app.recover() == .nothing)
        #expect(stand.beside == ["Mast.app"] && Files.names(in: stand.places.updates).isEmpty)

        // Written down as exchanging, and not done yet:
        try app.prepare(stand.zip(stand.app("new/Mast.app", version: "0.2"), "n.zip"), version: Version("0.2")!)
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

    @Test func leavesOtherFoldersAlone() throws {
        let stand = try Stand(), app = stand.installer()
        try stand.app("Apps/Mast.app", version: "0.1")
        let precious = try stand.folder("Apps/.Mast-precious.app")
        try app.write(.init(phase: .exchanged, version: "0.2", previous: "0.1", app: stand.root.appending(path: "Apps/Mast.app").path, other: precious.path))
        #expect(app.recover() == .wentBack("0.2"))
        #expect(stand.has(precious))
    }
}

@Suite struct FeedTests {
    @Test(.timeLimit(.minutes(1))) func noReleaseIsQuiet() async throws {
        let server = try await Server()
        #expect(try await ReleaseFeed(server.page("/none", Data(), code: 404)).releases() == [])
        #expect(try await ReleaseFeed(server.page("/empty", Data("[]".utf8))).releases() == [])
        await #expect(throws: UpdateProblem.offline) { try await ReleaseFeed(server.page("/odd", Data("<html>".utf8))).releases() }
        await #expect(throws: UpdateProblem.offline) { try await ReleaseFeed(server.page("/busy", Data(), code: 503)).releases() }
        await #expect(throws: UpdateProblem.offline) { try await ReleaseFeed(URL(string: "http://example.com/x")!).releases() }
    }

    @Test(.timeLimit(.minutes(1))) func fromTheFeedToTheNewVersion() async throws {
        let stand = try Stand(), app = stand.installer(), server = try await Server()
        try stand.app("Apps/Mast.app", version: "0.1")
        let archive = try stand.zip(stand.app("new/Mast.app", version: "0.2"), "n.zip"), data = try Data(contentsOf: archive)
        let file = server.page("/Mast-0.2.zip", data)
        func list(_ url: URL, digest: String) -> Data {
            Data(#"[{"tag_name": "v0.2", "body": "New.", "draft": false, "prerelease": true, "other": 1, "assets": [{"name": "Mast-0.2.zip", "size": \#(data.count), "browser_download_url": "\#(url)", "digest": "sha256:\#(digest)"}]}]"#.utf8)
        }
        let digest = try Files.digest(ofFile: archive), version = Version("0.2")!
        let feed = ReleaseFeed(server.page("/releases", list(file, digest: digest)))
        let release = try #require(Release.newest(of: await feed.releases(), after: Version("0.1")!))
        let place = app.archive(version)
        try await feed.download(release.archive!, to: place) { _ in }
        try app.prepare(place, version: version)
        #expect(app.ready == "0.2")

        // A connection that breaks, a digest that is another, a file that isn't there: nothing is kept.
        let cut = server.page("/cut.zip", data.prefix(data.count / 2), promised: data.count)
        let bad: [(URL, String, UpdateProblem)] = [(cut, digest, .download), (file, String(repeating: "0", count: 64), .damaged), (server.page("/gone", Data(), code: 404), digest, .download)]
        for (url, digest, problem) in bad {
            let broken = try #require(try JSONDecoder().decode([Release].self, from: list(url, digest: digest)).first?.archive)
            await #expect(throws: problem) { try await feed.download(broken, to: place) { _ in } }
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
        try app.prepare(stand.zip(stand.app("new/Mast.app", version: "0.2", sign: identity), "n.zip"), version: Version("0.2")!)
        #expect(app.ready == "0.2")
        #expect(throws: UpdateProblem.wrongSignature) { try app.prepare(stand.zip(stand.app("adhoc/Mast.app", version: "0.3"), "a.zip"), version: Version("0.3")!) }
    }
}
