# wininet.dll: of Windows' internet client what needs no connection. The rest is bridges/net's.
dll wininet.dll 0x184C00000

module inet wininet
InternetCrackUrlW bool(wstr,u32,u32,ptr) partial
InternetCrackUrlA bool(str,u32,u32,ptr) partial

# The cache of URLs keeps nothing, and Windows has no Gopher any more. FTP is bridges/net's too, whose functions take the
# place of these.
module inet wininet
DeleteUrlCacheEntryW bool(wstr) stub 0 2
DeleteUrlCacheEntryA bool(str) stub 0 2
DeleteUrlCacheEntry bool(str) stub 0 2
GetUrlCacheEntryInfoW bool(wstr,ptr,ptr) stub 0 2
GetUrlCacheEntryInfoA bool(str,ptr,ptr) stub 0 2
GetUrlCacheEntryInfoExW bool(wstr,ptr,ptr,ptr,ptr,ptr,u32) stub 0 2
GetUrlCacheEntryInfoExA bool(str,ptr,ptr,ptr,ptr,ptr,u32) stub 0 2
SetUrlCacheEntryInfoW bool(wstr,ptr,u32) stub 0 2
SetUrlCacheEntryInfoA bool(str,ptr,u32) stub 0 2
SetUrlCacheEntryGroupW bool(wstr,u32,u64,ptr,u32,ptr) stub 0 2
SetUrlCacheEntryGroupA bool(str,u32,u64,ptr,u32,ptr) stub 0 2
RetrieveUrlCacheEntryFileW bool(wstr,ptr,ptr,u32) stub 0 2
RetrieveUrlCacheEntryFileA bool(str,ptr,ptr,u32) stub 0 2
RetrieveUrlCacheEntryStreamW handle(wstr,ptr,ptr,bool,u32) stub 0 2
RetrieveUrlCacheEntryStreamA handle(str,ptr,ptr,bool,u32) stub 0 2
UnlockUrlCacheEntryFileW bool(wstr,u32) stub 0 2
UnlockUrlCacheEntryFileA bool(str,u32) stub 0 2
CreateUrlCacheEntryW bool(wstr,u32,wstr,ptr,u32) stub 0 5
CreateUrlCacheEntryA bool(str,u32,str,ptr,u32) stub 0 5
CommitUrlCacheEntryW bool(wstr,wstr,u64,u64,u32,ptr,u32,wstr,wstr) stub 0 5
CommitUrlCacheEntryA bool(str,str,u64,u64,u32,ptr,u32,str,str) stub 0 5
FindFirstUrlCacheEntryW handle(wstr,ptr,ptr) stub 0 259
FindFirstUrlCacheEntryA handle(str,ptr,ptr) stub 0 259
FindFirstUrlCacheEntryExW handle(wstr,u32,u32,u64,ptr,ptr,ptr,ptr,ptr) stub 0 259
FindFirstUrlCacheEntryExA handle(str,u32,u32,u64,ptr,ptr,ptr,ptr,ptr) stub 0 259
FindNextUrlCacheEntryW bool(handle,ptr,ptr) stub 0 259
FindNextUrlCacheEntryA bool(handle,ptr,ptr) stub 0 259
FindNextUrlCacheEntryExW bool(handle,ptr,ptr,ptr,ptr,ptr) stub 0 259
FindNextUrlCacheEntryExA bool(handle,ptr,ptr,ptr,ptr,ptr) stub 0 259
GetUrlCacheConfigInfoW bool(ptr,ptr,u32) stub 0 50
GetUrlCacheConfigInfoA bool(ptr,ptr,u32) stub 0 50
SetUrlCacheConfigInfoW bool(ptr,u32) stub 0 50
SetUrlCacheConfigInfoA bool(ptr,u32) stub 0 50
GetUrlCacheGroupAttributeW bool(u64,u32,u32,ptr,ptr,ptr) stub 0 2
GetUrlCacheGroupAttributeA bool(u64,u32,u32,ptr,ptr,ptr) stub 0 2
SetUrlCacheGroupAttributeW bool(u64,u32,u32,ptr,ptr) stub 0 2
SetUrlCacheGroupAttributeA bool(u64,u32,u32,ptr,ptr) stub 0 2
FtpCommandW bool(handle,bool,u32,wstr,u64,ptr) stub 0 6
FtpCommandA bool(handle,bool,u32,str,u64,ptr) stub 0 6
FtpCreateDirectoryW bool(handle,wstr) stub 0 6
FtpCreateDirectoryA bool(handle,str) stub 0 6
FtpDeleteFileW bool(handle,wstr) stub 0 6
FtpDeleteFileA bool(handle,str) stub 0 6
FtpRemoveDirectoryW bool(handle,wstr) stub 0 6
FtpRemoveDirectoryA bool(handle,str) stub 0 6
FtpSetCurrentDirectoryW bool(handle,wstr) stub 0 6
FtpSetCurrentDirectoryA bool(handle,str) stub 0 6
FtpFindFirstFileW handle(handle,wstr,ptr,u32,u64) stub 0 6
FtpFindFirstFileA handle(handle,str,ptr,u32,u64) stub 0 6
FtpGetCurrentDirectoryW bool(handle,ptr,ptr) stub 0 6
FtpGetCurrentDirectoryA bool(handle,ptr,ptr) stub 0 6
FtpGetFileW bool(handle,wstr,wstr,bool,u32,u32,u64) stub 0 6
FtpGetFileA bool(handle,str,str,bool,u32,u32,u64) stub 0 6
FtpOpenFileW handle(handle,wstr,u32,u32,u64) stub 0 6
FtpOpenFileA handle(handle,str,u32,u32,u64) stub 0 6
FtpPutFileW bool(handle,wstr,wstr,u32,u64) stub 0 6
FtpPutFileA bool(handle,str,str,u32,u64) stub 0 6
FtpRenameFileW bool(handle,wstr,wstr) stub 0 6
FtpRenameFileA bool(handle,str,str) stub 0 6
FtpGetFileEx bool(handle,str,wstr,bool,u32,u32,u64) stub 0 6
FtpPutFileEx bool(handle,wstr,str,u32,u64) stub 0 6
GopherCreateLocatorW bool(wstr,u16,wstr,wstr,u32,ptr,ptr) stub 0 120
GopherCreateLocatorA bool(str,u16,str,str,u32,ptr,ptr) stub 0 120
GopherFindFirstFileW handle(handle,wstr,wstr,ptr,u32,u64) stub 0 120
GopherFindFirstFileA handle(handle,str,str,ptr,u32,u64) stub 0 120
GopherGetAttributeW bool(handle,wstr,wstr,ptr,u32,ptr,ptr,u64) stub 0 120
GopherGetAttributeA bool(handle,str,str,ptr,u32,ptr,ptr,u64) stub 0 120
GopherGetLocatorTypeW bool(wstr,ptr) stub 0 120
GopherGetLocatorTypeA bool(str,ptr) stub 0 120
GopherOpenFileW handle(handle,wstr,wstr,u32,u64) stub 0 120
GopherOpenFileA handle(handle,str,str,u32,u64) stub 0 120
InternetFindNextFileW bool(handle,ptr) stub 0 6
InternetFindNextFileA bool(handle,ptr) stub 0 6
InternetWriteFileExW bool(handle,ptr,u32,u64) stub 0 6
InternetWriteFileExA bool(handle,ptr,u32,u64) stub 0 6
InternetConfirmZoneCrossingW u32(handle,wstr,wstr,bool) stub 0 -
InternetConfirmZoneCrossingA u32(handle,str,str,bool) stub 0 -
InternetGoOnlineW bool(wstr,handle,u32) stub 1 -
InternetGoOnlineA bool(str,handle,u32) stub 1 -
InternetDialW u32(handle,wstr,u32,ptr,u32) stub 668 -
InternetDialA u32(handle,str,u32,ptr,u32) stub 668 -
InternetSetDialStateW bool(wstr,u32,u32) stub 0 50
InternetSetDialStateA bool(str,u32,u32) stub 0 50
InternetGetPerSiteCookieDecisionW bool(wstr,ptr) stub 0 1168
InternetGetPerSiteCookieDecisionA bool(str,ptr) stub 0 1168
InternetSetPerSiteCookieDecisionW bool(wstr,u32) stub 0 50
InternetSetPerSiteCookieDecisionA bool(str,u32) stub 0 50
InternetEnumPerSiteCookieDecisionW bool(ptr,ptr,ptr,u32) stub 0 259
InternetEnumPerSiteCookieDecisionA bool(ptr,ptr,ptr,u32) stub 0 259
HttpWebSocketCompleteUpgrade handle(handle,u64) stub 0 50
HttpWebSocketClose bool(handle,u16,ptr,u32) stub 0 6
HttpWebSocketQueryCloseStatus bool(handle,ptr,ptr,u32,ptr) stub 0 6
HttpWebSocketReceive bool(handle,ptr,u32,ptr,ptr) stub 0 6
HttpWebSocketSend bool(handle,i32,ptr,u32) stub 0 6
HttpWebSocketShutdown bool(handle,u16,ptr,u32) stub 0 6
HttpIsHostHstsEnabled u32(wstr,ptr) stub 50 -
DeleteUrlCacheContainerW bool(wstr,u32) stub 0 2 winineti
DeleteUrlCacheContainerA bool(str,u32) stub 0 2 winineti
ReadUrlCacheEntryStreamEx bool(handle,u64,ptr,ptr) stub 0 6
IsHostInProxyBypassList bool(i32,str,u32) stub 0 -
