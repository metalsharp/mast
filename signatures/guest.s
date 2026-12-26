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

// Where an exception enters the program, with its CONTEXT at the stack pointer and its record 0x4F0 bytes behind. A program may set a
// function that sees both first, in MastExceptionHook: it finds that place by the first instructions, whose form some check. See
// CLEANROOM.md on where that form is from. tools/signatures.py puts the place's distance in.
QUICK KiUserExceptionDispatcher
    cld
    mov rax, [rip + 0]
    test rax, rax
    jz 1f
    lea rcx, [rsp + 0x4F0]
    mov rdx, rsp
    call rax
1:
// The registers as the caller has them after the call, each of which it finds as it was: functions that see every system service's end
// call this, and count on that. The debug registers aren't among them, and the flags say so: whoever restores the CONTEXT would
// else get breakpoints from what was in that memory. A CONTEXT that isn't aligned is the runtime's to deal with.
QUICK RtlCaptureContext
    pushfq
    test cl, 15
    jnz 8f
    mov [rcx + 0x78], rax
    mov [rcx + 0x80], rcx
    mov [rcx + 0x88], rdx
    mov [rcx + 0x90], rbx
    mov [rcx + 0xA0], rbp
    mov [rcx + 0xA8], rsi
    mov [rcx + 0xB0], rdi
    mov [rcx + 0xB8], r8
    mov [rcx + 0xC0], r9
    mov [rcx + 0xC8], r10
    mov [rcx + 0xD0], r11
    mov [rcx + 0xD8], r12
    mov [rcx + 0xE0], r13
    mov [rcx + 0xE8], r14
    mov [rcx + 0xF0], r15
    mov dword ptr [rcx + 0x30], 0x10000F
    stmxcsr [rcx + 0x34]
    mov dword ptr [rcx + 0x38], 0x2B0033
    mov dword ptr [rcx + 0x3C], 0x53002B
    mov dword ptr [rcx + 0x40], 0x2B002B
    mov eax, [rsp]
    mov [rcx + 0x44], eax
    mov rax, [rsp + 8]
    mov [rcx + 0xF8], rax
    lea rax, [rsp + 16]
    mov [rcx + 0x98], rax
    fxsave [rcx + 0x100]
    mov rax, [rcx + 0x78]
    popfq
    ret
8:  popfq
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
// The slots from 64 on are a block of the thread's, once it wrote to one.
QUICK TlsGetValue
    mov eax, ecx
    cmp ecx, 64
    jae 1f
    mov dword ptr gs:[0x68], 0
    mov rax, gs:[rax * 8 + 0x1480]
    ret
1:  cmp ecx, 1088
    jae 9f
    mov rdx, gs:[0x1780]
    test rdx, rdx
    jz 9f
    mov dword ptr gs:[0x68], 0
    mov rax, [rdx + rax * 8 - 512]
    ret
9:
QUICK TlsGetValue2
    mov eax, ecx
    cmp ecx, 64
    jae 1f
    mov rax, gs:[rax * 8 + 0x1480]
    ret
1:  cmp ecx, 1088
    jae 9f
    mov rdx, gs:[0x1780]
    test rdx, rdx
    jz 9f
    mov rax, [rdx + rax * 8 - 512]
    ret
9:
QUICK TlsSetValue
    mov eax, ecx
    cmp ecx, 64
    jae 1f
    mov gs:[rax * 8 + 0x1480], rdx
    mov eax, 1
    ret
1:  cmp ecx, 1088
    jae 9f
    mov r8, gs:[0x1780]
    test r8, r8
    jz 9f
    mov [r8 + rax * 8 - 512], rdx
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
// Both precise clocks must round the same counter to 100 ns.
.irp name, QueryPerformanceCounter, QueryInterruptTimePrecise
QUICK \name
    CLOCK
    mov [rcx], rdx
    .ifc \name, QueryPerformanceCounter
    mov eax, 1
    .endif
    ret
9:
.endr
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

// realloc(ptr, size): the same as malloc for NULL, and as free for a size of 0. Each QUICK function is a piece of its own,
// so the macros of malloc and free are used here again. rcx and rdx are as they came when the runtime has to do it.
QUICK realloc
    test rcx, rcx
    jnz 1f
    mov r8, rdx
    mov rcx, gs:[0x60]
    mov rcx, [rcx + 0x30]
    TAKE_BLOCK
    mov rax, r10
    ret
8:
9:  xor ecx, ecx
    jmp 7f

1:  mov r8, rcx
    mov rcx, gs:[0x60]
    mov rcx, [rcx + 0x30]
    test rdx, rdx
    jnz 1f
    GIVE_BLOCK
    xor eax, eax
    ret

1:  mov r9, [rcx + 0xF08]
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
    cmp rdx, 1024
    ja 9f

    // As heap::resize: only a size of the same class stays where it is, and its header says the new size.
    CLASS r10
    mov ecx, eax
    CLASS rdx
    cmp eax, ecx
    jne 2f
    mov [r8 - 16], rdx
    lea rax, [rdx + rdx + 1]
    xor rax, r11
    mov [r8 - 8], rax
    mov rax, r8
    ret

    // Another class: nothing changes until both lists are known to do it. r8 old block, r9 stock, r10 old size,
    // r11 cookie ^ old block, ecx old class, eax new class.
2:  cmp byte ptr [r9 + rcx + 520], 32
    jae 9f
    movq xmm1, r10
    movq xmm2, rcx
    mov r10, [r9 + rax * 8 + 8]
    test r10, r10
    jz 9f
    test r10b, 15
    jnz 9f
    cmp r10, r8
    je 9f
    xor r11, r8
    xor r11, r10
    mov rcx, [r10 - 16]
    xor rcx, r11
    not rcx
    cmp [r10 - 8], rcx
    jne 9f
    mov rcx, [r10 - 16]
    shr rcx, 56
    cmp rcx, rax
    jne 9f

    mov rcx, [r10 - 16]
    shl rcx, 8
    shr rcx, 8
    mov [r9 + rax * 8 + 8], rcx
    sub byte ptr [r9 + rax + 520], 1
    mov [r10 - 16], rdx
    lea rax, [rdx + rdx + 1]
    xor rax, r11
    mov [r10 - 8], rax

    // The bytes that both have, and no more.
    movq rax, xmm1
    cmp rax, rdx
    cmova rax, rdx
    xor ecx, ecx
3:  mov rdx, rax
    sub rdx, rcx
    cmp rdx, 16
    jb 4f
    movdqu xmm0, [r8 + rcx]
    movdqu [r10 + rcx], xmm0
    add rcx, 16
    jmp 3b
4:  test rdx, rdx
    jz 6f
5:  movzx eax, byte ptr [r8 + rcx]
    mov [r10 + rcx], al
    add rcx, 1
    sub rdx, 1
    jnz 5b

6:  movq rax, xmm2
    add byte ptr [r9 + rax + 520], 1
    mov rcx, [r9 + rax * 8 + 8]
    mov [r9 + rax * 8 + 8], r8
    shl rax, 56
    or rcx, rax
    mov [r8 - 16], rcx
    xor r11, r10
    xor r11, r8
    xor rcx, r11
    not rcx
    mov [r8 - 8], rcx
    mov rax, r10
    ret

9:  mov rcx, r8
7:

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

// Text, memory and numbers, as runtime/src/crt_text.rt and crt_math.rt have them. What these read is read by the program, so
// a pointer to nothing is the program's own fault here too. The 16 bytes that a look at text takes are never in two pages.
QUICK strlen
    mov r9, rcx
    mov r8, rcx
    and r8, -16
    pxor xmm0, xmm0
    movdqa xmm1, [r8]
    pcmpeqb xmm1, xmm0
    pmovmskb eax, xmm1
    and ecx, 15
    shr eax, cl
    test eax, eax
    jz 1f
    bsf eax, eax
    ret
1:  add r8, 16
    movdqa xmm1, [r8]
    pcmpeqb xmm1, xmm0
    pmovmskb eax, xmm1
    test eax, eax
    jz 1b
    bsf eax, eax
    add rax, r8
    sub rax, r9
    ret
QUICK wcslen
    test cl, 1
    jnz 9f
    mov r9, rcx
    mov r8, rcx
    and r8, -16
    pxor xmm0, xmm0
    movdqa xmm1, [r8]
    pcmpeqw xmm1, xmm0
    pmovmskb eax, xmm1
    and ecx, 15
    shr eax, cl
    test eax, eax
    jz 1f
    bsf eax, eax
    shr eax, 1
    ret
1:  add r8, 16
    movdqa xmm1, [r8]
    pcmpeqw xmm1, xmm0
    pmovmskb eax, xmm1
    test eax, eax
    jz 1b
    bsf eax, eax
    add rax, r8
    sub rax, r9
    shr rax, 1
    ret
9:
QUICK strcmp
1:  movzx eax, byte ptr [rcx]
    movzx r8d, byte ptr [rdx]
    cmp eax, r8d
    jne 2f
    inc rcx
    inc rdx
    test eax, eax
    jnz 1b
    ret
2:  sbb eax, eax
    or eax, 1
    ret
QUICK wcscmp
1:  movzx eax, word ptr [rcx]
    movzx r8d, word ptr [rdx]
    cmp eax, r8d
    jne 2f
    add rcx, 2
    add rdx, 2
    test eax, eax
    jnz 1b
    ret
2:  sbb eax, eax
    or eax, 1
    ret
QUICK strncmp
1:  test r8, r8
    jz 3f
    movzx eax, byte ptr [rcx]
    movzx r9d, byte ptr [rdx]
    cmp eax, r9d
    jne 2f
    inc rcx
    inc rdx
    dec r8
    test eax, eax
    jnz 1b
3:  xor eax, eax
    ret
2:  sbb eax, eax
    or eax, 1
    ret
// From some size on the Mac's own functions are worth the lock.
QUICK memcmp
    cmp r8, 128
    ja 9f
1:  cmp r8, 8
    jb 2f
    mov rax, [rcx]
    mov r9, [rdx]
    cmp rax, r9
    jne 3f
    add rcx, 8
    add rdx, 8
    sub r8, 8
    jmp 1b
3:  bswap rax
    bswap r9
    cmp rax, r9
    sbb eax, eax
    or eax, 1
    ret
2:  test r8, r8
    jz 4f
    movzx eax, byte ptr [rcx]
    movzx r9d, byte ptr [rdx]
    cmp eax, r9d
    jne 5f
    inc rcx
    inc rdx
    dec r8
    jmp 2b
4:  xor eax, eax
    ret
5:  sbb eax, eax
    or eax, 1
    ret
9:
// The end is read before anything is written, and each part before it is, so that the places may overlap as long as the
// target doesn't begin within the source.
.irp name, memcpy, memmove
QUICK \name
    cmp r8, 32
    ja 3f
    mov rax, rcx
    cmp r8, 16
    jae 2f
    cmp r8, 8
    jae 1f
    cmp r8, 4
    jae 0f
    test r8, r8
    jz 5f
    // One to three bytes: the first, the middle one and the last, which may be the same.
    mov r11, r8
    shr r11, 1
    movzx r9d, byte ptr [rdx]
    movzx r10d, byte ptr [rdx + r8 - 1]
    movzx edx, byte ptr [rdx + r11]
    mov [rcx], r9b
    mov [rcx + r11], dl
    mov [rcx + r8 - 1], r10b
5:  ret
0:  mov r9d, [rdx]
    mov r10d, [rdx + r8 - 4]
    mov [rcx], r9d
    mov [rcx + r8 - 4], r10d
    ret
1:  mov r9, [rdx]
    mov r10, [rdx + r8 - 8]
    mov [rcx], r9
    mov [rcx + r8 - 8], r10
    ret
2:  movdqu xmm0, [rdx]
    movdqu xmm1, [rdx + r8 - 16]
    movdqu [rcx], xmm0
    movdqu [rcx + r8 - 16], xmm1
    ret
3:  cmp r8, 512
    ja 9f
    mov rax, rcx
    sub rax, rdx
    cmp rax, r8
    jb 9f
    mov rax, rcx
    movdqu xmm4, [rdx + r8 - 32]
    movdqu xmm5, [rdx + r8 - 16]
    lea r9, [rcx + r8 - 32]
4:  movdqu xmm0, [rdx]
    movdqu xmm1, [rdx + 16]
    movdqu [rcx], xmm0
    movdqu [rcx + 16], xmm1
    add rdx, 32
    add rcx, 32
    cmp rcx, r9
    jb 4b
    movdqu [r9], xmm4
    movdqu [r9 + 16], xmm5
    ret
9:
.endr
QUICK memset
    cmp r8, 512
    ja 9f
    movzx eax, dl
    mov r9, 0x0101010101010101
    imul r9, rax
    mov rax, rcx
    cmp r8, 16
    jae 2f
    cmp r8, 8
    jae 1f
    cmp r8, 4
    jae 0f
    test r8, r8
    jz 5f
    mov r11, r8
    shr r11, 1
    mov [rcx], r9b
    mov [rcx + r11], r9b
    mov [rcx + r8 - 1], r9b
5:  ret
0:  mov [rcx], r9d
    mov [rcx + r8 - 4], r9d
    ret
1:  mov [rcx], r9
    mov [rcx + r8 - 8], r9
    ret
2:  movq xmm0, r9
    punpcklqdq xmm0, xmm0
    lea r9, [rcx + r8 - 16]
3:  movdqu [rcx], xmm0
    add rcx, 16
    cmp rcx, r9
    jb 3b
    movdqu [r9], xmm0
    ret
9:
.irp name, strchr, wcschr
QUICK \name
    .ifc \name, strchr
    movzx edx, dl
1:  movzx eax, byte ptr [rcx]
    .else
    movzx edx, dx
1:  movzx eax, word ptr [rcx]
    .endif
    cmp eax, edx
    je 2f
    .ifc \name, strchr
    inc rcx
    .else
    add rcx, 2
    .endif
    test eax, eax
    jnz 1b
    ret
2:  mov rax, rcx
    ret
.endr
QUICK _finite
    movq rax, xmm0
    add rax, rax
    mov rcx, 0xFFE0000000000000
    cmp rax, rcx
    sbb eax, eax
    neg eax
    ret
QUICK _isnan
    movq rcx, xmm0
    add rcx, rcx
    mov rdx, 0xFFE0000000000000
    xor eax, eax
    cmp rcx, rdx
    seta al
    ret
QUICK wcsncmp
1:  test r8, r8
    jz 3f
    movzx eax, word ptr [rcx]
    movzx r9d, word ptr [rdx]
    cmp eax, r9d
    jne 2f
    add rcx, 2
    add rdx, 2
    dec r8
    test eax, eax
    jnz 1b
3:  xor eax, eax
    ret
2:  sbb eax, eax
    or eax, 1
    ret
