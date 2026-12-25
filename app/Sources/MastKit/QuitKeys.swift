// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only

import Carbon
import Darwin
import notify

/// Command-Option-Q ends the games that run, wherever the person is, while the app is open. Each of Mast's programs with a window asks for
/// the keys too, see `host/quit.m`; the app hears of them when a game that was started without a launcher hangs.
public enum QuitKeys {
    /// The word that each game listens for. The same one is in `host/quit.m`.
    public static var word: String { "framework.mast.quit-games.\(getuid())" }
    public static func quitGames() { notify_post(word) }

    /// The Mac needs no permission for this. If something else has the keys for itself alone, nothing happens.
    @MainActor public static func listen() {
        guard !listening else { return }
        listening = true
        var kind = EventTypeSpec(eventClass: OSType(kEventClassKeyboard), eventKind: UInt32(kEventHotKeyPressed))
        InstallEventHandler(GetApplicationEventTarget(), { _, _, _ in QuitKeys.quitGames(); return noErr }, 1, &kind, nil, nil)
        var keys: EventHotKeyRef?
        RegisterEventHotKey(UInt32(kVK_ANSI_Q), UInt32(cmdKey | optionKey), EventHotKeyID(signature: 0x4D41_5354, id: 1), GetApplicationEventTarget(), 0, &keys)
    }
    @MainActor private static var listening = false
}
