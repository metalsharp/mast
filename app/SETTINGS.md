<sub>[Mast](../README.md) / [The app](README.md) / MetalSharp's settings</sub>

# MetalSharp's settings, and Mast's

**What became of each one.** [MetalSharp](https://github.com/metalsharp/MetalSharp) runs Windows games through Wine and has many settings.
Mast has no Wine, so some of them mean nothing here. This page goes through all of them, by its
[user guide](https://github.com/metalsharp/MetalSharp/blob/main/docs/user-guide.md) of December 2026.

| Mark | Meaning |
| --- | --- |
| ● | Mast has it. Whether an engine really heeds it, no game has shown yet |
| ◐ | Mast has something equal, or a simpler form of it |
| ○ | It would make sense, and needs something in the core first |
| – | It is only about Wine, Rosetta or FEX, and falls away |

## A game's settings

| MetalSharp | | In Mast |
| --- | --- | --- |
| Graphics lane | ● | A picker in the game's row and on its page, beside the one for the next game alone and the one for all games. What the chosen engine hasn't got comes from the others |
| MetalFX | ● | 1.5×, 1.75×, 2× or off, for all games or one |
| MoltenVK ray tracing | ● | For all games or one |
| Metal Reflex | ● | Game's choice, on, boost or off, for all games or one |
| Mullion: memory saver, keep memory ready, detailed log | ● | Behind "More for Mullion", for all games or one |
| Limit framerate | ● | 30, 60 or none, for all games or one |
| Metal HUD | ● | For all games or one |
| HUD metrics | ◐ | Four sets in place of twenty boxes. `MTL_HUD_ELEMENTS` as a variable takes any |
| Environment variables | ● | For a game, with the engines' own names only, see [What the core reads](CORE.md#choices) |
| Shader caches, removed by lane | ● | On the game's page, with sizes, and on Storage for all games. A running game keeps its own |
| Favorite, hide from library | ● | On the game's page |
| Card art | ● | From Steam's own cache, else from its public server, or a picture of the person's own |
| Make report | ◐ | A text file from Storage, without the user name. It has no logs in it |
| DLL overrides | ◐ | [An engine of the person's own](README.md#what-works), with a switch to come before the game's DLLs |
| Launch arguments | ◐ | Steam's launch options do it, for each game |
| Name | ◐ | A game is called what Steam calls it |
| D3DMetal cache | ○ | Nothing in Mast reads `METALSHARP_PIPELINE_CACHE`. Clearing waits for the place where D3DMetal keeps it |
| RTX Remix | ○ | The switch for ray tracing is there. The rest that Remix needs isn't tried |
| Launch executable | ○ | Steam decides which program it starts. The app can start any single program |
| Display mode, resolution, custom resolution | ○ | The core has no setting for it |
| High resolution (Retina) | ○ | The same |
| Windows version | ○ | The core has no setting for it |
| CPU cores | ○ | The core has no setting for it |
| Low priority | ○ | The core would have to lower it when it starts a game |
| Display log | ○ | The core has no such log |
| Vulkan renderer | ○ | Mast has MoltenVK alone, in MetalVulkan |
| OpenGL renderer | ○ | Mast has WineMetalGL alone |
| msync | – | Wine's own way to wait. Mast's waits are its own |
| x87 acceleration | – | Rosetta's |
| CrossArchitecture | – | In place of FEX. Mast translates by itself |
| EAC on the Linux engine | – | FEX and a Linux Wine |
| Controller input | – | On FEX, too, controllers work without it |
| Wine configuration, registry editor, task manager, command prompt, control panel, installed programs | – | Wine's tools. For a program that hangs there is "Stop all Windows programs" |
| Steam emulator, mod loader, pack as .app | – | Not settings but functions of their own. Not planned with this page |

## The app's settings

| MetalSharp | | In Mast |
| --- | --- | --- |
| Language | ● | Twelve |
| Theme | ● | Three, light and dark |
| Library layout | ● | A list or pictures |
| Show hidden games | ● | In Settings |
| Check for updates, download and install | ● | On Updates |
| Start and stop Steam | ● | On Games, and "Stop all Windows programs" on Storage |
| Force quit running games | ● | The same, after a second click |
| Shader caches | ● | On Storage, and translated programs apart from them |
| Open logs, open data | ● | On Storage |
| Low performance mode | ◐ | The app does nothing when nobody uses it. The opening can be switched off, and Reduce Motion stops all drawings |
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
