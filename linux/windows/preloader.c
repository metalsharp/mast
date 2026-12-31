// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only

// linux/windows/preloader.c: the program a Windows program's Linux half starts with, named as Wine's loader is
// (/run/mast/lib/wine/bin/wine64-preloader). It maps the program beside it ("wine64", the starter) and its ELF interpreter,
// points the auxv at them, tells a tracer the process's name with prctl(PR_SET_NAME), and jumps to the interpreter's entry.
//
// The order is what Easy Anti-Cheat's Linux module watches for: its tracer follows the traced process's system calls until
// prctl(PR_SET_NAME), reads /proc/<pid>/maps, finds the ELF of the program beside the preloader there, and pokes an INT3
// into that ELF's entry. The interpreter reaches that entry next, the INT3 traps, and the module injects its client into
// the process. Wine's wine64-preloader and wine64 have the same shape.
#include <elf.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/prctl.h>
#include <unistd.h>

extern char **environ;
extern char saved_stack[];                              // the stack pointer the kernel gave the preloader, see preloader.S
extern void jump_with_stack(void *entry, void *stack);  // restores that stack pointer and jumps

struct image {
    unsigned char *base;   // the address the ELF is loaded at (its lowest page)
    Elf64_Ehdr eh;
    uint64_t phdr;         // the address of its program headers, once loaded
    uint64_t entry;        // the address of its entry, once loaded
};

static void die(const char *why) {
    dprintf(2, "mast-win-preloader: %s\n", why);
    _exit(127);
}

// Loads the ELF at `path` as a Linux program: every PT_LOAD at its place, with the protections it names. `at` 0 lets the
// system pick the address (a PIE). Its interpreter's path, when it has one, goes to `interp`.
static void load(const char *path, uint64_t at, struct image *out, char *interp, size_t interp_size) {
    memset(out, 0, sizeof *out);
    if (interp && interp_size) interp[0] = 0;
    int fd = open(path, O_RDONLY | O_CLOEXEC);
    if (fd < 0) die(path);
    if (pread(fd, &out->eh, sizeof out->eh, 0) != (ssize_t)sizeof out->eh) die(path);
    if (memcmp(out->eh.e_ident, ELFMAG, 4) || out->eh.e_ident[EI_CLASS] != ELFCLASS64 || out->eh.e_phnum > 64 || out->eh.e_phentsize != sizeof(Elf64_Phdr))
        die(path);
    Elf64_Phdr ph[64];
    if (pread(fd, ph, out->eh.e_phnum * sizeof *ph, out->eh.e_phoff) != (ssize_t)(out->eh.e_phnum * sizeof *ph)) die(path);
    uint64_t lo = ~0ull, hi = 0;
    for (int i = 0; i < out->eh.e_phnum; i++) {
        if (ph[i].p_type == PT_LOAD) {
            uint64_t a = ph[i].p_vaddr & ~0xfffull, b = (ph[i].p_vaddr + ph[i].p_memsz + 0xfff) & ~0xfffull;
            if (a < lo) lo = a;
            if (b > hi) hi = b;
        } else if (ph[i].p_type == PT_INTERP && interp && interp_size) {
            size_t n = ph[i].p_filesz < interp_size ? ph[i].p_filesz : interp_size - 1;
            if (pread(fd, interp, n, ph[i].p_offset) != (ssize_t)n) die(path);
            interp[n] = 0;
        }
    }
    if (hi <= lo) die(path);
    size_t span = hi - lo;
    void *res = mmap(at ? (void *)at : NULL, span, PROT_NONE, MAP_PRIVATE | MAP_ANONYMOUS | (at ? MAP_FIXED : 0), -1, 0);
    if (res == MAP_FAILED) die("no room for a program");
    unsigned char *base = (unsigned char *)res - lo;   // the lowest PT_LOAD is the ELF's start: at 0 for a PIE
    out->base = base;
    for (int i = 0; i < out->eh.e_phnum; i++) {
        if (ph[i].p_type != PT_LOAD) continue;
        uint64_t off = ph[i].p_offset & ~0xfffull, va = ph[i].p_vaddr & ~0xfffull;
        uint64_t filesz = ph[i].p_offset - off + ph[i].p_filesz;
        uint64_t mapsz = (ph[i].p_offset - off + ph[i].p_memsz + 0xfff) & ~0xfffull;
        // The pages that have something of the file come from it; the rest, past its end as well, are zeros.
        uint64_t filemap = (filesz + 0xfff) & ~0xfffull;
        if (filemap > mapsz) filemap = mapsz;
        if (ph[i].p_filesz && mmap(base + va, filemap, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_FIXED, fd, (off_t)off) == MAP_FAILED)
            die("a program's part won't map");
        if (!ph[i].p_filesz) filemap = 0;
        if (filemap < mapsz && mmap(base + va + filemap, mapsz - filemap, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_FIXED | MAP_ANONYMOUS, -1, 0) == MAP_FAILED)
            die("a program's part won't map");
        if (ph[i].p_filesz && filesz < filemap) memset(base + va + filesz, 0, filemap - filesz);
        int prot = (ph[i].p_flags & PF_R ? PROT_READ : 0) | (ph[i].p_flags & PF_W ? PROT_WRITE : 0) | (ph[i].p_flags & PF_X ? PROT_EXEC : 0);
        mprotect(base + va, mapsz, prot);
    }
    out->phdr = 0;
    for (int i = 0; i < out->eh.e_phnum; i++) if (ph[i].p_type == PT_PHDR) out->phdr = (uint64_t)(base + ph[i].p_vaddr);
    if (!out->phdr) out->phdr = (uint64_t)(base + out->eh.e_phoff);   // a PIE keeps its headers in its first part
    out->entry = (uint64_t)(base + out->eh.e_entry);
    close(fd);
}

// The program beside the preloader: "wine64" in its folder, as Wine's loader has it.
static void beside(char *out, size_t size, const char *argv0) {
    char self[512];
    ssize_t n = readlink("/proc/self/exe", self, sizeof self - 1);
    const char *path = argv0 && *argv0 ? argv0 : "/run/mast/lib/wine/bin/wine64-preloader";
    if (n > 0) { self[n] = 0; path = self; }
    char *slash = strrchr(path, '/');
    size_t dir = slash ? (size_t)(slash - path + 1) : 0;
    if (dir + 6 > size) die("the preloader's folder name is too long");
    memcpy(out, path, dir);
    memcpy(out + dir, "wine64", 7);
}

int main(int argc, char **argv) {
    char program[512], interp[512];
    beside(program, sizeof program, argc > 0 ? argv[0] : NULL);
    struct image main_image, loader;
    load(program, 0, &main_image, interp, sizeof interp);
    if (!interp[0]) die("the program beside the preloader has no interpreter");
    load(interp, 0, &loader, NULL, 0);

    // The auxv on the stack the kernel gave: it names the program and the interpreter that the loader will start.
    char **p = environ;
    while (*p) p++;
    p++;
    for (Elf64_auxv_t *a = (Elf64_auxv_t *)p; a->a_type != AT_NULL; a++) {
        switch (a->a_type) {
        case AT_PHDR: a->a_un.a_val = main_image.phdr; break;
        case AT_PHENT: a->a_un.a_val = main_image.eh.e_phentsize; break;
        case AT_PHNUM: a->a_un.a_val = main_image.eh.e_phnum; break;
        case AT_BASE: a->a_un.a_val = (uint64_t)loader.base; break;
        case AT_ENTRY: a->a_un.a_val = main_image.entry; break;
        }
    }

    // As Wine's preloader does: the process is named after the program it starts (argv[1]'s name when it has one).
    const char *name = "wine64";
    if (argc > 1 && argv[1]) {
        const char *slash = strrchr(argv[1], '/');
        if (slash && slash[1]) name = slash + 1;
    }
    prctl(PR_SET_NAME, name, 0, 0, 0);
    jump_with_stack((void *)loader.entry, (void *)*(uint64_t *)saved_stack);   // the value, not the variable's address
    return 127;
}
