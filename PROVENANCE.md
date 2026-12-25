<sub>[Mast](README.md) / [Docs](README.md#docs) / Provenance</sub>

# Provenance

**Where each Windows function in Mast's core comes from.** One row for each Windows function in the core. "Review" is that of a person against the pages, and "scan" the
comparison with Wine and ReactOS, as [CLEANROOM.md](CLEANROOM.md) asks.

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="assets/docs/provenance-row-dark.svg">
  <img src="assets/docs/provenance-row-light.svg" width="100%" alt="What a row says. The public page that the function was written from, or the pages around it if it has none: done for every function. The function, written by a language model in Rattle: done for every function. Tests that compare fields with the page: done for some. The review by a person against the page, and the scan that compares it with Wine and ReactOS: both wait until the project is finished, as the owner decided.">
</picture>

> [!IMPORTANT]
> **Neither the review nor the scan is done.** The owner decided on 20 December 2026 that the review and the scan happen when the project is
> finished. Until then no row may be taken as reviewed. Every function here was written by a language model from the
> page that its row names, or, for those without a page of their own, from the pages of the functions and structures
> that it works with.

**On this page:** [The rows](#the-rows) · [Besides the pages](#besides-the-pages): [data](#data-and-numbers), [order of methods and ordinals](#orders-ordinals-and-layouts), [the shader compiler](#the-shader-compiler), [bridges](#bridges)

## The rows

The functions by their first letter. `Other` has the names that begin with a sign, such as `_beginthreadex` and the C++ library's.

<!-- rows -->

| Functions | All | Conformant | Implemented | Partial | Stub | With conformance tests |
| --- | --: | --: | --: | --: | --: | --: |
| [**A**](docs/provenance/a.md) | 253 | 0 | 88 | 40 | 125 | 16 |
| [**B**](docs/provenance/b.md) | 139 | 0 | 69 | 30 | 40 | 3 |
| [**C**](docs/provenance/c.md) | 953 | 0 | 614 | 201 | 138 | 47 |
| [**D**](docs/provenance/d.md) | 494 | 0 | 272 | 98 | 124 | 5 |
| [**E**](docs/provenance/e.md) | 246 | 0 | 175 | 45 | 26 | 11 |
| [**F**](docs/provenance/f.md) | 234 | 0 | 132 | 41 | 61 | 48 |
| [**G**](docs/provenance/g.md) | 996 | 0 | 722 | 140 | 134 | 77 |
| [**H**](docs/provenance/h.md) | 35 | 2 | 12 | 12 | 9 | 7 |
| [**I**](docs/provenance/i.md) | 461 | 2 | 325 | 38 | 96 | 29 |
| [**J**](docs/provenance/j.md) | 12 | 0 | 3 | 4 | 5 | 0 |
| [**K**](docs/provenance/k.md) | 33 | 0 | 15 | 11 | 7 | 0 |
| [**L**](docs/provenance/l.md) | 415 | 0 | 104 | 63 | 248 | 27 |
| [**M**](docs/provenance/m.md) | 1,688 | 0 | 1,419 | 228 | 41 | 18 |
| [**N**](docs/provenance/n.md) | 369 | 2 | 105 | 77 | 185 | 16 |
| [**O**](docs/provenance/o.md) | 177 | 0 | 86 | 36 | 55 | 3 |
| [**P**](docs/provenance/p.md) | 568 | 0 | 314 | 68 | 186 | 4 |
| [**Q**](docs/provenance/q.md) | 63 | 0 | 34 | 13 | 16 | 3 |
| [**R**](docs/provenance/r.md) | 588 | 0 | 426 | 107 | 55 | 54 |
| [**S**](docs/provenance/s.md) | 1,246 | 0 | 690 | 224 | 332 | 56 |
| [**T**](docs/provenance/t.md) | 104 | 0 | 67 | 15 | 22 | 15 |
| [**U**](docs/provenance/u.md) | 125 | 0 | 88 | 19 | 18 | 2 |
| [**V**](docs/provenance/v.md) | 409 | 0 | 370 | 37 | 2 | 6 |
| [**W**](docs/provenance/w.md) | 433 | 7 | 204 | 58 | 164 | 29 |
| [**X**](docs/provenance/x.md) | 1 | 0 | 0 | 1 | 0 | 0 |
| [**Y**](docs/provenance/y.md) | 1 | 0 | 1 | 0 | 0 | 0 |
| [**Z**](docs/provenance/z.md) | 1 | 0 | 1 | 0 | 0 | 0 |
| [**Other**](docs/provenance/other.md) | 835 | 1 | 495 | 339 | 0 | 96 |
| **All** | **10,879** | **14** | **6,831** | **1,945** | **2,089** | **572** |

<!-- rows end -->

`tools/signatures.py provenance` writes these tables from the signature table, and the count of fields from the
last run of `tests/conformance/run.sh`. A function whose code is the Mac's C library is one of mathematics, which
the C standard defines; the thunk checks errno and the rounding mode as Microsoft's page says.

## Besides the pages

### Data and numbers

- The texts that `FormatMessage` gives for system errors are those of Microsoft's pages
  [System Error Codes](https://learn.microsoft.com/en-us/windows/win32/debug/system-error-codes), which are under
  [CC BY 4.0](https://creativecommons.org/licenses/by/4.0/). `runtime/src/messages.rt` has them.
- The numbers of NT system services come from the published tables of
  [j00ru/windows-syscalls](https://github.com/j00ru/windows-syscalls), as facts. See `docs/platform-facts.md`.
- The tables of code pages and of character kinds are made by `tools/text-tables.py` from the Unicode Consortium's
  mapping tables and UnicodeData.txt, as Python has them.
- Five of the root certificates in `host/microsoft-roots.h` are Microsoft's own files from its
  [PKI repository](https://www.microsoft.com/pkiops/Docs/Repository.htm). The other two, DigiCert Assured ID Root CA and VeriSign
  Universal Root Certification Authority, are DigiCert's files from its
  [list of roots](https://knowledge.digicert.com/general-information/digicert-trusted-root-authority-certificates), checked against
  the fingerprints there. Mast trusts those two for signed programs and time stamps only.
- `RtlInitUnicodeString` in `api-layer/m0` is M0's demonstration. No program gets it.

### Orders, ordinals and layouts

What programs rely on and no page tells. All of it is part of the review.

- The order of the methods in the vtables of the COM objects Mast makes (the file dialogs, their
  `IFileDialogCustomize`, shell items, IMalloc, shell links, OLE data objects) is an interoperability fact, the
  order in which programs call them. Microsoft Learn names each interface's methods but lists them alphabetically,
  so the orders in `runtime/src/com.rt`, `shelllink.rt` and `dragdrop.rt` were written by a language model and
  are checked by what programs call: Notepad++'s `IFileDialogCustomize` calls, `tests/gui/shell.c` and the
  exit tests. They are part of the review.
- The ordinals of oleaut32.dll's exports in `signatures/oleaut32.sig` are an interoperability
  fact too: 7-Zip imports them by number. Microsoft Learn doesn't give them, so they were written by a language model,
  and are checked by what 7-Zip does with them: its command line in the corpus and its File Manager in the exit
  test. They are part of the review.
- The ordinals of msi.dll come from a published table of its exports. The layouts of a package's and a cabinet's signature have
  no page; they were written by a language model and are confirmed by Microsoft's own signatures, which Mast finds valid.
- The numbers and structures of SetupAPI's file queues, advpack's flags, and the interface ids, orders of methods and flags of
  fusion.dll were written by a language model beside the pages, and are part of the review. So are the words and exit codes of
  the small programs in `tools.rt`, `filetools.rt` and `regtools.rt`. The setups of DirectX, XNA, PhysX and Visual C++ check them.
- The structures of gdi32's `D3DKMT` functions (`runtime/src/d3dkmt.rt`) are laid out from their pages in Microsoft's
  driver documentation; the values of `KMTQUERYADAPTERINFOTYPE` were written by a language model and are part of the review.

### The shader compiler

- What `d3dcompiler_47.dll` gives has no page beyond the functions, structures and shader instructions: the container's parts and
  checksum, the tokens of the bytecode, and the text of the disassembly. `runtime/src/dxbc.rt`, `d3dreflect.rt`, `d3ddis.rt` and
  `d3dcompiler.rt` have them from outside: what Microsoft's DLL wrote for shaders written for the purpose, and what it said of
  containers made by hand. It wasn't disassembled. The checksum is MD5's rounds (RFC 1321) with another end, found the same way.
  Direct3D 9's bytecode is on [Microsoft's pages](https://learn.microsoft.com/en-us/windows-hardware/drivers/display/shader-code-format).

### Bridges

- Mast's own bridges, in `bridges/`, have no rows: their exported functions are listed in each bridge's tables. They
  were written by a language model from Microsoft's documentation and these standards: `audio` from the pages of
  WASAPI, XAudio2, DirectSound and winmm; `input` from those of XInput, DirectInput, HID and SetupAPI and the USB HID
  tables; `net` from those of WinINet and WinHTTP and the RFCs of HTTP, cookies and WebSockets; `gdiplus` from GDI+'s
  pages, [MS-EMF], [MS-WMF] and [MS-EMFPLUS], and the specifications of PNG, GIF, TIFF and Exif; `drawing` from those of
  DirectWrite, Direct2D and the Windows Imaging Component; `services` from those of BITS, the Task Scheduler and its XML
  schema, WMI and its classes, SAPI 5, SSML 1.0 and `schtasks`. The names of their exports come from the import libraries of
  mingw-w64. Orders of COM methods, interface ids, ordinals and layouts that the pages leave out are of the kind above:
  facts of interoperability, checked by test programs, and part of the review.
- The graphics engines in `src/` are ports of other projects with their own histories and licences, and hold code that
  faces Wine. They are separate libraries in repositories of their own; the core has none of their code and meets them
  only through `include/mbi.h`. Whoever worked on them wrote no core code.

---

← [Clean-room rules](CLEANROOM.md) · [Docs](README.md#docs) · [Third-party licensing](third_party_licensing.md) →
