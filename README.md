# Mast

Mast runs Windows programs on Apple silicon Macs with macOS 27 or later. It loads them as they are, translates
their x86-64 code to arm64, and answers their Windows API calls with arm64 code of its own. It is a framework
and a library, `mast.framework` and `libmast.dylib`. It uses no Wine code and never Rosetta.

The [specification](https://claude.ai/artifact/SQuGD4Nhe9jnYtd3TM2hGS) is the plan. This repository has milestones
M0 to M4 of it, and most of M5: the foundations; console programs for x86-64 run in containers;
a translator, ahead of time and just in time, with a simulation theorem for its register templates, that runs a
Windows build of Clang, 7-Zip's command line and zstd; and threads, processes, pipes, sockets and guest JIT engines,
which run Node.js with worker threads, LuaJIT and PyPy; and windows, dialogs, the shell and Mac apps for installed
programs, with which Notepad++, PuTTY and 7-Zip open, edit and save. Of M5 there are 32-bit programs, Direct3D 8 to 12, OpenGL, Vulkan
and OpenCL through bridges to Metal, audio, controllers, video, .NET, Windows Installer, and Steam and four other launchers.
[What M0 showed](docs/m0.md),
[what M1 has and lacks](docs/m1.md), [what M2 has and lacks](docs/m2.md), [what M3 has and lacks](docs/m3.md),
[what M4 has and lacks](docs/m4.md), [what M5 has and lacks so far](docs/m5.md), [where windows differ](docs/deviations.md).

```sh
build/mast.framework/Helpers/mast run program.exe arguments   # or: inspect, containers, doctor, version, help
```

| Folder | What it has |
| --- | --- |
| `runtime/` | The loader, the NT layer and the Windows API of Tiers 0 and 1, in Rattle, and its tests under fake effects |
| `cpu/` | The interpreter of x86-64 code and the translator to arm64, in Rattle, the decode tables from Rattle's x86 model, the tests, and the simulation theorem in Lean (`cpu/proof`) |
| `host/` | Assembly: mast-host's entry, the guest's threads, the thunks' frame; the C and Objective-C that faces the Mac; and how the framework is put together |
| `bridges/` | Native libraries that implement DLLs on the Mac's own frameworks: audio, input, network, drawing, media, services |
| `third_party/` | The libraries, fonts and Mono that come along: their pinned sources, builds and licences, see [third_party_licensing.md](third_party_licensing.md) |
| `include/` | `mast.h`, the framework's C API, and `mbi.h`, the interface of bridges |
| `signatures/` | The signature table: one row for each export of each DLL. See its [README](signatures/README.md) |
| `resources/` | The system layer's registry and files |
| `tests/` | Conformance tests in C with a runner in Lean, the framework's tests, fuzzing, the translator's programs, the exit tests of M1, M2 and M3 (`tests/corpus` and `tests/stress`, with programs downloaded to `build/corpus` and `build/downloads`), and the speed budgets (`tests/speed`) |
| `api-layer/` | How Rattle code is compiled, and M0's test of it |
| `src/mast-rattle/` | Mast's fork of Rattle: the arm64 compiler backend and the arm64 processor model. A submodule, the repository `mast-rattle`, under Apache-2.0 |
| `src/` | Also the graphics engines, Mono and the libraries, which `tools/engines.sh fetch` and `third_party/fetch.sh` bring from their own repositories |
| `tools/` | Scripts to set up |
| `docs/` | What each milestone showed, and what was measured or looked up |
| `build/` | All that is generated |

## Building and testing

Clone with the submodule, or fetch it later with `git submodule update --init`:

```sh
git clone --recurse-submodules https://github.com/aaf2tbz/mast
```

The tools, from Homebrew: `bash coreutils findutils gawk gmp gnu-sed grep elan-init llvm`, with Xcode's command-line tools
and Rust. If Lean should not go to your home folder, set `ELAN_HOME` to another.

`build.sh` builds `build/mast.framework`, and `build.sh test` runs every test after it. Signing needs a certificate
and a provisioning profile, named by `MAST_IDENTITY` and `MAST_PROFILE`: see `host/build.sh`. The parts one by one:

```sh
tools/build-antt.sh               # Rattle's proof checker, once: 6 minutes
cpu/build.sh && cpu/test/run.sh   # the interpreter, and a comparison with Rattle's x86 model
python3 tools/signatures.py build "$(xcrun -f clang)"   # stub images, thunks and wrappers from the table
api-layer/build.sh runtime        # the runtime: 3 minutes
host/build.sh                     # the framework, signed
tests/exit/run.sh                 # M1's exit test
tests/conformance/run.sh          # Tier 0 against Microsoft's pages
tests/framework/run.sh            # the C API, containers and layers
runtime/test/run.sh               # files and the registry, with each step made to fail
tests/fuzz/run.sh 2000 1          # damaged programs and registries
tests/corpus/run.sh               # M2's exit test: zstd, 7-Zip and Clang against the Mac's own
cpu/test/translator.sh 5000 4     # random runs, translated against interpreted
tests/threads/run.sh 1            # threads, waits, pools, fibers, and the code cache under a guest JIT
tests/processes/run.sh            # child processes, pipes, cmd.exe
tests/sockets/run.sh              # Windows Sockets
tests/stress/run.sh 3             # M3's exit test: Node.js, LuaJIT and PyPy, three rounds
tests/gui/run.sh                  # windows, controls, dialogs, the shell, embedding, Mac apps for programs
tests/cxx/run.sh                  # C++ of every Visual C++ runtime from 2005 on
tests/sandbox/run.sh              # an app in the App Sandbox that runs a program
tests/narrow/run.sh               # 32-bit programs: structures and functions against the compiler; both.sh, cxx.sh, crt.sh and patched.c run them
tests/graphics/run.sh             # a program with each graphics engine
tests/audio/run.sh                # also tests/input, media, services, net, drawing, gdiplus: a bridge each; BITS=32 for 32-bit programs
tests/msi/run.sh                  # Windows Installer
tests/setups/run.sh               # what redistributables need: INF files, the assembly cache, reg, regsvr32 and the other small programs
tests/shaders/run.sh              # d3dcompiler_47.dll: reflection, disassembly, the compiler, and what Direct3D 9 and 11 draw with its shaders
tests/ole/run.sh                  # COM, documents, XML; also tests/system, tests/display, tests/urls
tests/dotnet/build.sh && tests/dotnet/run.sh   # .NET programs on Mono
tests/locale/run.sh               # the user's locale and languages, and the keyboard's layout
tests/exit/m5.sh                  # M5's exit test, with a game of your own
tests/exit/m4.sh                  # M4's exit test: Notepad++, PuTTY and 7-Zip through Mast.app
tests/speed/budgets.sh            # the speed budgets, measured
api-layer/build.sh api-layer/m0   # a Windows API function in Rattle, to build/m0.o
api-layer/build.sh api-layer/numbers
api-layer/test/run.sh             # calls both from assembly, from C and from many threads
src/mast-rattle/arm64-model/check.sh all 4000000    # the processor model against this Mac
src/mast-rattle/arm64-model/encodings.py            # its encodings against Arm's, see src/mast-rattle/MAST.md
SPEC=1 src/mast-rattle/arm64-model/check.sh all 4000000   # what it does against Arm's specification, also there
src/mast-rattle/arm64-model/litmus.sh               # and how its threads see each other's memory
```

## Rules

[CLEANROOM.md](CLEANROOM.md) says which sources this code may come from. Read it before you write any.

The licence is AGPL-3.0 only: see [LICENSE](LICENSE). Nothing is published, neither source nor programs, before
the first alpha is confirmed.
