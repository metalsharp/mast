// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only

import AppKit
import GameController
import MastKit

/// The controllers that the Mac knows, for the app itself. It hears of them only while it is in front: a game that runs has them for
/// itself, and what is pressed there does nothing here. macOS sends nothing to an app that is behind, and `active` makes sure of it.
@MainActor @Observable
final class Pads {
    /// Whether there is one with sticks and buttons.
    private(set) var connected = false
    /// macOS's drawings of the buttons, as they are on the controller that was used last.
    private(set) var signs: [PadState.Button: String] = [:]
    @ObservationIgnored var act: (PadCommand) -> Void = { _ in }

    @ObservationIgnored private var inputs: [ObjectIdentifier: PadInput] = [:]
    @ObservationIgnored private var repeating: Task<Void, Never>?
    @ObservationIgnored private var active = false
    @ObservationIgnored private var used: ObjectIdentifier?

    func start() {
        let center = NotificationCenter.default
        func on(_ name: Notification.Name, _ work: @escaping @MainActor (Pads, GCController?) -> Void) {
            center.addObserver(forName: name, object: nil, queue: .main) { [weak self] note in
                nonisolated(unsafe) let controller = note.object as? GCController
                MainActor.assumeIsolated { if let self { work(self, controller) } }
            }
        }
        on(.GCControllerDidConnect) { pads, controller in if let controller { pads.arrived(controller) } }
        on(.GCControllerDidDisconnect) { pads, controller in if let controller { pads.left(controller) } }
        on(NSApplication.didBecomeActiveNotification) { pads, _ in pads.front() }
        on(NSApplication.didResignActiveNotification) { pads, _ in pads.behind() }
        for controller in GCController.controllers() { arrived(controller) }
        if NSApp.isActive { front() }
    }

    private func arrived(_ controller: GCController) {
        guard let pad = controller.extendedGamepad else { return }
        var input = PadInput()
        input.begin(with: Self.state(pad))
        inputs[ObjectIdentifier(controller)] = input
        connected = true
        if signs.isEmpty { show(controller, pad) }
        let changed: @MainActor () -> Void = { [weak self, weak controller] in
            guard let self, let controller, let pad = controller.extendedGamepad else { return }
            self.changed(controller, pad)
        }
        // Both come on the main thread, which is the controller's queue unless it is told another.
        pad.valueChangedHandler = { _, _ in MainActor.assumeIsolated(changed) }
        // macOS keeps this one for itself, unless the person said otherwise in its settings.
        pad.buttonHome?.pressedChangedHandler = { _, _, _ in MainActor.assumeIsolated(changed) }
    }

    private func left(_ controller: GCController) {
        inputs[ObjectIdentifier(controller)] = nil
        if used == ObjectIdentifier(controller) { (used, signs) = (nil, [:]) }
        let others = GCController.controllers().filter { $0 !== controller && $0.extendedGamepad != nil }
        connected = !others.isEmpty
        if signs.isEmpty, let next = others.first, let pad = next.extendedGamepad { show(next, pad) }
        repeatWhileHeld()
    }

    private func front() {
        active = true
        // What is still down was meant for the game.
        for controller in GCController.controllers() {
            if let pad = controller.extendedGamepad { inputs[ObjectIdentifier(controller)]?.begin(with: Self.state(pad)) }
        }
    }
    private func behind() {
        active = false
        for id in inputs.keys { inputs[id] = PadInput() }
        repeatWhileHeld()
    }

    private func changed(_ controller: GCController, _ pad: GCExtendedGamepad) {
        let id = ObjectIdentifier(controller)
        guard active, let commands = inputs[id]?.update(Self.state(pad), at: ProcessInfo.processInfo.systemUptime) else { return }
        if !commands.isEmpty, used != id { show(controller, pad) }
        commands.forEach(act)
        repeatWhileHeld()
    }

    /// Runs only while a direction is held.
    private func repeatWhileHeld() {
        guard inputs.values.contains(where: \.holds) else { repeating?.cancel(); repeating = nil; return }
        guard repeating == nil else { return }
        repeating = Task { [weak self] in
            while !Task.isCancelled {
                try? await Task.sleep(for: .milliseconds(20))
                guard !Task.isCancelled, let self else { return }
                let now = ProcessInfo.processInfo.systemUptime
                for id in self.inputs.keys { if let command = self.inputs[id]?.tick(at: now) { self.act(command) } }
            }
        }
    }

    private func show(_ controller: GCController, _ pad: GCExtendedGamepad) {
        used = ObjectIdentifier(controller)
        signs = Self.elements(pad).compactMapValues(\.sfSymbolsName)
    }

    private static func elements(_ pad: GCExtendedGamepad) -> [PadState.Button: GCControllerButtonInput] {
        [.a: pad.buttonA, .b: pad.buttonB, .x: pad.buttonX, .y: pad.buttonY, .left: pad.leftShoulder, .right: pad.rightShoulder, .menu: pad.buttonMenu,
         .up: pad.dpad.up, .down: pad.dpad.down, .back: pad.dpad.left, .forward: pad.dpad.right]
    }
    static func state(_ pad: GCExtendedGamepad) -> PadState {
        var down = Set(elements(pad).filter { $0.value.isPressed }.keys)
        if pad.buttonHome?.isPressed == true { down.insert(.menu) }
        return PadState(down, x: Double(pad.leftThumbstick.xAxis.value), y: Double(pad.leftThumbstick.yAxis.value))
    }
}
