// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only

// tests/linux/across.c: a Windows program with a Linux half that uses it, see docs/windows-on-linux.md: it makes Linux's system calls,
// finds the C library in its own process, and calls that from two threads. Each side has its own rules for arguments.
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <windows.h>

#define LINUX __attribute__((sysv_abi))
static int bad;
static void check(const char *what, int good) { printf("%s: %s\n", good ? "ok" : "FAIL", what); if (!good) bad = 1; }

static long long call(long long number, long long a, long long b, long long c, long long d, long long e, long long f) {
    register long long r10 __asm__("r10") = d, r8 __asm__("r8") = e, r9 __asm__("r9") = f;
    __asm__ volatile("syscall" : "+a"(number), "+r"(r10), "+r"(r8), "+r"(r9) : "D"(a), "S"(b), "d"(c) : "rcx", "r11", "memory");
    return number;
}
enum { READ = 0, WRITE = 1, OPEN = 2, CLOSE = 3, MMAP = 9, MUNMAP = 11, GETPID = 39, FORK = 57, GETTID = 186 };

// /proc/self/maps, as such a program reads it.
static char maps[1 << 20];
static int read_maps(void) {
    long long file = call(OPEN, (long long)"/proc/self/maps", 0, 0, 0, 0, 0), size = 0, n;
    if (file < 0) { printf("open gave %lld\n", file); return 0; }
    while ((n = call(READ, file, (long long)maps + size, sizeof maps - 1 - size, 0, 0, 0)) > 0) size += n;
    call(CLOSE, file, 0, 0, 0, 0, 0);
    maps[size] = 0;
    return size > 0;
}

// The parts of a library's file that say where its functions are, as they lie in memory.
typedef struct { uint32_t name; uint8_t info, other; uint16_t section; uint64_t value, size; } symbol;
static void *function(uint64_t base, const char *name) {
    const uint8_t *file = (const uint8_t *)base;
    if (memcmp(file, "\x7F" "ELF", 4)) return NULL;
    const uint8_t *part = file + *(uint64_t *)(file + 32);
    const uint64_t *dynamic = NULL;
    for (int i = 0; i < *(uint16_t *)(file + 56); i++, part += 56) if (*(uint32_t *)part == 2) dynamic = (const uint64_t *)(base + *(uint64_t *)(part + 16));
    uint64_t symbols = 0, texts = 0;
    for (; dynamic && dynamic[0]; dynamic += 2) { if (dynamic[0] == 5) texts = dynamic[1]; if (dynamic[0] == 6) symbols = dynamic[1]; }
    // The names come right after the symbols.
    for (const symbol *s = (const symbol *)symbols; symbols && (uint64_t)s < texts; s++)
        if (s->section && s->value && !strcmp((const char *)texts + s->name, name)) return (void *)(base + s->value);
    return NULL;
}

static void *(LINUX *open_library)(const char *, int);
static void *(LINUX *find)(void *, const char *);
static int *(LINUX *error_at)(void);
static void *(LINUX *get)(size_t);
static void (LINUX *give)(void *);

static DWORD WINAPI other_thread(void *of) {
    long long *told = of;
    told[0] = call(GETTID, 0, 0, 0, 0, 0, 0);
    told[1] = (long long)error_at();
    // Each thread has an arena of its own there.
    for (int i = 0; i < 2000; i++) { char *p = get(100 + i); if (!p) return 1; memset(p, i, 100 + i); give(p); }
    void *(LINUX *here)(void *, const char *) = find;
    return here(NULL, "getpid") ? 0 : 2;
}

static LINUX void *linux_thread(void *of) { *(volatile long long *)of = call(GETTID, 0, 0, 0, 0, 0, 0); return of; }

int main(void) {
    setvbuf(stdout, NULL, _IONBF, 0);
    // Where EAC's launcher looks for room, and some code there.
    static const uint8_t code[] = {0xB8, 39, 0, 0, 0, 0x0F, 0x05, 0xC3};      // mov eax, 39; syscall; ret
    uint8_t *room = VirtualAlloc((void *)0x700100000000, 0x1000, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE);
    check("memory at 0x700100000000", room == (void *)0x700100000000);
    if (!room) return 1;
    MEMORY_BASIC_INFORMATION info;
    check("it is told of", VirtualQuery(room, &info, sizeof info) && info.State == MEM_COMMIT && info.AllocationBase == room && info.RegionSize == 0x1000);
    check("what is before it is free", VirtualQuery(room - 0x10000, &info, sizeof info) && info.State == MEM_FREE);
    memcpy(room, code, sizeof code);
    long long id = ((long long (*)(void))room)();
    check("getpid by code there", id > 0 && id == call(GETPID, 0, 0, 0, 0, 0, 0));

    check("an address that isn't there is refused", call(WRITE, 1, 0x700200000000, 10, 0, 0, 0) == -14);
    check("no such file", call(OPEN, (long long)"/nowhere", 0, 0, 0, 0, 0) == -2);
    check("no fork", call(FORK, 0, 0, 0, 0, 0, 0) == -38);
    // A new process of its own, which is a fork: the child has a pid that is not the parent's.
    long long kid = call(56, 0x1200011, 0, 0, 0, 0, 0);
    if (kid == 0) {
        long long own = call(GETPID, 0, 0, 0, 0, 0, 0);
        call(WRITE, 1, (long long)"fork child\n", 11, 0, 0, 0);
        call(231, own > 0 ? 0 : 1, 0, 0, 0, 0, 0);
    }
    check("a fork", kid > 0);
    // A child that asks to be traced stops for its parent, which continues it.
    long long traced = call(56, 0x1200011, 0, 0, 0, 0, 0);
    if (traced == 0) {
        call(101, 0, 0, 0, 0, 0, 0);          // PTRACE_TRACEME
        long long own = call(GETPID, 0, 0, 0, 0, 0, 0);
        call(234, own, own, 19, 0, 0, 0);     // tgkill(SIGSTOP)
        call(231, 0, 0, 0, 0, 0, 0);
        for (;;) {}
    }
    int stop_status = 0;
    long long got = call(61, traced, (long long)&stop_status, 0, 0, 0, 0);
    check("a traced child stops", traced > 0 && got == traced && stop_status == 0x137f);
    call(101, 7, traced, 0, 0, 0, 0);         // PTRACE_CONT
    got = call(61, traced, (long long)&stop_status, 0, 0, 0, 0);
    check("and goes on to its end", got == traced && stop_status == 0);
    check("Windows' own calls are Windows'", GetTickCount64() > 0 && CloseHandle(CreateEventA(NULL, 0, 0, NULL)));

    // The program's own file, by its Linux path.
    char *(*linux_path)(const WCHAR *) = (void *)GetProcAddress(GetModuleHandleA("kernel32.dll"), "wine_get_unix_file_name");
    WCHAR own[MAX_PATH];
    GetModuleFileNameW(NULL, own, MAX_PATH);
    char *path = linux_path ? linux_path(own) : NULL, start[2] = {0, 0};
    long long file = path ? call(OPEN, (long long)path, 0, 0, 0, 0, 0) : -1;
    check("the program's file, opened by Linux", file >= 0 && call(READ, file, (long long)start, 2, 0, 0, 0) == 2 && start[0] == 'M' && start[1] == 'Z');
    if (file >= 0) call(CLOSE, file, 0, 0, 0, 0, 0); else printf("%s: %lld\n", path ? path : "no path", file);

    char *of = (char *)call(MMAP, 0, 0x3000, 7, 0x22, -1, 0);
    check("mmap", (long long)of > 0);
    if ((long long)of > 0) {
        memcpy(of, code, sizeof code);
        check("code in Linux's memory", ((long long (*)(void))of)() == id);
        check("munmap", !call(MUNMAP, (long long)of, 0x3000, 0, 0, 0, 0));
    }

    check("/proc/self/maps", read_maps());
    char *line = strstr(maps, "/libc.so.6");
    check("the C library is there", !!line);
    if (!line) return 1;
    line = strstr(maps, "/libc.so.6");
    while (line > maps && line[-1] != '\n') line--;
    uint64_t base = strtoull(line, NULL, 16);
    open_library = function(base, "dlopen");
    find = function(base, "dlsym");
    error_at = function(base, "__errno_location");
    get = function(base, "malloc");
    give = function(base, "free");
    check("dlopen, dlsym and others", open_library && find && error_at && get && give);
    if (bad) return 1;

    void *library = open_library("libm.so.6", 2);
    check("dlopen of another library", !!library);
    double(LINUX * root)(double) = library ? find(library, "sqrt") : NULL;
    check("a function of it", root && root(1764.0) == 42.0);
    check("no such library", !open_library("libnowhere.so", 2));

    long long told[2] = {0, 0};
    DWORD ended = 9;
    HANDLE thread = CreateThread(NULL, 0, other_thread, told, 0, NULL);
    WaitForSingleObject(thread, INFINITE);
    GetExitCodeThread(thread, &ended);
    check("another thread", ended == 0 && told[0] > 0 && told[0] != call(GETTID, 0, 0, 0, 0, 0, 0) && told[1] != (long long)error_at());
    // They come and go, and so do Linux's.
    for (int i = 0; i < 200 && !bad; i++) {
        thread = CreateThread(NULL, 0, other_thread, told, 0, NULL);
        WaitForSingleObject(thread, INFINITE);
        GetExitCodeThread(thread, &ended);
        CloseHandle(thread);
        if (ended) check("many threads", 0);
    }

    // And many at once.
    for (int i = 0; i < 20 && !bad; i++) {
        HANDLE all[16];
        static long long each[16][2];
        for (int k = 0; k < 16; k++) all[k] = CreateThread(NULL, 0, other_thread, each[k], 0, NULL);
        WaitForMultipleObjects(16, all, TRUE, INFINITE);
        for (int k = 0; k < 16; k++) { GetExitCodeThread(all[k], &ended); CloseHandle(all[k]); if (ended) check("threads at once", 0); }
    }

    int (LINUX *make)(uint64_t *, const void *, LINUX void *(*)(void *), void *) = find(NULL, "pthread_create");
    int (LINUX *join)(uint64_t, void **) = find(NULL, "pthread_join");
    long long theirs = 0;
    uint64_t one = 0;
    void *back = NULL;
    check("a thread of Linux's own", make && join && !make(&one, NULL, linux_thread, &theirs) && !join(one, &back) && back == &theirs && theirs > 0);
    if (!bad) printf("all of it\n");
    return bad;
}
