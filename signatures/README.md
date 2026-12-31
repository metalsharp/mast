<sub>[Mast](../README.md) / [Docs](../README.md#docs) / Signature table</sub>

# The signature table

**One row for each function that Mast's DLLs export, and all that is made from it.**

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="../assets/docs/signatures-row-dark.svg">
  <img src="../assets/docs/signatures-row-light.svg" width="100%" alt="One row of the table has a name, a result, arguments and a status, such as CreateFileW, handle, (wstr,u32,u32,ptr,...), implemented. tools/signatures.py build stops if the row and its function in runtime/src have different arguments. It makes five things from the row: a stub, which is an export in the DLL's PE image with a number; a thunk, one for all functions of the same shape; a wrapper in runtime/src/api.rt; an entry in the database for mast check; and the row in the provenance table. 32-bit programs use the same rows, and what differs is in structures, narrow and messages.">
</picture>

One file for each DLL. `tools/signatures.py build` makes from them the stub images under
`build/resources/system/Windows/System32`, the thunks in `build/thunks.s`, the API's wrappers in
`runtime/src/api.rt`, the API-set schema in `runtime/src/sets.rt`, and the database `build/signatures.json`. It
stops when a row and its function in `runtime/src` don't have the same arguments.

| On 24 December 2026 | Functions |
| --- | --- |
| In the table | 10,873, in about 150 DLLs |
| `conformant` | 14 |
| `implemented` | 6,831 |
| `partial` | 1,939 |
| `stub` | 2,089 |

**On this page:** [Lines](#lines) · [Types and statuses](#types-and-statuses) · [32-bit programs](#32-bit-programs): [kinds](#kinds), [structures](#structures), [narrow](#narrow), [messages](#messages)

## Lines

A line that starts with `#` is a comment. The others:

| Line | Means |
| --- | --- |
| `dll NAME BASE` | The DLL that the rows after it export, and the address its image prefers |
| `module MODULE [HEADER]` | The rows after it are functions of `runtime/src/MODULE.rt`. `HEADER` names the header of Microsoft's documentation whose pages describe them, such as `fileapi`, or `crt` for the C runtime's reference, where `crt-pages` gives each function's page |
| `NAME TYPE(TYPE,…) [@N] [host[:NAME]] STATUS [RESULT ERROR] [PAGE]` | A function: its result and arguments, the ordinal that Windows gives it if programs import it by number, `host` if the Mac's C library does it, its status, and for a stub what it returns and the last error it sets (`-` for none). `PAGE` names a page other than the one that the header gives |
| `NAME guest STATUS` | A function of x86 code, from `guest.s` |
| `NAME = DLL.FUNCTION [@N]` | A forwarder, and its ordinal. In ntdll.dll and msvcrt.dll, which have none on Windows, the function gets a stub of its own instead |
| `same DLL [NAME …]` | This DLL exports the same functions as another, all of them or those named |
| `ordinals NAME@N …` | The ordinals that Windows gives functions which came with `same` |
| `linux NAME …` | Functions of the rows before it that only a program with a [Linux half](../docs/windows-on-linux.md) sees. They are in a DLL of their own |
| `alias NEW OLD` | Each function with a service number whose name starts with `OLD` is also exported with `NEW` in its place, as `Zw` for `Nt` |
| `data NAME SIZE` | A variable of that many bytes |

## Types and statuses

Types: `u8 u16 u32 i16 i32 u64 i64 f32 f64 ptr handle str wstr bool status void`.

Statuses:

| Status | Means |
| --- | --- |
| `conformant` | Tests cover every flag and error that its page documents, and pass |
| `implemented` | All of what its page says, though the tests don't cover all of it |
| `partial` | Some of it. A comment at its function in `runtime/src` says what it lacks |
| `stub` | None of it: it returns the failure that its row names |

`deviations` lists where Mast gives something else than a page says, and why. The conformance runner reads it.
`sets` maps API sets to DLLs. `guest.s` has the functions that must be x86 code, such as `__chkstk`.

## 32-bit programs

The [specification](../docs/specification.md#8-32-bit-programs) has the design. A 32-bit program calls the same functions as a 64-bit one, and what differs is in three
files that `tools/narrow.py` reads: `structures`, `narrow` and `messages`. `narrow-com` (COM, OLE, RPC) and `narrow-crt` (the C and
C++ runtimes) have the format of `narrow`. `guest32.s` has the functions that must be x86 code. `tests/narrow/run.sh` compares
all of it with what a compiler makes of the headers, for both kinds of processes.

In all of them `#` begins a comment, and a line that ends in `\` goes on in the next one.

### Kinds

| Kind | Bytes in 32-bit and 64-bit | Means |
| --- | --- | --- |
| `u8 u16 i16 u32 i32 u64 i64 f32 f64` | the same | Numbers. `bool` and `status` are `u32` |
| `ptr` | 4, 8 | An address, not looked at. `str` and `wstr` are the same, but see `cb:` |
| `handle` | 4, 8 | A handle: one above 4 GB has a token for the program, and a negative one keeps its sign |
| `size` | 4, 8 | A whole number of the pointer's size without a sign: `SIZE_T`, `ULONG_PTR`, `WPARAM` |
| `long` | 4, 8 | The same with a sign: `LONG_PTR`, `LPARAM` |
| `void` | none | No result |
| `two` | two slots, 8 | A structure of 8 bytes that is passed by value, such as `POINT` |
| `wparam lparam lresult` | 4, 8 | A message's. The argument before `wparam` is its number, and the one before that the window |
| `cb:RESULT(KINDS)` | 4, 8 | The address of a function of the program's, which is called so. A `str` or `wstr` in it is a text, which is copied for the program if it is above 4 GB |

`in:NAME`, `out:NAME` and `io:NAME` are for arguments and messages: the address of a structure, or of one value of a kind,
such as `out:handle`. `in` is read, `out` written, `io` both. A count may follow:

| Count | Means |
| --- | --- |
| `*N` | As many as argument number N says, from 0 |
| `*@N` | Argument N is the address of a `u32` with the count |
| `*=N` | N of them |
| `*wp` | In `messages`: as many as `wParam` says |

`by:NAME` is a structure that is passed by value, and `sizeof:NAME` the size of one, which the program gives for its layout.
NULL and what is below 0x10000 pass as they are.

### `structures`

A line for each structure that differs, `NAME FIELD:KIND[*COUNT] …`, with every field in its order. Structures that are the same in both,
and those that nothing in the table takes, have none. One line stands for the A and the W form. The places follow from the kinds, aligned as
Microsoft's compiler does it.

| Field | Means |
| --- | --- |
| `F:KIND*N`, `F:bytes*N` | An array, and bytes that are only copied |
| `F:NAME` | Another structure inside this one |
| `F:self`, `F:self:size` | The structure's own size, of 32 bits or of a pointer's size. It says how much of the structure there is, and changes with the layout. In an array it is also how far the next structure is |
| `F:ptr>NAME`, `F:ptr>NAME*OTHER` | The address of another structure or value, or of as many as the field `OTHER` says. They are converted too |
| `F:KIND*OTHER` | At the end: an array as long as the field `OTHER` says |
| `F:union:KIND@G=1,2\|KIND@G&4\|KIND` | A union. The field `G` chooses: a value of a list, a bit that is set, or none of these. No spaces inside |
| `pack=N`, `pack32=N`, `pack64=N` | The strictest alignment, in both or in one of them |

A dot in a field's name is a part of the name.

### `narrow`

Lines for a DLL come after `dll NAME`, or `dll NAME cdecl` if all of its functions are `__cdecl`. A function without a line has the kinds of its
row, `u64` and `i64` as `size` and `long`, and is `__stdcall`; one that takes a window, a message and its two parameters has them as a
message.

| Line | Means |
| --- | --- |
| `NAME RESULT(KIND,…) [cdecl]` | A function's kinds, as many as its row has arguments |
| `NAME = shared` | The function looks at the layout itself, with `s.small`, `s.part` and `s.word` |
| `NAME = own` | A function in `runtime/src/narrow_own.rt` or `narrow_cxx.rt` that reads the program's stack. One that is there with this name needs no line |
| `size NAME …` | Each `u64` and `i64` of these is of a pointer's size: looked at, nothing to change |
| `cdecl NAME …` | These are `__cdecl` |
| `stdcall NAME …`, `eax NAME …` | In a C runtime, those that are `__stdcall`, and those that get an argument in `EAX` |
| `only64 NAME …` | 32-bit Windows doesn't export these |
| `export32 NAME = OTHER` | A name that only 32-bit Windows exports, for the function `OTHER` |
| `export32 NAME = own RESULT(KIND,…) [cdecl]` | The same, for a function in `narrow_own.rt` |
| `export32 NAME = guest` | The same, for code in `guest32.s` |
| `export32 NAME = x87 F`, `= sse2 F` | The function `F` of real numbers, with its arguments on the processor's stack of them or in `XMM0` and `XMM1` |
| `same32 DLL [NAME …]`, `same32 DLL without NAME …` | The names of `export32` of another DLL as well |
| `pass32 DLL NAME[=OTHER] …` | Forwards to 32-bit exports of another DLL, functions and data, as the C runtimes in `narrow-old` have them. A line `only32` in a DLL's `.sig` file says that 64-bit programs lack it |
| `ordinal32 NAME N` | A function's ordinal in the 32-bit DLL, where it is another than in the 64-bit one |
| `method NAME RESULT(KIND,…)` | Something of the program's that the runtime calls with `s.call_as`: `CALL_NAME` in `narrow_tables.rt` |

### `messages`

`[CLASS] NAME NUMBER [wp:KIND] [lp:KIND] [result:KIND]` is a window message. `CLASS` is there if only that class of windows has it, and `dialog`
stands for `#32770`. What isn't named is `size` for `wParam` and `long` for `lParam` and the result; `wp:long` is for an index that may be -1.
A message without a line carries numbers.

`notify [CLASS] NAME CODE STRUCTURE` says what `lParam` of `WM_NOTIFY` leads to for a code. Those of a class come before those of all.

---

← [Blood](../docs/blood.md) · [Docs](../README.md#docs) · Next: [Platform facts](../docs/platform-facts.md) →
