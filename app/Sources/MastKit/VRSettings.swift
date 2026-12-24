// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only

import Foundation

/// The headsets that MetalVR knows, by its own names for them.
public enum Headset: String, Sendable, Codable, CaseIterable, Identifiable {
    case quest3 = "quest-3", quest3s = "quest-3s", quest2 = "quest-2", questPro = "quest-pro", quest1 = "quest-1", steamFrame = "steam-frame"
    case index, vive, vivePro = "vive-pro", vivePro2 = "vive-pro-2", riftCV1 = "rift-cv1", riftS = "rift-s", psvr2

    public enum Driver: String, Sendable { case alvr, lighthouse, rift, psvr2 }

    public var id: String { rawValue }
    public var name: String {
        switch self {
        case .quest3: "Meta Quest 3"
        case .quest3s: "Meta Quest 3S"
        case .quest2: "Meta Quest 2"
        case .questPro: "Meta Quest Pro"
        case .quest1: "Oculus Quest"
        case .steamFrame: "Steam Frame"
        case .index: "Valve Index"
        case .vive: "HTC Vive"
        case .vivePro: "HTC Vive Pro"
        case .vivePro2: "HTC Vive Pro 2"
        case .riftCV1: "Oculus Rift CV1"
        case .riftS: "Oculus Rift S"
        case .psvr2: "PlayStation VR2"
        }
    }
    public var driver: Driver {
        switch self {
        case .quest3, .quest3s, .quest2, .questPro, .quest1, .steamFrame: .alvr
        case .index, .vive, .vivePro, .vivePro2: .lighthouse
        case .riftCV1, .riftS: .rift
        case .psvr2: .psvr2
        }
    }
    /// Its picture comes over Wi-Fi, to ALVR on the headset. The others hang on a cable.
    public var isWireless: Bool { driver == .alvr }
}

public struct VRSettings: Sendable, Equatable, Codable {
    /// Whether games are started for a headset.
    public var on = false
    public var headset: Headset?
    /// The name that ALVR shows in the headset, such as `1234.client`. MetalVR talks to no other.
    public var client = ""
    public init() {}
    public init(from decoder: any Decoder) throws {
        let c = try decoder.container(keyedBy: CodingKeys.self)
        on = (try? c.decodeIfPresent(Bool.self, forKey: .on)) ?? false
        headset = try? c.decodeIfPresent(Headset.self, forKey: .headset)
        client = (try? c.decodeIfPresent(String.self, forKey: .client)) ?? ""
    }
}
