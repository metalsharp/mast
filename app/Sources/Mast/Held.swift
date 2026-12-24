// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only

import SwiftUI

/// SwiftUI's `@State`. That is a macro since the SDK of macOS 27, and its plugin comes only with Xcode; this needs just the
/// command-line tools.
@propertyWrapper
struct Held<Value>: DynamicProperty {
    private let state: State<Value>
    init(wrappedValue: Value) { state = State(initialValue: wrappedValue) }
    var wrappedValue: Value {
        get { state.wrappedValue }
        nonmutating set { state.wrappedValue = newValue }
    }
    var projectedValue: Binding<Value> { state.projectedValue }
}
