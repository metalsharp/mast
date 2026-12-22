// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// crypt32's data protection. What it prints is the same for 32-bit and 64-bit programs, see secret.txt.
#define _WIN32_WINNT 0x0A00
#include <windows.h>
#include <wincrypt.h>
#include <dpapi.h>

void *memset(void *to, int value, size_t n) { volatile char *p = to; while (n--) *p++ = (char)value; return to; }
void *memcpy(void *to, const void *from, size_t n) { volatile char *p = to; const char *q = from; while (n--) *p++ = *q++; return to; }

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
static int same(const void *a, const void *b, int n) { const char *p = a, *q = b; while (n--) if (*p++ != *q++) return 0; return 1; }

static void seal(const char *what, const void *data, DWORD size, const WCHAR *description, const char *secret) {
    DATA_BLOB in = { size, (BYTE *)data }, more = { secret ? lstrlenA(secret) : 0, (BYTE *)secret }, out = { 0, NULL }, again = { 0, NULL }, wrong = { 5, (BYTE *)"other" };
    WCHAR *told = NULL;
    BOOL r = CryptProtectData(&in, description, secret ? &more : NULL, NULL, NULL, CRYPTPROTECT_UI_FORBIDDEN, &out);
    say("%s: %d, larger %d, hidden %d\n", what, r, out.cbData > size, size < 8 || !same(out.pbData + out.cbData - size, data, size));
    r = CryptUnprotectData(&out, &told, secret ? &more : NULL, NULL, NULL, CRYPTPROTECT_UI_FORBIDDEN, &again);
    say("  opened %d, %d bytes, the same %d, [%S]\n", r, again.cbData, again.cbData == size && same(again.pbData, data, size), told);
    LocalFree(told);
    LocalFree(again.pbData);
    SetLastError(0);
    r = CryptUnprotectData(&out, NULL, &wrong, NULL, NULL, 0, &again);
    say("  another secret %d, error %d\n", r, GetLastError());
    out.pbData[out.cbData - 1] ^= 1;
    r = CryptUnprotectData(&out, NULL, secret ? &more : NULL, NULL, NULL, 0, &again);
    say("  changed %d, error %d\n", r, GetLastError());
    out.cbData = 10;
    r = CryptUnprotectData(&out, NULL, NULL, NULL, NULL, 0, &again);
    say("  cut short %d, error %d\n", r, GetLastError());
    LocalFree(out.pbData);
}

// What a run before sealed opens again: the first run keeps it in a file.
static void later(void) {
    static BYTE kept[1000];
    DWORD n = 0;
    CreateDirectoryA("C:\\kept", NULL);
    HANDLE f = CreateFileA("C:\\kept\\sealed.bin", GENERIC_READ, 0, NULL, OPEN_EXISTING, 0, NULL);
    DATA_BLOB out = { 0, NULL };
    if (f == INVALID_HANDLE_VALUE) {
        DATA_BLOB in = { 14, (BYTE *)"for a next run" };
        CryptProtectData(&in, L"kept", NULL, NULL, NULL, 0, &out);
        f = CreateFileA("C:\\kept\\sealed.bin", GENERIC_WRITE, 0, NULL, CREATE_NEW, 0, NULL);
        WriteFile(f, out.pbData, out.cbData, &n, NULL);
        say("sealed for later\n");
    } else {
        ReadFile(f, kept, sizeof kept, &n, NULL);
        DATA_BLOB in = { n, kept };
        BOOL r = CryptUnprotectData(&in, NULL, NULL, NULL, NULL, 0, &out);
        say("from before: %d, %d\n", r, r && out.cbData == 14 && same(out.pbData, "for a next run", 14));
    }
    CloseHandle(f);
}

void start(void) {
    static BYTE large[100000], copy[48];
    out = GetStdHandle(STD_OUTPUT_HANDLE);
    const char *line = GetCommandLineA();
    if (lstrlenA(line) > 6 && !lstrcmpA(line + lstrlenA(line) - 6, " again")) { later(); DeleteFileA("C:\\kept\\sealed.bin"); ExitProcess(0); }
    for (int i = 0; i < (int)sizeof large; i++) large[i] = (BYTE)(i * 31 + i / 256);
    seal("text", "a password of someone", 21, L"a description", NULL);
    seal("with a secret", "a password of someone", 21, NULL, "the program's own");
    seal("large", large, sizeof large, L"", "x");
    seal("nothing", "", 0, NULL, NULL);
    for (DWORD flags = 0; flags < 3; flags++) {
        memcpy(copy, large, 48);
        BOOL r = CryptProtectMemory(copy, 48, flags);
        int hidden = !same(copy, large, 48);
        BOOL back = CryptUnprotectMemory(copy, 48, flags);
        say("memory %d: %d, hidden %d, back %d, the same %d\n", flags, r, hidden, back, same(copy, large, 48));
    }
    SetLastError(0);
    BOOL r = CryptProtectMemory(copy, 15, 0);
    say("15 bytes: %d, error %d\n", r, GetLastError());
    later();
    // Another process of the container has the same key.
    char self[MAX_PATH], next[MAX_PATH + 20];
    STARTUPINFOA si = { sizeof si };
    PROCESS_INFORMATION pi;
    GetModuleFileNameA(NULL, self, MAX_PATH);
    wsprintfA(next, "\"%s\" again", self);
    if (CreateProcessA(NULL, next, NULL, NULL, FALSE, 0, NULL, NULL, &si, &pi)) WaitForSingleObject(pi.hProcess, 60000);
    ExitProcess(0);
}
