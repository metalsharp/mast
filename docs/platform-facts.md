<sub>[Mast](../README.md) / [Docs](../README.md#docs) / Platform facts</sub>

# Platform facts

What Mast rests on and had to be measured or looked up first: how the Mac's processor and kernel behave, how Windows numbers its services,
and which graphics API the programs of the first alpha use.

What M0 had to confirm, on 20 December 2026. "Here" is an M6 with macOS 27.4.

**On this page:** [What the Mac gives](#what-the-mac-gives) · [Service numbers](#service-numbers) · [All the findings](#all-the-findings) · [Alpha programs](#the-graphics-api-of-each-alpha-program)

## What the Mac gives

<a href="../assets/docs/facts-mac-light.svg"><picture>
  <source media="(prefers-color-scheme: dark)" srcset="../assets/docs/facts-mac-dark.svg">
  <img src="../assets/docs/facts-mac-light.svg" width="100%" alt="Four things that an entitled process gets: pages of 4 KB instead of 16, the lowest 4 GB for the program, x86's memory order on each thread, and x86's flags PF and AF from the processor. All come from the entitlement com.apple.developer.cross-architecture-support, which only a provisioning profile gives. Below, which chips also treat NaNs as x86 does: M1 and M2 no, M3 and M4 yes, M5 by its architecture level, M6 yes.">
</picture></a>

## Service numbers

A program's `syscall` has a number in `eax`. Mast has to tell the numbers of Windows from its own.

<a href="../assets/docs/facts-numbers-light.svg"><picture>
  <source media="(prefers-color-scheme: dark)" srcset="../assets/docs/facts-numbers-dark.svg">
  <img src="../assets/docs/facts-numbers-light.svg" width="100%" alt="The 32 bits of a service number. Windows 11 uses bits 0 to 11 for the index and bits 12 and 13 for the table, and the rest is always 0. Mast's own numbers have the top bit set and the number of the exported function below it. Table 0 has 489 services and table 1 has 1,485, and none has its top bit set.">
</picture></a>

## All the findings

| Fact | Finding | How |
| --- | --- | --- |
| `MAP_JIT` with `MAP_FIXED` | Refused with `EINVAL`, over a reservation and at a free address, with the hardened runtime and without. An address without `MAP_FIXED` is a hint, and it was taken each time here. JIT memory can't be moved with `mach_vm_remap` either. So the code cache asks for its place first and reserves around it | Test here |
| Programs at 4 GB | A program without relocations may want 0x100000000, where every Mac program begins. Apple's linker cuts `-pagezero_size` to 4 GB and refuses another address for `__TEXT`. `tools/move_program.py` moves the linked `mast-host` up by 256 MB before it is signed, and the kernel takes it. `mast.framework` itself is a library and needs none of this | Test here, with `tests/setups/run.sh` |
| Alternate floating point | M1: no. M3 and M4: yes, from the processors' registers. M5: v8.7 in LLVM's list, where the feature is mandatory. M6: yes. M2: no, from what `sysctl` gives on an [M2 Ultra](https://github.com/ggml-org/llama.cpp/pull/10543). `hw.optional.arm.FEAT_AFP` tells at run time, and Mast goes by that | [LLVM](https://github.com/llvm/llvm-project/blob/main/llvm/lib/Target/AArch64/AArch64Processors.td), [register tables](https://github.com/lelegard/arm-cpusysregs/blob/main/docs/apple-m1-features.md), test here |
| NT service numbers | Bits 0 to 11 are the index and bits 12 and 13 the table: 0 is ntoskrnl's and 1 is win32k's. In Windows 11 25H2 ntoskrnl has 0x000 to 0x1E8 (489) and win32k 0x1000 to 0x15CC (1485), with no gaps. A tagged number with its top bit set can't be one of them | [Published tables](https://github.com/j00ru/windows-syscalls) |
| `swpal` is no whole barrier | A write, `swpal` elsewhere and a later read did change places on plain Arm here, and never in the x86 mode. Without that mode `lock` needs `dmb ish` as well | Test here, and the Arm model allows it |
| PF and AF in the x86 mode | Sums and differences set both. `ands` and `bics` set PF and clear AF. `fcmp` clears both. `setf8` and `setf16` set PF and keep AF. `axflag` puts V in PF. `rmif`, `cfinv` and a `ccmp` that doesn't compare keep both, but such an `fccmp` clears them | Test here; `src/mast-rattle/arm64-model` has all of it |

## The graphics API of each alpha program

From the files where the program is on this Mac: what its import table names, or the name it loads by.

| Program | API | Evidence |
| --- | --- | --- |
| Portal 2 | Direct3D 9, 32-bit | `bin/shaderapidx9.dll` imports `d3d9.dll` |
| Subnautica | Direct3D 11 | Not installed here. A player's [log](https://pastebin.com/66Lx4MVM) has `Version: Direct3D 11.0 [level 11.0]`, with no option that forces it |
| Diablo II: Resurrected | Direct3D 12, 64-bit | `D2R.exe` names `d3d12.dll` and `d3d11.dll` |
| God of War Ragnarök | Direct3D 12, 64-bit | `GoWR.exe` names `d3d12.dll` and no other |
| DOOM (2016) | OpenGL, 64-bit | `DOOMx64.exe` imports `opengl32.dll`; `DOOMx64vk.exe` is the Vulkan one |
| DOOM Eternal | Vulkan, 64-bit | `DOOMEternalx64vk.exe` imports `vulkan-1.dll`. Its launcher imports Direct3D 11 and 12 |
| LuxMark 3.1 | OpenCL, 64-bit | `luxmark.exe` imports `opencl.dll`, and `opengl32.dll` for its window |
| Quake 4 | OpenGL, 32-bit | Not installed here. The console [log](https://forums.tomshardware.com/threads/8600gt-quake-4.840997/) of its Windows demo loads `opengl32` and makes a GL context |

`mast check` will confirm each again before the list is fixed.

---

← [Signature table](../signatures/README.md) · [Docs](../README.md#docs) · Next: [Differences from Windows](deviations.md) →
