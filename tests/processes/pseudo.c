// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// tests/processes/pseudo.c: a program that is the terminal of others, through a pseudo-console, a console that a program lets
// go of and takes again, and the aliases of lines.

#define _WIN32_WINNT 0x0A00
#include <windows.h>
#include <stdio.h>
#include <string.h>

#ifndef PROC_THREAD_ATTRIBUTE_PSEUDOCONSOLE
#define PROC_THREAD_ATTRIBUTE_PSEUDOCONSOLE 0x20016
#endif
typedef void *PC;
static HRESULT (WINAPI *create)(COORD, HANDLE, HANDLE, DWORD, PC *), (WINAPI *resize)(PC, COORD), (WINAPI *release)(PC);
static void (WINAPI *finish)(PC);
static HRESULT (WINAPI *with)(void *, int *);

static int checks, failed;
#define CHECK(c, ...) do { checks++; if (!(c)) { failed++; printf("FAIL line %d (error %lu): ", __LINE__, GetLastError()); printf(__VA_ARGS__); printf("\n"); } } while (0)

static HANDLE got_c;
static BOOL WINAPI handler(DWORD event) {
    if (event == CTRL_C_EVENT) { SetEvent(got_c); return TRUE; }
    return FALSE;
}
static void size(COORD *c) { CONSOLE_SCREEN_BUFFER_INFO i; memset(&i, 0, sizeof i); GetConsoleScreenBufferInfo(GetStdHandle(STD_OUTPUT_HANDLE), &i); *c = i.dwSize; }
static int child(const char *what) {
    HANDLE in = GetStdHandle(STD_INPUT_HANDLE), out = GetStdHandle(STD_OUTPUT_HANDLE);
    DWORD mode, n; COORD c; char line[200];
    setvbuf(stdout, NULL, _IONBF, 0);
    size(&c);
    printf("<consoles %d %d><size %dx%d>\n", GetConsoleMode(in, &mode) != 0, GetConsoleMode(out, &mode) != 0, c.X, c.Y);
    if (!strcmp(what, "short")) return 7;
    if (!ReadConsoleA(in, line, sizeof line, &n, NULL)) return 1;
    while (n && (line[n - 1] == '\n' || line[n - 1] == '\r')) n--;
    printf("<line %.*s>\n", (int)n, line);
    for (int i = 0; i < 200 && c.X != 100; i++) { Sleep(25); size(&c); }
    printf("<size %dx%d>\n", c.X, c.Y);
    got_c = CreateEventA(NULL, TRUE, FALSE, NULL);
    SetConsoleCtrlHandler(handler, TRUE);
    printf("<ready>\n");
    printf("<control %lu>\n", WaitForSingleObject(got_c, 5000));
    // Its console's end ends it.
    Sleep(20000);
    return 2;
}

static char text[65536];
static volatile LONG length, ended;
static DWORD WINAPI reader(void *h) {
    DWORD n;
    while (ReadFile(h, text + length, (DWORD)(sizeof text - 1 - length), &n, NULL) && n) InterlockedExchangeAdd(&length, (LONG)n);
    ended = GetLastError() == ERROR_BROKEN_PIPE ? 1 : 2;
    return 0;
}
static BOOL shows(const char *what) { for (int i = 0; i < 400; i++) { if (strstr(text, what)) return TRUE; Sleep(25); } printf("it shows: %s\n", text); return FALSE; }

static HANDLE start(PC console, const char *what) {
    char list[256], self[MAX_PATH], line[MAX_PATH + 40];
    SIZE_T room = sizeof list;
    STARTUPINFOEXA si; PROCESS_INFORMATION pi;
    memset(&si, 0, sizeof si); si.StartupInfo.cb = sizeof si; si.lpAttributeList = (void *)list;
    CHECK(InitializeProcThreadAttributeList(si.lpAttributeList, 1, 0, &room) && UpdateProcThreadAttribute(si.lpAttributeList, 0, PROC_THREAD_ATTRIBUTE_PSEUDOCONSOLE, console, sizeof console, NULL, NULL), "the attribute");
    GetModuleFileNameA(NULL, self, MAX_PATH);
    sprintf(line, "\"%s\" child %s", self, what);
    if (!CreateProcessA(NULL, line, NULL, NULL, FALSE, EXTENDED_STARTUPINFO_PRESENT, NULL, NULL, &si.StartupInfo, &pi)) return NULL;
    CloseHandle(pi.hThread);
    return pi.hProcess;
}

int main(int argc, char **argv) {
    if (argc > 2) return child(argv[2]);
    setvbuf(stdout, NULL, _IONBF, 0);
    HMODULE k = GetModuleHandleA("kernel32.dll");
    create = (void *)GetProcAddress(k, "CreatePseudoConsole"); resize = (void *)GetProcAddress(k, "ResizePseudoConsole");
    release = (void *)GetProcAddress(k, "ReleasePseudoConsole"); finish = (void *)GetProcAddress(k, "ClosePseudoConsole");
    with = (void *)GetProcAddress(k, "AllocConsoleWithOptions");
    if (!create || !resize || !release || !finish || !with) { printf("FAIL: the functions aren't there\n"); return 1; }
    HANDLE in_r, in_w, out_r, out_w; PC p = NULL; DWORD n, code = 0;
    CreatePipe(&in_r, &in_w, NULL, 0); CreatePipe(&out_r, &out_w, NULL, 0);
    CHECK(create((COORD){0, 25}, in_r, out_w, 0, &p) == E_INVALIDARG, "no columns");
    CHECK(create((COORD){80, 25}, (HANDLE)0x7FFC, out_w, 0, &p) == HRESULT_FROM_WIN32(ERROR_INVALID_HANDLE), "no handle");
    CHECK(create((COORD){80, 25}, in_r, out_w, 0, &p) == S_OK && p, "CreatePseudoConsole");
    CloseHandle(in_r); CloseHandle(out_w);
    HANDLE t = CreateThread(NULL, 0, reader, out_r, 0, NULL), process = start(p, "long");
    CHECK(process != NULL, "a program in it");
    CHECK(shows("<consoles 1 1><size 80x25>"), "its console");
    WriteFile(in_w, "abc\r", 4, &n, NULL);
    CHECK(shows("<line abc>"), "a line");
    CHECK(resize(p, (COORD){100, 30}) == S_OK && resize(p, (COORD){0, 0}) == E_INVALIDARG && shows("<size 100x30>"), "another size");
    CHECK(shows("<ready>") && WriteFile(in_w, "\3", 1, &n, NULL) && shows("<control 0>"), "Control-C");
    CHECK(WaitForSingleObject(process, 0) == WAIT_TIMEOUT && !ended, "it runs");
    finish(p);
    CHECK(WaitForSingleObject(process, 10000) == WAIT_OBJECT_0 && GetExitCodeProcess(process, &code) && code == (DWORD)STATUS_CONTROL_C_EXIT, "its end: %lx", code);
    CHECK(WaitForSingleObject(t, 10000) == WAIT_OBJECT_0 && ended == 1, "the output's end");
    CHECK(resize(p, (COORD){100, 30}) == HRESULT_FROM_WIN32(ERROR_INVALID_HANDLE), "it is gone");
    CloseHandle(t); CloseHandle(process); CloseHandle(in_w); CloseHandle(out_r);

    // One that is closed at once, as its program starts.
    memset(text, 0, sizeof text); length = ended = 0; code = 0;
    CreatePipe(&in_r, &in_w, NULL, 0); CreatePipe(&out_r, &out_w, NULL, 0);
    CHECK(create((COORD){80, 25}, in_r, out_w, 0, &p) == S_OK, "one more");
    CloseHandle(in_r); CloseHandle(out_w);
    process = start(p, "long"); finish(p);
    CHECK(WaitForSingleObject(process, 10000) == WAIT_OBJECT_0 && GetExitCodeProcess(process, &code) && code == (DWORD)STATUS_CONTROL_C_EXIT, "the end of one just started: %lx", code);
    CloseHandle(process); CloseHandle(in_w); CloseHandle(out_r);

    // One that is released ends with its last program.
    memset(text, 0, sizeof text); length = ended = 0;
    CreatePipe(&in_r, &in_w, NULL, 0); CreatePipe(&out_r, &out_w, NULL, 0);
    CHECK(create((COORD){132, 43}, in_r, out_w, 1, &p) == S_OK, "another");
    CloseHandle(in_r); CloseHandle(out_w);
    process = start(p, "short"); t = CreateThread(NULL, 0, reader, out_r, 0, NULL);
    CHECK(release(p) == S_OK, "ReleasePseudoConsole");
    CHECK(WaitForSingleObject(process, 10000) == WAIT_OBJECT_0 && GetExitCodeProcess(process, &code) && code == 7, "its code: %lu", code);
    CHECK(WaitForSingleObject(t, 10000) == WAIT_OBJECT_0 && ended == 1 && strstr(text, "<size 132x43>"), "all of the output: %s", text);
    finish(p);

    int said = 9;
    CHECK(with(NULL, &said) == S_OK && said == 2, "the console there is: %d", said);
    CHECK(!AllocConsole() && GetLastError() == ERROR_ACCESS_DENIED, "a second console");
    CHECK(FreeConsole() && !FreeConsole(), "FreeConsole");
    CHECK(with(NULL, &said) == S_OK && said == 0, "none asked for: %d", said);
    HANDLE out = GetStdHandle(STD_OUTPUT_HANDLE);
    CHECK(AllocConsole() && GetStdHandle(STD_OUTPUT_HANDLE) != out, "AllocConsole");
    SetStdHandle(STD_OUTPUT_HANDLE, out);

    WCHAR b[100]; char a[100];
    CHECK(AddConsoleAliasW(L"ll", L"dir $*", L"cmd.exe") && AddConsoleAliasA("np", "notepad", "cmd.exe") && AddConsoleAliasW(L"x", L"y", L"other.exe"), "AddConsoleAlias");
    CHECK(GetConsoleAliasW(L"LL", b, sizeof b, L"CMD.EXE") == 14 && !wcscmp(b, L"dir $*"), "GetConsoleAlias");
    CHECK(GetConsoleAliasA("np", a, sizeof a, "cmd.exe") == 8 && !strcmp(a, "notepad"), "in the A form");
    CHECK(!GetConsoleAliasW(L"ll", b, 4, L"cmd.exe") && GetLastError() == ERROR_INSUFFICIENT_BUFFER, "too little room");
    CHECK(GetConsoleAliasesLengthA("cmd.exe") == 21 && GetConsoleAliasesA(a, sizeof a, "cmd.exe") == 21 && !memcmp(a, "ll=dir $*\0np=notepad\0", 21), "all of a program's");
    CHECK(GetConsoleAliasExesLengthW() == 36 && GetConsoleAliasExesW(b, sizeof b) == 36 && !wcscmp(b + 8, L"other.exe"), "the programs");
    CHECK(AddConsoleAliasW(L"ll", NULL, L"cmd.exe") && !GetConsoleAliasW(L"ll", b, sizeof b, L"cmd.exe"), "one less");
    printf("pseudo-console, %d bits: %d checks, %d failed\n", (int)sizeof(void *) * 8, checks, failed);
    return failed != 0;
}
