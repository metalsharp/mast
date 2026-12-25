// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only

import AppKit
import MastKit
import SwiftUI

/// How new this Mast is and what to do about it, on top; then what it is made of, as an update brings all of it.
struct UpdatesPage: View {
    @Environment(\.paint) private var paint
    @Environment(Model.self) private var model

    var body: some View {
        @Bindable var model = model
        Page(title: L("updates.title"), text: L("updates.text")) {
            card
            if let around = model.around { surroundings(around) }
            if let release = model.release, let body = release.body, !body.isEmpty {
                Part(title: L("updates.new", release.version?.description ?? release.tag_name)) {
                    Text(verbatim: String(body.prefix(4000))).font(Face.text).foregroundStyle(paint.soft).lineSpacing(3).textSelection(.enabled).fixedSize(horizontal: false, vertical: true)
                }
            }
            Table {
                Toggle(isOn: $model.settings.automaticUpdates) { Words(title: L("updates.auto"), text: L("updates.auto.text")) }.toggleStyle(SkeletonToggle()).padding(14)
            }
            Part(title: L("updates.parts")) { parts }
        }
    }

    @ViewBuilder private var card: some View {
        let updated = model.updated.map { L("updates.updated", $0) }
        switch model.update {
        case .idle: StateCard(title: L("updates.current", model.appVersion), text: updated, sign: .mark(.full)) { check }
        case .asking: StateCard(title: L("updates.current", model.appVersion), text: L("updates.asking"), sign: .busy)
        case .noRelease: StateCard(title: L("updates.none"), text: L("updates.none.text"), sign: .mark(.empty)) { check }
        case .newest: StateCard(title: L("updates.uptodate", model.appVersion), text: updated, sign: .mark(.full)) { check }
        case .offline: StateCard(title: L("updates.offline"), text: L("updates.offline.text"), sign: .mark(.empty)) { check }
        case .found(let release):
            StateCard(title: L("updates.found", release.version?.description ?? ""), text: release.image(for: model.build).map { L("updates.found.text", $0.size.asSize) }, sign: .mark(.half), lit: true) {
                Button(L("updates.now")) { model.load(release, thenInstall: true) }.buttonStyle(SkeletonButton(kind: .main))
            }
        case .loading(let done):
            StateCard(title: L("updates.loading"), sign: .busy, done: done, lit: true) { Button(L("cancel")) { model.stopLoading() }.buttonStyle(SkeletonButton()) }
        case .checking: StateCard(title: L("updates.checking"), sign: .busy, lit: true)
        case .ready(let version):
            StateCard(title: L("updates.ready", version), text: L("updates.ready.text"), sign: .mark(.full), lit: true) {
                Button(L("updates.install")) { Task { await model.install() } }.buttonStyle(SkeletonButton(kind: .main))
            }
        case .waiting(let version, let programs):
            StateCard(title: L("updates.waiting", version), text: L("updates.waiting.text", programs.isEmpty ? L("updates.programs") : programs.joined(separator: ", ")), sign: .busy, lit: true) {
                SureButton(title: L("updates.end"), sure: L("updates.end.sure")) { model.endProgramsAndInstall() }
                Button(L("updates.later")) { model.stopWaitingForPrograms() }.buttonStyle(SkeletonButton(kind: .light))
            }
        case .installing(let version): StateCard(title: L("updates.installing", version), sign: .busy, lit: true)
        case .failed(let problem):
            StateCard(title: L("updates.failed"), text: Self.text(problem), sign: .mark(.empty), lit: true) {
                if Self.needsHand(problem) { Button(L("updates.page")) { NSWorkspace.shared.open(ReleaseFeed.page) }.buttonStyle(SkeletonButton(kind: .main)) }
                check
            }
        }
    }

    private var check: some View { Button(L("updates.check")) { Task { await model.checkForUpdates() } }.buttonStyle(SkeletonButton()) }

    private var parts: some View {
        Table {
            Row(title: L("updates.app"), text: L("updates.build.\(model.build.rawValue)")) { version(model.appVersion) }
            if let framework = model.framework {
                let inside = framework.folder.path.hasPrefix(Bundle.main.bundlePath)
                Row(title: L("updates.core"), text: inside ? L("updates.inside") : framework.folder.path) { version(model.version ?? "…") }
            }
            if let vr = model.vr.installed {
                Row(title: "MetalVR", text: L("updates.separate")) { version(vr); Button(L("show")) { model.open(.vr) }.buttonStyle(SkeletonButton(kind: .light)) }
            }
            if model.offersD3DMetal, case .ready(let toolkit) = model.toolkit {
                Row(title: "D3DMetal", text: L("updates.separate")) { version(toolkit); Button(L("show")) { model.open(.toolkit) }.buttonStyle(SkeletonButton(kind: .light)) }
            }
        }
    }
    private func version(_ text: String) -> some View { Text(verbatim: text).font(Face.mono).foregroundStyle(paint.soft) }

    /// What the new version did for what is outside the app.
    @ViewBuilder private func surroundings(_ result: Surroundings.Result) -> some View {
        let outside: String? = switch result.outside {
        case .renewed(let path): L("around.renewed", path)
        case .leftBehind(let path): L("around.left", path)
        case .foreign(let path): L("around.foreign", path)
        case nil: nil
        }
        let words = [result.apps > 0 ? L("around.apps", result.apps.asNumber) : nil, outside, result.waitsFor.isEmpty ? nil : L("around.waits", result.waitsFor.joined(separator: ", ")),
                     result.failed.isEmpty ? nil : L("around.failed", result.failed.joined(separator: ", "))].compactMap { $0 }
        if !words.isEmpty { Note(title: L("around.title"), text: words.joined(separator: "\n")) }
    }

    /// Whether a person has to put the new version in place themself.
    static func needsHand(_ problem: UpdateProblem) -> Bool {
        switch problem {
        case .unsigned, .notWritable, .notStarted: true
        default: false
        }
    }

    static func text(_ problem: UpdateProblem) -> String {
        switch problem {
        case .offline, .download: L("problem.download")
        case .damaged: L("problem.damaged")
        case .wrongSignature, .wrongApp: L("problem.signature")
        case .wrongBuild: L("problem.build")
        case .needsMacOS(let version): L("problem.macos", version)
        case .noSpace(let bytes): L("problem.space", bytes.asSize)
        case .busy: L("problem.busy")
        case .unsigned: L("problem.unsigned")
        case .notWritable: L("problem.place")
        case .translocated: L("problem.passing")
        case .gameRunning: L("problem.game")
        case .notStarted: L("problem.notstarted")
        case .files: L("problem.files")
        }
    }
}
