<sub>[Mast](../README.md) / Linux programs</sub>

# Linux programs

**Mast can run 64-bit Linux programs, without a virtual machine: in Terminal, and with windows, sound, OpenGL and Vulkan.** This is early: no native
Linux game was tried yet. It is off unless you ask for it.

## With the command

```sh
mast run -linux ./program arguments
```

Without `-linux`, Mast runs Windows programs only, and says so if it is given a Linux one.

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
Vulkan loader, `libvulkan1`. OpenGL and the GPU's driver come from Mast.

Mast brings no Linux system. A folder with one comes from a distribution's own archive, or out of a container image.

## In the app

Settings > Linux programs > **Run Linux programs**, and there the folder with the Linux system. Then "Add a game…" takes Linux programs too,
and the program's page has the switch **Run as a Linux process**. Play opens it in Terminal.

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
| Controllers, Wayland, ALSA without PulseAudio, the clipboard for pictures | ○ |
| Linux Steam and its games | ○ Later |
| `--sandbox`, `--no-network`, `--container` | ○ They are refused with `-linux`: **a Linux program has your rights in the folders it sees, and the network** |
| The build for Rosetta 2, and Mast on iPhone and iPad | ○ |

**Games with anti-cheat software aren't what this is for.** None was tried, and Mast doesn't hide what it is from them: `uname` says `lkd`.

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
one. A small X server and a small sound server, both Mast's own, show the program's windows as the Mac's and play its sound. OpenGL and Vulkan go to the
same bridges as in Windows programs, WineMetalGL and MetalVulkan. More is in [linux/README.md](../linux/README.md).

---

← [Kinds of programs](programs.md) · [Docs](../README.md#docs) · Next: [The translator](translator.md) →
