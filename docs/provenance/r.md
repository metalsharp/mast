<sub>[Mast](../../README.md) / [Docs](../../README.md#docs) / [Provenance](../../PROVENANCE.md) / R</sub>

# Provenance: R

[A](a.md) · [B](b.md) · [C](c.md) · [D](d.md) · [E](e.md) · [F](f.md) · [G](g.md) · [H](h.md) · [I](i.md) · [J](j.md) · [K](k.md) · [L](l.md) · [M](m.md) · [N](n.md) · [O](o.md) · [P](p.md) · [Q](q.md) · [R](r.md) · [S](s.md) · [T](t.md) · [U](u.md) · [V](v.md) · [W](w.md) · [X](x.md) · [Y](y.md) · [Z](z.md) · [Other](other.md)

Made by `tools/signatures.py provenance`. [PROVENANCE.md](../../PROVENANCE.md) says what the columns mean.

| Function | DLLs | Status | Code | Written from | Conformance tests | Review | Scan |
| --- | --- | --- | --- | --- | --- | --- | --- |
| `raise` | ucrtbase.dll, msvcrt.dll, msvcr100.dll, msvcr110.dll, msvcr120.dll, msvcr80.dll, msvcr90.dll | partial | `runtime/src/crt.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/cpp/c-runtime-library/reference/raise) | 4 fields | Waits | Waits |
| `RaiseException` | kernelbase.dll, kernel32.dll | implemented | `runtime/src/k_base.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/errhandlingapi/nf-errhandlingapi-raiseexception) | 7 fields | Waits | Waits |
| `RaiseFailFastException` | kernelbase.dll, kernel32.dll | implemented | `runtime/src/k_process.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/errhandlingapi/nf-errhandlingapi-raisefailfastexception) | – | Waits | Waits |
| `rand` | ucrtbase.dll, msvcrt.dll, msvcr100.dll, msvcr110.dll, msvcr120.dll, msvcr80.dll, msvcr90.dll | implemented | `runtime/src/crt_text.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/cpp/c-runtime-library/reference/rand) | 2 fields | Waits | Waits |
| `rand_s` | ucrtbase.dll, msvcrt.dll, msvcr100.dll, msvcr110.dll, msvcr120.dll, msvcr80.dll, msvcr90.dll | implemented | `runtime/src/crt_text.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/cpp/c-runtime-library/reference/rand-s) | 2 fields | Waits | Waits |
| `RasDialA` | rasapi32.dll | stub | `runtime/src/ras.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/ras/nf-ras-rasdiala) | – | Waits | Waits |
| `RasDialW` | rasapi32.dll | stub | `runtime/src/ras.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/ras/nf-ras-rasdialw) | – | Waits | Waits |
| `RasEnumConnectionsA` | rasapi32.dll | implemented | `runtime/src/ras.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/ras/nf-ras-rasenumconnectionsa) | – | Waits | Waits |
| `RasEnumConnectionsW` | rasapi32.dll | implemented | `runtime/src/ras.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/ras/nf-ras-rasenumconnectionsw) | – | Waits | Waits |
| `RasEnumDevicesA` | rasapi32.dll | implemented | `runtime/src/ras.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/ras/nf-ras-rasenumdevicesa) | – | Waits | Waits |
| `RasEnumDevicesW` | rasapi32.dll | implemented | `runtime/src/ras.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/ras/nf-ras-rasenumdevicesw) | – | Waits | Waits |
| `RasEnumEntriesA` | rasapi32.dll | implemented | `runtime/src/ras.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/ras/nf-ras-rasenumentriesa) | – | Waits | Waits |
| `RasEnumEntriesW` | rasapi32.dll | implemented | `runtime/src/ras.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/ras/nf-ras-rasenumentriesw) | – | Waits | Waits |
| `RasGetConnectStatusA` | rasapi32.dll | implemented | `runtime/src/ras.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/ras/nf-ras-rasgetconnectstatusa) | – | Waits | Waits |
| `RasGetConnectStatusW` | rasapi32.dll | implemented | `runtime/src/ras.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/ras/nf-ras-rasgetconnectstatusw) | – | Waits | Waits |
| `RasHangUpA` | rasapi32.dll | implemented | `runtime/src/ras.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/ras/nf-ras-rashangupa) | – | Waits | Waits |
| `RasHangUpW` | rasapi32.dll | implemented | `runtime/src/ras.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/ras/nf-ras-rashangupw) | – | Waits | Waits |
| `RawSCSIVirtualDisk` | virtdisk.dll | stub | `runtime/src/everyday.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/virtdisk/nf-virtdisk-rawscsivirtualdisk) | – | Waits | Waits |
| `ReadCabinetState` | shell32.dll | stub | `runtime/src/shell_rest.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/shlobj_core/nf-shlobj_core-readcabinetstate) | – | Waits | Waits |
| `ReadClassStg` | ole32.dll | implemented | `runtime/src/oleapi.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/ole2/nf-ole2-readclassstg) | – | Waits | Waits |
| `ReadClassStm` | ole32.dll | implemented | `runtime/src/oleapi.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/ole2/nf-ole2-readclassstm) | – | Waits | Waits |
| `ReadConsoleA` | kernelbase.dll, kernel32.dll | partial | `runtime/src/k_files.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/console/console-functions) | – | Waits | Waits |
| `ReadConsoleInputA` | kernelbase.dll, kernel32.dll | implemented | `runtime/src/system.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/consoleapi/nf-consoleapi-readconsoleinputa) | – | Waits | Waits |
| `ReadConsoleInputExA` | kernelbase.dll, kernel32.dll | implemented | `runtime/src/k_buffers.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/console/console-functions) | – | Waits | Waits |
| `ReadConsoleInputExW` | kernelbase.dll, kernel32.dll | implemented | `runtime/src/k_buffers.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/console/console-functions) | – | Waits | Waits |
| `ReadConsoleInputW` | kernelbase.dll, kernel32.dll | implemented | `runtime/src/system.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/consoleapi/nf-consoleapi-readconsoleinputw) | – | Waits | Waits |
| `ReadConsoleOutputA` | kernelbase.dll, kernel32.dll | partial | `runtime/src/k_buffers.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/console/console-functions) | – | Waits | Waits |
| `ReadConsoleOutputAttribute` | kernelbase.dll, kernel32.dll | partial | `runtime/src/k_screen.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/console/console-functions) | – | Waits | Waits |
| `ReadConsoleOutputCharacterA` | kernelbase.dll, kernel32.dll | partial | `runtime/src/k_screen.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/console/console-functions) | – | Waits | Waits |
| `ReadConsoleOutputCharacterW` | kernelbase.dll, kernel32.dll | partial | `runtime/src/k_screen.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/console/console-functions) | – | Waits | Waits |
| `ReadConsoleOutputW` | kernelbase.dll, kernel32.dll | partial | `runtime/src/k_buffers.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/console/console-functions) | – | Waits | Waits |
| `ReadConsoleW` | kernelbase.dll, kernel32.dll | partial | `runtime/src/k_files.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/console/console-functions) | – | Waits | Waits |
| `ReadDirectoryChangesExW` | kernelbase.dll, kernel32.dll | partial | `runtime/src/k_spaces.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/winbase/nf-winbase-readdirectorychangesexw) | – | Waits | Waits |
| `ReadDirectoryChangesW` | kernelbase.dll, kernel32.dll | partial | `runtime/src/changes.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/fileapi/nf-fileapi-readdirectorychangesw) | – | Waits | Waits |
| `ReadEncryptedFileRaw` | advapi32.dll | stub | `runtime/src/advapi_rest.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/winbase/nf-winbase-readencryptedfileraw) | – | Waits | Waits |
| `ReadEventLogA` | advapi32.dll | implemented | `runtime/src/advapi_more.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/winbase/nf-winbase-readeventloga) | – | Waits | Waits |
| `ReadEventLogW` | advapi32.dll | implemented | `runtime/src/advapi_more.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/winbase/nf-winbase-readeventlogw) | – | Waits | Waits |
| `ReadFile` | kernelbase.dll, kernel32.dll | implemented | `runtime/src/k_files.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/fileapi/nf-fileapi-readfile) | 15 fields | Waits | Waits |
| `ReadFileEx` | kernelbase.dll, kernel32.dll | implemented | `runtime/src/k_files.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/fileapi/nf-fileapi-readfileex) | – | Waits | Waits |
| `ReadFileScatter` | kernelbase.dll, kernel32.dll | implemented | `runtime/src/k_memory.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/fileapi/nf-fileapi-readfilescatter) | – | Waits | Waits |
| `ReadFmtUserTypeStg` | ole32.dll | implemented | `runtime/src/oleapi.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/ole2/nf-ole2-readfmtusertypestg) | – | Waits | Waits |
| `ReadGlobalPwrPolicy` | powrprof.dll | stub | `runtime/src/sys_rest.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/powrprof/nf-powrprof-readglobalpwrpolicy) | – | Waits | Waits |
| `ReadPrinter` | winspool.drv | stub | `runtime/src/small.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/winspool/nf-winspool-readprinter) | – | Waits | Waits |
| `ReadProcessMemory` | kernelbase.dll, kernel32.dll | partial | `runtime/src/k_base.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/memoryapi/nf-memoryapi-readprocessmemory) | 4 fields | Waits | Waits |
| `ReadProcessorPwrScheme` | powrprof.dll | stub | `runtime/src/sys_rest.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/powrprof/nf-powrprof-readprocessorpwrscheme) | – | Waits | Waits |
| `ReadPwrScheme` | powrprof.dll | stub | `runtime/src/sys_rest.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/powrprof/nf-powrprof-readpwrscheme) | – | Waits | Waits |
| `ReadThreadProfilingData` | kernelbase.dll, kernel32.dll | stub | `runtime/src/k_spaces.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/winbase/nf-winbase-readthreadprofilingdata) | – | Waits | Waits |
| `ReadUrlCacheEntryStreamEx` | wininet.dll | stub | `runtime/src/inet.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/wininet/nf-wininet-readurlcacheentrystreamex) | – | Waits | Waits |
| `RealChildWindowFromPoint` | user32.dll | implemented | `runtime/src/window.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-realchildwindowfrompoint) | – | Waits | Waits |
| `RealDriveType` | shell32.dll | implemented | `runtime/src/shell_rest.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/shlobj_core/nf-shlobj_core-realdrivetype) | – | Waits | Waits |
| `RealGetWindowClassA` | user32.dll | implemented | `runtime/src/window.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-realgetwindowclassa) | – | Waits | Waits |
| `RealGetWindowClassW` | user32.dll | implemented | `runtime/src/window.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-realgetwindowclassw) | – | Waits | Waits |
| `RealizePalette` | gdi32.dll | partial | `runtime/src/gdi.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/wingdi/nf-wingdi-realizepalette) | – | Waits | Waits |
| `realloc` | ucrtbase.dll, msvcrt.dll, msvcr100.dll, msvcr110.dll, msvcr120.dll, msvcr80.dll, msvcr90.dll | partial | `runtime/src/crt.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/cpp/c-runtime-library/reference/realloc) | 4 fields | Waits | Waits |
| `RebootCheckOnInstall` | advpack.dll | partial | `runtime/src/advpack.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/advpub/nf-advpub-rebootcheckoninstall) | – | Waits | Waits |
| `ReclaimVirtualMemory` | kernelbase.dll, kernel32.dll | partial | `runtime/src/k_memory.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/memoryapi/nf-memoryapi-reclaimvirtualmemory) | – | Waits | Waits |
| `Rectangle` | gdi32.dll | implemented | `runtime/src/gdi.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/wingdi/nf-wingdi-rectangle) | – | Waits | Waits |
| `RectInRegion` | gdi32.dll | implemented | `runtime/src/gdi.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/wingdi/nf-wingdi-rectinregion) | – | Waits | Waits |
| `RectVisible` | gdi32.dll | implemented | `runtime/src/gdi.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/wingdi/nf-wingdi-rectvisible) | – | Waits | Waits |
| `recv` | ws2_32.dll | implemented | `runtime/src/winsock.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/winsock/nf-winsock-recv) | – | Waits | Waits |
| `recvfrom` | ws2_32.dll | implemented | `runtime/src/winsock.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/winsock/nf-winsock-recvfrom) | – | Waits | Waits |
| `RedrawWindow` | user32.dll | implemented | `runtime/src/paint.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-redrawwindow) | – | Waits | Waits |
| `REExtendedRegisterClass` | riched20.dll | partial | `runtime/src/rich.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/controls/about-rich-edit-controls) | – | Waits | Waits |
| `RefreshPolicy` | userenv.dll | stub | `runtime/src/sys_rest.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/userenv/nf-userenv-refreshpolicy) | – | Waits | Waits |
| `RefreshPolicyEx` | userenv.dll | stub | `runtime/src/sys_rest.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/userenv/nf-userenv-refreshpolicyex) | – | Waits | Waits |
| `RegCloseKey` | kernelbase.dll, kernel32.dll, advapi32.dll | implemented | `runtime/src/k_reg.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/winreg/nf-winreg-regclosekey) | 3 fields | Waits | Waits |
| `RegConnectRegistryA` | advapi32.dll | implemented | `runtime/src/k_reg.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/winreg/nf-winreg-regconnectregistrya) | – | Waits | Waits |
| `RegConnectRegistryExA` | advapi32.dll | implemented | `runtime/src/advapi_rest.rt` | no page of its own | – | Waits | Waits |
| `RegConnectRegistryExW` | advapi32.dll | implemented | `runtime/src/advapi_rest.rt` | no page of its own | – | Waits | Waits |
| `RegConnectRegistryW` | advapi32.dll | implemented | `runtime/src/k_reg.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/winreg/nf-winreg-regconnectregistryw) | – | Waits | Waits |
| `RegCopyTreeA` | advapi32.dll | implemented | `runtime/src/shl_more.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/winreg/nf-winreg-regcopytreea) | – | Waits | Waits |
| `RegCopyTreeW` | advapi32.dll | implemented | `runtime/src/shl_more.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/winreg/nf-winreg-regcopytreew) | – | Waits | Waits |
| `RegCreateKeyA` | advapi32.dll | implemented | `runtime/src/k_reg.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/winreg/nf-winreg-regcreatekeya) | – | Waits | Waits |
| `RegCreateKeyExA` | kernelbase.dll, kernel32.dll, advapi32.dll | partial | `runtime/src/k_reg.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/winreg/nf-winreg-regcreatekeyexa) | 6 fields | Waits | Waits |
| `RegCreateKeyExW` | kernelbase.dll, kernel32.dll, advapi32.dll | partial | `runtime/src/k_reg.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/winreg/nf-winreg-regcreatekeyexw) | – | Waits | Waits |
| `RegCreateKeyTransactedA` | advapi32.dll | partial | `runtime/src/advapi_rest.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/winreg/nf-winreg-regcreatekeytransacteda) | – | Waits | Waits |
| `RegCreateKeyTransactedW` | advapi32.dll | partial | `runtime/src/advapi_more.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/winreg/nf-winreg-regcreatekeytransactedw) | – | Waits | Waits |
| `RegCreateKeyW` | advapi32.dll | implemented | `runtime/src/k_reg.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/winreg/nf-winreg-regcreatekeyw) | – | Waits | Waits |
| `RegDeleteKeyA` | advapi32.dll | implemented | `runtime/src/k_reg.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/winreg/nf-winreg-regdeletekeya) | 3 fields | Waits | Waits |
| `RegDeleteKeyExA` | kernelbase.dll, kernel32.dll, advapi32.dll | implemented | `runtime/src/k_reg.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/winreg/nf-winreg-regdeletekeyexa) | – | Waits | Waits |
| `RegDeleteKeyExW` | kernelbase.dll, kernel32.dll, advapi32.dll | implemented | `runtime/src/k_reg.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/winreg/nf-winreg-regdeletekeyexw) | – | Waits | Waits |
| `RegDeleteKeyTransactedA` | advapi32.dll | partial | `runtime/src/advapi_rest.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/winreg/nf-winreg-regdeletekeytransacteda) | – | Waits | Waits |
| `RegDeleteKeyTransactedW` | advapi32.dll | partial | `runtime/src/advapi_more.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/winreg/nf-winreg-regdeletekeytransactedw) | – | Waits | Waits |
| `RegDeleteKeyValueA` | advapi32.dll | implemented | `runtime/src/advapi_more.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/winreg/nf-winreg-regdeletekeyvaluea) | – | Waits | Waits |
| `RegDeleteKeyValueW` | advapi32.dll | implemented | `runtime/src/advapi_more.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/winreg/nf-winreg-regdeletekeyvaluew) | – | Waits | Waits |
| `RegDeleteKeyW` | advapi32.dll | implemented | `runtime/src/k_reg.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/winreg/nf-winreg-regdeletekeyw) | – | Waits | Waits |
| `RegDeleteTreeA` | kernelbase.dll, kernel32.dll, advapi32.dll | implemented | `runtime/src/k_reg.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/winreg/nf-winreg-regdeletetreea) | 2 fields | Waits | Waits |
| `RegDeleteTreeW` | kernelbase.dll, kernel32.dll, advapi32.dll | implemented | `runtime/src/k_reg.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/winreg/nf-winreg-regdeletetreew) | – | Waits | Waits |
| `RegDeleteValueA` | kernelbase.dll, kernel32.dll, advapi32.dll | implemented | `runtime/src/k_reg.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/winreg/nf-winreg-regdeletevaluea) | 2 fields | Waits | Waits |
| `RegDeleteValueW` | kernelbase.dll, kernel32.dll, advapi32.dll | implemented | `runtime/src/k_reg.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/winreg/nf-winreg-regdeletevaluew) | – | Waits | Waits |
| `RegDisablePredefinedCache` | advapi32.dll | implemented | `runtime/src/advapi_more.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/winreg/nf-winreg-regdisablepredefinedcache) | – | Waits | Waits |
| `RegDisablePredefinedCacheEx` | advapi32.dll | implemented | `runtime/src/advapi_more.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/winreg/nf-winreg-regdisablepredefinedcacheex) | – | Waits | Waits |
| `RegDisableReflectionKey` | advapi32.dll | implemented | `runtime/src/advapi_more.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/winreg/nf-winreg-regdisablereflectionkey) | – | Waits | Waits |
| `RegeditStart` | regedit.exe | partial | `runtime/src/regtools.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows-server/administration/windows-commands/regedit) | – | Waits | Waits |
| `RegEnableReflectionKey` | advapi32.dll | implemented | `runtime/src/advapi_more.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/winreg/nf-winreg-regenablereflectionkey) | – | Waits | Waits |
| `RegEnumKeyA` | advapi32.dll | implemented | `runtime/src/k_reg.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/winreg/nf-winreg-regenumkeya) | – | Waits | Waits |
| `RegEnumKeyExA` | kernelbase.dll, kernel32.dll, advapi32.dll | implemented | `runtime/src/k_reg.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/winreg/nf-winreg-regenumkeyexa) | 4 fields | Waits | Waits |
| `RegEnumKeyExW` | kernelbase.dll, kernel32.dll, advapi32.dll | implemented | `runtime/src/k_reg.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/winreg/nf-winreg-regenumkeyexw) | – | Waits | Waits |
| `RegEnumKeyW` | advapi32.dll | implemented | `runtime/src/k_reg.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/winreg/nf-winreg-regenumkeyw) | – | Waits | Waits |
| `RegEnumValueA` | kernelbase.dll, kernel32.dll, advapi32.dll | implemented | `runtime/src/k_reg.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/winreg/nf-winreg-regenumvaluea) | 9 fields | Waits | Waits |
| `RegEnumValueW` | kernelbase.dll, kernel32.dll, advapi32.dll | implemented | `runtime/src/k_reg.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/winreg/nf-winreg-regenumvaluew) | – | Waits | Waits |
| `RegFlushKey` | kernelbase.dll, kernel32.dll, advapi32.dll | implemented | `runtime/src/k_reg.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/winreg/nf-winreg-regflushkey) | – | Waits | Waits |
| `RegGetKeySecurity` | advapi32.dll | implemented | `runtime/src/advapi_rest.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/winreg/nf-winreg-reggetkeysecurity) | – | Waits | Waits |
| `RegGetValueA` | kernelbase.dll, kernel32.dll, advapi32.dll | implemented | `runtime/src/k_reg.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/winreg/nf-winreg-reggetvaluea) | 10 fields | Waits | Waits |
| `RegGetValueW` | kernelbase.dll, kernel32.dll, advapi32.dll | implemented | `runtime/src/k_reg.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/winreg/nf-winreg-reggetvaluew) | – | Waits | Waits |
| `RegInstall` | advpack.dll | implemented | `runtime/src/advpack.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/advpub/nf-advpub-reginstall) | – | Waits | Waits |
| `RegInstallW` | advpack.dll | implemented | `runtime/src/advpack.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/advpub/nf-advpub-reginstallw) | – | Waits | Waits |
| `RegisterActiveObject` | oleaut32.dll | implemented | `runtime/src/dispatch_api.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/oleauto/nf-oleauto-registeractiveobject) | – | Waits | Waits |
| `RegisterApplicationRecoveryCallback` | kernelbase.dll, kernel32.dll | stub | `runtime/src/k_spaces.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/winbase/nf-winbase-registerapplicationrecoverycallback) | – | Waits | Waits |
| `RegisterApplicationRestart` | kernelbase.dll, kernel32.dll | partial | `runtime/src/k_base.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/winbase/nf-winbase-registerapplicationrestart) | – | Waits | Waits |
| `RegisterAppStateChangeNotification` | kernelbase.dll, kernel32.dll | implemented | `runtime/src/appstate.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/appnotify/nf-appnotify-registerappstatechangenotification) | – | Waits | Waits |
| `RegisterBadMemoryNotification` | kernelbase.dll, kernel32.dll | stub | `runtime/src/k_spaces.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/memoryapi/nf-memoryapi-registerbadmemorynotification) | – | Waits | Waits |
| `RegisterBindStatusCallback` | urlmon.dll | stub | `runtime/src/urls.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/previous-versions/windows/internet-explorer/ie-developer/platform-apis/ms775123(v=vs.85)) | – | Waits | Waits |
| `RegisterClassA` | user32.dll | implemented | `runtime/src/window.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-registerclassa) | – | Waits | Waits |
| `RegisterClassExA` | user32.dll | implemented | `runtime/src/window.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-registerclassexa) | – | Waits | Waits |
| `RegisterClassExW` | user32.dll | implemented | `runtime/src/window.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-registerclassexw) | – | Waits | Waits |
| `RegisterClassW` | user32.dll | implemented | `runtime/src/window.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-registerclassw) | – | Waits | Waits |
| `RegisterClipboardFormatA` | user32.dll | implemented | `runtime/src/clipboard.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-registerclipboardformata) | – | Waits | Waits |
| `RegisterClipboardFormatW` | user32.dll | implemented | `runtime/src/clipboard.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-registerclipboardformatw) | – | Waits | Waits |
| `RegisterDeviceNotificationA` | user32.dll | partial | `runtime/src/display.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-registerdevicenotificationa) | – | Waits | Waits |
| `RegisterDeviceNotificationW` | user32.dll | partial | `runtime/src/display.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-registerdevicenotificationw) | – | Waits | Waits |
| `RegisterDragDrop` | ole32.dll | implemented | `runtime/src/dragdrop.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/ole2/nf-ole2-registerdragdrop) | – | Waits | Waits |
| `RegisterEventSourceA` | advapi32.dll | implemented | `runtime/src/advapi.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/winbase/nf-winbase-registereventsourcea) | – | Waits | Waits |
| `RegisterEventSourceW` | advapi32.dll | implemented | `runtime/src/advapi.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/winbase/nf-winbase-registereventsourcew) | 1 fields | Waits | Waits |
| `RegisterForTooltipDismissNotification` | user32.dll | stub | `runtime/src/odds.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-registerfortooltipdismissnotification) | – | Waits | Waits |
| `RegisterGPNotification` | userenv.dll | implemented | `runtime/src/shell_more.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/userenv/nf-userenv-registergpnotification) | – | Waits | Waits |
| `RegisterHotKey` | user32.dll | partial | `runtime/src/hotkeys.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-registerhotkey) | – | Waits | Waits |
| `RegisterOCX` | advpack.dll | implemented | `runtime/src/advpack.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/advpub/nf-advpub-registerocx) | – | Waits | Waits |
| `RegisterOCXW` | advpack.dll | implemented | `runtime/src/advpack.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/advpub/nf-advpub-registerocxw) | – | Waits | Waits |
| `RegisterPointerDeviceNotifications` | user32.dll | implemented | `runtime/src/display.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-registerpointerdevicenotifications) | – | Waits | Waits |
| `RegisterPointerInputTarget` | user32.dll | stub | `runtime/src/user_rest.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-registerpointerinputtarget) | – | Waits | Waits |
| `RegisterPointerInputTargetEx` | user32.dll | stub | `runtime/src/user_rest.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-registerpointerinputtargetex) | – | Waits | Waits |
| `RegisterPowerSettingNotification` | user32.dll | partial | `runtime/src/display.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-registerpowersettingnotification) | – | Waits | Waits |
| `RegisterRawInputDevices` | user32.dll | partial | `runtime/src/rawinput.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-registerrawinputdevices) | – | Waits | Waits |
| `RegisterScaleChangeEvent` | shcore.dll | implemented | `runtime/src/small.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/shellscalingapi/nf-shellscalingapi-registerscalechangeevent) | – | Waits | Waits |
| `RegisterServiceCtrlHandlerA` | advapi32.dll | implemented | `runtime/src/services.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/winsvc/nf-winsvc-registerservicectrlhandlera) | – | Waits | Waits |
| `RegisterServiceCtrlHandlerExA` | advapi32.dll | implemented | `runtime/src/services.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/winsvc/nf-winsvc-registerservicectrlhandlerexa) | – | Waits | Waits |
| `RegisterServiceCtrlHandlerExW` | advapi32.dll | implemented | `runtime/src/services.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/winsvc/nf-winsvc-registerservicectrlhandlerexw) | – | Waits | Waits |
| `RegisterServiceCtrlHandlerW` | advapi32.dll | implemented | `runtime/src/services.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/winsvc/nf-winsvc-registerservicectrlhandlerw) | – | Waits | Waits |
| `RegisterShellHookWindow` | user32.dll | stub | `runtime/src/user_rest.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-registershellhookwindow) | – | Waits | Waits |
| `RegisterSuspendResumeNotification` | user32.dll | partial | `runtime/src/display.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-registersuspendresumenotification) | – | Waits | Waits |
| `RegisterTouchHitTestingWindow` | user32.dll | stub | `runtime/src/user_rest.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-registertouchhittestingwindow) | – | Waits | Waits |
| `RegisterTouchWindow` | user32.dll | implemented | `runtime/src/display.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-registertouchwindow) | – | Waits | Waits |
| `RegisterTraceGuidsA` | advapi32.dll | implemented | `runtime/src/advapi.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/evntrace/nf-evntrace-registertraceguidsa) | – | Waits | Waits |
| `RegisterTraceGuidsW` | advapi32.dll | implemented | `runtime/src/advapi.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/evntrace/nf-evntrace-registertraceguidsw) | – | Waits | Waits |
| `RegisterTypeLib` | oleaut32.dll | partial | `runtime/src/typelib.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/oleauto/nf-oleauto-registertypelib) | – | Waits | Waits |
| `RegisterTypeLibForUser` | oleaut32.dll | partial | `runtime/src/typelib.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/oleauto/nf-oleauto-registertypelibforuser) | – | Waits | Waits |
| `RegisterWaitChainCOMCallback` | advapi32.dll | stub | `runtime/src/advapi_rest.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/wct/nf-wct-registerwaitchaincomcallback) | – | Waits | Waits |
| `RegisterWaitForSingleObject` | kernelbase.dll, kernel32.dll | implemented | `runtime/src/pool.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/winbase/nf-winbase-registerwaitforsingleobject) | – | Waits | Waits |
| `RegisterWaitForSingleObjectEx` | kernelbase.dll, kernel32.dll | implemented | `runtime/src/k_spaces.rt` | no page of its own | – | Waits | Waits |
| `RegisterWindowMessageA` | user32.dll | implemented | `runtime/src/window.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-registerwindowmessagea) | – | Waits | Waits |
| `RegisterWindowMessageW` | user32.dll | implemented | `runtime/src/window.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-registerwindowmessagew) | – | Waits | Waits |
| `RegLoadAppKeyA` | advapi32.dll | implemented | `runtime/src/k_reg.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/winreg/nf-winreg-regloadappkeya) | – | Waits | Waits |
| `RegLoadAppKeyW` | advapi32.dll | implemented | `runtime/src/k_reg.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/winreg/nf-winreg-regloadappkeyw) | – | Waits | Waits |
| `RegLoadKeyA` | advapi32.dll | implemented | `runtime/src/k_reg.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/winreg/nf-winreg-regloadkeya) | – | Waits | Waits |
| `RegLoadKeyW` | advapi32.dll | implemented | `runtime/src/k_reg.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/winreg/nf-winreg-regloadkeyw) | – | Waits | Waits |
| `RegLoadMUIStringA` | advapi32.dll | implemented | `runtime/src/advapi_rest.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/winreg/nf-winreg-regloadmuistringa) | – | Waits | Waits |
| `RegLoadMUIStringW` | advapi32.dll | implemented | `runtime/src/advapi_rest.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/winreg/nf-winreg-regloadmuistringw) | – | Waits | Waits |
| `RegNotifyChangeKeyValue` | advapi32.dll | implemented | `runtime/src/k_reg.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/winreg/nf-winreg-regnotifychangekeyvalue) | 3 fields | Waits | Waits |
| `RegOpenCurrentUser` | kernelbase.dll, kernel32.dll, advapi32.dll | implemented | `runtime/src/k_reg.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/winreg/nf-winreg-regopencurrentuser) | – | Waits | Waits |
| `RegOpenKeyA` | advapi32.dll | implemented | `runtime/src/k_reg.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/winreg/nf-winreg-regopenkeya) | – | Waits | Waits |
| `RegOpenKeyExA` | kernelbase.dll, kernel32.dll, advapi32.dll | implemented | `runtime/src/k_reg.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/winreg/nf-winreg-regopenkeyexa) | 1 fields | Waits | Waits |
| `RegOpenKeyExW` | kernelbase.dll, kernel32.dll, advapi32.dll | implemented | `runtime/src/k_reg.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/winreg/nf-winreg-regopenkeyexw) | – | Waits | Waits |
| `RegOpenKeyTransactedA` | advapi32.dll | partial | `runtime/src/advapi_rest.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/winreg/nf-winreg-regopenkeytransacteda) | – | Waits | Waits |
| `RegOpenKeyTransactedW` | advapi32.dll | partial | `runtime/src/advapi_more.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/winreg/nf-winreg-regopenkeytransactedw) | – | Waits | Waits |
| `RegOpenKeyW` | advapi32.dll | implemented | `runtime/src/k_reg.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/winreg/nf-winreg-regopenkeyw) | – | Waits | Waits |
| `RegOpenUserClassesRoot` | advapi32.dll | implemented | `runtime/src/advapi_rest.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/winreg/nf-winreg-regopenuserclassesroot) | – | Waits | Waits |
| `RegOverridePredefKey` | advapi32.dll | implemented | `runtime/src/advapi_rest.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/winreg/nf-winreg-regoverridepredefkey) | – | Waits | Waits |
| `RegQueryInfoKeyA` | kernelbase.dll, kernel32.dll, advapi32.dll | partial | `runtime/src/k_reg.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/winreg/nf-winreg-regqueryinfokeya) | 5 fields | Waits | Waits |
| `RegQueryInfoKeyW` | kernelbase.dll, kernel32.dll, advapi32.dll | partial | `runtime/src/k_reg.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/winreg/nf-winreg-regqueryinfokeyw) | – | Waits | Waits |
| `RegQueryMultipleValuesA` | advapi32.dll | implemented | `runtime/src/advapi_more.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/winreg/nf-winreg-regquerymultiplevaluesa) | – | Waits | Waits |
| `RegQueryMultipleValuesW` | advapi32.dll | implemented | `runtime/src/advapi_more.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/winreg/nf-winreg-regquerymultiplevaluesw) | – | Waits | Waits |
| `RegQueryReflectionKey` | advapi32.dll | implemented | `runtime/src/advapi_more.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/winreg/nf-winreg-regqueryreflectionkey) | – | Waits | Waits |
| `RegQueryValueA` | advapi32.dll | implemented | `runtime/src/k_reg.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/winreg/nf-winreg-regqueryvaluea) | – | Waits | Waits |
| `RegQueryValueExA` | kernelbase.dll, kernel32.dll, advapi32.dll | implemented | `runtime/src/k_reg.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/winreg/nf-winreg-regqueryvalueexa) | 15 fields | Waits | Waits |
| `RegQueryValueExW` | kernelbase.dll, kernel32.dll, advapi32.dll | implemented | `runtime/src/k_reg.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/winreg/nf-winreg-regqueryvalueexw) | 3 fields | Waits | Waits |
| `RegQueryValueW` | advapi32.dll | implemented | `runtime/src/k_reg.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/winreg/nf-winreg-regqueryvaluew) | – | Waits | Waits |
| `RegRenameKey` | advapi32.dll | implemented | `runtime/src/advapi_rest.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/winreg/nf-winreg-regrenamekey) | – | Waits | Waits |
| `RegReplaceKeyA` | advapi32.dll | stub | `runtime/src/advapi_rest.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/winreg/nf-winreg-regreplacekeya) | – | Waits | Waits |
| `RegReplaceKeyW` | advapi32.dll | stub | `runtime/src/advapi_rest.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/winreg/nf-winreg-regreplacekeyw) | – | Waits | Waits |
| `RegRestoreKeyA` | advapi32.dll | stub | `runtime/src/advapi_rest.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/winreg/nf-winreg-regrestorekeya) | – | Waits | Waits |
| `RegRestoreKeyW` | advapi32.dll | implemented | `runtime/src/k_reg.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/winreg/nf-winreg-regrestorekeyw) | – | Waits | Waits |
| `RegSaveKeyA` | advapi32.dll | stub | `runtime/src/advapi_rest.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/winreg/nf-winreg-regsavekeya) | – | Waits | Waits |
| `RegSaveKeyExA` | advapi32.dll | stub | `runtime/src/advapi_rest.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/winreg/nf-winreg-regsavekeyexa) | – | Waits | Waits |
| `RegSaveKeyExW` | advapi32.dll | implemented | `runtime/src/k_reg.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/winreg/nf-winreg-regsavekeyexw) | – | Waits | Waits |
| `RegSaveKeyW` | advapi32.dll | implemented | `runtime/src/k_reg.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/winreg/nf-winreg-regsavekeyw) | – | Waits | Waits |
| `RegSetKeySecurity` | advapi32.dll | partial | `runtime/src/advapi_rest.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/winreg/nf-winreg-regsetkeysecurity) | – | Waits | Waits |
| `RegSetKeyValueA` | advapi32.dll | implemented | `runtime/src/advapi_more.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/winreg/nf-winreg-regsetkeyvaluea) | – | Waits | Waits |
| `RegSetKeyValueW` | kernelbase.dll, kernel32.dll, advapi32.dll | implemented | `runtime/src/k_reg.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/winreg/nf-winreg-regsetkeyvaluew) | – | Waits | Waits |
| `RegSetValueA` | advapi32.dll | implemented | `runtime/src/k_reg.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/winreg/nf-winreg-regsetvaluea) | – | Waits | Waits |
| `RegSetValueExA` | kernelbase.dll, kernel32.dll, advapi32.dll | implemented | `runtime/src/k_reg.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/winreg/nf-winreg-regsetvalueexa) | 6 fields | Waits | Waits |
| `RegSetValueExW` | kernelbase.dll, kernel32.dll, advapi32.dll | implemented | `runtime/src/k_reg.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/winreg/nf-winreg-regsetvalueexw) | – | Waits | Waits |
| `RegSetValueW` | advapi32.dll | implemented | `runtime/src/k_reg.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/winreg/nf-winreg-regsetvaluew) | – | Waits | Waits |
| `RegStart` | reg.exe | partial | `runtime/src/regtools.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows-server/administration/windows-commands/reg) | – | Waits | Waits |
| `RegsvrStart` | regsvr32.exe | implemented | `runtime/src/tools.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows-server/administration/windows-commands/regsvr32) | – | Waits | Waits |
| `RegUnLoadKeyA` | advapi32.dll | stub | `runtime/src/advapi_rest.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/winreg/nf-winreg-regunloadkeya) | – | Waits | Waits |
| `RegUnLoadKeyW` | advapi32.dll | implemented | `runtime/src/k_reg.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/winreg/nf-winreg-regunloadkeyw) | – | Waits | Waits |
| `ReleaseActCtx` | kernelbase.dll, kernel32.dll | implemented | `runtime/src/k_actctx.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/winbase/nf-winbase-releaseactctx) | – | Waits | Waits |
| `ReleaseCapture` | user32.dll | implemented | `runtime/src/window.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-releasecapture) | – | Waits | Waits |
| `ReleaseDC` | user32.dll | implemented | `runtime/src/paint.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-releasedc) | – | Waits | Waits |
| `ReleaseMutex` | kernelbase.dll, kernel32.dll | implemented | `runtime/src/k_base.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/synchapi/nf-synchapi-releasemutex) | 4 fields | Waits | Waits |
| `ReleaseMutexWhenCallbackReturns` | kernelbase.dll, kernel32.dll | implemented | `runtime/src/pool.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/threadpoolapiset/nf-threadpoolapiset-releasemutexwhencallbackreturns) | – | Waits | Waits |
| `ReleasePseudoConsole` | kernelbase.dll, kernel32.dll | implemented | `runtime/src/pseudo.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/console/console-functions) | – | Waits | Waits |
| `ReleaseSemaphore` | kernelbase.dll, kernel32.dll | implemented | `runtime/src/k_base.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/synchapi/nf-synchapi-releasesemaphore) | 8 fields | Waits | Waits |
| `ReleaseSemaphoreWhenCallbackReturns` | kernelbase.dll, kernel32.dll | implemented | `runtime/src/pool.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/threadpoolapiset/nf-threadpoolapiset-releasesemaphorewhencallbackreturns) | – | Waits | Waits |
| `ReleaseStgMedium` | ole32.dll | partial | `runtime/src/dragdrop.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/ole2/nf-ole2-releasestgmedium) | – | Waits | Waits |
| `remainder` | ucrtbase.dll, msvcrt.dll, msvcr100.dll, msvcr110.dll, msvcr120.dll, msvcr80.dll, msvcr90.dll | implemented | the Mac's C library | [Microsoft Learn](https://learn.microsoft.com/en-us/cpp/c-runtime-library/reference/remainder-remainderf-remainderl) | 1 fields | Waits | Waits |
| `remainderf` | ucrtbase.dll, msvcrt.dll, msvcr100.dll, msvcr110.dll, msvcr120.dll, msvcr80.dll, msvcr90.dll | implemented | the Mac's C library | [Microsoft Learn](https://learn.microsoft.com/en-us/cpp/c-runtime-library/reference/remainder-remainderf-remainderl) | – | Waits | Waits |
| `remainderl` | ucrtbase.dll, msvcrt.dll, msvcr100.dll, msvcr110.dll, msvcr120.dll, msvcr80.dll, msvcr90.dll | implemented | the Mac's C library | [Microsoft Learn](https://learn.microsoft.com/en-us/cpp/c-runtime-library/reference/remainder-remainderf-remainderl) | – | Waits | Waits |
| `remove` | ucrtbase.dll, msvcrt.dll, msvcr100.dll, msvcr110.dll, msvcr120.dll, msvcr80.dll, msvcr90.dll | implemented | `runtime/src/crt_io.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/cpp/c-runtime-library/reference/remove-wremove) | 5 fields | Waits | Waits |
| `RemoveClipboardFormatListener` | user32.dll | implemented | `runtime/src/clipboard.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-removeclipboardformatlistener) | – | Waits | Waits |
| `RemoveDirectory2A` | kernelbase.dll, kernel32.dll | implemented | `runtime/src/k_spaces.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/fileapi/nf-fileapi-removedirectory2a) | – | Waits | Waits |
| `RemoveDirectory2W` | kernelbase.dll, kernel32.dll | implemented | `runtime/src/k_spaces.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/fileapi/nf-fileapi-removedirectory2w) | – | Waits | Waits |
| `RemoveDirectoryA` | kernelbase.dll, kernel32.dll | implemented | `runtime/src/k_files.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/fileapi/nf-fileapi-removedirectorya) | 6 fields | Waits | Waits |
| `RemoveDirectoryTransactedA` | kernelbase.dll, kernel32.dll | partial | `runtime/src/k_more_files.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/winbase/nf-winbase-removedirectorytransacteda) | – | Waits | Waits |
| `RemoveDirectoryTransactedW` | kernelbase.dll, kernel32.dll | partial | `runtime/src/k_more_files.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/winbase/nf-winbase-removedirectorytransactedw) | – | Waits | Waits |
| `RemoveDirectoryW` | kernelbase.dll, kernel32.dll | implemented | `runtime/src/k_files.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/fileapi/nf-fileapi-removedirectoryw) | – | Waits | Waits |
| `RemoveDllDirectory` | kernelbase.dll, kernel32.dll | implemented | `runtime/src/system.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/libloaderapi/nf-libloaderapi-removedlldirectory) | – | Waits | Waits |
| `RemoveFontMemResourceEx` | gdi32.dll | implemented | `runtime/src/gdi_fonts.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/wingdi/nf-wingdi-removefontmemresourceex) | – | Waits | Waits |
| `RemoveFontResourceA` | gdi32.dll | implemented | `runtime/src/gdi_fonts.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/wingdi/nf-wingdi-removefontresourcea) | – | Waits | Waits |
| `RemoveFontResourceExA` | gdi32.dll | implemented | `runtime/src/gdi_fonts.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/wingdi/nf-wingdi-removefontresourceexa) | – | Waits | Waits |
| `RemoveFontResourceExW` | gdi32.dll | implemented | `runtime/src/gdi_fonts.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/wingdi/nf-wingdi-removefontresourceexw) | – | Waits | Waits |
| `RemoveFontResourceW` | gdi32.dll | implemented | `runtime/src/gdi_fonts.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/wingdi/nf-wingdi-removefontresourcew) | – | Waits | Waits |
| `RemoveLocalAlternateComputerNameA` | kernelbase.dll, kernel32.dll | stub | `runtime/src/k_spaces.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/winbase/nf-winbase-removelocalalternatecomputernamea) | – | Waits | Waits |
| `RemoveLocalAlternateComputerNameW` | kernelbase.dll, kernel32.dll | stub | `runtime/src/k_spaces.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/winbase/nf-winbase-removelocalalternatecomputernamew) | – | Waits | Waits |
| `RemoveMenu` | user32.dll | implemented | `runtime/src/menu.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-removemenu) | – | Waits | Waits |
| `RemovePropA` | user32.dll | implemented | `runtime/src/window.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-removepropa) | – | Waits | Waits |
| `RemovePropW` | user32.dll | implemented | `runtime/src/window.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-removepropw) | – | Waits | Waits |
| `RemoveSecureMemoryCacheCallback` | kernelbase.dll, kernel32.dll | stub | `runtime/src/k_spaces.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/winbase/nf-winbase-removesecurememorycachecallback) | – | Waits | Waits |
| `RemoveTraceCallback` | advapi32.dll | stub | `runtime/src/advapi_rest.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/evntrace/nf-evntrace-removetracecallback) | – | Waits | Waits |
| `RemoveUsersFromEncryptedFile` | advapi32.dll | stub | `runtime/src/odds.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/winefs/nf-winefs-removeusersfromencryptedfile) | – | Waits | Waits |
| `RemoveWindowSubclass` | comctl32.dll | implemented | `runtime/src/common.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/commctrl/nf-commctrl-removewindowsubclass) | – | Waits | Waits |
| `remquo` | ucrtbase.dll, msvcrt.dll, msvcr100.dll, msvcr110.dll, msvcr120.dll, msvcr80.dll, msvcr90.dll | implemented | `runtime/src/crt_math.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/cpp/c-runtime-library/reference/remquo-remquof-remquol) | 6 fields | Waits | Waits |
| `remquof` | ucrtbase.dll, msvcrt.dll, msvcr100.dll, msvcr110.dll, msvcr120.dll, msvcr80.dll, msvcr90.dll | implemented | `runtime/src/crt_math.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/cpp/c-runtime-library/reference/remquo-remquof-remquol) | 2 fields | Waits | Waits |
| `rename` | ucrtbase.dll, msvcrt.dll, msvcr100.dll, msvcr110.dll, msvcr120.dll, msvcr80.dll, msvcr90.dll | implemented | `runtime/src/crt_io.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/cpp/c-runtime-library/reference/rename-wrename) | 5 fields | Waits | Waits |
| `ReOpenFile` | kernelbase.dll, kernel32.dll | partial | `runtime/src/k_files.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/winbase/nf-winbase-reopenfile) | – | Waits | Waits |
| `ReplaceFileA` | kernelbase.dll, kernel32.dll | partial | `runtime/src/k_files.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/winbase/nf-winbase-replacefilea) | – | Waits | Waits |
| `ReplaceFileW` | kernelbase.dll, kernel32.dll | partial | `runtime/src/k_files.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/winbase/nf-winbase-replacefilew) | – | Waits | Waits |
| `ReplacePartitionUnit` | kernelbase.dll, kernel32.dll | stub | `runtime/src/k_more_files.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/winbase/nf-winbase-replacepartitionunit) | – | Waits | Waits |
| `ReplaceTextA` | comdlg32.dll | implemented | `runtime/src/comdlg.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/commdlg/nf-commdlg-replacetexta) | – | Waits | Waits |
| `ReplaceTextW` | comdlg32.dll | implemented | `runtime/src/comdlg.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/commdlg/nf-commdlg-replacetextw) | – | Waits | Waits |
| `ReplyMessage` | user32.dll | implemented | `runtime/src/window.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-replymessage) | – | Waits | Waits |
| `ReportEventA` | advapi32.dll | implemented | `runtime/src/advapi.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/winbase/nf-winbase-reporteventa) | – | Waits | Waits |
| `ReportEventW` | advapi32.dll | implemented | `runtime/src/advapi.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/winbase/nf-winbase-reporteventw) | 1 fields | Waits | Waits |
| `ReportFault` | faultrep.dll | stub | `runtime/src/small.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/errorrep/nf-errorrep-reportfault) | – | Waits | Waits |
| `RequestDeviceWakeup` | kernelbase.dll, kernel32.dll | stub | `runtime/src/k_spaces.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/winbase/nf-winbase-requestdevicewakeup) | – | Waits | Waits |
| `RequestWakeupLatency` | kernelbase.dll, kernel32.dll | stub | `runtime/src/k_spaces.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/winbase/nf-winbase-requestwakeuplatency) | – | Waits | Waits |
| `ResetDCA` | gdi32.dll | implemented | `runtime/src/gdi_rest.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/wingdi/nf-wingdi-resetdca) | – | Waits | Waits |
| `ResetDCW` | gdi32.dll | implemented | `runtime/src/gdi_rest.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/wingdi/nf-wingdi-resetdcw) | – | Waits | Waits |
| `ResetEvent` | kernelbase.dll, kernel32.dll | implemented | `runtime/src/k_base.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/synchapi/nf-synchapi-resetevent) | 4 fields | Waits | Waits |
| `ResetPrinterA` | winspool.drv | stub | `runtime/src/small.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/winspool/nf-winspool-resetprintera) | – | Waits | Waits |
| `ResetPrinterW` | winspool.drv | stub | `runtime/src/small.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/winspool/nf-winspool-resetprinterw) | – | Waits | Waits |
| `ResetWriteWatch` | kernelbase.dll, kernel32.dll | implemented | `runtime/src/k_memory.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/memoryapi/nf-memoryapi-resetwritewatch) | – | Waits | Waits |
| `ResizePalette` | gdi32.dll | implemented | `runtime/src/glyphs.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/wingdi/nf-wingdi-resizepalette) | – | Waits | Waits |
| `ResizePseudoConsole` | kernelbase.dll, kernel32.dll | implemented | `runtime/src/pseudo.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/console/console-functions) | – | Waits | Waits |
| `ResizeVirtualDisk` | virtdisk.dll | stub | `runtime/src/everyday.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/virtdisk/nf-virtdisk-resizevirtualdisk) | – | Waits | Waits |
| `ResolveDelayLoadedAPI` | kernelbase.dll, kernel32.dll | partial | `runtime/src/k_spaces.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/devnotes/resolvedelayloadedapi) | – | Waits | Waits |
| `ResolveDelayLoadsFromDll` | kernelbase.dll, kernel32.dll | partial | `runtime/src/k_spaces.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/devnotes/resolvedelayloadsfromdll) | – | Waits | Waits |
| `ResolveIpNetEntry2` | iphlpapi.dll | stub | `runtime/src/net_rest.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/netioapi/nf-netioapi-resolveipnetentry2) | – | Waits | Waits |
| `ResolveLocaleName` | kernelbase.dll, kernel32.dll | implemented | `runtime/src/system.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/winnls/nf-winnls-resolvelocalename) | – | Waits | Waits |
| `RestartDialog` | shell32.dll | stub | `runtime/src/shell_rest.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/shlobj_core/nf-shlobj_core-restartdialog) | – | Waits | Waits |
| `RestartDialogEx` | shell32.dll | stub | `runtime/src/shell_rest.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/shlobj_core/nf-shlobj_core-restartdialogex) | – | Waits | Waits |
| `RestoreDC` | gdi32.dll | implemented | `runtime/src/gdi.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/wingdi/nf-wingdi-restoredc) | – | Waits | Waits |
| `RestoreMediaSense` | iphlpapi.dll | stub | `runtime/src/net_rest.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/iphlpapi/nf-iphlpapi-restoremediasense) | – | Waits | Waits |
| `ResumeThread` | kernelbase.dll, kernel32.dll | implemented | `runtime/src/k_base.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/processthreadsapi/nf-processthreadsapi-resumethread) | – | Waits | Waits |
| `RetrieveUrlCacheEntryFileA` | wininet.dll | stub | `runtime/src/inet.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/wininet/nf-wininet-retrieveurlcacheentryfilea) | – | Waits | Waits |
| `RetrieveUrlCacheEntryFileW` | wininet.dll | stub | `runtime/src/inet.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/wininet/nf-wininet-retrieveurlcacheentryfilew) | – | Waits | Waits |
| `RetrieveUrlCacheEntryStreamA` | wininet.dll | stub | `runtime/src/inet.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/wininet/nf-wininet-retrieveurlcacheentrystreama) | – | Waits | Waits |
| `RetrieveUrlCacheEntryStreamW` | wininet.dll | stub | `runtime/src/inet.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/wininet/nf-wininet-retrieveurlcacheentrystreamw) | – | Waits | Waits |
| `ReuseDDElParam` | user32.dll | implemented | `runtime/src/dde.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/dde/nf-dde-reuseddelparam) | – | Waits | Waits |
| `RevertSecurityContext` | secur32.dll | stub | `runtime/src/sspi.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/sspi/nf-sspi-revertsecuritycontext) | – | Waits | Waits |
| `RevertToSelf` | advapi32.dll | implemented | `runtime/src/token.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/securitybaseapi/nf-securitybaseapi-reverttoself) | – | Waits | Waits |
| `RevokeActiveObject` | oleaut32.dll | implemented | `runtime/src/dispatch_api.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/oleauto/nf-oleauto-revokeactiveobject) | – | Waits | Waits |
| `RevokeBindStatusCallback` | urlmon.dll | stub | `runtime/src/urls.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/previous-versions/windows/internet-explorer/ie-developer/platform-apis/ms775123(v=vs.85)) | – | Waits | Waits |
| `RevokeDragDrop` | ole32.dll | implemented | `runtime/src/dragdrop.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/ole2/nf-ole2-revokedragdrop) | – | Waits | Waits |
| `rewind` | ucrtbase.dll, msvcrt.dll, msvcr100.dll, msvcr110.dll, msvcr120.dll, msvcr80.dll, msvcr90.dll | implemented | `runtime/src/crt_io.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/cpp/c-runtime-library/reference/rewind) | 2 fields | Waits | Waits |
| `Rfc1766ToLcidA` | mlang.dll | implemented | `runtime/src/mlang.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/previous-versions/windows/internet-explorer/ie-developer/platform-apis/aa741208(v=vs.85)) | – | Waits | Waits |
| `Rfc1766ToLcidW` | mlang.dll | implemented | `runtime/src/mlang.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/previous-versions/windows/internet-explorer/ie-developer/platform-apis/aa741208(v=vs.85)) | – | Waits | Waits |
| `RichEdit10ANSIWndProc` | riched20.dll | implemented | `runtime/src/rich.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/controls/about-rich-edit-controls) | – | Waits | Waits |
| `RichEditANSIWndProc` | riched20.dll | implemented | `runtime/src/rich.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/controls/about-rich-edit-controls) | – | Waits | Waits |
| `rint` | ucrtbase.dll, msvcrt.dll, msvcr100.dll, msvcr110.dll, msvcr120.dll, msvcr80.dll, msvcr90.dll | implemented | the Mac's C library | [Microsoft Learn](https://learn.microsoft.com/en-us/cpp/c-runtime-library/reference/rint-rintf-rintl) | 1 fields | Waits | Waits |
| `rintf` | ucrtbase.dll, msvcrt.dll, msvcr100.dll, msvcr110.dll, msvcr120.dll, msvcr80.dll, msvcr90.dll | implemented | the Mac's C library | [Microsoft Learn](https://learn.microsoft.com/en-us/cpp/c-runtime-library/reference/rint-rintf-rintl) | – | Waits | Waits |
| `rintl` | ucrtbase.dll, msvcrt.dll, msvcr100.dll, msvcr110.dll, msvcr120.dll, msvcr80.dll, msvcr90.dll | implemented | the Mac's C library | [Microsoft Learn](https://learn.microsoft.com/en-us/cpp/c-runtime-library/reference/rint-rintf-rintl) | – | Waits | Waits |
| `RmCancelCurrentTask` | rstrtmgr.dll | partial | `runtime/src/restart.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/restartmanager/nf-restartmanager-rmcancelcurrenttask) | – | Waits | Waits |
| `RmEndSession` | rstrtmgr.dll | implemented | `runtime/src/restart.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/restartmanager/nf-restartmanager-rmendsession) | – | Waits | Waits |
| `RmGetList` | rstrtmgr.dll | partial | `runtime/src/restart.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/restartmanager/nf-restartmanager-rmgetlist) | – | Waits | Waits |
| `RmJoinSession` | rstrtmgr.dll | partial | `runtime/src/restart.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/restartmanager/nf-restartmanager-rmjoinsession) | – | Waits | Waits |
| `RmRegisterResources` | rstrtmgr.dll | partial | `runtime/src/restart.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/restartmanager/nf-restartmanager-rmregisterresources) | – | Waits | Waits |
| `RmRestart` | rstrtmgr.dll | partial | `runtime/src/restart.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/restartmanager/nf-restartmanager-rmrestart) | – | Waits | Waits |
| `RmShutdown` | rstrtmgr.dll | partial | `runtime/src/restart.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/restartmanager/nf-restartmanager-rmshutdown) | – | Waits | Waits |
| `RmStartSession` | rstrtmgr.dll | implemented | `runtime/src/restart.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/restartmanager/nf-restartmanager-rmstartsession) | – | Waits | Waits |
| `RoActivateInstance` | combase.dll | implemented | `runtime/src/winrt.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/roapi/nf-roapi-roactivateinstance) | – | Waits | Waits |
| `RoCaptureErrorContext` | combase.dll | implemented | `runtime/src/errorinfo.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/roerrorapi/nf-roerrorapi-rocaptureerrorcontext) | – | Waits | Waits |
| `RoClearError` | combase.dll | implemented | `runtime/src/errorinfo.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/roerrorapi/nf-roerrorapi-roclearerror) | – | Waits | Waits |
| `RoFailFastWithErrorContext` | combase.dll | implemented | `runtime/src/errorinfo.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/roerrorapi/nf-roerrorapi-rofailfastwitherrorcontext) | – | Waits | Waits |
| `RoGetActivationFactory` | combase.dll | partial | `runtime/src/winrt.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/roapi/nf-roapi-rogetactivationfactory) | – | Waits | Waits |
| `RoGetAgileReference` | combase.dll | implemented | `runtime/src/marshal.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/combaseapi/nf-combaseapi-rogetagilereference) | – | Waits | Waits |
| `RoGetApartmentIdentifier` | combase.dll | implemented | `runtime/src/apartment.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/roapi/nf-roapi-rogetapartmentidentifier) | – | Waits | Waits |
| `RoGetBufferMarshaler` | combase.dll | stub | `runtime/src/apartment.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/roapi/nf-roapi-rogetbuffermarshaler) | – | Waits | Waits |
| `RoGetErrorReportingFlags` | combase.dll | implemented | `runtime/src/errorinfo.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/roerrorapi/nf-roerrorapi-rogeterrorreportingflags) | – | Waits | Waits |
| `RoGetMatchingRestrictedErrorInfo` | combase.dll | implemented | `runtime/src/errorinfo.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/roerrorapi/nf-roerrorapi-rogetmatchingrestrictederrorinfo) | – | Waits | Waits |
| `RoInitialize` | combase.dll | implemented | `runtime/src/apartment.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/roapi/nf-roapi-roinitialize) | 1 fields | Waits | Waits |
| `RollbackTransaction` | ktmw32.dll | stub | `runtime/src/small.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/ktmw32/nf-ktmw32-rollbacktransaction) | – | Waits | Waits |
| `RoOriginateError` | combase.dll | implemented | `runtime/src/errorinfo.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/roerrorapi/nf-roerrorapi-rooriginateerror) | – | Waits | Waits |
| `RoOriginateErrorW` | combase.dll | implemented | `runtime/src/errorinfo.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/roerrorapi/nf-roerrorapi-rooriginateerrorw) | – | Waits | Waits |
| `RoOriginateLanguageException` | combase.dll | implemented | `runtime/src/errorinfo.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/roerrorapi/nf-roerrorapi-rooriginatelanguageexception) | – | Waits | Waits |
| `RoRegisterActivationFactories` | combase.dll | implemented | `runtime/src/winrt.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/roapi/nf-roapi-roregisteractivationfactories) | – | Waits | Waits |
| `RoRegisterForApartmentShutdown` | combase.dll | partial | `runtime/src/apartment.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/roapi/nf-roapi-roregisterforapartmentshutdown) | – | Waits | Waits |
| `RoReportFailedDelegate` | combase.dll | implemented | `runtime/src/errorinfo.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/roerrorapi/nf-roerrorapi-roreportfaileddelegate) | – | Waits | Waits |
| `RoReportUnhandledError` | combase.dll | partial | `runtime/src/errorinfo.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/roerrorapi/nf-roerrorapi-roreportunhandlederror) | – | Waits | Waits |
| `RoResolveRestrictedErrorInfoReference` | combase.dll | partial | `runtime/src/errorinfo.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/roerrorapi/nf-roerrorapi-roresolverestrictederrorinforeference) | – | Waits | Waits |
| `RoRevokeActivationFactories` | combase.dll | implemented | `runtime/src/winrt.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/roapi/nf-roapi-rorevokeactivationfactories) | – | Waits | Waits |
| `RoSetErrorReportingFlags` | combase.dll | implemented | `runtime/src/errorinfo.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/roerrorapi/nf-roerrorapi-roseterrorreportingflags) | – | Waits | Waits |
| `RoTransformError` | combase.dll | implemented | `runtime/src/errorinfo.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/roerrorapi/nf-roerrorapi-rotransformerror) | – | Waits | Waits |
| `RoTransformErrorW` | combase.dll | implemented | `runtime/src/errorinfo.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/roerrorapi/nf-roerrorapi-rotransformerrorw) | – | Waits | Waits |
| `round` | ucrtbase.dll, msvcrt.dll, msvcr100.dll, msvcr110.dll, msvcr120.dll, msvcr80.dll, msvcr90.dll | implemented | the Mac's C library | [Microsoft Learn](https://learn.microsoft.com/en-us/cpp/c-runtime-library/reference/round-roundf-roundl) | 3 fields | Waits | Waits |
| `roundf` | ucrtbase.dll, msvcrt.dll, msvcr100.dll, msvcr110.dll, msvcr120.dll, msvcr80.dll, msvcr90.dll | implemented | the Mac's C library | [Microsoft Learn](https://learn.microsoft.com/en-us/cpp/c-runtime-library/reference/round-roundf-roundl) | – | Waits | Waits |
| `roundl` | ucrtbase.dll, msvcrt.dll, msvcr100.dll, msvcr110.dll, msvcr120.dll, msvcr80.dll, msvcr90.dll | implemented | the Mac's C library | [Microsoft Learn](https://learn.microsoft.com/en-us/cpp/c-runtime-library/reference/round-roundf-roundl) | – | Waits | Waits |
| `RoundRect` | gdi32.dll | implemented | `runtime/src/gdi.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/wingdi/nf-wingdi-roundrect) | – | Waits | Waits |
| `RoUninitialize` | combase.dll | implemented | `runtime/src/apartment.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/roapi/nf-roapi-rouninitialize) | – | Waits | Waits |
| `RoUnregisterForApartmentShutdown` | combase.dll | implemented | `runtime/src/apartment.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/roapi/nf-roapi-rounregisterforapartmentshutdown) | – | Waits | Waits |
| `RouterAssert` | rtutils.dll | stub | `runtime/src/everyday.rt` | no page of its own | – | Waits | Waits |
| `RouterGetErrorStringA` | rtutils.dll | implemented | `runtime/src/everyday.rt` | no page of its own | – | Waits | Waits |
| `RouterGetErrorStringW` | rtutils.dll | implemented | `runtime/src/everyday.rt` | no page of its own | – | Waits | Waits |
| `RouterLogDeregisterA` | rtutils.dll | implemented | `runtime/src/everyday.rt` | no page of its own | – | Waits | Waits |
| `RouterLogDeregisterW` | rtutils.dll | implemented | `runtime/src/everyday.rt` | no page of its own | – | Waits | Waits |
| `RouterLogEventA` | rtutils.dll | partial | `runtime/src/everyday.rt` | no page of its own | – | Waits | Waits |
| `RouterLogEventDataA` | rtutils.dll | stub | `runtime/src/everyday.rt` | no page of its own | – | Waits | Waits |
| `RouterLogEventDataW` | rtutils.dll | stub | `runtime/src/everyday.rt` | no page of its own | – | Waits | Waits |
| `RouterLogEventExA` | rtutils.dll | stub | `runtime/src/everyday.rt` | no page of its own | – | Waits | Waits |
| `RouterLogEventExW` | rtutils.dll | stub | `runtime/src/everyday.rt` | no page of its own | – | Waits | Waits |
| `RouterLogEventStringA` | rtutils.dll | stub | `runtime/src/everyday.rt` | no page of its own | – | Waits | Waits |
| `RouterLogEventStringW` | rtutils.dll | stub | `runtime/src/everyday.rt` | no page of its own | – | Waits | Waits |
| `RouterLogEventValistExA` | rtutils.dll | stub | `runtime/src/everyday.rt` | no page of its own | – | Waits | Waits |
| `RouterLogEventValistExW` | rtutils.dll | stub | `runtime/src/everyday.rt` | no page of its own | – | Waits | Waits |
| `RouterLogEventW` | rtutils.dll | partial | `runtime/src/everyday.rt` | no page of its own | – | Waits | Waits |
| `RouterLogRegisterA` | rtutils.dll | implemented | `runtime/src/everyday.rt` | no page of its own | – | Waits | Waits |
| `RouterLogRegisterW` | rtutils.dll | implemented | `runtime/src/everyday.rt` | no page of its own | – | Waits | Waits |
| `RpcAsyncAbortCall` | rpcrt4.dll | partial | `runtime/src/rpc.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/rpcdce/nf-rpcdce-rpcasyncabortcall) | – | Waits | Waits |
| `RpcAsyncCancelCall` | rpcrt4.dll | partial | `runtime/src/rpc.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/rpcdce/nf-rpcdce-rpcasynccancelcall) | – | Waits | Waits |
| `RpcAsyncCompleteCall` | rpcrt4.dll | partial | `runtime/src/rpc.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/rpcdce/nf-rpcdce-rpcasynccompletecall) | – | Waits | Waits |
| `RpcAsyncGetCallStatus` | rpcrt4.dll | partial | `runtime/src/rpc.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/rpcdce/nf-rpcdce-rpcasyncgetcallstatus) | – | Waits | Waits |
| `RpcAsyncInitializeHandle` | rpcrt4.dll | partial | `runtime/src/rpc.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/rpcdce/nf-rpcdce-rpcasyncinitializehandle) | – | Waits | Waits |
| `RpcBindingCopy` | rpcrt4.dll | implemented | `runtime/src/rpc.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/rpcdce/nf-rpcdce-rpcbindingcopy) | – | Waits | Waits |
| `RpcBindingFree` | rpcrt4.dll | implemented | `runtime/src/rpc.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/rpcdce/nf-rpcdce-rpcbindingfree) | – | Waits | Waits |
| `RpcBindingFromStringBindingA` | rpcrt4.dll | implemented | `runtime/src/rpc.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/rpcdce/nf-rpcdce-rpcbindingfromstringbindinga) | – | Waits | Waits |
| `RpcBindingFromStringBindingW` | rpcrt4.dll | implemented | `runtime/src/rpc.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/rpcdce/nf-rpcdce-rpcbindingfromstringbindingw) | – | Waits | Waits |
| `RpcBindingInqAuthClientA` | rpcrt4.dll | implemented | `runtime/src/rpc.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/rpcdce/nf-rpcdce-rpcbindinginqauthclienta) | – | Waits | Waits |
| `RpcBindingInqAuthClientW` | rpcrt4.dll | implemented | `runtime/src/rpc.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/rpcdce/nf-rpcdce-rpcbindinginqauthclientw) | – | Waits | Waits |
| `RpcBindingInqAuthInfoA` | rpcrt4.dll | partial | `runtime/src/rpc.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/rpcdce/nf-rpcdce-rpcbindinginqauthinfoa) | – | Waits | Waits |
| `RpcBindingInqAuthInfoW` | rpcrt4.dll | partial | `runtime/src/rpc.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/rpcdce/nf-rpcdce-rpcbindinginqauthinfow) | – | Waits | Waits |
| `RpcBindingInqObject` | rpcrt4.dll | implemented | `runtime/src/rpc.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/rpcdce/nf-rpcdce-rpcbindinginqobject) | – | Waits | Waits |
| `RpcBindingInqOption` | rpcrt4.dll | partial | `runtime/src/rpc.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/rpcdce/nf-rpcdce-rpcbindinginqoption) | – | Waits | Waits |
| `RpcBindingReset` | rpcrt4.dll | implemented | `runtime/src/rpc.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/rpcdce/nf-rpcdce-rpcbindingreset) | – | Waits | Waits |
| `RpcBindingServerFromClient` | rpcrt4.dll | implemented | `runtime/src/rpc.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/rpcdce/nf-rpcdce-rpcbindingserverfromclient) | – | Waits | Waits |
| `RpcBindingSetAuthInfoA` | rpcrt4.dll | partial | `runtime/src/rpc.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/rpcdce/nf-rpcdce-rpcbindingsetauthinfoa) | – | Waits | Waits |
| `RpcBindingSetAuthInfoExA` | rpcrt4.dll | partial | `runtime/src/rpc.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/rpcdce/nf-rpcdce-rpcbindingsetauthinfoexa) | – | Waits | Waits |
| `RpcBindingSetAuthInfoExW` | rpcrt4.dll | partial | `runtime/src/rpc.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/rpcdce/nf-rpcdce-rpcbindingsetauthinfoexw) | – | Waits | Waits |
| `RpcBindingSetAuthInfoW` | rpcrt4.dll | partial | `runtime/src/rpc.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/rpcdce/nf-rpcdce-rpcbindingsetauthinfow) | – | Waits | Waits |
| `RpcBindingSetObject` | rpcrt4.dll | implemented | `runtime/src/rpc.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/rpcdce/nf-rpcdce-rpcbindingsetobject) | – | Waits | Waits |
| `RpcBindingSetOption` | rpcrt4.dll | partial | `runtime/src/rpc.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/rpcdce/nf-rpcdce-rpcbindingsetoption) | – | Waits | Waits |
| `RpcBindingToStringBindingA` | rpcrt4.dll | implemented | `runtime/src/rpc.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/rpcdce/nf-rpcdce-rpcbindingtostringbindinga) | – | Waits | Waits |
| `RpcBindingToStringBindingW` | rpcrt4.dll | implemented | `runtime/src/rpc.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/rpcdce/nf-rpcdce-rpcbindingtostringbindingw) | – | Waits | Waits |
| `RpcBindingVectorFree` | rpcrt4.dll | implemented | `runtime/src/rpc.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/rpcdce/nf-rpcdce-rpcbindingvectorfree) | – | Waits | Waits |
| `RpcCancelThread` | rpcrt4.dll | partial | `runtime/src/rpc.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/rpcdce/nf-rpcdce-rpccancelthread) | – | Waits | Waits |
| `RpcCancelThreadEx` | rpcrt4.dll | partial | `runtime/src/rpc.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/rpcdce/nf-rpcdce-rpccancelthreadex) | – | Waits | Waits |
| `RpcEpRegisterA` | rpcrt4.dll | partial | `runtime/src/rpc.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/rpcdce/nf-rpcdce-rpcepregistera) | – | Waits | Waits |
| `RpcEpRegisterNoReplaceA` | rpcrt4.dll | partial | `runtime/src/rpc.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/rpcdce/nf-rpcdce-rpcepregisternoreplacea) | – | Waits | Waits |
| `RpcEpRegisterNoReplaceW` | rpcrt4.dll | partial | `runtime/src/rpc.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/rpcdce/nf-rpcdce-rpcepregisternoreplacew) | – | Waits | Waits |
| `RpcEpRegisterW` | rpcrt4.dll | partial | `runtime/src/rpc.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/rpcdce/nf-rpcdce-rpcepregisterw) | – | Waits | Waits |
| `RpcEpResolveBinding` | rpcrt4.dll | implemented | `runtime/src/rpc.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/rpcdce/nf-rpcdce-rpcepresolvebinding) | – | Waits | Waits |
| `RpcEpUnregister` | rpcrt4.dll | partial | `runtime/src/rpc.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/rpcdce/nf-rpcdce-rpcepunregister) | – | Waits | Waits |
| `RpcErrorClearInformation` | rpcrt4.dll | implemented | `runtime/src/rpc.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/rpcdce/nf-rpcdce-rpcerrorclearinformation) | – | Waits | Waits |
| `RpcErrorEndEnumeration` | rpcrt4.dll | implemented | `runtime/src/rpc.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/rpcdce/nf-rpcdce-rpcerrorendenumeration) | – | Waits | Waits |
| `RpcErrorGetNextRecord` | rpcrt4.dll | implemented | `runtime/src/rpc.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/rpcdce/nf-rpcdce-rpcerrorgetnextrecord) | – | Waits | Waits |
| `RpcErrorGetNumberOfRecords` | rpcrt4.dll | implemented | `runtime/src/rpc.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/rpcdce/nf-rpcdce-rpcerrorgetnumberofrecords) | – | Waits | Waits |
| `RpcErrorResetEnumeration` | rpcrt4.dll | implemented | `runtime/src/rpc.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/rpcdce/nf-rpcdce-rpcerrorresetenumeration) | – | Waits | Waits |
| `RpcErrorStartEnumeration` | rpcrt4.dll | implemented | `runtime/src/rpc.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/rpcdce/nf-rpcdce-rpcerrorstartenumeration) | – | Waits | Waits |
| `RpcExceptionFilter` | rpcrt4.dll | implemented | `runtime/src/rpc.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/rpcdce/nf-rpcdce-rpcexceptionfilter) | – | Waits | Waits |
| `RpcIfInqId` | rpcrt4.dll | implemented | `runtime/src/rpc.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/rpcdce/nf-rpcdce-rpcifinqid) | – | Waits | Waits |
| `RpcImpersonateClient` | rpcrt4.dll | implemented | `runtime/src/rpc.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/rpcdce/nf-rpcdce-rpcimpersonateclient) | – | Waits | Waits |
| `RpcMgmtEnableIdleCleanup` | rpcrt4.dll | implemented | `runtime/src/rpc.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/rpcdce/nf-rpcdce-rpcmgmtenableidlecleanup) | – | Waits | Waits |
| `RpcMgmtInqComTimeout` | rpcrt4.dll | implemented | `runtime/src/rpc.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/rpcdce/nf-rpcdce-rpcmgmtinqcomtimeout) | – | Waits | Waits |
| `RpcMgmtIsServerListening` | rpcrt4.dll | implemented | `runtime/src/rpc.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/rpcdce/nf-rpcdce-rpcmgmtisserverlistening) | – | Waits | Waits |
| `RpcMgmtSetCancelTimeout` | rpcrt4.dll | implemented | `runtime/src/rpc.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/rpcdce/nf-rpcdce-rpcmgmtsetcanceltimeout) | – | Waits | Waits |
| `RpcMgmtSetComTimeout` | rpcrt4.dll | partial | `runtime/src/rpc.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/rpcdce/nf-rpcdce-rpcmgmtsetcomtimeout) | – | Waits | Waits |
| `RpcMgmtSetServerStackSize` | rpcrt4.dll | partial | `runtime/src/rpc.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/rpcdce/nf-rpcdce-rpcmgmtsetserverstacksize) | – | Waits | Waits |
| `RpcMgmtStopServerListening` | rpcrt4.dll | partial | `runtime/src/rpc.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/rpcdce/nf-rpcdce-rpcmgmtstopserverlistening) | – | Waits | Waits |
| `RpcMgmtWaitServerListen` | rpcrt4.dll | implemented | `runtime/src/rpc.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/rpcdce/nf-rpcdce-rpcmgmtwaitserverlisten) | – | Waits | Waits |
| `RpcNetworkInqProtseqsA` | rpcrt4.dll | implemented | `runtime/src/uuid.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/rpcdce/nf-rpcdce-rpcnetworkinqprotseqsa) | – | Waits | Waits |
| `RpcNetworkInqProtseqsW` | rpcrt4.dll | implemented | `runtime/src/uuid.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/rpcdce/nf-rpcdce-rpcnetworkinqprotseqsw) | – | Waits | Waits |
| `RpcNetworkIsProtseqValidA` | rpcrt4.dll | implemented | `runtime/src/uuid.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/rpcdce/nf-rpcdce-rpcnetworkisprotseqvalida) | – | Waits | Waits |
| `RpcNetworkIsProtseqValidW` | rpcrt4.dll | implemented | `runtime/src/uuid.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/rpcdce/nf-rpcdce-rpcnetworkisprotseqvalidw) | – | Waits | Waits |
| `RpcProtseqVectorFreeA` | rpcrt4.dll | implemented | `runtime/src/uuid.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/rpcdce/nf-rpcdce-rpcprotseqvectorfreea) | – | Waits | Waits |
| `RpcProtseqVectorFreeW` | rpcrt4.dll | implemented | `runtime/src/uuid.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/rpcdce/nf-rpcdce-rpcprotseqvectorfreew) | – | Waits | Waits |
| `RpcRaiseException` | rpcrt4.dll | implemented | `runtime/src/rpc.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/rpcdce/nf-rpcdce-rpcraiseexception) | – | Waits | Waits |
| `RpcRevertToSelf` | rpcrt4.dll | implemented | `runtime/src/rpc.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/rpcdce/nf-rpcdce-rpcreverttoself) | – | Waits | Waits |
| `RpcRevertToSelfEx` | rpcrt4.dll | implemented | `runtime/src/rpc.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/rpcdce/nf-rpcdce-rpcreverttoselfex) | – | Waits | Waits |
| `RpcServerInqBindingHandle` | rpcrt4.dll | implemented | `runtime/src/rpc.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/rpcdce/nf-rpcdce-rpcserverinqbindinghandle) | – | Waits | Waits |
| `RpcServerInqBindings` | rpcrt4.dll | implemented | `runtime/src/rpc.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/rpcdce/nf-rpcdce-rpcserverinqbindings) | – | Waits | Waits |
| `RpcServerInqCallAttributesA` | rpcrt4.dll | partial | `runtime/src/rpc.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/rpcdce/nf-rpcdce-rpcserverinqcallattributesa) | – | Waits | Waits |
| `RpcServerInqCallAttributesW` | rpcrt4.dll | partial | `runtime/src/rpc.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/rpcdce/nf-rpcdce-rpcserverinqcallattributesw) | – | Waits | Waits |
| `RpcServerInqDefaultPrincNameA` | rpcrt4.dll | implemented | `runtime/src/rpc.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/rpcdce/nf-rpcdce-rpcserverinqdefaultprincnamea) | – | Waits | Waits |
| `RpcServerInqDefaultPrincNameW` | rpcrt4.dll | implemented | `runtime/src/rpc.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/rpcdce/nf-rpcdce-rpcserverinqdefaultprincnamew) | – | Waits | Waits |
| `RpcServerListen` | rpcrt4.dll | implemented | `runtime/src/rpc.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/rpcdce/nf-rpcdce-rpcserverlisten) | – | Waits | Waits |
| `RpcServerRegisterAuthInfoA` | rpcrt4.dll | partial | `runtime/src/rpc.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/rpcdce/nf-rpcdce-rpcserverregisterauthinfoa) | – | Waits | Waits |
| `RpcServerRegisterAuthInfoW` | rpcrt4.dll | partial | `runtime/src/rpc.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/rpcdce/nf-rpcdce-rpcserverregisterauthinfow) | – | Waits | Waits |
| `RpcServerRegisterIf` | rpcrt4.dll | implemented | `runtime/src/rpc.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/rpcdce/nf-rpcdce-rpcserverregisterif) | – | Waits | Waits |
| `RpcServerRegisterIf2` | rpcrt4.dll | partial | `runtime/src/rpc.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/rpcdce/nf-rpcdce-rpcserverregisterif2) | – | Waits | Waits |
| `RpcServerRegisterIf3` | rpcrt4.dll | partial | `runtime/src/rpc.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/rpcdce/nf-rpcdce-rpcserverregisterif3) | – | Waits | Waits |
| `RpcServerRegisterIfEx` | rpcrt4.dll | partial | `runtime/src/rpc.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/rpcdce/nf-rpcdce-rpcserverregisterifex) | – | Waits | Waits |
| `RpcServerTestCancel` | rpcrt4.dll | implemented | `runtime/src/rpc.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/rpcdce/nf-rpcdce-rpcservertestcancel) | – | Waits | Waits |
| `RpcServerUnregisterIf` | rpcrt4.dll | partial | `runtime/src/rpc.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/rpcdce/nf-rpcdce-rpcserverunregisterif) | – | Waits | Waits |
| `RpcServerUnregisterIfEx` | rpcrt4.dll | partial | `runtime/src/rpc.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/rpcdce/nf-rpcdce-rpcserverunregisterifex) | – | Waits | Waits |
| `RpcServerUseAllProtseqs` | rpcrt4.dll | partial | `runtime/src/rpc.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/rpcdce/nf-rpcdce-rpcserveruseallprotseqs) | – | Waits | Waits |
| `RpcServerUseAllProtseqsIf` | rpcrt4.dll | partial | `runtime/src/rpc.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/rpcdce/nf-rpcdce-rpcserveruseallprotseqsif) | – | Waits | Waits |
| `RpcServerUseProtseqA` | rpcrt4.dll | partial | `runtime/src/rpc.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/rpcdce/nf-rpcdce-rpcserveruseprotseqa) | – | Waits | Waits |
| `RpcServerUseProtseqEpA` | rpcrt4.dll | partial | `runtime/src/rpc.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/rpcdce/nf-rpcdce-rpcserveruseprotseqepa) | – | Waits | Waits |
| `RpcServerUseProtseqEpExA` | rpcrt4.dll | partial | `runtime/src/rpc.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/rpcdce/nf-rpcdce-rpcserveruseprotseqepexa) | – | Waits | Waits |
| `RpcServerUseProtseqEpExW` | rpcrt4.dll | partial | `runtime/src/rpc.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/rpcdce/nf-rpcdce-rpcserveruseprotseqepexw) | – | Waits | Waits |
| `RpcServerUseProtseqEpW` | rpcrt4.dll | partial | `runtime/src/rpc.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/rpcdce/nf-rpcdce-rpcserveruseprotseqepw) | – | Waits | Waits |
| `RpcServerUseProtseqIfA` | rpcrt4.dll | implemented | `runtime/src/rpc.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/rpcdce/nf-rpcdce-rpcserveruseprotseqifa) | – | Waits | Waits |
| `RpcServerUseProtseqIfW` | rpcrt4.dll | implemented | `runtime/src/rpc.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/rpcdce/nf-rpcdce-rpcserveruseprotseqifw) | – | Waits | Waits |
| `RpcServerUseProtseqW` | rpcrt4.dll | partial | `runtime/src/rpc.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/rpcdce/nf-rpcdce-rpcserveruseprotseqw) | – | Waits | Waits |
| `RpcServerYield` | rpcrt4.dll | implemented | `runtime/src/rpc.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/rpcdce/nf-rpcdce-rpcserveryield) | – | Waits | Waits |
| `RpcSmAllocate` | rpcrt4.dll | partial | `runtime/src/rpc.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/rpcdce/nf-rpcdce-rpcsmallocate) | – | Waits | Waits |
| `RpcSmDestroyClientContext` | rpcrt4.dll | implemented | `runtime/src/rpc.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/rpcdce/nf-rpcdce-rpcsmdestroyclientcontext) | – | Waits | Waits |
| `RpcSmDisableAllocate` | rpcrt4.dll | implemented | `runtime/src/rpc.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/rpcdce/nf-rpcdce-rpcsmdisableallocate) | – | Waits | Waits |
| `RpcSmEnableAllocate` | rpcrt4.dll | implemented | `runtime/src/rpc.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/rpcdce/nf-rpcdce-rpcsmenableallocate) | – | Waits | Waits |
| `RpcSmFree` | rpcrt4.dll | implemented | `runtime/src/rpc.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/rpcdce/nf-rpcdce-rpcsmfree) | – | Waits | Waits |
| `RpcSsAllocate` | rpcrt4.dll | partial | `runtime/src/rpc.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/rpcdce/nf-rpcdce-rpcssallocate) | – | Waits | Waits |
| `RpcSsContextLockExclusive` | rpcrt4.dll | implemented | `runtime/src/rpc.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/rpcdce/nf-rpcdce-rpcsscontextlockexclusive) | – | Waits | Waits |
| `RpcSsContextLockShared` | rpcrt4.dll | implemented | `runtime/src/rpc.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/rpcdce/nf-rpcdce-rpcsscontextlockshared) | – | Waits | Waits |
| `RpcSsDestroyClientContext` | rpcrt4.dll | implemented | `runtime/src/rpc.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/rpcdce/nf-rpcdce-rpcssdestroyclientcontext) | – | Waits | Waits |
| `RpcSsDisableAllocate` | rpcrt4.dll | implemented | `runtime/src/rpc.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/rpcdce/nf-rpcdce-rpcssdisableallocate) | – | Waits | Waits |
| `RpcSsDontSerializeContext` | rpcrt4.dll | implemented | `runtime/src/rpc.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/rpcdce/nf-rpcdce-rpcssdontserializecontext) | – | Waits | Waits |
| `RpcSsEnableAllocate` | rpcrt4.dll | implemented | `runtime/src/rpc.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/rpcdce/nf-rpcdce-rpcssenableallocate) | – | Waits | Waits |
| `RpcSsFree` | rpcrt4.dll | implemented | `runtime/src/rpc.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/rpcdce/nf-rpcdce-rpcssfree) | – | Waits | Waits |
| `RpcSsGetContextBinding` | rpcrt4.dll | implemented | `runtime/src/rpc.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/rpcdce/nf-rpcdce-rpcssgetcontextbinding) | – | Waits | Waits |
| `RpcStringBindingComposeA` | rpcrt4.dll | implemented | `runtime/src/uuid.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/rpcdce/nf-rpcdce-rpcstringbindingcomposea) | – | Waits | Waits |
| `RpcStringBindingComposeW` | rpcrt4.dll | implemented | `runtime/src/uuid.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/rpcdce/nf-rpcdce-rpcstringbindingcomposew) | – | Waits | Waits |
| `RpcStringBindingParseA` | rpcrt4.dll | implemented | `runtime/src/uuid.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/rpcdce/nf-rpcdce-rpcstringbindingparsea) | – | Waits | Waits |
| `RpcStringBindingParseW` | rpcrt4.dll | implemented | `runtime/src/uuid.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/rpcdce/nf-rpcdce-rpcstringbindingparsew) | – | Waits | Waits |
| `RpcStringFreeA` | rpcrt4.dll | implemented | `runtime/src/uuid.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/rpcdce/nf-rpcdce-rpcstringfreea) | – | Waits | Waits |
| `RpcStringFreeW` | rpcrt4.dll | implemented | `runtime/src/uuid.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/rpcdce/nf-rpcdce-rpcstringfreew) | – | Waits | Waits |
| `RpcTestCancel` | rpcrt4.dll | implemented | `runtime/src/rpc.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/rpcdce/nf-rpcdce-rpctestcancel) | – | Waits | Waits |
| `RsopAccessCheckByType` | userenv.dll | stub | `runtime/src/sys_rest.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/userenv/nf-userenv-rsopaccesscheckbytype) | – | Waits | Waits |
| `RsopFileAccessCheck` | userenv.dll | stub | `runtime/src/sys_rest.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/userenv/nf-userenv-rsopfileaccesscheck) | – | Waits | Waits |
| `RsopResetPolicySettingStatus` | userenv.dll | stub | `runtime/src/sys_rest.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/userenv/nf-userenv-rsopresetpolicysettingstatus) | – | Waits | Waits |
| `RsopSetPolicySettingStatus` | userenv.dll | stub | `runtime/src/sys_rest.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/userenv/nf-userenv-rsopsetpolicysettingstatus) | – | Waits | Waits |
| `RtlAcquirePrivilege` | ntdll.dll | implemented | `runtime/src/token.rt` | no page of its own | – | Waits | Waits |
| `RtlAcquireSRWLockExclusive` | ntdll.dll | implemented | `runtime/src/rtl.rt` | no page of its own | – | Waits | Waits |
| `RtlAcquireSRWLockShared` | ntdll.dll | implemented | `runtime/src/rtl.rt` | no page of its own | – | Waits | Waits |
| `RtlAddFunctionTable` | ntdll.dll, kernelbase.dll, kernel32.dll | implemented | `runtime/src/rtl.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/winnt/nf-winnt-rtladdfunctiontable) | – | Waits | Waits |
| `RtlAddGrowableFunctionTable` | ntdll.dll | implemented | `runtime/src/rtl.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/winnt/nf-winnt-rtladdgrowablefunctiontable) | – | Waits | Waits |
| `RtlAddVectoredContinueHandler` | ntdll.dll | implemented | `runtime/src/k_spaces.rt` | no page of its own | – | Waits | Waits |
| `RtlAddVectoredExceptionHandler` | ntdll.dll | implemented | `runtime/src/rtl.rt` | no page of its own | – | Waits | Waits |
| `RtlAllocateHeap` | ntdll.dll | implemented | `runtime/src/rtl.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows-hardware/drivers/ddi/ntifs/nf-ntifs-rtlallocateheap) | – | Waits | Waits |
| `RtlAnsiStringToUnicodeString` | ntdll.dll | implemented | `runtime/src/rtl.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/winternl/nf-winternl-rtlansistringtounicodestring) | 4 fields | Waits | Waits |
| `RtlAppendUnicodeStringToString` | ntdll.dll | implemented | `runtime/src/rtl.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows-hardware/drivers/ddi/wdm/nf-wdm-rtlappendunicodestringtostring) | – | Waits | Waits |
| `RtlAppendUnicodeToString` | ntdll.dll | implemented | `runtime/src/rtl.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows-hardware/drivers/ddi/wdm/nf-wdm-rtlappendunicodetostring) | 3 fields | Waits | Waits |
| `RtlAreBitsClear` | ntdll.dll | implemented | `runtime/src/rtl.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows-hardware/drivers/ddi/ntifs/nf-ntifs-rtlarebitsclear) | – | Waits | Waits |
| `RtlAreBitsSet` | ntdll.dll | implemented | `runtime/src/rtl.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows-hardware/drivers/ddi/ntifs/nf-ntifs-rtlarebitsset) | – | Waits | Waits |
| `RtlCaptureContext` | ntdll.dll, kernelbase.dll, kernel32.dll | implemented | `runtime/src/rtl.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/winnt/nf-winnt-rtlcapturecontext) | 2 fields | Waits | Waits |
| `RtlCaptureStackBackTrace` | ntdll.dll, kernelbase.dll, kernel32.dll | implemented | `runtime/src/rtl.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/winnt/nf-winnt-rtlcapturestackbacktrace) | 2 fields | Waits | Waits |
| `RtlClearAllBits` | ntdll.dll | implemented | `runtime/src/rtl.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows-hardware/drivers/ddi/ntifs/nf-ntifs-rtlclearallbits) | – | Waits | Waits |
| `RtlClearBit` | ntdll.dll | implemented | `runtime/src/rtl.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows-hardware/drivers/ddi/ntifs/nf-ntifs-rtlclearbit) | – | Waits | Waits |
| `RtlClearBits` | ntdll.dll | implemented | `runtime/src/rtl.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows-hardware/drivers/ddi/ntifs/nf-ntifs-rtlclearbits) | – | Waits | Waits |
| `RtlCompareMemory` | ntdll.dll, kernelbase.dll, kernel32.dll | implemented | `runtime/src/rtl.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows-hardware/drivers/ddi/wdm/nf-wdm-rtlcomparememory) | 1 fields | Waits | Waits |
| `RtlCompareUnicodeString` | ntdll.dll | implemented | `runtime/src/rtl.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows-hardware/drivers/ddi/wdm/nf-wdm-rtlcompareunicodestring) | – | Waits | Waits |
| `RtlConvertDeviceFamilyInfoToString` | ntdll.dll | implemented | `runtime/src/rtl.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/winnt/nf-winnt-rtlconvertdevicefamilyinfotostring) | – | Waits | Waits |
| `RtlCopyMemory` | ntdll.dll | implemented | `runtime/src/rtl.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows-hardware/drivers/ddi/wdm/nf-wdm-rtlcopymemory) | – | Waits | Waits |
| `RtlCopyUnicodeString` | ntdll.dll | implemented | `runtime/src/rtl.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows-hardware/drivers/ddi/wdm/nf-wdm-rtlcopyunicodestring) | – | Waits | Waits |
| `RtlCreateEnvironment` | ntdll.dll | implemented | `runtime/src/native_start.rt` | no page of its own | – | Waits | Waits |
| `RtlCreateEnvironmentEx` | ntdll.dll | partial | `runtime/src/native_start.rt` | no page of its own | – | Waits | Waits |
| `RtlCreateHeap` | ntdll.dll | partial | `runtime/src/rtl.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows-hardware/drivers/ddi/ntifs/nf-ntifs-rtlcreateheap) | – | Waits | Waits |
| `RtlCreateProcessParameters` | ntdll.dll | implemented | `runtime/src/native_start.rt` | no page of its own | – | Waits | Waits |
| `RtlCreateProcessParametersEx` | ntdll.dll | partial | `runtime/src/native_start.rt` | no page of its own | – | Waits | Waits |
| `RtlCreateUnicodeString` | ntdll.dll | implemented | `runtime/src/rtl.rt` | no page of its own | – | Waits | Waits |
| `RtlCreateUserProcess` | ntdll.dll | partial | `runtime/src/native_start.rt` | no page of its own | – | Waits | Waits |
| `RtlCreateUserThread` | ntdll.dll | implemented | `runtime/src/thread_api.rt` | no page of its own | – | Waits | Waits |
| `RtlDecodePointer` | ntdll.dll | implemented | `runtime/src/rtl.rt` | no page of its own | – | Waits | Waits |
| `RtlDeleteCriticalSection` | ntdll.dll | implemented | `runtime/src/rtl.rt` | no page of its own | – | Waits | Waits |
| `RtlDeleteFunctionTable` | ntdll.dll, kernelbase.dll, kernel32.dll | implemented | `runtime/src/rtl.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/winnt/nf-winnt-rtldeletefunctiontable) | – | Waits | Waits |
| `RtlDeleteGrowableFunctionTable` | ntdll.dll | implemented | `runtime/src/rtl.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/winnt/nf-winnt-rtldeletegrowablefunctiontable) | – | Waits | Waits |
| `RtlDeNormalizeProcessParams` | ntdll.dll | implemented | `runtime/src/native_start.rt` | no page of its own | – | Waits | Waits |
| `RtlDestroyEnvironment` | ntdll.dll | implemented | `runtime/src/native_start.rt` | no page of its own | – | Waits | Waits |
| `RtlDestroyHeap` | ntdll.dll | implemented | `runtime/src/rtl.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows-hardware/drivers/ddi/ntifs/nf-ntifs-rtldestroyheap) | – | Waits | Waits |
| `RtlDestroyProcessParameters` | ntdll.dll | implemented | `runtime/src/native_start.rt` | no page of its own | – | Waits | Waits |
| `RtlDllShutdownInProgress` | ntdll.dll | implemented | `runtime/src/rtl.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/devnotes/rtldllshutdowninprogress) | – | Waits | Waits |
| `RtlDosPathNameToNtPathName_U` | ntdll.dll | implemented | `runtime/src/rtl.rt` | no page of its own | – | Waits | Waits |
| `RtlDosPathNameToNtPathName_U_WithStatus` | ntdll.dll | implemented | `runtime/src/rtl.rt` | no page of its own | – | Waits | Waits |
| `RtlDowncaseUnicodeChar` | ntdll.dll | implemented | `runtime/src/rtl.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows-hardware/drivers/ddi/ntifs/nf-ntifs-rtldowncaseunicodechar) | – | Waits | Waits |
| `RtlEncodePointer` | ntdll.dll | implemented | `runtime/src/rtl.rt` | no page of its own | – | Waits | Waits |
| `RtlEnterCriticalSection` | ntdll.dll | implemented | `runtime/src/rtl.rt` | no page of its own | – | Waits | Waits |
| `RtlEqualUnicodeString` | ntdll.dll | implemented | `runtime/src/rtl.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows-hardware/drivers/ddi/wdm/nf-wdm-rtlequalunicodestring) | 2 fields | Waits | Waits |
| `RtlEthernetAddressToStringA` | ntdll.dll | implemented | `runtime/src/net_rest.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/ip2string/nf-ip2string-rtlethernetaddresstostringa) | – | Waits | Waits |
| `RtlEthernetAddressToStringW` | ntdll.dll | implemented | `runtime/src/net_rest.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/ip2string/nf-ip2string-rtlethernetaddresstostringw) | – | Waits | Waits |
| `RtlEthernetStringToAddressA` | ntdll.dll | implemented | `runtime/src/net_rest.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/ip2string/nf-ip2string-rtlethernetstringtoaddressa) | – | Waits | Waits |
| `RtlEthernetStringToAddressW` | ntdll.dll | implemented | `runtime/src/net_rest.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/ip2string/nf-ip2string-rtlethernetstringtoaddressw) | – | Waits | Waits |
| `RtlExitUserProcess` | ntdll.dll | implemented | `runtime/src/rtl.rt` | no page of its own | – | Waits | Waits |
| `RtlExitUserThread` | ntdll.dll | implemented | `runtime/src/thread_api.rt` | no page of its own | – | Waits | Waits |
| `RtlExpandEnvironmentStrings` | ntdll.dll | implemented | `runtime/src/nt_more.rt` | no page of its own | – | Waits | Waits |
| `RtlExpandEnvironmentStrings_U` | ntdll.dll | implemented | `runtime/src/nt_more.rt` | no page of its own | – | Waits | Waits |
| `RtlFillMemory` | ntdll.dll | implemented | `runtime/src/rtl.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows-hardware/drivers/ddi/wdm/nf-wdm-rtlfillmemory) | 1 fields | Waits | Waits |
| `RtlFindCharInUnicodeString` | ntdll.dll | partial | `runtime/src/rtl.rt` | no page of its own | – | Waits | Waits |
| `RtlFindClearBits` | ntdll.dll | implemented | `runtime/src/rtl.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows-hardware/drivers/ddi/ntifs/nf-ntifs-rtlfindclearbits) | – | Waits | Waits |
| `RtlFindClearBitsAndSet` | ntdll.dll | implemented | `runtime/src/rtl.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows-hardware/drivers/ddi/ntifs/nf-ntifs-rtlfindclearbitsandset) | – | Waits | Waits |
| `RtlFindMessage` | ntdll.dll | implemented | `runtime/src/rtl.rt` | no page of its own | – | Waits | Waits |
| `RtlFindSetBits` | ntdll.dll | implemented | `runtime/src/rtl.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows-hardware/drivers/ddi/ntifs/nf-ntifs-rtlfindsetbits) | – | Waits | Waits |
| `RtlFindSetBitsAndClear` | ntdll.dll | implemented | `runtime/src/rtl.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows-hardware/drivers/ddi/ntifs/nf-ntifs-rtlfindsetbitsandclear) | – | Waits | Waits |
| `RtlFirstEntrySList` | ntdll.dll | implemented | `runtime/src/rtl.rt` | no page of its own | – | Waits | Waits |
| `RtlFormatCurrentUserKeyPath` | ntdll.dll | implemented | `runtime/src/nt_more.rt` | no page of its own | – | Waits | Waits |
| `RtlFreeAnsiString` | ntdll.dll | implemented | `runtime/src/rtl.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/winternl/nf-winternl-rtlfreeansistring) | – | Waits | Waits |
| `RtlFreeHeap` | ntdll.dll | implemented | `runtime/src/rtl.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows-hardware/drivers/ddi/ntifs/nf-ntifs-rtlfreeheap) | – | Waits | Waits |
| `RtlFreeUnicodeString` | ntdll.dll | implemented | `runtime/src/rtl.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/winternl/nf-winternl-rtlfreeunicodestring) | – | Waits | Waits |
| `RtlGetCurrentDirectory_U` | ntdll.dll | implemented | `runtime/src/rtl.rt` | no page of its own | – | Waits | Waits |
| `RtlGetCurrentPeb` | ntdll.dll | implemented | `runtime/src/rtl.rt` | no page of its own | – | Waits | Waits |
| `RtlGetDeviceFamilyInfoEnum` | ntdll.dll | implemented | `runtime/src/rtl.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/winnt/nf-winnt-rtlgetdevicefamilyinfoenum) | – | Waits | Waits |
| `RtlGetFullPathName_U` | ntdll.dll | implemented | `runtime/src/rtl.rt` | no page of its own | – | Waits | Waits |
| `RtlGetLastNtStatus` | ntdll.dll | implemented | `runtime/src/rtl.rt` | no page of its own | – | Waits | Waits |
| `RtlGetLastWin32Error` | ntdll.dll | implemented | `runtime/src/rtl.rt` | no page of its own | – | Waits | Waits |
| `RtlGetNtVersionNumbers` | ntdll.dll | implemented | `runtime/src/rtl.rt` | no page of its own | – | Waits | Waits |
| `RtlGetProcessHeaps` | ntdll.dll | implemented | `runtime/src/nt_more.rt` | no page of its own | – | Waits | Waits |
| `RtlGetUnloadEventTraceEx` | ntdll.dll | implemented | `runtime/src/nt_more.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/devnotes/rtlgetunloadeventtraceex) | – | Waits | Waits |
| `RtlGetVersion` | ntdll.dll | implemented | `runtime/src/rtl.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows-hardware/drivers/ddi/wdm/nf-wdm-rtlgetversion) | 6 fields | Waits | Waits |
| `RtlGrowFunctionTable` | ntdll.dll | implemented | `runtime/src/rtl.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/winnt/nf-winnt-rtlgrowfunctiontable) | – | Waits | Waits |
| `RtlHashUnicodeString` | ntdll.dll | implemented | `runtime/src/nt_more.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows-hardware/drivers/ddi/wdm/nf-wdm-rtlhashunicodestring) | – | Waits | Waits |
| `RtlInitAnsiString` | ntdll.dll | implemented | `runtime/src/rtl.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/winternl/nf-winternl-rtlinitansistring) | – | Waits | Waits |
| `RtlInitializeBitMap` | ntdll.dll | implemented | `runtime/src/rtl.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows-hardware/drivers/ddi/ntifs/nf-ntifs-rtlinitializebitmap) | – | Waits | Waits |
| `RtlInitializeConditionVariable` | ntdll.dll | implemented | `runtime/src/rtl.rt` | no page of its own | – | Waits | Waits |
| `RtlInitializeCriticalSection` | ntdll.dll | implemented | `runtime/src/rtl.rt` | no page of its own | – | Waits | Waits |
| `RtlInitializeCriticalSectionAndSpinCount` | ntdll.dll | implemented | `runtime/src/rtl.rt` | no page of its own | – | Waits | Waits |
| `RtlInitializeCriticalSectionEx` | ntdll.dll | implemented | `runtime/src/rtl.rt` | no page of its own | – | Waits | Waits |
| `RtlInitializeSListHead` | ntdll.dll | implemented | `runtime/src/rtl.rt` | no page of its own | – | Waits | Waits |
| `RtlInitializeSRWLock` | ntdll.dll | implemented | `runtime/src/rtl.rt` | no page of its own | – | Waits | Waits |
| `RtlInitString` | ntdll.dll | implemented | `runtime/src/rtl.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/winternl/nf-winternl-rtlinitstring) | – | Waits | Waits |
| `RtlInitUnicodeString` | ntdll.dll | implemented | `runtime/src/rtl.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/winternl/nf-winternl-rtlinitunicodestring) | 4 fields | Waits | Waits |
| `RtlInstallFunctionTableCallback` | kernelbase.dll, kernel32.dll | implemented | `runtime/src/k_misc.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/winnt/nf-winnt-rtlinstallfunctiontablecallback) | – | Waits | Waits |
| `RtlInterlockedFlushSList` | ntdll.dll | implemented | `runtime/src/rtl.rt` | no page of its own | – | Waits | Waits |
| `RtlInterlockedPopEntrySList` | ntdll.dll | implemented | `runtime/src/rtl.rt` | no page of its own | – | Waits | Waits |
| `RtlInterlockedPushEntrySList` | ntdll.dll | implemented | `runtime/src/rtl.rt` | no page of its own | – | Waits | Waits |
| `RtlIpv4AddressToStringA` | ntdll.dll | implemented | `runtime/src/net_rest.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/ip2string/nf-ip2string-rtlipv4addresstostringa) | – | Waits | Waits |
| `RtlIpv4AddressToStringExA` | ntdll.dll | implemented | `runtime/src/net_rest.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/ip2string/nf-ip2string-rtlipv4addresstostringexa) | – | Waits | Waits |
| `RtlIpv4AddressToStringExW` | ntdll.dll | implemented | `runtime/src/net_rest.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/ip2string/nf-ip2string-rtlipv4addresstostringexw) | – | Waits | Waits |
| `RtlIpv4AddressToStringW` | ntdll.dll | implemented | `runtime/src/net_rest.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/ip2string/nf-ip2string-rtlipv4addresstostringw) | – | Waits | Waits |
| `RtlIpv4StringToAddressA` | ntdll.dll | implemented | `runtime/src/net_rest.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/ip2string/nf-ip2string-rtlipv4stringtoaddressa) | – | Waits | Waits |
| `RtlIpv4StringToAddressExA` | ntdll.dll | implemented | `runtime/src/net_rest.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/ip2string/nf-ip2string-rtlipv4stringtoaddressexa) | – | Waits | Waits |
| `RtlIpv4StringToAddressExW` | ntdll.dll | implemented | `runtime/src/net_rest.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/ip2string/nf-ip2string-rtlipv4stringtoaddressexw) | – | Waits | Waits |
| `RtlIpv4StringToAddressW` | ntdll.dll | implemented | `runtime/src/net_rest.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/ip2string/nf-ip2string-rtlipv4stringtoaddressw) | – | Waits | Waits |
| `RtlIpv6AddressToStringA` | ntdll.dll | implemented | `runtime/src/net_rest.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/ip2string/nf-ip2string-rtlipv6addresstostringa) | – | Waits | Waits |
| `RtlIpv6AddressToStringExA` | ntdll.dll | implemented | `runtime/src/net_rest.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/ip2string/nf-ip2string-rtlipv6addresstostringexa) | – | Waits | Waits |
| `RtlIpv6AddressToStringExW` | ntdll.dll | implemented | `runtime/src/net_rest.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/ip2string/nf-ip2string-rtlipv6addresstostringexw) | – | Waits | Waits |
| `RtlIpv6AddressToStringW` | ntdll.dll | implemented | `runtime/src/net_rest.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/ip2string/nf-ip2string-rtlipv6addresstostringw) | – | Waits | Waits |
| `RtlIpv6StringToAddressA` | ntdll.dll | implemented | `runtime/src/net_rest.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/ip2string/nf-ip2string-rtlipv6stringtoaddressa) | – | Waits | Waits |
| `RtlIpv6StringToAddressExA` | ntdll.dll | implemented | `runtime/src/net_rest.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/ip2string/nf-ip2string-rtlipv6stringtoaddressexa) | – | Waits | Waits |
| `RtlIpv6StringToAddressExW` | ntdll.dll | implemented | `runtime/src/net_rest.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/ip2string/nf-ip2string-rtlipv6stringtoaddressexw) | – | Waits | Waits |
| `RtlIpv6StringToAddressW` | ntdll.dll | implemented | `runtime/src/net_rest.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/ip2string/nf-ip2string-rtlipv6stringtoaddressw) | – | Waits | Waits |
| `RtlIsCriticalSectionLocked` | ntdll.dll | implemented | `runtime/src/nt_more.rt` | no page of its own | – | Waits | Waits |
| `RtlIsCriticalSectionLockedByThread` | ntdll.dll | implemented | `runtime/src/nt_more.rt` | no page of its own | – | Waits | Waits |
| `RtlIsEcCode` | ntdll.dll, kernelbase.dll, kernel32.dll | implemented | `runtime/src/rtl.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/winnt/nf-winnt-rtliseccode) | – | Waits | Waits |
| `RtlLeaveCriticalSection` | ntdll.dll | implemented | `runtime/src/rtl.rt` | no page of its own | – | Waits | Waits |
| `RtlLookupFunctionEntry` | ntdll.dll, kernelbase.dll, kernel32.dll | implemented | `runtime/src/rtl.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/winnt/nf-winnt-rtllookupfunctionentry) | 3 fields | Waits | Waits |
| `RtlMoveMemory` | ntdll.dll | implemented | `runtime/src/rtl.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows-hardware/drivers/ddi/wdm/nf-wdm-rtlmovememory) | – | Waits | Waits |
| `RtlNormalizeProcessParams` | ntdll.dll | implemented | `runtime/src/native_start.rt` | no page of its own | – | Waits | Waits |
| `RtlNtStatusToDosError` | ntdll.dll | partial | `runtime/src/rtl.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/winternl/nf-winternl-rtlntstatustodoserror) | 16 fields | Waits | Waits |
| `RtlNtStatusToDosErrorNoTeb` | ntdll.dll | partial | `runtime/src/rtl.rt` | no page of its own | – | Waits | Waits |
| `RtlNumberOfClearBits` | ntdll.dll | implemented | `runtime/src/rtl.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows-hardware/drivers/ddi/ntifs/nf-ntifs-rtlnumberofclearbits) | – | Waits | Waits |
| `RtlNumberOfSetBits` | ntdll.dll | implemented | `runtime/src/rtl.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows-hardware/drivers/ddi/ntifs/nf-ntifs-rtlnumberofsetbits) | – | Waits | Waits |
| `RtlPcToFileHeader` | ntdll.dll, kernelbase.dll, kernel32.dll | implemented | `runtime/src/rtl.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/winnt/nf-winnt-rtlpctofileheader) | 2 fields | Waits | Waits |
| `RtlQueryDepthSList` | ntdll.dll | implemented | `runtime/src/rtl.rt` | no page of its own | – | Waits | Waits |
| `RtlQueryElevationFlags` | ntdll.dll | implemented | `runtime/src/rtl.rt` | no page of its own | – | Waits | Waits |
| `RtlQueryEnvironmentVariable` | ntdll.dll | implemented | `runtime/src/nt_more.rt` | no page of its own | – | Waits | Waits |
| `RtlQueryEnvironmentVariable_U` | ntdll.dll | implemented | `runtime/src/nt_more.rt` | no page of its own | – | Waits | Waits |
| `RtlQueryPerformanceCounter` | ntdll.dll | implemented | `runtime/src/nt.rt` | no page of its own | – | Waits | Waits |
| `RtlQueryWnfStateData` | ntdll.dll | stub | `runtime/src/nt_more.rt` | no page of its own | – | Waits | Waits |
| `RtlRaiseException` | ntdll.dll, kernelbase.dll, kernel32.dll | implemented | `runtime/src/rtl.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/winnt/nf-winnt-rtlraiseexception) | 14 fields | Waits | Waits |
| `RtlRaiseStatus` | ntdll.dll | implemented | `runtime/src/rtl.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows-hardware/drivers/ddi/ntifs/nf-ntifs-rtlraisestatus) | – | Waits | Waits |
| `RtlRandomEx` | ntdll.dll | implemented | `runtime/src/rtl.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows-hardware/drivers/ddi/ntifs/nf-ntifs-rtlrandomex) | – | Waits | Waits |
| `RtlReAllocateHeap` | ntdll.dll | implemented | `runtime/src/rtl.rt` | no page of its own | – | Waits | Waits |
| `RtlReleasePrivilege` | ntdll.dll | implemented | `runtime/src/token.rt` | no page of its own | – | Waits | Waits |
| `RtlReleaseSRWLockExclusive` | ntdll.dll | implemented | `runtime/src/rtl.rt` | no page of its own | – | Waits | Waits |
| `RtlReleaseSRWLockShared` | ntdll.dll | implemented | `runtime/src/rtl.rt` | no page of its own | – | Waits | Waits |
| `RtlRemoveVectoredContinueHandler` | ntdll.dll | implemented | `runtime/src/k_spaces.rt` | no page of its own | – | Waits | Waits |
| `RtlRemoveVectoredExceptionHandler` | ntdll.dll | implemented | `runtime/src/rtl.rt` | no page of its own | – | Waits | Waits |
| `RtlRestoreContext` | ntdll.dll, kernelbase.dll, kernel32.dll | implemented | `runtime/src/rtl.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/winnt/nf-winnt-rtlrestorecontext) | 1 fields | Waits | Waits |
| `RtlRunOnceExecuteOnce` | ntdll.dll | implemented | `runtime/src/nt_more.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows-hardware/drivers/ddi/ntddk/nf-ntddk-rtlrunonceexecuteonce) | – | Waits | Waits |
| `RtlRunOnceInitialize` | ntdll.dll | implemented | `runtime/src/rtl.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows-hardware/drivers/ddi/ntddk/nf-ntddk-rtlrunonceinitialize) | – | Waits | Waits |
| `RtlSetAllBits` | ntdll.dll | implemented | `runtime/src/rtl.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows-hardware/drivers/ddi/ntifs/nf-ntifs-rtlsetallbits) | – | Waits | Waits |
| `RtlSetBit` | ntdll.dll | implemented | `runtime/src/rtl.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows-hardware/drivers/ddi/ntifs/nf-ntifs-rtlsetbit) | – | Waits | Waits |
| `RtlSetBits` | ntdll.dll | implemented | `runtime/src/rtl.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows-hardware/drivers/ddi/ntifs/nf-ntifs-rtlsetbits) | – | Waits | Waits |
| `RtlSetCriticalSectionSpinCount` | ntdll.dll | implemented | `runtime/src/rtl.rt` | no page of its own | – | Waits | Waits |
| `RtlSetEnvironmentVar` | ntdll.dll | implemented | `runtime/src/native_start.rt` | no page of its own | – | Waits | Waits |
| `RtlSetEnvironmentVariable` | ntdll.dll | implemented | `runtime/src/native_start.rt` | no page of its own | – | Waits | Waits |
| `RtlSetLastWin32Error` | ntdll.dll | implemented | `runtime/src/rtl.rt` | no page of its own | – | Waits | Waits |
| `RtlSetLastWin32ErrorAndNtStatusFromNtStatus` | ntdll.dll | implemented | `runtime/src/rtl.rt` | no page of its own | – | Waits | Waits |
| `RtlSetUnhandledExceptionFilter` | ntdll.dll | implemented | `runtime/src/nt_more.rt` | no page of its own | – | Waits | Waits |
| `RtlSizeHeap` | ntdll.dll | implemented | `runtime/src/rtl.rt` | no page of its own | – | Waits | Waits |
| `RtlSleepConditionVariableCS` | ntdll.dll | implemented | `runtime/src/rtl.rt` | no page of its own | – | Waits | Waits |
| `RtlSleepConditionVariableSRW` | ntdll.dll | implemented | `runtime/src/rtl.rt` | no page of its own | – | Waits | Waits |
| `RtlSubscribeWnfStateChangeNotification` | ntdll.dll | stub | `runtime/src/nt_more.rt` | no page of its own | – | Waits | Waits |
| `RtlTestBit` | ntdll.dll | implemented | `runtime/src/rtl.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows-hardware/drivers/ddi/ntifs/nf-ntifs-rtltestbit) | – | Waits | Waits |
| `RtlTimeToSecondsSince1970` | ntdll.dll | implemented | `runtime/src/rtl.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/winternl/nf-winternl-rtltimetosecondssince1970) | 2 fields | Waits | Waits |
| `RtlTryAcquireSRWLockExclusive` | ntdll.dll | implemented | `runtime/src/rtl.rt` | no page of its own | – | Waits | Waits |
| `RtlTryAcquireSRWLockShared` | ntdll.dll | implemented | `runtime/src/rtl.rt` | no page of its own | – | Waits | Waits |
| `RtlTryEnterCriticalSection` | ntdll.dll | implemented | `runtime/src/rtl.rt` | no page of its own | – | Waits | Waits |
| `RtlUnicodeStringToAnsiString` | ntdll.dll | implemented | `runtime/src/rtl.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/winternl/nf-winternl-rtlunicodestringtoansistring) | 2 fields | Waits | Waits |
| `RtlUnicodeToUTF8N` | ntdll.dll | implemented | `runtime/src/nt_more.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows-hardware/drivers/ddi/ntifs/nf-ntifs-rtlunicodetoutf8n) | – | Waits | Waits |
| `RtlUniform` | ntdll.dll | implemented | `runtime/src/rtl.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/winternl/nf-winternl-rtluniform) | – | Waits | Waits |
| `RtlUnsubscribeWnfNotificationWaitForCompletion` | ntdll.dll | stub | `runtime/src/nt_more.rt` | no page of its own | – | Waits | Waits |
| `RtlUnwind` | ntdll.dll, kernelbase.dll, kernel32.dll | implemented | `runtime/src/rtl.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/winnt/nf-winnt-rtlunwind) | – | Waits | Waits |
| `RtlUnwindEx` | ntdll.dll, kernelbase.dll, kernel32.dll | implemented | `runtime/src/rtl.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/winnt/nf-winnt-rtlunwindex) | – | Waits | Waits |
| `RtlUpcaseUnicodeChar` | ntdll.dll | implemented | `runtime/src/rtl.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows-hardware/drivers/ddi/ntifs/nf-ntifs-rtlupcaseunicodechar) | – | Waits | Waits |
| `RtlUserFiberStart` | ntdll.dll | implemented | `runtime/src/fiber.rt` | no page of its own | – | Waits | Waits |
| `RtlUserThreadStart` | ntdll.dll | implemented | `runtime/src/rtl.rt` | no page of its own | – | Waits | Waits |
| `RtlUTF8ToUnicodeN` | ntdll.dll | implemented | `runtime/src/nt_more.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows-hardware/drivers/ddi/ntifs/nf-ntifs-rtlutf8tounicoden) | – | Waits | Waits |
| `RtlValidateHeap` | ntdll.dll | implemented | `runtime/src/rtl.rt` | no page of its own | – | Waits | Waits |
| `RtlVerifyVersionInfo` | ntdll.dll | implemented | `runtime/src/rtl.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows-hardware/drivers/ddi/wdm/nf-wdm-rtlverifyversioninfo) | 3 fields | Waits | Waits |
| `RtlVirtualUnwind` | ntdll.dll, kernelbase.dll, kernel32.dll | implemented | `runtime/src/rtl.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/winnt/nf-winnt-rtlvirtualunwind) | 2 fields | Waits | Waits |
| `RtlWaitOnAddress` | ntdll.dll | implemented | `runtime/src/rtl.rt` | no page of its own | – | Waits | Waits |
| `RtlWakeAddressAll` | ntdll.dll | implemented | `runtime/src/rtl.rt` | no page of its own | – | Waits | Waits |
| `RtlWakeAddressSingle` | ntdll.dll | implemented | `runtime/src/rtl.rt` | no page of its own | – | Waits | Waits |
| `RtlWakeAllConditionVariable` | ntdll.dll | implemented | `runtime/src/rtl.rt` | no page of its own | – | Waits | Waits |
| `RtlWakeConditionVariable` | ntdll.dll | implemented | `runtime/src/rtl.rt` | no page of its own | – | Waits | Waits |
| `RtlZeroMemory` | ntdll.dll | implemented | `runtime/src/rtl.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows-hardware/drivers/ddi/wdm/nf-wdm-rtlzeromemory) | – | Waits | Waits |
| `RundllStart` | rundll32.exe | implemented | `runtime/src/tools.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows-server/administration/windows-commands/rundll32) | – | Waits | Waits |
| `RunSetupCommand` | advpack.dll | implemented | `runtime/src/advpack.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/advpub/nf-advpub-runsetupcommand) | – | Waits | Waits |
| `RunSetupCommandW` | advpack.dll | implemented | `runtime/src/advpack.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/advpub/nf-advpub-runsetupcommandw) | – | Waits | Waits |
