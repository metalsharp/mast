# wldp.dll: Windows' lockdown policy, which restricts what scripts may do. There is none here, as on an ordinary computer.
dll wldp.dll 0x18D600000

module lockdown wldp
WldpGetLockdownPolicy i32(ptr,ptr,u32) implemented
WldpIsClassInApprovedList i32(ptr,ptr,ptr,u32) implemented
WldpIsDynamicCodePolicyEnabled i32(ptr) implemented
WldpSetDynamicCodeTrust i32(handle) implemented
WldpQueryDynamicCodeTrust i32(handle,ptr,u32) implemented
WldpQueryWindowsLockdownMode i32(ptr) implemented
WldpQueryWindowsLockdownRestriction i32(ptr) implemented
WldpSetWindowsLockdownRestriction i32(u32) partial
WldpCanExecuteFile i32(ptr,u32,handle,wstr,ptr) implemented
WldpCanExecuteBuffer i32(ptr,u32,ptr,u32,wstr,ptr) implemented
WldpCanExecuteStream i32(ptr,u32,ptr,wstr,ptr) implemented
WldpGetApplicationSettingBoolean i32(wstr,wstr,ptr) implemented
