# dbgeng.dll: the engine of Microsoft's debuggers, which isn't there. Crash reporters link to it, and go on without.
dll dbgeng.dll 0x18F200000

module small dbgeng
DebugCreate i32(ptr,ptr) stub 0x80004002 -
DebugConnect i32(str,ptr,ptr) stub 0x80004002 -
DebugConnectWide i32(wstr,ptr,ptr) stub 0x80004002 -
