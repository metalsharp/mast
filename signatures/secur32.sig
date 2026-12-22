# secur32.dll: so far only the names of the user; SSPI belongs to a later milestone.
dll secur32.dll 0x18A200000

module small secext
GetUserNameExW u8(u32,ptr,ptr) partial
GetUserNameExA u8(u32,ptr,ptr) partial

module sspi sspi
EnumerateSecurityPackagesW i32(ptr,ptr) implemented
EnumerateSecurityPackagesA i32(ptr,ptr) implemented
QuerySecurityPackageInfoW i32(wstr,ptr) implemented
QuerySecurityPackageInfoA i32(str,ptr) implemented
FreeContextBuffer i32(ptr) implemented
AcquireCredentialsHandleW i32(wstr,wstr,u32,ptr,ptr,ptr,ptr,ptr,ptr) partial
AcquireCredentialsHandleA i32(str,str,u32,ptr,ptr,ptr,ptr,ptr,ptr) partial
FreeCredentialsHandle i32(ptr) implemented
InitializeSecurityContextW i32(ptr,ptr,wstr,u32,u32,u32,ptr,u32,ptr,ptr,ptr,ptr) partial
InitializeSecurityContextA i32(ptr,ptr,str,u32,u32,u32,ptr,u32,ptr,ptr,ptr,ptr) partial
DeleteSecurityContext i32(ptr) implemented
ApplyControlToken i32(ptr,ptr) partial
CompleteAuthToken i32(ptr,ptr) implemented
EncryptMessage i32(ptr,u32,ptr,u32) implemented
DecryptMessage i32(ptr,ptr,u32,ptr) implemented
QueryContextAttributesW i32(ptr,u32,ptr) partial
QueryContextAttributesA i32(ptr,u32,ptr) partial
QueryCredentialsAttributesW i32(ptr,u32,ptr) partial
QueryCredentialsAttributesA = secur32.QueryCredentialsAttributesW
InitSecurityInterfaceW ptr() implemented
InitSecurityInterfaceA ptr() implemented
AcceptSecurityContext i32(ptr,ptr,ptr,u32,u32,ptr,ptr,ptr,ptr) stub 0x80090302 -
ImpersonateSecurityContext i32(ptr) stub 0x80090302 -
RevertSecurityContext i32(ptr) stub 0x80090302 -
MakeSignature i32(ptr,u32,ptr,u32) stub 0x80090302 -
VerifySignature i32(ptr,ptr,u32,ptr) stub 0x80090302 -
ExportSecurityContext i32(ptr,u32,ptr,ptr) stub 0x80090302 -
ImportSecurityContextW i32(wstr,ptr,ptr,ptr) stub 0x80090302 -
ImportSecurityContextA i32(str,ptr,ptr,ptr) stub 0x80090302 -
AddCredentialsW i32(ptr,wstr,wstr,u32,ptr,ptr,ptr,ptr) stub 0x80090302 -
AddCredentialsA i32(ptr,str,str,u32,ptr,ptr,ptr,ptr) stub 0x80090302 -
QuerySecurityContextToken i32(ptr,ptr) stub 0x80090302 -
SetContextAttributesW i32(ptr,u32,ptr,u32) stub 0x80090302 -
SetContextAttributesA i32(ptr,u32,ptr,u32) stub 0x80090302 -
SetCredentialsAttributesW i32(ptr,u32,ptr,u32) stub 0x80090302 -
SetCredentialsAttributesA i32(ptr,u32,ptr,u32) stub 0x80090302 -
ChangeAccountPasswordW i32(wstr,wstr,wstr,wstr,wstr,bool,u32,ptr) stub 0x80090302 -
ChangeAccountPasswordA i32(str,str,str,str,str,bool,u32,ptr) stub 0x80090302 -

module sspi ntsecapi
LsaConnectUntrusted status(ptr) stub 0xC00000BB -
LsaRegisterLogonProcess status(ptr,ptr,ptr) stub 0xC0000041 -
LsaDeregisterLogonProcess status(handle) stub 0xC0000008 -
LsaLookupAuthenticationPackage status(handle,ptr,ptr) stub 0xC00000FE -
LsaCallAuthenticationPackage status(handle,u32,ptr,u32,ptr,ptr,ptr) stub 0xC00000FE -
LsaLogonUser status(handle,ptr,u32,u32,ptr,u32,ptr,ptr,ptr,ptr,ptr,ptr,ptr,ptr) stub 0xC000006D -
LsaFreeReturnBuffer status(ptr) implemented
