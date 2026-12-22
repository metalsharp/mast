// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// C:\Windows\Fonts: the Mac's fonts are there to list and read; what a program changes there is its own copy.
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
static DWORD start_of(const char *path) {
    HANDLE f = CreateFileA(path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);
    DWORD b = 0, n = 0;
    if (f == INVALID_HANDLE_VALUE) return 0;
    ReadFile(f, &b, 4, &n, NULL);
    CloseHandle(f);
    return b;
}
static int listed(const char *pattern, const char *name) {
    WIN32_FIND_DATAA d;
    int n = 0;
    HANDLE h = FindFirstFileA(pattern, &d);
    if (h == INVALID_HANDLE_VALUE) return 0;
    do if (!name || !lstrcmpiA(d.cFileName, name)) n++; while (FindNextFileA(h, &d));
    FindClose(h);
    return n;
}
void start(void) {
    say("folder %d\n", (GetFileAttributesA("C:\\Windows\\Fonts") & FILE_ATTRIBUTE_DIRECTORY) != 0);
    say("arial.ttf %08lx, arialbd.ttf %08lx, ARIAL.TTF %d\n", start_of("C:\\Windows\\Fonts\\arial.ttf"), start_of("c:\\windows\\fonts\\arialbd.ttf"),
        start_of("C:\\WINDOWS\\FONTS\\ARIAL.TTF") == start_of("C:\\Windows\\Fonts\\arial.ttf"));
    say("many %d, arial once %d, arialbd %d\n", listed("C:\\Windows\\Fonts\\*.tt?", NULL) > 50, listed("C:\\Windows\\Fonts\\*", "arial.ttf"), listed("C:\\Windows\\Fonts\\arialbd.ttf", NULL));
    say("none %lx, ", GetFileAttributesA("C:\\Windows\\Fonts\\no such.ttf")); say("error %lu\n", GetLastError());
    say("deeper %lx, ", GetFileAttributesA("C:\\Windows\\Fonts\\arial.ttf\\x")); say("error %lu\n", GetLastError());
    // A program's own font, and one of the Mac's that it writes over and then deletes.
    HANDLE f = CreateFileA("C:\\Windows\\Fonts\\verdana.ttf", GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, 0, NULL);
    DWORD n = 0;
    say("write %d ", f != INVALID_HANDLE_VALUE && WriteFile(f, "mine", 4, &n, NULL)); CloseHandle(f);
    say("reads %08lx, listed %d\n", start_of("C:\\Windows\\Fonts\\Verdana.ttf"), listed("C:\\Windows\\Fonts\\*", "verdana.ttf"));
    say("delete %d, ", DeleteFileA("C:\\Windows\\Fonts\\verdana.ttf"));
    say("then %lx, listed %d\n", GetFileAttributesA("C:\\Windows\\Fonts\\verdana.ttf"), listed("C:\\Windows\\Fonts\\*", "verdana.ttf"));
    say("copy %d ", CopyFileA("C:\\Windows\\Fonts\\georgia.ttf", "C:\\Windows\\Fonts\\own.ttf", TRUE));
    say("reads %08lx, ", start_of("C:\\Windows\\Fonts\\own.ttf"));
    say("delete %d\n", DeleteFileA("C:\\Windows\\Fonts\\own.ttf"));
    ExitProcess(0);
}
