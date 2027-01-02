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
CryptGetDefaultProviderA bool(u32,ptr,u32,ptr,ptr) implemented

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
RegNotifyChangeKeyValue i32(handle,bool,u32,handle,bool) implemented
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
MakeAbsoluteSD bool(ptr,ptr,ptr,ptr,ptr,ptr,ptr,ptr,ptr,ptr,ptr) implemented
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
TreeSetNamedSecurityInfoW u32(wstr,u32,u32,ptr,ptr,ptr,ptr,u32,ptr,u32,ptr) partial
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

module user winreg
InitiateSystemShutdownW bool(ptr,ptr,u32,bool,bool) partial
InitiateSystemShutdownExW bool(ptr,ptr,u32,bool,bool,u32) partial
InitiateSystemShutdownA bool(ptr,ptr,u32,bool,bool) partial
InitiateSystemShutdownExA bool(ptr,ptr,u32,bool,bool,u32) partial
AbortSystemShutdownA bool(ptr) partial
AbortSystemShutdownW bool(ptr) partial
InitiateShutdownW u32(ptr,ptr,u32,u32,u32) partial

module shl_more winreg
RegCopyTreeW i32(handle,wstr,handle) implemented
RegCopyTreeA i32(handle,str,handle) implemented

module advapi_rest winbase
LookupPrivilegeNameW bool(wstr,ptr,ptr,ptr) implemented
LookupPrivilegeNameA bool(str,ptr,ptr,ptr) implemented
LookupPrivilegeDisplayNameW bool(wstr,wstr,ptr,ptr,ptr) implemented
LookupPrivilegeDisplayNameA bool(str,str,ptr,ptr,ptr) implemented
GetCurrentHwProfileW bool(ptr) implemented
GetCurrentHwProfileA bool(ptr) implemented
FileEncryptionStatusW bool(wstr,ptr) implemented
FileEncryptionStatusA bool(str,ptr) implemented
DecryptFileW bool(wstr,u32) implemented
DecryptFileA bool(str,u32) implemented
EncryptFileW bool(wstr) stub 0 50
EncryptFileA bool(str) stub 0 50
OpenEncryptedFileRawW u32(wstr,u32,ptr) stub 50 -
OpenEncryptedFileRawA u32(str,u32,ptr) stub 50 -
ReadEncryptedFileRaw u32(ptr,ptr,ptr) stub 50 -
WriteEncryptedFileRaw u32(ptr,ptr,ptr) stub 50 -
CloseEncryptedFileRaw void(ptr) stub 0 -
AccessCheckAndAuditAlarmA bool(str,ptr,str,str,ptr,u32,ptr,bool,ptr,ptr,ptr) implemented
ObjectOpenAuditAlarmA bool(str,ptr,str,str,ptr,handle,u32,u32,ptr,bool,bool,ptr) stub 0 1314
ObjectCloseAuditAlarmA bool(str,ptr,bool) stub 0 1314
ObjectDeleteAuditAlarmA bool(str,ptr,bool) stub 0 1314
ObjectPrivilegeAuditAlarmA bool(str,ptr,handle,u32,ptr,bool) stub 0 1314
PrivilegedServiceAuditAlarmA bool(str,str,handle,ptr,bool) stub 0 1314
AccessCheckByTypeAndAuditAlarmA bool(str,ptr,str,str,ptr,ptr,u32,u32,u32,ptr,u32,ptr,bool,ptr,ptr,ptr) stub 0 1314
AccessCheckByTypeResultListAndAuditAlarmA bool(str,ptr,str,str,ptr,ptr,u32,u32,u32,ptr,u32,ptr,bool,ptr,ptr,ptr) stub 0 1314
AccessCheckByTypeResultListAndAuditAlarmByHandleA bool(str,ptr,handle,str,str,ptr,ptr,u32,u32,u32,ptr,u32,ptr,bool,ptr,ptr,ptr) stub 0 1314
# The event log: as the others of `advapi_more`, no service keeps one.
BackupEventLogW bool(handle,wstr) stub 0 6
BackupEventLogA bool(handle,str) stub 0 6
ClearEventLogW bool(handle,wstr) stub 0 6
ClearEventLogA bool(handle,str) stub 0 6
GetOldestEventLogRecord bool(handle,ptr) stub 0 6
GetEventLogInformation bool(handle,u32,ptr,u32,ptr) stub 0 6
NotifyChangeEventLog bool(handle,handle) stub 0 6
OpenBackupEventLogW handle(wstr,wstr) stub 0 1722
OpenBackupEventLogA handle(str,str) stub 0 1722
OperationStart bool(ptr) stub 1 -
OperationEnd bool(ptr) stub 1 -
LogonUserExW bool(wstr,wstr,wstr,u32,u32,ptr,ptr,ptr,ptr,ptr) stub 0 1326
LogonUserExA bool(str,str,str,u32,u32,ptr,ptr,ptr,ptr,ptr) stub 0 1326
ProcessIdleTasks u32() stub 0 - -

module advapi_rest securitybaseapi
AdjustTokenGroups bool(handle,bool,ptr,u32,ptr,ptr) partial
AreAllAccessesGranted bool(u32,u32) implemented
AreAnyAccessesGranted bool(u32,u32) implemented
IsTokenUntrusted bool(handle) implemented -
EqualDomainSid bool(ptr,ptr,ptr) implemented
FindFirstFreeAce bool(ptr,ptr) implemented
SetAclInformation bool(ptr,ptr,u32,u32) implemented
AddAuditAccessAce bool(ptr,u32,u32,ptr,bool,bool) implemented
AddAuditAccessAceEx bool(ptr,u32,u32,u32,ptr,bool,bool) implemented
AddAccessAllowedObjectAce bool(ptr,u32,u32,u32,ptr,ptr,ptr) implemented
AddAccessDeniedObjectAce bool(ptr,u32,u32,u32,ptr,ptr,ptr) implemented
AddAuditAccessObjectAce bool(ptr,u32,u32,u32,ptr,ptr,ptr,bool,bool) implemented
GetSecurityDescriptorRMControl u32(ptr,ptr) implemented
SetSecurityDescriptorRMControl u32(ptr,ptr) implemented
IsValidRelativeSecurityDescriptor bool(ptr,u32,u32) implemented -
QuerySecurityAccessMask void(u32,ptr) implemented
SetSecurityAccessMask void(u32,ptr) implemented
AccessCheckByType bool(ptr,ptr,handle,u32,ptr,u32,ptr,ptr,ptr,ptr,ptr) partial
AccessCheckByTypeResultList bool(ptr,ptr,handle,u32,ptr,u32,ptr,ptr,ptr,ptr,ptr) partial
AccessCheckAndAuditAlarmW bool(wstr,ptr,wstr,wstr,ptr,u32,ptr,bool,ptr,ptr,ptr) implemented
ObjectOpenAuditAlarmW bool(wstr,ptr,wstr,wstr,ptr,handle,u32,u32,ptr,bool,bool,ptr) stub 0 1314
ObjectCloseAuditAlarmW bool(wstr,ptr,bool) stub 0 1314
ObjectDeleteAuditAlarmW bool(wstr,ptr,bool) stub 0 1314
ObjectPrivilegeAuditAlarmW bool(wstr,ptr,handle,u32,ptr,bool) stub 0 1314
PrivilegedServiceAuditAlarmW bool(wstr,wstr,handle,ptr,bool) stub 0 1314
AccessCheckByTypeAndAuditAlarmW bool(wstr,ptr,wstr,wstr,ptr,ptr,u32,u32,u32,ptr,u32,ptr,bool,ptr,ptr,ptr) stub 0 1314
AccessCheckByTypeResultListAndAuditAlarmW bool(wstr,ptr,wstr,wstr,ptr,ptr,u32,u32,u32,ptr,u32,ptr,bool,ptr,ptr,ptr) stub 0 1314
AccessCheckByTypeResultListAndAuditAlarmByHandleW bool(wstr,ptr,handle,wstr,wstr,ptr,ptr,u32,u32,u32,ptr,u32,ptr,bool,ptr,ptr,ptr) stub 0 1314
CreatePrivateObjectSecurity bool(ptr,ptr,ptr,bool,handle,ptr) partial
CreatePrivateObjectSecurityEx bool(ptr,ptr,ptr,ptr,bool,u32,handle,ptr) partial
CreatePrivateObjectSecurityWithMultipleInheritance bool(ptr,ptr,ptr,ptr,u32,bool,u32,handle,ptr) partial
DestroyPrivateObjectSecurity bool(ptr) implemented
GetPrivateObjectSecurity bool(ptr,u32,ptr,u32,ptr) implemented
SetPrivateObjectSecurity bool(u32,ptr,ptr,ptr,handle) implemented
SetPrivateObjectSecurityEx bool(u32,ptr,ptr,u32,ptr,handle) partial
ConvertToAutoInheritPrivateObjectSecurity bool(ptr,ptr,ptr,ptr,bool,ptr) partial

module trustee aclapi
GetTrusteeNameA = advapi32.GetTrusteeNameW
GetTrusteeFormA = advapi32.GetTrusteeFormW
GetTrusteeTypeA = advapi32.GetTrusteeTypeW

module advapi_rest aclapi
GetEffectiveRightsFromAclA u32(ptr,ptr,ptr) implemented
GetInheritanceSourceW u32(wstr,u32,u32,bool,ptr,u32,ptr,ptr,ptr,ptr) stub 50 -
GetInheritanceSourceA u32(str,u32,u32,bool,ptr,u32,ptr,ptr,ptr,ptr) stub 50 -
FreeInheritedFromArray u32(ptr,u16,ptr) stub 0 -
GetAuditedPermissionsFromAclW u32(ptr,ptr,ptr,ptr) stub 50 -
GetAuditedPermissionsFromAclA u32(ptr,ptr,ptr,ptr) stub 50 -

module advapi_rest winsvc
EnumServicesStatusW bool(handle,u32,u32,ptr,u32,ptr,ptr,ptr) implemented
EnumServicesStatusA bool(handle,u32,u32,ptr,u32,ptr,ptr,ptr) implemented
EnumServicesStatusExW bool(handle,u32,u32,u32,ptr,u32,ptr,ptr,ptr,wstr) partial
EnumServicesStatusExA bool(handle,u32,u32,u32,ptr,u32,ptr,ptr,ptr,str) partial
EnumDependentServicesW bool(handle,u32,ptr,u32,ptr,ptr) implemented
EnumDependentServicesA bool(handle,u32,ptr,u32,ptr,ptr) implemented
GetServiceDisplayNameW bool(handle,wstr,ptr,ptr) implemented
GetServiceDisplayNameA bool(handle,str,ptr,ptr) implemented
GetServiceKeyNameW bool(handle,wstr,ptr,ptr) implemented
GetServiceKeyNameA bool(handle,str,ptr,ptr) implemented
ChangeServiceConfig2A bool(handle,u32,ptr) partial
QueryServiceConfig2A bool(handle,u32,ptr,u32,ptr) partial
ControlServiceExW bool(handle,u32,u32,ptr) implemented
ControlServiceExA bool(handle,u32,u32,ptr) implemented
LockServiceDatabase ptr(handle) implemented
UnlockServiceDatabase bool(ptr) implemented
QueryServiceLockStatusW bool(handle,ptr,u32,ptr) implemented
QueryServiceLockStatusA bool(handle,ptr,u32,ptr) implemented
SetServiceBits bool(handle,u32,bool,bool) implemented lmserver
NotifyServiceStatusChangeW u32(handle,u32,ptr) stub 50 -
NotifyServiceStatusChangeA u32(handle,u32,ptr) stub 50 -
NotifyBootConfigStatus bool(bool) stub 0 5
QueryServiceDynamicInformation bool(handle,u32,ptr) stub 0 50

module advapi_rest wincrypt
CryptVerifySignatureW bool(u64,ptr,u32,u64,wstr,u32) partial
CryptVerifySignatureA bool(u64,ptr,u32,u64,str,u32) partial
CryptContextAddRef bool(u64,ptr,u32) implemented
CryptEnumProviderTypesW bool(u32,ptr,u32,ptr,ptr,ptr) implemented
CryptEnumProviderTypesA bool(u32,ptr,u32,ptr,ptr,ptr) implemented
CryptSetProviderW bool(wstr,u32) stub 0 5
CryptSetProviderA bool(str,u32) stub 0 5
CryptSetProviderExW bool(wstr,u32,ptr,u32) stub 0 5
CryptSetProviderExA bool(str,u32,ptr,u32) stub 0 5

module advapi_rest winreg
RegConnectRegistryExW i32(wstr,handle,u32,ptr) implemented -
RegConnectRegistryExA i32(str,handle,u32,ptr) implemented -
RegCreateKeyTransactedA i32(handle,str,u32,str,u32,u32,ptr,ptr,ptr,handle,ptr) partial
RegOpenKeyTransactedA i32(handle,str,u32,u32,ptr,handle,ptr) partial
RegDeleteKeyTransactedA i32(handle,str,u32,u32,handle,ptr) partial
RegOpenUserClassesRoot i32(handle,u32,u32,ptr) implemented
RegRenameKey i32(handle,wstr,wstr) implemented
RegLoadMUIStringW i32(handle,wstr,ptr,u32,ptr,u32,wstr) implemented
RegLoadMUIStringA i32(handle,str,ptr,u32,ptr,u32,str) implemented
RegGetKeySecurity i32(handle,u32,ptr,ptr) implemented
RegSetKeySecurity i32(handle,u32,ptr) partial
RegOverridePredefKey i32(handle,handle) implemented
RegReplaceKeyW i32(handle,wstr,wstr,wstr) stub 1314 -
RegReplaceKeyA i32(handle,str,str,str) stub 1314 -
RegRestoreKeyA i32(handle,str,u32) stub 1314 -
RegSaveKeyA i32(handle,str,ptr) stub 1314 -
RegSaveKeyExA i32(handle,str,ptr,u32) stub 1314 -
RegUnLoadKeyA i32(handle,str) stub 1314 -
InitiateShutdownA u32(str,str,u32,u32,u32) stub 1314 -

module advapi_rest wincred
CredFindBestCredentialW bool(wstr,u32,u32,ptr) implemented
CredFindBestCredentialA bool(str,u32,u32,ptr) implemented
CredIsMarshaledCredentialW bool(wstr) implemented
CredIsMarshaledCredentialA bool(str) implemented
CredGetSessionTypes bool(u32,ptr) implemented
CredIsProtectedW bool(wstr,ptr) implemented
CredIsProtectedA bool(str,ptr) implemented
CredGetTargetInfoW bool(wstr,u32,ptr) stub 0 1168
CredGetTargetInfoA bool(str,u32,ptr) stub 0 1168
CredReadDomainCredentialsW bool(ptr,u32,ptr,ptr) stub 0 1168
CredReadDomainCredentialsA bool(ptr,u32,ptr,ptr) stub 0 1168
CredWriteDomainCredentialsW bool(ptr,ptr,u32) stub 0 1312
CredWriteDomainCredentialsA bool(ptr,ptr,u32) stub 0 1312
CredRenameW bool(wstr,wstr,u32,u32) stub 0 50
CredRenameA bool(str,str,u32,u32) stub 0 50
CredMarshalCredentialW bool(u32,ptr,ptr) stub 0 87
CredMarshalCredentialA bool(u32,ptr,ptr) stub 0 87
CredUnmarshalCredentialW bool(wstr,ptr,ptr) stub 0 87
CredUnmarshalCredentialA bool(str,ptr,ptr) stub 0 87
CredProtectW bool(bool,wstr,u32,ptr,ptr,ptr) stub 0 50
CredProtectA bool(bool,str,u32,ptr,ptr,ptr) stub 0 50
CredUnprotectW bool(bool,wstr,u32,ptr,ptr) stub 0 50
CredUnprotectA bool(bool,str,u32,ptr,ptr) stub 0 50

module advapi_rest winsafer
SaferIdentifyLevel bool(u32,ptr,ptr,ptr) implemented
SaferGetLevelInformation bool(handle,u32,ptr,u32,ptr) partial
SaferGetPolicyInformation bool(u32,u32,u32,ptr,ptr,ptr) partial
SaferSetLevelInformation bool(handle,u32,ptr,u32) stub 0 5
SaferSetPolicyInformation bool(u32,u32,u32,ptr,ptr) stub 0 5
SaferRecordEventLogEntry bool(handle,wstr,ptr) stub 1 -

module advapi_rest processthreadsapi
CreateProcessAsUserA bool(handle,str,str,ptr,ptr,bool,u32,ptr,str,ptr,ptr) partial

module advapi_rest ntsecapi
SystemFunction040 u32(ptr,u32,u32) partial https://learn.microsoft.com/en-us/windows/win32/api/ntsecapi/nf-ntsecapi-rtlencryptmemory
SystemFunction041 u32(ptr,u32,u32) partial https://learn.microsoft.com/en-us/windows/win32/api/ntsecapi/nf-ntsecapi-rtldecryptmemory
LsaFreeMemory u32(ptr) stub 0 -
LsaQueryInformationPolicy u32(ptr,u32,ptr) stub 0xC0000022 -
LsaSetInformationPolicy u32(ptr,u32,ptr) stub 0xC0000022 -
LsaEnumerateAccountRights u32(ptr,ptr,ptr,ptr) stub 0xC0000022 -
LsaEnumerateAccountsWithUserRight u32(ptr,ptr,ptr,ptr) stub 0xC0000022 -
LsaLookupNames u32(ptr,u32,ptr,ptr,ptr) stub 0xC0000022 -
LsaLookupNames2 u32(ptr,u32,u32,ptr,ptr,ptr) stub 0xC0000022 -
LsaLookupSids u32(ptr,u32,ptr,ptr,ptr) stub 0xC0000022 -
LsaRetrievePrivateData u32(ptr,ptr,ptr) stub 0xC0000022 -
LsaStorePrivateData u32(ptr,ptr,ptr) stub 0xC0000022 -
LsaQueryTrustedDomainInfo u32(ptr,ptr,u32,ptr) stub 0xC0000022 -
LsaEnumerateTrustedDomains u32(ptr,ptr,ptr,u32,ptr) stub 0xC0000022 -

module advapi_rest wct
OpenThreadWaitChainSession ptr(u32,ptr) stub 0 50
CloseThreadWaitChainSession void(ptr) stub 0 -
GetThreadWaitChain bool(ptr,ptr,u32,u32,ptr,ptr,ptr) stub 0 6
RegisterWaitChainCOMCallback void(ptr,ptr) stub 0 -

module perflib perflib
PerfStartProvider u32(ptr,ptr,ptr) partial
PerfStartProviderEx u32(ptr,ptr,ptr) partial
PerfStopProvider u32(handle) implemented
PerfSetCounterSetInfo u32(handle,ptr,u32) implemented
PerfCreateInstance ptr(handle,ptr,wstr,u32) implemented
PerfDeleteInstance u32(handle,ptr) implemented
PerfSetULongCounterValue u32(handle,ptr,u32,u32) implemented
PerfSetULongLongCounterValue u32(handle,ptr,u32,u64) implemented
PerfIncrementULongCounterValue u32(handle,ptr,u32,u32) implemented
PerfIncrementULongLongCounterValue u32(handle,ptr,u32,u64) implemented
PerfDecrementULongCounterValue u32(handle,ptr,u32,u32) implemented
PerfDecrementULongLongCounterValue u32(handle,ptr,u32,u64) implemented
PerfSetCounterRefValue u32(handle,ptr,u32,ptr) implemented

module advapi_rest perflib
PerfOpenQueryHandle u32(wstr,ptr) stub 50 -
PerfCloseQueryHandle u32(handle) stub 6 -
PerfEnumerateCounterSet u32(wstr,ptr,u32,ptr) stub 50 -

# As the others of `advapi_more`: there are no sessions of events.
module advapi_rest evntrace
FlushTraceW u32(u64,wstr,ptr) stub 4201 -
FlushTraceA u32(u64,str,ptr) stub 4201 -
UpdateTraceW u32(u64,wstr,ptr) stub 4201 -
UpdateTraceA u32(u64,str,ptr) stub 4201 -
QueryTraceA u32(u64,str,ptr) stub 4201 -
EnableTraceEx u32(ptr,ptr,u64,u32,u8,u64,u64,u32,ptr) stub 6 -
TraceSetInformation u32(u64,u32,ptr,u32) stub 6 -
TraceQueryInformation u32(u64,u32,ptr,u32,ptr) stub 6 -
TraceEventInstance u32(u64,ptr,ptr,ptr) stub 6 -
CreateTraceInstanceId u32(handle,ptr) stub 6 -
TraceMessageVa u32(u64,u32,ptr,u16,ptr) stub 6 -
SetTraceCallback u32(ptr,ptr) stub 87 -
RemoveTraceCallback u32(ptr) stub 87 -
EventWriteStartScenario u32(u64,ptr,u32,ptr) stub 0 - evntprov
EventWriteEndScenario u32(u64,ptr,u32,ptr) stub 0 - evntprov
EventAccessControl u32(ptr,u32,ptr,u32,bool) stub 5 - evntcons
EventAccessQuery u32(ptr,ptr,ptr) stub 4200 - evntcons
EventAccessRemove u32(ptr) stub 4200 - evntcons

module advapi_rest appmgmt
InstallApplication u32(ptr) stub 1 -
UninstallApplication u32(wstr,u32) stub 1 -
GetManagedApplications u32(ptr,u32,u32,ptr,ptr) stub 1 -
GetLocalManagedApplications u32(bool,ptr,ptr) stub 1 -
GetManagedApplicationCategories u32(u32,ptr) stub 1 -

module odds https://learn.microsoft.com/en-us/windows/win32/devnotes/md5init
MD5Init = ntdll.MD5Init
MD4Init = ntdll.MD4Init
module odds https://learn.microsoft.com/en-us/windows/win32/devnotes/md5update
MD5Update = ntdll.MD5Update
module odds https://learn.microsoft.com/en-us/windows/win32/devnotes/md5final
MD5Final = ntdll.MD5Final
module odds https://learn.microsoft.com/en-us/windows/win32/devnotes/md4update
MD4Update = ntdll.MD4Update
module odds https://learn.microsoft.com/en-us/windows/win32/devnotes/md4final
MD4Final = ntdll.MD4Final

module odds aclapi
BuildTrusteeWithObjectsAndSidW void(ptr,ptr,ptr,ptr,ptr) implemented
BuildTrusteeWithObjectsAndSidA void(ptr,ptr,ptr,ptr,ptr) implemented
BuildTrusteeWithObjectsAndNameW void(ptr,ptr,u32,wstr,wstr,wstr) implemented
BuildTrusteeWithObjectsAndNameA void(ptr,ptr,u32,str,str,str) implemented
BuildImpersonateTrusteeW void(ptr,ptr) implemented
BuildImpersonateTrusteeA void(ptr,ptr) implemented
BuildImpersonateExplicitAccessWithNameW void(ptr,wstr,ptr,u32,u32,u32) implemented
BuildImpersonateExplicitAccessWithNameA void(ptr,str,ptr,u32,u32,u32) implemented
GetMultipleTrusteeW ptr(ptr) implemented
GetMultipleTrusteeA ptr(ptr) implemented
GetMultipleTrusteeOperationW u32(ptr) implemented
GetMultipleTrusteeOperationA u32(ptr) implemented
BuildSecurityDescriptorA u32(ptr,ptr,u32,ptr,u32,ptr,ptr,ptr,ptr) stub 120 -
LookupSecurityDescriptorPartsW u32(ptr,ptr,ptr,ptr,ptr,ptr,ptr) stub 120 -
LookupSecurityDescriptorPartsA u32(ptr,ptr,ptr,ptr,ptr,ptr,ptr) stub 120 -

module odds ntsecapi
AuditFree void(ptr) stub 0 -
AuditComputeEffectivePolicyBySid u8(ptr,ptr,u32,ptr) stub 0 1314
AuditComputeEffectivePolicyByToken u8(handle,ptr,u32,ptr) stub 0 1314
AuditEnumerateCategories u8(ptr,ptr) stub 0 1314
AuditEnumeratePerUserPolicy u8(ptr) stub 0 1314
AuditEnumerateSubCategories u8(ptr,u8,ptr,ptr) stub 0 1314
AuditLookupCategoryGuidFromCategoryId u8(u32,ptr) stub 0 1314
AuditLookupCategoryIdFromCategoryGuid u8(ptr,ptr) stub 0 1314
AuditLookupCategoryNameW u8(ptr,ptr) stub 0 1314
AuditLookupCategoryNameA u8(ptr,ptr) stub 0 1314
AuditLookupSubCategoryNameW u8(ptr,ptr) stub 0 1314
AuditLookupSubCategoryNameA u8(ptr,ptr) stub 0 1314
AuditQueryGlobalSaclW u8(wstr,ptr) stub 0 1314
AuditQueryGlobalSaclA u8(str,ptr) stub 0 1314
AuditSetGlobalSaclW u8(wstr,ptr) stub 0 1314
AuditSetGlobalSaclA u8(str,ptr) stub 0 1314
AuditQueryPerUserPolicy u8(ptr,ptr,u32,ptr) stub 0 1314
AuditSetPerUserPolicy u8(ptr,ptr,u32) stub 0 1314
AuditQuerySecurity u8(u32,ptr) stub 0 1314
AuditSetSecurity u8(u32,ptr) stub 0 1314
AuditQuerySystemPolicy u8(ptr,u32,ptr) stub 0 1314
AuditSetSystemPolicy u8(ptr,u32) stub 0 1314
LsaCreateTrustedDomainEx status(handle,ptr,ptr,u32,ptr) stub 0xC0000022 -
LsaDeleteTrustedDomain status(handle,ptr) stub 0xC0000022 -
LsaEnumerateTrustedDomainsEx status(handle,ptr,ptr,u32,ptr) stub 0xC0000022 -
LsaOpenTrustedDomainByName status(handle,ptr,u32,ptr) stub 0xC0000022 -
LsaQueryDomainInformationPolicy status(handle,i32,ptr) stub 0xC0000022 -
LsaSetDomainInformationPolicy status(handle,i32,ptr) stub 0xC0000022 -
LsaQueryForestTrustInformation status(handle,ptr,ptr) stub 0xC0000022 -
LsaSetForestTrustInformation status(handle,ptr,ptr,u8,ptr) stub 0xC0000022 -
LsaQueryTrustedDomainInfoByName status(handle,ptr,i32,ptr) stub 0xC0000022 -
LsaSetTrustedDomainInformation status(handle,ptr,i32,ptr) stub 0xC0000022 -
LsaSetTrustedDomainInfoByName status(handle,ptr,i32,ptr) stub 0xC0000022 -
LsaGetAppliedCAPIDs status(ptr,ptr,ptr) stub 0xC0000022 -
LsaQueryCAPs status(ptr,u32,ptr,ptr) stub 0xC0000022 -
LsaSetCAPs status(ptr,u32,u32) stub 0xC0000022 -

module odds winefs
AddUsersToEncryptedFile u32(wstr,ptr) stub 50 -
AddUsersToEncryptedFileEx u32(u32,wstr,ptr,ptr) stub 50 - winbase
DuplicateEncryptionInfoFile u32(wstr,wstr,u32,u32,ptr) stub 50 -
EncryptionDisable bool(wstr,bool) stub 0 50
FreeEncryptionCertificateHashList void(ptr) stub 0 -
GetEncryptedFileMetadata u32(wstr,ptr,ptr) stub 50 - -
SetEncryptedFileMetadata u32(wstr,ptr,ptr,ptr,u32,ptr) stub 50 - -
FreeEncryptedFileMetadata void(ptr) stub 0 - -
QueryRecoveryAgentsOnEncryptedFile u32(wstr,ptr) stub 50 -
QueryUsersOnEncryptedFile u32(wstr,ptr) stub 50 -
RemoveUsersFromEncryptedFile u32(wstr,ptr) stub 50 -
SetUserFileEncryptionKey u32(ptr) stub 50 -
SetUserFileEncryptionKeyEx u32(ptr,u32,u32,ptr) stub 50 -

module odds perflib
PerfAddCounters u32(handle,ptr,u32) stub 50 -
PerfDeleteCounters u32(handle,ptr,u32) stub 50 -
PerfEnumerateCounterSetInstances u32(wstr,ptr,ptr,u32,ptr) stub 50 -
PerfQueryCounterData u32(handle,ptr,u32,ptr) stub 6 -
PerfQueryCounterInfo u32(handle,ptr,u32,ptr) stub 6 -
PerfQueryCounterSetRegistrationInfo u32(wstr,ptr,u32,u32,ptr,u32,ptr) stub 50 -

module odds evntrace
EnumerateTraceGuids u32(ptr,u32,ptr) stub 50 -
QueryAllTracesW u32(ptr,u32,ptr) stub 5 -
QueryAllTracesA u32(ptr,u32,ptr) stub 5 -
QueryTraceProcessingHandle u32(u64,i32,ptr,u32,ptr,u32,ptr) stub 6 -

module odds
MSChapSrvChangePassword u32(wstr,wstr,u8,ptr,ptr,ptr,ptr) stub 5 - https://learn.microsoft.com/en-us/windows/win32/devnotes/mschapsrvchangepassword
MSChapSrvChangePassword2 u32(wstr,wstr,ptr,ptr,u8,ptr,ptr) stub 5 - https://learn.microsoft.com/en-us/windows/win32/devnotes/mschapsrvchangepassword2
CveEventWrite i32(wstr,wstr) stub 0 - securitybaseapi

module k_reg winreg
RegLoadAppKeyW i32(wstr,ptr,u32,u32,u32) implemented
RegLoadAppKeyA i32(str,ptr,u32,u32,u32) implemented
