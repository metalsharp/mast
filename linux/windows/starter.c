// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only

// linux/windows/starter.c: the program of the Linux half of a Windows program's process, see half.c. The Linux system's own loader
// starts it, so its C library is there and mapped as in any Linux program. Then it makes a thread for each one of the Windows half,
// so that the C library knows them too. Its calls are none that Linux has, see `half_call` in linux/main.c.
#include <pthread.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/syscall.h>
#include <unistd.h>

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
    while (syscall(0x4D200000L) == 0) {
        pthread_t id;
        if (pthread_create(&id, &how, lent, NULL)) syscall(0x4D200002L);
    }
    fputs("mast-win-starter: only Mast starts this, for a Windows program\n", stderr);
    return 126;
}
