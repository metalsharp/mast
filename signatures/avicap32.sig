# avicap32.dll: the video capture of old, for which there is no device. A camera is Media Foundation's.
dll avicap32.dll 0x18EA00000

module small vfw
capCreateCaptureWindowW handle(wstr,u32,i32,i32,i32,i32,handle,i32) stub 0 -
capCreateCaptureWindowA handle(str,u32,i32,i32,i32,i32,handle,i32) stub 0 -
capGetDriverDescriptionW bool(u32,ptr,i32,ptr,i32) stub 0 -
capGetDriverDescriptionA bool(u32,ptr,i32,ptr,i32) stub 0 -
