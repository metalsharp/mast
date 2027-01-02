# shlwapi.dll: paths and strings as Windows programs take them apart, its printf and registry shortcuts; see
# runtime/src/shlwapi.rt.
dll shlwapi.dll 0x184200000

module shlwapi shlwapi
PathFindFileNameW ptr(ptr) implemented
PathFindFileNameA ptr(ptr) implemented
PathFindExtensionW ptr(ptr) implemented
PathFindExtensionA ptr(ptr) implemented
PathRemoveFileSpecW i32(ptr) implemented
PathRemoveFileSpecA i32(ptr) implemented
PathRemoveExtensionW void(ptr) implemented
PathRemoveExtensionA void(ptr) implemented
PathRenameExtensionW i32(ptr,ptr) implemented
PathRenameExtensionA i32(ptr,ptr) implemented
PathAddExtensionW i32(ptr,ptr) implemented
PathAddExtensionA i32(ptr,ptr) implemented
PathAddBackslashW ptr(ptr) implemented
PathAddBackslashA ptr(ptr) implemented
PathRemoveBackslashW ptr(ptr) implemented
PathRemoveBackslashA ptr(ptr) implemented
PathCanonicalizeW i32(ptr,ptr) implemented
PathCanonicalizeA i32(ptr,ptr) implemented
PathCombineW ptr(ptr,ptr,ptr) implemented
PathCombineA ptr(ptr,ptr,ptr) implemented
PathAppendW i32(ptr,ptr) implemented
PathAppendA i32(ptr,ptr) implemented
PathStripPathW void(ptr) implemented
PathStripPathA void(ptr) implemented
PathStripToRootW i32(ptr) implemented
PathStripToRootA i32(ptr) implemented
PathIsRelativeW i32(ptr) implemented
PathIsRelativeA i32(ptr) implemented
PathIsRootW i32(ptr) implemented
PathIsRootA i32(ptr) implemented
PathIsUNCW i32(ptr) implemented
PathIsUNCA i32(ptr) implemented
PathGetDriveNumberW i32(ptr) implemented
PathGetDriveNumberA i32(ptr) implemented
PathIsNetworkPathW i32(ptr) partial
PathIsNetworkPathA i32(ptr) partial
PathIsFileSpecW i32(ptr) implemented
PathIsFileSpecA i32(ptr) implemented
PathIsURLW i32(ptr) implemented
PathIsURLA i32(ptr) implemented
PathFileExistsW i32(ptr) implemented
PathFileExistsA i32(ptr) implemented
PathIsDirectoryW u32(ptr) implemented
PathIsDirectoryA u32(ptr) implemented
PathIsDirectoryEmptyW i32(ptr) implemented
PathQuoteSpacesW i32(ptr) implemented
PathQuoteSpacesA i32(ptr) implemented
PathUnquoteSpacesW i32(ptr) implemented
PathUnquoteSpacesA i32(ptr) implemented
PathGetArgsW ptr(ptr) implemented
PathGetArgsA ptr(ptr) implemented
PathRemoveArgsW void(ptr) implemented
PathRemoveArgsA void(ptr) implemented
PathRemoveBlanksW void(ptr) implemented
PathRemoveBlanksA void(ptr) implemented
PathFindNextComponentW ptr(ptr) implemented
PathFindNextComponentA ptr(ptr) implemented
PathSkipRootW ptr(ptr) implemented
PathSkipRootA ptr(ptr) implemented
PathMatchSpecW i32(ptr,ptr) implemented
PathMatchSpecA i32(ptr,ptr) implemented
PathCompactPathExW i32(ptr,ptr,ptr,ptr) implemented
PathCompactPathExA i32(ptr,ptr,ptr,ptr) implemented
StrChrW ptr(ptr,ptr) implemented
StrChrA ptr(ptr,ptr) implemented
StrChrIW ptr(ptr,ptr) implemented
StrChrIA ptr(ptr,ptr) implemented
StrRChrW ptr(ptr,ptr,ptr) implemented
StrRChrA ptr(ptr,ptr,ptr) implemented
StrRChrIW ptr(ptr,ptr,ptr) implemented
StrStrW ptr(ptr,ptr) implemented
StrStrA ptr(ptr,ptr) implemented
StrStrIW ptr(ptr,ptr) implemented
StrStrIA ptr(ptr,ptr) implemented
StrCmpW i32(ptr,ptr) implemented
StrCmpIW i32(ptr,ptr) implemented
StrCmpNW i32(ptr,ptr,ptr) implemented
StrCmpNIW i32(ptr,ptr,ptr) implemented
StrCmpNA i32(ptr,ptr,ptr) implemented
StrCmpNIA i32(ptr,ptr,ptr) implemented
StrCmpLogicalW i32(ptr,ptr) implemented
StrCpyW ptr(ptr,ptr) implemented
StrCpyNW ptr(ptr,ptr,ptr) implemented
StrCatW ptr(ptr,ptr) implemented
StrCatBuffW ptr(ptr,ptr,ptr) implemented
StrCatBuffA ptr(ptr,ptr,ptr) implemented
StrNCatW ptr(ptr,ptr,ptr) implemented
StrDupW ptr(ptr) implemented
StrDupA ptr(ptr) implemented
SHStrDupW i32(ptr,ptr) implemented
SHStrDupA i32(ptr,ptr) implemented
StrToIntW i32(ptr) implemented
StrToIntA i32(ptr) implemented
StrToIntExW i32(ptr,ptr,ptr) implemented
StrToIntExA i32(ptr,ptr,ptr) implemented
StrToInt64ExW i32(ptr,ptr,ptr) implemented
StrTrimW i32(ptr,ptr) implemented
StrTrimA i32(ptr,ptr) implemented
StrPBrkW ptr(ptr,ptr) implemented
StrSpnW i32(ptr,ptr) implemented
StrCSpnW i32(ptr,ptr) implemented
StrFormatByteSizeW ptr(ptr,ptr,ptr) implemented
StrFormatByteSize64A ptr(ptr,ptr,ptr) implemented
StrFormatByteSizeA ptr(ptr,ptr,ptr) implemented
StrFormatKBSizeW ptr(ptr,ptr,ptr) implemented
StrFormatKBSizeA ptr(ptr,ptr,ptr) implemented
wvnsprintfW i32(ptr,ptr,ptr,ptr) implemented
wvnsprintfA i32(ptr,ptr,ptr,ptr) implemented
wnsprintfW i32(ptr,ptr,ptr) implemented
wnsprintfA i32(ptr,ptr,ptr) implemented
SHGetValueW i32(ptr,ptr,ptr,ptr,ptr,ptr) implemented
SHGetValueA i32(ptr,ptr,ptr,ptr,ptr,ptr) implemented
SHRegGetValueW i32(ptr,ptr,ptr,ptr,ptr,ptr,ptr) implemented
SHSetValueW i32(ptr,ptr,ptr,ptr,ptr,ptr) implemented
SHDeleteKeyW i32(ptr,ptr) implemented
SHDeleteKeyA i32(ptr,ptr) implemented
SHDeleteValueW i32(ptr,ptr,ptr) implemented
SHAutoComplete i32(ptr,ptr) partial
IsOS i32(ptr) @437 implemented
ColorRGBToHLS void(ptr,ptr,ptr,ptr) implemented
ColorHLSToRGB u32(ptr,ptr,ptr) implemented
ColorAdjustLuma u32(ptr,ptr,ptr) implemented

module shell_more shlwapi
QISearch i32(ptr,ptr,ptr,ptr) @219 implemented
IUnknown_QueryService i32(ptr,ptr,ptr,ptr) @176 implemented
PathGetCharTypeW u32(u16) implemented
PathGetCharTypeA u32(u8) implemented
UrlEscapeW i32(wstr,ptr,ptr,u32) implemented
UrlEscapeA i32(str,ptr,ptr,u32) implemented
UrlUnescapeW i32(wstr,ptr,ptr,u32) implemented
UrlUnescapeA i32(str,ptr,ptr,u32) implemented

module shell_com shlwapi
SHCreateMemStream ptr(ptr,u32) @12 implemented
SHCreateStreamOnFileW i32(wstr,u32,ptr) implemented
SHCreateStreamOnFileA i32(str,u32,ptr) implemented
SHCreateStreamOnFileEx i32(wstr,u32,u32,bool,ptr,ptr) implemented

module shl_urls shlwapi
UrlCanonicalizeW i32(wstr,ptr,ptr,u32) implemented
UrlCanonicalizeA i32(str,ptr,ptr,u32) implemented
UrlCombineW i32(wstr,wstr,ptr,ptr,u32) implemented
UrlCombineA i32(str,str,ptr,ptr,u32) implemented
UrlCompareW i32(wstr,wstr,bool) implemented
UrlCompareA i32(str,str,bool) implemented
UrlGetPartW i32(wstr,ptr,ptr,u32,u32) implemented
UrlGetPartA i32(str,ptr,ptr,u32,u32) implemented
UrlGetLocationW ptr(wstr) implemented
UrlGetLocationA ptr(str) implemented
UrlIsW bool(wstr,u32) implemented
UrlIsA bool(str,u32) implemented
UrlIsOpaqueW bool(wstr) implemented
UrlIsOpaqueA bool(str) implemented
UrlIsNoHistoryW bool(wstr) implemented
UrlIsNoHistoryA bool(str) implemented
HashData i32(ptr,u32,ptr,u32) partial
UrlHashW i32(wstr,ptr,u32) partial
UrlHashA i32(str,ptr,u32) partial
UrlApplySchemeW i32(wstr,ptr,ptr,u32) implemented
UrlApplySchemeA i32(str,ptr,ptr,u32) implemented
UrlFixupW i32(wstr,ptr,u32) partial
UrlCreateFromPathW i32(wstr,ptr,ptr,u32) implemented
UrlCreateFromPathA i32(str,ptr,ptr,u32) implemented
PathCreateFromUrlW i32(wstr,ptr,ptr,u32) implemented
PathCreateFromUrlA i32(str,ptr,ptr,u32) implemented
PathCreateFromUrlAlloc i32(wstr,ptr,u32) implemented
ParseURLW i32(wstr,ptr) @2 implemented
ParseURLA i32(str,ptr) @1 implemented

module shl_more shlwapi
StrSpnA i32(ptr,ptr) implemented
StrCSpnA i32(ptr,ptr) implemented
StrCSpnIW i32(ptr,ptr) implemented
StrCSpnIA i32(ptr,ptr) implemented
StrPBrkA ptr(ptr,ptr) implemented
StrRChrIA ptr(ptr,ptr,u16) implemented
StrRStrIW ptr(ptr,ptr,ptr) implemented
StrRStrIA ptr(ptr,ptr,ptr) implemented
StrNCatA ptr(ptr,ptr,i32) implemented
StrToInt64ExA bool(str,u32,ptr) implemented
StrChrNW ptr(ptr,u16,u32) implemented
StrChrNIW ptr(ptr,u16,u32) implemented
StrStrNW ptr(ptr,ptr,u32) implemented
StrStrNIW ptr(ptr,ptr,u32) implemented
StrCmpCW i32(ptr,ptr) @156 implemented
StrCmpCA i32(ptr,ptr) @155 implemented
StrCmpICW i32(ptr,ptr) @158 implemented
StrCmpICA i32(ptr,ptr) @157 implemented
StrCmpNCW i32(ptr,ptr,i32) @152 implemented
StrCmpNCA i32(ptr,ptr,i32) @151 implemented
StrCmpNICW i32(ptr,ptr,i32) @154 implemented
StrCmpNICA i32(ptr,ptr,i32) @153 implemented
StrIsIntlEqualW bool(bool,ptr,ptr,i32) implemented
StrIsIntlEqualA bool(bool,ptr,ptr,i32) implemented
IntlStrEqWorkerW = shlwapi.StrIsIntlEqualW
IntlStrEqWorkerA = shlwapi.StrIsIntlEqualA
ChrCmpIW bool(u16,u16) implemented
ChrCmpIA bool(u16,u16) implemented
IsCharSpaceW bool(u16) implemented
IsCharSpaceA bool(u8) implemented
StrCatChainW u32(ptr,u32,u32,wstr) implemented
StrFormatByteSizeEx i32(u64,u32,ptr,u32) partial
StrFromTimeIntervalW i32(ptr,u32,u32,i32) implemented
StrFromTimeIntervalA i32(ptr,u32,u32,i32) implemented
StrRetToBufW i32(ptr,ptr,ptr,u32) implemented
StrRetToBufA i32(ptr,ptr,ptr,u32) implemented
StrRetToStrW i32(ptr,ptr,ptr) implemented
StrRetToStrA i32(ptr,ptr,ptr) implemented
StrRetToBSTR i32(ptr,ptr,ptr) implemented
SHAnsiToUnicode i32(str,ptr,i32) implemented
SHUnicodeToUnicode i32(wstr,ptr,i32) implemented
SHUnicodeToAnsi i32(wstr,ptr,i32) implemented
SHAnsiToAnsi i32(str,ptr,i32) implemented
PathBuildRootW ptr(ptr,i32) implemented
PathBuildRootA ptr(ptr,i32) implemented
PathCommonPrefixW i32(wstr,wstr,ptr) implemented
PathCommonPrefixA i32(str,str,ptr) implemented
PathIsPrefixW bool(wstr,wstr) implemented
PathIsPrefixA bool(str,str) implemented
PathIsSameRootW bool(wstr,wstr) implemented
PathIsSameRootA bool(str,str) implemented
PathIsUNCServerW bool(wstr) implemented
PathIsUNCServerA bool(str) implemented
PathIsUNCServerShareW bool(wstr) implemented
PathIsUNCServerShareA bool(str) implemented
PathIsLFNFileSpecW bool(wstr) implemented
PathIsLFNFileSpecA bool(str) implemented
PathIsSystemFolderW bool(wstr,u32) implemented
PathIsSystemFolderA bool(str,u32) implemented
PathMakeSystemFolderW bool(wstr) implemented
PathMakeSystemFolderA bool(str) implemented
PathUnmakeSystemFolderW bool(wstr) implemented
PathUnmakeSystemFolderA bool(str) implemented
PathIsContentTypeW bool(wstr,wstr) implemented
PathIsContentTypeA bool(str,str) implemented
PathIsDirectoryEmptyA bool(str) implemented
PathFileExistsAndAttributesW bool(wstr,ptr) implemented -
PathFileExistsAndAttributesA bool(str,ptr) implemented -
PathFindOnPathW bool(ptr,ptr) implemented
PathFindOnPathA bool(ptr,ptr) implemented
PathFindSuffixArrayW ptr(wstr,ptr,i32) implemented
PathFindSuffixArrayA ptr(str,ptr,i32) implemented
PathMakePrettyW bool(ptr) implemented
PathMakePrettyA bool(ptr) implemented
PathParseIconLocationW i32(ptr) implemented
PathParseIconLocationA i32(ptr) implemented
PathRelativePathToW bool(ptr,wstr,u32,wstr,u32) implemented
PathRelativePathToA bool(ptr,str,u32,str,u32) implemented
PathSearchAndQualifyW bool(wstr,ptr,u32) implemented
PathSearchAndQualifyA bool(str,ptr,u32) implemented
PathUnExpandEnvStringsW bool(wstr,ptr,u32) implemented
PathUnExpandEnvStringsA bool(str,ptr,u32) implemented
PathUndecorateW void(ptr) implemented
PathUndecorateA void(ptr) implemented
PathMatchSpecExW i32(wstr,wstr,u32) implemented
PathMatchSpecExA i32(str,str,u32) implemented
PathCompactPathW bool(handle,ptr,u32) implemented
PathCompactPathA bool(handle,ptr,u32) implemented
PathSetDlgItemPathW void(handle,i32,wstr) implemented
PathSetDlgItemPathA void(handle,i32,str) implemented
SHSetValueA i32(handle,str,str,u32,ptr,u32) implemented
SHDeleteValueA i32(handle,str,str) implemented
SHRegGetValueA i32(handle,str,str,u32,ptr,ptr,ptr) implemented
SHDeleteEmptyKeyW i32(handle,wstr) implemented
SHDeleteEmptyKeyA i32(handle,str) implemented
SHEnumKeyExW i32(handle,u32,ptr,ptr) implemented
SHEnumKeyExA i32(handle,u32,ptr,ptr) implemented
SHEnumValueW i32(handle,u32,ptr,ptr,ptr,ptr,ptr) implemented
SHEnumValueA i32(handle,u32,ptr,ptr,ptr,ptr,ptr) implemented
SHQueryInfoKeyW i32(handle,ptr,ptr,ptr,ptr) implemented
SHQueryInfoKeyA i32(handle,ptr,ptr,ptr,ptr) implemented
SHQueryValueExW i32(handle,wstr,ptr,ptr,ptr,ptr) implemented
SHQueryValueExA i32(handle,str,ptr,ptr,ptr,ptr) implemented
SHCopyKeyW i32(handle,wstr,handle,u32) implemented
SHCopyKeyA i32(handle,str,handle,u32) implemented
SHRegGetPathW i32(handle,wstr,wstr,ptr,u32) implemented
SHRegGetPathA i32(handle,str,str,ptr,u32) implemented
SHRegSetPathW i32(handle,wstr,wstr,wstr,u32) implemented
SHRegSetPathA i32(handle,str,str,str,u32) implemented
SHRegDuplicateHKey handle(handle) implemented
SHRegGetIntW i32(handle,wstr,i32) implemented
SHRegOpenUSKeyW i32(wstr,u32,ptr,ptr,bool) partial
SHRegOpenUSKeyA i32(str,u32,ptr,ptr,bool) partial
SHRegCreateUSKeyW i32(wstr,u32,ptr,ptr,u32) partial
SHRegCreateUSKeyA i32(str,u32,ptr,ptr,u32) partial
SHRegCloseUSKey i32(ptr) implemented
SHRegQueryUSValueW i32(ptr,wstr,ptr,ptr,ptr,bool,ptr,u32) implemented
SHRegQueryUSValueA i32(ptr,str,ptr,ptr,ptr,bool,ptr,u32) implemented
SHRegGetUSValueW i32(wstr,wstr,ptr,ptr,ptr,bool,ptr,u32) implemented
SHRegGetUSValueA i32(str,str,ptr,ptr,ptr,bool,ptr,u32) implemented
SHRegGetBoolUSValueW bool(wstr,wstr,bool,bool) implemented
SHRegGetBoolUSValueA bool(str,str,bool,bool) implemented
SHRegWriteUSValueW i32(ptr,wstr,u32,ptr,u32,u32) implemented
SHRegWriteUSValueA i32(ptr,str,u32,ptr,u32,u32) implemented
SHRegSetUSValueW i32(wstr,wstr,u32,ptr,u32,u32) implemented
SHRegSetUSValueA i32(str,str,u32,ptr,u32,u32) implemented
SHRegDeleteUSValueW i32(ptr,wstr,u32) implemented
SHRegDeleteUSValueA i32(ptr,str,u32) implemented
SHRegDeleteEmptyUSKeyW i32(ptr,wstr,u32) implemented
SHRegDeleteEmptyUSKeyA i32(ptr,str,u32) implemented
SHRegEnumUSKeyW i32(ptr,u32,ptr,ptr,u32) partial
SHRegEnumUSKeyA i32(ptr,u32,ptr,ptr,u32) partial
SHRegEnumUSValueW i32(ptr,u32,ptr,ptr,ptr,ptr,ptr,u32) partial
SHRegEnumUSValueA i32(ptr,u32,ptr,ptr,ptr,ptr,ptr,u32) partial
SHRegQueryInfoUSKeyW i32(ptr,ptr,ptr,ptr,ptr,u32) partial
SHRegQueryInfoUSKeyA i32(ptr,ptr,ptr,ptr,ptr,u32) partial
AssocGetPerceivedType i32(wstr,ptr,ptr,ptr) partial
AssocIsDangerous bool(wstr) implemented
GetAcceptLanguagesW i32(ptr,ptr) @15 implemented
GetAcceptLanguagesA i32(ptr,ptr) @14 implemented
SHLoadIndirectString i32(wstr,ptr,u32,ptr) @487 partial
SHStripMneumonicW u16(ptr) implemented -
SHStripMneumonicA u16(ptr) implemented -
DllGetVersion i32(ptr) implemented shlwapi
AssocQueryStringByKeyW i32(u32,u32,handle,wstr,ptr,ptr) stub 0x80070483 -
AssocQueryStringByKeyA i32(u32,u32,handle,str,ptr,ptr) stub 0x80070483 -
IsInternetESCEnabled bool() stub 0 -
SHIsLowMemoryMachine bool(u32) stub 0 -
SHSkipJunction bool(ptr,ptr) stub 0 -
SHGetViewStatePropertyBag i32(ptr,wstr,u32,ptr,ptr) stub 0x80004001 -
SHRegisterValidateTemplate i32(wstr,bool) stub 0x80004001 - -
SHPinDllOfCLSID i32(ptr) stub 0x80004001 - -

module shl_com shlwapi
IStream_Read i32(ptr,ptr,u32) implemented
IStream_Write i32(ptr,ptr,u32) implemented
IStream_Reset i32(ptr) implemented
IStream_Size i32(ptr,ptr) implemented
IStream_Copy i32(ptr,ptr,u32) implemented
IStream_ReadStr i32(ptr,ptr) implemented
IStream_WriteStr i32(ptr,wstr) implemented
IStream_ReadPidl i32(ptr,ptr) implemented
IStream_WritePidl i32(ptr,ptr) implemented
SHOpenRegStreamW ptr(handle,wstr,wstr,u32) partial
SHOpenRegStreamA ptr(handle,str,str,u32) partial
SHOpenRegStream2W ptr(handle,wstr,wstr,u32) partial
SHOpenRegStream2A ptr(handle,str,str,u32) partial
IUnknown_AtomicRelease void(ptr) implemented
IUnknown_Set void(ptr,ptr) implemented
IUnknown_SetSite i32(ptr,ptr) implemented
IUnknown_GetSite i32(ptr,ptr,ptr) implemented
IUnknown_GetWindow i32(ptr,ptr) implemented
ConnectToConnectionPoint i32(ptr,ptr,bool,ptr,ptr,ptr) implemented
GUIDFromStringW bool(wstr,ptr) implemented -
SHStringFromGUIDW i32(ptr,ptr,i32) implemented -
SHSetThreadRef i32(ptr) implemented
SHGetThreadRef i32(ptr) implemented
SHReleaseThreadRef i32() implemented
SHCreateThread bool(ptr,ptr,u32,ptr) partial
SHCreateThreadWithHandle bool(ptr,ptr,u32,ptr,ptr) partial
SHQueueUserWorkItem bool(ptr,ptr,i32,u64,ptr,str,u32) partial -
SHAllocShared handle(ptr,u32,u32) partial
SHLockShared ptr(handle,u32) partial
SHUnlockShared bool(ptr) partial
SHFreeShared bool(handle,u32) partial
ShellMessageBoxW i32(handle,handle,ptr,ptr,u32) implemented
ShellMessageBoxA i32(handle,handle,ptr,ptr,u32) implemented
SHMessageBoxCheckW i32(handle,wstr,wstr,u32,i32,wstr) partial
SHMessageBoxCheckA i32(handle,str,str,u32,i32,str) partial
SHIsChildOrSelf i32(handle,handle) implemented -
SHSetWindowBits i32(handle,i32,u32,u32) implemented -
SHCreateShellPalette handle(handle) implemented
SHGetInverseCMAP i32(ptr,u32) partial
SHFormatDateTimeW i32(ptr,ptr,ptr,u32) partial
SHFormatDateTimeA i32(ptr,ptr,ptr,u32) partial

module odds shlwapi
SHRegGetValueFromHKCUHKLM i32(wstr,wstr,i32,ptr,ptr,ptr) implemented
SHRegGetBoolValueFromHKCUHKLM bool(wstr,wstr,bool) implemented https://learn.microsoft.com/en-us/windows/win32/shell/shreggetboolvaluefromhkcuhklm
SHSendMessageBroadcastW i64(u32,u64,i64) implemented https://learn.microsoft.com/en-us/windows/win32/shell/shsendmessagebroadcastw
AssocCreate i32(ptr,ptr,ptr) stub 0x80004001 -

module assoc shlwapi
AssocQueryStringW i32(u32,u32,wstr,wstr,ptr,ptr) implemented
AssocQueryStringA i32(u32,u32,str,str,ptr,ptr) implemented
AssocQueryKeyW i32(u32,u32,wstr,wstr,ptr) implemented
AssocQueryKeyA i32(u32,u32,str,str,ptr) implemented
