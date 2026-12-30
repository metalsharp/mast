<sub>[Mast](../README.md) / The app</sub>

# The app

**A window for Mast.** It finds the games that are installed and starts them, lets a person choose the engine that draws them, sets up Apple's
D3DMetal and a VR headset, and keeps itself up to date. It is written in SwiftUI, has no packages from others, and looks like Mast's drawings.

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="pictures/games-dark.png">
  <img src="pictures/games-light.png" width="100%" alt="The app's Games page: a tab for each launcher, Steam with a button to launch it, and below it the games of a library, each with Settings and Play.">
</picture>

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="pictures/graphics-dark.png">
  <img src="pictures/graphics-light.png" width="100%" alt="The app's Graphics page: a game's Direct3D goes through the engine Mullion to Metal, below it are the four engines to choose from, and then boxes to open for picture and speed, Mullion, the screen, and Windows and the processor.">
</picture>

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="pictures/game-dark.png">
  <img src="pictures/game-light.png" width="100%" alt="A game's page in the app: its picture with Play on top, then the engines to choose from, and then boxes to open for its other settings.">
</picture>

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="pictures/logs-dark.png">
  <img src="pictures/logs-light.png" width="100%" alt="The app's Logs page: a switch to watch the next game, with a choice of how much is written; a report to make, with a program to choose and a field for what happened; and the files that programs, engines and macOS wrote.">
</picture>

Mast is in early development, and so is its app: expect bugs. [Reports](https://github.com/metalsharp/mast/issues) help, and the app's page
Logs makes one to send along.

| At a glance | |
| --- | --- |
| **Needs** | An Apple silicon Mac with macOS 27 and Xcode's command-line tools |
| **Builds** | `build/app/Mast.app` for Apple silicon and macOS 27, or `build/intel/app/Mast.app` for Rosetta 2 and macOS 15, each in about a minute |
| **Languages** | English, German, Spanish, French, Italian, Portuguese (Brazil), Russian, Arabic, Chinese (simplified and traditional), Japanese and Korean |
| **Themes** | Black and white, baby blue and soft red, each light and dark |

**On this page:** [Building](#building) · [The pages](#the-pages) · [Big Picture](#big-picture) · [What works](#what-works) · [What is where](#what-is-where) · [Where things are kept](#where-things-are-kept) · [Migrating](#migrating) · [Updates](#updates) · [D3DMetal](#d3dmetal) · [Memory and work](#memory-and-work) · [Languages and looks](#languages-and-looks) · [Trying things](#trying-things)

## Building

```sh
app/build.sh        # or: app/build.sh test, which runs the tests first
```

| Variable | What it does |
| --- | --- |
| `MAST_IDENTITY` | The certificate to sign with. Without it the app is signed ad hoc: it runs here, and can't update itself |
| `MAST_BUILD` | `arm64` or `x86_64`, the build of Mast that the app belongs to. Without it, that of `MAST_FRAMEWORK`, else `arm64`. The app's `Info.plist` gets it as `MastBuild`, with the lowest macOS: 27 or 15 |
| `MAST_FRAMEWORK` | A built `mast.framework` to put into the app. With it `Mast.app` is complete: put it into Applications, and that is all to install |
| `MAST_VERSION` | Another version than the one in `Resources/Info.plist` |
| `JOBS` | How many files are compiled at once, 4 if it isn't set |
| `CONFIG` | `debug` builds in seconds, and is needed for [pictures](#trying-things) |

The app looks for `mast.framework` where Settings says, then in itself, beside itself, a folder up, and in `/Library/Frameworks`. So
the build finds `build/mast.framework` by itself.

```sh
MAST_BUILD=x86_64 app/build.sh        # for Rosetta 2, macOS 15 and later: build/intel/app/Mast.app
```

## The pages

After the opening, which takes under a second and ends at a click or a key, a new person sees the first steps once. Then there are these:

| Page | What a person does there |
| --- | --- |
| Games | Plays. A tab for each launcher has its games and a button to launch it. Where the launcher is missing, the tab says the next step: get the installer from the store's own page, then open it |
| Add a game folder | Makes a folder with several programs [one game](../docs/containers.md#a-game-with-several-programs): which ones it has, what Play starts, and their container |
| A game's page | Plays, and chooses the engine right below. Everything else is in boxes to open, each with a sentence on what is in it and how much was changed. Those for mods and problems come last |
| [Big Picture](#big-picture) | Plays from the sofa, with a controller, over the whole screen |
| Graphics | Chooses the engine for all games, with the same boxes |
| Your engines, D3DMetal, VR headset | Adds what Mast comes without, step by step. The build for Rosetta 2 shows D3DMetal only if its framework has the bridge to it |
| Updates | [Updates](#updates), opens a new version's release notes on GitHub, and sees what is installed |
| Storage | Clears caches, and looks after containers and folders |
| Logs | [Watches the next game, makes a report, and shows what was written](../docs/trouble.md#see-what-happened-and-report-it), with names and secrets hidden |
| Settings | Chooses theme, light or dark, and language, adds libraries, migrates, gets help. Rarely used things are in the box "More" |

What a person starts is shown at the window's lower edge on every page, with what is being waited for: somebody to sign in to Steam, Steam,
or the program's first window. It goes when that window is there. What fails is said on top of the page, with a button for the next step, such as
another engine, the missing launcher, or a library to add.

The programs that run are listed at the bottom of the sidebar. The red button there, **Stop all**, asks once and then ends all of them. The app stays open.

## Big Picture

The games as large pictures over the whole screen, for a controller and a screen that is far away. The controller's menu button opens it from
any page, and so do View > Big Picture (⇧⌘B) and, while a controller is connected, a button on the page Games. The Home button does it too where
macOS passes it on; usually macOS keeps it for itself.

| Controller | Key | What it does |
| --- | --- | --- |
| Stick or cross | Arrows | Goes from game to game. Held, it goes on |
| L1 and R1 | ⇧⇥ and ⇥ | The shelf before and the next: all games, each launcher's, and the others |
| A | Return | Plays the game, or shows it if it runs |
| X | ⌫ | Stops the game that runs, after a question. Steam and other programs go on |
| Y | Space | The game's engine, frame limit, Metal HUD and favourite, and with a headset "Play in VR" |
| B or the menu button | Escape | Goes back. From the games it opens a menu: the launchers, "Stop all" and the way out |

The letters are an Xbox controller's. The view shows the buttons as they are on the one that was used last.

- **The app hears a controller only while it is in front.** What is pressed in a game does nothing here, and a button that is still held when a game
  ends counts only after it was let go.
- When the game that was in front ends, the view comes to the front again, with the same game chosen.
- **What needs a pointer or a text is left to the window:** adding games, signing in to Steam, all other settings. A launcher's own window needs a
  mouse, unless the launcher knows controllers itself.
- Controllers that only SDL knows, such as some of Valve's, work in games and not here: the app has just what macOS knows.

## What works

| Function | State |
| --- | --- |
| Steam's libraries, inside and outside the Mac | ● Works. New games, removed ones and drives that come and go show up by themselves |
| Play, on each game's row, picture and page | ◐ Shows what it waits for. Starts Steam, waits until somebody is signed in, then asks it for the game. A game that isn't Steam's is started by its launcher or by itself. [Tried with a stand-in for `mast`](CORE.md#playing-and-steams-libraries), not with a real Steam yet |
| A button for each launcher in Mast: Steam, Ubisoft Connect, EA app, Epic Games, Battle.net, Rockstar Games, GOG Galaxy | ◐ The same. One that isn't there is offered as its store's own Windows installer, which the browser loads |
| Migrating from MetalSharp-Wine, CrossOver or any folder with `drive_c` | ◐ [Works on made-up folders](#migrating) |
| Rules for single games, from the framework | ● Shown on the game's page, and can be switched off for one or for all |
| A Mac app for a game, on its page, and a switch against automatic ones | ● Works with the core's own list |
| Containers, with sizes, and into the Trash | ● Works. One in which something runs stays |
| An installer into a container that is there, from the game's page or Storage | ● Works |
| [Game folders](CORE.md#game-folders) with several programs | ● Work, with `folders 1`: the core's tests read such a file. Found by names and sizes, at most eight levels down and for ten seconds; no program is run and no link followed |
| MetalVR: its install, its server, SteamVR's set-up, and this app as the headset's home | ◐ [Tried with MetalVR's made-up headset](../docs/vr.md), not with a real one |
| Several versions of D3DMetal | ● One is in use, the others stay beside it |
| Big Picture | ◐ Tested with made-up controller values and with the keyboard, not with a real controller yet |
| Pictures of games | ● From Steam's cache on the Mac, else from its public server by the game's number, or the person's own. A game or program without one shows the icon of its `.exe` |
| Clearing shader caches, of one game or of all, by engine | ● Works, tried on made-up folders. A game that runs keeps its own. D3DMetal's is [shared with MetalSharp](CORE.md#the-caches-that-the-app-clears) |
| Engine and switches for a program started in the app | ● Works, by the variables that Mast has now |
| Engine and switches for a game that Steam starts: for the next one alone, for each, or for all | ◐ Kept in `choices.conf`, which a framework with `choices 1` reads. No game has shown it yet |
| A game's screen size, window, Retina, Windows version, processors, priority, start program, arguments, DLL overrides and own variables | ◐ The same, with `options 1`. The core's own test program got all of them but Retina, window, priority and log from a file that the app wrote |
| Mods | ● Finds the DLL that a loader comes as, and offers the override that it needs |
| Frame limit, MetalFX, Reflex, Mullion's switches, variables | ◐ Given to the engines by the variables that they read. No game has shown the effect yet |
| A person's own DLLs as an engine | ◐ Made, checked and kept, and needs a framework with `engines 1` |
| A person's own [graphics runtime](CORE.md#graphics-runtimes), with a Mac library | ◐ The same, with `runtimes 1`. Tried with a small one of Mast's tests |
| Linux programs | ◐ A game's page has the switch "Linux mode": its Linux version starts if its folder has one, or else the one for Windows. "Add a game…" takes Linux programs too: see [Linux programs](../docs/linux.md) |
| Logs, watching the next game, and reports | ● Work, with `watch 1` for the next game. Nothing is sent by the app |
| What the last game really got | ◐ Shown as soon as the core writes it |
| D3DMetal's setup | ● Works with a stand-in image. Nobody has gone through it with Apple's yet, as that takes a person's own yes to Apple's licence |
| Updates | ● Work, on APFS, HFS+ and ExFAT disks |

What waits for the core is described in [What the core reads](CORE.md), and what became of each of MetalSharp's settings in [MetalSharp's settings](SETTINGS.md). A framework says in its file `Resources/features` what it can
do. Until then the pages say "Kept, but not used yet", and the drawing on the Graphics page shows the engine that games really get.

## What is where

| Folder | What it has |
| --- | --- |
| `Sources/MastKit` | Everything that the app does, without a window: Steam's files, preferences, engines, caches, pictures, disk images, updates |
| `Sources/Mast` | The window. `Model.swift` has its state, `Skeleton.swift` its parts, `Starting.swift` what goes on after a click on Play and what helps when it fails, `Updating.swift` the update as the window sees it, `Theme.swift` its colours, `Emblem.swift` its drawings, `Games.swift`, `GamePage.swift`, `FolderPage.swift`, `Pages.swift`, `MorePages.swift`, `UpdatesPage.swift` and `HeadsetPage.swift` its pages, `HeadsetPanel.swift` the window in the headset, `Pads.swift` the controllers, `BigPicture.swift` what they do in Big Picture and `BigPictureView.swift` its drawing, `Kept.swift` and `OptionRows.swift` the rows for settings and caches |
| `Resources` | `Info.plist`, and a folder of texts for each language |
| `Tests` | `MastKitTests` for the first and `MastTests` for texts and colours. All data in them is made up |

`@State` is a macro since macOS 27's SDK, and its plugin comes only with Xcode. `Held.swift` does the same without it.

## Where things are kept

In `~/Library/Application Support/Mast`, outside the app, so that an update or a new copy of the app finds it again:

| File | What it has |
| --- | --- |
| `App/settings.json` | Theme, language and choices. An unreadable one is set aside, not deleted |
| `App/Pictures` | Pictures that the person chose, small copies |
| `App/Updates` | A download, and what an update that isn't finished has done so far |
| `App/place.json` | Where the app and its framework were when all that points to them was last brought up to date |
| `choices.conf` | The choices, for the core |
| `folders.conf` | The game folders with several programs, for the core |
| `Games` | Games that were copied from another app and aren't Steam's |
| `Engines` | The person's own engines |
| `D3DMetal` | Apple's framework, its licence and its acknowledgements |
| `MetalVR` | MetalVR, if the person installed it |

In `~/Library/Caches/Mast`, where all of it can be made again:

| Folder | What it has |
| --- | --- |
| `App/Pictures` | Pictures from Steam's server, at most 450 pixels high and 64 MB in all |
| `Bridges` | The engines' caches. The app counts and clears those that it [knows](CORE.md#the-caches-that-the-app-clears), and nothing else |
| `Translations` | The core's. The app clears it only when no Windows program runs |

Mullion's detailed log and the display log go to `~/Library/Logs/Mast`, and what a watched game wrote to a folder with the date in `Watched` there. D3DMetal's cache is in a folder of Apple's own.

## Migrating

Settings has "Migrate from MetalSharp-Wine", "Migrate from CrossOver" and "Another folder". The app lists what is there with sizes, and
the person chooses. The old app's folder is only read: nothing in it is changed, moved or deleted, and a test compares it before and after.

Steam in Mast has to be closed for it, as it writes its own list of libraries when it ends. If it still runs, also without a window, the app says
so before it copies anything, and "Quit and continue" closes it and goes on.

| What | What becomes of it |
| --- | --- |
| A Steam library outside the old app's folder | Stays where it is and becomes a library of the Steam in Mast |
| A Steam game inside it | Is copied into Mast's Steam, or into `Mast Games/SteamLibrary` on the disk where it is. On APFS the copy shares its blocks and takes no room |
| A game of another store, or of none | Is used where it is, or copied to `Games` in Mast's folder or `Mast Games` on its disk |
| MetalSharp's engine, variables, DLL overrides, arguments, start program, Windows version, processors, priority and Retina for a game | Become Mast's, if the game has no settings in Mast yet. What Mast has nothing for is named |
| Sign-ins, tokens, Wine's registry and Windows files | Are never opened or copied, but for `system.reg`, where the app reads which games are installed. The account's number in Steam's file about a game becomes 0 in the copy |
| Saves | Stay. Finder shows where they are |

## Updates

An update replaces all of Mast: the app, `mast.framework` in it with its engines, the small `Mast.app` in it that opens `.exe` files, and
what is outside the app and belongs to it. The app asks GitHub's list of releases when it starts, if that is switched on, and when a person clicks. A release
has a tag such as `v0.2` and a disk image for each build, with `Mast.app` in it:

| File | For |
| --- | --- |
| `Mast-0.2-arm64.dmg` | Apple silicon, macOS 27 and later |
| `Mast-0.2-x86_64.dmg` | Rosetta 2, macOS 15 and later |
| The same names with `.sha256` at the end | The SHA-256 of each, as `shasum -a 256` writes it |

**An app takes the file of its own build and no other.** Which one it is, the processor of its framework's `libmast.dylib` says, then `MastBuild` in its `Info.plist`.

1. **Download.** The size and the SHA-256 must be right, and there must be room for the new app beside the old one.
2. **Check.** The image is opened where nobody sees it, and the app copied to the disk where Mast is, under a name of its own. It must be signed by the
   same team, with the same identifier, be the same build, have the version that the release says, and run on this macOS. Nothing of it runs before.
3. **Wait.** While programs run with this Mast, Steam too, nothing is replaced. The page names them. The update goes on by itself when the last
   one has ended, or after a click on "End them and update", or at the next start.
4. **Swap.** Both apps change places in one step, so there is never none or half of one. On a disk that can't do that, such as ExFAT, it is three renames.
   If a program started in that moment, they change back.
5. **Start.** The old one is kept until the new one has started and said so. If it doesn't, or the Mac goes off in between, the old one comes back.
6. **Around it.** The new version brings up to date what is outside: see below.

| Where the app is | What happens |
| --- | --- |
| Applications, the person's own Applications, any folder, another disk, under another name | It is replaced there and keeps its name. One that was moved while an update waited is found again |
| A folder that the person can't write to | The page says so, and offers the download |
| In the disk image, or run by macOS from a hidden place because it was never moved | The page asks for the app to be moved to Applications first |

| What is outside the app | What happens |
| --- | --- |
| The apps of Windows programs in `~/Applications/Mast` | They start with the new version, and get its small starter program |
| What keeps them up to date in `~/Library/LaunchAgents`, and the opener of `.exe` and `.msi` files | Point to the app where it is now |
| A `mast.framework` that Settings names, as in `/Library/Frameworks`, of the same makers and the same build | Is replaced, if it is older. If it can't be, the app uses its own from then on and says so |
| Another person's build, another build, a newer one | Stays |

This is done after an update and after the app was moved, once (`Sources/MastKit/Surroundings.swift`). An older copy of Mast beside a newer one leaves everything as it is.

A private repository looks the same as one without a release, and there is no token in the app. An app for others also has to be notarized by
Apple, see [Releasing](../docs/releasing.md).

## D3DMetal

Mast may not bring Apple's framework along. The app opens Apple's download page, and from then on notices when the file is in the
Downloads folder. A disk image can also be dropped on the page.

- **The licence is the person's own business.** The app reads Apple's text out of the image without opening it, shows all of it, and
  opens the image only after a click on Agree. From macOS 26 on it uses `diskutil`, before that `hdiutil`, and in both cases it reads
  first whether the image has a licence.
- **Apple's framework stays as it is.** It is copied whole, its signature must be Apple's before and after, and it isn't signed again.
- It takes a version with code for the build's processor, from 3 on, as the bridge does. For arm64 that is 4.0 beta 4 and later.

## Memory and work

Measured before the pages got their present form, with the release build on an Apple silicon Mac with macOS 27.4, 12 games in two libraries:

| | |
| --- | --- |
| Memory after the start (`footprint`) | 30 MB |
| Memory with the list of games and their pictures | 37 MB |
| Memory after a while in most pages | 40 MB |
| Memory after every part of a game's page was open and in use | 56 MB |
| Processor time in 30 idle seconds | 0.00 s |
| Threads when idle | 4 |

Nothing is asked for again and again when nobody uses the app. Only while a program starts does it look twice a second for its window, for three minutes at most, and Big Picture looks every other second which games run. Folders are watched by the kernel's events, drives by the workspace's, long lists and their pictures are made as they come into view, at most 12 MB of pictures are kept in memory, and
an animation is only there while something goes on. Libraries and pictures that are still being read have empty frames in their places. With Reduce Motion on, the drawings stand still.

## Languages and looks

- A language is a folder in `Resources` and a line in `Words.swift`. The tests compare all of them: the same texts, the same places
  for names, none left in English, none that nothing shows. **No native speaker has read the translations yet.**
- Arabic goes from right to left. Mast's emblem and ticks aren't mirrored.
- Buttons, switches, lists to choose from and the sidebar are drawn by the app, so that macOS doesn't draw them in glass. The menu bar, the
  panels to choose a file, the window's three buttons and scroll bars are macOS's own.
- The tests also check that text has a contrast of at least 4.5 to 1 in every theme.

## Trying things

Each of these is a variable for the app's environment. With the first two it leaves the real files alone, caches and logs included.

| Variable | What it does |
| --- | --- |
| `MAST_APP_SUPPORT` | Another folder instead of `~/Library/Application Support/Mast`. Other apps' folders are then looked for in `Home` in it |
| `MAST_APP_VOLUMES` | Another folder instead of `/Volumes` |
| `MAST_APP_FEED` | Another address for the list of releases |
| `MAST_APP_PICTURES` | Another address for pictures of games |
| `MAST_APP_SECTION` | The page to begin with: `games`, `graphics`, `engines`, `toolkit`, `vr`, `updates`, `storage`, `logs` or `settings` |
| `MAST_APP_PICTURE` | Debug builds only: draws the window into this PNG file without showing it. `MAST_APP_SIZE`, `MAST_APP_WAIT` and `MAST_APP_SCRIPT`, a state such as `starting` or `found`, go with it |
| `MAST_APP_GROUP` | Debug builds only: the box that a game's page begins with, as `graphics` |

`python3 app/pictures.py FOLDER [PAGE…]` draws every page with a made-up library that way, with `--dark`, `--theme`, `--language`, `--size` and `--new`, a person who has just begun.

One test needs a real certificate and is skipped without `MAST_IDENTITY`: it makes sure that an app of the same team is taken and one
of another isn't.
