// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// Window stations and desktops, as a program that makes its own for a child uses them. What it prints is the same for
// 32-bit and 64-bit programs, see desktops.txt.
#define _WIN32_WINNT 0x0A00
#include <windows.h>
#include <aclapi.h>

static HANDLE out;
static void say(const char *format, ...) {
    char text[600];
    DWORD did;
    va_list list;
    va_start(list, format);
    int n = wvsprintfA(text, format, list);
    va_end(list);
    WriteFile(out, text, n, &did, NULL);
}
static void name(const char *what, HANDLE h) {
    WCHAR w[64];
    char a[64], type[64];
    DWORD n = 0, m = 0;
    BOOL ok = GetUserObjectInformationW(h, UOI_NAME, w, sizeof w, &n);
    GetUserObjectInformationA(h, UOI_NAME, a, sizeof a, &m);
    GetUserObjectInformationA(h, UOI_TYPE, type, sizeof type, NULL);
    say("%s: %d %S %s %s, %d and %d bytes\r\n", what, ok, w, a, type, n, m);
}
static BOOL CALLBACK each(LPWSTR w, LPARAM p) { say("  %S\r\n", w); ++*(int *)p; return TRUE; }
static BOOL CALLBACK first(LPWSTR w, LPARAM p) { (void)w; ++*(int *)p; return FALSE; }

void start(void) {
    out = GetStdHandle(STD_OUTPUT_HANDLE);
    HWINSTA own = GetProcessWindowStation();
    HDESK desk = GetThreadDesktop(GetCurrentThreadId());
    name("station", own);
    name("desktop", desk);
    USEROBJECTFLAGS f;
    DWORD n, io = 9;
    say("flags %d", GetUserObjectInformationW(own, UOI_FLAGS, &f, sizeof f, &n));
    say(" %d %d\r\n", f.fInherit, f.dwFlags);
    say("input %d", GetUserObjectInformationW(desk, UOI_IO, &io, sizeof io, &n));
    say(" %d\r\n", io);
    SetLastError(0);
    BOOL ok = GetUserObjectInformationW(own, UOI_NAME, NULL, 0, &n);
    say("size %d, error %d, %d bytes\r\n", ok, GetLastError(), n);

    // The security of both can be read, and set on another.
    PSECURITY_DESCRIPTOR sd = NULL;
    PACL dacl = NULL;
    say("security %d\r\n", GetSecurityInfo(own, SE_WINDOW_OBJECT, DACL_SECURITY_INFORMATION, NULL, NULL, &dacl, NULL, &sd));
    SECURITY_ATTRIBUTES sa = { sizeof sa, sd, TRUE };
    HWINSTA station = CreateWindowStationW(NULL, 0, GENERIC_READ | WINSTA_CREATEDESKTOP, &sa);
    say("a station: %d\r\n", station != NULL && station != own);
    GetUserObjectInformationW(station, UOI_FLAGS, &f, sizeof f, &n);
    say("its flags %d %d\r\n", f.fInherit, f.dwFlags);
    say("to it %d\r\n", SetProcessWindowStation(station));
    HDESK alone = CreateDesktopW(L"alone_desktop", NULL, NULL, 0, DESKTOP_CREATEWINDOW | READ_CONTROL | WRITE_DAC, &sa);
    name("its desktop", alone);
    SetLastError(0);
    HDESK none = OpenDesktopW(L"Default", 0, FALSE, GENERIC_READ);
    say("Default there: %d, error %d\r\n", none != NULL, GetLastError());
    say("back %d\r\n", SetProcessWindowStation(own));
    say("security of the desktop %d\r\n", GetSecurityInfo(alone, SE_WINDOW_OBJECT, DACL_SECURITY_INFORMATION, NULL, NULL, &dacl, NULL, NULL));
    say("set %d\r\n", SetSecurityInfo(alone, SE_WINDOW_OBJECT, DACL_SECURITY_INFORMATION, NULL, NULL, dacl, NULL));

    HDESK here = CreateDesktopA("Mine", NULL, NULL, 0, GENERIC_ALL, NULL), again = OpenDesktopW(L"MINE", 0, TRUE, GENERIC_ALL);
    name("again", again);
    int count = 0;
    say("desktops:\r\n");
    ok = EnumDesktopsW(own, each, (LPARAM)&count);
    say("%d, %d of them\r\n", ok, count);
    count = 0;
    ok = EnumDesktopsW(own, first, (LPARAM)&count);
    say("stopped: %d after %d\r\n", ok, count);
    say("on it %d", SetThreadDesktop(here));
    say(" %d\r\n", GetThreadDesktop(GetCurrentThreadId()) == here);
    ok = CloseDesktop(here);
    say("closing it: %d, error %d\r\n", ok, GetLastError());
    say("back %d,", SetThreadDesktop(desk));
    say(" closed %d", CloseDesktop(here));
    say(" %d", CloseDesktop(again));
    say(" %d\r\n", CloseDesktop(alone));
    say("station closed %d\r\n", CloseWindowStation(station));
    SetLastError(0);
    ok = CloseWindowStation(own);
    say("own station %d, error %d\r\n", ok, GetLastError());
    SetLastError(0);
    ok = CloseDesktop((HDESK)(UINT_PTR)0x7770);
    say("no handle %d, error %d\r\n", ok, GetLastError());
    ExitProcess(0);
}
