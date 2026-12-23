# fusion.dll: .NET Framework's assembly cache.
dll fusion.dll 0x190200000

module fusion fusion
CreateAssemblyCache i32(ptr,u32) implemented https://learn.microsoft.com/en-us/dotnet/framework/unmanaged-api/fusion/createassemblycache-function
CreateAssemblyNameObject i32(ptr,wstr,u32,ptr) implemented https://learn.microsoft.com/en-us/dotnet/framework/unmanaged-api/fusion/createassemblynameobject-function
CreateAssemblyEnum i32(ptr,ptr,ptr,u32,ptr) implemented https://learn.microsoft.com/en-us/dotnet/framework/unmanaged-api/fusion/createassemblyenum-function
CreateInstallReferenceEnum i32(ptr,ptr,u32,ptr) partial https://learn.microsoft.com/en-us/dotnet/framework/unmanaged-api/fusion/createinstallreferenceenum-function
GetCachePath i32(u32,ptr,ptr) partial https://learn.microsoft.com/en-us/dotnet/framework/unmanaged-api/fusion/getcachepath-function
