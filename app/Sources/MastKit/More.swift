// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only

import Foundation

/// The rest of what a person can set for all games or for one, by variables that the engines read. `nil` is not chosen: a game has
/// then what all games have, and all games have what the engine does by itself.
public struct More: Sendable, Equatable, Codable {
    public enum Reflex: String, Sendable, Codable, CaseIterable { case game, on, boost, off }
    public enum HUD: String, Sendable, Codable, CaseIterable { case usual, rate, memory, everything }

    /// Frames in a second, 0 for no limit.
    public var frameLimit: Int?
    /// How much larger MetalFX makes the picture, 0 for not at all.
    public var metalFX: Double?
    public var reflex: Reflex?
    public var hud: HUD?
    /// Mullion's own three.
    public var saver: Bool?
    public var ready: Bool?
    public var log: Bool?
    public var variables: [String: String] = [:]

    public static let limits = [30, 60]
    public static let factors = [1.5, 1.75, 2]

    public init() {}
    public var isEmpty: Bool { self == More() }

    /// One bad value doesn't cost the others.
    public init(from decoder: any Decoder) throws {
        let c = try decoder.container(keyedBy: CodingKeys.self)
        frameLimit = (try? c.decodeIfPresent(Int.self, forKey: .frameLimit)).flatMap { (0...1000).contains($0) ? $0 : nil }
        metalFX = (try? c.decodeIfPresent(Double.self, forKey: .metalFX)).flatMap { $0 == 0 || (1...4).contains($0) ? $0 : nil }
        reflex = try? c.decodeIfPresent(Reflex.self, forKey: .reflex)
        hud = try? c.decodeIfPresent(HUD.self, forKey: .hud)
        saver = try? c.decodeIfPresent(Bool.self, forKey: .saver)
        ready = try? c.decodeIfPresent(Bool.self, forKey: .ready)
        log = try? c.decodeIfPresent(Bool.self, forKey: .log)
        variables = ((try? c.decodeIfPresent([String: String].self, forKey: .variables)) ?? [:]).filter { Self.isVariable($0.key, $0.value) }
    }

    /// These over those of all games.
    public func over(_ general: More) -> More {
        var all = general
        if let frameLimit { all.frameLimit = frameLimit }
        if let metalFX { all.metalFX = metalFX }
        if let reflex { all.reflex = reflex }
        if let hud { all.hud = hud }
        if let saver { all.saver = saver }
        if let ready { all.ready = ready }
        if let log { all.log = log }
        all.variables.merge(variables) { _, own in own }
        return all
    }

    /// The engines' own names only, as app/CORE.md has them: a choice is no way to give a process DYLD_… or the like.
    public static let prefixes = ["MULLION_", "DXVK_", "VKD3D_", "MVK_CONFIG_", "METALSHARP_", "WINEMETALGL_", "METALCL_", "D3DM_", "MTL_HUD_"]

    public static func isVariable(_ name: String, _ value: String) -> Bool {
        prefixes.contains { name.hasPrefix($0) && name.count > $0.count } && name.utf8.count <= 100 && value.utf8.count <= 2000 && LineFile.canHold(value)
            && name.utf8.allSatisfy { (65...90).contains($0) || (48...57).contains($0) || $0 == 95 }
    }

    /// `NAME=value` as a person types it, with or without quotes around the value.
    public static func variable(_ text: String) -> (name: String, value: String)? {
        let text = text.trimmingCharacters(in: .whitespaces)
        guard let equals = text.firstIndex(of: "=") else { return nil }
        let name = String(text[..<equals])
        var value = String(text[text.index(after: equals)...])
        if value.count >= 2, value.first == "\"", value.last == "\"" { value = String(value.dropFirst().dropLast()) }
        return isVariable(name, value) ? (name, value) : nil
    }

    /// What the engines get. `logs` is the folder for Mullion's detailed log.
    public func environment(logs: URL) -> [String: String] {
        var all: [String: String] = [:], mullion: [String] = [], dxvk: [String] = []
        if let frameLimit, frameLimit > 0 {
            mullion += ["d3d11.preferredMaxFrameRate=\(frameLimit)", "d3d12.preferredMaxFrameRate=\(frameLimit)"]
            dxvk.append("dxvk.maxFrameRate=\(frameLimit)")
            all["VKD3D_FRAME_RATE"] = String(frameLimit)
            all["WINEMETALGL_MAX_FRAME_RATE"] = String(frameLimit)
        }
        if let metalFX, metalFX > 0 {
            mullion.append("d3d11.metalSpatialUpscaleFactor=\(metalFX)")
            dxvk.append("d3d11.metalSpatialUpscale=True")
            all["MULLION_METALFX_SPATIAL_SWAPCHAIN"] = "1"
            all["VKD3D_METALFX_SPATIAL"] = "1"
            all["WINEMETALGL_METALFX"] = String(metalFX)
        }
        switch reflex {
        case .on: all["METALSHARP_REFLEX"] = "1"
        case .boost: all["METALSHARP_REFLEX"] = "2"
        case .off: all["METALSHARP_REFLEX"] = "off"
        case .game, nil: break
        }
        switch hud {
        case .rate: all["MTL_HUD_ELEMENTS"] = "fps"
        case .memory: all["MTL_HUD_ELEMENTS"] = "fps,memory"
        case .everything:
            all["MTL_HUD_ELEMENTS"] = "device,layersize,layerscale,memory,thermal,fps,fpsgraph,frameinterval,frameintervalgraph,presentdelay,gputime,gputimeline,metalcpu,shaders,disk,framenumber"
        case .usual, nil: break
        }
        if saver == true { all["MULLION_LOSSY_TEXTURES"] = "1" }
        if ready == false { all["MULLION_RESIDENCY_HEARTBEAT"] = "0" }
        if log == true {
            for part in ["GPU", "MEMORY", "SHADER", "PRESENT"] { all["MULLION_TRACE_\(part)"] = "1" }
            all["MULLION_LOG_PATH"] = logs.path
        }
        if !mullion.isEmpty { all["MULLION_CONFIG"] = mullion.joined(separator: ";") }
        if !dxvk.isEmpty { all["DXVK_CONFIG"] = dxvk.joined(separator: ";") }
        for (name, value) in variables {
            // In these two the later option counts, so the person's own go after the switches'.
            if ["MULLION_CONFIG", "DXVK_CONFIG"].contains(name), let ours = all[name] { all[name] = "\(ours);\(value)" } else { all[name] = value }
        }
        return all
    }
}

/// An engine for one game: the first that starts after this was chosen.
public struct NextGame: Sendable, Equatable, Codable {
    public var engine: Engine
    /// Tells this choice from earlier ones, so that the core uses it once.
    public var number: Int64
    public init(engine: Engine, number: Int64 = Int64(Date().timeIntervalSince1970 * 1000)) { self.engine = engine; self.number = number }
}
