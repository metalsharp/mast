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
2. **It runs** in [a container](containers.md) of its own.
3. **It gets an app** in `~/Applications/Mast`, with its own name and icon. From then on Spotlight, Launchpad and the
   Dock find it like any app.

A program that you drop on Mast's app, or choose there with **Run a program**, is opened the same way.

To have a game in the app's list, choose **Add a game…** under **Other games**. A folder with a launcher, the game and its tools is one game with
[**Add a game folder…**](containers.md#a-game-with-several-programs).

An installer gets no app; what it installs does, from its shortcuts. Mast knows installers by the words that Windows'
own installer detection looks for.

## A game that brings its own installers

Many games need something of Microsoft's or others that Windows doesn't have by itself, and bring its installer in a folder such as `_Redist`.
**Open the game, not the installers.** If something is missing, Mast finds the installer in the game's folder and asks once:

| Answer | What happens |
| --- | --- |
| **Install and Open** | The installers run one after another, then the game starts |
| **Open Anyway** | The game starts without them. Mast asks again when the game has changed |
| **Cancel** | Nothing |

- **What Mast looks for:** Visual C++, DirectX's older parts (`d3dx9_43.dll` and the like), OpenAL and PhysX.
- **An installer whose maker's signature is good** installs for every program, so the next game has it already.
- **One that Mast can't verify**, as OpenAL's old one, is a question of its own. It installs for this game alone, and shows its own windows.
- **It worked if the DLL is there**, whatever the installer said. One that failed isn't run again by itself.
- **A game of Steam's, Epic's or another launcher's** is left to the launcher, which installs these itself.

## A game that brings none

**If a program can't start because something of these is missing, an alert names it**, and what brings it. If the folder has the installer, it offers that. If not:

1. Click **Download and Open**.
2. Mast downloads the installer of Visual C++ or DirectX from Microsoft, checks that Microsoft signed it, and installs it for all your Windows programs.
3. The program opens.

- **Nothing is downloaded before you click.** By installing you accept Microsoft's licence. **Cancel** stops the download.
- **What isn't Microsoft's own signed installer never runs.** It is deleted, and so is the right one once it did its work.
- **If the download fails,** the alert says why, and has a button to Microsoft's page.
- **OpenAL, PhysX and DLLs of the game itself** aren't downloaded. The alert only names them.
- **A program that another one started,** as a game by its launcher, is that one's to start again: Mast says when it is time.

In Terminal, `mast run` says the same with the address, asks nothing and downloads nothing.

**If macOS doesn't let Mast use the folder:** macOS asks once for Downloads, the desktop, Documents and other disks. If you said no, Mast tells you which folder it is, and a button opens System Settings at Privacy & Security, Files & Folders. The program starts by itself once you turned the folder on.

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

`game` has the game's folder on the Mac, without quotes, and the lines below it are for that game. `game` alone is for all games, and a game is a program in a Steam library or below a folder that a `game` or `library` line names. So for a game of Battle.net's, EA's or Ubisoft's, `game` alone does nothing until its folder is named: write `game` with the folder, or add it with *Add a game folder* in the app. The file is read as each
game starts, so a running Steam needs no new start. `last-game.conf` beside it says which engine a game asked for and got.

| `bridges` | Draws |
| --- | --- |
| `Mullion` | Direct3D 9 to 12, the default |
| `DXVK` | VKD3D / DXVK / D7VK: Direct3D 3 to 12, by Vulkan |
| `D3DMetal` | Direct3D 11 and 12 of 64-bit games, with the person's own copy of Apple's Game Porting Toolkit 4, or 3 in the build for Rosetta 2 |

Some games come with [a rule of Mast's](games.md#rules-for-single-games). What is in this file counts more, and `rules off` leaves the rule out.

Other lines: `arguments -windowed`, `variable NAME=value` for the game's environment, `override dxgi=n` for a DLL of the game's before Mast's, `network off`,
`sandbox on`, `keys windows`, and `set` for the engines' own switches. In Terminal, `MAST_BRIDGES=DXVK mast run game.exe` does it for one start.

A game's Direct3D 11 calls that set again what is set already don't go to the engine, which saves a game with many draws much of its time. If you suspect
that of a wrong picture, `set MAST_CALLS=all` in the game's entry sends every call. Draws also wait for the next call that isn't one and go to the engine
together; `set MAST_CALLS=draws` ends only that.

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
- An override of a mod's DLL, `n` or `n,b`, still leaves it Mast's own by the path in `C:\Windows\System32`. The DLLs that Windows
  itself is made of, such as `kernelbase` and `ntdll`, take none: no program works without Mast's.

- A mod that looks for the DLL it stands before as `dinput8_real.dll` or the like gets Mast's own, so nothing has to be renamed.
- **ReShade's add-ons** (`.addon32`, `.addon64`) may need a Microsoft package that the game itself doesn't. For a game that the app starts,
  Mast gets it before the game does, as a program goes on without an add-on that can't load.

### A game that Mast sets up

For Transformers: Fall of Cybertron, Mast's app asks before the game starts whether to set up dgVoodoo, ReShade, AeonSR, RadiantGI,
LumeniteFX and iMMERSE. It loads them from their makers, each file checked by its size and SHA-256, puts them beside the game, chooses
Mullion for it and starts it.

- **iMMERSE Pro and Ultimate** are paid, so Mast never loads them. It uses your own copy if the zip is in a folder over the game or in
  Downloads, and the free part, which has no traced light, otherwise.
- RadiantGI and LumeniteFX are in ReShade's menu, which the Home key opens, and are off at first.
- **Nothing is replaced.** If a file of the same name is there and isn't from Mast, the setup stops and says which. What it put there is
  listed in `mods-installed.json` beside the game: delete those files to undo it.
- **Don't ask again** counts for that game alone.

Tests: `tests/launching/run.sh` for the apps, and `tests/processes/mods.sh` for the DLLs and add-ons, with a stand-in for a mod
loader. ReShade's own setup was tried by hand: it finds the game, installs, and its menu opens in the game.

## For apps that use the framework

`include/mast.h` has `mast_app_add`, `mast_apps_update`, `mast_program_icon`, `mast_signer`, `mast_is_addon` and `mast_folder_container`. In the Terminal:

```
mast apps                    lists them
mast apps add program.exe    makes one
mast apps update             does now what launchd starts by itself
mast inspect program.exe     says who signed a program, among other things
```

---

[Docs](../README.md#docs) · Next: [Where a program's files are](containers.md) →
