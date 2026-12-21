# shell32.dll: what programs without windows ask of the shell. Its folders and items come with M4.
dll shell32.dll 0x182200000

module ole shlobj_core
SHGetKnownFolderPath i32(ptr,u32,handle,ptr) stub 0x80004005 -
ILCreateFromPathW ptr(wstr) stub 0 -
ILFree void(ptr) stub 0 -
module ole shobjidl_core
SHCreateItemFromIDList i32(ptr,ptr,ptr) stub 0x80004005 -
