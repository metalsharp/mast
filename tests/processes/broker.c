// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// Objects without a name that two processes have, by inheritance and by DuplicateHandle, and the memory of a process that was
// started suspended: what a program that starts others in a sandbox does; and processes with a
// restricted token in a job. See broker.sh.
#define _WIN32_WINNT 0x0A00
#include <stdio.h>
#include <stdlib.h>
#include <wchar.h>
#include <string.h>
#include <windows.h>
#include <winternl.h>

static int failures;
static const char *role = "broker";
#define CHECK(x) do { SetLastError(0); if (!(x)) { printf("  %s line %d: %s, error %lu\n", role, __LINE__, #x, GetLastError()); fflush(stdout); failures++; } } while (0)
#define WAIT 20000

// What the broker writes into the target before it runs.
struct given { HANDLE go, done, section, broker; void *block, *view; DWORD id; char text[32]; };
static struct given given;
static const char constant[16] = "not changed";

static int start(const char *what, DWORD flags, BOOL inherit, HANDLE *list, int count, PROCESS_INFORMATION *pi) {
    char line[1000], self[400];
    GetModuleFileNameA(NULL, self, sizeof self);
    sprintf(line, "\"%s\" %s", self, what);
    STARTUPINFOEXA si;
    memset(&si, 0, sizeof si);
    si.StartupInfo.cb = sizeof si;
    SIZE_T size = 0;
    InitializeProcThreadAttributeList(NULL, 1, 0, &size);
    si.lpAttributeList = malloc(size);
    InitializeProcThreadAttributeList(si.lpAttributeList, 1, 0, &size);
    if (list) CHECK(UpdateProcThreadAttribute(si.lpAttributeList, 0, PROC_THREAD_ATTRIBUTE_HANDLE_LIST, list, count * sizeof *list, NULL, NULL));
    fflush(stdout);
    return CreateProcessA(NULL, line, NULL, NULL, inherit, flags | EXTENDED_STARTUPINFO_PRESENT, NULL, NULL, &si.StartupInfo, pi);
}
static HANDLE number(const char *text) { return (HANDLE)(ULONG_PTR)strtoul(text, NULL, 16); }
#define N(h) ((unsigned)(ULONG_PTR)(h))

// Inheritance.

static DWORD WINAPI early(void *event) { return WaitForSingleObject(event, WAIT); }

static void inherit(void) {
    SECURITY_ATTRIBUTES sa = { sizeof sa, NULL, TRUE };
    HANDLE go = CreateEventA(&sa, FALSE, FALSE, NULL), back = CreateEventW(&sa, TRUE, FALSE, NULL);
    HANDLE mutex = CreateMutexA(&sa, TRUE, NULL), semaphore = CreateSemaphoreA(&sa, 0, 5, NULL);
    HANDLE section = CreateFileMappingA(INVALID_HANDLE_VALUE, &sa, PAGE_READWRITE, 0, 100000, NULL);
    HANDLE unlisted = CreateEventA(&sa, TRUE, TRUE, NULL), private = CreateEventA(NULL, TRUE, TRUE, NULL), self = NULL;
    CHECK(go && back && mutex && semaphore && section && unlisted && private);
    CHECK(DuplicateHandle(GetCurrentProcess(), GetCurrentProcess(), GetCurrentProcess(), &self, 0, TRUE, DUPLICATE_SAME_ACCESS));
    char path[300];
    GetTempPathA(sizeof path, path);
    strcat(path, "broker.bin");
    HANDLE file = CreateFileA(path, GENERIC_READ | GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_FLAG_DELETE_ON_CLOSE, NULL);
    HANDLE mapped = CreateFileMappingA(file, &sa, PAGE_READWRITE, 0, 5000, NULL);
    HANDLE server = CreateNamedPipeA("\\\\.\\pipe\\mast broker test", PIPE_ACCESS_DUPLEX | FILE_FLAG_OVERLAPPED, PIPE_TYPE_BYTE, 1, 4096, 4096, 0, NULL);
    HANDLE client = CreateFileA("\\\\.\\pipe\\mast broker test", GENERIC_READ | GENERIC_WRITE, 0, &sa, OPEN_EXISTING, FILE_FLAG_OVERLAPPED, NULL);
    CHECK(file != INVALID_HANDLE_VALUE && mapped && server != INVALID_HANDLE_VALUE && client != INVALID_HANDLE_VALUE);
    DWORD *v = MapViewOfFile(section, FILE_MAP_WRITE, 0, 0, 0), *f = MapViewOfFile(mapped, FILE_MAP_WRITE, 0, 0, 0);
    CHECK(v && f);
    v[0] = 1234; v[20000] = 99; f[1000] = 77;
    // A thread that waits already as the other process gets the event.
    HANDLE waiter = CreateThread(NULL, 0, early, back, 0, NULL);
    Sleep(50);

    char line[600];
    sprintf(line, "inherits %x %x %x %x %x %x %x %x %x %x", N(go), N(back), N(mutex), N(semaphore), N(section), N(mapped), N(self), N(client), N(unlisted), N(private));
    HANDLE list[] = { go, back, mutex, semaphore, section, mapped, self, client };
    PROCESS_INFORMATION pi;
    CHECK(start(line, 0, TRUE, list, 8, &pi));
    CloseHandle(client);
    CHECK(SetEvent(go));
    CHECK(WaitForSingleObject(semaphore, WAIT) == WAIT_OBJECT_0 && WaitForSingleObject(semaphore, WAIT) == WAIT_OBJECT_0);
    CHECK(v[1] == 4321 && f[1001] == 78);
    CHECK(ReleaseMutex(mutex));
    // The end of the pipe that it was given answers.
    OVERLAPPED o;
    memset(&o, 0, sizeof o);
    o.hEvent = CreateEventA(NULL, TRUE, FALSE, NULL);
    char got[20] = "";
    DWORD n = 0, code = 1;
    CHECK(ConnectNamedPipe(server, &o) || GetLastError() == ERROR_PIPE_CONNECTED);
    CHECK(WriteFile(server, "question", 8, &n, &o) || GetLastError() == ERROR_IO_PENDING);
    CHECK(GetOverlappedResult(server, &o, &n, TRUE) && n == 8);
    CHECK(ReadFile(server, got, sizeof got, &n, &o) || GetLastError() == ERROR_IO_PENDING);
    CHECK(GetOverlappedResult(server, &o, &n, TRUE) && n == 6 && !memcmp(got, "answer", 6));
    CHECK(WaitForSingleObject(waiter, WAIT) == WAIT_OBJECT_0 && GetExitCodeThread(waiter, &code) && code == WAIT_OBJECT_0);
    CHECK(WaitForSingleObject(pi.hProcess, 60000) == WAIT_OBJECT_0 && GetExitCodeProcess(pi.hProcess, &code) && code == 0);
    // It ended with the mutex.
    CHECK(WaitForSingleObject(mutex, WAIT) == WAIT_ABANDONED);
    CloseHandle(mapped); CloseHandle(file); CloseHandle(server);
}
static void inherits(char **a) {
    HANDLE go = number(a[0]), back = number(a[1]), mutex = number(a[2]), semaphore = number(a[3]);
    HANDLE section = number(a[4]), mapped = number(a[5]), broker = number(a[6]), pipe = number(a[7]);
    DWORD flags = 0;
    CHECK(GetHandleInformation(go, &flags) && flags == HANDLE_FLAG_INHERIT);
    CHECK(!GetHandleInformation(number(a[8]), &flags) && GetLastError() == ERROR_INVALID_HANDLE);
    CHECK(!GetHandleInformation(number(a[9]), &flags) && GetLastError() == ERROR_INVALID_HANDLE);
    CHECK(WaitForSingleObject(go, WAIT) == WAIT_OBJECT_0);
    CHECK(WaitForSingleObject(go, 0) == WAIT_TIMEOUT);
    DWORD *v = MapViewOfFile(section, FILE_MAP_WRITE, 0, 0, 0), *f = MapViewOfFile(mapped, FILE_MAP_WRITE, 0, 0, 0);
    CHECK(v && v[0] == 1234 && v[20000] == 99);
    CHECK(f && f[1000] == 77);
    v[1] = 4321; f[1001] = 78;
    CHECK(WaitForSingleObject(mutex, 0) == WAIT_TIMEOUT);
    LONG before = -1;
    CHECK(ReleaseSemaphore(semaphore, 2, &before) && before == 0);
    CHECK(WaitForSingleObject(mutex, WAIT) == WAIT_OBJECT_0);
    CHECK(GetProcessId(broker) && GetProcessId(broker) != GetCurrentProcessId() && WaitForSingleObject(broker, 0) == WAIT_TIMEOUT);
    OVERLAPPED o;
    memset(&o, 0, sizeof o);
    o.hEvent = CreateEventA(NULL, TRUE, FALSE, NULL);
    char got[20] = "";
    DWORD n = 0;
    CHECK(ReadFile(pipe, got, 8, &n, &o) || GetLastError() == ERROR_IO_PENDING);
    CHECK(GetOverlappedResult(pipe, &o, &n, TRUE) && n == 8 && !memcmp(got, "question", 8));
    CHECK(WriteFile(pipe, "answer", 6, &n, &o) || GetLastError() == ERROR_IO_PENDING);
    CHECK(GetOverlappedResult(pipe, &o, &n, TRUE) && n == 6);
    CHECK(SetEvent(back));
}

// A pipe that still listens as another process inherits it, which serves it from then on: how Crashpad starts its handler.

static void serve(void) {
    SECURITY_ATTRIBUTES sa = { sizeof sa, NULL, TRUE };
    HANDLE server = CreateNamedPipeA("\\\\.\\pipe\\Mast_Handed", PIPE_ACCESS_DUPLEX | FILE_FLAG_FIRST_PIPE_INSTANCE, PIPE_TYPE_MESSAGE | PIPE_READMODE_MESSAGE | PIPE_WAIT, 2, 512, 512, 0, &sa);
    HANDLE ready = CreateEventA(&sa, TRUE, FALSE, NULL), list[] = { server, ready };
    CHECK(server != INVALID_HANDLE_VALUE && ready);
    char line[60]; sprintf(line, "serves %x %x", N(server), N(ready));
    PROCESS_INFORMATION pi; CHECK(start(line, 0, TRUE, list, 2, &pi));
    CloseHandle(server);
    CHECK(WaitForSingleObject(ready, WAIT) == WAIT_OBJECT_0);
    // Both of its instances have a client at the same time.
    HANDLE c[2]; DWORD mode = PIPE_READMODE_MESSAGE, n, code = 1; char b[20];
    for (int i = 0; i < 2; i++) { CHECK(WaitNamedPipeA("\\\\.\\pipe\\Mast_Handed", 1000)); c[i] = CreateFileA("\\\\.\\pipe\\mast_handed", GENERIC_READ | GENERIC_WRITE, 0, NULL, OPEN_EXISTING, 0, NULL); CHECK(c[i] != INVALID_HANDLE_VALUE && SetNamedPipeHandleState(c[i], &mode, NULL, NULL)); }
    for (int i = 0; i < 2; i++) { b[0] = (char)(65 + i); CHECK(TransactNamedPipe(c[i], b, 1, b, sizeof b, &n, NULL) && n == 2 && b[0] == 65 + i && b[1] == '!'); CloseHandle(c[i]); }
    CHECK(WaitForSingleObject(pi.hProcess, 60000) == WAIT_OBJECT_0 && GetExitCodeProcess(pi.hProcess, &code) && code == 0);
    // Nobody serves it any more, and the name is free.
    CHECK(CreateFileA("\\\\.\\pipe\\Mast_Handed", GENERIC_READ, 0, NULL, OPEN_EXISTING, 0, NULL) == INVALID_HANDLE_VALUE && GetLastError() == ERROR_FILE_NOT_FOUND);
    server = CreateNamedPipeA("\\\\.\\pipe\\Mast_Handed", PIPE_ACCESS_DUPLEX | FILE_FLAG_FIRST_PIPE_INSTANCE, PIPE_TYPE_BYTE, 1, 512, 512, 0, NULL); CHECK(server != INVALID_HANDLE_VALUE); CloseHandle(server);
}
static DWORD WINAPI answer(void *pipe) {
    char b[20]; DWORD n = 0;
    CHECK(ConnectNamedPipe(pipe, NULL) || GetLastError() == ERROR_PIPE_CONNECTED);
    CHECK(ReadFile(pipe, b, sizeof b, &n, NULL) && n == 1); b[1] = '!'; CHECK(WriteFile(pipe, b, 2, &n, NULL)); FlushFileBuffers(pipe);
    ReadFile(pipe, b, 1, &n, NULL); CloseHandle(pipe);
    return 0;
}
static void serves(char **a) {
    HANDLE pipe = number(a[0]), ready = number(a[1]); DWORD flags = 0, most = 0, room[80]; WCHAR *name = (WCHAR *)(room + 1);
    CHECK(GetFileType(pipe) == FILE_TYPE_PIPE);
    CHECK(GetFileInformationByHandleEx(pipe, FileNameInfo, room, sizeof room) && room[0] == 24 && !memcmp(name, L"\\Mast_Handed", 24));
    CHECK(GetNamedPipeInfo(pipe, &flags, NULL, NULL, &most) && flags == (PIPE_SERVER_END | PIPE_TYPE_MESSAGE) && most == 2);
    HANDLE more = CreateNamedPipeA("\\\\.\\pipe\\Mast_Handed", PIPE_ACCESS_DUPLEX, PIPE_TYPE_MESSAGE | PIPE_READMODE_MESSAGE | PIPE_WAIT, 2, 512, 512, 0, NULL); CHECK(more != INVALID_HANDLE_VALUE);
    HANDLE t[2] = { CreateThread(NULL, 0, answer, pipe, 0, NULL), CreateThread(NULL, 0, answer, more, 0, NULL) };
    Sleep(50); SetEvent(ready);
    CHECK(WaitForMultipleObjects(2, t, TRUE, WAIT) == WAIT_OBJECT_0);
}

// A process that was started suspended.

typedef NTSTATUS (NTAPI *map_type)(HANDLE, HANDLE, void **, ULONG_PTR, SIZE_T, LARGE_INTEGER *, SIZE_T *, DWORD, ULONG, ULONG);
typedef NTSTATUS (NTAPI *unmap_type)(HANDLE, void *);
typedef NTSTATUS (NTAPI *query_type)(HANDLE, int, void *, ULONG, ULONG *);
static char large[0x23456], again[0x23456];
static void fill(void) { for (int i = 0; i < (int)sizeof large; i++) large[i] = (char)(i * 7 + i / 300); }

static void suspended(void) {
    HMODULE nt = GetModuleHandleA("ntdll.dll");
    map_type map = (map_type)(void *)GetProcAddress(nt, "NtMapViewOfSection");
    unmap_type unmap = (unmap_type)(void *)GetProcAddress(nt, "NtUnmapViewOfSection");
    query_type query = (query_type)(void *)GetProcAddress(nt, "NtQueryInformationProcess");
    PROCESS_INFORMATION pi;
    CHECK(start("target", CREATE_SUSPENDED, FALSE, NULL, 0, &pi));
    HANDLE p = pi.hProcess;
    // Where its image is, from its PEB.
    PROCESS_BASIC_INFORMATION info;
    SIZE_T n = 0;
    char *base = NULL, start_of[2] = "";
    memset(&info, 0, sizeof info);
    CHECK(query(p, 0, &info, sizeof info, NULL) == 0 && info.PebBaseAddress && info.UniqueProcessId == pi.dwProcessId);
    CHECK(ReadProcessMemory(p, (char *)info.PebBaseAddress + 2 * sizeof(void *), &base, sizeof base, &n) && n == sizeof base && base);
    CHECK(ReadProcessMemory(p, base, start_of, 2, &n) && start_of[0] == 'M' && start_of[1] == 'Z');
    char *own = (char *)GetModuleHandleA(NULL), *there = base + ((char *)&given - own), *fixed = base + (constant - own);

    struct given g;
    memset(&g, 0, sizeof g);
    HANDLE go = CreateEventA(NULL, FALSE, FALSE, NULL), done = CreateEventA(NULL, FALSE, FALSE, NULL);
    HANDLE section = CreateFileMappingA(INVALID_HANDLE_VALUE, NULL, PAGE_READWRITE, 0, 0x30000, NULL);
    char *v = MapViewOfFile(section, FILE_MAP_WRITE, 0, 0, 0);
    strcpy(v, "from the broker");
    strcpy(v + 0x10000, "further on");
    CHECK(DuplicateHandle(GetCurrentProcess(), go, p, &g.go, 0, FALSE, DUPLICATE_SAME_ACCESS) && g.go);
    CHECK(DuplicateHandle(GetCurrentProcess(), done, p, &g.done, EVENT_MODIFY_STATE, FALSE, 0) && g.done);
    CHECK(DuplicateHandle(GetCurrentProcess(), section, p, &g.section, 0, TRUE, DUPLICATE_SAME_ACCESS) && g.section);
    CHECK(DuplicateHandle(GetCurrentProcess(), GetCurrentProcess(), p, &g.broker, SYNCHRONIZE, FALSE, 0) && g.broker);
    CHECK(g.go != g.done && g.done != g.section);
    // Memory in it.
    g.block = VirtualAllocEx(p, NULL, sizeof large, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE);
    CHECK(g.block != NULL);
    MEMORY_BASIC_INFORMATION m;
    CHECK(VirtualQueryEx(p, g.block, &m, sizeof m) == sizeof m && m.AllocationBase == g.block && m.RegionSize == 0x24000 && m.State == MEM_COMMIT && m.Protect == PAGE_READWRITE);
    fill();
    CHECK(WriteProcessMemory(p, g.block, large, sizeof large, &n) && n == sizeof large);
    CHECK(ReadProcessMemory(p, g.block, again, sizeof again, &n) && n == sizeof again && !memcmp(large, again, sizeof large));
    DWORD old = 0;
    CHECK(VirtualProtectEx(p, g.block, 4096, PAGE_READONLY, &old) && old == PAGE_READWRITE);
    CHECK(VirtualQueryEx(p, g.block, &m, sizeof m) && m.RegionSize == 4096 && m.Protect == PAGE_READONLY);
    void *second = VirtualAllocEx(p, NULL, 4096, MEM_RESERVE, PAGE_READWRITE);
    CHECK(second && VirtualFreeEx(p, second, 0, MEM_RELEASE) && !ReadProcessMemory(p, second, again, 1, &n));
    // A view that is there before it runs, and one that goes again.
    LARGE_INTEGER from;
    from.QuadPart = 0x10000;
    SIZE_T size = 0;
    CHECK(map(section, p, &g.view, 0, 0, &from, &size, 2, 0, PAGE_READONLY) == 0 && g.view && size == 0x20000);
    void *other = NULL;
    size = 0;
    CHECK(map(section, p, &other, 0, 0, NULL, &size, 2, 0, PAGE_READWRITE) == 0 && other && size == 0x30000 && unmap(p, other) == 0);
    g.id = GetCurrentProcessId();
    strcpy(g.text, "written before it ran");
    CHECK(WriteProcessMemory(p, there, &g, sizeof g, &n) && n == sizeof g);
    // The image's constants, which the program itself can't write.
    CHECK(WriteProcessMemory(p, fixed, "changed", 8, &n));
    CHECK(WaitForSingleObject(p, 50) == WAIT_TIMEOUT);

    CHECK(ResumeThread(pi.hThread) == 1);
    CHECK(WaitForSingleObject(done, WAIT) == WAIT_OBJECT_0);
    CHECK(!strcmp(v + 100, "from the target"));
    // A handle of its own, which it said: it moves here.
    HANDLE its = *(HANDLE *)(v + 200), mine = NULL, none = (HANDLE)5;
    CHECK(DuplicateHandle(p, its, GetCurrentProcess(), &mine, 0, FALSE, DUPLICATE_SAME_ACCESS | DUPLICATE_CLOSE_SOURCE) && mine);
    CHECK(WaitForSingleObject(mine, 0) == WAIT_TIMEOUT && SetEvent(mine));
    CHECK(!DuplicateHandle(p, (HANDLE)0x7770, GetCurrentProcess(), &none, 0, FALSE, DUPLICATE_SAME_ACCESS) && GetLastError() == ERROR_INVALID_HANDLE);
    CHECK(SetEvent(go));
    DWORD code = 1;
    CHECK(WaitForSingleObject(p, WAIT) == WAIT_OBJECT_0 && GetExitCodeProcess(p, &code) && code == 0);
    CHECK(!ReadProcessMemory(p, base, start_of, 2, &n) && !WriteProcessMemory(p, there, &g, 4, &n) && !VirtualAllocEx(p, NULL, 4096, MEM_COMMIT, PAGE_READWRITE));
    CHECK(!DuplicateHandle(GetCurrentProcess(), go, p, &none, 0, FALSE, DUPLICATE_SAME_ACCESS));
    CloseHandle(p);
    CloseHandle(pi.hThread);
}
static void target(void) {
    volatile const char *c = constant;
    CHECK(!strcmp(given.text, "written before it ran") && c[0] == 'c' && c[7] == 0);
    CHECK(given.id && GetProcessId(given.broker) == given.id);
    fill();
    CHECK(!memcmp(given.block, large, sizeof large));
    CHECK(!strcmp(given.view, "further on"));
    DWORD flags = 0;
    CHECK(GetHandleInformation(given.section, &flags) && flags == HANDLE_FLAG_INHERIT && GetHandleInformation(given.go, &flags) && flags == 0);
    char *v = MapViewOfFile(given.section, FILE_MAP_WRITE, 0, 0, 0);
    CHECK(v && !strcmp(v, "from the broker"));
    HANDLE own = CreateEventA(NULL, FALSE, FALSE, NULL), kept = NULL;
    CHECK(DuplicateHandle(GetCurrentProcess(), own, GetCurrentProcess(), &kept, 0, FALSE, DUPLICATE_SAME_ACCESS));
    strcpy(v + 100, "from the target");
    *(HANDLE *)(v + 200) = own;
    CHECK(SetEvent(given.done));
    // The broker takes the first handle away and sets the event by its own.
    CHECK(WaitForSingleObject(kept, WAIT) == WAIT_OBJECT_0);
    CHECK(!GetHandleInformation(own, &flags));
    CHECK(WaitForSingleObject(given.go, WAIT) == WAIT_OBJECT_0);
}

// A process with fewer rights: what its token says, and the first thread's until it reverts.

static DWORD level_of(HANDLE token) {
    char room[100];
    DWORD n = 0;
    TOKEN_MANDATORY_LABEL *l = (void *)room;
    if (!GetTokenInformation(token, TokenIntegrityLevel, room, sizeof room, &n)) return 0xFFFFFFFF;
    return *GetSidSubAuthority(l->Label.Sid, 0);
}
static int count_of(HANDLE token, TOKEN_INFORMATION_CLASS class) {
    static char room[4000];
    DWORD n = 0;
    return GetTokenInformation(token, class, room, sizeof room, &n) ? (int)*(DWORD *)room : -1;
}
static BOOL is_in(HANDLE token, SID *sid) { BOOL r = 5; HANDLE t = NULL; DuplicateToken(token, SecurityImpersonation, &t); CHECK(CheckTokenMembership(t, sid, &r)); CloseHandle(t); return r; }
static SID world = { 1, 1, SECURITY_WORLD_SID_AUTHORITY, { 0 } }, null = { 1, 1, SECURITY_NULL_SID_AUTHORITY, { 0 } };

static BOOL lower(HANDLE token, DWORD level) {
    SID sid = { 1, 1, SECURITY_MANDATORY_LABEL_AUTHORITY, { level } };
    TOKEN_MANDATORY_LABEL l = { { &sid, SE_GROUP_INTEGRITY } };
    return SetTokenInformation(token, TokenIntegrityLevel, &l, sizeof l + sizeof sid);
}
static void restricted(void) {
    HANDLE own, small, first, imp, job;
    CHECK(OpenProcessToken(GetCurrentProcess(), TOKEN_ALL_ACCESS, &own));
    CHECK(level_of(own) == 0x2000 && count_of(own, TokenRestrictedSids) == 0 && count_of(own, TokenType) == TokenPrimary && !IsTokenRestricted(own));
    CHECK(is_in(own, &world));
    SID_AND_ATTRIBUTES deny = { &world, 0 }, limit = { &null, 0 };
    CHECK(CreateRestrictedToken(own, DISABLE_MAX_PRIVILEGE, 1, &deny, 0, NULL, 1, &limit, &small));
    CHECK(count_of(small, TokenPrivileges) == 1 && count_of(own, TokenPrivileges) == 5);
    CHECK(count_of(small, TokenRestrictedSids) == 1 && IsTokenRestricted(small) && !is_in(small, &world));
    CHECK(lower(small, 0x1000) && level_of(small) == 0x1000 && level_of(own) == 0x2000);
    CHECK(!lower(small, 0x2000) && GetLastError() == ERROR_PRIVILEGE_NOT_HELD);
    CHECK(CreateRestrictedToken(own, 0, 0, NULL, 0, NULL, 0, NULL, &first));
    CHECK(DuplicateToken(first, SecurityImpersonation, &imp) && count_of(imp, TokenType) == TokenImpersonation && lower(imp, 0x1000));
    CHECK(!SetThreadToken(NULL, first) && GetLastError() == ERROR_BAD_TOKEN_TYPE);

    job = CreateJobObjectW(NULL, NULL);
    JOBOBJECT_EXTENDED_LIMIT_INFORMATION limits;
    memset(&limits, 0, sizeof limits);
    limits.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE | JOB_OBJECT_LIMIT_ACTIVE_PROCESS;
    limits.BasicLimitInformation.ActiveProcessLimit = 1;
    DWORD ui = JOB_OBJECT_UILIMIT_READCLIPBOARD | JOB_OBJECT_UILIMIT_DESKTOP;
    CHECK(SetInformationJobObject(job, JobObjectExtendedLimitInformation, &limits, sizeof limits) && SetInformationJobObject(job, JobObjectBasicUIRestrictions, &ui, sizeof ui));
    WCHAR line[500], self[400];
    GetModuleFileNameW(NULL, self, 400);
    swprintf(line, 500, L"\"%ls\" restricted", self);
    STARTUPINFOEXW si;
    memset(&si, 0, sizeof si);
    si.StartupInfo.cb = sizeof si;
    SIZE_T size = 0;
    InitializeProcThreadAttributeList(NULL, 2, 0, &size);
    si.lpAttributeList = malloc(size);
    InitializeProcThreadAttributeList(si.lpAttributeList, 2, 0, &size);
    DWORD64 policy = 1ull << 32;
    CHECK(UpdateProcThreadAttribute(si.lpAttributeList, 0, PROC_THREAD_ATTRIBUTE_MITIGATION_POLICY, &policy, sizeof policy, NULL, NULL));
    CHECK(UpdateProcThreadAttribute(si.lpAttributeList, 0, 0x2000D /* PROC_THREAD_ATTRIBUTE_JOB_LIST */, &job, sizeof job, NULL, NULL));
    PROCESS_INFORMATION pi;
    fflush(stdout);
    CHECK(CreateProcessAsUserW(small, NULL, line, NULL, NULL, FALSE, CREATE_SUSPENDED | DETACHED_PROCESS | EXTENDED_STARTUPINFO_PRESENT, NULL, NULL, &si.StartupInfo, &pi));
    BOOL in = FALSE;
    CHECK(IsProcessInJob(pi.hProcess, job, &in) && in);
    HANDLE its;
    CHECK(!OpenThreadToken(pi.hThread, TOKEN_QUERY, FALSE, &its) && GetLastError() == ERROR_NO_TOKEN);
    CHECK(SetThreadToken(&pi.hThread, imp));
    CHECK(OpenThreadToken(pi.hThread, TOKEN_QUERY, FALSE, &its) && count_of(its, TokenImpersonationLevel) == SecurityImpersonation);
    CHECK(OpenProcessToken(pi.hProcess, TOKEN_QUERY, &its) && level_of(its) == 0x1000);
    CHECK(ResumeThread(pi.hThread) == 1);
    DWORD code = 1;
    CHECK(WaitForSingleObject(pi.hProcess, WAIT) == WAIT_OBJECT_0 && GetExitCodeProcess(pi.hProcess, &code) && code == 0);
}
static void as_restricted(void) {
    HANDLE own, thread;
    CHECK(OpenThreadToken(GetCurrentThread(), TOKEN_QUERY, FALSE, &thread) && count_of(thread, TokenRestrictedSids) == 0 && level_of(thread) == 0x1000);
    CHECK(RevertToSelf());
    CHECK(!OpenThreadToken(GetCurrentThread(), TOKEN_QUERY, FALSE, &thread) && GetLastError() == ERROR_NO_TOKEN);
    CHECK(OpenProcessToken(GetCurrentProcess(), TOKEN_ALL_ACCESS, &own) && IsTokenRestricted(own) && count_of(own, TokenPrivileges) == 1);
    CHECK(level_of(own) == 0x1000 && lower(own, 0) && level_of(own) == 0);
    BOOL in = FALSE;
    CHECK(IsProcessInJob(GetCurrentProcess(), NULL, &in) && in);
}

int main(int count, char **a) {
    if (count > 1) {
        role = a[1];
        if (!strcmp(role, "inherits") && count == 12) inherits(a + 2);
        else if (!strcmp(role, "serves") && count == 4) serves(a + 2);
        else if (!strcmp(role, "target")) target();
        else if (!strcmp(role, "restricted")) as_restricted();
        else failures = 50;
        return failures;
    }
    inherit();
    serve();
    suspended();
    restricted();
    printf("broker: done, %d failed\n", failures);
    return failures;
}
