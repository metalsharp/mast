// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// What wininet.dll has and Mast doesn't do: a cache, where nothing is, FTP and Gopher, modems, and decisions about
// cookies and zones. Each function fails with the error that Microsoft documents for it, or does the nothing that is
// asked.
#include "handles.hpp"

namespace net {
namespace {

using ptr = const void *;
BOOL nothing(DWORD e) { return fail(e); }

// The cache.
BOOL GetUrlCacheEntryInfo(ptr, void *, DWORD *) { return nothing(FILE_NOT_FOUND); }
BOOL GetUrlCacheEntryInfoEx(ptr, void *, DWORD *, void *, DWORD *, void *, DWORD) { return nothing(FILE_NOT_FOUND); }
BOOL SetUrlCacheEntryInfo(ptr, void *, DWORD) { return nothing(FILE_NOT_FOUND); }
HANDLE FindFirstUrlCacheEntry(ptr, void *, DWORD *) { nothing(NO_MORE_ITEMS); return 0; }
HANDLE FindFirstUrlCacheEntryEx(ptr, DWORD, DWORD, int64_t, void *, DWORD *, void *, DWORD *, void *) { nothing(NO_MORE_ITEMS); return 0; }
BOOL FindNextUrlCacheEntry(HANDLE, void *, DWORD *) { return nothing(BAD_HANDLE); }
BOOL FindNextUrlCacheEntryEx(HANDLE, void *, DWORD *, void *, DWORD *, void *) { return nothing(BAD_HANDLE); }
BOOL FindCloseUrlCache(HANDLE) { return nothing(BAD_HANDLE); }
BOOL DeleteUrlCacheEntry(ptr) { return nothing(FILE_NOT_FOUND); }
BOOL CreateUrlCacheEntry(ptr, DWORD, ptr, void *, DWORD) { return nothing(NOT_SUPPORTED); }
BOOL CommitUrlCacheEntry(ptr, ptr, FILETIME, FILETIME, DWORD, void *, DWORD, ptr, ptr) { return nothing(FILE_NOT_FOUND); }
BOOL RetrieveUrlCacheEntryFile(ptr, void *, DWORD *, DWORD) { return nothing(FILE_NOT_FOUND); }
HANDLE RetrieveUrlCacheEntryStream(ptr, void *, DWORD *, BOOL, DWORD) { nothing(FILE_NOT_FOUND); return 0; }
BOOL ReadUrlCacheEntryStream(HANDLE, DWORD, void *, DWORD *, DWORD) { return nothing(BAD_HANDLE); }
BOOL UnlockUrlCacheEntryStream(HANDLE, DWORD) { return nothing(BAD_HANDLE); }
BOOL UnlockUrlCacheEntryFile(ptr, DWORD) { return nothing(FILE_NOT_FOUND); }
int64_t CreateUrlCacheGroup(DWORD, void *) { nothing(NOT_SUPPORTED); return 0; }
BOOL DeleteUrlCacheGroup(int64_t, DWORD, void *) { return nothing(FILE_NOT_FOUND); }
HANDLE FindFirstUrlCacheGroup(DWORD, DWORD, void *, DWORD, int64_t *, void *) { nothing(NO_MORE_ITEMS); return 0; }
BOOL FindNextUrlCacheGroup(HANDLE, int64_t *, void *) { return nothing(BAD_HANDLE); }
BOOL GetUrlCacheGroupAttribute(int64_t, DWORD, DWORD, void *, DWORD *, void *) { return nothing(FILE_NOT_FOUND); }
BOOL SetUrlCacheGroupAttribute(int64_t, DWORD, DWORD, void *, void *) { return nothing(FILE_NOT_FOUND); }
BOOL SetUrlCacheEntryGroup(ptr, DWORD, int64_t, void *, DWORD, void *) { return nothing(FILE_NOT_FOUND); }
BOOL InternetLockRequestFile(HANDLE h, mbi::out<HANDLE> lock) { if (lock) *lock = 0; return nothing(of_wininet(h) ? FILE_NOT_FOUND : BAD_HANDLE); }
BOOL InternetUnlockRequestFile(HANDLE) { return nothing(BAD_HANDLE); }

// FTP and Gopher: InternetConnect gives no handle for them, so any that comes is of another kind.
BOOL other_kind(HANDLE h) { return nothing(of_wininet(h) ? WRONG_TYPE : BAD_HANDLE); }
BOOL FtpOne(HANDLE h, ptr) { return other_kind(h); }
BOOL FtpTwo(HANDLE h, ptr, ptr) { return other_kind(h); }
BOOL FtpGetCurrentDirectory(HANDLE h, void *, DWORD *) { return other_kind(h); }
BOOL FtpGetFile(HANDLE h, ptr, ptr, BOOL, DWORD, DWORD, uintptr_t) { return other_kind(h); }
BOOL FtpPutFile(HANDLE h, ptr, ptr, DWORD, uintptr_t) { return other_kind(h); }
HANDLE FtpOpenFile(HANDLE h, ptr, DWORD, DWORD, uintptr_t) { other_kind(h); return 0; }
HANDLE FtpFindFirstFile(HANDLE h, ptr, void *, DWORD, uintptr_t) { other_kind(h); return 0; }
BOOL FtpCommand(HANDLE h, BOOL, DWORD, ptr, uintptr_t, mbi::out<HANDLE> out) { if (out) *out = 0; return other_kind(h); }
DWORD FtpGetFileSize(HANDLE h, DWORD *) { other_kind(h); return 0xFFFFFFFF; }
BOOL InternetFindNextFile(HANDLE h, void *) { return other_kind(h); }
BOOL GopherCreateLocator(ptr, WORD, ptr, ptr, DWORD, void *, DWORD *) { return nothing(NOT_SUPPORTED); }
BOOL GopherGetLocatorType(ptr, DWORD *) { return nothing(12134); }              // ERROR_GOPHER_INVALID_LOCATOR
HANDLE GopherFindFirstFile(HANDLE h, ptr, ptr, void *, DWORD, uintptr_t) { other_kind(h); return 0; }
HANDLE GopherOpenFile(HANDLE h, ptr, ptr, DWORD, uintptr_t) { other_kind(h); return 0; }
BOOL GopherGetAttribute(HANDLE h, ptr, ptr, void *, DWORD, DWORD *, uintptr_t, uintptr_t) { return other_kind(h); }

// Modems. Nothing has to be dialled for a network that is there.
BOOL InternetAutodial(DWORD, HWND) { return connected() ? 1 : nothing(DISCONNECTED); }
BOOL InternetAutodialHangup(DWORD) { return 1; }
DWORD InternetDial(HWND, ptr, DWORD, mbi::out<uintptr_t> connection, DWORD) { if (connection) *connection = 0; return 623; }  // ERROR_CANNOT_FIND_PHONEBOOK_ENTRY
DWORD InternetHangUp(uintptr_t, DWORD) { return BAD_HANDLE; }
BOOL InternetGoOnline(ptr, HWND, DWORD) { return connected() ? 1 : nothing(DISCONNECTED); }
BOOL InternetSetDialState(ptr, DWORD, DWORD) { return nothing(NOT_SUPPORTED); }

// Automatic proxies: the Mac finds and runs scripts itself, see proxy.mm.
BOOL DetectAutoProxyUrl(char *to, DWORD n, DWORD) {
    auto script = system_proxy().script;
    return script.empty() ? nothing(12180) : answer(give<char>(script, to, &n));
}
BOOL InternetInitializeAutoProxyDll(DWORD) { return nothing(NOT_SUPPORTED); }

// Decisions that a person made about sites. None is kept.
BOOL InternetClearAllPerSiteCookieDecisions() { return 1; }
BOOL InternetEnumPerSiteCookieDecision(void *, DWORD *, DWORD *, DWORD) { return nothing(NO_MORE_ITEMS); }
BOOL InternetGetPerSiteCookieDecision(ptr, DWORD *) { return nothing(NO_MORE_ITEMS); }
BOOL InternetSetPerSiteCookieDecision(ptr, DWORD) { return nothing(NOT_SUPPORTED); }
DWORD InternetConfirmZoneCrossing(HWND, ptr, ptr, BOOL) { return OK; }          // no need to ask
DWORD PrivacyGetZonePreferenceW(DWORD, DWORD, DWORD *, void *, DWORD *) { return FILE_NOT_FOUND; }
DWORD PrivacySetZonePreferenceW(DWORD, DWORD, DWORD, ptr) { return NOT_SUPPORTED; }
BOOL CreateMD5SSOHash(ptr, ptr, ptr, void *) { return nothing(NOT_SUPPORTED); }
DWORD ResumeSuspendedDownload(HANDLE h, DWORD) { return of_wininet(h) ? WRONG_STATE : BAD_HANDLE; }

} // namespace

std::vector<mbi_export> cache_exports() {
    // Both forms are one function here, as neither looks at its texts.
#define BOTH(name) mbi::row(#name "A", name), mbi::row(#name "W", name)
#define AS(name, function) mbi::row(#name "A", function), mbi::row(#name "W", function)
#define ALSO(name) mbi::row(#name, name), BOTH(name)
#define ONE(name) mbi::row(#name, name)
    return {
        BOTH(GetUrlCacheEntryInfo), BOTH(GetUrlCacheEntryInfoEx), BOTH(SetUrlCacheEntryInfo), BOTH(FindFirstUrlCacheEntry), BOTH(FindFirstUrlCacheEntryEx), BOTH(FindNextUrlCacheEntry), BOTH(FindNextUrlCacheEntryEx),
        ONE(FindCloseUrlCache), ALSO(DeleteUrlCacheEntry), BOTH(CreateUrlCacheEntry), BOTH(CommitUrlCacheEntry), BOTH(RetrieveUrlCacheEntryFile), BOTH(RetrieveUrlCacheEntryStream), ONE(ReadUrlCacheEntryStream),
        ONE(UnlockUrlCacheEntryStream), ALSO(UnlockUrlCacheEntryFile), ONE(CreateUrlCacheGroup), ONE(DeleteUrlCacheGroup), ONE(FindFirstUrlCacheGroup), ONE(FindNextUrlCacheGroup),
        BOTH(GetUrlCacheGroupAttribute), BOTH(SetUrlCacheGroupAttribute), ALSO(SetUrlCacheEntryGroup), ONE(InternetLockRequestFile), ONE(InternetUnlockRequestFile),
        AS(FtpCreateDirectory, FtpOne), AS(FtpDeleteFile, FtpOne), AS(FtpRemoveDirectory, FtpOne), AS(FtpSetCurrentDirectory, FtpOne), AS(FtpRenameFile, FtpTwo), BOTH(FtpGetCurrentDirectory),
        BOTH(FtpGetFile), BOTH(FtpPutFile), BOTH(FtpOpenFile), BOTH(FtpFindFirstFile), BOTH(FtpCommand), ONE(FtpGetFileSize), BOTH(InternetFindNextFile),
        BOTH(GopherCreateLocator), BOTH(GopherGetLocatorType), BOTH(GopherFindFirstFile), BOTH(GopherOpenFile), BOTH(GopherGetAttribute),
        ONE(InternetAutodial), ONE(InternetAutodialHangup), ALSO(InternetDial), ONE(InternetHangUp), ALSO(InternetGoOnline), ALSO(InternetSetDialState),
        ONE(DetectAutoProxyUrl), ONE(InternetInitializeAutoProxyDll), ONE(InternetClearAllPerSiteCookieDecisions), BOTH(InternetEnumPerSiteCookieDecision), BOTH(InternetGetPerSiteCookieDecision),
        BOTH(InternetSetPerSiteCookieDecision), ALSO(InternetConfirmZoneCrossing), ONE(PrivacyGetZonePreferenceW), ONE(PrivacySetZonePreferenceW), ONE(CreateMD5SSOHash), ONE(ResumeSuspendedDownload),
    };
}

} // namespace net
