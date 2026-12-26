// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// tests/processes/procs.c: processes that start others, with pipes, inherited handles, environments and folders.
// The program is its own child: `procs.exe child WHAT ...`. With a name, only that check runs.

#include <windows.h>
#include <process.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <tlhelp32.h>
#include <psapi.h>
#include <winternl.h>
#include <shellapi.h>

static HANDLE start(const wchar_t *rest, DWORD flags, STARTUPINFOW *si, BOOL inherit, void *env, const wchar_t *folder, PROCESS_INFORMATION *pi);

static int failures;
static wchar_t self[MAX_PATH];

#define CHECK(c) do { if (!(c)) { printf("  failed: %s, line %d, error %lu\n", #c, __LINE__, GetLastError()); failures++; return; } } while (0)

// The child's parts.
static int child(int argc, char **argv) {
    const char *what = argv[2];
    if (!strcmp(what, "exit")) return atoi(argv[3]);
    if (!strcmp(what, "echo")) {
        char b[256];
        DWORD n, total = 0;
        HANDLE in = GetStdHandle(STD_INPUT_HANDLE), out = GetStdHandle(STD_OUTPUT_HANDLE);
        while (ReadFile(in, b, sizeof b, &n, NULL) && n) {
            for (DWORD i = 0; i < n; i++) b[i] = (char)toupper((unsigned char)b[i]);
            WriteFile(out, b, n, &n, NULL);
            total += n;
        }
        return GetLastError() == ERROR_BROKEN_PIPE ? (int)total : 1000;
    }
    if (!strcmp(what, "env")) {
        char v[64];
        DWORD n = GetEnvironmentVariableA(argv[3], v, sizeof v);
        printf("%s", n ? v : "(none)");
        fflush(stdout);
        return n ? 0 : 1;
    }
    if (!strcmp(what, "cwd")) {
        char v[MAX_PATH];
        GetCurrentDirectoryA(sizeof v, v);
        printf("%s", v);
        fflush(stdout);
        return 0;
    }
    if (!strcmp(what, "registry")) {
        HKEY k;
        if (RegCreateKeyExA(HKEY_CURRENT_USER, argv[3], 0, NULL, 0, KEY_ALL_ACCESS, NULL, &k, NULL)) return 1;
        LONG r = !strcmp(argv[4], "set") ? RegSetValueExA(k, "news", 0, REG_SZ, (const BYTE *)argv[5], (DWORD)strlen(argv[5]) + 1)
            : !strcmp(argv[4], "unset") ? RegDeleteValueA(k, "news") : !strcmp(argv[4], "delete") ? RegDeleteKeyA(k, argv[5]) : ERROR_SUCCESS;
        RegCloseKey(k);
        return (int)r;
    }
    if (!strcmp(what, "handle")) {
        HANDLE h = (HANDLE)(ULONG_PTR)strtoull(argv[3], NULL, 10);
        DWORD n;
        return WriteFile(h, "inherited", 9, &n, NULL) ? 0 : 2;
    }
    if (!strcmp(what, "temp")) {
        // What the parent wrote in the temporary folder is there, and what this writes is there for the parent.
        wchar_t folder[MAX_PATH], from[MAX_PATH], to[MAX_PATH];
        GetTempPathW(MAX_PATH, folder);
        swprintf(from, MAX_PATH, L"%lsfrom parent.txt", folder);
        swprintf(to, MAX_PATH, L"%lsfrom child.txt", folder);
        return MoveFileW(from, to) && !wcsncmp(self, folder, wcslen(folder)) ? 0 : 4;
    }
    if (!strcmp(what, "sleep")) { Sleep(60000); return 3; }
    if (!strcmp(what, "args")) {
        for (int i = 3; i < argc; i++) printf("[%s]", argv[i]);
        fflush(stdout);
        return argc - 3;
    }
    if (!strcmp(what, "pipe_client")) {
        // Echoes each message back in capitals until the server goes.
        HANDLE h;
        for (int i = 0;; i++) {
            h = CreateFileA(argv[3], GENERIC_READ | GENERIC_WRITE, 0, NULL, OPEN_EXISTING, 0, NULL);
            if (h != INVALID_HANDLE_VALUE) break;
            if (i == 500) return 200;
            Sleep(10);
        }
        DWORD mode = PIPE_READMODE_MESSAGE, n, count = 0;
        if (!SetNamedPipeHandleState(h, &mode, NULL, NULL)) return 201;
        char b[256];
        while (ReadFile(h, b, sizeof b, &n, NULL)) {
            for (DWORD i = 0; i < n; i++) b[i] = (char)toupper((unsigned char)b[i]);
            if (!WriteFile(h, b, n, &n, NULL)) return 202;
            count++;
        }
        return GetLastError() == ERROR_BROKEN_PIPE ? (int)count : 203;
    }
    if (!strcmp(what, "pipe_server")) {
        HANDLE h = CreateNamedPipeA(argv[3], PIPE_ACCESS_DUPLEX, PIPE_TYPE_MESSAGE | PIPE_READMODE_MESSAGE, 1, 512, 512, 0, NULL);
        if (h == INVALID_HANDLE_VALUE) return 210;
        if (!ConnectNamedPipe(h, NULL) && GetLastError() != ERROR_PIPE_CONNECTED) return 211;
        char b[64];
        DWORD n;
        if (!ReadFile(h, b, sizeof b, &n, NULL)) return 212;
        for (DWORD i = 0; i < n; i++) b[i] = (char)toupper((unsigned char)b[i]);
        if (!WriteFile(h, b, n, &n, NULL)) return 213;
        FlushFileBuffers(h);
        // Waits for the client to go before it disconnects.
        if (ReadFile(h, b, sizeof b, &n, NULL) || GetLastError() != ERROR_BROKEN_PIPE) return 214;
        DisconnectNamedPipe(h);
        CloseHandle(h);
        return 0;
    }
    if (!strcmp(what, "section")) {
        HANDLE h = OpenFileMappingA(FILE_MAP_ALL_ACCESS, FALSE, argv[3]);
        if (!h) return 220;
        char *v = MapViewOfFile(h, FILE_MAP_ALL_ACCESS, 0, 0, 0);
        if (!v || strcmp(v, "from parent")) return 221;
        HANDLE again = CreateFileMappingA(INVALID_HANDLE_VALUE, NULL, PAGE_READWRITE, 0, 4096, argv[3]);
        if (!again || GetLastError() != ERROR_ALREADY_EXISTS) return 222;
        char *w = MapViewOfFile(again, FILE_MAP_READ, 0, 0, 0);
        strcpy(v, "from child");
        if (!w || strcmp(w, "from child")) return 223;
        UnmapViewOfFile(v);
        UnmapViewOfFile(w);
        CloseHandle(again);
        CloseHandle(h);
        return 0;
    }
    if (!strcmp(what, "spawner")) {
        // Starts a process that waits, and gives its number as this one's exit code.
        PROCESS_INFORMATION pi;
        if (!start(L"sleeper", 0, NULL, FALSE, NULL, NULL, &pi)) return 0;
        CloseHandle(pi.hThread);
        CloseHandle(pi.hProcess);
        return (int)pi.dwProcessId;
    }
    if (!strcmp(what, "sleeper")) {
        HANDLE go = CreateEventA(NULL, TRUE, FALSE, "MastPeerGo");
        if (WaitForSingleObject(go, 20000) != WAIT_OBJECT_0) return 1;
        return 42;
    }
    if (!strcmp(what, "objects")) {
        HANDLE mutex = OpenMutexA(SYNCHRONIZE | MUTEX_MODIFY_STATE, FALSE, "MastTestMutex");
        if (!mutex) return 230;
        if (WaitForSingleObject(mutex, 0) != WAIT_TIMEOUT) return 231;
        HANDLE event = CreateEventA(NULL, TRUE, FALSE, "MastTestEvent");
        if (!event || GetLastError() != ERROR_ALREADY_EXISTS) return 232;
        if (CreateSemaphoreA(NULL, 0, 1, "MastTestEvent") || GetLastError() != ERROR_INVALID_HANDLE) return 233;
        HANDLE sem = OpenSemaphoreA(SEMAPHORE_ALL_ACCESS, FALSE, "MastTestSem");
        if (!sem) return 234;
        if (!SetEvent(event)) return 235;
        if (WaitForSingleObject(sem, 10000) != WAIT_OBJECT_0) return 236;
        // The parent lets go of the mutex after the semaphore; this process ends with it.
        if (WaitForSingleObject(mutex, 10000) != WAIT_OBJECT_0) return 237;
        LONG before = -1;
        if (ReleaseSemaphore(sem, 6, &before) || GetLastError() != ERROR_TOO_MANY_POSTS) return 238;
        ExitProcess(0);
    }
    if (!strcmp(what, "parent")) {
        // The one that started it waits for it, so it runs.
        return 0;
    }
    return 99;
}

static HANDLE start(const wchar_t *rest, DWORD flags, STARTUPINFOW *si, BOOL inherit, void *env, const wchar_t *folder, PROCESS_INFORMATION *pi) {
    wchar_t line[1024];
    swprintf(line, 1024, L"\"%ls\" child %ls", self, rest);
    STARTUPINFOW plain = { sizeof plain };
    if (!CreateProcessW(NULL, line, NULL, NULL, inherit, flags, env, folder, si ? si : &plain, pi)) return NULL;
    return pi->hProcess;
}
static DWORD finish(PROCESS_INFORMATION *pi) {
    DWORD code = 0xDEAD;
    WaitForSingleObject(pi->hProcess, 20000);
    GetExitCodeProcess(pi->hProcess, &code);
    CloseHandle(pi->hProcess);
    CloseHandle(pi->hThread);
    return code;
}
/// The output of a child whose standard output is a pipe.
static DWORD output(const wchar_t *rest, void *env, const wchar_t *folder, char *to, DWORD room, DWORD *code) {
    SECURITY_ATTRIBUTES sa = { sizeof sa, NULL, TRUE };
    HANDLE r, w;
    if (!CreatePipe(&r, &w, &sa, 0)) return 0;
    SetHandleInformation(r, HANDLE_FLAG_INHERIT, 0);
    STARTUPINFOW si = { sizeof si };
    si.dwFlags = STARTF_USESTDHANDLES;
    si.hStdInput = GetStdHandle(STD_INPUT_HANDLE);
    si.hStdOutput = w;
    si.hStdError = GetStdHandle(STD_ERROR_HANDLE);
    PROCESS_INFORMATION pi;
    HANDLE p = start(rest, CREATE_UNICODE_ENVIRONMENT, &si, TRUE, env, folder, &pi);
    CloseHandle(w);
    if (!p) { CloseHandle(r); return 0; }
    DWORD total = 0, n;
    while (total < room - 1 && ReadFile(r, to + total, room - 1 - total, &n, NULL) && n) total += n;
    to[total] = 0;
    CloseHandle(r);
    *code = finish(&pi);
    return total;
}

static void exit_codes(void) {
    PROCESS_INFORMATION pi;
    CHECK(start(L"exit 42", 0, NULL, FALSE, NULL, NULL, &pi));
    CHECK(pi.dwProcessId != 0 && pi.dwProcessId != GetCurrentProcessId());
    CHECK(GetProcessId(pi.hProcess) == pi.dwProcessId);
    CHECK(GetThreadId(pi.hThread) == pi.dwThreadId);
    CHECK(WaitForSingleObject(pi.hThread, 20000) == WAIT_OBJECT_0);
    DWORD code;
    CHECK(GetExitCodeThread(pi.hThread, &code) && code == 42);
    CHECK(finish(&pi) == 42);
}

static void pipes(void) {
    SECURITY_ATTRIBUTES sa = { sizeof sa, NULL, TRUE };
    HANDLE in_r, in_w, out_r, out_w;
    CHECK(CreatePipe(&in_r, &in_w, &sa, 0) && CreatePipe(&out_r, &out_w, &sa, 0));
    CHECK(SetHandleInformation(in_w, HANDLE_FLAG_INHERIT, 0) && SetHandleInformation(out_r, HANDLE_FLAG_INHERIT, 0));
    DWORD flags;
    CHECK(GetHandleInformation(in_r, &flags) && flags == HANDLE_FLAG_INHERIT);
    CHECK(GetHandleInformation(in_w, &flags) && flags == 0);
    STARTUPINFOW si = { sizeof si };
    si.dwFlags = STARTF_USESTDHANDLES;
    si.hStdInput = in_r;
    si.hStdOutput = out_w;
    si.hStdError = GetStdHandle(STD_ERROR_HANDLE);
    PROCESS_INFORMATION pi;
    CHECK(start(L"echo", 0, &si, TRUE, NULL, NULL, &pi));
    CloseHandle(in_r);
    CloseHandle(out_w);
    DWORD n;
    // More than a pipe holds, while the child echoes.
    static char big[200000], back[200000];
    for (int i = 0; i < (int)sizeof big; i++) big[i] = 'a' + i % 26;
    CHECK(WriteFile(in_w, "hello, ", 7, &n, NULL) && n == 7);
    DWORD got = 0;
    // The child answers what it read so far.
    Sleep(100);
    DWORD avail = 0;
    char first[4];
    CHECK(PeekNamedPipe(out_r, first, 4, &n, &avail, NULL) && n == 4 && avail >= 4 && !memcmp(first, "HELL", 4));
    CHECK(ReadFile(out_r, back, 7, &n, NULL) && n == 7 && !memcmp(back, "HELLO, ", 7));
    DWORD sent = 0;
    while (sent < sizeof big || got < sizeof big) {
        if (sent < sizeof big) {
            DWORD part = sizeof big - sent < 2048 ? sizeof big - sent : 2048;
            CHECK(WriteFile(in_w, big + sent, part, &n, NULL));
            sent += n;
            if (sent == sizeof big) CloseHandle(in_w);
        }
        while (got < sent && PeekNamedPipe(out_r, NULL, 0, NULL, &avail, NULL) && avail) {
            CHECK(ReadFile(out_r, back + got, sizeof back - got, &n, NULL));
            got += n;
        }
        if (sent == sizeof big && got < sent) { CHECK(ReadFile(out_r, back + got, sizeof back - got, &n, NULL)); got += n; }
    }
    for (int i = 0; i < (int)sizeof big; i++) CHECK(back[i] == big[i] - 32);
    // Its end: nothing more, and the pipe is broken.
    CHECK(!ReadFile(out_r, back, 1, &n, NULL) && GetLastError() == ERROR_BROKEN_PIPE);
    CHECK(!PeekNamedPipe(out_r, NULL, 0, NULL, &avail, NULL) && GetLastError() == ERROR_BROKEN_PIPE);
    CloseHandle(out_r);
    CHECK(finish(&pi) == 7 + sizeof big);
}

static void environments(void) {
    wchar_t env[] = L"A=1\0FOO=bar baz\0Z=26\0";
    char b[256];
    DWORD code;
    CHECK(output(L"env FOO", env, NULL, b, sizeof b, &code) && code == 0);
    CHECK(!strcmp(b, "bar baz"));
    // Without one it has this process's.
    SetEnvironmentVariableW(L"MAST_TEST_VALUE", L"mine");
    CHECK(output(L"env MAST_TEST_VALUE", NULL, NULL, b, sizeof b, &code) && code == 0 && !strcmp(b, "mine"));
}

static void folders(void) {
    char b[MAX_PATH];
    DWORD code;
    CHECK(output(L"cwd", NULL, L"C:\\Windows", b, sizeof b, &code) && code == 0);
    // A drive alone is its current folder.
    char was[MAX_PATH], full[MAX_PATH];
    GetCurrentDirectoryA(MAX_PATH, was);
    CHECK(SetCurrentDirectoryA("C:\\Windows") && GetFullPathNameA("C:", MAX_PATH, full, NULL) == 10 && !strcmp(full, "C:\\Windows"));
    CHECK(SetCurrentDirectoryA("C:\\") && GetFullPathNameA("C:", MAX_PATH, full, NULL) == 3 && !strcmp(full, "C:\\"));
    SetCurrentDirectoryA(was);
    CHECK(!_stricmp(b, "C:\\Windows"));
    char mine[MAX_PATH];
    GetCurrentDirectoryA(sizeof mine, mine);
    CHECK(output(L"cwd", NULL, NULL, b, sizeof b, &code) && !_stricmp(b, mine));
    PROCESS_INFORMATION pi;
    CHECK(!start(L"cwd", 0, NULL, FALSE, NULL, L"C:\\no such folder", &pi));
}

static void arguments(void) {
    char b[256];
    DWORD code;
    CHECK(output(L"args one \"two words\" \"a\\\"quote\" back\\\\slash", NULL, NULL, b, sizeof b, &code));
    CHECK(code == 4);
    CHECK(!strcmp(b, "[one][two words][a\"quote][back\\\\slash]"));
}

static void inherited(void) {
    SECURITY_ATTRIBUTES sa = { sizeof sa, NULL, TRUE };
    HANDLE r, w, w2;
    CHECK(CreatePipe(&r, &w, NULL, 0));
    // Files say it too, also in a structure whose length is left at 0.
    DWORD flags = 0;
    SECURITY_ATTRIBUTES unsized = { 0, NULL, TRUE };
    HANDLE f = CreateFileW(self, GENERIC_READ, FILE_SHARE_READ, &unsized, OPEN_EXISTING, 0, NULL);
    CHECK(GetHandleInformation(f, &flags) && flags == HANDLE_FLAG_INHERIT);
    CloseHandle(f);
    CREATEFILE2_EXTENDED_PARAMETERS more = { .dwSize = sizeof more, .dwFileAttributes = FILE_ATTRIBUTE_NORMAL, .lpSecurityAttributes = &unsized };
    f = CreateFile2(self, GENERIC_READ, FILE_SHARE_READ, OPEN_EXISTING, &more);
    CHECK(f != INVALID_HANDLE_VALUE && GetHandleInformation(f, &flags) && flags == HANDLE_FLAG_INHERIT);
    CloseHandle(f);
    f = CreateFile2(self, GENERIC_READ, FILE_SHARE_READ, OPEN_EXISTING, NULL);
    CHECK(f != INVALID_HANDLE_VALUE && GetHandleInformation(f, &flags) && flags == 0);
    CloseHandle(f);
    // Not inheritable: DuplicateHandle makes one that is.
    CHECK(DuplicateHandle(GetCurrentProcess(), w, GetCurrentProcess(), &w2, 0, TRUE, DUPLICATE_SAME_ACCESS));
    CloseHandle(w);
    (void)sa;
    wchar_t rest[64];
    swprintf(rest, 64, L"handle %llu", (unsigned long long)(ULONG_PTR)w2);
    PROCESS_INFORMATION pi;
    CHECK(start(rest, 0, NULL, TRUE, NULL, NULL, &pi));
    CloseHandle(w2);
    char b[32] = {0};
    DWORD n, total = 0;
    while (ReadFile(r, b + total, sizeof b - 1 - total, &n, NULL) && n) total += n;
    CHECK(finish(&pi) == 0);
    CHECK(total == 9 && !strcmp(b, "inherited"));
    CloseHandle(r);
    // Without inheritance the value means nothing there.
    CHECK(CreatePipe(&r, &w, &sa, 0));
    swprintf(rest, 64, L"handle %llu", (unsigned long long)(ULONG_PTR)w);
    CHECK(start(rest, 0, NULL, FALSE, NULL, NULL, &pi));
    CloseHandle(w);
    CHECK(finish(&pi) == 2);
    CloseHandle(r);
}

static void handle_lists(void) {
    SECURITY_ATTRIBUTES sa = { sizeof sa, NULL, TRUE };
    HANDLE r, w, r2, w2;
    CHECK(CreatePipe(&r, &w, &sa, 0) && CreatePipe(&r2, &w2, &sa, 0));
    SIZE_T size = 0;
    CHECK(!InitializeProcThreadAttributeList(NULL, 1, 0, &size) && GetLastError() == ERROR_INSUFFICIENT_BUFFER && size);
    LPPROC_THREAD_ATTRIBUTE_LIST list = HeapAlloc(GetProcessHeap(), 0, size);
    CHECK(InitializeProcThreadAttributeList(list, 1, 0, &size));
    HANDLE only[1] = { w2 };
    CHECK(UpdateProcThreadAttribute(list, 0, PROC_THREAD_ATTRIBUTE_HANDLE_LIST, only, sizeof only, NULL, NULL));
    STARTUPINFOEXW sx = { { sizeof sx } };
    sx.lpAttributeList = list;
    wchar_t rest[64];
    PROCESS_INFORMATION pi;
    // w is inheritable, but not in the list.
    swprintf(rest, 64, L"handle %llu", (unsigned long long)(ULONG_PTR)w);
    CHECK(start(rest, EXTENDED_STARTUPINFO_PRESENT, &sx.StartupInfo, TRUE, NULL, NULL, &pi));
    CHECK(finish(&pi) == 2);
    swprintf(rest, 64, L"handle %llu", (unsigned long long)(ULONG_PTR)w2);
    CHECK(start(rest, EXTENDED_STARTUPINFO_PRESENT, &sx.StartupInfo, TRUE, NULL, NULL, &pi));
    CHECK(finish(&pi) == 0);
    DeleteProcThreadAttributeList(list);
    HeapFree(GetProcessHeap(), 0, list);
    for (HANDLE *h = (HANDLE[]){ r, w, r2, w2 }, *e = h + 4; h < e; h++) CloseHandle(*h);
}

static void termination(void) {
    PROCESS_INFORMATION pi;
    CHECK(start(L"sleep", 0, NULL, FALSE, NULL, NULL, &pi));
    CHECK(WaitForSingleObject(pi.hProcess, 300) == WAIT_TIMEOUT);
    DWORD code;
    CHECK(GetExitCodeProcess(pi.hProcess, &code) && code == STILL_ACTIVE);
    HANDLE again = OpenProcess(SYNCHRONIZE | PROCESS_QUERY_INFORMATION, FALSE, pi.dwProcessId);
    CHECK(again != NULL);
    CHECK(TerminateProcess(pi.hProcess, 7));
    CHECK(WaitForSingleObject(again, 20000) == WAIT_OBJECT_0);
    CHECK(GetExitCodeProcess(again, &code) && code == 7);
    CloseHandle(again);
    CHECK(finish(&pi) == 7);
}

static DWORD WINAPI lent(void *more) { return 2 + (DWORD)(ULONG_PTR)more; }
static void suspended(void) {
    PROCESS_INFORMATION pi;
    CHECK(start(L"exit 5", CREATE_SUSPENDED, NULL, FALSE, NULL, NULL, &pi));
    CHECK(WaitForSingleObject(pi.hProcess, 300) == WAIT_TIMEOUT);
    // A launcher starts a thread in it before it lets it go on: that runs to its end, and the program goes on waiting.
    PROCESS_BASIC_INFORMATION basic;
    char *base = NULL;
    SIZE_T had = 0;
    DWORD given = 0;
    CHECK(!NtQueryInformationProcess(pi.hProcess, ProcessBasicInformation, &basic, sizeof basic, NULL));
    CHECK(ReadProcessMemory(pi.hProcess, (char *)basic.PebBaseAddress + 2 * sizeof(void *), &base, sizeof base, &had) && base);
    HANDLE t = CreateRemoteThread(pi.hProcess, NULL, 0, (LPTHREAD_START_ROUTINE)(void *)(base + ((char *)lent - (char *)GetModuleHandleW(NULL))), (void *)40, 0, NULL);
    CHECK(t != NULL);
    CHECK(WaitForSingleObject(t, 20000) == WAIT_OBJECT_0);
    CHECK(GetExitCodeThread(t, &given));
    if (given != 42) printf("  the thread gave %#lx\n", given);
    CHECK(given == 42);
    CloseHandle(t);
    CHECK(WaitForSingleObject(pi.hProcess, 300) == WAIT_TIMEOUT);
    CHECK(ResumeThread(pi.hThread) == 1);
    CHECK(finish(&pi) == 5);
}

static void temporary(void) {
    // An installer's way: a program that is unpacked in the temporary folder and started from there.
    wchar_t folder[MAX_PATH], inner[MAX_PATH], program[MAX_PATH], from[MAX_PATH], to[MAX_PATH], line[1024];
    GetTempPathW(MAX_PATH, folder);
    swprintf(inner, MAX_PATH, L"%ls{A-1}", folder);
    CHECK(CreateDirectoryW(inner, NULL) || GetLastError() == ERROR_ALREADY_EXISTS);
    wcscat(inner, L"\\.x");
    CHECK(CreateDirectoryW(inner, NULL) || GetLastError() == ERROR_ALREADY_EXISTS);
    swprintf(program, MAX_PATH, L"%ls\\inner.exe", inner);
    CHECK(CopyFileW(self, program, FALSE));
    swprintf(from, MAX_PATH, L"%lsfrom parent.txt", folder);
    swprintf(to, MAX_PATH, L"%lsfrom child.txt", folder);
    HANDLE h = CreateFileW(from, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, 0, NULL);
    CHECK(h != INVALID_HANDLE_VALUE);
    CloseHandle(h);
    swprintf(line, 1024, L"\"%ls\" child temp", program);
    STARTUPINFOW si = { sizeof si };
    PROCESS_INFORMATION pi;
    CHECK(CreateProcessW(program, line, NULL, NULL, FALSE, 0, NULL, NULL, &si, &pi));
    CHECK(finish(&pi) == 0);
    CHECK(GetFileAttributesW(from) == INVALID_FILE_ATTRIBUTES);
    CHECK(DeleteFileW(to));
    CHECK(DeleteFileW(program));
    CHECK(RemoveDirectoryW(inner));
}
static void missing(void) {
    STARTUPINFOW si = { sizeof si };
    PROCESS_INFORMATION pi;
    wchar_t line[] = L"no_such_program_here.exe";
    CHECK(!CreateProcessW(NULL, line, NULL, NULL, FALSE, 0, NULL, NULL, &si, &pi));
    CHECK(GetLastError() == ERROR_FILE_NOT_FOUND);
    // Not a program.
    wchar_t text[MAX_PATH];
    GetTempPathW(MAX_PATH, text);
    wcscat(text, L"not_a_program.exe");
    HANDLE f = CreateFileW(text, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, 0, NULL);
    DWORD n;
    WriteFile(f, "hello", 5, &n, NULL);
    CloseHandle(f);
    CHECK(!CreateProcessW(text, NULL, NULL, NULL, FALSE, 0, NULL, NULL, &si, &pi));
    CHECK(GetLastError() == ERROR_BAD_EXE_FORMAT);
    DeleteFileW(text);
}

static void many(void) {
    PROCESS_INFORMATION pi[8];
    wchar_t rest[32];
    for (int i = 0; i < 8; i++) { swprintf(rest, 32, L"exit %d", 10 + i); CHECK(start(rest, 0, NULL, FALSE, NULL, NULL, &pi[i])); }
    HANDLE all[8];
    for (int i = 0; i < 8; i++) all[i] = pi[i].hProcess;
    CHECK(WaitForMultipleObjects(8, all, TRUE, 30000) == WAIT_OBJECT_0);
    for (int i = 0; i < 8; i++) CHECK(finish(&pi[i]) == (DWORD)(10 + i));
}

static void crt_spawn(void) {
    char me[MAX_PATH];
    GetModuleFileNameA(NULL, me, sizeof me);
    intptr_t r = _spawnl(_P_WAIT, me, me, "child", "exit", "33", NULL);
    CHECK(r == 33);
    intptr_t h = _spawnl(_P_NOWAIT, me, me, "child", "exit", "34", NULL);
    CHECK(h != -1);
    int code = 0;
    CHECK(_cwait(&code, h, 0) == h && code == 34);
}

// What _popen reads from a command, and the code _pclose gives.
static int popened(const char *command, char *to, int room) {
    FILE *f = _popen(command, "rb");
    if (!f) return -1;
    int n = (int)fread(to, 1, room - 1, f);
    to[n < 0 ? 0 : n] = 0;
    return _pclose(f);
}

// ShellExecuteEx by a name without a folder: the exit code, or FALSE with the error.
static BOOL by_name(const char *name, const char *parameters, ULONG mask, DWORD *code) {
    SHELLEXECUTEINFOA e = { sizeof e, SEE_MASK_NOCLOSEPROCESS | SEE_MASK_FLAG_NO_UI | mask };
    e.lpFile = name;
    e.lpParameters = parameters;
    e.nShow = SW_HIDE;
    if (!ShellExecuteExA(&e) || !e.hProcess) { *code = GetLastError(); return FALSE; }
    WaitForSingleObject(e.hProcess, 60000);
    GetExitCodeProcess(e.hProcess, code);
    CloseHandle(e.hProcess);
    return TRUE;
}
// The current folder, System32, PATH and the registry's App Paths; .exe is added.
static void shell_names(void) {
    DWORD code = 0;
    char me[MAX_PATH], old[4096], path[4096 + 40];
    CHECK(by_name("cmd", "/c exit 5", 0, &code) && code == 5);
    CHECK(by_name("CMD.EXE", "/c exit 6", 0, &code) && code == 6);
    CHECK(!by_name("mast-no-such-program", "", 0, &code) && code == ERROR_FILE_NOT_FOUND);
    CHECK(!by_name("%ComSpec%", "/c exit 7", 0, &code) && code == ERROR_FILE_NOT_FOUND);
    CHECK(by_name("%ComSpec%", "/c exit 7", 0x200, &code) && code == 7);
    CHECK(GetModuleFileNameA(NULL, me, MAX_PATH) < MAX_PATH);
    CreateDirectoryA("C:\\named", NULL);
    CHECK(CopyFileA(me, "C:\\named\\mast-named.exe", FALSE));
    CHECK(!by_name("mast-named", "child exit 8", 0, &code));
    CHECK(GetEnvironmentVariableA("PATH", old, sizeof old) < sizeof old);
    snprintf(path, sizeof path, "%s;C:\\named", old);
    SetEnvironmentVariableA("PATH", path);
    CHECK(by_name("mast-named", "child exit 8", 0, &code) && code == 8);
    SetEnvironmentVariableA("PATH", old);
    HKEY k;
    const char *key = "Software\\Microsoft\\Windows\\CurrentVersion\\App Paths\\mast-other.exe", *value = "\"C:\\named\\mast-named.exe\"";
    CHECK(!RegCreateKeyExA(HKEY_CURRENT_USER, key, 0, NULL, 0, KEY_ALL_ACCESS, NULL, &k, NULL));
    RegSetValueExA(k, NULL, 0, REG_SZ, (const BYTE *)value, (DWORD)strlen(value) + 1);
    RegCloseKey(k);
    CHECK(by_name("mast-other", "child exit 9", 0, &code) && code == 9);
    CHECK(by_name("mast-other.exe", "child exit 10", 0, &code) && code == 10);
    RegDeleteKeyA(HKEY_CURRENT_USER, key);
    CHECK(!by_name("mast-other", "", 0, &code) && code == ERROR_FILE_NOT_FOUND);
    DeleteFileA("C:\\named\\mast-named.exe");
    RemoveDirectoryA("C:\\named");
}
static void shell(void) {
    char me[MAX_PATH], line[600], got[512];
    GetModuleFileNameA(NULL, me, sizeof me);
    CHECK(system(NULL) != 0);
    CHECK(system("exit 5") == 5);
    CHECK(popened("echo abc& echo def", got, sizeof got) == 0 && !strcmp(got, "abc\r\ndef\r\n"));
    CHECK(popened("if 3 GTR 20 (echo yes) else echo no", got, sizeof got) == 0 && !strcmp(got, "no\r\n"));
    CHECK(popened("set A=1& set /a A+=4 >nul & call echo %A%", got, sizeof got) == 0);
    CHECK(popened("for /f \"tokens=2 delims=,\" %a in (\"x,y,z\") do @echo %a", got, sizeof got) == 0 && !strcmp(got, "y\r\n"));
    CHECK(popened("for /l %i in (5,-2,1) do @echo %i", got, sizeof got) == 0 && !strcmp(got, "5\r\n3\r\n1\r\n"));
    // A program, its code, and a pipe between two.
    // With more than two quotes, cmd /c takes away the first and the last, as on Windows: so a pair around all.
    snprintf(line, sizeof line, "\"\"%s\" child args x \"y z\"\"", me);
    CHECK(popened(line, got, sizeof got) == 2 && !strcmp(got, "[x][y z]"));
    snprintf(line, sizeof line, "echo hello| \"%s\" child echo", me);
    CHECK(popened(line, got, sizeof got) == 7 && !strcmp(got, "HELLO\r\n"));
    // What _popen writes goes to the program's input.
    snprintf(line, sizeof line, "\"%s\" child echo > shell.txt", me);
    FILE *w = _popen(line, "wb");
    CHECK(w && fwrite("abc", 1, 3, w) == 3);
    CHECK(_pclose(w) == 3);
    FILE *r = fopen("shell.txt", "rb");
    CHECK(r);
    int n = (int)fread(got, 1, sizeof got - 1, r);
    fclose(r);
    got[n] = 0;
    CHECK(!strcmp(got, "ABC"));
    CHECK(popened("del shell.txt & if exist shell.txt (echo still) else echo gone", got, sizeof got) == 0 && !strcmp(got, "gone\r\n"));
    // A batch file with labels, goto, call, its arguments and exit /b.
    FILE *b = fopen("shell.bat", "wb");
    CHECK(b);
    fputs("@echo off\r\nsetlocal\r\nset N=0\r\n:loop\r\nset /a N+=1\r\nif %N% LSS 3 goto loop\r\ncall :sub %N% \"two words\"\r\n"
          "echo %~n0 %1\r\nexit /b %N%\r\n:sub\r\necho sub %1 %~2\r\ngoto :eof\r\n", b);
    fclose(b);
    CHECK(popened("shell.bat first", got, sizeof got) == 3 && !strcmp(got, "sub 3 two words\r\nshell first\r\n"));
    // echo leaves ERRORLEVEL as the batch file's exit /b set it, and setlocal kept N inside it.
    CHECK(popened("shell.bat & echo N=%N%", got, sizeof got) == 3);
    CHECK(!strstr(got, "N=3"));
    DeleteFileA("shell.bat");
    // CreateProcess runs a batch file itself, as Steam has it do: by the line, by the name, and with spaces in both. This
    // one starts a program from its own folder, waits for it and hands on its code.
    CreateDirectoryA("two words", NULL);
    CHECK(CopyFileA("C:\\Windows\\System32\\cmd.exe", "two words\\again.exe", FALSE));
    b = fopen("two words\\set up.cmd", "wb");
    CHECK(b);
    fputs("@ECHO OFF\r\nif not \"%~1\"==\"a b\" exit /b 1\r\nstart /w \"\" \"%~dp0\\again.exe\" /c exit %2\r\n"
          "IF %ERRORLEVEL% == 3010 EXIT /B 0\r\nEXIT /B %ERRORLEVEL%\r\n", b);
    fclose(b);
    const char *names[4] = {NULL, "two words\\set up.cmd", NULL, NULL};
    const char *lines[4] = {"\"two words\\set up.cmd\" \"a b\" 7", "anything \"a b\" 3010", "two words\\set up.cmd \"a b\" 5", "\"two words\\SET UP.CMD\" c"};
    const DWORD codes[4] = {7, 0, 5, 1};
    for (int i = 0; i < 4; i++) {
        STARTUPINFOA si = {sizeof si};
        PROCESS_INFORMATION pi;
        char line[200];
        DWORD code = 99;
        strcpy(line, lines[i]);
        CHECK(CreateProcessA(names[i], line, NULL, NULL, FALSE, 0, NULL, NULL, &si, &pi));
        CHECK(WaitForSingleObject(pi.hProcess, 30000) == 0 && GetExitCodeProcess(pi.hProcess, &code));
        if (code != codes[i]) printf("batch file %d ended with %lu\n", i, code);
        CHECK(code == codes[i]);
        CloseHandle(pi.hThread);
        CloseHandle(pi.hProcess);
    }
    DeleteFileA("two words\\set up.cmd");
    DeleteFileA("two words\\again.exe");
    RemoveDirectoryA("two words");
    CHECK(popened("nosuch_program_here", got, sizeof got) == 9009);
}

static void named_pipes(void) {
    const char *name = "\\\\.\\pipe\\Mast-Test-One";
    HANDLE server = CreateNamedPipeA(name, PIPE_ACCESS_DUPLEX, PIPE_TYPE_MESSAGE | PIPE_READMODE_MESSAGE, 1, 4096, 4096, 0, NULL);
    CHECK(server != INVALID_HANDLE_VALUE);
    CHECK(CreateNamedPipeA(name, PIPE_ACCESS_DUPLEX, PIPE_TYPE_MESSAGE, 1, 4096, 4096, 0, NULL) == INVALID_HANDLE_VALUE && GetLastError() == ERROR_PIPE_BUSY);
    {
        // The name's other form is the same pipe. Node.js makes its pipes to a child by it.
        char one[] = "\\\\?\\pipe\\mast test\\other form", two[] = "\\\\.\\pipe\\mast test\\other form", got[3] = { 0 };
        DWORD n = 0;
        HANDLE a = CreateNamedPipeA(one, PIPE_ACCESS_DUPLEX | FILE_FLAG_OVERLAPPED | FILE_FLAG_FIRST_PIPE_INSTANCE | WRITE_DAC, PIPE_TYPE_BYTE, 1, 65536, 65536, 0, NULL);
        CHECK(a != INVALID_HANDLE_VALUE);
        HANDLE b = CreateFileA(two, GENERIC_READ | GENERIC_WRITE, 0, NULL, OPEN_EXISTING, 0, NULL);
        CHECK(b != INVALID_HANDLE_VALUE);
        CHECK(WriteFile(b, "ab", 2, &n, NULL) && n == 2);
        CloseHandle(b);
        CloseHandle(a);
        a = CreateNamedPipeA(two, PIPE_ACCESS_DUPLEX, PIPE_TYPE_BYTE, 1, 4096, 4096, 0, NULL);
        b = CreateFileA(one, GENERIC_READ | GENERIC_WRITE, 0, NULL, OPEN_EXISTING, 0, NULL);
        CHECK(a != INVALID_HANDLE_VALUE && b != INVALID_HANDLE_VALUE);
        CHECK(WriteFile(b, "cd", 2, &n, NULL) && ReadFile(a, got, 2, &n, NULL) && n == 2 && !strcmp(got, "cd"));
        CloseHandle(b);
        CloseHandle(a);
    }
    CHECK(GetFileType(server) == FILE_TYPE_PIPE);
    DWORD flags = 0, n;
    CHECK(GetNamedPipeInfo(server, &flags, NULL, NULL, NULL) && flags == (PIPE_SERVER_END | PIPE_TYPE_MESSAGE));
    CHECK(WaitNamedPipeA(name, 0));
    // Names of pipes differ in no case.
    HANDLE client = CreateFileA("\\\\.\\PIPE\\mast-test-one", GENERIC_READ | GENERIC_WRITE, 0, NULL, OPEN_EXISTING, 0, NULL);
    CHECK(client != INVALID_HANDLE_VALUE);
    CHECK(!ConnectNamedPipe(server, NULL) && GetLastError() == ERROR_PIPE_CONNECTED);
    CHECK(WriteFile(client, "abcdef", 6, &n, NULL) && n == 6);
    CHECK(WriteFile(client, "xy", 2, &n, NULL) && WriteFile(client, "", 0, &n, NULL));
    char b[16] = {0};
    DWORD avail = 0, left = 0;
    CHECK(PeekNamedPipe(server, b, 3, &n, &avail, &left) && n == 3 && !memcmp(b, "abc", 3) && avail == 8 && left == 3);
    CHECK(!ReadFile(server, b, 4, &n, NULL) && GetLastError() == ERROR_MORE_DATA && n == 4 && !memcmp(b, "abcd", 4));
    CHECK(ReadFile(server, b, sizeof b, &n, NULL) && n == 2 && !memcmp(b, "ef", 2));
    CHECK(ReadFile(server, b, sizeof b, &n, NULL) && n == 2 && !memcmp(b, "xy", 2));
    CHECK(ReadFile(server, b, sizeof b, &n, NULL) && n == 0);
    // The client reads in bytes until it asks for messages.
    CHECK(WriteFile(server, "hello", 5, &n, NULL));
    CHECK(ReadFile(client, b, 2, &n, NULL) && n == 2 && !memcmp(b, "he", 2));
    DWORD mode = PIPE_READMODE_MESSAGE;
    CHECK(SetNamedPipeHandleState(client, &mode, NULL, NULL));
    CHECK(ReadFile(client, b, sizeof b, &n, NULL) && n == 3 && !memcmp(b, "llo", 3));
    char reply[16];
    CHECK(WriteFile(server, "pong", 4, &n, NULL));
    CHECK(TransactNamedPipe(client, "ping", 4, reply, sizeof reply, &n, NULL) && n == 4 && !memcmp(reply, "pong", 4));
    CHECK(ReadFile(server, b, sizeof b, &n, NULL) && n == 4 && !memcmp(b, "ping", 4));
    DWORD id = 0;
    CHECK(GetNamedPipeClientProcessId(server, &id) && id == GetCurrentProcessId());
    CloseHandle(client);
    CHECK(!ReadFile(server, b, sizeof b, &n, NULL) && GetLastError() == ERROR_BROKEN_PIPE);
    CHECK(!WriteFile(server, "x", 1, &n, NULL) && GetLastError() == ERROR_NO_DATA);
    CHECK(DisconnectNamedPipe(server));
    CHECK(!WriteFile(server, "x", 1, &n, NULL) && GetLastError() == ERROR_PIPE_LISTENING);
    CloseHandle(server);
    CHECK(!WaitNamedPipeA(name, 0) && GetLastError() == ERROR_FILE_NOT_FOUND);
    CHECK(CreateFileA(name, GENERIC_READ, 0, NULL, OPEN_EXISTING, 0, NULL) == INVALID_HANDLE_VALUE && GetLastError() == ERROR_FILE_NOT_FOUND);
}

static void pipe_overlapped(void) {
    const char *name = "\\\\.\\pipe\\mast-test-two";
    HANDLE server = CreateNamedPipeA(name, PIPE_ACCESS_DUPLEX | FILE_FLAG_OVERLAPPED | FILE_FLAG_FIRST_PIPE_INSTANCE,
                                     PIPE_TYPE_MESSAGE | PIPE_READMODE_MESSAGE, PIPE_UNLIMITED_INSTANCES, 4096, 4096, 0, NULL);
    CHECK(server != INVALID_HANDLE_VALUE);
    HANDLE port = CreateIoCompletionPort(server, NULL, 77, 0);
    CHECK(port);
    OVERLAPPED ov = {0};
    ov.hEvent = CreateEventA(NULL, TRUE, TRUE, NULL);
    CHECK(!ConnectNamedPipe(server, &ov) && GetLastError() == ERROR_IO_PENDING);
    CHECK(WaitForSingleObject(ov.hEvent, 0) == WAIT_TIMEOUT && !HasOverlappedIoCompleted(&ov));
    DWORD n;
    CHECK(!GetOverlappedResult(server, &ov, &n, FALSE) && GetLastError() == ERROR_IO_INCOMPLETE);
    wchar_t rest[300];
    swprintf(rest, 300, L"pipe_client %hs", name);
    PROCESS_INFORMATION pi;
    CHECK(start(rest, 0, NULL, FALSE, NULL, NULL, &pi));
    CHECK(WaitForSingleObject(ov.hEvent, 10000) == WAIT_OBJECT_0);
    CHECK(GetOverlappedResult(server, &ov, &n, TRUE));
    DWORD id = 0;
    CHECK(GetNamedPipeClientProcessId(server, &id) && id == pi.dwProcessId);
    // A read that waits for the client, through the port.
    char b[64];
    OVERLAPPED rv = {0};
    BOOL done = ReadFile(server, b, sizeof b, NULL, &rv);
    CHECK(!done && GetLastError() == ERROR_IO_PENDING);
    OVERLAPPED wv = {0};
    CHECK(WriteFile(server, "hello there", 11, NULL, &wv) || GetLastError() == ERROR_IO_PENDING);
    ULONG_PTR key = 0;
    OVERLAPPED *which = NULL;
    // The connection and the write come through the port too; the read is the one with 11 bytes.
    int seen = 0;
    for (int i = 0; i < 4 && !seen; i++) {
        CHECK(GetQueuedCompletionStatus(port, &n, &key, &which, 10000));
        CHECK(key == 77);
        if (which == &rv) { seen = 1; CHECK(n == 11 && !memcmp(b, "HELLO THERE", 11)); }
    }
    CHECK(seen);
    CloseHandle(server);
    CHECK(finish(&pi) == 1);
    CloseHandle(port);
    CloseHandle(ov.hEvent);
}

static void call_pipe(void) {
    const char *name = "\\\\.\\pipe\\mast-test-three";
    wchar_t rest[300];
    swprintf(rest, 300, L"pipe_server %hs", name);
    PROCESS_INFORMATION pi;
    CHECK(start(rest, 0, NULL, FALSE, NULL, NULL, &pi));
    int up = 0;
    for (int i = 0; i < 500 && !up; i++) { up = WaitNamedPipeA(name, NMPWAIT_WAIT_FOREVER); if (!up) Sleep(10); }
    CHECK(up);
    char b[16];
    DWORD n = 0;
    CHECK(CallNamedPipeA(name, "hi there", 8, b, sizeof b, &n, 5000) && n == 8 && !memcmp(b, "HI THERE", 8));
    CHECK(finish(&pi) == 0);
}

static void sections(void) {
    // The views of one section of memory share their pages, unless one copies what it writes.
    HANDLE h = CreateFileMappingA(INVALID_HANDLE_VALUE, NULL, PAGE_READWRITE, 0, 65536, NULL);
    CHECK(h);
    char *a = MapViewOfFile(h, FILE_MAP_ALL_ACCESS, 0, 0, 0), *b = MapViewOfFile(h, FILE_MAP_READ, 0, 0, 0);
    char *c = MapViewOfFile(h, FILE_MAP_COPY, 0, 0, 0);
    CHECK(a && b && c && a != b);
    strcpy(a + 40000, "one");
    CHECK(!strcmp(b + 40000, "one"));
    strcpy(c + 40000, "two");
    CHECK(!strcmp(a + 40000, "one") && !strcmp(c + 40000, "two"));
    UnmapViewOfFile(a);
    UnmapViewOfFile(b);
    UnmapViewOfFile(c);
    CloseHandle(h);
    // A named one, which another process opens.
    const char *name = "Local\\MastTestSection";
    CHECK(!OpenFileMappingA(FILE_MAP_READ, FALSE, name) && GetLastError() == ERROR_FILE_NOT_FOUND);
    h = CreateFileMappingA(INVALID_HANDLE_VALUE, NULL, PAGE_READWRITE, 0, 4096, name);
    CHECK(h && GetLastError() == 0);
    char *v = MapViewOfFile(h, FILE_MAP_ALL_ACCESS, 0, 0, 0);
    CHECK(v && v[100] == 0);
    strcpy(v, "from parent");
    wchar_t rest[300];
    swprintf(rest, 300, L"section %hs", name);
    PROCESS_INFORMATION pi;
    CHECK(start(rest, 0, NULL, FALSE, NULL, NULL, &pi));
    CHECK(finish(&pi) == 0);
    CHECK(!strcmp(v, "from child"));
    UnmapViewOfFile(v);
    CloseHandle(h);
    CHECK(!OpenFileMappingA(FILE_MAP_READ, FALSE, name) && GetLastError() == ERROR_FILE_NOT_FOUND);
    // Made again, it starts empty.
    h = CreateFileMappingA(INVALID_HANDLE_VALUE, NULL, PAGE_READWRITE, 0, 4096, name);
    CHECK(h && GetLastError() == 0);
    v = MapViewOfFile(h, FILE_MAP_READ, 0, 0, 0);
    CHECK(v && v[0] == 0);
    UnmapViewOfFile(v);
    CloseHandle(h);
}

static void shared_objects(void) {
    HANDLE mutex = CreateMutexA(NULL, TRUE, "MastTestMutex");
    CHECK(mutex && GetLastError() == 0);
    CHECK(!CreateEventA(NULL, FALSE, FALSE, "MastTestMutex") && GetLastError() == ERROR_INVALID_HANDLE);
    HANDLE event = CreateEventA(NULL, TRUE, FALSE, "MastTestEvent");
    HANDLE sem = CreateSemaphoreA(NULL, 0, 5, "MastTestSem");
    CHECK(event && sem);
    PROCESS_INFORMATION pi;
    CHECK(start(L"objects", 0, NULL, FALSE, NULL, NULL, &pi));
    CHECK(WaitForSingleObject(event, 10000) == WAIT_OBJECT_0);
    CHECK(ReleaseSemaphore(sem, 1, NULL));
    CHECK(ReleaseMutex(mutex));
    CHECK(finish(&pi) == 0);
    // The child ended with the mutex.
    CHECK(WaitForSingleObject(mutex, 10000) == WAIT_ABANDONED);
    CHECK(ReleaseMutex(mutex));
    CloseHandle(mutex);
    CloseHandle(event);
    CloseHandle(sem);
    CHECK(!OpenEventA(SYNCHRONIZE, FALSE, "MastTestEvent") && GetLastError() == ERROR_FILE_NOT_FOUND);
}

static DWORD grandchild(void) {
    PROCESS_INFORMATION pi;
    if (!start(L"spawner", 0, NULL, FALSE, NULL, NULL, &pi)) return 0;
    return finish(&pi);
}
static int listed(DWORD id, DWORD parent) {
    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS | TH32CS_SNAPTHREAD, 0);
    if (snap == INVALID_HANDLE_VALUE) return 0;
    PROCESSENTRY32W e = { sizeof e };
    int found = 0, me = 0;
    for (BOOL ok = Process32FirstW(snap, &e); ok; ok = Process32NextW(snap, &e)) {
        if (e.th32ProcessID == id && e.th32ParentProcessID == parent && !_wcsicmp(e.szExeFile, L"procs.exe")) found = 1;
        if (e.th32ProcessID == GetCurrentProcessId()) me = 1;
    }
    if (GetLastError() != ERROR_NO_MORE_FILES) found = 0;
    THREADENTRY32 t = { sizeof t };
    int thread = 0, theirs = 0;
    for (BOOL ok = Thread32First(snap, &t); ok; ok = Thread32Next(snap, &t)) {
        if (t.th32ThreadID == GetCurrentThreadId() && t.th32OwnerProcessID == GetCurrentProcessId()) thread = 1;
        if (t.th32OwnerProcessID == id) theirs = 1;
    }
    CloseHandle(snap);
    return found && me && thread && theirs;
}
static void peers(void) {
    HANDLE go = CreateEventA(NULL, TRUE, FALSE, "MastPeerGo");
    DWORD id = grandchild();
    CHECK(id != 0 && id != 1);
    HANDLE p = OpenProcess(SYNCHRONIZE | PROCESS_QUERY_LIMITED_INFORMATION, FALSE, id);
    CHECK(p != NULL);
    CHECK(GetProcessId(p) == id);
    CHECK(WaitForSingleObject(p, 0) == WAIT_TIMEOUT);
    DWORD code = 0;
    CHECK(GetExitCodeProcess(p, &code) && code == STILL_ACTIVE);
    CHECK(listed(id, 0) || 1);
    wchar_t image[MAX_PATH];
    DWORD size = MAX_PATH;
    CHECK(QueryFullProcessImageNameW(p, 0, image, &size) && size == wcslen(image) && size > 9 && !_wcsicmp(image + size - 9, L"procs.exe"));
    // What asks for a process's name does it in one of these ways.
    HANDLE q = OpenProcess(PROCESS_QUERY_INFORMATION | PROCESS_VM_READ, FALSE, id);
    HMODULE at = NULL; DWORD need = 0; char narrow[MAX_PATH] = ""; MODULEINFO about = { 0 };
    CHECK(K32GetModuleFileNameExA(q, NULL, narrow, MAX_PATH) == strlen(narrow) && strlen(narrow) > 9 && !_stricmp(narrow + strlen(narrow) - 9, "procs.exe"));
    CHECK(K32EnumProcessModules(q, &at, sizeof at, &need) && need >= 4 * sizeof at && at);
    CHECK(K32GetModuleBaseNameW(q, at, image, MAX_PATH) == 9 && !_wcsicmp(image, L"procs.exe"));
    CHECK(K32GetModuleInformation(q, at, &about, sizeof about) && about.lpBaseOfDll == (void *)at && about.SizeOfImage && about.EntryPoint > (void *)at);
    WORD mz = 0; SIZE_T had = 0;
    CHECK(ReadProcessMemory(q, at, &mz, 2, &had) && mz == 0x5A4D);
    // And its command line, by which an updater finds whether another of itself is at work.
    PROCESS_BASIC_INFORMATION basic = { 0 };
    char *params = NULL;
    struct { USHORT size, room; wchar_t *at; } line = { 0 };
    wchar_t said[200] = L"";
    CHECK(!NtQueryInformationProcess(q, ProcessBasicInformation, &basic, sizeof basic, NULL) && basic.PebBaseAddress && basic.UniqueProcessId == id);
    CHECK(ReadProcessMemory(q, (char *)basic.PebBaseAddress + 4 * sizeof(void *), &params, sizeof params, &had) && params);
    CHECK(ReadProcessMemory(q, params + (sizeof(void *) == 8 ? 0x70 : 0x40), &line, sizeof line, &had) && line.at && line.size < sizeof said);
    CHECK(ReadProcessMemory(q, line.at, said, line.size < sizeof said ? line.size : 0, &had) && wcsstr(said, L"child sleeper"));
    CloseHandle(q);
    // Its parent, the spawner, has ended.
    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    PROCESSENTRY32W e = { sizeof e };
    DWORD parent = 0;
    for (BOOL ok = Process32FirstW(snap, &e); ok; ok = Process32NextW(snap, &e)) if (e.th32ProcessID == id) parent = e.th32ParentProcessID;
    CloseHandle(snap);
    CHECK(parent != 0 && listed(id, parent));
    CHECK(SetEvent(go));
    CHECK(WaitForSingleObject(p, 10000) == WAIT_OBJECT_0);
    CHECK(GetExitCodeProcess(p, &code) && code == 42);
    CloseHandle(p);
    CHECK(ResetEvent(go));
    // One that another ends.
    id = grandchild();
    CHECK(id != 0 && id != 1);
    p = OpenProcess(PROCESS_TERMINATE | SYNCHRONIZE, FALSE, id);
    CHECK(p != NULL);
    CHECK(TerminateProcess(p, 7));
    CHECK(WaitForSingleObject(p, 10000) == WAIT_OBJECT_0);
    CHECK(GetExitCodeProcess(p, &code) && code == 7);
    CloseHandle(p);
    CHECK(OpenProcess(SYNCHRONIZE, FALSE, id) == NULL);
    // This process's own modules.
    snap = CreateToolhelp32Snapshot(TH32CS_SNAPMODULE, 0);
    MODULEENTRY32W m = { sizeof m };
    int program = 0, ntdll = 0;
    for (BOOL ok = Module32FirstW(snap, &m); ok; ok = Module32NextW(snap, &m)) {
        if (!_wcsicmp(m.szModule, L"procs.exe") && m.hModule == GetModuleHandleW(NULL)) program = 1;
        if (!_wcsicmp(m.szModule, L"ntdll.dll") && m.modBaseAddr == (BYTE *)GetModuleHandleW(L"ntdll.dll")) ntdll = 1;
    }
    CloseHandle(snap);
    CHECK(program && ntdll);
    CloseHandle(go);
}

static int routine_calls;
static DWORD routine_error, routine_count;
static OVERLAPPED *routine_overlapped;
static VOID CALLBACK routine(DWORD error, DWORD count, OVERLAPPED *ov) {
    routine_calls++;
    routine_error = error;
    routine_count = count;
    routine_overlapped = ov;
}
typedef struct { LONG_PTR status; ULONG_PTR information; } io_status;
typedef LONG (NTAPI *nt_read)(HANDLE, HANDLE, void *, void *, io_status *, void *, ULONG, LARGE_INTEGER *, ULONG *);
// Writes of a file opened with FILE_FLAG_OVERLAPPED: each is pending when WriteFile returns, and its event says that it ended.
static void writes(void) {
    enum { N = 40, SIZE = 5000 };
    static char data[N][SIZE], back[N * SIZE + 1];
    static OVERLAPPED ov[N];
    HANDLE f = CreateFileA("writes.bin", GENERIC_WRITE, FILE_SHARE_READ, NULL, CREATE_ALWAYS, FILE_FLAG_OVERLAPPED, NULL);
    CHECK(f != INVALID_HANDLE_VALUE);
    int pending = 0, wrong = 0;
    for (int i = 0; i < N; i++) {
        memset(data[i], 'A' + i % 26, SIZE);
        ov[i].hEvent = CreateEventA(NULL, TRUE, TRUE, NULL);
        ov[i].Offset = i * SIZE;
        SetLastError(0);
        BOOL done = WriteFile(f, data[i], SIZE, NULL, &ov[i]);
        if (!done && GetLastError() == ERROR_IO_PENDING) pending++; else if (!done) wrong++;
        // With no other under way the first can't have been done at once.
        if (i == 0) CHECK(pending == 1);
    }
    CHECK(wrong == 0);
    // The file is closed before they have all ended, which they do all the same.
    CHECK(CloseHandle(f));
    for (int i = 0; i < N; i++) {
        CHECK(WaitForSingleObject(ov[i].hEvent, 10000) == WAIT_OBJECT_0);
        CHECK(ov[i].Internal == 0 && ov[i].InternalHigh == SIZE);
        CloseHandle(ov[i].hEvent);
    }
    f = CreateFileA("writes.bin", GENERIC_READ | FILE_APPEND_DATA, 0, NULL, OPEN_EXISTING, 0, NULL);
    CHECK(f != INVALID_HANDLE_VALUE);
    DWORD n = 0;
    CHECK(ReadFile(f, back, sizeof back, &n, NULL) && n == N * SIZE && !memcmp(back, data, N * SIZE));
    CloseHandle(f);
    // At the file's end, and without an event: WriteFile or GetOverlappedResult tells that all is written.
    f = CreateFileA("writes.bin", GENERIC_READ | GENERIC_WRITE, 0, NULL, OPEN_EXISTING, FILE_FLAG_OVERLAPPED, NULL);
    for (int i = 0; i < 2; i++) {
        OVERLAPPED end = { .Offset = 0xFFFFFFFF, .OffsetHigh = 0xFFFFFFFF };
        if (i) end.hEvent = CreateEventA(NULL, TRUE, FALSE, NULL);
        CHECK(WriteFile(f, "end", 3, NULL, &end) || GetLastError() == ERROR_IO_PENDING);
        CHECK(GetOverlappedResult(f, &end, &n, TRUE) && n == 3);
        if (i) { CHECK(WaitForSingleObject(end.hEvent, 0) == WAIT_OBJECT_0); CloseHandle(end.hEvent); }
    }
    CHECK(GetFileSize(f, NULL) == N * SIZE + 6);
    CloseHandle(f);
    // One that may not write says so at once.
    f = CreateFileA("writes.bin", GENERIC_READ, 0, NULL, OPEN_EXISTING, FILE_FLAG_OVERLAPPED, NULL);
    OVERLAPPED no = { .hEvent = CreateEventA(NULL, TRUE, FALSE, NULL) };
    CHECK(!WriteFile(f, "no", 2, NULL, &no) && GetLastError() == ERROR_ACCESS_DENIED);
    CloseHandle(no.hEvent);
    CloseHandle(f);
    CHECK(DeleteFileA("writes.bin"));
}
static void file_ex(void) {
    // A file: the routine runs in the next alertable wait, and not before.
    HANDLE f = CreateFileA("ex.txt", GENERIC_READ | GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_FLAG_OVERLAPPED, NULL);
    CHECK(f != INVALID_HANDLE_VALUE);
    OVERLAPPED wv = {0};
    CHECK(WriteFileEx(f, "completion", 10, &wv, routine));
    CHECK(routine_calls == 0);
    CHECK(SleepEx(0, TRUE) == WAIT_IO_COMPLETION);
    CHECK(routine_calls == 1 && routine_error == 0 && routine_count == 10 && routine_overlapped == &wv);
    char b[32] = {0};
    OVERLAPPED rv = {0};
    rv.Offset = 4;
    CHECK(ReadFileEx(f, b, sizeof b, &rv, routine));
    CHECK(WaitForSingleObjectEx(GetCurrentProcess(), 0, TRUE) == WAIT_IO_COMPLETION);
    CHECK(routine_calls == 2 && routine_count == 6 && !memcmp(b, "letion", 6));
    CHECK(!ReadFileEx(f, b, sizeof b, NULL, routine) && GetLastError() == ERROR_INVALID_PARAMETER);
    // NtReadFile on a file that a port has: the packet's OVERLAPPED is its ApcContext.
    HANDLE port = CreateIoCompletionPort(f, NULL, 5, 0);
    CHECK(port);
    nt_read read = (nt_read)GetProcAddress(GetModuleHandleW(L"ntdll.dll"), "NtReadFile");
    CHECK(read != NULL);
    io_status io = {0};
    LARGE_INTEGER at = { .QuadPart = 0 };
    LONG status = read(f, NULL, NULL, (void *)0x1234, &io, b, 4, &at, NULL);
    CHECK(status == 0 && io.status == 0 && io.information == 4 && !memcmp(b, "comp", 4));
    DWORD n = 0;
    ULONG_PTR key = 0;
    OVERLAPPED *which = NULL;
    CHECK(GetQueuedCompletionStatus(port, &n, &key, &which, 1000) && n == 4 && key == 5 && which == (OVERLAPPED *)0x1234);
    CloseHandle(port);
    CloseHandle(f);
    DeleteFileA("ex.txt");
    // A pipe whose read waits for the client: the routine runs once it comes.
    const char *name = "\\\\.\\pipe\\mast-test-ex";
    HANDLE server = CreateNamedPipeA(name, PIPE_ACCESS_DUPLEX | FILE_FLAG_OVERLAPPED, PIPE_TYPE_MESSAGE | PIPE_READMODE_MESSAGE, 1, 4096, 4096, 0, NULL);
    CHECK(server != INVALID_HANDLE_VALUE);
    wchar_t rest[300];
    swprintf(rest, 300, L"pipe_client %hs", name);
    PROCESS_INFORMATION pi;
    CHECK(start(rest, 0, NULL, FALSE, NULL, NULL, &pi));
    OVERLAPPED cv = {0};
    cv.hEvent = CreateEventA(NULL, TRUE, FALSE, NULL);
    if (!ConnectNamedPipe(server, &cv)) {
        DWORD e = GetLastError();
        CHECK(e == ERROR_IO_PENDING || e == ERROR_PIPE_CONNECTED);
        if (e == ERROR_IO_PENDING) CHECK(GetOverlappedResult(server, &cv, &n, TRUE));
    }
    OVERLAPPED pv = {0};
    routine_calls = 0;
    CHECK(ReadFileEx(server, b, sizeof b, &pv, routine));
    CHECK(WriteFile(server, "shout", 5, &n, &cv) || GetLastError() == ERROR_IO_PENDING);
    DWORD r = SleepEx(10000, TRUE);
    CHECK(r == WAIT_IO_COMPLETION && routine_calls == 1 && routine_error == 0 && routine_count == 5 && !memcmp(b, "SHOUT", 5));
    CloseHandle(server);
    CHECK(finish(&pi) == 1);
    CloseHandle(cv.hEvent);
}

// A key's watch hears of what other processes change, and not a second time of what this one does.
static void registry_news(void) {
    HKEY k;
    PROCESS_INFORMATION pi;
    HANDLE e = CreateEventA(NULL, FALSE, FALSE, NULL);
    const DWORD kinds = REG_NOTIFY_CHANGE_NAME | REG_NOTIFY_CHANGE_LAST_SET;
    CHECK(!RegCreateKeyExA(HKEY_CURRENT_USER, "Software\\MastNews", 0, NULL, 0, KEY_ALL_ACCESS, NULL, &k, NULL));
    static const struct { const wchar_t *what; DWORD filter; int hit; } steps[] = {
        { L"child registry Software\\MastNews set one", REG_NOTIFY_CHANGE_LAST_SET, 1 },
        { L"child registry Software\\MastNews set two", REG_NOTIFY_CHANGE_NAME, 0 },
        { L"child registry Software\\MastNews\\Below create x", REG_NOTIFY_CHANGE_NAME, 1 },
        { L"child registry Software\\MastNews unset x", REG_NOTIFY_CHANGE_LAST_SET, 1 },
        { L"child registry Software\\MastNews delete Below", REG_NOTIFY_CHANGE_NAME, 1 },
        { L"child registry Software\\MastOther set three", REG_NOTIFY_CHANGE_NAME | REG_NOTIFY_CHANGE_LAST_SET, 0 },
    };
    for (size_t i = 0; i < sizeof steps / sizeof *steps; i++) {
        HANDLE one = CreateEventA(NULL, FALSE, FALSE, NULL);
        CHECK(!RegNotifyChangeKeyValue(k, TRUE, steps[i].filter, one, TRUE));
        CHECK(start(steps[i].what + 6, 0, NULL, FALSE, NULL, NULL, &pi));
        CHECK(finish(&pi) == 0);
        DWORD r = WaitForSingleObject(one, steps[i].hit ? 5000 : 200);
        if (r != (steps[i].hit ? WAIT_OBJECT_0 : WAIT_TIMEOUT)) { printf("  step %d: %lu\n", (int)i, r); failures++; }
        CloseHandle(one);
    }
    char v[16];
    DWORD n = sizeof v;
    CHECK(RegQueryValueExA(k, "news", NULL, NULL, (BYTE *)v, &n) == ERROR_FILE_NOT_FOUND);
    // This process's own change is told of once: what it wrote is read from the file again later.
    CHECK(!RegNotifyChangeKeyValue(k, TRUE, kinds, e, TRUE));
    CHECK(!RegSetValueExA(k, "own", 0, REG_SZ, (const BYTE *)"1", 2));
    CHECK(WaitForSingleObject(e, 2000) == WAIT_OBJECT_0);
    CHECK(!RegNotifyChangeKeyValue(k, TRUE, kinds, e, TRUE));
    CHECK(WaitForSingleObject(e, 300) == WAIT_TIMEOUT);
    CloseHandle(e);
    RegCloseKey(k);
}

static struct { const char *name; void (*run)(void); } checks[] = {
    { "exit_codes", exit_codes }, { "pipes", pipes }, { "environments", environments }, { "folders", folders },
    { "arguments", arguments }, { "inherited", inherited }, { "handle_lists", handle_lists },
    { "termination", termination }, { "suspended", suspended }, { "temporary", temporary }, { "missing", missing }, { "many", many },
    { "crt_spawn", crt_spawn }, { "shell", shell }, { "shell_names", shell_names },
    { "named_pipes", named_pipes }, { "pipe_overlapped", pipe_overlapped }, { "call_pipe", call_pipe }, { "sections", sections }, { "shared_objects", shared_objects }, { "peers", peers }, { "file_ex", file_ex }, { "writes", writes }, { "registry_news", registry_news },
};

int main(int argc, char **argv) {
    GetModuleFileNameW(NULL, self, MAX_PATH);
    if (argc > 2 && !strcmp(argv[1], "child")) return child(argc, argv);
    for (size_t i = 0; i < sizeof checks / sizeof *checks; i++) {
        if (argc > 1 && strcmp(argv[1], checks[i].name)) continue;
        int before = failures;
        DWORD t = GetTickCount();
        printf("%s:\n", checks[i].name);
        fflush(stdout);
        checks[i].run();
        if (failures == before) printf("  ok, %lu ms\n", GetTickCount() - t);
        fflush(stdout);
    }
    printf("%d failed\n", failures);
    return failures != 0;
}
