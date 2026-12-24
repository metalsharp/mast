<div align="center">
  
<img width="1724" height="588" alt="Mast_Banner" src="https://github.com/user-attachments/assets/748efdf0-4d65-456d-8cfb-01d28e825c57" />




___

<a href="https://github.com/aaf2tbz/mast/releases/tag/v1.0"><img src="https://img.shields.io/github/v/release/aaf2tbz/mast?filter=v1.0-white.svg&style=for-the-badge" alt="Release"></a>
<a href="LICENSE"><img src="https://img.shields.io/badge/License-AGPL--3.0-white.svg?style=for-the-badge" alt="License"></a>
<a href="https://discord.gg/H3YrTQ9ZJU"><img src="https://img.shields.io/badge/Discord-Join%20Chat-white.svg?style=for-the-badge&logo=discord&logoColor=white" alt="Discord"></a> 

</div>

<div align="center">
  
Mast runs Windows programs on Apple silicon Macs with macOS 27 or later. It loads them as they are, translates
their x86-64 code to arm64, and answers their Windows API calls with arm64 code of its own. It is a framework
and a library, `mast.framework` and `libmast.dylib`. It uses no Wine code, and does not rely on FEX or Rosetta.

</div>

___

## How it works

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="assets/how-it-works-dark.svg">
  <img src="assets/how-it-works-light.svg" width="100%" alt="How a Windows program runs in Mast, in five steps. Load: mast-host maps, relocates and binds the program and its DLLs and starts its first thread. Translate: x86 code becomes arm64 code block by block, with x86's registers kept in arm64's. Call: a call of Windows goes through a stub DLL and a thunk to Mast's own function, and its result comes back in rax. Answer: files, the registry, threads, windows and processes are built on what macOS has. Bridge: native libraries pass graphics to Metal, sound to Core Audio, controllers to Game Controller, text to Core Text and network to Network.">
</picture>

## Docs

| Using and building Mast | |
| --- | --- |
| [Technical guide](docs/technical.md) | Commands, what is where in this repository, building and testing |
| [By command](docs/agents.md) | `tools/dev`, one command for builds, tests and trying programs, made for coding agents |
| [The build for Rosetta 2](docs/rosetta.md) | A second build for macOS 15 and later, without a certificate: how to make it, what works in it |
| [Games and programs](docs/games.md) | What was tried with Mast, and how far it came |
| [Starting programs](docs/launching.md) | Double-clicking an `.exe`, apps for games of launchers, ReShade and other mods |
| [Signature table](signatures/README.md) | How each Windows function is described, and how much of it is there |
| [Platform facts](docs/platform-facts.md) | What was measured or looked up about macOS and Windows |
| [Differences from Windows](docs/deviations.md) | Where Mast's windows differ from Microsoft's pages, and why |

| Progress | |
| --- | --- |
| [M0](docs/m0.md) | The arm64 model checked against Apple silicon, and the first Windows function in Rattle |
| [M1](docs/m1.md) | The loader, the interpreter, files and the registry |
| [M2](docs/m2.md) | The translator from x86-64 to arm64 |
| [M3](docs/m3.md) | Threads, child processes, the translation cache and speed |
| [M4](docs/m4.md) | Windows, controls, dialogs, the shell and C++ runtimes |
| [M5](docs/m5.md) | In progress: graphics, sound, controllers, launchers and media |
| [32-bit programs](docs/m5-32bit.md) | How 32-bit x86 programs run, part of M5 |
| [M6](docs/m6.md) | Debugging by programs, printing, ARM64 programs |
| [M7](docs/m7.md) | Crash reports, traces, the sandbox, fuzzing |
| [Blood](docs/blood.md) | What is written in the Blood language, and what it checks |

| Rules and origins | |
| --- | --- |
| [Clean-room rules](CLEANROOM.md) | What Mast's code may and may not come from |
| [Provenance](PROVENANCE.md) | The source of each Windows function in Mast |
| [Third-party licensing](third_party_licensing.md) | What others wrote that Mast contains, and its licences |

## License

The licence is AGPL-3.0 only: see [LICENSE](LICENSE). Nothing is published, neither source nor programs, before
the first alpha is confirmed. Third party licensed packages are noted in `Third Party Licenses`.
