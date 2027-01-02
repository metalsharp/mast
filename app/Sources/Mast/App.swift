// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only

import AppKit
import MastKit
import SwiftUI

struct MastApp: App {
    @NSApplicationDelegateAdaptor(Delegate.self) private var delegate
    @Held private var model = Model()

    var body: some Scene {
        Window("Mast", id: "main") {
            Root().environment(model)
        }
        .windowStyle(.hiddenTitleBar)
        .windowResizability(.contentMinSize)
        .defaultSize(width: 1020, height: 720)
        .commands {
            CommandGroup(replacing: .newItem) {
                Button(L("run.button")) { model.runProgram() }.keyboardShortcut("o").disabled(model.framework == nil)
            }
            CommandGroup(replacing: .appSettings) {
                Button(L("menu.settings")) { model.open(.settings) }.keyboardShortcut(",")
                Button(L("updates.check")) {
                    model.open(.updates)
                    Task { await model.checkForUpdates() }
                }
            }
            CommandGroup(replacing: .sidebar) {
                ForEach(Array(model.sections.enumerated()), id: \.element) { n, section in
                    Button(section.title) { model.open(section) }.keyboardShortcut(KeyEquivalent(Character("\(n + 1)")))
                }
            }
            CommandGroup(replacing: .toolbar) {
                Button(L(model.big == nil ? "big.title" : "big.leave")) { if model.big == nil { model.enterBigPicture() } else { model.leaveBigPicture() } }
                    .keyboardShortcut("b", modifiers: [.command, .shift]).disabled(!model.canBePicture)
            }
            CommandGroup(replacing: .help) {
                Button(L("trouble.report")) { NSWorkspace.shared.open(EarlyNote.issues) }
                Button(L("report.button")) { model.open(.logs) }
            }
        }
    }
}

final class Delegate: NSObject, NSApplicationDelegate {
    func applicationDidFinishLaunching(_ notification: Notification) { QuitKeys.listen() }
    /// Files dropped on the app's icon.
    func application(_ app: NSApplication, open files: [URL]) { Opener.open(files) }
    func applicationShouldTerminateAfterLastWindowClosed(_ app: NSApplication) -> Bool { true }
}

extension Opener {
    /// As a double click in Finder does: it asks what there is to ask, finds what the program lacks and makes its app.
    @MainActor @discardableResult
    static func open(_ files: [URL]) -> Bool {
        let programs = programs(in: files), opener = place(in: Bundle.main.bundleURL)
        guard !programs.isEmpty, Files.isFolder(opener) else { return false }
        NSWorkspace.shared.open(programs, withApplicationAt: opener, configuration: NSWorkspace.OpenConfiguration())
        return true
    }
}

struct Root: View {
    @Environment(Model.self) private var model
    @Environment(\.colorScheme) private var scheme
    @Environment(\.accessibilityReduceMotion) private var still

    var body: some View {
        let paint = Paint(palette: .of(model.settings.theme, dark: scheme == .dark))
        ZStack {
            if model.welcomes {
                WelcomePage().transition(.opacity)
            } else if let big = model.big {
                BigPictureView(big: big).transition(.opacity)
            } else {
                HStack(spacing: 0) {
                    Sidebar()
                    Line(vertical: true)
                    VStack(spacing: 0) {
                        page.frame(maxWidth: .infinity, maxHeight: .infinity)
                        if let starting = model.starting { StartingBar(starting: starting).transition(still ? .opacity : .move(edge: .bottom).combined(with: .opacity)) }
                    }
                    .clipped()
                    .animation(still ? nil : .easeOut(duration: 0.2), value: model.starting?.id)
                }
            }
            if let request = model.picker { PickerLayer(request: request) }
            if let work = model.settingUp { SettingUpLayer(work: work).id(work.id).transition(.opacity) }
            if !model.opened || opening != nil {
                Opening(text: opening, ready: model.isReady) {
                    withAnimation(still ? nil : .easeOut(duration: 0.25)) { model.opened = true }
                }
                .transition(.opacity)
            }
        }
        .coordinateSpace(.named("window"))
        .frame(minWidth: 860, minHeight: 560)
        .ignoresSafeArea()
        .background(paint.paper.ignoresSafeArea())
        .environment(\.paint, paint)
        .environment(\.locale, Language.locale)
        // Chinese and Japanese have the same signs in different forms.
        .typesettingLanguage(Locale.Language(identifier: Language.id))
        .environment(\.layoutDirection, Language.isRightToLeft ? .rightToLeft : .leftToRight)
        .tint(paint.path)
        .background(WindowPaint(color: paint.palette.paper))
        .background(FullScreen(on: model.big != nil))
        // A new language makes every text anew.
        .id(model.settings.language ?? "")
        .onAppear { if model.libraries == nil { model.applyAppearance(); model.start() } }
        .task { if !model.settings.openingAnimation { model.opened = true } }
        // A page's own place for files comes first.
        .dropDestination(for: URL.self) { files, _ in Opener.open(files) }
    }

    private var opening: String? { if case .installing(let version) = model.update { L("updates.installing", version) } else { nil } }

    @ViewBuilder private var page: some View {
        switch model.section {
        case .games: if let work = model.folderWork { FolderPage(work: work).id(work.id) } else if let game = model.openGame { GamePage(game: game).id(game.id) } else { GamesPage() }
        case .graphics: GraphicsPage()
        case .engines: EnginesPage()
        case .toolkit: ToolkitPage()
        case .vr: HeadsetPage()
        case .updates: UpdatesPage()
        case .storage: StoragePage()
        case .logs: LogsPage()
        case .settings: if let old = model.old { OldPage(app: old) } else { SettingsPage() }
        }
    }
}

/// Gives the window itself the paper's colour, so that no material of macOS's shows at its edges or while it is resized.
struct WindowPaint: NSViewRepresentable {
    let color: UInt32
    func makeNSView(context: Context) -> NSView { NSView() }
    func updateNSView(_ view: NSView, context: Context) {
        let color = NSColor(Palette.color(color))
        DispatchQueue.main.async {
            guard let window = view.window else { return }
            window.backgroundColor = color
            window.titlebarAppearsTransparent = true
            window.titlebarSeparatorStyle = .none
            window.isMovableByWindowBackground = true
        }
    }
}

struct Sidebar: View {
    @Environment(\.paint) private var paint
    @Environment(Model.self) private var model
    var body: some View {
        VStack(alignment: .leading, spacing: 0) {
            HStack(spacing: 10) {
                SmallMark()
                Text(verbatim: "Mast").font(.system(size: 17, weight: .semibold)).foregroundStyle(paint.ink)
            }
            .padding(.horizontal, 18).padding(.top, 52).padding(.bottom, 22)
            ForEach(model.sections) { section in
                if section == .updates { Line().padding(.horizontal, 18).padding(.vertical, 10) }
                item(section)
            }
            Spacer()
            Running().padding(.horizontal, 18).padding(.bottom, 10)
        }
        .frame(width: 216, alignment: .leading)
    }

    private func item(_ section: Section) -> some View {
        let chosen = model.section == section
        return Button { model.open(section) } label: {
            HStack(spacing: 12) {
                Glyph(section: section).stroke(chosen ? paint.path : paint.soft, lineWidth: 1.2).frame(width: 16, height: 16)
                    .flipsForRightToLeftLayoutDirection(section == .settings).accessibilityHidden(true)
                Text(verbatim: section.title).font(chosen ? Face.title : Face.text).foregroundStyle(chosen ? paint.ink : paint.soft)
                    .multilineTextAlignment(.leading).fixedSize(horizontal: false, vertical: true)
                Spacer(minLength: 0)
                if section == .updates, waits { MarkView(.full) }
            }
            .padding(.horizontal, 18).padding(.vertical, 8)
            .overlay(alignment: .leading) { if chosen { paint.path.frame(width: 2) } }
        }
        .buttonStyle(PlainPress())
        .accessibilityAddTraits(chosen ? .isSelected : [])
    }

    private var waits: Bool {
        switch model.update { case .found, .ready, .waiting: true; default: false }
    }
}
