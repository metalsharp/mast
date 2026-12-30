// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only

// host/tape.c: `mast record` and `mast replay`. A tape has every result that the Mac gave a process of a program's: what files
// said, the time, the network, input, and which thread ran when. A replay gives the same results in the same order and asks the Mac
// nothing, so the program does the same again, on another Mac too, and MAST_TRACE can watch it.
//
// - `runtime/imports` names the functions here, `tape_NAME`, for all functions of the Mac's whose results may differ from run to run.
//   Without a tape each calls NAME. Those that only compute are named there themselves.
// - A thread keeps the runtime's lock while it runs the program's code too, so one thread runs at a time. Whoever gets the
//   lock is on the tape, a turn. The lock goes around at the functions that wait, after TURN_CALLS calls of a thread, and at `pause`.
// - Code of Mast's that runs without the lock, as most of a watcher's, still has turns: a thread has one from each answer up to the next
//   function that may wait. So a thread that waits with the lock gives its turn away, but nobody else gets the lock.
// - What the runtime keeps has the same addresses each time: from memory of its own here, at HEAP and MAPS.
// - Memory that processes share is compared with a copy at each turn, and what others wrote goes on the tape.
// - Graphics engines draw with the Mac's GPU, into memory and from threads of their own. A tape ends where the first of their functions is
//   called, and the program goes on without one.
//
// The file: a page with the header, OPEN bytes that the process writes through a mapping, so that they are there however it ends, and
// chunks of OPEN bytes packed with LZ4, each after its size and its packed size.

#include "host/tape.h"
#include "host/state.h"

#include <arpa/inet.h>
#include <compression.h>
#include <CoreFoundation/CoreFoundation.h>
#include <CoreGraphics/CoreGraphics.h>
#include <dirent.h>
#include <dispatch/dispatch.h>
#include <dlfcn.h>
#include <errno.h>
#include <fcntl.h>
#include <ifaddrs.h>
#include <limits.h>
#include <libproc.h>
#include <mach/mach.h>
#include <mach/mach_time.h>
#include <mach/mach_vm.h>
#include <mach/thread_policy.h>
#include <mach-o/dyld.h>
#include <malloc/malloc.h>
#include <net/if.h>
#include <netdb.h>
#include <os/lock.h>
#include <os/os_sync_wait_on_address.h>
#include <poll.h>
#include <pthread.h>
#include <pwd.h>
#include <sched.h>
#include <Security/Security.h>
#include <signal.h>
#include <spawn.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/event.h>
#include <sys/file.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <sys/mount.h>
#include <sys/resource.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/sysctl.h>
#include <sys/wait.h>
#include <sys/xattr.h>
#include <termios.h>
#include <time.h>
#include <unistd.h>
#include <util.h>
#include "host/panel.h"
#include "host/print.h"

#if defined(__x86_64__)
// See host/intel/host.c.
extern uint64_t mast_intel_spawn(pid_t *id, const char *path, const void *actions, const void *attributes, char *const *arguments, char *const *environment);
#define posix_spawn mast_intel_spawn
#endif

typedef uint64_t u64;
#define P(a) ((void *)(uintptr_t)(a))
#define N(a) ((u64)(uintptr_t)(a))

#if defined(__x86_64__)
// The build for Rosetta 2 has no tapes: its processor runs the program's code by itself.
uint32_t mast_tape;
#endif

#define OPEN ((size_t)4 << 20)
#define FIRST 4096
#define HEAP 0x500000000000ull
#define HEAP_SIZE (64ull << 30)
#define MAPS (HEAP + 2 * HEAP_SIZE)
#define TURN_CALLS 4096
#define THREADS 4096
#define MAC_THREAD 2 // The main thread, which is AppKit's.

// The runtime's lock as it is without a tape.
extern void mast_runtime_lock(void);
extern void mast_runtime_unlock(void);
extern u64 mast_ui_event(u64 record, u64 kind, u64 id, u64 a, u64 b, u64 c, u64 d);
extern u64 mast_trace(u64 thread);
extern uint32_t mast_woken(u64 *to);
extern void mast_wake_these(const u64 *these, uint32_t n);
extern int64_t mast_log(const void *at, int64_t size);

// What a thread has here.
typedef struct {
    uint32_t number, depth, calls, pauses;
    uint32_t kept;   // It holds the lock in the program's code.
    uint32_t watches;
    uint32_t aside;  // What it does isn't the program's, but the trace's.
    int error;       // errno after the last call.
} Thread;
static __thread Thread me;

static void say(const char *format, ...) __attribute__((format(printf, 1, 2)));
static void say(const char *format, ...) {
    char line[1024] = "mast: ";
    va_list list;
    va_start(list, format);
    int n = 6 + vsnprintf(line + 6, sizeof line - 8, format, list);
    va_end(list);
    if (n > (int)sizeof line - 2) n = sizeof line - 2;
    line[n++] = '\n';
    mast_log(line, n);
}

// The stream of bytes. Only who holds the lock touches it.

typedef struct { char magic[8]; uint32_t version, open_used; u64 chunks; } Head;
static Head *head;
static uint8_t *open_part;
static int file = -1;
static u64 file_end;
static uint8_t *packed;
static u64 place; // Bytes on the tape up to here.

static void views_end(void);
static void flush_open(void) {
    if (!head->open_used) return;
    uint32_t sizes[2] = { head->open_used, 0 };
    sizes[1] = (uint32_t)compression_encode_buffer(packed + 8, OPEN + 65536, open_part, head->open_used, NULL, COMPRESSION_LZ4);
    // As large as it was: then it isn't packed.
    if (!sizes[1] || sizes[1] >= head->open_used) { memcpy(packed + 8, open_part, head->open_used); sizes[1] = head->open_used; }
    memcpy(packed, sizes, 8);
    if (pwrite(file, packed, sizes[1] + 8, (off_t)file_end) == (ssize_t)(sizes[1] + 8)) { file_end += sizes[1] + 8; head->chunks++; }
    else { mast_tape = TAPE_ENDED; views_end(); say("the tape ends here: the volume has no room for more"); }
    head->open_used = 0;
}
static void stream_put(const void *at, size_t size) {
    if (mast_tape != TAPE_RECORDS) return;
    const uint8_t *from = at;
    place += size;
    while (size) {
        size_t room = OPEN - head->open_used, n = size < room ? size : room;
        memcpy(open_part + head->open_used, from, n);
        head->open_used += (uint32_t)n;
        from += n;
        size -= n;
        if (head->open_used == OPEN) flush_open();
    }
}

static uint8_t *chunk;
static size_t chunk_size, chunk_at;
static u64 chunk_number;
static int next_chunk(void) {
    chunk_at = chunk_size = 0;
    if (chunk_number < head->chunks) {
        uint32_t sizes[2];
        if (pread(file, sizes, 8, (off_t)file_end) != 8 || sizes[0] > OPEN || sizes[1] > OPEN + 65536 || pread(file, packed, sizes[1], (off_t)file_end + 8) != (ssize_t)sizes[1]) return 0;
        file_end += 8 + sizes[1];
        chunk_number++;
        if (sizes[0] == sizes[1]) memcpy(chunk, packed, sizes[0]);
        else if (compression_decode_buffer(chunk, OPEN, packed, sizes[1], NULL, COMPRESSION_LZ4) != sizes[0]) return 0;
        chunk_size = sizes[0];
        return 1;
    }
    if (chunk_number == head->chunks && head->open_used) {
        chunk_number++;
        chunk_size = head->open_used;
        memcpy(chunk, open_part, chunk_size);
        return 1;
    }
    return 0;
}
static void over(const char *why) __attribute__((noreturn));
static void over(const char *why) {
    say("the tape ends here: %s", why);
    _exit(0);
}
static void stream_get(void *to, size_t size) {
    uint8_t *into = to;
    place += size;
    while (size) {
        if (chunk_at == chunk_size && !next_chunk()) over("the program was ended from outside");
        size_t n = chunk_size - chunk_at < size ? chunk_size - chunk_at : size;
        if (into) { memcpy(into, chunk + chunk_at, n); into += n; }
        chunk_at += n;
        size -= n;
    }
}
static int peeked = -1;
static uint8_t get_id(void) {
    if (peeked >= 0) { uint8_t b = (uint8_t)peeked; peeked = -1; return b; }
    uint8_t b;
    stream_get(&b, 1);
    return b;
}
static uint8_t peek_id(void) { if (peeked < 0) { uint8_t b; stream_get(&b, 1); peeked = b; } return (uint8_t)peeked; }

static Thread *volatile owner;  // Whose turn it is.
static Thread *volatile holder; // Who has the runtime's lock.
static inline int holds(void) { return owner == &me; }

static void put(const void *at, size_t size) { stream_put(at, size); }
static void put_number(u64 v) {
    uint8_t b[10];
    int n = 0;
    do { b[n] = (v & 127) | (v > 127 ? 128 : 0); v >>= 7; n++; } while (v);
    put(b, (size_t)n);
}
static u64 get_number(void) {
    u64 v = 0;
    uint8_t b;
    int shift = 0;
    do { stream_get(&b, 1); v |= (u64)(b & 127) << shift; shift += 7; } while (b & 128 && shift < 64);
    return v;
}
static void put_signed(u64 v) { put_number(v << 1 ^ (u64)((int64_t)v >> 63)); }
static u64 get_signed(void) { u64 v = get_number(); return v >> 1 ^ (0 - (v & 1)); }

// What is on the tape.
#define CALLS(X) \
    X(TURN) X(PASS) X(STAY) X(STOP) X(SHARED) X(EVENT) X(EXIT) X(COUNTER) X(MMAP) X(READ) X(PREAD) X(WRITE) X(PWRITE) X(CLOSE) X(DUP) X(LSEEK) X(FTRUNCATE) X(FSYNC) \
    X(FSTAT) X(FSTATAT) X(MKDIRAT) X(UNLINKAT) X(RENAMEAT) X(LINKAT) X(FDOPENDIR) X(READDIR) X(CLOSEDIR) X(FGETXATTR) X(FSETXATTR) X(FLOCK) X(FUTIMENS) \
    X(FCHFLAGS) X(ISATTY) X(OPENPTY) X(GETPID) X(RANDOM) X(CLOCK) X(NANOSLEEP) X(LOCALTIME) X(READLINK) X(TCGETATTR) X(TCSETATTR) X(FSTATFS) X(SYSCTL) \
    X(GETENV) X(BRIDGE) X(ACCESS) X(OPENFILE) X(OPENAT) X(FCNTL) X(IOCTL) X(FPATHCONF) X(FCHMOD) X(FCHMODAT) X(RMDIR) X(REALPATH) X(DLADDR) X(GETPWUID) X(GETUID) X(MKDIR) \
    X(WAITPID) X(KILL) X(PIPE) X(SPAWN) X(CONFINE) X(OFFLINE) X(INTERFACES) X(APPS) X(CRASH) X(SECTRUST) X(CERTIFICATE) X(CFDATA) X(CFARRAY) X(CFSTRING) X(CFCHARACTERS) \
    X(DISPLAY) X(EXECUTABLE) X(MSYNC) X(TRY_LOCK) X(STEAL_LOCK) X(THREAD_INFO) X(SOCKETPAIR) X(RECV) X(SEND) X(SETSOCKOPT) X(SOCKET) X(BIND) X(LISTEN) X(ACCEPT) X(CONNECT) \
    X(SHUTDOWN) X(POLL) X(GETSOCKOPT) X(SENDMSG) X(RECVMSG) X(SOCKNAME) X(PEERNAME) X(KQUEUE) X(KEVENT) X(ADDRINFO) X(NAMEINFO) X(HOSTNAME) X(IFINDEX) X(IFNAME) \
    X(SERVICE) X(PROTOCOL) X(RUSAGE) X(OWN_USAGE) X(UI) X(GDI) X(HOST_COUNTS) X(SECURE) X(LOCALE) X(CHANGES) X(SOCKETS) X(SHARE_WORD) X(VIEW) X(NAME_AT) X(SET_BORN) X(DUP2)
enum { NOTHING,
#define X(n) T_##n,
    CALLS(X)
#undef X
    T_LAST };
static const char *const names[] = { "nothing",
#define X(n) #n,
    CALLS(X)
#undef X
};
_Static_assert(T_LAST < 256, "a call is a byte");
static const char *name_of(uint8_t id) { return id < T_LAST ? names[id] : "something unknown"; }

static void lost(const char *asks, const char *has) __attribute__((noreturn));
static void lost(const char *asks, const char *has) {
    say("the replay left the tape: thread %u of the program asks for %s, and the tape has %s, %llu MB into it", me.number, asks, has, place >> 20);
    _exit(125);
}

// Memory that processes share, and words that the Mac sets while the program runs.

typedef struct { uint8_t *at, *copy; size_t size; } Region;
static Region regions[1024];
static int region_count;
#define PART 1024
static void watch(u64 at, size_t size) {
    if (region_count == 1024 || !size) return;
    Region *r = &regions[region_count];
    r->copy = malloc(size);
    if (!r->copy) return;
    r->at = P(at);
    r->size = size;
    memcpy(r->copy, r->at, size);
    region_count++;
}
static void unwatch(u64 at, u64 size) {
    for (int i = 0; i < region_count;) {
        if (N(regions[i].at) >= at && N(regions[i].at) < at + size) { free(regions[i].copy); regions[i] = regions[--region_count]; } else i++;
    }
}
static void put_shared(void) {
    for (int i = 0; i < region_count; i++) {
        Region *r = &regions[i];
        if (r->size > PART && !memcmp(r->at, r->copy, r->size)) continue;
        for (size_t from = 0; from < r->size; from += PART) {
            size_t n = r->size - from < PART ? r->size - from : PART;
            if (!memcmp(r->at + from, r->copy + from, n)) continue;
            memcpy(r->copy + from, r->at + from, n);
            uint8_t id = T_SHARED;
            stream_put(&id, 1);
            put_number(N(r->at + from));
            put_number(n);
            // The copy: others may write to the memory meanwhile.
            stream_put(r->copy + from, n);
        }
    }
}

// The memory that the runtimes of several processes share, such as the table of windows, others change at any time, and this one reads
// much of it without a lock. So with a tape the runtime has a view of its own of each piece, a file without a name. What others changed
// comes into it with each turn and each lock, which is on the tape, and what this process changed goes out before others can look.
typedef struct { uint8_t *real, *view, *base; size_t size; u64 number, high, unit; int file, theirs, maps; } View;
typedef struct { u64 at, size; int view; } Map;
#define VIEWS 1024
#define MAPS_OF_VIEWS 4096
static View views[VIEWS];
static Map view_maps[MAPS_OF_VIEWS];
static int view_count, view_map_count;
static int nameless(size_t size) {
    const char *folder = getenv("TMPDIR");
    char path[1024];
    snprintf(path, sizeof path, "%s/mast-tape-XXXXXX", folder && *folder ? folder : "/tmp");
    int f = mkstemp(path);
    if (f < 0) return -1;
    unlink(path);
    fcntl(f, F_SETFD, FD_CLOEXEC);
    if (ftruncate(f, (off_t)size)) { close(f); return -1; }
    return f;
}
static Map *view_map(u64 at) {
    for (int i = 0; i < view_map_count; i++) if (at - view_maps[i].at < view_maps[i].size) return &view_maps[i];
    return NULL;
}
// Where all processes have the word that this one has at `at`.
static u64 real_place(u64 at) {
    Map *m = view_map(at);
    return m && views[m->view].real ? N(views[m->view].real) + (at - m->at) : at;
}
// How much of it is in use: the table of windows says so itself.
static size_t in_use(const View *v) {
    if (!v->unit) return v->size;
    u64 a = *(volatile u64 *)(v->real + v->high), b = *(u64 *)(v->view + v->high), n = ((a > b ? a : b) + 1) * v->unit;
    return n < v->size ? n : v->size;
}
// `takes`: what others changed comes in too.
static void exchange(int number, int takes) {
    View *v = &views[number];
    if (!v->maps || !v->real) return;
    size_t all = in_use(v);
    if (!memcmp(v->view, v->base, all) && (!takes || !memcmp(v->real, v->base, all))) return;
    for (size_t from = 0; from < all; from += PART) {
        size_t n = all - from < PART ? all - from : PART;
        uint8_t *view = v->view + from, *base = v->base + from, *real = v->real + from;
        if (memcmp(view, base, n)) for (size_t i = 0; i < n; i++) if (view[i] != base[i]) {
            // In one go where it is a number: others may read it now.
            if (!(i & 7) && i + 8 <= n) { *(volatile u64 *)(real + i) = *(u64 *)(base + i) = *(u64 *)(view + i); i += 7; }
            else if (!(i & 3) && i + 4 <= n) { *(volatile uint32_t *)(real + i) = *(uint32_t *)(base + i) = *(uint32_t *)(view + i); i += 3; }
            else ((volatile uint8_t *)real)[i] = base[i] = view[i];
        }
        if (!takes || !memcmp(real, base, n)) continue;
        memcpy(base, real, n);
        memcpy(view, base, n);
        uint8_t id = T_VIEW;
        stream_put(&id, 1);
        put_number((u64)number);
        put_number(from);
        put_number(n);
        stream_put(base, n);
    }
}
static void exchange_all(int takes) { for (int i = 0; i < view_count; i++) exchange(i, takes); }
// After the tape's end the runtime has the real ones, at the same places.
static void views_end(void) {
    exchange_all(0);
    for (int i = 0; i < view_map_count; i++) {
        Map *m = &view_maps[i];
        mmap(P(m->at), m->size, PROT_READ | PROT_WRITE, MAP_SHARED | MAP_FIXED, views[m->view].theirs, 0);
    }
    view_count = view_map_count = 0;
}
static void get_shared(void) {
    while (peek_id() == T_SHARED || peek_id() == T_VIEW) {
        if (get_id() == T_VIEW) {
            u64 i = get_number(), from = get_number(), n = get_number();
            if (i >= VIEWS || !views[i].view || from + n > views[i].size) lost("shared memory", "another piece's");
            stream_get(views[i].view + from, n);
            continue;
        }
        u64 at = get_number(), n = get_number();
        stream_get(P(at), n);
    }
}

// Turns. Threads get them in the order in which they came for it, or in a replay in the tape's.

typedef struct Waiter { struct Waiter *next; Thread *who; uint32_t locks, go; pthread_cond_t more; } Waiter;
static pthread_mutex_t gate = PTHREAD_MUTEX_INITIALIZER;
static Waiter *waiters;
static uint32_t threads = MAC_THREAD, turn;

// A thread that the runtime didn't make is the Mac's: what it does in the runtime are events.
static uint32_t own_number(void) { if (!me.number) me.number = MAC_THREAD; return me.number; }
static void take(uint32_t locks) {
    pthread_mutex_lock(&gate);
    int playing = mast_tape == TAPE_PLAYS, others = 0;
    for (Waiter *w = waiters; w; w = w->next) others |= !w->locks || !holder;
    if (owner || (playing ? turn != me.number : others || (locks && holder))) {
        Waiter w = { NULL, &me, locks, 0, PTHREAD_COND_INITIALIZER }, **p = &waiters;
        while (*p) p = &(*p)->next;
        *p = &w;
        while (!w.go) {
            struct timespec until = { 30, 0 };
            if (!playing) { pthread_cond_wait(&w.more, &gate); continue; }
            // Nobody runs, and who is next doesn't come.
            if (pthread_cond_timedwait_relative_np(&w.more, &gate, &until) == ETIMEDOUT && !owner && !w.go) {
                char has[64];
                snprintf(has, sizeof has, "a turn of thread %u, which doesn't come", turn);
                lost("a turn", has);
            }
        }
        pthread_cond_destroy(&w.more);
    } else owner = &me;
    if (locks) holder = &me;
    pthread_mutex_unlock(&gate);
}
static void let_go(int unlocks) {
    pthread_mutex_lock(&gate);
    owner = NULL;
    if (unlocks) holder = NULL;
    for (Waiter **p = &waiters; *p; p = &(*p)->next) {
        Waiter *w = *p;
        if (mast_tape == TAPE_PLAYS ? w->who->number != turn : w->locks && holder) continue;
        *p = w->next;
        owner = w->who;
        if (w->locks) holder = w->who;
        w->go = 1;
        pthread_cond_signal(&w->more);
        break;
    }
    pthread_mutex_unlock(&gate);
}
static void next_turn(void) {
    uint8_t id = get_id();
    if (id == T_STOP) {
        char why[256] = { 0 };
        u64 n = get_number();
        stream_get(why, n < 255 ? n : 255);
        over(why);
    }
    if (id != T_TURN) lost("the end of its turn", name_of(id));
    turn = (uint32_t)get_number();
}

static void acquire(uint32_t locks) {
    own_number();
    take(locks);
    if (mast_tape == TAPE_RECORDS) {
        uint8_t id = T_TURN;
        stream_put(&id, 1);
        put_number(me.number);
        put_shared();
        exchange_all(1);
    } else if (mast_tape == TAPE_PLAYS) get_shared();
}
static void release(int unlocks) {
    u64 these[32];
    uint32_t n = unlocks ? mast_woken(these) : 0;
    if (mast_tape == TAPE_PLAYS) next_turn();
    else if (mast_tape == TAPE_RECORDS) exchange_all(0);
    let_go(unlocks);
    mast_wake_these(these, n);
}
// A turn for code that runs without the lock. When the tape ended while it waited, all is as without one.
static void acquire_turn(void) { acquire(0); if (mast_tape == TAPE_ENDED && holder != &me) release(0); }
// x86_host_clock_page(state, page): the interpreter, which runs without the lock, is about to read the page of the clocks.
// Windows writes the clocks there once in a millisecond at most, so what is younger than half of one stays: a thread that looks
// at them all the time then needs the lock only so often. With a tape each look counts.
//
// The runtime fills the page the first time. From then on only the times are written, for which nobody waits. While a program looks
// all the time, as games do between frames, a thread writes them as Windows does, and translated code reads the page like any other.
extern u64 mast_clock_page(u64 state, u64 page);
static void write_time(u64 at, uint64_t value) {
    // KSYSTEM_TIME: the low half, the high one, and that again. Who reads both halves apart compares the two high ones.
    typedef uint64_t __attribute__((aligned(4))) both;
    *(volatile uint32_t *)(at + 8) = (uint32_t)(value >> 32);
    atomic_thread_fence(memory_order_release);
    *(volatile both *)at = value;
}
void mast_write_clocks(u64 page) {
    uint64_t ticks = clock_gettime_nsec_np(CLOCK_MONOTONIC_RAW) / 100;
    write_time(page + 0x08, ticks);
    write_time(page + 0x14, clock_gettime_nsec_np(CLOCK_REALTIME) / 100 + 116444736000000000);
    write_time(page + 0x320, ticks / 156250);
}
#if defined(__aarch64__)
extern u64 *x86_host_plain(void);
enum { TICK = 500000, OFTEN = 64, ROUNDS = 100 };   // nanoseconds; looks in 10 ms; ticks until it asks whether anybody still looks
static os_unfair_lock clocks_lock = OS_UNFAIR_LOCK_INIT;
static int clocks_kept, clocks_looked, clocks_never;
static dispatch_semaphore_t clocks_wanted;
static void clocks_plain(u64 page, int on) { u64 table = *x86_host_plain(); if (table) atomic_store((_Atomic uint8_t *)(table + (page >> 12)), on ? 1 : 0); }
static void *keep_clocks(void *page) {
    pthread_setname_np("Windows' clocks");
    mach_timebase_info_data_t t;
    mach_timebase_info(&t);
    uint64_t tick = (uint64_t)TICK * t.denom / t.numer;
    thread_time_constraint_policy_data_t often = { (uint32_t)tick, (uint32_t)(tick / 20), (uint32_t)(tick / 4), TRUE };
    thread_policy_set(pthread_mach_thread_np(pthread_self()), THREAD_TIME_CONSTRAINT_POLICY, (thread_policy_t)&often, THREAD_TIME_CONSTRAINT_POLICY_COUNT);
    for (;;) {
        dispatch_semaphore_wait(clocks_wanted, DISPATCH_TIME_FOREVER);
        for (int round = 1;; round++) {
            mach_wait_until(mach_absolute_time() + tick);
            mast_write_clocks((u64)page);
            if (round % ROUNDS == 0) {
                // The next look comes here again, and says that somebody does.
                os_unfair_lock_lock(&clocks_lock);
                clocks_looked = 0;
                clocks_plain((u64)page, 0);
                os_unfair_lock_unlock(&clocks_lock);
            } else if (round % ROUNDS == 10 && round > ROUNDS) {
                os_unfair_lock_lock(&clocks_lock);
                int over = !clocks_looked;
                if (over) clocks_kept = 0;
                os_unfair_lock_unlock(&clocks_lock);
                if (over) break;
            }
        }
    }
    return NULL;
}
// One check of translated code serves accesses up to a page further, so what comes after the page has to be readable.
static int clocks_followed(u64 page) {
    void *next = (void *)(page + 4096);
    // Nothing is there, or what Mast keeps from everybody: no program gets memory there.
    mach_vm_address_t at = page + 4096;
    mach_vm_size_t size = 0;
    vm_region_basic_info_data_64_t info;
    mach_msg_type_number_t count = VM_REGION_BASIC_INFO_COUNT_64;
    mach_port_t object;
    int above = mach_vm_region(mach_task_self(), &at, &size, VM_REGION_BASIC_INFO_64, (vm_region_info_t)&info, &count, &object);
    if (!above && at < page + 8192 && info.max_protection != PROT_NONE) return info.protection & PROT_READ;
    return mmap(next, 4096, PROT_READ, MAP_PRIVATE | MAP_ANON | MAP_FIXED, -1, 0) == next;
}
// Whether the thread writes the times, or does from now on.
static int clocks_keep(u64 page, uint64_t now) {
    static uint64_t since;
    static int looks;
    int start = 0;
    if (!os_unfair_lock_trylock(&clocks_lock)) return 0;
    if (!clocks_kept && !clocks_never) {
        if (now - since > 10000000) { since = now; looks = 0; }
        if (++looks >= OFTEN) {
            pthread_t t;
            if (!clocks_wanted) {
                clocks_wanted = dispatch_semaphore_create(0);
                if (!clocks_followed(page) || pthread_create(&t, NULL, keep_clocks, (void *)page)) clocks_never = 1; else pthread_detach(t);
            }
            looks = 0;
            if (!clocks_never) { mast_write_clocks(page); clocks_kept = start = 1; }
        }
    }
    int kept = clocks_kept;
    if (kept) { clocks_looked = 1; clocks_plain(page, 1); }
    os_unfair_lock_unlock(&clocks_lock);
    if (start) dispatch_semaphore_signal(clocks_wanted);
    return kept;
}
#endif
static _Atomic uint64_t written;
// ARM64EC code reads the page without anybody who hears of it, so a thread writes the times from the start of such a process on. It does
// that as often as Windows with a program that asks for a fine clock, or nearly.
static void *show_time(void *page) {
    pthread_setname_np("Windows' clocks");
    for (;;) {
        uint64_t now = clock_gettime_nsec_np(CLOCK_UPTIME_RAW), last = atomic_load_explicit(&written, memory_order_acquire);
        if (now - last >= 500000 && atomic_compare_exchange_strong(&written, &last, now)) mast_write_clocks((u64)page);
        usleep(4000);
    }
    return NULL;
}
void mast_show_time(u64 page) {
    pthread_t t;
    if (!pthread_create(&t, NULL, show_time, (void *)page)) pthread_detach(t);
}
u64 x86_host_clock_page(u64 state, u64 page) {
    uint64_t now = clock_gettime_nsec_np(CLOCK_UPTIME_RAW), last = atomic_load_explicit(&written, memory_order_acquire);
    if (!mast_tape && last) {
#if defined(__aarch64__)
        if (clocks_keep(page, now)) return 0;
#endif
        // One writes, the others find what is there.
        if (now - last >= 500000 && atomic_compare_exchange_strong(&written, &last, now)) mast_write_clocks(page);
        return 0;
    }
    uint64_t was = *(volatile uint64_t *)(state + THREAD_IN_GUEST);
    if (was == 1) __atomic_store_n((uint64_t *)(state + THREAD_IN_GUEST), 2, __ATOMIC_RELEASE);
    mast_runtime_lock();
    mast_clock_page(state, page);
    atomic_store_explicit(&written, now, memory_order_release);
    mast_runtime_unlock();
    if (was == 1) {
        __atomic_store_n((uint64_t *)(state + THREAD_IN_GUEST), 1, __ATOMIC_RELAXED);
        __atomic_thread_fence(__ATOMIC_SEQ_CST);
    }
    return 0;
}

// mast_runtime_lock and mast_runtime_unlock with a tape, see host/threads.s.
void mast_tape_lock(void) {
    int before = errno;
    if (holder == &me) me.depth++;
    else if (!holds()) acquire(1);
    else if (!holder) holder = &me;
    else { release(0); acquire(1); }
    errno = before;
}
void mast_tape_unlock(void) {
    int before = errno;
    if (me.depth) me.depth--;
    else {
        if (!holds()) acquire(0);
        release(1);
        if (me.watches && mast_tape != TAPE_ENDED) acquire_turn();
    }
    errno = before;
}
// The same where the program's code begins and ends: with a tape the thread keeps the lock.
void mast_tape_guest_unlock(void) {
    if (mast_tape == TAPE_ENDED) { mast_tape_unlock(); return; }
    me.kept = 1;
}
// Whether the lock went around here is on the tape: only then somebody waited for it.
static void pass_on(void) {
    me.calls = 0;
    if (mast_tape == TAPE_PLAYS) {
        uint8_t id = get_id();
        if (id == T_STAY) return;
        if (id != T_PASS) lost("whether it goes on", name_of(id));
    } else {
        pthread_mutex_lock(&gate);
        uint8_t id = waiters ? T_PASS : T_STAY;
        pthread_mutex_unlock(&gate);
        stream_put(&id, 1);
        if (id == T_STAY) return;
    }
    release(1);
    acquire(1);
}
void mast_tape_guest_lock(void) {
    if (!me.kept) { mast_tape_lock(); return; }
    me.kept = 0;
    if (++me.calls >= TURN_CALLS && !me.depth && mast_tape != TAPE_ENDED) pass_on();
}

// MAST_TAPE_SAY, a file, gets a line of each answer, to see where a replay goes another way.
static FILE *told;
static void tell(const char *what, u64 a, u64 b, u64 r) { if (told) fprintf(told, "%llu %u %s %llx %llx = %llx\n", place, me.number, what, a, b, r); }

// The answers. `ask` says whether the Mac is to be asked, and else gets the answer from the tape, whose result `answered` gives. What a
// function wrote to memory follows, by `keep`: its size is on the tape, too.

static u64 played;
static inline int off(void) { return __builtin_expect(!mast_tape, 1) || mast_tape == TAPE_ENDED || me.aside; }
static uint8_t digest(u64 a, u64 b) { u64 h = (a ^ b * 31) * 0x9E3779B97F4A7C15ull; return (uint8_t)(h >> 56); }

// What gives its answer at once, so that the thread keeps the lock if it has it.
static int quick(uint8_t id, u64 a) {
    switch (id) {
    case T_COUNTER: case T_MMAP: case T_DUP: case T_LSEEK: case T_FSTAT: case T_GETPID: case T_RANDOM: case T_CLOCK: case T_LOCALTIME: case T_GETENV: case T_SYSCTL:
    case T_GETUID: case T_KILL: case T_PIPE: case T_CFDATA: case T_CFARRAY: case T_CFSTRING: case T_CFCHARACTERS: case T_TRY_LOCK: case T_STEAL_LOCK:
    case T_THREAD_INFO: case T_SOCKETPAIR: case T_SOCKET: case T_KQUEUE: case T_RUSAGE: case T_OWN_USAGE: case T_HOST_COUNTS: return 1;
    case T_SHARE_WORD: return a != 1;
    }
    return 0;
}
static int ask(uint8_t id, u64 a, u64 b) {
    own_number();
    if (holds() && !quick(id, a)) release(0);
    if (!holds() && (mast_tape == TAPE_PLAYS || quick(id, a))) acquire_turn();
    if (mast_tape != TAPE_PLAYS) return 1;
    // The function let the lock go while it ran, and got it again.
    while (peek_id() == T_TURN || peek_id() == T_STOP) {
        if (holder != &me || me.depth) lost(name_of(id), "a turn");
        release(1);
        acquire(1);
    }
    uint8_t has = get_id(), sum;
    if (has != id) lost(name_of(id), name_of(has));
    stream_get(&sum, 1);
    if (sum != digest(a, b)) { char text[80]; snprintf(text, sizeof text, "the same for other arguments than %llx and %llx", (unsigned long long)a, (unsigned long long)b); lost(name_of(id), text); }
    played = get_signed();
    me.error = (int)get_number();
    tell(name_of(id), a, b, played);
    return 0;
}
static u64 answered(uint8_t id, u64 a, u64 b, u64 result) {
    if (mast_tape == TAPE_PLAYS) { errno = me.error; return played; }
    me.error = errno;
    // The tape may have ended meanwhile.
    if (mast_tape != TAPE_RECORDS) return result;
    if (!holds()) { acquire_turn(); if (mast_tape != TAPE_RECORDS) return result; }
    uint8_t first[2] = { id, digest(a, b) };
    put(first, 2);
    put_signed(result);
    put_number((u64)me.error);
    tell(name_of(id), a, b, result);
    errno = me.error;
    return result;
}
#define ANSWER(id, a, b, call) ({ u64 a_ = (a), b_ = (b), got = 0; if (ask(id, a_, b_)) { me.aside++; got = (u64)(call); me.aside--; } answered(id, a_, b_, got); })
// What it asks the runtime itself, as the making of apps does, is part of the answer.
// A function that says with -1 that it failed, in 32 bits.
#define ANSWER32(id, a, b, call) ANSWER(id, a, b, (int64_t)(int32_t)(call))

static void keep(u64 at, u64 size) {
    int before = errno;
    if (mast_tape == TAPE_PLAYS) {
        u64 n = get_number();
        if (at) stream_get(P(at), n); else stream_get(NULL, n);
    } else if (mast_tape == TAPE_RECORDS) {
        if (!at) size = 0;
        put_number(size);
        if (size) put(P(at), size);
    }
    errno = before;
}
static void keep_text(u64 at) { keep(at, mast_tape == TAPE_PLAYS || !at ? 0 : strlen(P(at)) + 1); }
// A text that the Mac has: a replay's own copy stays. 0 stays 0.
static u64 keep_string(u64 at) {
    if (mast_tape != TAPE_PLAYS) { put_number(at ? strlen(P(at)) + 1 : 0); if (at) put(P(at), strlen(P(at)) + 1); return at; }
    u64 n = get_number();
    if (!n) return 0;
    char *copy = malloc(n);
    stream_get(copy, n);
    return N(copy);
}
// Bytes that the Mac has, with their number.
static u64 keep_bytes(u64 at, u64 size) {
    if (mast_tape != TAPE_PLAYS) { put_number(size); if (size) put(P(at), size); return at; }
    u64 n = get_number();
    void *copy = malloc(n + 1);
    stream_get(copy, n);
    return N(copy);
}

static void end_tape(const char *why) {
    if (mast_tape != TAPE_RECORDS) return;
    uint8_t id = T_STOP;
    put(&id, 1);
    put_number(strlen(why));
    put(why, strlen(why));
    flush_open();
    say("the tape ends here: %s", why);
    mast_tape = TAPE_ENDED;
    views_end();
}
void mast_tape_engine(const char *name) {
    if (mast_tape == TAPE_PLAYS) { if (peek_id() == T_STOP) next_turn(); lost("a function of an engine's", name_of(peek_id())); }
    if (mast_tape != TAPE_RECORDS) return;
    char why[256];
    snprintf(why, sizeof why, "the program calls %s, and what engines do can't be recorded", name ? name : "an engine");
    end_tape(why);
}

// The runtime's memory: pieces in sizes of a few kinds, from HEAP up, and what is free of each kind. It is a zone of malloc's, so that
// functions of the Mac's side can free them.

typedef struct Free { struct Free *next; } Free;
static Free *frees[256];
static u64 heap_at = HEAP, maps_at = MAPS;
static os_unfair_lock heap_lock = OS_UNFAIR_LOCK_INIT;
// The kinds: 16 bytes apart up to 1,024, then four between each power of two and the next.
static uint32_t kind_of(size_t size) {
    if (size <= 1024) return (uint32_t)((size + 15) / 16);
    uint32_t top = 63 - (uint32_t)__builtin_clzll(size - 1);
    return 65 + (top - 10) * 4 + (uint32_t)((size - 1) >> (top - 2) & 3);
}
static size_t size_of(uint32_t kind) {
    if (kind <= 64) return kind ? (size_t)kind * 16 : 16;
    uint32_t top = 10 + (kind - 65) / 4;
    return ((size_t)1 << top) + ((size_t)((kind - 65) & 3) + 1) * ((size_t)1 << (top - 2));
}
static size_t zone_size(malloc_zone_t *z, const void *p) { return N(p) > HEAP && N(p) < heap_at ? size_of((uint32_t)((const u64 *)p)[-2]) : 0; }
static void *zone_calloc(malloc_zone_t *z, size_t n, size_t each) {
    size_t size;
    if (__builtin_mul_overflow(n, each, &size) || size > HEAP_SIZE / 4) return NULL;
    uint32_t kind = kind_of(size);
    os_unfair_lock_lock(&heap_lock);
    Free *f = frees[kind];
    if (f) frees[kind] = f->next;
    else {
        size_t whole = size_of(kind) + 16;
        if (heap_at + whole > HEAP + HEAP_SIZE) { os_unfair_lock_unlock(&heap_lock); return NULL; }
        u64 *p = P(heap_at);
        heap_at += whole;
        p[0] = kind;
        f = (Free *)(p + 2);
    }
    os_unfair_lock_unlock(&heap_lock);
    if (size) memset(f, 0, size); else f->next = NULL;
    return f;
}
static void *zone_malloc(malloc_zone_t *z, size_t size) { return zone_calloc(z, 1, size); }
static void zone_free(malloc_zone_t *z, void *p) {
    if (!p) return;
    uint32_t kind = (uint32_t)((u64 *)p)[-2];
    os_unfair_lock_lock(&heap_lock);
    ((Free *)p)->next = frees[kind];
    frees[kind] = p;
    os_unfair_lock_unlock(&heap_lock);
}
static void *zone_realloc(malloc_zone_t *z, void *p, size_t size) {
    void *q = zone_calloc(z, 1, size);
    if (p && q) { size_t had = zone_size(z, p); memcpy(q, p, had < size ? had : size); zone_free(z, p); }
    return q;
}
static void *zone_valloc(malloc_zone_t *z, size_t size) { return NULL; }
static void zone_nothing(malloc_zone_t *z) {}
static size_t zone_good(malloc_zone_t *z, size_t size) { return size_of(kind_of(size)); }
static boolean_t zone_check(malloc_zone_t *z) { return 1; }
static void zone_print(malloc_zone_t *z, boolean_t all) {}
static void zone_log(malloc_zone_t *z, void *p) {}
static void zone_statistics(malloc_zone_t *z, malloc_statistics_t *s) { memset(s, 0, sizeof *s); }
static kern_return_t zone_list(task_t t, void *c, unsigned m, vm_address_t z, memory_reader_t r, vm_range_recorder_t v) { return 0; }
static struct malloc_introspection_t introspection = { .enumerator = zone_list, .good_size = zone_good, .check = zone_check, .print = zone_print, .log = zone_log,
    .force_lock = zone_nothing, .force_unlock = zone_nothing, .statistics = zone_statistics };
static malloc_zone_t zone = { .size = zone_size, .malloc = zone_malloc, .calloc = zone_calloc, .valloc = zone_valloc, .free = zone_free, .realloc = zone_realloc,
    .destroy = zone_nothing, .zone_name = "Mast's tape", .introspect = &introspection, .version = 3 };
// Where the runtime asks for memory, it still has these addresses after the tape's end: one piece may grow out of another.
static inline int own_heap(void) { return __builtin_expect(mast_tape != 0, 0) && !me.aside; }

u64 tape_malloc(u64 n) { return own_heap() ? N(zone_calloc(&zone, 1, n)) : N(malloc(n)); }
// Small pieces of whole pages begin at one: a thread's record is such, with the registers that each call saves and gets back,
// and at an unlucky address that takes half as long again.
u64 tape_calloc(u64 n, u64 each) {
    if (own_heap()) return N(zone_calloc(&zone, n, each));
    u64 size = n * each;
    void *p;
    if (n != 1 || !size || size & 0xFFF || size > 0x4000 || posix_memalign(&p, 0x1000, size)) return N(calloc(n, each));
    return N(memset(p, 0, size));
}
u64 tape_realloc(u64 p, u64 n) { return own_heap() && (!p || zone_size(&zone, P(p))) ? N(zone_realloc(&zone, P(p), n)) : N(realloc(P(p), n)); }
u64 tape_free(u64 p) { if (mast_tape && zone_size(&zone, P(p))) zone_free(&zone, P(p)); else free(P(p)); return 0; }

// Maps. A replay has a file without a name for each that the program shared, by its number on the volume.
static struct { u64 number; int file; } shared_files[1024];
static int shared_count;
static int shared_file(u64 number, u64 size) {
    int i = 0;
    while (i < shared_count && shared_files[i].number != number) i++;
    if (i == 1024) return -1;
    if (i == shared_count) {
        const char *folder = getenv("TMPDIR");
        char path[1024];
        snprintf(path, sizeof path, "%s/mast-replay-XXXXXX", folder && *folder ? folder : "/tmp");
        int f = mkstemp(path);
        if (f < 0) return -1;
        unlink(path);
        fcntl(f, F_SETFD, FD_CLOEXEC);
        shared_files[i].number = number;
        shared_files[i].file = f;
        shared_count++;
    }
    struct stat s;
    if (!fstat(shared_files[i].file, &s) && (u64)s.st_size < size) ftruncate(shared_files[i].file, (off_t)size);
    return shared_files[i].file;
}
u64 tape_mmap(u64 at, u64 size, u64 protection, u64 flags, u64 fd, u64 offset) {
    if (!mast_tape || me.aside) return N(mmap(P(at), size, (int)protection, (int)flags, (int)fd, (off_t)offset));
    int fixed = (flags & MAP_FIXED) != 0;
    if (!fixed) { at = __atomic_fetch_add(&maps_at, (size + 0xFFFF) & ~0xFFFFull, __ATOMIC_RELAXED); flags |= MAP_FIXED; }
    else if (region_count) unwatch(at, size);
    if ((flags & MAP_ANON) || mast_tape == TAPE_ENDED) return N(mmap(P(at), size, (int)protection, (int)flags, (int)fd, (off_t)offset));
    int shared = (flags & MAP_SHARED) != 0;
    // What is on the tape: the map's address, the file's number, how much of the map the file has, and that.
    u64 facts[2] = { 0, 0 };
    u64 r = ANSWER(T_MMAP, size, offset, mmap(P(at), size, (int)protection | (shared ? 0 : PROT_READ), (int)flags, (int)fd, (off_t)offset));
    if (r == ~0ull) return r;
    if (mast_tape == TAPE_RECORDS) {
        struct stat s;
        if (!fstat((int)fd, &s)) { facts[0] = s.st_ino; facts[1] = (u64)s.st_size <= offset ? 0 : (u64)s.st_size - offset < size ? (u64)s.st_size - offset : size; }
        keep(N(facts), 16);
        keep(r, facts[1]);
        // A file without a name is this process's own, as nearly all are.
        if (shared && s.st_nlink && facts[1] <= (16 << 20)) watch(r, facts[1]);
        return r;
    }
    keep(N(facts), 16);
    if (shared) {
        int f = shared_file(facts[0], offset + size);
        // Its place in the file is a multiple of the Mac's own pages, or as here of 4 KB.
        if (f < 0 || mmap(P(at), size, PROT_READ | PROT_WRITE, MAP_SHARED | MAP_FIXED, f, (off_t)offset) != P(at)) lost("shared memory", "a piece that this Mac has no room for");
    } else mmap(P(at), size, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_FIXED | MAP_ANON, -1, 0);
    keep(at, 0);
    if ((protection & 3) != 3) mprotect(P(at), size, (int)protection);
    return r;
}
// What the runtime shares with those of other processes: the first `size` bytes of a file.
static u64 open_view(u64 at, u64 size, int fd, u64 facts[2]) {
    struct stat s;
    int i = 0;
    if (view_map_count == MAPS_OF_VIEWS || fstat(fd, &s) || (u64)s.st_size < size) { errno = EINVAL; return ~0ull; }
    while (i < view_count && !(views[i].maps && views[i].number == s.st_ino && views[i].size == size)) i++;
    if (i == view_count) {
        for (i = 0; i < view_count && views[i].maps; i++) { }
        if (i == VIEWS) { errno = ENOMEM; return ~0ull; }
        View v = { .size = size, .number = s.st_ino, .theirs = fcntl(fd, F_DUPFD_CLOEXEC, 64), .file = nameless(size), .base = calloc(1, size) };
        if (v.theirs < 0 || v.file < 0 || !v.base) return ~0ull;
        v.real = mmap(NULL, size, PROT_READ | PROT_WRITE, MAP_SHARED, v.theirs, 0);
        v.view = mmap(NULL, size, PROT_READ | PROT_WRITE, MAP_SHARED, v.file, 0);
        if (v.real == MAP_FAILED || v.view == MAP_FAILED) return ~0ull;
        for (size_t from = 0; from < size; from += PART) {
            static const uint8_t nothing[PART];
            size_t n = size - from < PART ? size - from : PART;
            if (!memcmp(v.real + from, nothing, n)) continue;
            memcpy(v.base + from, v.real + from, n);
            memcpy(v.view + from, v.base + from, n);
        }
        views[i] = v;
        if (i == view_count) view_count++;
    }
    facts[0] = (u64)i;
    facts[1] = 1;
    return N(mmap(P(at), size, PROT_READ | PROT_WRITE, MAP_SHARED | MAP_FIXED, views[i].file, 0));
}
u64 tape_share_map(u64 fd, u64 size) {
    if (off()) return N(mmap(NULL, size, PROT_READ | PROT_WRITE, MAP_SHARED, (int)fd, 0));
    u64 at = __atomic_fetch_add(&maps_at, (size + 0xFFFF) & ~0xFFFFull, __ATOMIC_RELAXED), facts[2] = { 0, 0 };
    u64 r = ANSWER(T_MMAP, size, 1, open_view(at, size, (int)fd, facts));
    if (r == ~0ull) return r;
    keep(N(facts), 16);
    View *v = &views[facts[0] < VIEWS ? facts[0] : 0];
    if (mast_tape == TAPE_PLAYS) {
        if (!v->maps) {
            *v = (View){ .size = size, .file = nameless(size) };
            v->view = v->file < 0 ? MAP_FAILED : mmap(NULL, size, PROT_READ | PROT_WRITE, MAP_SHARED, v->file, 0);
        }
        if (v->view == MAP_FAILED || mmap(P(at), size, PROT_READ | PROT_WRITE, MAP_SHARED | MAP_FIXED, v->file, 0) != P(at)) lost("shared memory", "a piece that this Mac has no room for");
    }
    keep(at, size);
    if (mast_tape == TAPE_ENDED) return r;
    v->maps++;
    view_maps[view_map_count++] = (Map){ at, size, (int)facts[0] };
    return r;
}
static void drop_view(u64 at) {
    Map *m = view_map(at);
    if (!m) return;
    View *v = &views[m->view];
    if (v->maps == 1) {
        if (v->real) { exchange(m->view, 0); munmap(v->real, v->size); close(v->theirs); }
        munmap(v->view, v->size);
        close(v->file);
        free(v->base);
        v->view = NULL;
    }
    v->maps--;
    *m = view_maps[--view_map_count];
}
u64 tape_munmap(u64 at, u64 size) { if (!me.aside) { if (region_count) unwatch(at, size); if (view_map_count) drop_view(at); } return (u64)munmap(P(at), size); }
u64 tape_msync(u64 at, u64 size, u64 how) { return off() ? (u64)msync(P(at), size, (int)how) : ANSWER32(T_MSYNC, size, how, msync(P(at), size, (int)how)); }
extern u64 mast_try_lock(u64 word, u64 value), mast_steal_lock(u64 word, u64 old, u64 value);
static u64 locked(u64 r, u64 word, u64 value) {
    if (!r) return r;
    Map *m = view_map(word);
    if (mast_tape == TAPE_PLAYS) { *(volatile u64 *)P(word) = value; get_shared(); }
    else if (mast_tape == TAPE_RECORDS) { if (m) exchange(m->view, 1); else put_shared(); }
    return r;
}
extern u64 mast_unlock(u64 word);
u64 tape_unlock(u64 word) {
    Map *m = off() ? NULL : view_map(word);
    if (m && mast_tape == TAPE_RECORDS) {
        View *v = &views[m->view];
        exchange(m->view, 0);
        *(u64 *)(v->base + (word - m->at)) = 0;
        mast_unlock(real_place(word));
    }
    return mast_unlock(word);
}
u64 tape_try_lock(u64 word, u64 value) { return off() ? mast_try_lock(word, value) : locked(ANSWER(T_TRY_LOCK, word, 0, mast_try_lock(real_place(word), value)), word, value); }
u64 tape_steal_lock(u64 word, u64 old, u64 value) { return off() ? mast_steal_lock(word, old, value) : locked(ANSWER(T_STEAL_LOCK, word, 0, mast_steal_lock(real_place(word), old, value)), word, value); }
extern u64 mast_share_word(u64 what, u64 a, u64 b, u64 c);
u64 tape_share_word(u64 what, u64 a, u64 b, u64 c) {
    if (off()) return mast_share_word(what, a, b, c);
    Map *m = view_map(what == 3 ? b : a);
    // 5: the piece at a says at a + b how many parts of c bytes are in use.
    if (what == 5) { if (m) { views[m->view].high = b; views[m->view].unit = c; } return 1; }
    u64 real_a = a, real_b = b, real_c = c;
    if (mast_tape == TAPE_RECORDS) {
        exchange_all(0);
        if (what == 3) { real_b = real_place(b); real_c = real_place(c); } else real_a = real_place(a);
        // These words are set when another process ends.
        if (what == 3 && !m) { watch(b, 4); watch(c, 4); }
    }
    u64 r = ANSWER(T_SHARE_WORD, what, a, mast_share_word(what, real_a, real_b, real_c));
    if (what == 4) { if (mast_tape == TAPE_PLAYS) { ++*(volatile uint32_t *)P(a); get_shared(); } else if (mast_tape == TAPE_RECORDS) { if (m) exchange(view_map(a) ? view_map(a)->view : 0, 1); else put_shared(); } }
    return r;
}

// Waiting. A replay doesn't: whose turn is next runs.

extern u64 mast_sleep_on(u64 at, u64 units), mast_wake(u64 at);
u64 tape_sleep_on(u64 at, u64 units) {
    // A watcher has the lock here too.
    if (mast_tape && holds()) release(0);
    return mast_tape == TAPE_PLAYS ? 0 : mast_sleep_on(at, units);
}
u64 tape_wake(u64 at) { if (mast_tape != TAPE_PLAYS) mast_wake(at); return 0; }
extern void mast_yield(void);
u64 tape_yield(void) { if (mast_tape != TAPE_PLAYS) mast_yield(); return 0; }
u64 tape_nanosleep(u64 a, u64 b) {
    if (off()) return (u64)nanosleep(P(a), P(b));
    u64 r = ANSWER32(T_NANOSLEEP, 0, 0, nanosleep(P(a), P(b)));
    if (r) keep(b, 16);
    return r;
}

// Clocks and chance.

u64 tape_clock(u64 which) { return off() ? clock_gettime_nsec_np((clockid_t)which) : ANSWER(T_CLOCK, which, 0, clock_gettime_nsec_np((clockid_t)which)); }
u64 tape_mach_time(void) { return off() ? mach_absolute_time() : ANSWER(T_CLOCK, 100, 0, mach_absolute_time()); }
extern u64 mast_counter_scale(void), mast_counter_rate(void);
u64 tape_counter_rate(void) { return off() ? mast_counter_rate() : ANSWER(T_CLOCK, 101, 0, mast_counter_rate()); }
// 0: the program doesn't make the time of the counter by itself.
u64 tape_counter_scale(void) { return mast_tape && !me.aside ? 0 : mast_counter_scale(); }
u64 tape_random(u64 to, u64 size) { if (off()) { arc4random_buf(P(to), size); return 0; } ANSWER(T_RANDOM, size, 0, (arc4random_buf(P(to), size), 0)); keep(to, size); return 0; }
u64 tape_localtime(u64 time, u64 to) {
    if (off()) return N(localtime_r(P(time), P(to)));
    ANSWER(T_LOCALTIME, *(u64 *)P(time), 0, (localtime_r(P(time), P(to)), 0));
    keep(to, sizeof(struct tm));
    ((struct tm *)P(to))->tm_zone = NULL;
    return to;
}
// What `rdtsc` and `pause` in the program's code do with a tape, see cpu/host.s. Who waits by looking again and again lets
// others run: the word at `safepoint` has the code stop at its next instruction, and there the lock goes around.
static u64 from_code(u64 what, u64 *safepoint) {
    if (what == 1) {
        if (!off() && !me.depth && ++me.pauses % 64 == 0) { me.calls = TURN_CALLS; *safepoint = 1; }
        return 0;
    }
#if defined(__x86_64__)
    return 0;
#else
    u64 count = 0;
    if (off() || ask(T_COUNTER, 0, 0)) __asm__ volatile("isb\n mrs %0, cntvct_el0" : "=r"(count));
    return off() ? count : answered(T_COUNTER, 0, 0, count);
#endif
}

// Files.

#define PATH2(name, id, args, first, second, call) u64 tape_##name args { return off() ? (u64)(int64_t)(call) : ANSWER32(id, first, second, call); }
extern u64 mast_open(u64 path, u64 flags, u64 mode), mast_openat(u64 fd, u64 path, u64 flags, u64 mode), mast_fcntl(u64 fd, u64 what, u64 a), mast_ioctl(u64 fd, u64 what, u64 a);
// Of several processes that make one file at the same moment, macOS tells some that there is no such file, though it is there then:
// with O_CREAT and without O_EXCL they ask again. In a folder that is gone that stays the answer.
static u64 opened(u64 at, u64 path, u64 flags, u64 mode, int there) {
    for (int i = 0;; i++) {
        u64 r = there ? mast_openat(at, path, flags, mode) : mast_open(path, flags, mode);
        if ((int32_t)r != -1 || errno != ENOENT || (flags & (O_CREAT | O_EXCL)) != O_CREAT || i == 8) return r;
    }
}
PATH2(open, T_OPENFILE, (u64 path, u64 flags, u64 mode), flags, 0, opened(0, path, flags, mode, 0))
PATH2(openat, T_OPENAT, (u64 fd, u64 path, u64 flags, u64 mode), fd, flags, opened(fd, path, flags, mode, 1))
PATH2(close, T_CLOSE, (u64 fd), fd, 0, close((int)fd))
PATH2(dup, T_DUP, (u64 fd), fd, 0, dup((int)fd))
PATH2(dup2, T_DUP2, (u64 fd, u64 to), fd, to, dup2((int)fd, (int)to))
PATH2(ftruncate, T_FTRUNCATE, (u64 fd, u64 size), fd, size, ftruncate((int)fd, (off_t)size))
PATH2(fsync, T_FSYNC, (u64 fd), fd, 0, fsync((int)fd))
PATH2(mkdirat, T_MKDIRAT, (u64 fd, u64 path, u64 mode), fd, 0, mkdirat((int)fd, P(path), (mode_t)mode))
PATH2(unlinkat, T_UNLINKAT, (u64 fd, u64 path, u64 how), fd, how, unlinkat((int)fd, P(path), (int)how))
PATH2(renameat, T_RENAMEAT, (u64 a, u64 from, u64 b, u64 to), a, b, renameat((int)a, P(from), (int)b, P(to)))
PATH2(linkat, T_LINKAT, (u64 a, u64 from, u64 b, u64 to, u64 how), a, b, linkat((int)a, P(from), (int)b, P(to), (int)how))
PATH2(fsetxattr, T_FSETXATTR, (u64 fd, u64 name, u64 from, u64 size, u64 at, u64 how), fd, size, fsetxattr((int)fd, P(name), P(from), size, (uint32_t)at, (int)how))
PATH2(flock, T_FLOCK, (u64 fd, u64 how), fd, how, flock((int)fd, (int)how))
PATH2(futimens, T_FUTIMENS, (u64 fd, u64 times), fd, 0, futimens((int)fd, P(times)))
// When a file was made, which futimens can't say.
static int set_born(int fd, struct timespec *t) {
    struct attrlist l = { .bitmapcount = ATTR_BIT_MAP_COUNT, .commonattr = ATTR_CMN_CRTIME };
    return fsetattrlist(fd, &l, t, sizeof *t, 0);
}
PATH2(set_born, T_SET_BORN, (u64 fd, u64 time), fd, 0, set_born((int)fd, P(time)))
PATH2(fchflags, T_FCHFLAGS, (u64 fd, u64 flags), fd, flags, fchflags((int)fd, (uint32_t)flags))
PATH2(isatty, T_ISATTY, (u64 fd), fd, 0, isatty((int)fd))
PATH2(access, T_ACCESS, (u64 path, u64 how), how, 0, access(P(path), (int)how))
PATH2(fchmod, T_FCHMOD, (u64 fd, u64 mode), fd, mode, fchmod((int)fd, (mode_t)mode))
PATH2(fchmodat, T_FCHMODAT, (u64 fd, u64 path, u64 mode, u64 how), fd, mode, fchmodat((int)fd, P(path), (mode_t)mode, (int)how))
PATH2(mkdir, T_MKDIR, (u64 path, u64 mode), mode, 0, mkdir(P(path), (mode_t)mode))
PATH2(rmdir, T_RMDIR, (u64 path), 0, 0, rmdir(P(path)))
PATH2(tcsetattr, T_TCSETATTR, (u64 fd, u64 how, u64 from), fd, how, tcsetattr((int)fd, (int)how, P(from)))
u64 tape_fpathconf(u64 fd, u64 what) { return off() ? (u64)fpathconf((int)fd, (int)what) : ANSWER(T_FPATHCONF, fd, what, fpathconf((int)fd, (int)what)); }
u64 tape_lseek(u64 fd, u64 to, u64 how) { return off() ? (u64)lseek((int)fd, (off_t)to, (int)how) : ANSWER(T_LSEEK, fd, to, lseek((int)fd, (off_t)to, (int)how)); }

static u64 keep_read(u64 r, u64 to) { if ((int64_t)r > 0) keep(to, r); return r; }
u64 tape_read(u64 fd, u64 to, u64 n) { return off() ? (u64)read((int)fd, P(to), n) : keep_read(ANSWER(T_READ, fd, n, read((int)fd, P(to), n)), to); }
u64 tape_pread(u64 fd, u64 to, u64 n, u64 at) { return off() ? (u64)pread((int)fd, P(to), n, (off_t)at) : keep_read(ANSWER(T_PREAD, n, at, pread((int)fd, P(to), n, (off_t)at)), to); }
u64 tape_readlink(u64 path, u64 to, u64 n) { return off() ? (u64)readlink(P(path), P(to), n) : keep_read(ANSWER(T_READLINK, n, 0, readlink(P(path), P(to), n)), to); }
u64 tape_fgetxattr(u64 fd, u64 name, u64 to, u64 n, u64 at, u64 how) {
    if (off()) return (u64)fgetxattr((int)fd, P(name), P(to), n, (uint32_t)at, (int)how);
    u64 r = ANSWER(T_FGETXATTR, fd, n, fgetxattr((int)fd, P(name), P(to), n, (uint32_t)at, (int)how));
    return to && n ? keep_read(r, to) : r;
}
// What the program says goes to the person in a replay too: standard output and error, and the pipe for its exit code.
static void show(u64 fd, u64 from, u64 n) { if (mast_tape == TAPE_PLAYS && fd >= 1 && fd <= 3) { ssize_t w = write((int)fd, P(from), n); (void)w; } }
u64 tape_write(u64 fd, u64 from, u64 n) {
    if (off()) return (u64)write((int)fd, P(from), n);
    show(fd, from, n);
    return ANSWER(T_WRITE, fd, n, write((int)fd, P(from), n));
}
u64 tape_pwrite(u64 fd, u64 from, u64 n, u64 at) {
    if (off()) return (u64)pwrite((int)fd, P(from), n, (off_t)at);
    show(fd, from, n);
    return ANSWER(T_PWRITE, n, at, pwrite((int)fd, P(from), n, (off_t)at));
}
u64 tape_fstat(u64 fd, u64 to) {
    if (off()) return (u64)fstat((int)fd, P(to));
    u64 r = ANSWER32(T_FSTAT, fd, 0, fstat((int)fd, P(to)));
    if (!r) keep(to, sizeof(struct stat));
    return r;
}
u64 tape_fstatat(u64 fd, u64 path, u64 to, u64 how) {
    if (off()) return (u64)fstatat((int)fd, P(path), P(to), (int)how);
    u64 r = ANSWER32(T_FSTATAT, fd, how, fstatat((int)fd, P(path), P(to), (int)how));
    if (!r) keep(to, sizeof(struct stat));
    return r;
}
// The last name of a path as its folder spells it, to `to`, which has room for NAME_MAX * 3 + 1 bytes: its length, or 0.
static u64 name_at(int fd, const char *path, char *to) {
    struct { uint32_t size; attrreference_t name; char text[NAME_MAX * 3 + 1]; } __attribute__((aligned(4), packed)) b;
    struct attrlist l = { .bitmapcount = ATTR_BIT_MAP_COUNT, .commonattr = ATTR_CMN_NAME };
    if (getattrlistat(fd, path, &l, &b, sizeof b, FSOPT_NOFOLLOW | FSOPT_RESOLVE_BENEATH)) return 0;
    const char *from = (const char *)&b.name + b.name.attr_dataoffset;
    size_t n = strnlen(from, (size_t)((const char *)(&b + 1) - from));
    if (n > NAME_MAX * 3) return 0;
    memcpy(to, from, n);
    to[n] = 0;
    return n;
}
u64 tape_name_at(u64 fd, u64 path, u64 to) {
    if (off()) return name_at((int)fd, P(path), P(to));
    u64 r = ANSWER(T_NAME_AT, fd, 0, name_at((int)fd, P(path), P(to)));
    if (r) keep_text(to);
    return r;
}
u64 tape_fstatfs(u64 fd, u64 to) {
    if (off()) return (u64)fstatfs((int)fd, P(to));
    u64 r = ANSWER32(T_FSTATFS, fd, 0, fstatfs((int)fd, P(to)));
    if (!r) keep(to, sizeof(struct statfs));
    return r;
}
u64 tape_fdopendir(u64 fd) { return off() ? N(fdopendir((int)fd)) : ANSWER(T_FDOPENDIR, fd, 0, N(fdopendir((int)fd))); }
u64 tape_readdir(u64 dir) {
    if (off()) return N(readdir(P(dir)));
    static __thread struct dirent entry;
    u64 r = ANSWER(T_READDIR, 0, 0, N(readdir(P(dir))));
    if (!r) return 0;
    keep(mast_tape == TAPE_PLAYS ? N(&entry) : r, mast_tape == TAPE_PLAYS ? 0 : ((struct dirent *)P(r))->d_reclen);
    return mast_tape == TAPE_PLAYS ? N(&entry) : r;
}
u64 tape_rewinddir(u64 dir) { if (mast_tape != TAPE_PLAYS) rewinddir(P(dir)); return 0; }
u64 tape_closedir(u64 dir) { return off() ? (u64)closedir(P(dir)) : ANSWER32(T_CLOSEDIR, 0, 0, closedir(P(dir))); }
u64 tape_fcntl(u64 fd, u64 what, u64 a) {
    if (off()) return mast_fcntl(fd, what, a);
    u64 r = ANSWER32(T_FCNTL, fd, what, mast_fcntl(fd, what, a));
    if ((int32_t)r >= 0 && ((uint32_t)what == F_GETPATH || (uint32_t)what == F_GETPATH_NOFIRMLINK)) keep_text(a);
    if ((int32_t)r >= 0 && (uint32_t)what == F_GETLK) keep(a, sizeof(struct flock));
    return r;
}
u64 tape_ioctl(u64 fd, u64 what, u64 a) {
    if (off()) return mast_ioctl(fd, what, a);
    u64 r = ANSWER32(T_IOCTL, fd, what, mast_ioctl(fd, what, a));
    if (!r && a && (what & IOC_OUT)) keep(a, IOCPARM_LEN(what));
    return r;
}
u64 tape_realpath(u64 path, u64 to) {
    if (off()) return N(realpath(P(path), P(to)));
    u64 r = ANSWER(T_REALPATH, 0, 0, realpath(P(path), P(to)) ? 1 : 0);
    if (r) keep_text(to);
    return r ? to : 0;
}
u64 tape_tcgetattr(u64 fd, u64 to) {
    if (off()) return (u64)tcgetattr((int)fd, P(to));
    u64 r = ANSWER32(T_TCGETATTR, fd, 0, tcgetattr((int)fd, P(to)));
    if (!r) keep(to, sizeof(struct termios));
    return r;
}
u64 tape_openpty(u64 a, u64 b, u64 name, u64 how, u64 size) {
    if (off()) return (u64)openpty(P(a), P(b), P(name), P(how), P(size));
    u64 r = ANSWER32(T_OPENPTY, 0, 0, openpty(P(a), P(b), P(name), P(how), P(size)));
    if (!r) { keep(a, 4); keep(b, 4); if (name) keep_text(name); }
    return r;
}

// The process and the Mac.

u64 tape_getpid(void) { return off() ? (u64)getpid() : ANSWER(T_GETPID, 0, 0, getpid()); }
u64 tape_getuid(void) { return off() ? getuid() : ANSWER(T_GETUID, 0, 0, getuid()); }
u64 tape_getenv(u64 name) {
    if (off()) return N(getenv(P(name)));
    tell(P(name), 0, 0, 0);
    u64 r = ANSWER(T_GETENV, 0, 0, N(getenv(P(name))));
    return keep_string(mast_tape == TAPE_PLAYS ? 0 : r);
}
u64 tape_sysctl(u64 name, u64 to, u64 size, u64 from, u64 n) {
    if (off()) return (u64)sysctlbyname(P(name), P(to), P(size), P(from), n);
    u64 r = ANSWER32(T_SYSCTL, 0, 0, sysctlbyname(P(name), P(to), P(size), P(from), n));
    keep(size, 8);
    if (!r && to) keep(to, *(u64 *)P(size));
    return r;
}
u64 tape_dladdr(u64 at, u64 to) {
    if (off()) return (u64)dladdr(P(at), P(to));
    u64 r = ANSWER32(T_DLADDR, 0, 0, dladdr(P(at), P(to)));
    Dl_info *info = P(to);
    if (r) info->dli_fname = P(keep_string(mast_tape == TAPE_PLAYS ? 0 : N(info->dli_fname)));
    return r;
}
u64 tape_getpwuid(u64 id) {
    if (off()) return N(getpwuid((uid_t)id));
    static struct passwd who;
    struct passwd *w = NULL;
    u64 r = ANSWER(T_GETPWUID, 0, 0, N(w = getpwuid((uid_t)id)));
    if (!r) return 0;
    int playing = mast_tape == TAPE_PLAYS;
    who.pw_name = P(keep_string(playing ? 0 : N(w->pw_name)));
    who.pw_dir = P(keep_string(playing ? 0 : N(w->pw_dir)));
    return playing ? N(&who) : r;
}
u64 tape_executable(u64 to, u64 size) {
    if (off()) return (u64)_NSGetExecutablePath(P(to), P(size));
    u64 r = ANSWER32(T_EXECUTABLE, 0, 0, _NSGetExecutablePath(P(to), P(size)));
    if (!r) keep_text(to);
    return r;
}
// One that is ended by force leaves the Dock first, see host/ui.m.
extern void mast_out_of_dock(int process);
static int end_or_ask(pid_t id, int number) { if (number == SIGKILL && id > 0) mast_out_of_dock(id); return kill(id, number); }
PATH2(kill, T_KILL, (u64 id, u64 number), id, number, end_or_ask((pid_t)id, (int)number))
u64 tape_waitpid(u64 id, u64 status, u64 how) {
    if (off()) return (u64)waitpid((pid_t)id, P(status), (int)how);
    u64 r = ANSWER32(T_WAITPID, id, how, waitpid((pid_t)id, P(status), (int)how));
    keep(status, 4);
    return r;
}
u64 tape_wait4(u64 id, u64 status, u64 how, u64 used) {
    if (off()) return (u64)wait4((pid_t)id, P(status), (int)how, P(used));
    u64 r = ANSWER32(T_WAITPID, id, how, wait4((pid_t)id, P(status), (int)how, P(used)));
    keep(status, 4);
    keep(used, sizeof(struct rusage));
    return r;
}
u64 tape_pipe(u64 to) {
    if (off()) return (u64)pipe(P(to));
    u64 r = ANSWER32(T_PIPE, 0, 0, pipe(P(to)));
    if (!r) keep(to, 8);
    return r;
}
u64 tape_socketpair(u64 a, u64 b, u64 c, u64 to) {
    if (off()) return (u64)socketpair((int)a, (int)b, (int)c, P(to));
    u64 r = ANSWER32(T_SOCKETPAIR, a, b, socketpair((int)a, (int)b, (int)c, P(to)));
    if (!r) keep(to, 8);
    return r;
}
u64 tape_posix_spawn(u64 id, u64 path, u64 actions, u64 attributes, u64 arguments, u64 environment) {
    if (off()) return (u64)posix_spawn(P(id), P(path), P(actions), P(attributes), P(arguments), P(environment));
    u64 r = ANSWER32(T_SPAWN, 0, 0, posix_spawn(P(id), P(path), P(actions), P(attributes), P(arguments), P(environment)));
    keep(id, 4);
    return r;
}
u64 tape_thread_info(u64 port, u64 kind, u64 to, u64 count) {
    if (off()) return (u64)thread_info((thread_act_t)port, (thread_flavor_t)kind, P(to), P(count));
    u64 r = ANSWER32(T_THREAD_INFO, kind, 0, thread_info((thread_act_t)port, (thread_flavor_t)kind, P(to), P(count)));
    keep(count, 4);
    if (!r) keep(to, 4 * *(uint32_t *)P(count));
    return r;
}
u64 tape_proc_pid_rusage(u64 id, u64 kind, u64 to) {
    if (off()) return (u64)proc_pid_rusage((int)id, (int)kind, P(to));
    u64 r = ANSWER32(T_RUSAGE, kind, 0, proc_pid_rusage((int)id, (int)kind, P(to)));
    if (!r) keep(to, sizeof(struct rusage_info_v2));
    return r;
}
u64 tape_getrusage(u64 who, u64 to) {
    if (off()) return (u64)getrusage((int)who, P(to));
    u64 r = ANSWER32(T_OWN_USAGE, 0, 0, getrusage((int)who, P(to)));
    if (!r) keep(to, sizeof(struct rusage));
    return r;
}
u64 tape_host_statistics64(u64 host, u64 kind, u64 to, u64 count) {
    if (off()) return (u64)host_statistics64((host_t)host, (host_flavor_t)kind, P(to), P(count));
    u64 r = ANSWER32(T_HOST_COUNTS, kind, 0, host_statistics64((host_t)host, (host_flavor_t)kind, P(to), P(count)));
    keep(count, 4);
    if (!r) keep(to, 4 * *(uint32_t *)P(count));
    return r;
}
// How long each processor ran programs, the system, nothing, and programs of low priority, as four numbers of 32 bits in ticks
// of 10 ms: for at most this many, and how many there were.
static u64 processor_counts(u64 to, u64 most) {
    natural_t count = 0;
    processor_info_array_t all = NULL;
    mach_msg_type_number_t size = 0;
    mach_port_t host = mach_host_self();
    kern_return_t r = host_processor_info(host, PROCESSOR_CPU_LOAD_INFO, &count, &all, &size);
    mach_port_deallocate(mach_task_self(), host);
    if (r != KERN_SUCCESS) return 0;
    if (count > most) count = (natural_t)most;
    processor_cpu_load_info_t from = (processor_cpu_load_info_t)(void *)all;
    uint32_t *out = P(to);
    for (natural_t i = 0; i < count; i++) for (int k = 0; k < 4; k++) out[4 * i + (natural_t)k] = from[i].cpu_ticks[k == 0 ? CPU_STATE_USER : k == 1 ? CPU_STATE_SYSTEM : k == 2 ? CPU_STATE_IDLE : CPU_STATE_NICE];
    vm_deallocate(mach_task_self(), (vm_address_t)all, size * sizeof(integer_t));
    return count;
}
u64 tape_processor_counts(u64 to, u64 most) {
    if (off()) return processor_counts(to, most);
    u64 r = ANSWER(T_HOST_COUNTS, 1000, 0, processor_counts(to, most));
    if (r) keep(to, 16 * r);
    return r;
}
extern u64 mast_confine(u64 a, u64 b, u64 c, u64 d), mast_offline(void), mast_apps_update(void), mast_apps_tell(void), mast_app_add(u64 a, u64 b), mast_crash_report(u64 a, u64 b, u64 c);
u64 tape_confine(u64 a, u64 b, u64 c, u64 d) { return off() ? mast_confine(a, b, c, d) : ANSWER32(T_CONFINE, 0, 0, mast_confine(a, b, c, d)); }
u64 tape_offline(void) { return off() ? mast_offline() : ANSWER32(T_OFFLINE, 0, 0, mast_offline()); }
u64 tape_apps_update(void) { return off() ? mast_apps_update() : ANSWER(T_APPS, 0, 0, mast_apps_update()); }
u64 tape_apps_tell(void) { return off() ? mast_apps_tell() : ANSWER(T_APPS, 1, 0, mast_apps_tell()); }
u64 tape_app_add(u64 a, u64 b) { return off() ? mast_app_add(a, b) : ANSWER(T_APPS, 2, 0, mast_app_add(a, b)); }
u64 tape_crash_report(u64 a, u64 b, u64 c) {
    if (off()) return mast_crash_report(a, b, c);
    u64 r = ANSWER(T_CRASH, 0, 0, mast_crash_report(a, b, c));
    keep_text(c);
    return r;
}
u64 tape_main_display(void) { return off() ? CGMainDisplayID() : ANSWER(T_DISPLAY, 0, 0, CGMainDisplayID()); }
u64 tape_display_wide(u64 d) { return off() ? CGDisplayPixelsWide((CGDirectDisplayID)d) : ANSWER(T_DISPLAY, 1, 0, CGDisplayPixelsWide((CGDirectDisplayID)d)); }
u64 tape_display_high(u64 d) { return off() ? CGDisplayPixelsHigh((CGDirectDisplayID)d) : ANSWER(T_DISPLAY, 2, 0, CGDisplayPixelsHigh((CGDirectDisplayID)d)); }

// CoreFoundation's objects are numbers in a replay: only what comes out of them is on the tape.
extern OSStatus mast_trusted(u64 from, CFArrayRef *out);        // host/secure.c's, without those that are set to be never trusted
u64 tape_anchors(u64 to) {
    if (off()) return (u64)mast_trusted(0, P(to));
    u64 r = ANSWER32(T_SECTRUST, 0, 0, mast_trusted(0, P(to)));
    keep(to, 8);
    return r;
}
u64 tape_trusted(u64 of, u64 to) {
    if (off()) return (u64)mast_trusted(1 + of, P(to));
    u64 r = ANSWER32(T_SECTRUST, 1, of, mast_trusted(1 + of, P(to)));
    keep(to, 8);
    return r;
}
u64 tape_certificate(u64 c) { return off() ? N(SecCertificateCopyData(P(c))) : ANSWER(T_CERTIFICATE, 0, 0, N(SecCertificateCopyData(P(c)))); }
u64 tape_data_size(u64 d) { return off() ? (u64)CFDataGetLength(P(d)) : ANSWER(T_CFDATA, 0, 0, CFDataGetLength(P(d))); }
u64 tape_data_bytes(u64 d) {
    if (off()) return N(CFDataGetBytePtr(P(d)));
    u64 r = ANSWER(T_CFDATA, 1, 0, N(CFDataGetBytePtr(P(d))));
    return keep_bytes(r, mast_tape == TAPE_PLAYS ? 0 : (u64)CFDataGetLength(P(d)));
}
u64 tape_array_count(u64 a) { return off() ? (u64)CFArrayGetCount(P(a)) : ANSWER(T_CFARRAY, 0, 0, CFArrayGetCount(P(a))); }
u64 tape_array_at(u64 a, u64 i) { return off() ? N(CFArrayGetValueAtIndex(P(a), (CFIndex)i)) : ANSWER(T_CFARRAY, 1, i, N(CFArrayGetValueAtIndex(P(a), (CFIndex)i))); }
u64 tape_string_new(u64 a, u64 b) { return off() ? N(CFStringCreateMutable(P(a), (CFIndex)b)) : ANSWER(T_CFSTRING, 0, 0, N(CFStringCreateMutable(P(a), (CFIndex)b))); }
u64 tape_string_append(u64 t, u64 from, u64 n) { if (mast_tape != TAPE_PLAYS) CFStringAppendCharacters(P(t), P(from), (CFIndex)n); return 0; }
u64 tape_string_normalize(u64 t, u64 form) { if (mast_tape != TAPE_PLAYS) CFStringNormalize(P(t), (CFStringNormalizationForm)form); return 0; }
u64 tape_string_length(u64 t) { return off() ? (u64)CFStringGetLength(P(t)) : ANSWER(T_CFSTRING, 1, 0, CFStringGetLength(P(t))); }
u64 tape_string_get(u64 t, u64 at, u64 n, u64 to) {
    if (off()) { CFStringGetCharacters(P(t), CFRangeMake((CFIndex)at, (CFIndex)n), P(to)); return 0; }
    ANSWER(T_CFCHARACTERS, n, 0, (CFStringGetCharacters(P(t), CFRangeMake((CFIndex)at, (CFIndex)n), P(to)), 0));
    keep(to, 2 * n);
    return 0;
}
u64 tape_cf_release(u64 a) { if (mast_tape != TAPE_PLAYS) CFRelease(P(a)); return 0; }

// The network.

PATH2(socket, T_SOCKET, (u64 a, u64 b, u64 c), a, b, socket((int)a, (int)b, (int)c))
PATH2(bind, T_BIND, (u64 fd, u64 to, u64 n), fd, n, bind((int)fd, P(to), (socklen_t)n))
PATH2(listen, T_LISTEN, (u64 fd, u64 n), fd, n, listen((int)fd, (int)n))
PATH2(connect, T_CONNECT, (u64 fd, u64 to, u64 n), fd, n, connect((int)fd, P(to), (socklen_t)n))
PATH2(shutdown, T_SHUTDOWN, (u64 fd, u64 how), fd, how, shutdown((int)fd, (int)how))
PATH2(setsockopt, T_SETSOCKOPT, (u64 fd, u64 level, u64 name, u64 from, u64 n), fd, name, setsockopt((int)fd, (int)level, (int)name, P(from), (socklen_t)n))
PATH2(kqueue, T_KQUEUE, (void), 0, 0, kqueue())
u64 tape_send(u64 fd, u64 from, u64 n, u64 how) { return off() ? (u64)send((int)fd, P(from), n, (int)how) : ANSWER(T_SEND, fd, n, send((int)fd, P(from), n, (int)how)); }
u64 tape_sendmsg(u64 fd, u64 m, u64 how) { return off() ? (u64)sendmsg((int)fd, P(m), (int)how) : ANSWER(T_SENDMSG, fd, how, sendmsg((int)fd, P(m), (int)how)); }
u64 tape_recv(u64 fd, u64 to, u64 n, u64 how) { return off() ? (u64)recv((int)fd, P(to), n, (int)how) : keep_read(ANSWER(T_RECV, fd, n, recv((int)fd, P(to), n, (int)how)), to); }
u64 tape_recvmsg(u64 fd, u64 at, u64 how) {
    struct msghdr *m = P(at);
    if (off()) return (u64)recvmsg((int)fd, m, (int)how);
    u64 r = ANSWER(T_RECVMSG, fd, how, recvmsg((int)fd, m, (int)how));
    if ((int64_t)r < 0) return r;
    keep(N(&m->msg_namelen), 4);
    keep(N(m->msg_name), m->msg_name ? m->msg_namelen : 0);
    keep(N(&m->msg_controllen), 4);
    keep(N(m->msg_control), m->msg_control ? m->msg_controllen : 0);
    keep(N(&m->msg_flags), 4);
    u64 left = r;
    for (int i = 0; i < m->msg_iovlen && left; i++) {
        u64 n = m->msg_iov[i].iov_len < left ? m->msg_iov[i].iov_len : left;
        keep(N(m->msg_iov[i].iov_base), n);
        left -= n;
    }
    return r;
}
static u64 keep_address(u64 r, u64 to, u64 size) { if ((int32_t)r >= 0 && size) { keep(size, 4); keep(to, *(uint32_t *)P(size)); } return r; }
u64 tape_accept(u64 fd, u64 to, u64 size) { return off() ? (u64)accept((int)fd, P(to), P(size)) : keep_address(ANSWER32(T_ACCEPT, fd, 0, accept((int)fd, P(to), P(size))), to, size); }
u64 tape_getsockname(u64 fd, u64 to, u64 size) { return off() ? (u64)getsockname((int)fd, P(to), P(size)) : keep_address(ANSWER32(T_SOCKNAME, fd, 0, getsockname((int)fd, P(to), P(size))), to, size); }
u64 tape_getpeername(u64 fd, u64 to, u64 size) { return off() ? (u64)getpeername((int)fd, P(to), P(size)) : keep_address(ANSWER32(T_PEERNAME, fd, 0, getpeername((int)fd, P(to), P(size))), to, size); }
u64 tape_getsockopt(u64 fd, u64 level, u64 name, u64 to, u64 size) {
    return off() ? (u64)getsockopt((int)fd, (int)level, (int)name, P(to), P(size)) : keep_address(ANSWER32(T_GETSOCKOPT, fd, name, getsockopt((int)fd, (int)level, (int)name, P(to), P(size))), to, size);
}
u64 tape_poll(u64 at, u64 n, u64 time) {
    if (off()) return (u64)poll(P(at), (nfds_t)n, (int)time);
    u64 r = ANSWER32(T_POLL, n, 0, poll(P(at), (nfds_t)n, (int)time));
    if ((int32_t)r >= 0) keep(at, n * sizeof(struct pollfd));
    return r;
}
u64 tape_kevent(u64 kq, u64 changes, u64 n, u64 to, u64 room, u64 time) {
    if (off()) return (u64)kevent((int)kq, P(changes), (int)n, P(to), (int)room, P(time));
    u64 r = ANSWER32(T_KEVENT, kq, n, kevent((int)kq, P(changes), (int)n, P(to), (int)room, P(time)));
    if ((int32_t)r > 0) keep(to, r * sizeof(struct kevent));
    return r;
}
// A list of getaddrinfo's: each entry's numbers, address and name.
u64 tape_getaddrinfo(u64 name, u64 service, u64 hints, u64 to) {
    if (off()) return (u64)getaddrinfo(P(name), P(service), P(hints), P(to));
    u64 r = ANSWER32(T_ADDRINFO, 0, 0, getaddrinfo(P(name), P(service), P(hints), P(to)));
    if (r) return r;
    struct addrinfo **end = P(to);
    int playing = mast_tape == TAPE_PLAYS;
    for (struct addrinfo *a = playing ? NULL : *end;; a = a->ai_next) {
        uint32_t f[6] = { a != NULL };
        if (a) { f[1] = (uint32_t)a->ai_flags; f[2] = (uint32_t)a->ai_family; f[3] = (uint32_t)a->ai_socktype; f[4] = (uint32_t)a->ai_protocol; f[5] = a->ai_addrlen; }
        keep(N(f), sizeof f);
        if (!f[0]) { if (playing) *end = NULL; break; }
        if (playing) {
            a = calloc(1, sizeof *a);
            a->ai_flags = (int)f[1]; a->ai_family = (int)f[2]; a->ai_socktype = (int)f[3]; a->ai_protocol = (int)f[4]; a->ai_addrlen = f[5];
            *end = a;
            end = &a->ai_next;
        }
        u64 address = keep_bytes(N(a->ai_addr), f[5]), text = keep_string(playing ? 0 : N(a->ai_canonname));
        if (playing) { a->ai_addr = P(address); a->ai_canonname = P(text); }
    }
    return r;
}
u64 tape_freeaddrinfo(u64 a) { if (mast_tape != TAPE_PLAYS) freeaddrinfo(P(a)); return 0; }
extern int64_t mast_interfaces(struct ifaddrs **to);
u64 tape_interfaces(u64 to) {
    if (off()) return (u64)mast_interfaces(P(to));
    u64 r = ANSWER32(T_INTERFACES, 0, 0, mast_interfaces(P(to)));
    if (r) return r;
    struct ifaddrs **end = P(to);
    int playing = mast_tape == TAPE_PLAYS;
    for (struct ifaddrs *a = playing ? NULL : *end;; a = a->ifa_next) {
        uint32_t f[6] = { a != NULL };
        struct sockaddr *of[3] = { 0 };
        if (a) {
            of[0] = a->ifa_addr; of[1] = a->ifa_netmask; of[2] = a->ifa_dstaddr;
            f[1] = a->ifa_flags;
            for (int i = 0; i < 3; i++) f[2 + i] = of[i] ? of[i]->sa_len : 0;
            f[5] = a->ifa_data && of[0] && of[0]->sa_family == AF_LINK ? sizeof(struct if_data) : 0;
        }
        keep(N(f), sizeof f);
        if (!f[0]) { if (playing) *end = NULL; break; }
        if (playing) { a = calloc(1, sizeof *a); a->ifa_flags = f[1]; *end = a; end = &a->ifa_next; }
        u64 name = keep_string(playing ? 0 : N(a->ifa_name)), part[4];
        for (int i = 0; i < 3; i++) part[i] = keep_bytes(N(of[i]), f[2 + i]);
        part[3] = keep_bytes(N(a->ifa_data), f[5]);
        if (playing) {
            a->ifa_name = P(name);
            a->ifa_addr = f[2] ? P(part[0]) : NULL;
            a->ifa_netmask = f[3] ? P(part[1]) : NULL;
            a->ifa_dstaddr = f[4] ? P(part[2]) : NULL;
            a->ifa_data = f[5] ? P(part[3]) : NULL;
        }
    }
    return r;
}
u64 tape_freeifaddrs(u64 a) { if (mast_tape != TAPE_PLAYS) freeifaddrs(P(a)); return 0; }
u64 tape_getnameinfo(u64 a, u64 n, u64 host, u64 host_room, u64 service, u64 service_room, u64 how) {
    if (off()) return (u64)getnameinfo(P(a), (socklen_t)n, P(host), (socklen_t)host_room, P(service), (socklen_t)service_room, (int)how);
    u64 r = ANSWER32(T_NAMEINFO, n, how, getnameinfo(P(a), (socklen_t)n, P(host), (socklen_t)host_room, P(service), (socklen_t)service_room, (int)how));
    if (!r) { if (host && host_room) keep_text(host); if (service && service_room) keep_text(service); }
    return r;
}
u64 tape_gethostname(u64 to, u64 n) {
    if (off()) return (u64)gethostname(P(to), n);
    u64 r = ANSWER32(T_HOSTNAME, n, 0, gethostname(P(to), n));
    if (!r) keep_text(to);
    return r;
}
u64 tape_if_nametoindex(u64 name) { return off() ? if_nametoindex(P(name)) : ANSWER(T_IFINDEX, 0, 0, if_nametoindex(P(name))); }
u64 tape_if_indextoname(u64 i, u64 to) {
    if (off()) return N(if_indextoname((unsigned)i, P(to)));
    u64 r = ANSWER(T_IFNAME, i, 0, if_indextoname((unsigned)i, P(to)) ? 1 : 0);
    if (r) keep_text(to);
    return r ? to : 0;
}
// What a name of a list of names is, with its other names.
static char **keep_names(char **list) {
    int playing = mast_tape == TAPE_PLAYS;
    char **mine = playing ? calloc(64, sizeof *mine) : NULL;
    for (int i = 0; i < 63; i++) {
        u64 at = keep_string(playing || !list ? 0 : N(list[i]));
        if (!at) break;
        if (playing) mine[i] = P(at);
    }
    return playing ? mine : list;
}
static u64 keep_service(struct servent *s) {
    int playing = mast_tape == TAPE_PLAYS;
    if (playing) s = calloc(1, sizeof *s);
    u64 name = keep_string(playing ? 0 : N(s->s_name)), protocol = keep_string(playing ? 0 : N(s->s_proto));
    char **others = keep_names(s->s_aliases);
    keep(N(&s->s_port), 4);
    if (playing) { s->s_name = P(name); s->s_proto = P(protocol); s->s_aliases = others; }
    return N(s);
}
u64 tape_getservbyname(u64 a, u64 b) { if (off()) return N(getservbyname(P(a), P(b))); u64 r = ANSWER(T_SERVICE, 0, 0, N(getservbyname(P(a), P(b)))); return r ? keep_service(P(r)) : 0; }
u64 tape_getservbyport(u64 a, u64 b) { if (off()) return N(getservbyport((int)a, P(b))); u64 r = ANSWER(T_SERVICE, 1, a, N(getservbyport((int)a, P(b)))); return r ? keep_service(P(r)) : 0; }
static u64 keep_protocol(struct protoent *s) {
    int playing = mast_tape == TAPE_PLAYS;
    if (playing) s = calloc(1, sizeof *s);
    u64 name = keep_string(playing ? 0 : N(s->p_name));
    char **others = keep_names(s->p_aliases);
    keep(N(&s->p_proto), 4);
    if (playing) { s->p_name = P(name); s->p_aliases = others; }
    return N(s);
}
u64 tape_getprotobyname(u64 a) { if (off()) return N(getprotobyname(P(a))); u64 r = ANSWER(T_PROTOCOL, 0, 0, N(getprotobyname(P(a)))); return r ? keep_protocol(P(r)) : 0; }
u64 tape_getprotobynumber(u64 a) { if (off()) return N(getprotobynumber((int)a)); u64 r = ANSWER(T_PROTOCOL, 1, a, N(getprotobynumber((int)a))); return r ? keep_protocol(P(r)) : 0; }
extern u64 mast_sockets(u64 process, u64 udp, u64 rows, u64 most);
u64 tape_sockets(u64 process, u64 udp, u64 rows, u64 most) {
    if (off()) return mast_sockets(process, udp, rows, most);
    u64 r = ANSWER(T_SOCKETS, udp, most, mast_sockets(process, udp, rows, most));
    keep(rows, r * 56); // Row in host/sockets.c.
    return r;
}
extern u64 mast_network(u64 rows, u64 most, u64 domain, u64 room);
u64 tape_network(u64 rows, u64 most, u64 domain, u64 room) {
    if (off()) return mast_network(rows, most, domain, room);
    u64 r = ANSWER(T_SOCKETS, 2, most, mast_network(rows, most, domain, room));
    keep(rows, r * 40); // Fact in host/sockets.c.
    keep(domain, room);
    return r;
}

// Mast's own functions with many parts. Each says what it writes where it is; here are the sizes.

static u64 least(u64 a, u64 b) { return a < b ? a : b; }
extern u64 mast_locale(u64 what, u64 a, u64 b, u64 c, u64 d, u64 e);
u64 tape_locale(u64 what, u64 a, u64 b, u64 c, u64 d, u64 e) {
    if (off()) return mast_locale(what, a, b, c, d, e);
    enum { REGION = 1, LANGUAGES = 2, FACT = 3, LAYOUT_TEXT = 13, LAYOUT_LANGUAGE = 14 };
    u64 r = ANSWER(T_LOCALE, what, 0, mast_locale(what, a, b, c, d, e));
    switch (what) {
    case REGION: case LANGUAGES: keep(a, a ? b : 0); break;
    case FACT: keep(c, r <= d ? 2 * r : 0); break;
    case LAYOUT_LANGUAGE: keep(b, r && b ? c : 0); break;
    case LAYOUT_TEXT: keep(d, 12); break;
    }
    return r;
}
extern u64 mast_changes(u64 what, u64 a, u64 b, u64 c, u64 d, u64 e, u64 f);
u64 tape_changes(u64 what, u64 a, u64 b, u64 c, u64 d, u64 e, u64 f) {
    if (off()) return mast_changes(what, a, b, c, d, e, f);
    u64 r = ANSWER(T_CHANGES, what, 0, mast_changes(what, a, b, c, d, e, f));
    if (what == 4) keep(b, r >> 8 <= c ? r >> 8 : 0); // NEXT
    return r;
}
extern u64 mast_secure(u64 what, u64 a, u64 b, u64 c, u64 d, u64 e, u64 f);
u64 tape_secure(u64 what, u64 a, u64 b, u64 c, u64 d, u64 e, u64 f) {
    // AES-GCM and a key from a password only compute.
    if (off() || (what >= 50 && what <= 54)) return mast_secure(what, a, b, c, d, e, f);
    u64 r = ANSWER(T_SECURE, what, 0, mast_secure(what, a, b, c, d, e, f));
    switch (what) {
    // TLS, see mast_tls: a step tells how much it took, a record what it had.
    case 3: keep(d, 8); break;
    case 4: keep(b, r <= c ? r : 0); break;
    case 5: keep(d, 8); keep(b, c); keep(f, 8); break;
    case 9: keep(c, r <= d ? r : 0); break;
    case 11: keep(b, r <= c ? r : 0); break;
    case 22: keep(c, r <= d ? r : 0); break;
    case 33: keep(b, r <= c ? r : 0); break;
    case 34: case 36: case 37: keep(e, r <= f ? r : 0); break;
    case 38: keep(c, r <= d ? r : 0); break;
    }
    return r;
}
extern u64 mast_bridge(u64 t, u64 what, u64 a, u64 b, u64 c, u64 d, u64 e, u64 f);
u64 tape_bridge(u64 t, u64 what, u64 a, u64 b, u64 c, u64 d, u64 e, u64 f) {
    if (off()) return mast_bridge(t, what, a, b, c, d, e, f);
    u64 r = ANSWER(T_BRIDGE, what, 0, mast_bridge(t, what, a, b, c, d, e, f));
    switch (what) {
    case 5: case 8: case 12: return keep_string(mast_tape == TAPE_PLAYS ? 0 : r); // BRIDGE_NAME, BRIDGE_LIST, BRIDGE_FILE
    case 13: keep(a, a ? least(r, b & 0xFFFFFFFF) : 0); break; // BRIDGE_FILES
    }
    return r;
}

extern u64 mast_ui(u64 what, u64 a, u64 b, u64 c, u64 d, u64 e, u64 f);
u64 tape_ui(u64 what, u64 a, u64 b, u64 c, u64 d, u64 e, u64 f) {
    if (off()) return mast_ui(what, a, b, c, d, e, f);
    u64 r = ANSWER(T_UI, what, 0, mast_ui(what, a, b, c, d, e, f));
    switch (what) {
    case 10: keep(a, 48); break;                                 // UI_SCREEN
    case 12: keep(a + 40, 8); break;                             // UI_ALERT
    case 14: keep(a, a && b ? 2 * least(r, b) : 0); break;       // UI_CLIP_GET
    case 23: keep(a, 16); break;                                 // UI_COLOR
    case 24: keep(a + 8, 32); keep(*(u64 *)P(a), 64); break;     // UI_FONT
    case 37: if (r && b) keep(b, a == ~0ull - 2 ? 8 * 64 : a == ~0ull - 1 ? 8 : 24); break; // UI_MODE
    case 40: if (a == 2 && r) keep(c, 32); break;                // UI_TRAY
    case 65: keep(b, a == 1 ? 16 * least(r, c) : a == 4 ? 8 * least(r, 4) : r ? 8 : 0); break; // UI_COUNTS
    case 13: {                                                   // UI_PANEL
        Panel *p = P(a);
        keep(N(&p->answer), 8);
        keep(N(&p->chosen), 8);
        keep(N(&p->pressed), 8);
        keep(p->to, r ? p->room : 0);
        PanelControl *of = P(p->controls);
        for (u64 i = 0; i < p->control_count; i++) { keep(N(&of[i].value), 8); keep(N(&of[i].count), 8); keep(of[i].room_at, 2 * least(of[i].count, of[i].room)); }
        break;
    }
    }
    return r;
}

// Drawing. What it draws a replay draws too; what it says of fonts is on the tape, since another Mac may have others.
extern u64 mast_gdi(u64 what, u64 a, u64 b, u64 c, u64 d, u64 e, u64 f);
u64 tape_gdi(u64 what, u64 a, u64 b, u64 c, u64 d, u64 e, u64 f) {
    if (off()) return mast_gdi(what, a, b, c, d, e, f);
    // The program keeps no address that these give, so a replay's fonts are its own.
    switch (what) {
    case 1: case 2: case 3: case 5: case 8: case 9: case 10: case 17: case 18: case 19: case 20: case 21: case 22: case 23: case 24: case 12: case 31: case 32: return mast_gdi(what, a, b, c, d, e, f);
    }
    u64 r = ANSWER(T_GDI, what, 0, mast_gdi(what, a, b, c, d, e, f));
    switch (what) {
    case 13: keep(c, 8 * least(r, d)); break;                      // G_OUTLINE
    case 6: if (r) keep(b, 96); break;                             // G_FONT_METRICS
    case 7: if (d) keep(d, 8 * c); break;                          // G_TEXT_EXTENT
    case 30: if (r) keep(d, 2 * c); break;                         // G_GLYPHS
    case 11: keep(b, b && c ? 2 * least(r, c) : 0); break;         // G_FONT_NAME
    case 14: return keep_string(mast_tape == TAPE_PLAYS ? 0 : r);  // G_FONT_FILE
    case 15: keep(a, a ? least(r, b) : 0); break;                  // G_FONT_FILES
    case 25: keep(a, a ? 2 * least(r, b) : 0); break;              // G_FAMILIES
    case 31: keep(a, r <= b ? r : 0); break;                       // G_FONT_NAMES
    case 26: keep(c, c && d ? least(r, d) * 320 : 0); break;       // G_FACES
    case 27: if (r) { keep(b, 45 * 8); keep(c, 4 * 128 * 2); } break;    // G_FONT_OUTLINE
    case 28: case 33: if (r) { u64 *to = P(c); u64 at = keep_bytes(mast_tape == TAPE_PLAYS ? 0 : *to, r); *to = at; } break; // G_FONT_DATA, G_PROFILE
    case 29: if (r) { u64 *to = P(b); u64 at = keep_bytes(mast_tape == TAPE_PLAYS ? 0 : *to, 8 * r); *to = at; } break; // G_KERNING
    case PRINT_ABOUT: if (r) { keep(b, 2 * c); keep(d, 48); } break;
    case PRINT_RAW_NEW: if (r) keep_text(a); break;
    case PRINT_ASK: keep(a, sizeof(PrintAsk)); break;
    }
    return r;
}

// Events of AppKit's, on its thread. A replay has a thread for them.
u64 mast_tape_event(u64 record, u64 kind, u64 id, u64 a, u64 b, u64 c, u64 d) {
    if (mast_tape == TAPE_RECORDS && holds()) {
        uint8_t first = T_EVENT;
        put(&first, 1);
        u64 all[7] = { record, kind, id, a, b, c, d };
        for (int i = 0; i < 7; i++) put_number(all[i]);
        // EV_DRAG's files, up to an empty name, and its text: the runtime frees them.
        if (kind == 12 && a) { const char *p = P(a); size_t n = 0; while (p[n]) n += strlen(p + n) + 1; n += 1 + strlen(p + n + 1) + 1; put_number(n); put(p, n); }
    }
    return mast_ui_event(record, kind, id, a, b, c, d);
}
static void *play_events(void *none) {
    (void)none;
    me.number = MAC_THREAD;
    for (;;) {
        mast_tape_lock();
        while (peek_id() == T_EVENT) {
            get_id();
            u64 all[7];
            for (int i = 0; i < 7; i++) all[i] = get_number();
            if (all[1] == 12 && all[3]) { u64 n = get_number(); void *p = malloc(n); stream_get(p, n); all[3] = N(p); }
            mast_ui_event(all[0], all[1], all[2], all[3], all[4], all[5], all[6]);
        }
        mast_tape_unlock();
    }
    return NULL;
}

// The trace of the program's calls is no part of what it does: it has memory of its own and asks the Mac itself.
u64 mast_tape_trace(u64 thread) { me.aside++; u64 r = mast_trace(thread); me.aside--; return r; }

// Threads. Who makes one says its number, which the new one finds by its records.
static struct { u64 record; uint32_t number; } made[THREADS];
extern u64 mast_start_thread(u64 record), mast_start_watcher(u64 record);
static void announce(u64 record) {
    uint32_t number = __atomic_add_fetch(&threads, 1, __ATOMIC_RELAXED);
    pthread_mutex_lock(&gate);
    int i = 0;
    while (i < THREADS - 1 && made[i].record) i++;
    made[i].record = record;
    made[i].number = number;
    pthread_mutex_unlock(&gate);
}
u64 tape_start_thread(u64 record) { if (mast_tape) announce(record); return mast_start_thread(record); }
u64 tape_start_watcher(u64 record) { if (mast_tape) announce(record); return mast_start_watcher(record); }
void mast_tape_begin(u64 record, u64 watches) {
    if (!mast_tape) return;
    pthread_mutex_lock(&gate);
    for (int i = 0; i < THREADS; i++) if (made[i].record == record) { me.number = made[i].number; made[i].record = 0; break; }
    pthread_mutex_unlock(&gate);
    if (watches) { me.watches = 1; acquire_turn(); }
}
void mast_tape_done(void) { if (mast_tape && holds()) release(0); }

// What the Mac's side has to do before the process ends, see host/ui.m.
void (*mast_at_end)(void);
u64 tape_exit(u64 code) {
    if (mast_tape == TAPE_RECORDS) {
        // Others may still run: the lock stays with this one.
        if (!holds()) acquire(0);
        uint8_t id = T_EXIT;
        stream_put(&id, 1);
        put_number(code & 0xFF);
        flush_open();
        exchange_all(0);
    } else if (mast_tape == TAPE_PLAYS) {
        if (!holds()) acquire(0);
        uint8_t has = get_id();
        if (has != T_EXIT) lost("its end", name_of(has));
    }
    if (mast_at_end) mast_at_end();
    _exit((int)code);
}

// The tape of this process. `arguments` has mast-host's argc, argv and environment; a replay puts the tape's there.

#if defined(__x86_64__)
static u64 x86_tape;
#else
extern u64 x86_tape;
#endif
static void begin(int mode) {
    if (mmap(P(HEAP), HEAP_SIZE, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANON | MAP_NORESERVE | MAP_FIXED, -1, 0) != P(HEAP)) { say("there is no memory for a tape"); _exit(126); }
    malloc_zone_register(&zone);
    packed = malloc(OPEN + 65536 + 8);
    me.number = 1;
    x86_tape = N(from_code);
    const char *say_to = getenv("MAST_TAPE_SAY");
    if (say_to && *say_to) {
        char whole[2048];
        snprintf(whole, sizeof whole, "%s%s", say_to, getenv("MAST_CHILD") ? "-child" : "");
        told = fopen(whole, "w"); if (told) setvbuf(told, NULL, _IOLBF, 0);
    }
#if defined(__arm64__)
    extern void mast_keep_lock(void);
    mast_keep_lock();
#endif
    mast_tape = (uint32_t)mode;
}
static void put_list(char **list) {
    u64 n = 0;
    while (list[n]) n++;
    put_number(n);
    for (u64 i = 0; i < n; i++) keep_string(N(list[i]));
}
static char **get_list(u64 more, u64 *count) {
    u64 n = get_number();
    char **list = calloc(n + more + 1, sizeof *list);
    for (u64 i = 0; i < n; i++) list[i] = P(keep_string(0));
    *count = n;
    return list;
}
static void failed(const char *what, const char *path) { say("%s %s: %s", what, path, strerror(errno)); _exit(126); }
void mast_tape_start(u64 *arguments) {
    const char *record = getenv("MAST_TAPE"), *replay = getenv("MAST_REPLAY");
    char ***environment = (char ***)(arguments + 2);
    if (replay && *replay) {
        file = open(replay, O_RDONLY | O_CLOEXEC);
        if (file < 0) failed("there is no tape", replay);
        head = mmap(NULL, FIRST + OPEN, PROT_READ, MAP_PRIVATE, file, 0);
        struct stat s;
        if (fstat(file, &s) || s.st_size < (off_t)(FIRST + OPEN) || head == MAP_FAILED || memcmp(head->magic, "MASTTAPE", 8)) { say("%s is no tape of mast record", replay); _exit(126); }
        if (head->version != 1) { say("%s is a tape of another version of Mast's", replay); _exit(126); }
        open_part = (uint8_t *)head + FIRST;
        file_end = FIRST + OPEN;
        chunk = malloc(OPEN);
        begin(TAPE_PLAYS);
        owner = &me;
        char **live = *environment;
        u64 count, variables;
        char **list = get_list(0, &count), *report = count > 5 ? ((char **)arguments[1])[5] : NULL;
        // The pipe for the exit code is this process's.
        if (report && (uint32_t)arguments[0] > 5) list[5] = report;
        arguments[0] = count;
        arguments[1] = N(list);
        char **all = get_list(4, &variables);
        for (char **e = live; *e && variables < 1 << 20; e++) if (!strncmp(*e, "MAST_TRACE=", 11) || !strncmp(*e, "MAST_FAULTS=", 12)) all[variables++] = *e;
        *environment = all;
        next_turn();
        owner = NULL;
        pthread_t t;
        pthread_create(&t, NULL, play_events, NULL);
        return;
    }
    if (!record || !*record) return;
    // ARM64 programs run on the processor itself, where nobody can say when a thread gives its turn away.
    char own[2048];
    uint32_t room = sizeof own;
    if (!_NSGetExecutablePath(own, &room) && strstr(own, "/mast-host-arm")) { say("an ARM64 program can't be recorded: it runs without a tape"); return; }
    // This one may have an ARM64 program too, and what the runtime does isn't Mast's to repeat.
    if (strstr(own, "/mast-host-own")) { say("a program with a graphics runtime of your own can't be recorded: it runs without a tape"); return; }
    // A process that the program starts has a tape of its own beside the first one.
    char path[2048];
    int child = 0;
    for (char **e = *environment; *e; e++) if (!strncmp(*e, "MAST_CHILD=", 11)) child = 1;
    const char *dot = strrchr(record, '.');
    size_t stem = dot && !strchr(dot, '/') ? (size_t)(dot - record) : strlen(record);
    if (child) snprintf(path, sizeof path, "%.*s-%d%s", (int)stem, record, getpid(), record + stem);
    else snprintf(path, sizeof path, "%s", record);
    file = open(path, O_RDWR | O_CREAT | O_TRUNC | O_CLOEXEC, 0600);
    if (file < 0 || ftruncate(file, FIRST + OPEN)) failed("the tape can't be made at", path);
    head = mmap(NULL, FIRST + OPEN, PROT_READ | PROT_WRITE, MAP_SHARED, file, 0);
    if (head == MAP_FAILED) failed("the tape can't be made at", path);
    open_part = (uint8_t *)head + FIRST;
    file_end = FIRST + OPEN;
    memcpy(head->magic, "MASTTAPE", 8);
    head->version = 1;
    begin(TAPE_RECORDS);
    owner = &me;
    put_list((char **)arguments[1]);
    put_list(*environment);
    owner = NULL;
}
u64 mast_taped(void) { return mast_tape; }

// For the command: what it starts next records to this file, or plays it. 0, or an error number.
int64_t mast_tape_to(const char *path, uint64_t replay) {
#if defined(__x86_64__)
    return ENOTSUP;
#endif
    char whole[PATH_MAX + 1024], here[PATH_MAX];
    if (*path == '/') snprintf(whole, sizeof whole, "%s", path);
    else { if (!getcwd(here, sizeof here)) return errno; snprintf(whole, sizeof whole, "%s/%s", here, path); }
    if (replay && access(whole, R_OK)) return errno;
    unsetenv(replay ? "MAST_TAPE" : "MAST_REPLAY");
    return setenv(replay ? "MAST_REPLAY" : "MAST_TAPE", whole, 1) ? errno : 0;
}
