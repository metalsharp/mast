# imm32.dll: input contexts, which programs don't need: the Mac's input methods type characters. See
# runtime/src/theme.rt.
dll imm32.dll 0x184800000

module theme imm
ImmGetContext handle(ptr) implemented
ImmReleaseContext i32(ptr,ptr) implemented
ImmAssociateContext handle(ptr,ptr) implemented
ImmAssociateContextEx i32(ptr,ptr,ptr) implemented
ImmCreateContext handle() implemented
ImmDestroyContext i32(ptr) implemented
ImmGetDefaultIMEWnd handle(ptr) implemented
ImmIsIME i32(ptr) implemented
ImmGetOpenStatus i32(ptr) implemented
ImmSetOpenStatus i32(ptr,ptr) implemented
ImmGetConversionStatus i32(ptr,ptr,ptr) implemented
ImmSetConversionStatus i32(ptr,ptr,ptr) implemented
ImmGetCompositionStringW i32(ptr,ptr,ptr,ptr) implemented
ImmGetCompositionStringA i32(ptr,ptr,ptr,ptr) implemented
ImmSetCompositionStringW i32(ptr,ptr,ptr,ptr,ptr,ptr) implemented
ImmSetCompositionWindow i32(ptr,ptr) implemented
ImmGetCompositionWindow i32(ptr,ptr) implemented
ImmSetCandidateWindow i32(ptr,ptr) implemented
ImmSetCompositionFontW i32(ptr,ptr) implemented
ImmSetCompositionFontA i32(ptr,ptr) implemented
ImmNotifyIME i32(ptr,ptr,ptr,ptr) implemented
ImmGetCandidateListW u32(ptr,ptr,ptr,ptr) implemented
ImmGetIMEFileNameW u32(ptr,ptr,ptr) implemented
ImmGetProperty u32(ptr,ptr) implemented
ImmDisableIME i32(ptr) implemented
ImmGetVirtualKey u32(ptr) implemented
ImmSimulateHotKey i32(ptr,ptr) implemented
ImmEscapeW i64(ptr,ptr,ptr,ptr) implemented
ImmRequestMessageW i64(ptr,ptr,ptr) implemented

module shell_more imm
ImmGetIMEFileNameA u32(handle,ptr,u32) implemented
ImmGetDescriptionW u32(handle,ptr,u32) implemented
ImmGetDescriptionA u32(handle,ptr,u32) implemented
ImmGetCompositionFontW bool(handle,ptr) implemented
ImmGetCompositionFontA bool(handle,ptr) implemented
ImmDisableTextFrameService bool(u32) implemented
ImmIsUIMessageW bool(handle,u32,u64,u64) implemented
ImmIsUIMessageA bool(handle,u32,u64,u64) implemented
ImmGetCandidateListCountW u32(handle,ptr) implemented
