# dxva2.dll: the device manager of Direct3D 9. There are no services for video, and no functions for monitors yet.
dll dxva2.dll 0x18AE00000

module mfdevice dxva2api
DXVA2CreateDirect3DDeviceManager9 i32(ptr,ptr) implemented
DXVA2CreateVideoService i32(ptr,ptr,ptr) partial

# The methods of Mast's own object.
MastDxva_ResetDevice i32(ptr,ptr,u32) implemented -
MastDxva_OpenDeviceHandle i32(ptr,ptr) implemented -
MastDxva_CloseDeviceHandle i32(ptr,ptr) implemented -
MastDxva_TestDevice i32(ptr,ptr) implemented -
MastDxva_LockDevice i32(ptr,ptr,ptr,bool) implemented -
MastDxva_UnlockDevice i32(ptr,ptr,bool) implemented -
MastDxva_GetVideoService i32(ptr,ptr,ptr,ptr) partial -
same ole32.dll MastObject_QueryInterface MastObject_AddRef MastObject_Release
data MastDxvaTables 512
