// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// Programs that change the system's code in their process: WriteProcessMemory lifts the protection of code that may be run
// and read, and of nothing else; and what a program puts into ntdll's resource functions answers for kernel32's too, which
// packed programs keep their resources by.
#include <windows.h>

static void say(const char *format, ...) {
    char text[1000];
    DWORD did;
    va_list list;
    va_start(list, format);
    int n = wvsprintfA(text, format, list);
    va_end(list);
    WriteFile(GetStdHandle(STD_OUTPUT_HANDLE), text, n, &did, NULL);
}
static void one(const char *name, DWORD protect) {
    unsigned char b[4] = { 1, 2, 3, 4 }, c[4] = { 0 };
    DWORD old = 0;
    SIZE_T n = 99;
    unsigned char *p = VirtualAlloc(NULL, 8192, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
    MEMORY_BASIC_INFORMATION m;
    VirtualProtect(p, 8192, protect, &old);
    SetLastError(0);
    BOOL r = WriteProcessMemory(GetCurrentProcess(), p + 4094, b, 4, &n);
    DWORD e = r ? 0 : GetLastError();
    VirtualQuery(p, &m, sizeof m);
    BOOL kept = m.Protect == protect;
    VirtualProtect(p, 8192, PAGE_READWRITE, &old);
    ReadProcessMemory(GetCurrentProcess(), p + 4094, c, 4, NULL);
    say("%s: %d error %lu, protection %s, %d%d%d%d\n", name, r, e, kept ? "kept" : "changed", c[0], c[1], c[2], c[3]);
    VirtualFree(p, 0, MEM_RELEASE);
}

typedef LONG (NTAPI *Find)(PVOID, ULONG_PTR *, ULONG, PVOID *);
typedef LONG (NTAPI *Access)(PVOID, PVOID, PVOID *, ULONG *);
static IMAGE_RESOURCE_DATA_ENTRY mine;
static char text[] = "from the program's own";
static int asked;
static LONG NTAPI find(PVOID base, ULONG_PTR *key, ULONG level, PVOID *out) {
    (void)base;
    asked++;
    if (level != 3 || key[0] != 10 || key[1] < 65536 || lstrcmpW((WCHAR *)key[1], L"ABC")) return 0xC000008B;
    *out = &mine;
    return 0;
}
static LONG NTAPI reach(PVOID base, PVOID entry, PVOID *out, ULONG *size) {
    (void)base;
    if (entry != &mine) return 0xC0000089;
    if (out) *out = text;
    if (size) *size = mine.Size;
    return 0;
}
static BOOL put(void *at, void *to) {
#ifdef _WIN64
    unsigned char c[12] = { 0x48, 0xB8, 0, 0, 0, 0, 0, 0, 0, 0, 0xFF, 0xE0 };          // mov rax, to; jmp rax
    *(void **)(c + 2) = to;
#else
    unsigned char c[5] = { 0xE9 };                                                      // jmp to
    *(LONG *)(c + 1) = (LONG)((char *)to - (char *)at - 5);
#endif
    return WriteProcessMemory(GetCurrentProcess(), at, c, sizeof c, NULL);
}
void start(void) {
    one("read and write", PAGE_READWRITE);
    one("run and read", PAGE_EXECUTE_READ);
    one("run, read and write", PAGE_EXECUTE_READWRITE);
    one("read", PAGE_READONLY);
    one("nothing", PAGE_NOACCESS);

    HMODULE nt = GetModuleHandleA("ntdll.dll"), self = GetModuleHandleW(NULL), shell = LoadLibraryA("shell32.dll");
    Find f = (Find)(void *)GetProcAddress(nt, "LdrFindResource_U");
    Access a = (Access)(void *)GetProcAddress(nt, "LdrAccessResource");
    ULONG_PTR key[3] = { 16, 1, 0 };
    PVOID entry = NULL, at = NULL;
    ULONG size = 0;
    HRSRC r = FindResourceW(shell, MAKEINTRESOURCEW(1), MAKEINTRESOURCEW(16));
    LONG status = f(shell, key, 3, &entry);
    say("a version: %08lx, %s\n", status, r && entry == (PVOID)r ? "as kernel32 finds it" : "something else");
    status = a(shell, entry, &at, &size);
    say("its data: %08lx, %s\n", status, at == (PVOID)LoadResource(shell, r) && size == SizeofResource(shell, r) ? "the same" : "something else");
    key[0] = 99;
    say("no such type: %08lx\n", f(shell, key, 3, &entry));

    mine.Size = sizeof text;
    say("put into ntdll: %d %d\n", put((void *)f, (void *)find), put((void *)a, (void *)reach));
    r = FindResourceA(self, "abc", (char *)10);
    say("%s, %lu bytes: %s\n", (void *)r == &mine ? "found" : "not found", SizeofResource(self, r), (char *)LockResource(LoadResource(self, r)));
    r = FindResourceW(self, L"xyz", (WCHAR *)10);
    say("%s, error %lu, asked %d times\n", r ? "found" : "not found", GetLastError(), asked);
    ExitProcess(0);
}
