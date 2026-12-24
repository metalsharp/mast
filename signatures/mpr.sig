# mpr.dll: Windows networking's shares and connections. A Mac under Mast has no Windows network, so each says so.
dll mpr.dll 0x185200000

module inet winnetwk
WNetOpenEnumW u32(u32,u32,u32,ptr,ptr) implemented
WNetEnumResourceW u32(handle,ptr,ptr,ptr) implemented
WNetCloseEnum u32(handle) implemented
WNetAddConnection2W u32(ptr,wstr,wstr,u32) implemented
WNetCancelConnection2W u32(wstr,u32,bool) implemented
WNetGetConnectionW u32(wstr,ptr,ptr) implemented
WNetGetResourceParentW u32(ptr,ptr,ptr) implemented
WNetGetResourceInformationW u32(ptr,ptr,ptr,ptr) implemented

module shell_more winnetwk
WNetGetUniversalNameW u32(wstr,u32,ptr,ptr) implemented
WNetGetUniversalNameA u32(str,u32,ptr,ptr) implemented

module inet winnetwk
WNetOpenEnumA u32(u32,u32,u32,ptr,ptr) stub 1222 -
WNetEnumResourceA u32(handle,ptr,ptr,ptr) stub 1222 -
WNetAddConnectionW u32(wstr,wstr,wstr) stub 1222 -
WNetAddConnectionA u32(str,str,str) stub 1222 -
WNetAddConnection2A u32(ptr,str,str,u32) stub 1222 -
WNetAddConnection3W u32(handle,ptr,wstr,wstr,u32) stub 1222 -
WNetAddConnection3A u32(handle,ptr,str,str,u32) stub 1222 -
WNetAddConnection4W u32(handle,ptr,ptr,u32,u32,ptr,u32) stub 1222 -
WNetAddConnection4A u32(handle,ptr,ptr,u32,u32,ptr,u32) stub 1222 -
WNetUseConnectionW u32(handle,ptr,wstr,wstr,u32,ptr,ptr,ptr) stub 1222 -
WNetUseConnectionA u32(handle,ptr,str,str,u32,ptr,ptr,ptr) stub 1222 -
WNetConnectionDialog1W u32(ptr) stub 1222 -
WNetConnectionDialog1A u32(ptr) stub 1222 -
WNetDisconnectDialog1W u32(ptr) stub 1222 -
WNetDisconnectDialog1A u32(ptr) stub 1222 -
WNetGetNetworkInformationW u32(wstr,ptr) stub 1222 -
WNetGetNetworkInformationA u32(str,ptr) stub 1222 -
WNetGetProviderNameW u32(u32,ptr,ptr) stub 1222 -
WNetGetProviderNameA u32(u32,ptr,ptr) stub 1222 -
WNetGetResourceInformationA u32(ptr,ptr,ptr,ptr) stub 1222 -
WNetGetResourceParentA u32(ptr,ptr,ptr) stub 1222 -
WNetGetUserW u32(wstr,ptr,ptr) stub 1222 -
WNetGetUserA u32(str,ptr,ptr) stub 1222 -
MultinetGetConnectionPerformanceW u32(ptr,ptr) stub 1222 -
MultinetGetConnectionPerformanceA u32(ptr,ptr) stub 1222 -
WNetSetLastErrorW void(u32,wstr,wstr) stub 0 -
WNetSetLastErrorA void(u32,str,str) stub 0 -
WNetRestoreConnectionW u32(handle,wstr) stub 1222 -
WNetRestoreConnectionA u32(handle,str) stub 1222 -
WNetCancelConnectionW u32(wstr,bool) stub 2250 -
WNetCancelConnectionA u32(str,bool) stub 2250 -
WNetCancelConnection2A u32(str,u32,bool) stub 2250 -
WNetGetConnectionA u32(str,ptr,ptr) stub 2250 -
WNetGetLastErrorW u32(ptr,ptr,u32,ptr,u32) stub 0 -
WNetGetLastErrorA u32(ptr,ptr,u32,ptr,u32) stub 0 -
WNetConnectionDialog u32(handle,u32) stub 1222 -
WNetDisconnectDialog u32(handle,u32) stub 1222 -
