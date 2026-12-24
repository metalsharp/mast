<sub>[Mast](../README.md) / [Docs](../README.md#docs) / Graphics</sub>

# Graphics

**A game's Direct3D, Vulkan or OpenGL is drawn by Metal.** An engine translates between them. Mast picks one by itself, and you can choose another.

<a href="../assets/docs/graphics-light.svg"><picture>
  <source media="(prefers-color-scheme: dark)" srcset="../assets/docs/graphics-dark.svg">
  <img src="../assets/docs/graphics-light.svg" width="100%" alt="Which engine draws what. Direct3D 9 to 12 go to Mullion, whose shaders become AIR, Metal's own code. Direct3D 8 goes to DXVK and then MetalVulkan, by SPIR-V and Metal's language. Vulkan goes to MetalVulkan, OpenGL to WineMetalGL, OpenCL to MetalCL. All end in Metal. If an engine can't start, the next one with the same DLL is tried. MAST_BRIDGES=DXVK chooses DXVK for Direct3D 9 to 11. D3DMetal is for Direct3D 11 and 12 with a person's own copy of Apple's toolkit. All of them show an NVIDIA GeForce RTX 4080, so games offer DLSS, which runs on MetalFX.">
</picture></a>

## The engines

| Engine | Draws | When to use it |
| --- | --- | --- |
| **Mullion** | Direct3D 9, 10, 11, 12 | The default |
| **DXVK** on **MetalVulkan** | Direct3D 3 to 11, and 12 with VKD3D-Proton | When a game has trouble with Mullion. The default for Direct3D 8 and older |
| **MetalVulkan** | Vulkan | By itself |
| **WineMetalGL** | OpenGL | By itself |
| **MetalCL** | OpenCL | By itself |
| **D3DMetal** | Direct3D 11 and 12, 64-bit games | Optional, with your own copy of Apple's Game Porting Toolkit 4 |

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
| Frame generation | ● Tried in Subnautica 2 |
| DLSS in 32-bit games | – |
| Ray tracing in Vulkan | ○ |

## Shaders

Games that compile shaders with Microsoft's `d3dcompiler_47.dll` get Mast's own compiler of the same name. Compiled shaders are kept, so the second start
of a game is smoother than the first.

More: [Full Mast Specification, Bridges and engines](specification.md#14-bridges-and-engines), and its [shader compiler](specification.md#shaders).

---

← [VoiceOver](voiceover.md) · [Docs](../README.md#docs) · Next: [Sound, video and controllers](sound-and-controllers.md) →
