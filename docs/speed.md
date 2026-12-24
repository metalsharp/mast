<sub>[Mast](../README.md) / [Docs](../README.md#docs) / Speed</sub>

# Speed

**Much of a program's own code runs as fast in Mast as native code does.** Calls and memory cost more. All numbers are from an M6.

<a href="../assets/docs/speed-light.svg"><picture>
  <source media="(prefers-color-scheme: dark)" srcset="../assets/docs/speed-dark.svg">
  <img src="../assets/docs/speed-light.svg" width="100%" alt="Translated code beside native code, as times for the same work with native code at 1. Integers 0.90, doubles, branches and locked additions 0.99, following pointers 1.11, floats in vectors 1.56, writing memory 1.59, reading memory 1.90, a call and its return 3.00.">
</picture></a>

## Calls of Windows

They are arm64 code, so nothing of them is translated. Most cost 20 to 60 billionths of a second.

## Starting

| | Time |
| --- | --: |
| A small program | 0.04 s |
| Steam, to its first window | 6 to 7 s |
| Steam, to its library | 8 to 10 s |

<a href="../assets/docs/steam-start-light.svg"><picture>
  <source media="(prefers-color-scheme: dark)" srcset="../assets/docs/steam-start-dark.svg">
  <img src="../assets/docs/steam-start-light.svg" width="100%" alt="Steam's start in seconds. Until the first window: 12 to 13 with saved code in order of use, 12 to 13 with a code cache of 256 MB, 6 to 8 with the translator optimized, 6 to 7 with the Windows API optimized too. Until the library page: 27 to 28, 18 to 21, 10 to 11, and 8 to 10.">
</picture></a>

## In games

- **The first start is the slowest.** Code and shaders are translated then, and kept.
- **What limits a game** is mostly its own main thread, and then the graphics. [Games](games.md) has the frame rates that were seen.

Measure it yourself, on a quiet Mac:

```sh
tests/speed/kernels.sh
```

More: [Full Mast Specification, Speed](specification.md#18-speed).

---

← [The translator](translator.md) · [Docs](../README.md#docs) · Next: [Full Mast Specification](specification.md) →
