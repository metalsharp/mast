// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// The few exports that are x86-64 code: those that a stub can't be, because they change registers or stay in the
// guest. Each is a leaf, so it needs no unwind data.

.intel_syntax noprefix
.text

// Touches each page of the rax bytes below the caller's frame, from the top, so that the guard page is never
// jumped over. Microsoft's page on prologues lets it change r10, r11 and the flags and nothing else.
.globl __chkstk
.p2align 4
__chkstk:
    lea r10, [rsp + 8]
    mov r11, rax
1:  cmp r11, 4096
    jbe 2f
    sub r10, 4096
    test [r10], r10
    sub r11, 4096
    jmp 1b
2:  sub r10, r11
    test [r10], r10
    ret

.globl DbgBreakPoint
.p2align 4
DbgBreakPoint:
    int3
    ret

// The same, for programs; an address of its own, as some put something else there.
.globl DbgUserBreakPoint
.p2align 4
DbgUserBreakPoint:
    int3
    ret

// Where a function of the guest's returns to that Mast called. Number 0 ends the run, and r10 has the result.
// Its unwind data say that an interrupt's frame is above its room for arguments, see `Mac::call`.
.globl MastCallbackReturn
.p2align 4
MastCallbackReturn:
    mov r10, rax
    mov eax, 0x80000000
    syscall
    int3

// Where a C++ catch block's consolidation returns to, as MastCallbackReturn. Its unwind data give back the
// whole context of the frame that the catch goes on in, which is above it: see `exception::call_consolidated`.
.globl MastConsolidateReturn
.p2align 4
MastConsolidateReturn:
    mov r10, rax
    mov eax, 0x80000000
    syscall
    int3

// msvcrt.dll's type_info::~type_info(this). The name it keeps is the process's until it exits.
.globl "??1type_info@@UEAA@XZ"
.p2align 4
"??1type_info@@UEAA@XZ":
    ret

// What programs call all the time and Windows does without its kernel, Mast does without the runtime, whose lock all threads
// of a process share. NAME@quick stands before NAME's stub: it does the usual case and returns, or runs into the stub at its end,
// with the arguments as they came, and the runtime does the rest. Each is a leaf that keeps to the volatile registers.
// `sync.rt` has the meaning of the words, and `process::OWN_IN_PEB` Mast's own at 0xF00 in the PEB.

.macro QUICK name
.globl "\name\()@quick"
"\name\()@quick":
.endm

QUICK GetCurrentThreadId
    mov eax, gs:[0x48]
    ret
QUICK GetCurrentProcessId
    mov eax, gs:[0x40]
    ret
QUICK GetCurrentProcess
    mov rax, -1
    ret
QUICK GetCurrentThread
    mov rax, -2
    ret
QUICK GetProcessHeap
    mov rax, gs:[0x60]
    mov rax, [rax + 0x30]
    ret
QUICK RtlGetCurrentPeb
    mov rax, gs:[0x60]
    ret

.irp name, GetLastError, RtlGetLastWin32Error
QUICK \name
    mov eax, gs:[0x68]
    ret
.endr
.irp name, SetLastError, RtlSetLastWin32Error
QUICK \name
    mov gs:[0x68], ecx
    ret
.endr

// The first 64 slots are in the TEB.
QUICK TlsGetValue
    cmp ecx, 64
    jae 9f
    mov dword ptr gs:[0x68], 0
    mov eax, ecx
    mov rax, gs:[rax * 8 + 0x1480]
    ret
9:
QUICK TlsGetValue2
    cmp ecx, 64
    jae 9f
    mov eax, ecx
    mov rax, gs:[rax * 8 + 0x1480]
    ret
9:
QUICK TlsSetValue
    cmp ecx, 64
    jae 9f
    mov eax, ecx
    mov gs:[rax * 8 + 0x1480], rdx
    mov eax, 1
    ret
9:

// rdx = units of 100 ns, from the processor's counter. To 9: where that isn't the clock.
.macro CLOCK
    mov r8, gs:[0x60]
    mov r8, [r8 + 0xF00]
    test r8, r8
    jz 9f
    rdtsc
    shl rdx, 32
    or rax, rdx
    mul r8
.endm
QUICK QueryPerformanceCounter
    CLOCK
    mov [rcx], rdx
    mov eax, 1
    ret
9:
QUICK QueryPerformanceFrequency
    mov qword ptr [rcx], 10000000
    mov eax, 1
    ret
.irp name, GetTickCount, GetTickCount64
QUICK \name
    CLOCK
    mov rax, rdx
    xor edx, edx
    mov r8d, 10000
    div r8
    .ifc \name, GetTickCount
    mov eax, eax
    .endif
    ret
9:
.endr

// Small blocks from and to the thread's own stock of a heap, see `heap.rt`: rcx the heap, whose page has the cookie at 0xF00 and
// the stock's place in the TEB at 0xF08; r8 the size, or the block. To 9: with these and edx as they were. Of a stock: the heap's
// handle, from 8 on the first block of each class, from 520 on how many they are.
.macro CLASS size
    lea eax, [\size + 15]
    shr eax, 4
    sub eax, 1
    adc eax, 0
.endm
.macro TAKE_BLOCK
    mov r9, [rcx + 0xF08]
    test r9, r9
    jz 9f
    cmp r8, 1024
    ja 9f
    add r9, gs:[0x30]
    cmp [r9], rcx
    jne 9f
    CLASS r8
    mov r10, [r9 + rax * 8 + 8]
    test r10, r10
    jz 9f
    mov r11, [rcx + 0xF00]
    xor r11, r10
    // The block's header has the next one, and its check.
    mov rcx, [r10 - 16]
    xor rcx, r11
    not rcx
    cmp [r10 - 8], rcx
    jne 8f
    mov rcx, [r10 - 16]
    shl rcx, 8
    shr rcx, 8
    mov [r9 + rax * 8 + 8], rcx
    sub byte ptr [r9 + rax + 520], 1
    mov [r10 - 16], r8
    lea rax, [r8 + r8 + 1]
    xor rax, r11
    mov [r10 - 8], rax
.endm
.macro CLEAR_BLOCK
    add r8, 15
    and r8, -16
    jz 6f
    xorps xmm0, xmm0
5:  movaps [r10 + r8 - 16], xmm0
    sub r8, 16
    jnz 5b
6:
.endm
.macro GIVE_BLOCK
    mov r9, [rcx + 0xF08]
    test r9, r9
    jz 9f
    test r8b, 15
    jnz 9f
    add r9, gs:[0x30]
    cmp [r9], rcx
    jne 9f
    mov r10, [r8 - 16]
    cmp r10, 1024
    ja 9f
    mov r11, [rcx + 0xF00]
    xor r11, r8
    lea rax, [r10 + r10 + 1]
    xor rax, r11
    cmp [r8 - 8], rax
    jne 9f
    CLASS r10
    cmp byte ptr [r9 + rax + 520], 32
    jae 9f
    add byte ptr [r9 + rax + 520], 1
    mov r10, [r9 + rax * 8 + 8]
    mov [r9 + rax * 8 + 8], r8
    shl rax, 56
    or r10, rax
    mov [r8 - 16], r10
    xor r10, r11
    not r10
    mov [r8 - 8], r10
.endm
QUICK RtlAllocateHeap
    test edx, 0xFFFFFFF2
    jnz 9f
    TAKE_BLOCK
    test dl, 8
    jz 1f
    CLEAR_BLOCK
1:  mov rax, r10
    ret
8:  mov rcx, [r9]
9:
QUICK RtlFreeHeap
    test r8, r8
    jz 1f
    GIVE_BLOCK
1:  mov eax, 1
    ret
9:
QUICK malloc
    mov r8, rcx
    mov rcx, gs:[0x60]
    mov rcx, [rcx + 0x30]
    TAKE_BLOCK
    mov rax, r10
    ret
8:
9:  mov rcx, r8
QUICK free
    test rcx, rcx
    jz 1f
    mov r8, rcx
    mov rcx, gs:[0x60]
    mov rcx, [rcx + 0x30]
    GIVE_BLOCK
1:  xor eax, eax
    ret
9:  mov rcx, r8

QUICK RtlEnterCriticalSection
    mov edx, gs:[0x48]
    cmp [rcx + 16], rdx
    jne 1f
    add dword ptr [rcx + 12], 1
    xor eax, eax
    ret
1:  mov r9d, 200
2:  mov eax, -1
    mov r8d, -2
    lock cmpxchg [rcx + 8], r8d
    jne 3f
    mov [rcx + 16], rdx
    mov dword ptr [rcx + 12], 1
    xor eax, eax
    ret
    // Most are held for less time than it takes to sleep.
3:  pause
    sub r9d, 1
    jz 9f
    cmp dword ptr [rcx + 8], -1
    je 2b
    jmp 3b
9:
QUICK RtlTryEnterCriticalSection
    mov edx, gs:[0x48]
    cmp [rcx + 16], rdx
    jne 1f
    add dword ptr [rcx + 12], 1
    mov eax, 1
    ret
1:  mov eax, -1
    mov r8d, -2
    lock cmpxchg [rcx + 8], r8d
    jne 9f
    mov [rcx + 16], rdx
    mov dword ptr [rcx + 12], 1
    mov eax, 1
    ret
9:
QUICK RtlLeaveCriticalSection
    mov edx, gs:[0x48]
    cmp [rcx + 16], rdx
    jne 9f
    mov r8d, [rcx + 12]
    sub r8d, 1
    jnz 4f
    mov [rcx + 12], r8d
    mov [rcx + 16], r8
    mov eax, [rcx + 8]
1:  cmp eax, -2
    je 2f
    // Threads wait. Unless one is on its way already, the runtime wakes one.
    test al, 2
    jnz 3f
2:  lea r8d, [rax + 1]
    lock cmpxchg [rcx + 8], r8d
    jne 1b
    xor eax, eax
    ret
4:  mov [rcx + 12], r8d
    xor eax, eax
    ret
    // Still this thread's, for the runtime to leave.
3:  mov [rcx + 16], rdx
    mov dword ptr [rcx + 12], 1
9:

QUICK RtlAcquireSRWLockExclusive
    mov r9d, 200
1:  xor eax, eax
    mov edx, 1
    lock cmpxchg [rcx], rdx
    jne 2f
    ret
2:  pause
    sub r9d, 1
    jz 9f
    cmp qword ptr [rcx], 0
    je 1b
    jmp 2b
9:
QUICK RtlTryAcquireSRWLockExclusive
    xor eax, eax
    mov edx, 1
    lock cmpxchg [rcx], rdx
    sete al
    movzx eax, al
    ret
QUICK RtlReleaseSRWLockExclusive
    mov eax, 1
    xor edx, edx
    lock cmpxchg [rcx], rdx
    jne 9f
    ret
9:
// One more reader: of a free lock, or of one that has readers and no thread that waits.
.irp name, RtlAcquireSRWLockShared, RtlTryAcquireSRWLockShared
QUICK \name
    mov rax, [rcx]
1:  test rax, rax
    jz 2f
    cmp rax, 16
    jb 9f
    test al, 2
    jnz 9f
2:  lea rdx, [rax + 16]
    or rdx, 1
    lock cmpxchg [rcx], rdx
    jne 1b
    mov eax, 1
    ret
9:
.endr
QUICK RtlReleaseSRWLockShared
    mov rax, [rcx]
1:  test al, 2
    jnz 9f
    cmp rax, 17
    jb 9f
    lea rdx, [rax - 16]
    jne 2f
    xor edx, edx
2:  lock cmpxchg [rcx], rdx
    jne 1b
    ret
9:

.irp name, RtlWakeConditionVariable, RtlWakeAllConditionVariable
QUICK \name
    cmp qword ptr [rcx], 0
    jne 9f
    ret
9:
.endr
// Nobody in the process waits for an address.
.irp name, WakeByAddressSingle, WakeByAddressAll, RtlWakeAddressSingle, RtlWakeAddressAll
QUICK \name
    mfence
    mov rax, gs:[0x60]
    cmp dword ptr [rax + 0xF08], 0
    jne 9f
    ret
9:
.endr

// One that is done already.
.irp name, InitOnceExecuteOnce, RtlRunOnceExecuteOnce
QUICK \name
    mov rax, [rcx]
    mov r10d, eax
    and r10d, 3
    cmp r10d, 2
    jne 9f
    test r9, r9
    jz 1f
    and rax, -4
    mov [r9], rax
1:
    .ifc \name, InitOnceExecuteOnce
    mov eax, 1
    .else
    xor eax, eax
    .endif
    ret
9:
.endr
