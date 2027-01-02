<sub>[Mast](../README.md) / [Docs](../README.md#docs) / The build for Rosetta 2</sub>

# The build for Rosetta 2

**A second Mast, for macOS 15 and later, that anyone can build without a certificate.** The main build is arm64, translates x86 itself
and needs macOS 27. This one is an x86-64 process that Rosetta 2 runs, and the program's code runs in it as it is. Console programs, windows, sound, media, sockets, 32-bit programs, Direct3D 3 to 12, Vulkan, OpenGL and OpenCL pass Mast's
tests in it, and Steam signs in and shows its pages.

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="../assets/docs/rosetta-two-dark.svg">
  <img src="../assets/docs/rosetta-two-light.svg" width="100%" alt="The two builds of Mast beside each other: the main one, which is arm64, translates x86 code itself and needs macOS 27 and a certificate; and the one for Rosetta 2, which is x86-64, runs the program's code as it is, and needs macOS 15 and no certificate.">
</picture>

| At a glance | |
| --- | --- |
| **State** | Second stage, 24 December 2026: with the graphics engines and the libraries of others |
| **Runs on** | Meant for macOS 15 and later on Apple silicon. Tried on macOS 27.4 only |
| **Needs to build** | No certificate, no entitlement, no provisioning profile, nothing of the Keychain |
| **A call of the API** | About 45 ns in a 64-bit program, 380 ns where [gs changes](#two-ways-to-cross), 110 ns in a 32-bit one. The main build: 22 and 45 ns |
| **Compiled by** | rustc. [Rattle's own compiler](#rattles-own-compiler) can't make it yet |

**On this page:** [Build it](#build-it) · [Libraries and engines](#libraries-and-engines) · [How it differs](#how-it-differs) · [Two ways to cross](#two-ways-to-cross) · [What a call costs](#what-a-call-costs) · [Tests](#tests) · [What Rosetta doesn't do](#what-rosetta-doesnt-do) · [Not there yet](#not-there-yet) · [Rattle's own compiler](#rattles-own-compiler)

## Build it

```sh
host/build-intel.sh                                                     # build/intel/mast.framework and build/intel/Mast.app
tools/dev run --with build/intel/mast.framework PROGRAM.exe             # tries a program, with folders of its own
tools/dev test --with build/intel/mast.framework intel                  # what only this build has: no certificate, an icon
tools/dev test --with build/intel/mast.framework conformance threads    # suites
```

The script looks for all that it needs before it begins, and says what is missing:

| Needs | For | Without it |
| --- | --- | --- |
| Xcode's command-line tools | clang, codesign, python3, the SDK | Nothing builds |
| Rosetta 2, `softwareupdate --install-rosetta` | Running what it makes | Nothing of it starts |
| Rust, with `rustup target add x86_64-apple-darwin` | The runtime | Nothing builds |
| Blood, `tools/blood.sh` | `readers/` | Nothing builds |
| `TARGET=x86_64-apple-macos15.0 third_party/build.sh`, with nasm beside what the main build wants | GnuTLS, SDL, FFmpeg and GStreamer, the fonts, SDL for Windows | Nothing builds. With only the main build's libraries it does, and the package has no `Libraries/Bundled` |
| Mono, `third_party/wine-mono/build.sh` | .NET Framework's libraries | Nothing builds |
| `tools/engines-intel.sh` | [Direct3D, Vulkan, OpenGL and OpenCL](#libraries-and-engines) | The package builds, without them |
| mingw-w64, for x86-64 and i686 | Most suites' programs | The package builds, and those suites stop at once |

Every binary gets an ad-hoc signature. For a release `MAST_SIGN_RELEASE` names a certificate and `MAST_VERSION` its number. Memory that
becomes code needs no entitlement under Rosetta. A release has the hardened runtime, and with it the rights in `host/intel/release.entitlements`:
without `disable-library-validation` macOS doesn't run code from the file that processes share a program's image in. The main
build runs no code of the program itself, and doesn't need it. And the main build's one use of the Keychain, the key of its
[translation cache](translator.md), isn't in this build, which translates nothing. `tests/intel/plain.sh` checks both.

The Mac may still ask the person, as for any app: at a program's first notification, its first use of the microphone, and its first look
into folders that macOS protects.

## Libraries and engines

```sh
TARGET=x86_64-apple-macos15.0 third_party/build.sh                      # build/intel/third_party
LLVM_INTEL=FOLDER tools/engines-intel.sh                                # build/intel/bridges, or name some: mullion, dxvk, ...
host/build-intel.sh                                                     # takes both
```

Both scripts only read `src/`. The first uses the main build's recipes, and those of arm64 are the same text as before, so nothing of the main
build is made again. The second copies each engine's sources to `build/intel/engines`, changes the processor and the oldest system there, puts
the patches of `third_party/patches/engines` on it and runs the engine's own script.

| Engine | Bridge | Patch |
| --- | --- | --- |
| Mullion | Direct3D 9 to 12, NVAPI, DLSS | Waiting without arm64's `isb` and `yield`; which place in a vtable a method has; a program's object as private data in Direct3D 9 |
| MetalVulkan, which is MoltenVK | Vulkan | The program's two kinds of debug functions |
| VKD3D / DXVK / D7VK | Direct3D 3 to 12, DLSS | A method's place in a vtable; private data in Direct3D 8 and 9 |
| WineMetalGL | OpenGL, GLU | A 64-bit number that is too large for `glGet` becomes the largest and not the smallest |
| MetalCL | OpenCL | None |
| D3DMetal | Direct3D 11 and 12, NVAPI, DLSS, with your own copy of Apple's Game Porting Toolkit 3 or 4 | None |

An engine may run a function of the program's that nothing told Mast of. The main build notices that. Here the function would just run, with its arguments in
the wrong places. So an engine has to say so first, with `object_from_program` or `call_program` of `mbi.h`: that is what the patches about
private data and debug functions do.

**D3DMetal's x86-64 code has Windows' calling convention**, unlike the other engines'. Its bridge says so with a `%` before a function's types, see
[`mbi.h`](../include/mbi.h), and Mast passes the arguments that way in both directions.

**DLSS and Apple's shader converter work here.** The engines' core for NVIDIA's NGX, which their CI signs, is a Windows DLL for x86-64, and Apple signed Metal Shader Converter for both
processors. Both go into the package as they are, with their signatures. MetalVulkan's own converter from DXBC has an x86-64 part too.

### What macOS 15 hasn't got

The engines are compiled for macOS 15.0, and ask before they use what came later. On macOS 15 they do without this, by their code; nobody has seen it there:

| | Missing before macOS 26 |
| --- | --- |
| Mullion | Tiled resources, the depth bounds test, DLSS ray reconstruction and frame generation, Metal 4's queue and counters. It uses Metal 3 by itself |
| MetalVulkan and VKD3D / DXVK / D7VK on it | Sparse resources, the depth bounds test, the bias of samplers' levels, Metal's language 4 with ray tracing's intersection buffers, ray reconstruction |
| WineMetalGL | Sparse textures |
| MetalCL | Nothing that the compiler sees |

`tests/intel/system.py SDK PACKAGE` compares what the package's binaries need with an SDK of macOS 15. The 80 binaries of 24 December need nothing that the
15.5 SDK lacks, without a check. Such calls come in easily: libusb, GLib and GnuTLS had taken `pipe2` and `strchrnul` from the newer SDK by themselves.

## How it differs

`tools/intel.py` changes a copy of the sources in `build/intel/tree`, each change by the text that it replaces, so the main build's stay as
they are. What is new is in `host/intel/`. Files that both share have a few parts for x86-64, and their arm64 code is the same as without.

| | Main build | This one |
| --- | --- | --- |
| The program's code | Translated by Mast | Runs as it is, under Rosetta |
| Into the runtime | From translated code | The stub jumps through a page behind `KUSER_SHARED_DATA`. ntdll's system calls have Windows' own bytes, whose `syscall` comes as a signal and takes some 20 µs, and more in several threads |
| The TEB, 64 bits | One load from the thread's records | gs, see below |
| 32-bit code | Translated | Runs behind a descriptor for flat 32-bit code. fs has one for each thread's TEB, and a far call leads out |
| Memory protection | The translator checks each access | The Mac's own pages, which have 4 KB here, and its signals |
| Native code and the program's | Can't be mistaken for each other | Could call each other directly with the wrong convention: vtables and function pointers that both see are [doors](#doors) |
| Programs at their usual address | A segment set aside | The same, with the host itself at 8 GB and no zero page |

### Doors

A bridge's object has a vtable that the program reads, and a program gives callbacks to a bridge. In the main build either call ends in
the translator. Here both are x86-64, with different conventions, and nothing would stop the wrong one. So what stands there is a door,
which sees by the return address who calls and leads to the right side. Functions and objects inside structures get theirs for the length
of the call, by the descriptions that 32-bit programs need anyway.

## Two ways to cross

A 64-bit program finds its TEB by gs, and the Mac's functions find their thread by it too.

- **By default gs stays the Mac's**, and 11 words at its beginning are exchanged with the TEB's: the stack's bounds, the fiber, the TEB's
  address, the thread's numbers, its blocks of variables, the PEB and the last error. That is what compilers use by gs.
- **With `MAST_INTEL_GS=own` gs changes** with each way in and out, by a call of the Mac's kernel. Everything in the TEB is where programs
  expect it. Two changes are nearly all that a call costs: about 380 ns instead of 40.

A program that sets an instrumentation callback (`NtSetInformationProcess`, class 40) gets a gs of its own from then on, each thread as it
next comes back from a call (`mast_intel_own_gs`, `tests/threads/callback.c`). Such a callback keeps where it came from in the TEB by gs, at
2D8h and 2E0h, and reads it by the TEB's address. Diablo II: Resurrected does.

The first 64 variables of `TlsAlloc` are read by gs too, by the code that Mono makes, for one. In the TEB they are where the Mac has the
values of 64 keys of `pthread_key_create`. Mast takes these keys as it starts, so that nobody else writes there, and keeps the variables in
both places (`take_slots` in `host/intel/signals.c`, `tests/threads/slots.c`). Where it can't have the keys, gs changes.

What the default is not right for: a program that reads yet another place of the TEB by gs itself finds the Mac's there, and one that writes
there breaks the Mac's thread. One that sets a variable by gs itself doesn't find it with `TlsGetValue`. One that moves its stack by the TEB's
address and then reads the bounds by gs sees the old ones until its next call. For such a game: `set MAST_INTEL_GS=own` in its entry of
`choices.conf`, or `MAST_INTEL_GS=own` in the environment.

The way back into the program is a jump, to where the call goes on, which `SYSCALL` leaves in rcx. `IRETQ`, which can restore everything at once, is
only for an exception, a step and 32-bit code. Where a callback begins is written below its stack pointer, where Windows lets nobody keep
anything, and a jump reads it from there. **Under Rosetta threads wait for each other at it**: 8 ns
in one thread, 51 in each of two, 111 in each of four. In Deadlock, which calls from a dozen threads, the main thread spent three
quarters of its time there.

A function of a bridge's, such as a method of Direct3D, is called without the runtime's lock, as in the main build, and so are the C runtime's
functions of mathematics. 32-bit programs' calls don't take the lock either, but threads still wait for each other on the way back into 32-bit
code: no other instruction that goes there is faster than `IRETQ`. By default, in each of so many threads:

| | 1 | 2 | 4 |
| --- | --- | --- | --- |
| With a jump and the lock | 43 | 177 | 607 |
| With a jump, without the lock | 38 | 42 | 48 |
| The main build | 25 | 21 | 22 |

## What Rosetta does at a signal

- **A guard page in the middle of a function's first pushes ends the process.** Rosetta makes one step of them, and can't stop within it: "unexpectedly need to EmulateForward".
  So a thread's and a fiber's whole stack is there from the start in this build. It costs addresses, not memory.
- **A `syscall` is passed over** when another thread stops this one right there, about once in 200,000 stops. One that ran leaves in rcx where it goes on, so one that didn't
  is known by that, and runs again.
- **Two signals at once**, a fault of the program's and the one that stops the thread, come one after the other: the second one finds the thread on its way out. A fault's
  instruction runs again, a system call or a breakpoint is what the thread stops for.

- **The registers of x87 come by their numbers**, and not from the top of the stack on as `FXSAVE` has them.

`tests/threads/meet.c` has all four.

`KUSER_SHARED_DATA` has clocks that somebody has to move. A thread does it for a second after the first read, and then the page can't be read
until the next one asks, by a fault. So a program that sleeps doesn't wake the Mac. `tests/intel/clock.c` looks at it.

## What a call costs

In nanoseconds, the best of seven rounds, on an M6 with macOS 27.4, with other work on the Mac:

| | 64-bit, default | 64-bit, shared | 64-bit, main build | 32-bit | 32-bit, main build |
| --- | --- | --- | --- | --- | --- |
| `SetEvent` | 379 | 64 | 24 | 106 | 45 |
| `WaitForSingleObject` | 401 | 96 | 37 | 162 | 60 |
| `GetSystemMetrics` | 376 | 59 | 21 | 112 | 39 |
| `sin` of msvcrt | 385 | 66 | 43 | 160 | 78 |
| `qsort`, one callback | 893 | 191 | 144 | 325 | 203 |
| `VirtualProtect` | 897 | 599 | 29 | 808 | 52 |
| `HeapAlloc` and `HeapFree` | 6 | 8 | 28 | 12 | 45 |
| `GetLastError` | 1.3 | 1.6 | 5.3 | 1.3 | 2.6 |

**The mode of real numbers changes only if it has to.** MXCSR is the processor's FPCR under Rosetta, and a write to that waits until all that the thread has begun
is done. So Mast writes it only when the program's differs from the Mac's, and a function of a bridge's runs in the program's, as Direct3D does on Windows, unless the
program rounds in another way than to the nearest. In a loop that multiplies a matrix and calls Direct3D 12, with tiny numbers as 0, a call takes 42 ns
and not 76. `tests/intel/mode.c`.

What stays in the program's own code is faster than in the main build, and what crosses is slower. `VirtualProtect` changes the Mac's pages here.

## Tests

On 24 December 2026, macOS 27.4, with gs changing by default, on the package with libraries and engines, but for the third row:

| | Suites |
| --- | --- |
| **Pass** | bridge, broker, choices, confined, crash, crt32, cxx, ddraw, debug, display, engines, exit, framework, gui, input, intel, locale, mods, msi, offline, ole, options, processes, readers, runtimes, sandbox, setups, shaders, sockets, system, threads, and in 64 and 32 bits audio, drawing, media, net and services; gdiplus in 64 |
| **Pass but for a part** | conformance: 2142 fields of 589 exports, 2 differ, [division by zero](#what-rosetta-doesnt-do) by x87 and by SSE. both: only `gate`, which jumps to selector 33h |
| **Passed before the engines were in, not run again** | cxx32, gdiplus in 32 bits, launching, models, printing, urls |
| **Not run** | graphics, cards, dotnet, corpus, stress, m4 and fuzz. narrow tests tables, not a package. arm and translator are about what this build hasn't got |

The engines' own programs, in `mast-tests` of each: what `calls9` to `calls12` print through Mullion is what they print in the main build, but for
one line about a monitor, and the main build's output is two days older than that program. Through every engine, 64-bit and 32-bit programs print the same.
Direct3D 3 to 7 draw their frames in both widths, and the triangles of Direct3D 8 to 12, Vulkan and OpenGL have the right colours. Ray tracing and OpenCL's sums are right too. DLSS makes a better picture
than enlarging, by both engines, with the bridges' own core. With the signed core `dlss11` and `dlss12` stop at a check of an unknown parameter's
name, as they do in the main build.

On 25 December 2026, D3DMetal 4.0 beta 4 in this build: the triangles of Direct3D 11 and 12 have the right colours, ray tracing's too. The card's name, Reflex
and hooked methods are as they should be, all calls of `calls12` pass, and DLSS gives the same picture as in the main build, by both versions of Direct3D.
Version 4.0 beta 3, which has no arm64 code, loads and draws as well. It lacks what beta 4 added: `ID3D12Device3::OpenExistingHeapFromAddress` gives `E_NOTIMPL`, where
`calls12` stops, and there is no Direct3D 11 on 12. Version 3 itself hasn't been tried with this build yet.

In cxx, the part with Microsoft's own redistributables was skipped, as they weren't there. With the shared gs these passed at the first stage: audio, gdiplus, net and services in
64 bits, broker, crash, crt32, cxx, debug, locale, msi, offline, processes, readers, setups, sockets and threads, and conformance with the same two
differences.

Several suites look at `build/mast.framework` itself, so in a checkout without the main build a copy of the package goes there first:
`cp -Rc build/intel/mast.framework build/intel/Mast.app build/`, and then `--with build/mast.framework`. `tools/dev test` sees that a package is
x86-64, and has the suites' own programs for the Mac compiled for that.

## What Rosetta doesn't do

Found by tests of its behaviour, `tests/intel/facts.c` among them:

- **Code can't change between 32 and 64 bits by itself.** A plain far jump, call or return to selector 23h or 33h ends the process, as does loading
  a segment register with Windows' usual numbers, such as 2Bh or 53h. Some protections and tools do that. Mast can't catch it.
  With a prefix that says nothing there, `F2` or `F3`, Rosetta reports the instruction instead: then Mast makes the jump, and a 64-bit program's
  32-bit code runs behind the descriptor that 32-bit programs have. It goes on at 0 behind the last byte below 4 GB, as on a processor.
- **Real numbers raise no exceptions.** A program that unmasks division by zero gets no exception, from x87 or from SSE.
- **Single steps and two exceptions are Rosetta's own.** A repeated string instruction is one step, `icebp` is an unknown instruction, and
  a move of a control register that there isn't is a privileged one.
- **The debug registers don't stop a program.** Rosetta ends the process at a breakpoint for data, so Mast sets none, and a debugger's or a protection's wait in vain.
- **The time stamp counter runs at 1 GHz,** while the registry says 3.2 GHz, as games compare that with what they need.
- **Data that isn't aligned** doesn't fault where x86 says that it must, as with `movaps`.
- **AVX and AVX2 are there only if asked for,** by a variable of Rosetta's that Mast sets for each program. On macOS 15 this wasn't tried.
- **It has an end.** Apple keeps Rosetta as a general tool
  [through macOS 27](https://developer.apple.com/documentation/apple-silicon/about-the-rosetta-translation-environment), so this build is for macOS 15, 26
  and 27, and the main build for what comes after.

## Not there yet

| | What it takes |
| --- | --- |
| **macOS 15** | A Mac with it. The compiler finds no function that is too new for it without a check, but nothing was run there. Files opened inside a folder only (`O_RESOLVE_BENEATH`) and the search for the Mac's thread block are the first to look at |
| **Games** | Deadlock was played. What a [call costs](#what-a-call-costs) shows most in games with many small calls |
| **.NET Framework** | Mono's own part for the Mac |
| **ARM64 programs**, ARM64EC programs and DLLs | Never: Rosetta is for x86-64 processes only. Mast says that its arm64 build runs them |
| **A Mac with an Intel processor** | Not a goal, and not tried |

## Rattle's own compiler

rustc compiles the runtime here. For Rattle to do it, this is the plan, from reading
`src/mast-rattle/rattle`. Nothing of it is written.

**The way.** `bootstrap/arm64` compiles Rattle to arm64 instructions, `optimize.py` reads those and writes what they do as LLVM's IR, and clang
compiles that. The IR belongs to no processor but for a few places. So the arm64 instructions stay as the step in between, for this build too, and
the same IR goes to clang for x86-64. Rattle's original backend is no shortcut: it writes x86-64, but whole programs for Linux, with no way in from C or out to it, every
value in memory, and without `sqrt`, `mul_add` and the conversions between integers and real numbers.

| File | Now | What changes | Lines, about | Days |
| --- | --- | --- | --- | --- |
| `bootstrap/arm64/optimize.py` | 854 lines | The table below | 90 | 2 |
| `bootstrap/arm64/assemble.py` | 350 | The target for clang (line 299). `RATTLE_OPTIMIZE=0` (from line 311) writes arm64's own code and is refused for x86-64, so the entry stubs (from line 200) stay as they are | 15 | ½ |
| `bootstrap/arm64/forward.py`, `src/*.antt` | 297 and 1,982 | Nothing: `forward.py` is for `RATTLE_OPTIMIZE=0` only, and the instructions are the same | 0 | 0 |
| `reference/stage0/stage0.sh` | 226 | `TARGET=x86_64-macos` takes arm64's way at lines 38 and 204, and is handed on | 5 | ¼ |
| `api-layer/build.sh` | main tree | `TARGET` isn't fixed to arm64, and the working folder has its name | 10 | ¼ |
| `tools/intel.py`, `host/build-intel.sh` | main tree | `RUNTIME=rattle` builds the changed tree with that instead of `tools/quick.py`. The six functions named `$INODE64` on x86-64 are in its import list already | 25 | ½ |
| Tests | | Each instruction of `optimize.py` for real numbers against arm64's, on chosen and random operands; the `numbers` program and conformance with rustc's build and Rattle's | 250 | 2 |
| Finding what is wrong | | The suites of this page on the result | | 3 to 5 |

So about 400 lines and two weeks, with the risk in the last two rows.

**In `optimize.py`:**

| Lines | What | For x86-64 |
| --- | --- | --- |
| 28, 818, 842 | The processor, the target, the name of the stack register | `x86-64-v2`, which every Rosetta has; `x86_64-apple-macosx15.0.0`; `rsp` |
| 304 | `scvtf`, `ucvtf` | `sitofp`, `uitofp` |
| 307 | `fcvtzs`, `fcvtzu`: what doesn't fit becomes the nearest limit, a NaN 0 | `llvm.fptosi.sat`, `llvm.fptoui.sat`, which say just that. x86's instruction alone gives the smallest integer: WineMetalGL had that fault |
| 314 | `fmul`, `fdiv`, `fadd`, `fsub` | The same as SSE's instructions in assembly, with their two operands |
| 319 | `fmov`, `fabs`, `fneg`, `fsqrt` | Masks of bits for the first three, `sqrtsd` and `sqrtss` |
| 322, 324 | `fcvt` between the two sizes | `cvtss2sd`, `cvtsd2ss` |
| 326 | `fcmp` and the flags | LLVM's `fcmp`, and the four flags put together from it, as `condition` reads them |
| 330 | `fmadd`, rounded once | `llvm.fma`, which calls the Mac's `fma` where the processor has no such instruction |
| 820 | `brk` with a number | `ud2`, with the number behind it for whoever reads a crash |
| 755 to 813 | C's functions, all of whose results are 64 bits | Only 32 are certain: a `bool` or `u8` that comes back has to be cut to its size, by a new letter in the import list. LLVM does the rest of the calling convention |

**What isn't settled:**

- **The bits of a NaN.** x86 makes a negative one where arm64 makes a positive, and picks another operand's when both are NaN. A program of
  Windows expects x86's, so here the processor is right and the main build has to imitate it. Whether Rattle's own rules leave it open has to be read
  in its library's documentation and its tests before line 314 is written.
- **How long it takes.** The main build's runtime takes 50 minutes, nearly all for the step before `optimize.py`. The changed sources can't share the results,
  as their functions have other numbers. If `tools/intel.py`'s 24 changes to the runtime's sources became one constant that clang sees as `RATTLE_TARGET`, both builds could use
  one run.
- **Proof.** Nothing here is proved, as nothing of the arm64 part is.

---

← [Building and testing by command](agents.md) · [Docs](../README.md#docs) · Next: [Mast on iPhone and iPad](ios.md) →
