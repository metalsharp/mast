// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only

// A thread's registers in the shapes that Linux gives them: for debuggers, and in the frame that a signal's handler
// finds on its stack. The layouts are those of the x86-64 System V ABI and of XSAVE in the SDM, 1 13.4.
#include <string.h>
#include "linux.h"

// What a program can change of RFLAGS: CF PF AF ZF SF TF DF OF NT AC ID. Interrupts are always on, and bit 1 is 1.
#define FLAGS_OWN 0x244DD5ull
#define FLAGS_ALWAYS 0x202ull
#define FLAG_TRAP 0x100ull
#define FLAG_DOWN 0x400ull
#define CODE_SELECTOR 0x33
#define STACK_SELECTOR 0x2B

struct saved { // XSAVE's area with x87, SSE and the upper halves of AVX's registers, and what Linux has after it
    struct lx_user_fpregs old;
    uint64_t parts, packed, none[6];
    uint8_t uppers[16][16];
    uint32_t end;
} __attribute__((packed));
#define SAVED_SIZE (offsetof(struct saved, end))
_Static_assert(offsetof(struct saved, uppers) == 576 && offsetof(struct saved, end) == 832, "XSAVE");

static struct thread *of(lkd_task *task) { return lkd_task_engine_data(task); }

// A thread's registers are in its state unless it runs. It never runs translated code while it is in LKD.
static struct thread *still(lkd_task *task) {
    struct thread *t = of(task);
    return t && (t == linux_self() || !atomic_load(&t->running)) ? t : NULL;
}

int registers_get(lkd_task *task, lkd_regs *out) {
    struct thread *t = still(task);
    if (!t) return -LX_ESRCH;
    const uint64_t *r = t->cpu;
    *out = (lkd_regs){
        .r15 = r[15], .r14 = r[14], .r13 = r[13], .r12 = r[12], .rbp = r[RBP], .rbx = r[RBX], .r11 = r[11], .r10 = r[10], .r9 = r[9], .r8 = r[8],
        .rax = r[RAX], .rcx = r[RCX], .rdx = r[RDX], .rsi = r[RSI], .rdi = r[RDI], .orig_rax = t->call,
        .rip = WORD(t, CPU_RIP), .cs = CODE_SELECTOR, .eflags = WORD(t, CPU_FLAGS) | FLAGS_ALWAYS, .rsp = r[RSP], .ss = STACK_SELECTOR,
        .fs_base = WORD(t, CPU_FS), .gs_base = WORD(t, CPU_GS),
    };
    return 0;
}

int registers_set(lkd_task *task, const lkd_regs *in) {
    struct thread *t = still(task);
    if (!t) return -LX_ESRCH;
    uint64_t *r = t->cpu;
    r[15] = in->r15, r[14] = in->r14, r[13] = in->r13, r[12] = in->r12, r[RBP] = in->rbp, r[RBX] = in->rbx, r[11] = in->r11, r[10] = in->r10;
    r[9] = in->r9, r[8] = in->r8, r[RAX] = in->rax, r[RCX] = in->rcx, r[RDX] = in->rdx, r[RSI] = in->rsi, r[RDI] = in->rdi, r[RSP] = in->rsp;
    t->call = in->orig_rax;
    WORD(t, CPU_RIP) = in->rip;
    WORD(t, CPU_FLAGS) = (in->eflags & FLAGS_OWN) | FLAGS_ALWAYS;
    WORD(t, CPU_FS) = in->fs_base;
    WORD(t, CPU_GS) = in->gs_base;
    return 0;
}

// x87's registers are in the state by their numbers, and in the area from the top of the stack on.
static void save(struct thread *t, struct saved *to) {
    memset(to, 0, sizeof *to);
    to->old.cwd = (uint16_t)WORD(t, CPU_X87_CONTROL);
    to->old.swd = (uint16_t)WORD(t, CPU_X87_STATUS);
    to->old.ftw = (uint16_t)WORD(t, CPU_X87_TAGS);
    to->old.mxcsr = (uint32_t)WORD(t, CPU_MXCSR);
    to->old.mxcr_mask = 0xFFFF;
    uint64_t top = WORD(t, CPU_X87_STATUS) >> 11 & 7;
    for (uint64_t i = 0; i < 8; i++) memcpy((char *)to->old.st_space + i * 16, (char *)t->cpu + CPU_X87 + ((top + i) & 7) * 16, 10);
    memcpy(to->old.xmm_space, (char *)t->cpu + CPU_VECTORS, 256);
    memcpy(to->uppers, (char *)t->cpu + CPU_UPPERS, 256);
    to->parts = 7;
}

static void restore(struct thread *t, const struct saved *from, uint64_t parts) {
    if (parts & 1) {
        WORD(t, CPU_X87_CONTROL) = from->old.cwd;
        WORD(t, CPU_X87_STATUS) = from->old.swd;
        WORD(t, CPU_X87_TAGS) = from->old.ftw & 0xFF;
        WORD(t, CPU_X87_FORMS) = 0;
        uint64_t top = from->old.swd >> 11 & 7;
        memset((char *)t->cpu + CPU_X87, 0, 128);
        for (uint64_t i = 0; i < 8; i++) memcpy((char *)t->cpu + CPU_X87 + ((top + i) & 7) * 16, (const char *)from->old.st_space + i * 16, 10);
    }
    if (parts & 2) memcpy((char *)t->cpu + CPU_VECTORS, from->old.xmm_space, 256);
    if (parts & 6) WORD(t, CPU_MXCSR) = from->old.mxcsr & 0xFFFF;
    if (parts & 4) memcpy((char *)t->cpu + CPU_UPPERS, from->uppers, 256);
}

// As the kernel starts a program, and as a handler finds them.
static void reset_float(struct thread *t) {
    struct saved none = {.old = {.cwd = 0x37F, .mxcsr = 0x1F80}};
    restore(t, &none, 7);
}

void registers_reset(struct thread *t) {
    memset(t->cpu, 0, CPU_WORDS * 8);
    WORD(t, CPU_FLAGS) = FLAGS_ALWAYS;
    WORD(t, CPU_PAGES) = pages_state()[CPU_PAGES / 8];
    WORD(t, CPU_OPCODES) = (uint64_t)x86_opcodes;
    WORD(t, CPU_FORMS) = (uint64_t)x86_forms;
    t->call = ~0ull;
    reset_float(t);
}

int registers_get_float(lkd_task *task, int kind, void *to, size_t *size) {
    struct thread *t = still(task);
    if (!t) return -LX_ESRCH;
    if (kind != LKD_FP_FXSAVE && kind != LKD_FP_XSAVE) return -LX_EINVAL;
    struct saved all;
    save(t, &all);
    size_t whole = kind == LKD_FP_FXSAVE ? sizeof all.old : SAVED_SIZE;
    // What the kernel can save is said in the bytes that the old form leaves to programs.
    if (kind == LKD_FP_XSAVE) all.old.padding[12] = 7;
    memcpy(to, &all, *size < whole ? *size : whole);
    *size = whole;
    return 0;
}

int registers_set_float(lkd_task *task, int kind, const void *from, size_t size) {
    struct thread *t = still(task);
    if (!t) return -LX_ESRCH;
    struct saved all = {0};
    if (kind == LKD_FP_FXSAVE ? size != sizeof all.old : kind != LKD_FP_XSAVE || size < SAVED_SIZE) return -LX_EINVAL;
    memcpy(&all, from, kind == LKD_FP_FXSAVE ? sizeof all.old : SAVED_SIZE);
    if (all.old.mxcsr & ~0xFFFFu) return -LX_EINVAL;
    restore(t, &all, kind == LKD_FP_FXSAVE ? 3 : all.parts & 7);
    return 0;
}

int frame_build(lkd_task *task, const lkd_delivery *d) {
    struct thread *t = of(task);
    uint64_t *r = t->cpu, flags = WORD(t, CPU_FLAGS) | FLAGS_ALWAYS;
    // A function may have data in the 128 bytes below its stack pointer.
    uint64_t at = d->use_altstack ? d->altstack.ss_sp + d->altstack.ss_size : r[RSP] - LX_RED_ZONE;
    uint64_t numbers = (at - sizeof(struct saved)) & ~63ull;
    // The handler starts as a function that was called: its stack pointer and 8 is a multiple of 16.
    at = ((numbers - sizeof(struct lx_rt_sigframe)) & ~15ull) - 8;

    struct saved area;
    save(t, &area);
    struct lx_fpx_sw_bytes more = {.magic1 = LX_FP_XSTATE_MAGIC1, .extended_size = sizeof area, .xfeatures = 7, .xstate_size = SAVED_SIZE};
    memcpy(&area.old.padding[12], &more, sizeof more);
    area.end = LX_FP_XSTATE_MAGIC2;

    struct lx_rt_sigframe frame = {0};
    _Static_assert(sizeof frame == 440, "rt_sigframe");
    frame.pretcode = d->flags & LX_SA_RESTORER ? d->restorer : 0;
    frame.uc.uc_flags = 7; // an XSAVE area, and SS that is kept and put back
    frame.uc.uc_stack = d->altstack;
    frame.uc.uc_sigmask = d->old_mask;
    struct lx_sigcontext *c = &frame.uc.uc_mcontext;
    c->r8 = r[8], c->r9 = r[9], c->r10 = r[10], c->r11 = r[11], c->r12 = r[12], c->r13 = r[13], c->r14 = r[14], c->r15 = r[15];
    c->rdi = r[RDI], c->rsi = r[RSI], c->rbp = r[RBP], c->rbx = r[RBX], c->rdx = r[RDX], c->rax = r[RAX], c->rcx = r[RCX], c->rsp = r[RSP];
    c->rip = WORD(t, CPU_RIP);
    c->eflags = flags;
    c->cs = CODE_SELECTOR, c->ss = STACK_SELECTOR;
    c->err = t->error, c->trapno = t->trap, c->cr2 = t->at;
    c->oldmask = d->old_mask;
    c->fpstate = numbers;
    frame.info = d->info;
    if (lkd_user_write(numbers, &area, sizeof area) || lkd_user_write(at, &frame, sizeof frame)) return -LX_EFAULT;

    r[RSP] = at;
    r[RDI] = (uint64_t)d->signo;
    r[RSI] = at + offsetof(struct lx_rt_sigframe, info);
    r[RDX] = at + offsetof(struct lx_rt_sigframe, uc);
    r[RAX] = 0;
    WORD(t, CPU_RIP) = d->handler;
    WORD(t, CPU_FLAGS) = flags & ~(FLAG_TRAP | FLAG_DOWN);
    reset_float(t);
    return 0;
}

int frame_restore(lkd_task *task, uint64_t *mask, struct lx_stack_t *stack) {
    struct thread *t = of(task);
    struct lx_rt_sigframe frame;
    // The handler's `ret` took the first word.
    if (lkd_user_read(t->cpu[RSP] - 8, &frame, sizeof frame)) return -LX_EFAULT;
    const struct lx_sigcontext *c = &frame.uc.uc_mcontext;
    struct saved area = {0};
    if (c->fpstate) {
        if (lkd_user_read(c->fpstate, &area.old, sizeof area.old)) return -LX_EFAULT;
        struct lx_fpx_sw_bytes more;
        memcpy(&more, &area.old.padding[12], sizeof more);
        uint64_t parts = 3;
        if (more.magic1 == LX_FP_XSTATE_MAGIC1 && more.xstate_size >= SAVED_SIZE) {
            if (lkd_user_read(c->fpstate + sizeof area.old, &area.parts, SAVED_SIZE - sizeof area.old)) return -LX_EFAULT;
            parts = area.parts & 7;
        }
        if (area.old.mxcsr & ~0xFFFFu) return -LX_EFAULT;
        // A part that the area says is not in it is as a program starts with it.
        reset_float(t);
        restore(t, &area, parts);
    } else reset_float(t);
    uint64_t *r = t->cpu;
    r[8] = c->r8, r[9] = c->r9, r[10] = c->r10, r[11] = c->r11, r[12] = c->r12, r[13] = c->r13, r[14] = c->r14, r[15] = c->r15;
    r[RDI] = c->rdi, r[RSI] = c->rsi, r[RBP] = c->rbp, r[RBX] = c->rbx, r[RDX] = c->rdx, r[RAX] = c->rax, r[RCX] = c->rcx, r[RSP] = c->rsp;
    WORD(t, CPU_RIP) = c->rip;
    WORD(t, CPU_FLAGS) = (c->eflags & FLAGS_OWN) | FLAGS_ALWAYS;
    t->call = ~0ull;
    *mask = frame.uc.uc_sigmask;
    *stack = frame.uc.uc_stack;
    return 0;
}
