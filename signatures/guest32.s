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

// The ports of the machine: number, and what to write.
.globl _inp
.p2align 4
_inp:
    mov edx, [esp + 4]
    xor eax, eax
    in al, dx
    ret
.globl _inpw
.p2align 4
_inpw:
    mov edx, [esp + 4]
    xor eax, eax
    in ax, dx
    ret
.globl _inpd
.p2align 4
_inpd:
    mov edx, [esp + 4]
    in eax, dx
    ret
.globl _outp
.p2align 4
_outp:
    mov edx, [esp + 4]
    mov eax, [esp + 8]
    out dx, al
    ret
.globl _outpw
.p2align 4
_outpw:
    mov edx, [esp + 4]
    mov eax, [esp + 8]
    out dx, ax
    ret
.globl _outpd
.p2align 4
_outpd:
    mov edx, [esp + 4]
    mov eax, [esp + 8]
    out dx, eax
    ret

// The instructions that the first Pentiums did wrongly, which every processor since does right.
.macro sound name, what:vararg
.globl \name
.p2align 4
\name:
    \what
    ret
.endm
sound _safe_fdiv, fdivp st(1), st
sound _safe_fdivr, fdivrp st(1), st
sound _safe_fprem, fprem
sound _safe_fprem1, fprem1
sound _adj_fprem, fprem
sound _adj_fprem1, fprem1
sound _adj_fpatan, fpatan
sound _adj_fptan, fptan
// Never called, as _adjust_fdiv is 0: how they get their numbers is known to the compiler alone.
.irp name, _adj_fdiv_m16i, _adj_fdiv_m32, _adj_fdiv_m32i, _adj_fdiv_m64, _adj_fdiv_r, _adj_fdivr_m16i, _adj_fdivr_m32, _adj_fdivr_m32i, _adj_fdivr_m64
.globl \name
.p2align 4
\name:
    ud2
.endr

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

// Events, semaphores and mutexes that no thread waits for, as in guest.s. edi = the word's place, esi = the generation, to 8 if the
// handle has none or its kind isn't between \least and \most, with the three registers on the stack. The word is read in one piece.
.macro CELL least, most
    push ebx
    push esi
    push edi
    mov eax, fs:[0x30]
    mov ecx, [esp + 16]
    sub ecx, 4
    cmp ecx, [eax + 0xF10]
    jae 8f
    test cl, 3
    jnz 8f
    mov edi, [eax + 0xF08]
    movq xmm0, [edi + ecx * 2]
    movd eax, xmm0
    psrlq xmm0, 32
    movd esi, xmm0
    mov ecx, eax
    and ecx, 127
    cmp ecx, \least
    jb 8f
    cmp ecx, \most
    ja 8f
    and eax, -128
    add edi, eax
.endm
.macro HALVES
    movq xmm0, [edi]
    movd eax, xmm0
    psrlq xmm0, 32
    movd edx, xmm0
.endm
.macro CELL_END
    pop edi
    pop esi
    pop ebx
.endm
.irp name, SetEvent, ResetEvent
QUICK \name
    CELL 1, 2
1:  HALVES
    cmp edx, esi
    jne 8f
    mov ecx, edx
    mov ebx, eax
    .ifc \name, SetEvent
    or ebx, 1
    .else
    and ebx, -2
    .endif
    lock cmpxchg8b [edi]
    jne 1b
    CELL_END
    mov eax, 1
    ret 4
8:  CELL_END
9:
.endr
QUICK ReleaseSemaphore
    cmp dword ptr [esp + 12], 0
    jne 9f
    cmp dword ptr [esp + 8], 0
    jle 9f
    CELL 3, 3
1:  HALVES
    cmp edx, esi
    jne 8f
    mov ecx, edx
    mov ebx, eax
    add ebx, [esp + 20]
    cmp ebx, [edi + 8]
    ja 8f
    lock cmpxchg8b [edi]
    jne 1b
    CELL_END
    mov eax, 1
    ret 12
8:  CELL_END
9:
QUICK WaitForSingleObject
    CELL 1, 4
    cmp ecx, 4
    je 5f
    cmp ecx, 1
    je 3f
1:  HALVES
    cmp edx, esi
    jne 8f
    xor ecx, ecx
    test eax, eax
    jz 3f
    mov ecx, edx
    lea ebx, [eax - 1]
    lock cmpxchg8b [edi]
    jne 1b
2:  CELL_END
    xor eax, eax
    ret 8
// ecx is 1 only for an event that stays set.
3:  mov ebx, ecx
    mfence
    HALVES
    cmp edx, esi
    jne 8f
    test eax, eax
    jz 4f
    cmp ebx, 1
    je 2b
    jmp 1b
4:  cmp dword ptr [esp + 20], 0
    jne 8f
    CELL_END
    mov eax, 0x102
    ret 8

5:  HALVES
    test eax, eax
    jnz 6f
    cmp edx, esi
    jne 8f
    mov ecx, edx
    mov ebx, fs:[0x24]
    lock cmpxchg8b [edi]
    jne 5b
    jmp 2b
6:  mov ecx, edx
    and ecx, 0xC03FFFFF
    cmp ecx, esi
    jne 8f
    cmp eax, fs:[0x24]
    jne 7f
    lea ecx, [edx + 0x400000]
    test ecx, 0x40000000
    jnz 8f
    mov ebx, eax
    lock cmpxchg8b [edi]
    jne 5b
    jmp 2b
7:  cmp dword ptr [esp + 20], 0
    jne 8f
    mov ebx, eax
    mov ecx, edx
    mfence
    HALVES
    cmp eax, ebx
    jne 5b
    cmp edx, ecx
    jne 5b
    CELL_END
    mov eax, 0x102
    ret 8
8:  CELL_END
9:
QUICK ReleaseMutex
    CELL 4, 4
1:  HALVES
    cmp eax, fs:[0x24]
    jne 8f
    xor ebx, ebx
    mov ecx, edx
    cmp edx, esi
    je 2f
    and ecx, 0xC03FFFFF
    cmp ecx, esi
    jne 8f
    lea ecx, [edx - 0x400000]
    mov ebx, eax
2:  lock cmpxchg8b [edi]
    jne 1b
    CELL_END
    mov eax, 1
    ret 4
8:  CELL_END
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
2:  mov eax, [ecx + 4]
    test al, 1
    jz 3f
    lea ebx, [eax - 1]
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
    jnz 2b
    pop esi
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
    mov eax, [ecx + 4]
2:  test al, 1
    jz 8f
    lea ebx, [eax - 1]
    lock cmpxchg [ecx + 4], ebx
    jne 2b
    pop ebx
    mov [ecx + 12], edx
    mov dword ptr [ecx + 8], 1
    mov eax, 1
    ret 4
8:  pop ebx
9:
QUICK RtlLeaveCriticalSection
    mov ecx, [esp + 4]
    mov edx, fs:[0x24]
    // Whichever thread calls, as sync.rt has it. One that nobody has is the runtime's.
    mov eax, [ecx + 8]
    sub eax, 1
    js 9f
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
    mov eax, [esp + 4]
    mov edx, eax
    shr eax, 2
    shr edx, 12
    xor eax, edx
    and eax, 1023
    mov edx, fs:[0x30]
    cmp dword ptr [edx + eax * 4 + 0x1000], 0
    jne 9f
    ret 4
9:
.endr

// What a program reads all the time, see the same in guest.s and `runtime/src/reads.rt`: in the PEB at the same places, in the TEB from
// 0x1800 on, which counts from the TEB's own address, as fs may reach less far.
.irp name, FlsGetValue, FlsGetValue2
QUICK \name
    mov edx, [esp + 4]
    lea eax, [edx - 1]
    cmp eax, 4079
    jae 9f
    mov ecx, fs:[0x18]
    mov ecx, [ecx + 0x1800]
    test ecx, ecx
    jz 9f
    .ifc \name, FlsGetValue
    mov dword ptr fs:[0x34], 0
    .endif
    mov eax, [ecx + edx * 8]
    ret 4
9:
.endr
QUICK FlsSetValue
    mov edx, [esp + 4]
    lea eax, [edx - 1]
    cmp eax, 4079
    jae 9f
    mov ecx, fs:[0x18]
    mov ecx, [ecx + 0x1800]
    test ecx, ecx
    jz 9f
    cmp dword ptr [ecx + edx * 8], 0
    je 9f
    // Each value has 64 bits, and the upper ones of what was there may be set.
    mov eax, [esp + 8]
    mov [ecx + edx * 8], eax
    mov dword ptr [ecx + edx * 8 + 4], 0
    mov eax, 1
    ret 8
9:
QUICK _errno
    mov eax, fs:[0x18]
    mov eax, [eax + 0x1810]
    test eax, eax
    jz 9f
    ret
9:
QUICK IsDebuggerPresent
    mov ecx, fs:[0x30]
    xor eax, eax
    cmp byte ptr [ecx + 2], 0
    setne al
    ret
QUICK GetACP
    mov eax, 1252
    ret
QUICK GetOEMCP
    mov eax, 437
    ret
.irp name, GetModuleHandleW, GetModuleHandleA
QUICK \name
    cmp dword ptr [esp + 4], 0
    jne 9f
    mov eax, fs:[0x30]
    mov eax, [eax + 8]
    test eax, eax
    jz 9f
    ret 4
9:
.endr
QUICK GetActiveProcessorCount
    movzx eax, word ptr [esp + 4]
    test eax, eax
    jz 1f
    cmp eax, 0xFFFF
    jne 9f
1:  mov eax, fs:[0x30]
    mov eax, [eax + 0x64]
    ret 4
9:
QUICK IsProcessorFeaturePresent
    mov ecx, [esp + 4]
    cmp ecx, 64
    jae 9f
    mov edx, fs:[0x30]
    cmp dword ptr [edx + 0xF48], 0
    je 9f
    mov eax, ecx
    shr eax, 5
    mov eax, [edx + eax * 4 + 0xF48]
    shr eax, cl
    and eax, 1
    ret 4
9:
QUICK RtlEncodePointer
    mov ecx, fs:[0x30]
    cmp dword ptr [ecx + 0xF44], 0
    je 9f
    mov ecx, [ecx + 0xF40]
    mov eax, [esp + 4]
    xor eax, ecx
    ror eax, cl
    ret 4
9:
QUICK RtlDecodePointer
    mov ecx, fs:[0x30]
    cmp dword ptr [ecx + 0xF44], 0
    je 9f
    mov ecx, [ecx + 0xF40]
    mov eax, [esp + 4]
    rol eax, cl
    xor eax, ecx
    ret 4
9:
.irp name, GetSystemTimeAsFileTime, GetSystemTimePreciseAsFileTime
QUICK \name
    CLOCK
    mov ecx, fs:[0x30]
    mov esi, [ecx + 0xF20]
    test esi, 1
    jnz 8f
    mov edi, eax
    mov ebp, edx
    sub edi, [ecx + 0xF38]
    sbb ebp, [ecx + 0xF3C]
    jae 8f
    add eax, [ecx + 0xF28]
    adc edx, [ecx + 0xF2C]
    mov edi, [ecx + 0xF30]
    mov ebp, [ecx + 0xF34]
    cmp [ecx + 0xF20], esi
    jne 8f
    mov ebx, edx
    cmp eax, edi
    sbb ebx, ebp
    jae 1f
    mov eax, edi
    mov edx, ebp
1:  mov ecx, [esp + 20]
    mov [ecx], eax
    mov [ecx + 4], edx
    CLOCK_END
    ret 4
8:  CLOCK_END
9:
.endr
.irp name, WaitOnAddress, RtlWaitOnAddress
QUICK \name
    mfence
    cmp dword ptr [esp + 12], 4
    jne 9f
    mov ecx, [esp + 4]
    mov edx, [esp + 8]
    mov eax, [ecx]
    cmp eax, [edx]
    je 9f
    .ifc \name, WaitOnAddress
    mov eax, 1
    .else
    xor eax, eax
    .endif
    ret 16
9:
.endr

// GetEnvironmentVariable, as in guest.s. esi: the entry, ebx: the name, ebp: its first letter; edi, edx: the 32 bytes that were looked
// at last and a bit for each zero in them that is still ahead.
.macro ZEROS
    movdqa xmm1, [edi]
    movdqa xmm2, [edi + 16]
    pcmpeqw xmm1, xmm0
    pcmpeqw xmm2, xmm0
    packsswb xmm1, xmm2
    pmovmskb edx, xmm1
.endm
.macro NEXT_ZERO
1:  test edx, edx
    jnz 2f
    add edi, 32
    ZEROS
    jmp 1b
2:  bsf eax, edx
.endm
.macro VARIABLE_POP
    pop ebp
    pop edi
    pop esi
    pop ebx
.endm
.macro VARIABLE size, unit
    mov ecx, [esp + 4]
    cmp ecx, 0x10000
    jb 9f
    mov eax, fs:[0x30]
    cmp dword ptr [eax + 0xF18], 0
    je 9f
    movzx edx, \size ptr [ecx]
    dec edx
    cmp edx, 127
    jae 9f
    inc edx
    cmp edx, 61
    je 9f
    push ebx
    push esi
    push edi
    push ebp
    mov ebx, ecx
    mov ebp, edx
    or ebp, 32
    mov ecx, [eax + 0x10]
    mov edx, fs:[0x18]
3:  mov esi, [ecx + 0x48]
    mov eax, esi
    xchg [edx + 0x1808], eax
    cmp [ecx + 0x48], esi
    jne 3b
    test esi, esi
    jz 8f
    test esi, 1
    jnz 8f
    pxor xmm0, xmm0
    mov edi, esi
    and edi, -32
    ZEROS
    mov ecx, esi
    and ecx, 31
    shr ecx, 1
    shr edx, cl
    shl edx, cl
4:  movzx eax, word ptr [esi]
    test eax, eax
    jz 7f
    cmp eax, 127
    ja 8f
    or eax, 32
    cmp eax, ebp
    je 6f
5:  NEXT_ZERO
    lea esi, [edi + eax * 2 + 2]
    lea eax, [edx - 1]
    and edx, eax
    jmp 4b

6:  xor ecx, ecx
1:  movzx eax, \size ptr [ebx + ecx * \unit]
    movzx ebp, word ptr [esi + ecx * 2]
    test eax, eax
    jz 3f
    cmp eax, 61
    je 8f
    cmp eax, 127
    ja 8f
    cmp eax, ebp
    jne 2f
    inc ecx
    jmp 1b
2:  cmp ebp, 127
    ja 8f
    xor eax, ebp
    cmp eax, 32
    jne 4f
    or ebp, 32
    sub ebp, 97
    cmp ebp, 26
    jae 4f
    inc ecx
    jmp 1b
3:  cmp ebp, 61
    je 3f
    test ebp, ebp
    jz 8f
4:  movzx ebp, \size ptr [ebx]
    or ebp, 32
    jmp 5b
3:  lea esi, [esi + ecx * 2 + 2]
    NEXT_ZERO
    lea ecx, [edi + eax * 2]
    sub ecx, esi
    jb 8f
    shr ecx, 1
    mov edi, [esp + 24]
.endm
.macro VARIABLE_END
4:  mov ecx, fs:[0x18]
    mov dword ptr fs:[0x34], 0
    mov dword ptr [ecx + 0x1808], 0
    VARIABLE_POP
    ret 12
7:  mov ecx, fs:[0x18]
    mov dword ptr fs:[0x34], 203
    xor eax, eax
    mov [ecx + 0x1808], eax
    VARIABLE_POP
    ret 12
8:  mov ecx, fs:[0x18]
    mov dword ptr [ecx + 0x1808], 0
    VARIABLE_POP
9:
.endm
QUICK GetEnvironmentVariableW
    VARIABLE word, 2
    test edi, edi
    jz 5f
    cmp [esp + 28], ecx
    jbe 5f
    xor edx, edx
2:  cmp edx, ecx
    je 3f
    movzx eax, word ptr [esi + edx * 2]
    mov [edi + edx * 2], ax
    inc edx
    jmp 2b
3:  mov word ptr [edi + ecx * 2], 0
    mov eax, ecx
    jmp 4f
5:  lea eax, [ecx + 1]
    VARIABLE_END
QUICK GetEnvironmentVariableA
    VARIABLE byte, 1
    test edi, edi
    jz 5f
    cmp [esp + 28], ecx
    jbe 5f
    xor edx, edx
2:  cmp edx, ecx
    je 3f
    movzx eax, word ptr [esi + edx * 2]
    cmp eax, 127
    ja 8f
    mov [edi + edx], al
    inc edx
    jmp 2b
3:  mov byte ptr [edi + ecx], 0
    mov eax, ecx
    jmp 4f
5:  xor edx, edx
1:  cmp edx, ecx
    je 3f
    cmp word ptr [esi + edx * 2], 127
    ja 8f
    inc edx
    jmp 1b
3:  lea eax, [ecx + 1]
    VARIABLE_END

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
// The functions for memory, see the same in guest.s. `args` is what a function takes off the stack.
.macro COPY args
    mov eax, [esp + 4]
    mov ecx, [esp + 8]
    mov edx, [esp + 12]
    cmp edx, 16
    jb 2f
    sub eax, ecx
    cmp eax, edx
    mov eax, [esp + 4]
    jb 7f
    movdqu xmm1, [ecx + edx - 16]
    lea edx, [eax + edx - 16]
    // Another 64 as long as there are more than 16 behind them.
    sub edx, eax
    cmp edx, 64
    lea edx, [edx + eax]
    jbe 1f
    sub edx, 64
6:  movdqu xmm0, [ecx]
    movdqu xmm2, [ecx + 16]
    movdqu xmm3, [ecx + 32]
    movdqu xmm4, [ecx + 48]
    movdqu [eax], xmm0
    movdqu [eax + 16], xmm2
    movdqu [eax + 32], xmm3
    movdqu [eax + 48], xmm4
    add ecx, 64
    add eax, 64
    cmp eax, edx
    jb 6b
    add edx, 64
1:  movdqu xmm0, [ecx]
    movdqu [eax], xmm0
    add ecx, 16
    add eax, 16
    cmp eax, edx
    jb 1b
    movdqu [edx], xmm1
    mov eax, [esp + 4]
    ret \args
7:  movdqu xmm1, [ecx]
    cmp edx, 80
    jbe 4f
6:  movdqu xmm0, [ecx + edx - 16]
    movdqu xmm2, [ecx + edx - 32]
    movdqu xmm3, [ecx + edx - 48]
    movdqu xmm4, [ecx + edx - 64]
    movdqu [eax + edx - 16], xmm0
    movdqu [eax + edx - 32], xmm2
    movdqu [eax + edx - 48], xmm3
    movdqu [eax + edx - 64], xmm4
    sub edx, 64
    cmp edx, 80
    ja 6b
4:  movdqu xmm0, [ecx + edx - 16]
    movdqu [eax + edx - 16], xmm0
    sub edx, 16
    cmp edx, 16
    ja 4b
    movdqu [eax], xmm1
    ret \args
2:  cmp edx, 8
    jb 3f
    movq xmm0, qword ptr [ecx]
    movq xmm1, qword ptr [ecx + edx - 8]
    movq qword ptr [eax], xmm0
    movq qword ptr [eax + edx - 8], xmm1
    ret \args
3:  cmp edx, 4
    jb 4f
    movd xmm0, dword ptr [ecx]
    movd xmm1, dword ptr [ecx + edx - 4]
    movd dword ptr [eax], xmm0
    movd dword ptr [eax + edx - 4], xmm1
    ret \args
4:  test edx, edx
    jz 5f
    push ebx
    push esi
    mov esi, edx
    shr esi, 1
    mov bl, [ecx]
    mov bh, [ecx + edx - 1]
    mov cl, [ecx + esi]
    mov [eax], bl
    mov [eax + edx - 1], bh
    mov [eax + esi], cl
    pop esi
    pop ebx
5:  ret \args
.endm
.irp name, memcpy, memmove
QUICK \name
    COPY 0
.endr
.irp name, RtlMoveMemory, RtlCopyMemory
QUICK \name
    COPY 12
.endr
// edx bytes of xmm0's from eax on.
.macro FILL args
    cmp edx, 16
    jb 2f
    lea edx, [eax + edx - 16]
    mov ecx, edx
    sub ecx, eax
    cmp ecx, 64
    jbe 1f
    lea ecx, [edx - 64]
6:  movdqu [eax], xmm0
    movdqu [eax + 16], xmm0
    movdqu [eax + 32], xmm0
    movdqu [eax + 48], xmm0
    add eax, 64
    cmp eax, ecx
    jb 6b
1:  movdqu [eax], xmm0
    add eax, 16
    cmp eax, edx
    jb 1b
    movdqu [edx], xmm0
    mov eax, [esp + 4]
    ret \args
2:  cmp edx, 8
    jb 3f
    movq qword ptr [eax], xmm0
    movq qword ptr [eax + edx - 8], xmm0
    ret \args
3:  cmp edx, 4
    jb 4f
    movd dword ptr [eax], xmm0
    movd dword ptr [eax + edx - 4], xmm0
    ret \args
4:  test edx, edx
    jz 5f
    movd ecx, xmm0
    mov [eax], cl
    mov [eax + edx - 1], cl
    shr edx, 1
    mov [eax + edx], cl
5:  ret \args
.endm
QUICK memset
    movzx ecx, byte ptr [esp + 8]
    imul ecx, ecx, 0x01010101
    movd xmm0, ecx
    pshufd xmm0, xmm0, 0
    mov eax, [esp + 4]
    mov edx, [esp + 12]
    FILL 0
QUICK RtlFillMemory
    movzx ecx, byte ptr [esp + 12]
    imul ecx, ecx, 0x01010101
    movd xmm0, ecx
    pshufd xmm0, xmm0, 0
    mov eax, [esp + 4]
    mov edx, [esp + 8]
    FILL 12
QUICK RtlZeroMemory
    pxor xmm0, xmm0
    mov eax, [esp + 4]
    mov edx, [esp + 8]
    FILL 8
QUICK memcmp
    push esi
    push edi
    mov esi, [esp + 12]
    mov edi, [esp + 16]
    mov ecx, [esp + 20]
    cmp ecx, 64
    jb 1f
6:  movdqu xmm0, [esi]
    movdqu xmm1, [esi + 16]
    movdqu xmm2, [edi]
    movdqu xmm3, [edi + 16]
    pcmpeqb xmm0, xmm2
    pcmpeqb xmm1, xmm3
    pand xmm0, xmm1
    movdqu xmm1, [esi + 32]
    movdqu xmm2, [esi + 48]
    movdqu xmm3, [edi + 32]
    movdqu xmm4, [edi + 48]
    pcmpeqb xmm1, xmm3
    pcmpeqb xmm2, xmm4
    pand xmm0, xmm1
    pand xmm0, xmm2
    pmovmskb eax, xmm0
    cmp eax, 0xFFFF
    jne 1f
    add esi, 64
    add edi, 64
    sub ecx, 64
    cmp ecx, 64
    jae 6b
1:  cmp ecx, 4
    jb 2f
    mov eax, [esi]
    mov edx, [edi]
    cmp eax, edx
    jne 3f
    add esi, 4
    add edi, 4
    sub ecx, 4
    jmp 1b
3:  bswap eax
    bswap edx
    cmp eax, edx
    jmp 5f
2:  test ecx, ecx
    jz 4f
    movzx eax, byte ptr [esi]
    movzx edx, byte ptr [edi]
    inc esi
    inc edi
    dec ecx
    cmp eax, edx
    je 2b
5:  sbb eax, eax
    or eax, 1
    pop edi
    pop esi
    ret
4:  xor eax, eax
    pop edi
    pop esi
    ret
// As in guest.s, with the argument on the stack.
.macro FLOAT_BITS
    mov edx, [esp + 4]
.endm
.macro DOUBLE_BITS
    mov edx, [esp + 8]
    mov ecx, [esp + 4]
.endm
.include "numbers.inc"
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
// See the same functions in guest.s.
QUICK memchr
    mov edx, [esp + 12]
    test edx, edx
    jz 3f
    movzx eax, byte ptr [esp + 8]
    movd xmm1, eax
    punpcklbw xmm1, xmm1
    pshuflw xmm1, xmm1, 0
    pshufd xmm1, xmm1, 0
    push esi
    mov ecx, [esp + 8]
    // edx: the end, or the last place that there is.
    add edx, ecx
    sbb esi, esi
    or edx, esi
    mov esi, ecx
    and esi, -16
    movdqa xmm0, [esi]
    pcmpeqb xmm0, xmm1
    pmovmskb eax, xmm0
    and ecx, 15
    shr eax, cl
    shl eax, cl
    test eax, eax
    jnz 2f
1:  add esi, 16
    // The end of what can be addressed.
    jz 4f
    cmp esi, edx
    jae 4f
    movdqa xmm0, [esi]
    pcmpeqb xmm0, xmm1
    pmovmskb eax, xmm0
    test eax, eax
    jz 1b
2:  bsf eax, eax
    add eax, esi
    cmp eax, edx
    pop esi
    jae 3f
    ret
4:  pop esi
3:  xor eax, eax
    ret
// How many bytes of text are at edx before its zero, in eax. ecx, xmm0 and xmm1 are used.
.macro LENGTH equal
    mov ecx, edx
    push edx
    and edx, -16
    pxor xmm0, xmm0
    movdqa xmm1, [edx]
    \equal xmm1, xmm0
    pmovmskb eax, xmm1
    and ecx, 15
    shr eax, cl
    shl eax, cl
    test eax, eax
    jnz 2f
1:  add edx, 16
    movdqa xmm1, [edx]
    \equal xmm1, xmm0
    pmovmskb eax, xmm1
    test eax, eax
    jz 1b
2:  bsf eax, eax
    add eax, edx
    pop edx
    sub eax, edx
.endm
.macro COPY_TEXT equal, unit
    mov edx, [esp + 8]
    .if \unit == 2
    test dl, 1
    jnz 9f
    .endif
    LENGTH \equal
    add eax, \unit
    push eax
    push edx
    push [esp + 12]
    call 8f
    add esp, 12
    ret
8:  COPY 0
9:
.endm
.macro APPEND_TEXT equal, unit
    mov edx, [esp + 4]
    .if \unit == 2
    mov eax, edx
    or eax, [esp + 8]
    test al, 1
    jnz 9f
    .endif
    LENGTH \equal
    add eax, edx
    mov edx, [esp + 8]
    push eax
    LENGTH \equal
    pop ecx
    add eax, \unit
    push eax
    push edx
    push ecx
    call 8f
    add esp, 12
    mov eax, [esp + 4]
    ret
8:  COPY 0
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
.macro COPY_SOME size, unit, low, equal
    mov eax, [esp + 12]
    .if \unit == 2
    // A count that can't be is the runtime's.
    test eax, 0xC0000000
    jnz 9f
    add eax, eax
    .endif
    push esi
    push edi
    mov ecx, [esp + 12]
    mov edx, [esp + 16]
    lea edi, [ecx + eax]
    pxor xmm1, xmm1
6:  mov eax, edi
    sub eax, ecx
    cmp eax, 16
    jb 1f
    mov eax, edx
    and eax, 0xFFF
    cmp eax, 0xFF0
    ja 1f
    movdqu xmm0, [edx]
    movdqa xmm2, xmm0
    \equal xmm2, xmm1
    pmovmskb eax, xmm2
    test eax, eax
    jnz 1f
    movdqu [ecx], xmm0
    add edx, 16
    add ecx, 16
    jmp 6b
1:  cmp ecx, edi
    je 5f
    movzx eax, \size ptr [edx]
    mov [ecx], \low
    add edx, \unit
    add ecx, \unit
    test eax, eax
    jz 3f
    test edx, 15
    jnz 1b
    jmp 6b
3:  lea esi, [ecx + 16]
    cmp esi, edi
    ja 2f
    movdqu [ecx], xmm1
    mov ecx, esi
    jmp 3b
2:  lea esi, [ecx + 8]
    cmp esi, edi
    ja 4f
    movq qword ptr [ecx], xmm1
    mov ecx, esi
4:  cmp ecx, edi
    je 5f
    mov \size ptr [ecx], 0
    add ecx, \unit
    jmp 4b
5:  mov eax, [esp + 12]
    pop edi
    pop esi
    ret
9:
.endm
QUICK strncpy
    COPY_SOME byte, 1, al, pcmpeqb
QUICK wcsncpy
    COPY_SOME word, 2, ax, pcmpeqw
.macro FIND_LAST size, unit
    mov ecx, [esp + 4]
    movzx edx, \size ptr [esp + 8]
    push esi
    xor eax, eax
1:  movzx esi, \size ptr [ecx]
    cmp esi, edx
    jne 2f
    mov eax, ecx
2:  add ecx, \unit
    test esi, esi
    jnz 1b
    pop esi
    ret
.endm
QUICK strrchr
    FIND_LAST byte, 1
QUICK wcsrchr
    FIND_LAST word, 2
.macro FIND_TEXT size, unit
    push ebx
    push esi
    push edi
    mov ecx, [esp + 16]
    mov edx, [esp + 20]
    movzx ebx, \size ptr [edx]
    test ebx, ebx
    jz 5f
1:  movzx eax, \size ptr [ecx]
    cmp eax, ebx
    je 3f
2:  add ecx, \unit
    test eax, eax
    jnz 1b
    jmp 6f
3:  mov edi, \unit
4:  movzx esi, \size ptr [edx + edi]
    test esi, esi
    jz 5f
    push eax
    movzx eax, \size ptr [ecx + edi]
    add edi, \unit
    cmp esi, eax
    pop eax
    je 4b
    jmp 2b
5:  mov eax, ecx
6:  pop edi
    pop esi
    pop ebx
    ret
.endm
QUICK strstr
    FIND_TEXT byte, 1
QUICK wcsstr
    FIND_TEXT word, 2
.macro COMPARE_LETTERS size, unit, counted
    mov ecx, [esp + 4]
    mov edx, [esp + 8]
    test ecx, ecx
    jz 9f
    test edx, edx
    jz 9f
    push ebx
    push esi
    .if \counted
    push edi
    mov edi, [esp + 24]
    .endif
1:
    .if \counted
    sub edi, 1
    jb 4f
    .endif
    movzx eax, \size ptr [ecx]
    movzx ebx, \size ptr [edx]
    add ecx, \unit
    add edx, \unit
    cmp eax, ebx
    jne 2f
    test eax, eax
    jnz 1b
4:  xor eax, eax
    jmp 5f
2:  cmp eax, 127
    ja 3f
    cmp ebx, 127
    ja 3f
    lea esi, [eax - 65]
    cmp esi, 26
    sbb esi, esi
    and esi, 32
    or eax, esi
    lea esi, [ebx - 65]
    cmp esi, 26
    sbb esi, esi
    and esi, 32
    or ebx, esi
    cmp eax, ebx
    je 1b
    sbb eax, eax
    or eax, 1
5:
    .if \counted
    pop edi
    .endif
    pop esi
    pop ebx
    ret
3:
    .if \counted
    pop edi
    .endif
    pop esi
    pop ebx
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

// The first 128 characters are the same in every locale. The results have the bits of the runtime's table, see `text::kind`:
// upper case 1, lower case 2, digit 4, space 8, punctuation 0x10, control 0x20, blank 0x40, digit of base 16 0x80, letter 0x100.
.macro ASCII wide
    .if \wide
    movzx ecx, word ptr [esp + 4]
    .else
    mov ecx, [esp + 4]
    .endif
    cmp ecx, 127
    ja 9f
.endm
// The bits if the character is one of `count` from `first` on.
.macro BETWEEN first, count, bits
    lea eax, [ecx - \first]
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
    lea eax, [ecx - 48]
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
    lea eax, [ecx - 48]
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
    lea eax, [ecx - 65]
    cmp eax, 26
    sbb eax, eax
    and eax, 32
    xor eax, ecx
    ret
9:
QUICK toupper
    ASCII 0
    lea eax, [ecx - 97]
    cmp eax, 26
    sbb eax, eax
    and eax, 32
    xor eax, ecx
    ret
9:
QUICK towlower
    ASCII 1
    lea eax, [ecx - 65]
    cmp eax, 26
    sbb eax, eax
    and eax, 32
    xor eax, ecx
    ret
9:
QUICK towupper
    ASCII 1
    lea eax, [ecx - 97]
    cmp eax, 26
    sbb eax, eax
    and eax, 32
    xor eax, ecx
    ret
9:

// modf of a number whose whole part fits in 32 bits, which most do. The rest is the runtime's. The sign stays in both parts, also a zero's,
// and goes in before a part is stored: a number that is stored in pieces is slow to read as a whole. floor and its like gain nothing here.
QUICK modf
    mov eax, [esp + 8]
    and eax, 0x7FF00000
    cmp eax, 0x41E00000
    jae 9f
    movsd xmm0, qword ptr [esp + 4]
    cvttsd2si eax, xmm0
    cvtsi2sd xmm1, eax
    mov eax, [esp + 8]
    and eax, 0x80000000
    movd xmm2, eax
    psllq xmm2, 32
    subsd xmm0, xmm1
    orpd xmm1, xmm2
    orpd xmm0, xmm2
    mov ecx, [esp + 12]
    movsd qword ptr [ecx], xmm1
    movsd qword ptr [esp + 4], xmm0
    fld qword ptr [esp + 4]
    ret
9:
QUICK modff
    mov eax, [esp + 4]
    and eax, 0x7F800000
    cmp eax, 0x4F000000
    jae 9f
    movss xmm0, dword ptr [esp + 4]
    cvttss2si eax, xmm0
    cvtsi2ss xmm1, eax
    mov eax, [esp + 4]
    and eax, 0x80000000
    movd xmm2, eax
    subss xmm0, xmm1
    orps xmm1, xmm2
    orps xmm0, xmm2
    mov ecx, [esp + 8]
    movss dword ptr [ecx], xmm1
    movss dword ptr [esp + 4], xmm0
    fld dword ptr [esp + 4]
    ret
9:
QUICK fabs
    fld qword ptr [esp + 4]
    fabs
    ret
QUICK fabsf
    fld dword ptr [esp + 4]
    fabs
    ret
// The root of a number below 0 is an error, which the runtime tells.
QUICK sqrt
    movsd xmm0, qword ptr [esp + 4]
    xorps xmm1, xmm1
    ucomisd xmm0, xmm1
    jb 9f
    sqrtsd xmm0, xmm0
    movsd qword ptr [esp + 4], xmm0
    fld qword ptr [esp + 4]
    ret
9:
QUICK sqrtf
    movss xmm0, dword ptr [esp + 4]
    xorps xmm1, xmm1
    ucomiss xmm0, xmm1
    jb 9f
    sqrtss xmm0, xmm0
    movss dword ptr [esp + 4], xmm0
    fld dword ptr [esp + 4]
    ret
9:

// The methods of an interface that a proxy leaves to the interpreter, as guest.s has them for x86-64: the number is in ecx.
.macro PROXY_METHOD number
    .p2align 4
    mov ecx, \number
    mov eax, [esp + 4]
    jmp [eax + 4]
.endm
// 32 bytes each.
.macro PROXY_BASE number
    .p2align 5
    mov eax, [esp + 4]
    mov eax, [eax + 8]
    mov [esp + 4], eax
    mov ecx, [eax]
    jmp [ecx + 4 * \number]
.endm
.p2align 5
.globl MastProxy_Methods
MastProxy_Methods:
.set N, 3
.rept 500
    PROXY_METHOD N
    .set N, N + 1
.endr
.p2align 5
.globl MastProxy_Bases
MastProxy_Bases:
.set N, 3
.rept 500
    PROXY_BASE N
    .set N, N + 1
.endr
.macro PROXY_EXPORTS number
    .p2align 5
    .globl ObjectStublessClient\number
ObjectStublessClient\number:
    PROXY_METHOD \number
    .p2align 5
    .globl NdrProxyForwardingFunction\number
NdrProxyForwardingFunction\number:
    PROXY_BASE \number
.endm
.irp number, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18, 19, 20, 21, 22, 23, 24, 25, 26, 27, 28, 29, 30, 31, 32
    PROXY_EXPORTS \number
.endr

// As in guest.s: what a program with a Linux half is told. The call goes over the text, whose address it leaves.
.globl wine_get_version
.p2align 4
wine_get_version:
    call 1f
    .asciz "12.0"
1:  pop eax
    ret

.globl wine_get_build_id
.p2align 4
wine_get_build_id:
    call 1f
    .asciz "wine-12.0"
1:  pop eax
    ret

.globl wine_get_host_version
.p2align 4
wine_get_host_version:
    call 1f
    .asciz "Linux"
    .asciz "6.12.0-lkd"
1:  pop eax
    mov ecx, [esp + 4]
    test ecx, ecx
    jz 2f
    mov [ecx], eax
2:  add eax, 6
    mov ecx, [esp + 8]
    test ecx, ecx
    jz 3f
    mov [ecx], eax
3:  ret
