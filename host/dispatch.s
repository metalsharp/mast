// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only

// The dispatcher: runs the guest, and takes each call of the API to its function.

#include "host/state.h"
#include "host/arm.h"
#include "host/ec.h"
#include "host/thunk.h"

.text
.p2align 2

// A run's record, on the host's stack above the registers that it keeps: the record of the run outside it, the
// guest's stack pointer where it began, and the thread's scratch mark.
#define RECORD_OUTER 0
#define RECORD_RSP 8
#define RECORD_SCRATCH 16
// And the direct call that was being made when the run began, see mast_direct.
#define RECORD_DIRECT 24
// How far above where a function of a 32-bit program's began its own arguments reach.
#define NARROW_REACH 64

// mast_run_guest(thread): runs the guest from its registers on until the function that they enter returns, which
// is a call of number 0. The stub with that call is the return address.
//
// It keeps every register that the host's functions keep for their callers, also those that it doesn't use: if the guest leaves the
// functions that it was called back in, with an exception or a longjmp, the host's frames in between are dropped, and with them
// what they kept.
.globl _mast_run_guest
_mast_run_guest:
    stp x29, x30, [sp, #-192]!
    mov x29, sp
    stp x19, x20, [sp, #16]
    stp x21, x22, [sp, #32]
    stp x23, x24, [sp, #48]
    stp x25, x26, [sp, #96]
    stp x27, x28, [sp, #112]
    stp d8, d9, [sp, #128]
    stp d10, d11, [sp, #144]
    stp d12, d13, [sp, #160]
    stp d14, d15, [sp, #176]
    mov x19, x0
    ldr x9, [x19, #THREAD_FRAME]
    ldr x10, [x19, #RSP]
    ldr x11, [x19, #THREAD_SCRATCH]
    stp x9, x10, [sp, #64]
    ldr x10, [x19, #CPU_DIRECT_FRAME]
    stp x11, x10, [sp, #80]
    add x9, sp, #64
    str x9, [x19, #THREAD_FRAME]
    // Translated code calls the API through mast_direct, and a run of its own makes no direct call yet.
    adrp x9, _mast_direct@PAGE
    add x9, x9, _mast_direct@PAGEOFF
    str x9, [x19, #CPU_DIRECT]
    str xzr, [x19, #CPU_DIRECT_FRAME]

Lrun:
    // Guest code runs without the runtime's lock.
    mov x9, #1
    str x9, [x19, #THREAD_IN_GUEST]
    bl _mast_guest_unlock
    mov x0, x19
    // 0, for as long as it goes, or the number of instructions in 64-bit code of a 32-bit program.
    ldr x1, [x19, #THREAD_GATE]
    // An ARM64 program's code runs as it is, see arm.s, and so does the ARM64 code of an x86-64 one, see ec.s.
    ldr x9, [x19, #THREAD_ARM]
    cbnz x9, 1f
    bl _x86_run
    b 2f
1:
#ifndef MAST_IOS
    cmp x9, #ARM_MIXED
    b.eq 3f
#endif
    bl _mast_arm_run
#ifndef MAST_IOS
    b 2f
    // No `bl`, see where that ends.
3:  adr x30, 2f
    b _mast_ec_run
#endif
2:  mov x20, x0
    // 2: it runs no guest code while it waits for the lock. Whoever drops translated code need not wait until this one gets it,
    // among all that want it. To one that asks for its registers it is still on its way: what it stopped for is in them.
    mov x9, #2
    add x10, x19, #THREAD_IN_GUEST
    stlr x9, [x10]
    bl _mast_guest_lock
    str xzr, [x19, #THREAD_IN_GUEST]
    mov x0, x20
    cmp x0, #STOP_SYSCALL
    b.ne Lstopped
    // The number: an export of Mast's if its top bit is set, else a service of NT.
    ldr w22, [x19, #RAX]
    str x22, [x19, #THREAD_EXPORT]
    ldr x9, [x19, #THREAD_PROCESS]
    ldr x9, [x9, #PROCESS_TRACE]
    cbnz x9, Ltrace
Lcall:
    tbz w22, #31, Lservice
    and w22, w22, #0x7FFFFFFF
    cbz w22, Ldone
Lexport:
    ldr x9, [x19, #CPU_NARROW]
    cbnz x9, Lnarrow
    bl Labandoned
    adrp x9, _mast_export_limit@PAGE
    ldr x9, [x9, _mast_export_limit@PAGEOFF]
    cmp x22, x9
    b.hs Lunknown
    adrp x9, _mast_exports@PAGE
    add x9, x9, _mast_exports@PAGEOFF
    add x23, x9, x22, lsl #5
    // Where the caller goes on, which is on the top of the guest's stack.
    ldr x9, [x19, #RSP]
    readable _mast_bad_stack
    ldr x9, [x9]
    str x9, [x19, #THREAD_RETURN]
    ldp x9, x21, [x23]
    cbz x9, Lunknown
    br x9

// Every thunk ends here. Another thread may have asked this one to stop.
.globl _mast_returned
_mast_returned:
    ldr x9, [x19, #THREAD_SAFEPOINT]
    cbz x9, 1f
    str xzr, [x19, #THREAD_SAFEPOINT]
    mov x0, x19
    bl _mast_safepoint
1:  ldr x9, [x19, #CPU_DIRECT_FRAME]
    cbz x9, Lrun
    b Ldirect_back

// A 32-bit program's call: its arguments are on its stack, and all that it gets is in its registers afterwards.
Lnarrow:
    bl Lnarrow_left
    mov x0, x19
    mov x1, x22
    bl _mast_enter_narrow
    b _mast_returned

// A function of a bridge's: the number has bit 30. mast_native lets the lock go while it runs.
Lnative:
    ldr x9, [x19, #CPU_NARROW]
    cbnz x9, 1f
    bl Labandoned
    b 2f
1:  bl Lnarrow_left
2:  mov x0, x19
    and w1, w22, #0x3FFFFFFF
    bl _mast_native
    mov x9, x0
    cbnz x0, _mast_bad_stack
    b _mast_returned

Lservice:
    tbnz w22, #30, Lnative
    ldr x9, [x19, #THREAD_PROCESS]
    ldr x9, [x9, #PROCESS_LINUX]
    cbnz x9, Llinux
Lwindows:
    adrp x9, _mast_service_limit@PAGE
    ldr x9, [x9, _mast_service_limit@PAGEOFF]
    cmp x22, x9
    b.hs Lunknown
    adrp x9, _mast_services@PAGE
    add x9, x9, _mast_services@PAGEOFF
    ldrh w22, [x9, x22, lsl #1]
    cbnz w22, Lexport
Lunknown:
    mov x0, x19
    bl _mast_unknown
    str x0, [x19, #RAX]
    b _mast_returned

// The program has a Linux half: a `syscall` of its own is Linux's.
Llinux:
    mov x0, x19
    bl _mast_linux_service
    cbnz x0, _mast_returned
    b Lwindows

Ltrace:
    // MAST_TRACE_LATER: not before someone asks for it, see `mast_ui_main`.
    adrp x10, _mast_trace_waits@PAGE
    ldr w10, [x10, _mast_trace_waits@PAGEOFF]
    cbnz w10, Lcall
    and w9, w22, #0x7FFFFFFF
    cbz w9, Lcall
    // A number past all functions has no name to tell.
    tbz w22, #31, 1f
    adrp x10, _mast_export_limit@PAGE
    ldr x10, [x10, _mast_export_limit@PAGEOFF]
    cmp x9, x10
    b.hs Lcall
1:  mov x0, x19
    bl _mast_tape_trace
    b Lcall

Lstopped:
    // A translated block asks: the same as after a call of the API.
    cmp x0, #STOP_SAFEPOINT
    b.eq _mast_returned
    cmp x0, #STOP_ENOUGH
    b.eq _mast_returned
    bl Labandoned
    mov x1, x20
    mov x0, x19
    bl _mast_stopped
    b Lrun

// 64-bit code, too, may leave a function that Mast called with nothing but a jump: .NET's vectored handler goes from an access
// violation right to the `catch`. Such runs are over when a call or an exception comes from above where they began. One that
// stayed would take the next callback's return for its own. The function that Mast calls has its return address where the run
// began, so nothing that belongs to the run is above that.
Labandoned:
    ldr x9, [x19, #THREAD_FRAME]
    ldr x12, [x19, #RSP]
    ldr x10, [x9, #RECORD_RSP]
    add x10, x10, #8
    cmp x12, x10
    b.hi 1f
    ret
1:  ldr x9, [x19, #CPU_NARROW]
    ldr x10, [x19, #THREAD_ARM]
    and x10, x10, #1
    orr x9, x9, x10
    cbnz x9, 2f
    mov x24, x30
    mov x13, #8
    bl Lleft
    mov x30, x24
    ldr x13, [x19, #THREAD_FRAME]
    cmp x9, x13
    b.ne Lover
2:  ret

// 32-bit code leaves a function that Mast called by itself, with an exception or a longjmp: such runs are over when a
// call comes from above where they began, further than a function's own arguments reach.
Lnarrow_left:
    mov x24, x30
    ldr w12, [x19, #RSP]
    mov x13, #NARROW_REACH
    bl Lleft
    mov x30, x24
    ldr x13, [x19, #THREAD_FRAME]
    cmp x9, x13
    b.ne Lover
    ret

// Finds the innermost run that isn't over, if the guest goes on at the stack pointer x12: x9 is its record. Those that
// began x13 or more below it on the same stack are, and what they called with them. Runs that began on the stacks of
// other fibers say nothing, nor does any if the program is on a stack that Windows doesn't know.
Lleft:
    ldr x9, [x19, #THREAD_FRAME]
    ldr x14, [x19, #THREAD_STACK]
    ldr x15, [x19, #THREAD_STACK + 8]
    cmp x12, x14
    b.lo 3f
    cmp x12, x15
    b.hi 3f
    mov x10, x9
1:  ldp x11, x17, [x10, #RECORD_OUTER]
    cbz x11, 3f
    cmp x17, x14
    b.lo 2f
    cmp x17, x15
    b.hi 2f
    add x17, x17, x13
    cmp x12, x17
    b.ls 3f
    mov x9, x11
2:  mov x10, x11
    b 1b
3:  ret

Lover:
    // Goes back to the run whose record is in x9.
    str x9, [x19, #THREAD_FRAME]
    ldr x10, [x9, #RECORD_SCRATCH]
    str x10, [x19, #THREAD_SCRATCH]
    str xzr, [x19, #CPU_DIRECT_FRAME]
    sub x29, x9, #64
    mov sp, x29
    ret

Ldone:
    // The function that returned may be that of an outer run: if the inner ones were left, or began on other fibers. It is
    // the outermost one that began below, on this stack.
    ldr x9, [x19, #THREAD_FRAME]
    ldr x12, [x19, #RSP]
    ldr x14, [x19, #THREAD_STACK]
    ldr x15, [x19, #THREAD_STACK + 8]
    cmp x12, x14
    b.lo 3f
    cmp x12, x15
    b.hi 3f
    mov x13, x9
    mov x10, x9
1:  ldp x11, x17, [x10, #RECORD_OUTER]
    cmp x17, x14
    b.lo 2f
    cmp x17, x15
    b.hi 2f
    cmp x12, x17
    b.ls 4f
    mov x9, x10
2:  mov x10, x11
    cbnz x10, 1b
4:  cmp x9, x13
    b.eq 3f
    bl Lover
3:
    // The result is in r10, or in ecx of a 32-bit program, whose edx is as the function left it.
    ldr x10, [x19, #CPU_NARROW]
    ldr x9, [x19, #R10]
    ldr x11, [x19, #RCX]
    cmp x10, #0
    csel x9, x9, x11, eq
    str x9, [x19, #RAX]
    ldp x9, x10, [sp, #64]
    str x9, [x19, #THREAD_FRAME]
    ldr x10, [sp, #88]
    str x10, [x19, #CPU_DIRECT_FRAME]
    ldp x19, x20, [sp, #16]
    ldp x21, x22, [sp, #32]
    ldp x23, x24, [sp, #48]
    ldp x25, x26, [sp, #96]
    ldp x27, x28, [sp, #112]
    ldp d8, d9, [sp, #128]
    ldp d10, d11, [sp, #144]
    ldp d12, d13, [sp, #160]
    ldp d14, d15, [sp, #176]
    ldp x29, x30, [sp], #192
    ret

// The address in x9, which a call needs on the guest's stack, isn't there.
.globl _mast_bad_stack
_mast_bad_stack:
    mov x0, x19
    mov x1, x9
    bl _mast_no_stack
    str x0, [x19, #RAX]
    b _mast_returned

// Calls the function of the Mac's library in x21, with its arguments in place, in the guest's rounding mode.
.globl _mast_call_host
_mast_call_host:
    ldr x9, [x19, #THREAD_ARM]
    tbnz w9, #0, 3f
    ldr w9, [x19, #CPU_MXCSR]
    ands w9, w9, #0x6000
    b.ne 1f
    br x21
    // x86 has down as 1 and up as 2, and arm64 the other way.
1:  lsr w9, w9, #13
    rbit w9, w9
    lsr w9, w9, #30
2:  mrs x24, fpcr
    bfi x24, x9, #22, #2
    msr fpcr, x24
    mov x24, x30
    blr x21
    mrs x9, fpcr
    and x9, x9, #~0xC00000
    msr fpcr, x9
    ret x24
    // An ARM64 program's is in its FPCR.
3:  ldr w9, [x19, #A_FPCR]
    ubfx w9, w9, #22, #2
    cbnz w9, 2b
    br x21

// Stores the real number that such a function gave. w2 is how many real numbers it took. One that isn't finite
// may be an error.
.globl _mast_real_result_d
_mast_real_result_d:
    fmov x1, d0
    and x9, x1, #0x7FF0000000000000
    mov x10, #0x7FF0000000000000
    mov w3, #0
    b 1f
.globl _mast_real_result_f
_mast_real_result_f:
    fmov w1, s0
    and w9, w1, #0x7F800000
    mov w10, #0x7F800000
    mov w3, #1
1:  cmp x9, x10
    b.eq 2f
    str q0, [x19, #XMM0]
    b _mast_returned
    // The arguments are still where the guest put them.
2:  mov x0, x19
    bl _mast_math_error
    stp x0, xzr, [x19, #XMM0]
    b _mast_returned

.globl _mast_thunk_missing
_mast_thunk_missing:
    mov x0, x19
    mov x1, x21
    ldr x2, [x23, #24]
    bl _mast_missing
    str x0, [x19, #RAX]
    b _mast_returned

// mast_resume_guest(thread): goes on in the guest from its registers and never returns. Runs whose guest function
// was left, because the stack pointer is above where they began, are over.
.globl _mast_resume_guest
_mast_resume_guest:
    mov x19, x0
    ldr x12, [x19, #RSP]
    mov x13, #0
    bl Lleft
    str x9, [x19, #THREAD_FRAME]
    ldr x10, [x9, #RECORD_SCRATCH]
    str x10, [x19, #THREAD_SCRATCH]
    // Direct calls made inside the run are over with it.
    str xzr, [x19, #CPU_DIRECT_FRAME]
    sub x29, x9, #64
    mov sp, x29
    b Lrun

// mast_direct: a call of the API, or a service of NT, made straight from translated code at its syscall, without
// leaving the run loop. x28 is the thread, x8 the guest's RAX with the number, x9 the guest's next RIP, and the
// guest's other registers are in the host's, see `cpu/host.s`. It gives x16 = 0 with the guest's registers back
// when the call was made. With x16 = 1 it made none, and the code leaves for the run loop, which makes it: that is
// so for the call that ends a run, whose stub the run loop's frame belongs to.
//
// The code that called may be gone when the call returns, if the code cache was collected meanwhile, and the guest
// may not go on after its syscall, if the call changed RIP. Then this leaves as the code would, from where it was.
// The frame: x29 and x30, the thread, the next RIP, the outer direct call's frame, and the collections before.
#define DIRECT_THREAD 16
#define DIRECT_NEXT 24
#define DIRECT_OUTER 32
#define DIRECT_EPOCH 40
.globl _mast_direct
_mast_direct:
    tbz w8, #31, 1f
    tst w8, #0x7FFFFFFF
    b.ne 1f
    mov x16, #1
    ret
1:  lsr w16, w8, #30
    cmp w16, #1
    b.eq Lfree
    b.lo 3f
    // An export of Mast's that needs no lock either has bit 62 in its row, and 1 to 11 for what it is.
    and w17, w8, #0x3FFFFFFF
    adrp x16, _mast_export_limit@PAGE
    ldr x16, [x16, _mast_export_limit@PAGEOFF]
    cmp x17, x16
    b.hs 3f
    adrp x16, _mast_exports@PAGE
    add x16, x16, _mast_exports@PAGEOFF
    add x16, x16, x17, lsl #5
    ldr x16, [x16, #24]
    lsr x16, x16, #62
    cmp x16, #1
    b.eq Lfree
3:
    stp x29, x30, [sp, #-48]!
    mov x29, sp
    stp x28, x9, [sp, #DIRECT_THREAD]
    // The guest's registers to the thread, as when the code leaves.
    bl _x86_host_spill
    mov x19, x28
    // No collection can run while this thread is in guest code, so the count is the one the code is from.
    bl _x86_code_epoch
    ldr x10, [x19, #CPU_DIRECT_FRAME]
    stp x10, x0, [sp, #DIRECT_OUTER]
    mov x9, sp
    str x9, [x19, #CPU_DIRECT_FRAME]
    // As the syscall instruction does: RCX gets the next RIP and R11 RFLAGS. In a 32-bit program neither changes.
    ldr x9, [x19, #CPU_NARROW]
    cbnz x9, 2f
    ldr x9, [sp, #DIRECT_NEXT]
    str x9, [x19, #RCX]
    ldr x10, [x19, #CPU_FLAGS]
    str x10, [x19, #0x58]
2:
Llocked:
    // As above.
    mov x9, #2
    add x10, x19, #THREAD_IN_GUEST
    stlr x9, [x10]
    bl _mast_guest_lock
    str xzr, [x19, #THREAD_IN_GUEST]
    ldr w22, [x19, #RAX]
    str x22, [x19, #THREAD_EXPORT]
    ldr x9, [x19, #THREAD_PROCESS]
    ldr x9, [x9, #PROCESS_TRACE]
    cbnz x9, Ltrace
    b Lcall

// A function of a bridge's: a game makes a million such calls a second from a dozen threads, so they go
// without the runtime's lock. Whoever stops a thread asks first, with SAFEPOINT, and looks at IN_GUEST after that; this
// says first that it is in guest code again, and looks at SAFEPOINT after that. So one of the two sees the other, and if it
// is this one, it goes the long way, with the lock.
Lfree:
    stp x29, x30, [sp, #-48]!
    mov x29, sp
    stp x28, x9, [sp, #DIRECT_THREAD]
    bl _x86_host_spill
    mov x19, x28
    bl _x86_code_epoch
    ldr x10, [x19, #CPU_DIRECT_FRAME]
    stp x10, x0, [sp, #DIRECT_OUTER]
    mov x9, sp
    str x9, [x19, #CPU_DIRECT_FRAME]
    mov x13, #NARROW_REACH
    ldr x9, [x19, #CPU_NARROW]
    cbnz x9, 1f
    mov x13, #8
    ldr x9, [sp, #DIRECT_NEXT]
    str x9, [x19, #RCX]
    ldr x10, [x19, #CPU_FLAGS]
    str x10, [x19, #0x58]
    // If the innermost run began below on this stack, its function was left by a jump: Labandoned ends it, on the long way.
1:  ldr x9, [x19, #THREAD_FRAME]
    ldr x12, [x19, #RSP]
    ldr x10, [x9, #RECORD_RSP]
    add x11, x10, x13
    cmp x12, x11
    b.hi Lmaybe_left
Lnot_left:
    ldr x9, [x19, #THREAD_PROCESS]
    ldr x9, [x9, #PROCESS_TRACE]
    cbnz x9, Llocked
    // With a tape the thread has the lock already.
    adrp x9, _mast_tape@PAGE
    ldr w9, [x9, _mast_tape@PAGEOFF]
    sub w9, w9, #1
    cmp w9, #1
    b.ls Llocked
    ldr w22, [x19, #RAX]
    // A 32-bit program's mathematics has its arguments on the stack.
    tbz w22, #31, 1f
    ldr x9, [x19, #CPU_NARROW]
    cbnz x9, Llocked
1:  str x22, [x19, #THREAD_EXPORT]
    // All of the thread's registers are there for who sees that it isn't in guest code. An export of Mast's takes a moment only: 2, so that
    // who asks for them waits for its result.
    lsr w9, w22, #31
    lsl x9, x9, #1
    add x10, x19, #THREAD_IN_GUEST
    stlr x9, [x10]
    tbnz w22, #31, Lpure
    mov x0, x19
    and w1, w22, #0x3FFFFFFF
    bl _mast_native_free
    cbnz x0, Llocked
Lfreed:
    mov x9, #1
    str x9, [x19, #THREAD_IN_GUEST]
    dmb ish
    ldr x9, [x19, #THREAD_SAFEPOINT]
    cbnz x9, 1f
Lunstopped:
    bl _x86_code_epoch
    ldr x10, [sp, #DIRECT_EPOCH]
    cmp x0, x10
    b.ne 1f
    ldr x9, [x19, #RIP]
    ldr x10, [sp, #DIRECT_NEXT]
    cmp x9, x10
    b.ne 1f
    ldr x10, [sp, #DIRECT_OUTER]
    str x10, [x19, #CPU_DIRECT_FRAME]
    ldr x28, [sp, #DIRECT_THREAD]
    bl _x86_host_fill
    mov x16, #0
    ldp x29, x30, [sp], #48
    ret
1:  add x10, x19, #THREAD_IN_GUEST
    stlr xzr, [x10]
    bl _mast_runtime_lock
    b _mast_returned

// A run that began on another fiber's stack says nothing.
Lmaybe_left:
    ldr x14, [x19, #THREAD_STACK]
    ldr x15, [x19, #THREAD_STACK + 8]
    cmp x10, x14
    b.lo Lnot_left
    cmp x12, x15
    b.hi Lnot_left
    b Llocked

// Mathematics, which only has registers to do with, SwitchToThread, and what the heaps do with a lock of their own. A result that isn't
// finite may be an error, which the program hears of with the lock: the function is called again.
Lpure:
    and w9, w22, #0x3FFFFFFF
    adrp x23, _mast_exports@PAGE
    add x23, x23, _mast_exports@PAGEOFF
    add x23, x23, x9, lsl #5
    ldr x21, [x23, #8]
    ldr w23, [x23, #24]
    cmp w23, #3
    b.eq 2f
    b.hi Lheap
    ldr d0, [x19, #XMM0]
    ldr d1, [x19, #XMM0 + 16]
    bl _mast_call_host
    fmov x9, d0
    fmov w10, s0
    ubfx x9, x9, #52, #11
    ubfx w10, w10, #23, #8
    add w10, w10, #0x700
    cmp w23, #1
    csel w9, w9, w10, eq
    cmp w9, #0x7FF
    b.eq Llocked
    str q0, [x19, #XMM0]
    b Lfreed
2:  bl _mast_yield
    mov x9, #1
    str x9, [x19, #RAX]
    b Lfreed
Lheap:
    mov x0, x19
    mov w1, w23
    bl _mast_heap
    cmp x0, #2
    b.eq Llocked
    mov x21, x0
    mov x9, #1
    str x9, [x19, #THREAD_IN_GUEST]
    dmb ish
    ldr x9, [x19, #THREAD_SAFEPOINT]
    cbnz x9, 3f
    str x21, [x19, #RAX]
    b Lunstopped
    // It is asked to stop. Who does so may give it other registers, but not before the result is in them.
3:  mov x9, #2
    add x10, x19, #THREAD_IN_GUEST
    stlr x9, [x10]
    bl _mast_runtime_lock
    str x21, [x19, #RAX]
    str xzr, [x19, #THREAD_IN_GUEST]
    b _mast_returned

// From _mast_returned, with the runtime's lock held, and any safepoint passed.
Ldirect_back:
    mov sp, x9
    ldr x10, [sp, #DIRECT_OUTER]
    str x10, [x19, #CPU_DIRECT_FRAME]
    // Back in guest code, as for the run loop; a collection from here on asks this thread to stop first.
    mov x9, #1
    str x9, [x19, #THREAD_IN_GUEST]
    bl _x86_code_epoch
    ldr x10, [sp, #DIRECT_EPOCH]
    cmp x0, x10
    b.ne Ldirect_gone
    ldr x9, [x19, #RIP]
    ldr x10, [sp, #DIRECT_NEXT]
    cmp x9, x10
    b.ne Ldirect_leave
    bl _mast_guest_unlock
    ldr x28, [sp, #DIRECT_THREAD]
    bl _x86_host_fill
    mov x16, #0
    ldp x29, x30, [sp], #48
    ret
Ldirect_gone:
    // The shadow stack has addresses of the code that went.
    mov x0, x19
    bl _x86_shadow_reset
Ldirect_leave:
    bl _mast_guest_unlock
    ldr x28, [sp, #DIRECT_THREAD]
    bl _x86_host_fill
    // Out of the translated code as by a branch that isn't chained, to where the guest goes on: the stack is the
    // translated code's again.
    ldr x9, [x28, #RIP]
    mov x12, #0
    mov x13, #0
    ldp x29, x30, [sp], #48
    b _x86_host_left

// uint64_t mast_span_quick(thread, at, size, need): whether an access of the guest's memory that lies on one page
// may go ahead at once: the page has the bits of `need` (READ 1, WRITE 2), no GUARD (8), and, for a write, no CODE
// (128) of the translator's. 0 sends `GuestMem::span` in `runtime/src/mac.rt` the long way, which also explains a
// refusal. The page table is the one `runtime/src/vm.rt` keeps: a pointer for each 4 GB, then a byte a page.
.globl _mast_span_quick
.p2align 2
_mast_span_quick:
    cbz x2, 1f
    add x9, x1, x2
    sub x9, x9, #1
    eor x10, x9, x1
    cmp x10, #0xFFF
    b.hi 1f
    cmp x9, x1
    b.lo 1f
    lsr x10, x9, #47
    cbnz x10, 1f
    ldr x10, [x0, #CPU_PAGES]
    lsr x11, x1, #32
    ldr x10, [x10, x11, lsl #3]
    cbz x10, 1f
    ubfx x11, x1, #12, #20
    ldrb w10, [x10, x11]
    // The bits it must have and those it must not: GUARD always, CODE for a write.
    tst x3, #2
    mov x11, #8
    mov x12, #(8 | 128)
    csel x11, x12, x11, ne
    orr x11, x11, x3
    and x10, x10, x11
    cmp x10, x3
    cset x0, eq
    ret
1:  mov x0, #0
    ret
