# powrprof.dll: the machine's power.
dll powrprof.dll 0x186400000

module powrprof powerbase
CallNtPowerInformation status(u32,ptr,u32,ptr,u32) partial
PowerDeterminePlatformRoleEx u32(u32) implemented
PowerDeterminePlatformRole u32() implemented
GetPwrCapabilities bool(ptr) implemented
SetSuspendState bool(bool,bool,bool) partial
IsPwrSuspendAllowed bool() implemented
IsPwrHibernateAllowed bool() implemented
IsPwrShutdownAllowed bool() implemented

module powrprof powersetting
PowerGetActiveScheme u32(handle,ptr) implemented
PowerSetActiveScheme u32(handle,ptr) partial
PowerSetActiveOverlayScheme u32(ptr) partial -
PowerGetEffectiveOverlayScheme u32(ptr) partial -
PowerEnumerate u32(handle,ptr,ptr,u32,u32,ptr,ptr) partial powrprof
PowerReadFriendlyName u32(handle,ptr,ptr,ptr,ptr,ptr) partial powrprof
PowerReadACValue u32(handle,ptr,ptr,ptr,ptr,ptr,ptr) partial
PowerReadDCValue u32(handle,ptr,ptr,ptr,ptr,ptr,ptr) partial
PowerReadACValueIndex u32(handle,ptr,ptr,ptr,ptr) partial powrprof
PowerReadDCValueIndex u32(handle,ptr,ptr,ptr,ptr) partial powrprof
PowerWriteACValueIndex u32(handle,ptr,ptr,ptr,u32) partial powersetting
PowerWriteDCValueIndex u32(handle,ptr,ptr,ptr,u32) partial powrprof
