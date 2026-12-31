<sub>[Mast](../README.md) / [Docs](../README.md#docs) / Windows programs with a Linux half</sub>

# Windows programs with a Linux half

```
mast run -linux [--root FOLDER] game.exe
```

A Windows program runs on `mast-host` as always, with all that Mast has for it: windows, graphics, sound, threads, containers and the
processes that it starts. In the same process and the same addresses there is also a Linux process, with the Linux system's own loader
and C library in it. Nothing of Wine runs, and there is no code of Wine's in it.

In the app, the switch **Linux mode** on a game's page does the same for a game that has no Linux version of its own. A game of
Steam's then starts directly, in its own container, and reaches Steam through [the Steam bridge](steam-bridge.md). Steam itself and
other games stay as they are.

`FOLDER` has the files of a Linux system. Without `--root` it is `~/Library/Application Support/Mast/Linux`. `--sandbox` and
`--no-network` are refused, as for Linux programs.

**This is a base.** Rocket League starts through Easy Anti-Cheat's Linux module, which loads its client into the game; whether a
game's online session begins is for its makers to say. See "What isn't there".

## How it works

| Part | What it does |
| --- | --- |
| `host/linux.c` | Sees that the program is one of Windows', and sets `MAST_LINUX_HALF` to the folder with the Linux system |
| `host/linux-half.c` | In `mast-host`, before the program's memory is taken: loads `libmast-linux.dylib` and starts the Linux half |
| `linux/windows/half.c` | `libmast-linux.dylib`: the [Linux engine](linux.md) with LKD, on a thread of its own |
| `linux/windows/starter.c` | The Linux half's program. The Linux system's loader starts it; then it makes a thread for each one of the Windows half |

- **There is one translator.** Its table of plain pages is at a fixed place, so a process can't have two. `libmast-linux.dylib` uses that
  of `libmast.dylib`, which exports the few functions it needs.
- **The addresses don't meet.** The Linux half has `0x200000000000` to `0x600000000000`. Windows programs have their usual places: the low
  4 GB, `0x140000000`, 1 TB and `0x7FF000000000`. So programs that can't move work, and 32-bit ones. The starter is made to lie anywhere,
  as LKD doesn't get the low 4 GB here.
- **Processes that the program starts** have a Linux half too, as they get the variable. One that only translates for later has none.
- **It costs about 16 ms** at the start of each process: a small program takes 48 ms instead of 31.

## How Windows code uses Linux's

- **System calls.** A `syscall` in `ntdll.dll` or `win32u.dll` is Windows'. Any other in a 64-bit program is Linux's, and LKD answers it. Its
  pointers may lead to memory of either half. `exit` is refused. `fork` makes a new Mac process, and that one has a Linux half too.
- **Libraries.** `/proc/self/maps` shows where the C library is. A program can find `dlopen` there and call it, with Linux's rules for
  arguments. Both halves have one table of pages, so each runs and reads the other's memory by the rights that it has.
- **Threads.** Each thread of a 64-bit Windows program has one of Linux's for its own, made by the C library: FS leads to what that keeps for
  it, and GS to the TEB. Threads that Linux code makes are Linux's only, and can't call Windows functions.
- **Files.** `wine_get_unix_file_name` in `kernel32.dll` gives the Linux path of a Windows one, which is the Mac's own. The Linux half then has
  the folder of that drive at the same path, and no other. The program frees the text with `HeapFree`.
- **Memory by its address.** Every program can have memory from `0x700000000000` to `0x701000000000` if it asks for it there.

## The game that Easy Anti-Cheat starts

Easy Anti-Cheat's launcher, told that it is on Wine, loads its Linux module, forks a child and traces it with `ptrace`. The child
writes its in-game client, a shared library, into a memfd, and then runs the Wine loader: `execve` of
`/run/mast/lib/wine/bin/wine64-preloader` with the game's Windows path and its arguments after it. The half's own program has that
path, so `/proc/self/exe` names a Wine process's loader.

An `execve` of that program does not load it in place. The Mac's process starts again as `mast-host` for the Windows program that the
arguments name (here `RocketLeague.exe`), in the same process with the same pid, and LKD's handoff file (`lkd_reexec_export` in
`src/lkd`) carries the Linux process across: its pid, descriptors, signal state, cwd and the `ptrace` link to its tracer. The Linux
half then loads the preloader as the exec'd image and reports the exec to the tracer, which goes on to inject its client into that
same process. The Windows half of that process is the game. See `exec_image` and `renew` in `linux/main.c` and `runtime/src/launch.rt`.

## What the program is told

It is told that it runs on Wine. **It doesn't, and no part of Wine is here.** Programs such as Easy Anti-Cheat's launcher ask before they
choose between their Windows and their Linux module, and the ones for Linux are what this is for.

The answer is in `ntdll.dll`, where programs look: `wine_get_version` gives `12.0`, `wine_get_build_id` gives `wine-12.0`, and
`wine_get_host_version` gives `Linux` and `6.12.0-lkd`. These are the same answers that [Linux programs](linux.md) get. 64-bit and 32-bit programs
have it, ARM64 ones don't.

Such a program has another `ntdll.dll` and `kernel32.dll` than others, in memory and as the files in System32. `linux_view` in `runtime/src/path.rt` leads there.
Without the switch a program has the usual ones, which have nothing of this in them. The others lie in the package under a name that no
program can say or see.

## Tests


`tests/linux/across.c` uses the Linux half from Windows code. `tests/linux/windows.c` looks at what a program is told, with the switch and without it, and `tests/linux/run.sh` starts it in each way: by
`-linux`, by the switch of one game, and as another program's child. With `MAST_LINUX_HALF=FOLDER` in the environment, the suites for Windows
programs run with a Linux half too:

```
MAST_LINUX_HALF=FOLDER python3 tools/dev test narrow cxx processes system sockets gui
```

`MAST_LINUX_HALF_TELLS=1` has the starter print its `/proc/self/maps`.

## What isn't there

- **Linux code can't call Windows functions** on a thread that it made itself.
- **An exception of Windows'** doesn't unwind through Linux code.
- **32-bit programs** have the Linux process beside them, and can't use it.
- **Anti-cheat sessions are not verified.** Easy Anti-Cheat's Linux module has loaded its client into Rocket League's process and the
  game has run; whether a game's online session begins is for its makers to say.
- **Only the preloader's `execve`** starts another Windows program; `execveat` and any other program are refused.

---

← [Linux programs](linux.md) · [Docs](../README.md#docs)
