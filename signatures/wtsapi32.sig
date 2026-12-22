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

module sys_rest wtsapi32
WTSOpenServerW handle(wstr) implemented
WTSOpenServerA = wtsapi32.WTSOpenServerW
WTSOpenServerExW = wtsapi32.WTSOpenServerW
WTSOpenServerExA = wtsapi32.WTSOpenServerW
WTSCloseServer void(handle) implemented
WTSEnumerateProcessesW bool(handle,u32,u32,ptr,ptr) partial
WTSEnumerateProcessesA bool(handle,u32,u32,ptr,ptr) partial
WTSEnumerateProcessesExW bool(handle,ptr,u32,ptr,ptr) partial
WTSEnumerateProcessesExA bool(handle,ptr,u32,ptr,ptr) partial
WTSEnumerateSessionsExW bool(handle,ptr,u32,ptr,ptr) implemented
WTSEnumerateSessionsExA bool(handle,ptr,u32,ptr,ptr) implemented
WTSFreeMemoryExW bool(i32,ptr,u32) implemented
WTSFreeMemoryExA = wtsapi32.WTSFreeMemoryExW
WTSSendMessageW bool(handle,u32,ptr,u32,ptr,u32,u32,u32,ptr,bool) partial
WTSSendMessageA bool(handle,u32,ptr,u32,ptr,u32,u32,u32,ptr,bool) partial
WTSTerminateProcess bool(handle,u32,u32) implemented
WTSIsChildSessionsEnabled bool(ptr) implemented
WTSGetChildSessionId bool(ptr) stub 0 7022
WTSEnableChildSessions bool(bool) stub 0 5
WTSRegisterSessionNotificationEx bool(handle,handle,u32) implemented
WTSUnRegisterSessionNotificationEx bool(handle,handle) implemented
WTSDisconnectSession bool(handle,u32,bool) stub 0 5
WTSLogoffSession bool(handle,u32,bool) stub 0 5
WTSShutdownSystem bool(handle,u32) stub 0 5
WTSWaitSystemEvent bool(handle,u32,ptr) stub 0 5
WTSConnectSessionW bool(u32,u32,wstr,bool) stub 0 5
WTSConnectSessionA bool(u32,u32,str,bool) stub 0 5
WTSEnumerateServersW bool(wstr,u32,u32,ptr,ptr) stub 0 1355
WTSEnumerateServersA bool(str,u32,u32,ptr,ptr) stub 0 1355
WTSQueryUserConfigW bool(wstr,wstr,i32,ptr,ptr) stub 0 5
WTSQueryUserConfigA bool(str,str,i32,ptr,ptr) stub 0 5
WTSSetUserConfigW bool(wstr,wstr,i32,wstr,u32) stub 0 5
WTSSetUserConfigA bool(str,str,i32,str,u32) stub 0 5
WTSSetSessionInformationW bool(handle,u32,i32,ptr,u32) stub 0 50 -
WTSSetSessionInformationA bool(handle,u32,i32,ptr,u32) stub 0 50 -
WTSStartRemoteControlSessionW bool(wstr,u32,u8,u16) stub 0 50
WTSStartRemoteControlSessionA bool(str,u32,u8,u16) stub 0 50
WTSStopRemoteControlSession bool(u32) stub 0 50
WTSVirtualChannelOpen handle(handle,u32,str) stub 0 1
WTSVirtualChannelOpenEx handle(u32,str,u32) stub 0 1
WTSVirtualChannelClose bool(handle) stub 0 6
WTSVirtualChannelRead bool(handle,u32,ptr,u32,ptr) stub 0 6
WTSVirtualChannelWrite bool(handle,ptr,u32,ptr) stub 0 6
WTSVirtualChannelPurgeInput bool(handle) stub 0 6
WTSVirtualChannelPurgeOutput bool(handle) stub 0 6
WTSVirtualChannelQuery bool(handle,i32,ptr,ptr) stub 0 6
WTSEnumerateListenersW bool(handle,ptr,u32,ptr,ptr) stub 0 50
WTSEnumerateListenersA bool(handle,ptr,u32,ptr,ptr) stub 0 50
WTSQueryListenerConfigW bool(handle,ptr,u32,wstr,ptr) stub 0 50
WTSQueryListenerConfigA bool(handle,ptr,u32,str,ptr) stub 0 50
WTSCreateListenerW bool(handle,ptr,u32,wstr,ptr,u32) stub 0 5
WTSCreateListenerA bool(handle,ptr,u32,str,ptr,u32) stub 0 5
WTSSetListenerSecurityW bool(handle,ptr,u32,wstr,u32,ptr) stub 0 5
WTSSetListenerSecurityA bool(handle,ptr,u32,str,u32,ptr) stub 0 5
WTSGetListenerSecurityW bool(handle,ptr,u32,wstr,u32,ptr,u32,ptr) stub 0 5
WTSGetListenerSecurityA bool(handle,ptr,u32,str,u32,ptr,u32,ptr) stub 0 5
WTSSetRenderHint i32(ptr,handle,u32,u32,ptr) stub 0x80004001 - wtshintapi
