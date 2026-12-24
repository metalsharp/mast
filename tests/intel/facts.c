// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// facts.c: what an x86-64 process under Rosetta 2 gets from the Mac, for the build that docs/rosetta.md is about. Each line is
// one question and what came out.
//
//   clang -target x86_64-apple-macos15.0 -O1 -mavx2 facts.c -o facts -Wl,-pagezero_size,0x1000 -Wl,-no_pie -Wl,-image_base,0x200000000

#include <architecture/i386/table.h>
#include <errno.h>
#include <i386/user_ldt.h>
#include <mach/mach.h>
#include <mach/mach_time.h>
#include <pthread.h>
#include <signal.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/ucontext.h>
#include <unistd.h>

static uint64_t self_base, block[4096] __attribute__((aligned(4096)));
static inline uint64_t gs_word(uint64_t at) { uint64_t v; __asm__ volatile("movq %%gs:(%1),%0" : "=r"(v) : "r"(at)); return v; }
static inline void set_gs(uint64_t b) { uint64_t r; __asm__ volatile("syscall" : "=a"(r) : "a"(0x3000003), "D"(b) : "rcx", "r11", "memory"); }
static double ns(uint64_t t) { static mach_timebase_info_data_t i; if (!i.denom) mach_timebase_info(&i); return (double)t * i.numer / i.denom; }

// What a signal came with. The handler stands in assembly, as its first instructions may not use gs.
static volatile uint64_t seen, was_gs, number, trap, error, address, rip, flags, cs, rax, skip, saved_rcx, saved_r11;
static ucontext_t *last;
static int nx;
__attribute__((used)) static void heard(int n, siginfo_t *info, ucontext_t *u) {
    seen++; number = n; trap = u->uc_mcontext->__es.__trapno; error = u->uc_mcontext->__es.__err; address = u->uc_mcontext->__es.__faultvaddr;
    rip = u->uc_mcontext->__ss.__rip; flags = u->uc_mcontext->__ss.__rflags; cs = u->uc_mcontext->__ss.__cs; rax = u->uc_mcontext->__ss.__rax;
    saved_rcx = u->uc_mcontext->__ss.__rcx; saved_r11 = u->uc_mcontext->__ss.__r11;
    last = u;
    if (nx) { u->uc_mcontext->__ss.__rip = *(uint64_t *)u->uc_mcontext->__ss.__rsp; u->uc_mcontext->__ss.__rsp += 8; return; }
    if (skip == 1000) u->uc_mcontext->__ss.__rflags &= ~0x100ull;
    else u->uc_mcontext->__ss.__rip += skip;
}
__asm__(".text\n.globl _handler\n_handler:\n push %rbx\n push %rdi\n push %rsi\n push %rdx\n mov %gs:0,%rbx\n mov %rbx,_was_gs(%rip)\n mov _self_base(%rip),%rdi\n mov $0x3000003,%eax\n syscall\n"
        " pop %rdx\n pop %rsi\n pop %rdi\n call _heard\n mov _give_gs(%rip),%rdi\n test %rdi,%rdi\n jz 1f\n mov $0x3000003,%eax\n syscall\n1: pop %rbx\n ret\n");
uint64_t give_gs;
extern void handler(int, siginfo_t *, void *);

static void tell(const char *what) {
    if (!seen) { printf("%-34s no signal\n", what); return; }
    printf("%-34s signal %llu, trap %llu, error %llx, address %llx, cs %llx, rax %llx, gs:0 was %s\n", what, number, trap, error, address, cs, rax, was_gs == 0xB10C ? "the guest's" : "the Mac's");
    seen = 0;
}

static uint8_t *code;
static uint64_t run(const char *bytes, size_t n, uint64_t a) {
    memcpy(code, bytes, n);
    return ((uint64_t(*)(uint64_t))code)(a);
}
#define TRY(what, bytes, jump, a) do { skip = jump; uint64_t r = run(bytes, sizeof bytes - 1, a); tell(what); (void)r; } while (0)

static volatile int spins;
static void *spin(void *x) {
    set_gs((uint64_t)block);
    __asm__ volatile("movl $1,%0\n1: cmpl $1,%0\n je 1b\n" : "+m"(spins));
    set_gs(*(uint64_t *)x);
    return NULL;
}

int main(void) {
    setvbuf(stdout, 0, _IONBF, 0);
    uint64_t me = gs_word(0);
    for (int x = 0; x < 4096 && !self_base; x += 8) if (*(uint64_t *)(me + x) == me) self_base = me + x;
    printf("gs base: pthread_self() + %llx\n", self_base - me);
    block[0] = 0xB10C;
    code = mmap(0, 65536, 7, MAP_PRIVATE | MAP_ANON, -1, 0);
    stack_t s = { .ss_sp = malloc(65536), .ss_size = 65536 };
    sigaltstack(&s, 0);
    struct sigaction act = { .sa_sigaction = (void *)handler, .sa_flags = SA_SIGINFO | SA_ONSTACK };
    sigfillset(&act.sa_mask);
    int all[] = { SIGILL, SIGTRAP, SIGFPE, SIGSEGV, SIGBUS, SIGEMT, SIGSYS };
    for (int i = 0; i < 7; i++) sigaction(all[i], &act, 0);

    // System calls that the Mac has not, as Windows' programs make them.
    TRY("syscall, eax 55h", "\xb8\x55\0\0\0\x0f\x05\xc3", 0, 0);
    TRY("syscall, eax 1055h", "\xb8\x55\x10\0\0\x0f\x05\xc3", 0, 0);
    TRY("syscall, eax 80000055h", "\xb8\x55\0\0\x80\x0f\x05\xc3", 0, 0);

    // With the guest's gs, and back.
    printf("-- with the guest's gs\n");
#define GUEST(what, bytes, jump, a) do { skip = jump; memcpy(code, bytes, sizeof bytes - 1); uint64_t r, f = (uint64_t)code; give_gs = (uint64_t)block; set_gs(give_gs); \
        __asm__ volatile("call *%1" : "=a"(r) : "r"(f), "D"((uint64_t)a) : "rcx", "rdx", "rsi", "r8", "r9", "r10", "r11", "memory", "cc"); \
        uint64_t g; __asm__ volatile("movq %%gs:0,%0" : "=r"(g)); set_gs(self_base); give_gs = 0; tell(what); if (g != 0xB10C) printf("    gs was lost\n"); } while (0)
    void *none = mmap(0, 4096, 0, MAP_PRIVATE | MAP_ANON, -1, 0), *ro = mmap(0, 4096, 1, MAP_PRIVATE | MAP_ANON, -1, 0), *rw = mmap(0, 4096, 3, MAP_PRIVATE | MAP_ANON, -1, 0);
    printf("none %p, read only %p, no code %p\n", none, ro, rw);
    GUEST("read of no page's memory", "\x48\x8b\x07\xc3", 3, none);
    GUEST("write to a page to read", "\x48\x89\x07\xc3", 3, ro);
    GUEST("read at 8", "\x48\x8b\x07\xc3", 3, 8);
    GUEST("read of a wrong address", "\x48\x8b\x07\xc3", 3, 0x1234567890ABCDEF);
    GUEST("aligned move, not aligned", "\x0f\x28\x07\xc3", 3, (uint64_t)rw + 8);
    GUEST("syscall, eax 55h", "\xb8\x55\0\0\0\x0f\x05\xc3", 0, 0); printf("    rip %llx after the start, rcx %llx, r11 %llx\n", rip - (uint64_t)code, saved_rcx, saved_r11);
    GUEST("ud2", "\x0f\x0b\xc3", 2, 0);
    GUEST("int3", "\xcc\xc3", 0, 0); printf("    rip %llx after the start\n", rip - (uint64_t)code);
    GUEST("int 2Dh", "\xcd\x2d\xc3", 2, 0);
    GUEST("int 2Eh", "\xcd\x2e\xc3", 2, 0);
    GUEST("int 29h", "\xcd\x29\xc3", 2, 0);
    GUEST("hlt", "\xf4\xc3", 1, 0);
    GUEST("in al, dx", "\xec\xc3", 1, 0);
    GUEST("division by 0", "\x31\xc9\x31\xd2\x48\xf7\xf1\xc3", 3, 0);
    GUEST("division overflow", "\xba\x05\0\0\0\xb9\x01\0\0\0\xf7\xf1\xc3", 2, 0);
    GUEST("rdtsc", "\x0f\x31\xc3", 2, 0);
    GUEST("rdpmc", "\x0f\x33\xc3", 2, 0);
    GUEST("mov from cr0", "\x0f\x20\xc0\xc3", 3, 0);
    // After an instruction that Rosetta doesn't know, its page stays protected: the next write there is a SIGBUS that the program gets.
    code += 4096;
    {
        uint32_t open = 0x1D80, after; volatile float one = 1, zero = 0; skip = 4;
        __asm__ volatile("ldmxcsr %1\n movss %2,%%xmm0\n divss %3,%%xmm0\n stmxcsr %0" : "=m"(after) : "m"(open), "m"(one), "m"(zero) : "xmm0");
        tell("divss by 0, not masked"); printf("    mxcsr after it %x\n", after); open = 0x1F80; __asm__ volatile("ldmxcsr %0" : : "m"(open));
    }
    // One step: pushfq; or dword [rsp],100h; popfq; nop; nop; ret
    skip = 1000;
    GUEST("one step", "\x9c\x81\x0c\x24\0\x01\0\0\x9d\x90\x90\xc3", 1000, 0); printf("    rip %llx after the start\n", rip - (uint64_t)code);
    // Code in memory that isn't for code: the return address is on the stack still.
    *(uint8_t *)rw = 0xC3; memcpy(code, "\xff\xd7\xc3", 3); skip = 0; nx = 1; give_gs = 0;
    ((void (*)(void *))code)(rw); nx = 0; tell("a call into memory to write"); printf("    rip was the called address: %s\n", rip == (uint64_t)rw ? "yes" : "no");

    // A signal that another thread sends, while this one runs guest code.
    pthread_t t; uint64_t base = 0;
    pthread_create(&t, 0, spin, &base); base = (uint64_t)t + (self_base - me);
    while (!spins) usleep(100);
    uint64_t keep = self_base; self_base = base; give_gs = (uint64_t)block; skip = 0; seen = 0;
    uint64_t a = mach_absolute_time(); pthread_kill(t, SIGEMT); while (!seen) {} uint64_t b = mach_absolute_time();
    usleep(1000); spins = 2; pthread_join(t, 0); self_base = keep; give_gs = 0;
    printf("a thread in guest code was stopped after %.0f ns\n", ns(b - a)); tell("sent to a thread");

    // What a thread can say of another.
    printf("-- threads by Mach\n");
    spins = 0; pthread_create(&t, 0, spin, &base); base = (uint64_t)t + (self_base - me); while (!spins) usleep(100);
    thread_act_t port = pthread_mach_thread_np(t); x86_thread_state64_t st; mach_msg_type_number_t n = x86_THREAD_STATE64_COUNT;
    kern_return_t k1 = thread_suspend(port), k2 = thread_get_state(port, x86_THREAD_STATE64, (thread_state_t)&st, &n);
    printf("suspend %d, get_state %d, rip %llx (loop near %p)\n", k1, k2, st.__rip, (void *)spin);
    kern_return_t k3 = thread_set_state(port, x86_THREAD_STATE64, (thread_state_t)&st, n); printf("set_state %d\n", k3); thread_resume(port); spins = 2; pthread_join(t, 0);

    printf("-- vectors\n");
    uint64_t v[4] = {1, 2, 3, 4}, w[4] = {0};
    __asm__ volatile("vmovdqu %1,%%ymm0\n vpaddq %%ymm0,%%ymm0,%%ymm1\n vmovdqu %%ymm1,%0\n vzeroupper" : "=m"(w) : "m"(v) : "xmm0", "xmm1"); tell("AVX2");
    printf("%llu %llu %llu %llu\n", w[0], w[1], w[2], w[3]);
    uint32_t r[4]; for (uint32_t leaf = 0; leaf < 8; leaf++) { __asm__ volatile("cpuid" : "=a"(r[0]), "=b"(r[1]), "=c"(r[2]), "=d"(r[3]) : "a"(leaf), "c"(0)); if (leaf == 0 || leaf == 1 || leaf == 7) printf("cpuid %u: %08x %08x %08x %08x\n", leaf, r[0], r[1], r[2], r[3]); }
    __asm__ volatile("xgetbv" : "=a"(r[0]), "=d"(r[1]) : "c"(0)); printf("xgetbv %x\n", r[0]);

    printf("-- the instructions for gs's base\n");
    TRY("rdgsbase", "\xf3\x48\x0f\xae\xc8\xc3", 5, 0);
    code += 4096;
    TRY("wrgsbase", "\xf3\x48\x0f\xae\xdf\xc3", 5, self_base);

    printf("-- slots of the Mac's own block at gs\n");
    for (int i = 0; i < 48; i++) if (gs_word(8 * i)) printf("  gs:[%x] %llx\n", 8 * i, gs_word(8 * i));
    return 0;
}
