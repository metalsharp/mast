<sub>[Mast](../README.md) / [Docs](../README.md#docs) / Graphics</sub>

# Graphics

**A game's Direct3D, Vulkan or OpenGL is drawn by Metal.** An engine translates between them. Mast picks one by itself, and you can choose another.

> [!IMPORTANT]
> **Mast is in early development. Expect bugs, crashes and games that don't run yet.** [When something doesn't work](trouble.md) helps.

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="../assets/docs/graphics-dark.svg">
  <img src="../assets/docs/graphics-light.svg" width="100%" alt="Which engine draws what. Direct3D 9 to 12 go to Mullion, whose shaders become AIR, Metal's own code. VKD3D / DXVK / D7VK draws Direct3D 3 to 12, by SPIR-V and Metal's language. Vulkan goes to MetalVulkan, OpenGL to WineMetalGL, OpenCL to MetalCL. All end in Metal. If an engine can't start, the next one with the same DLL is tried. MAST_BRIDGES=DXVK chooses VKD3D / DXVK / D7VK, which by itself draws Direct3D 3 to 8. D3DMetal is for Direct3D 11 and 12 with a person's own copy of Apple's toolkit. All of them show an NVIDIA GeForce RTX 4080, so games offer DLSS, which runs on MetalFX.">
</picture>

## The engines

| Engine | Draws | When to use it |
| --- | --- | --- |
| **Mullion** | Direct3D 9 to 12, for x86 and x64 games | The default |
| **VKD3D / DXVK / D7VK** | Direct3D 3 to 12, by Vulkan | When a game has trouble with Mullion. The default for Direct3D 8 and older |
| **MetalVulkan** | Vulkan | By itself |
| **WineMetalGL** | OpenGL, for x86 and x64 games | By itself |
| **MetalCL** | OpenCL | By itself |
| **D3DMetal** | Direct3D 11 and 12, 64-bit games | Optional, with your own copy of Apple's Game Porting Toolkit 4, or 3 in the version for Rosetta 2 |

**VKD3D / DXVK / D7VK is one engine.** D7VK draws Direct3D 3 to 7, DXVK 8 to 11 and VKD3D-Proton 12, all on MetalVulkan. Its name in commands and files is `DXVK`.

**Several versions of D3DMetal** can be kept, and the app's page **D3DMetal** says which one games use. Mast takes 4.0 beta 4 and later: Apple's
earlier ones have no code for Apple silicon. The version for Rosetta 2 takes the same copy, and earlier ones from 3.0 on. With those a game may miss functions that
Apple added in 4.

**Mullion uses Metal 4 for Direct3D 12 from macOS 26 on**, and Metal 3 below it. `MULLION_D3D12_METAL4=0` chooses Metal 3 there too.

## Choose an engine

For one start, in Terminal, with [the command `mast`](trouble.md):

```sh
MAST_BRIDGES=DXVK mast run game.exe
```

For a game in Steam, in Mast's app on the page **Graphics**, or in [the game's options](launching.md#options-of-a-game-and-which-engine-draws-it).

## DLSS and the graphics card

Games see an **NVIDIA GeForce RTX 4080**, so they offer DLSS. MetalFX does the work.

| | |
| --- | --- |
| DLSS with Direct3D 11, Direct3D 12 and Vulkan | ● |
| Frame generation | ● Tried in Subnautica 2 and CONTROL Resonant |
| DLSS in 32-bit games | – |
| Ray tracing in Vulkan | ◐ On unless you turn it off. Direct3D 12 on VKD3D / DXVK / D7VK has feature level 12_2 with it, and 12_1 without |

## Shaders

Games that compile shaders with Microsoft's `d3dcompiler_47.dll` get Mast's own compiler of the same name. Compiled shaders are kept, so the second start
of a game is smoother than the first.

More: [Full Mast Specification, Bridges and engines](specification.md#14-bridges-and-engines), and its [shader compiler](specification.md#shaders).

---

← [VoiceOver](voiceover.md) · [Docs](../README.md#docs) · Next: [VR headsets](vr.md) →
