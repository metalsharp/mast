// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only

// A program that can't move, at the usual 4 MB: its own memory, the heap behind it, MAP_32BIT, and that the Mac's part of the addresses
// neither goes to the program nor goes away when the program unmaps all around it.
#include <errno.h>
#include <pthread.h>
#include <stdint.h>
#include <stdio.h>
#include <sys/mman.h>
#include <sys/syscall.h>
#include <unistd.h>

static int bad, data = 5;
static void check(const char *what, int good) { if (!good) bad++; printf("%s %s\n", good ? "ok  " : "FAIL", what); }
static void *add(void *p) { return (char *)p + 1; }
#define MAP(at, size, flags) mmap((void *)(at), size, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS | (flags), -1, 0)
int main(void) {
    check("the program is where it was linked", (uintptr_t)main >> 24 == 0 && (uintptr_t)&data >> 24 == 0);
    char *end = (char *)syscall(SYS_brk, 0);
    check("the heap grows behind it", (uintptr_t)end >> 32 == 0 && (char *)syscall(SYS_brk, end + (1 << 20)) == end + (1 << 20) && (end[4096] = 1));
    volatile int *low = MAP(0, 4096, MAP_32BIT);
    check("MAP_32BIT is below 2 GB", (uintptr_t)low >> 31 == 0 && (*low = 7) == 7);
    check("a pointer of 32 bits reaches it", *(volatile int *)(uintptr_t)(uint32_t)(uintptr_t)low == 7);
    check("anything else isn't", (uintptr_t)MAP(0, 4096, 0) >> 32 != 0);
    check("the first 64 KB stay empty", MAP(0x1000, 4096, MAP_FIXED) == MAP_FAILED && errno == EPERM);
    check("the Mac's part isn't given out", MAP(0x180000000, 4096, MAP_FIXED) == MAP_FAILED && errno == ENOMEM);
    pthread_t t;
    void *said;
    check("threads", !pthread_create(&t, 0, add, &data) && !pthread_join(t, &said) && said == (char *)&data + 1);
    check("all from 1 to 32 GB can be unmapped", !munmap((void *)0x40000000, 0x7C0000000) && data == 5 && MAP(0, 4096, MAP_32BIT) != MAP_FAILED);
    return bad != 0;
}
