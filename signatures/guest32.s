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
