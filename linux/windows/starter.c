// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only

// linux/windows/starter.c: the program of the Linux half of a Windows program's process, see half.c. The Linux system's own loader
// starts it, so its C library is there and mapped as in any Linux program. It says so with a call that no Linux has, which
// doesn't come back.
#include <stdio.h>
#include <stdlib.h>
#include <sys/syscall.h>
#include <unistd.h>

int main(void) {
    if (getenv("MAST_LINUX_HALF_TELLS")) {
        char line[512];
        FILE *maps = fopen("/proc/self/maps", "r");
        while (maps && fgets(line, sizeof line, maps)) fputs(line, stdout);
        if (maps) fclose(maps);
        fflush(stdout);
    }
    syscall(0x4D200000L);
    fputs("mast-win-starter: only Mast starts this, for a Windows program\n", stderr);
    return 126;
}
