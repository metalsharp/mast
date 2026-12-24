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
