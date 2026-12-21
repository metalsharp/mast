# ole32.dll: COM's start, its memory, and the classes of Mast's own: the shell's file dialogs.
dll ole32.dll 0x182000000

module ole combaseapi
CoInitializeEx i32(ptr,u32) partial
CoInitialize i32(ptr) partial objbase
CoUninitialize void() partial
CoTaskMemAlloc ptr(u64) implemented
CoTaskMemFree void(ptr) implemented
CoTaskMemRealloc ptr(ptr,u64) implemented
CoCreateInstance i32(ptr,ptr,u32,ptr,ptr) partial
module com combaseapi
CoGetMalloc i32(u32,ptr) implemented
module dragdrop ole2
OleInitialize i32(ptr) partial
OleUninitialize void() partial
RegisterDragDrop i32(handle,ptr) implemented
RevokeDragDrop i32(handle) implemented
DoDragDrop i32(ptr,ptr,u32,ptr) partial
ReleaseStgMedium void(ptr) partial
module dragdrop combaseapi
StringFromGUID2 i32(ptr,ptr,i32) implemented
StringFromCLSID i32(ptr,ptr) implemented
StringFromIID i32(ptr,ptr) implemented
CLSIDFromString i32(wstr,ptr) implemented
IIDFromString i32(wstr,ptr) implemented
CLSIDFromProgID i32(wstr,ptr) implemented
CoCreateGuid i32(ptr) implemented
