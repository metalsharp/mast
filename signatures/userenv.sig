# userenv.dll: the user's profile and environment blocks.
dll userenv.dll 0x183000000

module userenv userenv
GetUserProfileDirectoryW bool(handle,ptr,ptr) implemented
GetUserProfileDirectoryA bool(handle,ptr,ptr) implemented
GetProfilesDirectoryW bool(ptr,ptr) implemented
GetDefaultUserProfileDirectoryW bool(ptr,ptr) implemented
GetAllUsersProfileDirectoryW bool(ptr,ptr) implemented
CreateEnvironmentBlock bool(ptr,handle,bool) partial
DestroyEnvironmentBlock bool(ptr) implemented

module shell_more userenv
GetProfileType bool(ptr) implemented
RegisterGPNotification bool(handle,bool) implemented
UnregisterGPNotification bool(handle) implemented
EnterCriticalPolicySection handle(bool) implemented
LeaveCriticalPolicySection bool(handle) implemented
GetAppliedGPOListW u32(u32,wstr,ptr,ptr,ptr) implemented
FreeGPOListW bool(ptr) implemented
# Programs aren't put into app containers: E_ACCESSDENIED, and no SID.
CreateAppContainerProfile i32(wstr,wstr,wstr,ptr,u32,ptr) stub 0x80070005 -
DeriveAppContainerSidFromAppContainerName i32(wstr,ptr) stub 0x80070005 -
