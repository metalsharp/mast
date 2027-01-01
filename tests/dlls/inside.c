// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// A program with DLLs in no file: inside.exe PART. It reads inner.box and second.box into its memory and from then on answers for inner.dll
// and second.dll with functions of its own before those of ntdll that Windows' loader uses. What these give and take is on Microsoft's
// pages of NtOpenFile, NtCreateSection, ZwMapViewOfSection and so on.
#define _WIN32_WINNT 0x0A00
#include <stdio.h>
#include <wchar.h>
#include "hooks.h"
static int failed, checks;
#define CHECK(x) do { checks++; if (!(x)) { failed++; printf("  line %d: %s, error %lu\n", __LINE__, #x, GetLastError()); } } while (0)
typedef int (*PLAIN)(void);
__declspec(dllimport) int near_f(void);
#define NOT_AT_BASE 0x40000003
#define NOT_FOUND ((STATUS)0xC0000034)

// How the program gives its DLLs: laid out in plain memory with the last rights of each section and still to be moved, as
// STATUS_IMAGE_NOT_AT_BASE says; moved there already; or as another file, which they are in.
enum { AS_IT_IS, MOVED, ANOTHER } how;
static const WCHAR *const names[] = { L"inner.dll", L"second.dll" };
static const char *const boxes[] = { "inner.box", "second.box" };
static BYTE *box[2];
static void *laid[2];
static LONG open_handles, mapped, unmapped, loads_more;
#define FILE_OF(i) ((HANDLE)(ULONG_PTR)(0x51000004 + 16 * (i)))
#define SECTION_OF(i) ((HANDLE)(ULONG_PTR)(0x52000004 + 16 * (i)))
static int number(HANDLE h, HANDLE first) { ULONG_PTR n = ((ULONG_PTR)h - (ULONG_PTR)first) / 16; return n < 2 && (ULONG_PTR)first + 16 * n == (ULONG_PTR)h ? (int)n : -1; }

static WCHAR home[MAX_PATH];
// Which of them a name is: only in the program's own folder.
static int which(ATTRIBUTES *a) {
    size_t n = wcslen(home);
    if (a->root || a->name->size / 2 < n + 4 || wcsncmp(a->name->text, L"\\??\\", 4) || _wcsnicmp(a->name->text + 4, home, n)) return -1;
    for (int i = 0; i < 2; i++) if (a->name->size / 2 == n + 4 + wcslen(names[i]) && !_wcsnicmp(a->name->text + 4 + n, names[i], wcslen(names[i]))) return i;
    return -1;
}
static IMAGE_NT_HEADERS *headers(BYTE *b) { return (IMAGE_NT_HEADERS *)(b + ((IMAGE_DOS_HEADER *)b)->e_lfanew); }
static BYTE *lay_out(int i) {
    IMAGE_NT_HEADERS *nt = headers(box[i]);
    BYTE *to = (BYTE *)VirtualAlloc(NULL, nt->OptionalHeader.SizeOfImage, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE);
    IMAGE_SECTION_HEADER *s = IMAGE_FIRST_SECTION(nt);
    DWORD old;
    memcpy(to, box[i], nt->OptionalHeader.SizeOfHeaders);
    for (int k = 0; k < nt->FileHeader.NumberOfSections; k++) memcpy(to + s[k].VirtualAddress, box[i] + s[k].PointerToRawData, min(s[k].SizeOfRawData, s[k].Misc.VirtualSize));
    if (how == MOVED) {
        IMAGE_DATA_DIRECTORY d = nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_BASERELOC];
        ULONG_PTR by = (ULONG_PTR)to - nt->OptionalHeader.ImageBase;
        for (BYTE *b = to + d.VirtualAddress; b < to + d.VirtualAddress + d.Size; b += ((IMAGE_BASE_RELOCATION *)b)->SizeOfBlock) {
            IMAGE_BASE_RELOCATION *r = (IMAGE_BASE_RELOCATION *)b;
            WORD *w = (WORD *)(r + 1);
            for (unsigned k = 0; k < (r->SizeOfBlock - sizeof *r) / 2; k++) if (w[k] >> 12) *(ULONG_PTR *)(to + r->VirtualAddress + (w[k] & 0xFFF)) += by;
        }
    }
    VirtualProtect(to, nt->OptionalHeader.SizeOfHeaders, PAGE_READONLY, &old);
    for (int k = 0; k < nt->FileHeader.NumberOfSections; k++) {
        DWORD c = s[k].Characteristics;
        VirtualProtect(to + s[k].VirtualAddress, s[k].Misc.VirtualSize, c & IMAGE_SCN_MEM_EXECUTE ? PAGE_EXECUTE_READ : c & IMAGE_SCN_MEM_WRITE ? PAGE_READWRITE : PAGE_READONLY, &old);
    }
    return to;
}
// The same question about the box's own file.
static ATTRIBUTES *of_box(ATTRIBUTES *a, int i, ATTRIBUTES *b, NAME *n, WCHAR *text) {
    n->size = (USHORT)(2 * swprintf(text, MAX_PATH, L"\\??\\%ls%hs", home, boxes[i])); n->room = n->size + 2; n->text = text;
    *b = *a; b->name = n;
    return b;
}
static STATUS WINAPI my_ask(ATTRIBUTES *a, FILE_BASIC_INFO *facts) {
    int i = which(a);
    ATTRIBUTES b; NAME n; WCHAR text[MAX_PATH];
    if (i < 0) return pass_ask(a, facts);
    if (how == ANOTHER) return pass_ask(of_box(a, i, &b, &n, text), facts);
    memset(facts, 0, sizeof *facts);
    facts->FileAttributes = FILE_ATTRIBUTE_ARCHIVE;
    return 0;
}
static STATUS WINAPI my_open(HANDLE *h, ACCESS_MASK access, ATTRIBUTES *a, void *io, ULONG share, ULONG options) {
    int i = which(a);
    ATTRIBUTES b; NAME n; WCHAR text[MAX_PATH];
    if (i < 0) return pass_open(h, access, a, io, share, options);
    if (how == ANOTHER) return pass_open(h, access, of_box(a, i, &b, &n, text), io, share, options);
    *h = FILE_OF(i); open_handles++;
    return 0;
}
static STATUS WINAPI my_make(HANDLE *h, ACCESS_MASK access, ATTRIBUTES *a, LARGE_INTEGER *size, ULONG protect, ULONG kind, HANDLE file) {
    int i = number(file, FILE_OF(0));
    if (i < 0) return pass_make(h, access, a, size, protect, kind, file);
    CHECK(kind == SEC_IMAGE);
    *h = SECTION_OF(i); open_handles++;
    return 0;
}
static STATUS WINAPI my_map(HANDLE h, HANDLE process, void **base, ULONG_PTR zeros, SIZE_T commit, LARGE_INTEGER *offset, SIZE_T *size, ULONG share, ULONG kind, ULONG protect) {
    int i = number(h, SECTION_OF(0));
    // One that loads a DLL itself meanwhile.
    if (loads_more) { loads_more = 0; CHECK(LoadLibraryA("base.dll") && LoadLibraryA("winmm.dll")); }
    if (i < 0) return pass_map(h, process, base, zeros, commit, offset, size, share, kind, protect);
    CHECK(process == GetCurrentProcess() && !laid[i]);
    *base = laid[i] = lay_out(i);
    *size = headers(box[i])->OptionalHeader.SizeOfImage;
    mapped++;
    return how == MOVED ? 0 : NOT_AT_BASE;
}
static STATUS WINAPI my_close(HANDLE h) {
    if (number(h, FILE_OF(0)) < 0 && number(h, SECTION_OF(0)) < 0) return pass_close(h);
    open_handles--;
    return 0;
}
static STATUS WINAPI my_unmap(HANDLE process, void *at) {
    for (int i = 0; i < 2; i++) if (at && at == laid[i]) { laid[i] = NULL; unmapped++; return VirtualFree(at, 0, MEM_RELEASE) ? 0 : NOT_FOUND; }
    return pass_unmap(process, at);
}
static void answers(void) {
    GetModuleFileNameW(NULL, home, MAX_PATH);
    wcsrchr(home, L'\\')[1] = 0;
    for (int i = 0; i < 2; i++) {
        FILE *f = fopen(boxes[i], "rb");
        CHECK(f != NULL);
        box[i] = (BYTE *)calloc(1, 1 << 20);
        CHECK(fread(box[i], 1, 1 << 20, f) > 4096);
        fclose(f);
    }
    hooks[ASKS] = (void *)my_ask; hooks[OPENS] = (void *)my_open; hooks[MAKES] = (void *)my_make;
    hooks[MAPS] = (void *)my_map; hooks[CLOSES] = (void *)my_close; hooks[UNMAPS] = (void *)my_unmap;
    put_hooks();
}
static DWORD WINAPI asks_its_own(void *f) { return ((PLAIN)f)(); }
static void loads(void) {
    char at[MAX_PATH], whole[4 * MAX_PATH];
    int gone = 0;
    MEMORY_BASIC_INFORMATION m;
    HMODULE inner = LoadLibraryA("inner.dll");
    PLAIN f = (PLAIN)GetProcAddress(inner, "inner_f"), mine = (PLAIN)GetProcAddress(inner, "inner_mine");
    CHECK(inner && f && f() == 10000 + 1 + 2 + 500 + 1077);
    if (!f) return;
    // Its thread-local storage, in this thread and in one that comes after it.
    HANDLE t = CreateThread(NULL, 0, asks_its_own, (void *)mine, 0, NULL);
    DWORD code = 0;
    CHECK(mine() == 77 && WaitForSingleObject(t, 10000) == 0 && GetExitCodeThread(t, &code) && code == 77);
    // It is a module as any other, by its name, its path and its addresses.
    snprintf(whole, sizeof whole, "%lsinner.dll", home);
    CHECK(GetModuleFileNameA(inner, at, MAX_PATH) && !_stricmp(at, whole));
    CHECK(GetModuleHandleA("inner.dll") == inner && GetModuleHandleA("second.dll") && GetModuleHandleA("far.dll"));
    HMODULE of = NULL;
    CHECK(GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, (char *)(void *)f, &of) && of == inner);
    CHECK(LoadLibraryA(whole) == inner && LoadLibraryExA("INNER", NULL, 0) == inner && FreeLibrary(inner) && FreeLibrary(inner));
    // The import tables and what was moved have the rights that the program gave them.
    CHECK(VirtualQuery((void *)f, &m, sizeof m) && m.Protect == PAGE_EXECUTE_READ);
    ((void (*)(int *))GetProcAddress(inner, "inner_tells"))(&gone);
    CHECK(FreeLibrary(inner) && gone == 1 && !GetModuleHandleA("inner.dll") && !GetModuleHandleA("second.dll"));
    CHECK(VirtualQuery((void *)inner, &m, sizeof m) && m.State == MEM_FREE);
    // Its data alone.
    HMODULE data = LoadLibraryExA("inner.dll", NULL, LOAD_LIBRARY_AS_DATAFILE);
    CHECK(data && *(WORD *)((ULONG_PTR)data & ~(ULONG_PTR)3) == IMAGE_DOS_SIGNATURE && !GetModuleHandleA("inner.dll") && FreeLibrary(data));
    CHECK(how == ANOTHER || (mapped == 3 && unmapped == 3));
    CHECK(open_handles == 0);
    // An image whose imports aren't loaded nor its code run: a module of the process's all the same, which its name finds.
    HMODULE bare = LoadLibraryExA("inner.dll", NULL, DONT_RESOLVE_DLL_REFERENCES);
    CHECK(bare && GetModuleHandleA("inner.dll") == bare && !GetModuleHandleA("second.dll") && FreeLibrary(bare) && !GetModuleHandleA("inner.dll"));
    CHECK(!LoadLibraryA("no_such.dll") && GetLastError() == ERROR_MOD_NOT_FOUND);
}
static void as_it_is(void) { answers(); loads(); }
static void moved(void) { how = MOVED; answers(); loads(); }
static void another(void) { how = ANOTHER; answers(); loads(); }
// Its code loads other DLLs while it is asked for one.
static void again(void) {
    answers();
    CHECK(loads_more = 1);
    HMODULE inner = LoadLibraryA("inner.dll");
    PLAIN f = (PLAIN)GetProcAddress(inner, "inner_f");
    CHECK(f && f() == 11580 && loads_more == 0);
    PLAIN up = (PLAIN)GetProcAddress(GetModuleHandleA("base.dll"), "base_up");
    CHECK(up && up() == 1);
}

// Functions that only pass it on change nothing: a DLL comes to where it was before, as an image, and Windows' own are there. One that
// takes the view away again and refuses is heard.
static STATUS WINAPI refuses(HANDLE h, HANDLE process, void **base, ULONG_PTR zeros, SIZE_T commit, LARGE_INTEGER *offset, SIZE_T *size, ULONG share, ULONG kind, ULONG protect) {
    STATUS r = pass_map(h, process, base, zeros, commit, offset, size, share, kind, protect);
    if (r < 0) return r;
    ((UNMAP)own[UNMAPS])(process, *base);
    return (STATUS)0xC0000022;
}
static void alike(int refused) {
    MEMORY_BASIC_INFORMATION m;
    HMODULE before = LoadLibraryA("base.dll");
    CHECK(before && FreeLibrary(before));
    if (refused) hooks[MAPS] = (void *)refuses;
    put_hooks();
    HMODULE now = LoadLibraryA("base.dll");
    if (refused) { CHECK(!now && GetLastError() == ERROR_ACCESS_DENIED && !GetModuleHandleA("base.dll")); return; }
    CHECK(now == before && counts[MAPS] == 1 && counts[OPENS] == 1 && counts[MAKES] == 1 && counts[CLOSES] == 2);
    CHECK(VirtualQuery((void *)now, &m, sizeof m) && m.Type == MEM_IMAGE && m.AllocationBase == (void *)now);
    CHECK(((PLAIN)GetProcAddress(now, "base_up"))() == 1 && FreeLibrary(now) && counts[UNMAPS] == 1);
    CHECK(VirtualQuery((void *)now, &m, sizeof m) && m.State == MEM_FREE);
    CHECK(LoadLibraryA("api-ms-win-core-synch-l1-2-0.dll") && LoadLibraryA("winmm.dll") && LoadLibraryA("C:\\Windows\\System32\\version.dll"));
}
static void alike_passes(void) { alike(0); }
static void alike_refuses(void) { alike(1); }

// Exports of a loaded DLL that the program leads elsewhere, which may be outside the DLL.
static DWORD *entry(BYTE *b, const char *name) {
    IMAGE_EXPORT_DIRECTORY *e = (IMAGE_EXPORT_DIRECTORY *)(b + headers(b)->OptionalHeader.DataDirectory[0].VirtualAddress);
    for (DWORD i = 0; i < e->NumberOfNames; i++) if (!strcmp((char *)b + ((DWORD *)(b + e->AddressOfNames))[i], name)) return (DWORD *)(b + e->AddressOfFunctions) + ((WORD *)(b + e->AddressOfNameOrdinals))[i];
    return NULL;
}
static void lead(DWORD *place, DWORD to) {
    DWORD old;
    VirtualProtect(place, 4, PAGE_READWRITE, &old); *place = to; VirtualProtect(place, 4, old, &old);
}
static void outside(void) {
    BYTE *k = (BYTE *)GetModuleHandleA("kernel32.dll"), *code = NULL;
    DWORD size = headers(k)->OptionalHeader.SizeOfImage, *place = entry(k, "FreeLibrary"), old, was = *place;
    void *real = (void *)GetProcAddress((HMODULE)k, "FreeLibrary");
#ifdef _WIN64
    for (BYTE *at = (BYTE *)(((ULONG_PTR)k + size + 0xFFFF) & ~(ULONG_PTR)0xFFFF); !code && at < k + 0x7FFF0000; at += 0x10000) code = (BYTE *)VirtualAlloc(at, 4096, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
#else
    // Below it, where the sum goes past 4 GB.
    (void)size;
    for (BYTE *at = (BYTE *)0x20000000; !code && at < k; at += 0x10000) code = (BYTE *)VirtualAlloc(at, 4096, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
#endif
    CHECK(code != NULL);
    jump(code, real);
    lead(place, (DWORD)(code - k));
    // It isn't code yet.
    CHECK(!GetProcAddress((HMODULE)k, "FreeLibrary") && GetLastError() == ERROR_PROC_NOT_FOUND);
    CHECK(VirtualProtect(code, 4096, PAGE_EXECUTE_READ, &old));
    CHECK((void *)GetProcAddress((HMODULE)k, "FreeLibrary") == (void *)code);
    HMODULE m = LoadLibraryA("free.dll");
    void *(*f)(void) = (void *(*)(void))GetProcAddress(m, "free_f");
    CHECK(f && f() == (void *)code && ((BOOL (WINAPI *)(HMODULE))f())(m) && !GetModuleHandleA("free.dll"));
    lead(place, 0xFFFFF000);
    CHECK(!GetProcAddress((HMODULE)k, "FreeLibrary"));
    lead(place, was);
    CHECK((void *)GetProcAddress((HMODULE)k, "FreeLibrary") == real);
}

// One that puts such functions into a process which it starts, before that has any DLL but the system's: browsers do for their helpers.
static void helper(void) {
    char line[MAX_PATH + 16];
    STARTUPINFOA start = { sizeof start };
    PROCESS_INFORMATION p;
    BYTE page[HOOKS * 64] = { 0 }, *there;
    DWORD old, code = 0;
    GetModuleFileNameA(NULL, line + 1, MAX_PATH); line[0] = '"'; strcat(line, "\" child");
    CHECK(CreateProcessA(NULL, line, NULL, NULL, TRUE, CREATE_SUSPENDED, NULL, NULL, &start, &p));
    there = (BYTE *)VirtualAllocEx(p.hProcess, NULL, 8192, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE);
    CHECK(there != NULL);
    for (int i = 0; i < HOOKS; i++) {
        BYTE *f = (BYTE *)GetProcAddress(GetModuleHandleA("ntdll.dll"), hook_names[i]), *to = page + 64 * i, *count = there + 4096 + 4 * i;
        // lock inc dword [count], and the function as it was.
        to[0] = 0xF0; to[1] = 0xFF; to[2] = 0x05;
#ifdef _WIN64
        *(LONG *)(to + 3) = (LONG)(count - (there + 64 * i + 7));
#else
        *(BYTE **)(to + 3) = count;
#endif
        memcpy(to + 7, f, STUB);
        BYTE go[16];
        int n = jump(go, there + 64 * i);
        CHECK(VirtualProtectEx(p.hProcess, f, n, PAGE_EXECUTE_READWRITE, &old) && WriteProcessMemory(p.hProcess, f, go, n, NULL) && VirtualProtectEx(p.hProcess, f, n, old, &old));
    }
    CHECK(WriteProcessMemory(p.hProcess, there, page, sizeof page, NULL));
    ResumeThread(p.hThread);
    CHECK(WaitForSingleObject(p.hProcess, 30000) == 0 && GetExitCodeProcess(p.hProcess, &code) && code == 0);
}
static void child(void) {
    // What it is linked to came by those functions: near.dll and far.dll.
    BYTE *f = (BYTE *)GetProcAddress(GetModuleHandleA("ntdll.dll"), hook_names[0]);
    LONG *n;
    CHECK(near_f() == 1077);
#ifdef _WIN64
    CHECK(f[0] == 0xFF && f[1] == 0x25);
    n = (LONG *)(*(BYTE **)(f + 6) + 4096);
#else
    CHECK(f[0] == 0x68);
    n = (LONG *)(*(BYTE **)(f + 1) + 4096);
#endif
    CHECK(n[ASKS] >= 2 && n[OPENS] == 2 && n[MAKES] == 2 && n[MAPS] == 2 && n[CLOSES] >= 4);
}
static const struct { const char *name; void (*run)(void); } parts[] = { { "as-it-is", as_it_is }, { "moved", moved }, { "another", another }, { "again", again }, { "passes", alike_passes }, { "refuses", alike_refuses }, { "outside", outside }, { "helper", helper }, { "child", child } };
int main(int n, char **a) {
    setvbuf(stdout, NULL, _IONBF, 0);
    for (unsigned i = 0; i < sizeof parts / sizeof *parts; i++) if (n > 1 && !strcmp(a[1], parts[i].name)) parts[i].run();
    printf("%s: %d checks, %d failed\n", n > 1 ? a[1] : "?", checks, failed);
    return failed != 0;
}
