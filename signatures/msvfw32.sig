# msvfw32.dll: Video for Windows' compressors, of which there are none here.
dll msvfw32.dll 0x18F800000

module small vfw
ICOpen handle(u32,u32,u32) stub 0 -
ICLocate handle(u32,u32,ptr,ptr,u16) stub 0 -
ICInfo bool(u32,u32,ptr) stub 0 -
ICGetInfo ptr(handle,ptr,u32) stub 0 -
# ICERR_BADHANDLE.
ICClose ptr(handle) stub 0xFFFFFFFFFFFFFFF8 -
ICSendMessage ptr(handle,u32,ptr,ptr) stub 0xFFFFFFFFFFFFFFF8 -
ICCompress u32(handle,u32,ptr,ptr,ptr,ptr,ptr,ptr,i32,u32,u32,ptr,ptr) stub 0xFFFFFFF8 -
ICDecompress u32(handle,u32,ptr,ptr,ptr,ptr) stub 0xFFFFFFF8 -
MCIWndCreateW handle(handle,handle,u32,wstr) stub 0 -
MCIWndCreateA handle(handle,handle,u32,str) stub 0 -
DrawDibOpen handle() stub 0 -
DrawDibClose bool(handle) stub 0 -
GetOpenFileNamePreviewW = comdlg32.GetOpenFileNameW
GetOpenFileNamePreviewA = comdlg32.GetOpenFileNameA
GetSaveFileNamePreviewW = comdlg32.GetSaveFileNameW
GetSaveFileNamePreviewA = comdlg32.GetSaveFileNameA
