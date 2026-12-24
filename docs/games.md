<sub>[Mast](../README.md) / [Docs](../README.md#docs) / Games and programs</sub>

# Games and programs that were tried

**What was started with Mast, and how far it came.** As of 24 December 2026, on one Mac: an M6 with 16 GB and macOS 27.4. The games were started
through Steam. Nothing here is a promise for another Mac or a later version of a game.

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="../assets/docs/games-state-dark.svg">
  <img src="../assets/docs/games-state-light.svg" width="100%" alt="How far eighteen games came. Played: Counter-Strike 2, Subnautica 2, Deadlock, Geometry Dash, DOOM, Dead Cells, Rain World, Nidhogg 2. Start: CONTROL Resonant, BeamNG.drive, PEAK, Ori, Portal 2, Mirror's Edge, Phantom Blade Zero, Celeste. Don't start: Portal with RTX, God of War Ragnarök.">
</picture>

| Sign | Means |
| --- | --- |
| ● | A person played it, or it did what it is for |
| ◐ | It starts and shows its menu or more. Nobody has played it through |
| ○ | It doesn't get that far |

## Games

| Game | Uses | | What was seen | Open |
| --- | --- | :-: | --- | --- |
| Counter-Strike 2 | Direct3D 11 | ● | Over four minutes of one match on Valve's server, with VAC on: connected throughout, nothing refused | One match, on one day |
| Subnautica 2 | Direct3D 12 | ● | Played in its world, with DLSS and frame generation, on Mullion, MetalVulkan and D3DMetal | Needs about 12 GB of memory |
| Deadlock | Direct3D 11 | ● | Played in the hideout. 35 frames a second in the first minute and 55 after it | Doesn't offer DLSS. Its main thread fills a processor core |
| Geometry Dash | OpenGL | ● | Played | |
| DOOM (2016) | OpenGL | ● | Played. 60 frames a second in its menu | The pointer beside a second display |
| Dead Cells | Direct3D 11, 32-bit | ● | Played | |
| Rain World | Direct3D 11 | ● | Played | |
| Nidhogg 2 | Direct3D 11 | ● | Played. A script also goes from its start into a match, and checks picture and sound | |
| CONTROL Resonant | Direct3D 12 | ◐ | Its menu, at 120 frames a second. Offers FSR and DLSS | Nobody has started a game in it |
| BeamNG.drive | Direct3D 11 or 12 | ◐ | A level loads in 25 s, at 85 frames a second on Direct3D 12, with DLSS | |
| PEAK | Direct3D 12 | ◐ | Its menu, and its island | Short stalls of about a millisecond |
| Ori and the Blind Forest | Direct3D 11, 32-bit | ◐ | 60 frames a second, with sound, in full screen | |
| Portal 2 | Direct3D 9, 32-bit | ◐ | Its start video and its menu | |
| Mirror's Edge | Direct3D 9, 32-bit | ◐ | A level, at 28 frames a second before x87 became faster | To be measured again |
| Phantom Blade Zero | Direct3D 12 | ◐ | Its first settings page | Its protection counts new machines, so it is started rarely |
| Celeste | .NET with XNA, 32-bit | ◐ | Starts and shows its menu | A controller misbehaved. Fixed, and not tried again |
| Portal with RTX | Vulkan by RTX Remix, 32-bit | ○ | Stops at its start | Needs ray tracing in Vulkan |
| God of War Ragnarök | Direct3D 12 | ○ | Ends at its start | A helper of its publisher's protects itself, and Mast doesn't take such programs apart |

Kernel anti-cheat can't run, as Mast has no Windows kernel. VAC isn't of that kind.

## Launchers

| Launcher | | What was seen |
| --- | :-: | --- |
| Steam | ● | Installs, updates, signs in, shows the library, starts games |
| Rockstar Games | ◐ | Signs in and shows its main window. No game from it |
| Ubisoft Connect, Battle.net, Epic Games | ◐ | Install, and show their login. Nobody has signed in |

## Programs

| Program | | What was seen |
| --- | :-: | --- |
| Notepad++, PuTTY, 7-Zip | ● | Open, edit and save from Finder: [M4](m4.md) |
| Node.js, LuaJIT, PyPy | ● | Eight threads and more under stress, for three rounds: [M3](m3.md) |
| Clang, zstd | ● | The same results as the Mac's own: [M2](m2.md) |
| Setups of Visual C++ 2008 to 2022, DirectX, XNA and PhysX | ● | Run through, silently: [M5](m5.md#redistributables) |
| dgVoodoo 2.87.6 | ◐ | Its control panel works. No game has been tried with its DLLs |

## When a game doesn't start

1. `mast check game.exe` lists what it needs and Mast lacks.
2. If it stopped with an exception, a [report](m7.md#crash-reports) is in `~/Library/Logs/Mast`.
3. `mast trace FOLDER game.exe` shows the last calls that it made.

---

← [Starting programs](launching.md) · [Docs](../README.md#docs) · Next: [Signature table](../signatures/README.md) →
