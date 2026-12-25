// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only

import Foundation

/// The two builds of Mast. An update is always of the same one.
public enum Build: String, Sendable, CaseIterable {
    /// The main build, for Apple silicon and macOS 27.
    case arm64
    /// The build that runs with Rosetta 2, for macOS 15 and later.
    case x86_64

    /// The one that this code was compiled for.
    public static var running: Build {
        #if arch(x86_64)
        .x86_64
        #else
        .arm64
        #endif
    }

    /// Which processors a Mach-O file has code for, of those two.
    static func all(in binary: URL) -> Set<Build> {
        guard let file = try? FileHandle(forReadingFrom: binary), let start = try? file.read(upToCount: 4096), start.count >= 8 else { return [] }
        try? file.close()
        let bytes = [UInt8](start)
        func big(_ at: Int) -> UInt32 { at + 4 <= bytes.count ? bytes[at..<at + 4].reduce(0) { $0 << 8 | UInt32($1) } : 0 }
        let numbers: [UInt32] = switch big(0) {
        case 0xCFFAEDFE: [big(4).byteSwapped]
        case 0xCAFEBABE: (0..<min(Int(big(4)), 32)).map { big(8 + 20 * $0) }
        case 0xCAFEBABF: (0..<min(Int(big(4)), 32)).map { big(8 + 32 * $0) }
        default: []
        }
        return Set(numbers.compactMap { [0x0100000C: Build.arm64, 0x01000007: .x86_64][$0] })
    }

    static func library(in framework: URL) -> URL { framework.appending(path: "Versions/A/Libraries/libmast.dylib") }

    /// Which build a framework is, by the library that has the core.
    public static func of(framework: URL) -> Build? {
        let all = all(in: library(in: framework))
        return all.count == 1 ? all.first : nil
    }

    /// Which build an app is: by the framework in it, then by what app/build.sh wrote down, then by its own code.
    public static func of(app: URL) -> Build? {
        if let inner = of(framework: app.appending(path: "Contents/Frameworks/mast.framework")) { return inner }
        let info = InstalledApp.info(app)
        if let told = (info["MastBuild"] as? String).flatMap(Build.init) { return told }
        guard let name = info["CFBundleExecutable"] as? String else { return nil }
        let own = all(in: app.appending(path: "Contents/MacOS/" + name))
        return own.count == 1 ? own.first : nil
    }
}
