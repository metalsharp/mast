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
| [**A**](docs/provenance/a.md) | 291 | 0 | 111 | 52 | 128 | 16 |
| [**B**](docs/provenance/b.md) | 188 | 0 | 116 | 31 | 41 | 3 |
| [**C**](docs/provenance/c.md) | 978 | 0 | 633 | 212 | 133 | 47 |
| [**D**](docs/provenance/d.md) | 559 | 0 | 310 | 108 | 141 | 5 |
| [**E**](docs/provenance/e.md) | 249 | 0 | 181 | 42 | 26 | 11 |
| [**F**](docs/provenance/f.md) | 287 | 0 | 160 | 43 | 84 | 48 |
| [**G**](docs/provenance/g.md) | 1,012 | 0 | 730 | 141 | 141 | 77 |
| [**H**](docs/provenance/h.md) | 78 | 2 | 40 | 24 | 12 | 7 |
| [**I**](docs/provenance/i.md) | 598 | 2 | 442 | 57 | 97 | 29 |
| [**J**](docs/provenance/j.md) | 12 | 0 | 3 | 4 | 5 | 0 |
| [**K**](docs/provenance/k.md) | 41 | 0 | 15 | 11 | 15 | 0 |
| [**L**](docs/provenance/l.md) | 421 | 0 | 108 | 61 | 252 | 27 |
| [**M**](docs/provenance/m.md) | 2,170 | 0 | 1,762 | 339 | 69 | 18 |
| [**N**](docs/provenance/n.md) | 396 | 2 | 152 | 80 | 162 | 16 |
| [**O**](docs/provenance/o.md) | 246 | 0 | 182 | 37 | 27 | 3 |
| [**P**](docs/provenance/p.md) | 567 | 0 | 316 | 67 | 184 | 4 |
| [**Q**](docs/provenance/q.md) | 65 | 0 | 34 | 13 | 18 | 3 |
| [**R**](docs/provenance/r.md) | 627 | 0 | 452 | 107 | 68 | 54 |
| [**S**](docs/provenance/s.md) | 1,359 | 0 | 755 | 230 | 374 | 57 |
| [**T**](docs/provenance/t.md) | 147 | 0 | 94 | 33 | 20 | 15 |
| [**U**](docs/provenance/u.md) | 130 | 0 | 92 | 19 | 19 | 2 |
| [**V**](docs/provenance/v.md) | 409 | 0 | 370 | 37 | 2 | 6 |
| [**W**](docs/provenance/w.md) | 492 | 7 | 224 | 58 | 203 | 29 |
| [**X**](docs/provenance/x.md) | 1 | 0 | 0 | 1 | 0 | 0 |
| [**Y**](docs/provenance/y.md) | 1 | 0 | 1 | 0 | 0 | 0 |
| [**Z**](docs/provenance/z.md) | 1 | 0 | 1 | 0 | 0 | 0 |
| [**Other**](docs/provenance/other.md) | 881 | 1 | 523 | 356 | 1 | 103 |
| **All** | **12,206** | **14** | **7,807** | **2,163** | **2,222** | **580** |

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
- `RtlInitUnicodeString` in `api-layer/m0` is a demonstration. No program gets it.
- `__wine_set_unix_env` and `__wine_get_unix_env` in `ntdll.dll` (only a program with a Linux half has them): interoperability
  facts of what Easy Anti-Cheat's EOS bootstrapper asks for — their names and arguments (two ANSI strings: a variable of the Unix
  environment and its value, a null value removing it; a variable's name, a block and its size for the getter, which answers
  variable-not-found and buffer-too-small). It is from MetalSharp-Wine's `patches/wine/0142` and `0159`, which port Valve's Wine, read with the
  owner's OK of 31 December 2026 (`CLEANROOM.md`). The implementation in `runtime/src/linux.rt` and `host/linux-half.c` is Mast's own.

### Orders, ordinals and layouts

What programs rely on and no page tells. All of it is part of the review.

- The order of the methods in the vtables of the COM objects Mast makes (the file dialogs, their
  `IFileDialogCustomize` and `IOleWindow`, shell items, IMalloc, shell links, OLE data objects) is an interoperability fact, the
  order in which programs call them. Microsoft Learn names each interface's methods but lists them alphabetically,
  so the orders in `runtime/src/com.rt`, `shelllink.rt` and `dragdrop.rt` were written by a language model and
  are checked by what programs call: Notepad++'s `IFileDialogCustomize` calls, `tests/gui/shell.c` and the
  exit tests. They are part of the review.
- The ordinals of oleaut32.dll's exports in `signatures/oleaut32.sig` are an interoperability
  fact too: 7-Zip imports them by number. Microsoft Learn doesn't give them, so they were written by a language model,
  and are checked by what 7-Zip does with them: its command line in the corpus and its File Manager in the exit
  test. They are part of the review.
- That 487 of shlwapi.dll is `SHLoadIndirectString` follows from Godot. Its editor 4.9.dev, of commit b729a56c, imports
  `AssocQueryStringA`, 219 and 487 from there, and its public source at that commit calls three functions of the DLL: `AssocQueryString`,
  `QISearch`, whose page gives the number 219, and `SHLoadIndirectString`.
- The numbers of the network address control's messages, NCM_GETADDRESS to NCM_DISPLAYERRORTIP, and the order of NC_ADDRESS are in
  mingw-w64's header; Microsoft's pages name them. The page of NCM_GETADDRESS gives errors as Win32 codes for a result that is an
  HRESULT: Mast answers with the HRESULT of each, so that programs that ask FAILED and those that ask for S_OK both see them.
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

- `D3DCompiler_33.dll` to `D3DCompiler_43.dll` have no pages for the names that versions 33 to 39 used, and none for the interfaces
  their reflection has. `runtime/src/d3dold.rt`, the older forms in `d3dreflect.rt` and the ordinals in `signatures/` are from
  outside too: the tables of exports of Microsoft's DLLs, how many bytes of arguments each 32-bit function takes away, what its
  D3DX10 gives them, and what they answered to the same shaders (`tests/shaders/older.cpp`). None was disassembled. The names and
  the order of `ID3D10ShaderReflection1`'s methods are in Microsoft's published metadata.
- The names of `crtdll.dll`, `msvcrt20.dll` and `msvcrt40.dll`, and which of `msvcrt.dll`'s names are new with them, come from the import
  libraries of mingw-w64. What `_osmode_dll` and `_cpumode_dll` hold, the frames of `_except_handler2`, and what the `_adj_` and
  `_safe_` functions stand for have no page: they were written by a language model and are part of the review.
- `msvcirt.dll`: what the classes do is in Microsoft's reference of Visual C++ 6. The names come from the import libraries of mingw-w64 and the
  export table of Microsoft's DLL. The members' places, the order of the virtual functions, who calls which, and what the reference leaves
  open were measured by running that DLL with `tests/streams/streams.cpp`. It wasn't disassembled, and nothing of it is here.
- `atl.dll`, `mlang.dll`, `httpapi.dll`, `websocket.dll`, `mferror.dll`, `sfc_os.dll`, `softpub.dll` and `mssip32.dll`: the names come from the import
  libraries of mingw-w64, what the functions do from Microsoft's pages, and HTTP and WebSocket's frames from RFC 9110, 9112 and 6455. The
  numbers of `atl.dll`'s exports are in a public list of those of Windows' DLL, and its window class is in Microsoft's article Q192560. ATL's
  headers and source weren't read, so the functions that only they describe were left out. The texts of `mferror.dll` are Mast's own; the
  errors' names and numbers are in Microsoft's published metadata.
- `url.dll`'s handlers have no page. That programs run `rundll32.exe url.dll,FileProtocolHandler ADDRESS` is in the programs, such as
  Unity's, and what a function gets from rundll32 is on that command's page. The number 380 of `comctl32.dll` is `LoadIconMetric`: three
  programs that import it by number give it that function's arguments. Which bytes `ImageGetDigestStream` leaves out as import
  information is Mast's reading of its page, and wasn't compared with Windows.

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
