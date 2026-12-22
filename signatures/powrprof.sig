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

module sys_rest powrprof
GetActivePwrScheme u8(ptr) implemented
SetActivePwrScheme u8(u32,ptr,ptr) stub 0 5
CanUserWritePwrScheme u8() stub 0 5
DeletePwrScheme u8(u32) stub 0 5
EnumPwrSchemes u8(ptr,i64) stub 0 2
GetCurrentPowerPolicies u8(ptr,ptr) stub 0 2
GetPwrDiskSpindownRange u8(ptr,ptr) stub 0 2
IsAdminOverrideActive u8(ptr) stub 0 -
ReadGlobalPwrPolicy u8(ptr) stub 0 2
WriteGlobalPwrPolicy u8(ptr) stub 0 5
ReadPwrScheme u8(u32,ptr) stub 0 2
WritePwrScheme u8(ptr,wstr,wstr,ptr) stub 0 5
ReadProcessorPwrScheme u8(u32,ptr) stub 0 2
WriteProcessorPwrScheme u8(u32,ptr) stub 0 5
ValidatePowerPolicies u8(ptr,ptr) stub 0 2
DevicePowerOpen u8(u32) stub 0 50
DevicePowerClose u8() stub 1 -
DevicePowerEnumDevices u8(u32,u32,u32,ptr,ptr) stub 0 259
DevicePowerSetDeviceState u32(wstr,u32,ptr) stub 5 -
PowerCanRestoreIndividualDefaultPowerScheme u32(ptr) stub 2 -
PowerCreatePossibleSetting u32(handle,ptr,ptr,u32) stub 5 -
PowerCreateSetting u32(handle,ptr,ptr) stub 5 -
PowerDeleteScheme u32(handle,ptr) stub 5 -
PowerDuplicateScheme u32(handle,ptr,ptr) stub 5 -
PowerImportPowerScheme u32(handle,wstr,ptr) stub 5 -
PowerIsSettingRangeDefined u8(ptr,ptr) stub 0 -
PowerOpenSystemPowerKey u32(ptr,u32,bool) stub 5 -
PowerOpenUserPowerKey u32(ptr,u32,bool) stub 5 -
PowerReadACDefaultIndex u32(handle,ptr,ptr,ptr,ptr) stub 2 -
PowerReadDCDefaultIndex u32(handle,ptr,ptr,ptr,ptr) stub 2 -
PowerReadDescription u32(handle,ptr,ptr,ptr,ptr,ptr) stub 2 -
PowerReadIconResourceSpecifier u32(handle,ptr,ptr,ptr,ptr,ptr) stub 2 -
PowerReadPossibleDescription u32(handle,ptr,ptr,u32,ptr,ptr) stub 2 -
PowerReadPossibleFriendlyName u32(handle,ptr,ptr,u32,ptr,ptr) stub 2 -
PowerReadPossibleValue u32(handle,ptr,ptr,ptr,u32,ptr,ptr) stub 2 -
PowerReadSettingAttributes u32(ptr,ptr) stub 0 -
PowerReadValueIncrement u32(handle,ptr,ptr,ptr) stub 2 -
PowerReadValueMax u32(handle,ptr,ptr,ptr) stub 2 -
PowerReadValueMin u32(handle,ptr,ptr,ptr) stub 2 -
PowerReadValueUnitsSpecifier u32(handle,ptr,ptr,ptr,ptr) stub 2 -
PowerRemovePowerSetting u32(ptr,ptr) stub 5 -
PowerReplaceDefaultPowerSchemes u32() stub 5 -
PowerReportThermalEvent u32(ptr) stub 5 -
PowerRestoreDefaultPowerSchemes u32() stub 5 -
PowerRestoreIndividualDefaultPowerScheme u32(ptr) stub 5 -
PowerWriteACDefaultIndex u32(handle,ptr,ptr,ptr,u32) stub 5 -
PowerWriteDCDefaultIndex u32(handle,ptr,ptr,ptr,u32) stub 5 -
PowerWriteDescription u32(handle,ptr,ptr,ptr,ptr,u32) stub 5 -
PowerWriteFriendlyName u32(handle,ptr,ptr,ptr,ptr,u32) stub 5 -
PowerWriteIconResourceSpecifier u32(handle,ptr,ptr,ptr,ptr,u32) stub 5 -
PowerWritePossibleDescription u32(handle,ptr,ptr,u32,ptr,u32) stub 5 -
PowerWritePossibleFriendlyName u32(handle,ptr,ptr,u32,ptr,u32) stub 5 -
PowerWritePossibleValue u32(handle,ptr,ptr,u32,u32,ptr,u32) stub 5 -
PowerWriteSettingAttributes u32(ptr,ptr,u32) stub 5 -
PowerWriteValueIncrement u32(handle,ptr,ptr,u32) stub 5 -
PowerWriteValueMax u32(handle,ptr,ptr,u32) stub 5 -
PowerWriteValueMin u32(handle,ptr,ptr,u32) stub 5 -
PowerWriteValueUnitsSpecifier u32(handle,ptr,ptr,ptr,u32) stub 5 -

module sys_rest powerbase
PowerRegisterSuspendResumeNotification u32(u32,handle,ptr) partial
PowerUnregisterSuspendResumeNotification u32(ptr) stub 0 -

module sys_rest powersetting
PowerSettingRegisterNotification u32(ptr,u32,handle,ptr) partial
PowerSettingUnregisterNotification u32(ptr) stub 0 -
PowerRegisterForEffectivePowerModeNotifications i32(u32,ptr,ptr,ptr) implemented
PowerUnregisterFromEffectivePowerModeNotifications i32(ptr) stub 0 -

module sys_rest powrprof
PowerSettingAccessCheck u32(i32,ptr) stub 0 -
PowerSettingAccessCheckEx u32(i32,ptr,i32) stub 0 -
