# MDMRegistration.dll: no company manages this Windows.
dll mdmregistration.dll 0x191200000

module lockdown mdmregistration
IsDeviceRegisteredWithManagement i32(ptr,u32,ptr) implemented
IsManagementRegistrationAllowed i32(ptr) implemented
