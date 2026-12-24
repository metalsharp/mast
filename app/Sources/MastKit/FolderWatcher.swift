// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only

import Darwin
import Foundation

/// Hears from the kernel when something is made, renamed or deleted right in one of some folders. Nothing runs in between. What is
/// deeper in a folder isn't watched, so a game that writes its files wakes nobody. It doesn't keep a drive from being ejected.
public final class FolderWatcher: @unchecked Sendable {
    private let queue = DispatchQueue(label: "framework.mast.app.watch", qos: .utility)
    private var sources: [String: any DispatchSourceFileSystemObject] = [:]
    private var waiting = false
    private let pause: Double
    private let changed: @Sendable () -> Void

    /// `changed` is called on a queue of the watcher's, once for all that happens within `pause` seconds.
    public init(pause: Double = 0.5, changed: @escaping @Sendable () -> Void) {
        self.pause = pause
        self.changed = changed
    }

    deinit { for source in sources.values { source.cancel() } }

    public func watch(_ folders: [URL]) {
        queue.async { [self] in
            let wanted = Set(folders.map(\.path))
            for (path, source) in sources where !wanted.contains(path) {
                source.cancel()
                sources[path] = nil
            }
            for path in wanted where sources[path] == nil {
                let file = open(path, O_EVTONLY | O_CLOEXEC)
                guard file >= 0 else { continue }
                let source = DispatchSource.makeFileSystemObjectSource(fileDescriptor: file, eventMask: [.write, .delete, .rename, .revoke], queue: queue)
                source.setEventHandler { [weak self, unowned source] in
                    guard let self else { return }
                    if !source.data.isDisjoint(with: [.delete, .rename, .revoke]) {
                        source.cancel()
                        self.sources[path] = nil
                    }
                    self.tell()
                }
                source.setCancelHandler { close(file) }
                sources[path] = source
                source.activate()
            }
        }
    }

    private func tell() {
        if waiting { return }
        waiting = true
        queue.asyncAfter(deadline: .now() + pause) { [weak self] in
            guard let self else { return }
            self.waiting = false
            self.changed()
        }
    }
}
