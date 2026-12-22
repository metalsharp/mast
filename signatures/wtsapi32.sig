# wtsapi32.dll: the one session, see runtime/src/small.rt.
dll wtsapi32.dll 0x186C00000

module small wtsapi32
WTSFreeMemory void(ptr) implemented
WTSQuerySessionInformationW bool(handle,u32,u32,ptr,ptr) partial
WTSQuerySessionInformationA bool(handle,u32,u32,ptr,ptr) partial
WTSEnumerateSessionsW bool(handle,u32,u32,ptr,ptr) implemented
WTSEnumerateSessionsA bool(handle,u32,u32,ptr,ptr) implemented
WTSRegisterSessionNotification bool(handle,u32) implemented
WTSUnRegisterSessionNotification bool(handle) implemented
# Only for a program that is part of the system: ERROR_PRIVILEGE_NOT_HELD.
WTSQueryUserToken bool(u32,ptr) stub 0 1314
