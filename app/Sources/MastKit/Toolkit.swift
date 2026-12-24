// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only

import Foundation

/// Apple's D3DMetal: where the core's bridge looks for it, and how it gets there from Apple's disk image.
public struct Toolkit: Sendable {
    /// The page has a list that needs an Apple account, which is free.
    public static let downloads = URL(string: "https://developer.apple.com/download/all/?q=game%20porting%20toolkit")!
    public static let firstVersion = 4

    public enum State: Sendable, Equatable {
        case absent
        case ready(version: String)
        case tooOld(version: String)
        /// It has code for Intel's processors only.
        case noArm(version: String)
    }

    /// The framework at one of the places inside `folder` that the bridge tries.
    public static func framework(in folder: URL) -> URL? {
        for inside in ["D3DMetal.framework", "lib/external/D3DMetal.framework", "redist/lib/external/D3DMetal.framework"] {
            let framework = folder.appending(path: inside)
            if binary(framework) != nil { return framework }
        }
        return nil
    }

    static func binary(_ framework: URL) -> URL? {
        ["Versions/A/D3DMetal", "Versions/Current/D3DMetal"].map { framework.appending(path: $0) }.first { Files.isFile($0) }
    }

    public static func state(in folder: URL) -> State {
        guard let framework = framework(in: folder), let binary = binary(framework) else { return .absent }
        let info = binary.deletingLastPathComponent().appending(path: "Resources/Info.plist")
        let list = (try? Data(contentsOf: info)).flatMap { try? PropertyListSerialization.propertyList(from: $0, format: nil) as? [String: Any] }
        let version = list?["CFBundleShortVersionString"] as? String ?? "?"
        guard (Int(version.prefix { $0.isASCII && $0.isNumber }) ?? 0) >= firstVersion else { return .tooOld(version: version) }
        return hasArm(binary) ? .ready(version: version) : .noArm(version: version)
    }

    /// Whether a Mach-O file, with one part or with several, has one for arm64.
    static func hasArm(_ binary: URL) -> Bool {
        guard let file = try? FileHandle(forReadingFrom: binary), let start = try? file.read(upToCount: 4096), start.count >= 8 else { return false }
        try? file.close()
        let bytes = [UInt8](start), arm: UInt32 = 0x0100000C
        func big(_ at: Int) -> UInt32 { at + 4 <= bytes.count ? bytes[at..<at + 4].reduce(0) { $0 << 8 | UInt32($1) } : 0 }
        switch big(0) {
        case 0xCFFAEDFE: return big(4).byteSwapped == arm
        case 0xCAFEBABE: return (0..<min(Int(big(4)), 32)).contains { big(8 + 20 * $0) == arm }
        case 0xCAFEBABF: return (0..<min(Int(big(4)), 32)).contains { big(8 + 32 * $0) == arm }
        default: return false
        }
    }
}

/// The steps from Apple's disk image to a D3DMetal that games use.
public final class ToolkitSetup: @unchecked Sendable {
    public enum Problem: Error, Equatable, Sendable {
        case notTheToolkit, notMounted, wrongSignature, tooOld(String), noArm(String), notCopied, noLicence
    }

    public enum Next: Sendable, Equatable {
        /// The person has to read this and answer it.
        case licence(DiskImage.Licence)
        /// The licence can't be shown here: Finder shows it when it opens the image.
        case openInFinder(URL)
        case install
    }

    let places: Places
    /// Who has to have signed the framework. Tests have a stand-in that Apple didn't.
    let requirement: String?
    private var outer: MountedImage?
    private var inner: DiskImage?
    private var source: URL?
    private var licence: DiskImage.Licence?

    public init(places: Places, requirement: String? = Signature.apple) {
        self.places = places
        self.requirement = requirement
    }

    deinit { outer?.eject() }

    /// Whether a file is one that Apple's download page gives, by its name. What is in it is looked at by `open`.
    public static func looksRight(_ url: URL) -> Bool {
        let name = url.lastPathComponent.lowercased().replacingOccurrences(of: "_", with: " ")
        return name.hasSuffix(".dmg") && (name.contains("game porting toolkit") || name.contains("evaluation environment for windows games"))
    }

    /// Looks into what the person gave: Apple's download, the image inside it, or a volume that they opened themselves in Finder.
    public func open(_ url: URL) throws -> Next {
        close()
        if Files.isFolder(url) {
            if let next = look(in: url) { return next }
            throw Problem.notTheToolkit
        }
        guard let terms = try? DiskImage(url).terms() else { throw Problem.notTheToolkit }
        if let next = ask(DiskImage(url), terms) { return next }
        guard let mounted = try? DiskImage(url).mount(accepted: false) else { throw Problem.notMounted }
        outer = mounted
        if let next = look(in: mounted.folder) { return next }
        close()
        throw Problem.notTheToolkit
    }

    private func look(in folder: URL) -> Next? {
        if Toolkit.framework(in: folder) != nil { source = folder; return .install }
        for name in Files.names(in: folder) where name.lowercased().hasSuffix(".dmg") {
            let image = DiskImage(folder.appending(path: name))
            if let terms = try? image.terms(), Self.looksRight(image.url), let next = ask(image, terms) { return next }
        }
        return nil
    }

    private func ask(_ image: DiskImage, _ terms: DiskImage.Terms) -> Next? {
        switch terms {
        case .none: return nil
        case .unreadable: return .openInFinder(image.url)
        case .licence(let licence):
            inner = image
            self.licence = licence
            return .licence(licence)
        }
    }

    /// Copies the framework to Mast's folder. `accepted` is true only when the person has agreed to the licence that `open` gave.
    public func install(accepted: Bool) throws {
        defer { close() }
        var mounted: MountedImage?
        defer { mounted?.eject() }
        var volume = source
        if let inner {
            guard accepted else { throw Problem.noLicence }
            guard let image = try? inner.mount(accepted: true) else { throw Problem.notMounted }
            mounted = image
            volume = image.folder
        }
        guard let volume, let framework = Toolkit.framework(in: volume) else { throw Problem.notTheToolkit }
        guard (try? Signature.check(framework, requirement: requirement)) != nil else { throw Problem.wrongSignature }
        switch Toolkit.state(in: volume) {
        case .ready: break
        case .absent: throw Problem.notTheToolkit
        case .tooOld(let version): throw Problem.tooOld(version)
        case .noArm(let version): throw Problem.noArm(version)
        }
        Self.cleanUp(places)
        let new = places.support.appending(path: ".D3DMetal-\(UUID().uuidString)")
        do {
            try FileManager.default.createDirectory(at: new, withIntermediateDirectories: true)
            let copy = new.appending(path: "D3DMetal.framework")
            try Files.copyWhole(framework, to: copy)
            for name in ["License.rtf", "Acknowledgements.rtf"] {
                if let from = Self.document(name, in: volume) { try Files.copyWhole(from, to: new.appending(path: name)) }
            }
            // Apple's terms go with the framework in any case.
            if let licence, !Files.isFile(new.appending(path: "License.rtf")) {
                try licence.text.write(to: new.appending(path: licence.isRTF ? "License.rtf" : "License.txt"))
            }
            guard try Files.digest(ofFolder: framework) == Files.digest(ofFolder: copy) else { throw Problem.notCopied }
            try Signature.check(copy, requirement: requirement)
            try Files.exchange(new, with: places.toolkit)
        } catch {
            try? FileManager.default.removeItem(at: new)
            throw error as? Problem ?? Problem.notCopied
        }
        // After an exchange this is the earlier one.
        try? FileManager.default.removeItem(at: new)
    }

    static func document(_ name: String, in volume: URL) -> URL? {
        for folder in ["", "redist", "redist/lib/external"] {
            let place = folder.isEmpty ? volume : volume.appending(path: folder)
            if let there = Files.names(in: place).first(where: { $0.caseInsensitiveCompare(name) == .orderedSame }) { return place.appending(path: there) }
        }
        return nil
    }

    /// Lets go of the images.
    public func close() {
        outer?.eject()
        outer = nil
        inner = nil
        source = nil
        licence = nil
    }

    /// Removes what a copy that was cut short left behind.
    public static func cleanUp(_ places: Places) {
        for name in (try? FileManager.default.contentsOfDirectory(atPath: places.support.path)) ?? [] where name.hasPrefix(".D3DMetal-") {
            try? FileManager.default.removeItem(at: places.support.appending(path: name))
        }
    }

    /// Takes D3DMetal away again.
    public static func remove(_ places: Places) throws { try FileManager.default.removeItem(at: places.toolkit) }
}
