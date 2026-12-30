// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// A Linux program that is to be a Windows program's first half, for the first milestone: mast-linux starts it as it starts
// any Linux program, so the Linux system's ld.so and glibc are loaded and mapped for real, as Easy Anti-Cheat's Linux
// probe expects. One call of mast-linux's own then maps the Windows program into the same process and memory and the
// thread goes on at its entry point.
#include <errno.h>
#include <stdio.h>
#include <string.h>
#include <sys/syscall.h>
#include <unistd.h>

#define MAST_WIN_BEGIN 0x4D200000L

int main(int argc, char **argv) {
    if (argc < 2) return 64;
    long r = syscall(MAST_WIN_BEGIN, argv[1]);
    if (r < 0) {
        fprintf(stderr, "mast-win-starter: the Windows program didn't start (%s)\n", strerror(errno));
        return 126;
    }
    return (int)r;
}
