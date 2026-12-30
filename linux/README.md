<sub>[Mast](../README.md) / linux</sub>

# Linux programs

`mast run -linux` starts `mast-linux`, which is made here. What a person can do with it is in [docs/linux.md](../docs/linux.md).

| Part | What it does | From |
| --- | --- | --- |
| [LKD](https://github.com/metalsharp/MetalSharp-Wine/tree/source/lkd), `src/lkd` | Answers Linux's system calls on macOS: files, memory, processes, threads, signals, sockets, `/proc` | Its own project, GPL-3.0, with one commit of Mast's in `src/engines/lkd.bundle` |
| The translator, `cpu/` | Runs the program's x86-64 code: the same `cpu.o` as for Windows programs | Mast |
| `main.c` | The processes, their threads, the loop of code and system calls, and faults | Mast |
| `load.c` | Reads ELF files, and puts them and the first stack into memory | Mast |
| `pages.c` | Tells the translator what the program may do with each 4 KB page, as LKD says it | Mast |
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

## Building and testing

```sh
tools/engines.sh fetch lkd      # once
tools/dev build quick           # has mast-linux.app if src/lkd is there
tools/dev test linux            # 33 cases, or 48 with MAST_LINUX_SYSTEM=FOLDER, the files of a Linux system
```

LKD changes are committed on the branch `mast` in `src/lkd`, and `tools/engines.sh save lkd` records them.
