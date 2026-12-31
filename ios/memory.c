// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only

// The guest's memory on iOS. Three things differ from the Mac. Nothing below 4 GB can be had and there are fewer bits of
// address, so the guest's places are wherever iOS gives room, see mast_own_places. The host's pages have 16 KB, and the
// runtime asks for pages of 4 KB: what a guest's page allows is in the runtime's own table, which every access looks at,
// so a page of the host's is simply readable and writable once any part of it is in use. And KUSER_SHARED_DATA is somewhere
// else than where the guest sees it.
//
// The runtime's mmap, mprotect, mincore and msync come here by the names mast_ios_*. This is for 64-bit programs: a 32-bit one has all
// its memory below 4 GB, and gets no place here yet.

#include "ios/held.h"

#include <errno.h>
#include <stdatomic.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <time.h>

#define HOST_PAGE 0x4000ull
#define GB 0x40000000ull
#define IMAGE 0x140000000ull
#define IMAGE_SIZE 0x10000000ull
#define ABOVE 0x4000000ull

// Where each of the PLACES in runtime/src/vm.rt begins and ends, in their order: below 2 GB, below 4 GB, programs, allocations,
// DLLs, Windows' own programs, those below 1 TB, and those beside Linux's. An empty one is a place that iOS can't give. Then the host's page of
// KUSER_SHARED_DATA.
enum { PROGRAMS = 4, ALLOCATIONS = 6, LIBRARIES = 8, OWN_PROGRAMS = 10, SHARED = 16 };
static uint64_t places[SHARED + 1];
// All that is the guest's: one block, and the usual place of programs if that was free, which it is for one copy of Mast's.
static uint64_t block, block_size, image;
// For each of the host's pages of the block and of the image's place: whether it is in use, and by a file.
enum { NONE, OWN, FILE_BACKED };
static uint8_t *used;

// Addresses alone. Without MAP_FIXED iOS gives another place if this one is taken, and never one that is in use.
static uint64_t take(uint64_t at, uint64_t size) {
    void *p = mmap((void *)at, size, PROT_NONE, MAP_PRIVATE | MAP_ANON | MAP_NORESERVE, -1, 0);
    return p == MAP_FAILED ? 0 : (uint64_t)p;
}

// How many bits the addresses of the guest have, for the translator's table of plain pages, see cpu/host.s. iOS has 39. A
// thread's stack says it, as the tests may run where there are 47.
extern uint64_t x86_address_bits;

// The runtime asks once for each program, before that is there. 0 if iOS has no room, not even 2 GB.
uint64_t mast_own_places(void) {
    x86_address_bits = (uint64_t)__builtin_frame_address(0) >> 39 ? 47 : 39;
    if (places[SHARED]) return (uint64_t)places;
    for (block_size = 32 * GB; block_size >= 2 * GB; block_size /= 2) if ((block = take(0, block_size))) break;
    if (!block) return 0;
    image = take(IMAGE, IMAGE_SIZE);
    // The runtime wants programs, allocations and libraries in the order of their addresses.
    if (image && (image != IMAGE || block < IMAGE)) { munmap((void *)image, IMAGE_SIZE); image = 0; }
    used = calloc((block_size + IMAGE_SIZE) / HOST_PAGE, 1);
    void *shared = mmap(0, HOST_PAGE, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANON, -1, 0);
    if (!used || shared == MAP_FAILED) return 0;
    uint64_t low = (block + 0xFFFF) & ~0xFFFFull, high = (block + block_size) & ~0xFFFFull;
    places[PROGRAMS] = image ? image : low;
    places[PROGRAMS + 1] = places[PROGRAMS] + IMAGE_SIZE;
    places[ALLOCATIONS] = image ? low : low + IMAGE_SIZE;
    places[ALLOCATIONS + 1] = places[LIBRARIES] = high - GB;
    // The runtime leaves memory free above a program's libraries, at an address that iOS doesn't have: programs that change
    // a library's code look for a page near it, upwards too. Here these last 64 MB are that.
    places[LIBRARIES + 1] = places[OWN_PROGRAMS] = high - ABOVE;
    places[OWN_PROGRAMS + 1] = high;
    places[SHARED] = (uint64_t)shared;
    return (uint64_t)places;
}

// The entry of `used` for an address of the guest's, or null for one of the host's own.
static uint8_t *use(uint64_t at) {
    if (block && at - block < block_size) return used + (at - block) / HOST_PAGE;
    if (image && at - image < IMAGE_SIZE) return used + (block_size + at - image) / HOST_PAGE;
    return 0;
}

// Whether an address is the guest's, or can become that: host/bridge.c asks.
int mast_ios_is_guests(uint64_t at) { return use(at) != 0 || (places[SHARED] && at - places[SHARED] < HOST_PAGE); }

int mast_ios_mprotect(void *address, size_t size, int protection) {
    uint64_t at = (uint64_t)address, end = at + size;
    // The page of KUSER_SHARED_DATA is ready as it is.
    if (!use(at)) return at == places[SHARED] ? 0 : mprotect(address, size, protection);
    for (at &= ~(HOST_PAGE - 1); at < end; at += HOST_PAGE) {
        uint8_t *u = use(at);
        if (!u) { errno = ENOMEM; return -1; }
        if (*u != NONE) continue;
        if (mprotect((void *)at, HOST_PAGE, PROT_READ | PROT_WRITE)) return -1;
        *u = OWN;
    }
    return 0;
}

// A byte for each page of 4 KB, where iOS has one for each of its own.
int mast_ios_mincore(void *address, size_t size, char *to) {
    uint64_t at = (uint64_t)address, end = at + size;
    while (at < end) {
        uint64_t page = at & ~(HOST_PAGE - 1);
        char one = 0;
        if (mincore((void *)page, HOST_PAGE, &one)) return -1;
        for (; at < end && at < page + HOST_PAGE; at += 0x1000) *to++ = one;
    }
    return 0;
}

// Gives a page of the host's back, so that it is zeros when it is next used.
static int empty(uint64_t at) {
    if (mmap((void *)at, HOST_PAGE, PROT_NONE, MAP_PRIVATE | MAP_ANON | MAP_NORESERVE | MAP_FIXED, -1, 0) == MAP_FAILED) return -1;
    *use(at) = NONE;
    return 0;
}

void *mast_ios_mmap(void *address, size_t size, int protection, int flags, int file, off_t offset) {
    uint64_t start = (uint64_t)address, end = start + size;
    if (!(flags & MAP_FIXED) || !use(start)) {
        mast_ios_busy();
        void *p = mmap(address, size, protection, flags, mast_ios_real(file), offset);
        if (p != MAP_FAILED && !(flags & MAP_FIXED)) mast_ios_keep_map(p, size);
        mast_ios_free_to_stop();
        return p;
    }
    if (!use(end - 1)) { errno = ENOMEM; return MAP_FAILED; }
    if (!(flags & MAP_ANON)) {
        // A view of a file begins at a multiple of 64 KB, in memory and in the file, and shares no page with others.
        if ((start | (uint64_t)offset) & (HOST_PAGE - 1)) { errno = EINVAL; return MAP_FAILED; }
        void *p = mmap(address, size, protection, flags, mast_ios_real(file), offset);
        if (p != MAP_FAILED) for (uint64_t at = start; at < end; at += HOST_PAGE) *use(at) = FILE_BACKED;
        return p;
    }
    // The runtime takes pages back: whole ones of the host's go, and of one in part the guest's bytes become zeros.
    for (uint64_t at = start & ~(HOST_PAGE - 1); at < end; at += HOST_PAGE) {
        uint8_t u = *use(at);
        uint64_t from = at < start ? start : at, to = at + HOST_PAGE < end ? at + HOST_PAGE : end;
        if (u == NONE) continue;
        if (u == FILE_BACKED || to - from == HOST_PAGE) {
            if (empty(at)) return MAP_FAILED;
        } else memset((void *)from, 0, to - from);
    }
    return address;
}

int mast_ios_msync(void *address, size_t size, int flags) {
    uint64_t at = (uint64_t)address & ~(HOST_PAGE - 1);
    return msync((void *)at, (uint64_t)address + size - at, flags);
}

// A program has ended: the next one finds the places as this one did, with nothing in them.
static _Atomic uint64_t written, moved; // of the clocks, below
void mast_ios_empty_guest(void) {
    const int how = MAP_PRIVATE | MAP_ANON | MAP_NORESERVE | MAP_FIXED;
    if (block) mmap((void *)block, block_size, PROT_NONE, how, -1, 0);
    if (image) mmap((void *)image, IMAGE_SIZE, PROT_NONE, how, -1, 0);
    if (used) memset(used, NONE, (block_size + IMAGE_SIZE) / HOST_PAGE);
    if (places[SHARED]) memset((void *)places[SHARED], 0, HOST_PAGE);
    written = moved = 0;
}

// The interpreter is about to read the page of the clocks: how far it lies from where the program sees it. As in host/tape.c, the
// runtime fills it the first time that a program looks, and from then on only the times are written, for which nobody waits.
extern uint64_t mast_clock_page(uint64_t state, uint64_t page), mast_runtime_lock(void), mast_runtime_unlock(void);
extern void mast_write_clocks(uint64_t page);
uint64_t x86_host_clock_page(uint64_t state, uint64_t page) {
    uint64_t now = clock_gettime_nsec_np(CLOCK_UPTIME_RAW), last = atomic_load_explicit(&written, memory_order_acquire);
    uint64_t by = atomic_load_explicit(&moved, memory_order_relaxed);
    if (last) {
        // One writes, the others find what is there.
        if (now - last >= 500000 && atomic_compare_exchange_strong(&written, &last, now)) mast_write_clocks(page + by);
        return by;
    }
    mast_runtime_lock();
    by = mast_clock_page(state, page);
    atomic_store_explicit(&moved, by, memory_order_relaxed);
    atomic_store_explicit(&written, now, memory_order_release);
    mast_runtime_unlock();
    return by;
}

// The rest is in the place of cpu/host.s's functions of these names, see there. The table of plain pages can't lie where all behind
// it faults, as on the Mac: it is anywhere, and x86_host_ends says so.
void *x86_host_table(uint64_t size) { return mast_ios_mmap(0, size, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANON | MAP_NORESERVE, -1, 0); }
uint64_t x86_host_ends(void) { return 0; }
// Zeros in the place of what is there, which goes back to iOS where that is whole pages of the host's. The memory of translated
// code, see ios/jit.c, comes but once, so it stays as it is.
uint64_t x86_host_renew(uint64_t at, uint64_t size, uint64_t code) {
    uint64_t end = at + size, low = (at + HOST_PAGE - 1) & ~(HOST_PAGE - 1), high = end & ~(HOST_PAGE - 1);
    if (code) return 1;
    if (low >= high) { memset((void *)at, 0, size); return 1; }
    memset((void *)at, 0, low - at);
    memset((void *)high, 0, end - high);
    return mmap((void *)low, high - low, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANON | MAP_FIXED, -1, 0) != MAP_FAILED;
}
