// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only

// host/intel/host.c: what the runtime needs of the host and host/ has in assembly for arm64: threads.s, launch.s, entry.s, shims.s,
// keychain.s and a part of priority.c. Those say why each is as it is. An x86 process has x86's memory ordering and pages of 4 KB,
// so nothing asks for them here.

#include <Security/Security.h>
#include <dispatch/dispatch.h>
#include <fcntl.h>
#include <crt_externs.h>
#include <mach/mach.h>
#include <mach-o/dyld.h>
#include <mach/mach_vm.h>
#include <errno.h>
#include <os/lock.h>
#include <pthread.h>
#include <stdint.h>
#include <spawn.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <time.h>
#include <unistd.h>

#include "host/state.h"

// The runtime's lock.

static os_unfair_lock runtime = OS_UNFAIR_LOCK_INIT;
extern uint32_t mast_waking;
extern void mast_unlock_waking(void);

void mast_runtime_lock(void) {
    enum { LOOKS = 128 };
    if (!*(volatile uint32_t *)&runtime) { os_unfair_lock_lock(&runtime); return; }
    for (int i = 0; i < LOOKS; i++) {
        __builtin_ia32_pause();
        if (!*(volatile uint32_t *)&runtime && os_unfair_lock_trylock(&runtime)) return;
    }
    os_unfair_lock_lock_with_flags(&runtime, OS_UNFAIR_LOCK_FLAG_ADAPTIVE_SPIN);
}
void mast_plain_unlock(void) { os_unfair_lock_unlock(&runtime); }
void mast_runtime_unlock(void) { if (mast_waking) mast_unlock_waking(); else mast_plain_unlock(); }

uint64_t mast_try_lock(uint64_t *word, uint64_t value) {
    uint64_t old = 0;
    return __atomic_compare_exchange_n(word, &old, value, 0, __ATOMIC_ACQUIRE, __ATOMIC_ACQUIRE);
}
uint64_t mast_unlock(uint64_t *word) { __atomic_store_n(word, 0, __ATOMIC_RELEASE); return 0; }
uint64_t mast_steal_lock(uint64_t *word, uint64_t old, uint64_t value) {
    return __atomic_compare_exchange_n(word, &old, value, 0, __ATOMIC_ACQUIRE, __ATOMIC_ACQUIRE);
}
// The program's own code changes such words with the same instruction, wherever they are.
uint64_t mast_exchange(uint64_t at, uint64_t size, uint64_t old, uint64_t new) {
    uint8_t done;
    if (size == 4) __asm__ volatile("lock cmpxchgl %3, %1\n sete %0" : "=q"(done), "+m"(*(uint32_t *)at), "+a"(old) : "r"((uint32_t)new) : "cc", "memory");
    else __asm__ volatile("lock cmpxchgq %3, %1\n sete %0" : "=q"(done), "+m"(*(uint64_t *)at), "+a"(old) : "r"(new) : "cc", "memory");
    return done;
}
// See host/priority.c: under Rosetta the counter's unit is the nanosecond of CLOCK_MONOTONIC_RAW.
uint64_t mast_counter_scale(void) {
    uint64_t scale = (uint64_t)((((unsigned __int128)1 << 64) + 99) / 100);
    for (int i = 0; i < 8; i++) {
        uint64_t before = clock_gettime_nsec_np(CLOCK_MONOTONIC_RAW) / 100, count = __builtin_ia32_rdtsc();
        uint64_t after = clock_gettime_nsec_np(CLOCK_MONOTONIC_RAW) / 100, made = (uint64_t)((unsigned __int128)count * scale >> 64);
        if (made >= before && made <= after) return scale;
    }
    return 0;
}

// Threads.

extern uint64_t mast_thread_main(uint64_t t), mast_watch(uint64_t record), mast_waiter(uint64_t record);
extern uint64_t mast_start(uint64_t count, uint64_t arguments, uint64_t environment);
extern void mast_ui_prepare(void), mast_ui_main(void);

static uint64_t begin(void *(*function)(void *), void *argument, size_t stack) {
    pthread_attr_t a;
    pthread_t t;
    pthread_attr_init(&a);
    if (stack) pthread_attr_setstacksize(&a, stack);
    pthread_attr_setdetachstate(&a, PTHREAD_CREATE_DETACHED);
    int error = pthread_create(&t, &a, function, argument);
    pthread_attr_destroy(&a);
    return (uint64_t)error;
}
static void *guests_thread(void *t) { mast_runtime_lock(); mast_thread_main((uint64_t)t); __builtin_trap(); }
static void *watches(void *record) { mast_watch((uint64_t)record); return NULL; }
static void *waits(void *record) { mast_waiter((uint64_t)record); return NULL; }
uint64_t mast_start_thread(void *t) { return begin(guests_thread, t, 0x2000000); }
uint64_t mast_start_watcher(void *record) { return begin(watches, record, 0x800000); }
uint64_t mast_start_waiter(void *record) { return begin(waits, record, 0); }
void mast_end_thread(void) { mast_runtime_unlock(); pthread_exit(NULL); }

// mast-host's main.

// The places that programs have, see PLACES in runtime/src/vm.rt: those below 8 GB are the segment __GUEST of mast-host's, which
// nothing else can have got. The others are free nearly always. One time in a hundred the Mac put something of its own there before
// the first line of this ran: then the process begins again, and gets other places. Nothing else may have them until the runtime does.
static const uint64_t places[][2] = { { 0x10000000000, 0x20000000000 }, { 0x7FF600000000, 0x7FF700000000 } };
static void hold_places(char **arguments) {
    static const char name[] = "MAST_STARTED_AGAIN";
    int held = 0;
    for (int i = 0; i < 2; i++) {
        mach_vm_address_t at = places[i][0];
        held += !mach_vm_map(mach_task_self(), &at, places[i][1] - at, 0, VM_FLAGS_FIXED, MACH_PORT_NULL, 0, FALSE, VM_PROT_NONE, VM_PROT_ALL, VM_INHERIT_NONE);
    }
    const char *before = getenv(name);
    int times = before ? atoi(before) : 0;
    char path[4096];
    uint32_t size = sizeof path;
    if (held != 2 && times < 20 && !_NSGetExecutablePath(path, &size)) {
        char number[8];
        snprintf(number, sizeof number, "%d", times + 1);
        setenv(name, number, 1);
        execv(path, arguments);
    }
    unsetenv(name);
}
uint64_t mast_release_low(void) {
    for (int i = 0; i < 2; i++) if (mach_vm_deallocate(mach_task_self(), places[i][0], places[i][1] - places[i][0])) return 1;
    return 0;
}

static _Noreturn void say(const char *text) { write(2, text, strlen(text)); _exit(126); }
static uint64_t given[3];
static void *guest(void *unused) {
    (void)unused;
    mast_runtime_lock();
    mast_start(given[0], given[1], given[2]);
    _exit(126);
}
void mast_host_main(uint64_t count, uint64_t arguments, uint64_t environment) {
    hold_places((char **)arguments);
    environment = (uint64_t)*_NSGetEnviron();
    given[0] = count, given[1] = arguments, given[2] = environment;
    mast_ui_prepare();
    if (begin(guest, NULL, 0x4000000)) say("mast: the program's thread can't be made\n");
    // The main thread is AppKit's, once the program shows a window; until then it waits.
    mast_ui_main();
    say("mast: the program's thread can't be made\n");
}

// Texts and lists.

uint64_t mast_open(const char *path, uint64_t flags, uint64_t mode) { return (uint64_t)(int64_t)open(path, (int)flags, (int)mode); }
uint64_t mast_openat(uint64_t folder, const char *path, uint64_t flags, uint64_t mode) { return (uint64_t)(int64_t)openat((int)folder, path, (int)flags, (int)mode); }
uint64_t mast_fcntl(uint64_t file, uint64_t what, uint64_t value) { return (uint64_t)(int64_t)fcntl((int)file, (int)what, value); }
uint64_t mast_ioctl(uint64_t file, uint64_t what, uint64_t value) { return (uint64_t)(int64_t)ioctl((int)file, what, value); }
uint64_t mast_format_double(char *to, uint64_t room, uint64_t letter, uint64_t precision, double number) {
    const char form[] = { '%', letter & 0x100 ? '#' : '.', letter & 0x100 ? '.' : '*', letter & 0x100 ? '*' : (char)letter, letter & 0x100 ? (char)letter : 0, 0 };
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wformat-nonliteral"
    return (uint64_t)(int64_t)snprintf(to, room, form, (int)precision, number);
#pragma clang diagnostic pop
}
const char *mast_version(void) { return "0.1"; }
const char *mast_strerror(uint32_t status) {
    static const char *const messages[] = {
        "There is no error.", "An argument isn't valid.", "There is no such file or folder.", "macOS doesn't allow access to a file or folder.",
        "The file isn't a Windows program, or it is damaged.", "The file is a DLL, and not a program.",
        "This version of Mast doesn't run this kind of Windows program. It runs native x86-64 programs.",
        "Mast's own files are missing or damaged.", "A running program uses the container.", "macOS reported an error.",
        "There is no status with this number." };
    return messages[status < 10 ? status : 10];
}

// mast_deliver(record): calls the block at 16 on the queue at 8 with the exit code at 24, and frees them all.
typedef struct { uint64_t first; dispatch_queue_t queue; void (^block)(int); int code; } Delivery;
extern void _Block_release(const void *);
static void deliver(void *at) {
    Delivery *d = at;
    d->block(d->code);
    _Block_release(d->block);
    dispatch_release(d->queue);
    free(d);
}
void mast_deliver(Delivery *d) { dispatch_async_f(d->queue, d, deliver); }

uint64_t mast_keychain_names(const void **out) {
    const void *names[] = { kSecClass, kSecClassGenericPassword, kSecAttrService, kSecAttrAccount, kSecReturnData, kSecValueData, kCFBooleanTrue,
                            &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks };
    memcpy(out, names, sizeof names);
    return 0;
}

static uint64_t first_thread;
uint64_t mast_set_first_thread(uint64_t t) { first_thread = t; return first_thread; }
// Only arm64 processes have pages of another size.
uint64_t mast_intel_4k(void *attributes) { (void)attributes; return 0; }
// Rosetta has AVX and AVX2, and says so to a process whose environment asks.
uint64_t mast_intel_spawn(pid_t *id, const char *path, const void *actions, const void *attributes, char *const *arguments, char *const *environment) {
    size_t n = 0;
    while (environment[n]) n++;
    char **more = malloc((n + 2) * sizeof *more);
    if (!more) return ENOMEM;
    memcpy(more, environment, n * sizeof *more);
    more[n] = "ROSETTA_ADVERTISE_AVX=1";
    more[n + 1] = NULL;
    int error = posix_spawn(id, path, actions, attributes, arguments, more);
    free(more);
    return (uint64_t)error;
}

// The translator's functions, which this build does without.

uint64_t (*x86_unpacker)(uint8_t *, uint64_t, const uint8_t *, uint64_t);
uint64_t mast_opcodes(void) { return 0; }
uint64_t mast_forms(void) { return 0; }
uint64_t x86_forget(uint64_t *t, uint64_t at, uint64_t size) { (void)t; (void)at; (void)size; return 0; }
uint64_t x86_alias(uint64_t *t, uint64_t a, uint64_t b) { (void)t; (void)a; (void)b; return 0; }
uint64_t x86_ahead(uint64_t *t, const uint64_t *what) { (void)t; (void)what; return 0; }
uint64_t x86_load(uint64_t *t, const void *at, uint64_t size, uint64_t low, const void *blocks, uint64_t bytes) {
    (void)t; (void)at; (void)size; (void)low; (void)blocks; (void)bytes; return 0; }
uint64_t x86_learn(uint64_t *t, uint64_t low, uint64_t extent, void *at, uint64_t size) { (void)t; (void)low; (void)extent; (void)at; (void)size; return 0; }
uint64_t x86_version(void) { return 0; }
uint64_t *x86_counts(void) { return NULL; }
uint64_t x86_wants_collect(void) { return 0; }
uint64_t x86_collect(uint64_t t) { (void)t; return 0; }
uint64_t x86_cache(uint64_t what) { (void)what; return 0; }
