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
    if (!strcmp(what, "handle")) {
        HANDLE h = (HANDLE)(ULONG_PTR)strtoull(argv[3], NULL, 10);
        DWORD n;
        return WriteFile(h, "inherited", 9, &n, NULL) ? 0 : 2;
    }
    if (!strcmp(what, "sleep")) { Sleep(60000); return 3; }
    if (!strcmp(what, "args")) {
        for (int i = 3; i < argc; i++) printf("[%s]", argv[i]);
        fflush(stdout);
        return argc - 3;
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

static void suspended(void) {
    PROCESS_INFORMATION pi;
    CHECK(start(L"exit 5", CREATE_SUSPENDED, NULL, FALSE, NULL, NULL, &pi));
    CHECK(WaitForSingleObject(pi.hProcess, 300) == WAIT_TIMEOUT);
    CHECK(ResumeThread(pi.hThread) == 1);
    CHECK(finish(&pi) == 5);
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
    CHECK(popened("nosuch_program_here", got, sizeof got) == 9009);
}

static struct { const char *name; void (*run)(void); } checks[] = {
    { "exit_codes", exit_codes }, { "pipes", pipes }, { "environments", environments }, { "folders", folders },
    { "arguments", arguments }, { "inherited", inherited }, { "handle_lists", handle_lists },
    { "termination", termination }, { "suspended", suspended }, { "missing", missing }, { "many", many },
    { "crt_spawn", crt_spawn }, { "shell", shell },
};

int main(int argc, char **argv) {
    if (argc > 2 && !strcmp(argv[1], "child")) return child(argc, argv);
    GetModuleFileNameW(NULL, self, MAX_PATH);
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
