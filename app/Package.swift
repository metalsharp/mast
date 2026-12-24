// swift-tools-version: 6.2
// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
import PackageDescription

// MastKit has everything that the app does, and no interface, so that the tests reach all of it. Mast is the interface.
let package = Package(
    name: "MastApp",
    platforms: [.macOS("27.0")],
    targets: [
        .target(name: "MastKit"),
        .executableTarget(name: "Mast", dependencies: ["MastKit"]),
        .testTarget(name: "MastKitTests", dependencies: ["MastKit"]),
        .testTarget(name: "MastTests", dependencies: ["Mast", "MastKit"]),
    ]
)
