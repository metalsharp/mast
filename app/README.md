<sub>[Mast](../README.md) / The app</sub>

# The app

**A window for Mast.** It finds the games that are installed and starts them, lets a person choose the engine that draws them, sets up Apple's
D3DMetal and a VR headset, and keeps itself up to date. It is written in SwiftUI, has no packages from others, and looks like Mast's drawings.

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="pictures/graphics-dark.png">
  <img src="pictures/graphics-light.png" width="100%" alt="The app's Graphics page: a game's Direct3D goes through the engine Mullion to Metal, below it are the engines to choose from, then the one for the next game alone, and then the switches.">
</picture>

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="pictures/game-dark.png">
  <img src="pictures/game-light.png" width="100%" alt="A game's page in the app: Play, what Mast's rule for the game changes, and boxes for its graphics, screen, Windows and processor, start, DLLs, variables and shader caches.">
</picture>

| At a glance | |
| --- | --- |
| **Needs** | An Apple silicon Mac with macOS 27 and Xcode's command-line tools. Xcode itself isn't needed |
| **Builds** | `build/app/Mast.app`, 4 MB, in about a minute |
| **Languages** | English, German, Spanish, French, Italian, Portuguese (Brazil), Russian, Arabic, Chinese (simplified and traditional), Japanese and Korean |
| **Themes** | Black and white, baby blue and soft red, each light and dark |

**On this page:** [Building](#building) · [What works](#what-works) · [What is where](#what-is-where) · [Where things are kept](#where-things-are-kept) · [Migrating](#migrating) · [Updates](#updates) · [D3DMetal](#d3dmetal) · [Memory and work](#memory-and-work) · [Languages and looks](#languages-and-looks) · [Trying things](#trying-things)

## Building

```sh
app/build.sh        # or: app/build.sh test, which runs the tests first
```

| Variable | What it does |
| --- | --- |
| `MAST_IDENTITY` | The certificate to sign with. Without it the app is signed ad hoc: it runs here, and can't update itself |
| `MAST_FRAMEWORK` | A built `mast.framework` to put into the app. With it `Mast.app` is complete: put it into Applications, and that is all to install |
| `MAST_VERSION` | Another version than the one in `Resources/Info.plist` |
| `JOBS` | How many files are compiled at once, 4 if it isn't set |
| `CONFIG` | `debug` builds in seconds, and is needed for [pictures](#trying-things) |

The app looks for `mast.framework` where Settings says, then in itself, beside itself, a folder up, and in `/Library/Frameworks`. So
the build finds `build/mast.framework` by itself.

## What works

| Function | State |
| --- | --- |
| Steam's libraries, inside and outside the Mac | ● Works. New games, removed ones and drives that come and go show up by themselves |
| Play, on each game's row, picture and page | ◐ Starts Steam, waits until somebody is signed in, then asks it for the game. A game that isn't Steam's is started by its launcher or by itself. [Tried with a stand-in for `mast`](CORE.md#playing-and-steams-libraries), not with a real Steam yet |
| A button for each launcher in Mast: Steam, Ubisoft Connect, EA app, Epic Games, Battle.net, Rockstar Games, GOG Galaxy | ◐ The same. One that isn't there is offered as its store's own Windows installer, which the browser loads |
| Migrating from MetalSharp-Wine, CrossOver or any folder with `drive_c` | ◐ [Works on made-up folders](#migrating) |
| Rules for single games, from the framework | ● Shown on the game's page, and can be switched off for one or for all |
| A Mac app for a game, on its page, and a switch against automatic ones | ● Works with the core's own list |
| Containers, with sizes, and into the Trash | ● Works. One in which something runs stays |
| MetalVR: its install, its server, SteamVR's set-up, and this app as the headset's home | ◐ [Tried with MetalVR's made-up headset](../docs/vr.md), not with a real one |
| Several versions of D3DMetal | ● One is in use, the others stay beside it |
| Pictures of games | ● From Steam's cache on the Mac, else from its public server by the game's number, or the person's own |
| Clearing shader caches, of one game or of all, by engine | ● Works, tried on made-up folders. A game that runs keeps its own. D3DMetal's is [shared with MetalSharp](CORE.md#the-caches-that-the-app-clears) |
| Engine and switches for a program started in the app | ● Works, by the variables that Mast has now |
| Engine and switches for a game that Steam starts: for the next one alone, for each, or for all | ◐ Kept in `choices.conf`, which a framework with `choices 1` reads. No game has shown it yet |
| A game's screen size, window, Retina, Windows version, processors, priority, start program, arguments, DLL overrides and own variables | ◐ The same, with `options 1`. The core's own test program got all of them but Retina, window, priority and log from a file that the app wrote |
| Mods | ● Finds the DLL that a loader comes as, and offers the override that it needs |
| Frame limit, MetalFX, Reflex, Mullion's switches, variables | ◐ Given to the engines by the variables that they read. No game has shown the effect yet |
| A person's own DLLs as an engine | ◐ Made, checked and kept, and needs a framework with `engines 1` |
| What the last game really got | ◐ Shown as soon as the core writes it |
| D3DMetal's setup | ● Works with a stand-in image. Nobody has gone through it with Apple's yet, as that takes a person's own yes to Apple's licence |
| Updates | ● Work with a stand-in feed. There is no release yet, and the app says so |

What waits for the core is described in [What the core reads](CORE.md), and what became of each of MetalSharp's settings in [MetalSharp's settings](SETTINGS.md). A framework says in its file `Resources/features` what it can
do. Until then the pages say "Kept, but not used yet", and the drawing on the Graphics page shows the engine that games really get.

## What is where

| Folder | What it has |
| --- | --- |
| `Sources/MastKit` | Everything that the app does, without a window: Steam's files, preferences, engines, caches, pictures, disk images, updates |
| `Sources/Mast` | The window. `Model.swift` has its state, `Skeleton.swift` its parts, `Theme.swift` its colours, `Emblem.swift` its drawings, `Games.swift`, `GamePage.swift`, `Pages.swift`, `MorePages.swift` and `HeadsetPage.swift` its pages, `HeadsetPanel.swift` the window in the headset, `Kept.swift` and `OptionRows.swift` the rows for settings and caches |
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
| `choices.conf` | The choices, for the core |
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

Mullion's detailed log and the display log go to `~/Library/Logs/Mast`. D3DMetal's cache is in a folder of Apple's own.

## Migrating

Settings has "Migrate from MetalSharp-Wine", "Migrate from CrossOver" and "Another folder". The app lists what is there with sizes, and
the person chooses. The old app's folder is only read: nothing in it is changed, moved or deleted, and a test compares it before and after.

| What | What becomes of it |
| --- | --- |
| A Steam library outside the old app's folder | Stays where it is and becomes a library of the Steam in Mast |
| A Steam game inside it | Is copied into Mast's Steam, or into `Mast Games/SteamLibrary` on the disk where it is. On APFS the copy shares its blocks and takes no room |
| A game of another store, or of none | Is used where it is, or copied to `Games` in Mast's folder or `Mast Games` on its disk |
| MetalSharp's engine, variables, DLL overrides, arguments, start program, Windows version, processors, priority and Retina for a game | Become Mast's, if the game has no settings in Mast yet. What Mast has nothing for is named |
| Sign-ins, tokens, Wine's registry and Windows files | Are never opened or copied, but for `system.reg`, where the app reads which games are installed. The account's number in Steam's file about a game becomes 0 in the copy |
| Saves | Stay. Finder shows where they are |

## Updates

The app asks GitHub's list of releases when it starts, if that is switched on, and when a person clicks. A release needs a tag such as
`v0.2` and a file `Mast-0.2.zip` with `Mast.app` in it:

```sh
MAST_IDENTITY="…" MAST_VERSION=0.2 app/build.sh && ditto -c -k --keepParent build/app/Mast.app Mast-0.2.zip
```

1. **Download.** Its size, and its SHA-256 if GitHub names one, must be right.
2. **Check.** The app in it must be signed by the same team as the running one, with the same identifier, and really have the
   version that the release says. Nothing of it runs before.
3. **Swap.** Both apps change places in one step, so there is never none or half of one.
4. **Start.** The old one is kept until the new one has started. If it doesn't, the old one comes back and says so.

While a game runs with the framework inside the app, nothing is replaced. A private repository looks the same as one without a release, and
there is no token in the app. An app for others also has to be notarized by Apple, which `build.sh` doesn't do. Nor does it put
`mast.framework` into the app: until it does, an update brings a new app and not a new framework.

## D3DMetal

Mast may not bring Apple's framework along. The app opens Apple's download page, and from then on notices when the file is in the
Downloads folder. A disk image can also be dropped on the page.

- **The licence is the person's own business.** The app reads Apple's text out of the image without opening it, shows all of it, and
  opens the image only after a click on Agree. It uses `diskutil`, which doesn't open such an image without an answer;
  `hdiutil attach -plist` does, and must not be used here.
- **Apple's framework stays as it is.** It is copied whole, its signature must be Apple's before and after, and it isn't signed again.
- It takes version 4 or later with arm64 code, as `host/bridge.c` does.

## Memory and work

Measured with the release build on an Apple silicon Mac with macOS 27.4, 12 games in two libraries:

| | |
| --- | --- |
| Memory after the start (`footprint`) | 30 MB |
| Memory with the list of games and their pictures | 37 MB |
| Memory after a while in most pages | 40 MB |
| Memory after every part of a game's page was open and in use | 56 MB |
| Processor time in 30 idle seconds | 0.00 s |
| Threads when idle | 4 |

There is no timer. Folders are watched by the kernel's events, drives by the workspace's, long lists and their pictures are made as they come into view, at most 12 MB of pictures are kept in memory, and
an animation is only there while something goes on. With Reduce Motion on, the drawings stand still.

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
| `MAST_APP_SECTION` | The page to begin with: `games`, `graphics`, `engines`, `toolkit`, `vr`, `updates`, `storage` or `settings` |
| `MAST_APP_PICTURE` | Debug builds only: draws the window into this PNG file without showing it. `MAST_APP_SIZE` and `MAST_APP_SCRIPT` go with it |
| `MAST_APP_GROUP` | Debug builds only: the group that a game's page begins with, as `graphics` |

`python3 app/pictures.py FOLDER [PAGE…]` draws every page with a made-up library that way, with `--dark`, `--theme`, `--language` and `--size`.

One test needs a real certificate and is skipped without `MAST_IDENTITY`: it makes sure that an app of the same team is taken and one
of another isn't.
