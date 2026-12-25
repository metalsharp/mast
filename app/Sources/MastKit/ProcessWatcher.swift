// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only

import Dispatch
import Foundation

/// Tells when all of some processes have ended. macOS says so by itself, so nothing is asked again and again.
public final class ProcessWatcher: @unchecked Sendable {
    private let queue = DispatchQueue(label: "framework.mast.app.processes")
    private var sources: [pid_t: any DispatchSourceProcess] = [:]

    public init(_ ids: [pid_t], ended: @escaping @Sendable () -> Void) {
        queue.sync {
            for id in Set(ids) {
                let source = DispatchSource.makeProcessSource(identifier: id, eventMask: .exit, queue: queue)
                source.setEventHandler { [weak self] in self?.gone(id, ended) }
                sources[id] = source
                source.resume()
            }
        }
        // Those that ended before anyone listened say nothing.
        queue.async { [weak self] in
            guard let self else { return }
            if self.sources.isEmpty { return ended() }
            for id in Array(self.sources.keys) where kill(id, 0) != 0 && errno == ESRCH { self.gone(id, ended) }
        }
    }

    private func gone(_ id: pid_t, _ ended: @Sendable () -> Void) {
        guard let source = sources.removeValue(forKey: id) else { return }
        source.cancel()
        if sources.isEmpty { ended() }
    }

    deinit { for source in sources.values { source.cancel() } }
}
