<sub>[Mast](../README.md) / [Docs](../README.md#docs) / Starting programs</sub>

# Starting programs

**Double-click a Windows program, and it runs.** It then has an app of its own, like any other on your Mac.

> [!IMPORTANT]
> **Mast is in early development. Expect bugs, crashes and games that don't run yet.** [When something doesn't work](trouble.md) helps.

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="../assets/docs/launching-app-dark.svg">
  <img src="../assets/docs/launching-app-light.svg" width="100%" alt="From a downloaded program to a Mac app. Open: a double click asks once who signed it, takes the container of its folder or its launcher, and runs it with the DLLs of mods beside it. App: in Applications, Mast, with its own name and icon; a game of a launcher starts through the launcher. Later: when the program is deleted its app goes and saved games stay, an app that is deleted stays away, a new download brings it back, and an app follows a program that is moved.">
</picture>

## A program from the internet

Double-click the `.exe` where it lies. Mast.app opens it.

1. **A question, once.** Before a downloaded program runs for the first time, Mast says which program downloaded it
   and who signed it: `Signed by` with the name in a signature that Mast has verified, that nobody signed it, or that
   its signature isn't good. The answer is kept with the file, so a new download is asked about again.
2. **It runs** in a container of its own folder's.
3. **It gets an app** in `~/Applications/Mast`, with its own name and icon. From then on Spotlight, Launchpad and the
   Dock find it like any app.

An installer gets no app; what it installs does, from its shortcuts. Mast knows installers by the words that Windows'
own installer detection looks for.

## Games of launchers

Every game that a launcher installs gets an app that starts the game through the launcher, so it is signed in.

| Launcher | How Mast knows what is installed | What the app does |
| --- | --- | --- |
| Steam | `libraryfolders.vdf` and `appmanifest_*.acf`, in all libraries, also on other disks | `steam.exe -silent -applaunch ID` |
| Epic Games | The files in `Data\Manifests` | Opens the launcher's own link for the game |
| Others | Shortcuts on the desktop and in the Start menu, `.lnk` and `.url`, and the entries for uninstalling | What the shortcut does |

The icon is the one of the game's program, or the launcher's picture where that is small.

## When apps go, and stay away

| What happens | What Mast does |
| --- | --- |
| The program is deleted, or its game uninstalled | Its app goes. Saved games stay in the container |
| The program is moved on the same disk | Its app follows it |
| Its disk isn't connected | Nothing: the app stays |
| You delete the app | It stays away, also when you start the program again |
| You download the program again, or install the game again | It gets an app again |

**No Mac apps, please:** Settings in Mast's app has a switch for it, which writes `apps off` below the first line of `choices.conf`. A game's page can still make
one for that game.

Nothing of Mast runs in between. macOS watches the folders and starts Mast.app for a moment, without a window, when one changes. That is why
**Mast is listed in System Settings under Login Items**.

## Where files go

Each program has a folder of its own, with a `C:` drive in it: [Where a program's files are](containers.md).

## Mac shortcuts

In a window, the shortcuts of the Mac work in Windows programs. In full screen, and in a game that reads the keyboard itself, each
key is what it is.

| On the Mac | The program gets |
| --- | --- |
| ⌘ with a letter, a digit, `+`, `−`, `,` or `/`, and ⌘↩ | Control with it: ⌘C, ⌘V, ⌘S, ⌘F, ⌘W, … |
| ⇧⌘Z | Control+Y, to redo |
| ⌘← and ⌘→ | Home and End |
| ⌘↑ and ⌘↓ | Control+Home and Control+End |
| ⌥← and ⌥→, ⌥⌫ | Control with them: by words |
| ⌘[ and ⌘] | Alt+← and Alt+→: back and forward |
| ⌘. | Escape |
| ⌘H, ⌘M and ⌘Q | Nothing: they hide, minimise and quit it |

With Shift they select, as on the Mac. `keys windows` among a game's options turns this off.

### Force quit a game

**⌥⌘Q ends every game that runs under Mast**, in full screen too, and also one that hangs. Steam and the other launchers stay open. What the
game hasn't saved is lost. Five seconds after a game's window opens, a panel at the screen's edge says so, and goes away by itself.

The keys work while a program of Mast's has a window, or Mast's app is open. macOS asks for no permission.

## Options of a game, and which engine draws it

Mast's app has pages for this. A text file does the same: `~/Library/Application Support/Mast/choices.conf`.

```text
choices 1
game /Users/me/steamapps/common/The Game
bridges DXVK
set MTL_HUD_ENABLED=1
```

`game` has the game's folder on the Mac, without quotes, and the lines below it are for that game. `game` alone is for all games. The file is read as each
game starts, so a running Steam needs no new start. `last-game.conf` beside it says which engine a game asked for and got.

| `bridges` | Draws |
| --- | --- |
| `Mullion` | Direct3D 9 to 12, the default |
| `DXVK` | VKD3D / DXVK / D7VK: Direct3D 3 to 12, by Vulkan |
| `D3DMetal` | Direct3D 11 and 12 of 64-bit games, with the person's own copy of Apple's Game Porting Toolkit 4, or 3 in the build for Rosetta 2 |

Some games come with [a rule of Mast's](games.md#rules-for-single-games). What is in this file counts more, and `rules off` leaves the rule out.

Other lines: `arguments -windowed`, `variable NAME=value` for the game's environment, `override dxgi=n` for a DLL of the game's before Mast's, `network off`,
`sandbox on`, `keys windows`, and `set` for the engines' own switches. In Terminal, `MAST_BRIDGES=DXVK mast run game.exe` does it for one start.

## ReShade and other mod loaders

Most of them are a DLL with the name of one of Windows' own, put beside the game. **Put it there, and start the
game**: no setting is needed. These names are taken from the game's folder:

`dxgi` `d3d8` `d3d9` `d3d10` `d3d10_1` `d3d11` `d3d12` `ddraw` `opengl32` `dinput` `dinput8` `dsound` `winmm` `version`
`winhttp` `wininet` `msacm32` `msvfw32` `xinput…`

- A copy of Microsoft's own DLL isn't taken, as some games have old ones beside them. Neither is one for another
  processor.
- The mod's DLL finds Mast's in `C:\Windows\System32`, where it looks for Windows' own.
- Hooks that rewrite the first bytes of a Windows function work: each function begins with bytes that hook libraries
  know.
- An engine of your own that is set to come before the game's DLLs also comes before a mod's.
- To choose otherwise for one game, give the DLL an override in the game's settings in Mast's app.

Tests: `tests/launching/run.sh` for the apps, and `tests/processes/mods.sh` for the DLLs, with a stand-in for a mod
loader. ReShade itself hasn't been tried yet.

## For apps that use the framework

`include/mast.h` has `mast_app_add`, `mast_apps_update`, `mast_program_icon`, `mast_signer` and `mast_is_addon`. In the Terminal:

```
mast apps                    lists them
mast apps add program.exe    makes one
mast apps update             does now what launchd starts by itself
mast inspect program.exe     says who signed a program, among other things
```

---

[Docs](../README.md#docs) · Next: [Where a program's files are](containers.md) →
