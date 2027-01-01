# urlmon.dll: URLs as files and streams, MIME types and links. No moniker of a URL.
dll urlmon.dll 0x187E00000

module small
ObtainUserAgentString i32(u32,ptr,ptr) implemented https://learn.microsoft.com/en-us/previous-versions/windows/internet-explorer/ie-developer/platform-apis/ms775122(v=vs.85)
CoInternetSetFeatureEnabled i32(u32,u32,bool) implemented https://learn.microsoft.com/en-us/previous-versions/windows/internet-explorer/ie-developer/platform-apis/ms537168(v=vs.85)
CoInternetCreateSecurityManager i32(ptr,ptr,u32) stub 0x80004001 - https://learn.microsoft.com/en-us/previous-versions/windows/internet-explorer/ie-developer/platform-apis/ms537133(v=vs.85)

module dragdrop
CopyStgMedium i32(ptr,ptr) implemented https://learn.microsoft.com/en-us/windows/win32/api/objidl/ns-objidl-ustgmedium-r1

module urls
URLDownloadToFileW i32(ptr,wstr,wstr,u32,ptr) implemented https://learn.microsoft.com/en-us/previous-versions/windows/internet-explorer/ie-developer/platform-apis/ms775123(v=vs.85)
URLDownloadToFileA i32(ptr,str,str,u32,ptr) implemented https://learn.microsoft.com/en-us/previous-versions/windows/internet-explorer/ie-developer/platform-apis/ms775123(v=vs.85)
URLDownloadToCacheFileW i32(ptr,wstr,ptr,u32,u32,ptr) implemented https://learn.microsoft.com/en-us/previous-versions/windows/internet-explorer/ie-developer/platform-apis/ms775123(v=vs.85)
URLDownloadToCacheFileA i32(ptr,str,ptr,u32,u32,ptr) implemented https://learn.microsoft.com/en-us/previous-versions/windows/internet-explorer/ie-developer/platform-apis/ms775123(v=vs.85)
URLOpenBlockingStreamW i32(ptr,wstr,ptr,u32,ptr) implemented https://learn.microsoft.com/en-us/previous-versions/windows/internet-explorer/ie-developer/platform-apis/ms775123(v=vs.85)
URLOpenBlockingStreamA i32(ptr,str,ptr,u32,ptr) implemented https://learn.microsoft.com/en-us/previous-versions/windows/internet-explorer/ie-developer/platform-apis/ms775123(v=vs.85)
IsValidURL i32(ptr,wstr,u32) implemented https://learn.microsoft.com/en-us/previous-versions/windows/internet-explorer/ie-developer/platform-apis/ms775123(v=vs.85)
CoInternetIsFeatureEnabled i32(u32,u32) implemented https://learn.microsoft.com/en-us/previous-versions/windows/internet-explorer/ie-developer/platform-apis/ms775123(v=vs.85)
CoInternetIsFeatureEnabledForUrl i32(u32,u32,wstr,ptr) implemented https://learn.microsoft.com/en-us/previous-versions/windows/internet-explorer/ie-developer/platform-apis/ms775123(v=vs.85)
CoInternetIsFeatureZoneElevationEnabled i32(wstr,wstr,ptr,u32) implemented https://learn.microsoft.com/en-us/previous-versions/windows/internet-explorer/ie-developer/platform-apis/ms775123(v=vs.85)
CoInternetCombineUrl i32(wstr,wstr,u32,ptr,u32,ptr,u32) implemented https://learn.microsoft.com/en-us/previous-versions/windows/internet-explorer/ie-developer/platform-apis/ms775123(v=vs.85)
UrlMkSetSessionOption i32(u32,ptr,u32,u32) partial https://learn.microsoft.com/en-us/previous-versions/windows/internet-explorer/ie-developer/platform-apis/ms775123(v=vs.85)
UrlMkGetSessionOption i32(u32,ptr,u32,ptr,u32) implemented https://learn.microsoft.com/en-us/previous-versions/windows/internet-explorer/ie-developer/platform-apis/ms775123(v=vs.85)
IsAsyncMoniker i32(ptr) implemented https://learn.microsoft.com/en-us/previous-versions/windows/internet-explorer/ie-developer/platform-apis/ms775123(v=vs.85)
HlinkNavigateString i32(ptr,wstr) implemented https://learn.microsoft.com/en-us/previous-versions/windows/internet-explorer/ie-developer/platform-apis/ms775123(v=vs.85)
HlinkSimpleNavigateToString i32(wstr,wstr,wstr,ptr,ptr,ptr,u32,u32) implemented https://learn.microsoft.com/en-us/previous-versions/windows/internet-explorer/ie-developer/platform-apis/ms775123(v=vs.85)
FindMimeFromData i32(ptr,wstr,ptr,u32,wstr,u32,ptr,u32) implemented https://learn.microsoft.com/en-us/previous-versions/windows/internet-explorer/ie-developer/platform-apis/ms775123(v=vs.85)
URLOpenStreamW i32(ptr,wstr,u32,ptr) stub 0x80004001 - https://learn.microsoft.com/en-us/previous-versions/windows/internet-explorer/ie-developer/platform-apis/ms775123(v=vs.85)
URLOpenStreamA i32(ptr,str,u32,ptr) stub 0x80004001 - https://learn.microsoft.com/en-us/previous-versions/windows/internet-explorer/ie-developer/platform-apis/ms775123(v=vs.85)
URLOpenPullStreamW i32(ptr,wstr,u32,ptr) stub 0x80004001 - https://learn.microsoft.com/en-us/previous-versions/windows/internet-explorer/ie-developer/platform-apis/ms775123(v=vs.85)
URLOpenPullStreamA i32(ptr,str,u32,ptr) stub 0x80004001 - https://learn.microsoft.com/en-us/previous-versions/windows/internet-explorer/ie-developer/platform-apis/ms775123(v=vs.85)
CreateURLMoniker i32(ptr,wstr,ptr) stub 0x80004001 - https://learn.microsoft.com/en-us/previous-versions/windows/internet-explorer/ie-developer/platform-apis/ms775123(v=vs.85)
CreateURLMonikerEx i32(ptr,wstr,ptr,u32) stub 0x80004001 - https://learn.microsoft.com/en-us/previous-versions/windows/internet-explorer/ie-developer/platform-apis/ms775123(v=vs.85)
CreateAsyncBindCtx i32(u32,ptr,ptr,ptr) stub 0x80004001 - https://learn.microsoft.com/en-us/previous-versions/windows/internet-explorer/ie-developer/platform-apis/ms775123(v=vs.85)
CreateAsyncBindCtxEx i32(ptr,u32,ptr,ptr,ptr,u32) stub 0x80004001 - https://learn.microsoft.com/en-us/previous-versions/windows/internet-explorer/ie-developer/platform-apis/ms775123(v=vs.85)
RegisterBindStatusCallback i32(ptr,ptr,ptr,u32) stub 0x80004001 - https://learn.microsoft.com/en-us/previous-versions/windows/internet-explorer/ie-developer/platform-apis/ms775123(v=vs.85)
RevokeBindStatusCallback i32(ptr,ptr) stub 0x80004001 - https://learn.microsoft.com/en-us/previous-versions/windows/internet-explorer/ie-developer/platform-apis/ms775123(v=vs.85)
CoInternetGetSession i32(u32,ptr,u32) stub 0x80004001 - https://learn.microsoft.com/en-us/previous-versions/windows/internet-explorer/ie-developer/platform-apis/ms775123(v=vs.85)
CoInternetCreateZoneManager i32(ptr,ptr,u32) stub 0x80004001 - https://learn.microsoft.com/en-us/previous-versions/windows/internet-explorer/ie-developer/platform-apis/ms775123(v=vs.85)
CoInternetQueryInfo i32(wstr,u32,u32,ptr,u32,ptr,u32) stub 0x80004001 - https://learn.microsoft.com/en-us/previous-versions/windows/internet-explorer/ie-developer/platform-apis/ms775123(v=vs.85)
CoInternetCompareUrl i32(wstr,wstr,u32) stub 0x80004001 - https://learn.microsoft.com/en-us/previous-versions/windows/internet-explorer/ie-developer/platform-apis/ms775123(v=vs.85)
CoInternetParseUrl i32(wstr,u32,u32,ptr,u32,ptr,u32) stub 0x80004001 - https://learn.microsoft.com/en-us/previous-versions/windows/internet-explorer/ie-developer/platform-apis/ms775123(v=vs.85)

# The services bridge's, see bridges/services/uri.cpp. CreateUriFromMultiByteString, IUriBuilder and what else takes an IUri are absent.
CreateUri = masturi.CreateUri
CreateUriWithFragment = masturi.CreateUriWithFragment
