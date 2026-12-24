<sub>[Mast](../README.md) / [Docs](../README.md#docs) / The build for Rosetta 2</sub>

# The build for Rosetta 2

**A second Mast, for macOS 15 and later, that anyone can build without a certificate.** The main build is arm64, translates x86 itself
and needs macOS 27. This one is an x86-64 process that Rosetta 2 runs, and the program's code runs in it as it is, without Mast's
translator. It is at its first stage: console programs, windows, sound, sockets and 32-bit programs work, games don't yet, as the
graphics engines are arm64.

| At a glance | |
| --- | --- |
| **State** | First stage, 24 December 2026 |
| **Runs on** | Meant for macOS 15 and later on Apple silicon. Tried on macOS 27.4 only |
| **Needs to build** | No certificate, no entitlement, no provisioning profile, nothing of the Keychain |
| **A call of the API** | About 400 ns in a 64-bit program, 60 ns with [the shared gs](#two-ways-to-cross), 110 ns in a 32-bit one. The main build: 22 and 45 ns |
| **Compiled by** | rustc, for tests. A build for others has to be [Rattle's own](#rattles-own-compiler) |

**On this page:** [Build it](#build-it) · [How it differs](#how-it-differs) · [Two ways to cross](#two-ways-to-cross) · [What a call costs](#what-a-call-costs) · [Tests](#tests) · [What Rosetta doesn't do](#what-rosetta-doesnt-do) · [Not there yet](#not-there-yet)

## Build it

```sh
host/build-intel.sh                                                     # build/intel/mast.framework and build/intel/Mast.app
tools/dev run --with build/intel/mast.framework PROGRAM.exe             # tries a program, with folders of its own
tests/intel/plain.sh && tests/intel/icon.sh                             # what only this build has
tools/dev test --with build/intel/mast.framework conformance threads    # suites
```

The script looks for all that it needs before it begins, and says what is missing:

| Needs | For | Without it |
| --- | --- | --- |
| Xcode's command-line tools | clang, codesign, python3, the SDK | Nothing builds |
| Rosetta 2, `softwareupdate --install-rosetta` | Running what it makes | Nothing of it starts |
| Rust, with `rustup target add x86_64-apple-darwin` | The runtime | Nothing builds |
| Blood, `tools/blood.sh` | `readers/` | Nothing builds |
| `third_party/build.sh` | Headers of GnuTLS, SDL and FFmpeg, the fonts, SDL for Windows, Mono | Nothing builds |
| mingw-w64, for x86-64 and i686 | Most suites' programs | The package builds, and those suites stop at once |

Every binary gets an ad-hoc signature. `MAST_SIGN_RELEASE` names a certificate for a release, and no other variable is looked at. Memory that
becomes code needs no entitlement under Rosetta, and the main build's one use of the Keychain, the key of its
[translation cache](m3.md), isn't in this build, which translates nothing. `tests/intel/plain.sh` checks both.

The Mac may still ask the person, as for any app: at a program's first notification, its first use of the microphone, and its first look
into folders that macOS protects.

## How it differs

`tools/intel.py` changes a copy of the sources in `build/intel/tree`, each change by the text that it replaces, so the main build's stay as
they are. What is new is in `host/intel/`. Files that both share have a few parts for x86-64, and their arm64 code is the same as without.

| | Main build | This one |
| --- | --- | --- |
| The program's code | Translated by Mast | Runs as it is, under Rosetta |
| Into the runtime | From translated code | The stub jumps through a page behind `KUSER_SHARED_DATA` |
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

- **By default gs changes** with each way in and out, by a call of the Mac's kernel. Everything in the TEB is where programs expect it. Two
  changes are nearly all that a call costs.
- **With `MAST_INTEL_GS=shared` gs stays the Mac's**, and 11 words at its beginning are exchanged with the TEB's: the stack's bounds, the
  fiber, the TEB's address, the thread's numbers, its variables, the PEB and the last error. That is what compilers use by gs. A program
  that reads another place of the TEB by gs itself finds the Mac's there, and one that writes there breaks the Mac's thread. One
  that moves its stack by the TEB's address and then reads the bounds by gs sees the old ones until its next call.

So the second way is six times as fast and right for less. It is an option until more programs were tried with it.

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

What stays in the program's own code is faster than in the main build, and what crosses is slower. `VirtualProtect` changes the Mac's pages here.

## Tests

On 24 December 2026, macOS 27.4, with gs changing by default. 36 of the 41 suites in the first two rows pass whole.

| | Suites |
| --- | --- |
| **Pass** | bridge, broker, confined, crash, crt32, cxx, cxx32, ddraw, debug, display, exit, framework, launching, locale, models, msi, offline, printing, processes, readers, runtimes, sandbox, setups, sockets, threads, urls, and in 64 and 32 bits audio, drawing, gdiplus, net and services |
| **Pass but for a part** | conformance: 2142 fields of 589 exports, 2 differ, [division by zero](#what-rosetta-doesnt-do) by x87 and by SSE. both: only `gate`, which jumps to selector 33h. ole: only `platform`, which wants FFmpeg. system: only `shown`, which looks for the graphics DLLs. gui: a letter was wrong in one of 136 checks in the one run of the suite, and all 136 were right in three runs of that program afterwards |
| **Wait for libraries** | input: only `controllers` fails, for SDL. media, choices, engines, mods, options and shaders load or look for Direct3D |
| **Not run** | graphics, cards, dotnet, corpus, stress, m4 and fuzz. narrow tests tables, not a package. arm and translator are about what this build hasn't got |

In cxx, the part with Microsoft's own redistributables was skipped, as they weren't there. With the shared gs these passed too: audio, gdiplus, net and services in
64 bits, broker, crash, crt32, cxx, debug, locale, msi, offline, processes, readers, setups, sockets and threads, and conformance with the same two
differences.

Several suites look at `build/mast.framework` itself, so a copy of the package goes there first. The host programs of some are compiled for the
Mac's own processor, and two variables make them x86-64:

```sh
cp -Rc build/intel/mast.framework build/intel/Mast.app build/
export TARGET=x86_64-apple-macos15.0 CCC_OVERRIDE_OPTIONS="# +-arch +x86_64"   # the second not for conformance, bridge and those with other compilers
tools/dev test --with build/mast.framework framework exit sandbox confined services64 services32 drawing64 drawing32
```

## What Rosetta doesn't do

Found by tests of its behaviour, `tests/intel/facts.c` among them:

- **32-bit code can't switch to 64-bit code by itself.** A far jump, call or return to selector 33h ends the process, as does loading
  a segment register with Windows' usual numbers, such as 2Bh or 53h. Some protections and tools do that. Mast can't catch it.
- **Real numbers raise no exceptions.** A program that unmasks division by zero gets no exception, from x87 or from SSE.
- **Data that isn't aligned** doesn't fault where x86 says that it must, as with `movaps`.
- **AVX and AVX2 are there only if asked for,** by a variable of Rosetta's that Mast sets for each program. On macOS 15 this wasn't tried.
- **It has an end.** Apple keeps Rosetta as a general tool
  [through macOS 27](https://developer.apple.com/documentation/apple-silicon/about-the-rosetta-translation-environment), so this build is for macOS 15, 26
  and 27, and the main build for what comes after.

## Not there yet

| | What it takes |
| --- | --- |
| **macOS 15** | A Mac with it. The compiler finds no function that is too new for it without a check, but nothing was run there. Files opened inside a folder only (`O_RESOLVE_BENEATH`) and the search for the Mac's thread block are the first to look at |
| **Graphics** | DXVK, Mullion, MetalVulkan, MetalCL, WineMetalGL and D3DMetal are arm64 libraries for macOS 27. Each needs an x86-64 build for macOS 15, and its Metal features need a look, as Metal 4 isn't in macOS 15. Their objects then need the doors that Mast's own bridges have. Apple decides about D3DMetal's x86-64 part and its licence |
| **Media** | `mfplat` and its kin load d3d11.dll, so they wait for graphics |
| **The Mac's bundled libraries** | FFmpeg, GStreamer, GnuTLS, SDL and what they need are arm64: `third_party/build.sh` would build them again for x86-64 and macOS 15. Until then controllers by SDL, TLS through GnuTLS and those codecs are missing |
| **.NET Framework** | Mono's own part for the Mac |
| **ARM64 programs** | Never: Rosetta is for x86-64 processes only |
| **A Mac with an Intel processor** | Not a goal, and not tried |

### Rattle's own compiler

rustc compiles the runtime here, which is for tests: what others get has to be built by Rattle. Read in
`src/mast-rattle/rattle/bootstrap`, not tried:

- Rattle's original backend writes x86-64, but as a whole executable for Linux: with Linux's calls, no object file, no way in from C and
  none out. It keeps every value in memory, so its code is slow.
- `bootstrap/arm64` writes an object for the Mac. Its `optimize.py` reads the backend's words and says what they do as LLVM's IR, which
  clang compiles. Nearly all of that IR belongs to no processor. What is arm64's own: about ten instructions for real numbers written out in
  assembly, the trap, the name of the stack register, and the lines with the processor and the system.
- So the shortest way is the same IR for x86-64, with those places written a second time. The bits of a NaN and a conversion that
  doesn't fit differ between the processors, and need the rules of Rattle's model written out. `RATTLE_OPTIMIZE=0`, which skips LLVM, would
  stay arm64's.
- Nothing of that is proved, as nothing of the arm64 part is.

---

← [Technical guide](technical.md) · [Docs](../README.md#docs) · Next: [Games and programs](games.md) →
