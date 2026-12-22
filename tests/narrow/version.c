// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// Asking for a file's version runs none of its code, and the shell's folders are those of this kind of program.
#include <windows.h>
#include <shlobj.h>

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

void start(void) {
    out = GetStdHandle(STD_OUTPUT_HANDLE);
    char self[300], copy[300], path[300], wanted[300];
    DWORD zero = 5, n;
    GetModuleFileNameA(NULL, self, sizeof self);
    GetTempPathA(sizeof copy, copy);
    lstrcatA(copy, "asked.exe");
    if (!lstrcmpiA(self + lstrlenA(self) - 9, "asked.exe")) { say("the file's own code ran\n"); ExitProcess(1); }
    say("copied %d\n", CopyFileA(self, copy, FALSE));
    n = GetFileVersionInfoSizeA(copy, &zero);
    say("without a version: %lu, error %lu, %lu\n", n, GetLastError(), zero);
    n = GetFileVersionInfoSizeA("C:\\no such file.exe", &zero);
    say("no file: %lu, error %lu\n", n, GetLastError());
    say("not loaded: %d\n", GetModuleHandleA("asked.exe") == NULL);
    say("deleted %d\n", DeleteFileA(copy));
    n = SHGetFolderPathA(NULL, CSIDL_PROGRAM_FILES, NULL, 0, path);
    GetEnvironmentVariableA("ProgramFiles", wanted, sizeof wanted);
    say("programs %lx, %d\n", n, !lstrcmpA(path, wanted));
    n = SHGetFolderPathA(NULL, CSIDL_PROGRAM_FILES_COMMON, NULL, 0, path);
    GetEnvironmentVariableA("CommonProgramFiles", wanted, sizeof wanted);
    say("common %lx, %d\n", n, !lstrcmpA(path, wanted));
    n = SHGetFolderPathA(NULL, CSIDL_PROGRAM_FILESX86, NULL, 0, path);
    say("x86 %lx, %s\n", n, path);
    ExitProcess(0);
}
