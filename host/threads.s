// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only

// The guest's threads on the host: the runtime's lock, and how a thread begins and ends.
//
// A thread holds the runtime's lock while it runs the runtime's code and lets it go while it runs the guest's, see
// `dispatch.s`, or sleeps, see `runtime/src/mac.rt`. It is an os_unfair_lock, which costs no system call while no
// other thread wants it. Who finds it taken, or wanted by one that has waited its time, goes to `mast_lock_wait` in host/lock.c.

#include "host/state.h"

.text
.p2align 2

// Takes the lock if it is free, nobody's turn and not asked for, and counts that, or goes to `tape` or `mast_lock_wait`. Never by os_unfair_lock_lock: a
// thread that comes too late there by a moment sleeps, and others go before it without end.
.set TAKEN, 4
.set WANTED, 136 // and `asked`, the upper half
.macro TAKE tape
    adrp x0, Lruntime@PAGE
    add x0, x0, Lruntime@PAGEOFF
    ldr w1, [x0]
    ldr w2, [x0, #WANTED]
#ifdef MAST_IOS
    and w2, w2, #0xfff // `sleepers`
#endif
    orr w1, w1, w2
    cbnz w1, 1f
    stp x29, x30, [sp, #-16]!
    mov x29, sp
    bl _os_unfair_lock_trylock
    mov w1, w0
    ldp x29, x30, [sp], #16
    adrp x0, Lruntime@PAGE
    add x0, x0, Lruntime@PAGEOFF
    tbz w1, #0, 1f
    ldr w1, [x0, #TAKEN]
    add w1, w1, #1
    str w1, [x0, #TAKEN]
    ret
    // With a tape the lock is always taken here, and who comes gets the tape's.
1:  adrp x1, _mast_tape@PAGE
    ldr w1, [x1, _mast_tape@PAGEOFF]
    cbz w1, 3f
    b \tape
3:  b _mast_lock_wait
.endm

.globl _mast_runtime_lock
_mast_runtime_lock:
    TAKE _mast_tape_lock

// Where the program's code begins and ends: the lock goes, and comes back. With a tape the thread keeps it, see host/tape.c.
.globl _mast_guest_lock
_mast_guest_lock:
    TAKE _mast_tape_guest_lock
.globl _mast_guest_unlock
_mast_guest_unlock:
    adrp x8, _mast_tape@PAGE
    add x8, x8, _mast_tape@PAGEOFF
    ldr w9, [x8]
    cbz w9, 6f
    b _mast_tape_guest_unlock

// Whom the holder woke is really woken here, once it has let go: a thread that wakes wants the lock first of all, and the
// Mac takes longer to wake it than most calls take. See `mast_wake` in host/share.c.
.globl _mast_runtime_unlock
_mast_runtime_unlock:
    adrp x8, _mast_tape@PAGE
    add x8, x8, _mast_tape@PAGEOFF
    ldr w9, [x8]
    cbz w9, 6f
    b _mast_tape_unlock
6:  ldr w9, [x8, #4]
    cbz w9, Lplain
    b _mast_unlock_waking
.globl _mast_plain_unlock
_mast_plain_unlock:
Lplain:
    adrp x0, Lruntime@PAGE
    add x0, x0, Lruntime@PAGEOFF
    b _os_unfair_lock_unlock

// mast_runtime_for_forked(): in a fork child, which has no other thread of the Windows half: the runtime's lock is as new.
.globl _mast_runtime_for_forked
_mast_runtime_for_forked:
    adrp x0, Lruntime@PAGE
    add x0, x0, Lruntime@PAGEOFF
    mov x1, #0
    mov x2, #0
    stp x1, x2, [x0, #0]
    stp x1, x2, [x0, #16]
    stp x1, x2, [x0, #32]
    stp x1, x2, [x0, #48]
    stp x1, x2, [x0, #64]
    stp x1, x2, [x0, #80]
    stp x1, x2, [x0, #96]
    stp x1, x2, [x0, #112]
    stp x1, x2, [x0, #128]
    stp x1, x2, [x0, #144]
    stp x1, x2, [x0, #160]
    stp x1, x2, [x0, #176]
    stp x1, x2, [x0, #192]
    stp x1, x2, [x0, #208]
    stp x1, x2, [x0, #224]
    stp x1, x2, [x0, #240]
    stp x1, x2, [x0, #256]
    stp x1, x2, [x0, #272]
    stp x1, x2, [x0, #288]
    stp x1, x2, [x0, #304]
    stp x1, x2, [x0, #320]
    stp x1, x2, [x0, #336]
    stp x1, x2, [x0, #352]
    stp x1, x2, [x0, #368]
    ret

// mast_keep_lock(): a tape is there. The lock that costs nothing when nobody has it is taken for good.
.globl _mast_keep_lock
_mast_keep_lock:
    adrp x0, Lruntime@PAGE
    add x0, x0, Lruntime@PAGEOFF
    b _os_unfair_lock_lock

// mast_try_lock(word, value): sets the 64-bit word in memory that processes share from 0 to value, and gives 1, or
// gives 0 if it wasn't 0. It acquires, so what the holder reads comes after.
.globl _mast_try_lock
_mast_try_lock:
    mov x2, #0
    casa x2, x1, [x0]
    cmp x2, #0
    cset x0, eq
    ret

// mast_unlock(word): sets the word to 0, after all that the holder wrote.
.globl _mast_unlock
_mast_unlock:
    stlr xzr, [x0]
    mov x0, #0
    ret

// mast_steal_lock(word, old, value): sets the word from old to value, for a holder whose process ended. 1 if it did.
.globl _mast_steal_lock
_mast_steal_lock:
    mov x3, x1
    casa x3, x2, [x0]
    cmp x3, x1
    cset x0, eq
    ret

// mast_start_thread(records): a detached thread of the host that runs the guest's thread of those records. It
// gives 0, or the error of pthread_create.
.globl _mast_start_thread
_mast_start_thread:
    stp x29, x30, [sp, #-112]!
    mov x29, sp
    str x19, [sp, #16]
    str x0, [sp, #24]
    add x0, sp, #40
    bl _pthread_attr_init
    // The host's stack of a thread: the runtime's frames are large.
    add x0, sp, #40
    mov x1, #0x2000000
    bl _pthread_attr_setstacksize
    // PTHREAD_CREATE_DETACHED.
    add x0, sp, #40
    mov w1, #2
    bl _pthread_attr_setdetachstate
    add x0, sp, #32
    add x1, sp, #40
    adr x2, Lbegin
    ldr x3, [sp, #24]
    bl _pthread_create
    mov w19, w0
    add x0, sp, #40
    bl _pthread_attr_destroy
    mov w0, w19
    ldr x19, [sp, #16]
    ldp x29, x30, [sp], #112
    ret

// What the new thread runs: the memory ordering of x86 for every instruction of it, before any guest code, and
// then the runtime with its lock.
Lbegin:
    stp x29, x30, [sp, #-32]!
    mov x29, sp
    str x19, [sp, #16]
    mov x19, x0
    mov x1, #0
    bl _mast_tape_begin
    mov w0, #1
    bl _thread_set_x86_64_compat
    cbnz w0, Lunordered
#ifndef MAST_IOS
    bl _mast_ec_begin
#endif
    bl _mast_runtime_lock
    mov x0, x19
    bl _mast_thread_main
    brk #1

// One thread without x86's ordering makes all of the process unsound, so it ends.
Lunordered:
    adr x1, Lorder
    mov x2, #(Lorder_end - Lorder)
    mov x0, #2
    bl _write
    mov w0, #126
    bl __exit

// mast_start_watcher(record): a detached thread of the host that runs mast_watch(record), which waits for another
// process to end. It runs no guest code and takes the lock itself. It gives 0, or the error of pthread_create.
.globl _mast_start_watcher
_mast_start_watcher:
    stp x29, x30, [sp, #-112]!
    mov x29, sp
    str x19, [sp, #16]
    str x0, [sp, #24]
    add x0, sp, #40
    bl _pthread_attr_init
    add x0, sp, #40
    mov x1, #0x800000
    bl _pthread_attr_setstacksize
    add x0, sp, #40
    mov w1, #2
    bl _pthread_attr_setdetachstate
    add x0, sp, #32
    add x1, sp, #40
    adr x2, Lwatch
    ldr x3, [sp, #24]
    bl _pthread_create
    mov w19, w0
    add x0, sp, #40
    bl _pthread_attr_destroy
    mov w0, w19
    ldr x19, [sp, #16]
    ldp x29, x30, [sp], #112
    ret

Lwatch:
    stp x29, x30, [sp, #-32]!
    mov x29, sp
    str x0, [sp, #16]
    mov x1, #1
    bl _mast_tape_begin
    ldr x0, [sp, #16]
    bl _mast_watch
    bl _mast_tape_done
    mov x0, #0
    ldp x29, x30, [sp], #32
    ret

// mast_end_thread(): lets go of the lock and ends the thread of the host. Its stacks stay with the process.
.globl _mast_end_thread
_mast_end_thread:
    stp x29, x30, [sp, #-16]!
    mov x29, sp
    bl _mast_runtime_unlock
    mov x0, #0
    bl _pthread_exit
    brk #1

Lorder:
    .ascii "mast: a new thread can't have the memory ordering of x86, so the process ends.\n"
Lorder_end:

.data
// A `struct mast_lock` of host/lock.h, whose three parts are alone in their lines of the cache.
.p2align 7
Lruntime: .space 3 * 128
// Whether a tape records or plays, see host/tape.c: then its lock is the runtime's.
.globl _mast_tape
_mast_tape: .long 0
// How many threads the holder of the lock wakes when it lets go, see host/share.c.
.globl _mast_waking
_mast_waking: .long 0
.p2align 7
