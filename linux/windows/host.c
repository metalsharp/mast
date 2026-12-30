// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only

// linux/windows/host.c: the host that Mast's Windows runtime asks the system through, on the Linux engine, in place of
// host/tape.c and host/dispatch.s. What the runtime's calls of the API do to the process goes through LKD; the files the
// runtime opens are the Mac's still, until the runtime's file calls go through LKD's too. Names and arguments are those of
// runtime/imports.
#include <dirent.h>
#include <dlfcn.h>
#include <errno.h>
#include <fcntl.h>
#include <mach-o/dyld.h>
#include <mach/mach_time.h>
#include <pwd.h>
#include <signal.h>
#include <sched.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/attr.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <sys/mount.h>
#include <sys/resource.h>
#include <sys/stat.h>
#include <sys/sysctl.h>
#include <sys/time.h>
#include <sys/wait.h>
#include <sys/xattr.h>
#include <termios.h>
#include <time.h>
#include <unistd.h>
#include <util.h>
#include "../linux.h"
#include "task.h"
#include "mm.h"
#include <lkd/syscall_nr.h>

int64_t lkd_dispatch(lkd_task *task, const lkd_sysreq *request);
extern uint64_t clock_gettime_nsec_np(uint32_t which);

#define T_PAGES 0xC0
#define FAILED 0xFFFFFFFFFFFFFFFFull

static int64_t call_lkd(uint64_t number, uint64_t a, uint64_t b, uint64_t c, uint64_t d, uint64_t e, uint64_t f) {
    struct thread *t = linux_self();
    if (!t || !t->task) return -1;
    lkd_sysreq request = {number, {a, b, c, d, e, f}};
    return lkd_dispatch(t->task, &request);
}

// uint64_t mast_span_quick(thread, at, size, need): whether an access of the guest's memory that lies on one page may go
// ahead at once: the page has the bits of `need` (READ 1, WRITE 2), no GUARD (8), and, for a write, no CODE (128) of the
// translator's. 0 sends GuestMem::span the long way, which also explains a refusal. Same as host/dispatch.s's, over the
// page table that linux/pages.c keeps for LKD.
uint64_t mast_span_quick(uint64_t thread, uint64_t at, uint64_t size, uint64_t need) {
    if (size == 0) return 0;
    uint64_t last = at + size - 1;
    if (last < at || ((last ^ at) > 0xFFF) || (last >> 47)) return 0;
    uint64_t pages = *(uint64_t *)(uintptr_t)(thread + T_PAGES);
    if (!pages) return 0;
    uint64_t part = *(uint64_t *)(uintptr_t)(pages + (at >> 32) * 8);
    if (!part) return 0;
    uint64_t may = *(uint8_t *)(uintptr_t)(part + ((at >> 12) & 0xFFFFF));
    uint64_t forbidden = 8 | (need & 2 ? 128 : 0);
    return (may & (need | forbidden)) == need;
}

// ---- The process's memory: LKD's, so that /proc/self/maps and Linux's own calls see what the runtime maps. ----

// host::mmap's Mac flags, in Linux's: MAP_PRIVATE 2, MAP_FIXED 0x10 and MAP_SHARED 1 alike, MAP_NORESERVE 0x40 here and
// 0x4000 there, MAP_ANON 0x1000 here and 0x20 there. PROT_READ, PROT_WRITE and PROT_EXEC are the same numbers.
uint64_t tape_mmap(uint64_t at, uint64_t size, uint64_t protection, uint64_t flags, uint64_t fd, uint64_t offset) {
    uint64_t linux = (flags & 1 ? 0x1 : 0) | (flags & 2 ? 0x2 : 0) | (flags & 0x10 ? 0x10 : 0) |
                     (flags & 0x1000 ? 0x20 : 0) | (flags & 0x40 ? 0x4000 : 0);
    int64_t r = call_lkd(LKD_NR_mmap, at, size, protection & 7, linux, fd, offset);
    return r < 0 ? FAILED : (uint64_t)r;
}
uint64_t tape_munmap(uint64_t at, uint64_t size) {
    int64_t r = call_lkd(LKD_NR_munmap, at, size, 0, 0, 0, 0);
    return r < 0 ? 1 : 0;
}
// runtime/imports names mprotect and mincore as the Mac's own, and they are the process's, so LKD's. linux/build.sh renames
// them in its copy of runtime.o, as LKD's own code calls the Mac's mprotect for its host pages.
int mast_win_mprotect(void *at, size_t size, int protection) {
    int64_t r = call_lkd(LKD_NR_mprotect, (uint64_t)(uintptr_t)at, size, (uint64_t)(protection & 7), 0, 0, 0);
    if (r < 0) { errno = (int)-r; return -1; }
    return 0;
}
int mast_win_mincore(const void *at, size_t size, char *vec) {
    int64_t r = call_lkd(LKD_NR_mincore, (uint64_t)(uintptr_t)at, size, (uint64_t)(uintptr_t)vec, 0, 0, 0);
    if (r < 0) { errno = (int)-r; return -1; }
    return 0;
}
uint64_t tape_msync(uint64_t at, uint64_t size, uint64_t how) {
    int64_t r = call_lkd(LKD_NR_msync, at, size, how, 0, 0, 0);
    return r < 0 ? FAILED : 0;
}
// Where the Windows guest may have memory, inside LKD's own window. A host that answers here has already given the ranges,
// as ios/memory.c does: `vm::take_space` asks first and takes these as they are. The places are the seven of
// runtime/src/vm.rt's PLACES, each a low and a high address, then where the host has KUSER_SHARED_DATA. Mast-host has the
// low ones free and uses the usual Windows addresses; LKD's window is above 0x200000000000 (and the low 4 GB), so the
// places that Windows puts above 4 GB move there, in their order: programs, allocations, libraries, Windows' own.
// Nothing is given below 4 GB as a place for the guest's programs: the starter and glibc are there.
static uint64_t places_table[15];
uint64_t mast_own_places(void) {
    if (places_table[14]) return (uint64_t)(uintptr_t)places_table;
    static const uint64_t pairs[7][2] = {
        {0, 0},
        {0, 0},
        {0x200000000000ull, 0x200400000000ull},      // programs
        {0x201000000000ull, 0x241000000000ull},      // allocations
        {0x242000000000ull, 0x244000000000ull},      // libraries
        {0x244000000000ull, 0x244400000000ull},      // Windows' own programs
        {0, 0},
    };
    for (int i = 0; i < 7; i++) {
        places_table[2 * i] = pairs[i][0];
        places_table[2 * i + 1] = pairs[i][1];
        if (!pairs[i][0]) continue;
        int64_t r = call_lkd(LKD_NR_mmap, pairs[i][0], pairs[i][1] - pairs[i][0], 0, 0x4032, ~0ull, 0);    // PRIVATE | FIXED | ANON | NORESERVE
        if (r < 0 || (uint64_t)r != pairs[i][0]) return 0;
    }
    // KUSER_SHARED_DATA: where the guest expects it, if the low 4 GB can take it, else somewhere of the host's.
    int64_t shared = call_lkd(LKD_NR_mmap, 0x7FFE0000ull, 0x1000, 1 | 2, 0x32, ~0ull, 0);
    if (shared < 0) shared = call_lkd(LKD_NR_mmap, 0, 0x1000, 1 | 2, 0x22, ~0ull, 0);
    if (shared < 0) return 0;
    places_table[14] = (uint64_t)shared;
    return (uint64_t)(uintptr_t)places_table;
}
uint64_t mast_release_low(void) { return 0; }         // 0: the low 4 GB are LKD's to give, see linux.h

// The runtime's own lock, for the first milestone's single thread: no other thread holds it, so it is free.
uint64_t mast_runtime_lock(void) { return 0; }
uint64_t mast_runtime_unlock(void) { return 0; }
uint64_t tape_yield(void) { sched_yield(); return 0; }
uint64_t tape_wake(uint64_t thread) { (void)thread; return 0; }
uint64_t mast_set_first_thread(uint64_t thread) { (void)thread; return 0; }
uint64_t mast_many_files(void) { return 0; }
uint64_t mast_lock_word(uint64_t word) { return __atomic_exchange_n((uint64_t *)(uintptr_t)word, 1, __ATOMIC_ACQ_REL); }
uint64_t tape_confine(uint64_t container, uint64_t resources, uint64_t program, uint64_t work) {
    (void)container, (void)resources, (void)program, (void)work;
    return 0;                                          // no sandbox: the program has the user's rights here
}

// ---- The rest of what a console program needs, forward to the Mac's library for the first milestone. ----

#define P(a) ((void *)(uintptr_t)(a))
#define N(a) ((uint64_t)(uintptr_t)(a))

uint64_t tape_calloc(uint64_t n, uint64_t each) { return N(calloc(n, each)); }
uint64_t tape_malloc(uint64_t n) { return N(malloc(n)); }
uint64_t tape_realloc(uint64_t p, uint64_t n) { return N(realloc(P(p), n)); }
uint64_t tape_free(uint64_t p) { free(P(p)); return 0; }
uint64_t tape_read(uint64_t fd, uint64_t to, uint64_t n) { return (uint64_t)read((int)fd, P(to), n); }
uint64_t tape_pread(uint64_t fd, uint64_t to, uint64_t n, uint64_t at) { return (uint64_t)pread((int)fd, P(to), n, (off_t)at); }
uint64_t tape_write(uint64_t fd, uint64_t from, uint64_t n) { return (uint64_t)write((int)fd, P(from), n); }
uint64_t tape_pwrite(uint64_t fd, uint64_t from, uint64_t n, uint64_t at) { return (uint64_t)pwrite((int)fd, P(from), n, (off_t)at); }
uint64_t tape_close(uint64_t fd) { return (uint64_t)close((int)fd); }
uint64_t tape_dup(uint64_t fd) { return (uint64_t)dup((int)fd); }
uint64_t tape_dup2(uint64_t fd, uint64_t to) { return (uint64_t)dup2((int)fd, (int)to); }
uint64_t tape_lseek(uint64_t fd, uint64_t to, uint64_t how) { return (uint64_t)lseek((int)fd, (off_t)to, (int)how); }
uint64_t tape_ftruncate(uint64_t fd, uint64_t size) { return (uint64_t)ftruncate((int)fd, (off_t)size); }
uint64_t tape_fsync(uint64_t fd) { return (uint64_t)fsync((int)fd); }
uint64_t tape_fstat(uint64_t fd, uint64_t to) { return (uint64_t)fstat((int)fd, P(to)); }
uint64_t tape_fstatat(uint64_t fd, uint64_t path, uint64_t to, uint64_t how) { return (uint64_t)fstatat((int)fd, P(path), P(to), (int)how); }
// The last name of a path as its folder spells it, to `to`, which has room for NAME_MAX * 3 + 1 bytes: its length, or 0.
// As host/tape.c's.
uint64_t tape_name_at(uint64_t fd, uint64_t path, uint64_t to) {
    struct {
        uint32_t size;
        attrreference_t name;
        char text[NAME_MAX * 3 + 1];
    } __attribute__((aligned(4), packed)) b;
    struct attrlist list = {.bitmapcount = ATTR_BIT_MAP_COUNT, .commonattr = ATTR_CMN_NAME};
    if (getattrlistat((int)fd, P(path), &list, &b, sizeof b, FSOPT_NOFOLLOW | FSOPT_RESOLVE_BENEATH)) return 0;
    const char *from = (const char *)&b.name + b.name.attr_dataoffset;
    size_t n = strnlen(from, (size_t)((const char *)(&b + 1) - from));
    if (n > NAME_MAX * 3) return 0;
    memcpy(P(to), from, n);
    ((char *)P(to))[n] = 0;
    return n;
}
uint64_t tape_mkdirat(uint64_t fd, uint64_t path, uint64_t mode) { return (uint64_t)mkdirat((int)fd, P(path), (mode_t)mode); }
uint64_t tape_unlinkat(uint64_t fd, uint64_t path, uint64_t how) { return (uint64_t)unlinkat((int)fd, P(path), (int)how); }
uint64_t tape_renameat(uint64_t a, uint64_t from, uint64_t b, uint64_t to) { return (uint64_t)renameat((int)a, P(from), (int)b, P(to)); }
uint64_t tape_linkat(uint64_t a, uint64_t from, uint64_t b, uint64_t to, uint64_t how) { return (uint64_t)linkat((int)a, P(from), (int)b, P(to), (int)how); }
uint64_t tape_fdopendir(uint64_t fd) { return N(fdopendir((int)fd)); }
uint64_t tape_readdir(uint64_t dir) { return N(readdir(P(dir))); }
uint64_t tape_rewinddir(uint64_t dir) { rewinddir(P(dir)); return 0; }
uint64_t tape_closedir(uint64_t dir) { return (uint64_t)closedir(P(dir)); }
uint64_t tape_fgetxattr(uint64_t fd, uint64_t name, uint64_t to, uint64_t n, uint64_t at, uint64_t how) { return (uint64_t)fgetxattr((int)fd, P(name), P(to), n, (uint32_t)at, (int)how); }
uint64_t tape_fsetxattr(uint64_t fd, uint64_t name, uint64_t from, uint64_t size, uint64_t at, uint64_t how) { return (uint64_t)fsetxattr((int)fd, P(name), P(from), size, (uint32_t)at, (int)how); }
uint64_t tape_flock(uint64_t fd, uint64_t how) { return (uint64_t)flock((int)fd, (int)how); }
uint64_t tape_futimens(uint64_t fd, uint64_t times) { return (uint64_t)futimens((int)fd, P(times)); }
uint64_t tape_set_born(uint64_t fd, uint64_t time) { (void)fd, (void)time; return 0; }
uint64_t tape_fchflags(uint64_t fd, uint64_t flags) { return (uint64_t)fchflags((int)fd, (uint32_t)flags); }
uint64_t tape_isatty(uint64_t fd) { return (uint64_t)isatty((int)fd); }
uint64_t tape_openpty(uint64_t a, uint64_t b, uint64_t name, uint64_t how, uint64_t size) { return (uint64_t)openpty((int *)P(a), (int *)P(b), P(name), P(how), P(size)); }
uint64_t tape_getpid(void) {
    struct thread *t = linux_self();
    return t && t->task ? (uint64_t)t->task->proc->pid : (uint64_t)getpid();
}
uint64_t tape_random(uint64_t to, uint64_t size) { arc4random_buf(P(to), size); return 0; }
uint64_t tape_clock(uint64_t which) { return clock_gettime_nsec_np((uint32_t)which); }
uint64_t tape_mach_time(void) { return (uint64_t)mach_absolute_time(); }
uint64_t tape_nanosleep(uint64_t a, uint64_t b) { return (uint64_t)nanosleep(P(a), P(b)); }
uint64_t tape_localtime(uint64_t time, uint64_t to) { return N(localtime_r(P(time), P(to))); }
uint64_t tape_readlink(uint64_t path, uint64_t to, uint64_t n) { return (uint64_t)readlink(P(path), P(to), n); }
uint64_t tape_tcgetattr(uint64_t fd, uint64_t to) { return (uint64_t)tcgetattr((int)fd, P(to)); }
uint64_t tape_tcsetattr(uint64_t fd, uint64_t how, uint64_t from) { return (uint64_t)tcsetattr((int)fd, (int)how, P(from)); }
uint64_t tape_fstatfs(uint64_t fd, uint64_t to) { return (uint64_t)fstatfs((int)fd, P(to)); }
uint64_t tape_sysctl(uint64_t name, uint64_t to, uint64_t size, uint64_t from, uint64_t n) { return (uint64_t)sysctlbyname(P(name), P(to), P(size), P(from), n); }
uint64_t tape_exit(uint64_t status) { fflush(NULL); _exit((int)status); return 0; }
uint64_t tape_getenv(uint64_t name) { return N(getenv(P(name))); }
uint64_t tape_open(uint64_t path, uint64_t flags, uint64_t mode) { return (uint64_t)open(P(path), (int)flags, (mode_t)mode); }
uint64_t tape_openat(uint64_t fd, uint64_t path, uint64_t flags, uint64_t mode) { return (uint64_t)openat((int)fd, P(path), (int)flags, (mode_t)mode); }
uint64_t tape_fcntl(uint64_t fd, uint64_t what, uint64_t a) { return (uint64_t)fcntl((int)fd, (int)what, a); }
uint64_t tape_ioctl(uint64_t fd, uint64_t what, uint64_t a) { return (uint64_t)ioctl((int)fd, (unsigned long)what, a); }
uint64_t tape_access(uint64_t path, uint64_t how) { return (uint64_t)access(P(path), (int)how); }
uint64_t tape_fpathconf(uint64_t fd, uint64_t what) { return (uint64_t)fpathconf((int)fd, (int)what); }
uint64_t tape_fchmod(uint64_t fd, uint64_t mode) { return (uint64_t)fchmod((int)fd, (mode_t)mode); }
uint64_t tape_fchmodat(uint64_t fd, uint64_t path, uint64_t mode, uint64_t how) { return (uint64_t)fchmodat((int)fd, P(path), (mode_t)mode, (int)how); }
uint64_t tape_mkdir(uint64_t path, uint64_t mode) { return (uint64_t)mkdir(P(path), (mode_t)mode); }
uint64_t tape_rmdir(uint64_t path) { return (uint64_t)rmdir(P(path)); }
uint64_t tape_realpath(uint64_t path, uint64_t to) { return N(realpath(P(path), P(to))); }
uint64_t tape_dladdr(uint64_t at, uint64_t to) { return (uint64_t)dladdr(P(at), P(to)); }
uint64_t tape_getpwuid(uint64_t id) { return N(getpwuid((uid_t)id)); }
uint64_t tape_getuid(void) { return (uint64_t)getuid(); }
uint64_t tape_pipe(uint64_t to) { return (uint64_t)pipe(P(to)); }
uint64_t tape_kill(uint64_t pid, uint64_t sig) { return (uint64_t)kill((pid_t)pid, (int)sig); }
uint64_t tape_waitpid(uint64_t pid, uint64_t status, uint64_t options) { return (uint64_t)waitpid((pid_t)pid, P(status), (int)options); }
uint64_t tape_wait4(uint64_t pid, uint64_t status, uint64_t options, uint64_t usage) { return (uint64_t)wait4((pid_t)pid, P(status), (int)options, P(usage)); }
uint64_t tape_executable(uint64_t to, uint64_t size) {
    extern char **environ;
    (void)environ;
    return (uint64_t)_NSGetExecutablePath(P(to), (uint32_t *)P(size)) == 0 ? 0 : 1;
}
