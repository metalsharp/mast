# Licences of the Wine Mono image

`third_party/wine-mono/build.sh` builds `wine-mono-11.3.99` from https://github.com/wine-mono/wine-mono, commit
`517838d7f2586681c19a6af549fe302af383b546`. The image holds the parts below. The files named "licence file" are in
`src/wine-mono/`; they are the full texts, and whoever passes the image on has to pass them on with it.

"Upstream" names the project that a part comes from. Many commits are in a copy of that project, from which the part was
fetched: `github.com/wine-mono/` for FNA, FNA.NetStub, winforms, winforms-datavisualization, wpf, monoDX, mono and
reference-assemblies; `gitlab.winehq.org/mono/` for bdwgc, boringssl and corefx; `github.com/mono/` for Mono's other
parts; `github.com/Unity-Technologies/` for libatomic_ops; and the project itself for FAudio, FNA3D, MojoShader,
SDL2-CS and SDL3-CS.

## The parts that Wine Mono adds to Mono

| Part, and its files in the image | Licence | Copyright | Upstream | Commit | Licence file |
|---|---|---|---|---|---|
| Wine Mono itself: the build, `System.DirectoryServices.AccountManagement`, `support/` | MIT | the Wine Mono authors (its `COPYING` names no holder) | https://github.com/wine-mono/wine-mono | `517838d7f2586681c19a6af549fe302af383b546` | `COPYING` |
| FNA: `WineMono.FNA`, `Microsoft.Xna.Framework*` | Ms-PL; parts from Mono.Xna are MIT | 2009-2024 Ethan Lee and the MonoGame Team; 2006 The Mono.Xna Team | https://github.com/FNA-XNA/FNA | `8df26c11a8ab7eca422dacf4e140dbbd25413830` | `FNA/licenses/LICENSE`, `monoxna.LICENSE` |
| LzxDecoder, in FNA | Ms-PL or LGPL-2.1, as its file says | 2003-2004 Stuart Caie; 2011 Ali Scissons | https://github.com/FNA-XNA/FNA | as FNA | `FNA/licenses/lzxdecoder.LICENSE` |
| FNA.NetStub: `WineMono.FNA.NetStub` | Ms-PL | Ethan Lee and the MonoGame Team | https://github.com/FNA-XNA/FNA.NetStub | `68c0af20c386bf70c298a8df9154bd22c5f0ff88` | `FNA.NetStub/LICENSE` |
| FAudio 26.12: `lib/x86*/FAudio.dll` | zlib | 2011-2024 Ethan Lee, Luigi Auriemma, and the MonoGame Team | https://github.com/FNA-XNA/FAudio | `fc207d37223bc93d8e00e0db6f679b289d08e8e3` | `FNA/lib/FAudio/LICENSE` |
| FNA3D 26.12: `lib/x86*/FNA3D.dll` | zlib | 2020-2024 Ethan Lee | https://github.com/FNA-XNA/FNA3D | `bdef55ae4255dfdadcb876dccf5534d4386d2d06` | `FNA/lib/FNA3D/LICENSE` |
| MojoShader, inside `FNA3D.dll` | zlib | 2008-2025 Ryan C. Gordon | https://github.com/icculus/mojoshader | `ad5dff84830c2863c841f4b1f4e3df78c705b383` | `FNA/lib/FNA3D/MojoShader/LICENSE.txt` |
| FNAMF: `lib/x86*/FNAMF.dll` | MIT | 2020-2021 Rémi Bernon for CodeWeavers | part of Wine Mono's FNA | as FNA | the head of `FNA/lib/FNAMF/main.c` |
| SDL 3.4.22: `lib/x86*/SDL3.dll` | zlib | 1997-2026 Sam Lantinga | https://github.com/libsdl-org/SDL | `4efb4a0d95e8187a77f2574d197e6843e483c5bf` (a copy in Wine Mono's own repository) | `SDL3/LICENSE.txt` |
| SDL2-CS, inside `WineMono.FNA.dll` | zlib | 2013-2024 Ethan Lee | https://github.com/flibitijibibo/SDL2-CS | `1eb20e5c690aee9a5188ba9cf06207295c51d935` | `FNA/lib/SDL2-CS/LICENSE` |
| SDL3-CS, inside `WineMono.FNA.dll` | zlib | 2024 Colin Jackson | https://github.com/flibitijibibo/SDL3-CS | `9bdcf5de2af86bf764a9ca3c42821c1a099ef150` | `FNA/lib/SDL3-CS/LICENSE` |
| Windows Forms: `System.Windows.Forms`, `System.Design`, `System.Drawing.Design`, `Accessibility` | MIT | .NET Foundation and Contributors | https://github.com/dotnet/winforms | `96ba65020685d31092045d5fecf70d96d521231c` | `winforms/LICENSE.TXT` |
| `System.Windows.Forms.DataVisualization` | MIT | .NET Foundation and Contributors | https://github.com/dotnet/winforms-datavisualization | `4e1ff0ff0529382d365e1f1632681febe04efb63` | `winforms-datavisualization/LICENSE.TXT` |
| WPF: `PresentationCore`, `PresentationFramework*`, `WindowsBase`, `System.Xaml`, `UIAutomation*`, …; `lib/x86*/wpfgfx_cor3.dll`, `PresentationNative_cor3.dll`, `wmwpfdwhelper.dll` | MIT | .NET Foundation and Contributors | https://github.com/dotnet/wpf | `10c67c9d5216472eb6f2d5ba039989b8a65ba9e9` | `wpf/LICENSE.TXT`, `wpf/THIRD-PARTY-NOTICES.TXT` |
| monoDX: `Microsoft.DirectX*`, `lib/x86*/monodx.dll` | MIT | 2013 Alistair Leslie-Hughes | https://github.com/alesliehughes/monoDX | `7bf8e8f5ecdc6d920a89916b89db8a39d4de7279` | `monoDX/LICENSE` |
| `System.Speech` | MIT | .NET Foundation and Contributors | https://github.com/dotnet/runtime | in Wine Mono's own repository; the commit it was taken from isn't recorded there | the heads of its files |
| Debug helpers of Wine, linked into `FNAMF.dll`, `monodx.dll`, `wpfgfx_cor3.dll` and `PresentationNative_cor3.dll` | LGPL-2.1-or-later | 1993-2020 the Wine project authors | https://gitlab.winehq.org/wine/wine | copies in FNA, monoDX and wpf | `FNA/wine/LICENSE`, `monoDX/wine/LICENSE` |

## Mono

`bin/libmono-2.0-*.dll`, `lib/x86*/MonoPosixHelper.dll`, `lib/x86*/libmono-btls-shared.dll`, `etc/`, and every assembly
in `lib/mono/` that isn't named above. Upstream https://gitlab.winehq.org/mono/mono, commit
`787986268c8c2cef2a04c2ae117e3c2f009a605c`; licence file `mono/LICENSE`, with `mono/THIRD-PARTY-NOTICES.TXT` and
`mono/PATENTS.TXT` (Microsoft's patent promise).

| Part | Licence | Copyright | Upstream | Commit |
|---|---|---|---|---|
| Runtime and class library | MIT | 2001-2003 Ximian, Inc.; 2003-2011 Novell, Inc.; 2011-2012 Xamarin Inc.; Microsoft; the .NET Foundation and Contributors | https://gitlab.winehq.org/mono/mono | `787986268c8c2cef2a04c2ae117e3c2f009a605c` |
| Microsoft's reference source, in the class library | MIT | Microsoft Corporation | https://github.com/microsoft/referencesource | in Mono's repository |
| CoreFX, in the class library | MIT | .NET Foundation and Contributors | https://github.com/dotnet/corefx | `0db899acd534bbd0a13d6554c8f9ac66d2dadd9d` |
| CoreRT, in the class library | MIT | .NET Foundation and Contributors | https://github.com/dotnet/corert | `11136ad55767485063226be08cfbd32ed574ca43` |
| Boehm collector, in the runtime | MIT-style | 1988-1989 Hans-J. Boehm, Alan J. Demers; 1991-1996 Xerox Corporation; 1996-1999 Silicon Graphics; and others | https://github.com/ivmai/bdwgc | `17a5cfb1e779798cd597701c5e1571fbe9571162` |
| libatomic_ops, for the collector | MIT-style (the part that is linked) | Hewlett-Packard and others | https://github.com/ivmai/libatomic_ops | `7e44a3b8dcf457207d6394e4e52e327189155e4f` |
| BoringSSL: `libmono-btls-shared.dll` | OpenSSL and SSLeay licences; ISC for new code | 1998-2011 The OpenSSL Project; 1995-1998 Eric Young; 2015 Google Inc. | https://boringssl.googlesource.com/boringssl | `3e6fe145e23d0fc5e9529702fc28f70851b09af4` |
| zlib 1.2.12, in the runtime and `MonoPosixHelper.dll` | zlib | 1995-2022 Jean-loup Gailly and Mark Adler | https://github.com/madler/zlib | in Mono's repository |
| minizip and Info-ZIP code, in `MonoPosixHelper.dll` | zlib-style; BSD-style (Info-ZIP) | 1998-2010 Gilles Vollant; 1990-2009 Info-ZIP | in Mono's repository | in Mono's repository |
| dlmalloc 2.8.3, in the runtime | public domain | Doug Lea | in Mono's repository | in Mono's repository |
| bsearch of NetBSD, in the runtime | BSD-3-Clause | 1990, 1993 The Regents of the University of California | in Mono's repository | in Mono's repository |
| Mono.Cecil | MIT | 2008-2015 Jb Evain; 2008-2011 Novell, Inc. | https://github.com/jbevain/cecil | `8021f3fbe75715a1762e725594d8c00cce3679d8`; the older copy `33d50b874fd527118bc361d83de3d494e8bb55e1` |
| ASP.NET web stack: `System.Web.Mvc`, `System.Web.Http*`, `System.Web.Razor`, `System.Web.WebPages*`, `System.Net.Http.Formatting` | Apache-2.0 | Microsoft Corporation | https://github.com/aspnet/AspNetWebStack | `e77b12e6cc5ed260a98447f609e887337e44e299` |
| Newtonsoft.Json, in `System.Net.Http.Formatting` | MIT | 2007 James Newton-King | https://github.com/JamesNK/Newtonsoft.Json | `471c3e0803a9f40a0acc8aeceb31de6ff93a52c4` |
| Reactive Extensions: `System.Reactive.*` | Apache-2.0 | Microsoft Open Technologies, Inc. | https://github.com/dotnet/reactive | `b29a4b0fda609e0af33ff54ed13652b6ccf0e05e` |
| `WineMono.RabbitMQ.Client`, `RabbitMQ.Client.Apigen.exe` | Apache-2.0 or MPL-1.1 | 2007-2010 LShift Ltd., Cohesive Financial Technologies LLC., and Rabbit Technologies Ltd. | https://github.com/rabbitmq/rabbitmq-dotnet-client | in Mono's repository |
| IKDASM and IKVM.Reflection: `ikdasm.exe`, in `mcs.exe` | zlib-style | 2002-2011 Jeroen Frijters | https://github.com/jfrijters/ikdasm, https://github.com/mono/ikvm-fork | `f0fd66ea063929ef5d51aafdb10832164835bb0f`, `08266ac8c0b620cc929ffaeb1f23ac37629ce825` |
| Linker: `monolinker.exe`, `illinkanalyzer.exe` | MIT | .NET Foundation and Contributors | https://github.com/mono/linker | `ed4a9413489aa29a70e41f94c3dac5621099f734` |
| Roslyn 3.9.0, as binaries: `csc.exe`, `vbc.exe`, `csi.exe`, `VBCSCompiler.exe`, `Microsoft.CodeAnalysis*`, and the `System.*` DLLs beside them | MIT | .NET Foundation and Contributors (Microsoft Corporation in the files) | https://github.com/dotnet/roslyn | `1c6482470cd219dcc7503259a20f26a1723f20ec` of roslyn-binaries |
| Reference assemblies: `lib/mono/*-api/` | MIT; the empty shell of ICSharpCode.SharpZipLib is GPL-2.0 with the linking exception | Mono's and .NET's authors; SharpZipLib: 2000-2004 Mike Krüger and others | https://github.com/mono/reference-assemblies | `eb33e216f039c0edc4f1406266af3ced6f44be1f` |

SharpZipLib is only there as reference assemblies for compilers; no program loads it from the image.

## What the compiler links in

| Part | Licence | Copyright | Upstream | Version |
|---|---|---|---|---|
| mingw-w64's start-up code and headers, in every native DLL | ZPL-2.1, MIT and public domain, by file | the mingw-w64 project | https://github.com/mingw-w64/mingw-w64 | that of llvm-mingw 20261215 |
| compiler-rt, libunwind and libc++ of LLVM, in the native DLLs | Apache-2.0 with LLVM exceptions | the LLVM project's contributors | https://github.com/llvm/llvm-project | that of llvm-mingw 20261215 |

## Mast's own files

| Part | Licence | Copyright |
|---|---|---|
| `mono-*.exe` and `monow-*.exe` (`third_party/wine-mono/mono.c`), D3DX for WPF inside `wpfgfx_cor3.dll` and for monoDX as `lib/x86*/monodx_d3dx9.dll` (`third_party/wine-mono/d3dx9.c`), `Microsoft.DirectX.dll.config` | AGPL-3.0-only | 2026 MetalSharp |

## Used for the build, not in the image

| Part | Address | SHA-256 |
|---|---|---|
| GNU make 4.4.1 (GPL-3.0-or-later) | https://ftp.gnu.org/gnu/make/make-4.4.1.tar.gz | `dd16fb1d67bfab79a72f5e8390735c49e3e8e70b4945a15ab1f81ddb78658fb3` |
| llvm-mingw 20261215 (Apache-2.0 with LLVM exceptions, and others) | https://github.com/mstorsjo/llvm-mingw/releases/download/20261215/llvm-mingw-20261215-ucrt-macos-universal.tar.xz | `b4351e7d29b9b0a706802a29e9006b0c617e06608d8d781d521d463c783bf46c` |
| libgdiplus 6.2 (MIT) | https://dl.winehq.org/mono/sources/libgdiplus/libgdiplus-6.2.tar.gz | `683adb7d99d03f6ee7985173a206a2243f76632682334ced4cae2fcd20c83bc9` |

Also only for the build: monolite `e209a8c4d1c81da2d5c63bf4fa14bef69a03023b`, api-doc-tools, nunit-lite, xunit-binaries,
vstests. Fetched, but neither built nor in the image: Theorafile `3497e1a3cda1fa1ce79256f20e210fd08aec546f` and
dav1dfile `a1377b49d6b69097357618bde87b0294e32dc313`.
