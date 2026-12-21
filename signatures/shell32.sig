# shell32.dll: what programs without windows ask of the shell. Its folders and items come with M4.
dll shell32.dll 0x182200000

module ole shlobj_core
ILCreateFromPathW ptr(wstr) stub 0 -
ILFree void(ptr) stub 0 -
module shell shlobj_core
SHGetKnownFolderPath i32(ptr,u32,handle,ptr) implemented
SHGetFolderPathW i32(handle,i32,handle,u32,ptr) implemented
SHGetFolderPathA i32(handle,i32,handle,u32,ptr) implemented
SHGetSpecialFolderPathW bool(handle,ptr,i32,bool) implemented
SHGetSpecialFolderPathA bool(handle,ptr,i32,bool) implemented
SHCreateDirectoryExW i32(handle,wstr,ptr) implemented
SHCreateDirectoryExA i32(handle,str,ptr) implemented
module ole shobjidl_core
SHCreateItemFromIDList i32(ptr,ptr,ptr) stub 0x80004005 -
