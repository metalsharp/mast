# Mast

Mast runs Windows programs on Apple silicon Macs with macOS 27 or later. It loads them as they are, translates
their x86-64 code to arm64, and answers their Windows API calls with arm64 code of its own. It is a framework
and a library, `mast.framework` and `libmast.dylib`. It uses no Wine code and never Rosetta.

The [specification](https://claude.ai/artifact/SQuGD4Nhe9jnYtd3TM2hGS) is the plan. This repository has milestone
M0 of it: the foundations, and no program runs yet. [What M0 showed](docs/m0.md).

| Folder | What it has |
| --- | --- |
| `api-layer/` | Windows API code in Rattle, how it is compiled, and its tests |
| `src/mast-rattle/` | Mast's fork of Rattle: the arm64 compiler backend and the arm64 processor model. A submodule, the repository `mast-rattle`, under Apache-2.0 |
| `tools/` | Scripts to set up |
| `docs/` | What was measured or looked up for M0 |
| `build/` | All that is generated |

## Building and testing

Clone with the submodule, or fetch it later with `git submodule update --init`:

```sh
git clone --recurse-submodules https://github.com/aaf2tbz/mast
```

The tools, from Homebrew: `bash coreutils findutils gawk gmp gnu-sed grep elan-init llvm`, with Xcode's command-line tools
and Rust. If Lean should not go to your home folder, set `ELAN_HOME` to another.

```sh
tools/build-antt.sh               # Rattle's proof checker, once: 6 minutes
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
