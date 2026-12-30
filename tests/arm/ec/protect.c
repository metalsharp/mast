// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only

// Translated x86-64 code writing to pages while other threads tighten their protection with VirtualProtect (PAGE_READONLY,
// PAGE_NOACCESS) or decommit them under ARM64EC. Every refused write must reach the vectored exception handler cleanly rather
// than crashing the process with a host protection fault.
#include <windows.h>
#include <stdio.h>

enum { REGION_SIZE = 65536 };

static BYTE *volatile dst_base;
static BYTE *src_base;
static volatile SIZE_T protect_gran = 16384;
static volatile LONG decommit_mode;
static volatile LONG veh_count;
static volatile LONG stop_flag;

typedef void (*movs_fn)(BYTE *dst, const BYTE *src, SIZE_T len);
typedef void (*loop_fn)(BYTE *dst, BYTE val, SIZE_T len);

static movs_fn fn_movs;
static loop_fn fn_loop;

static LONG CALLBACK on_fault(EXCEPTION_POINTERS *e) {
    EXCEPTION_RECORD *rec = e->ExceptionRecord;
    if (rec->ExceptionCode == STATUS_ACCESS_VIOLATION && rec->NumberParameters >= 2 && rec->ExceptionInformation[0] == 1) {
        ULONG_PTR addr = rec->ExceptionInformation[1];
        ULONG_PTR base = (ULONG_PTR)dst_base;
        if (addr >= base && addr < base + REGION_SIZE) {
            SIZE_T gran = protect_gran;
            ULONG_PTR page = addr & ~(gran - 1);
            DWORD old = 0;
            if (decommit_mode) VirtualAlloc((void *)page, gran, MEM_COMMIT, PAGE_READWRITE);
            VirtualProtect((void *)page, gran, PAGE_READWRITE, &old);
            InterlockedIncrement(&veh_count);
            return EXCEPTION_CONTINUE_EXECUTION;
        }
    }
    return EXCEPTION_CONTINUE_SEARCH;
}

static DWORD WINAPI writer_thread(void *arg) {
    SIZE_T tid = (SIZE_T)arg;
    SIZE_T iter = 0;
    while (!stop_flag) {
        SIZE_T off = (tid * 16384 + (iter & 7) * 2048) % (REGION_SIZE - 2048);
        if ((tid & 1) == 0) {
            fn_movs(dst_base + off, src_base + 3, 2048);
        } else {
            fn_loop(dst_base + off, (BYTE)(iter & 0xFF), 2048);
        }
        iter++;
    }
    return 0;
}

static DWORD WINAPI protect_thread(void *arg) {
    SIZE_T pid = (SIZE_T)arg;
    SIZE_T gran = protect_gran;
    SIZE_T chunks = REGION_SIZE / gran;
    SIZE_T idx = pid;
    while (!stop_flag) {
        BYTE *page = dst_base + (idx % chunks) * gran;
        DWORD old = 0;
        if (decommit_mode && (pid & 1) != 0) {
            VirtualFree(page, gran, MEM_DECOMMIT);
        } else {
            VirtualProtect(page, gran, decommit_mode ? PAGE_NOACCESS : PAGE_READONLY, &old);
        }
        idx++;
    }
    return 0;
}

static LONG run_phase(SIZE_T gran, LONG mode, DWORD ms) {
    DWORD old = 0;
    VirtualAlloc(dst_base, REGION_SIZE, MEM_COMMIT, PAGE_READWRITE);
    VirtualProtect(dst_base, REGION_SIZE, PAGE_READWRITE, &old);
    protect_gran = gran;
    decommit_mode = mode;
    InterlockedExchange(&veh_count, 0);
    InterlockedExchange(&stop_flag, 0);

    HANDLE threads[6];
    for (SIZE_T i = 0; i < 4; i++) threads[i] = CreateThread(0, 0, writer_thread, (void *)i, 0, 0);
    for (SIZE_T i = 0; i < 2; i++) threads[4 + i] = CreateThread(0, 0, protect_thread, (void *)i, 0, 0);
    Sleep(ms);
    InterlockedExchange(&stop_flag, 1);
    WaitForMultipleObjects(6, threads, TRUE, INFINITE);
    for (int i = 0; i < 6; i++) CloseHandle(threads[i]);

    VirtualAlloc(dst_base, REGION_SIZE, MEM_COMMIT, PAGE_READWRITE);
    VirtualProtect(dst_base, REGION_SIZE, PAGE_READWRITE, &old);
    return veh_count;
}

int main(void) {
    setvbuf(stdout, NULL, _IONBF, 0);
    // Load a bridge DLL if available so the host bridge signal handler is active too.
    if (!LoadLibraryA("d3d12.dll")) LoadLibraryA("xinput1_4.dll");

    AddVectoredExceptionHandler(1, on_fault);

    src_base = VirtualAlloc(0, REGION_SIZE, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE);
    dst_base = VirtualAlloc(0, REGION_SIZE, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE);
    if (!src_base || !dst_base) { printf("VirtualAlloc failed\n"); return 1; }
    memset(src_base, 0xAB, REGION_SIZE);

    // x86-64 rep movsb stub (Windows x64 ABI: rcx=dst, rdx=src, r8=len)
    static const BYTE stub_movs[] = {
        0x57, 0x56, 0x48, 0x89, 0xCF, 0x48, 0x89, 0xD6,
        0x4C, 0x89, 0xC1, 0xF3, 0xA4, 0x5E, 0x5F, 0xC3,
    };
    // x86-64 byte-store loop stub (Windows x64 ABI: rcx=dst, dl=val, r8=len)
    static const BYTE stub_loop[] = {
        0x4D, 0x85, 0xC0, 0x74, 0x09, 0x88, 0x11,
        0x48, 0xFF, 0xC1, 0x49, 0xFF, 0xC8, 0x75, 0xF6, 0xC3,
    };
    BYTE *code_a = VirtualAlloc(0, 4096, MEM_RESERVE | MEM_COMMIT, PAGE_EXECUTE_READWRITE);
    BYTE *code_b = VirtualAlloc(0, 4096, MEM_RESERVE | MEM_COMMIT, PAGE_EXECUTE_READWRITE);
    if (!code_a || !code_b) { printf("code VirtualAlloc failed\n"); return 1; }
    memcpy(code_a, stub_movs, sizeof stub_movs);
    memcpy(code_b, stub_loop, sizeof stub_loop);
    fn_movs = (movs_fn)(void *)code_a;
    fn_loop = (loop_fn)(void *)code_b;

    LONG n16 = run_phase(16384, 0, 1200);
    LONG n4 = run_phase(4096, 0, 1200);
    LONG nd = run_phase(4096, 1, 800);
    if (n16 <= 0 || n4 <= 0 || nd <= 0) {
        printf("concurrent VirtualProtect under ARM64EC: WRONG (faults %ld, %ld, %ld)\n", n16, n4, nd);
        return 1;
    }
    printf("concurrent VirtualProtect under ARM64EC: ok (%ld, %ld, %ld faults)\n", n16, n4, nd);
    return 0;
}
