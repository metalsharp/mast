// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// The few exports that are x86-64 code: those that a stub can't be, because they change registers or stay in the
// guest. Nearly each is a leaf, so it needs no unwind data.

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
// with the arguments as they came, and the runtime does the rest. Each but the last few is a leaf that keeps to the volatile registers.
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
// else get breakpoints from what was in that memory. A CONTEXT that isn't aligned is the runtime's to deal with, and so is one for
// ARM64EC code, whose call came by a thunk: that ends in `blr x16`, 0xD63F0200.
QUICK RtlCaptureContext
    pushfq
    test cl, 15
    jnz 8f
    mov [rcx + 0x78], rax
    mov rax, [rsp + 8]
    test eax, 0xFFC
    jz 7f
    cmp dword ptr [rax - 4], 0xD63F0200
    je 7f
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
7:  mov rax, [rcx + 0x78]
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
// realloc of a block r8 of the heap rcx to rdx bytes, and back with it: to 9 with r8 and rdx as they were and all else changed.
.macro RESIZE_BLOCK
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
// HeapReAlloc, with no flags but HEAP_NO_SERIALIZE.
QUICK RtlReAllocateHeap
    test edx, 0xFFFFFFFE
    jnz 8f
    test r8, r8
    jz 8f
    movq xmm3, rcx
    movd xmm4, edx
    mov rdx, r9
    RESIZE_BLOCK
9:  mov r9, rdx
    movq rcx, xmm3
    movd edx, xmm4
8:
// The size of a block of a heap that has a stock. What lies before a page's start may not be there, if the program asks for something else.
QUICK RtlSizeHeap
    test r8b, 15
    jnz 9f
    test r8d, 0xFFF
    jz 9f
    cmp r8, 0x10000
    jb 9f
    cmp qword ptr [rcx + 0xF08], 0
    je 9f
    mov rax, [r8 - 16]
    lea r9, [rax + rax + 1]
    xor r9, r8
    xor r9, [rcx + 0xF00]
    cmp [r8 - 8], r9
    jne 9f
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

1:  RESIZE_BLOCK
9:  mov rcx, r8
7:

// Events, semaphores and mutexes that no thread waits for, see `cell.rt`: rcx the handle. The slot of a handle says where the word is,
// of what kind the object is and its generation. A word whose high half is another has a new owner, or is the runtime's at the moment,
// and nothing here changes it then. All that changes a word is one atomic exchange, so a thread may stop anywhere.
// r11 = the word's place, r10d = the generation, r9d = the kind: 1 an event that stays set, 2 one that resets, 3 a semaphore, 4 a
// mutex. To 9 if the handle has none.
.macro CELL
    mov r10, gs:[0x60]
    lea rax, [rcx - 4]
    cmp rax, [r10 + 0xF10]
    jae 9f
    test al, 3
    jnz 9f
    mov r11, [r10 + 0xF08]
    mov r10, [r11 + rax * 2]
    mov r9d, r10d
    and r9d, 127
    jz 9f
    mov eax, r10d
    and eax, -128
    add r11, rax
    shr r10, 32
.endm
// rax = the word, as long as its high half is what the slot said. Else to 9.
.macro WORD
    mov rax, [r11]
    mov r8, rax
    shr r8, 32
    cmp r8d, r10d
    jne 9f
.endm
QUICK SetEvent
    CELL
    cmp r9d, 2
    ja 9f
1:  WORD
    mov r8, rax
    or r8, 1
    lock cmpxchg [r11], r8
    jne 1b
    mov eax, 1
    ret
9:
QUICK ResetEvent
    CELL
    cmp r9d, 2
    ja 9f
1:  WORD
    mov r8, rax
    and r8, -2
    lock cmpxchg [r11], r8
    jne 1b
    mov eax, 1
    ret
9:
// Not for a program that wants the count from before.
QUICK ReleaseSemaphore
    CELL
    cmp r9d, 3
    jne 9f
    test r8, r8
    jnz 9f
    test edx, edx
    jle 9f
1:  mov rax, [r11]
    mov r9, rax
    shr r9, 32
    cmp r9d, r10d
    jne 9f
    mov r9d, edx
    add r9, rax
    cmp r9d, [r11 + 8]
    ja 9f
    lock cmpxchg [r11], r9
    jne 1b
    mov eax, 1
    ret
9:
QUICK WaitForSingleObject
    CELL
    cmp r9d, 3
    ja 5f
    je 1f
    cmp r9d, 1
    je 3f
1:  WORD
    test eax, eax
    jz 3f
    lea r8, [rax - 1]
    lock cmpxchg [r11], r8
    jne 1b
2:  xor eax, eax
    ret
// The word stays as it is. Programs count on a call like this to keep their reads behind their writes.
3:  mfence
    WORD
    test eax, eax
    jz 4f
    cmp r9d, 1
    je 2b
    jmp 1b
4:  test edx, edx
    jnz 9f
    mov eax, 0x102
    ret

// A mutex. Its word has the thread's number, and from bit 54 on how often more than once the thread has it.
5:  mov r9d, gs:[0x48]
6:  mov rax, [r11]
    mov r8, rax
    shr r8, 32
    test eax, eax
    jnz 7f
    cmp r8d, r10d
    jne 9f
    mov r8, rax
    or r8, r9
    lock cmpxchg [r11], r8
    jne 6b
    xor eax, eax
    ret
7:  and r8d, 0xC03FFFFF
    cmp r8d, r10d
    jne 9f
    cmp eax, r9d
    jne 8f
    movabs r8, 0x40000000000000
    add r8, rax
    bt r8, 62
    jc 9f
    lock cmpxchg [r11], r8
    jne 6b
    xor eax, eax
    ret
8:  test edx, edx
    jnz 9f
    mfence
    cmp [r11], rax
    jne 6b
    mov eax, 0x102
    ret
9:
QUICK ReleaseMutex
    CELL
    cmp r9d, 4
    jne 9f
    mov r9d, gs:[0x48]
1:  mov rax, [r11]
    cmp eax, r9d
    jne 9f
    mov r8, rax
    shr r8, 32
    cmp r8d, r10d
    jne 2f
    shl r8, 32
    lock cmpxchg [r11], r8
    jne 1b
    mov eax, 1
    ret
2:  and r8d, 0xC03FFFFF
    cmp r8d, r10d
    jne 9f
    movabs r8, -0x40000000000000
    add r8, rax
    lock cmpxchg [r11], r8
    jne 1b
    mov eax, 1
    ret
9:

QUICK RtlEnterCriticalSection
    mov edx, gs:[0x48]
    cmp [rcx + 16], rdx
    jne 1f
    add dword ptr [rcx + 12], 1
    xor eax, eax
    ret
1:  mov r9d, 200
    // One that is free is taken also while others wait for it, as sync.rt does: bit 0 says it. It is read first, as to write takes it from
    // the thread that has it and will write next. Most are held for less time than it takes to sleep.
2:  mov eax, [rcx + 8]
    test al, 1
    jz 3f
    lea r8d, [rax - 1]
    lock cmpxchg [rcx + 8], r8d
    jne 3f
    mov [rcx + 16], rdx
    mov dword ptr [rcx + 12], 1
    xor eax, eax
    ret
3:  pause
    sub r9d, 1
    jnz 2b
QUICK RtlTryEnterCriticalSection
    mov edx, gs:[0x48]
    cmp [rcx + 16], rdx
    jne 1f
    add dword ptr [rcx + 12], 1
    mov eax, 1
    ret
1:  mov eax, [rcx + 8]
2:  test al, 1
    jz 9f
    lea r8d, [rax - 1]
    lock cmpxchg [rcx + 8], r8d
    jne 2b
    mov [rcx + 16], rdx
    mov dword ptr [rcx + 12], 1
    mov eax, 1
    ret
9:
QUICK RtlLeaveCriticalSection
    mov edx, gs:[0x48]
    // Whichever thread calls, as sync.rt has it. One that nobody has is the runtime's.
    mov r8d, [rcx + 12]
    sub r8d, 1
    js 9f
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
    // This thread's now, for the runtime to leave.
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
// Nobody waits for the address, nor for another with its place, see `waiters_at` in runtime/src/sync.rt.
.irp name, WakeByAddressSingle, WakeByAddressAll, RtlWakeAddressSingle, RtlWakeAddressAll
QUICK \name
    mfence
    mov rax, rcx
    mov rdx, rcx
    shr rax, 2
    shr rdx, 12
    xor eax, edx
    and eax, 1023
    mov rdx, gs:[0x60]
    cmp dword ptr [rdx + rax * 4 + 0x4000], 0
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

// What a program reads all the time, from where the runtime keeps it for this, see `runtime/src/reads.rt`, which has the places: in the
// PEB from 0xF18 on, in the TEB from 0x1880 on. These are reached by the TEB's own address: under Rosetta gs has only the TEB's first words,
// and behind them the Mac's own thread.
.irp name, FlsGetValue, FlsGetValue2
QUICK \name
    lea eax, [rcx - 1]
    cmp eax, 4079
    jae 9f
    mov rdx, gs:[0x30]
    mov rdx, [rdx + 0x1880]
    test rdx, rdx
    jz 9f
    .ifc \name, FlsGetValue
    mov dword ptr gs:[0x68], 0
    .endif
    mov eax, ecx
    mov rax, [rdx + rax * 8]
    ret
9:
.endr
// A value that isn't null says that the index is somebody's: whoever gives it back sets it to null.
QUICK FlsSetValue
    lea eax, [rcx - 1]
    cmp eax, 4079
    jae 9f
    mov r8, gs:[0x30]
    mov r8, [r8 + 0x1880]
    test r8, r8
    jz 9f
    mov eax, ecx
    cmp qword ptr [r8 + rax * 8], 0
    je 9f
    mov [r8 + rax * 8], rdx
    mov eax, 1
    ret
9:
QUICK _errno
    mov rax, gs:[0x30]
    mov rax, [rax + 0x1890]
    test rax, rax
    jz 9f
    ret
9:
QUICK IsDebuggerPresent
    mov rax, gs:[0x60]
    cmp byte ptr [rax + 2], 0
    setne al
    movzx eax, al
    ret
QUICK GetACP
    mov eax, 1252
    ret
QUICK GetOEMCP
    mov eax, 437
    ret
// The program itself, for no name.
.irp name, GetModuleHandleW, GetModuleHandleA
QUICK \name
    test rcx, rcx
    jnz 9f
    mov rax, gs:[0x60]
    mov rax, [rax + 0x10]
    test rax, rax
    jz 9f
    ret
9:
.endr
QUICK GetActiveProcessorCount
    movzx edx, cx
    test edx, edx
    jz 1f
    cmp edx, 0xFFFF
    jne 9f
1:  mov rax, gs:[0x60]
    mov eax, [rax + 0xB8]
    ret
9:
QUICK IsProcessorFeaturePresent
    cmp ecx, 64
    jae 9f
    mov rax, gs:[0x60]
    mov rax, [rax + 0xF48]
    test rax, rax
    jz 9f
    shr rax, cl
    and eax, 1
    ret
9:
QUICK RtlEncodePointer
    mov r8, gs:[0x60]
    mov r8, [r8 + 0xF40]
    test r8, r8
    jz 9f
    mov rax, rcx
    mov ecx, r8d
    xor rax, rcx
    ror rax, cl
    ret
9:
QUICK RtlDecodePointer
    mov r8, gs:[0x60]
    mov r8, [r8 + 0xF40]
    test r8, r8
    jz 9f
    mov rax, rcx
    mov ecx, r8d
    rol rax, cl
    xor rax, rcx
    ret
9:
// The counter's time and what the clock is ahead of it, which holds for a millisecond. The number before them is odd while the runtime
// changes them, and another one afterwards. So one time may be before the last that was given: that one stands behind them.
.irp name, GetSystemTimeAsFileTime, GetSystemTimePreciseAsFileTime
QUICK \name
    mov r9, gs:[0x60]
    mov r8, [r9 + 0xF20]
    test r8b, 1
    jnz 9f
    mov r10, [r9 + 0xF28]
    mov r11, [r9 + 0xF30]
    rdtsc
    shl rdx, 32
    or rax, rdx
    mul qword ptr [r9 + 0xF00]
    cmp rdx, [r9 + 0xF38]
    jae 9f
    cmp [r9 + 0xF20], r8
    jne 9f
    add rdx, r10
    cmp rdx, r11
    cmovb rdx, r11
    mov [rcx], rdx
    ret
9:
.endr
// The value is another already. Like the other waits it keeps the program's reads behind its writes.
.irp name, WaitOnAddress, RtlWaitOnAddress
QUICK \name
    mfence
    cmp r8, 4
    jne 1f
    mov eax, [rcx]
    cmp eax, [rdx]
    jmp 4f
1:  cmp r8, 8
    jne 2f
    mov rax, [rcx]
    cmp rax, [rdx]
    jmp 4f
2:  cmp r8, 1
    jne 3f
    mov al, [rcx]
    cmp al, [rdx]
    jmp 4f
3:  cmp r8, 2
    jne 9f
    mov ax, [rcx]
    cmp ax, [rdx]
4:  je 9f
    .ifc \name, WaitOnAddress
    mov eax, 1
    .else
    xor eax, eax
    .endif
    ret
9:
.endr

// GetEnvironmentVariable: rcx the name, rdx where to, r8d how much room is there. The block has texts `NAME=value`, each with a zero, and
// one more. The thread says in its TEB which block it reads, and looks again whether that is still the process's: from then on the block
// stays, whatever other threads do, see `reads::new_block`. What isn't plain is the runtime's: a letter past ASCII in a name, a `=`.
//
// r9: the entry, r11: the name, r10d: its first letter; r8, edx: the 32 bytes that were looked at last and a bit for each zero in
// them that is still ahead. rdx and r8 wait in the caller's room for arguments.
.macro ZEROS
    movdqa xmm1, [r8]
    movdqa xmm2, [r8 + 16]
    pcmpeqw xmm1, xmm0
    pcmpeqw xmm2, xmm0
    packsswb xmm1, xmm2
    pmovmskb edx, xmm1
.endm
.macro NEXT_ZERO
1:  test edx, edx
    jnz 2f
    add r8, 32
    ZEROS
    jmp 1b
2:  bsf eax, edx
.endm
.macro VARIABLE size, unit
    cmp rcx, 0x10000
    jb 9f
    mov r11, gs:[0x60]
    cmp qword ptr [r11 + 0xF18], 0
    je 9f
    movzx r10d, \size ptr [rcx]
    lea eax, [r10 - 1]
    cmp eax, 127
    jae 9f
    cmp r10d, 61
    je 9f
    mov [rsp + 16], rdx
    mov [rsp + 24], r8
    mov rdx, [r11 + 0x20]
    mov r11, rcx
    or r10d, 32
    mov r8, gs:[0x30]
3:  mov r9, [rdx + 0x80]
    mov rax, r9
    xchg [r8 + 0x1888], rax
    cmp [rdx + 0x80], r9
    jne 3b
    test r9, r9
    jz 8f
    test r9b, 1
    jnz 8f
    pxor xmm0, xmm0
    mov r8, r9
    and r8, -32
    ZEROS
    mov ecx, r9d
    and ecx, 31
    shr ecx, 1
    shr edx, cl
    shl edx, cl
4:  movzx eax, word ptr [r9]
    test eax, eax
    jz 7f
    cmp eax, 127
    ja 8f
    or eax, 32
    cmp eax, r10d
    je 6f
5:  NEXT_ZERO
    lea r9, [r8 + rax * 2 + 2]
    lea eax, [rdx - 1]
    and edx, eax
    jmp 4b

    // The first letters are alike.
6:  xor ecx, ecx
1:  movzx eax, \size ptr [r11 + rcx * \unit]
    movzx r10d, word ptr [r9 + rcx * 2]
    test eax, eax
    jz 3f
    cmp eax, 61
    je 8f
    cmp eax, 127
    ja 8f
    cmp eax, r10d
    jne 2f
    inc rcx
    jmp 1b
2:  cmp r10d, 127
    ja 8f
    xor eax, r10d
    cmp eax, 32
    jne 4f
    or r10d, 32
    sub r10d, 97
    cmp r10d, 26
    jae 4f
    inc rcx
    jmp 1b
3:  cmp r10d, 61
    je 3f
    test r10d, r10d
    jz 8f
4:  movzx r10d, \size ptr [r11]
    or r10d, 32
    jmp 5b
    // rcx: how long the value is. The zero may be gone from where it was, if the program writes there itself.
3:  lea r9, [r9 + rcx * 2 + 2]
    NEXT_ZERO
    lea rcx, [r8 + rax * 2]
    sub rcx, r9
    jb 8f
    shr rcx, 1
    mov r8d, [rsp + 24]
    mov r10, [rsp + 16]
.endm
.macro VARIABLE_END
7:  mov dword ptr gs:[0x68], 203
    mov rcx, gs:[0x30]
    xor eax, eax
    mov [rcx + 0x1888], rax
    ret
8:  mov rcx, gs:[0x30]
    mov qword ptr [rcx + 0x1888], 0
    mov rcx, r11
    mov rdx, [rsp + 16]
    mov r8, [rsp + 24]
9:
.endm
QUICK GetEnvironmentVariableW
    VARIABLE word, 2
    test r10, r10
    jz 5f
    cmp r8, rcx
    jbe 5f
    xor edx, edx
1:  lea rax, [rdx + 8]
    cmp rax, rcx
    ja 2f
    movdqu xmm1, [r9 + rdx * 2]
    movdqu [r10 + rdx * 2], xmm1
    mov rdx, rax
    jmp 1b
2:  cmp rdx, rcx
    je 3f
    movzx eax, word ptr [r9 + rdx * 2]
    mov [r10 + rdx * 2], ax
    inc rdx
    jmp 2b
3:  mov word ptr [r10 + rcx * 2], 0
    mov eax, ecx
    jmp 6f
5:  lea eax, [rcx + 1]
6:  xor ecx, ecx
    mov rdx, gs:[0x30]
    mov gs:[0x68], ecx
    mov [rdx + 0x1888], rcx
    ret
    VARIABLE_END
QUICK GetEnvironmentVariableA
    VARIABLE byte, 1
    pcmpeqw xmm3, xmm3
    psllw xmm3, 7
    test r10, r10
    jz 5f
    cmp r8, rcx
    jbe 5f
    // What was written is written again if the runtime has to do it.
    xor edx, edx
1:  lea r8, [rdx + 8]
    cmp r8, rcx
    ja 2f
    movdqu xmm1, [r9 + rdx * 2]
    movdqa xmm2, xmm1
    pand xmm2, xmm3
    pcmpeqw xmm2, xmm0
    pmovmskb eax, xmm2
    cmp eax, 0xFFFF
    jne 8f
    packuswb xmm1, xmm1
    movq qword ptr [r10 + rdx], xmm1
    mov rdx, r8
    jmp 1b
2:  cmp rdx, rcx
    je 3f
    movzx eax, word ptr [r9 + rdx * 2]
    cmp eax, 127
    ja 8f
    mov [r10 + rdx], al
    inc rdx
    jmp 2b
3:  mov byte ptr [r10 + rcx], 0
    mov eax, ecx
    jmp 6f
    // How long it is as bytes, which is only known of ASCII.
5:  xor edx, edx
1:  cmp rdx, rcx
    je 4f
    cmp word ptr [r9 + rdx * 2], 127
    ja 8f
    inc rdx
    jmp 1b
4:  lea eax, [rcx + 1]
6:  xor ecx, ecx
    mov rdx, gs:[0x30]
    mov gs:[0x68], ecx
    mov [rdx + 0x1888], rcx
    ret
    VARIABLE_END

// ASCII in the pages that have it as it is. What else there is in the text sends the call to the runtime, which begins again: so the two
// texts may not lie over each other. r8 the text, r9d its length or -1, r10 where to, r11d the room. rcx is kept in xmm4.
.macro PAGES
    test edx, edx
    jnz 9f
    test ecx, ecx
    jz 1f
    cmp ecx, 65001
    je 1f
    cmp ecx, 1252
    jne 9f
1:  test r8, r8
    jz 9f
    mov r10, [rsp + 0x28]
    mov r11d, [rsp + 0x30]
    test r11d, r11d
    js 9f
    movq xmm4, rcx
    pxor xmm0, xmm0
.endm
.macro PAGES_END
8:  movq rcx, xmm4
    xor edx, edx
9:
.endm
// eax = how many bytes or units there are, with the zero.
.macro COUNTED equal, unit
    mov eax, r9d
    test eax, eax
    jg 4f
    cmp eax, -1
    jne 8f
    mov rax, r8
    and rax, -16
    movdqa xmm1, [rax]
    \equal xmm1, xmm0
    pmovmskb edx, xmm1
    mov ecx, r8d
    and ecx, 15
    shr edx, cl
    shl edx, cl
    test edx, edx
    jnz 3f
2:  add rax, 16
    movdqa xmm1, [rax]
    \equal xmm1, xmm0
    pmovmskb edx, xmm1
    test edx, edx
    jz 2b
3:  bsf edx, edx
    add rax, rdx
    sub rax, r8
    .if \unit == 2
    shr rax, 1
    .endif
    inc rax
    // Longer than any text may be.
    test eax, 0x80000000
    jnz 8f
4:
.endm
QUICK MultiByteToWideChar
    PAGES
    COUNTED pcmpeqb, 1
    test r11d, r11d
    jz 5f
    cmp r11d, eax
    jb 8f
    mov rcx, r10
    sub rcx, r8
    cmp rcx, rax
    jb 8f
    neg rcx
    lea rdx, [rax + rax]
    cmp rcx, rdx
    jb 8f
    xor ecx, ecx
1:  lea r11, [rcx + 16]
    cmp r11, rax
    ja 2f
    movdqu xmm1, [r8 + rcx]
    pmovmskb edx, xmm1
    test edx, edx
    jnz 8f
    movdqa xmm2, xmm1
    punpcklbw xmm1, xmm0
    punpckhbw xmm2, xmm0
    movdqu [r10 + rcx * 2], xmm1
    movdqu [r10 + rcx * 2 + 16], xmm2
    mov rcx, r11
    jmp 1b
2:  cmp rcx, rax
    je 3f
    movzx edx, byte ptr [r8 + rcx]
    cmp edx, 127
    ja 8f
    mov [r10 + rcx * 2], dx
    inc rcx
    jmp 2b
3:  ret
    // Only how many.
5:  xor ecx, ecx
1:  lea r11, [rcx + 16]
    cmp r11, rax
    ja 2f
    movdqu xmm1, [r8 + rcx]
    pmovmskb edx, xmm1
    test edx, edx
    jnz 8f
    mov rcx, r11
    jmp 1b
2:  cmp rcx, rax
    je 3b
    cmp byte ptr [r8 + rcx], 127
    ja 8f
    inc rcx
    jmp 2b
    PAGES_END
QUICK WideCharToMultiByte
    mov rax, [rsp + 0x38]
    or rax, [rsp + 0x40]
    jnz 9f
    test r8b, 1
    jnz 9f
    PAGES
    COUNTED pcmpeqw, 2
    pcmpeqw xmm3, xmm3
    psllw xmm3, 7
    test r11d, r11d
    jz 5f
    cmp r11d, eax
    jb 8f
    mov rcx, r10
    sub rcx, r8
    lea rdx, [rax + rax]
    cmp rcx, rdx
    jb 8f
    neg rcx
    cmp rcx, rax
    jb 8f
    xor ecx, ecx
1:  lea r11, [rcx + 8]
    cmp r11, rax
    ja 2f
    movdqu xmm1, [r8 + rcx * 2]
    movdqa xmm2, xmm1
    pand xmm2, xmm3
    pcmpeqw xmm2, xmm0
    pmovmskb edx, xmm2
    cmp edx, 0xFFFF
    jne 8f
    packuswb xmm1, xmm1
    movq qword ptr [r10 + rcx], xmm1
    mov rcx, r11
    jmp 1b
2:  cmp rcx, rax
    je 3f
    movzx edx, word ptr [r8 + rcx * 2]
    cmp edx, 127
    ja 8f
    mov [r10 + rcx], dl
    inc rcx
    jmp 2b
3:  ret
5:  xor ecx, ecx
1:  lea r11, [rcx + 8]
    cmp r11, rax
    ja 2f
    movdqu xmm2, [r8 + rcx * 2]
    pand xmm2, xmm3
    pcmpeqw xmm2, xmm0
    pmovmskb edx, xmm2
    cmp edx, 0xFFFF
    jne 8f
    mov rcx, r11
    jmp 1b
2:  cmp rcx, rax
    je 3b
    cmp word ptr [r8 + rcx * 2], 127
    ja 8f
    inc rcx
    jmp 2b
    PAGES_END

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
// The functions for memory are the program's own code at every length: the Mac's are no faster than 64 bytes at a time from
// some length on, but they need the runtime's lock, which threads that copy at once would wait for.
QUICK memcmp
    cmp r8, 64
    jb 1f
6:  movdqu xmm0, [rcx]
    movdqu xmm1, [rcx + 16]
    movdqu xmm2, [rdx]
    movdqu xmm3, [rdx + 16]
    pcmpeqb xmm0, xmm2
    pcmpeqb xmm1, xmm3
    pand xmm0, xmm1
    movdqu xmm1, [rcx + 32]
    movdqu xmm2, [rcx + 48]
    movdqu xmm3, [rdx + 32]
    movdqu xmm4, [rdx + 48]
    pcmpeqb xmm1, xmm3
    pcmpeqb xmm2, xmm4
    pand xmm0, xmm1
    pand xmm0, xmm2
    pmovmskb eax, xmm0
    cmp eax, 0xFFFF
    // It is one of these 64.
    jne 1f
    add rcx, 64
    add rdx, 64
    sub r8, 64
    cmp r8, 64
    jae 6b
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
// r8 bytes from rdx to rcx, with rax as it is. The places may overlap. One end is read before anything is written, and each part
// before it is; where the target begins within the source, it goes from the end to the beginning.
.macro COPY
    cmp r8, 32
    ja 3f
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
3:  mov r9, rcx
    sub r9, rdx
    cmp r9, r8
    jb 7f
    movdqu xmm4, [rdx + r8 - 32]
    movdqu xmm5, [rdx + r8 - 16]
    lea r9, [rcx + r8 - 32]
    cmp r8, 128
    jb 4f
    lea r10, [rcx + r8 - 96]
6:  movdqu xmm0, [rdx]
    movdqu xmm1, [rdx + 16]
    movdqu xmm2, [rdx + 32]
    movdqu xmm3, [rdx + 48]
    movdqu [rcx], xmm0
    movdqu [rcx + 16], xmm1
    movdqu [rcx + 32], xmm2
    movdqu [rcx + 48], xmm3
    add rdx, 64
    add rcx, 64
    cmp rcx, r10
    jb 6b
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
7:  movdqu xmm4, [rdx]
    movdqu xmm5, [rdx + 16]
    cmp r8, 96
    jbe 4f
6:  movdqu xmm0, [rdx + r8 - 16]
    movdqu xmm1, [rdx + r8 - 32]
    movdqu xmm2, [rdx + r8 - 48]
    movdqu xmm3, [rdx + r8 - 64]
    movdqu [rcx + r8 - 16], xmm0
    movdqu [rcx + r8 - 32], xmm1
    movdqu [rcx + r8 - 48], xmm2
    movdqu [rcx + r8 - 64], xmm3
    sub r8, 64
    cmp r8, 96
    ja 6b
4:  movdqu xmm0, [rdx + r8 - 16]
    movdqu xmm1, [rdx + r8 - 32]
    movdqu [rcx + r8 - 16], xmm0
    movdqu [rcx + r8 - 32], xmm1
    sub r8, 32
    cmp r8, 32
    ja 4b
    movdqu [rcx], xmm4
    movdqu [rcx + 16], xmm5
    ret
.endm
.irp name, memcpy, memmove, RtlMoveMemory, RtlCopyMemory
QUICK \name
    mov rax, rcx
    COPY
.endr
// With the target's size in rdx. What isn't right is the runtime's to say.
.irp name, memcpy_s, memmove_s
QUICK \name
    cmp rdx, r9
    jb 9f
    test rcx, rcx
    jz 9f
    test r8, r8
    jz 9f
    mov rdx, r8
    mov r8, r9
    xor eax, eax
    COPY
9:
.endr
// r8 bytes of dl's value from rcx on, which is the result.
.macro FILL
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
    cmp r8, 96
    jb 3f
    // A count that no memory has would wrap around. The runtime refuses it.
    mov r10, r8
    shr r10, 47
    jnz 8f
    lea r10, [rcx + r8 - 80]
6:  movdqu [rcx], xmm0
    movdqu [rcx + 16], xmm0
    movdqu [rcx + 32], xmm0
    movdqu [rcx + 48], xmm0
    add rcx, 64
    cmp rcx, r10
    jb 6b
3:  movdqu [rcx], xmm0
    add rcx, 16
    cmp rcx, r9
    jb 3b
    movdqu [r9], xmm0
    ret
8:
.endm
QUICK memset
    FILL
QUICK RtlFillMemory
    mov r9, rdx
    mov edx, r8d
    mov r8, r9
    FILL
    mov r9, rdx
    mov rdx, r8
    mov r8, r9
QUICK RtlZeroMemory
    mov r8, rdx
    xor edx, edx
    FILL
    mov rdx, r8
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
// The high word in edx and, for a double, the low one in ecx.
.macro FLOAT_BITS
    movd edx, xmm0
.endm
.macro DOUBLE_BITS
    movq rdx, xmm0
    mov ecx, edx
    shr rdx, 32
.endm
.include "numbers.inc"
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

// memchr(at, byte, count): what is behind the first one may be in memory that isn't there, and is only looked at within its 16 bytes.
QUICK memchr
    test r8, r8
    jz 3f
    movzx edx, dl
    movd xmm1, edx
    punpcklbw xmm1, xmm1
    pshuflw xmm1, xmm1, 0
    pshufd xmm1, xmm1, 0
    // r11: the end, or the last place that there is.
    mov r11, rcx
    add r11, r8
    sbb r9, r9
    or r11, r9
    mov r10, rcx
    mov r9, rcx
    and r9, -16
    movdqa xmm0, [r9]
    pcmpeqb xmm0, xmm1
    pmovmskb eax, xmm0
    and ecx, 15
    shr eax, cl
    shl eax, cl
    test eax, eax
    jnz 2f
1:  add r9, 16
    cmp r9, r11
    jae 3f
    movdqa xmm0, [r9]
    pcmpeqb xmm0, xmm1
    pmovmskb eax, xmm0
    test eax, eax
    jz 1b
2:  bsf eax, eax
    add rax, r9
    cmp rax, r11
    jae 3f
    ret
3:  xor eax, eax
    ret

// How many bytes of text are at rdx before its zero, in r8. rax, rcx, r9, xmm0 and xmm1 are used.
.macro LENGTH equal
    mov r9, rdx
    and r9, -16
    pxor xmm0, xmm0
    movdqa xmm1, [r9]
    \equal xmm1, xmm0
    pmovmskb eax, xmm1
    mov ecx, edx
    and ecx, 15
    shr eax, cl
    shl eax, cl
    test eax, eax
    jnz 2f
1:  add r9, 16
    movdqa xmm1, [r9]
    \equal xmm1, xmm0
    pmovmskb eax, xmm1
    test eax, eax
    jz 1b
2:  bsf eax, eax
    lea r8, [r9 + rax]
    sub r8, rdx
.endm
.macro COPY_TEXT equal, unit
    .if \unit == 2
    test dl, 1
    jnz 9f
    .endif
    mov r11, rcx
    LENGTH \equal
    add r8, \unit
    mov rcx, r11
    mov rax, r11
    COPY
9:
.endm
// The result waits in the caller's room for arguments.
.macro APPEND_TEXT equal, unit
    .if \unit == 2
    mov eax, ecx
    or eax, edx
    test al, 1
    jnz 9f
    .endif
    mov [rsp + 8], rcx
    mov r10, rdx
    mov rdx, rcx
    LENGTH \equal
    lea r11, [rdx + r8]
    mov rdx, r10
    LENGTH \equal
    add r8, \unit
    mov rcx, r11
    mov rax, [rsp + 8]
    COPY
9:
.endm
QUICK strcpy
    COPY_TEXT pcmpeqb, 1
QUICK wcscpy
    COPY_TEXT pcmpeqw, 2
QUICK strcat
    APPEND_TEXT pcmpeqb, 1
QUICK wcscat
    APPEND_TEXT pcmpeqw, 2
// Zeros fill the rest of the r8 units. Sixteen bytes at once as long as the text has them and they are on one page.
.macro COPY_SOME size, unit, low, equal
    mov rax, rcx
    .if \unit == 2
    // A count that can't be is the runtime's.
    mov r9, r8
    shr r9, 62
    jnz 9f
    add r8, r8
    .endif
    lea r11, [rcx + r8]
    mov r9, rcx
    pxor xmm1, xmm1
6:  mov r10, r11
    sub r10, r9
    cmp r10, 16
    jb 1f
    mov r10d, edx
    and r10d, 0xFFF
    cmp r10d, 0xFF0
    ja 1f
    movdqu xmm0, [rdx]
    movdqa xmm2, xmm0
    \equal xmm2, xmm1
    pmovmskb r10d, xmm2
    test r10d, r10d
    jnz 1f
    movdqu [r9], xmm0
    add rdx, 16
    add r9, 16
    jmp 6b
1:  cmp r9, r11
    je 5f
    movzx r10d, \size ptr [rdx]
    mov [r9], \low
    add rdx, \unit
    add r9, \unit
    test r10d, r10d
    jz 3f
    test edx, 15
    jnz 1b
    jmp 6b
3:  lea r10, [r9 + 16]
    cmp r10, r11
    ja 2f
    movdqu [r9], xmm1
    mov r9, r10
    jmp 3b
2:  lea r10, [r9 + 8]
    cmp r10, r11
    ja 4f
    movq qword ptr [r9], xmm1
    mov r9, r10
4:  cmp r9, r11
    je 5f
    mov \size ptr [r9], 0
    add r9, \unit
    jmp 4b
5:  ret
9:
.endm
QUICK strncpy
    COPY_SOME byte, 1, r10b, pcmpeqb
QUICK wcsncpy
    COPY_SOME word, 2, r10w, pcmpeqw

// The last one before the zero, or the zero itself: r10 has the bytes of the first 16 that belong to the text.
.macro FIND_LAST equal, unit
    .if \unit == 1
    movzx edx, dl
    movd xmm2, edx
    punpcklbw xmm2, xmm2
    .else
    test cl, 1
    jnz 9f
    movzx edx, dx
    movd xmm2, edx
    .endif
    pshuflw xmm2, xmm2, 0
    pshufd xmm2, xmm2, 0
    pxor xmm3, xmm3
    mov r9, rcx
    and r9, -16
    and ecx, 15
    mov r10d, -1
    shl r10d, cl
    xor eax, eax
1:  movdqa xmm0, [r9]
    movdqa xmm1, xmm0
    \equal xmm0, xmm2
    \equal xmm1, xmm3
    pmovmskb r8d, xmm0
    pmovmskb ecx, xmm1
    and r8d, r10d
    and ecx, r10d
    jnz 3f
    mov r10d, -1
    test r8d, r8d
    jz 2f
    bsr r8d, r8d
    lea rax, [r9 + r8 - (\unit - 1)]
2:  add r9, 16
    jmp 1b
    // The bits up to the first zero's, and that one.
3:  lea r10d, [rcx - 1]
    xor r10d, ecx
    .if \unit == 2
    lea r10d, [r10 + r10 + 1]
    .endif
    and r8d, r10d
    jz 4f
    bsr r8d, r8d
    lea rax, [r9 + r8 - (\unit - 1)]
4:  ret
9:
.endm
QUICK strrchr
    FIND_LAST pcmpeqb, 1
QUICK wcsrchr
    FIND_LAST pcmpeqw, 2
.macro FIND_TEXT size, unit
    movzx r8d, \size ptr [rdx]
    test r8d, r8d
    jz 5f
1:  movzx eax, \size ptr [rcx]
    cmp eax, r8d
    je 3f
2:  add rcx, \unit
    test eax, eax
    jnz 1b
    ret
3:  mov r9d, \unit
4:  movzx r10d, \size ptr [rdx + r9]
    test r10d, r10d
    jz 5f
    movzx r11d, \size ptr [rcx + r9]
    add r9, \unit
    cmp r10d, r11d
    je 4b
    jmp 2b
5:  mov rax, rcx
    ret
.endm
QUICK strstr
    FIND_TEXT byte, 1
QUICK wcsstr
    FIND_TEXT word, 2

// Without a difference between A to Z and a to z. Other letters depend on the locale, and two different ones of those are the
// runtime's, which starts again.
.macro COMPARE_LETTERS size, unit, counted
    test rcx, rcx
    jz 9f
    test rdx, rdx
    jz 9f
    xor r9d, r9d
    .if \counted
    mov r11, r8
    .endif
1:
    .if \counted
    sub r11, 1
    jb 4f
    .endif
    movzx eax, \size ptr [rcx + r9]
    movzx r8d, \size ptr [rdx + r9]
    add r9, \unit
    cmp eax, r8d
    jne 2f
    test eax, eax
    jnz 1b
4:  xor eax, eax
    ret
2:  cmp eax, 127
    ja 3f
    cmp r8d, 127
    ja 3f
    lea r10d, [rax - 65]
    cmp r10d, 26
    sbb r10d, r10d
    and r10d, 32
    or eax, r10d
    lea r10d, [r8 - 65]
    cmp r10d, 26
    sbb r10d, r10d
    and r10d, 32
    or r8d, r10d
    cmp eax, r8d
    je 1b
    sbb eax, eax
    or eax, 1
    ret
3:
    .if \counted
    // The count as it came: what is left, the one that was taken now, and those before.
    .if \unit == 2
    shr r9, 1
    .endif
    lea r8, [r11 + r9]
    .endif
9:
.endm
QUICK _stricmp
    COMPARE_LETTERS byte, 1, 0
QUICK _wcsicmp
    COMPARE_LETTERS word, 2, 0
QUICK _strnicmp
    COMPARE_LETTERS byte, 1, 1
QUICK _wcsnicmp
    COMPARE_LETTERS word, 2, 1
// In place. What was changed before a letter of the locale's stays as it is when the runtime does it again.
.macro CHANGE_LETTERS size, unit, low, first
    mov rdx, rcx
1:  movzx eax, \size ptr [rdx]
    cmp eax, 127
    ja 9f
    lea r8d, [rax - \first]
    cmp r8d, 26
    jae 2f
    xor eax, 32
    mov [rdx], \low
2:  add rdx, \unit
    test eax, eax
    jnz 1b
    mov rax, rcx
    ret
9:
.endm
QUICK _strlwr
    CHANGE_LETTERS byte, 1, al, 65
QUICK _strupr
    CHANGE_LETTERS byte, 1, al, 97
QUICK _wcslwr
    CHANGE_LETTERS word, 2, ax, 65
QUICK _wcsupr
    CHANGE_LETTERS word, 2, ax, 97

// The first 128 characters are the same in every locale. The results have the bits of the runtime's table, see `text::kind`:
// upper case 1, lower case 2, digit 4, space 8, punctuation 0x10, control 0x20, blank 0x40, digit of base 16 0x80, letter 0x100.
.macro ASCII wide
    .if \wide
    movzx ecx, cx
    .endif
    cmp ecx, 127
    ja 9f
.endm
// The bits if the character is one of `count` from `first` on.
.macro BETWEEN first, count, bits
    lea eax, [rcx - \first]
    cmp eax, \count
    sbb eax, eax
    and eax, \bits
    ret
.endm
// A letter's two bits as the result, or on.
.macro LETTER
    mov eax, ecx
    or eax, 32
    sub eax, 97
    cmp eax, 26
    jae 1f
    mov eax, ecx
    shr eax, 5
    and eax, 1
    add eax, 0x101
    ret
1:
.endm
.macro DIGIT
    lea eax, [rcx - 48]
    cmp eax, 10
    jae 1f
    mov eax, 4
    ret
1:
.endm
.macro IS_UPPER
    BETWEEN 65, 26, 1
9:
.endm
.macro IS_LOWER
    BETWEEN 97, 26, 2
9:
.endm
.macro IS_DIGIT
    BETWEEN 48, 10, 4
9:
.endm
.macro IS_ALPHA
    LETTER
    xor eax, eax
    ret
9:
.endm
.macro IS_ALNUM
    LETTER
    BETWEEN 48, 10, 4
9:
.endm
.macro IS_XDIGIT
    mov eax, ecx
    or eax, 32
    sub eax, 97
    cmp eax, 6
    jb 2f
    BETWEEN 48, 10, 0x80
2:  mov eax, 0x80
    ret
9:
.endm
.macro IS_SPACE
    mov eax, 8
    cmp ecx, 32
    je 2f
    BETWEEN 9, 5, 8
2:  ret
9:
.endm
.macro IS_CNTRL
    mov eax, 0x20
    cmp ecx, 127
    je 2f
    BETWEEN 0, 32, 0x20
2:  ret
9:
.endm
.macro IS_GRAPH
    LETTER
    DIGIT
    BETWEEN 33, 94, 0x10
9:
.endm
.macro IS_PRINT
    mov eax, 0x40
    cmp ecx, 32
    je 2f
    LETTER
    DIGIT
    BETWEEN 33, 94, 0x10
2:  ret
9:
.endm
.macro IS_PUNCT
    mov eax, ecx
    or eax, 32
    sub eax, 97
    cmp eax, 26
    jb 2f
    lea eax, [rcx - 48]
    cmp eax, 10
    jb 2f
    BETWEEN 33, 94, 0x10
2:  xor eax, eax
    ret
9:
.endm
QUICK isupper
    ASCII 0
    IS_UPPER
QUICK iswupper
    ASCII 1
    IS_UPPER
QUICK islower
    ASCII 0
    IS_LOWER
QUICK iswlower
    ASCII 1
    IS_LOWER
QUICK isdigit
    ASCII 0
    IS_DIGIT
QUICK iswdigit
    ASCII 1
    IS_DIGIT
QUICK isalpha
    ASCII 0
    IS_ALPHA
QUICK iswalpha
    ASCII 1
    IS_ALPHA
QUICK isalnum
    ASCII 0
    IS_ALNUM
QUICK iswalnum
    ASCII 1
    IS_ALNUM
QUICK isxdigit
    ASCII 0
    IS_XDIGIT
QUICK iswxdigit
    ASCII 1
    IS_XDIGIT
QUICK isspace
    ASCII 0
    IS_SPACE
QUICK iswspace
    ASCII 1
    IS_SPACE
QUICK iscntrl
    ASCII 0
    IS_CNTRL
QUICK iswcntrl
    ASCII 1
    IS_CNTRL
QUICK isgraph
    ASCII 0
    IS_GRAPH
QUICK iswgraph
    ASCII 1
    IS_GRAPH
QUICK isprint
    ASCII 0
    IS_PRINT
QUICK iswprint
    ASCII 1
    IS_PRINT
QUICK ispunct
    ASCII 0
    IS_PUNCT
QUICK iswpunct
    ASCII 1
    IS_PUNCT
QUICK tolower
    ASCII 0
    lea eax, [rcx - 65]
    cmp eax, 26
    sbb eax, eax
    and eax, 32
    xor eax, ecx
    ret
9:
QUICK toupper
    ASCII 0
    lea eax, [rcx - 97]
    cmp eax, 26
    sbb eax, eax
    and eax, 32
    xor eax, ecx
    ret
9:
QUICK towlower
    ASCII 1
    lea eax, [rcx - 65]
    cmp eax, 26
    sbb eax, eax
    and eax, 32
    xor eax, ecx
    ret
9:
QUICK towupper
    ASCII 1
    lea eax, [rcx - 97]
    cmp eax, 26
    sbb eax, eax
    and eax, 32
    xor eax, ecx
    ret
9:

// Whole numbers near one, by the bits of the number: neither the way of rounding that the program chose nor its flags matter, as in the
// Mac's. What isn't a number and the infinities are the runtime's. rax: the number, rdx: the bits of it that are behind the point.
.macro PARTS double
    .if \double
    movq rax, xmm0
    mov rcx, rax
    shr rcx, 52
    and ecx, 0x7FF
    sub ecx, 1023
    jb 2f
    cmp ecx, 52
    jae 3f
    mov rdx, 0x000FFFFFFFFFFFFF
    shr rdx, cl
    .else
    movd eax, xmm0
    mov ecx, eax
    shr ecx, 23
    and ecx, 0xFF
    sub ecx, 127
    jb 2f
    cmp ecx, 23
    jae 3f
    mov edx, 0x007FFFFF
    shr edx, cl
    .endif
.endm
// To a whole number: what the way asks for is added first, and then the bits behind the point go. At 2: the numbers between -1 and 1.
.macro WHOLE double, kind
    PARTS \double
    .if \double
    test rax, rdx
    jz 1f
    .ifc \kind, floor
    mov rcx, rax
    sar rcx, 63
    and rcx, rdx
    add rax, rcx
    .endif
    .ifc \kind, ceil
    mov rcx, rax
    sar rcx, 63
    not rcx
    and rcx, rdx
    add rax, rcx
    .endif
    .ifc \kind, round
    lea rcx, [rdx + 1]
    shr rcx, 1
    add rax, rcx
    .endif
    not rdx
    and rax, rdx
    movq xmm0, rax
1:  ret
2:  mov rdx, rax
    add rdx, rdx
    jz 1b
    mov rdx, rax
    shr rdx, 63
    shl rdx, 63
    .ifc \kind, floor
    jz 4f
    mov rdx, 0xBFF0000000000000
4:
    .endif
    .ifc \kind, ceil
    jnz 4f
    mov rdx, 0x3FF0000000000000
4:
    .endif
    .ifc \kind, round
    cmp ecx, -1
    jne 4f
    mov rax, 0x3FF0000000000000
    or rdx, rax
4:
    .endif
    movq xmm0, rdx
    ret
3:  cmp ecx, 1024
    je 9f
    ret
    .else
    test eax, edx
    jz 1f
    .ifc \kind, floor
    mov ecx, eax
    sar ecx, 31
    and ecx, edx
    add eax, ecx
    .endif
    .ifc \kind, ceil
    mov ecx, eax
    sar ecx, 31
    not ecx
    and ecx, edx
    add eax, ecx
    .endif
    .ifc \kind, round
    lea ecx, [rdx + 1]
    shr ecx, 1
    add eax, ecx
    .endif
    not edx
    and eax, edx
    movd xmm0, eax
1:  ret
2:  mov edx, eax
    add edx, edx
    jz 1b
    mov edx, eax
    shr edx, 31
    shl edx, 31
    .ifc \kind, floor
    jz 4f
    mov edx, 0xBF800000
4:
    .endif
    .ifc \kind, ceil
    jnz 4f
    mov edx, 0x3F800000
4:
    .endif
    .ifc \kind, round
    cmp ecx, -1
    jne 4f
    or edx, 0x3F800000
4:
    .endif
    movd xmm0, edx
    ret
3:  cmp ecx, 128
    je 9f
    ret
    .endif
9:
.endm
QUICK floor
    WHOLE 1, floor
QUICK floorf
    WHOLE 0, floor
QUICK ceil
    WHOLE 1, ceil
QUICK ceilf
    WHOLE 0, ceil
QUICK trunc
    WHOLE 1, trunc
QUICK truncf
    WHOLE 0, trunc
QUICK round
    WHOLE 1, round
QUICK roundf
    WHOLE 0, round
// The part behind the point, with the number's sign, and the other one at rdx.
.macro PART double, minus
    mov r8, rdx
    PARTS \double
    .if \double
    test rax, rdx
    jz 4f
    not rdx
    and rdx, rax
    mov [r8], rdx
    movq xmm1, rdx
    .else
    test eax, edx
    jz 4f
    not edx
    and edx, eax
    mov [r8], edx
    movd xmm1, edx
    .endif
    \minus xmm0, xmm1
    ret
2:
    .if \double
    shr rax, 63
    shl rax, 63
    mov [r8], rax
    ret
3:  cmp ecx, 1024
    je 8f
4:  mov [r8], rax
    shr rax, 63
    shl rax, 63
    movq xmm0, rax
    .else
    shr eax, 31
    shl eax, 31
    mov [r8], eax
    ret
3:  cmp ecx, 128
    je 8f
4:  mov [r8], eax
    shr eax, 31
    shl eax, 31
    movd xmm0, eax
    .endif
    ret
8:  mov rdx, r8
.endm
QUICK modf
    PART 1, subsd
QUICK modff
    PART 0, subss
QUICK fabs
    movq rax, xmm0
    btr rax, 63
    movq xmm0, rax
    ret
QUICK fabsf
    movd eax, xmm0
    btr eax, 31
    movd xmm0, eax
    ret
// The root of a number below 0 is an error, which the runtime tells.
.macro ROOT compare, root
    xorps xmm1, xmm1
    \compare xmm0, xmm1
    jb 9f
    \root xmm0, xmm0
    ret
9:
.endm
QUICK sqrt
    ROOT ucomisd, sqrtsd
QUICK sqrtf
    ROOT ucomiss, sqrtss

// Sorting and searching call back into the program for each comparison, and from the runtime each such call lets its lock go and
// takes it again: a sound library that sorts its tables on seven threads had them wait for each other for half a minute.
// So these do it here, as crt_text.rt does: heap sort, with the same comparisons in the same order, and so the same result. What
// isn't right with the arguments is the runtime's. Unlike the others these have a frame, whose unwind data tools/signatures.py
// makes from FRAME: what the program throws in a comparison, or a longjmp there, goes through it.
.macro FRAME
    push rbx
    push rbp
    push rsi
    push rdi
    push r12
    push r13
    push r14
    push r15
    sub rsp, 0x38
.endm
.macro UNFRAME
    add rsp, 0x38
    pop r15
    pop r14
    pop r13
    pop r12
    pop rdi
    pop rsi
    pop rbp
    pop rbx
    ret
.endm
// Compares what is at rbx plus these two: the flags are of the result.
.macro COMPARED a, b, context
.if \context
    lea rdx, [rbx + \a]
    lea r8, [rbx + \b]
    mov rcx, rdi
.else
    lea rcx, [rbx + \a]
    lea rdx, [rbx + \b]
.endif
    call rsi
    test eax, eax
.endm
// rbx: the elements, rbp: the size of one, rsi: the comparison, rdi: its context. All places are in bytes from rbx: r12 the heap's
// end, r15 the element that goes down first, r13 the one that goes down now, r14 the greater of the two below it.
.macro SORT context
    test rcx, rcx
    jz 9f
    test r8, r8
    jz 9f
    test r9, r9
    jz 9f
    cmp rdx, 2
    jae 1f
    ret
1:  mov rax, rdx
    mov r10, rdx
    mul r8
    mov rdx, r10
    jo 9f // mov leaves the flags
.if \context
    mov r11, [rsp + 0x28]
.endif
    FRAME
    mov rbx, rcx
    mov rbp, r8
    mov rsi, r9
    mov r12, rax
.if \context
    mov rdi, r11
.endif
    mov r15, rdx
    shr r15, 1
    imul r15, r8
2:  test r15, r15
    jz 3f
    sub r15, rbp
    mov r13, r15
    jmp 6f
    // The greatest is first: it goes to the end, and the one from there goes down.
3:  sub r12, rbp
    jz 8f
    mov rcx, rbx
    lea rdx, [rbx + r12]
    xor r13d, r13d
4:  mov r8, rbp
5:  cmp r8, 8
    jb 7f
    mov rax, [rcx]
    mov r9, [rdx]
    mov [rcx], r9
    mov [rdx], rax
    add rcx, 8
    add rdx, 8
    sub r8, 8
    jmp 5b
7:  test r8, r8
    jz 6f
    movzx eax, byte ptr [rcx]
    movzx r9d, byte ptr [rdx]
    mov [rcx], r9b
    mov [rdx], al
    inc rcx
    inc rdx
    dec r8
    jmp 7b
6:  lea r14, [r13 * 2 + rbp]
    cmp r14, r12
    jae 2b
    lea rax, [r14 + rbp]
    cmp rax, r12
    jae 1f
    COMPARED rax, r14, \context
    jle 1f
    add r14, rbp
1:  COMPARED r14, r13, \context
    jle 2b
    lea rcx, [rbx + r13]
    lea rdx, [rbx + r14]
    mov r13, r14
    jmp 4b
8:  UNFRAME
9:
.endm
QUICK qsort
    SORT 0
QUICK qsort_s
    SORT 1

// The first is found where the halves meet: r12 and r13 are the numbers of the elements between which it is.
.macro SEARCH context
    test rdx, rdx
    jz 9f
    test r9, r9
    jz 9f
    mov rax, [rsp + 0x28]
    test rax, rax
    jz 9f
.if \context
    mov r11, [rsp + 0x30]
.endif
    FRAME
    mov rbx, rdx
    mov rbp, r9
    mov rsi, rax
    mov r15, rcx
.if \context
    mov rdi, r11
.endif
    xor r12d, r12d
    mov r13, r8
1:  cmp r12, r13
    jae 4f
    lea r14, [r12 + r13]
    shr r14, 1
    mov rax, r14
    imul rax, rbp
    add rax, rbx
    mov [rsp + 0x28], rax
.if \context
    mov rcx, rdi
    mov rdx, r15
    mov r8, rax
.else
    mov rcx, r15
    mov rdx, rax
.endif
    call rsi
    test eax, eax
    jz 3f
    js 2f
    lea r12, [r14 + 1]
    jmp 1b
2:  mov r13, r14
    jmp 1b
3:  mov rax, [rsp + 0x28]
    jmp 5f
4:  xor eax, eax
5:  UNFRAME
9:
.endm
QUICK bsearch
    SEARCH 0
QUICK bsearch_s
    SEARCH 1

// The methods of an interface that a proxy of a DLL of MIDL's leaves to the interpreter: a run of 500, from the fourth on, of 16 bytes
// each, see proxy.rt. Each puts its number where the first argument is kept, and goes to MastProxy_Call, whose address the interface has
// after its vtable. ObjectStublessClient3 to 32 are the same, which such DLLs' own tables may have.
.macro PROXY_METHOD number
    .p2align 4
    mov dword ptr [rsp + 8], \number
    jmp [rcx + 8]
.endm
// Those that go on to the proxy of the interface's base, which the interface has after that.
.macro PROXY_BASE number
    .p2align 4
    mov rcx, [rcx + 16]
    mov rax, [rcx]
    jmp [rax + 8 * \number]
.endm
.p2align 4
.globl MastProxy_Methods
MastProxy_Methods:
.set N, 3
.rept 500
    PROXY_METHOD N
    .set N, N + 1
.endr
.p2align 4
.globl MastProxy_Bases
MastProxy_Bases:
.set N, 3
.rept 500
    PROXY_BASE N
    .set N, N + 1
.endr
.macro PROXY_EXPORTS number
    .p2align 4
    .globl ObjectStublessClient\number
ObjectStublessClient\number:
    PROXY_METHOD \number
    .p2align 4
    .globl NdrProxyForwardingFunction\number
NdrProxyForwardingFunction\number:
    PROXY_BASE \number
.endm
.irp number, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18, 19, 20, 21, 22, 23, 24, 25, 26, 27, 28, 29, 30, 31, 32
    PROXY_EXPORTS \number
.endr

// How a program with a Linux half learns that it is to take itself for one on Wine, see docs/windows-on-linux.md. The answers are those
// that linux/wine/library.py gives Linux programs. They are texts behind the code, as these functions have no data of their own.
.globl wine_get_version
.p2align 4
wine_get_version:
    lea rax, [rip + 1f]
    ret
1:  .asciz "12.0"

.globl wine_get_build_id
.p2align 4
wine_get_build_id:
    lea rax, [rip + 1f]
    ret
1:  .asciz "wine-12.0"

// The names of the system and of its release go to the two arguments, where they aren't 0.
.globl wine_get_host_version
.p2align 4
wine_get_host_version:
    test rcx, rcx
    jz 1f
    lea rax, [rip + 3f]
    mov [rcx], rax
1:  test rdx, rdx
    jz 2f
    lea rax, [rip + 4f]
    mov [rdx], rax
2:  ret
3:  .asciz "Linux"
4:  .asciz "6.12.0-lkd"
