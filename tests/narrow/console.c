// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// A console program without a C runtime, for both kinds of processes: what it prints is the same but for the last lines.
#include <windows.h>

static HANDLE out;
static void say(const char *format, ...) {
    char text[512];
    DWORD did;
    va_list list;
    va_start(list, format);
    int n = wvsprintfA(text, format, list);
    va_end(list);
    WriteFile(out, text, n, &did, NULL);
}
static volatile LONG ran;
static DWORD WINAPI other(void *given) { InterlockedExchangeAdd(&ran, (LONG)(INT_PTR)given); return 77; }

static LONG CALLBACK handler(EXCEPTION_POINTERS *p) {
    if (p->ExceptionRecord->ExceptionCode != 0xE0001234) return EXCEPTION_CONTINUE_SEARCH;
    ran += (LONG)p->ExceptionRecord->ExceptionInformation[1];
    return EXCEPTION_CONTINUE_EXECUTION;
}

void start(void) {
    out = GetStdHandle(STD_OUTPUT_HANDLE);
    say("hello %d %s %ls %08X\r\n", -5, "text", L"wide", 0xBEEF);
    char *block = VirtualAlloc(NULL, 1 << 20, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
    block[5] = 9;
    MEMORY_BASIC_INFORMATION info;
    say("query %d %X %X %X\r\n", (int)sizeof info, (int)VirtualQuery(block, &info, sizeof info), (int)info.RegionSize, (int)info.Protect);
    say("free %d\r\n", (int)VirtualFree(block, 0, MEM_RELEASE));
    HANDLE thread = CreateThread(NULL, 0, other, (void *)(INT_PTR)21, 0, NULL);
    DWORD code = 0, waited = WaitForSingleObject(thread, 5000);
    GetExitCodeThread(thread, &code);
    say("thread %d %d %d\r\n", (int)waited, (int)code, (int)ran);
    CloseHandle(thread);
    void *h = AddVectoredExceptionHandler(1, handler);
    ULONG_PTR given[2] = {1, 100};
    RaiseException(0xE0001234, 0, 2, given);
    RemoveVectoredExceptionHandler(h);
    say("raised %d\r\n", (int)ran);
    SetLastError(1234);
    say("error %d\r\n", (int)GetLastError());
    HMODULE k = GetModuleHandleW(L"kernel32.dll");
    say("found %d %d\r\n", GetProcAddress(k, "CreateFileW") != NULL, GetProcAddress(k, "NoSuchThing") != NULL);
    char path[MAX_PATH], temp[MAX_PATH];
    GetTempPathA(MAX_PATH, temp);
    wsprintfA(path, "%smast-narrow.txt", temp);
    HANDLE f = CreateFileA(path, GENERIC_READ | GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    DWORD did = 0;
    WriteFile(f, "0123456789", 10, &did, NULL);
    LARGE_INTEGER size = {0}, move;
    GetFileSizeEx(f, &size);
    move.QuadPart = -3;
    SetFilePointerEx(f, move, &size, FILE_END);
    char back[8] = {0};
    ReadFile(f, back, 3, &did, NULL);
    CloseHandle(f);
    WIN32_FIND_DATAA found;
    HANDLE search = FindFirstFileA(path, &found);
    say("file %d %d %s %d %s\r\n", (int)did, (int)size.QuadPart, back, (int)found.nFileSizeLow, found.cFileName);
    FindClose(search);
    DeleteFileA(path);
    LONGLONG big = 0x123456789ALL;
    say("64 bits %d %d\r\n", MulDiv(1000, 2000, 3), (int)(big / 1000003));
    SYSTEM_INFO system;
    GetNativeSystemInfo(&system);
    BOOL thin = FALSE;
    IsWow64Process(GetCurrentProcess(), &thin);
    char variable[64] = "none", folder[MAX_PATH];
    GetEnvironmentVariableA("PROCESSOR_ARCHITEW6432", variable, 64);
    GetSystemWow64DirectoryA(folder, MAX_PATH);
    say("native %d, wow64 %d, %s, %s, pointers of %d\r\n", system.wProcessorArchitecture, thin, variable, folder, (int)sizeof(void *));
    ExitProcess(42);
}
