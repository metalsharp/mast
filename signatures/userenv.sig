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

module sys_rest userenv
LoadUserProfileW bool(handle,ptr) implemented
LoadUserProfileA bool(handle,ptr) implemented
UnloadUserProfile bool(handle,handle) implemented
ExpandEnvironmentStringsForUserW bool(handle,wstr,ptr,u32) partial
ExpandEnvironmentStringsForUserA bool(handle,str,ptr,u32) partial
GetProfilesDirectoryA bool(ptr,ptr) implemented
GetDefaultUserProfileDirectoryA bool(ptr,ptr) implemented
GetAllUsersProfileDirectoryA bool(ptr,ptr) implemented
GetGPOListW bool(handle,wstr,wstr,wstr,u32,ptr) implemented
GetGPOListA bool(handle,str,str,str,u32,ptr) implemented
FreeGPOListA = userenv.FreeGPOListW
GetAppliedGPOListA = userenv.GetAppliedGPOListW
CreateProfile i32(wstr,wstr,ptr,u32) stub 0x80070005 -
DeleteProfileW bool(wstr,wstr,wstr) stub 0 5
DeleteProfileA bool(str,str,str) stub 0 5
RefreshPolicy bool(bool) stub 1 -
RefreshPolicyEx bool(bool,u32) stub 1 -
ProcessGroupPolicyCompleted u32(ptr,u64,u32) stub 0 -
ProcessGroupPolicyCompletedEx u32(ptr,u64,u32,i32) stub 0 -
RsopAccessCheckByType i32(ptr,ptr,ptr,u32,ptr,u32,ptr,ptr,ptr,ptr,ptr) stub 0x80004001 -
RsopFileAccessCheck i32(wstr,ptr,u32,ptr,ptr) stub 0x80004001 -
RsopSetPolicySettingStatus i32(u32,ptr,ptr,u32,ptr) stub 0x80004001 -
RsopResetPolicySettingStatus i32(u32,ptr,ptr) stub 0x80004001 -
GenerateGPNotification u32(bool,wstr,u32) stub 5 -
DeleteAppContainerProfile i32(wstr) stub 0 -
GetAppContainerFolderPath i32(wstr,ptr) stub 0x80070002 -
GetAppContainerRegistryLocation i32(u32,ptr) stub 0x80070002 -
DeriveRestrictedAppContainerSidFromAppContainerSidAndRestrictedName i32(ptr,wstr,ptr) stub 0x80070005 -
