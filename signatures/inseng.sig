# inseng.dll: the install engine that setups of Internet Explorer's time download with, DirectX's web setup among them. Its interfaces
# have no page of Microsoft's; how they were found is in runtime/src/inseng.rt.
dll inseng.dll 0x190A00000

module inseng combaseapi
DllGetClassObject i32(ptr,ptr,ptr) implemented https://learn.microsoft.com/en-us/windows/win32/api/combaseapi/nf-combaseapi-dllgetclassobject
DllCanUnloadNow i32() implemented https://learn.microsoft.com/en-us/windows/win32/api/combaseapi/nf-combaseapi-dllcanunloadnow

# The methods of Mast's own objects.
same ole32.dll MastObject_QueryInterface MastObject_AddRef MastObject_Release
MastEngine_CreateInstance i32(ptr,ptr,ptr,ptr) implemented -
MastEngine_LockServer i32(ptr,bool) implemented -
MastEngine_Unknown i32(ptr) partial -
MastEngine_DownloadComponents i32(ptr,u32) partial -
MastEngine_Prepare i32(ptr,u32) partial -
MastEngine_RegisterCallback i32(ptr,ptr) implemented -
MastEngine_UnregisterCallback i32(ptr) implemented -
MastEngine_SetAction i32(ptr,ptr,u32,u32) partial -
MastEngine_SetBaseUrl i32(ptr,ptr) implemented -
MastEngine_SetDownloadDir i32(ptr,ptr) implemented -
MastEngine_SetWindow i32(ptr,ptr) partial -
MastEngine_SetLocalCif i32(ptr,ptr) implemented -
MastEngine_GetCifFile i32(ptr,ptr) implemented -
MastEngine_GetTimes i32(ptr,ptr) partial -
MastEngine_EnumComponents i32(ptr,ptr,u32,u32) partial -
MastEngine_NextComponent i32(ptr,ptr) implemented -
MastEngine_IsToDownload u32(ptr) partial -
MastEngine_GetAction u32(ptr) implemented -
MastEngine_GetDownloadSize u32(ptr) implemented -
MastEngine_Work u32(ptr) implemented -
data MastInsTables 3584
