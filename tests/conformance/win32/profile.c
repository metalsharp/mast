// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only

// Initialization files, MulDiv, the volume functions' ANSI forms and the serial ports that aren't there.

#include "../test.h"

static char b[512];
static wchar w[512];

static void strings(void) {
    const char *f = "C:\\Mast Profile Test\\t.ini";
    CreateDirectoryA("C:\\Mast Profile Test", 0);
    DeleteFileA(f);
    FOR(GetPrivateProfileStringA); SEE("windows/win32/api/winbase/nf-winbase-getprivateprofilestringa");
    CASE("a file that isn't there"); LAST(GetPrivateProfileStringA("s", "k", "dflt  ", b, sizeof b, f), 4, ERROR_FILE_NOT_FOUND); TEXT("text", b, "dflt");
    FOR(WritePrivateProfileStringA); CASE("a new file"); LAST(WritePrivateProfileStringA("First", "name", "one", f), 1, ANY);
    CASE("a second key"); LAST(WritePrivateProfileStringA("First", "Other", "  \"two\"  ", f), 1, ANY);
    CASE("a second section"); LAST(WritePrivateProfileStringA("Second", "x", "42", f), 1, ANY);
    CASE("a key again"); LAST(WritePrivateProfileStringA("first", "NAME", "uno", f), 1, ANY);
    FOR(GetPrivateProfileStringA); CASE("a key, in another case"); IS("result", GetPrivateProfileStringA("FIRST", "Name", "", b, sizeof b, f), 3); TEXT("text", b, "uno");
    CASE("quotes are taken off"); GetPrivateProfileStringA("First", "other", "", b, sizeof b, f); TEXT("text", b, "two");
    CASE("too small"); IS("result", GetPrivateProfileStringA("First", "name", "", b, 3, f), 2); TEXT("text", b, "un");
    CASE("the sections"); IS("result", GetPrivateProfileStringA(0, 0, "", b, sizeof b, f), 13); TEXT("first", b, "First"); TEXT("second", b + 6, "Second"); IS("end", b[13], 0);
    CASE("a section's keys"); IS("result", GetPrivateProfileStringA("First", 0, "", b, sizeof b, f), 11); TEXT("first", b, "name"); TEXT("second", b + 5, "Other");
    CASE("the sections, cut"); IS("result", GetPrivateProfileStringA(0, 0, "", b, 8, f), 6); IS("ends with two zeros", b[6] == 0 && b[7] == 0, 1);
    FOR(GetPrivateProfileIntA); CASE("a number"); IS("result", GetPrivateProfileIntA("Second", "x", 7, f), 42); CASE("not there"); IS("result", GetPrivateProfileIntA("Second", "y", 7, f), 7);
    FOR(GetPrivateProfileSectionA); CASE("First"); IS("result", GetPrivateProfileSectionA("First", b, sizeof b, f), 21); TEXT("first", b, "name=uno"); TEXT("second", b + 9, "Other=\"two\"");
    FOR(GetPrivateProfileSectionNamesA); CASE("two"); IS("result", GetPrivateProfileSectionNamesA(b, sizeof b, f), 13);
    FOR(WritePrivateProfileStringA); CASE("a key away"); LAST(WritePrivateProfileStringA("First", "name", 0, f), 1, ANY); IS("gone", GetPrivateProfileStringA("First", "name", "no", b, sizeof b, f), 2);
    CASE("a section away"); LAST(WritePrivateProfileStringA("First", 0, 0, f), 1, ANY); IS("one left", GetPrivateProfileSectionNamesA(b, sizeof b, f), 7); TEXT("which", b, "Second");
    HANDLE h = CreateFileA(f, 0x80000000u, 1, 0, 3, 0x80, 0); u32 n = 0; ReadFile(h, b, sizeof b, &n, 0); CloseHandle(h); b[n] = 0;
    FOR(WritePrivateProfileStringA); CASE("the file's text"); TEXT("text", b, "[Second]\r\nx=42\r\n");
    FOR(WritePrivateProfileSectionA); CASE("a section's lines"); LAST(WritePrivateProfileSectionA("Second", "a=1\0b=2\0", f), 1, ANY); IS("a", GetPrivateProfileIntA("Second", "a", 0, f), 1); IS("x gone", GetPrivateProfileIntA("Second", "x", 0, f), 0);
    u8 data[3] = {1, 2, 0xAB}, back[3] = {0};
    FOR(WritePrivateProfileStructW); CASE("three bytes"); LAST(WritePrivateProfileStructW(L"S", L"k", data, 3, L"C:\\Mast Profile Test\\t.ini"), 1, ANY);
    GetPrivateProfileStringA("S", "k", "", b, sizeof b, f); TEXT("as text", b, "0102ABAE");
    FOR(GetPrivateProfileStructW); CASE("back"); LAST(GetPrivateProfileStructW(L"S", L"k", back, 3, L"C:\\Mast Profile Test\\t.ini"), 1, ANY); IS("bytes", same_bytes(back, data, 3), 1);
    CASE("of another size"); LAST(GetPrivateProfileStructW(L"S", L"k", back, 2, L"C:\\Mast Profile Test\\t.ini"), 0, ERROR_INVALID_PARAMETER);
    FOR(GetPrivateProfileStringW); CASE("UTF-16 text"); IS("result", GetPrivateProfileStringW(L"Second", L"b", L"", w, 512, L"C:\\Mast Profile Test\\t.ini"), 1); WIDE("text", w, L"2");
    FOR(WriteProfileStringA); CASE("win.ini"); LAST(WriteProfileStringA("Mast", "k", "v"), 1, ANY);
    FOR(GetProfileStringA); CASE("win.ini"); GetProfileStringA("Mast", "k", "", b, sizeof b); TEXT("text", b, "v");
    WriteProfileStringA("Mast", 0, 0);
    DeleteFileA(f); RemoveDirectoryA("C:\\Mast Profile Test");
}

static void numbers(void) {
    FOR(MulDiv); SEE("windows/win32/api/winbase/nf-winbase-muldiv");
    CASE("exact"); IS("result", MulDiv(6, 7, 2), 21);
    CASE("half rounds away from zero"); IS("result", MulDiv(5, 1, 2), 3); IS("negative", MulDiv(-5, 1, 2), -3);
    CASE("a product past 32 bits"); IS("result", MulDiv(0x40000000, 4, 8), 0x20000000);
    CASE("by zero"); IS("result", MulDiv(1, 1, 0), -1);
    CASE("too big"); IS("result", MulDiv(0x7FFFFFFF, 4, 1), -1);
}

static void drives(void) {
    FOR(GetLogicalDriveStringsA); CASE("C, D and E"); u32 n = GetLogicalDriveStringsA(sizeof b, b); TRUE_("at least two", n >= 8); TEXT("first", b, "C:\\");
    CASE("too small"); IS("the size wanted", GetLogicalDriveStringsA(2, b), n + 1);
    char system[16]; u32 serial = 0;
    FOR(GetVolumeInformationA); CASE("C:"); LAST(GetVolumeInformationA("C:\\", 0, 0, &serial, 0, 0, system, 16), 1, ANY); TEXT("file system", system, "NTFS");
    u32 a, c, d, e; FOR(GetDiskFreeSpaceA); CASE("C:"); LAST(GetDiskFreeSpaceA("C:\\", &a, &c, &d, &e), 1, ANY); IS("bytes a sector", c, 512);
}

static void ports(void) {
    u8 dcb[28] = {0}; *(u32 *)dcb = 28;
    HANDLE h = CreateFileA("NUL", 0x40000000u, 0, 0, 3, 0, 0);
    FOR(GetCommState); CASE("a handle that isn't a port"); LAST(GetCommState(h, dcb), 0, 1);
    CASE("not a handle"); LAST(GetCommState((HANDLE)0x1234, dcb), 0, ERROR_INVALID_HANDLE);
    CloseHandle(h);
    FOR(BuildCommDCBA); CASE("MODE's form"); LAST(BuildCommDCBA("COM1: 96,e,7,2", dcb), 1, ANY); IS("BaudRate", *(u32 *)(dcb + 4), 9600); IS("ByteSize", dcb[18], 7); IS("EVENPARITY", dcb[19], 2); IS("TWOSTOPBITS", dcb[20], 2); IS("fBinary and fParity", *(u32 *)(dcb + 8) & 3, 3);
    CASE("keys"); LAST(BuildCommDCBA("baud=115200 parity=N data=8 stop=1", dcb), 1, ANY); IS("BaudRate", *(u32 *)(dcb + 4), 115200); IS("NOPARITY", dcb[19], 0); IS("fParity", *(u32 *)(dcb + 8) & 2, 0);
    CASE("nonsense"); LAST(BuildCommDCBA("baud=fast", dcb), 0, ERROR_INVALID_PARAMETER);
}

void test(void) { strings(); numbers(); drives(); ports(); }
