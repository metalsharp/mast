// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// The exports of the 32-bit system DLLs that are x86 code: those that a stub can't be, because they take registers,
// change them or stay in the guest.

.intel_syntax noprefix
.text

// _chkstk and _alloca_probe: eax bytes below the caller's frame, each page touched from the top, so that the guard page is
// never jumped over. The stack pointer is moved, and eax lost.
.globl _chkstk
.p2align 4
_chkstk:
    push ecx
    lea ecx, [esp + 8]
1:  cmp eax, 4096
    jb 2f
    sub ecx, 4096
    test [ecx], ecx
    sub eax, 4096
    jmp 1b
2:  sub ecx, eax
    test [ecx], ecx
    mov eax, esp
    mov esp, ecx
    mov ecx, [eax]
    mov eax, [eax + 4]
    push eax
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

// Where a function of the guest's returns to that Mast called. Number 0 ends the run. The result is in ecx, and in edx its
// upper half, or in st(0).
.globl MastCallbackReturn
.p2align 4
MastCallbackReturn:
    mov ecx, eax
    mov eax, 0x80000000
    syscall
    int3

// The handler of the frame that is there while a handler runs, see runtime/src/narrow_exception.rt. In a search it answers
// that the exception is nested, and in an unwinding that it collided with another, and gives the frame that was at work.
.globl MastNestedHandler
.p2align 4
MastNestedHandler:
    mov eax, [esp + 4]
    mov ecx, [esp + 8]
    mov edx, [esp + 16]
    mov ecx, [ecx + 8]
    test dword ptr [eax + 4], 6
    mov eax, 1
    jnz 1f
    mov [edx], ecx
    mov eax, 2
1:  ret
.globl MastCollidedHandler
.p2align 4
MastCollidedHandler:
    mov eax, [esp + 4]
    mov ecx, [esp + 8]
    mov edx, [esp + 16]
    mov ecx, [ecx + 8]
    test dword ptr [eax + 4], 6
    mov eax, 1
    jz 1f
    mov [edx], ecx
    mov eax, 3
1:  ret

// kernel32's interlocked functions, which 64-bit programs have only as instructions. Threads of the guest run at the same
// time, so these are the processor's own locked operations and no calls of Mast's.
.globl InterlockedIncrement
.p2align 4
InterlockedIncrement:
    mov ecx, [esp + 4]
    mov eax, 1
    lock xadd [ecx], eax
    inc eax
    ret 4
.globl InterlockedDecrement
.p2align 4
InterlockedDecrement:
    mov ecx, [esp + 4]
    or eax, -1
    lock xadd [ecx], eax
    dec eax
    ret 4
.globl InterlockedExchange
.p2align 4
InterlockedExchange:
    mov ecx, [esp + 4]
    mov eax, [esp + 8]
    xchg [ecx], eax
    ret 8
.globl InterlockedExchangeAdd
.p2align 4
InterlockedExchangeAdd:
    mov ecx, [esp + 4]
    mov eax, [esp + 8]
    lock xadd [ecx], eax
    ret 8
// The value to store comes before the one to compare with.
.globl InterlockedCompareExchange
.p2align 4
InterlockedCompareExchange:
    mov ecx, [esp + 4]
    mov edx, [esp + 8]
    mov eax, [esp + 12]
    lock cmpxchg [ecx], edx
    ret 12
.globl InterlockedCompareExchange64
.p2align 4
InterlockedCompareExchange64:
    push ebx
    push esi
    mov esi, [esp + 12]
    mov ebx, [esp + 16]
    mov ecx, [esp + 20]
    mov eax, [esp + 24]
    mov edx, [esp + 28]
    lock cmpxchg8b [esi]
    pop esi
    pop ebx
    ret 20

// What the compilers of 32-bit programs call for arithmetic of 64 bits. The numbers are on the stack, lower halves first, and
// each function takes its own away. Results are in edx:eax.
.globl _allmul
.p2align 4
_allmul:
    mov ecx, [esp + 4]
    imul ecx, [esp + 16]
    mov eax, [esp + 8]
    imul eax, [esp + 12]
    add ecx, eax
    mov eax, [esp + 4]
    mul dword ptr [esp + 12]
    add edx, ecx
    ret 16

// Divides edi:esi by ecx:ebx, neither with a sign: the quotient in edx:eax and the rest in edi:esi. ecx and ebp are lost.
.macro divide
    test ecx, ecx
    jnz 11f
    mov eax, edi
    xor edx, edx
    div ebx
    mov ebp, eax
    mov eax, esi
    div ebx
    mov esi, edx
    xor edi, edi
    mov edx, ebp
    jmp 13f
    // The quotient has 32 bits. Both numbers without as many lower bits as make the divisor one of 32 give it, or 1 more.
11: push ecx
    push esi
    bsr ecx, ecx
    mov esi, [esp + 4]
    mov ebp, ebx
    shrd ebp, esi, cl
    shr esi, cl
    shrd ebp, esi, 1
    mov eax, [esp]
    mov edx, edi
    shrd eax, edx, cl
    shr edx, cl
    shrd eax, edx, 1
    shr edx, 1
    div ebp
    mov ebp, eax
    mul dword ptr [esp + 4]
    mov esi, eax
    mov ecx, edx
    mov eax, ebp
    mul ebx
    add edx, esi
    adc ecx, 0
    pop esi
    sub esi, eax
    sbb edi, edx
    mov eax, 0
    sbb eax, ecx
    pop ecx
    jnc 12f
    dec ebp
    add esi, ebx
    adc edi, ecx
12: mov eax, ebp
    xor edx, edx
13:
.endm
.macro numbers
    push ebx
    push esi
    push edi
    push ebp
    mov esi, [esp + 20]
    mov edi, [esp + 24]
    mov ebx, [esp + 28]
    mov ecx, [esp + 32]
.endm
.macro positive
    test edi, edi
    jns 21f
    neg esi
    adc edi, 0
    neg edi
21: test ecx, ecx
    jns 22f
    neg ebx
    adc ecx, 0
    neg ecx
22:
.endm
.macro signed_quotient
    mov ecx, [esp + 24]
    xor ecx, [esp + 32]
    jns 31f
    neg eax
    adc edx, 0
    neg edx
31:
.endm
.macro signed_rest
    cmp dword ptr [esp + 24], 0
    jge 32f
    neg esi
    adc edi, 0
    neg edi
32:
.endm
.macro finish
    pop ebp
    pop edi
    pop esi
    pop ebx
    ret 16
.endm
// The rest in ebx:ecx.
.macro finish_both
    mov ecx, esi
    mov ebx, edi
    pop ebp
    pop edi
    pop esi
    add esp, 4
    ret 16
.endm
.globl _aulldiv
.p2align 4
_aulldiv:
    numbers
    divide
    finish
.globl _aullrem
.p2align 4
_aullrem:
    numbers
    divide
    mov eax, esi
    mov edx, edi
    finish
.globl _aulldvrm
.p2align 4
_aulldvrm:
    numbers
    divide
    finish_both
.globl _alldiv
.p2align 4
_alldiv:
    numbers
    positive
    divide
    signed_quotient
    finish
.globl _allrem
.p2align 4
_allrem:
    numbers
    positive
    divide
    signed_rest
    mov eax, esi
    mov edx, edi
    finish
.globl _alldvrm
.p2align 4
_alldvrm:
    numbers
    positive
    divide
    signed_quotient
    signed_rest
    finish_both

// edx:eax by cl bits.
.globl _allshl
.p2align 4
_allshl:
    cmp cl, 32
    jae 1f
    shld edx, eax, cl
    shl eax, cl
    ret
1:  cmp cl, 64
    jae 2f
    mov edx, eax
    shl edx, cl
    xor eax, eax
    ret
2:  xor eax, eax
    xor edx, edx
    ret
.globl _aullshr
.p2align 4
_aullshr:
    cmp cl, 32
    jae 1f
    shrd eax, edx, cl
    shr edx, cl
    ret
1:  cmp cl, 64
    jae 2f
    mov eax, edx
    shr eax, cl
    xor edx, edx
    ret
2:  xor eax, eax
    xor edx, edx
    ret
.globl _allshr
.p2align 4
_allshr:
    cmp cl, 32
    jae 1f
    shrd eax, edx, cl
    sar edx, cl
    ret
1:  cmp cl, 64
    jae 2f
    mov eax, edx
    sar eax, cl
    sar edx, 31
    ret
2:  sar edx, 31
    mov eax, edx
    ret

// st(0) without its fraction, as a whole number of 64 bits in edx:eax.
.macro whole name
.globl \name
.p2align 4
\name:
    sub esp, 12
    fnstcw [esp + 8]
    mov ax, [esp + 8]
    or ah, 12
    mov [esp + 10], ax
    fldcw [esp + 10]
    fistp qword ptr [esp]
    fldcw [esp + 8]
    pop eax
    pop edx
    add esp, 4
    ret
.endm
whole _ftol
whole _ftol2
whole _ftol2_sse

// The start of a function with C++ objects to destroy: eax is its handler. Below the old ebp go the state, -1 at first, the
// handler and the link to the handler before it, and ebp stands at the old one.
.globl _EH_prolog
.p2align 4
_EH_prolog:
    xchg ebp, [esp]
    push -1
    push eax
    push dword ptr fs:[0]
    mov fs:[0], esp
    mov eax, ebp
    lea ebp, [esp + 12]
    jmp eax

// What the program does by itself of functions that it calls all the time, see the same in guest.s. The arguments are on the
// stack, and a function takes them off it. The runtime's TEB, which has the last error, is 0x2000 below the program's own.

.macro QUICK name
.globl "\name\()@quick"
"\name\()@quick":
.endm

// A thread begins here with its function in eax and the argument in ebx, which a call takes from the stack.
QUICK RtlUserThreadStart
    push ebx
    push eax
    push 0

QUICK GetCurrentThreadId
    mov eax, fs:[0x24]
    ret
QUICK GetCurrentProcessId
    mov eax, fs:[0x20]
    ret
QUICK GetCurrentProcess
    mov eax, -1
    ret
QUICK GetCurrentThread
    mov eax, -2
    ret
QUICK GetProcessHeap
    mov eax, fs:[0x30]
    mov eax, [eax + 0x18]
    ret
QUICK RtlGetCurrentPeb
    mov eax, fs:[0x30]
    ret

// The last error of a 32-bit thread is its own TEB's: the runtime carries it over at each call, a bridge writes it there.
.irp name, GetLastError, RtlGetLastWin32Error
QUICK \name
    mov eax, fs:[0x34]
    ret
.endr
.irp name, SetLastError, RtlSetLastWin32Error
QUICK \name
    mov eax, [esp + 4]
    mov fs:[0x34], eax
    ret 4
.endr

// The slots from 64 on are a block of the thread's, once it wrote to one.
.macro HIGHSLOT
    cmp edx, 1088
    jae 9f
    mov ecx, fs:[0xF94]
    test ecx, ecx
    jz 9f
.endm
QUICK TlsGetValue
    mov edx, [esp + 4]
    cmp edx, 64
    jae 1f
    mov dword ptr fs:[0x34], 0
    mov eax, fs:[edx * 4 + 0xE10]
    ret 4
1:  HIGHSLOT
    mov dword ptr fs:[0x34], 0
    mov eax, [ecx + edx * 4 - 256]
    ret 4
9:
QUICK TlsGetValue2
    mov edx, [esp + 4]
    cmp edx, 64
    jae 1f
    mov eax, fs:[edx * 4 + 0xE10]
    ret 4
1:  HIGHSLOT
    mov eax, [ecx + edx * 4 - 256]
    ret 4
9:
QUICK TlsSetValue
    mov edx, [esp + 4]
    cmp edx, 64
    jae 1f
    mov eax, [esp + 8]
    mov fs:[edx * 4 + 0xE10], eax
    mov eax, 1
    ret 8
1:  HIGHSLOT
    mov eax, [esp + 8]
    mov [ecx + edx * 4 - 256], eax
    mov eax, 1
    ret 8
9:

// edx:eax = units of 100 ns: the upper half of the counter times the scale, both of 64 bits. Four registers are on the stack
// afterwards.
.macro CLOCK
    mov eax, fs:[0x30]
    cmp dword ptr [eax + 0xF04], 0
    je 9f
    push ebx
    push esi
    push edi
    push ebp
    lea ebx, [eax + 0xF00]
    rdtsc
    mov esi, eax
    mov edi, edx
    mul dword ptr [ebx]
    mov ecx, edx
    mov eax, edi
    mul dword ptr [ebx]
    xor ebp, ebp
    add ecx, eax
    adc ebp, edx
    mov eax, esi
    mul dword ptr [ebx + 4]
    add ecx, eax
    adc ebp, edx
    mov ecx, 0
    adc ecx, 0
    mov eax, edi
    mul dword ptr [ebx + 4]
    add eax, ebp
    adc edx, ecx
.endm
.macro CLOCK_END
    pop ebp
    pop edi
    pop esi
    pop ebx
.endm
// Both precise clocks must round the same counter to 100 ns.
.irp name, QueryPerformanceCounter, QueryInterruptTimePrecise
QUICK \name
    CLOCK
    mov ecx, [esp + 20]
    mov [ecx], eax
    mov [ecx + 4], edx
    CLOCK_END
    .ifc \name, QueryPerformanceCounter
    mov eax, 1
    .endif
    ret 4
9:
.endr
QUICK QueryPerformanceFrequency
    mov ecx, [esp + 4]
    mov dword ptr [ecx], 10000000
    mov dword ptr [ecx + 4], 0
    mov eax, 1
    ret 4
.irp name, GetTickCount, GetTickCount64
QUICK \name
    CLOCK
    mov esi, eax
    mov eax, edx
    xor edx, edx
    mov ebx, 10000
    div ebx
    mov ecx, eax
    mov eax, esi
    div ebx
    mov edx, ecx
    CLOCK_END
    ret
9:
.endr

// Small blocks of a heap from and to the thread's own stock, as in guest.s. The high halves of a header are 0, or have the class of
// one in a stock and all but it. The stock's place counts from the runtime's TEB.
.macro CLASS
    add eax, 15
    shr eax, 4
    sub eax, 1
    adc eax, 0
.endm
QUICK RtlAllocateHeap
    test dword ptr [esp + 8], 0xFFFFFFF2
    jnz 9f
    cmp dword ptr [esp + 12], 1024
    ja 9f
    mov ecx, [esp + 4]
    mov edx, [ecx + 0xF08]
    test edx, edx
    jz 9f
    push ebx
    push esi
    push edi
    mov eax, fs:[0x18]
    lea edx, [edx + eax - 0x2000]
    cmp [edx], ecx
    jne 8f
    mov eax, [esp + 24]
    CLASS
    mov esi, [edx + eax * 8 + 8]
    test esi, esi
    jz 8f
    mov edi, [ecx + 0xF00]
    xor edi, esi
    mov ebx, [esi - 16]
    xor ebx, edi
    not ebx
    cmp [esi - 8], ebx
    jne 8f
    mov ebx, eax
    shl ebx, 24
    cmp [esi - 12], ebx
    jne 8f
    not ebx
    cmp [esi - 4], ebx
    jne 8f
    mov ebx, [esi - 16]
    mov [edx + eax * 8 + 8], ebx
    sub byte ptr [edx + eax + 520], 1
    mov ebx, [esp + 24]
    mov [esi - 16], ebx
    mov dword ptr [esi - 12], 0
    lea ebx, [ebx + ebx + 1]
    xor ebx, edi
    mov [esi - 8], ebx
    mov dword ptr [esi - 4], 0
    test byte ptr [esp + 20], 8
    jz 2f
    mov ecx, [esp + 24]
    add ecx, 15
    and ecx, -16
    jz 2f
    xor eax, eax
1:  mov [esi + ecx - 16], eax
    mov [esi + ecx - 12], eax
    mov [esi + ecx - 8], eax
    mov [esi + ecx - 4], eax
    sub ecx, 16
    jnz 1b
2:  mov eax, esi
    pop edi
    pop esi
    pop ebx
    ret 12
8:  pop edi
    pop esi
    pop ebx
9:
QUICK RtlFreeHeap
    mov eax, [esp + 12]
    test eax, eax
    jz 1f
    test al, 15
    jnz 9f
    mov ecx, [esp + 4]
    mov edx, [ecx + 0xF08]
    test edx, edx
    jz 9f
    push ebx
    push esi
    push edi
    mov esi, eax
    mov eax, fs:[0x18]
    lea edx, [edx + eax - 0x2000]
    cmp [edx], ecx
    jne 8f
    mov ebx, [esi - 16]
    cmp ebx, 1024
    ja 8f
    mov eax, [esi - 12]
    or eax, [esi - 4]
    jnz 8f
    mov edi, [ecx + 0xF00]
    xor edi, esi
    lea ecx, [ebx + ebx + 1]
    xor ecx, edi
    cmp [esi - 8], ecx
    jne 8f
    mov eax, ebx
    CLASS
    cmp byte ptr [edx + eax + 520], 32
    jae 8f
    add byte ptr [edx + eax + 520], 1
    mov ebx, [edx + eax * 8 + 8]
    mov [edx + eax * 8 + 8], esi
    mov [esi - 16], ebx
    xor ebx, edi
    not ebx
    mov [esi - 8], ebx
    shl eax, 24
    mov [esi - 12], eax
    not eax
    mov [esi - 4], eax
    pop edi
    pop esi
    pop ebx
1:  mov eax, 1
    ret 12
8:  pop edi
    pop esi
    pop ebx
9:

QUICK RtlEnterCriticalSection
    mov ecx, [esp + 4]
    mov edx, fs:[0x24]
    cmp [ecx + 12], edx
    jne 1f
    add dword ptr [ecx + 8], 1
    xor eax, eax
    ret 4
1:  push ebx
    push esi
    mov esi, 200
2:  mov eax, -1
    mov ebx, -2
    lock cmpxchg [ecx + 4], ebx
    jne 3f
    pop esi
    pop ebx
    mov [ecx + 12], edx
    mov dword ptr [ecx + 8], 1
    xor eax, eax
    ret 4
3:  pause
    sub esi, 1
    jz 4f
    cmp dword ptr [ecx + 4], -1
    je 2b
    jmp 3b
4:  pop esi
    pop ebx
QUICK RtlTryEnterCriticalSection
    mov ecx, [esp + 4]
    mov edx, fs:[0x24]
    cmp [ecx + 12], edx
    jne 1f
    add dword ptr [ecx + 8], 1
    mov eax, 1
    ret 4
1:  push ebx
    mov eax, -1
    mov ebx, -2
    lock cmpxchg [ecx + 4], ebx
    pop ebx
    jne 9f
    mov [ecx + 12], edx
    mov dword ptr [ecx + 8], 1
    mov eax, 1
    ret 4
9:
QUICK RtlLeaveCriticalSection
    mov ecx, [esp + 4]
    mov edx, fs:[0x24]
    cmp [ecx + 12], edx
    jne 9f
    mov eax, [ecx + 8]
    sub eax, 1
    jnz 4f
    mov [ecx + 8], eax
    mov [ecx + 12], eax
    push ebx
    mov eax, [ecx + 4]
1:  cmp eax, -2
    je 2f
    test al, 2
    jnz 3f
2:  lea ebx, [eax + 1]
    lock cmpxchg [ecx + 4], ebx
    jne 1b
    pop ebx
    xor eax, eax
    ret 4
4:  mov [ecx + 8], eax
    xor eax, eax
    ret 4
3:  pop ebx
    mov [ecx + 12], edx
    mov dword ptr [ecx + 8], 1
9:

QUICK RtlAcquireSRWLockExclusive
    mov ecx, [esp + 4]
    push esi
    mov esi, 200
    mov edx, 1
1:  xor eax, eax
    lock cmpxchg [ecx], edx
    jne 2f
    pop esi
    ret 4
2:  pause
    sub esi, 1
    jz 3f
    cmp dword ptr [ecx], 0
    je 1b
    jmp 2b
3:  pop esi
QUICK RtlTryAcquireSRWLockExclusive
    mov ecx, [esp + 4]
    xor eax, eax
    mov edx, 1
    lock cmpxchg [ecx], edx
    sete al
    movzx eax, al
    ret 4
QUICK RtlReleaseSRWLockExclusive
    mov ecx, [esp + 4]
    mov eax, 1
    xor edx, edx
    lock cmpxchg [ecx], edx
    jne 9f
    ret 4
9:
.irp name, RtlAcquireSRWLockShared, RtlTryAcquireSRWLockShared
QUICK \name
    mov ecx, [esp + 4]
    mov eax, [ecx]
1:  test eax, eax
    jz 2f
    cmp eax, 16
    jb 9f
    test al, 2
    jnz 9f
2:  lea edx, [eax + 16]
    or edx, 1
    lock cmpxchg [ecx], edx
    jne 1b
    mov eax, 1
    ret 4
9:
.endr
QUICK RtlReleaseSRWLockShared
    mov ecx, [esp + 4]
    mov eax, [ecx]
1:  test al, 2
    jnz 9f
    cmp eax, 17
    jb 9f
    lea edx, [eax - 16]
    jne 2f
    xor edx, edx
2:  lock cmpxchg [ecx], edx
    jne 1b
    ret 4
9:

.irp name, RtlWakeConditionVariable, RtlWakeAllConditionVariable
QUICK \name
    mov ecx, [esp + 4]
    cmp dword ptr [ecx], 0
    jne 9f
    ret 4
9:
.endr
.irp name, WakeByAddressSingle, WakeByAddressAll, RtlWakeAddressSingle, RtlWakeAddressAll
QUICK \name
    mfence
    mov eax, fs:[0x30]
    cmp dword ptr [eax + 0xF08], 0
    jne 9f
    ret 4
9:
.endr

.irp name, InitOnceExecuteOnce, RtlRunOnceExecuteOnce
QUICK \name
    mov ecx, [esp + 4]
    mov eax, [ecx]
    mov edx, eax
    and edx, 3
    cmp edx, 2
    jne 9f
    mov ecx, [esp + 16]
    test ecx, ecx
    jz 1f
    and eax, -4
    mov [ecx], eax
1:
    .ifc \name, InitOnceExecuteOnce
    mov eax, 1
    .else
    xor eax, eax
    .endif
    ret 16
9:
.endr

// Text, memory and numbers, as in guest.s.
QUICK strlen
    mov edx, [esp + 4]
    mov ecx, edx
    and edx, -16
    pxor xmm0, xmm0
    movdqa xmm1, [edx]
    pcmpeqb xmm1, xmm0
    pmovmskb eax, xmm1
    and ecx, 15
    shr eax, cl
    test eax, eax
    jz 1f
    bsf eax, eax
    ret
1:  add edx, 16
    movdqa xmm1, [edx]
    pcmpeqb xmm1, xmm0
    pmovmskb eax, xmm1
    test eax, eax
    jz 1b
    bsf eax, eax
    add eax, edx
    sub eax, [esp + 4]
    ret
QUICK wcslen
    mov edx, [esp + 4]
    test dl, 1
    jnz 9f
    mov ecx, edx
    and edx, -16
    pxor xmm0, xmm0
    movdqa xmm1, [edx]
    pcmpeqw xmm1, xmm0
    pmovmskb eax, xmm1
    and ecx, 15
    shr eax, cl
    test eax, eax
    jz 1f
    bsf eax, eax
    shr eax, 1
    ret
1:  add edx, 16
    movdqa xmm1, [edx]
    pcmpeqw xmm1, xmm0
    pmovmskb eax, xmm1
    test eax, eax
    jz 1b
    bsf eax, eax
    add eax, edx
    sub eax, [esp + 4]
    shr eax, 1
    ret
9:
.irp name, strcmp, wcscmp
QUICK \name
    push esi
    mov ecx, [esp + 8]
    mov edx, [esp + 12]
    .ifc \name, strcmp
1:  movzx eax, byte ptr [ecx]
    movzx esi, byte ptr [edx]
    inc ecx
    inc edx
    .else
1:  movzx eax, word ptr [ecx]
    movzx esi, word ptr [edx]
    add ecx, 2
    add edx, 2
    .endif
    cmp eax, esi
    jne 2f
    test eax, eax
    jnz 1b
    pop esi
    ret
2:  sbb eax, eax
    or eax, 1
    pop esi
    ret
.endr
.irp name, memcpy, memmove
QUICK \name
    mov edx, [esp + 12]
    cmp edx, 512
    ja 9f
    mov eax, [esp + 4]
    mov ecx, [esp + 8]
    cmp edx, 16
    jb 2f
    sub eax, ecx
    cmp eax, edx
    jb 9f
    mov eax, [esp + 4]
    movdqu xmm1, [ecx + edx - 16]
    lea edx, [eax + edx - 16]
1:  movdqu xmm0, [ecx]
    movdqu [eax], xmm0
    add ecx, 16
    add eax, 16
    cmp eax, edx
    jb 1b
    movdqu [edx], xmm1
    mov eax, [esp + 4]
    ret
2:  cmp edx, 8
    jb 3f
    movq xmm0, qword ptr [ecx]
    movq xmm1, qword ptr [ecx + edx - 8]
    movq qword ptr [eax], xmm0
    movq qword ptr [eax + edx - 8], xmm1
    ret
3:  cmp edx, 4
    jb 4f
    movd xmm0, dword ptr [ecx]
    movd xmm1, dword ptr [ecx + edx - 4]
    movd dword ptr [eax], xmm0
    movd dword ptr [eax + edx - 4], xmm1
    ret
4:  test edx, edx
    jnz 9f
    ret
9:
.endr
QUICK _finite
    mov eax, [esp + 8]
    and eax, 0x7FF00000
    cmp eax, 0x7FF00000
    sbb eax, eax
    neg eax
    ret
QUICK _isnan
    mov eax, [esp + 8]
    and eax, 0x7FFFFFFF
    xor ecx, ecx
    cmp ecx, [esp + 4]
    adc eax, 0
    cmp eax, 0x7FF00001
    sbb eax, eax
    inc eax
    ret
