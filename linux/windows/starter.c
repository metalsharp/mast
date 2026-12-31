// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only

// linux/windows/starter.c: the program of the Linux half of a Windows program's process, see half.c. The Linux system's own loader
// starts it, so its C library is there and mapped as in any Linux program. Then it makes a thread for each one of the Windows half,
// so that the C library knows them too. Its calls are none that Linux has, see `half_call` in linux/main.c.
#include <fcntl.h>
#include <pthread.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/mman.h>
#include <sys/syscall.h>
#include <unistd.h>

// An image of the Windows half, mapped from its file where it is, as a Wine process maps each with the C library's mmap: whoever watches
// mmap sees it so. The thread that loads it calls this, which is a thread of the Windows half's, with its TEB, as in Wine's process. The
// image is in its place already, so the mapping is one that LKD has (lkd_mm_shown_file), and nothing of it changes.
__attribute__((ms_abi, used)) static long map_image(const char *path, unsigned long base) {
    int fd = open(path, O_RDONLY | O_CLOEXEC);
    if (fd < 0) return -1;
    void *at = mmap((void *)base, 0x1000, PROT_READ, MAP_PRIVATE | MAP_FIXED_NOREPLACE, fd, 0);
    close(fd);
    return at == (void *)base ? 0 : -1;
}

static void *lent(void *unused) {
    (void)unused;
    syscall(0x4D200001L);
    return NULL;
}

int main(void) {
    if (getenv("MAST_LINUX_HALF_TELLS")) {
        char line[512];
        FILE *maps = fopen("/proc/self/maps", "r");
        while (maps && fgets(line, sizeof line, maps)) fputs(line, stdout);
        if (maps) fclose(maps);
        fflush(stdout);
    }
    // No signals: a thread of the Windows half has no place for their frames.
    sigset_t all;
    sigfillset(&all);
    pthread_sigmask(SIG_SETMASK, &all, NULL);
    pthread_attr_t how;
    pthread_attr_init(&how);
    pthread_attr_setdetachstate(&how, PTHREAD_CREATE_DETACHED);
    pthread_attr_setstacksize(&how, 0x20000);
    syscall(0x4D200003L, (long)map_image);
    while (syscall(0x4D200000L) == 0) {
        pthread_t id;
        if (pthread_create(&id, &how, lent, NULL)) syscall(0x4D200002L);
    }
    fputs("mast-win-starter: only Mast starts this, for a Windows program\n", stderr);
    return 126;
}
