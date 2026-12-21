# combase.dll: COM's base, which ole32 forwards to on Windows 8 and later, and the Windows Runtime's start. Visual
# C++ 2013's Concurrency Runtime loads it on Windows 8 and later and stops without RoInitialize.
dll combase.dll 0x185000000

CoInitializeEx = ole32.CoInitializeEx
CoUninitialize = ole32.CoUninitialize
CoTaskMemAlloc = ole32.CoTaskMemAlloc
CoTaskMemFree = ole32.CoTaskMemFree
CoTaskMemRealloc = ole32.CoTaskMemRealloc
CoCreateInstance = ole32.CoCreateInstance
CoGetMalloc = ole32.CoGetMalloc

module ole roapi
RoInitialize i32(u32) partial
RoUninitialize void() partial
