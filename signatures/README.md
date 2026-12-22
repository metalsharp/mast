# The signature table

One file for each DLL. `tools/signatures.py build` makes from them the stub images under
`build/resources/system/Windows/System32`, the thunks in `build/thunks.s`, the API's wrappers in
`runtime/src/api.rt`, the API-set schema in `runtime/src/sets.rt`, and the database `build/signatures.json`. It
stops when a row and its function in `runtime/src` don't have the same arguments.

A line that starts with `#` is a comment. The others:

| Line | Means |
| --- | --- |
| `dll NAME BASE` | The DLL that the rows after it export, and the address its image prefers |
| `module MODULE [HEADER]` | The rows after it are functions of `runtime/src/MODULE.rt`. `HEADER` names the header of Microsoft's documentation whose pages describe them, such as `fileapi`, or `crt` for the C runtime's reference, where `crt-pages` gives each function's page |
| `NAME TYPE(TYPE,…) [@N] [service:N] [host[:NAME]] STATUS [RESULT ERROR] [PAGE]` | A function: its result and arguments, the ordinal that Windows gives it if programs import it by number, the NT service number if it has one, `host` if the Mac's C library does it, its status, and for a stub what it returns and the last error it sets (`-` for none). `PAGE` names a page other than the one that the header gives |
| `NAME guest STATUS` | A function of x86 code, from `guest.s` |
| `NAME = DLL.FUNCTION [@N]` | A forwarder, and its ordinal |
| `same DLL [NAME …]` | This DLL exports the same functions as another, all of them or those named |
| `alias NEW OLD` | Each function with a service number whose name starts with `OLD` is also exported with `NEW` in its place, as `Zw` for `Nt` |
| `data NAME SIZE` | A variable of that many bytes |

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
