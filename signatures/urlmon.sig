# urlmon.dll: what needs no COM object.
dll urlmon.dll 0x187E00000

module small
ObtainUserAgentString i32(u32,ptr,ptr) implemented https://learn.microsoft.com/en-us/previous-versions/windows/internet-explorer/ie-developer/platform-apis/ms775122(v=vs.85)
CoInternetSetFeatureEnabled i32(u32,u32,bool) implemented https://learn.microsoft.com/en-us/previous-versions/windows/internet-explorer/ie-developer/platform-apis/ms537168(v=vs.85)
CoInternetCreateSecurityManager i32(ptr,ptr,u32) stub 0x80004001 - https://learn.microsoft.com/en-us/previous-versions/windows/internet-explorer/ie-developer/platform-apis/ms537133(v=vs.85)
