<sub>[Mast](../README.md) / [Docs](../README.md#docs) / Blood</sub>

# Blood in Mast

**What is written in the Blood language, and what it checks.** Mast is written in Rattle. Blood 0.0.19, of 22 December 2026
(<https://github.com/anomalyco/blood/releases/tag/v0.0.19>, MIT), does two things beside it: small functions that go over many bytes, and
models of where threads meet.

| At a glance | |
| --- | --- |
| **In the package** | Readers of cabinets (MSZIP, LZX), conversions between UTF-16, UTF-8 and code pages, comparing text, rows of pixels for GDI |
| **In the tests** | Five models, of the code table, the critical section, the slim lock, `WaitOnAddress` and stopping a thread |
| **Not there yet** | Readers of compound files, RTF, XML and installer tables |
| **Where it doesn't go** | The translator and the processor's semantics stay in Rattle; its cryptography isn't used |

<a href="../assets/docs/blood-places-light.svg"><picture>
  <source media="(prefers-color-scheme: dark)" srcset="../assets/docs/blood-places-dark.svg">
  <img src="../assets/docs/blood-places-light.svg" width="100%" alt="Where Blood is in Mast. There: readers of cabinets, text conversions and comparing, and models of where threads meet, which stand beside the runtime. Not there yet: readers of compound files, RTF, XML and installer tables. Readers and text meet Rattle through a few functions in C. Rattle keeps the translator, the processor's meaning, the proofs and the API. Blood's cryptography and TLS aren't used, as its own authors call them unaudited.">
</picture></a>

**On this page:** [In the package](#in-the-package) · [Models](#models) · [Rules](#rules-for-it) · [Limits](#limits) · [How to run the tests](#how-to-run-the-tests)

## In the package

`readers/` is a package of Blood's that `readers/build.sh` makes into a static library, which goes into `libmast.dylib`. Its functions
get slices of memory from `host/readers.c`, take nothing themselves, and write nowhere else.

| File | What it does | Checked against |
| --- | --- | --- |
| `mszip.blood`, `lzx.blood`, `codes.blood` | Unpack the blocks of a cabinet | The files that went into the cabinets |
| `text.blood` | UTF-8 and code pages to UTF-16 and back, and comparing UTF-16 | Python's conversions, and a plain version in C |
| `pixels.blood` | GDI's rows of pixels: raster operations, `AlphaBlend`, `TransparentBlt`, stretching, and bitmaps of 8, 16 and 24 bits | The same sums one pixel at a time in C: every alpha with every pair of colors, and random rows |

How long a program's call takes, on an M6, before in Rattle and now in Blood:

| | Before | Now |
| --- | --: | --: |
| UTF-8 to UTF-16, 256 bytes of ASCII | 237 ns | 59 ns |
| UTF-16 to UTF-8, 256 bytes of ASCII | 829 ns | 50 ns |
| UTF-16 to UTF-8, 64 KB of ASCII | 192 µs | 2.9 µs |
| UTF-8 to UTF-16, 64 KB with other letters in it | 74 µs | 50 µs |
| UTF-16 to code page 1252, 64 KB with other letters in it | 462 µs | 62 µs |

A picture of 512 by 512 pixels, which has to come out the same to the last bit:

| | Before | Now |
| --- | --: | --: |
| `BitBlt`, a copy | 499 µs | 24 µs |
| `BitBlt` with `SRCPAINT` | 529 µs | 34 µs |
| `BitBlt` into 256 colors | 29,691 µs | 207 µs |
| `BitBlt` from 24 bits | 713 µs | 62 µs |
| `StretchBlt` to twice the size | 2,029 µs | 209 µs |
| `AlphaBlend` with each pixel's own alpha | 794 µs | 221 µs |
| `TransparentBlt` | 296 µs | 27 µs |

## Models

Mast answers some calls without its own lock, and there tests only try some of the orders in which threads can meet. Blood's
`verify` goes through every state of a finite model, with memory as weak as the processor's. Each model names the code that it stands for.

| Model | What has to hold |
| --- | --- |
| `entry_tests` | Who looks up an address while its place gets another one never gets code of the wrong address |
| `section_tests` | A critical section has one owner, and nobody sleeps with nobody left to wake them |
| `srw_tests` | The same for the slim lock, with two who share it |
| `address_tests` | `WakeByAddress` never misses one who waits |
| `stop_tests` | A thread that is stopped runs no translated code meanwhile, and none that was thrown away after that |

A model is written by hand beside the code, so it says nothing about a mistake in copying one to the other.

## Rules for it

- The version is pinned, with its checksum, in `tools/blood.sh`. An update is work, as nothing is promised before 1.0.
- 0.0.19 has a known fault: in `f(p, g(mut p))`, `f` can get `p` as `g` left it. Such calls aren't written.
- Arithmetic traps when it overflows. A trap inside a function that C calls ends that call, which gives 0. Lengths are checked first all the same.
- Cryptography and TLS are the Mac's and GnuTLS's: Blood's own are unaudited.
- A call costs about 40 to 60 ns with what is around it, so tiny functions stay in Rattle.

## Limits

- Blood calls itself early pre-alpha. Its checker "still accepts some unsafe programs", and there are no proofs about its programs, as
  there are for Mast's translator.
- The readers of cabinets were fuzzed for 1.5 million rounds with spoiled data, without a trap. The other readers have tests with random data.

## How to run the tests

```bash
tests/readers/run.sh              # cabinets, conversions and rows of pixels, without Mast
tests/models/run.sh
```

---

← [The build for Rosetta 2](rosetta.md) · [Docs](../README.md#docs) · Next: [Signature table](../signatures/README.md) →
