<sub>[Mast](../README.md) / linux</sub>

# Linux programs

`mast run -linux` starts `mast-linux`, which is made here. What a person can do with it is in [docs/linux.md](../docs/linux.md).

| Part | What it does | From |
| --- | --- | --- |
| [LKD](https://github.com/metalsharp/MetalSharp-Wine/tree/source/lkd), `src/lkd` | Answers Linux's system calls on macOS: files, memory, processes, threads, signals, sockets, `/proc` | Its own project, GPL-3.0, with two commits of Mast's in `src/engines/lkd.bundle` |
| The translator, `cpu/` | Runs the program's x86-64 code: the same `cpu.o` as for Windows programs | Mast |
| `main.c` | The processes, their threads, the loop of code and system calls, and faults | Mast |
| `load.c` | Reads ELF files, and puts them and the first stack into memory | Mast |
| `pages.c` | Tells the translator what the program may do with each 4 KB page, as LKD says it | Mast |
| `session.c` | Starts `mast-desktop`, and shares its sockets with the program | Mast |
| `desktop/` | `mast-desktop`: an X server whose windows are the Mac's, and a server for PulseAudio's protocol | Mast, from X.Org's protocol descriptions and what is known of PulseAudio's |
| `graphics/` | OpenGL and Vulkan by Mast's bridges | Mast, from Khronos' specifications |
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

**The bridges are the ones for Windows programs, and `mbi.h` is as it was.** `libmast-graphics.dylib` is a second host for them: it gives WineMetalGL and
MetalVulkan the functions that `mast-host` gives them otherwise, and is loaded when a program first draws.

- **The program's side** is `libmast-gl.so` and `libmast-vulkan.so`, which `library.py` writes: real Linux libraries in which every function is a
  system call with a number that Linux has none for. GLX and EGL are made of WGL in `gl.c`, and `vulkan.c` turns X11's surfaces into those the bridge has.
- **A call** takes its arguments from the registers of Linux's convention and puts them where the Mac's has them, by the types that the bridge says.
- **When the driver calls the program,** the Mac faults at the address, as it is x86 code, and `host_fault` goes on in the translator. On a thread that
  isn't the program's, the call is left out.
- **Memory of the GPU's** lies outside the program's addresses. `pages_native` allows it once the program touches it, and LKD asks too, so that `read` works
  there.
- **Frames** go to `mast-desktop` as IOSurfaces, without a copy by the CPU.

`MAST_LINUX_HIDDEN=1` shows and plays nothing, for tests, `MAST_LINUX_SOUND_FILE` writes what would be heard, and `MAST_LINUX_LOG` is the bridges' log level.

## Building and testing

```sh
tools/engines.sh fetch lkd      # once
tools/dev build quick           # has mast-linux.app if src/lkd is there
tools/dev test linux            # 33 cases, or 54 with MAST_LINUX_SYSTEM=FOLDER, the files of a Linux system
```

LKD changes are committed on the branch `mast` in `src/lkd`, and `tools/engines.sh save lkd` records them.
