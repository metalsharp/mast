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
