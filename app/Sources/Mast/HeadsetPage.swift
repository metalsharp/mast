// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only

import AppKit
import MastKit
import SwiftUI

/// What the app knows of MetalVR and its server.
struct Headsets: Equatable {
    enum Work: Equatable { case none, loading(Double), installing, starting, stopping, settingUp }
    var installed: String?
    var runs = false
    /// SteamVR in Mast's Steam gets the headset, and SteamVR itself is installed.
    var isSetUp = false
    var hasSteamVR = false
    var work = Work.none
}

extension Model {
    func lookForServer() {
        let kit = MetalVR(places: places), steam = launcher(.steam)
        Task {
            guard let (installed, runs, setUp) = try? await Command.aside({ (kit.installed, kit.installed != nil && MetalVR.isRunning(), steam.map { MetalVR.isSetUp($0.root) } ?? false) }) else { return }
            var now = vr
            (now.installed, now.runs, now.isSetUp) = (installed, runs, setUp)
            now.hasSteamVR = libraries?.contains { Files.isFile($0.steamapps.appending(path: "appmanifest_\(MetalVR.steamVR).acf")) } ?? false
            if now != vr { vr = now }
            // Mullion shares textures between programs only while there is a headset to show them.
            if settings.vr.on != runs { settings.vr.on = runs }
            if runs { HeadsetPanel.begin(self) }
        }
    }

    private func work(_ kind: Headsets.Work, _ work: @escaping @Sendable () throws -> Void) {
        guard vr.work == .none else { return }
        (vr.work, trouble) = (kind, nil)
        Task {
            do { try await Command.aside(work) } catch { trouble = Self.text(error) }
            vr.work = .none
            lookForServer()
        }
    }

    func installVR() {
        guard vr.work == .none else { return }
        (vr.work, trouble) = (.loading(0), nil)
        let kit = MetalVR(places: places), place = places.support.appending(path: ".\(MetalVR.release.name)")
        Task {
            do {
                try await ReleaseFeed().download(MetalVR.release, to: place) { done in
                    Task { @MainActor in if case .loading(let shown) = self.vr.work, done - shown >= 0.01 { self.vr.work = .loading(done) } }
                }
                vr.work = .installing
                try await Command.aside { try kit.install(place) }
            } catch { trouble = Self.text(error) }
            try? FileManager.default.removeItem(at: place)
            vr.work = .none
            lookForServer()
        }
    }
    func removeVR() { let kit = MetalVR(places: places); work(.stopping) { kit.stop(); try kit.remove() } }
    func stopServer() { let kit = MetalVR(places: places); work(.stopping) { kit.stop() } }
    func startServer() {
        let kit = MetalVR(places: places), settings = settings.vr, logo = homeLogo()
        work(.starting) { try kit.start(settings, logo: logo) }
    }
    func setUpSteamVR() {
        guard let framework, let steam = launcher(.steam) else { trouble = L("vr.nosteam"); return }
        let kit = MetalVR(places: places)
        work(.settingUp) { try kit.setUp(steam, framework: framework) }
    }
    /// Asks Mast's Steam to install SteamVR, or to start it.
    func openSteamVR() {
        guard let framework, let steam = launcher(.steam) else { trouble = L("vr.nosteam"); return }
        let arguments = vr.hasSteamVR ? ["-applaunch", MetalVR.steamVR] : ["steam://install/\(MetalVR.steamVR)"]
        run(framework.process(for: Start(steam, arguments: arguments), settings: settings, places: places), name: "SteamVR", launcher: .steam)
    }
    /// macOS asks for an administrator's password in Terminal, where the person sees what for.
    func liftDisplay(_ headset: Headset) {
        guard let command = MetalVR(places: places).displayCommand(headset) else { return }
        let file = places.support.appending(path: "Headset display.command")
        do {
            try Files.write(Data("#!/bin/zsh\n\(command)\n".utf8), to: file)
            try FileManager.default.setAttributes([.posixPermissions: 0o755], ofItemAtPath: file.path)
            NSWorkspace.shared.open(file)
        } catch { trouble = L("trouble.save") }
    }

    /// Mast's sign for the home in the headset, white on nothing as the home is dark.
    private func homeLogo() -> URL? {
        let renderer = ImageRenderer(content: HStack(spacing: 26) {
            SmallMark(size: 110)
            Text(verbatim: "Mast").font(.system(size: 84, weight: .semibold)).foregroundStyle(.white)
        }.padding(24).environment(\.paint, Paint(palette: .of(.mast, dark: true))))
        renderer.scale = 2
        let file = places.support.appending(path: "App/headset-logo.png")
        guard let image = renderer.cgImage, let data = NSBitmapImageRep(cgImage: image).representation(using: .png, properties: [:]), (try? Files.write(data, to: file)) != nil else { return nil }
        return file
    }

    private static func text(_ error: any Error) -> String {
        switch error as? MetalVR.Problem {
        case .damaged: L("problem.damaged")
        case .notInstalled: L("vr.absent")
        case .steamRuns: L("vr.steamruns")
        case .noSteam: L("vr.nosteam")
        case .noSteamVR: L("vr.nosteamvr")
        case .didNotStart: L("vr.notstarted")
        case .registry, .files: L("problem.files")
        case nil: UpdatesPage.text(error as? UpdateProblem ?? .files)
        }
    }
}

struct HeadsetPage: View {
    @Environment(\.paint) private var paint
    @Environment(Model.self) private var model
    @Held private var client = ""
    /// The person wants another headset than the one that they chose.
    @Held private var chooses = false

    var body: some View {
        let vr = model.vr, headset = model.settings.vr.headset
        Page(title: L("vr.title"), text: L("vr.text")) {
            server(vr, headset)
            if let headset, !chooses {
                Table {
                    Row(title: headset.name, text: L(headset.isWireless ? "vr.wireless" : "vr.cable"), mark: .full) {
                        Button(L("vr.change")) { chooses = true }.buttonStyle(SkeletonButton()).disabled(vr.runs)
                    }
                }
            } else {
                Part(title: L("vr.headset"), text: L("vr.headset.text")) {
                    Cells(options: Headset.allCases.map { .init(id: $0.rawValue, title: $0.name, text: L($0.isWireless ? "vr.wireless" : "vr.cable")) }, selected: headset?.rawValue ?? "", least: 170) { id in
                        model.settings.vr.headset = Headset(rawValue: id)
                        chooses = false
                    }
                    .disabled(vr.runs)
                }
            }
            if let headset {
                Part(title: L("vr.steps", headset.name)) { VStack(spacing: 0) { ForEach(Array(steps(headset, vr).enumerated()), id: \.offset) { n, step in one(n, step, headset, vr) } }.padding(.top, 6) }
            }
            if vr.installed != nil { Note(title: L("vr.home"), text: L("vr.home.text")) }
        }
        .onAppear { client = model.settings.vr.client; model.lookForServer() }
    }

    private func server(_ vr: Headsets, _ headset: Headset?) -> some View {
        Table {
            switch vr.work {
            case .loading(let done): StateCard(title: L("vr.loading"), sign: .busy, done: done)
            case .installing: Loading(text: L("vr.installing")).padding(14).frame(maxWidth: .infinity, alignment: .leading)
            default:
                if let version = vr.installed {
                    Row(title: "MetalVR \(version)", text: L("vr.there"), mark: .full) {
                        if version != MetalVR.version { Button(L("vr.update")) { model.installVR() }.buttonStyle(SkeletonButton()).disabled(vr.runs) }
                        SureButton(title: L("remove"), sure: L("toolkit.sure")) { model.removeVR() }.disabled(vr.work != .none)
                    }
                } else {
                    Row(title: "MetalVR", text: L("vr.get.text", MetalVR.release.size.asSize), mark: .empty) { Button(L("vr.get")) { model.installVR() }.buttonStyle(SkeletonButton(kind: .main)) }
                }
            }
            if vr.installed != nil {
                Row(title: L(vr.runs ? "vr.runs" : "vr.stopped"), text: L(headset == nil ? "vr.choose" : "vr.server.text"), mark: vr.runs ? .full : .empty) {
                    if vr.work == .starting || vr.work == .stopping { Loading(text: L(vr.work == .starting ? "vr.starting" : "vr.stopping")) }
                    else if vr.runs { Button(L("vr.stop")) { model.stopServer() }.buttonStyle(SkeletonButton()) }
                    else { Button(L("vr.start")) { model.startServer() }.buttonStyle(SkeletonButton(kind: .main)).disabled(headset == nil || vr.work != .none) }
                }
            }
        }
    }

    private enum Task { case connect, install, pair, display, steamVR, setUp, trust, play }
    private func steps(_ headset: Headset, _ vr: Headsets) -> [Task] {
        [.install, .connect] + (headset.driver == .psvr2 ? [.pair] : []) + (MetalVR(places: model.places).displayCommand(headset) != nil ? [.display] : [])
            + [.steamVR, .setUp] + (headset.isWireless ? [.trust] : []) + [.play]
    }

    @ViewBuilder private func one(_ n: Int, _ step: Task, _ headset: Headset, _ vr: Headsets) -> some View {
        switch step {
        case .install:
            Step(number: n + 1, title: L("vr.step.install"), text: L("vr.step.install.text"), mark: vr.installed == nil ? .empty : .full) {
                if vr.installed == nil { Button(L("vr.get")) { model.installVR() }.buttonStyle(SkeletonButton()).disabled(vr.work != .none) }
            }
        case .connect: Step(number: n + 1, title: L("vr.step.connect"), text: L(Self.connection(headset)), mark: .empty) {}
        case .pair:
            Step(number: n + 1, title: L("vr.step.pair"), text: L("vr.step.pair.text"), mark: .empty) {
                Button(L("vr.bluetooth")) { open("com.apple.BluetoothSettings") }.buttonStyle(SkeletonButton())
            }
        case .display:
            Step(number: n + 1, title: L("vr.step.display"), text: L("vr.step.display.text"), mark: .empty) {
                Buttons {
                    Button(L("vr.terminal")) { model.liftDisplay(headset) }.buttonStyle(SkeletonButton()).disabled(vr.installed == nil)
                    Button(L("vr.displays")) { open("com.apple.Displays-Settings.extension") }.buttonStyle(SkeletonButton())
                }
            }
        case .steamVR:
            Step(number: n + 1, title: L("vr.step.steamvr"), text: L("vr.step.steamvr.text"), mark: vr.hasSteamVR ? .full : .empty) {
                if model.launcher(.steam) == nil { Note(title: L("vr.nosteam")) } else {
                    Button(L(vr.hasSteamVR ? "vr.steamvr.start" : "vr.steamvr.get")) { model.openSteamVR() }.buttonStyle(SkeletonButton()).disabled(model.framework == nil)
                }
            }
        case .setUp:
            Step(number: n + 1, title: L("vr.step.setup"), text: L("vr.step.setup.text"), mark: vr.isSetUp ? .full : .empty) {
                if vr.work == .settingUp { Loading(text: L("vr.settingup")) } else {
                    Button(L(vr.isSetUp ? "vr.setup.again" : "vr.setup")) { model.setUpSteamVR() }.buttonStyle(SkeletonButton()).disabled(vr.installed == nil || vr.work != .none)
                }
            }
        case .trust:
            Step(number: n + 1, title: L("vr.step.trust"), text: L("vr.step.trust.text"), mark: MetalVR.isClient(model.settings.vr.client) ? .full : .empty) {
                HStack(spacing: 12) {
                    Field(title: "1234.client", text: $client).frame(width: 220).environment(\.layoutDirection, .leftToRight).onSubmit(trust)
                    Button(L("save"), action: trust).buttonStyle(SkeletonButton()).disabled(!MetalVR.isClient(client) || client == model.settings.vr.client)
                }
            }
        case .play: Step(number: n + 1, title: L("start.play"), text: L("vr.step.play.text"), mark: vr.runs ? .full : .empty, last: true) {}
        }
    }

    private func trust() { if MetalVR.isClient(client) { model.settings.vr.client = client } }
    private func open(_ pane: String) { if let url = URL(string: "x-apple.systempreferences:\(pane)") { NSWorkspace.shared.open(url) } }

    static func connection(_ headset: Headset) -> String {
        switch headset {
        case .riftCV1: "vr.connect.cv1"
        case .riftS: "vr.connect.rifts"
        case .index, .vive, .vivePro, .vivePro2: "vr.connect.lighthouse"
        case .psvr2: "vr.connect.psvr2"
        case .steamFrame: "vr.connect.frame"
        default: "vr.connect.quest"
        }
    }
}
