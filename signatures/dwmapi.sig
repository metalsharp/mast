# dwmapi.dll: the desktop's compositor, which macOS is. See runtime/src/theme.rt.
dll dwmapi.dll 0x184600000

module theme dwmapi
DwmIsCompositionEnabled i32(ptr) implemented
DwmEnableComposition i32(ptr) @102 implemented
DwmSetWindowAttribute i32(ptr,ptr,ptr,ptr) implemented
DwmGetWindowAttribute i32(ptr,ptr,ptr,ptr) implemented
DwmExtendFrameIntoClientArea i32(ptr,ptr) implemented
DwmEnableBlurBehindWindow i32(ptr,ptr) implemented
DwmFlush i32() implemented
DwmGetColorizationColor i32(ptr,ptr) implemented
DwmDefWindowProc i32(ptr,ptr,ptr,ptr,ptr) implemented
DwmInvalidateIconicBitmaps i32(ptr) implemented
DwmSetIconicThumbnail i32(ptr,ptr,ptr) implemented
DwmSetIconicLivePreviewBitmap i32(ptr,ptr,ptr,ptr) implemented
DwmGetCompositionTimingInfo i32(ptr,ptr) implemented
DwmRegisterThumbnail i32(ptr,ptr,ptr) implemented
DwmEnableMMCSS i32(i32) implemented
DwmModifyPreviousDxFrameDuration i32(ptr,i32,i32) implemented
DwmSetDxFrameDuration i32(ptr,i32) implemented
DwmSetPresentParameters i32(ptr,ptr) implemented
DwmQueryThumbnailSourceSize i32(ptr,ptr) implemented
DwmGetTransportAttributes i32(ptr,ptr,ptr) implemented
DwmTransitionOwnedWindow i32(ptr,ptr) implemented
DwmShowContact i32(u32,u32) partial
DwmTetherContact i32(u32,i32,u64) partial
DwmRenderGesture i32(u32,u32,ptr,ptr) partial
DwmUnregisterThumbnail i32(ptr) implemented
DwmUpdateThumbnailProperties i32(ptr,ptr) implemented

module sys_rest dwmapi
DwmAttachMilContent i32(handle) stub 0x80004001 -
DwmDetachMilContent i32(handle) stub 0x80004001 -
DwmGetGraphicsStreamClient i32(u32,ptr) stub 0x80004001 -
DwmGetGraphicsStreamTransformHint i32(u32,ptr) stub 0x80004001 -
