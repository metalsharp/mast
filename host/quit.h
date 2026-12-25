// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// host/quit.m's function, for host/ui.m.

// The program has a window now, on the main thread: Command-Option-Q ends the games from here on. `quiet`, for tests: this process ends
// as the others do, but it doesn't ask for the keys and shows nothing.
void mast_quit_keys(int quiet);
