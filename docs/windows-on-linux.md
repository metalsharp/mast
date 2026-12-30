<sub>[Mast](../README.md) / [Docs](../README.md#docs) / Windows programs on the Linux engine</sub>

# Windows programs on the Linux engine

**This is a plan. None of it is built.** Its aim: a Windows program, such as Rocket League's `RocketLeague_EAC.exe`, runs on
Mast's [Linux engine](linux.md) with no Wine and no other project's code in the process. Easy Anti-Cheat's Linux module is a
Linux program: it needs a Linux process (syscalls, `/proc`, `ptrace`, `memfd`, and a real `glibc` with its dynamic loader)
and it asks, as its Windows launcher does on Linux, whether the process is Wine. Today a Windows program runs on
`mast-host` (a macOS process, Mast's Windows runtime) and only Linux programs run on `mast-linux` (a macOS process whose
guest is a Linux process under LKD). This plan puts the Windows runtime inside the Linux one.

## The shape

One `mast-linux` process holds both halves in the same LKD task and the same address space:

| Half | What it is | Who answers it |
| --- | --- | --- |
| Linux | A real Linux x86-64 process: a small starter ELF from Mast's Linux files, loaded the usual way with the Linux system's `ld.so` and `glibc` | LKD (syscalls, `mm`, `/proc`, signals, `ptrace`, `memfd`) and `glibc` from the Linux root |
| Windows | The game's PE images and Mast's stub DLLs, mapped into that same address space, run by Mast's translator | Mast's Windows runtime (Rattle, native arm64) for the Win32 API; LKD for everything that is Linux below it |

- **Windows API calls** stay Mast's: the stubs' `syscall` with a high bit set goes to the runtime's dispatcher as on
  `mast-host`. Only the runtime's **effects** (`runtime/src/effects.rt`, `Sys`) get a new implementation backed by LKD,
  beside `mac::Mac` (`mac.rt`) and `Fake` (`fake.rt`): memory, threads, processes, files, clocks, sockets. The rest
  (Cocoa windows and drawing, the GPU bridges, CoreFoundation and Security for crypto and locales, fonts, logs) is
  Mast's existing `host/` code, called from the same process.
- **Linux syscalls** stay LKD's: a `syscall` with an ordinary number goes to `lkd_syscall` as in `linux/main.c`. EAC's
  `linux64` module, loaded by EAC with `dlopen`/`memfd` into the same process, is then just a Linux x86-64 ELF under the
  same translator and LKD, using `glibc` like any Linux program.
- **The Wine answer** is the one already built for Linux programs (`linux/wine/`, `docs/linux.md`): the Linux half is a
  Linux process with `/proc/self/maps`, `libc.so.6` and `LD_PRELOAD=/run/mast/lib/libwine.so.1` (`ntdll.so` beside it),
  so EAC's Linux probe gets `wine_get_version` → `12.0`, downloads its `linux64` module, and that module runs for real.
  Nothing of Wine runs; Mast's own runtime is the Windows side. EAC's module also reads `/proc/self/exe` expecting a
  Wine-like loader it can re-exec (it does `PTRACE_TRACEME`, fork, exec): the starter ELF is a real, re-runnable Linux
  program in the root, and can carry the name and neighbours EAC looks for.

## What already fits

- **The translator is shared.** `cpu/` runs x86-64 for both engines; Windows stubs and Linux code differ only in the
  stopper at `syscall`, so the same thread loop can route by the syscall number (Mast's API number or graphics library
  number → Mast; anything else → LKD).
- **LKD's guest window is in the host's addresses.** In `mast-linux` the window is direct (`0x2000_0000_0000` up, plus
  the low 4 GB for programs that can't move), guest address = host address, 4 KB guest pages on 16 KB host pages.
- **A host may choose the Windows places.** `take_space` in `runtime/src/start.rt` asks `host::own_places()` first; the
  iOS port (`ios/memory.c`) already returns its own table for the `PLACES` ranges and puts `KUSER_SHARED_DATA` elsewhere.
  The LKD host does the same, carving the Windows ranges (images, allocations, DLLs, KUSER) inside LKD's window with
  LKD's own `mmap` so `/proc/self/maps` and Linux VM semantics see them.
- **The quick build.** `tools/quick.py` compiles `runtime/src` with rustc in under a minute (tests only), which makes
  the effects port quick to iterate; the shipped build is still Rattle's.
- **The Linux engine already has the rest of Linux:** files and mounts, `/proc`, signals and frames
  (`linux/registers.c`), `ptrace`, `memfd`, eventfds, controllers, X server and sound server (`mast-desktop`), and the
  graphics host (`libmast-graphics.dylib`).

## What has to be built

1. **An LKD effects type** (`runtime/src/lkd.rt`, a sibling of `mac.rt`):
   - `GuestMem::span` and `Vm`: reserve/commit/decommit/rights/guard/map_file over LKD's `mm`, backed by C adapters that
     call `lkd_dispatch` on the current task the way `linux/load.c` maps ELF images. The translator's page table is
     `linux/pages.c`, kept right by LKD's `pages_changed`; no second table.
   - `Threads`: Windows threads are LKD tasks, 1:1, created through LKD's clone path and run by the same loop as Linux
     threads. TEB (GS base) lives in the translator's CPU state; `glibc`'s TLS (FS base) stays Linux's.
   - `Fs`/`Children`: open/read/stat/list over LKD's VFS; drives map onto the Linux root and the game's shared folder,
     as for Linux games; the registry hive stays Mast's. Later, `CreateProcess` = LKD `clone` + load a PE child.
   - `Clock`, `Net`, `Machine`: LKD's clock and sockets; `Machine` facts can stay Mast's host.
   - Left on Mast's `host/`: windows and UI, drawing, GPU bridges, crypto, locales, fonts, logs, tape.
2. **Starting a PE in `mast-linux`**: `host/linux.c` and the app's `Linux.swift` learn a Windows mode; the PE loader
   (`pe.rt`, `image.rt`) maps the game and Mast's stub DLLs into LKD's `mm`; the loader sets up TEB/PEB, stacks and the
   entry thread.
3. **The starter ELF**: a small Linux program in `/run/mast/lib` (written like the graphics libraries, or built with zig
   at build time) that lets the Linux system's `ld.so` load `glibc`, then makes one Mast syscall to say "now the Windows
   half" and stays mapped. It is what makes `glibc`/`dlopen`/`/proc/self/maps` real for EAC.
4. **Faults from two worlds**: one native handler routes a fault in Windows code to Mast's SEH path and a fault in Linux
   code to LKD's signal frames, by which image the faulting address is in.
5. **EAC's Linux checks**: `/proc/self/exe` a re-runnable loader (Wine-shaped name if EAC insists), the files it
   looks for in `/tmp` and next to the loader, plus the `wine_get_version` answer already built.

## First milestone

**In progress.** What works now (a prototype, `linux/windows/`):

- `mast run -linux game.exe` takes a PE: `host/linux.c` sees `MZ` and passes `--win`; `mast-linux` starts
  `mast-win-starter`, a small ELF of the Linux system's glibc, as any Linux program. Its `ld.so` and `libc` are mapped
  and the Wine-identity library is preloaded as usual.
- The starter makes one call of the Linux engine's own (`0x4D200000`); `linux/windows/win.c` maps the PE into the same
  task's Linux memory with LKD's own `mmap`/`mprotect`, puts its thread at the entry point, and `/proc/self/maps` shows
  the PE executable region beside the starter, `libc.so.6`, `ld-linux` and `libwine.so.1`.
- System calls are split by number: `0x4D2...` the starter's call, `0x8000...` Mast's API, `0x4D0...` graphics
  libraries, everything else LKD. The test program ends with Linux's own `exit` (60), which LKD answers.
- Mast's runtime is linked in (`build/runtime.o` and `build/host/thunks.o`, when present) and any Windows API number
  reaches its runtime function: `linux/windows/invoke.s` calls the generated thunk (`build/thunks.s`'s `_mast_exports`
  table and per-signature thunks) from the Linux loop, with the thread's first `0x2000` bytes as its runtime thread
  record as on `mast-host`. The thunks read the arguments from the thread record (the first in R10, then RDX, R8, R9 and
  the guest stack; the Linux page table is already the format `readable` checks) and store the answer in RAX. The test
  PE calls `MulDiv` by its number (`0x80000000 | 985`) and the Rattle-built runtime answers 32. The milestone's own
  numbers moved to `0x4D300001` (print a line) and `0x4D300002` (print the maps), out of the Windows table's way.
- The host the runtime asks the system through has begun: `linux/windows/host.c`. Its memory calls go to LKD —
  `tape_mmap`, `tape_munmap`, `mprotect`, `mincore` and `tape_msync` (Mac flags and protection numbers translated to
  Linux's), so the runtime's pages are LKD's and `/proc/self/maps` knows them. `mast_span_quick` reads LKD's page
  table, so `GuestMem::span` works on pages that LKD mapped. `tape_getpid` returns the Linux task's pid, `tape_clock`
  the Mac's clock, and file calls (`tape_open`, `tape_read`, …) forward to the Mac's library for now, until the
  runtime's files go through LKD's VFS too. `linux/build.sh` renames `mprotect` and `mincore` in its copy of
  `runtime.o` (with `llvm-objcopy`): LKD's own code calls the Mac's `mprotect` for its host pages, so the runtime's
  calls take `mast_win_mprotect` and `mast_win_mincore` instead.
- `mast_own_places` gives the Windows `PLACES` inside LKD's window (programs at `0x200000000000`, allocations at
  `0x201000000000`, libraries at `0x242000000000`, Windows' own programs at `0x244000000000`; none below 4 GB, where the
  starter and glibc live), maps them `PROT_NONE` through LKD, and puts a `KUSER_SHARED_DATA` page at `0x7FFE0000` when
  the low 4 GB take it. The runtime lock, `mast_set_first_thread`, `mast_many_files`, `mast_lock_word`, `tape_yield`,
  `tape_wake` and `tape_confine` (no sandbox) have first answers; threads are next.
- The test PE also calls `lstrlenW` (reads the guest's memory through the runtime's span and `mast_span_quick`),
  `GetCurrentProcessId` (the host's `tape_getpid`) and `GetTickCount64` (the host's `tape_clock`); the milestone's number
  `0x4D300003` checks the host's memory (a page mapped in the programs place, written, made read-only, unmapped).
  Exit code 0 means all answers are right.
- `tests/linux/win.py` writes the test PE; `tests/linux/run.sh` runs it (`win hello`, `win maps`, `win runtime`).

Still placeholder: the two milestone numbers are answered by a few lines in `linux/windows/win.c`, and many of the
runtime's host functions aren't written yet (linking still uses `-undefined dynamic_lookup`, so a call into one that
isn't there crashes). Next: the rest of the host — `mast_own_places` carving the Windows places inside LKD's window,
threads (`mast_start_thread` → LKD tasks), the runtime lock — and then `start.rt`/`pe.rt`/`image.rt` load the PE and
Mast's stub DLLs so `WriteFile`/`ExitProcess` are Mast's own.
Then: a window and Direct3D through Mast's bridges, then a game's launcher, then EAC's Linux module.

## Open questions to test first

- **The Windows address places.** The runtime's `PLACES` assume ranges like `0x140000000` and `0x7FF000000000`. iOS
  relocates them; check nothing in `runtime/src` needs the old numbers, and that the LKD window can hold the rest.
- **Threads and locks.** `host/threads.s` and `host/dispatch.s` take Mast's own runtime lock and expect Mast's thread
  records; see how much is about the memory model (reused) and how much about `mast-host`'s own threads (replaced by LKD
  tasks).
- **Exception and signal overlap**: Windows SEH and Linux signal frames on one translated stack; who unwinds what.
- **`glibc` in the same address space**: branch target and stack sharing between Windows code and Linux code (Windows
  stack limits/guards vs Linux stacks); one task, two ABIs.

---

← [Linux programs](linux.md) · [Docs](../README.md#docs)
