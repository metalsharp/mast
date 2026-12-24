# wintypes.dll: the Windows Runtime's own classes, which RoGetActivationFactory finds here when the program has none of its own of that
# name. Which ones there are is in docs/specification.md, and how they are made in runtime/src/winclasses.rt.
dll wintypes.dll 0x190C00000

module winclasses
DllGetActivationFactory i32(ptr,ptr) implemented https://learn.microsoft.com/en-us/previous-versions/br205771(v=vs.85)
DllCanUnloadNow i32() implemented https://learn.microsoft.com/en-us/windows/win32/api/combaseapi/nf-combaseapi-dllcanunloadnow

# The methods of Mast's own objects: the one at each place of a vtable, of every class. For 64-bit programs only.
same ole32.dll MastObject_QueryInterface MastObject_AddRef MastObject_Release
MastRt_3 i32(ptr,ptr,ptr,ptr,ptr,ptr,ptr,ptr) implemented -
MastRt_4 i32(ptr,ptr,ptr,ptr,ptr,ptr,ptr,ptr) implemented -
MastRt_5 i32(ptr,ptr,ptr,ptr,ptr,ptr,ptr,ptr) implemented -
MastRt_6 i32(ptr,ptr,ptr,ptr,ptr,ptr,ptr,ptr) implemented -
MastRt_7 i32(ptr,ptr,ptr,ptr,ptr,ptr,ptr,ptr) implemented -
MastRt_8 i32(ptr,ptr,ptr,ptr,ptr,ptr,ptr,ptr) implemented -
MastRt_9 i32(ptr,ptr,ptr,ptr,ptr,ptr,ptr,ptr) implemented -
MastRt_10 i32(ptr,ptr,ptr,ptr,ptr,ptr,ptr,ptr) implemented -
MastRt_11 i32(ptr,ptr,ptr,ptr,ptr,ptr,ptr,ptr) implemented -
MastRt_12 i32(ptr,ptr,ptr,ptr,ptr,ptr,ptr,ptr) implemented -
MastRt_13 i32(ptr,ptr,ptr,ptr,ptr,ptr,ptr,ptr) implemented -
MastRt_14 i32(ptr,ptr,ptr,ptr,ptr,ptr,ptr,ptr) implemented -
MastRt_15 i32(ptr,ptr,ptr,ptr,ptr,ptr,ptr,ptr) implemented -
MastRt_16 i32(ptr,ptr,ptr,ptr,ptr,ptr,ptr,ptr) implemented -
MastRt_17 i32(ptr,ptr,ptr,ptr,ptr,ptr,ptr,ptr) implemented -
MastRt_18 i32(ptr,ptr,ptr,ptr,ptr,ptr,ptr,ptr) implemented -
MastRt_19 i32(ptr,ptr,ptr,ptr,ptr,ptr,ptr,ptr) implemented -
MastRt_20 i32(ptr,ptr,ptr,ptr,ptr,ptr,ptr,ptr) implemented -
MastRt_21 i32(ptr,ptr,ptr,ptr,ptr,ptr,ptr,ptr) implemented -
MastRt_22 i32(ptr,ptr,ptr,ptr,ptr,ptr,ptr,ptr) implemented -
MastRt_23 i32(ptr,ptr,ptr,ptr,ptr,ptr,ptr,ptr) implemented -
MastRt_24 i32(ptr,ptr,ptr,ptr,ptr,ptr,ptr,ptr) implemented -
MastRt_25 i32(ptr,ptr,ptr,ptr,ptr,ptr,ptr,ptr) implemented -
MastRt_26 i32(ptr,ptr,ptr,ptr,ptr,ptr,ptr,ptr) implemented -
MastRt_27 i32(ptr,ptr,ptr,ptr,ptr,ptr,ptr,ptr) implemented -
MastRt_28 i32(ptr,ptr,ptr,ptr,ptr,ptr,ptr,ptr) implemented -
MastRt_29 i32(ptr,ptr,ptr,ptr,ptr,ptr,ptr,ptr) implemented -
MastRt_30 i32(ptr,ptr,ptr,ptr,ptr,ptr,ptr,ptr) implemented -
MastRt_31 i32(ptr,ptr,ptr,ptr,ptr,ptr,ptr,ptr) implemented -
MastRt_32 i32(ptr,ptr,ptr,ptr,ptr,ptr,ptr,ptr) implemented -
MastRt_33 i32(ptr,ptr,ptr,ptr,ptr,ptr,ptr,ptr) implemented -
MastRt_34 i32(ptr,ptr,ptr,ptr,ptr,ptr,ptr,ptr) implemented -
MastRt_35 i32(ptr,ptr,ptr,ptr,ptr,ptr,ptr,ptr) implemented -
MastRt_36 i32(ptr,ptr,ptr,ptr,ptr,ptr,ptr,ptr) implemented -
MastRt_37 i32(ptr,ptr,ptr,ptr,ptr,ptr,ptr,ptr) implemented -
MastRt_38 i32(ptr,ptr,ptr,ptr,ptr,ptr,ptr,ptr) implemented -
MastRt_39 i32(ptr,ptr,ptr,ptr,ptr,ptr,ptr,ptr) implemented -
MastRt_40 i32(ptr,ptr,ptr,ptr,ptr,ptr,ptr,ptr) implemented -
MastRt_41 i32(ptr,ptr,ptr,ptr,ptr,ptr,ptr,ptr) implemented -
MastRt_42 i32(ptr,ptr,ptr,ptr,ptr,ptr,ptr,ptr) implemented -
MastRt_43 i32(ptr,ptr,ptr,ptr,ptr,ptr,ptr,ptr) implemented -
MastRt_44 i32(ptr,ptr,ptr,ptr,ptr,ptr,ptr,ptr) implemented -
data MastRtTables 4160

module winpads
MastRtPads u32(ptr) implemented -

module winfacts
MastRtNetwork u32(ptr) implemented -

module winqueue
MastRtQueue u32(ptr) implemented -
MastRtQueueProc i64(handle,u32,u64,i64) implemented -
