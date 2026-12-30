// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only

import Foundation

/// What a controller's buttons and left stick are at one moment. Up and right are positive.
public struct PadState: Sendable, Equatable {
    public enum Button: Sendable, CaseIterable { case a, b, x, y, left, right, menu, up, down, back, forward }
    public var down: Set<Button> = []
    public var x: Double = 0, y: Double = 0
    public init(_ down: Set<Button> = [], x: Double = 0, y: Double = 0) { self.down = down; self.x = x; self.y = y }
}

/// What a person wants of the view for controllers, whether by a controller or by the keyboard.
public enum PadCommand: Sendable, Equatable { case up, down, left, right, choose, back, stop, options, previous, next, menu }

/// Makes commands of what a controller says. A button counts when it goes down. A direction counts at once, and again and again while it is
/// held, as a key does.
public struct PadInput: Sendable {
    public static let delay = 0.42, interval = 0.12
    /// How far the stick has to go, and how far back until it counts as let go: it never rests quite in the middle.
    static let far = 0.6, near = 0.4

    private var last = PadState()
    private var direction: PadCommand?
    private var byStick = false
    private var again = 0.0
    public init() {}

    /// A direction is held, so `tick` has something to do.
    public var holds: Bool { direction != nil }

    /// What is down now was pressed for something else, such as the game that was in front. It counts once it was let go.
    public mutating func begin(with state: PadState) {
        (last, direction) = (state, nil)
        held = Self.direction(state, now: nil, byStick: false)?.command
    }
    /// The direction that was held at the beginning.
    private var held: PadCommand?

    public mutating func update(_ state: PadState, at time: Double) -> [PadCommand] {
        var commands: [PadCommand] = []
        for (button, command) in Self.buttons where state.down.contains(button) && !last.down.contains(button) { commands.append(command) }
        last = state
        let new = Self.direction(state, now: direction, byStick: byStick)
        if let held { if new?.command == held { return commands } else { self.held = nil } }
        if new?.command != direction {
            direction = new?.command
            if let direction { commands.append(direction); again = time + Self.delay }
        }
        byStick = new?.byStick ?? false
        return commands
    }

    /// The direction that is held, when it is time for it again.
    public mutating func tick(at time: Double) -> PadCommand? {
        guard let direction, time >= again else { return nil }
        again = time + Self.interval
        return direction
    }

    private static let buttons: [(PadState.Button, PadCommand)] = [(.a, .choose), (.b, .back), (.x, .stop), (.y, .options), (.left, .previous), (.right, .next), (.menu, .menu)]

    private static func direction(_ state: PadState, now: PadCommand?, byStick: Bool) -> (command: PadCommand, byStick: Bool)? {
        for (button, command) in [(PadState.Button.up, PadCommand.up), (.down, .down), (.back, .left), (.forward, .right)] where state.down.contains(button) { return (command, false) }
        // The stick keeps its direction until it comes back, so that one held a little askew doesn't jump between two.
        if byStick, let now {
            let along = switch now { case .up: state.y; case .down: -state.y; case .left: -state.x; default: state.x }
            if along > near { return (now, true) }
        }
        guard max(abs(state.x), abs(state.y)) > far else { return nil }
        return (abs(state.x) > abs(state.y) ? (state.x > 0 ? .right : .left) : (state.y > 0 ? .up : .down), true)
    }
}

/// A place in a grid that is read line by line.
public enum PadGrid {
    /// Where a direction leads from `place`, or the same place at an edge. Down into a last line that is shorter goes to its end.
    /// `right` is towards the next one: where a language is read from right to left, the caller turns both around.
    public static func move(_ command: PadCommand, from place: Int, columns: Int, count: Int) -> Int {
        guard count > 0, columns > 0 else { return 0 }
        let place = min(max(place, 0), count - 1), line = place / columns
        return switch command {
        case .left: place % columns > 0 ? place - 1 : place
        case .right: place % columns < columns - 1 && place + 1 < count ? place + 1 : place
        case .up: line > 0 ? place - columns : place
        case .down: line < (count - 1) / columns ? min(place + columns, count - 1) : place
        default: place
        }
    }
}
