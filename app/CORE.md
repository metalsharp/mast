<sub>[Mast](../README.md) / [The app](README.md) / What the core reads</sub>

# What the app asks of the core

**Four small text files.** With them a choice made in the app reaches a game that a running Steam starts, and a person's own
Windows DLLs can be an engine. The app is built against this page. Until the framework says that it reads a file, the app says
that the choice is kept and isn't used yet.

| File | Who writes it | What it is for |
| --- | --- | --- |
| [`choices.conf`](#choices) | The app | The engine and the switches that games start with |
| [`Engines/ID/engine.conf`](#engines-of-the-persons-own) | The app | An engine made of the person's own Windows DLLs |
| [`last-game.conf`](#what-a-game-got) | The core | What the last game really got |
| [`features`](#what-the-framework-can-do) | The framework's build | Which of these the core reads |

The first three are in `~/Library/Application Support/Mast`, beside `Containers`, called Mast's folder below. The fourth is
`mast.framework/Resources/features`.

## The format

The same for all four, and as close to `bridge.conf` as paths with spaces allow.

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
library /Volumes/Games/SteamLibrary/steamapps/common

game
bridges Mullion
set MTL_HUD_ENABLED=0
set MVK_CONFIG_ENABLE_EXPERIMENTAL_RAY_TRACING=0

game /Volumes/Games/SteamLibrary/steamapps/common/Example Game
bridges DXVK,MetalVulkan
set MTL_HUD_ENABLED=1
```

| Word | Value |
| --- | --- |
| `choices` | The format's version, 1. A reader that has another version leaves the file alone |
| `library` | A folder whose programs are all games. The line may come more than once, and comes before the first `game` |
| `game` | Without a value, what follows is for every game. With a folder, it is for the programs below that folder |
| `bridges` | As `MAST_BRIDGES` has it. `user/ID` is an engine of the person's own |
| `set` | `NAME=value`, a variable of the host's process, not of the guest's |

**Which section counts.** The one without a folder first, and over it, line by line, the one whose folder is the longest that
the program's path begins with. A folder matches up to a `/`: `common/Game` isn't `common/Game 2`. Both paths are compared
after `realpath`, as a library can be reached by a link.

**What is a game.** A program below a `library` or below the folder of a `game`. Also one that `mast_launch` itself starts and
that `image::is_game` calls one. Steam, its pages and the redistributables are none of these and keep the default engine, so that a
choice can't break the launcher.

**Which variables.** `set` is for a list that the core has, now `MTL_HUD_ENABLED` and
`MVK_CONFIG_ENABLE_EXPERIMENTAL_RAY_TRACING`. Any other name is skipped: the file must not be a way to give a process
`DYLD_…` or the like.

**When it is read.** By whoever starts the process, right before `posix_spawn`: `mast_launch` for the first one and
`spawn` in `child.rt` for those that a program starts. It puts `MAST_BRIDGES` and the variables into the new process's
environment, and leaves out the ones of these names that it has itself. So a game gets what is in the file at that moment, however
long Steam has run, and what Steam started with doesn't leak into it. The new process has the variables from its first instruction on,
before Metal is loaded, which reads some of them only once. A process keeps what it began with.

**A person at a terminal comes first.** If the environment that `mast_launch` is called with has `MAST_BRIDGES` or one of the
variables, it adds `MAST_CHOICES=none`, which goes down to all that the program starts, and the file isn't read. The tests can
set it too. `MAST_CHOICES=/a/file` names another file.

## Engines of the person's own

An engine is a folder `Engines/ID`, where ID has 1 to 40 of `a-z`, `0-9` and `-`. In the choices it is `user/ID`, which no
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
6. A DLL that isn't there, is for another processor or fails in `DllMain` with a load at the program's start is passed over, and
   `last-game.conf` says so.

**Why no Mac libraries.** A dylib that isn't signed with Mast's identity or by Apple can't be loaded into `mast-host`: library
validation refuses it, and turning that off would weaken every program that Mast runs. The app says so when it is given one,
and takes Windows DLLs only.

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

## What the framework can do

`mast.framework/Resources/features` has a line for each file that this framework's core really reads or writes, with the
version of its format:

```
choices 1
engines 1
last-game 1
```

A framework without the file does none of it. The app looks here and shows "kept, and not used yet" beside what the framework
in use can't do. The line is added in the same change that makes it true.

## What works without this

The app starts a single program through `mast run` with `MAST_BRIDGES` and the variables in that command's own environment. That
reaches the program and all that it starts, today. It does nothing for a game that a Steam starts which already runs.

---

[The app](README.md) · [Bridges](../include/mbi.h)
