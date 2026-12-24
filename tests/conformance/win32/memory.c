// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only

// Virtual memory and heaps.

#include "../test.h"

static u32 caught;
static i32 skip_access(EXCEPTION_POINTERS *e) { caught = e->record->code; return 1; }
#define CATCH(it) ({ caught = 0; __try { it; } __except (skip_access((EXCEPTION_POINTERS *)_exception_info())) {} caught; })

static void virtual_memory(void) {
    MEMORY_BASIC_INFORMATION m;
    SYSTEM_INFO s;
    GetSystemInfo(&s);
    FOR(GetSystemInfo); CASE("a 64-bit system");
    IS("page size", s.page, 4096); IS("allocation granularity", s.granularity, 65536); IS("architecture", s.architecture, ARCHITECTURE);

    FOR(VirtualAlloc); CASE("reserve alone");
    u8 *p = VirtualAlloc(0, 0x23456, MEM_RESERVE, PAGE_NOACCESS);
    TRUE_("result", p); IS("aligned to the granularity", (u64)p & 0xFFFF, 0);
    FOR(VirtualQuery); CASE("a reserved region");
    IS("result", VirtualQuery(p + 0x1234, &m, sizeof m), sizeof m);
    IS("base", m.base - (void *)p, 0x1000); IS("allocation base", m.allocation - (void *)p, 0); IS("state", m.state, MEM_RESERVE);
    IS("protect", m.protect, 0); IS("type", m.type, MEM_PRIVATE); IS("allocation protect", m.allocation_protect, PAGE_NOACCESS);
    IS("size, to the end of whole pages", m.size, 0x23000);
    FOR(VirtualAlloc); CASE("commit pages in a reserved region");
    LAST(VirtualAlloc(p + 0x2800, 0x1000, MEM_COMMIT, PAGE_READWRITE), p + 0x2000, ANY);
    VirtualQuery(p + 0x2000, &m, sizeof m);
    IS("pages that hold a byte of the range", m.size, 0x2000); IS("state", m.state, MEM_COMMIT); IS("protect", m.protect, PAGE_READWRITE);
    CASE("committed memory is zero");
    u64 sum = 0; for (int i = 0; i < 0x2000; i++) sum |= p[0x2000 + i];
    IS("bytes", sum, 0);
    CASE("committing again keeps the contents"); p[0x2000] = 7;
    LAST(VirtualAlloc(p + 0x2000, 0x1000, MEM_COMMIT, PAGE_READWRITE), p + 0x2000, ANY); IS("byte", p[0x2000], 7);
    CASE("an address that isn't reserved");
    LAST(VirtualAlloc((void *)((u64)p & 0xFFFFFFFFFFFF0000), 0x1000, MEM_RESERVE, PAGE_READWRITE), 0, ERROR_INVALID_ADDRESS);
    CASE("size 0"); LAST(VirtualAlloc(0, 0, MEM_COMMIT, PAGE_READWRITE), 0, ERROR_INVALID_PARAMETER);
    CASE("no type"); LAST(VirtualAlloc(0, 0x1000, 0, PAGE_READWRITE), 0, ERROR_INVALID_PARAMETER);
    CASE("a protection that doesn't exist"); LAST(VirtualAlloc(0, 0x1000, MEM_COMMIT, 0), 0, ERROR_INVALID_PARAMETER);
    CASE("MEM_COMMIT with no address reserves too");
    u8 *q = VirtualAlloc(0, 1, MEM_COMMIT, PAGE_READWRITE); TRUE_("result", q); VirtualQuery(q, &m, sizeof m); IS("size", m.size, 0x1000); VirtualFree(q, 0, MEM_RELEASE);

    FOR(VirtualProtect); CASE("to read only"); u32 old = 0;
    LAST(VirtualProtect(p + 0x2000, 1, PAGE_READONLY, &old), 1, ANY); IS("old protection", old, PAGE_READWRITE);
    IS("a write faults", CATCH(*(volatile u8 *)(p + 0x2000) = 1), STATUS_ACCESS_VIOLATION); IS("a read doesn't", CATCH((void)*(volatile u8 *)(p + 0x2000)), 0);
    IS("the next page is as it was", CATCH(*(volatile u8 *)(p + 0x3000) = 1), 0);
    CASE("pages that aren't committed"); LAST(VirtualProtect(p, 0x1000, PAGE_READWRITE, &old), 0, ERROR_INVALID_ADDRESS);
    CASE("no place for the old protection"); LAST(VirtualProtect(p + 0x2000, 1, PAGE_READWRITE, 0), 0, ERROR_NOACCESS);
    SEE("windows/win32/memory/creating-guard-pages"); CASE("a guard page");
    VirtualProtect(p + 0x2000, 0x1000, PAGE_READWRITE | PAGE_GUARD, &old);
    IS("the first access", CATCH(*(volatile u8 *)(p + 0x2000) = 1), STATUS_GUARD_PAGE); IS("the second", CATCH(*(volatile u8 *)(p + 0x2000) = 1), 0);
    VirtualQuery(p + 0x2000, &m, sizeof m); IS("protection after it", m.protect, PAGE_READWRITE);

    FOR(VirtualFree); CASE("decommit");
    LAST(VirtualFree(p + 0x2000, 0x1000, MEM_DECOMMIT), 1, ANY); VirtualQuery(p + 0x2000, &m, sizeof m); IS("state", m.state, MEM_RESERVE);
    IS("an access faults", CATCH((void)*(volatile u8 *)(p + 0x2000)), STATUS_ACCESS_VIOLATION);
    CASE("release with a size"); LAST(VirtualFree(p, 0x1000, MEM_RELEASE), 0, ERROR_INVALID_PARAMETER);
    CASE("release from the middle"); LAST(VirtualFree(p + 0x10000, 0, MEM_RELEASE), 0, ERROR_INVALID_ADDRESS);
    CASE("release"); LAST(VirtualFree(p, 0, MEM_RELEASE), 1, ANY); VirtualQuery(p, &m, sizeof m); IS("state", m.state, MEM_FREE); IS("protect", m.protect, PAGE_NOACCESS);
    CASE("release again"); LAST(VirtualFree(p, 0, MEM_RELEASE), 0, ERROR_INVALID_ADDRESS);
    FOR(VirtualQuery); CASE("the program's own image"); VirtualQuery((void *)virtual_memory, &m, sizeof m);
    IS("type", m.type, MEM_IMAGE); IS("allocation base", m.allocation, GetModuleHandleW(0)); IS("protect", m.protect, PAGE_EXECUTE_READ);
    CASE("an address above the program's"); IS("result", VirtualQuery((void *)0xFFFF800000000000, &m, sizeof m), 0);

    FOR(ReadProcessMemory); CASE("itself"); u64 from = 0x1122334455667788, to = 0, n = 0;
    LAST(ReadProcessMemory(GetCurrentProcess(), &from, &to, 8, &n), 1, ANY); IS("bytes", to, from); IS("count", n, 8);
    CASE("memory that isn't there"); IS("result", ReadProcessMemory(GetCurrentProcess(), (void *)8, &to, 8, &n), 0);
    FOR(WriteProcessMemory); CASE("itself"); to = 5; LAST(WriteProcessMemory(GetCurrentProcess(), &from, &to, 8, &n), 1, ANY); IS("bytes", from, 5);
}

static void heaps(void) {
    HANDLE h = GetProcessHeap();
    FOR(HeapAlloc); CASE("HEAP_ZERO_MEMORY");
    u8 *p = HeapAlloc(h, 8, 1000); u64 sum = 0; TRUE_("result", p); for (int i = 0; i < 1000; i++) sum |= p[i]; IS("bytes", sum, 0); IS("aligned to 16", (u64)p & 15, 0);
    FOR(HeapSize); CASE("a block"); IS("result", HeapSize(h, 0, p), 1000);
    FOR(HeapReAlloc); CASE("larger, with HEAP_ZERO_MEMORY"); p[999] = 5; p = HeapReAlloc(h, 8, p, 5000); TRUE_("result", p); IS("what was there", p[999], 5);
    sum = 0; for (int i = 1000; i < 5000; i++) sum |= p[i]; IS("what is new", sum, 0); IS("size", HeapSize(h, 0, p), 5000);
    CASE("smaller"); p = HeapReAlloc(h, 0, p, 10); IS("size", HeapSize(h, 0, p), 10);
    CASE("HEAP_REALLOC_IN_PLACE_ONLY to the same size"); TRUE_("the same place", HeapReAlloc(h, 0x10, p, 10) == p);
    FOR(HeapAlloc); CASE("0 bytes"); void *none = HeapAlloc(h, 0, 0); TRUE_("result", none); IS("size", HeapSize(h, 0, none), 0); HeapFree(h, 0, none);
    FOR(HeapValidate); CASE("the whole heap"); IS("result", HeapValidate(h, 0, 0), 1); CASE("a block"); IS("result", HeapValidate(h, 0, p), 1);
    FOR(HeapFree); CASE("a block"); IS("result", HeapFree(h, 0, p), 1); CASE("NULL"); IS("result", HeapFree(h, 0, 0), 1);
    FOR(HeapCreate); CASE("a heap that grows"); HANDLE own = HeapCreate(0, 0, 0); TRUE_("result", own);
    void *many[100]; int bad = 0; for (int i = 0; i < 100; i++) { many[i] = HeapAlloc(own, 0, 10000); if (!many[i]) bad++; else *(int *)many[i] = i; }
    for (int i = 0; i < 100; i++) if (*(int *)many[i] != i) bad++; IS("a hundred blocks", bad, 0);
    FOR(HeapFree); CASE("a block of a private heap"); IS("result", HeapFree(own, 0, many[50]), 1);
    {
        /* PROCESS_HEAP_ENTRY: lpData, cbData, cbOverhead, iRegionIndex, wFlags, then 24 bytes. */
        struct { void *data; u32 size; u8 overhead, region; u16 flags; u8 rest[24]; } e = { 0 };
        int busy = 0, freed = 0, seen5 = 0, sized = 1;
        FOR(HeapWalk); CASE("every block of a private heap");
        while (HeapWalk(own, &e)) {
            if (e.flags & 4) { busy++; if (e.size != 10000) sized = 0; if (e.data == many[5]) seen5 = 1; }
            else if (!(e.flags & 3)) freed++;
        }
        IS("the last call's error", GetLastError(), 259);
        IS("blocks in use", busy, 99); IS("their size", sized, 1); IS("a block it has", seen5, 1); TRUE_("the freed block", freed >= 1);
    }
    FOR(HeapDestroy); CASE("a private heap"); LAST(HeapDestroy(own), 1, ANY);
    FOR(HeapCreate); CASE("a largest size"); own = HeapCreate(0, 0x1000, 0x10000); TRUE_("result", own); IS("more than it holds", HeapAlloc(own, 0, 0x20000), 0);
    FOR(HeapAlloc); CASE("HEAP_GENERATE_EXCEPTIONS without memory"); IS("exception", CATCH(HeapAlloc(own, 4, 0x20000)), 0xC0000017); HeapDestroy(own);

    FOR(LocalAlloc); CASE("LPTR"); p = LocalAlloc(0x40, 64); sum = 0; for (int i = 0; i < 64; i++) sum |= p[i]; IS("bytes", sum, 0);
    FOR(LocalSize); CASE("a fixed block"); IS("result", LocalSize(p), 64); FOR(LocalLock); CASE("a fixed block"); IS("is its address", LocalLock(p) == p, 1);
    FOR(LocalFree); CASE("a fixed block"); IS("result", LocalFree(p), 0); CASE("NULL"); IS("result", LocalFree(0), 0);
    FOR(GlobalAlloc); CASE("GMEM_MOVEABLE"); HANDLE g = GlobalAlloc(2, 100); u8 *at = GlobalLock(g); TRUE_("lock", at); at[0] = 9; at[99] = 8;
    FOR(GlobalUnlock); CASE("the last lock"); LAST(GlobalUnlock(g), 0, 0); CASE("a block without a lock"); LAST(GlobalUnlock(g), 0, 158);
    FOR(GlobalReAlloc); CASE("a moveable block"); g = GlobalReAlloc(g, 5000, 2 | 0x40); at = GlobalLock(g); IS("the first byte", at[0], 9); IS("the last", at[99], 8); IS("a new one", at[4999], 0);
    FOR(GlobalSize); CASE("a moveable block"); TRUE_("at least what was asked for", GlobalSize(g) >= 5000); GlobalUnlock(g); FOR(GlobalFree); CASE("a moveable block"); IS("result", GlobalFree(g), 0);
}

void test(void) { virtual_memory(); heaps(); }
