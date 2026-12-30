// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only

import AppKit
import MastKit
import SwiftUI
import UniformTypeIdentifiers

/// Where files are dropped, or chosen by a click.
struct DropFrame: View {
    @Environment(\.paint) private var paint
    let title: String
    let text: String
    let press: () -> Void
    let drop: ([URL]) -> Void
    @Held private var over = false
    var body: some View {
        Button(action: press) {
            Words(title: title, text: text).multilineTextAlignment(.leading)
                .padding(18).frame(maxWidth: .infinity, alignment: .leading)
                .framed(over ? paint.path : paint.soft, width: over ? 1.5 : 1, dash: true)
        }
        .buttonStyle(PlainPress())
        .dropDestination(for: URL.self) { urls, _ in drop(urls); return true } isTargeted: { over = $0 }
    }
}

struct EnginesPage: View {
    @Environment(\.paint) private var paint
    @Environment(Model.self) private var model
    @Held private var name = ""
    @Held private var files: [URL] = []
    @Held private var folder: URL?
    @Held private var override = true
    @Held private var problem: String?
    @Held private var busy = false

    var body: some View {
        Page(title: L("engines.title"), text: L("engines.text")) {
            if let framework = model.framework, !framework.readsEngines { Note(title: L("honest.engine"), text: L("honest.engine.text")) }
            if !model.own.isEmpty { VStack(spacing: 10) { ForEach(model.own) { OwnEngineView(engine: $0) } } }
            if model.own.contains(where: \.isRuntime), model.framework?.readsRuntimes == false { Note(title: L("honest.engine"), text: L("honest.engine.text")) }
            Part(title: L("engines.new"), text: L("engines.new.text")) {
                Field(title: L("engines.name"), text: $name)
                DropFrame(title: L("engines.dlls"), text: files.isEmpty ? L("engines.dlls.text") : files.map(\.lastPathComponent).joined(separator: ", "), press: pick) { add($0) }
                Table {
                    Row(title: L("engines.path"), text: folder?.path ?? L("engines.path.own")) {
                        Button(L("choose")) { if let picked = model.pickFolder() { folder = picked } }.buttonStyle(SkeletonButton())
                    }
                    Toggle(isOn: $override) { Words(title: L("engines.override"), text: L("engines.override.text")) }.toggleStyle(SkeletonToggle()).padding(14)
                }
                if !files.isEmpty { Note(title: L("engines.trust"), text: L("engines.trust.text")) }
                if let problem { Note(title: L("trouble.title"), text: problem) }
                if busy { Loading(text: L("engines.copying")) } else {
                    Button(L("engines.make")) { make() }.buttonStyle(SkeletonButton(kind: .main)).disabled(files.isEmpty || name.trimmingCharacters(in: .whitespaces).isEmpty)
                }
            }
        }
    }

    private func add(_ urls: [URL]) {
        files += urls.filter { !files.contains($0) }
        problem = nil
    }
    private func pick() { add(pickDLLs()) }
    private func make() {
        busy = true
        let (name, folder, files, override) = (name, folder, files, override)
        Task {
            problem = await model.changeEngines { _ = try $0.make(name: name, folder: folder, from: files, override: override) }
            busy = false
            if problem == nil { (self.name, self.files, self.folder, self.override) = ("", [], nil, true) } else { self.files = [] }
        }
    }
}

@MainActor func pickDLLs() -> [URL] {
    let panel = NSOpenPanel()
    panel.allowsMultipleSelection = true
    panel.canChooseDirectories = true
    return panel.runModal() == .OK ? panel.urls : []
}

struct OwnEngineView: View {
    @Environment(\.paint) private var paint
    @Environment(Model.self) private var model
    let engine: OwnEngine
    @Held private var problem: String?
    @Held private var sure = false
    @Held private var name: String?

    var body: some View {
        let chosen = model.settings.engine == .own(engine.id)
        Fold(id: "engine \(engine.id)", title: engine.name, text: engine.missing.isEmpty ? L(engine.isRuntime ? "engine.runtime" : "engine.own") : L("engine.own.missing", engine.missing.joined(separator: ", ")), note: chosen ? L("engines.chosen") : nil) {
            Table {
                if !chosen {
                    Row(title: L("graphics.all"), text: L("graphics.all.text")) {
                        Button(L("engines.use")) { model.settings.engine = .own(engine.id) }.buttonStyle(SkeletonButton(kind: .main)).disabled(!engine.missing.isEmpty)
                    }
                }
                if name != nil {
                    HStack(spacing: 12) {
                        Field(title: L("engines.name"), text: Binding(get: { name ?? "" }, set: { name = $0 }))
                        Button(L("save")) { rename() }.buttonStyle(SkeletonButton())
                    }
                    .padding(14)
                }
                ForEach([(engine.program, false), (engine.narrow, true)].filter { !$0.0.isEmpty }, id: \.1) { list, narrow in
                    VStack(alignment: .leading, spacing: 6) {
                        Text(verbatim: L(narrow ? "engines.narrow" : "engines.wide")).font(Face.small).foregroundStyle(paint.soft)
                        ForEach(list, id: \.self) { dll in
                            HStack {
                                Text(verbatim: dll).font(Face.mono).foregroundStyle(paint.ink)
                                Spacer()
                                if !engine.isRuntime {
                                    Button(L("remove")) { change { try $0.remove(dll, narrow: narrow, from: &$1) } }.buttonStyle(SkeletonButton(kind: .quiet))
                                        .accessibilityLabel(Text(verbatim: "\(L("remove")) \(dll)"))
                                }
                            }
                        }
                    }
                    .padding(14)
                }
                Row(title: L("engines.path"), text: engine.folder.path) {
                    Button(L("change")) { if let folder = model.pickFolder() { change { try $0.move(&$1, to: folder) } } }.buttonStyle(SkeletonButton())
                }
                Toggle(isOn: Binding(get: { engine.override }, set: { on in change { $1.override = on; try $0.save($1) } })) {
                    Words(title: L("engines.override"), text: L("engines.override.text"))
                }
                .toggleStyle(SkeletonToggle()).padding(14)
                Buttons {
                    if !engine.isRuntime {
                        Button(L("engines.add")) { let urls = pickDLLs(); if !urls.isEmpty { change { try $0.add(urls, to: &$1) } } }.buttonStyle(SkeletonButton())
                    }
                    Button(L("rename")) { name = name == nil ? engine.name : nil }.buttonStyle(SkeletonButton())
                    Button(L(sure ? "engines.sure" : "engines.delete")) {
                        if sure { Task { problem = await model.delete(engine) } } else { sure = true }
                    }
                    .buttonStyle(SkeletonButton(kind: sure ? .main : .normal))
                    .onHover { if !$0 { sure = false } }
                }
                .padding(14).frame(maxWidth: .infinity, alignment: .leading)
            }
            if let problem { Note(title: L("trouble.title"), text: problem) }
        }
    }

    private func rename() {
        let new = (name ?? "").trimmingCharacters(in: .whitespacesAndNewlines)
        change { $1.name = new; try $0.save($1) }
        name = nil
    }
    private func change(_ work: @escaping @Sendable (OwnEngines, inout OwnEngine) throws -> Void) {
        let engine = engine
        Task { problem = await model.changeEngines { var changed = engine; try work($0, &changed) } }
    }
}

struct ToolkitPage: View {
    @Environment(\.paint) private var paint
    @Environment(Model.self) private var model
    /// The person wants another version beside the one that is there.
    @Held private var adds = false

    private var version: String? { if case .ready(let version) = model.toolkit { version } else { nil } }

    var body: some View {
        Page(title: L("toolkit.title"), text: L("toolkit.text")) {
            state
            if version == nil || adds || model.toolkitStep != .idle && model.toolkitStep != .done {
                VStack(spacing: 0) {
                    Step(number: 1, title: L("toolkit.get"), text: L("toolkit.get.text"), mark: past(1) ? .full : .empty) {
                        if !past(1) {
                            Button(L("toolkit.get.button")) { model.getToolkit() }.buttonStyle(SkeletonButton(kind: .main))
                            if model.watchesDownloads { Note(title: L("toolkit.watching"), text: L("toolkit.watching.text")) }
                        }
                    }
                    Step(number: 2, title: L("toolkit.open"), text: L("toolkit.open.text"), mark: past(2) ? .full : .empty) {
                        if model.toolkitStep == .opening { Loading(text: L("toolkit.opening")) } else if !past(2) {
                            DropFrame(title: L("toolkit.drop"), text: L("toolkit.drop.text"), press: model.chooseToolkit) { if let url = $0.first { model.openToolkit(url) } }
                        }
                        if case .failed(let problem) = model.toolkitStep { Note(title: L("trouble.title"), text: Self.text(problem)) }
                    }
                    Step(number: 3, title: L("toolkit.licence"), text: L("toolkit.licence.text"), mark: past(3) ? .full : .empty) {
                        if case .licence(let licence) = model.toolkitStep {
                            LicenceText(licence: licence, ink: paint.palette.ink).frame(height: 300).framed(paint.ink)
                            Buttons {
                                Button(L("toolkit.agree")) { model.installToolkit(accepted: true) }.buttonStyle(SkeletonButton(kind: .main))
                                Button(L("toolkit.disagree")) { model.declineToolkit() }.buttonStyle(SkeletonButton())
                            }
                        }
                        if case .finder(let image) = model.toolkitStep {
                            Note(title: L("toolkit.finder"), text: L("toolkit.finder.text"))
                            Button(L("toolkit.finder.button")) { NSWorkspace.shared.open(image) }.buttonStyle(SkeletonButton(kind: .main))
                        }
                    }
                    Step(number: 4, title: L("toolkit.copy"), text: L("toolkit.copy.text"), mark: .empty, last: true) {
                        if model.toolkitStep == .copying { Loading(text: L("toolkit.copying")) }
                    }
                }
            }
            if model.toolkitStep == .done, adds { Button(L("toolkit.close")) { adds = false; model.toolkitStep = .idle }.buttonStyle(SkeletonButton()) }
        }
    }

    /// Whether a step is behind the person.
    private func past(_ step: Int) -> Bool {
        switch model.toolkitStep {
        case .idle, .done, .failed: false
        case .opening: step < 2
        case .licence, .finder: step < 3
        case .copying: step < 4
        }
    }

    @ViewBuilder private var state: some View {
        Table {
            switch model.toolkit {
            case .ready:
                ForEach(model.toolkits) { copy in
                    Row(title: "D3DMetal \(copy.version)", text: copy.used ? model.places.toolkit.path : nil, mark: copy.used ? .full : .empty) {
                        if copy.used { Text(verbatim: L("toolkit.used")).font(Face.small).foregroundStyle(paint.path) } else {
                            Button(L("engines.use")) { model.use(copy) }.buttonStyle(SkeletonButton(kind: .main))
                        }
                        SureButton(title: L("remove"), sure: L("toolkit.sure")) { model.remove(copy) }
                    }
                }
                Row(title: L("toolkit.another"), text: L("toolkit.versions.text", Toolkit.first())) { Button(L("toolkit.add")) { adds = true }.buttonStyle(SkeletonButton()).disabled(adds) }
                if model.settings.engine != .d3dMetal {
                    Row(title: L("toolkit.use"), text: L("engine.d3dmetal")) {
                        Button(L("engines.use")) { model.settings.engine = .d3dMetal }.buttonStyle(SkeletonButton(kind: .main))
                    }
                }
            case .absent: Row(title: L("toolkit.absent"), text: L("toolkit.absent.text"), mark: .empty) {}
            case .tooOld(let version): Row(title: L("toolkit.old", version), text: L("toolkit.old.text"), mark: .half) {}
            case .noArm(let version): Row(title: L("toolkit.old", version), text: L("toolkit.arm.text"), mark: .half) {}
            }
        }
    }

    static func text(_ problem: ToolkitSetup.Problem) -> String {
        switch problem {
        case .notTheToolkit: L("toolkit.not")
        case .notMounted: L("toolkit.notmounted")
        case .wrongSignature: L("toolkit.signature")
        case .tooOld(let version): "\(L("toolkit.old", version)). \(L("toolkit.old.text"))"
        case .noArm(let version): "\(L("toolkit.old", version)). \(L("toolkit.arm.text"))"
        case .notCopied: L("toolkit.notcopied")
        case .noLicence: L("toolkit.nolicence")
        }
    }
}

/// Apple's text as the image has it, in the theme's ink so that it reads on dark paper too.
struct LicenceText: NSViewRepresentable {
    let licence: DiskImage.Licence
    let ink: UInt32
    func makeNSView(context: Context) -> NSScrollView {
        let scroll = NSTextView.scrollableTextView()
        scroll.drawsBackground = false
        scroll.borderType = .noBorder
        if let view = scroll.documentView as? NSTextView {
            view.isEditable = false
            view.drawsBackground = false
            view.textContainerInset = NSSize(width: 12, height: 12)
            let text = licence.isRTF ? NSAttributedString(rtf: licence.text, documentAttributes: nil) : nil
            view.textStorage?.setAttributedString(text ?? NSAttributedString(string: String(decoding: licence.text, as: UTF8.self), attributes: [.font: NSFont.systemFont(ofSize: 12)]))
        }
        return scroll
    }
    func updateNSView(_ scroll: NSScrollView, context: Context) { (scroll.documentView as? NSTextView)?.textColor = NSColor(Palette.color(ink)) }
}

struct SettingsPage: View {
    @Environment(\.paint) private var paint
    @Environment(\.colorScheme) private var scheme
    @Environment(Model.self) private var model

    var body: some View {
        @Bindable var model = model
        Page(title: L("settings.title"), text: L("settings.text")) {
            Part(title: L("settings.look")) {
                HStack(spacing: 12) { ForEach(Preferences.Theme.allCases, id: \.self) { swatch($0) } }.fixedSize(horizontal: false, vertical: true)
                Table {
                    choice(L("settings.appearance")) {
                        Chips(label: L("settings.appearance"), options: Preferences.Appearance.allCases.map { .init(id: $0.rawValue, title: L("appearance.\($0.rawValue)")) }, selected: model.settings.appearance.rawValue) {
                            if let appearance = Preferences.Appearance(rawValue: $0) { model.settings.appearance = appearance }
                        }
                    }
                    choice(L("settings.language")) {
                        Chips(label: L("settings.language"), options: [.init(id: "", title: L("language.mac"))] + Language.all.map { .init(id: $0.id, title: $0.name) }, selected: model.settings.language ?? "") {
                            model.setLanguage($0.isEmpty ? nil : $0)
                        }
                    }
                }
            }
            Part(title: L("section.games")) {
                Table {
                    Toggle(isOn: $model.settings.loadPictures) { Words(title: L("settings.pictures"), text: L("settings.pictures.text")) }.padding(14)
                    if model.framework?.hasRules == true {
                        Toggle(isOn: $model.settings.rules) { Words(title: L("rules.all"), text: L("rules.all.text")) }.padding(14)
                        Toggle(isOn: $model.settings.makesApps) { Words(title: L("apps.auto"), text: L("apps.auto.text")) }.padding(14)
                    }
                    Toggle(isOn: $model.settings.showHidden) { Words(title: L("settings.hidden"), text: L("settings.hidden.text", model.settings.hidden.count.asNumber)) }.padding(14)
                }
                .toggleStyle(SkeletonToggle())
            }
            if model.framework?.runsLinux == true {
                Part(title: L("linux.title"), text: L("linux.text")) {
                    Table {
                        Toggle(isOn: $model.settings.linux) { Words(title: L("linux.toggle"), text: L("linux.toggle.text")) }.toggleStyle(SkeletonToggle()).padding(14)
                        if model.settings.linux {
                            Row(title: L("linux.root"), text: model.settings.linuxRoot ?? L("linux.root.text")) {
                                if model.settings.linuxRoot != nil { Button(L("remove")) { model.settings.linuxRoot = nil }.buttonStyle(SkeletonButton(kind: .light)) }
                                Button(L("choose")) { if let folder = model.pickFolder() { model.settings.linuxRoot = folder.path } }.buttonStyle(SkeletonButton())
                            }
                        }
                    }
                }
            }
            Part(title: L("settings.libraries"), text: L("settings.libraries.text")) {
                if let libraries = model.libraries, !libraries.isEmpty {
                    Table {
                        ForEach(libraries) { library in
                            Row(title: L(library.onOtherDrive ? "games.drive" : "games.mac"), text: library.folder.path) {
                                if let named = model.settings.libraries.first(where: { Files.real(URL(filePath: $0)).path == library.folder.path }) {
                                    Button(L("remove")) { model.settings.libraries.removeAll { $0 == named } }.buttonStyle(SkeletonButton(kind: .light))
                                }
                            }
                        }
                    }
                }
                Button(L("games.add")) { model.addLibrary() }.buttonStyle(SkeletonButton())
            }
            MigratePart()
            Part(title: L("help.title")) {
                EarlyNote()
                Table {
                    Row(title: L("section.logs"), text: L("logs.text")) { Button(L("show")) { model.open(.logs) }.buttonStyle(SkeletonButton()) }
                    Row(title: L("stop.title"), text: L("stop.text")) { SureButton(title: L("stop.button"), sure: L("stop.sure")) { model.stopPrograms() }.disabled(model.framework == nil) }
                }
            }
            Fold(id: "settings", title: L("settings.more"), text: L("settings.more.text")) {
                Table {
                    Toggle(isOn: $model.settings.openingAnimation) { Words(title: L("settings.opening"), text: L("settings.opening.text")) }.toggleStyle(SkeletonToggle()).padding(14)
                    Row(title: L("settings.welcome"), text: L("settings.welcome.text")) { Button(L("show")) { model.welcomes = true }.buttonStyle(SkeletonButton()) }
                }
                Words(title: L("settings.framework"), text: L("settings.framework.text"))
                Table {
                    if let framework = model.framework {
                        Row(title: L("framework.version", model.version ?? "…"), text: framework.folder.path, mark: .full) {
                            Button(L("change")) { model.chooseFramework() }.buttonStyle(SkeletonButton())
                        }
                        if !framework.readsChoices { Row(title: L("framework.choices"), text: L("framework.notyet"), mark: .empty) {} }
                        if !framework.readsEngines { Row(title: L("framework.engines"), text: L("framework.notyet"), mark: .empty) {} }
                    } else {
                        Row(title: L("framework.none"), text: L("framework.none.text"), mark: .empty) { Button(L("choose")) { model.chooseFramework() }.buttonStyle(SkeletonButton(kind: .main)) }
                    }
                }
            }
            VStack(alignment: .leading, spacing: 4) {
                Text(verbatim: "Mast \(model.appVersion)").font(Face.title).foregroundStyle(paint.ink)
                Text(verbatim: L("settings.licence")).font(Face.small).foregroundStyle(paint.soft).fixedSize(horizontal: false, vertical: true)
            }
        }
    }

    private func choice(_ title: String, @ViewBuilder _ chips: () -> some View) -> some View {
        VStack(alignment: .leading, spacing: 10) {
            Text(verbatim: title).font(Face.title).foregroundStyle(paint.ink)
            chips()
        }
        .padding(14).frame(maxWidth: .infinity, alignment: .leading)
    }

    /// A theme as a small drawing of the app in its colours.
    private func swatch(_ theme: Preferences.Theme) -> some View {
        let small = Paint(palette: .of(theme, dark: scheme == .dark)), chosen = model.settings.theme == theme
        return Button { model.settings.theme = theme } label: {
            VStack(alignment: .leading, spacing: 10) {
                HStack(spacing: 6) {
                    VStack(spacing: 5) { ForEach(0..<3, id: \.self) { n in (n == 0 ? small.path : small.line).frame(width: 18, height: 3) } }
                    small.line.frame(width: 1)
                    VStack(alignment: .leading, spacing: 5) {
                        small.ink.frame(width: 34, height: 4)
                        Rectangle().fill(small.shade).framed(small.line).frame(height: 16)
                        small.path.frame(width: 22, height: 6)
                    }
                }
                .padding(10).frame(height: 62).background(small.paper).framed(small.line)
                HStack(alignment: .firstTextBaseline, spacing: 8) {
                    MarkView(chosen ? .full : .empty)
                    Text(verbatim: L("theme.\(theme.rawValue)")).font(Face.title).foregroundStyle(paint.ink).multilineTextAlignment(.leading).fixedSize(horizontal: false, vertical: true)
                }
            }
            .padding(12).frame(maxWidth: .infinity, maxHeight: .infinity, alignment: .topLeading)
            .framed(chosen ? paint.path : paint.line, width: chosen ? 1.5 : 1)
        }
        .buttonStyle(PlainPress())
        .accessibilityAddTraits(chosen ? .isSelected : [])
    }
}

extension Model {
    func chooseFramework() {
        let panel = NSOpenPanel()
        panel.canChooseDirectories = true
        panel.treatsFilePackagesAsDirectories = false
        guard panel.runModal() == .OK, let url = panel.url else { return }
        guard Framework(url) != nil else { fail(L("framework.not", url.lastPathComponent)); return }
        trouble = nil
        settings.framework = url.path
    }
}
