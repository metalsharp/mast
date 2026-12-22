# kernel32.dll: what kernelbase has, and what only programs of old ask for.
dll kernel32.dll 0x180400000
same kernelbase.dll
without LoadStringW LoadStringA
GlobalAlloc = kernelbase.LocalAlloc
GlobalFree = kernelbase.LocalFree
GlobalSize = kernelbase.LocalSize
GlobalReAlloc = kernelbase.LocalReAlloc
GlobalLock = kernelbase.LocalLock
GlobalUnlock = kernelbase.LocalUnlock
GlobalFlags = kernelbase.LocalFlags
RtlMoveMemory = ntdll.RtlMoveMemory
RtlFillMemory = ntdll.RtlFillMemory
RtlZeroMemory = ntdll.RtlZeroMemory
RtlCopyMemory = ntdll.RtlCopyMemory
__chkstk = ntdll.__chkstk
__C_specific_handler = ntdll.__C_specific_handler

GlobalFix = kernelbase.LocalLock
GlobalWire = kernelbase.LocalLock
GlobalUnfix = kernelbase.LocalUnlock
GlobalUnWire = kernelbase.LocalUnlock
