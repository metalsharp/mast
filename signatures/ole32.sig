# ole32.dll: COM's start and its memory. No class can be made yet.
dll ole32.dll 0x182000000

module ole combaseapi
CoInitializeEx i32(ptr,u32) partial
CoInitialize i32(ptr) partial objbase
CoUninitialize void() partial
CoTaskMemAlloc ptr(u64) implemented
CoTaskMemFree void(ptr) implemented
CoCreateInstance i32(ptr,ptr,u32,ptr,ptr) stub 0x80040154 -
