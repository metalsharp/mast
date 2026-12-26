// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only

// The dispatcher of the build for Rosetta 2: what host/dispatch.s is, for a guest whose code runs as it is, in the process itself.
//
// Programs find their TEB by gs, and so does every function of the Mac's its thread. Both can't be, so gs changes with each
// way in and out: no function of the Mac's runs while it is the guest's. The change is a call of the Mac's kernel, and most of what
// a call of the API costs.
//
// While the runtime's code runs, rbx is the thread, and rsp the record of the innermost run.

#include "host/intel/intel.h"
#include "host/intel/thunk.h"

.intel_syntax noprefix
.text

// A run's record: the record of the run outside it, the guest's stack pointer where it began, and the thread's scratch mark.
#define RECORD_OUTER 0
#define RECORD_RSP 8
#define RECORD_SCRATCH 16
#define RECORD 40

// mast_run_guest(thread): runs the guest from its registers on until the function that they enter returns, which is a call of
// number 0. The stub with that call is the return address.
.globl _mast_run_guest
.p2align 4
_mast_run_guest:
    push rbp
    push rbx
    push r12
    push r13
    push r14
    push r15
    sub rsp, RECORD
    mov rbx, rdi
    mov rax, [rbx + THREAD_FRAME]
    mov [rsp + RECORD_OUTER], rax
    mov rax, [rbx + RSP]
    mov [rsp + RECORD_RSP], rax
    mov rax, [rbx + THREAD_SCRATCH]
    mov [rsp + RECORD_SCRATCH], rax
    mov [rbx + THREAD_FRAME], rsp

Lrun:
    // Guest code runs without the runtime's lock.
    mov [rbx + I_HOST], rsp
    mov qword ptr [rbx + THREAD_IN_GUEST], 1
    call _mast_runtime_unlock
    cmp qword ptr [rbx + I_READY], 0
    jne 1f
    mov rdi, rbx
    call _mast_intel_ready
1:  cmp qword ptr [rbx + CPU_NARROW], 0
    je 4f
    // A 64-bit program that goes to 32-bit code has no descriptor for it yet.
    call _mast_intel_flat
4:  cmp qword ptr [rbx + THREAD_HOW], HOW_WHOLE
    je 3f
    // A 32-bit function gives real numbers in st(0): its calls keep x87's registers too, if there is something in one, and what the
    // program did wrong until now.
    cmp qword ptr [rbx + CPU_NARROW], 0
    je 2f
    mov rax, [rbx + CPU_X87_STATUS]
    and eax, 0xFF
    or rax, [rbx + CPU_X87_TAGS]
    jz 2f
    mov qword ptr [rbx + THREAD_HOW], HOW_WHOLE
3:  mov rdi, rbx
    call _mast_intel_image
2:  mov qword ptr [rbx + I_RUNS], 1

// From here until the guest runs, a signal that wants the thread to stop sends it to Lagain, and it stops: nothing of its records
// has changed.
.globl _mast_intel_enters
_mast_intel_enters:
    cmp qword ptr [rbx + THREAD_SAFEPOINT], 0
    jne _mast_intel_again
    // What IRETQ takes: the guest's stack pointer and flags, and where it goes on.
    mov eax, ss
    push rax
    push qword ptr [rbx + RSP]
    push qword ptr [rbx + CPU_FLAGS]
    cmp qword ptr [rbx + CPU_NARROW], 0
    jne Lenter_narrow
    mov eax, cs
    push rax
    push qword ptr [rbx + RIP]
    cmp dword ptr [rip + _mast_intel_shares], 0
    jne Lwords_in
    mov rdi, [rbx + CPU_GS]
    mov eax, SET_GS
    syscall
Lentering:
    cmp qword ptr [rbx + THREAD_HOW], HOW_WHOLE
    je Lwhole
    fldcw [rbx + CPU_X87_CONTROL]
    ldmxcsr [rbx + CPU_MXCSR]
.irp n, 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15
    movups xmm\n, [rbx + XMM0 + 16 * \n]
.endr
Lgeneral:
    mov rax, [rbx + RAX]
    mov rcx, [rbx + RCX]
    mov rdx, [rbx + RDX]
    mov rbp, [rbx + RBP]
    mov rsi, [rbx + RSI]
    mov rdi, [rbx + RDI]
    mov r8, [rbx + R8]
    mov r9, [rbx + R9]
    mov r10, [rbx + R10]
    mov r11, [rbx + R11]
    mov r12, [rbx + R12]
    mov r13, [rbx + R13]
    mov r14, [rbx + R14]
    mov r15, [rbx + R15]
    mov rbx, [rbx + RBX]
    iretq
Lwhole:
    mov rax, [rbx + I_IMAGE]
    fxrstor64 [rax]
.irp n, 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15
    vinsertf128 ymm\n, ymm\n, [rbx + CPU_UPPERS + 16 * \n], 1
.endr
    jmp Lgeneral
Lwords_in:
    mov rdx, [rbx + I_IMAGE]
    mov rcx, [rbx + CPU_GS]
    words_own rdx
    mov qword ptr [rdx + W_STATE], WORDS_ON_THE_WAY
    // From here on a signal knows that the words aren't the Mac's.
    mov gs:[TEB_SELF], rcx
    words_in rdx
    jmp Lentering
// 32-bit code finds its TEB by fs, and the Mac's gs stays: none of it uses that.
Lenter_narrow:
    push CODE_32
    push qword ptr [rbx + RIP]
    mov eax, [rbx + I_FS]
    mov fs, eax
    cmp qword ptr [rbx + THREAD_HOW], HOW_WHOLE
    je Lwhole
    fldcw [rbx + CPU_X87_CONTROL]
    ldmxcsr [rbx + CPU_MXCSR]
.irp n, 0, 1, 2, 3, 4, 5, 6, 7
    movups xmm\n, [rbx + XMM0 + 16 * \n]
.endr
    jmp Lgeneral
.globl _mast_intel_entered
_mast_intel_entered:

// Native code called a function of the program's by its own address, which isn't there yet, see docs/rosetta.md.
Lnatives:
    ud2
// The stub of a bridge's function calls this, and goes on right behind.
.globl _mast_intel_native
.p2align 4
_mast_intel_native:
    pop r11
    jmp _mast_intel_entry
// The stub of a system service calls this, so that where it goes on is known: 5 bytes behind, at the stub's `ret`.
.globl _mast_intel_service
.p2align 4
_mast_intel_service:
    pop r11
    lea r11, [r11 + 5]
// The stub of an export jumps here, with its number in eax, where it goes on in r11, and the first argument in r10.
.globl _mast_intel_entry
_mast_intel_entry:
    mov rcx, gs:[TEB_SELF]
    // Not the guest's gs: native code called a function of the program's by its own address.
    jrcxz Lnatives
    mov rcx, [rcx + TEB_THREAD]
    mov [rcx + RBX], rbx
    mov rbx, rcx
    mov [rbx + RSP], rsp
    mov rsp, [rbx + I_HOST]
    pushfq
    mov [rbx + RAX], rax
    pop rax
    cld
    mov [rbx + CPU_FLAGS], rax
    // As the instruction SYSCALL leaves them.
    mov [rbx + R11], rax
    mov [rbx + RCX], r11
    mov [rbx + RIP], r11
    mov [rbx + RDX], rdx
    mov [rbx + RBP], rbp
    mov [rbx + RSI], rsi
    mov [rbx + RDI], rdi
    mov [rbx + R8], r8
    mov [rbx + R9], r9
    mov [rbx + R10], r10
    mov [rbx + R12], r12
    mov [rbx + R13], r13
    mov [rbx + R14], r14
    mov [rbx + R15], r15
.irp n, 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15
    movups [rbx + XMM0 + 16 * \n], xmm\n
.endr
    // Rosetta forgets which exceptions the program wants to have, bits 7 to 12: those stay as the records have them.
    stmxcsr [rsp - 8]
    mov eax, [rsp - 8]
    mov ecx, [rbx + CPU_MXCSR]
    and eax, 0xE07F
    and ecx, 0x1F80
    or eax, ecx
    mov [rbx + CPU_MXCSR], rax
    fnstcw [rbx + CPU_X87_CONTROL]
    ldmxcsr [rip + Lmxcsr]
    fldcw [rip + Lcontrol]
    mov qword ptr [rbx + CPU_X87_TAGS], 0
    mov qword ptr [rbx + THREAD_HOW], HOW_CALLED
    cmp qword ptr [rbx + I_STEP], 0
    jne Lstep
Lstepped:
    cmp dword ptr [rip + _mast_intel_shares], 0
    jne Lwords_back
    mov rdi, [rbx + I_BASE]
    mov eax, SET_GS
    syscall
    mov eax, STOP_SYSCALL
    jmp _mast_intel_left
Lwords_back:
    mov rdx, [rbx + I_IMAGE]
    mov rcx, gs:[TEB_SELF]
    words_out rdx
    mov qword ptr [rdx + W_STATE], WORDS_LEAVING
    words_back rdx
    mov qword ptr gs:[TEB_SELF], 0
    mov qword ptr [rdx + W_STATE], 0
    mov eax, STOP_SYSCALL
    jmp _mast_intel_left
Lstep:
    // The step that the program wanted is taken when the call is done.
    mov qword ptr [rbx + I_STEP], 0
    or qword ptr [rbx + CPU_FLAGS], 0x100
    jmp Lstepped
// The stubs of a 32-bit program call this by a far call, by way of the page behind the entries: where it goes on and its selector are on
// the stack, 4 bytes each, and the number is in eax. The halves of the registers above are nobody's, as are r8 to r15.
.globl _mast_intel_narrow
.p2align 4
_mast_intel_narrow:
    mov r11, [rip + _mast_intel_place]
    mov r11, gs:[r11]
    mov r11, [r11]
    mov esp, esp
    mov r10d, [rsp]
    mov [r11 + RIP], r10
    add esp, 8
    mov [r11 + RSP], rsp
    mov rsp, [r11 + I_HOST]
    pushfq
    pop r10
    cld
    mov [r11 + CPU_FLAGS], r10
.irp r, a, b, c, d
    mov e\r\()x, e\r\()x
.endr
    mov ebp, ebp
    mov esi, esi
    mov edi, edi
    mov [r11 + RAX], rax
    mov [r11 + RCX], rcx
    mov [r11 + RDX], rdx
    mov [r11 + RBX], rbx
    mov [r11 + RBP], rbp
    mov [r11 + RSI], rsi
    mov [r11 + RDI], rdi
    mov rbx, r11
    mov r12, [rbx + I_IMAGE]
    fxsave64 [r12]
.irp n, 0, 1, 2, 3, 4, 5, 6, 7
    movups [rbx + XMM0 + 16 * \n], xmm\n
.endr
    mov eax, [r12 + 24]
    mov ecx, [rbx + CPU_MXCSR]
    and eax, 0xE07F
    and ecx, 0x1F80
    or eax, ecx
    mov [rbx + CPU_MXCSR], rax
    mov qword ptr [rbx + THREAD_HOW], HOW_CALLED
    movzx eax, word ptr [r12]
    mov [rbx + CPU_X87_CONTROL], rax
    movzx eax, word ptr [r12 + 2]
    mov [rbx + CPU_X87_STATUS], rax
    movzx eax, byte ptr [r12 + 4]
    mov [rbx + CPU_X87_TAGS], rax
    test eax, eax
    jz 1f
    mov rdi, rbx
    mov rsi, r12
    call _mast_intel_x87
1:  fninit
    ldmxcsr [rip + Lmxcsr]
    cmp qword ptr [rbx + I_STEP], 0
    je 2f
    mov qword ptr [rbx + I_STEP], 0
    or qword ptr [rbx + CPU_FLAGS], 0x100
2:  mov eax, STOP_SYSCALL
    jmp _mast_intel_left

.globl _mast_intel_again
_mast_intel_again:
    mov eax, STOP_SAFEPOINT
// Out of the guest, with the stop in eax, the thread in rbx, the host's stack pointer of the run and the Mac's gs.
.globl _mast_intel_left
_mast_intel_left:
    mov rsp, [rbx + I_HOST]
    mov qword ptr [rbx + I_RUNS], 0
.globl _mast_intel_end
_mast_intel_end:
    mov r12d, eax
    // 2: it runs no guest code while it waits for the lock, see host/dispatch.s.
    mov qword ptr [rbx + THREAD_IN_GUEST], 2
    call _mast_runtime_lock
    // Another thread may have written there just before this one left, see mast_intel_array.
    cmp dword ptr [rip + _mast_intel_shares], 0
    je 1f
    mov rax, [rbx + I_IMAGE]
    mov rax, [rax + W_OWN + 0x58]
    mov gs:[0x58], rax
1:  mov qword ptr [rbx + THREAD_IN_GUEST], 0
    cmp r12d, STOP_SYSCALL
    jne Lstopped
    // The number: an export of Mast's if its top bit is set, else a service of NT.
    mov r14d, [rbx + RAX]
    mov [rbx + THREAD_EXPORT], r14
    mov rax, [rbx + THREAD_PROCESS]
    cmp qword ptr [rax + PROCESS_TRACE], 0
    jne Ltrace
Lcall:
    btr r14d, 31
    jnc Lservice
    test r14d, r14d
    jz Ldone
Lexport:
    cmp qword ptr [rbx + CPU_NARROW], 0
    jne Lnarrow
    call Labandoned
    cmp r14, [rip + _mast_export_limit]
    jae Lunknown
    lea r15, [rip + _mast_exports]
    mov rax, r14
    shl rax, 5
    add r15, rax
    // Where the caller goes on, which is on the top of the guest's stack.
    mov rax, [rbx + RSP]
    readable _mast_bad_stack
    mov rax, [rax]
    mov [rbx + THREAD_RETURN], rax
    mov rax, [r15]
    mov r12, [r15 + 8]
    test rax, rax
    jz Lunknown
    jmp rax

// Every thunk ends here. Another thread may have asked this one to stop.
.globl _mast_returned
_mast_returned:
    cmp qword ptr [rbx + THREAD_SAFEPOINT], 0
    je Lrun
    mov qword ptr [rbx + THREAD_SAFEPOINT], 0
    mov rdi, rbx
    call _mast_safepoint
    jmp Lrun

// A 32-bit program's call: its arguments are on its stack, and all that it gets is in its registers afterwards.
Lnarrow:
    mov eax, [rbx + RSP]
    mov ecx, 64
    call Lleft
    cmp rax, [rbx + THREAD_FRAME]
    je 1f
    call Lover
1:  mov rdi, rbx
    mov rsi, r14
    call _mast_enter_narrow
    jmp _mast_returned

// A function of a bridge's: the number has bit 30. mast_native lets the lock go while it runs.
Lnative:
    call Labandoned
    mov rdi, rbx
    mov esi, r14d
    and esi, 0x3FFFFFFF
    call _mast_native
    test rax, rax
    jnz _mast_bad_stack
    jmp _mast_returned

Lservice:
    bt r14d, 30
    jc Lnative
    cmp r14, [rip + _mast_service_limit]
    jae Lunknown
    lea rax, [rip + _mast_services]
    movzx r14d, word ptr [rax + r14 * 2]
    test r14d, r14d
    jnz Lexport
Lunknown:
    mov rdi, rbx
    call _mast_unknown
    mov [rbx + RAX], rax
    jmp _mast_returned

Ltrace:
    // MAST_TRACE_LATER: not before someone asks for it, see `mast_ui_main`.
    cmp dword ptr [rip + _mast_trace_waits], 0
    jne Lcall
    mov eax, r14d
    and eax, 0x7FFFFFFF
    jz Lcall
    // A number past all functions has no name to tell.
    bt r14d, 31
    jnc 1f
    cmp rax, [rip + _mast_export_limit]
    jae Lcall
1:  mov rdi, rbx
    call _mast_trace
    jmp Lcall

Lstopped:
    cmp r12d, STOP_SAFEPOINT
    je _mast_returned
    call Labandoned
    mov rdi, rbx
    mov esi, r12d
    call _mast_stopped
    jmp Lrun

// Runs of 64-bit code that were left with nothing but a jump are over, see host/dispatch.s. It leaves rbx and r12 to r15 as they are.
Labandoned:
    mov rdx, [rbx + THREAD_FRAME]
    mov rax, [rbx + RSP]
    mov rcx, [rdx + RECORD_RSP]
    add rcx, 8
    cmp rax, rcx
    jbe 1f
    cmp qword ptr [rbx + CPU_NARROW], 0
    jne 1f
    mov ecx, 8
    call Lleft
    cmp rax, [rbx + THREAD_FRAME]
    jne Lover
1:  ret

// Finds the innermost run that isn't over, if the guest goes on at the stack pointer rax: its record is the result. Those that
// began rcx or more below it on the same stack are, and what they called with them. Runs that began on the stacks of other
// fibers say nothing, nor does any if the program is on a stack that Windows doesn't know.
Lleft:
    mov rdi, rax
    mov rax, [rbx + THREAD_FRAME]
    mov r8, [rbx + THREAD_STACK]
    mov r9, [rbx + THREAD_STACK + 8]
    cmp rdi, r8
    jb 3f
    cmp rdi, r9
    ja 3f
    mov rdx, rax
1:  mov r10, [rdx + RECORD_OUTER]
    mov r11, [rdx + RECORD_RSP]
    test r10, r10
    jz 3f
    cmp r11, r8
    jb 2f
    cmp r11, r9
    ja 2f
    add r11, rcx
    cmp rdi, r11
    jbe 3f
    mov rax, r10
2:  mov rdx, r10
    jmp 1b
3:  ret

// Goes back to the run whose record is in rax.
Lover:
    pop rcx
    mov [rbx + THREAD_FRAME], rax
    mov rdx, [rax + RECORD_SCRATCH]
    mov [rbx + THREAD_SCRATCH], rdx
    mov rsp, rax
    jmp rcx

Ldone:
    // The function that returned may be that of an outer run: if the inner ones were left, or began on other fibers. It is the
    // outermost one that began below, on this stack.
    mov rax, [rbx + THREAD_FRAME]
    mov rdi, [rbx + RSP]
    mov r8, [rbx + THREAD_STACK]
    mov r9, [rbx + THREAD_STACK + 8]
    cmp rdi, r8
    jb 3f
    cmp rdi, r9
    ja 3f
    mov rdx, rax
1:  mov r10, [rdx + RECORD_OUTER]
    mov r11, [rdx + RECORD_RSP]
    cmp r11, r8
    jb 2f
    cmp r11, r9
    ja 2f
    cmp rdi, r11
    jbe 4f
    mov rax, rdx
2:  mov rdx, r10
    test rdx, rdx
    jnz 1b
4:  cmp rax, [rbx + THREAD_FRAME]
    je 3f
    call Lover
3:
    // The result is in r10, or in ecx of a 32-bit program, whose edx is as the function left it.
    mov rax, [rbx + R10]
    cmp qword ptr [rbx + CPU_NARROW], 0
    je 5f
    mov rax, [rbx + RCX]
5:  mov [rbx + RAX], rax
    mov rcx, [rsp + RECORD_OUTER]
    mov [rbx + THREAD_FRAME], rcx
    add rsp, RECORD
    pop r15
    pop r14
    pop r13
    pop r12
    pop rbx
    pop rbp
    ret

// The address in rax, which a call needs on the guest's stack, isn't there.
.globl _mast_bad_stack
_mast_bad_stack:
    mov rdi, rbx
    mov rsi, rax
    call _mast_no_stack
    mov [rbx + RAX], rax
    jmp _mast_returned

// Calls the function of the Mac's library in r12, with its arguments in place, in the guest's rounding mode.
.globl _mast_call_host
_mast_call_host:
    mov eax, [rbx + CPU_MXCSR]
    and eax, 0x6000
    jnz 1f
    // No function of these takes a list of arguments, so al says nothing.
    jmp r12
1:  sub rsp, 24
    or eax, 0x1F80
    mov [rsp + 8], eax
    ldmxcsr [rsp + 8]
    call r12
    ldmxcsr [rip + Lmxcsr]
    add rsp, 24
    ret

// Stores the real number that such a function gave. edx is how many real numbers it took. One that isn't finite may be an error.
.globl _mast_real_result_d
_mast_real_result_d:
    movq rsi, xmm0
    mov rax, 0x7FF0000000000000
    mov rcx, rsi
    and rcx, rax
    cmp rcx, rax
    mov ecx, 0
    je 2f
1:  movups [rbx + XMM0], xmm0
    jmp _mast_returned
.globl _mast_real_result_f
_mast_real_result_f:
    movd esi, xmm0
    mov ecx, esi
    and ecx, 0x7F800000
    cmp ecx, 0x7F800000
    mov ecx, 1
    jne 1b
    // The arguments are still where the guest put them.
2:  mov rdi, rbx
    call _mast_math_error
    mov [rbx + XMM0], rax
    mov qword ptr [rbx + XMM0 + 8], 0
    jmp _mast_returned

.globl _mast_thunk_missing
_mast_thunk_missing:
    mov rdi, rbx
    mov rsi, r12
    mov rdx, [r15 + 24]
    call _mast_missing
    mov [rbx + RAX], rax
    jmp _mast_returned

// mast_resume_guest(thread): goes on in the guest from its registers and never returns. Runs whose guest function was left,
// because the stack pointer is above where they began, are over.
.globl _mast_resume_guest
_mast_resume_guest:
    mov rbx, rdi
    mov rax, [rbx + RSP]
    xor ecx, ecx
    call Lleft
    mov [rbx + THREAD_FRAME], rax
    mov rcx, [rax + RECORD_SCRATCH]
    mov [rbx + THREAD_SCRATCH], rcx
    mov rsp, rax
    jmp Lrun

// uint64_t mast_span_quick(thread, at, size, need), see host/dispatch.s.
.globl _mast_span_quick
.p2align 4
_mast_span_quick:
    mov r8, rdx
    test r8, r8
    jz 1f
    lea r9, [rsi + r8 - 1]
    cmp r9, rsi
    jb 1f
    mov rax, r9
    xor rax, rsi
    cmp rax, 0xFFF
    ja 1f
    mov rax, r9
    shr rax, 47
    jnz 1f
    mov rax, [rdi + CPU_PAGES]
    mov rdx, rsi
    shr rdx, 32
    mov rax, [rax + rdx * 8]
    test rax, rax
    jz 1f
    mov edx, esi
    shr edx, 12
    movzx eax, byte ptr [rax + rdx]
    // The bits it must have, and GUARD that it must not.
    mov rdx, rcx
    or edx, 8
    and eax, edx
    cmp eax, ecx
    jne 1f
    mov eax, 1
    ret
1:  xor eax, eax
    ret

// mast_intel_on_signal(number, info, context): the Mac's signals arrive with the gs that the thread had. If that is the guest's,
// it is the Mac's while mast_intel_signal looks at what happened, and the guest's again if that says that it goes on.
.globl _mast_intel_on_signal
.p2align 4
_mast_intel_on_signal:
    push rbx
    push r12
    push r13
    mov rbx, gs:[TEB_SELF]
    test rbx, rbx
    jnz 1f
    xor ecx, ecx
    pop r13
    pop r12
    pop rbx
    jmp _mast_intel_signal
1:  mov r12, [rbx + TEB_THREAD]
    mov r13d, edi
    cmp dword ptr [rip + _mast_intel_shares], 0
    jne 3f
    push rsi
    push rdx
    mov rdi, [r12 + I_BASE]
    mov eax, SET_GS
    syscall
    pop rdx
    pop rsi
    mov edi, r13d
    mov rcx, r12
    call _mast_intel_signal
    test eax, eax
    jz 2f
    mov rdi, rbx
    mov eax, SET_GS
    syscall
2:  pop r13
    pop r12
    pop rbx
    ret
    // The same for a program that has the Mac's gs. rbx is the TEB.
3:  push r14
    push r15
    mov r14, [r12 + I_IMAGE]
    mov r15, [r14 + W_STATE]
    mov rcx, rbx
    cmp r15, WORDS_IN
    jne 4f
    words_out r14
4:  mov qword ptr [r14 + W_STATE], WORDS_LEAVING
    words_back r14
    mov qword ptr gs:[TEB_SELF], 0
    mov qword ptr [r14 + W_STATE], 0
    mov edi, r13d
    mov rcx, r12
    call _mast_intel_signal
    test eax, eax
    jz 5f
    // On the way out the Mac's words are what was to come next.
    cmp r15, WORDS_LEAVING
    je 6f
    mov rcx, rbx
    mov gs:[TEB_SELF], rcx
    words_in r14
6:  mov [r14 + W_STATE], r15
5:  pop r15
    pop r14
    jmp 2b

.section __TEXT,__const
.p2align 2
Lmxcsr: .long 0x1F80
Lcontrol: .short 0x37F
