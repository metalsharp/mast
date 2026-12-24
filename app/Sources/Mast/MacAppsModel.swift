// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only

import AppKit
import MastKit

// What Mast knows of a game, and the game's app on the Mac.
extension Model {
    func rule(_ game: Game) -> GameRule? { GameRule.of(game, in: rules) }

    func lookForApps() {
        guard let framework, framework.hasRules else { return }
        Task { if let found = try? await Command.aside({ MacApps(framework) }), found != apps { apps = found } }
    }

    func app(of game: Game) -> URL? { MacApps.key(game).flatMap { apps?.places[$0] } }

    func makeApp(of game: Game) {
        guard let framework, let key = MacApps.key(game) else { return }
        Task {
            let made = (try? await Command.aside { MacApps.make(key, framework) }) ?? false
            trouble = made ? nil : L("app.failed")
            lookForApps()
        }
    }

    /// Into the Trash. The core sees that it is gone, and makes no new one by itself.
    func removeApp(_ place: URL) {
        do { try FileManager.default.trashItem(at: place, resultingItemURL: nil); trouble = nil } catch { trouble = error.localizedDescription }
        lookForApps()
    }

    /// A Finder alias, which finds the app also after it was moved.
    func putOnDesktop(_ place: URL) {
        let desktop = FileManager.default.urls(for: .desktopDirectory, in: .userDomainMask)[0].appending(path: place.deletingPathExtension().lastPathComponent)
        do {
            try URL.writeBookmarkData(place.bookmarkData(options: .suitableForBookmarkFile), to: desktop)
            (trouble, said) = (nil, L("app.ondesktop"))
        } catch { trouble = error.localizedDescription }
    }

    func endWelcome() {
        welcomes = false
        if !settings.started { settings.started = true }
        open(.games)
    }
}
