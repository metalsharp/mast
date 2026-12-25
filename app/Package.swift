// swift-tools-version: 6.2
// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
import PackageDescription

// The app comes in the two kinds that Mast has: for the main build, which needs macOS 27, and for the build for Rosetta 2, which runs on
// macOS 15 and later. app/build.sh sets MAST_BUILD.
let lowest = Context.environment["MAST_BUILD"] == "x86_64" ? "15.0" : "27.0"

// MastKit has everything that the app does, and no interface, so that the tests reach all of it. Mast is the interface.
let package = Package(
    name: "MastApp",
    platforms: [.macOS(lowest)],
    targets: [
        .target(name: "MastKit"),
        .executableTarget(name: "Mast", dependencies: ["MastKit"]),
        .testTarget(name: "MastKitTests", dependencies: ["MastKit"]),
        .testTarget(name: "MastTests", dependencies: ["Mast", "MastKit"]),
    ]
)
