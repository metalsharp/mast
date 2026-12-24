<sub>[Mast](../README.md) / [Docs](../README.md#docs) / Specification</sub>

# Mast.framework specification

**What Mast is, how each part works, and how far each one is.** As of 24 December 2026.

Mast is a clean-room Windows runtime for Apple silicon Macs. It loads Windows programs as they are, translates their x86 code to
arm64, and answers their calls of Windows with arm64 code of its own. It comes as `mast.framework`, with `libmast.dylib` inside.

What a person does with it: download a Windows program, open it, use it. There is no prefix to make, no version to pick, no
runtime to install by hand, and no settings page that has to be visited.

| At a glance | |
| --- | --- |
| **Milestone** | M0 to M4 complete; [M5](m5.md), [M6](m6.md) and [M7](m7.md) in progress |
| **Games** | [Those that were tried](games.md), with how far each came |
| **Runs on** | Apple silicon, macOS 27 or later. Tried on an M6 only |
| **Runs** | 64-bit and 32-bit x86 programs, and ARM64 programs with some gaps |
| **Windows API** | 10,746 functions in 145 DLLs; 8,679 of them answer, 2,067 only fail as documented |
| **Size** | 515 MB, 103 MB as the download (tar.xz), of which Mono is about 227 MB unzipped |
| **Licence** | AGPL-3.0 only. Nothing is published before the [first alpha](#the-first-alpha) |

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="../assets/docs/spec-state-dark.svg">
  <img src="../assets/docs/spec-state-light.svg" width="100%" alt="Where each part of Mast stands. Loader: programs of 64 and 32 bits, containers and processes are built; ARM64 programs are partly there. Translator: translation while a program runs and ahead of time is built; AVX2 and AES are translated, AVX-512 is not; the proof covers register arithmetic. Windows API, 10,746 functions in 145 DLLs: system, windows and games are built; installers and launchers are partly there, with printing; the modern desktop is partly there, with .NET Framework. Bridges: graphics with six engines, sound, controllers, network and services are built, though no real controller has been tried; video plays but there is no capture. Around it: Mac apps for programs and games are built; the sandbox is there by a switch; record and replay and a notarised release are planned for M7.">
</picture>

Throughout this page: **●** built · **◐** partly there · **○** not there yet. "Built" means that it works in its tests. What each
part still lacks is in its section and, in full, on the pages of the [milestones](#milestones).

**Contents**

| How it works | Where it goes | Rules |
| --- | --- | --- |
| [Principles](#principles) | [Speed](#speed) | [Proof and tests](#proof-and-tests) |
| [A program's start](#a-programs-start) | [Milestones](#milestones) | [Clean room and licences](#clean-room-and-licences) |
| [Containers](#containers) | [The first alpha](#the-first-alpha) | [Decisions](#decisions) |
| [Loader and processes](#loader-and-processes) | [Not there yet](#not-there-yet) | [Risks and open questions](#risks-and-open-questions) |
| [Translator](#translator) | | [Sources](#sources) |
| [Calls between program and Mast](#calls-between-program-and-mast) | | |
| [Windows API](#windows-api) | | |
| [Bridges](#bridges) | | |
| [On the Mac](#on-the-mac) | | |
| [Security and privacy](#security-and-privacy) | | |
| [When something fails](#when-something-fails) | | |

---

## Principles

Six things that every part keeps to.

| Principle | What it means | Today |
| --- | --- | :-: |
| **Only the program is translated** | Whatever Mast adds is arm64. x86 code is the program's own and that of the DLLs it brings | ● |
| **No prefix** | Windows itself is signed, read-only data in the framework. A program's container has only what it wrote | ● |
| **No step for the user** | Nothing that a Mac app wouldn't ask as well. Opening a file in Finder is enough | ● |
| **No Wine, no Rosetta** | The core is written from public documentation. There is no x86 Mach-O code in the product, and Rosetta is never called, looked for or needed. [A second build](rosetta.md) runs under Rosetta 2, for Macs with macOS 15 and 26 and for working on Mast without a certificate; the product takes nothing from it | ● |
| **Every request passes one place** | x86 code can't make a system call of macOS. Files, devices and processes go through Mast, which has the rules | ◐ |
| **A proved translator** | Each block of x86 code is shown to do the same on arm64, against formal models of both processors | ◐ |

### What Mast doesn't do

- Kernel drivers, and what depends on them, such as kernel anti-cheat.
- 16-bit programs, Intel Macs, Linux or iOS.
- A Windows desktop with a taskbar and an Explorer. Programs are Mac apps.
- Ship any file of Microsoft's.
- Decode VC-1, WMV, WMA or ASF, by the owner's decision.

### What sets it apart

| | Wine-based stacks on macOS | Windows in a virtual machine | Mast |
| --- | --- | --- | --- |
| **Windows API** | Wine's DLLs, translated with the program or run by a second emulator | Microsoft's, in the guest | arm64 code, never translated |
| **Translation** | Rosetta 2 or FEX, tested | Microsoft's emulator in ARM Windows | Mast's own, tested, and proved in part |
| **Setup** | A prefix that is made, changed and migrated | A disk image and a licence | A layer that is only read, and a folder for each program |
| **Shared objects** | A server process | The guest's kernel | Memory that the processes map |
| **Files** | Usually the whole Mac as a drive | What is shared with the guest | The program's container, its folder, and what the user picks |
| **Windows on screen** | Drawn through a display driver | In one window | One Mac window for each, with the Mac's panels, clipboard and Dock |
| **Before a start** | Trial and error | – | `mast check` lists what a program needs and what is there |

Rosetta stays a general tool only [through macOS 27](https://developer.apple.com/documentation/apple-silicon/about-the-rosetta-translation-environment).
Wine has three decades of the Windows API behind it, so it runs more programs than Mast does today.

---

## A program's start

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="../assets/docs/spec-launch-dark.svg">
  <img src="../assets/docs/spec-launch-light.svg" width="100%" alt="From a double click to a running program, in four steps. First, find its place, in the process that asks: the program's identity, its container, which takes 0.2 ms to make, and the session, a folder in which the container's processes meet. Second, start mast-host, one Mac process for each Windows process, with pages of 4 KB and x86's memory order, which loads the program, its DLLs and a stub for each of Mast's DLLs. Third, run at once: code saved from earlier runs is checked and taken, new code is translated as it is reached, and another mast-host translates ahead in the background. Fourth, end: the exit code goes to whoever started it, an installer's shortcuts become Mac apps, and the container keeps what the program wrote.">
</picture>

| Process | How many | What it does |
| --- | --- | --- |
| Mast.app, or an app that embeds Mast | one | Calls `mast_launch`. It needs no entitlement |
| `mast-host.app` | one for each Windows process | Has the program, the translator and the Windows API |
| `mast-host-game.app` | in its place, for games | The same code, declared as a game, so that macOS can turn on Game Mode |
| `mast-host` in the background | short-lived | Translates ahead at utility priority |

> [!NOTE]
> The first design had an XPC service, `mast-session`, for what processes share. It is a folder with files that they map
> instead: no process has to stay alive for it, and a wait never asks another process.

---

## Containers

A program sees a whole `C:` and a whole registry. Both are put together from two layers.

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="../assets/docs/layers-dark.svg">
  <img src="../assets/docs/layers-light.svg" width="100%" alt="The program sees one ordinary C: drive and one registry. Below are two layers: the container, with the program's installs, settings, saves and registry changes, which is read and written, and the system layer with C:\Windows, stub DLLs, fonts and the first registry, signed inside mast.framework, which is only read. Reading asks the container first. Writing always goes to the container, and a file of the system layer is copied up first. Deleting leaves a mark. Each registry change is one record at the end of a log. Other drives: D: is the program's folder, E: the folder it was started in, F: to Y: what the user picked in a Mac file panel.">
</picture>

| Part | How it works | Today |
| --- | --- | :-: |
| **Whose container** | From the company and product in the program's file. Without these, a random number kept with the folder, so it survives a move | ● |
| **Setups and launchers** | A setup gets a new container, and what it installs starts there. A launcher keeps all of its games in its own | ● |
| **Layers** | Copied up under a hidden name and renamed, marked before deleted: a full disk leaves either the old state or the new | ● |
| **Registry** | A log of records with a size and a checksum. A torn one is skipped, and those after it still count | ● |
| **Updates** | A new framework has a new system layer. Containers stay as they are, so nothing is migrated | ● |
| **Mac apps** | Shortcuts become bundles in `~/Applications/Mast`, with icon, document types and link schemes. In the Trash, one asks whether to uninstall | ● |
| **Exceptions for single programs** | A signed table, each entry tied to the gap that needs it | ○ |

### What comes with Mast, so that nobody installs it

| A program needs | It gets |
| --- | --- |
| Windows' DLLs, the C runtimes, `vcruntime140` | Mast's own. A copy beside the program comes first |
| The C++ libraries `msvcp…`, `d3dx9` and its kin | Microsoft's, by the game's own redistributables, which [run through](m5.md#redistributables) |
| `d3dcompiler_47` | [Mast's own compiler](m5.md#shaders-d3dcompiler_47dll) of HLSL |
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

## Loader and processes

One Windows process is one Mac process.

| Part | How it works | Today |
| --- | --- | :-: |
| **PE images** | Headers, sections, relocations, imports by name and number, forwarders, API sets, delay loads, TLS, `.pdata`. Each size and place is checked before it is used | ● |
| **DLLs side by side** | Manifests, common controls 6, and `WinSxS`, where redistributables put the older C++ runtimes | ● |
| **32-bit programs** | All that a program can reach lies below 4 GB; [the design](m5-32bit.md) | ● |
| **ARM64 programs** | [Run as they are](m6.md#programs-for-arm64), without translation, in a host of their own | ◐ |
| **.NET images** | Go to Mono. Those with native code in them (C++/CLI) don't run | ◐ |
| **Memory** | Pages of 4 KB as on Windows. Reserve and commit, guard pages, stacks that grow, write watch, sections, placeholders | ● |
| **Threads** | Each is a thread of the Mac's, with x86's memory order and two stacks: the program's, and one for Mast's code | ● |
| **Child processes** | Get their program, environment, handles and start data through a pipe. Other kinds, such as documents and links, go to the Mac | ● |
| **Between processes** | Named objects, pipes, sections, windows, memory of another process, remote threads, jobs. Named sections of some kinds are missing | ◐ |
| **Exceptions** | Found by the program's own tables, with exact registers. C++ exceptions of Visual C++ 2005 to 2022 | ● |
| **Debugging by a program** | [Events, breakpoints, steps, attaching](m6.md#debugging-by-programs), 64-bit and 32-bit. No breakpoints in debug registers | ● |

### Address space

| Where | What | What the program sees |
| --- | --- | --- |
| Below 4 GB | 32-bit programs, and the page with Windows' clocks at `0x7FFE0000` | Its memory |
| Above | Images, heaps, stacks and mappings of 64-bit programs | Its memory |
| Elsewhere | Mast, the Mac's libraries, translated code | Reserved, without access |

A table with one byte for each 4 KB says what the program may do with a page. Translated code and the API both ask it, so a
bad pointer gives the error or the exception that Windows gives, and not a crash of Mast.

---

## Translator

It takes x86 code block by block and writes arm64 code for it. Its pages are [M2](m2.md) and [M3](m3.md).

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="../assets/docs/m2-block-dark.svg">
  <img src="../assets/docs/m2-block-light.svg" width="100%" alt="What happens to a block of x86 code. Look up the address in the table of blocks, decode to the jump that ends the block, emit a template for each instruction, chain it to the blocks around it, run it with x86's registers in arm64's, and look up again for the next jump whose target isn't chained yet. When something is in the way: an instruction without a template goes to the interpreter; a page that isn't allowed fails the check before the access, and the interpreter raises the fault; blocks of a page that was written are made again; and each block looks at a flag where a thread can be stopped safely.">
</picture>

| Part | How it works | Today |
| --- | --- | :-: |
| **While it runs** | Blocks are translated as they are reached, by several threads side by side, into a cache of 512 MB | ● |
| **Ahead of time** | A list of what a program ran is kept, and a background process translates it for the next start | ● |
| **On disk** | One file for each image, for every address it may load at, each block with a digest and the whole with a key from the Keychain. At most 1 GB | ● |
| **Interpreter** | Takes what has no template. `MAST_INTERPRET=1` runs everything in it | ● |
| **Instructions** | General ones, x87, MMX, SSE to SSE4.2, POPCNT and CRC32, in 64 and 32 bits | ● |
| **AVX, AVX2, FMA, AES, SHA, BMI** | Translated, and `cpuid` says that they are there. No AVX-512 | ● |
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

### Where the two processors differ

- **Memory order.** x86 promises more than arm64. Mast switches Apple's x86 order on for every thread that runs a program's
  code (`thread_set_x86_64_compat`), so loads and stores stay plain instructions. The mode never changes within a process.
- **Atomics.** An instruction with `lock` becomes one atomic instruction of arm64 where there is one.
- **NaNs.** Processors with the alternate floating point treat them as x86 does. For M1 and M2, which lack it, the code is made
  otherwise; this has been tried only by turning the feature off on an M6.
- **x87.** Its results are exact to the last bit, in all three precisions. Numbers that are doubles are computed by the
  processor's own arithmetic, others of 80 bits by [short routines on whole numbers](m5-32bit.md#x87). Sines, logarithms and the
  like are software, and so is all x87 in 64-bit code.

---

## Calls between program and Mast

Each DLL of Mast's is a real PE image, so a program can look through it, hook it and read its bytes. Its functions are short:

```asm
mov  r10, rcx          ; as Windows' own system calls begin
nop  word [rax+rax]    ; room for a hook: 14 bytes that can be copied
mov  eax, NUMBER       ; the top bit set: no number of Windows' has that
syscall                ; into Mast
ret
```

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="../assets/docs/m3-call-dark.svg">
  <img src="../assets/docs/m3-call-light.svg" width="100%" alt="A call from translated code into the API. Translated code reaches the syscall of a stub. _mast_direct saves the registers and takes the lock. A thunk turns registers and stack into arguments. The function does the work, in Rattle. _mast_returned looks at the stop flag. Then the lock is given back, the registers are filled, and the program goes on after the syscall. TlsGetValue took 593 nanoseconds through M2's run loop, 130 when called directly, and 97 with loads forwarded.">
</picture>

| Part | How it works | Today |
| --- | --- | :-: |
| **System calls of a program's own** | Real numbers of Windows 11 25H2 reach the same functions | ● |
| **Hooks** | A patched stub runs as the program left it | ● |
| **Thunks** | One for each shape of arguments, made from the [signature table](../signatures/README.md) | ● |
| **Calls back** | Window procedures, threads, COM methods and handlers of the program's, on its own stack | ● |
| **32-bit programs** | The same functions. Arguments are widened, and structures with pointers copied to the other layout | ● |
| **Stack walks** | A program never sees an address of Mast's | ● |

---

## Windows API

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="../assets/docs/signatures-row-dark.svg">
  <img src="../assets/docs/signatures-row-light.svg" width="100%" alt="One row of the signature table has a name, a result, arguments and a status. tools/signatures.py build checks it against its function and makes from it a stub, a thunk, a wrapper, an entry in the database for mast check and a row in the provenance table. 32-bit programs use the same rows.">
</picture>

| Status | Functions | Means |
| --- | --: | --- |
| Conformant | 14 | Tests cover every flag and error that the page documents |
| Implemented | 6,755 | All that its page says, though the tests don't cover it all |
| Partial | 1,910 | Some of it. The code says what is missing |
| Stub | 2,067 | Fails as its page says |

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

<details open>
<summary><b>System</b></summary>

| Subject | How it works | Today |
| --- | --- | :-: |
| **Waits** | Up to 64 objects, any or all. Without a rival no system call is made; shared objects keep their state in mapped memory | ● |
| **Files** | Drives, sharing, locks, deletion while open, change notifications, overlapped I/O, completion ports. No symbolic links are made | ● |
| **Alternate data streams** | A file has only its data | ○ |
| **Registry** | Two layers, keys for 32-bit programs, notifications, private hives | ● |
| **Time and region** | The Mac's clock, zone, region and languages | ◐ |
| **Security** | One user, with an administrator's token for programs that ask for one. Descriptors are answered, and refuse nothing | ● |
| **Services** | Start on demand as processes. BITS, the Task Scheduler and WMI are there | ● |
| **Consoles** | Terminals of the Mac, also as pseudo-consoles | ● |
| **Drivers, raw disks** | Refused as documented | – |

</details>

<details open>
<summary><b>Windows and desktop</b></summary>

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="../assets/docs/m4-window-dark.svg">
  <img src="../assets/docs/m4-window-light.svg" width="100%" alt="How a window works, in four parts. Input: an AppKit event on the main thread becomes a Windows message in the queue of the thread that made the window. Program: on a thread of its own, GetMessage takes the message, the program's window procedure handles it, and DefWindowProc and the controls are Mast's. Picture: GDI draws to a surface in memory, which an NSWindow shows, one for each top-level window, with child windows drawn inside. Mac: panels, clipboard, menu bar icons and the Dock.">
</picture>

| Subject | How it works | Today |
| --- | --- | :-: |
| **Windows, controls, menus** | Mast's own drawing in Mac windows, also across processes | ● |
| **GDI, GDI+, DirectWrite, Direct2D** | On Core Graphics and Core Text | ● |
| **Dialogs** | Files, folders, colors and fonts are the Mac's panels, with a program's own controls below | ● |
| **Clipboard, dragging** | With the Mac, both ways | ● |
| **Notification area, taskbar** | Menu bar and Dock | ● |
| **Several displays, scales, full screen** | As the program asks, while the Mac's display keeps its mode | ● |
| **Input methods** | Type into programs. Programs can't draw the composition themselves | ◐ |
| **Printing** | [The Mac's printers and panels](m6.md#printing), pages as pictures. Not yet tried with a real printer | ◐ |
| **Dark mode, sleep and wake** | Not told to programs | ○ |
| **[VoiceOver](m7.md#voiceover)** | Reads and uses standard controls, and what programs say through UI Automation or `IAccessible`. Not yet tried by a person | ◐ |

</details>

<details open>
<summary><b>COM, network, security, media</b></summary>

| Subject | How it works | Today |
| --- | --- | :-: |
| **COM, OLE, RPC** | Apartments, marshalling, storage, automation, drag and drop | ● |
| **Sockets** | On the Mac's | ● |
| **WinHTTP, WinINet** | HTTP/1.1, HTTP/2, WebSockets, FTP, logins with NTLM. No HTTP/3 and no cache | ● |
| **TLS** | 1.0 to 1.3 on GnuTLS. The Mac decides which certificates are good | ● |
| **Cryptography, signatures** | bcrypt, CryptoAPI, Authenticode of programs, cabinets and packages | ◐ |
| **Installers** | MSI, INF, cabinets, assemblies. No patches (.msp) | ● |
| **Video** | Media Foundation and DirectShow play; nothing is written or captured | ◐ |
| **Speech** | Speaks with the Mac's voices. Doesn't listen | ◐ |
| **.NET Framework** | Mono, by a `mscoree.dll` of Mast's own | ● |
| **WinRT** | Strings, classes that a program brings, and 33 of Windows' own for 64-bit programs: controllers, boxes and maps, addresses, facts of the system, buffers and dispatcher queues | ◐ |
| **.NET 5 and later** | On Microsoft's runtime, once that is installed | ● |
| **WebView2** | Its runtime installs and its engine starts. No program with a page in it was tried | ◐ |

</details>

---

## Bridges

A bridge is an arm64 library that implements DLLs of Windows on a framework of the Mac's. `include/mbi.h` is the whole interface:
the bridge says what types its functions have, and Mast makes the calls, for 64-bit and 32-bit programs.

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="../assets/docs/m5-graphics-dark.svg">
  <img src="../assets/docs/m5-graphics-light.svg" width="100%" alt="Which engine draws what. Direct3D 9 to 12 go to Mullion, whose shaders become AIR, Metal's own code. Direct3D 8 goes to DXVK and then MetalVulkan, by SPIR-V and Metal's language. Vulkan goes to MetalVulkan, OpenGL to WineMetalGL, OpenCL to MetalCL. All end in Metal. If an engine can't start, the next one with the same DLL is tried. MAST_BRIDGES=DXVK chooses DXVK for Direct3D 9 to 11. D3DMetal is for Direct3D 11 and 12 with a person's own copy of Apple's toolkit. All show an NVIDIA GeForce RTX 4080, so games offer DLSS, which runs on MetalFX.">
</picture>

| Program uses | Engine | Today | |
| --- | --- | :-: | --- |
| Direct3D 9 to 12 | Mullion | ● | |
| Direct3D 8; 9 to 11 if chosen | DXVK on MetalVulkan | ● | |
| Direct3D 12 on MetalVulkan, if chosen | VKD3D-Proton | ● | |
| Direct3D 3 to 7, DirectDraw | D7VK on MetalVulkan; Mast's own DirectDraw for plain pictures | ◐ | Test programs, no game yet |
| Vulkan, OpenGL, OpenCL | MetalVulkan, WineMetalGL, MetalCL | ● | |
| Direct3D 11 and 12, optional | D3DMetal | ● | Only with the user's own copy of Game Porting Toolkit 4, for 64-bit programs |
| DLSS Super Resolution | MetalFX | ◐ | Runs in Subnautica 2 with every Direct3D 12 engine, and in BeamNG.drive; CONTROL Resonant offers it. Deadlock doesn't |
| Sound | Mast's audio engine on Core Audio | ● | 32 ms from the program to the output |
| Controllers | Game Controller, SDL 3, IOKit | ◐ | Tested with described and virtual devices, no real one |
| Video, drawing, network, services | Mast's own bridges | ● | |

- The engines are shared with MetalSharp-Wine: their sources are the same repositories, and a change is made once.
- Each is a library of its own in `Bridges/`, with its licence, and can be replaced.
- Nothing of Apple's toolkit is in Mast, and nothing in the alpha may depend on it.

---

## On the Mac

### What is in the package

```text
mast.framework/Versions/A/
  mast                       the framework's C API
  Headers/                   mast.h, and mbi.h and mbi.hpp for bridges
  Libraries/libmast.dylib    translator, runtime and Windows API
  Libraries/Bundled/         FFmpeg, GStreamer, GnuTLS, SDL, libusb
  Helpers/mast-host.app      one for each Windows process
  Helpers/mast-host-game.app the same, for games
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
| `mast_inspect`, `mast_check`, `mast_report_free`, `mast_signer`, `mast_program_icon` | Looking at one before |
| `mast_app_add`, `mast_apps_update` | [Mac apps](launching.md) for programs and games |
| `mast_container_for`, `_open`, `_list`, `_id`, `_name`, `_path`, `_grant`, `_delete`, `_free`, `_list_free` | Containers |
| `mast_capabilities`, `mast_version`, `mast_strerror` | What this Mac and this Mast can do |

`mast_options` has the folder, environment, container, input and output, a view to draw in, and a function that hears of events: ended,
crashed, function missing.

### The command

`mast run`, `inspect`, `check`, `trace`, `debug`, `record`, `replay`, `apps`, `containers`, `doctor` and `version`: see the [technical guide](technical.md#the-command). No user needs it.

### What macOS asks for

- **Two entitlements** for `mast-host`: `com.apple.security.cs.allow-jit`, and `com.apple.developer.cross-architecture-support`, which
  gives pages of 4 KB, the low 4 GB and x86's memory order. The second needs a provisioning profile inside the app.
- **Without the second, Mast stops** with a message. A slower way for such builds is planned for after the alpha.
- **The Mac's own questions**, for the microphone or notifications, stay as they are for any app.

---

## Security and privacy

| A program can reach | By default | How it gets more |
| --- | --- | --- |
| Its container, and its own folder | Read and write | – |
| Other folders of the Mac | Not visible | The user picks one in a file panel. That is remembered |
| Other containers, the Mac's processes | Not visible | Never |
| Network | Allowed | [A switch](m7.md#a-program-without-a-network) keeps a program and all that it starts from it |
| Microphone | The Mac asks | |
| MIDI instruments | None | `MAST_MIDI` |

- **x86 code can't make a system call of macOS.** Pages of the program's are never executable to the Mac. Only what the
  translator wrote is.
- **What comes from outside is checked:** images, registries, shortcuts, packages and cached translations.
- **Nothing is sent.** There is no analytics, no account and no licence check. Programs send what they send.

> [!WARNING]
> Program and runtime share an address space. A program that is written to break out can do what any Mac app without a sandbox can.
> The rules above hold for ordinary programs, not for an attacker.

The answer to that is to run `mast-host` in the App Sandbox. It works: the 4 KB pages, the memory order, JIT and Metal do inside it, and
[`tests/sandbox`](../tests/sandbox) runs programs so.

- **A sandbox by a switch:** ● [`mast run --sandbox`](m7.md#a-program-in-a-sandbox), or `sandbox on` for a game. macOS itself then keeps the
  program, and all that it starts, from everything but its container, its own folder and what the user granted. Every graphics engine
  runs in it.
- **As the default:** ○ [Tried with every suite, and decided against](m7.md#a-program-in-a-sandbox) until a process outside of it makes keys, apps and links for the program.
- **The question before a downloaded program's first start,** with its signer's name: ● see [Starting programs](launching.md).

---

## When something fails

| Tool | What it says | Today |
| --- | --- | :-: |
| `mast check` | Each function that a program imports with its status, the bridges it would load, and a verdict: expected to run, with gaps, or blocked. The exit code is 0, 1 or 2 | ● |
| Missing functions | An app that embeds Mast hears of each that a program calls | ● |
| `MAST_TRACE` | Calls as they happen, all or those named | ● |
| `MAST_JIT_STATS` | What the translator did, and what went to the interpreter | ● |
| Minidumps | Written for a program that asks | ◐ |
| [Crash reports](m7.md#crash-reports) in `~/Library/Logs/Mast` | The exception, registers, calls, threads and DLLs, without the user's name | ● |
| [`mast trace`](m7.md#traces) | The calls of each process in a file of its own | ● |
| [Record and replay](m7.md#record-and-replay) | Each answer of the Mac and the order of threads on a tape, so a failure happens again. Up to the first call of an engine, such as graphics | ◐ |
| Debug server, with x86's registers | [`mast debug`](m7.md#a-debugger-for-a-program), for the Mac's `lldb` | ● |

---

## Speed

Measured on an M6 with macOS 27.4. An M6 is the only Mac at hand; the budgets are to be fixed on the oldest one that is supported.

| What | Aim | Measured |
| --- | --- | --- |
| Boundary of an API call | 30 instructions | About 220, some 20 ns |
| Whole call, `GetCurrentThreadId` | | 58 ns |
| Lock without a rival | No system call | None, 308 to 317 ns |
| Hand-over between threads | One sleep, one wake | 1.00 each, 7.3 µs a round trip |
| New container and first start | 50 ms | 39 ms |
| Later start | 150 ms | 41 ms |
| Program that waits | No wake-up by Mast | 0 in 30 s |
| Steam's first window | | [6 to 7 s](m5.md#how-long-it-takes) |
| Steam's library page | | 8 to 10 s |

But for Steam's, these are M3's figures, from before clang optimized what Rattle's backend writes. That made translating a block some 25 times
faster, 0.7 µs instead of 17.6, so today's calls should cost less than the table says.

**Known costs.** Float code in scalar SSE is checked for zeros, denormals and NaNs before each operation. The first run of a program is mostly
freshly translated. [x87](m5-32bit.md#x87) in 32-bit code takes 1 to 4 ns an operation, a sine 80 ns and an arctangent 110. Nothing here has been compared with Wine by measurement.

---

## Proof and tests

| Claim | Against | Proved |
| --- | --- | --- |
| Blocks of register arithmetic do the same on arm64, for one thread | Both processors' models | ● 4,672 forms |
| All other templates, chaining, the cache | The x86 model | ○ tested: 43,489 cases, 20,000 random runs |
| The interpreter does what x86 does | The x86 model | ○ tested on the same cases |
| The arm64 model is the processor | An M6, LLVM, Arm's specification, the Sail model | ○ tested: 30 million instructions |
| Several threads | Both models | ○ tested on the processor |
| The compiler's arm64 backend | | ○ tested |
| The Windows API | Microsoft's pages | – tested, by design |

What isn't proved is a debt, and a release has to say so. [M2](m2.md#the-simulation-theorem) has the theorem.

| Tests | What they are |
| --- | --- |
| 58 suites | Every part, in 64 and 32 bits where both apply. They need about seven minutes, side by side: [`tools/dev test`](agents.md#tests) |
| Conformance | 2,076 fields of 582 exports, compared with what Microsoft's pages say; one [deviates](deviations.md) on purpose |
| Damage | 120,000 broken images, 12,000 broken programs, 4,000 broken registries, and 120,000 of each kind of file that programs open: no crash of Mast. [It goes on by itself](m7.md#fuzzing) |
| Failing disks | 30 changes to files and registry, each made to fail at every step |
| Real programs | Those of each milestone's exit test |

There is no Windows PC in the project, by the owner's decision, so nothing was compared with Windows side by side.

---

## Milestones

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="../assets/docs/spec-milestones-dark.svg">
  <img src="../assets/docs/spec-milestones-light.svg" width="100%" alt="The milestones in a line. Complete and confirmed: M0 Foundations, M1 First program, M2 Translator, M3 Threads, M4 Windows. In progress: M5 Games, with graphics, sound, 32-bit programs and launchers. Without a date: M6 Breadth, with ARM64, printing and debugging, and M7 First alpha, with the sandbox, replay and a notarised release.">
</picture>

| | Scope | Exit test | State |
| --- | --- | --- | --- |
| [M0](m0.md) | Rattle makes arm64 code; a model of the processor | The model matches Apple silicon; Rattle code reads a program's memory | ● 20 December 2026 |
| [M1](m1.md) | Loader, interpreter, Tier 0, containers | A console program prints and ends with its code | ● 20 December 2026 |
| [M2](m2.md) | Translator, `mast check` | The theorem checks; a compiler and a compressor give correct output | ● 20 December 2026 |
| [M3](m3.md) | Threads, processes, code on disk, speed | Node.js, LuaJIT and PyPy under stress; budgets measured | ● 21 December 2026 |
| [M4](m4.md) | Tier 1, panels, Mac apps, C++ exceptions | Notepad++, PuTTY and 7-Zip open, edit and save from Finder | ● 21 December 2026 |
| [M5](m5.md) | Tier 2, bridges, sound, controllers, [32-bit](m5-32bit.md), launchers, media, Mono | A Direct3D 11 game renders, plays sound and takes a controller; Steam's 32-bit installer runs through | ◐ In progress |
| [M6](m6.md) | Rest of Tier 3, ARM64 images, printing, debugging by programs | Installers and launchers of the corpus complete, and their programs are Mac apps | ◐ In progress |
| [M7](m7.md) | Tier 4, sandbox, record and replay, fuzzing that never stops, notarised release | The corpus starts with no setup on a clean Mac | ◐ In progress |

### M5 today

| Area | State | Open |
| --- | --- | --- |
| **Exit test** | Passes by script: Nidhogg 2 from its start into a match, its picture and sound checked. Steam's installer runs to Finish | The owner hasn't confirmed it. No real controller, no person at the sound |
| **Steam** | Installs, updates, signs in, shows the library, starts games | |
| **Games** | [Eighteen tried](games.md): eight were played, eight more start, two don't | Deadlock's DLSS, God of War Ragnarök, Portal with RTX |
| **Launchers** | Ubisoft Connect, Battle.net and Epic reach their login. Rockstar's signs in and shows its main window | Games from them |
| **Graphics** | Direct3D 3 to 12, Vulkan, OpenGL, OpenCL | Ray tracing in Vulkan |
| **32-bit programs** | Steam, all setups, Portal 2 and Mirror's Edge | |
| **Video** | Test clips | A game that plays one |

---

## The first alpha

Nothing is published, neither source nor programs, until all four hold:

1. Every section of this page is there, but for what is marked as after the alpha.
2. A real program has been run and verified on each graphics and compute API.
3. The release gates pass: proofs or their published debts, tests, budgets, no new step for the user, and no Rosetta.
4. The owner has verified the build and confirmed the release.

| API | Program | Verified |
| --- | --- | :-: |
| Direct3D 9 | Portal 2, 32-bit | ○ |
| Direct3D 10 | Mast's own demo | ○ |
| Direct3D 11 | Subnautica | ○ |
| Direct3D 12 | Diablo II: Resurrected, then God of War Ragnarök | ○ |
| OpenGL | DOOM (2016); Quake 4 for 32 bits | ○ |
| Vulkan | DOOM Eternal | ○ |
| OpenCL | LuxMark | ○ |

How each program's API was found is in the [platform facts](platform-facts.md#the-graphics-api-of-each-alpha-program).

## Not there yet

| What | When |
| --- | --- |
| More of WinRT's own classes, programs with WebView2, fetching .NET 5 and later | M7, Tier 4 |
| Sandbox as the default, with a process outside of it that helps | After the alpha |
| Compatibility table, updates, notarised release | M7 |
| Dark mode, sleep and wake, alternate data streams, composition by programs | No milestone yet |
| Macs or builds without the entitlement | After the alpha |

The small gaps of each part are on the pages of [M1](m1.md#what-later-milestones-take-over), [M2](m2.md#not-yet-done-and-where-it-goes),
[M3](m3.md#not-yet-done-and-where-it-goes), [M4](m4.md#not-yet-done-and-where-it-goes), [M5](m5.md) and
[32-bit programs](m5-32bit.md#what-is-built-and-tested).

---

## Clean room and licences

- Whoever writes core code reads no Wine, no ReactOS and no source of Microsoft's: the [rules](../CLEANROOM.md).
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

## Decisions

<details open>
<summary><b>Settled, and by whom</b></summary>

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
| 32-bit programs | In M5 and not M6, as installers are 32-bit | Owner |
| Translation cache | At most 1 GB, cleared by itself | Owner |
| Direct3D 10 in the alpha | The project's own demo | Owner |
| Reported Windows | 11 25H2, build 26200 | [Microsoft's release information](https://learn.microsoft.com/en-us/windows/release-health/windows11-release-information) |
| Way into Mast | A `syscall` with a number of Mast's own | No real number has the top bit: [platform facts](platform-facts.md#service-numbers) |
| Command and Option keys | Are [the Mac's shortcuts](launching.md#mac-shortcuts), but not in full screen or with raw input | Design |
| What processes share | Files that they map, not a service | Design, since M3 |

</details>

## Risks and open questions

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

- [ ] Do the memory order, flags and sandbox behave the same on M1 to M5?
- [ ] Do a real controller, real speakers and a real display in full screen behave as the scripted ones do?

## Sources

<details>
<summary><b>Pages that this specification rests on</b></summary>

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

</details>

---

[Docs](../README.md#docs) · Next: [Technical guide](technical.md) →
