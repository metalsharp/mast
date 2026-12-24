// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// mono-ARCH.exe PROGRAM ARGUMENT...: runs a .NET program with the image's bin/libmono-2.0-ARCH.dll. Mono's own mono.exe
// wants that DLL under another name, and both widths can't have it in one folder. The program is in the image's top
// folder, because a program sees its own folder as a drive and nothing above it. The runtime finds the class library
// from where its DLL is. It ends with the program's exit code, or with 125 and the reason.

#include <stdio.h>
#include <stdlib.h>
#include <windows.h>

#ifdef _WIN64
#define LIBRARY L"bin\\libmono-2.0-x86_64.dll"
#else
#define LIBRARY L"bin\\libmono-2.0-x86.dll"
#endif

typedef int(__cdecl *mono_main_t)(int argc, char *argv[]);

int wmain(int argc, wchar_t **wide)
{
    wchar_t path[1024];
    DWORD length = GetModuleFileNameW(NULL, path, 1000);
    while (length && path[length - 1] != '\\') length--;
    wcscpy(path + length, LIBRARY);
    HMODULE library = LoadLibraryExW(path, NULL, LOAD_WITH_ALTERED_SEARCH_PATH);
    if (!library) {
        fwprintf(stderr, L"mono: can't load %ls: error %lu\n", path, GetLastError());
        return 125;
    }
    mono_main_t mono_main = (mono_main_t)(void *)GetProcAddress(library, "mono_main");
    if (!mono_main) {
        fprintf(stderr, "mono: no mono_main: error %lu\n", GetLastError());
        return 125;
    }
    // The runtime wants its arguments in UTF-8.
    char **arguments = calloc(argc + 1, sizeof *arguments);
    for (int i = 0; i < argc; i++) {
        int size = WideCharToMultiByte(CP_UTF8, 0, wide[i], -1, NULL, 0, NULL, NULL);
        arguments[i] = malloc(size);
        WideCharToMultiByte(CP_UTF8, 0, wide[i], -1, arguments[i], size, NULL, NULL);
    }
    return mono_main(argc, arguments);
}
