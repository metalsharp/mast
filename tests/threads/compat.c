// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// 32-bit code in a 64-bit program: the selector 0x23 is there on Windows, and a far jump, call or return to it goes on in 32-bit mode.
// Protections look at what the processor does there: a CPUID in the last two bytes below 4 GB goes on at 0, where nothing is.
// And calls of Windows' functions with a stack that isn't aligned.
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int checks, failed;
#define IS(what, it) do { checks++; if (!(it)) { failed++; printf("FAIL: %s\n", what); } } while (0)

// cross(how, to, stack, regs): goes to the 32-bit code at `to` with `stack`: by a far jump 0, return 1, call 2, or iretq 3, and by
// 4 to 7 the same with a prefix that says nothing there. That code
// comes back to `back` by a far return with the selector 0x33. EAX goes in and out.
extern unsigned cross(int how, unsigned to, unsigned stack, unsigned eax);
extern void crossed_back(void);
__attribute__((used)) unsigned long long saved[10];
__attribute__((used)) struct { unsigned at; unsigned short selector; } __attribute__((packed)) far_place;
__asm__(".text\n.globl cross\ncross:\n"
        " movq %rbx, saved(%rip)\n movq %rbp, saved+8(%rip)\n movq %rsi, saved+16(%rip)\n movq %rdi, saved+24(%rip)\n movq %r12, saved+32(%rip)\n"
        " movq %r13, saved+40(%rip)\n movq %r14, saved+48(%rip)\n movq %r15, saved+56(%rip)\n movq %rsp, saved+64(%rip)\n"
        " movl %r9d, %eax\n movl %r8d, %r8d\n movl %edx, %edx\n movl %edx, far_place(%rip)\n movw $0x23, far_place+4(%rip)\n movq %r8, %rsp\n"
        " cmpl $1, %ecx\n je 1f\n cmpl $2, %ecx\n je 2f\n cmpl $3, %ecx\n je 3f\n"
        " cmpl $4, %ecx\n je 4f\n cmpl $5, %ecx\n je 5f\n cmpl $6, %ecx\n je 6f\n cmpl $7, %ecx\n je 7f\n"
        " ljmp *far_place(%rip)\n"
        "1: pushq $0x23\n pushq %rdx\n lretq\n"
        "2: lcall *far_place(%rip)\n jmp crossed_back\n"
        "3: pushq $0x2B\n pushq %r8\n pushfq\n pushq $0x23\n pushq %rdx\n iretq\n"
        "4: .byte 0xF2\n ljmp *far_place(%rip)\n"
        "5: pushq $0x23\n pushq %rdx\n .byte 0xF3\n lretq\n"
        "6: .byte 0xF3\n lcall *far_place(%rip)\n jmp crossed_back\n"
        "7: pushq $0x2B\n pushq %r8\n pushfq\n pushq $0x23\n pushq %rdx\n .byte 0xF2\n iretq\n"
        ".globl crossed_back\ncrossed_back:\n"
        " movq saved(%rip), %rbx\n movq saved+8(%rip), %rbp\n movq saved+16(%rip), %rsi\n movq saved+24(%rip), %rdi\n movq saved+32(%rip), %r12\n"
        " movq saved+40(%rip), %r13\n movq saved+48(%rip), %r14\n movq saved+56(%rip), %r15\n movq saved+64(%rip), %rsp\n ret\n");

static BYTE *low;
static unsigned stack_top;
// Code that ends with a far jump to `back_low`, 64-bit code below 4 GB that jumps to crossed_back.
static unsigned put(unsigned at, const BYTE *code, int n) { memcpy(low + at, code, n); return (unsigned)(ULONG_PTR)low + at; }
static unsigned back_low;
static unsigned with_back(unsigned at, const BYTE *code, int n) {
    unsigned a = put(at, code, n);
    BYTE *p = low + at + n;
    p[0] = 0xEA; memcpy(p + 1, &back_low, 4); p[5] = 0x33; p[6] = 0;
    return a;
}

static EXCEPTION_RECORD seen;
static CONTEXT at_fault;
static int faults, mode;
static unsigned resume_at;
static LONG CALLBACK handler(EXCEPTION_POINTERS *e) {
    faults++;
    seen = *e->ExceptionRecord;
    at_fault = *e->ContextRecord;
    e->ContextRecord->EFlags &= ~0x100;
    if (faults > 3) return EXCEPTION_CONTINUE_SEARCH;
    if (mode == 1) { e->ContextRecord->Rip = resume_at; return EXCEPTION_CONTINUE_EXECUTION; }  // still with 0x23
    e->ContextRecord->SegCs = 0x33;
    e->ContextRecord->Rip = (ULONG_PTR)crossed_back;
    return EXCEPTION_CONTINUE_EXECUTION;
}

typedef LONG (NTAPI *QueryMemory)(HANDLE, void *, int, void *, SIZE_T, SIZE_T *);
// Calls f with six arguments and a stack that is 8 bytes off.
extern LONG crooked(void *f, void **a);
__asm__(".text\n.globl crooked\ncrooked:\n pushq %rbx\n pushq %rsi\n movq %rsp, %rbx\n movq %rcx, %rax\n movq %rdx, %rsi\n andq $-16, %rsp\n subq $0x48, %rsp\n"
        " movq (%rsi), %rcx\n movq 8(%rsi), %rdx\n movq 16(%rsi), %r8\n movq 24(%rsi), %r9\n movq 32(%rsi), %r10\n movq %r10, 32(%rsp)\n movq 40(%rsi), %r10\n movq %r10, 40(%rsp)\n"
        " call *%rax\n movq %rbx, %rsp\n popq %rsi\n popq %rbx\n ret\n");

// Rosetta ends a process at a far jump without such a prefix, and one whose 32-bit code jumps to the selector 0x33, see docs/rosetta.md.
// So with the argument `rosetta` no code does either, and each part ends with a fault.
static int one_way;
int main(int count, char **given) {
    GUID hid = { 0 };
    void (WINAPI *of_hid)(GUID *) = (void (WINAPI *)(GUID *))(void *)GetProcAddress(LoadLibraryA("hid.dll"), "HidD_GetHidGuid");
    IS("hid.dll", of_hid != NULL);
    if (of_hid) of_hid(&hid);
    IS("its first answer", hid.Data1 == 0x4D1E55B2);
    one_way = count > 1 && !strcmp(given[1], "rosetta");
    int only = count > 2 ? atoi(given[2]) : -1;
    setvbuf(stdout, NULL, _IONBF, 0);
    low = VirtualAlloc((void *)0x20000000, 0x20000, MEM_RESERVE | MEM_COMMIT, PAGE_EXECUTE_READWRITE);
    IS("memory below 4 GB", low == (BYTE *)0x20000000);
    stack_top = (unsigned)(ULONG_PTR)low + 0x1F000;
    // jmp [rip]; the address
    BYTE to_back[14] = { 0xFF, 0x25, 0, 0, 0, 0 };
    void *b = crossed_back; memcpy(to_back + 6, &b, 8);
    back_low = put(0x100, to_back, 14);

    // inc eax; add eax, 5: in 64-bit code the first byte is a prefix of the next.
    static const BYTE inc[] = { 0x40, 0x83, 0xC0, 0x05 };
    unsigned f = with_back(0x200, inc, sizeof inc);
    if (one_way) goto faulty;
    for (int how = 0; how < 8; how++) {
        unsigned r = cross(how, f, stack_top, 100);
        if (r != 106) printf("way %d gave %u\n", how, r);
        IS("32-bit code ran", r == 106);
    }
    // mov eax, cs; mov ecx, ds ... push eax; pop eax: 4 bytes of the stack
    static const BYTE size[] = { 0x89, 0xE1, 0x50, 0x29, 0xE1, 0x89, 0xC8, 0x5A };  // mov ecx, esp; push eax; sub ecx, esp; mov eax, ecx; pop edx
    IS("a push has 4 bytes", cross(0, with_back(0x240, size, sizeof size), stack_top, 7) == 4);
    static const BYTE cs[] = { 0x31, 0xC0, 0x66, 0x8C, 0xC8 };                      // xor eax, eax; mov ax, cs
    IS("its selector", cross(0, with_back(0x280, cs, sizeof cs), stack_top, 0) == 0x23);
    // A loop that is long enough to be interrupted: mov ecx, 3000000; l: inc eax; dec ecx; jnz l
    static const BYTE loop[] = { 0xB9, 0xC0, 0xC6, 0x2D, 0x00, 0x40, 0x49, 0x75, 0xFC };
    IS("a loop", cross(0, with_back(0x2C0, loop, sizeof loop), stack_top, 1) == 3000001);

faulty:;
    void *h = AddVectoredExceptionHandler(1, handler);
    // A fault in 32-bit code: mov eax, [0x10]
    static const BYTE bad[] = { 0xB8, 0x07, 0, 0, 0, 0x8B, 0x0D, 0x10, 0, 0, 0 };
    unsigned at = put(0x300, bad, sizeof bad);
    cross(only >= 0 ? only : one_way ? 4 : 0, at, stack_top, 1);
    IS("one fault", faults == 1 && seen.ExceptionCode == EXCEPTION_ACCESS_VIOLATION);
    IS("where", (ULONG_PTR)seen.ExceptionAddress == at + 5 && at_fault.Rip == at + 5);
    IS("what it read", seen.NumberParameters == 2 && seen.ExceptionInformation[0] == 0 && seen.ExceptionInformation[1] == 0x10);
    IS("the context's selector", at_fault.SegCs == 0x23);
    IS("the context's registers", (unsigned)at_fault.Rax == 7 && at_fault.Rsp == stack_top);
    // The handler goes on in 32-bit code.
    faults = 0; mode = 1; resume_at = f;
    if (!one_way) IS("goes on in 32-bit code", cross(0, at, stack_top, 1) == 13 && faults == 1);
    mode = 0;

    // The last page below 4 GB.
    BYTE *last = VirtualAlloc((void *)0xFFFF0000, 0x10000, MEM_RESERVE | MEM_COMMIT, PAGE_EXECUTE_READWRITE);
    IS("the last page below 4 GB", last == (BYTE *)(ULONG_PTR)0xFFFF0000);
    if (last) {
        last[0xFFFE] = 0x0F; last[0xFFFF] = 0xA2;                                   // cpuid
        for (int how = one_way ? 4 : 0; how < 8; how++) {
            if (how == 2 || how == 6 || (only >= 0 && how != only)) continue;
            if (only >= 0) printf("way %d\n", how);
            faults = 0;
            cross(how, 0xFFFFFFFE, stack_top, 0);
            IS("one fault at 0", faults == 1 && seen.ExceptionCode == EXCEPTION_ACCESS_VIOLATION && !seen.ExceptionAddress && !at_fault.Rip);
            IS("it is of running", seen.NumberParameters == 2 && seen.ExceptionInformation[0] == 8 && seen.ExceptionInformation[1] == 0);
            IS("in 32-bit code", at_fault.SegCs == 0x23);
            IS("cpuid ran", (unsigned)at_fault.Rax >= 7 && (unsigned)at_fault.Rbx != 0 && !(at_fault.Rbx >> 32));
            if (faults != 1 || at_fault.Rip) printf("  %d faults, %08lx at %p, rip %llx, cs %x, info %llx %llx\n", faults, seen.ExceptionCode, seen.ExceptionAddress, at_fault.Rip, at_fault.SegCs, seen.ExceptionInformation[0], seen.ExceptionInformation[1]);
        }
        // Two nops there: the same without a CPUID.
        last[0xFFFE] = last[0xFFFF] = 0x90;
        faults = 0;
        cross(only >= 0 ? only : one_way ? 4 : 0, 0xFFFFFFFE, stack_top, 5);
        IS("goes on at 0 after a nop", faults == 1 && !at_fault.Rip && (unsigned)at_fault.Rax == 5);
    }
    // And afterwards all is as before.
    RemoveVectoredExceptionHandler(h);
    if (!one_way) IS("again", cross(1, f, stack_top, 200) == 206);
    IS("the thread's block", NtCurrentTeb() && GetCurrentThreadId() == *(DWORD *)((char *)NtCurrentTeb() + 0x48));

    MEMORY_BASIC_INFORMATION m = { 0 };
    SIZE_T got = 0;
    void *six[6] = { GetCurrentProcess(), low, 0, &m, (void *)sizeof m, &got };
    LONG status = crooked(GetProcAddress(GetModuleHandleA("ntdll.dll"), "NtQueryVirtualMemory"), six);
    IS("a call with a crooked stack", !status && got == sizeof m && m.BaseAddress == low);
    // MemoryMappedFilenameInformation: the file of an image, as GetMappedFileName has it.
    LONG (WINAPI *query)(HANDLE, void *, int, void *, SIZE_T, SIZE_T *) = (LONG (WINAPI *)(HANDLE, void *, int, void *, SIZE_T, SIZE_T *))(void *)GetProcAddress(GetModuleHandleA("ntdll.dll"), "NtQueryVirtualMemory");
    struct { USHORT length, room; WCHAR *text; WCHAR rest[300]; } name = { 0 };
    WCHAR same[300] = { 0 };
    status = query(GetCurrentProcess(), GetModuleHandleA("kernel32.dll"), 2, &name, sizeof name, &got);
    IS("the file of an image", !status && name.text == name.rest && name.length > 24 && !_wcsicmp(name.text + name.length / 2 - 13, L"\\kernel32.dll"));
    DWORD (WINAPI *mapped)(HANDLE, void *, WCHAR *, DWORD) = (DWORD (WINAPI *)(HANDLE, void *, WCHAR *, DWORD))(void *)GetProcAddress(GetModuleHandleA("kernel32.dll"), "K32GetMappedFileNameW");
    IS("the same", mapped && mapped(GetCurrentProcess(), GetModuleHandleA("kernel32.dll"), same, 300) == name.length / 2u && !wcscmp(same, name.text));
    IS("none", query(GetCurrentProcess(), low, 2, &name, sizeof name, &got) < 0);
    BOOL (WINAPI *clock)(LARGE_INTEGER *) = (BOOL (WINAPI *)(LARGE_INTEGER *))(void *)GetProcAddress(GetModuleHandleA("ntdll.dll"), "RtlQueryPerformanceCounter");
    LARGE_INTEGER before, during = { 0 }, after;
    QueryPerformanceCounter(&before);
    IS("ntdll's clock", clock && clock(&during));
    QueryPerformanceCounter(&after);
    IS("is the same one", before.QuadPart <= during.QuadPart && during.QuadPart <= after.QuadPart);
    char wide[8] = "abc"; WCHAR out[8] = { 0 };
    void *text[6] = { (void *)CP_ACP, 0, wide, (void *)(LONG_PTR)-1, out, (void *)8 };
    IS("another", crooked(MultiByteToWideChar, text) == 4 && out[2] == 'c');
    // The process counts as a 64-bit one all the time, also for the libraries that Mast has as native code: AION 2 asks for its controllers
    // after its protection was in 32-bit code.
    memset(&hid, 0, sizeof hid);
    if (of_hid) of_hid(&hid);
    IS("its answer", hid.Data1 == 0x4D1E55B2 && hid.Data2 == 0xF16F);
    printf("compat: %d checks, %d failed\n", checks, failed);
    return failed != 0;
}
