// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only

import AppKit
import IOSurface
import MastKit
import SwiftUI

/// Mast in the headset: while MetalVR's server runs, its home shows this app, and the controllers point and click in it. The window is on
/// no screen of the Mac's; it is drawn into pictures that the server reads. The messages are those of MetalVR's
/// protocol/metalvr_protocol.h: a program's panel in the home.
@MainActor
final class HeadsetPanel {
    /// One that works like the key window without being it, so that the first press isn't lost.
    private final class Window: NSWindow {
        override var canBecomeKey: Bool { false }
        override var isKeyWindow: Bool { true }
        override func constrainFrameRect(_ frame: NSRect, to screen: NSScreen?) -> NSRect { frame }
    }

    static let size = NSSize(width: 1120, height: 720), scale = 2.0
    private let model: Model
    private let window: NSWindow
    private let view: NSView
    private var surfaces: [IOSurfaceRef] = []
    private let drawing: NSBitmapImageRep
    private var pressed = false
    private var next = 0, newest = 0
    private var serial: UInt32 = 0
    private var activity: (any NSObjectProtocol)?

    init?(_ model: Model) {
        self.model = model
        guard let drawing = NSBitmapImageRep(bitmapDataPlanes: nil, pixelsWide: Int(Self.size.width * Self.scale), pixelsHigh: Int(Self.size.height * Self.scale), bitsPerSample: 8, samplesPerPixel: 4,
                                             hasAlpha: true, isPlanar: false, colorSpaceName: .deviceRGB, bytesPerRow: 0, bitsPerPixel: 0) else { return nil }
        drawing.size = Self.size
        self.drawing = drawing
        window = Window(contentRect: NSRect(origin: NSPoint(x: -30000, y: -30000), size: Self.size), styleMask: .borderless, backing: .buffered, defer: false)
        window.isReleasedWhenClosed = false
        window.isExcludedFromWindowsMenu = true
        let host = NSHostingView(rootView: Root().environment(model))
        host.sizingOptions = []
        view = host
        window.contentView = host
        window.setContentSize(Self.size)
        host.layoutSubtreeIfNeeded()
        // Buttons take events only in a window that the window server has. This one is far outside every screen, and the pointer passes it.
        window.ignoresMouseEvents = true
        window.hasShadow = false
        window.collectionBehavior = [.stationary, .ignoresCycle, .fullScreenNone]
        window.orderBack(nil)
        for _ in 0..<3 {
            // Global, as another process finds them by their numbers.
            let facts: [CFString: Any] = [kIOSurfaceWidth: Int(Self.size.width * Self.scale), kIOSurfaceHeight: Int(Self.size.height * Self.scale), kIOSurfaceBytesPerElement: 4,
                                          kIOSurfacePixelFormat: 0x42475241, "IOSurfaceIsGlobal" as CFString: true]
            guard let surface = IOSurfaceCreate(facts as CFDictionary) else { return nil }
            surfaces.append(surface)
        }
    }

    var ids: [UInt32] { surfaces.map(IOSurfaceGetID) }

    /// Draws the window into the oldest picture, and gives which one that is and its number.
    func draw() -> (image: UInt32, serial: UInt32) {
        let surface = surfaces[next], wide = Int(Self.size.width * Self.scale), high = Int(Self.size.height * Self.scale)
        view.layoutSubtreeIfNeeded()
        view.cacheDisplay(in: view.bounds, to: drawing)
        IOSurfaceLock(surface, [], nil)
        defer { IOSurfaceUnlock(surface, [], nil) }
        // The server reads BGRA, which AppKit doesn't draw a view into by itself.
        guard let image = drawing.cgImage, let space = CGColorSpace(name: CGColorSpace.sRGB),
              let context = CGContext(data: IOSurfaceGetBaseAddress(surface), width: wide, height: high, bitsPerComponent: 8, bytesPerRow: IOSurfaceGetBytesPerRow(surface), space: space,
                                      bitmapInfo: CGImageAlphaInfo.premultipliedFirst.rawValue | CGBitmapInfo.byteOrder32Little.rawValue)
        else { return (UInt32(newest), serial) }
        context.setBlendMode(.copy)
        context.interpolationQuality = .none
        context.draw(image, in: CGRect(x: 0, y: 0, width: wide, height: high))
        newest = next
        next = (next + 1) % surfaces.count
        serial = serial == .max ? 1 : serial + 1
        return (UInt32(newest), serial)
    }

    func apply(_ event: PanelWire.Event) {
        func mouse(_ kind: NSEvent.EventType, _ x: Float, _ y: Float) {
            let at = NSPoint(x: CGFloat(x), y: Self.size.height - CGFloat(y))
            NSEvent.mouseEvent(with: kind, location: at, modifierFlags: [], timestamp: ProcessInfo.processInfo.systemUptime, windowNumber: window.windowNumber, context: nil,
                               eventNumber: 0, clickCount: kind == .mouseMoved ? 0 : 1, pressure: kind == .leftMouseUp ? 0 : 1).map(window.sendEvent)
            if kind == .leftMouseDown { pressed = true } else if kind == .leftMouseUp { pressed = false }
        }
        switch event {
        case .move(let x, let y): mouse(pressed ? .leftMouseDragged : .mouseMoved, x, y)
        case .down(let x, let y): mouse(.leftMouseDown, x, y)
        case .up(let x, let y): mouse(.leftMouseUp, x, y)
        case .leave: mouse(.mouseMoved, -1000, -1000)
        case .scroll(let x, let y, _, let by):
            var under = view.hitTest(view.superview?.convert(NSPoint(x: CGFloat(x), y: Self.size.height - CGFloat(y)), from: nil) ?? .zero)
            while let one = under, !(one is NSScrollView) { under = one.superview }
            guard let scroll = under as? NSScrollView ?? Self.scroller(in: view), let content = scroll.documentView else { return }
            var to = scroll.contentView.bounds.origin
            to.y = min(max(to.y - CGFloat(by), 0), max(content.frame.height - scroll.contentView.bounds.height, 0))
            scroll.contentView.scroll(to: to)
            scroll.reflectScrolledClipView(scroll.contentView)
        case .back:
            if model.picker != nil { model.picker = nil } else { model.game = nil }
        }
    }
    private static func scroller(in view: NSView) -> NSScrollView? {
        if let scroll = view as? NSScrollView { return scroll }
        return view.subviews.lazy.compactMap(scroller).first
    }

    /// The Mac doesn't slow the app down while somebody sees it in the headset, although none of its windows may be in sight.
    func seen(_ on: Bool) {
        if on, activity == nil { activity = ProcessInfo.processInfo.beginActivity(options: [.userInitiatedAllowingIdleSystemSleep, .latencyCritical], reason: "Mast is shown in the headset") }
        if !on, let old = activity { ProcessInfo.processInfo.endActivity(old); activity = nil }
    }

    // The talk with the server, on a thread of its own for as long as the server runs.

    private static var talks = false
    static func begin(_ model: Model) {
        guard !talks else { return }
        talks = true
        let thread = Thread {
            let began = Date()
            try? PanelWire.talk(
                open: { DispatchQueue.main.sync { MainActor.assumeIsolated { shared = HeadsetPanel(model); return shared?.ids } } },
                seen: { on in DispatchQueue.main.sync { MainActor.assumeIsolated { shared?.seen(on) } } },
                frame: { events in DispatchQueue.main.sync { MainActor.assumeIsolated { events.forEach { shared?.apply($0) }; return shared?.draw() ?? (0, 0) } } })
            DispatchQueue.main.async { MainActor.assumeIsolated { shared?.seen(false); shared?.window.orderOut(nil); shared = nil } }
            // A server that ended is looked for again soon. One that takes no panel, as an older one, is left alone for longer.
            Thread.sleep(forTimeInterval: Date().timeIntervalSince(began) < 1 ? 20 : 2)
            DispatchQueue.main.async {
                MainActor.assumeIsolated {
                    talks = false
                    model.lookForServer()
                }
            }
        }
        thread.name = "headset"
        thread.start()
    }
    private static var shared: HeadsetPanel?
}
