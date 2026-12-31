<sub>[Mast](../README.md) / linux</sub>

# Linux programs

`mast run -linux` starts `mast-linux`, which is made here. What a person can do with it is in [docs/linux.md](../docs/linux.md).

| Part | What it does | From |
| --- | --- | --- |
| [LKD](https://github.com/metalsharp/MetalSharp-Wine/tree/source/lkd), `src/lkd` | Answers Linux's system calls on macOS: files, memory, processes, threads, signals, sockets, `/proc` | Its own project, GPL-3.0, with Mast's commits in `src/engines/lkd.bundle` |
| The translator, `cpu/` | Runs the program's x86-64 code: the same `cpu.o` as for Windows programs | Mast |
| `main.c` | The processes, their threads, the loop of code and system calls, and faults | Mast |
| `load.c` | Reads ELF files, and puts them and the first stack into memory | Mast |
| `pages.c` | Tells the translator what the program may do with each 4 KB page, as LKD says it | Mast |
| `session.c` | Starts `mast-desktop`, and shares its sockets and folders with the program | Mast |
| `pads.c`, `desktop/pads.cpp` | Controllers: the devices in `/dev/input`, and the side that has the Mac's | Mast, from the kernel's documentation of its input devices |
| `events.c` | Direct3D's events, which are eventfds on Linux | Mast |
| `desktop/` | `mast-desktop`: an X server whose windows are the Mac's, and a server for PulseAudio's protocol | Mast, from X.Org's protocol descriptions and what is known of PulseAudio's |
| `wine/` | What tells a Linux program the engine is Wine: `library.py` writes `libwine.so.1` and the folder its variables name | Mast |
| `graphics/` | OpenGL, Vulkan and Direct3D by Mast's bridges | Mast, from Khronos' specifications and Microsoft's documentation |
| `registers.c` | A thread's registers as Linux writes them, for signals and debuggers | Mast |
| `../host/linux.c` | Turns `mast run -linux` into `mast-linux`'s arguments | Mast |

There is no FEX in it, though LKD's repository names FEX as a submodule: nothing of it is fetched, built or linked.

## How it runs

- **Each Linux process is one of the Mac's,** and each thread too. `mast-linux` replaces itself for `execve`, and ends all of the program's processes
  when the first one ends.
- **A program's addresses are the Mac's.** It has 0x200000000000 to 0x5FFFFFFFFFFF, and 64 KB to 4 GB for programs that can't move and for
  `MAP_32BIT`. What lies between belongs to the Mac: a mapping there is refused.
- **It has an entitlement of its own app,** `mast-linux.app`, with Mast's profile: memory in x86's order, pages of 4 KB, and the lowest 4 GB.
- **Code that changes:** LKD says which pages have code that another process may write, and the translator forgets what it made of them.

## Windows, sound and graphics

**The bridges are the ones for Windows programs, and `mbi.h` is as it was.** `libmast-graphics.dylib` is a second host for them: it gives WineMetalGL,
MetalVulkan, Mullion and D3DMetal the functions that `mast-host` gives them otherwise, and is loaded when a program first draws.

- **The program's side** is `libmast-gl.so`, `libmast-vulkan.so` and `libmast-d3d.so`, which `library.py` writes: real Linux libraries in which every function is a
  system call with a number that Linux has none for. GLX and EGL are made of WGL in `gl.c`, and `vulkan.c` turns X11's surfaces into those the bridge has.
- **A call** takes its arguments from the registers of Linux's convention and puts them where the Mac's has them, by the types that the bridge says.
- **Direct3D's objects** are the bridge's own, and a program calls their methods by address. The Mac faults there, as the address is native code, and `d3d.c`
  makes the call by what the bridge says of the method: about 40 ns for a small one. It also turns text of 32 bits into the 16 that Windows has, eventfds into events, and
  SDL's, GLFW's and X11's windows into the Mac's. `libmast-d3d.so` has the names of DXVK's and VKD3D-Proton's libraries, and comes before a program's own.
- **When the driver calls the program,** the Mac faults at the address, as it is x86 code, and `host_fault` goes on in the translator. On a thread that
  isn't the program's, the call is left out.
- **Memory of the GPU's** lies outside the program's addresses. `pages_native` allows it once the program touches it, and LKD asks too, so that `read` works
  there.
- **Frames** go to `mast-desktop` as IOSurfaces, without a copy by the CPU.

## Controllers

`mast-desktop` has the code of `../bridges/input` in it and asks the Mac for controllers when a program first looks where Linux has them. It writes what the
kernel and udev would show, in `/dev/input`, `/sys/class/input`, `/sys/devices/virtual/input` and `/run/udev`, and tells udev's listeners when one comes or
goes. An opened device is a socket to it. Each pad says that it is an Xbox 360 controller, with its own name, as for Windows programs. LKD has small places for this: a
shared folder's files can stand for devices, and netlink's messages about devices can come from outside.

## Wine's name

**This is not Wine.** Nothing of Wine runs on the Linux engine and no Wine code is in Mast. But programs ask whether they are on Wine before
they choose how to work: Easy Anti-Cheat, for one, asks before it downloads the Linux version of its module, and without a yes it does not.
So Mast answers yes, and only answers: a program gets the variables Wine sets (`WINEPREFIX`, `WINELOADER`, `WINESERVER`, `WINEARCH`, each
to something in `/run/mast/lib/wine`), a small Wine-shaped folder with a prefix, and `libwine.so.1` preloaded. That library exports
`wine_get_version` (12.0), `wine_get_build_id` and `wine_get_host_version` (the host from `uname`), and is also there as `ntdll.so`, Wine's
own name for it. Every call the program makes after that answer is served by Mast's own code. `linux/wine/library.py` writes all of it, as
`linux/graphics/library.py` writes the graphics libraries. Windows programs are told only if they have a Linux half, see
[docs/windows-on-linux.md](../docs/windows-on-linux.md).

## For tests

`MAST_LINUX_HIDDEN=1` shows and plays nothing, for tests, `MAST_LINUX_SOUND_FILE` writes what would be heard, `MAST_LINUX_LOG` is the bridges' log level, and
`MAST_PADS=FILE` takes the place of the controllers.

## Building and testing

```sh
tools/engines.sh fetch lkd      # once
tools/dev build quick           # has mast-linux.app if src/lkd is there
tools/dev test linux            # 35 cases, or 72 with MAST_LINUX_SYSTEM=FOLDER, the files of a Linux system
```

LKD changes are committed on the branch `mast` in `src/lkd`, and `tools/engines.sh save lkd` records them.
