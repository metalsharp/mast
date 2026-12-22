// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// The access that handles to sections have: through DuplicateHandle, by name and by inheritance, and what NtQuerySection
// tells. What it prints is the same for 32-bit and 64-bit programs, see sections.txt.
#define _WIN32_WINNT 0x0A00
#include <windows.h>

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
static int views(HANDLE h, DWORD access) {
    void *v = MapViewOfFile(h, access, 0, 0, 0);
    if (v) UnmapViewOfFile(v);
    return v ? 0 : (int)GetLastError();
}
static HANDLE second(HANDLE h, DWORD access, DWORD options) {
    HANDLE to = NULL;
    SetLastError(0);
    if (!DuplicateHandle(GetCurrentProcess(), h, GetCurrentProcess(), &to, access, TRUE, options)) return NULL;
    return to;
}
static void look(const char *what, HANDLE h) {
    HANDLE w = second(h, FILE_MAP_WRITE, 0);
    say("%s: reads %d, writes %d, copies %d, a writing one %d", what, views(h, FILE_MAP_READ), views(h, FILE_MAP_WRITE), views(h, FILE_MAP_COPY), w != NULL);
    say("\r\n");
    if (w) CloseHandle(w);
}
typedef struct { void *base; ULONG attributes; LARGE_INTEGER size; } BASIC;
typedef LONG (NTAPI *QUERY)(HANDLE, int, void *, ULONG, ULONG *);

void start(void) {
    out = GetStdHandle(STD_OUTPUT_HANDLE);
    char line[MAX_PATH + 40], own[MAX_PATH];
    DWORD given = 0;
    if (GetEnvironmentVariableA("SECTION", line, sizeof line)) {
        for (char *p = line; *p; p++) given = 10 * given + (*p - '0');
        look("inherited", (HANDLE)(UINT_PTR)given);
        ExitProcess(0);
    }
    // A DACL that lets nobody in: a handle keeps the access it was given.
    ACL acl;
    SECURITY_DESCRIPTOR sd;
    InitializeAcl(&acl, sizeof acl, ACL_REVISION);
    InitializeSecurityDescriptor(&sd, SECURITY_DESCRIPTOR_REVISION);
    SetSecurityDescriptorDacl(&sd, TRUE, &acl, FALSE);
    SECURITY_ATTRIBUTES sa = { sizeof sa, &sd, FALSE };
    HANDLE all = CreateFileMappingW(INVALID_HANDLE_VALUE, &sa, PAGE_READWRITE, 0, 70000, NULL);
    look("all", all);
    HANDLE both = second(all, FILE_MAP_READ | FILE_MAP_WRITE, 0), reads = second(both, FILE_MAP_READ, 0), same = second(reads, 0, DUPLICATE_SAME_ACCESS);
    look("both", both);
    look("reads", reads);
    look("the same", same);
    HANDLE more = second(reads, GENERIC_ALL, 0);
    say("all of it again: %d, error %d\r\n", more != NULL, GetLastError());
    // Without a DACL of its own the creator may have more again.
    HANDLE open = CreateFileMappingW(INVALID_HANDLE_VALUE, NULL, PAGE_READWRITE, 0, 5000, L"mast sections");
    HANDLE some = second(open, FILE_MAP_READ, 0);
    look("without a DACL", some);
    HANDLE named = OpenFileMappingW(FILE_MAP_READ, FALSE, L"mast sections");
    look("by its name", named);

    QUERY query = (QUERY)(void *)GetProcAddress(GetModuleHandleW(L"ntdll.dll"), "NtQuerySection");
    BASIC b;
    ULONG n = 0;
    LONG r = query(reads, 0, &b, sizeof b, &n);
    say("query %x, %d, base %d, attributes %x, size %d\r\n", r, n == sizeof b, b.base != NULL, b.attributes, b.size.LowPart);
    say("too small %x, unknown %x\r\n", query(reads, 0, &b, sizeof b - 4, &n), query(reads, 9, &b, sizeof b, &n));
    GetModuleFileNameA(NULL, own, MAX_PATH);
    HANDLE file = CreateFileA(own, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);
    HANDLE image = CreateFileMappingW(file, NULL, PAGE_READONLY | SEC_IMAGE, 0, 0, NULL), plain = CreateFileMappingW(file, NULL, PAGE_READONLY, 0, 0, NULL);
    query(image, 0, &b, sizeof b, NULL);
    say("an image %x", b.attributes);
    query(plain, 0, &b, sizeof b, NULL);
    say(", a file %x, its size %d\r\n", b.attributes, b.size.LowPart == GetFileSize(file, NULL));

    // The access that a handle has, by NtQueryObject.
    QUERY of = (QUERY)(void *)GetProcAddress(GetModuleHandleA("ntdll.dll"), "NtQueryObject");
    ULONG basic[14];
    HKEY key;
    of(file, 0, basic, sizeof basic, NULL);
    say("a file to read %x", basic[1]);
    HANDLE scrap = CreateFileA("access.tmp", GENERIC_READ | GENERIC_WRITE | DELETE, 0, NULL, CREATE_ALWAYS, FILE_FLAG_DELETE_ON_CLOSE, NULL);
    of(scrap, 0, basic, sizeof basic, NULL);
    say(", to read, write and delete %x", basic[1]);
    RegOpenKeyExA(HKEY_LOCAL_MACHINE, "Software", 0, KEY_READ, &key);
    of(key, 0, basic, sizeof basic, NULL);
    say(", a key %x", basic[1]);
    HANDLE kept = CreateEventA(&(SECURITY_ATTRIBUTES){ sizeof(SECURITY_ATTRIBUTES), NULL, TRUE }, FALSE, FALSE, NULL);
    of(kept, 0, basic, sizeof basic, NULL);
    say(", an event %x inherited %x\r\n", basic[1], basic[0]);

    STARTUPINFOA si = { .cb = sizeof si };
    PROCESS_INFORMATION pi;
    wsprintfA(line, "%u", (UINT)(UINT_PTR)reads);
    SetEnvironmentVariableA("SECTION", line);
    if (CreateProcessA(own, NULL, NULL, NULL, TRUE, 0, NULL, NULL, &si, &pi)) WaitForSingleObject(pi.hProcess, 30000);
    ExitProcess(0);
}
