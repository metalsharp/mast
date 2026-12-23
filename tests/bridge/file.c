// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only

// What a bridge gives as a file of Windows' kind (`program` in bridge.conf): file.exe SIZE has System32's mbiother.dll
// loaded from there and that long; file.exe trust FILE CODE has WinVerifyTrust answer that for the file.
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <windows.h>
#include <softpub.h>
#include <wintrust.h>

int wmain(int argc, wchar_t **argv) {
    if (argc == 4 && !wcscmp(argv[1], L"trust")) {
        WINTRUST_FILE_INFO file = { .cbStruct = sizeof file, .pcwszFilePath = argv[2] };
        WINTRUST_DATA data = { .cbStruct = sizeof data, .dwUIChoice = WTD_UI_NONE, .dwUnionChoice = WTD_CHOICE_FILE, .pFile = &file };
        GUID action = WINTRUST_ACTION_GENERIC_VERIFY_V2;
        unsigned long got = WinVerifyTrust(NULL, &action, &data);
        printf("%ls: %08lx\n", argv[2], got);
        return got != wcstoul(argv[3], NULL, 16);
    }
    if (argc != 2) return 2;
    const wchar_t *path = L"C:\\Windows\\System32\\mbiother.dll";
    wchar_t own[MAX_PATH] = L"";
    HMODULE dll = LoadLibraryW(L"mbiother.dll");
    int64_t (*added)(int64_t, int64_t) = (void *)GetProcAddress(dll, "Added");
    GetModuleFileNameW(dll, own, MAX_PATH);
    HANDLE file = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);
    DWORD size = GetFileSize(file, NULL);
    long long got = added ? added(5, 2) : -1;
    printf("%ls, %lu bytes, Added %lld\n", own, size, got);
    return got != 3 || _wcsicmp(own, path) || size != wcstoul(argv[1], NULL, 10);
}
