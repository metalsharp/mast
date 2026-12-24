<sub>[Mast](../README.md) / [Docs](../README.md#docs) / Kinds of programs</sub>

# Kinds of programs: 64-bit, 32-bit, ARM and .NET

**Mast sees what a program is and runs it the right way.** You don't choose anything.

<a href="../assets/docs/runtimes-light.svg"><picture>
  <source media="(prefers-color-scheme: dark)" srcset="../assets/docs/runtimes-dark.svg">
  <img src="../assets/docs/runtimes-light.svg" width="100%" alt="What runs which kind of program. x86 programs of 64 and 32 bits: Mast's translator, part of Mast. ARM64: the processor itself, nothing is translated. .NET Framework: Mono, part of Mast. .NET 5 or later: Microsoft's runtime, which the program brings or its installer does. Visual C++: Mast's C runtime, or an installed one. A page of WebView2: Microsoft's Edge engine, by its own installer.">
</picture></a>

| Kind | State | What to know |
| --- | :-: | --- |
| **64-bit x86** | ● | Most games of today |
| **32-bit x86** | ● | Older games, and most installers. No DLSS |
| **ARM64** | ◐ | Runs at full speed, as nothing is translated. No DLSS |
| **.NET Framework** | ● | Windows Forms, WPF and XNA. Not programs that mix it with C++ |
| **.NET 5 and later** | ● | .NET 10 was tried. Mast doesn't fetch a runtime that is missing |
| **WebView2** | ◐ | Its runtime installs. No program with a page in it was tried |
| **16-bit, drivers** | – | Can't run |

## How a 32-bit program fits in

It uses the same Windows functions as a 64-bit one. All that it can reach lies below 4 GB, as on Windows.

<a href="../assets/docs/narrow-space-light.svg"><picture>
  <source media="(prefers-color-scheme: dark)" srcset="../assets/docs/narrow-space-dark.svg">
  <img src="../assets/docs/narrow-space-light.svg" width="100%" alt="Where things lie in a 32-bit process. Below 4 GB is what the program can reach: its image and DLLs, heaps, stacks, 32-bit thread and process blocks, stand-ins for objects, and windows onto native memory. Above 4 GB is what it never sees: the runtime's own memory, the 64-bit blocks, converted structures, the bridges and their objects. The limit is 0x7FFE0000, or 0xFFFF0000 for a program marked large address aware.">
</picture></a>

More, in the Full Mast Specification: [32-bit programs](specification.md#8-32-bit-programs), [ARM64 programs](specification.md#9-arm64-programs) and [.NET](specification.md#net-framework).

---

← [Installers and launchers](installers.md) · [Docs](../README.md#docs) · Next: [The translator](translator.md) →
