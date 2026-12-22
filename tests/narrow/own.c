// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// The functions of the API that 32-bit programs have code of their own for in Mast: exceptions, varargs, the stack's trace, Windows
// Sockets' structures, a debugger's walk of the stack and dump; and functions of the program that the system calls with structures: hooks, timers, enumerations.
#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>
#include <dbghelp.h>

void *memset(void *to, int value, size_t n) { volatile char *p = to; while (n--) *p++ = (char)value; return to; }
void *memcpy(void *to, const void *from, size_t n) { volatile char *p = to; const char *q = from; while (n--) *p++ = *q++; return to; }

static HANDLE out;
static void say(const char *format, ...) {
    char text[1100];
    DWORD did;
    va_list list;
    va_start(list, format);
    int n = wvsprintfA(text, format, list);
    va_end(list);
    WriteFile(out, text, n, &did, NULL);
}
#define SAY(...) say(__VA_ARGS__), say("\r\n")

static LONG CALLBACK seen(EXCEPTION_POINTERS *p) {
    EXCEPTION_RECORD *r = p->ExceptionRecord;
    SAY("  exception %x flags %x, %d numbers: %d %d", (int)r->ExceptionCode, (int)r->ExceptionFlags, (int)r->NumberParameters, (int)r->ExceptionInformation[0], (int)r->ExceptionInformation[1]);
#ifdef __i386__
    SAY("  the stack %d", p->ContextRecord->Esp > 0x10000 && !(p->ContextRecord->Esp & 3));
#else
    SAY("  the stack %d", p->ContextRecord->Rsp > 0x10000 && !(p->ContextRecord->Rsp & 7));
#endif
    return EXCEPTION_CONTINUE_EXECUTION;
}
static void exceptions(void) {
    SAY("== exceptions");
    void *h = AddVectoredExceptionHandler(1, seen);
    ULONG_PTR numbers[2] = {11, (ULONG_PTR)-12};
    RaiseException(0xE0001234, 0, 2, numbers);
    SAY("went on");
    EXCEPTION_RECORD r = {0xE0005678, 0, NULL, NULL, 1, {33}};
    void (NTAPI *raise)(EXCEPTION_RECORD *) = (void *)GetProcAddress(GetModuleHandleW(L"ntdll.dll"), "RtlRaiseException");
    raise(&r);
    SAY("went on, removed %d", RemoveVectoredExceptionHandler(h) != 0);
}
static __attribute__((noinline)) int trace(void **to, DWORD *hash) { return CaptureStackBackTrace(0, 8, to, hash); }
static void stack(void) {
    SAY("== stack");
    void *to[8] = {0};
    DWORD hash = 0;
    int n = trace(to, &hash);
    ULONG_PTR base = (ULONG_PTR)GetModuleHandleW(NULL);
    SAY("frames %d, of the program %d, hash %d", n > 0, (ULONG_PTR)to[0] - base < 0x100000, hash != 0);
    CONTEXT c = {0};
    c.ContextFlags = CONTEXT_FULL;
    RtlCaptureContext(&c);
#ifdef __i386__
    SAY("context %d %d", c.Eip - base < 0x100000, c.Esp != 0);
#else
    SAY("context %d %d", c.Rip - base < 0x100000, c.Rsp != 0);
#endif
}
// What crash reporters do: walk the stack, and write a dump with the exception.
#define FRAMED __attribute__((noinline, optimize("no-omit-frame-pointer", "no-optimize-sibling-calls")))
static ULONG_PTR image;
static FRAMED int walk(void) {
    BOOL (WINAPI *step)(DWORD, HANDLE, HANDLE, STACKFRAME64 *, void *, void *, void *, void *, void *) = (void *)GetProcAddress(LoadLibraryW(L"dbghelp.dll"), "StackWalk64");
    CONTEXT c = {0};
    c.ContextFlags = CONTEXT_FULL;
    RtlCaptureContext(&c);
    STACKFRAME64 f = {0};
    int n = 0;
#ifdef __i386__
    DWORD machine = IMAGE_FILE_MACHINE_I386;
    f.AddrPC.Offset = c.Eip; f.AddrFrame.Offset = c.Ebp; f.AddrStack.Offset = c.Esp;
#else
    DWORD machine = IMAGE_FILE_MACHINE_AMD64;
    f.AddrPC.Offset = c.Rip; f.AddrFrame.Offset = c.Rbp; f.AddrStack.Offset = c.Rsp;
#endif
    f.AddrPC.Mode = f.AddrFrame.Mode = f.AddrStack.Mode = AddrModeFlat;
    while (n < 3 && step(machine, GetCurrentProcess(), GetCurrentThread(), &f, &c, NULL, NULL, NULL, NULL) && f.AddrPC.Offset - image < 0x100000) n++;
    return n;
}
static FRAMED int walk_from(void) { volatile int n = walk(); return n; }
static WCHAR dump_name[MAX_PATH];
static LONG CALLBACK dumped(EXCEPTION_POINTERS *p) {
    BOOL (WINAPI *write)(HANDLE, DWORD, HANDLE, MINIDUMP_TYPE, MINIDUMP_EXCEPTION_INFORMATION *, void *, void *) = (void *)GetProcAddress(GetModuleHandleW(L"dbghelp.dll"), "MiniDumpWriteDump");
    HANDLE f = CreateFileW(dump_name, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, 0, NULL);
    MINIDUMP_EXCEPTION_INFORMATION e = {GetCurrentThreadId(), p, FALSE};
    int r = write(GetCurrentProcess(), GetCurrentProcessId(), f, MiniDumpNormal, &e, NULL, NULL);
    SAY("written %d", r);
    CloseHandle(f);
    return EXCEPTION_CONTINUE_EXECUTION;
}
static char dump[0x40000];
static void debugging(void) {
    SAY("== debugging");
    image = (ULONG_PTR)GetModuleHandleW(NULL);
    int n = walk_from();
    SAY("walked %d", n);
    GetTempPathW(MAX_PATH - 20, dump_name);
    lstrcatW(dump_name, L"mast-own.dmp");
    void *h = AddVectoredExceptionHandler(1, dumped);
    ULONG_PTR number = 21;
    RaiseException(0xE0009ABC, 0, 1, &number);
    RemoveVectoredExceptionHandler(h);
    HANDLE f = CreateFileW(dump_name, GENERIC_READ, 0, NULL, OPEN_EXISTING, FILE_FLAG_DELETE_ON_CLOSE, NULL);
    DWORD did = 0;
    ReadFile(f, dump, sizeof dump, &did, NULL);
    CloseHandle(f);
    MINIDUMP_HEADER *head = (MINIDUMP_HEADER *)dump;
    MINIDUMP_DIRECTORY *d = (MINIDUMP_DIRECTORY *)(dump + head->StreamDirectoryRva);
    SYSTEM_INFO system;
    GetSystemInfo(&system);
    SAY("dump %x, streams %d", (int)head->Signature, (int)head->NumberOfStreams);
    for (ULONG i = 0; i < head->NumberOfStreams; i++) {
        void *at = dump + d[i].Location.Rva;
        if (d[i].StreamType == SystemInfoStream) SAY("  system %d", ((MINIDUMP_SYSTEM_INFO *)at)->ProcessorArchitecture == system.wProcessorArchitecture);
        if (d[i].StreamType == ModuleListStream) SAY("  first module %d", ((MINIDUMP_MODULE_LIST *)at)->Modules[0].BaseOfImage == image);
        if (d[i].StreamType == ThreadListStream) SAY("  thread %d", ((MINIDUMP_THREAD_LIST *)at)->Threads[0].ThreadId == GetCurrentThreadId());
        if (d[i].StreamType == ExceptionStream) {
            MINIDUMP_EXCEPTION_STREAM *e = at;
            CONTEXT *c = (CONTEXT *)(dump + e->ThreadContext.Rva);
#ifdef __i386__
            ULONG_PTR sp = c->Esp;
#else
            ULONG_PTR sp = c->Rsp;
#endif
            SAY("  exception %x, %d: %d; context %d, stack %d", (int)e->ExceptionRecord.ExceptionCode, (int)e->ExceptionRecord.NumberParameters, (int)e->ExceptionRecord.ExceptionInformation[0], e->ThreadContext.DataSize == sizeof *c, sp - (ULONG_PTR)&f < 0x10000 || (ULONG_PTR)&f - sp < 0x10000);
        }
    }
}
static DWORD formatted(DWORD flags, const WCHAR *text, WCHAR *to, DWORD size, ...) {
    va_list list;
    va_start(list, size);
    DWORD n = FormatMessageW(flags | FORMAT_MESSAGE_FROM_STRING, text, 0, 0, to, size, &list);
    va_end(list);
    return n;
}
static void messages(void) {
    SAY("== FormatMessage");
    WCHAR text[200];
    char thin[200];
    int n = formatted(0, L"%1 and %2!d! and %3!08x! and %4!hs!%n", text, 200, L"one", -2, 0xABC, "four");
    SAY("%d %ls", n, text);
    DWORD_PTR array[3] = {(DWORD_PTR)L"first", 7, (DWORD_PTR)L"third"};
    n = FormatMessageW(FORMAT_MESSAGE_FROM_STRING | FORMAT_MESSAGE_ARGUMENT_ARRAY, L"%3, %2!u!, %1, %2!04u!", 0, 0, text, 200, (va_list *)array);
    SAY("%d %ls", n, n ? text : L"");
    DWORD_PTR thin_array[2] = {(DWORD_PTR)"ansi", 42};
    n = FormatMessageA(FORMAT_MESSAGE_FROM_STRING | FORMAT_MESSAGE_ARGUMENT_ARRAY, "%1 %2!i!", 0, 0, thin, 200, (va_list *)thin_array);
    SAY("%d %s", n, thin);
    WCHAR *made = NULL;
    n = FormatMessageW(FORMAT_MESSAGE_ALLOCATE_BUFFER | FORMAT_MESSAGE_FROM_SYSTEM | FORMAT_MESSAGE_IGNORE_INSERTS, NULL, ERROR_FILE_NOT_FOUND, 0, (WCHAR *)&made, 0, NULL);
    SAY("%d %d, freed %d", n > 5, made && lstrlenW(made) == n, LocalFree(made) == NULL);
}
static void sockets(void) {
    SAY("== sockets");
    WSADATA d = {0};
    int e = WSAStartup(MAKEWORD(2, 2), &d);
    SAY("start %d: %x %x, %d %s, %d %d", e, d.wVersion, d.wHighVersion, lstrlenA(d.szDescription) > 0, d.szSystemStatus, d.iMaxSockets, d.iMaxUdpDg);
    struct servent *s = getservbyname("http", "tcp");
    if (s) SAY("service %s %d %s %d", s->s_name, ntohs(s->s_port), s->s_proto, s->s_aliases != NULL);
    struct protoent *p = getprotobyname("udp");
    if (p) SAY("protocol %s %d", p->p_name, p->p_proto);
    struct hostent *h = gethostbyname("127.0.0.1");
    if (h) SAY("host %d %d %s", h->h_addrtype, h->h_length, inet_ntoa(*(struct in_addr *)h->h_addr_list[0]));
    ADDRINFOW hints = {AI_NUMERICHOST | AI_PASSIVE, AF_INET, SOCK_STREAM, IPPROTO_TCP}, *found = NULL;
    e = GetAddrInfoW(L"127.0.0.1", L"8080", &hints, &found);
    if (!e) { struct sockaddr_in *a = (struct sockaddr_in *)found->ai_addr; SAY("address %d %d %d: %s %d, next %d", found->ai_family, found->ai_socktype, (int)found->ai_addrlen, inet_ntoa(a->sin_addr), ntohs(a->sin_port), found->ai_next != NULL); FreeAddrInfoW(found); }
    else SAY("no address %d", e);
    SOCKET one = WSASocketW(AF_INET, SOCK_DGRAM, IPPROTO_UDP, NULL, 0, WSA_FLAG_OVERLAPPED), two = socket(AF_INET, SOCK_DGRAM, 0);
    struct sockaddr_in at = {AF_INET};
    at.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    e = bind(two, (struct sockaddr *)&at, sizeof at);
    int size = sizeof at;
    getsockname(two, (struct sockaddr *)&at, &size);
    char a[] = "ab", b[] = "cde", got[2][8] = {{0}};
    WSABUF give[2] = {{2, a}, {3, b}}, take[2] = {{4, got[0]}, {8, got[1]}};
    DWORD did = 0, flags = 0;
    int r = WSASendTo(one, give, 2, &did, 0, (struct sockaddr *)&at, sizeof at, NULL, NULL);
    SAY("bound %d, sent %d %d", e, r, (int)did);
    fd_set set;
    FD_ZERO(&set);
    FD_SET(two, &set);
    struct timeval wait = {5, 0};
    r = select(0, &set, NULL, NULL, &wait);
    SAY("ready %d %d", r, FD_ISSET(two, &set) != 0);
    WSAPOLLFD poll = {two, POLLIN};
    r = WSAPoll(&poll, 1, 5000);
    SAY("polled %d %x", r, poll.revents);
    did = 0;
    struct sockaddr_in from = {0};
    size = sizeof from;
    WSAOVERLAPPED o = {0};
    o.hEvent = WSACreateEvent();
    r = WSARecvFrom(two, take, 2, &did, &flags, (struct sockaddr *)&from, &size, &o, NULL);
    if (r && WSAGetLastError() == WSA_IO_PENDING) WSAWaitForMultipleEvents(1, &o.hEvent, TRUE, 5000, FALSE);
    BOOL ok = WSAGetOverlappedResult(two, &o, &did, TRUE, &flags);
    SAY("received %d %d: %s %s", ok, (int)did, got[0], got[1]);
    GUID connect = {0x25a207b9, 0xddf3, 0x4660, {0x8e, 0xe9, 0x76, 0xe5, 0x8c, 0x74, 0x06, 0x3e}};
    void *f = NULL;
    r = WSAIoctl(one, 0xC8000006, &connect, sizeof connect, &f, sizeof f, &did, NULL, NULL);
    SAY("extension %d %d of %d", r, f != NULL, did == sizeof f);
    e = closesocket(one);
    r = closesocket(two);
    SAY("closed %d %d, end %d", e, r, WSACleanup());
}

static HHOOK hook;
static int hooked;
static LRESULT CALLBACK got_message(int code, WPARAM w, LPARAM l) {
    MSG *m = (MSG *)l;
    if (code >= 0 && m->message == WM_APP + 1) { SAY("  message hook %d: %d %d", (int)w, (int)m->wParam, (int)m->lParam); m->wParam = 99; hooked++; }
    return CallNextHookEx(hook, code, w, l);
}
static LRESULT CALLBACK procedure(HWND h, UINT m, WPARAM w, LPARAM l) {
    if (m == WM_APP + 1) SAY("  got %d %d", (int)w, (int)l);
    if (m == WM_COPYDATA) { COPYDATASTRUCT *c = (COPYDATASTRUCT *)l; SAY("  copied %d: %d bytes %s", (int)c->dwData, (int)c->cbData, (char *)c->lpData); return 6; }
    return DefWindowProcW(h, m, w, l);
}
static void CALLBACK ticked(HWND h, UINT m, UINT_PTR id, DWORD time) { (void)time; SAY("  timer %x %d", m, (int)id); KillTimer(h, id); PostQuitMessage(4); }
static BOOL CALLBACK thread_window(HWND h, LPARAM l) { WCHAR cls[32]; GetClassNameW(h, cls, 32); if (!lstrcmpW(cls, L"Own")) ++*(int *)l; return TRUE; }
static BOOL CALLBACK resource_type(HMODULE m, LPWSTR type, LONG_PTR l) { (void)m; (void)type; ++*(int *)l; return TRUE; }
static void CALLBACK later(ULONG_PTR l) { SAY("  APC %d", (int)l); }
static void calls(void) {
    SAY("== functions of the program");
    WNDCLASSW c = {0};
    c.lpfnWndProc = procedure; c.hInstance = GetModuleHandleW(NULL); c.lpszClassName = L"Own";
    RegisterClassW(&c);
    hook = SetWindowsHookExW(WH_GETMESSAGE, got_message, NULL, GetCurrentThreadId());
    HWND h = CreateWindowExW(0, L"Own", L"A name", WS_POPUP, 0, 0, 123, 45, NULL, NULL, c.hInstance, NULL);
    SAY("hook %d, window %d", hook != NULL, h != NULL);
    COPYDATASTRUCT copy = {42, 6, "bytes"};
    int r = (int)SendMessageW(h, WM_COPYDATA, 0, (LPARAM)&copy);
    SAY("copy %d", r);
    PostMessageW(h, WM_APP + 1, 7, -8);
    SetPropW(h, L"Mast.Test", (HANDLE)(INT_PTR)31);
    SAY("property %d", (int)(INT_PTR)GetPropW(h, L"Mast.Test"));
    int count = 0, types = 0;
    EnumThreadWindows(GetCurrentThreadId(), thread_window, (LPARAM)&count);
    BOOL any = EnumResourceTypesW(GetModuleHandleW(L"user32.dll"), resource_type, (LONG_PTR)&types);
    SAY("windows %d, types %d", count, any == (types > 0));
    QueueUserAPC(later, GetCurrentThread(), 12);
    SleepEx(0, TRUE);
    SetTimer(h, 9, 10, ticked);
    MSG m;
    while (GetMessageW(&m, NULL, 0, 0) > 0) DispatchMessageW(&m);
    SAY("quit %d, hooked %d", (int)m.wParam, hooked);
    UnhookWindowsHookEx(hook);
    DestroyWindow(h);
    HIGHCONTRASTW look = {sizeof look};
    NONCLIENTMETRICSW metrics = {sizeof metrics};
    r = SystemParametersInfoW(SPI_GETHIGHCONTRAST, sizeof look, &look, 0);
    SAY("contrast %d %x, metrics %d %d", r, (int)look.dwFlags & HCF_HIGHCONTRASTON, SystemParametersInfoW(SPI_GETNONCLIENTMETRICS, sizeof metrics, &metrics, 0), metrics.lfMessageFont.lfHeight != 0);
}

void start(void) {
    out = GetStdHandle(STD_OUTPUT_HANDLE);
    exceptions();
    stack();
    debugging();
    messages();
    sockets();
    calls();
    ExitProcess(0);
}
