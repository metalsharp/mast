// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only

// linux/windows/win.c: the first milestone of Windows programs on the Linux engine, see docs/windows-on-linux.md. It maps a
// Windows program's PE into the task's own Linux memory, as the ELF loader does for Linux programs, so LKD knows its maps
// and /proc/self/maps shows them beside glibc's. Its calls of Mast's API are answered by a handful of numbers here until
// the runtime's own dispatcher takes their place; everything else the program asks, such as Linux's exit, is LKD's.
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include "../linux.h"
#include "task.h"
#include "mm.h"
#include <lkd/syscall_nr.h>

int64_t lkd_dispatch(lkd_task *task, const lkd_sysreq *request);

// Mast's runtime, built by tools/quick.py or Rattle. In this first step only its own API wrappers are called, and only one
// that needs nothing of the Mac; the rest of its functions come with the host below, see docs/windows-on-linux.md.
extern uint64_t mast_k_base_MulDiv(uint64_t t, uint64_t a, uint64_t b, uint64_t c) __attribute__((weak_import));

// Where the runtime's records of the process and its scratch space are, in the thread record at runtime/src/state.rt's offsets.
static uint8_t process_space[0x4000] __attribute__((aligned(16)));
static uint8_t scratch_space[0x40000] __attribute__((aligned(16)));

#define PAGE 0x1000ull
#define DOWN(x) ((x) & ~(PAGE - 1))
#define UP(x) DOWN((x) + PAGE - 1)
static const uint64_t anon_fixed = 0x32;   // MAP_PRIVATE | MAP_ANON | MAP_FIXED
static const uint64_t anon_any = 0x22;     // MAP_PRIVATE | MAP_ANON

static int64_t call(struct thread *t, uint64_t number, uint64_t a, uint64_t b, uint64_t c, uint64_t d, uint64_t e, uint64_t f) {
    lkd_sysreq request = {number, {a, b, c, d, e, f}};
    return lkd_dispatch(t->task, &request);
}
static int failed(int64_t r) { return r < 0 && r > -4096; }

static uint16_t u16(const uint8_t *p) { uint16_t v; memcpy(&v, p, 2); return v; }
static uint32_t u32(const uint8_t *p) { uint32_t v; memcpy(&v, p, 4); return v; }
static uint64_t u64(const uint8_t *p) { uint64_t v; memcpy(&v, p, 8); return v; }

// Reads from a file by way of a page of the task's, as linux/load.c does.
static int read_at(struct thread *t, int64_t file, uint64_t page, void *to, uint64_t size, uint64_t from) {
    for (uint64_t done = 0; done < size;) {
        uint64_t part = size - done < PAGE ? size - done : PAGE;
        int64_t n = call(t, LKD_NR_pread64, (uint64_t)file, page, part, from + done, 0, 0);
        if (n <= 0) return n < 0 ? (int)n : -LX_ENOEXEC;
        if (lkd_user_read(page, (char *)to + done, (size_t)n)) return -LX_EFAULT;
        done += (uint64_t)n;
    }
    return 0;
}

struct pe_header {
    uint64_t base, entry, image_size;
    uint16_t count, opt_size;
    uint8_t opt[256], sections[64 * 40];
};

static int read_pe(struct thread *t, int64_t file, uint64_t page, struct pe_header *h) {
    uint8_t first[0x40];
    int r = read_at(t, file, page, first, sizeof first, 0);
    if (r) return r;
    if (memcmp(first, "MZ", 2)) return -LX_ENOEXEC;
    uint64_t pe = u32(first + 0x3c);
    uint8_t coff[24];
    if ((r = read_at(t, file, page, coff, sizeof coff, pe))) return r;
    if (memcmp(coff, "PE\0\0", 4) || u16(coff + 4) != 0x8664) return -LX_ENOEXEC;    // x86-64 only
    h->count = u16(coff + 6);
    h->opt_size = u16(coff + 20);
    if (!h->count || h->count > 64 || h->opt_size > sizeof h->opt || h->opt_size < 0x70) return -LX_ENOEXEC;
    if ((r = read_at(t, file, page, h->opt, h->opt_size, pe + 24))) return r;
    if (u16(h->opt) != 0x20b) return -LX_ENOEXEC;                                 // PE32+
    h->entry = u32(h->opt + 16);
    h->base = u64(h->opt + 24);
    h->image_size = u32(h->opt + 56);
    if ((h->base & (PAGE - 1)) || !h->image_size || h->image_size > 0x40000000u || h->entry >= h->image_size) return -LX_ENOEXEC;
    return read_at(t, file, page, h->sections, (uint64_t)h->count * 40, pe + 24 + h->opt_size);
}

// Maps a Windows program's PE into the task's memory and puts the thread at its entry point. 0, or -errno.
int win_load(struct thread *t, uint64_t path_at) {
    char path[4096];
    size_t n = 0;
    for (; n + 1 < sizeof path; n++) {
        if (lkd_user_read(path_at + n, path + n, 1)) return -LX_EFAULT;
        if (!path[n]) break;
    }
    path[n] = 0;
    int64_t page = call(t, LKD_NR_mmap, 0, PAGE, LX_PROT_READ | LX_PROT_WRITE, anon_any, ~0ull, 0);
    if (failed(page)) return (int)page;
    int64_t file = call(t, LKD_NR_openat, (uint64_t)-100, path_at, 0, 0, 0, 0);
    int r = failed(file) ? (int)file : 0;
    struct pe_header h;
    if (!r) r = read_pe(t, file, (uint64_t)page, &h);
    if (!r) {
        // All of the program's place at once, so nothing else comes between its sections.
        int64_t place = call(t, LKD_NR_mmap, h.base, UP(h.image_size), 0, anon_fixed, ~0ull, 0);
        if (failed(place) || (uint64_t)place != h.base) r = failed(place) ? (int)place : -LX_ENOMEM;
    }
    for (int i = 0; !r && i < h.count; i++) {
        const uint8_t *s = h.sections + i * 40;
        uint64_t vsize = u32(s + 8), va = u32(s + 12), raw = u32(s + 16), raw_at = u32(s + 20), flags = u32(s + 36);
        if (!vsize) vsize = raw;
        if (raw > vsize) vsize = raw;       // the file's alignment may run past the section's own size
        if (!vsize) continue;
        if (va + vsize > h.image_size) { r = -LX_ENOEXEC; break; }
        uint64_t at = h.base + va, from = DOWN(at), size = UP(at + vsize) - from;
        int64_t m = call(t, LKD_NR_mmap, from, size, LX_PROT_READ | LX_PROT_WRITE, anon_fixed, ~0ull, 0);
        if (failed(m) || (uint64_t)m != from) { r = failed(m) ? (int)m : -LX_ENOMEM; break; }
        if (raw) {
            int64_t got = call(t, LKD_NR_pread64, (uint64_t)file, at, raw, raw_at, 0, 0);
            if (failed(got) || (uint64_t)got != raw) { r = failed(got) ? (int)got : -LX_ENOEXEC; break; }
        }
        // On x86 what may be written or run may be read too.
        uint64_t rights = ((flags & 0x20000000 ? 1 : 0) | (flags & 0x80000000 ? 2 : 0) | (flags & 0x40000000 ? 4 : 0)) & 7;
        if (rights && rights != (LX_PROT_READ | LX_PROT_WRITE)) call(t, LKD_NR_mprotect, from, size, rights, 0, 0, 0);
    }
    int64_t stack = 0;
    if (!r) {
        stack = call(t, LKD_NR_mmap, 0, 0x100000, LX_PROT_READ | LX_PROT_WRITE, anon_any, ~0ull, 0);
        if (failed(stack)) r = (int)stack;
    }
    call(t, LKD_NR_munmap, (uint64_t)page, PAGE, 0, 0, 0, 0);
    if (file >= 0) call(t, LKD_NR_close, (uint64_t)file, 0, 0, 0, 0, 0);
    if (r) return r;
    registers_reset(t);
    // The runtime's fields of the thread record: the thread's own 0x2000 bytes are its record, as on mast-host.
    WORD(t, 0x300) = (uint64_t)(uintptr_t)process_space;                          // THREAD_PROCESS
    WORD(t, 0x350) = (uint64_t)(uintptr_t)(scratch_space + sizeof scratch_space);  // THREAD_SCRATCH
    uint64_t top = (uint64_t)stack + 0x100000 - 0x100;
    t->cpu[RSP] = top & ~0xFull;
    WORD(t, CPU_RIP) = h.base + h.entry;
    return 0;
}

// The handful of API numbers of the first milestone's program: 1 prints a line, 2 prints the task's Linux maps as LKD sees them.
static int64_t write_text(const char *at, size_t n) {
    const char *p = at;
    while (n) {
        ssize_t w = write(1, p, n);
        if (w <= 0) return -1;
        p += w, n -= (size_t)w;
    }
    return 0;
}

static int map_dump(struct thread *t) {
    int64_t page = call(t, LKD_NR_mmap, 0, PAGE, LX_PROT_READ | LX_PROT_WRITE, anon_any, ~0ull, 0);
    if (failed(page)) return -1;
    static const char path[] = "/proc/self/maps";
    lkd_user_write((uint64_t)page, path, sizeof path);
    int64_t file = call(t, LKD_NR_openat, (uint64_t)-100, (uint64_t)page, 0, 0, 0, 0);
    if (!failed(file)) {
        char chunk[1024];
        for (;;) {
            int64_t n = call(t, LKD_NR_read, (uint64_t)file, (uint64_t)page + 0x100, sizeof chunk, 0, 0, 0);
            if (n <= 0) break;
            if (!lkd_user_read((uint64_t)page + 0x100, chunk, (size_t)n)) write_text(chunk, (size_t)n);
        }
        call(t, LKD_NR_close, (uint64_t)file, 0, 0, 0, 0, 0);
    }
    call(t, LKD_NR_munmap, (uint64_t)page, PAGE, 0, 0, 0, 0);
    return 0;
}

// Answers one call of Mast's API from the task's registers. 1 if it was one, 0 if not.
int win_call(struct thread *t) {
    uint64_t *r = t->cpu;
    // The runtime's own API wrapper, by the number that build/thunks.s gives MulDiv: 0x80000000 | 985. As Mast's stubs
    // do, the program puts the first argument in R10 (the syscall instruction itself overwrites RCX), then RDX and R8, and
    // the thread record is the thread's own first 0x2000 bytes.
    if (r[RAX] == 0x800003D9u && mast_k_base_MulDiv) {
        r[RAX] = mast_k_base_MulDiv((uint64_t)(uintptr_t)t, r[10], r[RDX], r[8]);
        return 1;
    }
    switch (r[RAX] & 0x7FFFFFFF) {
    case 1: {
        static const char line[] = "hello from a Windows program under Mast's Linux engine\n";
        write_text(line, sizeof line - 1);
        r[RAX] = 1;
        return 1;
    }
    case 2:
        r[RAX] = (uint64_t)(int64_t)map_dump(t);
        return 1;
    }
    return 0;
}
