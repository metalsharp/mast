/* Copyright 2026 MetalSharp
 * SPDX-License-Identifier: AGPL-3.0-only
 *
 * ending.c: what goes wrong while a program ends. With -DLIBRARY it is a DLL that reads memory which is gone when it hears that the
 * process ends. The program loads that and ends with 7: that is the code, whatever the DLL did. As "stack", in 32 bits, it first gives up
 * the part of its stack where its exception handlers are. As "memory" it asks for shared memory with no handle at all. As "own" it tries
 * to delete all in its folder, as a game does whose settings are missing: the program and its DLL stay, and a DLL may go once it is free.
 */
#include <windows.h>
#include <stdio.h>
#include <string.h>

#ifdef LIBRARY
BOOL WINAPI DllMain(HINSTANCE h, DWORD why, LPVOID ends) {
    static volatile int *page;
    (void)h;
    if (why == DLL_PROCESS_ATTACH) page = VirtualAlloc(NULL, 4096, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
    if (why == DLL_PROCESS_DETACH && ends) {
        VirtualFree((void *)page, 0, MEM_RELEASE);
        printf("ends\n"); fflush(stdout);
        *page += 1;
        printf("not gone\n"); fflush(stdout);
    }
    return TRUE;
}
#else
int main(int count, char **words) {
    const char *how = count > 1 ? words[1] : "";
    if (!strcmp(how, "memory")) {
        HANDLE h = CreateFileMappingA(NULL, NULL, PAGE_READWRITE, 0, 0x1000, "mast ending"), again = OpenFileMappingA(FILE_MAP_READ, FALSE, "mast ending");
        int *one = h ? MapViewOfFile(h, FILE_MAP_WRITE, 0, 0, 0) : NULL, *two = again ? MapViewOfFile(again, FILE_MAP_READ, 0, 0, 0) : NULL;
        if (one) *one = 42;
        printf("%d\n", two ? *two : -1);
        SetLastError(0);
        h = CreateFileMappingA(NULL, NULL, PAGE_READWRITE, 0, 0, NULL);
        printf("%d %lu\n", h != NULL, GetLastError());
        return 0;
    }
    HMODULE dll = LoadLibraryA("ending.dll");
    if (!dll) return 1;
    if (!strcmp(how, "own")) {
        HANDLE h;
        BOOL gone;
        gone = DeleteFileA("ending.exe"); printf("%d %lu ", gone, GetLastError());
        gone = DeleteFileA("ending.dll"); printf("%d %lu ", gone, GetLastError());
        h = CreateFileA("ending.exe", GENERIC_READ | DELETE, 7, NULL, OPEN_EXISTING, FILE_FLAG_DELETE_ON_CLOSE, NULL);
        printf("%d ", h != INVALID_HANDLE_VALUE);
        printf("%d ", CopyFileA("ending.dll", "other.dll", FALSE));
        printf("%d ", MoveFileExA("other.dll", "ending.dll", MOVEFILE_REPLACE_EXISTING));
        /* Moving it away is allowed, which is how programs renew themselves. */
        printf("%d %d ", MoveFileA("ending.dll", "old.dll"), DeleteFileA("old.dll"));
        FreeLibrary(dll);
        printf("%d %d\n", DeleteFileA("old.dll"), MoveFileA("other.dll", "ending.dll"));
        return 0;
    }
#ifdef __i386__
    if (!strcmp(how, "stack")) {
        /* A frame without a handler, as one looks whose place was used for something else. */
        static DWORD zero;
        DWORD *frame = _alloca(64);
        frame[0] = __readfsdword(0); frame[1] = zero;
        __writefsdword(0, (DWORD)(ULONG_PTR)frame);
        ExitProcess(7);
    }
#endif
    ExitProcess(7);
}
#endif
