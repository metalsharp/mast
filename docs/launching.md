<sub>[Mast](../README.md) / [Docs](../README.md#docs) / Starting programs</sub>

# Starting programs

How a Windows program becomes something you double-click on a Mac: from Downloads, from a launcher such as Steam, or
with a mod loader beside it.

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

| Launcher | Where Mast reads what is installed | What the app does |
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

A file is told from a new download by its number on the disk and the time it was made. The container's file
`.mast.bundles` has the list.

Nothing of Mast runs in between. launchd watches the folders concerned and starts Mast.app without a window for a
moment when one changes. Its job is `~/Library/LaunchAgents/framework.mast.apps.plist`; it is there only while an app
needs it, and is listed in System Settings under Login Items.

## Where files go

A program's `C:` drive is a folder on the Mac, its **container**. To see it, choose **Show Files in Finder** in the menu with
the program's name, at the top left of the screen. All containers are here; in the Finder, Go › Go to Folder… (⇧⌘G) takes the path:

```
~/Library/Application Support/Mast/Containers
```

| What | Where in the container |
| --- | --- |
| Steam | `Program Files (x86)/Steam`; its games are in `steamapps/common` there, unless you gave Steam another library |
| Most programs | `Program Files` or `Program Files (x86)` |
| Saved games and settings | `Users/User`, mostly in `Documents`, `Saved Games` and `AppData` |

A container's name is a long number made from the program's company and product. `mast containers` lists them with the
programs' names, and `mast containers path ID` says where one is. The program's own folder is its `D:` drive.

**A new version of Mast** changes nothing there. Replace Mast.app, or `mast.framework`, and start the program again: Steam stays
installed and signed in, with its games. Deleting a container deletes all that is in it, games and saved games too.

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

## Options of a game, and which engine draws it

Until Mast's app has a page for it, a text file does it: `~/Library/Application Support/Mast/choices.conf`.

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
| `DXVK` | Direct3D 3 to 12, by Vulkan |
| `D3DMetal` | Direct3D 11 and 12 of 64-bit games, with the person's own copy of Apple's Game Porting Toolkit 4 |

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

`include/mast.h` has `mast_app_add`, `mast_apps_update`, `mast_program_icon` and `mast_signer`. In the Terminal:

```
mast apps                    lists them
mast apps add program.exe    makes one
mast apps update             does now what launchd starts by itself
mast inspect program.exe     says who signed a program, among other things
```

---

← [Building and testing by command](agents.md) · [Docs](../README.md#docs) · Next: [Games and programs](games.md) →
