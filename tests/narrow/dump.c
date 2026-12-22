// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// MiniDumpWriteDump of the process itself and, as crash handlers do, of another one whose exception's pointers are in that process. What it
// prints is the same for 32-bit and 64-bit programs, see dump.txt.
#include <windows.h>
#include <dbghelp.h>

void *memset(void *to, int value, size_t n) { volatile char *p = to; while (n--) *p++ = (char)value; return to; }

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
static BYTE file[0x20000];
static void *stream(DWORD kind) {
    MINIDUMP_HEADER *h = (MINIDUMP_HEADER *)file;
    MINIDUMP_DIRECTORY *d = (MINIDUMP_DIRECTORY *)(file + h->StreamDirectoryRva);
    for (DWORD i = 0; i < h->NumberOfStreams; i++) if (d[i].StreamType == kind) return file + d[i].Location.Rva;
    return NULL;
}
static void dump(const char *what, HANDLE process, DWORD id, DWORD thread, EXCEPTION_POINTERS *pointers, BOOL client) {
    HANDLE f = CreateFileW(L"test.dmp", GENERIC_READ | GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, 0, NULL);
    MINIDUMP_EXCEPTION_INFORMATION e = { thread, pointers, client };
    BOOL done = MiniDumpWriteDump(process, id, f, MiniDumpNormal, &e, NULL, NULL);
    say("%s: %d", what, done);
    if (done) {
        DWORD n = 0;
        SetFilePointer(f, 0, NULL, FILE_BEGIN);
        ReadFile(f, file, sizeof file, &n, NULL);
        MINIDUMP_EXCEPTION_STREAM *x = stream(ExceptionStream);
        MINIDUMP_MODULE_LIST *m = stream(ModuleListStream);
        say(", code %x, thread right %d, parameter %d, modules %d", (DWORD)x->ExceptionRecord.ExceptionCode, x->ThreadId == thread, (DWORD)x->ExceptionRecord.ExceptionInformation[0], m->NumberOfModules != 0);
    }
    say("\n");
    CloseHandle(f);
}
static EXCEPTION_RECORD record;
static CONTEXT context;
static EXCEPTION_POINTERS pointers = { &record, &context };
void start(void) {
    out = GetStdHandle(STD_OUTPUT_HANDLE);
    WCHAR path[MAX_PATH];
    HANDLE ready = CreateEventW(NULL, TRUE, FALSE, L"mast dump ready"), end = CreateEventW(NULL, TRUE, FALSE, L"mast dump end");
    record.ExceptionCode = 0xC0000005;
    record.NumberParameters = 1;
    context.ContextFlags = CONTEXT_FULL;
    if (GetEnvironmentVariableW(L"DUMP_CHILD", path, MAX_PATH)) {
        // The other process: the same program with other values at the same places.
        record.ExceptionCode = 0xC0000094;
        record.ExceptionInformation[0] = 42;
        SetEvent(ready);
        WaitForSingleObject(end, 20000);
        ExitProcess(0);
    }
    record.ExceptionInformation[0] = 1;
    dump("own", GetCurrentProcess(), GetCurrentProcessId(), GetCurrentThreadId(), &pointers, FALSE);
    SetEnvironmentVariableW(L"DUMP_CHILD", L"1");
    STARTUPINFOW si;
    PROCESS_INFORMATION pi;
    memset(&si, 0, sizeof si);
    si.cb = sizeof si;
    GetModuleFileNameW(NULL, path, MAX_PATH);
    if (!CreateProcessW(path, NULL, NULL, NULL, FALSE, 0, NULL, NULL, &si, &pi)) { say("no child\n"); ExitProcess(1); }
    WaitForSingleObject(ready, 20000);
    // A program without ASLR is at the same place in both.
    dump("other", pi.hProcess, pi.dwProcessId, pi.dwThreadId, &pointers, TRUE);
    dump("nothing there", pi.hProcess, pi.dwProcessId, pi.dwThreadId, (EXCEPTION_POINTERS *)16, TRUE);
    SetEvent(end);
    WaitForSingleObject(pi.hProcess, 20000);
    ExitProcess(0);
}
