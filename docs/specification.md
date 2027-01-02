<sub>[Mast](../README.md) / [Docs](../README.md#docs) / Full Mast Specification</sub>

# Full Mast Specification

**How every part of Mast works, down to its core, and how far each part is.** As of 24 December 2026. The [other pages](../README.md#docs) say the same
things in short; this one is for whoever wants all of it.

Mast is a clean-room Windows runtime for Apple silicon Macs. It loads Windows programs as they are, translates their x86 code to
arm64, and answers their calls of Windows with arm64 code of its own. It comes as `mast.framework`, with `libmast.dylib` inside.

What a person does with it: download a Windows program, open it, use it. There is no prefix to make, no version to pick, no
runtime to install by hand, and no settings page that has to be visited.

| At a glance | |
| --- | --- |
| **Runs on** | Apple silicon, macOS 27 or later. Built and tested on an M6; people have run it on M1 to M5 |
| **Runs** | 64-bit and 32-bit x86 programs, and ARM64 programs with some gaps |
| **Windows API** | 12,200 functions in 202 DLLs. 9,978 of them answer, 2,222 only fail as documented |
| **Games** | [Those that were tried](games.md), with how far each came |
| **State** | Early development. [The first release](#the-first-release) is 1.0.0: expect bugs |
| **Licence** | AGPL-3.0 only |

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="../assets/docs/spec-state-dark.svg">
  <img src="../assets/docs/spec-state-light.svg" width="100%" alt="Where each part of Mast stands. Loader: programs of 64 and 32 bits, containers and processes are built; ARM64 programs are partly there. Translator: translation while a program runs and ahead of time is built; AVX2 and AES are translated, AVX-512 is not; the proof covers register arithmetic. Windows API, 10,873 functions: system, windows and games are built; installers, launchers and the modern desktop are partly there. Bridges: graphics with six engines, sound, controllers, network and services are built, though no real controller has been tried; video plays but there is no capture. Around it: Mac apps for programs and games are built; the sandbox is there by a switch; a run is recorded up to its first call of an engine; a notarised release comes before the first alpha.">
</picture>

Throughout this page: **●** built · **◐** partly there · **○** not there yet. "Built" means that it works in its tests.

### Contents

| The program | The Windows side | The Mac side | The whole |
| --- | --- | --- | --- |
| [1. What Mast is](#1-what-mast-is) | [10. The Windows API](#10-the-windows-api) | [14. Bridges and engines](#14-bridges-and-engines) | [18. Speed](#18-speed) |
| [2. A program's start](#2-a-programs-start) | [11. Windows and the desktop](#11-windows-and-the-desktop) | [15. On the Mac](#15-on-the-mac) | [19. Proof and tests](#19-proof-and-tests) |
| [3. Containers](#3-containers) | [12. System services](#12-system-services) | [16. Security and privacy](#16-security-and-privacy) | [20. Where it stands](#20-where-it-stands) |
| [4. The loader](#4-the-loader) | [13. Installers](#13-installers) | [17. When something fails](#17-when-something-fails) | [21. Rules and decisions](#21-rules-and-decisions) |
| [5. The translator](#5-the-translator) | | | [22. Sources](#22-sources) |
| [6. Calls into Mast](#6-calls-into-mast) | | | |
| [7. Threads and processes](#7-threads-and-processes) | | | |
| [8. 32-bit programs](#8-32-bit-programs) | | | |
| [9. ARM64 programs](#9-arm64-programs) | | | |

---

## 1. What Mast is

Six things that every part keeps to.

| Principle | What it means | Today |
| --- | --- | :-: |
| **Only the program is translated** | Whatever Mast adds is arm64. x86 code is the program's own and that of the DLLs it brings | ● |
| **Windows is a layer that is only read** | Windows itself is signed, read-only data in the framework. A program's container has only what it wrote | ● |
| **Starting is a double-click** | Mast asks what a Mac app would ask as well. Opening a file in Finder is enough | ● |
| **The core is Mast's own** | It is written from public documentation, for arm64, with its own translator. [A second build](rosetta.md) runs with Rosetta 2, for Macs with macOS 15 and 26 and for working on Mast with a free toolchain | ● |
| **Every request passes one place** | Files, devices and processes go through Mast, which has the rules | ◐ |
| **A proved translator** | Each block of x86 code is shown to do the same on arm64, against formal models of both processors | ◐ |

### What it covers

| | |
| --- | --- |
| **Macs** | Apple silicon with macOS 27 or later; macOS 15 and 26 with the build for Rosetta 2 |
| **Programs** | 64-bit and 32-bit x86, ARM64, .NET Framework with Mast's Mono, and .NET 5 and later with the runtime that the program brings |
| **Desktop** | Each program is a Mac app, with Mac windows, the Mac's panels, clipboard, menu bar and Dock |
| **Video and sound** | H.264, HEVC, AAC, MP3 and the others that [Video](#video) lists |
| **Protection against cheating** | VAC, and others that run as ordinary programs. [Games](games.md) says how games with a kernel driver are started |

### How it is built

| | |
| --- | --- |
| **Windows API** | arm64 code, which runs directly |
| **Translation** | Mast's own translator: tested, and proved in part |
| **Setup** | A layer that is only read, and a folder for each program |
| **Shared objects** | Memory that the processes map |
| **Files** | The program's container, its folder, and what the user picks |
| **Windows on screen** | One Mac window for each |
| **Before a start** | `mast check` lists what a program needs and what is there |

---

## 2. A program's start

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="../assets/docs/spec-launch-dark.svg">
  <img src="../assets/docs/spec-launch-light.svg" width="100%" alt="From a double click to a running program, in four steps. First, find its place, in the process that asks: the program's identity, its container, which takes 0.2 ms to make, and the session, a folder in which the container's processes meet. Second, start mast-host, one Mac process for each Windows process, with pages of 4 KB and x86's memory order, which loads the program, its DLLs and a stub for each of Mast's DLLs. Third, run at once: code saved from earlier runs is checked and taken, new code is translated as it is reached, and another mast-host translates ahead in the background. Fourth, end: the exit code goes to whoever started it, an installer's shortcuts become Mac apps, and the container keeps what the program wrote.">
</picture>

| Process | How many | What it does |
| --- | --- | --- |
| Mast.app, or an app that embeds Mast | one | Calls `mast_launch`. It needs no entitlement |
| `mast-host.app` | one for each Windows process | Has the program, the translator and the Windows API |
| `mast-host-game.app` | in its place, for games | The same code, declared as a game, so that macOS can turn on Game Mode |
| `mast-host-own.app`, `mast-host-own-game.app` | in their place, for games with [a graphics runtime of the person's own](graphics.md#add-an-engine-of-your-own) | The same code, which may load Mac libraries that somebody else made. It can't use the microphone |
| `mast-host` in the background | short-lived | Translates ahead at utility priority |

> [!NOTE]
> The first design had an XPC service, `mast-session`, for what processes share. It is a folder with files that they map
> instead: no process has to stay alive for it, and a wait never asks another process.

---

## 3. Containers

A program sees a whole `C:` and a whole registry. Both are put together from two layers, and a third between them if add-ons for all programs are installed.

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="../assets/docs/layers-dark.svg">
  <img src="../assets/docs/layers-light.svg" width="100%" alt="C: is made of two layers. The container has the program's installs, settings, saves and registry changes and is read and written. The system layer has C:\Windows, stub DLLs, fonts and the first registry, and is only read. Reading asks the container first; writing always goes to it; a deletion leaves a mark; each registry change is a record at the end of a log. D: is the program's folder, E: the folder it was started in, and F: to Y: are folders that the user picked.">
</picture>

| Part | How it works | Today |
| --- | --- | :-: |
| **Whose container** | From the company and product in the program's file. Without these, a random number kept with the folder, so it survives a move | ● |
| **Setups and launchers** | A setup gets a new container, and what it installs starts there. A launcher keeps all of its games in its own | ● |
| **Layers** | Copied up under a hidden name and renamed, marked before deleted: a full disk leaves either the old state or the new | ● |
| **Add-ons for all** | Setups of DirectX, Visual C++, .NET and PhysX that a person opens, if their maker signed them, install into the container `shared`. It is a layer of files and of the machine's registry between a program's own container and the system's | ● |
| **Registry** | A log of records with a size and a checksum. A torn one is skipped, and those after it still count | ● |
| **Updates** | A new framework has a new system layer. Containers stay as they are, so nothing is migrated | ● |
| **Mac apps** | Shortcuts become bundles in `~/Applications/Mast`, with icon, document types and link schemes. In the Trash, one asks whether to uninstall | ● |
| **Exceptions for single programs** | [Rules](games.md#rules-for-single-games) in the framework, which a person can overrule. Not signed by themselves, and not updated apart from it | ◐ |

### Drives

| Drive | What it is |
| --- | --- |
| `C:` | The container over the system layer. A container's file hides the one below it; a deletion leaves a mark, `.wh.NAME` |
| `D:` | The program's own folder, or the game's over it where that one only holds programs, as `Binaries/Win64`, or where GOG or Epic installed the game, and the folder over MetaTrader 5's, whose editor needs a name there, and over one with a `Data0.bhd`, as ELDEN RING finds its characters' scripts only below a name; never the user's home, a folder at its top, or a whole disk |
| `E:` | A folder that the caller names: `working_dir` in the C API, `mast run --in` |
| `F:` to `Y:` | What the user picked. A picked file's folder is a drive, `F:\notes.txt`; a picked folder is a folder on its drive, `G:\SteamLibrary`, as programs such as Steam take no drive's root |

Names that begin with `.mast.` are Mast's and hidden from the program. The container's registry is `.mast.registry`, a log of changes over the
system's first registry.

### What comes with Mast, so that nobody installs it

| A program needs | It gets |
| --- | --- |
| Windows' DLLs, the C runtimes, `vcruntime140` | Mast's own. A copy beside the program comes first |
| The C++ libraries `msvcp…`, `d3dx9` and its kin | Microsoft's, by the game's own redistributables, which [run through](#redistributables) |
| `d3dcompiler_47`, `d3dcompiler_33` to `_43` | [Mast's own compiler](#shaders) of HLSL |
| `url.dll` | Opens web links for programs that run `rundll32 url.dll,FileProtocolHandler ADDRESS`, as Unity's games do |
| `windows.gaming.input.dll` | The factory of `wintypes.dll`, where Mast has these classes |
| .NET Framework | Mono with Windows Forms, WPF, FNA and System.Speech |
| .NET 5 and later | Microsoft's runtime, from its installer: .NET 10 with Windows Forms and WPF runs in both widths. One that a program lacks isn't fetched: ○ |
| Fonts | The Mac's, and free ones as wide as Segoe UI, Calibri, Cambria and Consolas |

### What a program is told

| | |
| --- | --- |
| **Windows** | 11, version 25H2, 64-bit, build 26200 |
| **Processor** | GenuineIntel, "Mast processor", with as many cores as the Mac's |
| **Graphics** | NVIDIA GeForce RTX 4080, by every engine |
| **Computer** | `DESKTOP`, and serial numbers of the container's. Nothing of the Mac's hardware but the disk's size |
| **Region, language, keyboard** | The Mac's. The ANSI code page stays 1252 |

---

## 4. The loader

One Windows process is one Mac process. The loader puts the program into it.

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="../assets/docs/loader-dark.svg">
  <img src="../assets/docs/loader-light.svg" width="100%" alt="How a Windows program gets into memory. The file is a PE image with headers, code, constants and imports, variables, unwind tables and relocations; every size and place in it is checked before it is used. Copy: each section goes to its place. Relocate: addresses change if the place is taken. Import: by name, number or forwarder, and API sets lead to DLLs. Prepare: process and thread blocks, TLS and callbacks. Enter: the translator takes over. An import has one of two targets: the program's own DLL, which is x86 code, or a stub of Mast's, a real PE image whose functions do syscall with a number of Mast's and so reach arm64 code.">
</picture>

| Part | How it works | Today |
| --- | --- | :-: |
| **PE images** | Headers, sections, relocations, imports by name and number, forwarders, API sets, delay loads, TLS, `.pdata`. Each size and place is checked before it is used | ● |
| **DLLs side by side** | Manifests, common controls 6, and `WinSxS`, where redistributables put the older C++ runtimes | ● |
| **32-bit programs** | All that a program can reach lies below 4 GB; [the design](#8-32-bit-programs) | ● |
| **ARM64 programs** | [Run as they are](#9-arm64-programs), without translation, in a host of their own | ◐ |
| **.NET images** | Go to Mono. Those with native code in them (C++/CLI) don't run | ◐ |
| **Memory** | Pages of 4 KB as on Windows. Reserve and commit, guard pages, stacks that grow, write watch, sections, placeholders | ● |
| **Threads** | Each is a thread of the Mac's, with x86's memory order and two stacks: the program's, and one for Mast's code | ● |
| **Child processes** | Get their program, environment, handles and start data through a pipe. Other kinds, such as documents and links, go to the Mac | ● |
| **Between processes** | Named objects, pipes, sections, windows, memory of another process, remote threads, jobs | ◐ |
| **Exceptions** | Found by the program's own tables, with exact registers. C++ exceptions of Visual C++ 2005 to 2022 | ● |
| **Debugging by a program** | [Events, breakpoints, steps, attaching](#programs-that-debug-others), 64-bit and 32-bit. No breakpoints in debug registers | ● |

- **Stubs.** Each DLL of Mast's is made by `tools/signatures.py` as a real PE image with real exports. A program can look through it, hook it and read its bytes.
- **The first thread** is made in assembly, `host/entry.s`, and the process in `host/launch.s`. Reading the file is in Rattle, `runtime/src/pe.rt`, because
  each place and size in it is untrusted.
- **DLLs of the same name.** A program's own DLL comes before Mast's where Windows would take it too, so [mods and wrappers](launching.md#reshade-and-other-mod-loaders) work.

### Address space

| Where | What | What the program sees |
| --- | --- | --- |
| Below 4 GB | 32-bit programs, and the page with Windows' clocks at `0x7FFE0000` | Its memory |
| Above | Images, heaps, stacks and mappings of 64-bit programs | Its memory |
| `0x7FF000000000` to `0x7FF7FE000000` | Its DLLs, from the top down | Its memory |
| The last 32 GB | The translator's table of pages | Reserved, without access |
| Elsewhere | Mast, the Mac's libraries, translated code | Reserved, without access |

A table with one byte for each 4 KB says what the program may do with a page. Translated code and the API both ask it, so a
bad pointer gives the error or the exception that Windows gives, and not a crash of Mast.

What a thread has in the program's memory goes when it ends: its stack, its block, its storage and the room for calls. Memory that a program reserves where
other memory was given back is one mapping of the Mac's again, since Metal makes buffers of no other.

### Damaged files

A damaged image gives an error and never a crash of Mast. 120,000 broken images were read, 12,000 broken programs started and 4,000 broken registries loaded without
one. Files and the registry also run with effects that aren't the Mac's (`runtime/src/fake.rt`): a file system in memory where any step can fail, give half
of a write, or fail with everything after it. 30 kinds of changes were each made to fail at every step, 2,574 failures in all. After each the layers show either what they
showed before or what the change makes, and the program is told which.

---

## 5. The translator

It takes x86 code block by block and writes arm64 code for it.

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="../assets/docs/translator-block-dark.svg">
  <img src="../assets/docs/translator-block-light.svg" width="100%" alt="What happens to a block of x86 code. Look up the address in the table of blocks, decode to the jump that ends the block, emit a template for each instruction, chain it to the blocks around it, and run it with x86's registers in arm64's. Then look up again for the next jump whose target isn't chained yet. When something is in the way: an instruction without a template goes to the interpreter; a page that isn't allowed fails the check before the access, and the interpreter raises the fault; blocks of a page that was written are forgotten and made again; and each block looks at a flag where a thread can be stopped safely.">
</picture>

| Part | How it works | Today |
| --- | --- | :-: |
| **While it runs** | Blocks are translated as they are reached, by several threads side by side, into a cache of 512 MB | ● |
| **Ahead of time** | A list of what a program ran is kept, and a background process translates it for the next start | ● |
| **On disk** | One file for each image, for every address it may load at, each block with a digest and the whole with a key from the Keychain. At most 1 GB | ● |
| **Interpreter** | Takes what has no template. `MAST_INTERPRET=1` runs everything in it | ● |
| **Instructions** | General ones, x87, MMX, SSE to SSE4.2, POPCNT and CRC32, in 64 and 32 bits | ● |
| **AVX, AVX2, FMA, AES, BMI** | Translated, and `cpuid` says that they are there. `pdep` and `pext`, which arm64 has nothing like, are routines that take 1 to 11 ns by the mask. No SHA and no AVX-512, and `cpuid` says so. The upper half of a register goes to memory only where the program may stop or jump, not after each instruction. `tests/translator/avx.c`, `uppers.c` | ● |
| **Code that writes code** | Written pages lose their blocks. V8, LuaJIT and PyPy run | ● |
| **Regions** | Hot blocks joined, with flags followed across them | ○ |

### Registers

The map is chosen so that a call of Windows with up to four numbers moves nothing: Windows' argument registers are the
Mac's.

| x86-64 | arm64 | Why |
| --- | --- | --- |
| rcx, rdx, r8, r9 | x0, x1, x2, x3 | First arguments on both sides |
| rax | x8 | The result |
| r10, r11 | x10, x11 | Free to change on both sides |
| rbx, rbp, rsi, rdi, r12 to r15 | x19 to x26 | Kept by calls on both sides |
| rsp | x27 | A program's stack may be aligned to 8 bytes, the Mac's may not |
| xmm0 to xmm15 | v0 to v15 | While translated code runs |
| SF, ZF, CF, OF | NZCV | |
| PF, AF | x4, x5 | |
| The thread's record | x28 | The thread's block, page table and saved registers are one load away |

x18, x29 and sp are never touched. The templates use x6, x7, x9 and x12 to x15, and exits x16, x17 and x30.

### Memory

Each access asks a table first. It has one byte for each page, which says that this page and the next have nothing against it, at an
address that a register holds: three instructions. Accesses at offsets from one register are checked together at the first.

The table is the last 32 GB of the addresses that macOS gives a process. An address that no program can have, as one with a bit set above the 47th, would have its byte
past the end, where nothing can be. That look faults, and Mast's handler goes on as if the byte were 0 (`x86_host_table` in `cpu/host.s`). So such an address costs
2 microseconds and all others nothing. If those 32 GB are taken, the address's upper bits are looked at before each access, which made JavaScript in Node.js a tenth slower.

Windows' clocks at `0x7FFE0000` are a page that Mast fills when somebody looks. A program that looks more than 64 times in 10 ms, as
Overwatch 2 does 245,000 times a second, gets a thread that writes the times every half millisecond for as long as it goes on looking, and
reads the page as any other: half a nanosecond rather than 27 (`x86_host_clock_page` in `host/tape.c`).

If a check fails, the block is left before the instruction has done anything, and the interpreter runs that instruction again from the exact state and raises the fault.

### Jumps, calls and flags

- **Chaining.** A block ends in a jump to the next one. Until that is known it goes through a table of blocks.
- **Calls and returns** are `bl` and `ret`, which the processor pairs. The return address is also on the program's stack, is read back and compared, as a program
  may change it.
- **A value just stored** is taken from the register that still has it, not from memory. x86 gives a thread its own store before others see it, so that is
  right until the program loads something else, which might show it what another thread did later. `tests/threads/order.c` has two threads look for that.
- **An address** that is a register and a constant isn't calculated: the check and the access both go by the register. It is made only if
  something else needs it.
- **The table of blocks** has 4 million places of 16 bytes, and functions that are beside each other in the program are beside each other in it
  (`lookup_place` in `cpu/src/translate.rt`). With thousands of functions, as games have, that keeps what they call in fewer lines of the processor's caches.
  `tests/speed/functions.py` measures calls among 1 to 16,384 functions.
- **Calls through a register or memory** remember where they went first. The call compares its target with that address and is a `bl` to
  the block, as a direct call is. One that goes to a second address is made again with a look in the table of blocks (`called` in `cpu/src/jit.rt`).
- **Calls through a register** go past the safepoint of a function that only returns. The table of blocks has a bit for that, which returns and jumps
  take off, so that a program which goes round by them alone can still be stopped. `cpu/test/changes.c` has four such programs.
- **Small functions** are in the block of their call: up to 8 plain instructions and 32 bytes that go straight to a return. What the block knows
  stays known, and one that writes no memory needs no look where it returns to. The block goes when either code is written, and
  a file of translations has the function's bytes, which are compared before the block is taken.
- **Flags** that the block writes again before anyone reads them aren't made. After a compare whose flags only the jump behind it reads, the rest aren't kept. The one
  place where that shows is the context of a fault a few instructions after such a jump.
- **Safepoints.** Each block looks at a flag, so that a thread can be stopped where its state is exact.
- **Written code.** Blocks of a page that is written are forgotten and made again.

### The code cache

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="../assets/docs/code-cache-dark.svg">
  <img src="../assets/docs/code-cache-light.svg" width="100%" alt="The code cache has four generations: the oldest goes next, two are full, and the newest is being filled. When the newest has no room, every thread is held where a block begins, the oldest generation's blocks and the jumps into them are dropped, and what is needed again is translated again.">
</picture>

The memory for translated code is 512 MB, or what `MAST_CODE_CACHE` says, in generations of 16 MB that fill in turn. Several threads translate side by side into
memory of their own, and only putting a block into the cache takes the lock.

- **What a calm program needs stays.** Most code is only for a program's start. From ten seconds on, a thread that is about to wait looks every two seconds
  whether much new code was made. If not, the oldest generation goes, and its memory is the Mac's again, as is that of the decoded instructions. What is wanted
  after all comes back from the translations on disk; if much does, the looks come half as often. A process that draws in a window of its own with the graphics
  processor, as a game does, keeps all.
- **The table of addresses grows.** It has 65,536 places of 16 bytes at first, and twice as many each time that a quarter are taken, up to 4 million; and half as many once
  old code went. Threads have its size in their record, which translated code looks at.
- **`MAST_ALWAYS_CALM`** drops all code at each wait, for tests.

### One image for all processes

A program of several processes loads the same DLLs in each. Steam's `libcef.dll` alone has 222 MB, in seven processes. The first process that maps an image of 256 KB or more
writes it, moved to its place, to a file of the session's; it and the others map that file, each for itself. A page is a process's own only once it writes there. The file is
taken only for the same image: the same volume, file number, size and times. The last process that has it deletes it. The list of saved translations of an image
is shared in the same way. `MAST_OWN_IMAGES` gives each process its own. `runtime/src/pe.rt`, `tests/processes/memory.sh`.

### Translations on disk

`~/Library/Caches/Mast/Translations` has one file for each image. It holds at most 1 GB, or as many MB as `MAST_TRANSLATIONS_LIMIT` says.

- **What is kept.** The list `HASH-v0-used` has the places that had to be translated while a program ran, each once and in that order. A background process makes the
  file anew 45 seconds after a start, or as the program ends, if at least 300 places are new and a 32nd of all.
- **How it is checked.** The index is authenticated with HMAC-SHA256 under a key in the Keychain, and has a digest of each block, compared as the block is taken. Up to
  24 blocks that ran one after another are taken at once, already linked. A damaged piece costs its blocks alone.
- **How it is packed.** With Apple's LZFSE, 64 KB at a time, to between a quarter and a third. Deadlock's second start took 1,849,946 blocks from it
  and translated 12,454.
- **What goes first.** Files of other versions of the translator, then the images that were used longest ago. Translations carry a digest of the translator's own
  source, so a new translator never runs what an older one made.

### Where the two processors differ

- **Memory order.** x86 promises more than arm64. Mast switches Apple's x86 order on for every thread that runs a program's
  code (`thread_set_x86_64_compat`), so loads and stores stay plain instructions. The mode never changes within a process.
- **Atomics.** An instruction with `lock` becomes one atomic instruction of arm64 where there is one.
- **NaNs.** Processors with the alternate floating point treat them as x86 does. For M1 and M2, which lack it, the code is made
  otherwise; this has been tried only by turning the feature off on an M6.
- **x87.** Its results are exact to the last bit, in all three precisions. Numbers that are doubles are computed by the
  processor's own arithmetic, others of 80 bits by [short routines on whole numbers](#x87). Sines, logarithms and the
  like are software.
- **SSE's rounding and exceptions.** On M3 and later the processor is set to x86's rules, and any number goes. On M1 and M2 the code
  looks at MXCSR and at each operand before the arm64 instruction. Denormals, NaNs, infinities and numbers whose result may be
  denormal take a detour at the end of the block: a routine in `cpu/host.s` gives x86's result and flags for all lanes at once,
  and the code goes on after the instruction. Only other rounding modes, exceptions that aren't masked, and results that round up to the
  least normal number are the interpreter's, which takes a hundred times as long.

### x87

Older 32-bit games do most of their arithmetic with x87, whose registers have 80 bits. The Mac's processor has no such
numbers. Mast has three ways to compute with them, all with the same result to the last bit, and takes the fastest one that is
exact:

| Way | For | A multiplication |
| --- | --- | --- |
| The processor's own doubles | Numbers that are doubles, and results that are, or that x87 would round to 53 or 24 bits | about 1 ns |
| The *wide* form: routines on whole numbers of 64 bits, `x86_wide` in `cpu/host.s` | Any other normal number: 64 bits of precision, a sine's result, 80 bits from memory | about 4 ns |
| The interpreter, `cpu/src/x87.rt` | Infinities, NaNs, denormals, other roundings, exceptions, and the functions such as `fsin` | 45 ns and more |

- **Who sets the precision.** Windows starts a thread with 53 bits, Direct3D 9 may set 24, and some libraries set 64 by themselves:
  PhysX does.
- **How an instruction gets its wide form.** It starts with doubles. If it goes to the interpreter 1,024 times within a tenth of a
  second, its address is noted and its block is translated again, with the wide form from there on. `x86_wide_from` does that for all, for
  tests.
- **64-bit programs** have it too, with MMX, though few use it: Microsoft's compiler has neither there, others do for `long double`. The
  templates need the places of r8 to r12, so a run of such instructions puts those aside and brings them back after it.
- **SSE's rounding.** The Mac's processor has one rounding mode for both units. A program may set SSE's to *toward zero* for its
  conversions and leave it so, while x87 goes on rounding to the nearest. Mast switches the mode as one unit follows the
  other. Mirror's Edge is such a program.
- **Kept translations** carry a digest of the translator's own source, so a new translator never runs what an older one made.

Nanoseconds a pass of small loops, on an M6 (`fsin` and `fpatan`: one call):

| Loop | 53 bits, before | 53 bits, now | SSE truncates, before | SSE truncates, now | 64 bits, before | 64 bits, now |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| 4 × 4 matrix by a vector | 31.4 | 32.7 | 1,408 | 33.1 | 42.3 | 63.5 |
| Dot product | 6.1 | 6.3 | 259 | 5.9 | 6.3 | 6.3 |
| Normalize a vector | 8.6 | 8.2 | 754 | 8.8 | 574 | 39.6 |
| Sums and quotients of doubles | 4.2 | 4.1 | 135 | 3.8 | 203 | 17.1 |
| `fsin` | 286 | 80 | | 80 | 282 | 81 |
| `fpatan` | 2,053 | 111 | | 111 | 2,050 | 111 |
| `pow` of a C runtime | 1,452 | 392 | | 380 | 1,526 | 374 |

In a 64-bit program, where all of it went to the interpreter until 25 December 2026: an x87 loop took 96 ns a round and takes 12, a
round of five MMX instructions 95 and 10, and x87 that takes turns with SSE 109 and 11.

The functions are series in fixed point with 126 bits behind the point, so what they give is the true result rounded once, but for
about one number in 2^50. With 24 bits the matrix took 218 ns and takes 35. The matrix with 64 bits became slower: few of its numbers aren't doubles, but its
instructions still get the wide form.

`cpu/test/translator.sh` compares both forms with the interpreter, and `cpu/test/run.sh` the interpreter with Rattle's x86 model.
`MAST_JIT_STATS=10` lists every 10 seconds which instructions of x87 went to the interpreter, by opcode in rows 240 to 247, and
at which addresses.

---

## 6. Calls into Mast

Each DLL of Mast's is a real PE image, so a program can look through it, hook it and read its bytes. Its functions are short:

```asm
mov  r10, rcx          ; as Windows' own system calls begin
nop  word [rax+rax]    ; room for a hook: 14 bytes that can be copied
mov  eax, NUMBER       ; the top bit set: no number of Windows' has that
syscall                ; into Mast
ret
```

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="../assets/docs/call-dark.svg">
  <img src="../assets/docs/call-light.svg" width="100%" alt="A call from translated code into the API. Translated code reaches the syscall of a stub. _mast_direct saves the registers and takes the lock. A thunk turns registers and stack into arguments. The function does the work, in Rattle. _mast_returned looks at the stop flag. Then the lock is given back, the registers are filled, and the program goes on after the syscall.">
</picture>

| Part | How it works | Today |
| --- | --- | :-: |
| **System calls of a program's own** | Real numbers of Windows 11 25H2 reach the same functions | ● |
| **Hooks** | A patched stub runs as the program left it | ● |
| **Thunks** | One for each shape of arguments, made from the [signature table](../signatures/README.md) | ● |
| **Calls back** | Window procedures, threads, COM methods and handlers of the program's, on its own stack | ● |
| **32-bit programs** | The same functions. Arguments are widened, and structures with pointers copied to the other layout | ● |
| **Stack walks** | A program never sees an address of Mast's | ● |

### What a call does

1. Translated code comes to the stub's `syscall` and calls `_mast_direct` in `host/dispatch.s`, on the same stack of the Mac's.
2. The program's registers go to the thread's record, and the runtime's lock is taken.
3. The thunk loads the arguments and calls the function. The function reads and writes the program's memory only through `GuestMem`, which asks the page table.
4. `_mast_returned` looks at the stop flag. If the code cache wasn't collected meanwhile and the program goes on where the call expects, the lock is given back, the
   registers are filled, and translated code goes on.

A call such as `GetSystemMetrics` takes 21 ns in all, `SetEvent` 24.

The lock goes to whoever asks first, as long as it is taken less than all the time. When threads call without a pause, one goes on for up to
50 microseconds while the others leave the lock's memory alone, and then the next has its turn: all but the first two of the queue sleep
(`host/lock.c`). So 12 threads together make about as many calls as one, 28 million `VirtualQuery` a second, with two or three processors busy,
where they made a quarter with all of them. A thread that calls now and then may go in between, and waits for a microsecond or two. One that waits
long lends its priority to the holder. What waits for a drive or a pipe, flushes, and reads and writes much
gives the lock back meanwhile. `tests/threads/fair.c` and `turns.c` check this.

### Thunks

Each shape of arguments gets one thunk, generated, that all functions of that shape share.

| Class | What its thunk does |
| --- | --- |
| Up to four integer or pointer arguments | Loads them from rcx, rdx, r8 and r9 in the state record, with the thread first, calls the function and puts the result in rax, narrowed or widened as the row's type says |
| More than four | The same, and the rest from the program's stack above its shadow space, after checking that the program may read it |
| Real numbers | Each from the low lane of its positional xmm register; a result in xmm0 |
| Variadic | The function reads its arguments from the home slots and the program's stack itself (`crt_io::listed`), as `va_list` does on Windows, so nothing is repacked |
| Structures | Windows x64 passes them as a pointer, or as a value of 8 bytes or less in a register, and returns them through a pointer in rcx: in the table they are `ptr` or an integer |
| The Mac's own C library (`host` rows) | The same, with real numbers in v0 onward as AAPCS64 has them, the rounding of MXCSR copied into FPCR for the call, and a real result that isn't finite checked for the error the CRT would put in `errno` |

---

## 7. Threads and processes

### Threads

Each thread of a program is a thread of the Mac's, which asks for x86's memory order before any of the program's code runs. One lock guards the runtime. A thread lets it
go while it runs the program's code and while it sleeps.

| Part | Where |
| --- | --- |
| Making, ending, suspending, contexts, priorities, APCs | `host/threads.s`, `runtime/src/threads.rt` |
| Waits, events, mutexes, critical sections, slim locks, condition variables, `WaitOnAddress` | `sync.rt`, `cell.rt` |
| Timers, completion ports, thread pools, fibers | `timer.rt`, `port.rt`, `pool.rt`, `fiber.rt` |
| Storage of threads and fibers, `errno`, DllMain for threads | `module.rt`, `crt.rt` |

### How a thread waits

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="../assets/docs/wait-dark.svg">
  <img src="../assets/docs/wait-light.svg" width="100%" alt="The thread that waits puts itself into the list of each object, up to 64, for any or all of them, lets the lock go and sleeps on one address of its own. The thread that signals changes the object, goes through its list, and wakes the threads whose whole wait is satisfied. If nobody else wants the object, the Mac's kernel is asked nothing: 0 sleeps and 0 wakes in 3 million operations. When two threads hand over, there is one sleep and one wake each time. An object of another process has its state on a page that both map, which is looked at again within milliseconds.">
</picture>

- **A lock without a rival** makes no system call. With one, a thread looks 128 times before it sleeps.
- **Windows that a thread leaves behind** go with it, and so does its message queue. Who waits for an answer from one gets 0.
- **Shared objects** have their state on a page that the processes map.

### Child processes

| Part | How it works | Where |
| --- | --- | --- |
| Starting one | `CreateProcess` starts another `mast-host` in the same container. Program, command line, folder, environment and inherited handles go through a pipe | `child.rt` |
| Pipes, jobs, lists of processes | Anonymous and named pipes, job objects, Toolhelp | `named_pipe.rt`, `job.rt`, `peers.rt` |
| Memory, handles and threads of others | Each process has a *door*, a socket, by which the others of its container ask it | `far.rt` |
| Mappings | Sections of files and of the page file, named ones shared | `k_base.rt`, `shared_object.rt` |
| `cmd.exe` and the small programs of Windows | Images of the system layer whose code is in the runtime | `cmd.rt`, `tools.rt`, `filetools.rt`, `regtools.rt` |
| Sockets | On the Mac's, with overlapped requests on kqueue | `winsock.rt` |

**What ends a wait for a pipe or a socket.** Tests: `tests/processes/stops.c` and `streams.c`, and `tests/sockets/net.c`.

- **Pipes.** `CancelIoEx`, `CancelSynchronousIo`, `DisconnectNamedPipe` and the last `CloseHandle` end a read, a `ConnectNamedPipe`, and a write to
  a full pipe. Writes go in the order in which they were called, each block whole. With `PIPE_NOWAIT` a write takes what fits and says how much
  that was, but for pipes of messages, which still wait.
- **Sockets.** `closesocket` wakes the threads that wait for that socket in `recv`, `accept`, `select` or `WSAPoll`, and the last of them closes it.
- **Threads.** `TerminateThread` also ends one that is about to sleep, or that waits for a pipe or a socket.
- **Wait completion packets** (`NtCreateWaitCompletionPacket` and its two companions) are there, as every program built with Go 1.27 starts with them.

**Not there:** some of ntdll's `Tp*` functions, and placeholders of memory at less than 16 KB.

### C++ and exceptions

Exceptions are found by the program's own tables, with exact registers.

| Runtime | Whose | What tests it |
| --- | --- | --- |
| msvcr80, 90, 100, 110, 120 and vcruntime140 (Visual Studio 2005 to 2022): exceptions, unwinding, rethrow, run-time types, `_set_se_translator` | Mast's | `tests/cxx/run.sh`: three programs on each of the six |
| msvcp140 with vcruntime140_1, on Mast's vcruntime140 and on Microsoft's | Microsoft's, beside the program | Same |
| msvcp120, on Mast's msvcr120 and on Microsoft's, whose Concurrency Runtime also starts | Microsoft's, beside the program | Same |

A copy of a runtime beside the .exe takes the place of Mast's, as on Windows. Mast has no msvcp of its own. Its classes
are inlined into programs from Microsoft's headers, so a clean-room one would need those headers' private layouts. Programs bring it, or
an installer does.

---

## 8. 32-bit programs

A process is 32-bit or 64-bit for its whole life. A 32-bit one uses the same Windows functions, which are 64-bit; what lies between is a description of
what differs. *Guest* here means the Windows program, and *narrow* a 32-bit process.

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="../assets/docs/narrow-space-dark.svg">
  <img src="../assets/docs/narrow-space-light.svg" width="100%" alt="Where things lie in a 32-bit process. Below 4 GB is what the program can reach: its image and DLLs, heaps, stacks, 32-bit thread and process blocks, stand-ins for objects, and windows onto native memory. Above 4 GB is what it never sees: the runtime's own memory, the 64-bit blocks, converted structures, the bridges and their objects. The limit is 0x7FFE0000, or 0xFFFF0000 for a program marked large address aware.">
</picture>

### The process

- **Addresses.** The low 4 GB belong to the guest already. In a narrow process everything the guest can get lies
  below 0x7FFE0000, or below 0xFFFF0000 when the program is marked large address aware. Memory of the runtime's own
  (`keep`, `scratch`) stays above, and the guest never sees an address of it.
- **Two TEBs and PEBs**, as under WoW64. The 64-bit ones are the runtime's, in the layout all code in `runtime/src`
  uses. The 32-bit ones are the guest's, at FS:[0]. What both have is carried over at the boundary: the last error on
  the way in and out, TLS slots by the functions that own them.
- **System DLLs.** `C:\Windows\SysWOW64` has 32-bit stub images made from the same table. In a narrow process
  `System32` in a path means `SysWOW64`, `Sysnative` means `System32`, and
  `Wow64DisableWow64FsRedirection` turns that off for a thread.
- **Registry.** `HKLM\Software` and the class roots lead to `Wow6432Node`, unless `KEY_WOW64_64KEY` asks otherwise.
- **What it is told.** `IsWow64Process` says yes; `GetSystemInfo` says x86 and `GetNativeSystemInfo` x64;
  `PROCESSOR_ARCHITECTURE` is x86, `PROCESSOR_ARCHITEW6432` AMD64, `ProgramFiles` is `C:\Program Files (x86)`.

### The boundary

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="../assets/docs/narrow-call-dark.svg">
  <img src="../assets/docs/narrow-call-light.svg" width="100%" alt="A 32-bit call into the 64-bit API. The program pushes its arguments in slots of 4 bytes. The stub does mov eax, number and syscall. narrow.rt reads the slots by the function's description. Structures with pointers in them are copied to the 64-bit layout. The function is the same one that 64-bit programs call. Then the structures are copied back, and the result goes to eax, edx:eax or st(0). A u32, ptr, handle and size take one slot, a u64 and f64 two.">
</picture>

The API stays one: 64-bit Rattle. A 32-bit stub enters it with an ordinary export number.

    8B FF 55 8B EC 5D    mov edi, edi / push ebp / mov ebp, esp / pop ebp
    B8 imm32             mov eax, number
    0F 05                syscall, in 32-bit mode Mast's own escape
    C2 imm16 or C3       ret n for stdcall, ret for cdecl

`runtime/src/narrow.rt` takes the call. For each export there is a description, made by `tools/signatures.py` from the
row's types and from `signatures/narrow`:

| Kind | On the guest's stack | What the function gets |
| --- | --- | --- |
| `u8` to `u32`, `bool`, `status` | one slot | zero-extended; `i32` sign-extended |
| `u64`, `i64`, `f64` | two slots | the value |
| `ptr`, `str`, `wstr` | one slot | zero-extended: the same address |
| `handle` | one slot | sign-extended, and a token turned back into the handle that it stands for |
| `size`: a `u64` that is SIZE_T, WPARAM, LPARAM, LRESULT, UINT_PTR | one slot | zero-extended; `long` for the signed ones |
| `in:NAME`, `out:NAME`, `io:NAME` | one slot | the address of a copy of the structure in the 64-bit layout |

Results go the other way: EAX, EDX:EAX for 64 bits, ST(0) for real numbers. A handle that needs more than 32 bits,
because it is an address of the runtime's, gets a token.

**Structures.** Only those that hold a pointer, a handle or a size differ between the two. `signatures/structures` has
them, written from Microsoft's documentation, one line each:

    NAME FIELD:KIND[*COUNT] …

A kind is one of the above, `u8`…`u64`, `f32`, `f64`, another structure's name, `bytes*N`, `self` for a field that holds the
structure's own size, `wide` for one that holds a size in the 64-bit layout, `ptr>NAME` for a pointer to one that is converted as
well and `ptr>NAME*FIELD` for an array whose count another field holds. Both layouts follow from the natural alignment
of the fields. The copies live in the thread's window, a piece of guest memory above 4 GB that is a stack, so `s.r64`
and the rest read them as they read anything.

**What stays in the guest's memory** and is used by both sides later (CRITICAL_SECTION, SRWLOCK, CONDITION_VARIABLE,
INIT_ONCE, SLIST_HEADER, OVERLAPPED, WSAOVERLAPPED, FILE) can't be copied. The functions that own it ask `s.narrow()`,
or go by the address: `s.part(at, wide, narrow)` is a field of an object at `at`, `s.word(at)` a word's size, `s.rp` and `s.wp` read
and write one. So the same function serves the guest's memory and the runtime's own copies above 4 GB.

**Functions of their own.** Where a description isn't enough, `NAME = own` in `signatures/narrow` sends the call to
`narrow_KIND.rt` with the raw slots: varargs, functions that take registers (`_ftol2`, `_CIsin`, `__chkstk`), exceptions.

### Calls into the program

All go through `Guest::call`. In a narrow process it pushes 32-bit slots, and takes ESP back from the run's record, so
it doesn't matter whether the callee cleans up. An argument that is a structure's address is lent first with
`narrow::lend`, which makes the 32-bit copy on the guest's stack and takes changes back afterwards.

**Messages.** wParam and lParam of a message always travel in the guest's own layout, in queues and calls alike. Mast's
own window procedures turn a structure into the 64-bit layout when they take a message, and back into the guest's when they
send one. `signatures/messages` says which message has which structure, by window class where the numbers overlap.

**COM.** Objects of Mast's have vtables of 32-bit stubs with 4-byte entries in a narrow process, from the same
descriptions of methods. An interface of the guest's is called through `Guest::call`.

### Exceptions of 32-bit code

x86 has no tables: a function links a record into the list at FS:[0]. `narrow_exception.rt` builds CONTEXT and
EXCEPTION_RECORD in the 32-bit layout, calls the handlers from the newest on, and unwinds with `RtlUnwind`. The runtime
of C and C++ for x86 (`_except_handler3` and `4`, `__CxxFrameHandler3`, `_CxxThrowException`, `_setjmp3`) follows from the
published behaviour.

### What 32-bit programs don't have

- D3DMetal is for 64-bit programs only, and so are NGX (DLSS) and ray tracing in the other engines.
- Host functions for real numbers don't follow a rounding mode that a 32-bit program set in MXCSR.
- `_expand` never makes a block smaller, and it isn't settled which of msvcrt's functions call the handler of invalid
  arguments.
- 1782 functions aren't in mingw-w64's headers, so `tests/narrow/run.sh` can't compare them.
- Type libraries aren't read in 32-bit programs.

How the graphics engines meet a 32-bit program is in [Bridges and engines](#bridges-in-32-bit-programs).

---

## 9. ARM64 programs

A program for Windows on ARM runs as it is: its code isn't translated. `mast run` sees what kind it is and starts it in a host app of its
own, `mast-host-arm.app`.

- **Calls** go through a small stub for each function of Windows, by the thread's TEB, to the same implementation that x86 programs use.
- **Code** is looked through page by page before it may run: `svc` and the cycle counter are replaced, as macOS doesn't allow them.
  Code that a program makes itself runs too.
- **Exceptions** are unwound by `.pdata` and `.xdata` as Microsoft describes them, with C++'s and structured handlers.
- **Engines.** Direct3D, DXGI, Vulkan, OpenGL and OpenCL work: an engine's objects and the program call each other through small pieces of
  code made for each pair, called doors.
- **An entitlement more.** Only this host has `allow-unsigned-executable-memory`.

**What isn't there**

- DLSS and SDL2.dll, whose DLLs are only there for x86-64.
- Results of 16 bytes, and structures of four floats as arguments of Direct2D's functions.
- `StackWalk64` for ARM64, and debugging one ARM64 program from another.
- Callbacks that lie hidden in structures can't use thread-local data.

- The functions of Windows that need no lock for an x86-64 program take it for an ARM64 one, so many threads at once wait for each other there.

Code: `runtime/src/arm.rt`, `host/arm.c`, `host/arm.s`, `host/native.s`, `signatures/guest-arm.s`.

### ARM64EC

An ARM64EC file says that it is for x86-64, and has ARM64 code in it, x86-64 code, or both. Programs and DLLs of this kind run in Mast's
arm64 build, together with x86-64 ones in the same process. To the program it is an x86-64 process: `GetNativeSystemInfo` and
`IsWow64Process2` say so, and a CONTEXT is that of x86-64.

- **Which code is which** is in the file's metadata. Its ARM64 code runs as it is, and the rest is translated.
- **Calls** from one kind to the other go through the file's own thunks, as Microsoft's ABI describes them. A program can call a DLL of
  the other kind, give it callbacks, and get structures, real numbers and any number of arguments across.
- **Exceptions**, `longjmp` and unwinding pass through frames of both kinds.
- **The Mac's code**, such as Direct3D or Media Foundation, calls functions and objects of the program by their own addresses. While a thread
  runs the Mac's code it has no right to run ARM64EC code, by the switch that macOS has for translators. Each such call stops there,
  and Mast passes it on with the function's types, as for an x86-64 program. Programs of other kinds never use the switch.
- **Code that a program makes** is ARM64 code in memory of `VirtualAlloc2` with `MEM_EXTENDED_PARAMETER_EC_CODE`, and x86-64 code
  in any other. A program without ARM64EC code of its own can't ask for such memory. `RtlIsEcCode` tells the two apart.
- **Cost**, on an M6, beside what the same call costs an x86-64 program: a function of Windows that needs no lock takes 24 ns instead of 20, and
  one from ARM64EC code to an x86-64 DLL 35 instead of 2. The recording of a Direct3D 12 command list, such as a draw or a viewport, takes
  24 instead of 22, and any other call of the Mac's side 47 instead of 21, as macOS takes 22 for its switch there and back. Mast knows
  its own functions and a bridge's by their stubs, and calls them without a way through translated code. Where a program put a hook,
  and in a trace, each call goes the long way.
- **Small functions that programs call all the time** need no crossing: ids, the last error, TLS slots, clocks, SRW locks, critical sections,
  `InitOnceExecuteOnce`, events, semaphores and mutexes that nobody waits for, the heap, fiber-local values, the time of day, variables of the
  environment, ASCII in other code pages, and the C runtime's strings, characters and rounding have an ARM64 version beside the x86-64 one, and
  take 2 to 12 ns, or a little more for text. The first eight bytes of the export are compared at each call, so a hook that a program writes there, at any time, is
  still run. A function with a breakpoint in any thread's debug registers goes the long way, and so does a copy over x86-64 code that was translated,
  as that has to be forgotten.

**What isn't there**

- ARM64X files, which hold an ARM64 and an ARM64EC program in one, and files whose metadata is damaged. Mast names them and doesn't start them.
- Anything of this with Rosetta 2, which runs no ARM64 code in an x86-64 process. That build refuses such files and says that the arm64 build runs them.
- The bitmap of ARM64EC code in the PEB, which Microsoft doesn't describe.
- The helpers that read and write the x86-64 processor's state: they answer `STATUS_NOT_SUPPORTED`.
- Recording such a program with a tape.
- Types for a call from a thread that the Mac's frameworks started before the process had any ARM64EC code. That takes an x86-64 program that
  loads its first ARM64EC DLL late. On such a thread the DLL's functions get numbers and pointers as they should, but an object of a bridge's
  that Mast hasn't met yet can't be used, and thread-local data can't either. The same goes for a thread
  on which a framework runs code that it made itself. The program's own threads and all others have no such limit.

Code: `runtime/src/ec.rt`, `host/ec.c`, `host/ec.s`, `host/ec.h`, and `host/ec-quick.h` with the rules for the small functions, which are in `host/ec-quick.s`. Tests: `tests/arm/ec`, and `KIND=arm64ec tests/arm/suites.sh` for the suites of x86-64 programs. Tests of `threads` that are
written in x86-64's own instructions, or are about the cache of translated code, are left out there.

---

## 10. The Windows API

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="../assets/docs/signatures-row-dark.svg">
  <img src="../assets/docs/signatures-row-light.svg" width="100%" alt="One row of the signature table has a name, a result, arguments and a status. tools/signatures.py build checks it against its function and makes from it a stub, a thunk, a wrapper, an entry in the database for mast check and a row in the provenance table. 32-bit programs use the same rows.">
</picture>

| Status | Functions | Means |
| --- | --: | --- |
| Conformant | 14 | Tests cover every flag and error that the page documents |
| Implemented | 6,831 | All that its page says, though the tests don't cover it all |
| Partial | 1,937 | Some of it. The code says what is missing |
| Stub | 2,089 | Fails as its page says |

It is written in Rattle, in `runtime/src`. What a function needs of the Mac, such as memory, files, the clock and windows, it gets
through one interface, `Sys`, so tests can run it on a Mac that isn't there: with a disk that fails at every step, for example.

### By tier

| Tier | DLLs | For | Today |
| --- | --- | --- | :-: |
| 0 | ntdll, kernel32, kernelbase, the C runtimes, version | Console programs | ● |
| 1 | user32, gdi32, advapi32, shell32, shlwapi, comctl32, comdlg32, ws2_32, imm32, uxtheme, dwmapi | Classic tools | ● |
| 2 | ole32, oleaut32, rpcrt4, dxgi, d3d8 to d3d12, xinput, dinput, winmm, dwrite, d2d1, gdiplus, setupapi, hid | Games | ● |
| 3 | msi, crypt32, bcrypt, wintrust, secur32, wininet, winhttp, iphlpapi, Media Foundation, dbghelp, winspool | Installers, launchers, video | ◐ |
| 4 | mscoree, WinRT, UI Automation, WebView2 | Modern desktop programs | ◐ |

### By subject

#### System

| Subject | How it works | Today |
| --- | --- | :-: |
| **Waits** | Up to 64 objects, any or all. Without a rival no system call is made; shared objects keep their state in mapped memory | ● |
| **Files** | Drives, sharing, locks, deletion while open, change notifications, overlapped I/O, completion ports | ● |
| **Links of the Mac's** | A symbolic link in a program's folder or in the container is told as one that `mklink` made, so what deletes a folder takes the links in it and leaves what they lead to. Files are found and changed through one that stays in its drive. One that leads out of it can be seen, moved and taken away, and not followed: a folder elsewhere is picked in a file panel. The links in Mast's own system files look like plain files. Programs make none | ● |
| **Alternate data streams** | A file has only its data, which `::$DATA` names too | ○ |
| **Registry** | Two layers, keys for 32-bit programs, notifications, private hives | ● |
| **Time and region** | The Mac's clock, zone, region and languages | ◐ |
| **Security** | One user, with an administrator's token for programs that ask for one. Descriptors are answered, and refuse nothing | ● |
| **Services** | Start on demand as processes. BITS, the Task Scheduler and WMI are there | ● |
| **Consoles** | Terminals of the Mac, also as pseudo-consoles | ● |
| **Drivers, raw disks** | Refused as documented | – |

#### Windows and desktop

| Subject | How it works | Today |
| --- | --- | :-: |
| **Windows, controls, menus** | Mast's own drawing in Mac windows, also across processes | ● |
| **GDI, GDI+, DirectWrite, Direct2D** | On Core Graphics and Core Text | ● |
| **Dialogs** | Files, folders, colors and fonts are the Mac's panels, with a program's own controls below | ● |
| **Clipboard, dragging** | With the Mac, both ways | ● |
| **Notification area, taskbar** | Menu bar and Dock | ● |
| **Several displays, scales, full screen** | As the program asks, while the Mac's display keeps its mode | ● |
| **Input methods** | Type into programs. Programs can't draw the composition themselves | ◐ |
| **Printing** | [The Mac's printers and panels](#printing), pages as pictures. Not yet tried with a real printer | ◐ |
| **Sleep, wake and power** | Told to programs by `WM_POWERBROADCAST` and the callbacks that they register | ● |
| **Dark mode** | Not told to programs | ○ |
| **[VoiceOver](#voiceover)** | Reads and uses standard controls, and what programs say through UI Automation or `IAccessible`. Not yet tried by a person | ◐ |

#### COM, network, security, media

| Subject | How it works | Today |
| --- | --- | :-: |
| **COM, OLE, RPC** | Apartments, marshalling, also between processes, the running object table, storage, automation, drag and drop | ● |
| **Sockets** | On the Mac's | ● |
| **WinHTTP, WinINet** | HTTP/1.1, HTTP/2, WebSockets, FTP, logins with NTLM. No HTTP/3 and no cache | ● |
| **TLS** | 1.0 to 1.3 on GnuTLS. The Mac decides which certificates are good | ● |
| **Cryptography, signatures** | bcrypt, CryptoAPI, Authenticode of programs, cabinets and packages | ◐ |
| **Installers** | MSI, INF, cabinets, assemblies. No patches (.msp) | ● |
| **Video** | Media Foundation and DirectShow play, and MP4 is written; nothing is captured | ◐ |
| **Speech** | Speaks with the Mac's voices. Doesn't listen | ◐ |
| **.NET Framework** | Mono, by a `mscoree.dll` of Mast's own | ● |
| **WinRT** | Strings, classes that a program brings, and 40 of Windows' own: controllers, boxes and maps, addresses, facts of the system, buffers, dispatcher queues, XML and notifications | ◐ |
| **.NET 5 and later** | On Microsoft's runtime, once that is installed | ● |
| **WebView2** | Its runtime installs and its engine starts. Forza Horizon 5 shows the sign-in to Xbox in it; no other program with a page in it was tried | ◐ |

---

## 11. Windows and the desktop

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="../assets/docs/window-dark.svg">
  <img src="../assets/docs/window-light.svg" width="100%" alt="How a window works, in four parts. Input: an AppKit event on the process's main thread becomes a message, such as WM_KEYDOWN, in Windows' order, in the queue of the thread that made the window. Program: on a thread of its own GetMessage takes the next message, the window procedure is x86 code of the program, and DefWindowProc and the controls are Mast's. Picture: GDI draws lines, text and bitmaps to a surface in memory, which an NSWindow shows, one for each top-level window, with children drawn inside it. Mac: panels, the clipboard and dragging both ways, notification icons in the menu bar, and the program's icon and name in the Dock.">
</picture>

| Part | Where |
| --- | --- |
| Windows, messages, input, focus, capture, hooks, hot keys, timers, menus, carets, dialogs and message boxes, on NSWindow with Mast's own drawing inside | `runtime/src/window.rt`, `user.rt`, `defproc.rt`, `dialog.rt`, `menu.rt`, `host/ui.m` |
| GDI on memory surfaces: pens, brushes, regions, bitmaps, blits, text with the Mac's fonts | `runtime/src/gdi.rt`, `paint.rt`, `host/draw.c` |
| user32's controls, and comctl32's: list view, tree view, toolbar, rebar, tab, tooltip, status bar, progress, trackbar, up-down, header, date and month, IP address, pager, link, property sheets, task dialogs, image lists, version 6's styles | `runtime/src/*.rt`, a file each |
| Clipboard and OLE drag and drop, with the Mac's pasteboard both ways | `clipboard.rt`, `dragdrop.rt` |
| Files' open and save dialogs, folders, colours and fonts as the Mac's panels; what a person picks becomes a grant for the container: a picked file's folder is a drive (`F:\notes.txt`), and a picked folder is a folder on its drive (`G:\SteamLibrary`), as programs like Steam take no drive's root | `comdlg.rt`, `com.rt`, `grants.rt` |
| shell32 and shlwapi: known folders, ShellExecute, file operations, the Trash, shortcuts, notifications, icons | `shellapi.rt`, `shell.rt`, `shelllink.rt`, `shlwapi.rt` |
| The shell's objects: known folders, `IFileOperation`, items with properties and pictures, collections. Jump lists, progress dialogs and the pictures of what is dragged are taken and not shown | `shellobjects.rt`, `com.rt` |
| Mac apps for installed programs: a shortcut in the Start menu or on the desktop becomes a bundle in `~/Applications/Mast`, with the program's icon. Moved to the Trash, it asks whether to uninstall the program | `bundles.rt`, `host/bundles.m`, `host/app.m` |
| Mast.app opens .exe and .msi files from Finder. A program without an icon shows Mast's | `host/app.m`, `host/ui.m` |
| `mast_options` with a view to draw in (`MAST_WINDOWS_EMBED`), and events: ended, crashed, missing export | `include/mast.h`, `host/ui.m`, `host/events.c` |
| Console input by key | `conio.rt`, `console.rt` |

Where Mast's windows differ from Microsoft's pages on purpose is in [Differences from Windows](deviations.md).

### The screen

A program that changes the display's mode changes its own idea of the screen; the Mac's display stays as it is, and the
picture is scaled to it. All of the Mac's displays are there, with their places, work areas, names and modes; only the
primary one's mode can be changed. A window whose client area covers the program's screen goes into a full-screen space, as Windows has it, also with a frame that lies outside, or layered with nothing seen through it. With `log yes`, the game's log names a window that covers the screen and isn't taken for one. Layered windows have
opacity, a color that is seen through, or a picture with alpha. `tests/display/run.sh` checks them, and photographs the windows.

A picture that a program draws itself goes to its window as an IOSurface, whose colors the graphics chip matches, and only
the newest one waits for the main thread (`present` in `host/ui.m`). So a program that draws faster than the Mac shows, as Chromium's pages do, doesn't fall behind. A window that
  another process draws in, as Chromium's pages are drawn, has its picture in memory that both share, with a lock, so that no half-drawn one
  is shown, and is shown once a frame however often it is drawn.

In full screen, or with raw input, Command is a key like another. Elsewhere Command with C, V, X, Z, A, S or Y is Control's.

A program that imports a graphics or controller API runs in `mast-host-game.app`, which declares itself a game, so that
macOS can turn Game Mode on. So does one with windows below Steam's `steamapps/common`, as some games' own programs only load the DLL
that draws. Setups in `Steamworks Shared`, `_CommonRedist` and `_Redist` aren't games.

A ramp of `SetDeviceGammaRamp` is the display's while the program is in front in full screen. `RegisterPowerSettingNotification` sends
the value a setting has now; later changes aren't told. `tests/gui/dock.c`.

**What games count on.** Each of these was found with a game that failed without it.

| What | How it is |
| --- | --- |
| The pointer, when the game hides it | It stays parked in the middle and its way is counted, so it can't leave for a second display |
| The pointer, when it is seen in full screen | The Mac itself confines it to the window |
| Another resolution, chosen in the game | Letting go of the screen for a moment isn't leaving it: the window stays in full screen |
| Another program in front of a game in full screen | The window stays in its space with its last picture, though most games give the screen back and minimize it then. DARK SOULS III was white there |
| A game lays a black window over the screen behind its own | It is off the Mac's screen while the game is in full screen, and the game doesn't hear of it. Forza Horizon 5's lay over the desktop, and the Mac went to it in the middle of the game. `tests/graphics/backdrop.sh` |
| A game hides its window in full screen | It leaves full screen with its last picture and is gone then. ELDEN RING does so as it ends, 11 seconds before it destroys the window, which lay white over the desktop |
| Spotlight or a question of the Mac's over a game in full screen | The game doesn't hear of it, and only the keys that are held are let go: nobody has gone to another program |
| A window without a border, as wide as the screen | Fills the display, without the menu bar and the Dock |
| The first `WM_SIZE` of an overlapped window | Comes as it is shown, not as it is made. CONTROL Resonant's first dialog lays itself out by it |
| Locks without a rival | No system call. With one, a thread looks 128 times before it sleeps |

**Scales.** A program is told of the display's scale as its manifest or its own calls say: unaware, aware of the system's, or of each
monitor's, also for one thread or window (`look.rt`, `k_actctx.rt`). `tests/gui/desktop.c`.

### Drawing with GDI

- **Paths, transforms and pens** (`gdi_shapes.rt`, `host/paths.h`): paths collect lines, curves, shapes and the outlines of text, and
  are drawn, widened, flattened, read, or made a region or the clip. A world transform goes for all drawing, text and pictures turned or
  sheared too, and for metafiles that are played. Geometric pens have ends, joins, a miter limit, dashes of their own and brushes.
  `MaskBlt`, `PlgBlt`, text justification, mirrored DCs and `ExtCreateRegion` with a transform work.
- **Fonts that programs bring along** (`gdi_fonts.rt`, `host/added-fonts.h`), from files, from memory and from the container's
  `C:\Windows\Fonts`: GDI finds and lists them, and those from files, unless added with `FR_NOT_ENUM`, are in DirectWrite's system
  collection and GDI+'s installed one at once. `GetOutlineTextMetrics` and `GetFontData` answer from the font's own tables.
- **Windows with a region**: a top-level window has its shape on the Mac, and a click outside of it goes to what is behind; a child is
  clipped. One with a caption gets a plain one of Mast's in place of the Mac's. `LockWindowUpdate` holds drawing back.

`tests/gui/drawing.sh` checks these in both widths, and looks at the shaped windows as the Mac shows them.

A thread that draws another one's layered window with `UpdateLayeredWindow` doesn't wait for it: WPF draws the menus, tips and lists of
all its windows by one thread, which the windows' thread waits for. The window gets `WM_SIZE` and `WM_MOVE` when it next looks for
messages. `SetWindowPos` with `SWP_ASYNCWINDOWPOS` is done then too. `tests/gui/afar.c`.

A window that has its picture from `UpdateLayeredWindow` gets `WM_PAINT` when the program asks for it, as with `InvalidateRect`, since many
give the next picture there. What it draws with the DC of `BeginPaint` isn't shown, nor are a background or a frame of `DefWindowProc`'s.
`tests/gui/pictures.c`.

> [!NOTE]
> **Still open**: an added font is seen only by the process that added it, also without `FR_PRIVATE`; a font is listed once, not once for each
> character set; there is no kerning; of `ETO_PDY` only the steps along the line are used; a metafile that is recorded is still one
> picture, not a record for each call; playing one leaves out palettes, color spaces and layouts from right to left; windows with
> `WS_EX_LAYOUTRTL` aren't mirrored, only DCs; `LockWindowUpdate` goes for the process's own windows; and clicks on the clear parts of
> a layered window that has no region still go to it.

### The desktop and the shell

- **Notification icons** are items in the Mac's menu bar (`tray.rt`, `host/tray.m`): the program's icon and tip, its menu at the click,
  and its messages in every version of `Shell_NotifyIcon`. Balloons are Mac notifications, for which the Mac asks the user once per
  program. The tests look at what would be shown (`MAST_TRAY_LOG`); real notifications weren't tried. `tests/gui/tray.c`.
- **Kinds of files and links** (`assoc.rt`): what programs register under `HKEY_CLASSES_ROOT` is what ShellExecute, FindExecutable and
  `AssocQueryString` go by. `.lnk` and `.url` files open. The Mac app of an installed program claims the program's own link schemes, but
  not one that a Mac app has already, so a link in a browser starts the program.
- **Data objects** (`shell_data.rt`, `dragdrop.rt`): lists of files as `IDataObject`, `IShellItemArray` and the shell's own formats.
- **Folders** (`folders.rt`): the desktop, drives and folders as `IShellFolder2`, with their contents, names, columns, order and data
  objects; item ID lists have an ID for each name, so what programs do with their parts works. `IShellItem` binds to a folder, a
  stream, a data object or an enumerator. There are no views, menus or property handlers. `SHBrowseForFolder` calls the program's
  function. `SHGetFileInfo` gives a program's own icon. `tests/gui/shellfolders.cpp`.
- **The taskbar's button** is the Dock icon (`taskbar.rt`, `host/dock.m`): it bounces for `FlashWindowEx`, and shows a task's progress
  and the small icon of `ITaskbarList3`. The buttons of a thumbnail aren't shown. `MAST_DOCK_LOG` and `MAST_DOCK_PICTURE` say what it
  would show. `tests/gui/dock.c`.
- **Streams on files**: `SHCreateStreamOnFile` and its Ex form read and write.
- **Hives of a program's own**: `RegLoadAppKey` keeps a private registry in a file. The file is Mast's own form; one that Windows wrote
  is refused with `ERROR_BADDB`.
- **Message boxes** are the Mac's alerts. One that comes up over a game in full screen goes to the space that the person sees, over the
  game's window, with a pointer (`ask` in `host/ui.m`). Hidden behind the game it looked like a hang.
- **⌥⌘Q ends the games** (`host/quit.m`). Every process with a window asks the Mac for the keys, and so does the app. Who hears of them posts a
  word with `notify`; each game hears it on a thread of its own, so also while the others hang, and ends as by `TerminateProcess`. A game is
  what `choices.rt` takes for one, but for the launchers' own folders. The panel that names the keys lets clicks through and never
  becomes the key window. `tests/processes/quit.sh`.
- **Quit ends the whole program** (`quit.rt`). A program can be several processes, and its window a helper's, as Steam's is. The windows are asked
  to close; once none is left, the first process of the program is told that the session ends, and what still runs after 20 seconds is ended,
  the first process before its helpers, since it would start those anew. `tests/processes/together.sh`.
- **Shared memory of programs that were force quit** goes from the temporary folder by itself (`host/leftovers.c`): a program's start looks for it,
  once an hour at most, and takes away what no process has open. `tests/processes/leftovers.sh`.

### Copying and choosing files

- `CopyFileEx`, `CopyFile2` and `MoveFileWithProgress` call the program's function for each MB, which can cancel or stop the copy.
  A move within a volume is one step and has nothing to tell. A copy that was stopped starts anew (COPY_FILE_RESTARTABLE).
- The file dialogs show the program's kinds of files below the Mac's panel, and tell which was chosen; an `IFileDialog` also shows
  the controls that the program adds, and its own labels (`host/panel.m`, `runtime/src/panel.rt`).
- `IFileDialogEvents` hears of what the user did once the panel is done: OnTypeChange, OnSelectionChange, the controls' events, and
  OnFileOk, which can refuse and so bring the panel back. A button of the program's closes the panel for the time of its event.
- A dialog has an `IOleWindow` with a hidden window of the owner's while it is shown. WPF asks for it before it takes the chosen name.
- Not there: hook procedures and templates of `GetOpenFileName`, and the events of folders, of files in use and of replacing.
- `tests/gui/panels.cpp`.

### Windows of several processes

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="../assets/docs/shared-window-dark.svg">
  <img src="../assets/docs/shared-window-light.svg" width="100%" alt="One window, two processes. Process A has the Mac's window. Process B draws a page or a game into it. The picture goes from B to A; keys, mouse and messages from A to B. Both processes map three things in the session's folder: the table of windows, with place, style, class, title and owner, where a window's handle is its place; rings of messages, one for each process with windows; and surfaces, where GDI draws into shared memory and each frame of an engine is copied into an IOSurface.">
</picture>

The processes of a container's session see each other's windows (`runtime/src/foreign.rt`). A table in the session folder
has each window's place, style, class, title and owner, and a window's handle is its place there, so it means the same window
in every process, 64-bit or 32-bit. Messages and changes go into a ring that each process with windows has, and a host
thread takes them out. A process that has no window has neither. One that dies loses its windows, and who waited for its
answer goes on.

- For another process's window: the questions about places, state, class, title, parents, styles and properties; EnumWindows
  and FindWindow; moving, showing, enabling, activating and reparenting; PostMessage and SendMessage in all its forms.
  WM_COPYDATA and the text messages take their data along. Two processes that send to each other don't block.
  DestroyWindow and a new window procedure are refused with ERROR_ACCESS_DENIED.
- SetParent works both ways, and CreateWindowEx takes another process's window as the parent.
- GDI: the window's surface is memory that both processes map, and its own process shows it.
- Graphics bridges: each frame is copied into an IOSurface and handed to the process that has the Mac's window
  (`host/remote.m`). QuartzCore's CARemoteLayerServer and CARemoteLayerClient would do without the copy, but macOS 27.4 didn't
  show their layers in our tests.
- The mouse and the keyboard go to the process of the window that they are for.
- Registered messages, clipboard formats and global atoms have the same numbers in all processes.

`tests/narrow/both.sh windows` has two processes of the same width and of both; `tests/graphics/foreign.sh` has Direct3D 11 in
another process's window, looks at its picture, and clicks and types in it.

> [!NOTE]
> **Not there**: messages other than those above that carry pointers go over as plain numbers; UpdateLayeredWindow for another
> process's window; HDR brightness, full screen and the occluded state for a swap chain in another process's window, whose scale
> is taken as 2; shared input state after AttachThreadInput.

### Which program is in front

A program that isn't in front comes there as it shows a window, as it always did, and with `SetForegroundWindow`. A notice doesn't bring it
there, which is a window with both `WS_EX_TOPMOST` and `WS_EX_TOOLWINDOW`: neither `ShowWindow` nor `SetFocus` in it does. Windows lets no
program behind another one take the front, and Steam counts on that with its notifications, which took the keyboard from the game. A
window with `WS_EX_NOACTIVATE` is never active as it is shown, and doesn't bring its program to the front either (`tests/gui/notice.c`).

### Hooks and what programs watch

- `SetWindowsHookEx` for a thread or all of them: messages sent, answered, taken from the queue and passed to dialogs and menus, the
  mouse and the keyboard, WH_CBT's creation, destruction, activation, focus, sizes and system commands, the shell's hooks, an idle
  foreground, and the low-level hooks. A hook for creation can change the new window's place or refuse it, as programs made with MFC do. Code: `runtime/src/hooks.rt`.
- `SetWinEventHook` tells of windows that appear, move, are minimised, change their name and go, of the focus and the foreground,
  and of what a program tells itself with `NotifyWinEvent` (`runtime/src/winevents.rt`), also of the session's other processes. This
  is how Chromium learns that another window covers its own, and Steam's pages stop painting behind a game.
- `GetQueueStatus` and `MsgWaitForMultipleObjects` tell the kinds of messages apart: a wait for keys isn't ended by the mouse.
- Hooks and events are those of the own process. Not there: WH_DEBUG and the journal hooks, HCBT_MOVESIZE and HCBT_QS, and the flag
  that marks input as made by a program. A low-level hook runs in the thread that takes the input.
- `tests/gui/hooks.c`.

### Rich edit controls

`riched32.dll` (class `RICHEDIT`), `riched20.dll` (`RichEdit20A`, `RichEdit20W`) and `msftedit.dll` (`RICHEDIT50W`) are Mast's own, in
64 and 32 bits: `rich.rt` has the messages, `richdoc.rt` the text with its formats and undo, `richview.rt` the lines and the drawing,
`richrtf.rt` the RTF reader and writer, and `richcom.rt` IRichEditOle, ITextDocument, ITextRange and ITextSelection. The licence pages of
Ubisoft Connect's and Notepad++'s installers show, scroll and select.

> [!NOTE]
> **Not there**: `CreateTextServices`; ITextFont, ITextPara, stories, and Open, Save, MoveWhile and MoveUntil of the text object model;
> pictures in RTF, and embedded objects in what is written; activating an embedded object, and undo while there is one; justified
> lines, tabs that center or align to the right, and drawn table borders; input of East Asian text in place, and code page
> 1361, whose characters show as U+FFFD; drag and drop of text; the program's own word-break procedure, which is kept and not
> called.

`tests/narrow/both.sh rich` tests the messages, streams and objects in both widths, and `tests/gui/rich.c` the picture.

### Consoles of programs

`CreatePseudoConsole` is a pseudo-terminal of the Mac (`pseudo.rt`). The program on it has a real terminal, with its size, colors and
Control-C, and two threads carry the bytes between it and the pipes. `AllocConsole` succeeds for a program with windows, but nothing shows
the console unless the program was started from a terminal. `tests/processes/pseudo.c`.

### Printing

Programs print through GDI as on Windows, with the printers of the Mac and its own print and page panels.

- A page is drawn as a picture at the printer's resolution, at most 300 dots per inch, and the document goes to the Mac's print
  system as a PDF. Its text can't be searched or copied.
- `EnumPrinters`, `DeviceCapabilities`, `DEVMODE` with paper, direction, copies, colour and both sides, forms, `PrintDlg`,
  `PrintDlgEx` and `PageSetupDlg`.
- **What isn't there:** the abort procedure isn't called, hooks and templates of the dialogs are ignored since the panels are the
  Mac's, jobs that wait in the Mac's queue aren't listed, and memory contexts report the screen's abilities.

`MAST_PRINT` names a folder for tests: a made-up printer is there then, and what is printed lands in that folder.
`MAST_PRINT_ANSWER` is what the print panel gives, as `copies=2;from=1;to=3;paper=9;landscape=1`, or empty for Cancel.
Code: `runtime/src/printing.rt`, `host/print.m`.

---

## 12. System services

### Secure connections

Schannel (`sspi.rt`, `host/tls.c`) is on GnuTLS, which the framework brings, as Apple's Secure Transport ends at TLS 1.2. TLS
1.0 to 1.3; a program gets 1.3 when it uses `SCH_CREDENTIALS` or asks for it. Certificates are still judged by the Mac's own
trust. Certificates of the program's own, with their keys, come from its stores, for a client and for a server
(`AcceptSecurityContext`). `tests/system/security.sh` has both versions against OpenSSL's server and client, in both widths.

Programs with a TLS of their own take the roots from the store `ROOT`, which has the Mac's. If macOS gives none, they come from
`/System/Library/Keychains/SystemRootCertificates.keychain`, a line in the log says so, and an empty list is never kept.

> [!NOTE]
> **Not there**: DTLS,
> renegotiation and resumed sessions.

### HTTP and FTP

`bridges/net` has WinHTTP and WinINet on one client of its own. It speaks HTTP/1.1 and, if the program enables it, HTTP/2
(`http2.cpp`, `hpack.cpp`), which ALPN chooses: to a request a stream is a connection like any other,
and has its place on the connection from the moment that it is chosen. WebSockets are WinHTTP's
(`socket.cpp`). Logins are Basic, Digest, NTLM and Negotiate (`ntlm.cpp`), only with names and passwords that the program
gives; Negotiate is NTLM, as there is no Kerberos. FTP is WinINet's (`ftp.cpp`); its data connections are always opened from this
side. `tests/net/run.sh` has all of it against servers that it starts on localhost, in both widths, and the specifications' own
examples of NTLMv2 and HPACK.

If a program asks WinHTTP whether a server's certificate was revoked, Mast asks as it does for crypt32's chains (`host/issuers.h`): the
authority's list first, then the Mac. The Mac alone knows no such lists, and many authorities have nothing else now.

> [!NOTE]
> **Not there**: HTTP/3, FTPS, automatic chunking, WinINet's WebSocket functions, which have no public
> documentation, and a cache.

urlmon's downloads (`urls.rt`: `URLDownloadToFile`, `URLDownloadToCacheFile`, `URLOpenBlockingStream`) go through WinINet and tell the
program's callback how far they are. `FindMimeFromData` looks at the bytes. `CreateUri` and `IUri` take addresses apart and put them into their usual form
(`bridges/services/uri.cpp`). `IUriBuilder`, zones and monikers of URLs aren't there. `tests/urls`.
wldap32's functions are there and say that no server answers.

### Services

Four of Windows' services that programs reach through COM, in one bridge, `bridges/services`. No process of Mast's stays when a
program ends, so each lives in the processes that use it, and what they share is in files of the container.

**BITS** (`bits.cpp`, `bitsjobs.mm`): BackgroundCopyManager 1.0 to 10.x with IBackgroundCopyJob to Job4, files, errors,
enumerators and callbacks. Downloads by HTTP and HTTPS go through NSURLSession into a hidden file beside the target, which Complete
renames, and go on with a byte range where they stopped. Jobs are in `C:\ProgramData\Microsoft\Network\Downloader`, and
any process of the container sees them. Foreground jobs run at once, others one after another. Nothing is transferred while
no program that uses BITS runs; the next one goes on. A server that doesn't tell the length is an error, as on Windows.
Passwords are only in memory.

> [!NOTE]
> **Not there**: uploads (`E_NOTIMPL`), client certificates, peers, and files by SMB.

**Task Scheduler** (`tasks.cpp`, `schedule.cpp`, `mstask.cpp`, `schtasks.cpp`): the 2.0 interfaces, also for scripts, and the
XML form, whose files are in `C:\Windows\System32\Tasks`. Tasks run by CreateProcess, with their time limit, arguments and
rules for several instances. Time, daily, weekly, monthly and registration triggers fire while a process that uses the Task
Scheduler runs. Logon, boot, idle, event and session triggers are kept and never fire. A run that was missed is made up
only with `StartWhenAvailable`. The conditions of idleness, battery and network, random delays, restarts after a failure,
priorities and the deletion of expired tasks are kept and not followed. COM handlers, mail and messages don't run. `schtasks.exe`
creates, changes, queries, runs, ends and deletes tasks. The 1.0 interface sees the same tasks, not `.job` files, and has no
AddWorkItem, EditWorkItem or Load.

**WMI** (`wbem.cpp`, `wql.cpp`, `wmidata.cpp`, `wbemdisp.cpp`): queries, enumerations and objects by path, also asynchronous,
for the classes that games and launchers ask for: the system, its processors, memory, graphics, disks, networks, sound,
services and processes, of which Win32_Process can Create and Terminate. The values come from Mast's own functions, so they agree with
what a program finds without WMI, and serial numbers are the container's, not the Mac's. `MSFT_PhysicalDisk` in
`root\Microsoft\Windows\Storage` says that the disk is an SSD. AntiVirusProduct, Win32_Battery and
Win32_QuickFixEngineering are empty. `winmgmts:` and SWbemLocator work for scripts, by name only. A process's command line is told
only to itself.

> [!NOTE]
> **Not there**: ASSOCIATORS OF and REFERENCES OF, events, and writing.

**Speech** (`voice.cpp`, `voices.mm`, `tokens.cpp`, `streams.cpp`): SAPI 5's SpVoice for programs and for scripts, with the
Mac's voices as tokens in `HKLM\SOFTWARE\Microsoft\Speech\Voices`. Those keys are each process's own and are made when a
program first opens them or uses SAPI. Personal voices are left out, as they are of the Mac's user, and so are novelties and
Eloquence. Speech goes to streams, wave files or the sound device, with SAPI's markup and SSML, rate, volume, pauses, skips,
and events for words, sentences, bookmarks and voices. Engines that a program brings work too, and the Mac's can be called by
themselves. Nothing sends phonemes or visemes.

> [!NOTE]
> **Not there**: recognition, which answers as Windows without a recognizer, lexicons,
> phoneme converters, and sound files within SSML. Priorities are only kept.

System.Speech of .NET finds the voices and writes a wave with them in both widths.

`tests/services/run.sh` tests all of it in both widths with `BITS=both`: results, not only codes. BITS has a server on the Mac's
own loopback; speech is measured, and nothing is heard. The part `layout` compares each interface with mingw-w64's headers. Speech
through real speakers hasn't been listened to.

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="../assets/docs/runtimes-dark.svg">
  <img src="../assets/docs/runtimes-light.svg" width="100%" alt="What runs which kind of program. x86 programs of 64 and 32 bits: Mast's translator, part of Mast. ARM64: the processor itself, nothing is translated. .NET Framework: Mono, part of Mast. .NET 5 or later: Microsoft's runtime, which the program brings or its installer does. Visual C++: Mast's C runtime, or an installed one. A page of WebView2: Microsoft's Edge engine, by its own installer.">
</picture>

### .NET Framework

.NET Framework programs run on Wine Mono, built from the head of its repository by `third_party/wine-mono/build.sh` with FNA, FAudio,
FNA3D, MojoShader, SDL 3, Windows Forms, WPF, monoDX and System.Speech. `mscoree.dll` (`clr.rt`) is Mast's own, written from the pages
about hosting and Mono's embedding interface, and gives programs and installers the CLR. Its TLS is BoringSSL's, which
trusts what is in the Root store. `tests/dotnet/run.sh` has a sample for each
part, in x64 and x86, and all sixteen pass: console, P/Invoke and COM, Windows Forms, WPF, speech to a wave, FNA with a picture and sound, FNA's
video and media, and monoDX. monoDX's Direct3D device isn't written yet by its own project, so the sample ends before it.
Assemblies with native code in them (C++/CLI) aren't there, nor the tools of `C:\Windows\Microsoft.NET\Framework`. No .NET program from
outside was tried.

### .NET 5 and later

Microsoft's own runtime does the work, as on Windows: the installers of .NET 10 for x64 and x86 run through without a window, and programs
use what they put there. Tried are a test of the core library with 19 checks, a window of Windows Forms and one of WPF, each in both
widths. A program that brings its runtime along needs no installer. Mast doesn't fetch a runtime that a program lacks.

What these programs needed is of use to others too:

| Part | What it is |
| --- | --- |
| Handlers that jump away | .NET's vectored handler leaves by loading registers, and tells Windows nothing. Callbacks go on working after it, however often |
| `RtlVirtualUnwind` | Says where each register was kept, from which the handler takes them back |
| Reserved sections | Pages of a view of a `SEC_RESERVE` section can be committed one by one |
| Time zones | All 142 of Windows', with their names and the rules of each year, from Unicode's CLDR and the Mac's own zones. The Mac's zone is the program's |
| `WM_PRINT` | Draws the frame, the client area and the controls in it into any device context |

### Windows Runtime classes

`RoGetActivationFactory` finds 40 classes that are Windows' own, in `wintypes.dll`, for ARM64, x86-64 and 32-bit programs. Games and engines ask
for them and do without where they aren't there. **For every other class the answer is as before, `REGDB_E_CLASSNOTREG`**. In a 32-bit
program a method takes its arguments off the stack itself, so `winthin.rt` has the shape of each.

| Namespace | Classes | What to know |
| --- | --- | --- |
| `Windows.Gaming.Input` | `Gamepad`, `RawGameController`, `UINavigationController` | The controllers that XInput has, up to four. Those that are there already are announced to a new handler, later ones within a tenth of a second. The motors in the triggers keep their value and don't turn |
| | `ArcadeStick`, `FlightStick`, `RacingWheel` | Empty lists. Such devices are there for DirectInput and HID |
| `Windows.Data.Xml.Dom` | `XmlDocument` | With its nodes, on the same trees as MSXML. Not from or to files, addresses and buffers |
| `Windows.Devices.Enumeration` | `DeviceAccessInformation` | Says that a program may use a device. Whether the Mac allows the microphone shows when it is opened |
| `Windows.Foundation` | `PropertyValue`, `Uri`, `WwwFormUrlDecoder`, `Deferral`, `MemoryBuffer` | A box gives only the type that it is of: no conversions |
| `Windows.Foundation.Collections` | `PropertySet`, `ValueSet`, `StringMap` | With events, views and iterators, which keep what was there when they were made |
| `Windows.Foundation.Metadata` | `ApiInformation` | Says of a class or a member whether it is in this table. A contract, which is a whole version of Windows, never is |
| `Windows.Globalization` | `Language`, `ApplicationLanguages` | The override of the language lasts as long as the process |
| `Windows.Graphics.Capture` | `GraphicsCaptureSession` | Only `IsSupported`: no |
| `Windows.Media.Devices` | `MediaDevice` | The default devices, with the names that `ActivateAudioInterfaceAsync` takes, and the events of their change |
| `Windows.Networking` | `HostName`, `NetworkInformation` | One profile, the way to the internet, without limits of cost. No usage, proxies or endpoint pairs |
| `Windows.Security` | `KeyCredentialManager`, `UserConsentVerifier` | Only the question whether they are there: no |
| | `EasClientDeviceInformation` | What the registry has of the machine |
| `Windows.Storage.Streams` | `Buffer`, `DataReader`, `DataWriter`, `InMemoryRandomAccessStream` | All in memory. A reader or a writer over a stream of the program's own making is refused |
| `Windows.System` | `DispatcherQueue`, `DispatcherQueueController` | With timers, deferrals and an end in the documented order, on the program's thread or one of its own. `CreateDispatcherQueueController` is in `coremessaging.dll` |
| | `AnalyticsInfo`, `GlobalizationPreferences` | `Windows.Desktop`, and the version that every other function gives |
| `Windows.UI.Notifications` | `ToastNotificationManager`, `ToastNotification` | Mac notifications with the document's texts, in silence if it says so. `Activated` has the document's `launch` text. See below |
| `Windows.UI.ViewManagement` | `UISettings`, `AccessibilitySettings` | The colours of a light theme. They don't change while a program runs |
| | `UIViewSettings`, `InputPane` | For a window's handle: mouse mode, and a keyboard on the screen that is never there |

An operation such as `StoreAsync` has ended when the program gets it, and calls the program's handler at once.

**Left out:**

- `SystemMediaTransportControls`, which would need the Mac's Now Playing.
- Of notifications: pictures, buttons, inputs, progress and a time to show them at. The Mac doesn't say that a person put one away, so each
  that goes by itself is `TimedOut`, after ten seconds. A click after that isn't told, and doesn't start a program that has ended.
- Files, devices, `HttpClient`, media, composition and XAML.

The identifiers, the order of the methods and their types are from the metadata that Microsoft publishes, `tests/winrt` has them again, and
what the methods do is from its documentation. `tests/winrt/run.sh` tests every class, `tests/arm/suites.sh winrt` with ARM64 programs.
No game was tried with them yet.

### WebView2

Microsoft's small installer fetches the runtime from its servers and sets it up, 1.5 GB, with nobody at the screen. The engine inside
starts and ends by itself in a test without a window. Forza Horizon 5 brings version 91 in its own folder, and shows the sign-in to Xbox in it.

- That version shows what it draws without the GPU through DirectComposition, which Mast doesn't have, and goes on as if it were seen: the window stayed
  black. `resources/registry.txt` has the switch against that where Microsoft's page says that every WebView2 looks for more of them.
- Microsoft's update servers end at a root certificate of its own, which every Windows trusts and the Mac doesn't have. In Mast, web
  connections accept the ones of 2010 and 2011. The server's name, dates and signatures are checked as before.
- The updater looks at the command lines of its other processes. A program can read those of any process of its container, whoever
  started it.

### Libraries and fonts that come along

`third_party/build.sh` builds FFmpeg, GStreamer, SDL 2 and 3, GnuTLS, libusb and what these need from pinned sources, for arm64 only,
into `Libraries/Bundled`; `third_party/check.sh` tests them. FFmpeg is the LGPL build. The fonts are free ones whose characters are as wide
as those of Segoe UI, Arial, Times New Roman, Courier New, Calibri, Cambria and Consolas, so that dialogs fit.
[third_party_licensing.md](../third_party_licensing.md) says what each is, and its licence.

### Locale and keyboard

A program's user has the Mac's region, language and keyboard layout. `runtime/src/locale.rt` has the table of locales: numbers,
names, abbreviations and code pages for 178, and 125 countries. `host/locale.m` answers for all else about a locale from the
Mac's Unicode data. en-US is told by the runtime itself, as before.

- **The user's locale** is the region set on the Mac, or the main locale of its language if Windows has none for it. The
  user's languages are the Mac's preferred ones, at most four. Dates, times, numbers, currencies, calendars' names, the
  thread's locale, countries, the installer's `UserLanguageID`, the languages for web pages and the date controls go by them.
- **Resources** are looked for in the thread's language, which is the process's or the user's first one if it has set none, then
  in its neutral one, then in English, then in any. The user's further languages aren't tried.
- **The registry.** `HKCU\Control Panel\International` has the user's locale once a process opens the key. That is in the process
  alone and never in the container, whose hive says en-US. A value that a program has set stays and is what it reads, but
  it changes no answer of GetLocaleInfo.
- **The system's locale stays en-US**, with code pages 1252 and 437, whatever the user's is: `GetACP`, the `...A` functions and
  what is in `C:\Windows` go by it. So a program without Unicode shows no Japanese on a Japanese Mac.
- **Capitals** follow Turkish only with `LCMAP_LINGUISTIC_CASING`, as on Windows.

> [!NOTE]
> **What isn't there**: the C runtime's `setlocale` and OLE Automation's texts stay English. Only the Gregorian calendar is told, also for
> Arabic and Thai, and digits are Europe's. Formats that the person has changed on the Mac, such as the 24-hour clock, aren't
> read, nor is a change of region while a program runs. `SetLocaleInfo` fails.

The Mac's data and Windows' differ in places. Where the common ones are known the host has Windows' own, in its table `WINDOWS`. Others
show the Mac's: German and French have AM and PM where Windows has nothing, some short names of months and days have a dot or
other letters, French has a narrow space between thousands, and some names of languages and countries are worded otherwise.
Arabic (Saudi Arabia) has the Gregorian d/M/yyyy, not Windows' Um al-Qura calendar.

**The keyboard.** The host asks the Mac which layout is in use, again when it changes, and what each key types on it.

- **Layouts.** The common ones have their Windows number and handle, and Windows' virtual keys: on a French keyboard the key at the
  US keyboard's Q is `VK_A`, with the scan code of that place. Another layout gets the handle of its language, and its virtual keys
  follow from what the keys type. `GetKeyboardLayoutList` has those that are enabled on the Mac.
- **A change** of layout gives the active window `WM_INPUTLANGCHANGE`, without the request before it that a program could refuse.
- **Characters.** ToUnicode, ToAscii, VkKeyScan, MapVirtualKey and GetKeyNameText go by the layout. Dead keys wait for the next key:
  -1 and then one character, or two if they don't combine; windows get `WM_DEADCHAR`.
- **AltGr** is the right Option key, on layouts other than the US one: Control and Alt to a program. The left Option is Alt.
  What is behind AltGr is what the Mac's layout has behind Option, not what is printed on a PC's keyboard: @ is AltGr+L in
  German, not AltGr+Q.
- Scan codes don't change with the layout, so games that move by them, DirectInput and raw input are as before.

The US layout is as before: Option stays Alt on both sides. Input methods, such as for Japanese, type as before, but the program is
told the layout below them. `LoadKeyboardLayout` and `ActivateKeyboardLayout` find layouts that the Mac has enabled and never change
the Mac's. The names of keys such as Enter stay English.

For tests, `MAST_LOCALE=de-DE`, `MAST_LANGUAGE=de` and `MAST_KEYBOARD=com.apple.keylayout.French` stand for the Mac's settings. The last two
take several with commas between them. A run with `MAST_INPUT_SCRIPT` has the US layout if it isn't told another, and its step
`layout` goes on to the next. The suites expect en-US: on a Mac with another region, set all three as `tests/locale/run.sh` does.
`tests/locale`, in both widths.

---

## 13. Installers

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="../assets/docs/installer-dark.svg">
  <img src="../assets/docs/installer-light.svg" width="100%" alt="From a setup to an installed program. A .msi is run by msiexec.exe, Mast's own, with tables, dialogs, custom actions, cabinets, services and rollback. A .exe with .msi inside runs itself and then msiexec, and the signatures of Microsoft's packages are checked. An .inf is run by rundll32 and setupapi, with file queues, registry and services. A .NET one by Mono through mscoree.dll, with the assembly cache. When Steam starts a game it runs the game's redistributables first; all end with 0, and the game starts.">
</picture>

### Windows Installer

`msi.dll` and `msiexec.exe` are Mast's own, in 64 and 32 bits (`runtime/src/msi*.rt`). `mast run X.msi`, a double click and
`ShellExecute` lead to `msiexec /i`; `/x`, `/qn`, `/qb`, `/passive`, `/l*v` and properties work as the pages say.

| File | What it has |
| --- | --- |
| `msi_file.rt`, `msi_db.rt`, `msi_sql.rt`, `msi_summary.rt` | The compound file, tables, streams, SQL and the summary |
| `msi_run.rt`, `msi_format.rt`, `msi_search.rt` | Sessions: properties, folders, conditions, features, costs, searches, sequences |
| `msi_script.rt`, `msi_service.rt`, `cab.rt` | What changes the machine, with its rollback; services; cabinets (MSZIP, LZX, stored) |
| `msi_custom.rt`, `msi_far.rt`, `msi_vbs.rt` | Custom actions: DLLs of both widths, programs, properties, folders and VBScript |
| `msi_ui.rt` | The packages' dialogs, with user32's windows, and the small progress window |
| `msi_product.rt`, `msi_main.rt` | Installed products, and msiexec itself |

Names in cabinets, archives and packages can't lead out of the folder that they are unpacked to: such a package isn't installed.
One installation at a time changes a container, by the mutex `Global\_MSIExecute`: another gets 1618, and a process that dies
gives it back. The folders that a person chose are kept with the product, for its repair and removal. An upgrade that fails leaves
the old version as it was, where the package removes that one inside of the installation.

`cabinet.dll` has FDI and FCI (`fci.rt`; stored and MSZIP, sets of several cabinets), `rstrtmgr.dll` answers that nothing is in the way, and `icacls.exe` and `taskkill.exe` are there because
installers start them.

Microsoft doesn't document how a package's file holds tables and names. `msi_db.rt` tells what looking at two packages showed.

The Epic Games Launcher installs from its MSI, silently and with its dialogs. It updates itself, also with its own service,
and shows "Sign in to Epic Games". A person has signed in and started a game from it. The MSI packages in the Visual C++ 2013 and 2022 redistributables
install too, with files equal to those in their cabinets.

Not there or open:

- Custom actions in .NET run by Mono, through `mscoree.dll`'s hosting interface, and so do .NET programs that a package starts.
  Only small ones of the tests' own were tried. The installer of Epic Online Services, whose actions are in .NET, ended with
  1603 before there was a CLR, and hasn't been tried again.
- An MSI package's Win32 assemblies go where their files go, without the policy files of Windows' store.
- JScript actions, patches (.msp), transforms (.mst), administrative installs with dialogs, and billboards. A transform that isn't
  there ends the installation with 1624; one that is there isn't applied, and the log says so. A feature tree is a list whose lines
  switch with a double click.
- Nothing restarts Windows: a package that asks for a restart in its middle goes on without one, and msiexec ends with 3010.
- After the launcher's service restarts it, its main process ended at once in one of about five runs. Why isn't known. It
  worked when started again.

`tests/msi/run.sh` writes small packages itself and checks functions, install, repair, upgrade, removal, rollback, custom
actions, cabinets and dialogs, in both widths. In a script of `MAST_INPUT_SCRIPT`, `window ^TITLE` waits until the frontmost
window has the title.

### Small DLLs that programs name

A program doesn't start when a DLL among its imports is missing, even if it would never call it. `tests/everyday/run.sh` checks these in both widths.

| DLL | What it does |
| --- | --- |
| `xmllite.dll` | The XML reader and both writers, written for this (`xmllite.rt`, `xmlwriter.rt`): namespaces, entities with limits, UTF-8, UTF-16 and code pages, streams that have nothing yet (`E_PENDING`). Its nodes are compared with those of Expat. Parameter entities inside of a declaration and the content of `<!ELEMENT>` aren't looked at |
| `snmpapi.dll` | Object identifiers, values and lists of SNMP (`snmp.rt`) |
| `icmp.dll`, `security.dll`, `sechost.dll`, `olepro32.dll`, `coml2.dll` | Nothing of their own: they pass on to `iphlpapi`, `secur32`, `advapi32`, `oleaut32` and `ole32` |
| `amsi.dll` | Says "not detected", as there is no scanner against malware |
| `fltlib.dll`, `virtdisk.dll`, `wofutil.dll`, `ksuser.dll`, `newdev.dll` | Say that there is no such filter, disk, overlay or device. No driver of Windows runs in Mast. `FilterGetDosName` finds a volume's letter |
| `rtutils.dll`, `davclnt.dll`, `dhcpcsvc6.dll` | Tracing that is off, a WebDAV client without connections, and DHCP options that the Mac doesn't tell (`everyday.rt`) |
| `atl.dll` | ActiveX controls in a program's windows (`atl.rt`): the window class `AtlAxWin`, `AtlAxCreateControl` and the rest of them, with a host that has the interfaces of a container and the ambient properties; connection points, interfaces for other threads, sizes in 1/100 mm. What only ATL's headers describe isn't there, above all `AtlModuleInit` and its like, so a component that was built against `atl.dll` doesn't run |
| `dcomp.dll` | DirectComposition's first version (`dcomp.rt`), where Mullion draws: [below](#directcomposition) |
| `mlang.dll` | Code pages, the names of languages, conversions with a state, the fonts and scripts of a text, breaks of lines, and guesses at a text's code page (`mlang.rt`). Of the Asian code pages it converts 932, 936, 949 and 950 and describes the others |
| `mlang.dll` | Code pages, the names of languages, conversions with a state, the fonts and scripts of a text, breaks of lines, and guesses at a text's code page (`mlang.rt`). The Asian code pages are described and not converted |
| `mscms.dll` | The color management of the Windows Color System (`mscms.rt`): profiles and transforms, each profile taken for sRGB, and bitmaps of 8 bits per channel of RGB moved between layouts. Adobe AIR's runtime needs it |
| `httpapi.dll` | An HTTP server for programs (`httpapi.rt`), inside of the program's process: both versions of the interface, URL groups, request queues, bodies in parts. No HTTPS, and no port that is shared by processes |
| `websocket.dll` | The frames of WebSocket for a client and a server, which the program carries itself (`websocket.rt`) |
| `mferror.dll` | The texts of Media Foundation's errors, in words of Mast's own (`signatures/mferror.messages`) |
| `sfc_os.dll`, `softpub.dll`, `mssip32.dll` | They pass on to `sfc`, `wintrust` and `crypt32` |

### The C runtimes of the nineties

| DLL | Whose |
| --- | --- |
| `crtdll.dll` | Windows NT 3's, and programs' of the first compilers for Windows 95 |
| `msvcrt20.dll` | Visual C++ 2's |
| `msvcrt40.dll` | Visual C++ 4's |

Only 32-bit programs have them, as on Windows. Each export is a forward to `msvcrt.dll`, functions and data (`pass32` in
`signatures/narrow-old`), so a program has one C runtime with one heap and one set of files, whichever of them it and its DLLs name.
`msvcrt.dll` got what it lacked for them: `_loaddll`, `_getsystime`, `_cabs`, `_abnormal_termination` and others, x86's `_safe_fdiv` and
its like, and the classes `exception`, `bad_cast`, `bad_typeid` and `__non_rtti_object` outside of `std`, with types of their own.
`tests/oldcrt/run.sh` has a program for each of the three that starts with it as its only C runtime.

`_fpieee_flt` doesn't call its handler, and `_atoldbl` has a `double`'s precision. No program from that time was tried.

### The C++ streams before the standard

`msvcirt.dll` has the classes of `<iostream.h>`: `ios`, `istream`, `ostream`, `filebuf`, `strstream` and the like, with `cin`, `cout`, `cerr` and
`clog`. `msvcrt20.dll` and `msvcrt40.dll` pass their names on to it. The classes are functions of the runtime (`streams.rt`), and the compiler's
names are forwards to these (`signatures/msvcirt.sig`). Files, memory and numbers are those of `msvcrt.dll`.

Programs have such objects in their own memory and derive classes from them, so what counts is more than what the functions return: where the
members are, the order of the virtual functions, who calls which, and what the compiler passes for a virtual base. Microsoft's reference says
nothing of that. `tests/streams/streams.cpp` is a program of Microsoft's ABI that looks into its own objects, and `expected.txt` is what it says with
Microsoft's `msvcirt.dll` 6.0, which was run and never looked into. `tests/streams/run.sh` compares Mast's with that in both widths and
through all three DLLs, and `MSVCIRT=/path/to/msvcirt.dll` makes `expected.txt` anew.

> **What differs from Microsoft's**, all on purpose: a number isn't refused because an earlier call left `ERANGE` in `errno`. After an exponent
> without digits, the character that goes back is the one that was read. Real numbers of 1e15 and more are written in fixed notation too, where
> Microsoft's writes nothing or beyond its buffer. A null text or buffer is written as nothing. A `strstreambuf` that is asked to go beyond its
> end grows. The 64-bit DLL has no reference: it is compared with the 32-bit one's results. No program from that time was tried.

### Redistributables

Steam runs a game's redistributables before the game. When one fails, the game says it is starting and then doesn't. These run
through without a question, with exit code 0, in both widths where they have both:

| Setup | What it needed |
| --- | --- |
| Visual C++ 2005 and 2012 | Nothing more |
| Visual C++ 2008 | `AccessCheck` by the token's own groups; its DLLs lie in `C:\Windows\WinSxS`. The C runtime there comes before Mast's `msvcr90.dll`, as its C++ library and MFC count on it. **A game that only has bare copies beside its program** gets those: Mast puts them into its container's `WinSxS`, as this setup would. Beside the program they end it with "R6034" |
| Visual C++ 2010, 2013, and Steam's `installscript` for 2015 to 2022 | Signatures of cabinets and packages, with Microsoft's roots built in |
| DirectX (June 2010): 20 versions of d3dx9, and d3dx10, d3dx11, d3dcompiler, XInput, XAudio, XACT, Managed DirectX | INF files, `fusion.dll`, `regsvr32.exe`, and room at 4 GB for `infinst.exe` |
| DirectX's web setup, `dxwebsetup.exe`, which downloads the same from Microsoft, in 25 s | `inseng.dll`, the install engine of Internet Explorer's time, which downloads what a `.cif` file names. Its interfaces have no page: `inseng.rt` says how they were found. `PSM_PRESSBUTTON` for a disabled button, 64-bit DLLs of Mast's in System32 for a 32-bit setup, and `C:\Windows\assembly\GAC` for assemblies of .NET 1 |
| XNA Framework 4.0 and PhysX 9.14 | The `MsiAssembly` table |
| PhysX 9.26, by NVIDIA's own installer | Classes and drivers in setupapi, which has none to install; a 32-bit answer of `SendMessageTimeout` in 32 bits; what it puts on the `Path` in the registry is in the environment of programs that start later |

| File | What it has |
| --- | --- |
| `inf.rt`, `infrun.rt`, `advpack.rt` | INF files: reading, file queues, registry, services, `rundll32 advpack.dll,LaunchINFSection` |
| `fusion.rt` | The .NET assembly cache in `C:\Windows\assembly`. Mono finds what is in it through `MONO_GAC_PREFIX`, after its own assemblies |
| `shellapi.rt` | `explorer.exe`, in `C:\Windows`: a folder, or a file with `/select,`, is shown in Finder, and what else it is given opens as with ShellExecute |
| `tools.rt`, `filetools.rt`, `regtools.rt` | `regsvr32`, `rundll32`, `reg`, `regedit`, `sc`, `net`, `netsh`, `timeout`, `choice`, `ping`, `tasklist`, `whoami`, `hostname`, `dxdiag /t`, `chcp`, `where`, `xcopy`, `attrib`, `find`, `findstr` |

Mast's own DLLs stay in front of installed ones of the same name, so a setup can't put Microsoft's XInput or XAudio in their
place. What Mast doesn't have, such as d3dx9, is the installed one. The Visual C++ runtimes and the [older shader compilers](#the-older-versions)
are the exceptions: an installed one is the one that runs, with its own code. Every DLL that the setups of 2008 to 2022, DirectX, XNA and PhysX install was loaded in
both widths, and starts.

What the small programs say and end with was written from Microsoft's pages, and from memory where those are silent. `net` and
`netsh` take their commands and change nothing.

> [!NOTE]
> **Not there**: OpenAL and PhysX for download, as neither is Microsoft's; cabinets that span several files in the INF engine, `BitReg`, `Ini2Reg`, `ProfileItems` and `LogConfig`, and references
> to assemblies in the cache. Drivers aren't installed: setupapi refuses what would.

`tests/setups/run.sh` checks all of this in both widths with files of its own.

### From an installer to a Mac app

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="../assets/docs/installer-app-dark.svg">
  <img src="../assets/docs/installer-app-light.svg" width="100%" alt="Setup.exe is opened from Finder by Mast.app, in a new container. A shortcut that it puts in the Start menu or on the desktop becomes a Mac app in ~/Applications/Mast with the program's icon. Started, it runs in the same container. Moved to the Trash, it asks whether to uninstall.">
</picture>

How apps come, follow their program and go is in [Starting programs](launching.md).

### Launchers

Steam, Ubisoft Connect, Battle.net, Epic Games and Rockstar Games install; [which sign in and start games](games.md#launchers) is on the page of games. What
they needed, and what else gains from it:

- **Programs that change the system's code in their process.** `WriteProcessMemory` lifts the protection of code that may be
  run and read, as Windows' does for debuggers. `FindResourceExW` and `LoadResource` go through ntdll's `LdrFindResource_U` and
  `LdrAccessResource` once a program has put its own code there: packed programs keep their resources so.
  `tests/narrow/patched.c`.
- **Programs with DLLs inside themselves.** Once a program has put its own code before `NtQueryAttributesFile`, `NtOpenFile`,
  `NtCreateSection` or `NtMapViewOfSection`, the loader finds and maps DLLs through these, `NtClose` and `NtUnmapViewOfSection`, and takes what
  they map as the module. Mast's own DLLs don't go that way. An export may lead to the program's code outside its DLL. `patched.rt`,
  `tests/dlls/inside.c`.
- **`ReservedForOle` in the thread's block.** Chromium reads a thread's COM apartment there without a call, and stops itself
  if a thread of its pool isn't in the multithreaded one.
- `RtlGetDeviceFamilyInfoEnum`, `LoadString` in kernelbase, `dbgcore.dll`, `SHGetPropertyStoreFromParsingName`, the 32-bit
  times of the C runtime's private set, the window stations' and desktops' security, and secondary logon among the services.
- **Fibers in callbacks of the system**, `tests/narrow/fibers.c`.
- GDI+ reads a picture from the start of a stream that stands at its end.
- **Sharing modes and locks** (`opens.rt`): a table that the processes of a session share has who opened which file, how, and
  which ranges are locked. The entries of a process that was killed go when they would stand in another's way. A read or write
  looks there only if the file's part of the table has locks at all.
- **Writes that end later** (`later.rt`): with `FILE_FLAG_OVERLAPPED` and an event, WriteFile gives `ERROR_IO_PENDING` and a
  thread of the host writes. Rockstar's launcher counts on it: without it, it updates itself again and again.
  `tests/processes`, `writes`.
- **MSXML 3 and 6** (`xml.rt`, `xmldom.rt`, `xpath.rt`, `xmlnames.rt`): documents and XPath, with which the Visual C++ setups read
  their own description, also by the methods' names, as scripts call them. A document's own entities are put in, with a limit on how much they may grow; those that have tags or
  come from files aren't. No XSL transformations, schemas, SAX or XMLHTTP. `tests/ole/xml.cpp`.
- **One %TEMP%** for all programs of a container. So what an installer unpacks is there for the
  program it starts. `tests/processes`, `temporary`.
- `SECURITY_ATTRIBUTES` whose length is 0, and CreateFile2's. `tests/processes`, `inherited`.
- **The web browser control** (`webview.rt`, `host/web.m`): the page that launchers, agreements and sign-ins have in a window of their own, drawn
  by the Mac's WebKit, which is loaded with the first one. It navigates, tells its events and shows what the program writes into its document.
  Partial: the page's elements aren't there as objects, a page's scripts don't reach the program, cookies end with the program, and it shows
  nothing in a window that another process has inside of its own. `tests/webview/run.sh`.
- **Objects between processes** (`remote.rt`, `running.rt`, `proxy.rt`, `ndr.rt`): the running object table is one for all programs of a
  container, and an entry goes with its process. An object's interfaces are marshalled for another process with the proxies and stubs of the
  program's own DLL, which the registry or a manifest names, also one that is only inside the program. Calls run on the thread of the
  object's apartment, an apartment that waits for an answer goes on serving, and 64-bit and 32-bit programs call each other. Partial: `IDispatch`,
  `IStream` and what else Windows has proxies of its own for aren't marshalled between processes, message filters aren't asked, and an
  `IErrorInfo` stays in its process. `tests/ole/remote.cpp`.
- **The Network List Manager** (`netlist.rt`): one network, connected as the Mac is. `tests/ole/network.cpp`.
- **The machine** (`machine.rt`): SMBIOS tables by GetSystemFirmwareTable and NtQuerySystemInformation, and the registry's
  keys of the processors and the BIOS. They name MetalSharp and Mast. `MachineGuid` is random, one for each container.
- **The disk** (`disk.rt`): `\\.\PhysicalDrive0` and `\\.\C:` open for questions, and `DeviceIoControl` answers those about
  storage, geometry, partitions and names. Its serial number is made from the container's own number. Nothing of the Mac's
  hardware is told but the disk's size. Sectors can't be read or written.
- **Companions**: `dinput8.dll` brings `hid.dll` and `setupapi.dll` with it, and that `cfgmgr32.dll`, since programs look for
  functions among the DLLs that are loaded already.
- The PEB's pointer to the loader's lock, `UiaRaiseChangesEvent`, and Direct2D's first five functions by number.

---

## 14. Bridges and engines

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="../assets/docs/graphics-dark.svg">
  <img src="../assets/docs/graphics-light.svg" width="100%" alt="Which engine draws what. Direct3D 9 to 12 go to Mullion, whose shaders become AIR, Metal's own code. VKD3D / DXVK / D7VK draws Direct3D 3 to 12, by SPIR-V and Metal's language. Vulkan goes to MetalVulkan, OpenGL to WineMetalGL, OpenCL to MetalCL. All end in Metal. If an engine can't start, the next one with the same DLL is tried. MAST_BRIDGES=DXVK chooses VKD3D / DXVK / D7VK, which by itself draws Direct3D 3 to 8. D3DMetal is for Direct3D 11 and 12 with a person's own copy of Apple's toolkit. All of them show an NVIDIA GeForce RTX 4080, so games offer DLSS, which runs on MetalFX.">
</picture>

A bridge is a native library that implements DLLs of Windows. `include/mbi.h` is the interface: a bridge describes the
types of its functions and COM methods, and Mast makes the calls between the program's convention and the Mac's, in both
directions, on the program's threads and the Mac's. `host/bridge.c`, `host/bridge-ui.m` and `runtime/src/bridge.rt`
implement it. A bridge that can't start is passed over, and the next one with the same DLL is tried.

| Bridge | DLLs | Where its source is |
| --- | --- | --- |
| Mullion | d3d9, d3d10, d3d10_1, d3d10core, d3d11, d3d12, dxgi, and NVIDIA's nvapi64 and nvngx | `src/mullion` |
| MetalVulkan | vulkan-1, and NVIDIA's nvngx for Vulkan | `src/metalvulkan` |
| VKD3D / DXVK / D7VK | d3d8, d3d9, d3d10, d3d10_1, d3d10core, d3d11, d3d12, dxgi, and Direct3D 3 to 7, on MetalVulkan | `src/metalvulkan` |
| WineMetalGL | opengl32, glu32 | `src/winemetalgl` |
| MetalCL | OpenCL | `src/metalcl` |
| D3DMetal | d3d11, d3d12, dxgi, with a person's own copy of Apple's Game Porting Toolkit 4, or 3 in the build for Rosetta 2 | `src/d3dmetal-native` |
| audio | mmdevapi, xaudio2_0 and 2_2 to 2_9, xapofx, x3daudio, dsound, winmm | `bridges/audio` |
| input | xinput, dinput, dinput8, hid, setupapi, cfgmgr32 | `bridges/input` |
| net | wininet, winhttp | `bridges/net` |
| drawing | dwrite, d2d1, windowscodecs | `bridges/drawing` |
| gdiplus | gdiplus | `bridges/gdiplus` |
| services | qmgrprxy, taskschd, mstask, wbemprox, wbemdisp, sapi | `bridges/services` |
| media | mfcore, mf, mfreadwrite, mfplay, mfmediaengine, the decoders' DLLs, quartz, qedit, devenum, evr | `bridges/media` |

The five engines in `src/` are checkouts of the engines' own repositories, the ones that MetalSharp-Wine has as
submodules, on a local branch that adds Mast's bridge. A change of an engine is made once and both take it:
`tools/engines.sh status` compares them, `update` merges, `collect` gathers the built bridges for the package. Those
repositories are public, so nothing of Mast's is ever pushed to them.

Nothing of Apple's toolkit is in Mast or its repository. Without a person's own copy the D3DMetal bridge steps aside.

Mullion comes first for Direct3D 9 to 12, and VKD3D / DXVK / D7VK by itself only for Direct3D 8 and older; `MAST_BRIDGES=DXVK` chooses it for the others.
Direct3D 12 on MetalVulkan is VKD3D-Proton, chosen the same way; its shaders go through Apple's Metal Shader Converter.
A `D3D12Core.dll` is beside `d3d12.dll` on both, with the version of the Agility SDK that a game looks for before it uses its own.
A game may put functions of its own into an object's table, as Streamline does; calls go through them from both sides (`tests/graphics/hooks.sh`).
On Mullion, devices and processes share textures and fences by handle or name, also Direct3D 11 with 12, and wait for each other by keyed
mutexes. Heaps and buffers of Direct3D 12 aren't shared (`tests/graphics/share.cpp`).
All of them show an NVIDIA GeForce RTX 4080 with driver 999.99, and DLSS Super Resolution runs on MetalFX: Direct3D 11 and 12
in Mullion, D3DMetal and DXVK's bridge, and Vulkan in MetalVulkan. Test programs of our own prove it, which compare the enlarged
picture with the true one. Subnautica 2 runs with it, and with frame generation on Mullion and MetalVulkan. Ray reconstruction isn't tested.
Deadlock uses NVIDIA's Reflex but doesn't offer DLSS yet.

#### DirectComposition

A program can show a swap chain without giving it a window: `CreateSwapChainForComposition` makes it, and `dcomp.dll` puts it into a window as part
of a tree of visuals. Each such swap chain of Mullion's draws in a layer of its own, which `mbi.h`'s `composition_surface` gives. At `Commit`,
`runtime/src/dcomp.rt` writes the window's tree as a list (`host/compose.h`), and `host/bridge-ui.m` makes Core Animation's layers of it.

| There is | There isn't |
| --- | --- |
| `DCompositionCreateDevice`, targets above and below a window's children, and trees of visuals | `DCompositionCreateDevice2` and `3`: Chromium's programs, Steam and WebView2 among them, ask by those, and draw in their windows when they are refused |
| Offsets, transforms in two dimensions and groups of them, rectangles as clips, opacity | Anything in three dimensions, and a clip whose corners differ: all have the first one's radius |
| Swap chains of Direct3D 11 and 12, and surfaces that a program draws in with Direct3D 11 | Virtual surfaces, surfaces of windows and handles, and Direct2D's device contexts from `BeginDraw` |
| Animations, whose last value is there at once | The movement up to it |

With VKD3D / DXVK / D7VK and D3DMetal, which have no such layers, `DCompositionCreateDevice` gives E_NOTIMPL, and programs that can draw in their
windows do. The tree that belongs below a window's children is above what GDI draws in them, as they share the window's picture.
`tests/graphics/compose.sh` looks at the colors of the window, in 64-bit and 32-bit programs.

### Sound

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="../assets/docs/sound-video-controllers-dark.svg">
  <img src="../assets/docs/sound-video-controllers-light.svg" width="100%" alt="Sound, video and controllers. Sound: WASAPI, XAudio2, DirectSound, wave and MIDI functions go to one audio engine with a period of 10 ms, heard 32 ms after it is written, and from there to Core Audio. Video: Media Foundation and DirectShow use FFmpeg to read files, VideoToolbox decodes H.264 and HEVC where it can, and picture and sound go to a window or texture and to the audio engine. Controllers, up to four pads: Game Controller, SDL 3 for those that it leaves out, and IOKit for other devices feed XInput, DirectInput, raw input and hid.dll.">
</picture>

One Core Audio engine serves WASAPI, and XAudio2, DirectSound and winmm's wave functions play through it. The engine holds its
lock while it calls a client, so nobody may open or drop a stream with a lock that the client takes: `waveOutReset` did, and
could stop a program for ever (`tests/audio/run.sh resets`).
`tests/audio/run.sh` plays into a device that writes a file, whose tone is measured. It also gives the Mac's real output three
seconds of silence. There the period is 10 ms, the program's buffer 22 ms, and what is written is heard 32 ms later:
within the target of one device buffer beyond what the program asked for. The clock was right to 0.002 %, and no period ran dry.

- **Another output**: sound on the default device moves along when that is another one, and one on a device that the program chose waits
  for its return. WASAPI's own clients hear AUDCLNT_E_DEVICE_INVALIDATED and open anew, unless they were made by
  `ActivateAudioInterfaceAsync` with the class's name. `tests/audio/run.sh routes` lets pretended devices come and go.
- **The way behind an endpoint** (`IDeviceTopology`, `topology.cpp`): an adapter with two connectors, without parts for volume or mute.
- **Spatial sound** (`ISpatialAudioClient`): the static objects, one for each of up to nine speakers that stand still, are mixed into the device's
  channels. There are no dynamic objects, as on a PC with no spatial format chosen; programs then use the bed. `tests/audio/run.sh spatial`.
- **XAudio 2.0 and 2.2 to 2.7** are COM classes, each version with its own interface, volume meter and reverb.
- **DirectSound's effects** (`dseffects.cpp`): gargle, chorus, flanger, echo, distortion, compressor, parametric equalizer, and
  the I3DL2 and Waves reverbs, by `SetFX` and `GetObjectInPath`, with the documented ranges and presets. How each one sounds in
  detail isn't documented, so it won't be the same to the sample. `DirectSoundFullDuplexCreate` plays and records by one object.
- **MIDI input** (`midiin.cpp`) is Core MIDI's, and off: `midiInGetNumDevs` gives 0 until `MAST_MIDI` is `all` or the name of one of
  the Mac's sources. Short and long messages, and `midiConnect`.
- **MCI** (`mci.cpp`): waveaudio plays, records, cuts and saves; sequencer has its tempo, song pointers and SMPTE times; mpegvideo
  has its sound; cdaudio is a drive without a disc. Commands work as text and as messages, with `notify` and `wait`.

`tests/audio/run.sh` also measures what each effect does to a tone, and has a MIDI source of its own, made for the test.

> [!NOTE]
> **Not there**: xWMA and XMA in XAudio2, which fail as an unsupported format; XAudio 2.1, whose class ids aren't known; X3DAudio 1.0 to
> 1.2; the debug classes of XAudio 2.0 to 2.6; the effects of DirectSoundCapture (echo cancellation and noise suppression) and the
> DirectX media objects of dsdmo.dll; MCI's video and CD playing; the system's sounds by name in `PlaySound`.

### Video

`bridges/media` plays video and sound through Media Foundation and DirectShow, in 64-bit and 32-bit programs. It reads files
and decodes them with FFmpeg, from the framework's `Libraries/Bundled`; H.264 and HEVC go through VideoToolbox, and through
FFmpeg's own decoders where that can't. The sound goes through the audio bridge, as a program's own would. mfplat.dll stays in the
runtime, with its attributes, types, samples and queues, and hands what plays files on to the bridge's mfcore.dll.

What is there:

- **Source reader** from a URL, a byte stream or a source, synchronous and with a callback: the file's own types, and PCM, float,
  NV12, YUY2, RGB32 and ARGB32, with seeking, duration, the choice of streams and flush. A stream's decoder, as `GetServiceForStream`
  gives it, tells its types and settings only; the reader decodes.
- **Around it**: files and streams as byte streams, the source resolver, work queues and timers, the arithmetic of picture formats,
  and transforms that programs find by `MFTEnumEx`, `MFTEnum2` or by class: decoders of H.264, HEVC, AAC, MP3 and others, the color converter
  and the resampler. `MFCreateVideoSampleAllocatorEx` gives pools of samples, in system memory or as Direct3D 11 textures.
- **Sink writer**: MP4 files with H.264, HEVC and AAC from uncompressed pictures and PCM, through macOS's encoders, into a file or a
  byte stream. Compressed samples passed through, media sinks of the program's own and encoding parameters are absent.
- **Playing**: the media session with topologies, the EVR and the sound renderer, the sample grabber sink, sinks of the
  program's own, `IMFMediaEngine` with frames into Direct3D 11 textures, and MFPlay.
- **DirectShow**: the filter graph with `RenderFile` and filters that a program adds or connects itself, also of its own;
  control, events, seeking, rate, volume; the Video Renderer, VMR-7, VMR-9 and EVR in a window of theirs, in one that the program
  gives them, or windowless; the sample grabber and the null renderer; the device enumerator; and
  the capture graph builder, which joins filters but has no cameras.
- **DXCore** (`bridges/media/dxcore.cpp`): the adapters of the program's DXGI, with the same numbers. Generic machine learning and
  notifications of the memory's budget aren't claimed.

What isn't:

- WMV, WMA, VC-1 and ASF fail as on a Windows without the decoder. AC-3 isn't in this build of FFmpeg.
- Samples are in system memory, also for a reader that was given a D3D manager. Pictures reach windows by GDI.
- The session plays one source at a time and passes over a program's own transforms in a topology. `MFTRegister` holds for the
  process only. The sequencer, the aggregate source and capture are absent, and so are the media
  engine's effects, and its pictures into anything but a Direct3D 11 texture or a window.
- DirectShow's graph decodes with one filter that reads files itself, so a splitter or decoder of the program's can't take its place;
  filters that are only registered aren't used. VMR's renderless mode and its mixer with several streams, `IDispatch` calls from
  scripts, frame numbers as a time format, compressors and cameras are absent.
- No game or program that plays video has been tried yet.

`tests/media/run.sh` makes its clips itself and compares what comes out with what went in: the colors that say which picture it
is, tones by frequency and level, times, and seeking; pixels of windows; and the tone that the sound device was given. It passes
in both widths (`BITS=32`). The clips are H.264, HEVC, AAC, MP3, WAV and uncompressed AVI: other formats that FFmpeg reads are
untested. `layout.py` compares the interfaces and GUIDs with the compiler's headers.

### Controllers

Game Controller feeds XInput, with rumble and battery. DirectInput, raw input and hid.dll report the same devices, and
other HID devices come through IOKit with their own report descriptors. Raw mouse movement isn't accelerated. A program
that has the mouse for itself through DirectInput gets no messages of it. `tests/input/run.sh` uses pads and devices
that a file describes. Of real ones, a person has played with an Xbox One controller on a cable.

Controllers that Game Controller leaves out come through SDL 3's own drivers (`bridges/input/sdl.cpp`): Steam Controllers,
Xbox 360 controllers with a cable, which need libusb as macOS has no driver for them, and 8BitDo's in all of their modes. They
take places among the same four pads. Steam itself keeps the Steam Controller as a HID device, and works with it that way. The
`controllers` part of `tests/input` has SDL's virtual joysticks with their numbers, so SDL's drivers for the real ones aren't
tested by it. Two processes can have the same HID device open.

The Mac gives what needs libusb, Microsoft's controllers with a cable among it, to one process alone. So Mast's programs take turns
with those (`bridges/input/turn.cpp`): a program that begins to look for controllers gets them, then the one in front, and a launcher
in the background closes them for its game. All of the user's programs share one file for that, in whatever container they are. The
`turns` part of `tests/input` has two programs that want one controller; no real one with a cable was tried.

DirectInput's force feedback (`force.cpp`) on controllers is on their two motors: constant forces, ramps, periodic waves and
samples, with envelopes, gains, delays, repeats and trigger buttons. Slow waves go to the heavy motor and quick ones to the light
one. A motor has no direction and can't resist, so directions don't matter, and springs, dampers, inertia and friction aren't
among the effects.

Wheels and sticks play the effects themselves if they follow the USB Implementers' Forum's Device Class Definition for Physical Interface
Devices 1.0 (`wheel.cpp`). Their report descriptor says which effects they have and how each number is given. A device gives every effect a
place, is told its parameters, and starts and stops it. Mast sends only what changed, and of a level that a game sets in each frame the newest,
so that a game never waits for the wheel. Buttons that start an effect are watched by Mast. A wheel that wants its memory managed by the
computer, and a program's own samples, have no forces. The `wheels` part of `tests/input` has such a device
from a file, and compares each byte that it is sent. No real one was tried.

Logitech's wheels have protocols of their own (`logitech.cpp`), from Logitech's Force Feedback Protocol V1.6:

- **Classic** (G25, G27, G29, Driving Force): four places for forces, without time or envelopes. Mast adds up constant forces, ramps and waves 250 times
  a second and plays the sum in the first place, but sends only what differs. Springs, dampers and friction are in the other three. A fourth waits for a place.
- **HID++** (G920, G923 for Xbox): the wheel is asked for its feature 8123 as a program first looks for force feedback, and plays the effects itself.
  A wheel that doesn't answer has none. The gain that the person set is put back at the end.
- A wheel that shows itself as an older model, by its version number, or that waits for a PlayStation, is told to show what it is, once in each process. The
  first look for devices waits up to 4 s for it to come back. The G920's Xbox mode is no HID device, so it isn't switched.

When a program ends, whatever wheel it had is told to stop, as a wheel keeps the last force. One that crashes can't do that. SDL's own driver for these
wheels is switched off. The `logitech` and `left` parts of `tests/input` have them from files.

A mod's DLL that asks for `dinput8_real.dll`, or for another of the [names that mods take](launching.md#reshade-and-other-mod-loaders) with
`_real` after it, gets Mast's own if there is no such file: the setup of Torqer gives Windows' DLL that name.

Action maps (`actions.cpp`) match a genre's semantics to a pad, the keyboard and the mouse. The `forces` and
`actions` parts of `tests/input` read what the motors were told from a file.

> [!NOTE]
> **Not there**: forces on wheels with a protocol of another maker's than Logitech's; effects in files and `ConfigureDevices`' dialog in DirectInput;
> HidP's scan codes; installing drivers through setupapi.

### Shaders

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="../assets/docs/shader-compiler-dark.svg">
  <img src="../assets/docs/shader-compiler-light.svg" width="100%" alt="How Mast compiles a shader. The text, HLSL with its macros and includes, becomes a tree of names, types and functions. A walk goes through the entry point with functions put in place. A cleaning step leaves out and joins, and gives registers. Then the bytecode and its parts are written: for shader models 1.1 to 3 the bytecode of Direct3D 9 with its table of constants, for 4 to 5.1 DXBC for every stage. It was checked by giving the same source to Microsoft's compiler and to this one, and running what both made with the same inputs.">
</picture>

`d3dcompiler_47.dll` is Mast's own. All 29 functions are there, with Windows' ordinals. The compiler has a section of its own below; the rest is this:

| File | What it has |
| --- | --- |
| `dxbc.rt` | The container that shaders are in: its parts, its checksum, a writer |
| `d3dreflect.rt` | `ID3D11ShaderReflection` and `ID3D12ShaderReflection`, with their buffers, variables and types |
| `d3ddis.rt` | Disassembly of models 4 to 5.1, of the Direct3D 9 code in shaders of level 9, and of Direct3D 9's own bytecode 1.0 to 3.0, with all flags (colors, numbers, places, hexadecimal, default values) |
| `d3dold.rt` | What the older versions have of their own, see [below](#the-older-versions) |
| `d3dcompiler.rt` | The functions: blobs, parts, signatures, stripping, files, regions, and what is around compiling: arguments, macros, `#include` through the program's `ID3DInclude` or from files |

The forms and texts were learned from outside: small shaders, and ones made token by token, were given to Microsoft's DLL, and
what it said was compared with what Mast says. For 140 compiled shaders of all stages, models 2.0 to 5.1, reflection answers every
method as Microsoft's does, and the parts, signatures and stripped shaders are the same bytes. So is the disassembly, but for
three things:

- A shader compiled for debugging has its source lines and variables in Microsoft's text. Mast leaves them out, as
  `D3D_DISASM_DISABLE_DEBUG_INFO` does.
- The tables of classes, instances and interface slots aren't written.
- A number that lies halfway between two texts, such as 0.0078125, is rounded away from zero, as Windows' `msvcrt.dll` is remembered to (not measured). Mast's
  own `printf` rounds to even.

A shader that carries no name of its compiler is said to be disassembled by Mast. Of tokens that no compiler writes, some are
written otherwise, and where Microsoft's DLL crashes, Mast returns an error.

> [!NOTE]
> **Not there**, with `E_NOTIMPL`: `D3DAssemble`, `D3DCreateLinker`, `D3DCreateFunctionLinkingGraph`, and disassembly of effects and
> traces. Libraries can't be loaded or reflected.

`tests/shaders/run.sh` makes ten shaders token by token, without a compiler, and compares all of this in both widths with
`shaders.txt`.

#### The compiler

It takes HLSL for shader models 1.1 (vertices) and 2.0 to 5.1 and every stage, and writes DXBC, or Direct3D 9's bytecode with its
table of constants for models below 4.

| File | What it does |
| --- | --- |
| `hlsl_pre.rt` | The preprocessor, and `D3DPreprocess`'s text |
| `hlsl_tree.rt`, `hlsl_parse.rt` | Names, types and the program as records |
| `hlsl_eval.rt`, `hlsl_calls.rt`, `hlsl_entry.rt` | Goes through the entry point once, with functions put in place and loops unrolled where that is asked for or needed, and writes down what it does: `hlsl_code.rt` |
| `hlsl_pass.rt` | Leaves out what nothing needs, joins what can be joined, and gives registers |
| `hlsl_sm4.rt`, `hlsl_parts.rt` | Models 4 and 5: the instructions, and the parts around them (`RDEF`, `ISGN`, `OSGN`, `PCSG`, `STAT`) |
| `hlsl_old.rt`, `hlsl_sm3.rt` | Models 1.1 to 3: what the old hardware's instructions make of it, and the bytecode |

It was measured against Microsoft's compiler from outside: the same source to both, and what both made run by a program that
executes shader code, with the same inputs. Of about 440 samples written for one feature each, and of about 1,300 random shaders,
the results are the same but for these:

- Sines and cosines of models below 4 are a little more exact than Microsoft's, whose polynomial is off by up to some millionths.
- What Microsoft's gets wrong isn't copied: `continue` in a real loop of model 3 counts twice there, and an integer division below
  model 4 isn't rounded. Nor is how it computes some constants while it compiles: `asfloat` of a small whole number is 0 there.
- An array that is indexed out of its range gives other values. HLSL leaves them undefined.

The code isn't the same as Microsoft's, instruction for instruction, and neither is its length. `tests/shaders/run.sh` also draws:
35 small programs in every model from 2.0 to 5.0 through Mullion, in both widths, each pixel compared with the same sum in C++; and
vertices that go through a geometry shader and through tessellation, and a compute shader.

What it doesn't do, each with an error rather than wrong code:

- Effects (`fx_…`, `tx_…`) and libraries (`lib_…`), interfaces and classes, `noise`, and `ProcessIsolineTessFactors`.
- A relatively indexed array of more than 256 registers in models below 4.
- A `vs_2_0` loop that ends early and is too long to be unrolled, or one whose unrolled code needs more than the 12 registers that
  model has. Microsoft's finds room for some more of these.

And without an error:

- `min16float` and the like are computed at full precision, which the language allows.
- `…_level_9_x` gives a shader for level 10 and up. Its extra part for Direct3D 9 hardware is left out.
- The `Sample` forms with a clamp or a status ignore the clamp, and every texel counts as there.
- `/Zi` adds no debug information.
- Fewer warnings are given than by Microsoft's, and a message gives the place of the word that is wrong, where Microsoft's
  sometimes gives the whole expression's.

A copy of `d3dcompiler_47.dll` that a program has beside itself is used instead of this one, as on Windows. If that copy can't run, Mast's
does after all, and a line in the log says so: Microsoft's of 2024 and later need `__CxxFrameHandler4` of the C runtime, whose data has no
public description. A person who has chosen the program's copy alone gets the error instead.

#### The older versions

`D3DCompiler_33.dll` to `D3DCompiler_43.dll` aren't part of Windows: Microsoft's DirectX End-User Runtime brings them. Many games
load one of them and don't install it, so Mast has all eleven, in both widths. They are the same compiler, with what each version has
of its own:

| Version | What is its own |
| --- | --- |
| 33 to 39 | Other names: `D3DCompileFromMemory`, `D3DPreprocessFromMemory`, `D3DReflectCode`, `D3DDisassembleCode`, `D3DDisassembleEffect`, `D3DGetCodeDebugInfo`. No shader model 5. The reflection is `ID3D10ShaderReflection` and `ID3D10ShaderReflection1`, whose structures are shorter |
| 40 to 43 | Today's names. The reflection is `ID3D11ShaderReflection` with the identifiers it had then: one for 40 to 42 and one for 43. A parameter has no least precision, and in version 40 a variable has no textures and samplers |

The ordinals are Microsoft's, which differ between the widths in two functions of versions 40 to 43. Which copy a program gets:

1. one that it has beside itself;
2. one that is installed, in its container or among the shared add-ons;
3. Mast's own.

So the installed ones come before Mast's, which is otherwise so for the Visual C++ runtimes only. The reason is effects (`fx_2_0` to
`fx_5_0`): Microsoft's compile them, and Mast's doesn't. If a program asks Mast's for one, the log says to install the DirectX runtime,
and the app offers a game's own DirectX installer to a program that loads one of these DLLs and names such a target.

`tests/shaders/older.cpp` asks every version the same, and `older.txt` has what Microsoft's own answered. Some differences stay:
Mast's tell a constant's value in every version, where Microsoft's do from 43 on; `D3DGetDebugInfo` fails without debug information, as
in 43; and version 40's compiler counts what is no array as no elements, as in 41, where Microsoft's counts one.

### Bridges in 32-bit programs

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="../assets/docs/narrow-objects-dark.svg">
  <img src="../assets/docs/narrow-objects-light.svg" width="100%" alt="Two stand-ins for objects between program and bridge. A proxy, when the program calls a native object: the program has a 32-bit pointer to 16 bytes below 4 GB with a table of 32-bit stubs, and the native object's method is looked up at each call. A face, when native code calls an object of the program's: the bridge has a 64-bit pointer to a table of 64-bit thunks, one for all interfaces, and the program's object's table is read at each call. There is one stand-in for each address, so comparing pointers works as on Windows.">
</picture>

A bridge is one arm64 library for both kinds of process. `bridge.conf` says with `narrow yes`, or `narrow` and names of
DLLs, that 32-bit programs can use it; without such a line it is skipped for them. All conversion is in C on the host's
side, driven by the types that `mbi.h` has for every function and method: `host/bridge-structures.c` has the layouts of
structures, `host/bridge-narrow.c` the calls. The runtime takes no part but to give memory and to run the guest.

**Images.** The bridge's DLL is a PE32 image whose exports are the stubs above. Their numbers have bit 30, as in a 64-bit
process, so `host/dispatch.s` sends them to `mast_native`, which hands them on to `mast_native_narrow`. `ret n` follows from
the types. Names have no decoration: those of the system's DLLs have none.

**Arguments.** One slot for each letter, two for `l`, `L` and `d`, a structure by value rounded up to 4 bytes. New letters say
what `L` and `p` can't: `z Z` for LPARAM and SIZE_T, `k` for handles, `S W` for text, `{in:NAME*2}` for structures and arrays,
of interfaces too, `_` for __cdecl. Results go to EAX, EDX:EAX or ST(0).

**Structures.** `mbi_structure` describes them in the format of `signatures/structures`, with kinds for what bridges have:
objects, functions, chains (Vulkan's `pNext`). The host works out both layouts when one is first used and compares the
64-bit size with the bridge's `sizeof`, so a wrong description is found at once. Copies for a call are on the native stack.
A structure with the same layout in both processes is passed as it is.

**Objects.** Two kinds of stand-ins, both without a state of their own:

- A *proxy* is what the program gets for a native object: 16 bytes below 4 GB with a 32-bit vtable of stubs, one vtable for
  each interface. A stub's number says the interface and the method; the function is read from the object's vtable at each
  call.
- A *face* is what native code gets for an object of the program's: its 64-bit vtable is one table of thunks for all
  interfaces, in `host/native.s`, whose number is the method's. The program's vtable is read at each call.

There is one proxy for each native address, whatever interfaces it is asked for, since programs compare pointers of base and
derived interfaces: `GetTexture` gives an IDirect3DBaseTexture9 that must equal the IDirect3DTexture9. When the same address
is given as an interface that has more methods, and the same ones first, the proxy's vtable becomes that one's; if the two
have nothing to do with each other, the address belongs to a new object, and the vtable becomes the new one's. So
QueryInterface keeps identity because the native one does, and nothing has to know when an object dies: a proxy that is left
over is right again for the next object at the address. They are never freed, since D3D11 has objects that live on
after the program's last Release. The cost is 16 bytes for each address that ever held an object. Faces are the same the
other way around, and a face that comes back to the program is its own object again.

**Memory.** Native memory that the program gets a pointer to is mapped a second time below 4 GB, with `mach_vm_remap`. That
works for memory of malloc and of Metal, the GPU's writes are seen, and it takes some 5 µs once. This is better than to ask
every bridge for memory below 4 GB from the start, which `allocate` still gives. A window is found again by the address, and is
right only if the kernel's object behind that address is still the same: the window itself keeps the object, so its number
can't be another's. Windows whose memory is gone from its first place are taken away when new ones are made. Bridges use
`low` with a size to map no more than a program needs, as address space is scarce. A pointer that is left as it is in a
result or a structure gets a window of its region, of 16 MB at most.

**Handles.** Those of Windows fit into 32 bits. An address of the bridge's own that the program only keeps gets a token, as
the runtime's handles do: 12 above a multiple of 16 from 0x5000000C on, which is no address of an object and no handle.

**Calls into the program.** `mast_run_guest` with a frame of 32-bit slots by the types. An address that the program can't
reach is copied to its stack if a description or `q`, `S` or `W` says how large it is, and else gets a window. The program's
functions that native code calls directly are found by the fault, as in a 64-bit process.

### What a bridge has to add

`include/mbi.h` has the exact words, `include/mbi.hpp` the same for C++, and `tests/bridge/echo.m` with `narrow.c` an example of
each. 64-bit programs notice nothing of all this.

1. **`narrow yes`** in `bridge.conf`, last, when the rest is done, or `narrow d3d9.dll …` for some of the DLLs. 32-bit programs
   know NVAPI as `nvapi.dll`: that is one more `dll` line and one more module with the same functions.
2. **Numbers of a pointer's size.** SIZE_T, UINT_PTR and Vulkan's size_t are `Z`, LPARAM and LONG_PTR `z`. An `L` left there
   takes two slots of the stack, and every argument after it is wrong. With mbi.hpp, `size_t` and `intptr_t` do it by
   themselves. Numbers of 64 bits in both, such as GPU addresses, VkDeviceSize and Vulkan's non-dispatchable handles, stay
   `L`: they are never `p` or `k`.
3. **Handles.** HANDLE, HWND and the bridge's own opaque pointers (VkDevice, cl_mem, GpImage *) are `k`. As a `p`, an address
   of the bridge's would become a window of its memory.
4. **Structures** with a pointer, an object, a handle or a SIZE_T in them get an `mbi_structure`, and the functions
   `{in:NAME}`, `{out:NAME}` or `{io:NAME}` in place of `p`; `out` only where the function reads nothing of it. Structures that are
   reached through them need one too. One of numbers only stays `p`, with 64-bit numbers too, since Windows aligns them to 8
   in both. A description whose size isn't `sizeof` isn't used, and Mast says so on stderr. Generate them where the bridge
   generates its tables; Vulkan's come from vk.xml, with `chain` for `pNext` and the value of `sType` as the tag.
5. **Arrays** of objects, pointers or handles, such as `ID3D11Buffer *const *`: `{in:ID3D11Buffer*2}`, and
   `{out:ID3D11Buffer*2}` where the function gives objects. As `p` they would be read as 64-bit pointers.
6. **By value.** A structure with a SIZE_T, such as D3D12_CPU_DESCRIPTOR_HANDLE, is `{by:NAME}`. Its value has to fit into 32
   bits, so a bridge that makes them from addresses needs numbers of its own when `host->narrow` is set. A method that gives a
   structure by a hidden pointer takes that as `{out:NAME}`.
7. **Memory for the program**, from Map, Lock, vkMapMemory and GetBuffer: `host->low(at, size)` maps just that much below 4 GB.
   Without it, a pointer in an `{out:…}` structure or a `p` result is mapped too, with up to 16 MB around it. A pointer that the
   program gives back, as to clEnqueueUnmapMemObject, is the low one: compare it with what `low` gave. Each such pointer
   costs about 1 µs, for Mast asks the kernel whether the memory is still the same, so a bridge whose program maps
   thousands of times a frame should have the buffers' memory from `allocate`, which is below 4 GB from the start.
8. **`_`** before the types of __cdecl functions: X3DAudio, CreateFX of XAPOFX, NVAPI and NGX. Everything else is __stdcall. The
   types of callbacks say it too.
9. **Callbacks** need types: `c` with a text in `refs`, or `call:TYPES` in a structure. Without them a function of the program's
   gets eight slots of 32 bits, which is right for few. Such a text has no `refs`, so it names its interfaces:
   `{by:IThing}` for an `O`, `{out:IThing}` for an `o`. A plain `O` there gives the program an object with only IUnknown's
   three methods, and its next call crashes; Mast warns of it. mbi.hpp does this by itself.
10. **By hand**, where no type can say it: the stream of CreatePipelineState, CheckFeatureSupport, GetPrivateData with an
    interface, a `void *` whose meaning a flag gives. Test `host->narrow` and use `structures_from_program`,
    `object_for_program`, `handle_for_program` and their counterparts.
11. **Between bridges.** What `program_export` gives is the program's 32-bit stub. A bridge that uses another one loads its
    library with dlopen and calls it natively.

The host has these functions only if its `size` covers them: `host->size > offsetof(mbi_host, narrow)`.

---

## 15. On the Mac

### What is in the package

```text
mast.framework/Versions/A/
  mast                       the framework's C API
  Headers/                   mast.h, and mbi.h and mbi.hpp for bridges
  Libraries/libmast.dylib    translator, runtime and Windows API
  Libraries/Bundled/         FFmpeg, GStreamer, GnuTLS, SDL, libusb
  Helpers/mast-host.app      one for each Windows process
  Helpers/mast-host-game.app the same, for games
  Helpers/mast-host-own.app  both again, for games with a graphics runtime of
  Helpers/mast-host-own-game.app   the person's own
  Helpers/mast-stub          the program in generated Mac apps
  Helpers/mast               the command
  Bridges/                   13 bridges, a folder each
  Resources/system/          C:\Windows, with stub DLLs and Mono
  Resources/system.hive      the first registry
  Resources/signatures.db    what mast check reads
  Resources/Fonts, Licenses
Mast.app                     beside it: what Finder opens .exe and .msi files with
```

### What it keeps on a Mac

| Folder | What | May be deleted |
| --- | --- | --- |
| `~/Library/Application Support/Mast/Containers` | What programs wrote | Yes: the program starts afresh |
| `~/Library/Caches/Mast` | Translated code, at most 1 GB, and shaders | Yes: made again |
| `~/Applications/Mast` | Mac apps of installed programs | Yes |

No daemon is installed. While an app was made for a program that a person started or a launcher installed, launchd has a job, `framework.mast.apps`, which
starts Mast.app for a moment when that program's folder changes; macOS lists it under Login Items. See [Starting programs](launching.md#when-apps-go-and-stay-away).

### For other apps: the C API

`mast_launch(path, NULL, NULL, &process)` is a complete call. Any Mac app can make it, from C, Objective-C or Swift, and needs
no entitlement for it.

| Functions | For |
| --- | --- |
| `mast_launch`, `mast_wait`, `mast_wait_async`, `mast_terminate`, `mast_process_stdio`, `mast_release` | Running a program |
| `mast_inspect`, `mast_check`, `mast_report_free`, `mast_signer`, `mast_is_addon`, `mast_program_icon` | Looking at one before |
| `mast_lacks`, `mast_lacks_free`, `mast_lacks_answer`, `mast_lack_install`, `mast_lack_fetch`, `mast_addon_name` | [What a game lacks](launching.md#a-game-that-brings-its-own-installers), and has an installer for or [can get one](launching.md#a-game-that-brings-none) |
| `mast_app_add`, `mast_apps_update` | [Mac apps](launching.md) for programs and games |
| `mast_container_for`, `_open`, `_list`, `_id`, `_name`, `_path`, `_grant`, `_delete`, `_free`, `_list_free` | Containers |
| `mast_folder_container` | The container of a program in [a game folder that was added](containers.md#a-game-with-several-programs) |
| `mast_capabilities`, `mast_version`, `mast_strerror` | What this Mac and this Mast can do |

`mast_options` has the folder, environment, container, input and output, a view to draw in, and a function that hears of events: ended,
crashed, function missing, DLL missing.

### The command

`mast run`, `inspect`, `check`, `trace`, `debug`, `record`, `replay`, `apps`, `containers`, `doctor` and `version`: see the [technical guide](technical.md#the-command). No user needs it.

### What macOS asks for

- **Two entitlements** for `mast-host`: `com.apple.security.cs.allow-jit`, and `com.apple.developer.cross-architecture-support`, which
  gives pages of 4 KB, the low 4 GB and x86's memory order. The second needs a provisioning profile inside the app.
- **Two more** for `mast-host-own.app` and `mast-host-own-game.app` alone, `allow-unsigned-executable-memory` and `disable-library-validation`: macOS loads a library that
  neither Apple nor Mast's maker signed only with the latter. No program gets there unless its engines name a runtime that the person added.
- **Without the second, Mast stops** with a message. A slower way for such builds is planned for after the alpha.
- **The Mac's own questions**, for the microphone or notifications, stay as they are for any app.

### VoiceOver

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="../assets/docs/voiceover-dark.svg">
  <img src="../assets/docs/voiceover-light.svg" width="100%" alt="How VoiceOver learns what is in a window. It asks in the Mac's own way, with nothing to turn on; the window's thread is asked in the program; the answer has names, roles, values, places and actions. Who answers, the first that knows: UI Automation of the program, an IAccessible, or Mast's own controls. Changes of the focus, values, selections and menus are told as they change.">
</picture>

VoiceOver, and any other app that uses macOS's accessibility, finds a program's windows with what is in them, hears what changes, and can
act: press, set the focus, write into a field, pick, go up and down with a slider, open a branch of a tree. There is nothing to turn on, and
Mast itself needs no permission for it.

**Where it comes from.** The window's own thread is asked, in this order:

- **UI Automation:** what a program's provider says, its elements, their names, states and patterns. Windows Forms and WPF have them;
- **an `IAccessible`** that the program gives for `WM_GETOBJECT`;
- **Mast's own controls,** also as the base of classes that a program or its toolkit makes of them.

| | Name, state, place | Value | Act |
| --- | :-: | :-: | :-: |
| Buttons, check boxes, radio buttons, group boxes | ● | ● | ● |
| Texts and the links in them | ● | ● | ● |
| Edit fields: text, selection, lines; a password only as a field | ● | ● | ● |
| Lists, list views, combo boxes, tabs, toolbars | ● | ● | ● |
| Tree views, with their levels and open branches | ● | ● | ● |
| Sliders, up-down controls | ● | ● | ● |
| Progress bars, status bars, column headers | ● | ● | – |
| Rich edit fields, split buttons, and the field of a date, a time, a hot key or an address: written, not tested | ◐ | ◐ | ◐ |
| Menu bars and menus, with the keys of an item | ● | ● | ● |
| What a program's own `IAccessible` or provider says | ● | ● | ● |
| Scroll bars, tooltips, animations, the days of a month's calendar | – | – | – |
| Windows that another process has inside of this one's, and windows embedded in an app | – | – | – |
| A program that draws all itself and says nothing, as most games | The window's title | – | – |

- **Long lists** have the 500 items around those in view, an `IAccessible` its first 1000 children, and a window 4000 elements at most.
- **What changes is told** when a program calls `NotifyWinEvent` or raises an event of UI Automation, and when a standard control draws
  itself anew: the focus, values, the selection, menus, branches of a tree. Several quick changes are told as one. What a program raises with
  `UiaRaiseNotificationEvent`, and the text of a live region, is spoken.
- **A window in full screen** is one element with the title.
- **It costs nothing until macOS asks.** A minute after the last question it is off again, unless VoiceOver is on.
- **A program that hangs doesn't stop the Mac.** AppKit waits for a third of a second at most, once for each question, and then has what was
  known before. What the program says later is taken when it comes.

**Not tried yet:** VoiceOver itself, whose permission and voice need a person at the Mac; the steps are in [the list below](voiceover.md#trying-it-by-hand). The tests ask the program's own
views. Opening a menu for an element, scrolling to it and live regions are written and never ran.

**Not as on Windows:** the place of a range of text is that of its lines, not of its characters. A program that asks for the type library of
Active Accessibility gets one with `IAccessible` alone; in 32-bit programs its description can't be read, only held, which is enough for
Windows Forms.

Code: `runtime/src/voice.rt` on the window's thread, `host/voice.m` on the Mac's side, `runtime/src/acclib.rt`. For a test,
`MAST_INPUT_SCRIPT` has the steps `voice FILE`, which writes the elements down, and `voice-do ACTION|ROLE|NAME|WITH`, and `MAST_VOICE_LOG` names a
file for what is told. They look at the program's own views, for which no permission is needed.

---

## 16. Security and privacy

| A program can reach | By default | How it gets more |
| --- | --- | --- |
| Its container, and its own folder | Read and write | – |
| Other folders of the Mac | Not visible | The user picks one in a file panel. That is remembered |
| Other containers, the Mac's processes | Not visible | Never |
| Network | Allowed | [A switch](#a-program-without-a-network) keeps a program and all that it starts from it |
| Microphone | The Mac asks | |
| MIDI instruments | None | `MAST_MIDI` |

- **x86 code can't make a system call of macOS.** Pages of the program's are never executable to the Mac. Only what the
  translator wrote is.
- **What comes from outside is checked:** images, registries, shortcuts, packages and cached translations.
- **Nothing is sent.** There is no analytics, no account and no licence check. Programs send what they send.
- **An installer is downloaded only after a click.** `mast_lack_fetch` asks `aka.ms` and `microsoft.com` over HTTPS, and nobody that they send it to but Microsoft. What
  comes is used only if it is the package that was asked for, with Microsoft's good signature, which is looked at again right before it runs.

> [!WARNING]
> Program and runtime share an address space. A program that is written to break out can do what any Mac app without a sandbox can.
> The rules above hold for ordinary programs, not for an attacker.

The answer to that is to run `mast-host` in the App Sandbox. It works: the 4 KB pages, the memory order, JIT and Metal do inside it, and
[`tests/sandbox`](../tests/sandbox) runs programs so.

- **A sandbox by a switch:** ● [`mast run --sandbox`](#a-program-in-a-sandbox), or `sandbox on` for a game. macOS itself then keeps the
  program, and all that it starts, from everything but its container, its own folder and what the user granted. Every graphics engine
  runs in it.
- **As the default:** ○ [Tried with every suite, and decided against](#a-program-in-a-sandbox) until a process outside of it makes keys, apps and links for the program.
- **The question before a downloaded program's first start,** with its signer's name: ● see [Starting programs](launching.md).

### A program without a network

`mast run --no-network`, `MAST_FLAG_NO_NETWORK` in the C API, or `network off` among a game's options.

- **The Mac enforces it.** The process gets a sandbox of macOS before any code of the program's runs. The program and all that it starts
  reach this Mac's own address and nothing else, names aren't looked up, and nothing takes the sandbox off again.
- **The program is told as Windows tells it:** no adapter is up, `connect` gives `WSAENETUNREACH`, names aren't found, and wininet,
  sensapi and the network list manager say that there is no connection. So most programs show their own message for it.
- If the Mac doesn't let Mast put the sandbox on, the program doesn't start.

Code: `mast_confine` in `host/confine.c`.

### A program in a sandbox

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="../assets/docs/sandbox-dark.svg">
  <img src="../assets/docs/sandbox-light.svg" width="100%" alt="What a program may reach, by default and with the sandbox. Its container and folder: both times. Folders the user picked: in the sandbox those picked before it started. Other files of the user: refused by Mast, and in the sandbox by macOS too. Keychain, other apps and Apple events: refused by macOS in the sandbox. Network, windows, sound, controllers and Metal: allowed in both.">
</picture>

`mast run --sandbox`, `MAST_FLAG_SANDBOX` in the C API, or `sandbox on` among a game's options. Without it, Mast itself keeps a program
from the user's files. With it macOS does too, so that a program that breaks out of Mast finds them closed.

| What | In the sandbox |
| --- | --- |
| Its container, its own folder, the folder it was started in | Read and write |
| Folders that the user granted it before | Read and write, or read alone as they were granted |
| Mast itself, and the apps that programs run in, which may be [a copy](../host/home.c) in the user's Library | Read and start, never change |
| Other files in `/Users`, on other disks, and temporary ones of others | Refused |
| Writing anywhere else on the Mac | Refused |
| Starting programs of the Mac's, opening apps and links, signals to other processes, Apple events | Refused |
| The Keychain | Refused |
| Windows, sound, controllers, Metal, all graphics engines, the network | As without it |

- **All that the program starts has it too,** and nothing takes it off again.
- **Its translated code and its shaders stay in its container,** under a key of the container's own. So one program can't slip code into
  the cache that others use.
- **A folder that the user picks while it runs** is refused until the next start: the Mac fixes a sandbox when it begins.
- **A program in a folder with other things**, such as Downloads, reaches those too, as that is its own folder.
- If the Mac doesn't let Mast put the sandbox on, the program doesn't start.

**It isn't the default.** On 24 December 2026 all 58 regular test suites ran in it. 49 passed; four of the others only fail because they put themselves in a
sandbox, compare with a run without one, or look for the shared cache. What really broke:

| What | Why |
| --- | --- |
| Programs that make a key or a certificate of their own | Mast keeps those keys in the Keychain |
| Installers whose programs become Mac apps, and links that open in the browser | A sandboxed process can start nothing of the Mac's |
| A launcher's games on another disk, and a folder picked while a program runs | macOS fixes what is allowed when the process begins |
| The first start of each program | Translated code of other containers isn't shared |

A process outside of the sandbox could do the first three for the program. Until there is one, the switch is for programs that one doesn't trust.

The test asks macOS from inside the process, past Mast, as a program that broke out would, and once more without the sandbox to show that
its questions are right.

---

## 17. When something fails

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="../assets/docs/trouble-dark.svg">
  <img src="../assets/docs/trouble-light.svg" width="100%" alt="What to do when a program fails, in four steps. Look, before it runs: mast check lists what the program needs and Mast lacks. Read, after it stopped: a crash report is in ~/Library/Logs/Mast. Watch, while it runs: mast trace, mast debug and mast record. Try something else: another engine, or the options of a game.">
</picture>

| Tool | What it says | Today |
| --- | --- | :-: |
| `mast check` | Each function that a program imports with its status, the bridges it would load, and a verdict: expected to run, with gaps, or blocked. The exit code is 0, 1 or 2 | ● |
| Missing functions | An app that embeds Mast hears of each that a program calls | ● |
| `MAST_TRACE` | Calls as they happen, all or those named | ● |
| `MAST_JIT_STATS` | What the translator did, and what went to the interpreter | ● |
| `MAST_OWN_IMAGES` | Each process has its images for itself | ● |
| `MAST_ALWAYS_CALM` | Drops all translated code at each wait | ● |
| `MAST_CALLS=all` | Direct3D 11 calls that change nothing go to the engine too, and each draw by itself, see `host/calls.c`; `draws` is only the latter | ● |
| Minidumps | Written for a program that asks, with all threads, stacks and memory by the type; LLDB reads them. No handles or unloaded modules | ◐ |
| [Crash reports](#crash-reports) in `~/Library/Logs/Mast` | The exception, registers, calls, threads and DLLs, without the user's name | ● |
| [`mast trace`](#traces) | The calls of each process in a file of its own | ● |
| [The page Logs](#traces) of Mast's app | Watches the next game, shows what it wrote, and makes a cleaned report of it | ● |
| [Record and replay](#record-and-replay) | Each answer of the Mac and the order of threads on a tape, so a failure happens again. Up to the first call of an engine, such as graphics | ◐ |
| Debug server, with x86's registers | [`mast debug`](#a-debugger-for-a-program), for the Mac's `lldb` | ● |

### Crash reports

A program that stops with an exception that nothing took leaves a report in `~/Library/Logs/Mast`, and its path is told on standard
error. It is text, a page or two long:

- the version of Mast, the Mac and macOS;
- the exception, where it was, what it read or wrote, and the bytes of the code there;
- the registers, and the calls that led there, each with its DLL and the nearest name that the DLL has;
- the other threads: where each is and where it began;
- what the program asked for and Mast hasn't;
- all DLLs with their addresses, sizes and time stamps.

**It stays on the Mac.** Nothing sends it. The user's folder is written as `~`, and the user's name isn't in it. The newest 40 stay.
`MAST_LOGS` names another folder, and `MAST_LOGS=none` turns reports off. Code: `runtime/src/crash.rt`, `host/logs.c`.

### Traces

```bash
mast trace FOLDER program.exe                    # all calls
mast trace --only 'Create*,Reg*' FOLDER program.exe
```

Each process of the program writes its calls to Windows into a file of its own there, `game.exe-1234.txt`. A list makes it bearable
for a game: a trace of everything is large and slow. `MAST_TRACE_FILES` with `MAST_TRACE` does the same for programs that another app starts. A process's file keeps
its beginning and end once it is longer than 128 MB, or `MAST_LOG_MOST` in MB; 0 is no limit. `tests/processes/logs.sh`.

The app's page **Logs** does it for the next game that starts, by [three lines in the choices](../app/CORE.md#the-next-game). The core then sets `MAST_WATCH`, which also sends what each process says on
standard error into its file and names the file after the program, and `MAST_TRACE=-` writes errors, failed DLLs, exceptions, debugging text and exit codes, and no calls.
[What a person sees of it](trouble.md#see-what-happened-and-report-it).

### A debugger for a program

```bash
mast debug game.exe                    # waits at the program's first instruction, port 1234
mast debug --port 4000 game.exe -windowed
```

It tells the line for a second window of Terminal, `lldb -o 'gdb-remote 1234' "/…/game.exe"`. The Mac's own `lldb` then has the program as
Windows code, not as Mast's translation of it: breakpoints, steps, x86's registers with x87 and SSE, memory, threads, and calls with
names and lines of source if the program has DWARF, as those of MinGW do.

- **How it goes.** `debugserver.exe`, a program of Mast's own, starts the program in its container, debugs it with
  [Windows' own functions](#programs-that-debug-others), and speaks GDB's remote protocol. It is 64-bit and has 32-bit programs too.
- **Only this Mac reaches it.** It listens at 127.0.0.1 and takes one debugger.
- **What stops the program:** breakpoints, steps, Ctrl-C in the debugger, bad memory accesses, illegal instructions and arithmetic errors, before the
  program's own handlers have them. C++ exceptions and others that programs raise themselves stop it only if nothing took them.
- **If the debugger lets go** or its window is closed, the program goes on.

What isn't there: watchpoints, programs that the program starts, AVX registers, and ARM64 programs, which it refuses. `lldb` doesn't ask for the
DLLs of a Windows program, so it shows addresses without names there. gdb gets that list, but only `lldb` was tried.

Code: `runtime/src/debugserver.rt`.

### Record and replay

```bash
mast record --to bug.tape program.exe   # runs it, and writes a tape; without --to it is program.tape
mast replay bug.tape                    # does the same again
mast replay --trace bug.tape            # and says every call to Windows, of a run that had no trace
```

A failure that comes once in fifty runs comes in every replay of the run that had it: the same threads take turns in the same order, the clock says
the same, and a crash is at the same address. The replay asks the Mac nothing, so it needs neither the program's container nor its files,
network or other processes.

- **What is on a tape:** every answer of the Mac to the runtime, such as what a file held, the time, chance and window events; which thread ran when; and what
  other processes changed in the memory that they share with this one. It is packed with LZ4 as it goes. A program that was killed leaves a tape up to there.
- **One thread at a time.** While a tape runs, a thread keeps the runtime's lock until it waits, made 4,096 calls or says `pause`. So a program with
  many busy threads is slower than without a tape. Without one, calls cost what they did.
- **One tape for each process.** What the program starts gets its own beside it, `bug-1234.tape`, and is replayed by itself.
- **A replay shows the program's text but no windows.** It needs the build of Mast that recorded.

> **A tape can have what is private:** everything that the program read, its environment and what was typed. Look before giving one to somebody.

**The tape ends where an engine begins:** at the first call of Direct3D, OpenGL, Vulkan, sound, controllers, GDI+, media, or of Windows' own web and
secure connections. Mast says so, and the program goes on without a tape. So this finds faults in launchers, installers, tools, and in
what a game does before its first picture, not in its drawing.

Neither is there: ARM64 programs, and the build for Rosetta 2. A thread that waits by reading a word again and again without `pause`
keeps the others from running, and such a recording stands still. Memory that two programs share by a file mapping of their own is looked at with each turn, so
a program that reads it without any lock may see another moment in the replay; Mast then says where the replay left the tape.

Code: `host/tape.c`, whose functions stand before those of the Mac in `runtime/imports`. `MAST_TAPE_SAY=FILE` writes a line for each answer.

### Programs that debug others

A program may debug another as Microsoft's "Debugging Events" describes: crash reporters, launchers with a watchdog, setups that
start a program suspended and change where it begins, and debuggers proper.

**How it goes.** The program that is debugged tells of itself. A thread that something happens to stops all others of its process,
sends the event through the debugger's *door* (the socket by which processes of a container ask each other for memory, handles and
threads), and waits for `ContinueDebugEvent`. Meanwhile the process's own door answers as ever, so the debugger reads and writes
its memory and its threads' registers. Nothing of the Mac's own debugging is used, so no entitlement is needed.

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="../assets/docs/debug-dark.svg">
  <img src="../assets/docs/debug-light.svg" width="100%" alt="A program that debugs another. Something happens in the program, all of its threads stop at a safe place, the event goes through the debugger's door, a socket, and the debugger reads and writes memory and registers. ContinueDebugEvent lets the threads go on. The Mac's own debugging isn't used.">
</picture>

| Part | What is there | Code |
| --- | --- | --- |
| Events | Process, threads, DLLs, texts, exceptions of the first and second chance, in Windows' order | `runtime/src/debug.rt` |
| Stops | One once all DLLs are there and before any of their code; `int3` that the debugger writes into code; single steps; `DebugBreakProcess` | `debug.rt`, `exception.rt` |
| Beginning and end | `DEBUG_PROCESS`, `DEBUG_ONLY_THIS_PROCESS`, `DebugActiveProcess` and its counterpart, `DebugSetProcessKillOnExit` | `debug.rt`, `child.rt` |
| Threads of others | `OpenThread`, `CreateRemoteThread`, suspend, resume, end, wait, exit code, registers | `far.rt` |
| A child started suspended | Has its first thread at `RtlUserThreadStart`, with the entry point and the PEB as arguments, which the parent may change | `child.rt`, `start.rt` |
| Lists | Toolhelp and psapi give the modules and threads of other processes | `peers.rt`, `system.rt` |
| What the program sees | `IsDebuggerPresent`, `CheckRemoteDebuggerPresent`, the PEB's byte, `NtQueryInformationProcess` 7, 30 and 31 | `k_base.rt`, `nt.rt` |

A 64-bit debugger may have a 32-bit program: its breakpoints and steps come as `STATUS_WX86_BREAKPOINT` and
`STATUS_WX86_SINGLE_STEP`, and `Wow64GetThreadContext` gives its registers.

**What isn't there**

- Breakpoints in the processor's debug registers: DR0 to DR7 are read as zero, and what is written to them is dropped.
- `RIP_EVENT`, and debug objects of ntdll's own calls (`NtCreateDebugObject`, `NtWaitForDebugEvent`).
- Symbols of Mast's own DLLs, and what lies under a call of the system's: a debugger sees the program's side alone.
- The system's DLLs stay loaded when a program lets go of them, so that no event tells of their end.
- The upper halves of the YMM registers of a thread of another process.
- A program that was started from the Mac, and not by another program, has a door only once it starts one itself or debugs.
  Until then nobody can come to it.

### Switches for looking into a program

To look into a program: `MAST_TRACE=1` tells of every call, and `MAST_TRACE=game.exe:LIST` only of those of that program, for a game that Steam starts. `MAST_TRACE='CoCreateInstance*,TerminateProcess'` tells only of
the functions named, those that begin so with a `*`, which is fast enough for a launcher, and of how each process ends and
from where. `MAST_JIT_STATS=20` tells every 20 seconds what the translator did and what it left to the interpreter.

---

## 18. Speed

Measured on an M6 with macOS 27.4, the only Mac at hand.

### Translated code beside native code

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="../assets/docs/speed-dark.svg">
  <img src="../assets/docs/speed-light.svg" width="100%" alt="Translated code beside native code, as times for the same work with native code at 1. Doubles and locked additions 1.00, integers, small calls, writing memory and AVX2 1.01, branches 1.02, ten threads and following pointers 1.03, reading memory 1.04, shuffled floats 1.18, a call through a pointer 1.88.">
</picture>

The picture has the numbers of `tests/speed/table.sh`, which [Performance](performance.md) lists. The table below is of another test with other loops:
`tests/speed/kernels.sh` compiles one C file for x86-64 and for arm64, runs the one in Mast and the other by itself, and compares both the times and the
results. Medians of five runs with 1.0.2 on 27 December 2026.

| Kernel | Beside native | What makes it so |
| --- | --: | --- |
| Integers, each waiting for the last | 1.00× | |
| Integers side by side | 0.87× | Copies, shifts and constants in the instruction that uses them; a compare and its jump as two instructions; several turns of a loop in one block |
| Doubles | 0.96× | |
| Branches | 0.99× | A block goes on after jumps that mostly aren't taken |
| Locked addition | 1.00× | One atomic instruction |
| Following pointers | 1.10× | |
| Floats in vectors | 1.59× | |
| Writing 16 bytes at a time | 1.49× | One check for all accesses near each other |
| Reading 16 bytes at a time | 1.35× | The same |
| Writing, as GCC vectorized it | 1.57× | |
| Reading, as GCC vectorized it | 3.83× | GCC's loop has additions that wait for each other |
| A call of a small function | 1.05× | The function is in the block of the call; the return address is written all the same |
| A call through a pointer | 2.31× | The return address is written, read back and compared, and both accesses are checked. The block that the call went to first is entered directly, and only another target is looked up in a table |

A separate kernel splits the same integer work between threads: 1.02× with one, two and ten threads on the M6's 12 processors, and
1.03× with four. Variables of a thread cost what they cost natively.

### Opening a window

`tests/speed/window.py` starts one small program for each way to draw, and takes the time from the launch. Medians of five on 25 December 2026,
with a development build, after two launches that don't count; memory is of all of Mast's processes while the window is idle.

| Draws with | Its code runs | Window shown | First present | Memory |
| --- | --: | --: | --: | --: |
| GDI | 28 ms | 52 ms | 65 ms | 43 MB |
| Direct3D 9, Mullion | 43 ms | 72 ms | 199 ms | 97 MB |
| Direct3D 11, Mullion | 46 ms | 74 ms | 190 ms | 58 MB |
| Direct3D 12, Mullion | 45 ms | 74 ms | 195 ms | 66 MB |
| Direct3D 11, DXVK | 44 ms | 74 ms | 194 ms | 72 MB |
| Direct3D 12, VKD3D | 48 ms | 76 ms | 228 ms | 134 MB |
| Vulkan | 48 ms | 75 ms | 189 ms | 53 MB |
| OpenGL | 49 ms | 80 ms | 191 ms | 79 MB |

### Calls of Windows

| Call | 64-bit program | 32-bit program |
| --- | --: | --: |
| `GetLastError` | 5 ns | 3 ns |
| `GetSystemMetrics` | 21 ns | 39 ns |
| `SetEvent` | 24 ns | 45 ns |
| `HeapAlloc` with `HeapFree` | 28 ns | 45 ns |
| `VirtualProtect` | 29 ns | 52 ns |
| `WaitForSingleObject` on a signalled event | 37 ns | 60 ns |

A lock without a rival makes no system call. A hand-over between two threads takes one sleep and one wake, 7.3 µs for a round trip.

### Starting

| What | Time |
| --- | --: |
| A new container | 0.2 ms |
| First start of a small program, with a new container | 39 ms |
| Later starts | 41 ms |
| Wake-ups caused by Mast in a program that waits | 0 in 30 s |

### Steam

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="../assets/docs/steam-start-dark.svg">
  <img src="../assets/docs/steam-start-light.svg" width="100%" alt="Steam's start in seconds. Until the first window: 12 to 13 with saved code in order of use, 12 to 13 with a code cache of 256 MB, 6 to 8 with the translator optimized, 6 to 7 with the Windows API optimized too. Until the library page: 27 to 28, 18 to 21, 10 to 11, and 8 to 10.">
</picture>

A signed-in Steam, from its start to the picture of the library page, with what earlier runs taught the translation cache. Each row has what is above it too.

| | First window | Library page |
| --- | --- | --- |
| Saved code taken in the order that programs first ran it | 12 to 13 s | 27 to 28 s |
| A larger code cache, whose four parts each have exits of their own | 12 to 13 s | 18 to 21 s |
| The translator's own code optimized: a block in 0.7 µs, not 17.6 | 6 to 8 s | 10 to 11 s |
| The Windows API's code optimized too | 6 to 7 s | 8 to 10 s |

### Known costs

- Scalar floats of SSE are checked for zeros, denormals and NaNs before each operation.
- The first run of a program is mostly freshly translated.
- [x87](#x87) numbers that aren't doubles take about 4 ns an operation.
- A window of another process gets a copy of each frame.

---

## 19. Proof and tests

| Claim | Against | Proved |
| --- | --- | --- |
| Blocks of register arithmetic do the same on arm64, for one thread | Both processors' models | ● 4,672 forms |
| All other templates, chaining, the cache | The x86 model | ○ tested: 43,489 cases, 20,000 random runs |
| The interpreter does what x86 does | The x86 model | ○ tested on the same cases |
| The arm64 model is the processor | An M6, LLVM, Arm's specification, the Sail model | ○ tested: 30 million instructions |
| Several threads | Both models | ○ tested on the processor |
| The compiler's arm64 backend | | ○ tested |
| The Windows API | Microsoft's pages | – tested, by design |

What isn't proved is a debt, and a release has to say so.

| Tests | What they are |
| --- | --- |
| 58 suites | Every part, in 64 and 32 bits where both apply. They need about seven minutes, side by side: [`tools/dev test`](agents.md#tests) |
| Conformance | 2,142 fields of 589 exports, compared with what Microsoft's pages say; one [deviates](deviations.md) on purpose |
| Damage | 120,000 broken images, 12,000 broken programs, 4,000 broken registries, and 120,000 of each kind of file that programs open: no crash of Mast. `tests/fuzz/forever.sh` goes on until it is stopped, and keeps what makes Mast fail with the seed that made it |
| Failing disks | 30 changes to files and registry, each made to fail at every step |
| Real programs | zstd, 7-Zip and Clang against the Mac's own; Node.js, LuaJIT and PyPy under stress; Notepad++, PuTTY and 7-Zip from Finder; Nidhogg 2 from its start into a match |

There is no Windows PC in the project, so nothing was compared with Windows side by side.

### The model of the processor

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="../assets/docs/proof-model-dark.svg">
  <img src="../assets/docs/proof-model-light.svg" width="100%" alt="The arm64 model has 906 instructions, written in Lean by hand. It was compared with four sources: an M6 with 30 million random instructions, LLVM's disassembler with 2.4 million random words, Arm's specification with all instruction words, and the Sail model with 20 million random instructions. All agreed where they were compared. These are tests: nothing of the backend is proved, and only an M6 was tried.">
</picture>

The translator writes arm64 code, and Rattle's compiler does too. What an arm64 instruction means is written down in Lean, `src/mast-rattle/arm64-model`:
906 instructions, from public knowledge of the architecture. It was compared with four others:

| With | Result |
| --- | --- |
| An M6 | 30,000,000 random instructions, and 4,000,000 in the x86 mode: every one that the model has gave the same |
| The M6, with several threads | 61 programs, 250 million runs in each mode: the model allows every outcome |
| LLVM's disassembler | 2,400,000 random words: the same registers and constants for all 950,081 that the model knows |
| Arm's machine-readable specification | All 2³² instruction words: each that the model has is one that Arm gives to an instruction |
| The Sail model of Armv9.4-A | 20,000,000 random instructions: the same results |

These are tests, not proofs. The comparison with Arm's specification found two mistakes that no test on the processor had shown: a fixed field of `smulh` and `umulh` that
the processor ignores, and hints such as `paciasp` that may change a register.

### How Rattle code reaches memory

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="../assets/docs/api-handler-dark.svg">
  <img src="../assets/docs/api-handler-light.svg" width="100%" alt="Assembly calls a Rattle function with C's convention on a thread that Rattle never made. The function asks for memory through GuestMemory and has no other way to it. A handler checks the range, then reads the program's memory. In a test another handler takes its place and fails after as many accesses as the test says.">
</picture>

### The simulation theorem

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="../assets/docs/proof-theorem-dark.svg">
  <img src="../assets/docs/proof-theorem-light.svg" width="100%" alt="What the theorem says. Given an x86 state and an arm64 state that are related, with the same registers and flags in their homes: running the instructions by the x86 model, and running their templates by the arm64 model, ends in states that are related again. Proved for add, or, and, sub, xor, cmp, mov, test and xchg between registers, neg and not, in 32 and 64 bits, and any straight run of them; all 4,672 forms that the translator writes are decoded and compared. Tested only: memory and its checks, constants, 8 and 16 bits, adc, sbb, inc, dec, shifts, multiplication, SSE, x87, jumps, chaining and the cache.">
</picture>

`cpu/proof`, in Lean, against Rattle's two models. `cpu/proof/check.sh` checks it.

- **Relation.** A guest state, its 16 registers and arithmetic flags, and an arm64 state are related when each
  register is in its host register, NZCV is SF, ZF, CF and OF, x4 and x5 hold PF and AF as above, and Apple's flag
  extension is off.
- **Per template** (`Op.simulates`). For add, or, and, sub, xor, cmp, mov, test and xchg between any two registers,
  and neg and not of any register, in 32 or 64 bits, running the template's instructions in the arm64 model from
  related states ends in a state related to the one the x86 model's functions give (`AluOp.apply`,
  `UnaryOp.apply`, `addFlags`, `subFlags`, `UnaryOp.flags`, `resultFlags`), and memory is untouched.
- **Per block** (`block`). Any straight-line sequence of those instructions: the templates run one after another
  end related to the x86 instructions run one after another.
- **The bytes.** `cpu/test/templates.c` asks the translator for the words of all 4,672 covered forms, and the
  arm64 model decodes each to the instruction the theorem is about.

The theorem rests on Lean's three axioms and on one axiom per `bv_decide` call, which is how that tactic records a
formula that its compiled LRAT checker verified.

> [!IMPORTANT]
> **What it doesn't cover.** These are tested only: memory operands and their page checks, constants, 8 and 16-bit
> operands, adc and sbb, inc and dec, the other templates, the block's entry and exits, chaining, the code cache and forgetting
> blocks. The theorem takes the x86 model's arithmetic functions as the meaning of an instruction; that the model's
> step for these instructions applies them is the model's own definition (`Arithmetic.run`).

### Conformance

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="../assets/docs/conformance-dark.svg">
  <img src="../assets/docs/conformance-light.svg" width="100%" alt="How a function is compared with its page. Microsoft's page says what each flag, result and error should be. The expected fields are written down from it. A test program in C, built for Windows, calls the function under Mast and writes what it got. A runner in Lean compares the two field by field. The result is the same, or it is listed as a deviation with its reason.">
</picture>

The conformance tests are C programs built for Windows by mingw-w64. Each case calls an export and writes what it
got. The runner compares that with what Microsoft's page for the function says, field by field. There is no PC with Windows to compare with, so the pages
are the reference.

---

## 20. Where it stands

### What isn't there yet

| What | When |
| --- | --- |
| More of the Windows Runtime's classes, programs with WebView2 | As programs need them |
| Fetching a .NET runtime that a program lacks | Before the alpha |
| A table of exceptions for single programs, updates, a notarised release | Before the alpha |
| The sandbox as the default, with a process outside of it that helps | After the alpha |
| Macs or builds without the entitlement | After the alpha. [The build for Rosetta 2](rosetta.md) is there today |
| Dark mode, alternate data streams, composition by programs | Open |

The small gaps of each part are in its own section, under "Not there".

### The first release

1.0.0, of 25 December 2026. The owner tested it with the games on [the page of games](games.md) and decided to publish it.

| API | Tested with | |
| --- | --- | :-: |
| Direct3D 9 | Portal 2, 32-bit | ● |
| Direct3D 10 | Mast's own tests | ◐ |
| Direct3D 11 | Counter-Strike 2, Deadlock | ● |
| Direct3D 12 | God of War Ragnarök, Subnautica 2 | ● |
| OpenGL | DOOM (2016) | ● |
| Vulkan | DOOM Eternal | ● |
| OpenCL | Mast's own tests | ◐ |

● a game that a person played, ◐ tests alone. What this page marks as not there yet was open at the release too.

How each program's API was found is in the [platform facts](platform-facts.md#the-graphics-api-of-each-alpha-program).

### Risks

| Risk | What is done about it |
| --- | --- |
| **The size of the Windows API.** Programs rely on what no page says | Work goes by what programs import and where they fail |
| **No Windows to compare with** | Many real programs, early; the tests could run on Windows later |
| **Rattle is a research preview** that nobody maintains | A fork of its own, tested; what isn't proved is said |
| **Switches of macOS that Apple doesn't document**, for memory order and flags | Checked at each start; Mast stops with a message |
| **The entitlement** depends on one signing identity | Back it up. Later, a slower way without it |
| **Code from forbidden sources**, also through language models | Provenance now; review and scan before the alpha |
| **Protection schemes** look at time, processor and system structures | Each failure becomes a test |

Two questions wait for hardware or a person:

- [ ] Do the memory order, flags and sandbox behave the same on M1 to M5? Games run there by people's reports, but the tests have run on an M6 only.
- [ ] Do real controllers, real speakers and a real display in full screen behave as the scripted ones do? One controller is known to work.

---

## 21. Rules and decisions

### Clean room and licences

- No core code comes from the source of Wine, ReactOS or Microsoft, whoever writes it: the [rules](../CLEANROOM.md).
- Each function has a row that names what it was written from: [provenance](../PROVENANCE.md).
- A person's review and a scan against Wine and ReactOS come when the project is finished. **Neither has been done.**
- The core is AGPL-3.0 only. Engines, libraries, Mono and fonts keep [their licences](../third_party_licensing.md) and are files of their own.

| Part | Language |
| --- | --- |
| Translator, runtime, Windows API | Rattle, in Mast's fork, which has an arm64 backend |
| Entry, dispatch, thunks, switches between stacks | arm64 assembly, the thunks generated |
| What faces the Mac | C and Objective-C |
| Engines and bridges | C++, Objective-C++, each engine as its project has it |
| Processor models, proofs, test runner | Lean |

[Blood](blood.md) is public since 22 December 2026. The readers of compressed files, the text conversions and GDI's rows of pixels are written in it, and it checks
models of where threads meet.

### Decisions

| Question | Answer | Basis |
| --- | --- | --- |
| Core licence | AGPL-3.0 only | Owner |
| Lowest macOS | 27 | Owner |
| Rosetta | Never in the product, nor in how it is built. A separate build for macOS 15 and later may count on it, see [rosetta.md](rosetta.md) | Owner |
| Language of the API layer | Rattle, and Blood where it helps most | Owner |
| Containers of launchers | One for each launcher, shared by all that it installs | Owner |
| Source of expected results | Public documentation; no Windows PC for now | Owner |
| Windows Media formats | Not decoded, as that would need a lawyer | Owner |
| Shaders of MetalVulkan | Direct3D 12's by Apple's Metal Shader Converter, all others by SPIR-V | Owner |
| Reported GPU | GeForce RTX 4080 for all engines | Owner |
| Translation cache | At most 1 GB, cleared by itself | Owner |
| Direct3D 10 in the alpha | The project's own demo | Owner |
| Reported Windows | 11 25H2, build 26200 | [Microsoft's release information](https://learn.microsoft.com/en-us/windows/release-health/windows11-release-information) |
| Way into Mast | A `syscall` with a number of Mast's own | No real number has the top bit: [platform facts](platform-facts.md#service-numbers) |
| Command and Option keys | Are [the Mac's shortcuts](launching.md#mac-shortcuts), but not in full screen or with raw input | Design |
| What processes share | Files that they map, not a service | Design |

---

## 22. Sources

Pages that this specification rests on.

**Platform**

- Rosetta: [documentation](https://developer.apple.com/documentation/apple-silicon/about-the-rosetta-translation-environment), [news](https://developer.apple.com/news/?id=w5ngl9k2)
- The entitlement, low 4 GB and helper apps: [forum 845976](https://developer.apple.com/forums/thread/845976)
- x86's memory order and 4 KB pages: [forum 861018](https://developer.apple.com/forums/thread/861018), and the SDK's `mach_traps.h` and `spawn.h`
- x18, for ARM64 programs: [forum 841302](https://developer.apple.com/forums/thread/841302), and the SDK's `os/arch/arm64.h`
- Waiting on an address: [documentation](https://developer.apple.com/documentation/os/os_sync_wait_on_address)
- Sandboxed apps outside the store: [forum 776609](https://developer.apple.com/forums/thread/776609), [helper tools](https://developer.apple.com/documentation/xcode/embedding-a-helper-tool-in-a-sandboxed-app)
- Game Mode: [LSSupportsGameMode](https://developer.apple.com/documentation/bundleresources/information-property-list/lssupportsgamemode), [forum 830674](https://developer.apple.com/forums/thread/830674)
- Fonts of macOS: [list](https://support.apple.com/en-us/120414)
- Alternate floating point: [M1's features](https://github.com/lelegard/arm-cpusysregs/blob/main/docs/apple-m1-features.md), [M2 Ultra](https://github.com/ggml-org/llama.cpp/pull/10543), [LLVM's processors](https://github.com/llvm/llvm-project/blob/main/llvm/lib/Target/AArch64/AArch64Processors.td)

**Toolchain**

- [Rattle](https://github.com/anthropics/rattle), [Blood](https://github.com/anomalyco/blood), the [Sail model of Arm](https://github.com/rems-project/sail-arm)

**Windows**

- [Release information](https://learn.microsoft.com/en-us/windows/release-health/windows11-release-information), [service numbers](https://github.com/j00ru/windows-syscalls)
- The x64 and arm64 calling conventions, PE, Authenticode, shell links and compound files: their publishers' specifications
- TLS: RFC 5246 and RFC 8446

No part of the core was specified from Wine's or ReactOS' source.

← [Performance](performance.md) · [Docs](../README.md#docs) · Next: [Building Mast](technical.md) →
