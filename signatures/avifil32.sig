# avifil32.dll: AVI files through Video for Windows. Nothing reads or writes them here yet: a file isn't opened, so that a program
# has no stream to give to the others. FFmpeg's reader of AVI files is Media Foundation's and DirectShow's.
dll avifil32.dll 0x18F600000

module small vfw
AVIFileInit void() stub 0 -
AVIFileExit void() stub 0 -
# AVIERR_FILEOPEN.
AVIFileOpenW i32(ptr,wstr,u32,ptr) stub 0x8004406F -
AVIFileOpenA i32(ptr,str,u32,ptr) stub 0x8004406F -
AVIStreamOpenFromFileW i32(ptr,wstr,u32,i32,u32,ptr) stub 0x8004406F -
AVIStreamOpenFromFileA i32(ptr,str,u32,i32,u32,ptr) stub 0x8004406F -
# AVIERR_UNSUPPORTED.
AVIFileAddRef u32(ptr) stub 0 -
AVIFileRelease u32(ptr) stub 0 -
AVIFileInfoW i32(ptr,ptr,i32) stub 0x80044065 -
AVIFileInfoA i32(ptr,ptr,i32) stub 0x80044065 -
AVIFileGetStream i32(ptr,ptr,u32,i32) stub 0x80044065 -
AVIFileCreateStreamW i32(ptr,ptr,ptr) stub 0x80044065 -
AVIFileCreateStreamA i32(ptr,ptr,ptr) stub 0x80044065 -
AVIFileEndRecord i32(ptr) stub 0x80044065 -
AVIMakeCompressedStream i32(ptr,ptr,ptr,ptr) stub 0x80044065 -
AVISaveOptions ptr(handle,u32,i32,ptr,ptr) stub 0 -
AVISaveOptionsFree i32(i32,ptr) stub 0 -
AVIStreamAddRef u32(ptr) stub 0 -
AVIStreamRelease u32(ptr) stub 0 -
AVIStreamInfoW i32(ptr,ptr,i32) stub 0x80044065 -
AVIStreamInfoA i32(ptr,ptr,i32) stub 0x80044065 -
AVIStreamGetFrame ptr(ptr,i32) stub 0 -
AVIStreamGetFrameOpen ptr(ptr,ptr) stub 0 -
AVIStreamGetFrameClose i32(ptr) stub 0x80044065 -
AVIStreamLength i32(ptr) stub 0xFFFFFFFF -
AVIStreamStart i32(ptr) stub 0xFFFFFFFF -
AVIStreamRead i32(ptr,i32,i32,ptr,i32,ptr,ptr) stub 0x80044065 -
AVIStreamReadFormat i32(ptr,i32,ptr,ptr) stub 0x80044065 -
AVIStreamSetFormat i32(ptr,i32,ptr,i32) stub 0x80044065 -
AVIStreamWrite i32(ptr,i32,i32,ptr,i32,u32,ptr,ptr) stub 0x80044065 -
AVIStreamTimeToSample i32(ptr,i32) stub 0xFFFFFFFF -
AVIStreamSampleToTime i32(ptr,i32) stub 0xFFFFFFFF -
