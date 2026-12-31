// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only

// mast-linux [--root FOLDER [--read-only]] [--share PATH[=FOLDER]]... [--folder PATH] [--set NAME=VALUE]... PROGRAM [ARGUMENT]...
//
// Runs an x86-64 Linux program. Each of its processes is one of the Mac's, and each of its threads too. The program sees
// FOLDER as its root, and PATH there is the Mac's FOLDER.
#include <dispatch/dispatch.h>
#include <dlfcn.h>
#include <errno.h>
#include <fcntl.h>
#include <mach-o/dyld.h>
#include <signal.h>
#include <spawn.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <limits.h>
#include <sys/event.h>
#include <sys/mman.h>
#include <unistd.h>
#include "linux.h"
#ifdef MAST_LINUX_HALF
#include "windows/half.h"
#endif
#include "calls.h"
#include "task.h"
#include "mm.h"
#include "lkd_mm_watch.h"
#include "vfs.h"
#include "fd.h"
#include "../src/lkd/lkd/src/fs/lkd_fs.h"
#include "../src/lkd/lkd/src/procfs/lkd_procfs.h"

extern char **environ;
int lkd_fsctx_restore(lkd_task *t, const char *cwd, const char *root, uint32_t umask);

uint64_t x86_wants_collect(void);
uint64_t x86_collect(uint64_t *state);
void x86_host_lock(void);
void x86_host_unlock(void);
void x86_host_forked(void);

// What stops a system call that waits. Nothing of the Mac's sends it.
#define KICK SIGUSR2

static _Thread_local struct thread *self;
struct thread *linux_self(void) { return self; }

void linux_end(int status, const char *format, ...) {
    va_list list;
    va_start(list, format);
    fputs("mast: ", stderr);
    vfprintf(stderr, format, list);
    fputc('\n', stderr);
    _exit(status);
}

// All threads, and the pause of all of them in which translations are dropped, see x86_collect.
static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t change = PTHREAD_COND_INITIALIZER;
static struct thread *threads, *spare;
static _Atomic int pausing;

static struct thread *thread_new(void) {
    pthread_mutex_lock(&lock);
    struct thread *t = spare;
    if (t) spare = t->next;
    pthread_mutex_unlock(&lock);
    if (!t) {
        t = mmap(NULL, sizeof *t, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANON, -1, 0);
        if (t == MAP_FAILED) return NULL;
    }
    memset(t, 0, sizeof *t);
    registers_reset(t);
    return t;
}
static void thread_add(struct thread *t) {
    pthread_mutex_lock(&lock);
    t->next = threads;
    threads = t;
    pthread_mutex_unlock(&lock);
}
// Its memory stays, for the next thread: who stops threads may still look at it.
static void thread_remove(struct thread *t) {
    pthread_mutex_lock(&lock);
    for (struct thread **p = &threads; *p; p = &(*p)->next) if (*p == t) { *p = t->next; break; }
    t->next = spare;
    spare = t;
    pthread_mutex_unlock(&lock);
}

struct lkd_fdobj *threads_file(int file) {
    // Any thread's task will do, as they share the files.
    pthread_mutex_lock(&lock);
    struct lkd_fdobj *o = threads ? lkd_fd_get(threads->task, file, NULL) : NULL;
    pthread_mutex_unlock(&lock);
    return o;
}

static uint64_t run(struct thread *t) {
    for (;;) {
        atomic_store(&t->running, 1);
        if (!atomic_load(&pausing)) break;
        atomic_store(&t->running, 0);
        pthread_mutex_lock(&lock);
        pthread_cond_broadcast(&change);
        while (atomic_load(&pausing)) pthread_cond_wait(&change, &lock);
        pthread_mutex_unlock(&lock);
    }
    WORD(t, CPU_BOUND) = lkd_task_affinity(t->task);
    uint64_t stop = x86_run(t->cpu, 0);
    atomic_store(&t->running, 0);
    if (atomic_load(&pausing)) {
        pthread_mutex_lock(&lock);
        pthread_cond_broadcast(&change);
        pthread_mutex_unlock(&lock);
    }
    return stop;
}

static void stop_at_branch(struct thread *t) { __atomic_store_n(&WORD(t, CPU_SAFEPOINT), 1, __ATOMIC_SEQ_CST); }

// With the lock.
static void pause_all(struct thread *but) {
    atomic_store(&pausing, 1);
    for (struct thread *o = threads; o; o = o->next) if (o != but) stop_at_branch(o);
    for (struct thread *o = threads; o; o = o->next) while (atomic_load(&o->running)) pthread_cond_wait(&change, &lock);
}
static void go_on(void) {
    atomic_store(&pausing, 0);
    pthread_cond_broadcast(&change);
}
#ifdef MAST_LINUX_HALF
// The Windows half's threads have to stand too, so that half does it, see `half_pause`.
static void (*half_collect)(void);
static void collect(struct thread *t) { half_collect(); }
#else
static void collect(struct thread *t) {
    pthread_mutex_lock(&lock);
    if (x86_wants_collect()) {
        pause_all(t);
        x86_collect(t->cpu);
        go_on();
    }
    pthread_mutex_unlock(&lock);
}
#endif

static const struct linux_graphics *graphics;
static char program[4096];

static _Noreturn void thread_end(struct thread *t) {
    int status = 0;
    lkd_task *task = t->task;
    thread_remove(t);
    if (lkd_task_release(task, &status)) {
        if (graphics) graphics->end();
        fflush(NULL);
        _exit(status);
    }
    pthread_exit(NULL);
}

static void signals(struct thread *t) {
    while (lkd_signal_pending(t->task)) {
        int r = lkd_signal_next(t->task);
        if (r < 0) thread_end(t);
        if (!r) break;
    }
}

static void fault(struct thread *t, int signal, int code, uint64_t at, uint64_t trap, uint64_t error) {
    t->trap = trap, t->error = error, t->at = trap == 14 ? at : 0;
    lkd_fault(t->task, signal, code, at, error, trap);
}

static void access_fault(struct thread *t) {
    uint64_t at = WORD(t, CPU_FAULT_AT), kind = WORD(t, CPU_FAULT_KIND);
    if (graphics && kind == 8 && at == WORD(t, CPU_RIP) && graphics->method(t->cpu, at)) return;
    if (graphics && kind != 8 && pages_native(at, kind == 1)) return;
    // An address that no table can have is no page's.
    if ((uint64_t)((int64_t)(at << 16) >> 16) != at) { fault(t, LX_SIGSEGV, LX_SI_KERNEL, 0, 13, 0); return; }
    struct lkd_vma_info page;
    int mapped = !lkd_mm_find(t->task->mm, at, 0, &page);
    uint32_t needs = kind == 1 ? LX_PROT_WRITE : kind == 8 ? LX_PROT_EXEC : LX_PROT_READ | LX_PROT_WRITE | LX_PROT_EXEC;
    if (mapped && page.prot & needs) {
        if (lkd_mm_past_end(t->task->mm, at)) { fault(t, LX_SIGBUS, 2, at, 14, 4 | (kind == 1 ? 2 : 0) | (kind == 8 ? 0x10 : 0)); return; }
        // Code that has to be watched first, a file that has grown, or another thread gave the page its rights meanwhile. An
        // instruction that never gets on would be a mistake of ours, and the program hears of that.
        if (t->tries++ < 1000 || t->tried != at) {
            if (t->tried != at) t->tries = 0;
            t->tried = at;
            if (kind != 8 || !pages_arm(at)) lkd_mm_tell_again(t->task->mm, at & ~0xFFFull, 0x1000);
            return;
        }
    }
    uint64_t error = 4 | (kind == 1 ? 2 : 0) | (kind == 8 ? 0x10 : 0) | (mapped && page.prot ? 1 : 0);
    fault(t, LX_SIGSEGV, mapped ? LX_SEGV_ACCERR : LX_SEGV_MAPERR, at, 14, error);
}

// Which of the marks that count is the reason, in the order in which Linux looks.
static int float_reason(uint64_t marks) {
    return marks & 1 ? 7 : marks & 4 ? 3 : marks & 8 ? 4 : marks & 0x12 ? 5 : marks & 0x20 ? 6 : 0;
}

static void stopped(struct thread *t, uint64_t stop) {
    uint64_t rip = WORD(t, CPU_RIP);
    t->call = ~0ull;
    switch (stop) {
    case STOP_SAFEPOINT:
        __atomic_store_n(&WORD(t, CPU_SAFEPOINT), 0, __ATOMIC_SEQ_CST);
        break;
    case STOP_ENOUGH: break;
    case STOP_ACCESS: access_fault(t); break;
    case STOP_ILLEGAL: fault(t, LX_SIGILL, 2, rip, 6, 0); break;
    case STOP_PRIVILEGED:
    case STOP_PROTECTION: fault(t, LX_SIGSEGV, LX_SI_KERNEL, 0, 13, 0); break;
    case STOP_DIVIDE: fault(t, LX_SIGFPE, 1, rip, 0, 0); break;
    case STOP_BREAKPOINT: fault(t, LX_SIGTRAP, LX_SI_KERNEL, 0, 3, 0); break;
    case STOP_SINGLE_STEP: fault(t, LX_SIGTRAP, 2, rip, 1, 0); break;
    case STOP_FLOAT: {
        uint64_t m = WORD(t, CPU_MXCSR);
        fault(t, LX_SIGFPE, float_reason(m & ~(m >> 7) & 0x3F), rip, 19, 0);
        break;
    }
    case STOP_X87: fault(t, LX_SIGFPE, float_reason(WORD(t, CPU_X87_STATUS) & ~WORD(t, CPU_X87_CONTROL) & 0x3F), rip, 16, 0); break;
    case STOP_INTERRUPT:
        // `int n` has two bytes, and the kernel sees the fault at its start.
        WORD(t, CPU_RIP) = rip - 2;
        fault(t, LX_SIGSEGV, LX_SI_KERNEL, 0, 13, WORD(t, CPU_FAULT_AT) << 3 | 2);
        break;
    case STOP_LACKING: {
        uint8_t code[15] = {0};
        lkd_user_read(rip, code, sizeof code);
        fprintf(stderr, "mast: an instruction at 0x%llx that Mast doesn't have:", rip);
        for (size_t i = 0; i < sizeof code; i++) fprintf(stderr, " %02x", code[i]);
        fputc('\n', stderr);
        fault(t, LX_SIGILL, 2, rip, 6, 0);
        break;
    }
    default: linux_end(126, "the processor stopped for %llu at 0x%llx", stop, rip);
    }
}

// OpenGL and Vulkan, whose functions have numbers that Linux has no system calls for, see graphics/.
static void turn(struct thread *t, uint64_t stop);
static void go(void) {
    struct thread *t = self;
    uint64_t call = t->call;
    for (;;) {
        signals(t);
        uint64_t stop = run(t);
        if (stop == STOP_SYSCALL && t->cpu[RAX] == CALL_RETURN) break;
        turn(t, stop);
    }
    t->call = call;
}
static uint64_t *own_registers(void) { return self ? self->cpu : NULL; }
static const char *own_program(void) { return program; }
static void graphics_load(void) {
    static pthread_mutex_t one = PTHREAD_MUTEX_INITIALIZER;
    static const struct linux_calls calls = {go, own_registers, pages_native, own_program, event_of, event_make, event_add, event_wait, event_drop};
    pthread_mutex_lock(&one);
    if (!graphics) {
        // Its frameworks take a while, which no program pays that doesn't draw.
        void *image = dlopen("@executable_path/../Frameworks/libmast-graphics.dylib", RTLD_NOW);
        if (!image) image = dlopen("@executable_path/libmast-graphics.dylib", RTLD_NOW);
        linux_graphics_begin begin = image ? (linux_graphics_begin)dlsym(image, "linux_graphics") : NULL;
        if (!begin) linux_end(126, "OpenGL and Vulkan can't be loaded: %s", dlerror());
        graphics = begin(&calls);
        pages_native_begin();
    }
    pthread_mutex_unlock(&one);
}

#ifdef MAST_LINUX_HALF
// The Linux half of a Windows program's process, see linux/windows/half.c. Its starter makes these calls:
#define HALF_WAITS 0x4D200000u      // the C library is there. It comes back when a thread is wanted
#define HALF_LENDS 0x4D200001u      // this is that thread. It comes back when the thread of the Windows half has ended
#define HALF_LACKS 0x4D200002u      // there is none
#define HALF_MAPS 0x4D200003u       // the function that maps an image of the Windows half's, see `map_image` in starter.c
static dispatch_semaphore_t half_ready, half_wanted, half_given;
static uint64_t half_mapper;
static struct thread *half_lent;
static int half_call(struct thread *t) {
    static int ready;
    switch (t->cpu[RAX]) {
    case HALF_WAITS:
        if (!ready) dispatch_semaphore_signal(half_ready);
        ready = 1;
        dispatch_semaphore_wait(half_wanted, DISPATCH_TIME_FOREVER);
        break;
    case HALF_LENDS: {
        // Meanwhile the state has the other's registers, whenever LKD wants to see them.
        uint64_t own[CPU_WORDS];
        memcpy(own, t->cpu, sizeof own);
        dispatch_semaphore_t back = dispatch_semaphore_create(0);
        t->back = back;
        atomic_store(&t->lent, 1);
        half_lent = t;
        dispatch_semaphore_signal(half_given);
        dispatch_semaphore_wait(back, DISPATCH_TIME_FOREVER);
        dispatch_release(back);
        memcpy(t->cpu, own, sizeof own);
        break;
    }
    case HALF_LACKS:
        half_lent = NULL;
        dispatch_semaphore_signal(half_given);
        break;
    case HALF_MAPS:
        half_mapper = t->cpu[RDI];
        break;
    default: return 0;
    }
    t->cpu[RAX] = 0;
    return 1;
}
#endif

#ifdef MAST_LINUX_HALF
static const struct linux_half *fork_half;
// The runtime's lock, when a thread of the half took it before a call that may fork the Mac's process. The Mac's fork takes
// dyld's lock before it runs the handlers of pthread_atfork, so a handler that waits there for the runtime's lock waits forever
// on a thread of the runtime that loads a library (Security does, for the Keychain). Taken first, the order is the runtime's lock,
// then dyld's.
static _Thread_local int runtime_held;
static _Thread_local pid_t runtime_held_in;
// A call of a Linux program of the half that may make LKD fork the Mac's process: fork, a clone that shares no memory, and an
// execve, which LKD makes in a new process when a vfork's child calls it. The execve of the preloader starts the Windows program
// again in this process, and that one is left as it was.
static int may_fork_host(const uint64_t *r) {
    uint64_t flags = 0;
    switch (r[RAX]) {
    case 57: return 1;
    // A vfork's child shares the memory and runs as a thread here until its execve; the parent waits for it, so it holds nothing.
    case 56: return !(r[RDI] & (LX_CLONE_THREAD | LX_CLONE_VM));
    case 435: if (lkd_user_read(r[RDI], &flags, sizeof flags)) return 0; return !(flags & (LX_CLONE_THREAD | LX_CLONE_VM));
    case 59: case 322: {
        static const char tail[] = "/wine64-preloader";
        char path[512];
        int64_t n = lkd_user_strn(r[RAX] == 59 ? r[RDI] : r[RSI], path, sizeof path);
        return !(n >= (int64_t)(sizeof tail - 1) && !strcmp(path + n - (int64_t)(sizeof tail - 1), tail));
    }
    default: return 0;
    }
}
#endif
static void system_call(struct thread *t) {
    uint64_t *r = t->cpu;
#ifdef MAST_LINUX_HALF
    if (half_call(t)) return;
#endif
    if (r[RAX] >= FIRST_CALL && r[RAX] < FIRST_CALL + 0x100000) {
        if (!graphics) graphics_load();
        graphics->call(r, (uint32_t)r[RAX]);
        return;
    }
    lkd_sysreq request = {r[RAX], {r[RDI], r[RSI], r[RDX], r[10], r[8], r[9]}};
    t->call = request.nr;
    int64_t result = 0;
#ifdef MAST_LINUX_HALF
    int held = may_fork_host(r) && fork_half && fork_half->runtime_lock;
    if (held) { fork_half->runtime_lock(); runtime_held = 1; runtime_held_in = getpid(); }
    lkd_disp how = lkd_syscall(t->task, &request, &result);
    if (held && runtime_held) {
        runtime_held = 0;
        if (runtime_held_in == getpid()) fork_half->runtime_unlock();
    }
    switch (how) {
#else
    switch (lkd_syscall(t->task, &request, &result)) {
#endif
    case LKD_RETURN: r[RAX] = (uint64_t)result; break;
    case LKD_CONTEXT_REPLACED: break;
    case LKD_RESTART:
        WORD(t, CPU_RIP) -= 2;
        r[RAX] = (uint64_t)result;
        break;
    case LKD_EXIT_THREAD:
    case LKD_EXIT_GROUP: thread_end(t);
    }
}

static void turn(struct thread *t, uint64_t stop) {
    if (stop == STOP_SYSCALL) system_call(t); else stopped(t, stop);
    if (x86_wants_collect()) collect(t);
}
static _Noreturn void loop(struct thread *t) {
    for (;;) {
        signals(t);
        turn(t, run(t));
    }
}

// x86's order of memory accesses, which programs with threads count on. Every thread that runs translated code asks for it.
static int ordered(void) {
    static int (*order)(int);
    if (!order) order = (int (*)(int))dlsym(RTLD_DEFAULT, "thread_set_x86_64_compat");
    return order && order(1) == 0;
}
static void need_order(void) {
    if (!ordered() && !getenv("MAST_LINUX_UNORDERED"))
        linux_end(126, "a thread can't have the memory ordering of x86. The signature needs the entitlement for it.");
}

static void *thread_main(void *of) {
    struct thread *t = self = of;
    lkd_set_current(t->task);
    need_order();
    loop(t);
}

static int spawn(lkd_task *child, const lkd_regs *start) {
    struct thread *t = thread_new();
    if (!t) return -LX_ENOMEM;
    // The numbers that the parent computes with come along, as in Linux.
    memcpy((char *)t->cpu + CPU_VECTORS, (char *)self->cpu + CPU_VECTORS, 256);
    memcpy((char *)t->cpu + CPU_UPPERS, (char *)self->cpu + CPU_UPPERS, 256);
    memcpy((char *)t->cpu + CPU_X87, (char *)self->cpu + CPU_X87, 128);
    static const int also[] = {CPU_MXCSR, CPU_X87_CONTROL, CPU_X87_STATUS, CPU_X87_TAGS, CPU_X87_FORMS};
    for (size_t i = 0; i < sizeof also / sizeof *also; i++) WORD(t, also[i]) = WORD(self, also[i]);
    t->task = child;
    lkd_task_set_engine_data(child, t);
    registers_set(child, start);
    t->call = ~0ull;
    pthread_attr_t how;
    pthread_attr_init(&how);
    // As much as the bridges count on, see mbi.h. What isn't used costs nothing.
    pthread_attr_setstacksize(&how, 0x2000000);
    pthread_attr_setdetachstate(&how, PTHREAD_CREATE_DETACHED);
    thread_add(t);
    int e = pthread_create(&t->host, &how, thread_main, t);
    pthread_attr_destroy(&how);
    if (!e) return 0;
    lkd_task_set_engine_data(child, NULL);
    thread_remove(t);
    return -LX_EAGAIN;
}

static void kicked(int number) {}

// A store that the Mac refuses while the program runs: its bytes are code by another address, see `pages_arm`. LKD opens them, and
// the store is done again. All else is for those who had the signal before.
static struct sigaction before_segv, before_bus;
static void host_fault(int number, siginfo_t *info, void *context) {
    struct thread *t = self;
    ucontext_t *u = context;
    uint64_t syndrome = u->uc_mcontext->__es.__esr, pc = u->uc_mcontext->__ss.__pc;
    // Native code called a function of the program's.
    if (graphics && syndrome >> 26 == 0x20 && ((pc >= WINDOW_LOW && pc < WINDOW_LOW + WINDOW_SIZE) || pc < 1ull << 32)) {
        u->uc_mcontext->__ss.__x[16] = pc;
        u->uc_mcontext->__ss.__pc = (uint64_t)graphics->enter;
        return;
    }
    if (t && (atomic_load(&t->running) || atomic_load(&t->lent)) && syndrome >> 26 == 0x24 && syndrome & 1 << 6 && lkd_mm_code_write_fault(u->uc_mcontext->__es.__far)) return;
    const struct sigaction *before = number == SIGBUS ? &before_bus : &before_segv;
    if (before->sa_flags & SA_SIGINFO) before->sa_sigaction(number, info, context);
    else if (before->sa_handler != SIG_DFL && before->sa_handler != SIG_IGN) before->sa_handler(number);
    else signal(number, SIG_DFL);
}
static void hear_faults(void) {
    struct sigaction action = {.sa_sigaction = host_fault, .sa_flags = SA_SIGINFO | SA_ONSTACK};
    sigaction(SIGSEGV, &action, &before_segv);
    sigaction(SIGBUS, &action, &before_bus);
}
static void kick(lkd_task *task) {
    struct thread *t = lkd_task_engine_data(task);
    if (!t || t == self) return;
    stop_at_branch(t);
    if (t->host) pthread_kill(t->host, KICK);
}

// No process of a program outlives the first one, whatever ends that.
static void *watch(void *of) {
    pid_t first = (pid_t)(intptr_t)of;
    int queue = kqueue();
    struct kevent e;
    EV_SET(&e, first, EVFILT_PROC, EV_ADD, NOTE_EXIT, 0, NULL);
    if (queue >= 0 && kevent(queue, &e, 1, NULL, 0, NULL) == 0) {
        while (kevent(queue, NULL, 0, &e, 1, NULL) < 1) if (errno != EINTR) break;
    } else if (errno != ESRCH) {
        while (kill(first, 0) == 0) usleep(500000);
    }
    kill(getpid(), SIGKILL);
    return NULL;
}
static void watch_first(void) {
    // A Windows program's Linux half is not Linux's: its processes end as Windows' do, and a launcher that ends (Easy Anti-Cheat's) leaves its game running.
    if (getenv("MAST_LINUX_HALF")) return;
    const char *first = getenv("MAST_LINUX_FIRST");
    if (!first || atoi(first) == getpid()) return;
    pthread_attr_t how;
    pthread_t id;
    pthread_attr_init(&how);
    pthread_attr_setdetachstate(&how, PTHREAD_CREATE_DETACHED);
    if (pthread_create(&id, &how, watch, (void *)(intptr_t)atoi(first))) linux_end(126, "no thread that watches the first process");
    pthread_attr_destroy(&how);
}

// The translator's locks are held while the Mac makes the copy, after LKD took its own: only the thread that asks goes on in it.
#ifdef MAST_LINUX_HALF
static const struct linux_half *half_ops;
static uint64_t *half_cpu;     // the calling thread's records, for the exec of the preloader
#endif
static void fork_before(void) {
#ifdef MAST_LINUX_HALF
    // The threads of the Windows half stand too, and none of them is in the child.
    if (!runtime_held && fork_half && fork_half->runtime_lock) fork_half->runtime_lock();
#endif
    pthread_mutex_lock(&lock); x86_host_lock();
}
static void fork_parent(void) {
    x86_host_unlock(); pthread_mutex_unlock(&lock);
#ifdef MAST_LINUX_HALF
    if (!runtime_held && fork_half && fork_half->runtime_unlock) fork_half->runtime_unlock();
#endif
}
static void fork_child(void) {
    x86_host_forked();
    pages_forked();
    pthread_jit_write_protect_np(1);
    lock = (pthread_mutex_t)PTHREAD_MUTEX_INITIALIZER;
    change = (pthread_cond_t)PTHREAD_COND_INITIALIZER;
    atomic_store(&pausing, 0);
#ifdef MAST_LINUX_HALF
    if (fork_half && fork_half->runtime_for_forked) fork_half->runtime_for_forked();
    runtime_held = 0;
#endif
}
static void forked(lkd_task *task) {
    struct thread *t = lkd_task_engine_data(task);
    t->next = NULL;
    t->host = pthread_self();
    threads = t;
    watch_first();
}

// This program again in the same process, with pages of 4 KB as x86 has them, if the signature allows it.
static int start_again(char **arguments) {
    char path[4096];
    uint32_t size = sizeof path;
    if (_NSGetExecutablePath(path, &size)) return ENOMEM;
    int (*small)(posix_spawnattr_t *) = (int (*)(posix_spawnattr_t *))dlsym(RTLD_DEFAULT, "posix_spawnattr_set_4k_page_size_np");
    posix_spawnattr_t how;
    posix_spawnattr_init(&how);
    posix_spawnattr_setflags(&how, POSIX_SPAWN_SETEXEC);
    if (small && !getenv("MAST_LINUX_UNORDERED")) small(&how);
    arguments[0] = path;
    return posix_spawn(NULL, path, NULL, &how, arguments, environ);
}

#ifdef MAST_LINUX_HALF
// The preloader the half's own program is, as Wine names its loader: a path that ends with "wine64-preloader".
static int names_preloader(const lkd_exec_image *image) {
    const char *path = image->original_path ? image->original_path : image->guest_path;
    size_t n = strlen(path), m = strlen("wine64-preloader");
    return n >= m && !strcmp(path + n - m, "wine64-preloader");
}

// A program of the half runs another: the new program takes its place here, as any execve does.
// A Linux program of the half ran the Wine-style preloader: the Windows half starts again as the program that the preloader was
// given, in this same process, while LKD's handoff carries the Linux process across the host's exec, see linux/README.md.
static int exec_image(lkd_task *task, const lkd_exec_image *image) {
    if (image->argc < 3 || !names_preloader(image)) {
        // [the program, its arguments...] that is not the preloader (an anti-cheat's helper through a shell, say): the same as on Linux.
        struct thread *t = lkd_task_engine_data(task);
        if (!t) return -LX_ENOEXEC;
        return load_program(t, image->guest_path, image->original_path ? image->original_path : image->guest_path, image->argv, image->envp);
    }
    int file = lkd_reexec_export(task, image);
    if (file < 0) return file;
    // The launcher's own descriptors stay open: the exit code's pipe, and those of the events and the embed, whose numbers it named.
    fcntl(3, F_SETFD, 0);
    const char *named[2] = {"MAST_EVENTS", "MAST_EMBED"};
    for (int i = 0; i < 2; i++) { const char *v = getenv(named[i]); if (v && atoi(v) > 3) fcntl(atoi(v), F_SETFD, 0); }
    // [the preloader, wine64, PROGRAM, its arguments...]: the preloader is the half's own program, and what it starts is a Windows program.
    if (!half_ops || !half_ops->renew || !half_cpu) return -LX_ENOEXEC;
    half_ops->renew(half_cpu, image->argv[2], image->argv + 3, image->argc - 3);
    return -LX_ENOEXEC;
}
#else
// The new program gets a new process of the Mac's, which finds in a file that it inherits who it is.
static int exec_image(lkd_task *task, const lkd_exec_image *image) {
    int file = lkd_reexec_export(task, image);
    if (file < 0) return file;
    fflush(NULL);
    start_again((char *[]){NULL, "--again", NULL});
    return -LX_ENOEXEC;
}
#endif

static int about_cpu(uint32_t leaf, uint32_t part, int cpu, struct lkd_cpuid_regs *out) {
    uint32_t r[4];
    pages_cpuid(leaf, part, r);
    *out = (struct lkd_cpuid_regs){r[0], r[1], r[2], r[3]};
    return 0;
}
static uint32_t cpu_speed(void) {
    uint32_t r[4];
    pages_cpuid(0x16, 0, r);
    return r[0] * 1000;
}

static const lkd_engine_ops ops = {
    .size = sizeof ops, .get_regs = registers_get, .set_regs = registers_set, .get_fp = registers_get_float, .set_fp = registers_set_float,
    .kick = kick, .spawn_thread = spawn, .invalidate_code = pages_forget, .invalidate_code_then = pages_forget_then, .frame_build = frame_build, .frame_restore = frame_restore,
    .exec_image = exec_image, .fork_child = forked, .pages_changed = pages_changed, .pages_written = pages_written,
};

// Options travel to the next program's process in the Mac's environment, which programs don't see.
static void add(const char *name, const char *value) {
    const char *before = getenv(name);
    char *all;
    if (asprintf(&all, "%s%s%s", before ? before : "", before ? "\n" : "", value) < 0) linux_end(126, "no memory");
    setenv(name, all, 1);
    free(all);
}

// The Mac's folders: a game that Windows' Steam wrote has nothing that says its programs can be run.
static const struct lkd_bind_hooks macs = {.all_exec = 1};
static void share_all(void) {
    char *all = getenv("MAST_LINUX_SHARED"), *next;
    if (!all || !(all = strdup(all))) return;
    for (char *one = strtok_r(all, "\n", &next); one; one = strtok_r(NULL, "\n", &next)) {
        char *folder = strchr(one, '=');
        if (folder) *folder++ = 0;
        int r = lkd_vfs_mount_bind(one, folder ? folder : one, 0);
        if (r < 0) linux_end(126, "%s can't be shared (%d)", one, r);
        if (!folder) lkd_vfs_bind_hooks(one, &macs);
    }
    free(all);
    pads_begin();
}

static int share(const char *place, const char *folder) {
    char one[2048];
    snprintf(one, sizeof one, "%s=%s", place, folder);
    add("MAST_LINUX_SHARED", one);
    return 0;
}
// What the program is told of where its windows and sound go, unless it was told something else.
static int also_given(char **given, int count, const char *one) {
    size_t name = strcspn(one, "=") + 1;
    for (int i = 0; i < count; i++) if (!strncmp(given[i], one, name)) return count;
    given[count] = strdup(one);
    return count + 1;
}

// Easy Anti-Cheat's bootstrapper on Wine polls for a file named by the process id of the game's Linux side, /tmp/eac_wine_pid_<id
// in hex>, which holds the game's Windows process id as 4 bytes. Wine's server makes it for a program whose environment has
// EAC_LAUNCHERDIR, and its bootstrapper waits for it before its module mapping is over. The Linux half's /tmp is the Mac's
// per-user temp folder under lkd-<uid>/tmp (src/lkd/lkd/src/fs/fs_init.c), so the host writes it there.
static char eac_made[PATH_MAX + 64];
static void eac_pid_dropped(void) { if (eac_made[0]) unlink(eac_made); }
static int given_has(char *const *given, const char *name) {
    size_t n = strlen(name);
    for (int i = 0; given && given[i]; i++) if (!strncmp(given[i], name, n)) return 1;
    return 0;
}
static void guest_tmp(char *dir, size_t size) {
    char path[PATH_MAX + 64];
    const char *own = getenv("LKD_HOST_TMP");
    if (own && own[0]) { snprintf(dir, size, "%s", own); return; }
    size_t n = confstr(_CS_DARWIN_USER_TEMP_DIR, dir, size);
    if (!n) snprintf(dir, size, "/tmp");
    else { size_t l = strlen(dir); if (l && dir[l - 1] == '/') dir[l - 1] = 0; }
    snprintf(path, sizeof path, "%s/lkd-%u/tmp", dir, (unsigned)getuid());
    snprintf(dir, size, "%s", path);
}
// One left by a process that ended without its atexit (a kill) names a Windows process that is gone. The bootstrapper of a new
// game would read it as its game's before the game writes its own, and stops with 210 "Unexpected error. (#1)". The Linux ids
// start again at the same numbers for each program, so such a file is soon read.
static void eac_pid_files_dropped(void) {
    char dir[PATH_MAX], path[PATH_MAX + 64];
    guest_tmp(dir, sizeof dir);
    for (unsigned id = 1; id < 64; id++) {
        snprintf(path, sizeof path, "%s/eac_wine_pid_%X", dir, id);
        int fd = open(path, O_RDONLY);
        if (fd < 0) continue;
        uint32_t windows = 0;
        ssize_t n = read(fd, &windows, sizeof windows);
        close(fd);
        pid_t host = (pid_t)(windows >> 12);
        if (n != (ssize_t)sizeof windows || host <= 0 || (kill(host, 0) < 0 && errno == ESRCH)) unlink(path);
    }
}
static void eac_pid_file(int32_t linux_pid) {
    char dir[PATH_MAX];
    guest_tmp(dir, sizeof dir);
    snprintf(eac_made, sizeof eac_made, "%s/eac_wine_pid_%X", dir, (unsigned)linux_pid);
    uint32_t windows = (uint32_t)((getpid() & 0xFFFFF) << 12);
    int fd = open(eac_made, O_CREAT | O_TRUNC | O_WRONLY, 0644);
    if (fd < 0) { eac_made[0] = 0; return; }
    if (write(fd, &windows, sizeof windows) != (ssize_t)sizeof windows) { close(fd); unlink(eac_made); eac_made[0] = 0; return; }
    close(fd);
    atexit(eac_pid_dropped);
}
// The file waits until the Windows half has its images: the bootstrapper maps its module into the game as soon as it sees the file,
// and that module looks then at what the process has. Wine's process has its program and ntdll.dll by then.
#ifdef MAST_LINUX_HALF
static int32_t eac_pending;
static void half_images(void) {
    int32_t pid = eac_pending;
    eac_pending = 0;
    if (pid) eac_pid_file(pid);
}
#define EAC_SOON(pid) (eac_pending = (pid))
#else
#define EAC_SOON(pid) eac_pid_file(pid)
#endif
#ifdef MAST_LINUX_HALF
static int linux_main(int argc, char **argv) {
#else
int main(int argc, char **argv) {
#endif
    // Once: where the Mac gives no such pages, LKD does with larger ones.
    if (getpagesize() != 4096 && !getenv("MAST_LINUX_UNORDERED") && !getenv("MAST_LINUX_PAGES")) {
        setenv("MAST_LINUX_PAGES", "1", 1);
        start_again(argv);
    }
    static char *given[1040];
#ifdef MAST_LINUX_HALF
    // The host image was started again for another program, at a Linux program's exec of the preloader.
    int count = 0, i = 1, again = lkd_reexec_pending();
#else
    int count = 0, i = 1, again = argc > 1 && !strcmp(argv[1], "--again");
#endif
    const char *folder = NULL;
    if (!again) {
        unsetenv("MAST_LINUX_SHARED");
        unsetenv("MAST_LINUX_ROOT");
        unsetenv("MAST_LINUX_READ_ONLY");
        for (; i < argc && !strncmp(argv[i], "--", 2); i++) {
            if (!strcmp(argv[i], "--read-only")) setenv("MAST_LINUX_READ_ONLY", "1", 1);
            else if (i + 1 >= argc) break;
            else if (!strcmp(argv[i], "--root")) setenv("MAST_LINUX_ROOT", argv[++i], 1);
            else if (!strcmp(argv[i], "--share")) add("MAST_LINUX_SHARED", argv[++i]);
            else if (!strcmp(argv[i], "--folder")) folder = argv[++i];
            else if (!strcmp(argv[i], "--set") && count < 1023) given[count++] = argv[++i];
            else break;
        }
        if (i >= argc || !strncmp(argv[i], "--", 2))
            linux_end(2, "usage: mast-linux [--root FOLDER [--read-only]] [--share PATH[=FOLDER]]... [--folder PATH] [--set NAME=VALUE]... PROGRAM [ARGUMENT]...");
        char first[16];
        snprintf(first, sizeof first, "%d", getpid());
        setenv("MAST_LINUX_FIRST", first, 1);
        unsetenv("MAST_LINUX_DESKTOP");
#ifdef MAST_LINUX_HALF
        int libraries = 1;      // half.c shares them, and there is no desktop: the windows are the Windows half's
#else
        int libraries = session_libraries(share);
#endif
        if (!getenv("MAST_LINUX_NO_DESKTOP") && session_begin(share)) {
            count = also_given(given, count, "DISPLAY=:0");
            count = also_given(given, count, "PULSE_SERVER=unix:/run/mast/sound/native");
            // Before the system's own, which know no GPU here. A program that was given a folder has that one too.
            if (libraries) count = also_given(given, count, "VK_DRIVER_FILES=/run/mast/lib/mast_icd.x86_64.json");
        }
        if (libraries) {
            // The Linux engine tells programs it is Wine: its variables, its library in the maps, and its functions by name.
            count = also_given(given, count, "WINEPREFIX=/run/mast/lib/wine/prefix");
            count = also_given(given, count, "WINELOADER=/run/mast/lib/wine/bin/wine");
            count = also_given(given, count, "WINESERVER=/run/mast/lib/wine/bin/wineserver");
            count = also_given(given, count, "WINEARCH=win64");
            int k = 0;
            while (k < count && strncmp(given[k], "LD_LIBRARY_PATH=", 16)) k++;
            char *all;
            // Direct3D comes from the engines of Mast's, unless the program shall have its own DXVK, which draws by Vulkan.
            const char *chosen = getenv("MAST_BRIDGES"), *d3d = chosen && !strncasecmp(chosen, "DXVK", 4) ? "" : ":/run/mast/lib/d3d";
            if (asprintf(&all, "LD_LIBRARY_PATH=/run/mast/lib%s%s%s", d3d, k < count ? ":" : "", k < count ? given[k] + 16 : "") < 0) linux_end(126, "no memory");
            given[k] = all;
            if (k == count) count++;
            k = 0;
            while (k < count && strncmp(given[k], "LD_PRELOAD=", 11)) k++;
            if (asprintf(&all, "LD_PRELOAD=/run/mast/lib/libwine.so.1%s%s", k < count ? ":" : "", k < count ? given[k] + 11 : "") < 0) linux_end(126, "no memory");
            given[k] = all;
            if (k == count) count++;
        }
    }
    need_order();
    signal(SIGPIPE, SIG_IGN);
    struct sigaction action = {.sa_handler = kicked};
    sigaction(KICK, &action, NULL);

    pages_begin();
    const char *root = getenv("MAST_LINUX_ROOT");
    lkd_config config = {.size = sizeof config, .guest_root = root ? root : "/", .hostname = "mast", .guest_window_bytes = WINDOW_SIZE,
                         .guest_window_base = WINDOW_LOW, .guest_window_direct = 1,
#ifndef MAST_LINUX_HALF
                         .guest_window_low = 1ull << 32,      // the Windows half has these itself
#endif
                         };
#ifdef MAST_LINUX_HALF
    // Linux's first process is pid 1. A program of the Windows half's looks for its parent there.
    config.first_pid = 1;
#endif
    lkd_init_config(&config);
    int r = lkd_init(&ops);
    if (r < 0) linux_end(126, "LKD can't start (%d)", r);
    if (!lkd_mm_window_size()) linux_end(126, "the place for the program's memory isn't free");
    // The translator's own handler comes with its first instruction, and this has to be before it.
    cpu_speed();
    hear_faults();
    lkd_procfs_set_cpuid(about_cpu);
    lkd_procfs_set_cpu_max_khz(cpu_speed);
    if (getenv("MAST_LINUX_READ_ONLY")) lkd_fs_set_root_ro(1);
    share_all();
    pthread_atfork(fork_before, fork_parent, fork_child);
    watch_first();

    struct thread *t = self = thread_new();
    if (!t) linux_end(126, "no memory");
    t->host = pthread_self();
    thread_add(t);
    if (again) {
        lkd_reexec_info info;
        if (!lkd_reexec_pending() || !(t->task = lkd_reexec_import(&info))) linux_end(126, "the next program's process has nothing to run");
        lkd_task_set_engine_data(t->task, t);
        strlcpy(program, info.guest_path, sizeof program);
        // The program that EAC's bootstrapper starts again has the environment the bootstrapper gave it, without the half's
        // LD_PRELOAD: Mast's libwine.so.1 (ntdll.so) goes in again, as Wine's loader always has its ntdll.so in the process.
        {
            int k = 0, at = -1;
            while (info.envp && info.envp[k]) { if (!strncmp(info.envp[k], "LD_PRELOAD=", 11)) at = k; k++; }
            char **more = calloc(k + 2, sizeof *more);
            for (int j = 0; j < k; j++) more[j] = info.envp[j];
            char *all = NULL;
            const char *was = at >= 0 ? info.envp[at] + 11 : "";
            if (!strstr(was, "/run/mast/lib/libwine.so.1") && asprintf(&all, "LD_PRELOAD=/run/mast/lib/libwine.so.1%s%s", *was ? ":" : "", was) >= 0) {
                if (at >= 0) more[at] = all; else more[k++] = all;
            }
            info.envp = more;
        }
        r = load_program(t, info.guest_path, info.original_path ? info.original_path : info.guest_path, info.argv, info.envp);
        if (r) linux_end(126, "%s can't be loaded (%d)", info.guest_path, r);
        int32_t before = info.old_tid;
        if (given_has(info.envp, "EAC_LAUNCHERDIR=")) EAC_SOON(lkd_task_pid(t->task));
        lkd_reexec_info_free(&info);
        lkd_exec_finish_reexec(t->task, before);
        loop(t);
    }
    lkd_main_spec spec = {.size = sizeof spec, .exe_path = argv[i], .argv = (const char *const *)&argv[i], .envp = (const char *const *)given,
                          .cwd = folder, .engine_data = t};
    if (!(t->task = lkd_task_create_main(&spec))) linux_end(126, "no first process: %s", strerror(errno));
    lkd_set_current(t->task);
    eac_pid_files_dropped();
    if (given_has(given, "EAC_LAUNCHERDIR=")) EAC_SOON(lkd_task_pid(t->task));
    // LKD keeps `cwd` of the specification for nobody.
    if (folder && (r = lkd_fsctx_restore(t->task, folder, "/", 022)) < 0) linux_end(126, "%s is no folder that the program sees", folder);
    if ((r = lkd_fs_install_stdio(t->task)) < 0) linux_end(126, "no standard input and output (%d)", r);
    lkd_exec_image image;
    r = lkd_exec_prepare(t->task, argv[i], &argv[i], given, &image);
    if (r) linux_end(r == -LX_ENOENT ? 127 : 126, "%s: %s", argv[i], r == -LX_ENOENT ? "there is no such program" : r == -LX_ENOEXEC ? "that is no program for x86-64 Linux" : "it can't be started");
    strlcpy(program, image.guest_path, sizeof program);
    r = load_program(t, image.guest_path, image.original_path ? image.original_path : image.guest_path, image.argv, image.envp);
    if (r) linux_end(126, "%s can't be loaded (%d)", image.guest_path, r);
    lkd_exec_image_free(&image);
    loop(t);
}

#ifdef MAST_LINUX_HALF
static void *half_main(void *of) {
    char **arguments = of;
    int count = 0;
    while (arguments[count]) count++;
    linux_main(count, arguments);
    return NULL;
}
static void *half_join(uint64_t *cpu) {
    static pthread_mutex_t one = PTHREAD_MUTEX_INITIALIZER;
    pthread_mutex_lock(&one);
    dispatch_semaphore_signal(half_wanted);
    dispatch_semaphore_wait(half_given, DISPATCH_TIME_FOREVER);
    struct thread *t = half_lent;
    pthread_mutex_unlock(&one);
    if (!t) return NULL;
    self = t;
    t->host = pthread_self();
    lkd_set_current(t->task);
    cpu[CPU_FS / 8] = WORD(t, CPU_FS);
    return t;
}
static void half_leave(void *joined) {
    struct thread *t = joined;
    t->host = NULL;
    atomic_store(&t->lent, 0);
    dispatch_semaphore_signal((dispatch_semaphore_t)t->back);
}

// What would make another process of this one, or end its thread behind the Windows half's back.
static int half_refuses(const uint64_t *r) {
    uint64_t flags = 0;
    switch (r[RAX]) {
    case 57: case 58: case 60: case 322: return 1;     // fork, vfork, exit, execveat
    case 59: {     // execve: the half's own program only, the Wine-style preloader, which starts a Windows program in this process
        static const char tail[] = "/wine64-preloader";
        char path[512];
        int64_t n = lkd_user_strn(r[RDI], path, sizeof path);
        return !(n >= (int64_t)(sizeof tail - 1) && !strcmp(path + n - (int64_t)(sizeof tail - 1), tail));
    }
    case 56: flags = r[RDI]; return (flags & LX_CLONE_VM) != 0;     // clone: a new process of its own (a fork), not a thread
    case 435: if (lkd_user_read(r[RDI], &flags, sizeof flags)) return 0; break;
    default: return 0;
    }
    return !(flags & LX_CLONE_THREAD);
}
static int half_calls(uint64_t *cpu) {
    struct thread *t = self;
    if (!t) return 0;
    if (half_refuses(cpu)) {
        fprintf(stderr, "mast: Linux's system call %llu isn't there for a Windows program's code\n", cpu[RAX]);
        cpu[RAX] = (uint64_t)-LX_ENOSYS;
        return 1;
    }
    // LKD asks for a thread's registers in its own state. GS stays the Windows half's.
    memcpy(t->cpu, cpu, CPU_GS);
    memcpy((char *)t->cpu + CPU_VECTORS, (char *)cpu + CPU_VECTORS, 256);
    memcpy((char *)t->cpu + CPU_UPPERS, (char *)cpu + CPU_UPPERS, 256);
    WORD(t, CPU_MXCSR) = cpu[CPU_MXCSR / 8];
    uint64_t *r = t->cpu;
    lkd_sysreq request = {r[RAX], {r[RDI], r[RSI], r[RDX], r[10], r[8], r[9]}};
    int64_t result = 0;
    lkd_disp how;
    t->call = request.nr;
    half_cpu = cpu;
    while ((how = lkd_syscall(t->task, &request, &result)) == LKD_RESTART) request.nr = (uint64_t)result;
    half_cpu = NULL;
    t->call = ~0ull;
    if (how == LKD_EXIT_THREAD || how == LKD_EXIT_GROUP) thread_end(t);
    if (how != LKD_CONTEXT_REPLACED) WORD(t, RAX) = (uint64_t)result;
    // Its signals at this safe point, as the loop does: a stop (a tracer's or a job control one) waits here, and a
    // handler moves where the thread goes on. The state is the Windows thread's too from here.
    signals(t);
    memcpy(cpu, t->cpu, CPU_FS);
    memcpy((char *)cpu + CPU_VECTORS, (char *)t->cpu + CPU_VECTORS, 256);
    memcpy((char *)cpu + CPU_UPPERS, (char *)t->cpu + CPU_UPPERS, 256);
    cpu[CPU_MXCSR / 8] = WORD(t, CPU_MXCSR);
    cpu[CPU_FS / 8] = WORD(t, CPU_FS);
    return 1;
}
// As `access_fault`, for a thread of the Windows half.
static int half_reached(uint64_t at, uint64_t kind) {
    struct thread *t = self;
    struct lkd_vma_info page;
    if (!t || at < WINDOW_LOW || at >= WINDOW_LOW + WINDOW_SIZE || lkd_mm_find(t->task->mm, at, 0, &page)) return 0;
    uint32_t needs = kind == 1 ? LX_PROT_WRITE : kind == 8 ? LX_PROT_EXEC : LX_PROT_READ | LX_PROT_WRITE | LX_PROT_EXEC;
    if (!(page.prot & needs) || lkd_mm_past_end(t->task->mm, at)) return 0;
    if (t->tried != at) t->tries = 0;
    t->tried = at;
    if (t->tries++ >= 1000) return 0;
    if (kind != 8 || !pages_arm(at)) lkd_mm_tell_again(t->task->mm, at & ~0xFFFull, 0x1000);
    return 1;
}
static void half_pause(int on) {
    pthread_mutex_lock(&lock);
    if (on) pause_all(NULL); else go_on();
    pthread_mutex_unlock(&lock);
}

// The Windows half's images, which the Linux half's maps lacks: it has no VMA for them.
static void half_share(const char *folder, const char *file);
static void half_show(uint64_t start, uint64_t end, const char *path) {
    struct thread *t = self;
    if (t && t->task) lkd_mm_show(t->task->mm, start, end, LX_PROT_READ | LX_PROT_EXEC, path);
    // Its file is in the Linux half's folders as well, at the path that its line names, as in Wine's process.
    if (path[0] == '/') half_share("/", path);
}
static uint64_t half_maps(void) { return half_mapper; }

// Called with the runtime's lock, so by one thread at a time.
static void half_share(const char *folder, const char *file) {
    static char *had[64];
    char top[PATH_MAX];
    if (!strcmp(folder, "/")) {
        // Linux has its own /usr, /tmp and others. These it doesn't have.
        static const char *const macs_own[] = {"/Users", "/Volumes", "/Applications", "/Library", "/System", "/private"};
        size_t size = 1 + strcspn(file + 1, "/"), i = 0;
        while (i < 6 && (strlen(macs_own[i]) != size || strncmp(file, macs_own[i], size))) i++;
        if (i == 6) return;
        folder = macs_own[i];
    }
    if (strlcpy(top, folder, sizeof top) >= sizeof top) return;
    // One that this process was started with, see share_all.
    const char *before = getenv("MAST_LINUX_SHARED");
    for (const char *at = before; at && *at; at += strcspn(at, "\n"), at += *at == '\n') {
        size_t n = strcspn(at, "\n");
        if (n == strlen(top) && !strncmp(at, top, n)) return;
    }
    for (int i = 0; i < 64; i++) {
        if (had[i] && strcmp(had[i], top)) continue;
        if (had[i]) return;
        int r = lkd_vfs_mount_bind(top, top, 0);
        if (r < 0) { fprintf(stderr, "mast: the Linux half can't have the folder %s (%d)\n", top, r); return; }
        lkd_vfs_bind_hooks(top, &macs);
        had[i] = strdup(top);
        // And the process that a Linux program of the half starts again through the preloader has it from its start: what runs
        // there before the Windows half names a file (Easy Anti-Cheat's module, which the launcher puts in at once) may look in it.
        add("MAST_LINUX_SHARED", top);
        return;
    }
}

const struct linux_half *linux_half(char **arguments, void (*collect)(void)) {
    static struct linux_half half = {NULL, half_join, half_leave, half_calls, half_reached, half_pause, half_share, half_show};
    half_collect = collect;
    half_wanted = dispatch_semaphore_create(0);
    half_given = dispatch_semaphore_create(0);
    half_ready = dispatch_semaphore_create(0);
    pthread_attr_t how;
    pthread_t id;
    pthread_attr_init(&how);
    pthread_attr_setstacksize(&how, 0x2000000);
    pthread_attr_setdetachstate(&how, PTHREAD_CREATE_DETACHED);
    if (pthread_create(&id, &how, half_main, arguments)) linux_end(126, "the Linux half has no thread");
    pthread_attr_destroy(&how);
    dispatch_semaphore_wait(half_ready, DISPATCH_TIME_FOREVER);
    // The Mac's own folders, from the start: a Wine process has all of the Linux system's, and Easy Anti-Cheat's module looks at
    // the game's folder in a process that the launcher forks before the Windows half names any file.
    static const char *const macs_own[] = {"/Users", "/Volumes", "/Applications", "/Library", "/System", "/private"};
    for (size_t i = 0; i < sizeof macs_own / sizeof *macs_own; i++) half_share("/", macs_own[i]);
    half.pages = (uint64_t *)pages_state()[CPU_PAGES / 8];
    pages_windows_begin();
    fork_half = &half;
    half.ready = half_images;
    half.mapper = half_maps;
    half_ops = &half;
    return &half;
}
#endif

