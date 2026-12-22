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
