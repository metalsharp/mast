// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only

// linux/windows/half.c: libmast-linux.dylib, the Linux half of a Windows program's process, see docs/windows-on-linux.md. mast-host
// loads it before the program, see host/linux-half.c. It is the Linux engine of this folder on threads of its own, with the
// translator that the process has already: the table of plain pages is at one place, so there can't be two.
#include <dlfcn.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include "../linux.h"
#include "half.h"

const struct linux_half *linux_half(char **arguments, void (*collect)(void));

// Starts a Linux process here with the Linux system in the folder `root`, and comes back when that system's loader has loaded
// its C library. What goes wrong is said, and ends the process.
__attribute__((visibility("default"))) const struct linux_half *mast_linux_half(const char *root, void (*collect)(void)) {
    static char lib[PATH_MAX + 64], share[PATH_MAX + 96], folder[PATH_MAX];
    Dl_info own;
    if (!dladdr((void *)mast_linux_half, &own) || !realpath(own.dli_fname, folder)) linux_end(126, "the Linux half doesn't know where it is");
    for (int i = 0; i < 2; i++) { char *slash = strrchr(folder, '/'); if (slash) *slash = 0; }     // Libraries/libmast-linux.dylib
    snprintf(lib, sizeof lib, "%s/Helpers/mast-linux.app/Contents/Resources/lib", folder);
    if (access(lib, R_OK)) linux_end(126, "the Linux engine's libraries aren't at %s", lib);
    snprintf(share, sizeof share, "/run/mast/lib=%s", lib);
    setenv("MAST_LINUX_NO_DESKTOP", "1", 1);
    static char *arguments[16];
    int n = 0;
    arguments[n++] = "mast-linux";
    arguments[n++] = "--root"; arguments[n++] = (char *)root;
    arguments[n++] = "--share"; arguments[n++] = share;
    arguments[n++] = "--folder"; arguments[n++] = "/";
    // For tests: the starter shows what is in its process.
    if (getenv("MAST_LINUX_HALF_TELLS")) { arguments[n++] = "--set"; arguments[n++] = "MAST_LINUX_HALF_TELLS=1"; }
    arguments[n++] = "/run/mast/lib/wine/bin/wine64-preloader";
    return linux_half(arguments, collect);
}
