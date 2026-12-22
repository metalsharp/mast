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

module sys_rest imm
ImmConfigureIMEW bool(handle,handle,u32,ptr) stub 0 -
ImmConfigureIMEA bool(handle,handle,u32,ptr) stub 0 -
ImmDisableLegacyIME bool() stub 1 -
ImmEnumInputContext bool(u32,ptr,i64) stub 0 -
ImmEnumRegisterWordW u32(handle,ptr,wstr,u32,wstr,ptr) stub 0 -
ImmEnumRegisterWordA u32(handle,ptr,str,u32,str,ptr) stub 0 -
ImmEscapeA i64(handle,handle,u32,ptr) stub 0 -
ImmGetCandidateListA u32(handle,u32,ptr,u32) stub 0 -
ImmGetCandidateListCountA u32(handle,ptr) stub 0 -
ImmGetCandidateWindow bool(handle,u32,ptr) stub 0 -
ImmGetConversionListW u32(handle,handle,wstr,ptr,u32,u32) stub 0 -
ImmGetConversionListA u32(handle,handle,str,ptr,u32,u32) stub 0 -
ImmGetGuideLineW u32(handle,u32,ptr,u32) stub 0 -
ImmGetGuideLineA u32(handle,u32,ptr,u32) stub 0 -
ImmGetImeMenuItemsW u32(handle,u32,u32,ptr,ptr,u32) stub 0 -
ImmGetImeMenuItemsA u32(handle,u32,u32,ptr,ptr,u32) stub 0 -
ImmGetRegisterWordStyleW u32(handle,u32,ptr) stub 0 -
ImmGetRegisterWordStyleA u32(handle,u32,ptr) stub 0 -
ImmGetStatusWindowPos bool(handle,ptr) stub 0 -
ImmSetStatusWindowPos bool(handle,ptr) stub 0 -
ImmInstallIMEW handle(wstr,wstr) stub 0 5
ImmInstallIMEA handle(str,str) stub 0 5
ImmRegisterWordW bool(handle,wstr,u32,wstr) stub 0 -
ImmRegisterWordA bool(handle,str,u32,str) stub 0 -
ImmUnregisterWordW bool(handle,wstr,u32,wstr) stub 0 -
ImmUnregisterWordA bool(handle,str,u32,str) stub 0 -
ImmRequestMessageA i64(handle,u64,i64) stub 0 - immdev
ImmSetCompositionStringA bool(handle,u32,ptr,u32,ptr,u32) stub 0 -
ImmCreateIMCC handle(u32) stub 0 - immdev
ImmDestroyIMCC handle(handle) stub 0 - immdev
ImmLockIMC ptr(handle) stub 0 - immdev
ImmUnlockIMC bool(handle) stub 0 - immdev
ImmLockIMCC ptr(handle) stub 0 - immdev
ImmUnlockIMCC bool(handle) stub 0 - immdev
ImmGetIMCLockCount u32(handle) stub 0 - immdev
ImmGetIMCCLockCount u32(handle) stub 0 - immdev
ImmGetIMCCSize u32(handle) stub 0 - immdev
ImmReSizeIMCC handle(handle,u32) stub 0 - immdev
ImmGenerateMessage bool(handle) stub 0 - immdev
ImmTranslateMessage bool(handle,u32,u64,i64) stub 0 - -
ImmCreateSoftKeyboard handle(u32,handle,i32,i32) stub 0 - immdev
ImmDestroySoftKeyboard bool(handle) stub 0 - immdev
ImmShowSoftKeyboard bool(handle,i32) stub 0 - immdev
