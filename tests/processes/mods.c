// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// tests/processes/mods.c: loaders of mods, as games get them. As a DLL it takes the name of one of Windows' beside the game, as
// ReShade and loaders of plugins do: it loads the real one by its whole path, passes its functions on, changes the first bytes of one of
// kernel32's to be asked first, and loads a plugin. As a program it is the game, which knows none of that.
#include <windows.h>
#include <stdio.h>
#include <string.h>

#ifdef DLL
static HMODULE real;
static BOOL WINAPI (*version)(DWORD, DWORD, void *, const void *, UINT *);
static UINT (WINAPI *drives)(LPCWSTR);
static LONG asked;

// The function's first instructions are copied to memory of its own, with a jump to what follows, and a jump to `to` takes their place.
// Only instructions that this knows are copied; nothing else is changed.
static size_t length_of(const BYTE *c) {
    size_t n = 0;
#ifdef _WIN64
    if ((c[0] & 0xF0) == 0x40) n = 1;
#endif
    const BYTE *o = c + n;
    if (o[0] >= 0xB8 && o[0] <= 0xBF) return n + ((n && (c[0] & 8)) ? 9 : 5);
    if (o[0] >= 0x50 && o[0] <= 0x5F) return n + 1;
    if (o[0] == 0x90) return n + 1;
    // The longer ways to do nothing.
    if (c[0] == 0x66 && c[1] == 0x0F && c[2] == 0x1F && c[3] == 0x44) return 6;
    if (c[0] == 0x0F && c[1] == 0x1F && c[2] == 0x44) return 5;
    if ((o[0] == 0x89 || o[0] == 0x8B || o[0] == 0x31 || o[0] == 0x33) && o[1] >= 0xC0) return n + 2;
    if (o[0] == 0x83 && o[1] >= 0xC0) return n + 3;
    if (o[0] == 0xFF && o[1] == 0x25) return n + 6;
    return 0;
}
static void *change(void *function, void *to) {
    BYTE *f = function, *copy = NULL;
#ifdef _WIN64
    enum { JUMP = 14 };
    // A jump of 5 bytes needs its target near. The page near holds a far jump, as MinHook has it.
    for (ULONG_PTR a = ((ULONG_PTR)f & ~0xFFFFull) - 0x10000; !copy && a > (ULONG_PTR)f - 0x70000000; a -= 0x10000)
        copy = VirtualAlloc((void *)a, 4096, MEM_RESERVE | MEM_COMMIT, PAGE_EXECUTE_READWRITE);
#else
    copy = VirtualAlloc(NULL, 4096, MEM_RESERVE | MEM_COMMIT, PAGE_EXECUTE_READWRITE);
#endif
    if (!copy) { printf("no memory near\n"); return NULL; }
    size_t n = 0;
    while (n < 5) {
        size_t l = length_of(f + n);
        if (!l) { printf("%s", "unknown code:"); for (int i = 0; i < 16; i++) printf(" %02x", f[i]); puts(""); return NULL; }
        if (f[n] == 0xFF && f[n + 1] == 0x25) {
            // A jump through a word: relative to the instruction in 64 bits.
#ifdef _WIN64
            INT32 by; memcpy(&by, f + n + 2, 4); by += (INT32)(f - copy); memcpy(copy + n, f + n, 2); memcpy(copy + n + 2, &by, 4);
#else
            memcpy(copy + n, f + n, 6);
#endif
        } else memcpy(copy + n, f + n, l);
        n += l;
    }
    BYTE *back = copy + n, *over = f;
#ifdef _WIN64
    BYTE far_jump[14] = {0xFF, 0x25, 0, 0, 0, 0}; void *next = f + n;
    memcpy(far_jump + 6, &next, 8); memcpy(back, far_jump, JUMP);
    BYTE *gate = back + JUMP; memcpy(far_jump + 6, &to, 8); memcpy(gate, far_jump, JUMP);
#else
    BYTE *gate = to; back[0] = 0xE9; INT32 rest = (INT32)(f + n - (back + 5)); memcpy(back + 1, &rest, 4);
#endif
    DWORD old;
    if (!VirtualProtect(over, 5, PAGE_EXECUTE_READWRITE, &old)) { printf("not writable: %lu\n", GetLastError()); return NULL; }
    INT32 by = (INT32)(gate - (over + 5));
    over[0] = 0xE9; memcpy(over + 1, &by, 4);
    VirtualProtect(over, 5, old, &old);
    FlushInstructionCache(GetCurrentProcess(), over, 5);
    return copy;
}
static UINT WINAPI my_drives(LPCWSTR root) { InterlockedIncrement(&asked); return drives(root); }

__declspec(dllexport) BOOL WINAPI VerQueryValueA_(const void *b, const char *n, void **p, UINT *l) {
    BOOL (WINAPI *f)(const void *, const char *, void **, UINT *) = (void *)GetProcAddress(real, "VerQueryValueA");
    return f(b, n, p, l);
}
__declspec(dllexport) DWORD WINAPI GetFileVersionInfoSizeA_(const char *n, DWORD *z) {
    DWORD (WINAPI *f)(const char *, DWORD *) = (void *)GetProcAddress(real, "GetFileVersionInfoSizeA");
    return f(n, z);
}
__declspec(dllexport) HRESULT WINAPI CreateDXGIFactory1_(const IID *i, void **p) {
    HRESULT (WINAPI *f)(const IID *, void **) = (void *)GetProcAddress(real, "CreateDXGIFactory1");
    puts("mod: CreateDXGIFactory1");
    return f(i, p);
}
__declspec(dllexport) LONG WINAPI mod_asked(void) { return asked; }

BOOL WINAPI DllMain(HINSTANCE me, DWORD why, void *x) {
    if (why != DLL_PROCESS_ATTACH) return TRUE;
    char own[MAX_PATH], place[MAX_PATH];
    GetModuleFileNameA(me, own, sizeof own);
    GetSystemDirectoryA(place, sizeof place);
    strcat(place, strrchr(own, '\\'));
    real = LoadLibraryA(place);
    char is[MAX_PATH] = "";
    GetModuleFileNameA(real, is, sizeof is);
    printf("mod %s: the real one is %s\n", strrchr(own, '\\') + 1, !real ? "missing" : real == me ? "itself" : !_stricmp(is, place) ? "Windows'" : is);
    if (strstr(own, "dxgi")) drives = change(GetProcAddress(GetModuleHandleA("kernel32.dll"), "GetDriveTypeW"), my_drives);
    HMODULE plugin = LoadLibraryA("plugin.asi");
    printf("mod: plugin %s\n", plugin ? "loaded" : "missing");
    fflush(stdout);
    return TRUE;
}
#else
int main(void) {
    static const char *const names[] = {"dxgi.dll", "version.dll", "winmm.dll", "xinput1_3.dll"};
    for (int i = 0; i < 4; i++) {
        HMODULE m = LoadLibraryA(names[i]);
        char at[MAX_PATH] = "", mine[MAX_PATH];
        GetModuleFileNameA(m, at, sizeof at);
        GetModuleFileNameA(NULL, mine, sizeof mine);
        size_t n = strrchr(mine, '\\') + 1 - mine;
        printf("%s %s\n", names[i], !m ? "missing" : !_strnicmp(at, mine, n) ? "beside the game" : "Mast's");
    }
    static const IID factory = {0x770aae78, 0xf26f, 0x4dba, {0xa8, 0x29, 0x25, 0x3c, 0x83, 0xd1, 0xb3, 0x87}};
    HRESULT (WINAPI *make)(const IID *, void **) = (void *)GetProcAddress(GetModuleHandleA("dxgi.dll"), "CreateDXGIFactory1");
    void *f = NULL;
    HRESULT r = make ? make(&factory, &f) : E_FAIL;
    printf("factory %08lx %s\n", (unsigned long)r, f ? "made" : "none");
    DWORD (WINAPI *size)(const char *, DWORD *) = (void *)GetProcAddress(GetModuleHandleA("version.dll"), "GetFileVersionInfoSizeA");
    DWORD zero;
    printf("version of kernel32 %s\n", size && size("C:\\Windows\\System32\\kernel32.dll", &zero) ? "read" : "missing");
    UINT kind = GetDriveTypeW(L"C:\\");
    LONG (WINAPI *asked)(void) = (void *)GetProcAddress(GetModuleHandleA("dxgi.dll"), "mod_asked");
    printf("drive type %u, the mod was asked %ld times\n", kind, asked ? asked() : -1);
    return 0;
}
#endif
