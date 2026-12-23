<sub>[Mast](../../README.md) / [Docs](../../README.md#docs) / [Provenance](../../PROVENANCE.md) / H</sub>

# Provenance: H

[A](a.md) · [B](b.md) · [C](c.md) · [D](d.md) · [E](e.md) · [F](f.md) · [G](g.md) · [H](h.md) · [I](i.md) · [J](j.md) · [K](k.md) · [L](l.md) · [M](m.md) · [N](n.md) · [O](o.md) · [P](p.md) · [Q](q.md) · [R](r.md) · [S](s.md) · [T](t.md) · [U](u.md) · [V](v.md) · [W](w.md) · [X](x.md) · [Y](y.md) · [Z](z.md) · [Other](other.md)

Made by `tools/signatures.py provenance`. [PROVENANCE.md](../../PROVENANCE.md) says what the columns mean.

| Function | DLLs | Status | Code | Written from | Conformance tests | Review | Scan |
| --- | --- | --- | --- | --- | --- | --- | --- |
| `HashData` | shlwapi.dll | partial | `runtime/src/shl_urls.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/shlwapi/nf-shlwapi-hashdata) | – | Waits | Waits |
| `Heap32First` | kernelbase.dll, kernel32.dll | partial | `runtime/src/k_spaces.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/tlhelp32/nf-tlhelp32-heap32first) | – | Waits | Waits |
| `Heap32ListFirst` | kernelbase.dll, kernel32.dll | partial | `runtime/src/k_spaces.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/tlhelp32/nf-tlhelp32-heap32listfirst) | – | Waits | Waits |
| `Heap32ListNext` | kernelbase.dll, kernel32.dll | partial | `runtime/src/k_spaces.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/tlhelp32/nf-tlhelp32-heap32listnext) | – | Waits | Waits |
| `Heap32Next` | kernelbase.dll, kernel32.dll | partial | `runtime/src/k_spaces.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/tlhelp32/nf-tlhelp32-heap32next) | – | Waits | Waits |
| `HeapCompact` | kernelbase.dll, kernel32.dll | partial | `runtime/src/k_base.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/heapapi/nf-heapapi-heapcompact) | – | Waits | Waits |
| `HeapCreate` | kernelbase.dll, kernel32.dll | implemented | `runtime/src/k_base.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/heapapi/nf-heapapi-heapcreate) | 4 fields | Waits | Waits |
| `HeapDestroy` | kernelbase.dll, kernel32.dll | implemented | `runtime/src/k_base.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/heapapi/nf-heapapi-heapdestroy) | 1 fields | Waits | Waits |
| `HeapLock` | kernelbase.dll, kernel32.dll | implemented | `runtime/src/k_base.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/heapapi/nf-heapapi-heaplock) | – | Waits | Waits |
| `HeapQueryInformation` | kernelbase.dll, kernel32.dll | partial | `runtime/src/k_base.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/heapapi/nf-heapapi-heapqueryinformation) | – | Waits | Waits |
| `HeapSetInformation` | kernelbase.dll, kernel32.dll | partial | `runtime/src/k_base.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/heapapi/nf-heapapi-heapsetinformation) | – | Waits | Waits |
| `HeapSummary` | kernelbase.dll, kernel32.dll | implemented | `runtime/src/k_spaces.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/heapapi/nf-heapapi-heapsummary) | – | Waits | Waits |
| `HeapUnlock` | kernelbase.dll, kernel32.dll | implemented | `runtime/src/k_base.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/heapapi/nf-heapapi-heapunlock) | – | Waits | Waits |
| `HeapValidate` | kernelbase.dll, kernel32.dll | implemented | `runtime/src/k_base.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/heapapi/nf-heapapi-heapvalidate) | 2 fields | Waits | Waits |
| `HeapWalk` | kernelbase.dll, kernel32.dll | partial | `runtime/src/k_base.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/heapapi/nf-heapapi-heapwalk) | 5 fields | Waits | Waits |
| `HideCaret` | user32.dll | implemented | `runtime/src/caret.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-hidecaret) | – | Waits | Waits |
| `HiliteMenuItem` | user32.dll | implemented | `runtime/src/menu.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-hilitemenuitem) | – | Waits | Waits |
| `HIMAGELIST_QueryInterface` | comctl32.dll | partial | `runtime/src/imagelist.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/commctrl/nf-commctrl-himagelist_queryinterface) | – | Waits | Waits |
| `HitTestThemeBackground` | uxtheme.dll | implemented | `runtime/src/theme.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/uxtheme/nf-uxtheme-hittestthemebackground) | – | Waits | Waits |
| `HlinkNavigateString` | urlmon.dll | implemented | `runtime/src/urls.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/previous-versions/windows/internet-explorer/ie-developer/platform-apis/ms775123(v=vs.85)) | – | Waits | Waits |
| `HlinkSimpleNavigateToString` | urlmon.dll | implemented | `runtime/src/urls.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/previous-versions/windows/internet-explorer/ie-developer/platform-apis/ms775123(v=vs.85)) | – | Waits | Waits |
| `HostnameStart` | hostname.exe | implemented | `runtime/src/tools.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows-server/administration/windows-commands/hostname) | – | Waits | Waits |
| `HtmlHelpA` | hhctrl.ocx | stub | `runtime/src/small.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/htmlhelp/nf-htmlhelp-htmlhelpa) | – | Waits | Waits |
| `HtmlHelpW` | hhctrl.ocx | stub | `runtime/src/small.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/htmlhelp/nf-htmlhelp-htmlhelpw) | – | Waits | Waits |
| `htonl` | ws2_32.dll | conformant | `runtime/src/winsock.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/winsock/nf-winsock-htonl) | 1 fields | Waits | Waits |
| `htons` | ws2_32.dll | conformant | `runtime/src/winsock.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/winsock/nf-winsock-htons) | 1 fields | Waits | Waits |
| `HttpIsHostHstsEnabled` | wininet.dll | stub | `runtime/src/inet.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/wininet/nf-wininet-httpishosthstsenabled) | – | Waits | Waits |
| `HttpWebSocketClose` | wininet.dll | stub | `runtime/src/inet.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/wininet/nf-wininet-httpwebsocketclose) | – | Waits | Waits |
| `HttpWebSocketCompleteUpgrade` | wininet.dll | stub | `runtime/src/inet.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/wininet/nf-wininet-httpwebsocketcompleteupgrade) | – | Waits | Waits |
| `HttpWebSocketQueryCloseStatus` | wininet.dll | stub | `runtime/src/inet.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/wininet/nf-wininet-httpwebsocketqueryclosestatus) | – | Waits | Waits |
| `HttpWebSocketReceive` | wininet.dll | stub | `runtime/src/inet.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/wininet/nf-wininet-httpwebsocketreceive) | – | Waits | Waits |
| `HttpWebSocketSend` | wininet.dll | stub | `runtime/src/inet.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/wininet/nf-wininet-httpwebsocketsend) | – | Waits | Waits |
| `HttpWebSocketShutdown` | wininet.dll | stub | `runtime/src/inet.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/wininet/nf-wininet-httpwebsocketshutdown) | – | Waits | Waits |
| `hypot` | ucrtbase.dll, msvcrt.dll, msvcr100.dll, msvcr110.dll, msvcr120.dll, msvcr80.dll, msvcr90.dll | partial | the Mac's C library | [Microsoft Learn](https://learn.microsoft.com/en-us/cpp/c-runtime-library/reference/hypot-hypotf-hypotl-hypot-hypotf-hypotl) | 2 fields | Waits | Waits |
| `hypotf` | ucrtbase.dll, msvcrt.dll, msvcr100.dll, msvcr110.dll, msvcr120.dll, msvcr80.dll, msvcr90.dll | partial | the Mac's C library | [Microsoft Learn](https://learn.microsoft.com/en-us/cpp/c-runtime-library/reference/hypot-hypotf-hypotl-hypot-hypotf-hypotl) | – | Waits | Waits |
