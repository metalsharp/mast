// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only

// The native API, as far as Microsoft documents it.

#include "../test.h"

static UNICODE_STRING *name_of(const wchar *text) { static UNICODE_STRING s[4]; static int i; UNICODE_STRING *u = &s[i++ & 3]; RtlInitUnicodeString(u, (wchar *)text); return u; }
static wchar room[100];

void test(void) {
    HANDLE h; IO_STATUS io; OBJECT_ATTRIBUTES o = {sizeof o, 0, name_of(L"\\??\\C:\\native.txt"), 0x40}; char b[20]; u64 at;
    FOR(NtCreateFile); CASE("FILE_CREATE"); IS("result", NtCreateFile(&h, 0xC0100000, &o, &io, 0, 0x80, 0, 2, 0x20, 0, 0), 0); IS("FILE_CREATED", io.information, 2); FOR(NtWriteFile); CASE("synchronous"); IS("result", NtWriteFile(h, 0, 0, 0, &io, "native", 6, 0, 0), 0); IS("bytes", io.information, 6); FOR(NtReadFile); CASE("at a place"); at = 2; IS("result", NtReadFile(h, 0, 0, 0, &io, b, 20, &at, 0), 0); IS("bytes", io.information, 4); CASE("past the end"); at = 60; IS("STATUS_END_OF_FILE", NtReadFile(h, 0, 0, 0, &io, b, 20, &at, 0), 0xFFFFFFFFC0000011); FOR(NtClose); CASE("a file"); IS("result", NtClose(h), 0); CASE("again"); IS("STATUS_INVALID_HANDLE", NtClose(h), 0xFFFFFFFFC0000008);
    FOR(NtCreateFile); CASE("FILE_CREATE, there already"); IS("STATUS_OBJECT_NAME_COLLISION", NtCreateFile(&h, 0xC0100000, &o, &io, 0, 0x80, 0, 2, 0x20, 0, 0), 0xFFFFFFFFC0000035); CASE("FILE_OPEN, no file"); o.name = name_of(L"\\??\\C:\\none.txt"); IS("STATUS_OBJECT_NAME_NOT_FOUND", NtCreateFile(&h, 0x80100000, &o, &io, 0, 0x80, 7, 1, 0x20, 0, 0), 0xFFFFFFFFC0000034);

    void *p = 0; u64 size = 5000; FOR(NtAllocateVirtualMemory); CASE("reserve and commit"); IS("result", NtAllocateVirtualMemory(INVALID, &p, 0, &size, 0x3000, 4), 0); IS("size", size, 8192); TRUE_("address", p); FOR(NtFreeVirtualMemory); CASE("release"); size = 0; IS("result", NtFreeVirtualMemory(INVALID, &p, &size, 0x8000), 0);
    FOR(NtCreateEvent); CASE("a notification event"); IS("result", NtCreateEvent(&h, 0x1F0003, 0, 0, 0), 0); FOR(NtWaitForSingleObject); CASE("with no time"); at = 0; IS("STATUS_TIMEOUT", NtWaitForSingleObject(h, 0, &at), 0x102); FOR(NtSetEvent); CASE("not set"); i32 was = 9; IS("result", NtSetEvent(h, &was), 0); IS("state before", was, 0); FOR(NtWaitForSingleObject); CASE("set"); IS("result", NtWaitForSingleObject(h, 0, &at), 0); NtClose(h);
    u64 basic[6]; u32 got; FOR(NtQueryInformationProcess); CASE("ProcessBasicInformation"); IS("result", NtQueryInformationProcess(INVALID, 0, basic, 48, &got), 0); IS("size", got, 48); IS("process id", basic[4], GetCurrentProcessId()); CASE("the wrong size"); IS("STATUS_INFO_LENGTH_MISMATCH", NtQueryInformationProcess(INVALID, 0, basic, 10, &got), 0xFFFFFFFFC0000004);

    UNICODE_STRING u, v; ANSI_STRING s; FOR(RtlInitUnicodeString); CASE("a text"); RtlInitUnicodeString(&u, L"abc"); IS("length in bytes", u.length, 6); IS("room", u.room, 8); CASE("NULL"); RtlInitUnicodeString(&u, 0); IS("length", u.length, 0); IS("room", u.room, 0);
    FOR(RtlAnsiStringToUnicodeString); CASE("allocated"); RtlInitAnsiString(&s, "a\xE9"); IS("result", RtlAnsiStringToUnicodeString(&u, &s, 1), 0); IS("length", u.length, 4); IS("second unit", u.at[1], 0xE9); RtlFreeUnicodeString(&u); CASE("too small"); u.at = room; u.room = 2; IS("STATUS_BUFFER_OVERFLOW", RtlAnsiStringToUnicodeString(&u, &s, 0), 0xFFFFFFFF80000005); FOR(RtlUnicodeStringToAnsiString); CASE("allocated"); RtlInitUnicodeString(&u, L"x\x20AC"); IS("result", RtlUnicodeStringToAnsiString(&s, &u, 1), 0); IS("second byte", (u8)s.at[1], 0x80); RtlFreeAnsiString(&s);
    FOR(RtlNtStatusToDosError); CASE("statuses"); static const u32 table[][2] = {{0, 0}, {0xC0000034, 2}, {0xC000003A, 3}, {0xC0000022, 5}, {0xC0000008, 6}, {0xC0000017, 8}, {0xC000000D, 87}, {0xC0000023, 122}, {0xC0000035, 183}, {0xC0000043, 32}, {0xC0000011, 38}, {0xC0000005, 998}, {0x80000005, 234}, {0x8000001A, 259}, {0xC0000135, 126}, {0xC0000139, 127}}; for (u64 i = 0; i < COUNT(table); i++) IS("error", RtlNtStatusToDosError(table[i][0]), table[i][1]);
    FOR(RtlEqualUnicodeString); CASE("in any case"); RtlInitUnicodeString(&u, L"Abc"); RtlInitUnicodeString(&v, L"aBC"); IS("result", (u8)RtlEqualUnicodeString(&u, &v, 1), 1); IS("case counts", (u8)RtlEqualUnicodeString(&u, &v, 0), 0); FOR(RtlAppendUnicodeToString); CASE("with room"); u.at = room; u.length = 0; u.room = 10; IS("result", RtlAppendUnicodeToString(&u, L"abc"), 0); IS("length", u.length, 6); CASE("without"); IS("STATUS_BUFFER_TOO_SMALL", RtlAppendUnicodeToString(&u, L"def"), 0xFFFFFFFFC0000023);
    FOR(RtlCompareMemory); CASE("as far as it is the same"); IS("result", RtlCompareMemory("abcdef", "abcxef", 6), 3); FOR(RtlFillMemory); CASE("some bytes"); RtlFillMemory(b, 4, 0x5A); IS("the last", (u8)b[3], 0x5A);
    FOR(RtlTimeToSecondsSince1970); CASE("2000"); at = 125911584000000000; IS("result", (u8)RtlTimeToSecondsSince1970(&at, &got), 1); IS("seconds", got, 946684800); FOR(NtQueryPerformanceCounter); CASE("a frequency too"); u64 f; IS("result", NtQueryPerformanceCounter(&at, &f), 0); TRUE_("frequency", f);
    FOR(NtOpenKey); CASE("a key of the system"); o.name = name_of(L"\\Registry\\Machine\\Software\\Microsoft"); IS("result", NtOpenKey(&h, 0x20019, &o), 0); NtClose(h); CASE("none"); o.name = name_of(L"\\Registry\\Machine\\Software\\None"); IS("STATUS_OBJECT_NAME_NOT_FOUND", NtOpenKey(&h, 0x20019, &o), 0xFFFFFFFFC0000034);
    DeleteFileA("C:\\native.txt");
}
