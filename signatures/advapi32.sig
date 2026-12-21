# advapi32.dll: the registry, which is in kernelbase, and what else console programs ask it for.
dll advapi32.dll 0x180C00000
same kernelbase.dll RegOpenKeyExW RegOpenKeyExA RegOpenCurrentUser RegCreateKeyExW RegCreateKeyExA RegCloseKey RegFlushKey RegSetValueExW RegSetValueExA RegSetKeyValueW RegQueryValueExW RegQueryValueExA RegGetValueW RegGetValueA RegDeleteValueW RegDeleteValueA RegDeleteKeyExW RegDeleteKeyExA RegDeleteTreeW RegDeleteTreeA RegEnumKeyExW RegEnumKeyExA RegEnumValueW RegEnumValueA RegQueryInfoKeyW RegQueryInfoKeyA
same kernelbase.dll OpenProcessToken AdjustTokenPrivileges LookupPrivilegeValueW LookupPrivilegeValueA GetFileSecurityW SetFileSecurityW

module k_reg winreg
RegOpenKeyW i32(handle,wstr,ptr) implemented
RegOpenKeyA i32(handle,str,ptr) implemented
RegCreateKeyW i32(handle,wstr,ptr) implemented
RegCreateKeyA i32(handle,str,ptr) implemented
RegDeleteKeyW i32(handle,wstr) implemented
RegDeleteKeyA i32(handle,str) implemented

module k_reg winbase
GetUserNameW bool(ptr,ptr) implemented
GetUserNameA bool(ptr,ptr) implemented

module k_reg https://learn.microsoft.com/en-us/windows/win32/api/ntsecapi/nf-ntsecapi-rtlgenrandom
SystemFunction036 u8(ptr,u32) implemented

module k_reg wincrypt
CryptAcquireContextW bool(ptr,wstr,wstr,u32,u32) partial
CryptAcquireContextA bool(ptr,str,str,u32,u32) partial
CryptGenRandom bool(u64,u32,ptr) implemented
CryptReleaseContext bool(u64,u32) implemented
