<sub>[Mast](../README.md) / [The app](README.md) / What the core reads</sub>

# What the app asks of the core

**A few small text files.** With them a choice made in the app reaches a game that a running Steam starts, and a person's own
Windows DLLs can be an engine. The app is built against this page. Until the framework says that it reads a file, the app says
that the choice is kept and isn't used yet.

| File | Who writes it | What it is for |
| --- | --- | --- |
| [`choices.conf`](#choices) | The app | The engine, the switches and the [options](#what-a-game-is-told-and-how-it-is-shown) that games start with |
| [`folders.conf`](#game-folders) | The app | Folders whose programs are one game and share a container |
| [`Engines/ID/engine.conf`](#engines-of-the-persons-own) | The app | An engine made of the person's own Windows DLLs |
| [`next-used.conf`](#the-next-game) | The core | That a choice for one game alone has been used |
| [`last-game.conf`](#what-a-game-got) | The core | What the last game really got |
| [`features`](#what-the-framework-can-do) | The framework's build | Which of these the core reads |

All but the last are in `~/Library/Application Support/Mast`, beside `Containers`, called Mast's folder below. The last is
`mast.framework/Resources/features`.

## The format

The same for all of them, and as close to `bridge.conf` as paths with spaces allow.

- UTF-8, at most 256 KB, a line for each thing. A line is a word, one space, and a value that goes to the line's end. Spaces
  inside the value belong to it; those at its end, and a carriage return, don't.
- An empty line, and one whose first character is `#`, say nothing. A `#` further on is part of the value.
- A word that the reader doesn't know is skipped, so later versions can add some. A value that is wrong counts as not there.
- Paths are the Mac's, absolute, without a `/` at the end and without `.` or `..` in them. A path with a line break can't be
  written, and the app refuses it.
- The writer makes the file under another name in the same folder and renames it, so a reader has either the old or the new
  one. A file that isn't there or can't be read means that nothing was chosen. It is never a reason not to start a program.

## Choices

```
choices 1
apps off
library /Volumes/Games/SteamLibrary/steamapps/common

game
bridges Mullion
set MTL_HUD_ENABLED=0
set MVK_CONFIG_ENABLE_EXPERIMENTAL_RAY_TRACING=1

game /Volumes/Games/SteamLibrary/steamapps/common/Example Game
bridges DXVK,MetalVulkan
set MTL_HUD_ENABLED=1
unset VKD3D_FRAME_RATE
override winhttp.dll=n,b
arguments -windowed
windows 7

next 1798000000000
bridges D3DMetal
```

| Word | Value |
| --- | --- |
| `choices` | The format's version, 1. A reader that has another version leaves the file alone |
| `apps` | `off`: no Mac apps for what installers put into the Start menu. Before the first `game` |
| `library` | A folder whose programs are all games. The line may come more than once, and comes before the first `game` |
| `game` | Without a value, what follows is for every game. With a folder, it is for the programs below that folder |
| `bridges` | As `MAST_BRIDGES` has it. `user/ID` is an engine of the person's own |
| `set` | `NAME=value`, a variable of the host's process, not of the guest's |
| `unset` | `NAME`, a variable that all games have and this one hasn't |
| `variable` and [eleven more](#what-a-game-is-told-and-how-it-is-shown) | What the program is told, and how it is shown |
| `rules` | `off`: [Mast's own rule](../docs/games.md#rules-for-single-games) for the game is left out. `on` in a game's section, when it is off for all |
| `next` | A number. What follows is for [one game alone](#the-next-game). It comes last |

**Which section counts.** From the weakest to the strongest: the one without a folder, then, line by line over it, the one whose
folder is the longest that the program's path begins with, and then `next`. In short: the next game, then the game, then all games. A folder matches up to a `/`: `common/Game` isn't `common/Game 2`. Both paths are compared
after `realpath`, as a library can be reached by a link. A `/` at the end of a folder changes nothing.

**What is a game.** A program below a `library` or below the folder of a `game`. So a section without a folder is for no program of another launcher's, such as Battle.net's games, until a `library` or a `game` line names its folder: the app's *Add a game folder* writes that line. Also one that `mast_launch` itself starts and
that `image::is_game` calls one. Steam, its pages and the redistributables are none of these and keep the default engine, so that a
choice can't break the launcher: programs in `/Steamworks Shared/`, `/_CommonRedist/` and `/_Redist/` are never games, also in a library.

**Which variables.** `set` and `unset` are for names in capitals, digits and `_` that begin with one of these and go on: `MULLION_`,
`DXVK_`, `VKD3D_`, `MVK_CONFIG_`, `METALSHARP_`, `WINEMETALGL_`, `METALCL_`, `D3DM_`, `MTL_HUD_`. Any other name is skipped: the file must
not be a way to give a process `DYLD_…` or the like, nor `MAST_…`. A name is at most 100 bytes and a value 2000. The app uses these
for its own switches, and lets a person add others to a game:

| Setting | Variables |
| --- | --- |
| Metal HUD, and what it shows | `MTL_HUD_ENABLED`, `MTL_HUD_ELEMENTS` |
| Vulkan ray tracing | `MVK_CONFIG_ENABLE_EXPERIMENTAL_RAY_TRACING` |
| Frame limit | `MULLION_CONFIG` with `d3d11.` and `d3d12.preferredMaxFrameRate`, `DXVK_CONFIG` with `dxvk.maxFrameRate`, `VKD3D_FRAME_RATE`, `WINEMETALGL_MAX_FRAME_RATE` |
| MetalFX | `MULLION_METALFX_SPATIAL_SWAPCHAIN`, `MULLION_CONFIG` with `d3d11.metalSpatialUpscaleFactor`, `DXVK_CONFIG` with `d3d11.metalSpatialUpscale`, `VKD3D_METALFX_SPATIAL`, `WINEMETALGL_METALFX`. The first of them also counts for D3DMetal, which has no variable of its own: `host/upscale.m` |
| Metal Reflex | `METALSHARP_REFLEX` |
| Memory saver, keep memory ready | `MULLION_LOSSY_TEXTURES`, `MULLION_RESIDENCY_HEARTBEAT` |
| VR, while a headset is on | `MULLION_METALVR` |
| Detailed log | `MULLION_TRACE_GPU`, `_MEMORY`, `_SHADER` and `_PRESENT`, and `MULLION_LOG_PATH`, which is `~/Library/Logs/Mast` |

With an engine `user/ID` these variables also go into the program's own environment, as a Windows build of DXVK reads them there.

**When it is read.** By whoever starts the process, right before `posix_spawn`: `mast_launch` for the first one and
`spawn` in `child.rt` for those that a program starts. It puts `MAST_BRIDGES` and the variables into the new process's
environment, and leaves out the ones of these names that it has itself. So a game gets what is in the file at that moment, however
long Steam has run, and what Steam started with doesn't leak into it. The new process has the variables from its first instruction on,
before Metal is loaded, which reads some of them only once. A process keeps what it began with.

**A person at a terminal comes first.** If the environment that `mast_launch` is called with has `MAST_BRIDGES` or one of the
variables, it adds `MAST_CHOICES=none`, which goes down to all that the program starts, and the file isn't read. The tests can
set it too. `MAST_CHOICES=/a/file` names another file.

### What a game is told, and how it is shown

These words need `options 1` in [`features`](#what-the-framework-can-do). They stand in a `game` section, with a folder or without, or in
`next`. The game's line wins over the one for all games, and `default` as the value undoes that one.

| Word | Value |
| --- | --- |
| `variable` | `NAME=value`, a variable of the Windows program's own, with any name. A line for each |
| `without` | `NAME`, one that is taken away from the program |
| `override` | `NAME=ORDER`: where a DLL comes from. NAME is with or without `.dll`, and ORDER is `n` (the game's), `b` (Mast's), `n,b`, `b,n`, `d` (none) or `default`. `b` counts also for a DLL that the game names with its own folder. The [core's own DLLs](#engines-of-the-persons-own) are skipped |
| `arguments` | Added to the command line of what the launcher starts, not of what the game starts itself. Quotes stay as they are. There is no `default` for this word: a line without a value undoes the one for all games |
| `start` | Another program to start, a path from the game's folder on. No part of it may begin with `..`. Only in a section with a folder |
| `windows` | `xp`, `vista`, `7`, `8`, `8.1`, `10` or `11`, which is what Mast says by itself |
| `cores` | 1 to 64, how many processors the program sees |
| `priority` | `low` |
| `screen` | `1600x900`, the size of the screen that the game sees, from 320x200 to 16384x16384. A full-screen picture is fitted to the display |
| `display` | `window`: a full-screen game in a window. `full`: a windowed one over the whole screen |
| `retina` | `yes`: the program's screen has the display's real pixels. `no`: no size above its points is offered. `screen` counts more |
| `memory` | For a program with mistakes that Windows hides. `zeroed`: each new block of its heaps is all zero. `kept`: a freed one stays as it was until 4,096 more, or 16 MB, are freed. `high`: blocks are at high addresses. Each makes the heaps slower |
| `log` | `yes`: writes `~/Library/Logs/Mast/PROGRAM.exe-display.log` |

**Two kinds of variables.** The app has one list for both. A name that begins as the engines' do goes to `set`, any other to `variable`.
So whatever a person types, nothing but the engines' names gets into the Mac's process.

**Mods.** BepInEx, ASI loaders and others come as a `winhttp.dll`, `version.dll` or `dinput8.dll` beside the program. Mast has its own
of these, which come first, so the mods need `override winhttp=n,b`. The app offers that when it finds one of them, or a `winmm.dll` or
`dwmapi.dll`, in the folder of one of the game's programs. It writes nothing by itself.

### The next game

A person can try an engine once without changing anything. The app writes a section `next` with a number that no earlier one had, and
with `bridges`. It is for the first game that starts from then on, a game as above, and for what that one starts.

1. The core looks for `next-used.conf` in Mast's folder. If its `number` is the one of `next`, or a higher one, the choice has
   been used and counts for nothing.
2. If not, it writes that file under another name and renames it, with a lock around the two steps so that of two games that start
   together one gets it:

   ```
   next-used 1
   number 1798000000000
   program /Volumes/Games/SteamLibrary/steamapps/common/Example Game/launcher.exe
   ```
3. Many games start with a launcher that starts the real one. So the process gets `MAST_NEXT` with the value of `bridges`, as
   `MAST_NEXT=D3DMetal`, and hands it down. A game that is started with this variable gets that engine, whatever the files say by then.

The lock is a file of its own beside the other, `next-used.lock`, which stays there.

The app watches the folder. When it sees the number, it takes the section out of the file and shows that things are as before.

**Watching the next game** is the same section with other words, which need `watch 1` in [`features`](#what-the-framework-can-do).
`bridges` may be missing then, and the game gets its usual engine.

```
next 1798000000001
logs /Users/me/Library/Logs/Mast/Watched/2026-12-27 09.30.00
trace Create*,Reg*
detail yes
```

| Word | Value |
| --- | --- |
| `logs` | A folder. The core makes it. Each process of the game writes `PROGRAM.exe-ID.txt` in it, with what it says on standard error too: errors, DLLs that didn't load, exceptions, the program's own debugging text and how it ended. Crash reports go there as well |
| `trace` | Functions of Windows whose calls are written too, as `mast trace --only` takes them; `*` for all. Without the line, none |
| `detail` | `yes`: the graphics engines write what they do into the same folder |

The core turns these into `MAST_WATCH`, `MAST_LOGS`, `MAST_TRACE_FILES` and `MAST_TRACE` for the game and hands them down, so that a launcher's game
is watched too. The files have what the program said, private things included. The app cleans what it shows and what it puts into a report, and
not the files (`Sources/MastKit/Cleaner.swift`).

## Game folders

Programs with product names of their own have a container each. In a folder that the person added to the app as one game they share one,
whoever opens them, so the core looks here itself, see `host/folders.c`. The file is `folders.conf`, beside the folder of containers, also
where `MAST_CONTAINERS` names that. It needs `folders 1` in [`features`](#what-the-framework-can-do).

```
folders 1

folder /Volumes/Games/Example Game
container 0123456789abcdef0123456789abcdef
program Launcher.exe
program bin/Game.exe
work .
argument -windowed
argument two words
```

| Word | Value |
| --- | --- |
| `folders` | The format's version, 1 |
| `folder` | A game's folder. What follows is for it |
| `container` | Its container, 32 hexadecimal digits, right after `folder`. If it isn't there, the first program that starts makes it, with the folder's name |
| `program` | One of its programs, a path from the folder on. Any other program in the folder has the container too |
| `work` | The folder that this program starts in, from the game's folder on, and `.` for that itself. Without it, the program's own |
| `argument` | One argument of this program, as it is. A line for each, at most 64. They come before those that it is started with |

- **Which folder counts.** The innermost that the program is in. Folders are compared by what they are on the disk. A program that lies in a container
  keeps that one, and an add-on for every program goes to `shared`.
- **What is no game's folder.** The core leaves one out that holds more than a game, whatever the file says: the home, a folder right in it, those of macOS in
  it, a whole disk, and what has Mast's containers in it. `mast folders check FOLDER` asks the same: `yes`, `missing`, `wide` or `container`.
- **Spaces at a line's end** belong to the value here, as names and arguments may have them.
- **The environment.** The core gives the program `MAST_FOLDER`, the folder, by which `D:` and the sandbox are the whole of it.
- The app writes the file from its own settings whenever they change. Without a record nothing is other than before.

## Engines of the person's own

There are two kinds: a set of Windows DLLs, which the core loads as such, and a [graphics runtime](#graphics-runtimes) with a Mac library, as
Mast's own engines are. An engine is a folder `Engines/ID`, where ID has 1 to 40 of `a-z`, `0-9` and `-`. In the choices it is `user/ID`, which no
folder in `Bridges/` can be called.

```
engine 1
name My DXVK
folder /Users/me/Library/Application Support/Mast/Engines/my-dxvk/Programs
override yes
program d3d11.dll
program dxgi.dll
narrow d3d11.dll
```

| Word | Value |
| --- | --- |
| `engine` | The format's version, 1 |
| `name` | What the person called it, for messages |
| `folder` | Where the DLLs are: `x64/NAME.dll` for 64-bit programs and `x86/NAME.dll` for 32-bit ones |
| `override` | `yes`: these DLLs come before those in the game's own folder. `no`, or no line: after them |
| `program` | A DLL that 64-bit programs get, a name without a folder, in small letters |
| `narrow` | A DLL that 32-bit programs get |

**Rules for the core**

1. Only an engine that the program's `bridges` names is looked at. It is tried in its place in that list, and for a DLL that it
   hasn't got the next ones are asked, as for any bridge. What the choice doesn't name comes last, as `choose` in
   `host/bridge.c` has it now.
2. The file is loaded as a DLL of Windows' own kind and runs translated, as the `program` line of `bridge.conf` has it: it shows in
   System32, and nothing of it is loaded into the host. That needs no change of the hardened runtime.
3. With `override yes` it wins over a DLL of the same name beside the program, and over `LoadLibrary` with a full path into the
   game's folder. Many games ship their own `dxgi.dll` or `d3d11.dll`, and a person who sets the override means those.
4. What the engine's DLLs import comes from the same engine first and then from the next ones. A Windows build of DXVK gets its
   `vulkan-1.dll` from MetalVulkan that way. If an engine's DLL loads its own name, it gets the next one's: that is how
   a DLL that wraps another works.
5. DLLs that are the core's own are never replaced, and the app doesn't accept them: `ntdll`, `kernel32`, `kernelbase`, `user32`,
   `win32u`, `gdi32`, `gdi32full`, `advapi32`, `sechost`, `rpcrt4`, `combase`, `ole32`, `ucrtbase`, `msvcrt`, `ws2_32`, and
   all `api-ms-win-…` and `ext-ms-…`.
6. A DLL that isn't there, is for another processor or is one of the core's own is passed over, and `last-game.conf` says so in a
   `problem` line. One that fails in its `DllMain` isn't passed over.

### Graphics runtimes

A runtime is a folder as in `Bridges/`: a `bridge.conf` and the library that it names, built with [the kit for bridges](../docs/specification.md#14-bridges-and-engines). Its
`engine.conf` says `bridge yes`. This needs `runtimes 1` in [`features`](#what-the-framework-can-do).

```
engine 1
name My runtime
folder /Users/me/Library/Application Support/Mast/Engines/my-runtime/Programs
override yes
bridge yes
```

1. Which DLLs it has, and for which programs, is read from its `bridge.conf`. `program` and `narrow` aren't needed here.
2. `override` is the person's: the line `shipped` of the runtime's `bridge.conf` doesn't count. The core's own DLLs are refused here too.
3. The app copies the folder and takes the quarantine mark from the copy alone. It shows that such a library is code for the Mac, with the
   person's rights, and that it is theirs to trust.

**Two host apps for it.** A library that is signed by neither Mast's maker nor Apple can't be loaded into `mast-host.app`: library validation
refuses it, and that stays so. A game whose engines name a runtime of the person's own starts in `mast-host-own.app` or `mast-host-own-game.app` instead, which are the same
code without that one check. They have no right to the microphone, so voice chat doesn't work there. Every other program keeps the check.

## What a game got

The core writes `last-game.conf` when the first engine for graphics has loaded in a game's process, and again if another engine takes
over. It is what lets the app say that a choice was used and not only that it was made.

```
last-game 1
program /Volumes/Games/SteamLibrary/steamapps/common/Example Game/game.exe
started 1798000000
asked DXVK,MetalVulkan
got DXVK
problem d3d12.dll: DXVK hasn't got it
set MTL_HUD_ENABLED=1
```

| Word | Value |
| --- | --- |
| `program` | The Mac's path of the program |
| `started` | When its process started, in seconds since 1970 |
| `asked` | The value of `bridges` that it started with, or no line |
| `got` | The engine whose Direct3D, DXGI, Vulkan or OpenGL was loaded first, `user/ID` for a person's own |
| `problem` | A sentence in English for the log, once for each thing that was passed over |
| `set` | A variable that it started with |
| `windows`, `cores`, `screen` … | The [options](#what-a-game-is-told-and-how-it-is-shown) that it started with. `variable` and `without` aren't here, as a value can be a secret, and the app's report leaves those values out for the same reason |

## What the framework can do

`mast.framework/Resources/features` has a line for each file that this framework's core really reads or writes, with the
version of its format:

```
choices 1
engines 1
last-game 1
options 1
rules 1
runtimes 1
watch 1
folders 1
```

`choices 1` stands for all of [Choices](#choices), `next` and `unset` included. Nothing has read the file before these were added, so the
version stayed. `options 1` stands for the twelve words that tell a game something or show it differently. `rules 1` stands for `Resources/games.conf` and the words `rules` and `apps`. `runtimes 1` stands for `bridge yes` in an `engine.conf`, and `watch 1` for `logs`, `trace` and `detail` in `next`.

A framework without the file does none of it. The app looks here and shows "kept, and not used yet" beside what the framework
in use can't do. The line is added in the same change that makes it true.

## The caches that the app clears

The app counts and clears the engines' caches in `~/Library/Caches/Mast/Bridges/PROGRAM.exe`, by the names that the engines' sources
give them (`Sources/MastKit/Caches.swift`). All else in that folder stays: `cookies`, `nvngx.dll`, MoltenVK's `.msc-deny` and
`.msc-suspect`, and whatever it doesn't know. It relies on these things in the core:

- A cache of a new kind, or under a new name, has to be added there, or the app leaves it.
- `com.apple.metal` may be a link to `Mast/PROGRAM.exe` in macOS's own cache folder, as `metal_folder` makes it. The app follows
  that link alone, and only if it goes exactly there.
- Which program runs is told by the files that the `mast-host` processes have open, as a process that a program starts has the
  arguments of the first one. A game that has none of its caches open can't be told, and then the app clears nothing. A lock that each process
  holds in its cache folder from its start on would make that certain.
- D3DMetal's cache is `d3dm/PROGRAM.exe/shaders.cache` in macOS's own cache folder (`getconf DARWIN_USER_CACHE_DIR`), as Apple's
  framework names it by the process and `load` in `host/bridge.c` gives the process the program's name. Only `shaders.cache` is cleared.

**D3DMetal's folder isn't Mast's alone.** MetalSharp's Wine has the same one with the same names. So clearing a game's cache clears it for
both, and the app says so. For all games it clears only those of programs that have a folder in `Bridges/` too, so a game that only
MetalSharp ever ran keeps its shaders. A cache that any process has open stays, whoever's it is. `d3dm/mast-host` is what all games shared
until the framework had `options 1`; it goes with "for all games", and a game that has only that one open can't be told.

## Playing, and Steam's libraries

The app starts everything through `mast run --container ID PROGRAM …`. For a Steam game it relies on things of the core that nobody has
promised, all in `Sources/MastKit/Play.swift`, `Registry.swift` and `SteamLibraries.swift`:

- **Steam runs** if a `mast-host` process was started with that container's `steam.exe`, or has a file open in Steam's folder outside
  `steamapps`.
- **Somebody is signed in** if the last `ActiveUser` below `…\Valve\Steam\ActiveProcess` in `.mast.registry` isn't 0, and was written after
  the app started Steam if Steam didn't run before. The app reads that file as `registry.rt` lays it out, never writes it, and keeps only
  the yes or no. It looks when the file or its folder changes.
- **A library is added** by one more line at the end of `.mast.grants`, unless the folder has a letter, and one more block in Steam's
  `config/libraryfolders.vdf` and `steamapps/libraryfolders.vdf`. Only while nothing runs in that container. No letter that is in the file
  is given again, the file is replaced by a rename, and Steam's lists from before stay beside them as `libraryfolders.vdf.before-mast`.

The core allows both for now. It plans a command that says whether a container's program runs, and one that gives a folder a letter. They
will be named in [`Resources/features`](#what-the-framework-can-do), and until then this way stays. Neither has been tried with a real Steam.

**Something has started** when a process whose program is `Helpers/mast-host…` has a window on the screen that wasn't there before the
click. The app asks macOS for the owners, numbers and sizes of windows only, which needs no permission. A program that ends with an error
within 30 seconds is said to have ended right after its start.

The core leaves `start` and `arguments` out for a program that a person names, so for a game that the app starts itself the app puts both in.

**What a program lacks comes by itself.** The app starts it with `MAST_GET_RUNTIMES=1`. If it ends because a DLL of a Microsoft package isn't there,
`mast run` installs that package from the program's folder or from Microsoft, only with its maker's good signature, and starts the program again,
at most twice. What ReShade's add-ons beside it need comes before it starts. Without the variable, `mast run` only says what is missing.

## What an update renews outside the app

`Sources/MastKit/Surroundings.swift` relies on what `host/bundles.m`, `host/launchers.m` and `host/home.c` leave behind:

- The apps in `~/Applications/Mast` have `MastFramework` and `MastStub` in their `Info.plist`, and `Contents/MacOS/mast-stub`. The app writes
  both keys and the program anew and signs the app ad hoc, for apps of Start menu entries, of games and of a person's own programs alike. Then it runs
  `mast apps update`, which does the core's own part.
- A framework says which build it is by the processor of `Versions/A/Libraries/libmast.dylib`, and how new it is by `CFBundleShortVersionString`
  in its `Info.plist`. Both have to be right for one outside the app to be replaced.
- A process that runs from a copy of `mast-host` in Mast's folder is told by the link `Libraries` beside `Helpers`.

## What works without this

The app starts a single program through `mast run` with `MAST_BRIDGES` and the variables in that command's own environment: the next
game's engine, then those of the game whose folder it is in, then those of all games. That reaches the program and all that it starts,
today. The options don't go that way: they need the file. With a framework that has `choices 1` the app sends no variables, as they would come before the file. It does nothing for a game that a Steam starts which already runs.

---

[The app](README.md) · [Bridges](../include/mbi.h)
