# mscoree.dll: what starts programs for .NET Framework, and gives native programs its runtime.
dll mscoree.dll 0x18D400000

module clr mscoree
_CorExeMain i32() implemented https://learn.microsoft.com/en-us/dotnet/framework/unmanaged-api/hosting/corexemain-function
_CorDllMain bool(ptr,u32,ptr) partial https://learn.microsoft.com/en-us/dotnet/framework/unmanaged-api/hosting/cordllmain-function
_CorImageUnloading void(ptr) implemented https://learn.microsoft.com/en-us/dotnet/framework/unmanaged-api/hosting/corimageunloading-function
_CorValidateImage status(ptr,wstr) implemented https://learn.microsoft.com/en-us/dotnet/framework/unmanaged-api/hosting/corvalidateimage-function
CorExitProcess void(i32) implemented https://learn.microsoft.com/en-us/dotnet/framework/unmanaged-api/hosting/corexitprocess-function
CLRCreateInstance i32(ptr,ptr,ptr) partial https://learn.microsoft.com/en-us/dotnet/framework/unmanaged-api/hosting/clrcreateinstance-function
CorBindToRuntimeEx i32(wstr,wstr,u32,ptr,ptr,ptr) partial https://learn.microsoft.com/en-us/dotnet/framework/unmanaged-api/hosting/corbindtoruntimeex-function
CorBindToRuntime i32(wstr,wstr,ptr,ptr,ptr) partial https://learn.microsoft.com/en-us/dotnet/framework/unmanaged-api/hosting/corbindtoruntime-function
CorBindToCurrentRuntime i32(wstr,ptr,ptr,ptr) partial https://learn.microsoft.com/en-us/dotnet/framework/unmanaged-api/hosting/corbindtocurrentruntime-function
CorBindToRuntimeHost i32(wstr,wstr,wstr,ptr,u32,ptr,ptr,ptr) partial https://learn.microsoft.com/en-us/dotnet/framework/unmanaged-api/hosting/corbindtoruntimehost-function
CorBindToRuntimeByCfg i32(ptr,u32,u32,ptr,ptr,ptr) partial https://learn.microsoft.com/en-us/dotnet/framework/unmanaged-api/hosting/corbindtoruntimebycfg-function
GetFileVersion i32(wstr,ptr,u32,ptr) implemented https://learn.microsoft.com/en-us/dotnet/framework/unmanaged-api/hosting/getfileversion-function
GetCORVersion i32(ptr,u32,ptr) implemented https://learn.microsoft.com/en-us/dotnet/framework/unmanaged-api/hosting/getcorversion-function
GetCORRequiredVersion i32(ptr,u32,ptr) partial https://learn.microsoft.com/en-us/dotnet/framework/unmanaged-api/hosting/getcorrequiredversion-function
GetCORSystemDirectory i32(ptr,u32,ptr) implemented https://learn.microsoft.com/en-us/dotnet/framework/unmanaged-api/hosting/getcorsystemdirectory-function
GetVersionFromProcess i32(handle,ptr,u32,ptr) partial https://learn.microsoft.com/en-us/dotnet/framework/unmanaged-api/hosting/getversionfromprocess-function
GetRequestedRuntimeVersion i32(wstr,ptr,u32,ptr) partial https://learn.microsoft.com/en-us/dotnet/framework/unmanaged-api/hosting/getrequestedruntimeversion-function
GetRequestedRuntimeVersionForCLSID i32(ptr,ptr,u32,ptr,u32) partial https://learn.microsoft.com/en-us/dotnet/framework/unmanaged-api/hosting/getrequestedruntimeversionforclsid-function
GetRequestedRuntimeInfo i32(wstr,wstr,wstr,u32,u32,ptr,u32,ptr,ptr,u32,ptr) partial https://learn.microsoft.com/en-us/dotnet/framework/unmanaged-api/hosting/getrequestedruntimeinfo-function
ClrCreateManagedInstance i32(wstr,ptr,ptr) implemented https://learn.microsoft.com/en-us/dotnet/framework/unmanaged-api/hosting/clrcreatemanagedinstance-function
LoadLibraryShim i32(wstr,wstr,ptr,ptr) partial https://learn.microsoft.com/en-us/dotnet/framework/unmanaged-api/hosting/loadlibraryshim-function
GetRealProcAddress i32(str,ptr) implemented https://learn.microsoft.com/en-us/dotnet/framework/unmanaged-api/hosting/getrealprocaddress-function
CallFunctionShim i32(wstr,str,ptr,ptr,wstr,ptr) partial https://learn.microsoft.com/en-us/dotnet/framework/unmanaged-api/hosting/callfunctionshim-function
LoadStringRC i32(u32,ptr,i32,i32) partial https://learn.microsoft.com/en-us/dotnet/framework/unmanaged-api/hosting/loadstringrc-function
LoadStringRCEx i32(u32,u32,ptr,i32,i32,ptr) partial https://learn.microsoft.com/en-us/dotnet/framework/unmanaged-api/hosting/loadstringrcex-function
CoInitializeCor i32(u32) implemented https://learn.microsoft.com/en-us/dotnet/framework/unmanaged-api/hosting/coinitializecor-function
CoInitializeEE i32(u32) implemented https://learn.microsoft.com/en-us/dotnet/framework/unmanaged-api/hosting/coinitializeee-function
CoUninitializeCor void() implemented https://learn.microsoft.com/en-us/dotnet/framework/unmanaged-api/hosting/couninitializecor-function
CoUninitializeEE void(bool) implemented https://learn.microsoft.com/en-us/dotnet/framework/unmanaged-api/hosting/couninitializeee-function
CoEEShutDownCOM void() implemented https://learn.microsoft.com/en-us/dotnet/framework/unmanaged-api/hosting/coeeshutdowncom-function
CorMarkThreadInThreadPool void() implemented https://learn.microsoft.com/en-us/dotnet/framework/unmanaged-api/hosting/cormarkthreadinthreadpool-function
CorIsLatestSvc i32(ptr,ptr) partial -
LockClrVersion i32(ptr,ptr,ptr) partial https://learn.microsoft.com/en-us/dotnet/framework/unmanaged-api/hosting/lockclrversion-function
GetProcessExecutableHeap handle() implemented -
DllGetClassObject i32(ptr,ptr,ptr) implemented https://learn.microsoft.com/en-us/windows/win32/api/combaseapi/nf-combaseapi-dllgetclassobject
DllCanUnloadNow i32() implemented https://learn.microsoft.com/en-us/windows/win32/api/combaseapi/nf-combaseapi-dllcanunloadnow

# The methods of Mast's own objects.
same ole32.dll MastObject_QueryInterface MastObject_AddRef MastObject_Release
MastMeta_GetRuntime i32(ptr,ptr,ptr,ptr) implemented -
MastMeta_GetVersionFromFile i32(ptr,ptr,ptr,ptr) implemented -
MastMeta_EnumerateInstalledRuntimes i32(ptr,ptr) implemented -
MastMeta_EnumerateLoadedRuntimes i32(ptr,handle,ptr) implemented -
MastMeta_RequestRuntimeLoadedNotification i32(ptr,ptr) partial -
MastMeta_QueryLegacyV2RuntimeBinding i32(ptr,ptr,ptr) implemented -
MastMeta_ExitProcess i32(ptr,u32) implemented -
MastPolicy_GetRequestedRuntime i32(ptr,u32,ptr,ptr,ptr,ptr,ptr,ptr,ptr,ptr,ptr) implemented -
MastRuntime_GetVersionString i32(ptr,ptr,ptr) implemented -
MastRuntime_GetRuntimeDirectory i32(ptr,ptr,ptr) implemented -
MastRuntime_IsLoaded i32(ptr,handle,ptr) implemented -
MastRuntime_LoadErrorString i32(ptr,u32,ptr,ptr,u32) implemented -
MastRuntime_LoadLibrary i32(ptr,ptr,ptr) implemented -
MastRuntime_GetProcAddress i32(ptr,str,ptr) implemented -
MastRuntime_GetInterface i32(ptr,ptr,ptr,ptr) implemented -
MastRuntime_IsLoadable i32(ptr,ptr) implemented -
MastRuntime_SetDefaultStartupFlags i32(ptr,u32,ptr) implemented -
MastRuntime_GetDefaultStartupFlags i32(ptr,ptr,ptr,ptr) implemented -
MastRuntime_BindAsLegacyV2Runtime i32(ptr) implemented -
MastRuntime_IsStarted i32(ptr,ptr,ptr) implemented -
MastHost_Start i32(ptr) implemented -
MastHost_Stop i32(ptr) implemented -
MastHost_SetHostControl i32(ptr,ptr) partial -
MastHost_GetCLRControl i32(ptr,ptr) implemented -
MastHost_UnloadAppDomain i32(ptr,u32,u32) partial -
MastHost_ExecuteInAppDomain i32(ptr,u32,ptr,ptr) implemented -
MastHost_GetCurrentAppDomainId i32(ptr,ptr) implemented -
MastHost_ExecuteApplication i32(ptr,ptr,u32,ptr,u32,ptr,ptr) partial -
MastHost_ExecuteInDefaultAppDomain i32(ptr,ptr,ptr,ptr,ptr,ptr) implemented -
MastOldHost_Thread i32(ptr) implemented -
MastOldHost_Count i32(ptr,ptr) implemented -
MastOldHost_MapFile i32(ptr,ptr,ptr) partial -
MastOldHost_Refuse i32(ptr,ptr) partial -
MastOldHost_GetDefaultDomain i32(ptr,ptr) implemented -
MastOldHost_CreateDomain i32(ptr,ptr,ptr,ptr) implemented -
MastOldHost_CreateDomainEx i32(ptr,ptr,ptr,ptr,ptr) partial -
MastOldHost_CreateDomainSetup i32(ptr,ptr) implemented -
MastOldHost_CreateEvidence i32(ptr,ptr) implemented -
MastOldHost_NextDomain i32(ptr,ptr,ptr) implemented -
MastOldHost_Close i32(ptr,ptr) implemented -
MastControl_GetCLRManager i32(ptr,ptr,ptr) partial -
MastControl_SetAppDomainManagerType i32(ptr,ptr,ptr) partial -
MastClr_CreateInstance i32(ptr,ptr,ptr,ptr) implemented -
MastClr_LockServer i32(ptr,u32) implemented -
data MastClrTables 3584
