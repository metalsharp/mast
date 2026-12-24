// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only

import CoreGraphics
import Foundation
import ImageIO
import Testing
@testable import MastKit

@Suite struct PicturesTests {
    static func picture(_ width: Int, _ height: Int) throws -> Data {
        let space = CGColorSpace(name: CGColorSpace.sRGB)!
        let context = try #require(CGContext(data: nil, width: width, height: height, bitsPerComponent: 8, bytesPerRow: 0, space: space, bitmapInfo: CGImageAlphaInfo.noneSkipLast.rawValue))
        context.setFillColor(CGColor(red: 0.2, green: 0.4, blue: 0.8, alpha: 1))
        context.fill(CGRect(x: 0, y: 0, width: width, height: height))
        let data = NSMutableData(), to = try #require(CGImageDestinationCreateWithData(data, "public.jpeg" as CFString, 1, nil))
        CGImageDestinationAddImage(to, try #require(context.makeImage()), nil)
        #expect(CGImageDestinationFinalize(to))
        return data as Data
    }

    @Test func takesSteamsOwnInEachOfItsLayouts() throws {
        let stand = try Stand(), data = try Self.picture(60, 90), cache = "Steam/appcache/librarycache"
        for path in ["10/library_600x900.jpg", "20_library_600x900.jpg", "30/0a1b2c/library_600x900.jpg", "40/header.jpg", "10/header.jpg"] { try stand.file("\(cache)/\(path)", data) }
        let pictures = Pictures(places: stand.places, installs: [stand.root.appending(path: "Steam")], server: nil)
        let found = ["10", "20", "30", "40", "50", "../10"].map { pictures.local($0)?.path.components(separatedBy: "librarycache/").last }
        #expect(found == ["10/library_600x900.jpg", "20_library_600x900.jpg", "30/0a1b2c/library_600x900.jpg", "40/header.jpg", nil, nil])
    }

    @Test func loadsWhatIsMissingOnceAndKeepsItSmall() async throws {
        let stand = try Stand(), server = try await Server()
        let base = server.page("/apps", Data())
        server.page("/apps/10/library_600x900.jpg", try Self.picture(600, 900))
        server.page("/apps/20/header.jpg", try Self.picture(460, 215))
        server.page("/apps/40/library_600x900.jpg", Data("<html>".utf8))
        server.page("/apps/50/library_600x900.jpg", Data(), code: 500)
        let pictures = Pictures(places: stand.places, installs: [], server: base)
        let ten = try #require(await pictures.load("10")), image = try #require(Pictures.image(ten, side: 4000))
        #expect(image.width == 300 && image.height == 450 && pictures.local("10") == ten)
        #expect(await pictures.load("20") != nil)
        // None there: it isn't asked for again soon. A server in trouble is.
        for app in ["30", "40", "50"] { #expect(await pictures.load(app) == nil) }
        #expect(Files.names(in: stand.places.pictures) == ["10.jpg", "20.jpg", "30.none", "40.none"])
        server.page("/apps/30/library_600x900.jpg", try Self.picture(600, 900))
        #expect(await pictures.load("30") == nil)
        #expect(await Pictures(places: stand.places, installs: [], server: nil).load("60") == nil)
        #expect(pictures.size() > 0)
        pictures.tidy(room: 1)
        #expect(!Files.names(in: stand.places.pictures).contains("10.jpg"))
    }

    @Test func thePersonsOwnComesFirstAndStays() throws {
        let stand = try Stand(), mine = try stand.file("mine.png", try Self.picture(1200, 1800))
        try stand.file("Steam/appcache/librarycache/10/library_600x900.jpg", try Self.picture(60, 90))
        let pictures = Pictures(places: stand.places, installs: [stand.root.appending(path: "Steam")], server: nil)
        try pictures.choose(mine, for: "10")
        #expect(pictures.local("10") == pictures.own("10") && Pictures.image(pictures.own("10"), side: 9999)?.height == 450)
        pictures.clear()
        #expect(pictures.local("10") == pictures.own("10"))
        #expect(throws: (any Error).self) { try pictures.choose(stand.file("text.png", "no picture"), for: "20") }
        try pictures.forgetOwn("10")
        #expect(pictures.local("10")?.path.contains("librarycache") == true)
    }
}

@Suite struct ReportTests {
    @Test func leavesThePersonOut() throws {
        #expect(Report.clean("/Users/kim/Library kim Kimono Kim-x", home: "/Users/kim", user: "kim") == "~/Library … Kimono …-x")
        let stand = try Stand()
        try stand.file("Support/choices.conf", "choices 1\nlibrary \(NSHomeDirectory())/Games\n")
        let text = Report.text(app: "0.1", framework: nil, places: stand.places)
        #expect(text.contains("library ~/Games") && !text.contains(NSHomeDirectory()) && text.contains("== macOS"))
    }
}
