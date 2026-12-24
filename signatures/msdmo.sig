# msdmo.dll: the media types of DirectX media objects.
dll msdmo.dll 0x187600000

module small dmort
MoInitMediaType i32(ptr,u32) implemented
MoFreeMediaType i32(ptr) implemented
MoCreateMediaType i32(ptr,u32) implemented
MoDeleteMediaType i32(ptr) implemented
MoCopyMediaType i32(ptr,ptr) implemented
MoDuplicateMediaType i32(ptr,ptr) implemented

module small dmoreg
DMORegister i32(wstr,ptr,ptr,u32,u32,ptr,u32,ptr) implemented
DMOUnregister i32(ptr,ptr) implemented
DMOGetName i32(ptr,ptr) implemented
