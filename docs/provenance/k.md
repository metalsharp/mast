<sub>[Mast](../../README.md) / [Docs](../../README.md#docs) / [Provenance](../../PROVENANCE.md) / K</sub>

# Provenance: K

[A](a.md) · [B](b.md) · [C](c.md) · [D](d.md) · [E](e.md) · [F](f.md) · [G](g.md) · [H](h.md) · [I](i.md) · [J](j.md) · [K](k.md) · [L](l.md) · [M](m.md) · [N](n.md) · [O](o.md) · [P](p.md) · [Q](q.md) · [R](r.md) · [S](s.md) · [T](t.md) · [U](u.md) · [V](v.md) · [W](w.md) · [X](x.md) · [Y](y.md) · [Z](z.md) · [Other](other.md)

Made by `tools/signatures.py provenance`. [PROVENANCE.md](../../PROVENANCE.md) says what the columns mean.

| Function | DLLs | Status | Code | Written from | Conformance tests | Review | Scan |
| --- | --- | --- | --- | --- | --- | --- | --- |
| `K32EmptyWorkingSet` | kernelbase.dll, kernel32.dll | partial | `runtime/src/k_memory.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/psapi/nf-psapi-emptyworkingset) | – | Waits | Waits |
| `K32EnumDeviceDrivers` | kernelbase.dll, kernel32.dll | partial | `runtime/src/k_spaces.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/psapi/nf-psapi-enumdevicedrivers) | – | Waits | Waits |
| `K32EnumPageFilesA` | kernelbase.dll, kernel32.dll | partial | `runtime/src/k_memory.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/psapi/nf-psapi-enumpagefilesa) | – | Waits | Waits |
| `K32EnumPageFilesW` | kernelbase.dll, kernel32.dll | partial | `runtime/src/k_memory.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/psapi/nf-psapi-enumpagefilesw) | – | Waits | Waits |
| `K32EnumProcesses` | kernelbase.dll, kernel32.dll | implemented | `runtime/src/peers.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/psapi/nf-psapi-k32enumprocesses) | – | Waits | Waits |
| `K32EnumProcessModules` | kernelbase.dll, kernel32.dll | implemented | `runtime/src/system.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/psapi/nf-psapi-k32enumprocessmodules) | – | Waits | Waits |
| `K32EnumProcessModulesEx` | kernelbase.dll, kernel32.dll | implemented | `runtime/src/system.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/psapi/nf-psapi-k32enumprocessmodulesex) | – | Waits | Waits |
| `K32GetDeviceDriverBaseNameA` | kernelbase.dll, kernel32.dll | stub | `runtime/src/k_spaces.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/psapi/nf-psapi-getdevicedriverbasenamea) | – | Waits | Waits |
| `K32GetDeviceDriverBaseNameW` | kernelbase.dll, kernel32.dll | stub | `runtime/src/k_spaces.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/psapi/nf-psapi-getdevicedriverbasenamew) | – | Waits | Waits |
| `K32GetDeviceDriverFileNameA` | kernelbase.dll, kernel32.dll | stub | `runtime/src/k_spaces.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/psapi/nf-psapi-getdevicedriverfilenamea) | – | Waits | Waits |
| `K32GetDeviceDriverFileNameW` | kernelbase.dll, kernel32.dll | stub | `runtime/src/k_spaces.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/psapi/nf-psapi-getdevicedriverfilenamew) | – | Waits | Waits |
| `K32GetMappedFileNameA` | kernelbase.dll, kernel32.dll | implemented | `runtime/src/k_memory.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/psapi/nf-psapi-getmappedfilenamea) | – | Waits | Waits |
| `K32GetMappedFileNameW` | kernelbase.dll, kernel32.dll | implemented | `runtime/src/k_memory.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/psapi/nf-psapi-getmappedfilenamew) | – | Waits | Waits |
| `K32GetModuleBaseNameA` | kernelbase.dll, kernel32.dll | implemented | `runtime/src/system.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/psapi/nf-psapi-k32getmodulebasenamea) | – | Waits | Waits |
| `K32GetModuleBaseNameW` | kernelbase.dll, kernel32.dll | implemented | `runtime/src/system.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/psapi/nf-psapi-k32getmodulebasenamew) | – | Waits | Waits |
| `K32GetModuleFileNameExA` | kernelbase.dll, kernel32.dll | implemented | `runtime/src/system.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/psapi/nf-psapi-k32getmodulefilenameexa) | – | Waits | Waits |
| `K32GetModuleFileNameExW` | kernelbase.dll, kernel32.dll | implemented | `runtime/src/system.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/psapi/nf-psapi-k32getmodulefilenameexw) | – | Waits | Waits |
| `K32GetModuleInformation` | kernelbase.dll, kernel32.dll | implemented | `runtime/src/system.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/psapi/nf-psapi-k32getmoduleinformation) | – | Waits | Waits |
| `K32GetPerformanceInfo` | kernelbase.dll, kernel32.dll | partial | `runtime/src/k_power.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/psapi/nf-psapi-getperformanceinfo) | – | Waits | Waits |
| `K32GetProcessImageFileNameA` | kernelbase.dll, kernel32.dll | implemented | `runtime/src/k_volumes.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/psapi/nf-psapi-getprocessimagefilenamea) | – | Waits | Waits |
| `K32GetProcessImageFileNameW` | kernelbase.dll, kernel32.dll | implemented | `runtime/src/k_volumes.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/psapi/nf-psapi-getprocessimagefilenamew) | – | Waits | Waits |
| `K32GetProcessMemoryInfo` | kernelbase.dll, kernel32.dll | implemented | `runtime/src/system.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/psapi/nf-psapi-k32getprocessmemoryinfo) | – | Waits | Waits |
| `K32GetWsChanges` | kernelbase.dll, kernel32.dll | stub | `runtime/src/k_spaces.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/psapi/nf-psapi-getwschanges) | – | Waits | Waits |
| `K32GetWsChangesEx` | kernelbase.dll, kernel32.dll | stub | `runtime/src/k_spaces.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/psapi/nf-psapi-getwschangesex) | – | Waits | Waits |
| `K32InitializeProcessForWsWatch` | kernelbase.dll, kernel32.dll | stub | `runtime/src/k_spaces.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/psapi/nf-psapi-initializeprocessforwswatch) | – | Waits | Waits |
| `K32QueryWorkingSet` | kernelbase.dll, kernel32.dll | partial | `runtime/src/k_memory.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/psapi/nf-psapi-queryworkingset) | – | Waits | Waits |
| `K32QueryWorkingSetEx` | kernelbase.dll, kernel32.dll | partial | `runtime/src/k_memory.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/psapi/nf-psapi-queryworkingsetex) | – | Waits | Waits |
| `keybd_event` | user32.dll | implemented | `runtime/src/window.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-keybd_event) | – | Waits | Waits |
| `KillTimer` | user32.dll | implemented | `runtime/src/timers.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-killtimer) | – | Waits | Waits |
| `KiRaiseUserExceptionDispatcher` | ntdll.dll | partial | `runtime/src/nt.rt` | no page of its own | – | Waits | Waits |
| `KiUserApcDispatcher` | ntdll.dll | partial | `runtime/src/nt.rt` | no page of its own | – | Waits | Waits |
| `KiUserCallbackDispatcher` | ntdll.dll | partial | `runtime/src/nt.rt` | no page of its own | – | Waits | Waits |
| `KiUserExceptionDispatcher` | ntdll.dll | partial | `runtime/src/exception.rt` | no page of its own | – | Waits | Waits |
