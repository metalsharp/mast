<sub>[Mast](../README.md) / Linux programs</sub>

# Linux programs

**Mast can run 64-bit Linux programs, without a virtual machine: in Terminal, and with windows, sound, controllers, Direct3D, OpenGL and
Vulkan.** This is early: no native Linux game was tried yet. It is off unless you ask for it.

## With the command

```sh
mast run -linux ./program arguments
```

Without `-linux`, Mast runs Windows programs only, and says so if it is given a Linux one. With `-linux`, a Windows program runs as always and has
a Linux process beside it, see [Windows programs with a Linux half](windows-on-linux.md).

A program that was linked with all it needs runs by itself. Most need the files of a Linux system, such as Debian's. Name the folder that has
them:

```sh
mast run -linux --root ~/debian ls -l /etc
mast run -linux --root ~/debian bash
```

| Option | What it does |
| --- | --- |
| `--root FOLDER` | The folder that the program sees as `/` |
| `--in FOLDER` | Where it starts. The program sees this folder, and may change what is in it |
| `--env NAME=VALUE` | A variable. The program gets none of the Mac's by itself, but for the terminal, the language and the time zone |
| `--trace` | Writes each system call |

A program's windows, sound and graphics need no option. What it needs for them is in the Linux system: `libX11` for windows, `libpulse` for sound, and the
Vulkan loader, `libvulkan1`. OpenGL, Direct3D and the GPU's driver come from Mast.

Some Linux games draw with Direct3D and bring DXVK or VKD3D-Proton for it. In Mast these calls go to Mullion instead, or to D3DMetal if you have
[added it](graphics.md) and choose it, and the game's own copies aren't used:

```sh
MAST_BRIDGES=D3DMetal mast run -linux --root ~/debian ./game      # Direct3D 11 and 12 by D3DMetal, 9 by Mullion
MAST_BRIDGES=DXVK mast run -linux --root ~/debian ./game          # the game's own copies, over Vulkan
```

Controllers that work with Windows programs work here too, up to four. A program sees each as an Xbox 360 controller.

Mast brings no Linux system. A folder with one comes from a distribution's own archive, or out of a container image.

## In the app

A game's page has the switch **Linux mode**, for Steam's games too. Mast finds the game's Linux version in its folder by itself, and Play then
starts it without Steam or another launcher. A game without one starts as a Windows program as usual, and the page says so. "Add a game…" takes Linux programs too. What a program says
is on the Logs page.

There is nothing to set up. If `~/Library/Application Support/Mast/Linux` has the files of a Linux system, programs get it as with `--root`.

## What works

| | |
| --- | --- |
| Programs for x86-64, with and without the files of a Linux system | ● Tried with Debian 13's shell, coreutils, Perl and OpenSSL |
| Processes, threads, signals, pipes, files, shared memory | ● [LKD's own tests](../linux/README.md) pass but for the two cases below |
| Programs that can't move, and code that writes itself | ● |
| 32-bit programs | ○ They are refused |
| Windows, mouse and keyboard, by X11 | ● Tried with X11's own programs and SDL 3 |
| Sound, by PulseAudio | ● Playing. Microphones ○ |
| OpenGL 4.6 and OpenGL ES 3.2, by GLX and EGL; Vulkan | ● Tried with `glxgears`, `vkcube` and SDL 3 |
| Direct3D 9, 11 and 12, as programs use it that were built for DXVK or VKD3D-Proton on Linux | ● Tried with Mast's own test programs. Direct3D 10 is there but wasn't tried. Ray tracing pipelines and work graphs ○ |
| Controllers and rumble, by `/dev/input`, udev and the older `js` devices | ● Tried with made-up controllers, libudev and SDL 3, not with a real one |
| Programs that ask whether they are on Wine | ● They are told yes, as Wine 12.0. **The engine is not Wine** |
| Wayland, ALSA without PulseAudio, the clipboard for pictures | ○ |
| Linux Steam and its games | ○ Later |
| `--sandbox`, `--no-network`, `--container` | ○ They are refused with `-linux`: **a Linux program has your rights in the folders it sees, and the network** |
| The build for Rosetta 2, and Mast on iPhone and iPad | ○ |

**This is not Wine.** No part of Wine runs here and none of its code is in Mast. But programs ask whether they are on Wine before
they choose how to work: Easy Anti-Cheat, for one, asks before it downloads the Linux version of its module, and without a yes it
does not. So the Linux engine answers yes: a program gets Wine's variables (`WINEPREFIX`, `WINELOADER`, `WINESERVER`, `WINEARCH`),
Wine's version functions (`wine_get_version`, `wine_get_build_id`, `wine_get_host_version`), and a library named `libwine.so.1` in
`/proc/self/maps`. That answer is all Mast gives; every call the program then makes is answered by Mast's own code. `uname` still
says `lkd`. A Windows program is told so only if it runs with `-linux` or the app's Linux mode, see
[Windows programs with a Linux half](windows-on-linux.md). Without them it is told nothing of this.

Known differences from Linux:

- There is no XKEYBOARD extension, so programs that insist on it don't start, such as `vkgears`. Others take the keyboard's keys without it.
- What OpenGL draws into an X11 pixmap isn't seen by X11.
- When the first process ends, those that it left behind end too.
- `DS` reads back as 0x2B after a program loads 0 into it.
- Time is asked for by a system call, as there is no vDSO. Programs that ask very often are slower.
- A file that gets shorter while a program has it in memory isn't noticed at once.

## How it works

Two parts work together. Mast's [translator](translator.md) turns the program's x86-64 code into arm64, as it does for Windows programs. When the program
asks Linux for something, such as to open a file, LKD answers on top of macOS. It is a project of its own that acts as a Linux kernel and isn't
one. A small X server and a small sound server, both Mast's own, show the program's windows as the Mac's and play its sound. Graphics go to the
same bridges as in Windows programs: WineMetalGL, MetalVulkan, Mullion and D3DMetal. Controllers come from the same code too. More is in [linux/README.md](../linux/README.md).

---

← [Kinds of programs](programs.md) · [Docs](../README.md#docs) · Next: [The translator](translator.md) →
