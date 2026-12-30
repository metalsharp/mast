<sub>[Mast](README.md) / [Docs](README.md#docs) / Third-party licensing</sub>

# Third-party licensing

What Mast contains, builds from or loads that others wrote, with its licence. Mast's own code (loader, translator, runtime, Windows
API, host, tools, tests, and the bridges in `bridges/`) is © 2026 MetalSharp, under AGPL-3.0-only: [LICENSE](LICENSE). None of Mast's own code comes from the
projects below; [CLEANROOM.md](CLEANROOM.md) has the rules.

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="assets/docs/licensing-map-dark.svg">
  <img src="assets/docs/licensing-map-light.svg" width="100%" alt="What is in mast.framework and its licence. libmast.dylib and the helpers: Mast's own code with Rattle's library in it, AGPL-3.0 and Apache-2.0. Mast's own bridges: AGPL-3.0. The engines Mullion, DXVK, MetalVulkan, WineMetalGL and MetalCL: LGPL, Zlib and Apache-2.0. Bundled libraries such as FFmpeg, GStreamer, GnuTLS, SDL and libusb: LGPL, Zlib and BSD. Mono: MIT, Ms-PL, Zlib and others. Fonts: OFL, Apache-2.0 and Bitstream Vera. Resources/Licenses has the full texts. Apple's D3DMetal and any program or font of Microsoft's are not in it. Every engine and library is a file of its own that can be replaced.">
</picture>

The full texts are in the framework too, in `Resources/Licenses`, put there by [third_party/licences.sh](third_party/licences.sh), and
each engine's in `Bridges/<engine>/LICENSE`. Two longer lists belong to this page:

- [third_party/LICENSES-native.md](third_party/LICENSES-native.md): every native library and font, with version, copyright and address.
- [third_party/wine-mono/LICENSES.md](third_party/wine-mono/LICENSES.md): every part of the Mono image.

**On this page:** [Where everything is](#where-everything-is) · [Engines](#graphics-and-compute-engines) · [Rattle](#rattle-and-the-processors-model) · [Blood](#blood) · [Mono](#mono-and-net) · [Media, TLS, controllers, fonts](#media-tls-controllers-and-fonts) · [Data](#data) · [Build tools](#used-to-build-and-test-and-not-in-the-framework) · [Passing Mast on](#what-this-asks-of-whoever-passes-mast-on)

## Where everything is

All sources are in `src/`, and each comes from a pinned commit or a checksummed archive.

| In `src/` | What | How it gets there |
| --- | --- | --- |
| `mast-rattle` | The Rattle toolchain, Mast's fork | git submodule |
| `mullion`, `metalvulkan`, `metalcl`, `winemetalgl`, `d3dmetal-native` | The graphics and compute engines | `tools/engines.sh fetch`: the public commit in `src/engines.lock`, and Mast's own commits in `src/engines/*.bundle` |
| `wine-mono` | Mono with FNA, FAudio, FNA3D, MojoShader, SDL 3, Windows Forms, WPF, monoDX, System.Speech | `third_party/wine-mono/build.sh` |
| `ffmpeg`, `gstreamer`, `gst-*`, `gnutls`, `sdl2`, `sdl3`, `libusb`, `fonts` and the libraries they need | Media, TLS, controllers, fonts | `third_party/fetch.sh`, by `third_party/sources.txt` |

## Graphics and compute engines

Each is a dylib of its own in `Bridges/`, which anyone can replace.

| Engine | Licence | Copyright | Repository |
| --- | --- | --- | --- |
| Mullion | LGPL-2.1-or-later | Dttdrv, on the work of the DXMT project | https://github.com/dttdrv/mullion |
| MetalVulkan | Apache-2.0, as MoltenVK is; the repository's own files AGPL-3.0 | The Brenwill Workshop Ltd. and MoltenVK's contributors; changes by MetalSharp | https://github.com/metalsharp/MetalVulkan |
| DXVK, on MetalVulkan | Zlib; the parts from Mullion LGPL-2.1-or-later | 2017 Philip Rebohle, 2019 Joshua Ashton, 2019 Robin Kertels, 2023 Jeffrey Ellison; changes by MetalSharp | https://github.com/metalsharp/MetalVulkan, folder `dxvk` |
| VKD3D-Proton, the Direct3D 12 of DXVK's bridge | LGPL-2.1-or-later | Hans-Kristian Arntzen, Joshua Ashton and others, as `Bridges/DXVK/LICENSE` lists; changes by MetalSharp | https://github.com/HansKristian-Work/vkd3d-proton |
| D7VK, the Direct3D 7, 6, 5 and 3 of DXVK's bridge | Zlib | WinterSnowfall, on the work of DXVK's authors | https://github.com/WinterSnowfall/d7vk |
| WineMetalGL | LGPL-3.0-or-later | MetalSharp | https://github.com/metalsharp/MetalSharp-Wine, branch `source/winemetalgl` |
| MetalCL | LGPL-3.0-or-later | MetalSharp | https://github.com/metalsharp/MetalCL |
| D3DMetal's bridge | MIT | 2026 Turing Software LLC; changes by MetalSharp | https://github.com/metalsharp/MetalSharp-Wine, branch `source/d3dmetal-native` |

One more that isn't an engine, in `Helpers/mast-linux.app` alone, which runs [Linux programs](docs/linux.md):

| Part | Licence | Copyright | Repository |
| --- | --- | --- | --- |
| LKD, from voile-lkd | GPL-3.0; some parts Apache-2.0 and MIT, as `Resources/Licenses/lkd` lists | voile-lkd's authors; changes by MetalSharp | https://github.com/metalsharp/MetalSharp-Wine, branch `source/lkd` |

What is built into the engines:

| Part | In | Licence | Copyright |
| --- | --- | --- | --- |
| DXMT | Mullion | MIT, and LGPL-2.1-or-later for its later versions | 2023 Feifan He; 2023-2026 Feifan He for CodeWeavers |
| DXBCParser | Mullion | MIT | Microsoft Corporation |
| Parts of DXVK's utilities | Mullion | Zlib, MIT | 2017 and 2025 Philip Rebohle, 2019 Joshua Ashton |
| LLVM | Mullion, MetalCL | Apache-2.0 WITH LLVM-exception | The LLVM project's contributors |
| NVAPI's headers | Mullion | MIT | 2024 NVIDIA Corporation & Affiliates |
| DirectX headers of mingw-w64 | Mullion, DXVK | By file, see `Bridges/DXVK/LICENSE` | The mingw-w64 project and others |
| SPIRV-Cross | WineMetalGL, MetalVulkan | Apache-2.0 | 2015-2021 Arm Limited and others |
| glslang | WineMetalGL | BSD-3-Clause and others, by file | 2015-2018 Google, Inc., and others |
| Tessellator | WineMetalGL | MIT | Microsoft Corporation |
| Registries of OpenGL and WGL | WineMetalGL | Apache-2.0 | The Khronos Group Inc. |
| x87sidecar | WineMetalGL's source; Mast doesn't use it | MIT | 2025 Lifeisawful |
| Vulkan's and SPIR-V's headers | DXVK, MetalVulkan, MetalCL | Apache-2.0 OR MIT; MIT | 2015-2026 The Khronos Group Inc. |
| dxbc-spirv | DXVK | MIT | 2025 Philip Rebohle |
| libdisplay-info | DXVK | MIT | 2022 The libdisplay-info Contributors |
| cereal | MetalVulkan | BSD-3-Clause | 2013-2022 Randolph Voorhies, Shane Grant |
| Metal Shader Converter, `libmetalirconverter.dylib`: a library of Apple's, as Apple signed it, which is only for converting shaders | MetalVulkan | Apple's own agreement: `Bridges/MetalVulkan/LICENSE.metal-shaderconverter.rtf`, and `ACKNOWLEDGEMENTS.metal-shaderconverter.rtf` | Apple Inc. |
| Metal Shader Converter's headers | MetalVulkan | Apache-2.0 | 2023-2025 Apple Inc. |
| DirectXShaderCompiler, as `libdxbcconverter.dylib` | MetalVulkan | NCSA, and others by file | 2003-2015 University of Illinois at Urbana-Champaign; Microsoft Corporation; others |
| The cores of NGX, `Programs/nvngx.dll`: MetalSharp's own, signed by MetalSharp. NVIDIA's DLSS isn't in them | Mullion, DXVK, D3DMetal's bridge | LGPL-2.1-or-later | MetalSharp, on Mullion's |
| dxil-spirv | DXVK | MIT | 2019-2022 Hans-Kristian Arntzen for Valve Corporation |
| JsonCpp, in the SPIR-V headers' tools | DXVK | MIT or public domain | 2007-2010 Baptiste Lepilleur |
| libclc | MetalCL | Apache-2.0 WITH LLVM-exception | The LLVM project's contributors |
| Parts of PoCL | MetalCL | MIT | 2011-2025 pocl developers |
| SPIRV-LLVM-Translator | MetalCL | NCSA | 2003-2014 University of Illinois at Urbana-Champaign, and others |
| OpenCL's headers | MetalCL | Apache-2.0 | The Khronos Group Inc. |

> [!WARNING]
> **Apple's D3DMetal is not in Mast.** The bridge loads the copy that a person got from Apple in the Game Porting Toolkit, whose
> own licence applies. That licence lets the framework be passed on only whole and unchanged, not commercially, and for use on
> Apple's computers.

## Rattle and the processor's model

Mast's core is compiled with Rattle, and Rattle's library and the tables made from its model of x86 are in `libmast.dylib`.

| Part | Licence | Copyright |
| --- | --- | --- |
| Rattle, AnTT and the model of x86 | Apache-2.0 | 2026 Anthropic PBC; changes by MetalSharp |
| Intel XED's data files, from which the model's opcode maps were adapted | Apache-2.0 | 2016-2024 and 2026 Intel Corporation |
| Definitions of Lean 4's core library | Apache-2.0 | Microsoft Corporation, Lean FRO, LLC, and others |
| Formulas after the Cephes library | The terms in its `readme` | Stephen L. Moshier |
| What Rattle's library took from other projects, such as Rust's standard library, memchr, hashbrown and mimalloc | MIT, Apache-2.0, BSD, Zlib, BSL-1.0 and Unlicense, by file | As `Licenses/rattle/rattle/NOTICE` lists |

## Blood

The readers of compressed files and the text conversions in `readers/` are Mast's own code, compiled with Blood 0.0.19. What Blood's
library adds to them is in `libmast.dylib`.

| Part | Licence | Copyright |
| --- | --- | --- |
| Blood and its library | MIT, text in `Licenses/blood` | Anomaly |
| What Blood took from others | By file, in `Licenses/blood/THIRD-PARTY-NOTICES.md` | As listed there |

## Mono and .NET

`Resources/system/Windows/Mono` runs programs made for .NET Framework. It is Wine Mono 11.3.99, built from commit
`517838d7f2586681c19a6af549fe302af383b546`. It isn't part of Wine and contains none of Wine's implementation of Windows; some of its DLLs have Wine's helpers for debug
messages in them, which are LGPL-2.1-or-later.

| Part | Licence |
| --- | --- |
| Mono, its class library, Microsoft's reference source, CoreFX | MIT |
| Windows Forms, WPF, System.Speech | MIT |
| FNA and FNA.NetStub | Ms-PL |
| FAudio, FNA3D, MojoShader, SDL 3, SDL2-CS, SDL3-CS, zlib | Zlib |
| FNAMF, monoDX, Mono.Cecil, Roslyn | MIT |
| Entity Framework's neighbours: ASP.NET's web stack, Reactive Extensions, RabbitMQ's client | Apache-2.0 |
| BoringSSL | OpenSSL, SSLeay and ISC |
| Boehm's collector | MIT-style |

## Media, TLS, controllers and fonts

| Part | Licence |
| --- | --- |
| FFmpeg 9.1, built without its GPL parts | LGPL-2.1-or-later |
| GStreamer 1.28.10 and its plugins base, good, bad and libav; GLib | LGPL-2.1-or-later |
| GnuTLS 3.8.14, libtasn1, libusb | LGPL-2.1-or-later |
| GMP, Nettle, libunistring | LGPL-3.0-or-later |
| proxy-libintl | LGPL-2.0-or-later |
| SDL 3 and sdl2-compat | Zlib |
| dav1d; Ogg, Vorbis, Theora, Opus; PCRE2; hidapi | BSD |
| libffi | MIT |
| Liberation, Carlito, Selawik, Noto Sans Symbols 2, Inconsolata | OFL-1.1 |
| Caladea | Apache-2.0 |
| DejaVu Sans | Bitstream Vera's and Arev's |

Software of the FFmpeg project is used under the LGPL 2.1. This software is based in part on the work of the Independent JPEG Group.

## Data

| Data | Licence | Copyright |
| --- | --- | --- |
| Unicode Character Database 13.0 and the consortium's mapping tables, from which `tools/text-tables.py` makes the tables of characters and code pages | Unicode-3.0, text in `Licenses/rattle/rattle/library/core/src/third_party/unicode/LICENSE` | Unicode, Inc. |
| Which of Windows' time zones each zone of the Mac's is, from the consortium's CLDR, in `resources/zones.txt` and `runtime/src/zone_names.rt`, which `tools/zones.py` makes | Unicode-3.0, the same text | Unicode, Inc. |
| Microsoft's root certificates, in `host/microsoft-roots.h`, against which signatures of cabinets and packages are checked, and two of them the certificates of Microsoft's servers. They are the files that Microsoft publishes at `www.microsoft.com/pki/certs` | No licence text comes with them | Microsoft Corporation |
| DigiCert Assured ID Root CA and VeriSign Universal Root Certification Authority, in the same file, for the signatures of older programs. They are the files that DigiCert publishes at `cacerts.digicert.com` | No licence text comes with them | DigiCert, Inc. |

## Used to build and test, and not in the framework

Apple's Xcode and SDK; Lean 4 (Apache-2.0), for the proofs; llvm-mingw and mingw-w64 (Apache-2.0 WITH LLVM-exception, ZPL-2.1), for the test programs;
CMake, Meson, Ninja, GNU make; and rustc, for quick test packages that nobody gets. The Windows programs that the test corpus runs are their
owners' and aren't in the repository.

## What this asks of whoever passes Mast on

- **Pass on these texts**: `Resources/Licenses` and the `LICENSE` in each bridge stay with the framework.
- **Offer the sources.** Mast's core is under the AGPL, and FFmpeg, GStreamer, GLib, GnuTLS, GMP, Nettle, libusb, Mullion, VKD3D-Proton, WineMetalGL and MetalCL are
  under the LGPL. This repository has what is needed: the pinned sources, patches and build scripts.
- **LGPL libraries stay replaceable**: they are dylibs of their own. Someone who changes one signs the framework again with an
  identity of their own.
- **Apple's Metal Shader Converter stays as it is**: `libmetalirconverter.dylib` is neither changed nor signed again, and its two texts
  stay beside it.
- **Fonts under the OFL** aren't sold by themselves, and a changed one gets another name.
- **Patents are another matter.** H.264, HEVC, AAC and MPEG-4 part 2 are patented in some countries, and these licences
  don't cover that. Macs decode the first three. VC-1, WMV, WMA and ASF aren't decoded.

> [!NOTE]
> These are the licences as the projects state them, gathered by the people and tools that build Mast. No lawyer has reviewed this page.

---

← [Provenance](PROVENANCE.md) · [Docs](README.md#docs)
