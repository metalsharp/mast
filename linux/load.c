// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only

// Puts an ELF program and its ld.so into memory, and the arguments on its stack, as the System V ABI for x86-64 says it.
// It maps with the program's own system calls, so LKD knows the maps as it would if Linux had made them.
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <fcntl.h>
#include <libkern/OSByteOrder.h>
#include "linux.h"
#include <lkd/syscall_nr.h>
#include "task.h"
#include "mm.h"

int64_t lkd_dispatch(lkd_task *task, const lkd_sysreq *request);

#define PAGE 0x1000ull
#define DOWN(x) ((x) & ~(PAGE - 1))
#define UP(x) DOWN((x) + PAGE - 1)
// Where Linux puts a program that can move: two thirds up its 47 bits.
#define MOVING_BASE 0x555555554000ull
#define STACK_SIZE 0x800000ull
#define MAP_STACK_OWN 0x20022 // private, anonymous, a stack

struct header {
    uint8_t ident[16];
    uint16_t type, machine;
    uint32_t version;
    uint64_t entry, segments, sections;
    uint32_t flags;
    uint16_t size, segment_size, segment_count, section_size, section_count, names;
};
struct segment {
    uint32_t type, flags;
    uint64_t offset, at, physical, in_file, in_memory, align;
};
enum { LOAD = 1, INTERPRETER = 3, SEGMENTS = 6, STACK = 0x6474E551 };
enum { MOST_SEGMENTS = 128 };

struct image {
    uint64_t moved, entry, segments, count, low, high;
    uint64_t code, code_end, data, data_end;
    int runs_stack;
    char interpreter[1024];
};

static int64_t call(struct thread *t, uint64_t number, uint64_t a, uint64_t b, uint64_t c, uint64_t d, uint64_t e, uint64_t f) {
    lkd_sysreq request = {number, {a, b, c, d, e, f}};
    return lkd_dispatch(t->task, &request);
}
static int failed(int64_t r) { return r < 0 && r > -4096; }

// Reads the file by way of a page of the program's.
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

static int map(struct thread *t, const char *path, uint64_t page, uint64_t base, struct image *out) {
    if (strlen(path) >= PAGE) return -LX_ENAMETOOLONG;
    if (lkd_user_write(page, path, strlen(path) + 1)) return -LX_EFAULT;
    int64_t file = call(t, LKD_NR_openat, (uint64_t)-100, page, 0, 0, 0, 0);
    if (file < 0) return (int)file;
    struct header h;
    struct segment s[MOST_SEGMENTS];
    int r = read_at(t, file, page, &h, sizeof h, 0);
    if (!r && (memcmp(h.ident, "\177ELF\2\1", 6) || h.machine != 62 || (h.type != 2 && h.type != 3) || h.segment_size != sizeof *s ||
               !h.segment_count || h.segment_count > MOST_SEGMENTS)) r = -LX_ENOEXEC;
    if (!r) r = read_at(t, file, page, s, h.segment_count * sizeof *s, h.segments);
    if (r) goto out;

    uint64_t low = ~0ull, high = 0;
    memset(out, 0, sizeof *out);
    for (int i = 0; i < h.segment_count; i++) {
        if (s[i].type == LOAD) {
            if (s[i].at + s[i].in_memory < s[i].at || s[i].in_file > s[i].in_memory) { r = -LX_ENOEXEC; goto out; }
            if (DOWN(s[i].at) < low) low = DOWN(s[i].at);
            if (UP(s[i].at + s[i].in_memory) > high) high = UP(s[i].at + s[i].in_memory);
        }
        if (s[i].type == INTERPRETER) {
            if (!s[i].in_file || s[i].in_file > sizeof out->interpreter) { r = -LX_ENOEXEC; goto out; }
            if ((r = read_at(t, file, page, out->interpreter, s[i].in_file, s[i].offset))) goto out;
            out->interpreter[s[i].in_file - 1] = 0;
        }
        if (s[i].type == STACK) out->runs_stack = s[i].flags & 1;
    }
    if (low >= high) { r = -LX_ENOEXEC; goto out; }
    // All of its place first, so that nothing else comes between the segments.
    int moves = h.type == 3;
    int64_t place = call(t, LKD_NR_mmap, moves ? base : low, high - low, 0, moves ? 0x22 : 0x100022, ~0ull, 0);
    if (failed(place) || (!moves && (uint64_t)place != low)) {
        if (!moves) fprintf(stderr, "mast: %s has to be at 0x%llx, which isn't free here: a program that can't move\n", path, low);
        r = failed(place) ? (int)place : -LX_ENOMEM;
        goto out;
    }
    uint64_t moved = moves ? (uint64_t)place - low : 0;
    out->code = ~0ull;
    for (int i = 0; i < h.segment_count; i++) {
        struct segment *g = &s[i];
        if (g->type != LOAD) continue;
        uint64_t rights = (g->flags & 4 ? LX_PROT_READ : 0) | (g->flags & 2 ? LX_PROT_WRITE : 0) | (g->flags & 1 ? LX_PROT_EXEC : 0);
        uint64_t start = g->at + moved, file_end = start + g->in_file, end = start + g->in_memory, from = DOWN(start);
        if (g->in_file) {
            // The bytes after the file's end in its last page are 0 and not the file's.
            int clears = end > file_end && UP(file_end) != file_end;
            int64_t m = call(t, LKD_NR_mmap, from, UP(file_end) - from, clears ? rights | LX_PROT_WRITE : rights, 0x12, (uint64_t)file, DOWN(g->offset));
            if (failed(m)) { r = (int)m; goto out; }
            if (clears && lkd_user_zero(file_end, UP(file_end) - file_end)) { r = -LX_EFAULT; goto out; }
            if (clears && !(rights & LX_PROT_WRITE)) call(t, LKD_NR_mprotect, from, UP(file_end) - from, rights, 0, 0, 0);
            from = UP(file_end);
        }
        if (UP(end) > from) {
            int64_t m = call(t, LKD_NR_mmap, from, UP(end) - from, rights, 0x32, ~0ull, 0);
            if (failed(m)) { r = (int)m; goto out; }
        }
        if (start < out->code) out->code = start;
        if (g->flags & 1 && file_end > out->code_end) out->code_end = file_end;
        if (start > out->data) out->data = start;
        if (file_end > out->data_end) out->data_end = file_end;
        if (h.segments >= g->offset && h.segments < g->offset + g->in_file) out->segments = start + h.segments - g->offset;
    }
    for (int i = 0; i < h.segment_count; i++) if (s[i].type == SEGMENTS) out->segments = s[i].at + moved;
    out->moved = moved;
    out->entry = h.entry + moved;
    out->count = h.segment_count;
    out->low = low + moved;
    out->high = high + moved;
out:
    call(t, LKD_NR_close, (uint64_t)file, 0, 0, 0, 0, 0);
    return r;
}

// The texts of a list one after another, up to `end`, and where each is. It gives where the first is.
static uint64_t texts(char **list, int count, uint64_t end, uint64_t *where) {
    uint64_t size = 0;
    for (int i = 0; i < count; i++) size += strlen(list[i]) + 1;
    uint64_t at = end - size, first = at;
    for (int i = 0; i < count; i++) {
        uint64_t n = strlen(list[i]) + 1;
        lkd_user_write(at, list[i], n);
        where[i] = at;
        at += n;
    }
    return first;
}

int load_program(struct thread *t, const char *path, const char *as, char **arguments, char **environment) {
    int64_t page = call(t, LKD_NR_mmap, 0, PAGE, 3, 0x22, ~0ull, 0);
    if (failed(page)) return (int)page;
    struct image program, loader = {0};
    int r = map(t, path, (uint64_t)page, MOVING_BASE, &program);
    if (!r && program.interpreter[0]) {
        r = map(t, program.interpreter, (uint64_t)page, 0, &loader);
        if (r) fprintf(stderr, r == -LX_ENOENT ? "mast: %s needs %s of a Linux system: --root names the folder that has one\n" : "mast: %s needs %s, which can't be loaded (%d)\n", path, program.interpreter, r);
    }
    call(t, LKD_NR_munmap, (uint64_t)page, PAGE, 0, 0, 0, 0);
    if (r) return r;
    lkd_mm_set_brk_start(t->task->mm, program.high);

    int64_t stack = call(t, LKD_NR_mmap, STACK_TOP - STACK_SIZE, STACK_SIZE, program.runs_stack ? 7 : 3, 0x10 | MAP_STACK_OWN, ~0ull, 0);
    if (failed(stack)) return (int)stack;

    // From the top: a word of 0, the program's path, the environment, the arguments, and what the list of the kernel's own points to.
    int argc = 0, envc = 0;
    while (arguments[argc]) argc++;
    while (environment && environment[envc]) envc++;
    uint64_t *where = calloc((size_t)(argc + envc + 1), 8);
    if (!where) return -LX_ENOMEM;
    uint64_t at = STACK_TOP - 8;
    at -= strlen(as) + 1;
    uint64_t name = at;
    lkd_user_write(name, as, strlen(as) + 1);
    uint64_t env_end = at, env = at = texts(environment, envc, at, where + argc);
    uint64_t arg_end = at, arg = at = texts(arguments, argc, at, where);
    uint8_t random[16];
    arc4random_buf(random, sizeof random);
    at -= 7;
    uint64_t platform = at;
    lkd_user_write(platform, "x86_64", 7);
    at = (at - sizeof random) & ~15ull;
    uint64_t random_at = at;
    lkd_user_write(random_at, random, sizeof random);

    uint32_t features[4];
    pages_cpuid(1, 0, features);
    uint64_t uid = t->task->proc->cred.uid, gid = t->task->proc->cred.gid;
    uint64_t own[] = {
        3 /* PHDR */, program.segments, 4 /* PHENT */, sizeof(struct segment), 5 /* PHNUM */, program.count, 6 /* PAGESZ */, PAGE,
        7 /* BASE */, loader.low, 8 /* FLAGS */, 0, 9 /* ENTRY */, program.entry, 11 /* UID */, uid, 12 /* EUID */, uid, 13 /* GID */, gid,
        14 /* EGID */, gid, 15 /* PLATFORM */, platform, 16 /* HWCAP */, features[3], 17 /* CLKTCK */, 100, 23 /* SECURE */, 0,
        25 /* RANDOM */, random_at, 26 /* HWCAP2 */, 0, 31 /* EXECFN */, name, 51 /* MINSIGSTKSZ */, 3632, 0, 0,
    };
    size_t words = 1 + (size_t)argc + 1 + (size_t)envc + 1 + sizeof own / 8;
    at = (at - words * 8) & ~15ull;
    uint64_t *block = calloc(words, 8), *w = block;
    if (!block) { free(where); return -LX_ENOMEM; }
    *w++ = (uint64_t)argc;
    memcpy(w, where, (size_t)argc * 8), w += argc + 1;
    memcpy(w, where + argc, (size_t)envc * 8), w += envc + 1;
    memcpy(w, own, sizeof own);
    r = lkd_user_write(at, block, words * 8);
    free(block);
    free(where);
    if (r) return r;

    struct lkd_proc_layout layout = {
        .start_code = program.code, .end_code = program.code_end, .start_data = program.data, .end_data = program.data_end,
        .start_brk = program.high, .start_stack = at, .arg_start = arg, .arg_end = arg_end, .env_start = env, .env_end = env_end,
        .entry = program.entry, .auxv = (uint8_t *)own, .auxv_len = sizeof own,
    };
    lkd_proc_set_layout(t->task, &layout);
    lkd_mm_set_stack_start(t->task->mm, at);
    registers_reset(t);
    t->cpu[RSP] = at;
    WORD(t, CPU_RIP) = loader.entry ? loader.entry : program.entry;
    return 0;
}
