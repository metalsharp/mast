// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only

// The translator looks at each address in a table with a byte for each 4 KB, so a program's pages have the rights that
// it gave them, whatever size the Mac's pages have. LKD says here what changes.
#include <dlfcn.h>
#include <mach/mach.h>
#include <mach/mach_vm.h>
#include <mach-o/dyld.h>
#include <string.h>
#include <sys/mman.h>
#include <unistd.h>
#include "linux.h"
#include "mm.h"
#include "lkd_mm_watch.h"

#define PARTS 0x8000
#define PART_SHIFT 32

extern uint64_t x86_processors;
// Code whose bytes another view of the same memory may write: it may only run while LKD watches all of them, see `pages_arm`. The
// translator doesn't know the bit.
#define PAGE_SHARED 64

static uint64_t *parts;
static pthread_mutex_t shared = PTHREAD_MUTEX_INITIALIZER;
static _Alignas(16) uint64_t state[CPU_WORDS];

// Nothing here is Windows', whose shared page has clocks that the translator reads.
uint64_t x86_host_clock_page(uint64_t cpu, uint64_t page) { return 0; }

static void *zeros(size_t size) {
    void *at = mmap(NULL, size, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANON | MAP_NORESERVE, -1, 0);
    if (at == MAP_FAILED) linux_end(126, "no memory for the table of pages");
    return at;
}

// `cpuid` in the Mac's own memory, which the table says may run: what a program sees is what the translator says.
static const uint8_t asks[] __attribute__((aligned(0x4000), section("__TEXT,__const"))) = {0x0F, 0xA2};

void pages_begin(void) {
    parts = zeros(PARTS * 8);
    state[CPU_PAGES / 8] = (uint64_t)parts;
    state[CPU_OPCODES / 8] = (uint64_t)x86_opcodes;
    state[CPU_FORMS / 8] = (uint64_t)x86_forms;
    x86_processors = (uint64_t)sysconf(_SC_NPROCESSORS_ONLN);
    pages_changed((uint64_t)asks & ~0xFFFull, 0x1000, LX_PROT_READ | LX_PROT_EXEC);
}

uint64_t *pages_state(void) { return state; }

void pages_cpuid(uint32_t leaf, uint32_t part, uint32_t out[4]) {
    static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
    static _Alignas(16) uint64_t cpu[CPU_WORDS];
    pthread_mutex_lock(&lock);
    memset(cpu, 0, sizeof cpu);
    memcpy(cpu, state, CPU_SIZE);
    cpu[CPU_RIP / 8] = (uint64_t)asks;
    cpu[CPU_FLAGS / 8] = 0x202;
    cpu[CPU_MXCSR / 8] = 0x1F80;
    cpu[RAX] = leaf;
    cpu[RCX] = part;
    x86_run(cpu, 1);
    out[0] = (uint32_t)cpu[RAX], out[1] = (uint32_t)cpu[RBX], out[2] = (uint32_t)cpu[RCX], out[3] = (uint32_t)cpu[RDX];
    pthread_mutex_unlock(&lock);
}

// The pieces of a range within one part of the table each. What has no part has no rights and no translations.
#define EACH_PART(from, to, at, end) \
    for (uint64_t at = (from), end; at < (to) && (end = ((at >> PART_SHIFT) + 1) << PART_SHIFT, end = end < (to) ? end : (to), 1); at = end)

void pages_changed(uint64_t from, uint64_t size, uint32_t rights) {
    // Past a file's end there is nothing, and `access_fault` in main.c looks why.
    if (rights & LKD_PAGES_PAST_END) rights = 0;
    // On x86 what may be written or run may be read too.
    uint64_t value = (rights & (LX_PROT_READ | LX_PROT_WRITE | LX_PROT_EXEC) ? PAGE_READ : 0) | (rights & LX_PROT_WRITE ? PAGE_WRITE : 0) |
                     (rights & LKD_PAGES_SHARED_CODE ? PAGE_SHARED : rights & LX_PROT_EXEC ? PAGE_EXECUTE : 0);
    pthread_mutex_lock(&shared);
    EACH_PART(from, from + size, at, end) {
        uint64_t *part = &parts[at >> PART_SHIFT];
        if (!*part) {
            if (!value) continue;
            __atomic_store_n(part, (uint64_t)zeros(1 << (PART_SHIFT - 12)), __ATOMIC_RELEASE);
        }
        x86_rights(state, at, end - at, value);
        x86_plain(state, at, end - at);
    }
    pthread_mutex_unlock(&shared);
}

// What malloc and Metal gave, threads' stacks, and what images hold but for this one.
int pages_native(uint64_t at, int write) {
    if (at < 1ull << 32 || at >> 47 || (at >= WINDOW_LOW && at < WINDOW_LOW + WINDOW_SIZE)) return 0;
    mach_vm_address_t start = at;
    mach_vm_size_t size = 0;
    vm_region_extended_info_data_t what;
    vm_region_basic_info_data_64_t basic;
    mach_msg_type_number_t count = VM_REGION_EXTENDED_INFO_COUNT;
    mach_port_t object;
    if (mach_vm_region(mach_task_self(), &start, &size, VM_REGION_EXTENDED_INFO, (vm_region_info_t)&what, &count, &object) || start > at) return 0;
    count = VM_REGION_BASIC_INFO_COUNT_64;
    if (mach_vm_region(mach_task_self(), &start, &size, VM_REGION_BASIC_INFO_64, (vm_region_info_t)&basic, &count, &object) || start > at) return 0;
    if (!(basic.protection & VM_PROT_READ) || (write && !(basic.protection & VM_PROT_WRITE))) return 0;
    int fine = (what.user_tag >= VM_MEMORY_MALLOC && what.user_tag <= VM_MEMORY_MALLOC_MEDIUM) || what.user_tag == VM_MEMORY_STACK
        || what.user_tag == VM_MEMORY_IOACCELERATOR || what.user_tag == VM_MEMORY_IOSURFACE || what.user_tag == VM_MEMORY_IOKIT;
    if (!fine) {
        Dl_info info;
        if (!dladdr((void *)at, &info) || !info.dli_fbase || info.dli_fbase == (void *)_dyld_get_image_header(0)) return 0;
        // An image's region may run on into another's: only the page itself is known.
        start = at & ~0xFFFull, size = 0x1000;
    }
    pages_changed(start, size, LX_PROT_READ | (basic.protection & VM_PROT_WRITE ? LX_PROT_WRITE : 0));
    return 1;
}
// A program may read a file into a buffer of the GPU's, say.
static int native_range(uint64_t at, size_t size, int write) {
    for (uint64_t page = at; page < at + size; page = (page & ~0x3FFFull) + 0x4000) if (!pages_native(page, write)) return 0;
    return size > 0;
}
void pages_native_begin(void) { lkd_mm_set_foreign(native_range); }

static uint8_t *page_byte(uint64_t at) {
    uint8_t *part = at >> 47 ? NULL : (uint8_t *)parts[at >> PART_SHIFT];
    return part ? &part[(at >> 12) & 0xFFFFF] : NULL;
}
#ifdef MAST_LINUX_HALF
// A system call may use the Windows half's memory: that half keeps its rights in the same table.
static int windows_range(uint64_t at, size_t size, int write) {
    if (!size || at + size < at || (at < WINDOW_LOW + WINDOW_SIZE && at + size > WINDOW_LOW)) return 0;
    uint64_t needs = write ? PAGE_WRITE : PAGE_READ;
    for (uint64_t page = at & ~0xFFFull; page < at + size; page += 0x1000) {
        const uint8_t *has = page_byte(page);
        if (!has || !(*has & needs) || *has & PAGE_GUARD) return 0;
        if (write && *has & PAGE_CODE) x86_forget(state, page, 0x1000);
    }
    return 1;
}
void pages_windows_begin(void) { lkd_mm_set_foreign(windows_range); }
#endif
static void set_rights(uint64_t page, uint64_t value) {
    x86_rights(state, page, 0x1000, value & ~(uint64_t)PAGE_CODE);
    x86_plain(state, page, 0x1000);
}

// The translations there go, and shared code may run again only after `pages_arm`.
static void forget(uint64_t from, uint64_t size) {
    EACH_PART(from, from + size, at, end) {
        const uint8_t *part = (const uint8_t *)parts[at >> PART_SHIFT];
        if (!part) continue;
        x86_forget(state, at, end - at);
        for (uint64_t page = at & ~0xFFFull; page < end; page += 0x1000) {
            uint8_t has = part[(page >> 12) & 0xFFFFF];
            if (has & PAGE_SHARED && has & PAGE_EXECUTE) set_rights(page, has & ~PAGE_EXECUTE);
        }
    }
}
void pages_forget(uint64_t from, uint64_t size) {
    pthread_mutex_lock(&shared);
    forget(from, size);
    pthread_mutex_unlock(&shared);
}
// LKD opens pages for a write in `then`, and nobody may arm them between.
void pages_forget_then(const uint64_t *from, int count, uint64_t size, void (*then)(void *), void *of) {
    pthread_mutex_lock(&shared);
    for (int i = 0; i < count; i++) forget(from[i], size);
    then(of);
    pthread_mutex_unlock(&shared);
}
// The program goes to shared code: from now on the Mac refuses writes to all views of it, which `host_fault` in main.c hears of. 0
// if this isn't such a page.
int pages_arm(uint64_t at) {
    pthread_mutex_lock(&shared);
    const uint8_t *has = page_byte(at);
    int is = has && *has & PAGE_SHARED;
    if (is && !(*has & PAGE_EXECUTE)) {
        lkd_mm_watch_code(at & ~0xFFFull, 0x1000);
        set_rights(at & ~0xFFFull, *has | PAGE_EXECUTE);
    }
    pthread_mutex_unlock(&shared);
    return is;
}
void pages_forked(void) { shared = (pthread_mutex_t)PTHREAD_MUTEX_INITIALIZER; }

// LKD writes for a system call. The program's own writes tell the translator themselves.
void pages_written(uint64_t from, uint64_t size) {
    uint64_t last = from + size - 1;
    if (last < from || last >> 47) return;
    for (uint64_t page = from & ~0xFFFull; page <= last; page += 0x1000) {
        const uint8_t *part = (const uint8_t *)parts[page >> PART_SHIFT];
        if (!part || !(part[(page >> 12) & 0xFFFFF] & PAGE_CODE)) continue;
        x86_forget(state, page, 0x1000);
    }
}
