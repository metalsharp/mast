// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only

import AppKit
import MastKit
import SwiftUI

@main
enum Main {
    static func main() {
        // From launchd, see mast_watch_update in host/launchers.m: brings the apps of Windows programs up to date, without a window.
        if CommandLine.arguments.dropFirst().elementsEqual(["--update-apps"]) {
            let named = PreferencesFile(Places.standard().settings).load().framework
            guard let framework = Framework.find(named: named, app: Bundle.main.bundleURL), let result = try? Command.run(framework.command.path, ["apps", "update"]) else { exit(1) }
            exit(result.code)
        }
        #if DEBUG
        if let path = ProcessInfo.processInfo.environment["MAST_APP_PICTURE"] { Picture.draw(to: path) }
        #endif
        MastApp.main()
    }
}

#if DEBUG
/// Draws the window into a PNG file without showing it or anything in the Dock, for the pages' pictures and for a look at each language
/// and theme while someone else uses the Mac. MAST_APP_SIZE is the window's size, `1020x720`, and MAST_APP_WAIT the seconds until then.
/// MAST_APP_SCRIPT names a state that needs a click otherwise.
@MainActor
enum Picture {
    static func draw(to path: String) -> Never {
        let environment = ProcessInfo.processInfo.environment
        let app = NSApplication.shared
        app.setActivationPolicy(.prohibited)
        let numbers = (environment["MAST_APP_SIZE"] ?? "1020x720").split(separator: "x").compactMap { Double($0) }
        let size = NSSize(width: numbers[0], height: numbers[1]), model = Model()
        let window = NSWindow(contentRect: NSRect(origin: .zero, size: size), styleMask: [.titled, .closable, .miniaturizable, .resizable, .fullSizeContentView], backing: .buffered, defer: false)
        window.titlebarAppearsTransparent = true
        window.titleVisibility = .hidden
        window.appearance = NSAppearance(named: model.settings.appearance == .dark ? .darkAqua : .aqua)
        let view = NSHostingView(rootView: Root().environment(model))
        view.sizingOptions = []
        window.contentView = view
        window.setContentSize(size)
        view.layoutSubtreeIfNeeded()
        let wait = environment["MAST_APP_WAIT"].flatMap(Double.init) ?? 1.5
        DispatchQueue.main.asyncAfter(deadline: .now() + wait * 0.6) { script(environment["MAST_APP_SCRIPT"] ?? "", model) }
        DispatchQueue.main.asyncAfter(deadline: .now() + wait) {
            let frame = window.contentView!.superview!
            let image = NSBitmapImageRep(bitmapDataPlanes: nil, pixelsWide: Int(size.width * 2), pixelsHigh: Int(size.height * 2), bitsPerSample: 8, samplesPerPixel: 4,
                                         hasAlpha: true, isPlanar: false, colorSpaceName: .deviceRGB, bytesPerRow: 0, bitsPerPixel: 0)!
            image.size = size
            frame.cacheDisplay(in: frame.bounds, to: image)
            try? image.representation(using: .png, properties: [:])?.write(to: URL(filePath: path))
            exit(0)
        }
        app.run()
        exit(1)
    }

    static func script(_ name: String, _ model: Model) {
        let licence = Data(#"{\rtf1\ansi\f0\fs26 {\b MADE-UP LICENCE FOR A PICTURE}\par\par Apple's own text shows here, as the disk image has it.\par}"#.utf8)
        switch name {
        case "licence": model.toolkitStep = .licence(.init(text: licence, isRTF: true))
        case "copying": model.toolkitStep = .copying
        case "failed": model.toolkitStep = .failed(.wrongSignature)
        case "loading": model.update = .loading(0.42)
        case "ready": model.update = .ready("0.2")
        case "none": model.update = .noRelease
        case "unsigned": model.update = .failed(.unsigned)
        case "picker":
            model.picker = PickerRequest(options: model.choices.map { .init(id: $0.id, title: model.name($0), text: model.problem($0) ?? L($0.text), enabled: model.problem($0) == nil) },
                                         selected: "mullion", frame: CGRect(x: 760, y: 330, width: 210, height: 28)) { _ in }
        case "long":
            model.picker = PickerRequest(options: (1...30).map { .init(id: String($0), title: "Tool \($0).exe", text: "tools") }, selected: "3", frame: CGRect(x: 690, y: 400, width: 264, height: 28)) { _ in }
        case "next": model.settings.next = NextGame(engine: .d3dMetal)
        case "running": model.said = L("cache.cleared", Int64(48 << 20).asSize) + " " + L("cache.running", "FROSTLINE.exe")
        case "metalsharp": model.open(.metalSharp)
        case "crossover": model.open(.crossOver)
        case "moving": model.open(.metalSharp); model.moving = ("Kitebound", 0.42)
        case "migrate":
            model.open(.metalSharp)
            DispatchQueue.main.asyncAfter(deadline: .now() + 1) { model.takeOver() }
        case _ where name.hasPrefix("play "): if let game = ((model.libraries?.flatMap(\.games) ?? []) + model.others).first(where: { $0.app == name.dropFirst(5) }) { model.play(game) }
        case "waiting": if let game = model.libraries?.flatMap(\.games).first { model.waiting = Waiting(game: game, since: nil) }
        // The page of a game, by Steam's number or the app's name for it.
        case _ where !name.isEmpty: model.game = ((model.libraries?.flatMap(\.games) ?? []) + model.others).first { $0.app == name }?.id
        default: break
        }
    }
}
#endif
