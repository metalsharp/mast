<sub>[Mast](../README.md) / [Docs](../README.md#docs) / Windows programs with a Linux half</sub>

# Windows programs with a Linux half

```
mast run -linux [--root FOLDER] game.exe
```

A Windows program runs on `mast-host` as always, with all that Mast has for it: windows, graphics, sound, threads, containers and the
processes that it starts. In the same process and the same addresses there is also a Linux process, with the Linux system's own loader
and C library in it. Nothing of Wine runs, and there is no code of Wine's in it.

In the app, the switch **Linux mode** on a game's page does the same for a game that has no Linux version of its own, also if a Steam starts it
that runs already. Steam itself and other games stay as they are.

`FOLDER` has the files of a Linux system. Without `--root` it is `~/Library/Application Support/Mast/Linux`. `--sandbox` and
`--no-network` are refused, as for Linux programs.

**This is a base, and no game with anti-cheat has been tried with it.** The two halves are there together, but neither calls the other. See
"What isn't there".

## How it works

| Part | What it does |
| --- | --- |
| `host/linux.c` | Sees that the program is one of Windows', and sets `MAST_LINUX_HALF` to the folder with the Linux system |
| `host/linux-half.c` | In `mast-host`, before the program's memory is taken: loads `libmast-linux.dylib` and starts the Linux half |
| `linux/windows/half.c` | `libmast-linux.dylib`: the [Linux engine](linux.md) with LKD, on a thread of its own |
| `linux/windows/starter.c` | The Linux half's program. The Linux system's loader starts it; then it says that it is there, and stays |

- **There is one translator.** Its table of plain pages is at a fixed place, so a process can't have two. `libmast-linux.dylib` uses that
  of `libmast.dylib`, which exports the few functions it needs.
- **The addresses don't meet.** The Linux half has `0x200000000000` to `0x600000000000`. Windows programs have their usual places: the low
  4 GB, `0x140000000`, 1 TB and `0x7FF000000000`. So programs that can't move work, and 32-bit ones. The starter is made to lie anywhere,
  as LKD doesn't get the low 4 GB here.
- **Processes that the program starts** have a Linux half too, as they get the variable. One that only translates for later has none.
- **It costs about 16 ms** at the start of each process: a small program takes 48 ms instead of 31.

## What the program is told

It is told that it runs on Wine. **It doesn't, and no part of Wine is here.** Programs such as Easy Anti-Cheat's launcher ask before they
choose between their Windows and their Linux module, and the ones for Linux are what this is for.

The answer is in `ntdll.dll`, where programs look: `wine_get_version` gives `12.0`, `wine_get_build_id` gives `wine-12.0`, and
`wine_get_host_version` gives `Linux` and `6.12.0-lkd`. These are the same answers that [Linux programs](linux.md) get. 64-bit and 32-bit programs
have it, ARM64 ones don't.

Such a program has another `ntdll.dll` than others, in memory and as the file in System32. `linux_view` in `runtime/src/path.rt` leads there.
Without the switch a program has the usual one, which has nothing of this in it. The other lies in the package under a name that no
program can say or see.

## Tests


`tests/linux/windows.c` looks at what a program is told, with the switch and without it, and `tests/linux/run.sh` starts it in each way: by
`-linux`, by the switch of one game, and as another program's child. With `MAST_LINUX_HALF=FOLDER` in the environment, the suites for Windows
programs run with a Linux half too:

```
MAST_LINUX_HALF=FOLDER python3 tools/dev test narrow cxx processes system sockets gui
```

`MAST_LINUX_HALF_TELLS=1` has the starter print its `/proc/self/maps`.

## What isn't there

- **Windows code can't load or call Linux code.** That needs a way from one half into the other: a Linux library loaded for a Windows
  program, calls with each side's own rules for arguments, and faults that go to the half they are from.
- **The Linux half doesn't see the Windows half's memory.** `/proc/self/maps` has what is Linux's, and a system call of Linux's refuses an
  address of the Windows half.
- **So a Linux module of an anti-cheat doesn't run yet.** Its launcher may choose that module now, and it can't be loaded. Whether an
  anti-cheat takes Mast at all is for its makers to say.

---

← [Linux programs](linux.md) · [Docs](../README.md#docs)
