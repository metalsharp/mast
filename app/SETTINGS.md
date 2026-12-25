<sub>[Mast](../README.md) / [The app](README.md) / MetalSharp's settings</sub>

# MetalSharp's settings, and Mast's

**What became of each one.** [MetalSharp](https://github.com/metalsharp/MetalSharp) runs Windows games through Wine and has many settings.
Mast has no Wine, so some of them mean nothing here. This page goes through all of them, by its
[user guide](https://github.com/metalsharp/MetalSharp/blob/main/docs/user-guide.md) of December 2026.

| Mark | Meaning |
| --- | --- |
| ● | Mast has it. The rows from DLL overrides to display log need a framework with `options 1`. Whether an engine really heeds a switch, no game has shown yet |
| ◐ | Mast has something equal, or a simpler form of it |
| ○ | It would make sense, and needs something in the core first |
| – | It is only about Wine, Rosetta or FEX, and falls away |

**Migrating** in the app's settings takes over those that Mast has, for games without settings in Mast ([how](README.md#migrating)).
**Not tried with a real Steam yet:** starting a game through it, and giving it a library. Only made-up folders and a stand-in have been used.

## A game's settings

| MetalSharp | | In Mast |
| --- | --- | --- |
| Graphics lane | ● | On the game's page, right below Play. For all games, and for the next game alone, on Graphics. What the chosen engine hasn't got comes from the others |
| MetalFX | ● | 1.5×, 1.75×, 2× or off, for all games or one |
| MoltenVK ray tracing | ● | On, unless it is turned off for all games or one |
| Metal Reflex | ● | Game's choice, on, boost or off, for all games or one |
| Mullion: memory saver, keep memory ready, detailed log | ● | Behind "More for Mullion", for all games or one |
| Limit framerate | ● | 30, 60 or none, for all games or one |
| Metal HUD | ● | For all games or one |
| HUD metrics | ◐ | Four sets in place of twenty boxes. `MTL_HUD_ELEMENTS` as a variable takes any |
| Environment variables | ● | For a game, any name. The engines' own go to the engines and all others to the game, `-NAME` takes one away, and each can be edited or removed |
| Shader caches, removed by lane | ● | On the game's page, with sizes, and on Storage for all games. A running game keeps its own |
| Favorite, hide from library | ● | On the game's page |
| Card art | ● | From Steam's own cache, else from its public server, or a picture of the person's own |
| Make report | ◐ | A text file from Settings and the Help menu, without the user name. It has no logs in it |
| DLL overrides | ● | For a game: `n`, `b`, `n,b`, `b,n` or `d`, by name or as a whole line from a guide. [An engine of the person's own](README.md#what-works) does it for graphics DLLs |
| Launch arguments | ● | For a game. They follow Steam's own launch options |
| Name | ◐ | A game is called what Steam calls it |
| D3DMetal cache | ◐ | Clearing it is there, on the game's page and on Storage. Nothing in Mast reads `METALSHARP_PIPELINE_CACHE`, which makes it larger |
| RTX Remix | ◐ | What it needs can be set by hand: ray tracing, and an override for its `d3d9.dll`. No switch of its own, and not tried |
| Launch executable | ● | For a game, from a list of the programs in its folder |
| Display mode, resolution, custom resolution | ● | For all games or one: eight sizes, or any from 320x200 to 16384x16384 |
| High resolution (Retina) | ● | For all games or one. Nothing has to restart for it |
| Windows version | ● | XP to 11, for all games or one |
| CPU cores | ● | For all games or one, also when Steam starts the game |
| Low priority | ● | For all games or one |
| Display log | ● | For all games or one, in the folder that Storage opens |
| Vulkan renderer | ○ | Mast has MoltenVK alone, in MetalVulkan |
| OpenGL renderer | ○ | Mast has WineMetalGL alone |
| msync | – | Wine's own way to wait. Mast's waits are its own |
| x87 acceleration | – | Rosetta's |
| CrossArchitecture | – | In place of FEX. Mast translates by itself |
| EAC on the Linux engine | – | FEX and a Linux Wine |
| Controller input | – | On FEX, too, controllers work without it |
| Wine configuration, registry editor, task manager, command prompt, control panel, installed programs | – | Wine's tools. For a program that hangs there is "Stop all Windows programs" |
| Mod loader | ◐ | The app finds the DLL that a loader comes as and offers the override. It doesn't name the loader |
| Steam emulator, pack as .app | – | Not settings but functions of their own. Not planned with this page |

## The app's settings

| MetalSharp | | In Mast |
| --- | --- | --- |
| Language | ● | Twelve |
| Theme | ● | Three, light and dark |
| Library layout | ● | A list or pictures |
| Show hidden games | ● | In Settings |
| Check for updates, download and install | ● | On Updates |
| Start and stop Steam | ● | On Games, and "Stop all Windows programs" in Settings |
| Force quit running games | ● | The same, after a second click. Option-Command-Q ends a game from anywhere |
| Shader caches | ● | On Storage, and translated programs apart from them |
| Open logs, open data | ● | On Storage |
| Low performance mode | ◐ | The app does nothing when nobody uses it. The opening can be switched off in Settings, under "More", and Reduce Motion stops all drawings |
| Window size | ◐ | The window keeps the size that it was given |
| Steam Web API key | ◐ | Not needed: Steam's own files say what is installed. What isn't installed is in Steam |
| Data location | ○ | The core has its containers in one place. Steam's libraries can be on any drive |
| Discord | ○ | Needs a word from the core when a game ends |
| Data access check | ◐ | macOS asks once for a drive, and the app says when it finds no library |
| Runtime switch, uninstall FEX or x86_64, setup wizard | – | Mast has one runtime. D3DMetal's setup has its own page |
| Liquid Glass, glass transparency | – | Mast has none on purpose |
| Restart backend, developer tools | – | The app is one program |
| Device name, streaming, VR, gamepad, other stores | – | Not settings of Mast's: functions of their own |

---

[The app](README.md) · [What the core reads](CORE.md)
