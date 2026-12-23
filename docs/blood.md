<sub>[Mast](../README.md) / [Docs](../README.md#docs) / Blood</sub>

# Blood in Mast

**Where the Blood language could help Mast.** Blood 0.0.19 is the first public release, of 22 December 2026 (<https://github.com/anomalyco/blood/releases/tag/v0.0.19>, MIT).
This is what its own documents say, read on that day, and what follows for Mast. Nothing here has been measured yet.

| At a glance | |
| --- | --- |
| **State** | Not started: it follows the remaining work of M1 to M5 |
| **What Blood is** | A compiled language with effects and a checker of finite models, in its first public release |
| **Where it goes** | Readers of outside data first, models of threads next, new API modules last |
| **Where it doesn't** | The translator and the processor's semantics stay in Rattle; its cryptography isn't used |

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="../assets/docs/blood-places-dark.svg">
  <img src="../assets/docs/blood-places-light.svg" width="100%" alt="Three steps, none of them there yet. First, readers of what comes from outside: cabinets, compound files, RTF, XML and installer tables. Second, models of where threads meet, which stand beside the runtime and not in it. Third, new modules of the Windows API. Readers and new modules meet Rattle through a few functions in C. Rattle keeps the translator, the processor's meaning, the proofs and the API as it is. Blood's cryptography and TLS are not used, as its own authors call them unaudited.">
</picture>

**On this page:** [The four checks](#the-four-checks-of-the-specification) · [For](#what-speaks-for-it) · [Against](#what-speaks-against-it) · [Where it would matter most](#where-it-would-matter-most)

## The four checks of the specification

| Check | What Blood's documents say | Tried in Mast |
| --- | --- | --- |
| arm64 macOS, code that links into a dylib | `--emit staticlib` and `--emit cdylib` for Apple arm64, macOS 15 or newer | no |
| C calling convention | `@export("name")`, `@repr(C)`, a written header | no |
| Memory at computed addresses, under an effect | `std.ffi.Ptr` and `MutPtr` under `needs { std.Unsafe }`, in a local package with `ffi` | no |
| No garbage collector; calls from threads it didn't make | No collector and no hidden counts; libraries export `blood_thread_enter` and `blood_thread_leave` | no |

## What speaks for it

- **Building.** It checks and builds one definition at a time, and remembers. Mast's API layer takes Rattle most of an hour.
- **Effects in the language**: `service`, `layer`, `needs`, `provide`, chosen while compiling. In Rattle, Mast's `Sys` is a trait
  that every function carries as a parameter.
- **`verify`**: every state of a finite model, conformance of an implementation to its model, linearizability, and
  deterministic schedules. Mast has many places where threads meet, and tests that only try them.
- Properties with generated input that shrink to a small case, and fuzzing, for readers of files from outside.

## What speaks against it

- "Early pre-alpha", with no compatibility before 1.0: the version has to be pinned, and an update is work.
- The ownership checker "still accepts some unsafe programs", and there are no proofs about programs. Rattle's contracts and Mast's
  theorems have no counterpart.
- 0.0.19 has a known fault: in `f(p, g(mut p))`, `f` can get `p` as `g` left it. Such calls must not be written.
- **Cryptography and TLS are unaudited, and its authors say not to use them.** Mast keeps the Mac's and GnuTLS's.
- Arithmetic traps when it overflows, and a trap in a library must not end a Windows program's process. How a trap comes
  back to C has to be tried first.
- Maps without a seed: `std.SecureMap` for anything a program can choose.
- A second runtime in the process: its thread caches, its thread-local data and its size.

## Where it would matter most

To be decided by trying, in this order. The translator and the CPU's semantics stay in Rattle, where the proofs are.

1. **Readers of what comes from outside**, which are pure functions of bytes, with nothing of Windows in them: cabinets
   (MSZIP, LZX), compound files, RTF, MSI's SQL and expressions, XML and XPath, the registry's text. Bounds are checked, they can be fuzzed, and
   the interface is a few C functions.
2. **Models of where threads meet**, checked by `verify` beside the runtime and not in it: the locks and wait lists, the
   objects' waits, the thread pool, the translation cache's publishing.
3. **New modules of the API layer**, behind the same C interface as the specification says, once 1 has shown what a call,
   a trap and a foreign thread cost.

---

← [32-bit programs](m5-32bit.md) · [Docs](../README.md#docs)
