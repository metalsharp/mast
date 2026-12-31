<sub>[Mast](../README.md) / [Docs](../README.md#docs) / Building Mast</sub>

# Building Mast

**How to build and test Mast, and what is where in this repository.** To change something quickly, read [Building and testing by command](agents.md) too.

| At a glance | |
| --- | --- |
| **Needs** | An Apple silicon Mac with macOS 27, Xcode's command-line tools, Homebrew, Rust, Lean |
| **Builds** | `build/mast.framework`, signed with a certificate and a provisioning profile of your own. [The build for Rosetta 2](rosetta.md) takes free tools alone |
| **Takes** | About 50 minutes for the runtime; `host/build.sh` alone is much quicker |
| **Languages** | Rattle for the core, assembly for the lowest level, C, C++ and Objective-C for what faces the Mac |

**On this page:** [The command](#the-command) · [How it is built](#how-it-is-built) · [Building and testing](#building-and-testing) · [What is where](#what-is-where)

## The command

```sh
build/mast.framework/Helpers/mast run program.exe arguments   # or: inspect, check, trace, debug, apps, containers, doctor, version, help
```

| Command | What it does |
| --- | --- |
| `mast run` | Runs a program and gives its exit code. `--in`, `--container`, `--env` and `--trace` go before the program. With `-linux` it is a [Linux program](linux.md) |
| `mast inspect` | Says what a program is, without running it |
| `mast check` | Lists each Windows function that a program imports and how much of it Mast has. It ends with 0, 1 or 2 |
| `mast trace` | Runs a program, and each of its processes writes its calls to Windows into a file |
| `mast record`, `mast replay` | Runs a program with a tape, and the same again from the tape: see [Record and replay](specification.md#record-and-replay) |
| `mast debug` | Starts a program for the Mac's `lldb`: see [A debugger for a program](specification.md#a-debugger-for-a-program) |
| `mast apps` | Lists the Mac's apps of Windows programs, adds one, or brings them up to date: see [Starting programs](launching.md) |
| `mast containers` | Lists the containers, gives the path of one, or deletes it |
| `mast folders` | Lists the [game folders](containers.md#a-game-with-several-programs) that were added, or says whether a folder can be one |
| `mast doctor` | Looks whether this Mac has what Mast needs |

## How it is built

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="../assets/docs/technical-build-dark.svg">
  <img src="../assets/docs/technical-build-light.svg" width="100%" alt="How build.sh makes mast.framework, in four parts. Tables: tools/signatures.py checks the rows in signatures/ against their functions and makes stub DLLs, thunks, wrappers and the list for mast check. Rattle: the sources in cpu/ and runtime/ go through AnTT, Rattle's checker, and through Mast's arm64 backend and clang, to objects that need no runtime of their own. Native code: host/, bridges/, the engines in src/ and third_party/. Framework: host/build.sh links, gathers and signs, and build/ has mast.framework.">
</picture>

## Building and testing

Clone with the submodule, or fetch it later with `git submodule update --init`:

```sh
git clone --recurse-submodules https://github.com/metalsharp/mast
```

The tools, from Homebrew: `bash coreutils findutils gawk gmp gnu-sed grep elan-init llvm`, with Xcode's command-line tools
and Rust. If Lean should not go to your home folder, set `ELAN_HOME` to another.

**The quick way in** is the [archive for developers](../CONTRIBUTING.md#start-in-minutes) of a release, which has all that takes long to build.

After the first build, [`tools/dev`](agents.md) is the short way: it checks a change in seconds, makes a package for tests in minutes and runs
the suites that the change is for.

`build.sh` builds `build/mast.framework`, and `build.sh test` runs every test after it. Signing needs a certificate
and a provisioning profile, named by `MAST_IDENTITY` and `MAST_PROFILE`: see `host/build.sh`. Without one, [the build for Rosetta 2](rosetta.md) is the way.

<details>
<summary><b>The parts one by one</b></summary>

```sh
tools/build-antt.sh               # Rattle's proof checker, once: 6 minutes
cpu/build.sh && cpu/test/run.sh   # the interpreter, and a comparison with Rattle's x86 model
python3 tools/signatures.py build "$(xcrun -f clang)"   # stub images, thunks and wrappers from the table
api-layer/build.sh runtime        # the runtime: about 50 minutes
host/build.sh                     # the framework, signed
tests/exit/run.sh                 # console programs, from their start to their exit code
tests/conformance/run.sh          # Tier 0 against Microsoft's pages
tests/framework/run.sh            # the C API, containers and layers
runtime/test/run.sh               # files and the registry, with each step made to fail
tests/fuzz/run.sh 2000 1          # damaged programs and registries
tests/corpus/run.sh               # zstd, 7-Zip and Clang against the Mac's own
cpu/test/translator.sh 5000 4     # random runs, translated against interpreted
tests/threads/run.sh 1            # threads, waits, pools, fibers, and the code cache under a guest JIT
tests/processes/run.sh            # child processes, pipes, cmd.exe
tests/sockets/run.sh              # Windows Sockets
tests/stress/run.sh 3             # Node.js, LuaJIT and PyPy, three rounds
tests/gui/run.sh                  # windows, controls, dialogs, the shell, embedding, Mac apps for programs
tests/voice/run.sh                # what VoiceOver finds in windows, hears and does
tests/launching/run.sh            # programs from the internet, their apps, and apps for games of launchers
tests/cxx/run.sh                  # C++ of every Visual C++ runtime from 2005 on
tests/sandbox/run.sh              # an app in the App Sandbox that runs a program
tests/narrow/run.sh               # 32-bit programs: structures and functions against the compiler; both.sh, cxx.sh, crt.sh and patched.c run them
tests/graphics/run.sh             # a program with each graphics engine
tests/audio/run.sh                # also tests/input, media, services, net, drawing, gdiplus: a bridge each; BITS=32 for 32-bit programs
tests/msi/run.sh                  # Windows Installer
tests/setups/run.sh               # what redistributables need: INF files, the assembly cache, reg, regsvr32 and the other small programs
tests/shaders/run.sh              # d3dcompiler_47.dll and versions 33 to 43: reflection, disassembly, the compiler, what Direct3D 9 and 11 draw with its shaders, and what Direct3D 9 draws with each instruction of its shader models
tests/ole/run.sh                  # COM, documents, XML; also tests/system, tests/display, tests/urls
tests/dotnet/build.sh && tests/dotnet/run.sh   # .NET programs on Mono
tests/dotnet10/run.sh             # .NET 10 on Microsoft's runtime
tests/locale/run.sh               # the user's locale and languages, and the keyboard's layout
tests/exit/m5.sh                  # a Direct3D 11 game of your own: picture, sound, controller
tests/exit/m4.sh                  # Notepad++, PuTTY and 7-Zip through Mast.app
tests/speed/budgets.sh            # the speed budgets, measured
tests/speed/kernels.sh            # translated code beside native code of the same C file
api-layer/build.sh api-layer/m0   # a Windows API function in Rattle, to build/m0.o
api-layer/build.sh api-layer/numbers
api-layer/test/run.sh             # calls both from assembly, from C and from many threads
src/mast-rattle/arm64-model/check.sh all 4000000    # the processor model against this Mac
src/mast-rattle/arm64-model/encodings.py            # its encodings against Arm's, see src/mast-rattle/docs/model.md
SPEC=1 src/mast-rattle/arm64-model/check.sh all 4000000   # what it does against Arm's specification, also there
src/mast-rattle/arm64-model/litmus.sh               # and how its threads see each other's memory
```

</details>

## What is where

| Folder | What it has |
| --- | --- |
| `runtime/` | The loader, the NT layer and the Windows API of Tiers 0 and 1, in Rattle, and its tests under fake effects |
| `cpu/` | The interpreter of x86-64 code and the translator to arm64, in Rattle, the decode tables from Rattle's x86 model, the tests, and the simulation theorem in Lean (`cpu/proof`) |
| `host/` | Assembly: mast-host's entry, the guest's threads, the thunks' frame; the C and Objective-C that faces the Mac; and how the framework is put together |
| `linux/` | What [runs Linux programs](../linux/README.md): between LKD, which answers Linux's system calls, and the translator |
| `bridges/` | Native libraries that implement DLLs on the Mac's own frameworks: audio, input, network, drawing, media, services |
| `ios/` | What the core needs for iPhone and iPad: memory, translated code, the start and end of programs, several of them in the one process iOS gives, bridges, windows, input, sound, the internet and videos, and how Mullion is built for iOS, and an app: see [Mast on iPhone and iPad](ios.md). The Mac's build uses none of it |
| `third_party/` | The libraries, fonts and Mono that come along: their pinned sources, builds and licences, see [third_party_licensing.md](../third_party_licensing.md) |
| `include/` | `mast.h`, the framework's C API, and `mbi.h`, the interface of bridges |
| `signatures/` | The signature table: one row for each export of each DLL. See its [README](../signatures/README.md) |
| `resources/` | The system layer's registry and files |
| `tests/` | Conformance tests in C with a runner in Lean, the framework's tests, fuzzing, the translator's programs, real programs (`tests/corpus`, `tests/stress` and `tests/exit`, downloaded to `build/corpus` and `build/downloads`), and the speed budgets (`tests/speed`) |
| `api-layer/` | How Rattle code is compiled, and a test of it |
| `app/` | [Mast's app](../app/README.md), in SwiftUI |
| `readers/` | What is written in [Blood](blood.md) |
| `src/mast-rattle/` | Mast's fork of Rattle: the arm64 compiler backend and the arm64 processor model. A submodule, the repository `mast-rattle`, under Apache-2.0 |
| `src/` | Also the graphics engines, LKD, Mono and the libraries, which `tools/engines.sh fetch` and `third_party/fetch.sh` bring from their own repositories |
| `tools/` | `dev`, the [command for builds and tests](agents.md), `release-pack.sh` and the others for [a release](releasing.md), scripts to set up, and `drawings.py`, which draws the pictures of these pages |
| `.github/` | The release workflow, the forms for issues, and who reviews |
| `docs/` | These pages, and the [Full Mast Specification](specification.md) |
| `assets/` | Pictures, each for light and for dark pages |
| `build/` | All that is generated |

---

← [Full Mast Specification](specification.md) · [Docs](../README.md#docs) · Next: [Building and testing by command](agents.md) →
