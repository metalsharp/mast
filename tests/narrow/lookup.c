// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// The network that Network Location Awareness tells, as browsers ask for it. What it prints is the same for 32-bit and
// 64-bit programs, see lookup.txt, on a Mac that has a network.
#include <winsock2.h>
#include <windows.h>

void *memset(void *to, int value, size_t n) { volatile char *p = to; while (n--) *p++ = (char)value; return to; }
static void say(const char *format, ...) {
    char text[300];
    DWORD did;
    va_list list;
    va_start(list, format);
    int n = wvsprintfA(text, format, list);
    va_end(list);
    WriteFile(GetStdHandle(STD_OUTPUT_HANDLE), text, n, &did, NULL);
}
void start(void) {
    WSADATA data;
    WSAStartup(MAKEWORD(2, 2), &data);
    static WSAQUERYSETW query;
    query.dwSize = sizeof query;
    query.dwNameSpace = NS_NLA;
    HANDLE h = NULL;
    say("begin %d\r\n", WSALookupServiceBeginW(&query, LUP_RETURN_ALL, &h));
    static ULONGLONG room[256];
    WSAQUERYSETW *r = (void *)room;
    DWORD size = 8;
    int k = WSALookupServiceNextW(h, LUP_RETURN_NAME, &size, r);
    say("small %d, error %d, more %d\r\n", k, WSAGetLastError(), size > sizeof *r);
    size = sizeof room;
    k = WSALookupServiceNextW(h, LUP_RETURN_NAME, &size, r);
    say("next %d, size %d, space %d, a name %d\r\n", k, r->dwSize == sizeof *r, r->dwNameSpace, lstrlenW(r->lpszServiceInstanceName) > 0);
    k = WSALookupServiceNextW(h, LUP_RETURN_NAME, &size, r);
    say("then %d, error %d\r\n", k, WSAGetLastError());
    say("end %d\r\n", WSALookupServiceEnd(h));
    k = WSALookupServiceEnd(h);
    say("again %d, error %d\r\n", k, WSAGetLastError());
    query.dwNameSpace = NS_DNS;
    k = WSALookupServiceBeginW(&query, LUP_RETURN_ALL, &h);
    say("another space %d, error %d\r\n", k, WSAGetLastError());
    ExitProcess(0);
}
