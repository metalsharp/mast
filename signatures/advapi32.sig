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

module advapi wincrypt
CryptCreateHash bool(u64,u32,u64,u32,ptr) partial
CryptGetHashParam bool(u64,u32,ptr,ptr,u32) implemented
CryptHashData bool(u64,ptr,u32,u32) implemented
CryptSetHashParam bool(u64,u32,ptr,u32) implemented
CryptDuplicateHash bool(u64,ptr,u32,ptr) implemented
CryptDestroyHash bool(u64) implemented
CryptGetUserKey bool(u64,u32,ptr) partial
CryptDestroyKey bool(u64) partial
CryptExportKey bool(u64,u64,u32,u32,ptr,ptr) partial
CryptDecrypt bool(u64,u64,bool,u32,ptr,ptr) partial
CryptEncrypt bool(u64,u64,bool,u32,ptr,ptr,u32) partial
CryptSignHashW bool(u64,u32,wstr,u32,ptr,ptr) partial
CryptSignHashA bool(u64,u32,str,u32,ptr,ptr) partial
CryptEnumProvidersW bool(u32,ptr,u32,ptr,ptr,ptr) implemented
CryptEnumProvidersA bool(u32,ptr,u32,ptr,ptr,ptr) implemented
CryptGetProvParam bool(u64,u32,ptr,ptr,u32) implemented
CryptGetDefaultProviderW bool(u32,ptr,u32,ptr,ptr) implemented

module advapi ntsecapi
LsaOpenPolicy u32(ptr,ptr,u32,ptr) partial
LsaClose u32(ptr) implemented
LsaAddAccountRights u32(ptr,ptr,ptr,u32) partial
LsaRemoveAccountRights u32(ptr,ptr,bool,ptr,u32) partial
LsaNtStatusToWinError u32(u32) partial

module advapi evntrace
RegisterTraceGuidsW u32(ptr,ptr,ptr,u32,ptr,wstr,wstr,ptr) implemented
RegisterTraceGuidsA u32(ptr,ptr,ptr,u32,ptr,str,str,ptr) implemented
UnregisterTraceGuids u32(u64) implemented
TraceEvent u32(u64,ptr) implemented
GetTraceLoggerHandle u64(ptr) implemented
GetTraceEnableLevel u8(u64) implemented
GetTraceEnableFlags u32(u64) implemented

module advapi evntprov
EventRegister u32(ptr,ptr,ptr,ptr) implemented
EventUnregister u32(u64) implemented
EventSetInformation u32(u64,u32,ptr,u32) implemented
EventWrite u32(u64,ptr,u32,ptr) implemented
EventWriteTransfer u32(u64,ptr,ptr,ptr,u32,ptr) implemented
EventWriteEx u32(u64,ptr,u64,u32,ptr,ptr,u32,ptr) implemented
EventWriteString u32(u64,u8,u64,wstr) implemented
EventEnabled bool(u64,ptr) implemented
EventProviderEnabled bool(u64,u8,u64) implemented
EventActivityIdControl u32(u32,ptr) partial

module advapi winbase
RegisterEventSourceW handle(wstr,wstr) implemented
RegisterEventSourceA handle(str,str) implemented
DeregisterEventSource bool(handle) implemented
ReportEventW bool(handle,u16,u16,u32,ptr,u16,u32,ptr,ptr) implemented
ReportEventA bool(handle,u16,u16,u32,ptr,u16,u32,ptr,ptr) implemented

module k_reg winreg
RegNotifyChangeKeyValue i32(handle,bool,u32,handle,bool) partial
RegQueryValueW i32(handle,wstr,ptr,ptr) implemented
RegQueryValueA i32(handle,str,ptr,ptr) implemented
RegSetValueW i32(handle,wstr,u32,wstr,u32) implemented
RegSetValueA i32(handle,str,u32,str,u32) implemented
RegConnectRegistryW i32(wstr,handle,ptr) implemented
RegConnectRegistryA i32(str,handle,ptr) implemented
RegLoadKeyW i32(handle,wstr,wstr) implemented
RegLoadKeyA i32(handle,str,str) implemented
RegUnLoadKeyW i32(handle,wstr) implemented
RegSaveKeyW i32(handle,wstr,ptr) implemented
RegSaveKeyExW i32(handle,wstr,ptr,u32) implemented
RegRestoreKeyW i32(handle,wstr,u32) implemented

module security securitybaseapi
AllocateAndInitializeSid bool(ptr,u8,u32,u32,u32,u32,u32,u32,u32,u32,ptr) implemented
FreeSid ptr(ptr) implemented
InitializeSid bool(ptr,ptr,u8) implemented
GetSidLengthRequired u32(u8) implemented
GetLengthSid u32(ptr) implemented
IsValidSid bool(ptr) implemented
EqualSid bool(ptr,ptr) implemented
EqualPrefixSid bool(ptr,ptr) implemented
CopySid bool(u32,ptr,ptr) implemented
GetSidIdentifierAuthority ptr(ptr) implemented
GetSidSubAuthorityCount ptr(ptr) implemented
GetSidSubAuthority ptr(ptr,u32) implemented
CreateWellKnownSid bool(u32,ptr,ptr,ptr) implemented
IsWellKnownSid bool(ptr,u32) implemented
GetWindowsAccountDomainSid bool(ptr,ptr,ptr) implemented
InitializeAcl bool(ptr,u32,u32) implemented
IsValidAcl bool(ptr) implemented
AddAccessAllowedAce bool(ptr,u32,u32,ptr) implemented
AddAccessAllowedAceEx bool(ptr,u32,u32,u32,ptr) implemented
AddAccessDeniedAce bool(ptr,u32,u32,ptr) implemented
AddAccessDeniedAceEx bool(ptr,u32,u32,u32,ptr) implemented
AddMandatoryAce bool(ptr,u32,u32,u32,ptr) implemented
AddAce bool(ptr,u32,u32,ptr,u32) implemented
GetAce bool(ptr,u32,ptr) implemented
DeleteAce bool(ptr,u32) implemented
GetAclInformation bool(ptr,ptr,u32,u32) implemented
InitializeSecurityDescriptor bool(ptr,u32) implemented
IsValidSecurityDescriptor bool(ptr) implemented
GetSecurityDescriptorLength u32(ptr) implemented
GetSecurityDescriptorControl bool(ptr,ptr,ptr) implemented
SetSecurityDescriptorControl bool(ptr,u16,u16) implemented
SetSecurityDescriptorOwner bool(ptr,ptr,bool) implemented
SetSecurityDescriptorGroup bool(ptr,ptr,bool) implemented
SetSecurityDescriptorDacl bool(ptr,bool,ptr,bool) implemented
SetSecurityDescriptorSacl bool(ptr,bool,ptr,bool) implemented
GetSecurityDescriptorOwner bool(ptr,ptr,ptr) implemented
GetSecurityDescriptorGroup bool(ptr,ptr,ptr) implemented
GetSecurityDescriptorDacl bool(ptr,ptr,ptr,ptr) implemented
GetSecurityDescriptorSacl bool(ptr,ptr,ptr,ptr) implemented
MakeSelfRelativeSD bool(ptr,ptr,ptr) implemented
AccessCheck bool(ptr,handle,u32,ptr,ptr,ptr,ptr,ptr) implemented
MapGenericMask void(ptr,ptr) implemented
GetFileSecurityA bool(str,u32,ptr,u32,ptr) implemented winbase
SetFileSecurityA bool(str,u32,ptr) partial winbase
GetKernelObjectSecurity bool(handle,u32,ptr,u32,ptr) implemented
SetKernelObjectSecurity bool(handle,u32,ptr) partial

module security sddl
ConvertSidToStringSidW bool(ptr,ptr) implemented
ConvertSidToStringSidA bool(ptr,ptr) implemented
ConvertStringSidToSidW bool(wstr,ptr) implemented
ConvertStringSidToSidA bool(str,ptr) implemented
ConvertStringSecurityDescriptorToSecurityDescriptorW bool(wstr,u32,ptr,ptr) implemented
ConvertStringSecurityDescriptorToSecurityDescriptorA bool(str,u32,ptr,ptr) implemented
ConvertSecurityDescriptorToStringSecurityDescriptorW bool(ptr,u32,u32,ptr,ptr) implemented
ConvertSecurityDescriptorToStringSecurityDescriptorA bool(ptr,u32,u32,ptr,ptr) implemented

module security winbase
LookupAccountSidW bool(wstr,ptr,ptr,ptr,ptr,ptr,ptr) implemented
LookupAccountSidA bool(str,ptr,ptr,ptr,ptr,ptr,ptr) implemented
LookupAccountNameW bool(wstr,wstr,ptr,ptr,ptr,ptr,ptr) implemented
LookupAccountNameA bool(str,str,ptr,ptr,ptr,ptr,ptr) implemented

module security aclapi
GetSecurityInfo u32(handle,u32,u32,ptr,ptr,ptr,ptr,ptr) implemented
GetNamedSecurityInfoW u32(wstr,u32,u32,ptr,ptr,ptr,ptr,ptr) implemented
GetNamedSecurityInfoA u32(str,u32,u32,ptr,ptr,ptr,ptr,ptr) implemented
SetSecurityInfo u32(handle,u32,u32,ptr,ptr,ptr,ptr) partial
SetNamedSecurityInfoW u32(wstr,u32,u32,ptr,ptr,ptr,ptr) partial
SetNamedSecurityInfoA u32(str,u32,u32,ptr,ptr,ptr,ptr) partial
SetEntriesInAclW u32(u32,ptr,ptr,ptr) implemented
SetEntriesInAclA u32(u32,ptr,ptr,ptr) implemented
module k_reg winreg
RegEnumKeyW i32(handle,u32,ptr,u32) implemented
RegEnumKeyA i32(handle,u32,ptr,u32) implemented
module advapi winbase
IsTextUnicode bool(ptr,i32,ptr) partial
CreateProcessAsUserW = kernelbase.CreateProcessAsUserW

module trustee securitybaseapi
AllocateLocallyUniqueId bool(ptr) implemented
PrivilegeCheck bool(handle,ptr,ptr) implemented
ImpersonateAnonymousToken bool(handle) partial
ImpersonateNamedPipeClient bool(handle) implemented namedpipeapi

module trustee aclapi
BuildTrusteeWithSidW void(ptr,ptr) implemented
BuildTrusteeWithSidA void(ptr,ptr) implemented
BuildTrusteeWithNameW void(ptr,wstr) implemented
BuildTrusteeWithNameA void(ptr,str) implemented
GetTrusteeNameW ptr(ptr) implemented
GetTrusteeFormW u32(ptr) implemented
GetTrusteeTypeW u32(ptr) implemented
BuildExplicitAccessWithNameW void(ptr,wstr,u32,u32,u32) implemented
BuildExplicitAccessWithNameA void(ptr,str,u32,u32,u32) implemented
GetEffectiveRightsFromAclW u32(ptr,ptr,ptr) implemented
BuildSecurityDescriptorW u32(ptr,ptr,u32,ptr,u32,ptr,ptr,ptr,ptr) partial

module trustee winbase
LogonUserW bool(wstr,wstr,wstr,u32,u32,ptr) partial
LogonUserA bool(str,str,str,u32,u32,ptr) partial
CreateProcessWithLogonW bool(wstr,wstr,wstr,u32,wstr,wstr,u32,ptr,wstr,ptr,ptr) partial
CreateProcessWithTokenW bool(handle,u32,wstr,wstr,u32,ptr,wstr,ptr,ptr) implemented
AddConditionalAce bool(ptr,u32,u32,u8,u32,ptr,wstr,ptr) stub 0 1336

module trustee winsafer
SaferCreateLevel bool(u32,u32,u32,ptr,ptr) implemented
SaferCloseLevel bool(handle) implemented
SaferComputeTokenFromLevel bool(handle,handle,ptr,u32,ptr) partial

module services winsvc
OpenSCManagerW handle(wstr,wstr,u32) implemented
OpenSCManagerA handle(str,str,u32) implemented
OpenServiceW handle(handle,wstr,u32) implemented
OpenServiceA handle(handle,str,u32) implemented
CloseServiceHandle bool(handle) implemented
CreateServiceW handle(handle,wstr,wstr,u32,u32,u32,u32,wstr,wstr,ptr,ptr,wstr,wstr) partial
CreateServiceA handle(handle,str,str,u32,u32,u32,u32,str,str,ptr,ptr,str,str) partial
DeleteService bool(handle) implemented
QueryServiceStatus bool(handle,ptr) implemented
QueryServiceStatusEx bool(handle,u32,ptr,u32,ptr) implemented
QueryServiceConfigW bool(handle,ptr,u32,ptr) implemented
QueryServiceConfigA bool(handle,ptr,u32,ptr) implemented
StartServiceW bool(handle,u32,ptr) partial
StartServiceA bool(handle,u32,ptr) partial
ControlService bool(handle,u32,ptr) implemented
StartServiceCtrlDispatcherW bool(ptr) implemented
StartServiceCtrlDispatcherA bool(ptr) implemented
RegisterServiceCtrlHandlerW handle(wstr,ptr) implemented
RegisterServiceCtrlHandlerA handle(str,ptr) implemented
RegisterServiceCtrlHandlerExW handle(wstr,ptr,ptr) implemented
RegisterServiceCtrlHandlerExA handle(str,ptr,ptr) implemented
SetServiceStatus bool(handle,ptr) implemented
# What the thread of a service begins with, see `services`.
service_main u32(ptr) implemented -

module credentials wincred
CredReadW bool(wstr,u32,u32,ptr) implemented
CredReadA bool(str,u32,u32,ptr) implemented
CredWriteW bool(ptr,u32) partial
CredWriteA bool(ptr,u32) partial
CredDeleteW bool(wstr,u32,u32) implemented
CredDeleteA bool(str,u32,u32) implemented
CredEnumerateW bool(wstr,u32,ptr,ptr) implemented
CredEnumerateA bool(str,u32,ptr,ptr) implemented
CredFree void(ptr) implemented

module keys wincrypt
CryptGenKey bool(u64,u32,u32,ptr) partial
CryptImportKey bool(u64,ptr,u32,u64,u32,ptr) partial
CryptSetKeyParam bool(u64,u32,ptr,u32) partial
CryptGetKeyParam bool(u64,u32,ptr,ptr,u32) partial
CryptDuplicateKey bool(u64,ptr,u32,ptr) implemented

module advapi_more winreg
RegDisablePredefinedCache i32() implemented
RegDisablePredefinedCacheEx i32() implemented
RegDeleteKeyValueW i32(handle,wstr,wstr) implemented
RegQueryMultipleValuesW i32(handle,ptr,u32,ptr,ptr) implemented
RegCreateKeyTransactedW i32(handle,wstr,u32,wstr,u32,u32,ptr,ptr,ptr,handle,ptr) partial
RegOpenKeyTransactedW i32(handle,wstr,u32,u32,ptr,handle,ptr) partial
RegDeleteKeyTransactedW i32(handle,wstr,u32,u32,handle,ptr) partial

module advapi_more timezoneapi
EnumDynamicTimeZoneInformation u32(u32,ptr) implemented
GetDynamicTimeZoneInformationEffectiveYears u32(ptr,ptr,ptr) implemented

module advapi_more evntrace
StartTraceW u32(ptr,wstr,ptr) implemented
StartTraceA u32(ptr,str,ptr) implemented
ControlTraceW u32(u64,wstr,ptr,u32) implemented
ControlTraceA u32(u64,str,ptr,u32) implemented
StopTraceW u32(u64,wstr,ptr) implemented
QueryTraceW u32(u64,wstr,ptr) implemented
EnableTraceEx2 u32(u64,ptr,u32,u8,u64,u64,u32,ptr) implemented
OpenTraceW u64(ptr) partial
OpenTraceA u64(ptr) partial
ProcessTrace u32(ptr,u32,ptr,ptr) implemented
CloseTrace u32(u64) implemented
TraceMessage u32(u64,u32,ptr,u16) implemented
EnumerateTraceGuidsEx u32(u32,ptr,u32,ptr,u32,ptr) implemented
StopTraceA u32(u64,str,ptr) implemented
EnableTrace u32(u32,u32,u32,ptr,u64) implemented

module advapi_more wincrypt
CryptSetProvParam bool(u64,u32,ptr,u32) partial

module keys wincrypt
CryptDeriveKey bool(u64,u32,u64,u32,ptr) implemented

module trustee aclapi
GetExplicitEntriesFromAclW u32(ptr,ptr,ptr) partial
GetExplicitEntriesFromAclA u32(ptr,ptr,ptr) partial

module advapi_more winreg
RegDeleteKeyValueA i32(handle,str,str) implemented
RegQueryMultipleValuesA i32(handle,ptr,u32,ptr,ptr) implemented
RegSetKeyValueA i32(handle,str,str,u32,ptr,u32) implemented
RegDisableReflectionKey i32(handle) implemented
RegEnableReflectionKey i32(handle) implemented
RegQueryReflectionKey i32(handle,ptr) implemented

module advapi_more winbase
OpenEventLogW handle(wstr,wstr) implemented
OpenEventLogA handle(str,str) implemented
CloseEventLog bool(handle) implemented
ReadEventLogW bool(handle,u32,u32,ptr,u32,ptr,ptr) implemented
ReadEventLogA bool(handle,u32,u32,ptr,u32,ptr,ptr) implemented
GetNumberOfEventLogRecords bool(handle,ptr) implemented

module services winsvc
ChangeServiceConfigW bool(handle,u32,u32,u32,wstr,wstr,ptr,ptr,wstr,wstr,wstr) partial
ChangeServiceConfigA bool(handle,u32,u32,u32,str,str,ptr,ptr,str,str,str) partial
QueryServiceObjectSecurity bool(handle,u32,ptr,u32,ptr) implemented
SetServiceObjectSecurity bool(handle,u32,ptr) partial
ChangeServiceConfig2W bool(handle,u32,ptr) partial
QueryServiceConfig2W bool(handle,u32,ptr,u32,ptr) partial

module token securitybaseapi
GetTokenInformation bool(handle,u32,ptr,u32,ptr) implemented
CheckTokenMembership bool(handle,ptr,ptr) implemented
OpenThreadToken bool(handle,u32,bool,ptr) implemented processthreadsapi
DuplicateTokenEx bool(handle,u32,ptr,u32,u32,ptr) implemented
DuplicateToken bool(handle,u32,ptr) implemented
ImpersonateSelf bool(u32) implemented
RevertToSelf bool() implemented
CreateRestrictedToken bool(handle,u32,u32,ptr,u32,ptr,u32,ptr,ptr) partial
SetTokenInformation bool(handle,u32,ptr,u32) partial
ImpersonateLoggedOnUser bool(handle) implemented
SetThreadToken bool(ptr,handle) implemented processthreadsapi
IsTokenRestricted bool(handle) implemented
