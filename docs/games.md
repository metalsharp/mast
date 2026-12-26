<sub>[Mast](../README.md) / [Docs](../README.md#docs) / Games and programs</sub>

# Games and programs that were tried

**What was started with Mast, and how far it came.** As of 25 December 2026, on one Mac: an M6 with 16 GB and macOS 27.4. The games were started
through Steam, and the owner of the project tested each to work, but for Portal with RTX.

> [!IMPORTANT]
> **Mast is in early development. Expect bugs, crashes and games that don't run yet.** Another Mac or a later version of a
> game can behave differently.

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="../assets/docs/games-state-dark.svg">
  <img src="../assets/docs/games-state-light.svg" width="100%" alt="How far 24 games came. Tested, and they work: Counter-Strike 2, Subnautica 2, Deadlock, Geometry Dash, DOOM (2016), Dead Cells, Combat Master, Overwatch 2, DREDGE, Goat Simulator, Rain World, Nidhogg 2, CONTROL Resonant, BeamNG.drive, PEAK, Ori and the Blind Forest, Portal 2, Mirror's Edge, Phantom Blade Zero, Celeste, DOOM Eternal, GTA V Enhanced, God of War Ragnarök. Doesn't start yet: Portal with RTX.">
</picture>

| Sign | Means |
| --- | --- |
| ● | A person tested it, and it works |
| ◐ | A part of it works, or was tried |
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
| Combat Master | Direct3D 11 | ● | Played, an online match too | |
| Overwatch 2 | Direct3D 11 | ● | Played, signed in and online, and stays connected behind other windows | |
| DREDGE | Direct3D 11, 32-bit | ● | Played | |
| Goat Simulator | Direct3D 9, 32-bit, with .NET | ● | Played | Its first start stands still for about a minute while its shaders are built |
| Rain World | Direct3D 11 | ● | Played | |
| Nidhogg 2 | Direct3D 11 | ● | Played. A script also goes from its start into a match, and checks picture and sound | |
| CONTROL Resonant | Direct3D 12 | ● | Played, with DLSS and frame generation | Frame generation needs ray tracing on, as it is unless you turn it off |
| BeamNG.drive | Direct3D 11 or 12 | ● | Played. A level loads in 25 s, at 85 frames a second on Direct3D 12, with DLSS | |
| PEAK | Direct3D 12 | ● | Played, on its island | Short stalls of about a millisecond |
| Ori and the Blind Forest | Direct3D 11, 32-bit | ● | Played. 60 frames a second, with sound, in full screen | |
| Portal 2 | Direct3D 9, 32-bit | ● | Played | |
| Mirror's Edge | Direct3D 9, 32-bit | ● | Played | |
| Phantom Blade Zero | Direct3D 12 | ● | Played | Its protection counts new machines, so it is started rarely |
| Celeste | .NET with XNA, 32-bit | ● | Played | |
| DOOM Eternal | Vulkan | ● | Played, in full screen, with DLSS | Short stalls in its menu on a Mac with 16 GB, of which it takes nearly 10 |
| GTA V Enhanced | Direct3D 12 | ● | Played on Mullion and D3DMetal, after its launcher signed in. Story mode only | On VKD3D / DXVK / D7VK its menu has no text and no pictures |
| Portal with RTX | Vulkan by RTX Remix, 32-bit | ○ | Stops at its start | The one game here that isn't proven yet. Needs ray tracing in Vulkan |
| God of War Ragnarök | Direct3D 12 | ● | Played, with DLSS, at about 48 frames a second | |

Kernel anti-cheat can't run, as Mast has no Windows kernel. VAC isn't of that kind.

## Launchers

| Launcher | | What was seen |
| --- | :-: | --- |
| Steam | ● | Installs, updates, signs in, shows the library, starts games |
| Rockstar Games | ● | Signs in and starts GTA V Enhanced |
| Ubisoft Connect, Battle.net, Epic Games | ◐ | Install, and show their login. Nobody has signed in |

## Programs

| Program | | What was seen |
| --- | :-: | --- |
| Notepad++, PuTTY, 7-Zip | ● | Open, edit and save from Finder |
| Node.js, LuaJIT, PyPy | ● | Eight threads and more under stress, for three rounds |
| Clang, zstd | ● | The same results as the Mac's own |
| Setups of Visual C++ 2008 to 2022, DirectX, XNA and PhysX | ● | Run through, silently: [Installers](installers.md#what-games-bring-along) |
| dgVoodoo 2.87.6 | ◐ | Its control panel works. A 32-bit Direct3D 9 game ran with its DLL through Direct3D 12 on Mullion, at 60 frames a second |
| ReShade 6.9.1 | ◐ | Loads in the same game, 32 bits with Direct3D 12, and follows its frames |

## Rules for single games

Some games need something of their own to start or to run well: another engine, an argument, another program than the one the launcher starts. Mast has
a list of these, taken from what MetalSharp learnt, and follows it by itself. It is `Resources/games.conf` in the framework,
[`resources/games.conf`](../resources/games.conf) here.

- **Your own choice always comes first.** What you set for a game in the app or in `choices.conf` counts more than its rule.
- **You can switch rules off**, for one game on its page and for all in Settings, or with `rules off` in [`choices.conf`](launching.md#options-of-a-game-and-which-engine-draws-it).
- A game that isn't in the list needs nothing.

> [!IMPORTANT]
> **ELDEN RING and its NIGHTREIGN, ARMORED CORE VI, both GTA V and Dune: Awakening run offline only.** Their protection against cheating needs Windows' kernel. Mast starts the
> game's own program without it and pretends nothing, so the companies' servers turn you away. Play alone and offline. The app says so on the game's page.

### Adding a game

```text
game ELDEN RING
steam 1245620
instead start_protected_game.exe Game/eldenring.exe
offline yes
```

| Line | Means |
| --- | --- |
| `game NAME` | A new rule begins. The name is for people |
| `steam NUMBER` | It is for the game with this number at Steam |
| `program NAME.exe` | It is for a program with this name, wherever it is |
| `instead NAME.exe PATH` | When NAME.exe is started, PATH is started in its place, from the game's folder on |
| `offline yes` | It runs only without its servers, and the app says so |
| `anticheat yes` | It can't run, because of its protection, and the app says so |
| `bridges`, `arguments`, `variable`, `set`, `override` | As in [`choices.conf`](launching.md#options-of-a-game-and-which-engine-draws-it) |
| `memory zeroed`, `memory kept`, `memory high` | For a game that reads memory it never set, or gave back already, or that wants high addresses. It makes the game's memory calls slower |
| `edit FILE OLD NEW WHOLE` | Changes OLD to NEW in a settings file of the game's before it starts, with tabs between the four |

Test: `tools/dev test rules`.

## When a game doesn't start

[When something doesn't work](trouble.md) has what to try, step by step.

---

← [Where a program's files are](containers.md) · [Docs](../README.md#docs) · Next: [When something doesn't work](trouble.md) →
