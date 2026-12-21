# dwmapi.dll: the desktop's compositor, which macOS is. See runtime/src/theme.rt.
dll dwmapi.dll 0x184600000

module theme dwmapi
DwmIsCompositionEnabled i32(ptr) implemented
DwmEnableComposition i32(ptr) implemented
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
DwmUnregisterThumbnail i32(ptr) implemented
DwmUpdateThumbnailProperties i32(ptr,ptr) implemented
