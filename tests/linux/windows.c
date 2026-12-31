// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only

// tests/linux/windows.c: a Windows program with a Linux half, and one without, see docs/windows-on-linux.md.
//   windows.exe on             it is told that it is on Wine, by ntdll.dll in its memory and by the file
//   windows.exe off            it is told nothing of it, and finds nothing of it
//   windows.exe start WORD PROGRAM   starts PROGRAM with WORD, as a launcher does, and ends as that does
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <windows.h>

static int bad;
static void check(const char *what, int good) { if (!good) { printf("FAIL: %s\n", what); bad = 1; } }

static char *file(const char *path, DWORD *size) {
    HANDLE f = CreateFileA(path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);
    if (f == INVALID_HANDLE_VALUE) return NULL;
    *size = GetFileSize(f, NULL);
    char *at = malloc(*size);
    if (!ReadFile(f, at, *size, size, NULL)) *size = 0;
    CloseHandle(f);
    return at;
}
static int contains(const char *at, DWORD size, const char *text) {
    DWORD n = (DWORD)strlen(text);
    for (DWORD i = 0; i + n <= size; i++) if (!memcmp(at + i, text, n)) return 1;
    return 0;
}
// Whether a folder shows something of Mast's own.
static int shows(const char *pattern) {
    WIN32_FIND_DATAA d;
    HANDLE f = FindFirstFileA(pattern, &d);
    int found = 0;
    if (f == INVALID_HANDLE_VALUE) return 0;
    do { if (strstr(d.cFileName, "mast") || strstr(d.cFileName, "inux")) { printf("%s\n", d.cFileName); found = 1; } } while (FindNextFileA(f, &d));
    FindClose(f);
    return found;
}

static int start(const char *word, const char *program) {
    char line[1000];
    STARTUPINFOA s = {.cb = sizeof s};
    PROCESS_INFORMATION p;
    DWORD code = 99;
    snprintf(line, sizeof line, "\"%s\" %s", program, word);
    if (!CreateProcessA(program, line, NULL, NULL, TRUE, 0, NULL, NULL, &s, &p)) { printf("FAIL: %s can't be started: %lu\n", program, GetLastError()); return 98; }
    WaitForSingleObject(p.hProcess, INFINITE);
    GetExitCodeProcess(p.hProcess, &code);
    return (int)code;
}

#ifdef _WIN64
// A call that is Linux's, open, from Windows code. It isn't answered as Linux does yet, but the trace tells of it.
static long long linux_open(const char *path) {
    long long r = 2;
    __asm__ volatile("syscall" : "+a"(r) : "D"(path), "S"(0LL), "d"(0LL) : "rcx", "r11", "r8", "r9", "r10", "memory");
    return r;
}
#endif

int main(int argc, char **argv) {
    setvbuf(stdout, NULL, _IONBF, 0);
    if (argc == 4 && !strcmp(argv[1], "start")) return start(argv[2], argv[3]);
#ifdef _WIN64
    if (argc == 2 && !strcmp(argv[1], "call")) { linux_open("/proc/self/maps"); return 0; }
#endif
    int on = argc == 2 && !strcmp(argv[1], "on");
    if (!on && (argc != 2 || strcmp(argv[1], "off"))) return 2;
    printf("hello from a Windows program of %d bits\n", (int)sizeof(void *) * 8);

    HMODULE nt = GetModuleHandleA("ntdll.dll");
    const char *(__cdecl *version)(void) = (void *)GetProcAddress(nt, "wine_get_version");
    const char *(__cdecl *build)(void) = (void *)GetProcAddress(nt, "wine_get_build_id");
    void(__cdecl *host)(const char **, const char **) = (void *)GetProcAddress(nt, "wine_get_host_version");
    check("the functions are there with the Linux half, and only then", !!version == on && !!build == on && !!host == on);
    if (version && build && host) {
        const char *system = NULL, *release = NULL;
        host(&system, &release);
        host(NULL, NULL);
        check("version", !strcmp(version(), "12.0"));
        check("build", !strcmp(build(), "wine-12.0"));
        check("system", system && !strcmp(system, "Linux"));
        check("release", release && !strcmp(release, "6.12.0-lkd"));
    }
    long(__stdcall *set_unix_env)(const char *, const char *) = (void *)GetProcAddress(nt, "__wine_set_unix_env");
    check("the Unix environment setter is there with the Linux half, and only then", !!set_unix_env == on);
    if (set_unix_env) check("setting, and removing, a variable of the Unix environment",
        set_unix_env("MAST_TEST_UNIX_ENV", "1") == 0 && set_unix_env("MAST_TEST_UNIX_ENV", NULL) == 0 && set_unix_env(NULL, NULL) != 0);
    long(__stdcall *get_unix_env)(const char *, char *, unsigned int) = (void *)GetProcAddress(nt, "__wine_get_unix_env");
    check("the Unix environment getter is there with the Linux half, and only then", !!get_unix_env == on);
    if (set_unix_env && get_unix_env) {
        char got[8];
        memset(got, 0, sizeof got);
        int set = set_unix_env("MAST_TEST_UNIX_ENV", "xyz");
        int read = get_unix_env("MAST_TEST_UNIX_ENV", got, sizeof got);
        int small = get_unix_env("MAST_TEST_UNIX_ENV", got, 2);
        int gone = get_unix_env("MAST_TEST_UNIX_NEVER", got, sizeof got);
        int unset = set_unix_env("MAST_TEST_UNIX_ENV", NULL);
        check("reading back a variable of the Unix environment, and what isn't there", !set && !read && !strcmp(got, "xyz")
            && (unsigned)small == 0xC0000023u && (unsigned)gone == 0xC0000100u && !unset);
    }
    check("the others of ntdll.dll are there", GetProcAddress(nt, "NtClose") && GetProcAddress(nt, "ZwClose") && GetProcAddress(nt, "RtlGetVersion"));

    HMODULE base = GetModuleHandleA("kernel32.dll");
    char *(__cdecl *linux_path)(const WCHAR *) = (void *)GetProcAddress(base, "wine_get_unix_file_name");
    check("and so is the one for paths", !!linux_path == on);
    if (linux_path) {
        WCHAR own[MAX_PATH];
        GetModuleFileNameW(NULL, own, MAX_PATH);
        char *at = linux_path(own);
        const char *slash = at ? strrchr(at, '/') : NULL;
        check("the program's path", at && at[0] == '/' && slash && strstr(slash, ".exe"));
        check("its block is the heap's", at && HeapFree(GetProcessHeap(), 0, at));
        at = linux_path(L"C:\\nowhere\\nothing.txt");
        check("the path of what isn't there", at && strstr(at, "nothing.txt"));
        HeapFree(GetProcessHeap(), 0, at);
        check("no path", !linux_path(NULL));
    }
    char base_path[MAX_PATH];
    DWORD base_size = 0;
    GetModuleFileNameA(base, base_path, sizeof base_path);
    char *base_file = file(base_path, &base_size);
    check("kernel32.dll says it as the memory does", base_file && contains(base_file, base_size, "wine_get_") == on);

    // Some compare the file with what is in memory.
    char path[MAX_PATH];
    DWORD size = 0;
    GetModuleFileNameA(nt, path, sizeof path);
    char *disk = file(path, &size);
    check("ntdll.dll can be read", disk && size > 0x1000);
    if (disk && size > 0x1000) {
        IMAGE_NT_HEADERS *a = (void *)(disk + ((IMAGE_DOS_HEADER *)disk)->e_lfanew), *b = (void *)((char *)nt + ((IMAGE_DOS_HEADER *)nt)->e_lfanew);
        check("the file says it as the memory does", contains(disk, size, "wine_get_") == on);
        check("the file is the one that is loaded", a->OptionalHeader.CheckSum == b->OptionalHeader.CheckSum);
    }
    check("nothing in C:\\ or C:\\Windows shows how", !shows("C:\\*") && !shows("C:\\Windows\\*"));
    check("nor can it be opened", GetFileAttributesA("C:\\.mast.linux") == INVALID_FILE_ATTRIBUTES && GetFileAttributesA("C:\\.mast.linux\\System32\\ntdll.dll") == INVALID_FILE_ATTRIBUTES);
    if (!bad) printf("ok\n");
    return bad;
}
