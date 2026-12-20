# Provenance

One row for each Windows function in the core. "Review" is that of a person against the pages, and "scan" the
comparison with Wine and ReactOS, as [CLEANROOM.md](CLEANROOM.md) asks.

| Function | Written from | Written by | Tests | Review | Scan |
| --- | --- | --- | --- | --- | --- |
| `RtlInitUnicodeString`, in `api-layer/m0` | Microsoft Learn: [RtlInitUnicodeString](https://learn.microsoft.com/en-us/windows/win32/api/winternl/nf-winternl-rtlinitunicodestring), [UNICODE_STRING](https://learn.microsoft.com/en-us/windows/win32/api/ntdef/ns-ntdef-_unicode_string) | A language model | `api-layer/test/m0.c` | Waits, see below | Waits, see below |

Neither is done. The owner decided on 20 December 2026 that the review and the scan happen when the project is
finished. Until then no row may be taken as reviewed.

The function in `api-layer/m0` is the demonstration for M0. No program gets it: the real one comes with the DLL
set, with its review and its scan.
