// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// NtCreateNamedPipeFile: pipes with a name, and those without one, whose other end is opened by the handle, as programs built with Rust do for
// the streams of what they start. And functions by the names of API sets.
#include <stdio.h>
#include <string.h>
#include <windows.h>
#include <winternl.h>
static int wrong;
#define CHECK(x) do { if (!(x)) { wrong++; printf("native.c:%d: %s (error %lu)\n", __LINE__, #x, GetLastError()); } } while (0)
typedef NTSTATUS(NTAPI *CREATE)(HANDLE *, ULONG, OBJECT_ATTRIBUTES *, IO_STATUS_BLOCK *, ULONG, ULONG, ULONG, ULONG, ULONG, ULONG, ULONG, ULONG, ULONG, LARGE_INTEGER *);
typedef NTSTATUS(NTAPI *OPEN)(HANDLE *, ULONG, OBJECT_ATTRIBUTES *, IO_STATUS_BLOCK *, ULONG, ULONG);
static CREATE create;
static OPEN open_file;
static LARGE_INTEGER patience = { .QuadPart = -500000 };

static ULONG make(HANDLE *h, HANDLE root, const WCHAR *name, ULONG access, ULONG share, ULONG how, ULONG options, ULONG kind, ULONG most, ULONG *did) {
    UNICODE_STRING n = { (USHORT)(2 * lstrlenW(name)), (USHORT)(2 * lstrlenW(name) + 2), (WCHAR *)name };
    OBJECT_ATTRIBUTES a = { .Length = sizeof a, .RootDirectory = root, .ObjectName = &n, .Attributes = OBJ_CASE_INSENSITIVE };
    IO_STATUS_BLOCK io = { .Information = 99 };
    ULONG s = (ULONG)create(h, access | SYNCHRONIZE, &a, &io, share, how, options, kind, kind, 0, most, 4096, 4096, &patience);
    if (did) *did = (ULONG)io.Information;
    return s;
}
static ULONG enter(HANDLE *h, HANDLE root, const WCHAR *name, ULONG access, ULONG options, ULONG flags) {
    UNICODE_STRING n = { (USHORT)(2 * lstrlenW(name)), (USHORT)(2 * lstrlenW(name) + 2), (WCHAR *)name };
    OBJECT_ATTRIBUTES a = { .Length = sizeof a, .RootDirectory = root, .ObjectName = &n, .Attributes = OBJ_CASE_INSENSITIVE | flags };
    IO_STATUS_BLOCK io;
    return (ULONG)open_file(h, access | SYNCHRONIZE, &a, &io, FILE_SHARE_READ | FILE_SHARE_WRITE, options);
}
static void across(HANDLE from, HANDLE to, const char *text) {
    char b[32] = {0};
    DWORD n = 0;
    CHECK(WriteFile(from, text, (DWORD)strlen(text), &n, NULL) && n == strlen(text));
    CHECK(ReadFile(to, b, sizeof b, &n, NULL) && n == strlen(text) && !memcmp(b, text, n));
}

int main(int count, char **arguments) {
    if (count > 1) { puts("said by the child"); return 0; }
    HMODULE nt = GetModuleHandleA("ntdll.dll");
    create = (CREATE)GetProcAddress(nt, "NtCreateNamedPipeFile");
    open_file = (OPEN)GetProcAddress(nt, "NtOpenFile");
    CHECK(create && open_file);
    if (!create) return 1;
    enum { SYNC = 0x20 };
    HANDLE all = NULL, a = NULL, b = NULL, c = NULL;
    ULONG did;

    // With a name.
    WCHAR name[64], plain[64];
    wsprintfW(name, L"\\??\\pipe\\mast.native.%lu", GetCurrentProcessId());
    wsprintfW(plain, L"\\\\.\\pipe\\mast.native.%lu", GetCurrentProcessId());
    CHECK(make(&a, NULL, name, GENERIC_READ | GENERIC_WRITE, 3, 1, SYNC, 0, 2, NULL) == 0xC0000034);
    CHECK(make(&a, NULL, name, GENERIC_READ | GENERIC_WRITE, 3, 2, SYNC, 0, 2, &did) == 0 && did == 2);
    CHECK(make(&c, NULL, name, GENERIC_READ | GENERIC_WRITE, 3, 2, SYNC, 0, 2, NULL) == 0xC0000022);
    CHECK(make(&c, NULL, name, GENERIC_READ | GENERIC_WRITE, 3, 3, SYNC, 0, 2, &did) == 0 && did == 1);
    CloseHandle(c);
    b = CreateFileW(plain, GENERIC_READ | GENERIC_WRITE, 0, NULL, OPEN_EXISTING, 0, NULL);
    CHECK(b != INVALID_HANDLE_VALUE);
    across(a, b, "to the client");
    across(b, a, "to the server");
    CHECK(!ConnectNamedPipe(a, NULL) && GetLastError() == ERROR_PIPE_CONNECTED);
    CloseHandle(a);
    CloseHandle(b);
    CHECK(enter(&b, NULL, name, GENERIC_READ, SYNC, 0) == 0xC0000034);

    // Without one.
    CHECK(enter(&all, NULL, L"\\??\\PIPE\\", GENERIC_READ, SYNC, 0) == 0);
    CHECK(make(&a, NULL, L"", GENERIC_READ, 2, 2, SYNC, 0, 1, NULL) != 0);
    for (int i = 0; i < 3; i++) {
        CHECK(make(&a, all, L"", GENERIC_READ, FILE_SHARE_WRITE, 2, i ? 0 : SYNC, 0, 1, &did) == 0 && did == 2);
        CHECK(enter(&b, a, L"", GENERIC_WRITE, SYNC | 0x40, i == 2 ? OBJ_INHERIT : 0) == 0);
        if (i == 0) {
            DWORD n;
            char x;
            across(b, a, "one way");
            CHECK(!WriteFile(a, "x", 1, &n, NULL));
            CHECK(!ReadFile(b, &x, 1, &n, NULL));
        } else {
            char room[32] = {0};
            DWORD n = 0;
            OVERLAPPED o = { .hEvent = CreateEventW(NULL, TRUE, FALSE, NULL) };
            CHECK(!ReadFile(a, room, sizeof room, NULL, &o) && GetLastError() == ERROR_IO_PENDING);
            if (i == 1) { CHECK(WriteFile(b, "later", 5, &n, NULL)); CHECK(GetOverlappedResult(a, &o, &n, TRUE) && n == 5 && !memcmp(room, "later", 5)); }
            else {
                // A child's output.
                STARTUPINFOA start = { .cb = sizeof start, .dwFlags = STARTF_USESTDHANDLES, .hStdOutput = b, .hStdError = b };
                PROCESS_INFORMATION p;
                char line[MAX_PATH + 16];
                CHECK(snprintf(line, sizeof line, "\"%s\" child", arguments[0]) > 0);
                CHECK(CreateProcessA(NULL, line, NULL, NULL, TRUE, 0, NULL, NULL, &start, &p));
                CloseHandle(b);
                b = NULL;
                CHECK(GetOverlappedResult(a, &o, &n, TRUE) && n >= 17 && !memcmp(room, "said by the child", 17));
                ResetEvent(o.hEvent);
                if (!ReadFile(a, room, sizeof room, NULL, &o) && GetLastError() == ERROR_IO_PENDING) GetOverlappedResult(a, &o, &n, TRUE);
                CHECK(GetLastError() == ERROR_BROKEN_PIPE);
                CloseHandle(p.hProcess);
                CloseHandle(p.hThread);
            }
            CloseHandle(o.hEvent);
        }
        CloseHandle(a);
        if (b) CloseHandle(b);
        b = NULL;
    }
    CloseHandle(all);

    static const char *const sets[][2] = {
        { "ext-ms-win-rtcore-ntuser-window-ansi-l1-1-0.dll", "RegisterClassExA" }, { "ext-ms-win-rtcore-ntuser-window-ansi-l1-1-0.dll", "DefWindowProcA" },
        { "ext-ms-win-rtcore-ntuser-message-ansi-l1-1-0.dll", "PeekMessageA" }, { "ext-ms-win-rtcore-ntuser-message-ansi-l1-1-0.dll", "DispatchMessageA" },
        { "ext-ms-win-rtcore-ntuser-message-l1-1-0.dll", "TranslateMessage" },
    };
    for (unsigned i = 0; i < sizeof sets / sizeof *sets; i++) {
        HMODULE m = LoadLibraryA(sets[i][0]);
        CHECK(m && GetProcAddress(m, sets[i][1]) == GetProcAddress(GetModuleHandleA("user32.dll"), sets[i][1]));
    }
    HMODULE audio = LoadLibraryA("XAudio2_9.dll");
    CHECK(audio && GetProcAddress(audio, MAKEINTRESOURCEA(1)) && GetProcAddress(audio, MAKEINTRESOURCEA(1)) == GetProcAddress(audio, "XAudio2Create"));
    printf("native: %d wrong\n", wrong);
    return wrong != 0;
}
