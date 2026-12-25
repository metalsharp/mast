<sub>[Mast](../README.md) / [Docs](../README.md#docs) / Speed</sub>

# Speed

**Much of a program's own code runs as fast in Mast as native code does.** Calls through pointers and memory cost more. All numbers are from an M6.

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="../assets/docs/speed-dark.svg">
  <img src="../assets/docs/speed-light.svg" width="100%" alt="Translated code beside native code, as times for the same work with native code at 1. Integers 0.88, doubles 0.96, branches and locked additions 0.99, ten threads 1.02, a call of a small function 1.06, following pointers 1.10, writing memory 1.60, floats in vectors 1.61, reading memory 1.67, a call through a pointer 2.81.">
</picture>

## Calls of Windows

They are arm64 code, so nothing of them is translated. Most cost 20 to 60 billionths of a second.

## Starting

| | Time |
| --- | --: |
| A small program | 0.04 s |
| Steam, to its first window | 6 to 7 s |
| Steam, to its library | 8 to 10 s |

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="../assets/docs/steam-start-dark.svg">
  <img src="../assets/docs/steam-start-light.svg" width="100%" alt="Steam's start in seconds. Until the first window: 12 to 13 with saved code in order of use, 12 to 13 with a code cache of 256 MB, 6 to 8 with the translator optimized, 6 to 7 with the Windows API optimized too. Until the library page: 27 to 28, 18 to 21, 10 to 11, and 8 to 10.">
</picture>

## In games

- **The first start is the slowest.** Code and shaders are translated then, and kept.
- **What limits a game** is mostly its own main thread, and then the graphics. [Games](games.md) has the frame rates that were seen.

Measure it yourself, on a quiet Mac:

```sh
tests/speed/kernels.sh
```

More: [Performance](performance.md), with the tables beside native code and beside Wine, and [Full Mast Specification, Speed](specification.md#18-speed).

---

← [The translator](translator.md) · [Docs](../README.md#docs) · Next: [Performance](performance.md) →
