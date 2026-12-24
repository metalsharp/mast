# debugserver.exe, Mast's own, which `mast debug` starts, see runtime/src/debugserver.rt.
dll debugserver.exe 0x140000000

module debugserver https://sourceware.org/gdb/current/onlinedocs/gdb.html/Remote-Protocol.html
DebugServerStart u32(ptr) implemented
