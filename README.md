<div align="center">
  
<img width="1724" height="588" alt="Mast_Banner" src="https://github.com/user-attachments/assets/748efdf0-4d65-456d-8cfb-01d28e825c57" />




___

<a href="https://github.com/metalsharp/mast/releases/latest"><img src="https://img.shields.io/github/v/release/metalsharp/mast?color=white&style=for-the-badge" alt="Release"></a>
<a href="LICENSE"><img src="https://img.shields.io/badge/License-AGPL--3.0-white.svg?style=for-the-badge" alt="License"></a>
<a href="https://discord.gg/H3YrTQ9ZJU"><img src="https://img.shields.io/badge/Discord-Join%20Chat-white.svg?style=for-the-badge&logo=discord&logoColor=white" alt="Discord"></a> 

</div>

<div align="center">
  
Mast runs Windows programs on Apple silicon Macs with macOS 27 or later. It loads them as they are, translates
their x86-64 code to arm64 with its own translator, and answers their Windows API calls with arm64 code written for Mast from
public documentation. It is a framework and a library, `mast.framework` and `libmast.dylib`, with an app around them.
A second build runs with Rosetta 2 on macOS 15 and later.

</div>

> [!IMPORTANT]
> **Mast is in early development. Expect bugs, crashes and games that don't run yet.** What works today can break tomorrow. [Games that were tried](docs/games.md)
> says how far each came, and a [report](https://github.com/metalsharp/mast/issues/new/choose) of what went wrong helps.

## Get it

| Your Mac | Download |
| --- | --- |
| Apple silicon, macOS 27 or later | `Mast-VERSION-arm64.dmg` |
| Apple silicon, macOS 15 or 26 | `Mast-VERSION-x86_64.dmg`, which runs with Rosetta 2 |

Both are on the [releases page](https://github.com/metalsharp/mast/releases). Open the image and drag Mast into Applications.

With [Homebrew](https://brew.sh), which takes the right one for your Mac:

```sh
brew install --cask metalsharp/tap/mast
```

___

## How it works

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="assets/how-it-works-dark.svg">
  <img src="assets/how-it-works-light.svg" width="100%" alt="How a Windows program runs in Mast, in five steps. Load: mast-host maps, relocates and binds the program and its DLLs and starts its first thread. Translate: x86 code becomes arm64 code block by block, with x86's registers kept in arm64's. Call: a call of Windows goes through a stub DLL and a thunk to Mast's own function, and its result comes back in rax. Answer: files, the registry, threads, windows and processes are built on what macOS has. Bridge: native libraries pass graphics to Metal, sound to Core Audio, controllers to Game Controller, text to Core Text and network to Network.">
</picture>

___

## Docs

Every page is short and has pictures.

### Use Mast

- **[Start a program](docs/launching.md)**: double-click it, games from Steam, mods, choosing options for a game
- **[Mast's app](app/README.md)**: your games in one window
- **[Where a program's files are](docs/containers.md)**: saved games, Steam's folder, drives
- **[VR headsets](docs/vr.md)**: MetalVR and SteamVR
- **[Games that were tried](docs/games.md)**: what works, and how well
- **[When something doesn't work](docs/trouble.md)**: what to try, and where the reports are
- **[What a program may do](docs/safety.md)**: files, network and the sandbox
- **[VoiceOver](docs/voiceover.md)**: Windows programs with the Mac's screen reader

___

### How it works

- **[Graphics](docs/graphics.md)**: Direct3D, Vulkan and OpenGL on Metal, and DLSS
- **[Sound, video and controllers](docs/sound-and-controllers.md)**
- **[Windows and the desktop](docs/windows.md)**: how a Windows program becomes a Mac app
- **[Installers and launchers](docs/installers.md)**: setups, Steam and the others
- **[Kinds of programs](docs/programs.md)**: 64-bit, 32-bit, ARM and .NET
- **[The translator](docs/translator.md)**: from x86 code to arm64
- **[Speed](docs/speed.md)** and **[Performance](docs/performance.md)**: beside native code, and beside Wine with FEX
- **[Full Mast Specification](docs/specification.md)**: all of it in detail, section by section

___

### Work on Mast

- **[Contributing](CONTRIBUTING.md)**: how a change gets in, and the clean-room rules in short
- **[Building Mast](docs/technical.md)**: what you need, the commands, and what is where
- **[Building and testing by command](docs/agents.md)**: `tools/dev`, the quick way
- **[The build for Rosetta 2](docs/rosetta.md)**: for macOS 15 and later, which anyone can build
- **[Mast on iPhone and iPad](docs/ios.md)**: an app for whoever works on it, and how to build it
- **[Making a release](docs/releasing.md)**
- **[Blood](docs/blood.md)**: the parts that are written in it
- **[Signature table](signatures/README.md)**: how each Windows function is described
- **[Platform facts](docs/platform-facts.md)** and **[differences from Windows](docs/deviations.md)**

___

### Rules and origins

- **[Clean-room rules](CLEANROOM.md)**: what Mast's code may and may not come from
- **[Provenance](PROVENANCE.md)**: where each Windows function comes from
- **[Third-party licensing](third_party_licensing.md)**: the work of others in Mast

___

## Contributors

<a href="https://github.com/camhoc"><img src="https://github.com/camhoc.png?size=128" width="44" height="44" alt="camhoc" title="camhoc"></a>
<a href="https://github.com/dttdrv"><img src="https://github.com/dttdrv.png?size=128" width="44" height="44" alt="dttdrv" title="dttdrv"></a>
<a href="https://github.com/himbeles"><img src="https://github.com/himbeles.png?size=128" width="44" height="44" alt="himbeles" title="himbeles"></a>
<a href="https://github.com/jasonkneen"><img src="https://github.com/jasonkneen.png?size=128" width="44" height="44" alt="jasonkneen" title="jasonkneen"></a>
<a href="https://github.com/nunnsy"><img src="https://github.com/nunnsy.png?size=128" width="44" height="44" alt="nunnsy" title="nunnsy"></a>
<a href="https://github.com/selimawn"><img src="https://github.com/selimawn.png?size=128" width="44" height="44" alt="selimawn" title="selimawn"></a>
<a href="https://github.com/all3n1k"><img src="https://github.com/all3n1k.png?size=128" width="44" height="44" alt="all3n1k" title="all3n1k"></a>
<a href="https://github.com/mathiash98"><img src="https://github.com/mathiash98.png?size=128" width="44" height="44" alt="mathiash98" title="mathiash98"></a>
<a href="https://github.com/Sqhh99"><img src="https://github.com/Sqhh99.png?size=128" width="44" height="44" alt="Sqhh99" title="Sqhh99"></a>
<a href="https://github.com/multision"><img src="https://github.com/multision.png?size=128" width="44" height="44" alt="multision" title="multision"></a>
<a href="https://github.com/dartersfloss"><img src="https://github.com/dartersfloss.png?size=128" width="44" height="44" alt="dartersfloss" title="dartersfloss"></a>

___

## License

Mast is free software under the [GNU Affero General Public License, version 3 only](LICENSE). Whoever gives Mast or a changed Mast to
others, or runs one for them over a network, gives them its source too. The parts by others keep their own licences, which
[Third-party licensing](third_party_licensing.md) lists.
