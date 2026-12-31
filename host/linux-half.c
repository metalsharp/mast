// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only

// host/linux-half.c: `mast run -linux` with a Windows program. mast-host runs it as always, and has a Linux process beside it at
// addresses that Windows programs don't have, see linux/windows/half.c. MAST_LINUX_HALF names the folder with the Linux system. The
// processes that the program starts have the variable too, and so a Linux half each.
#include <dlfcn.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

// Before the runtime takes the program's memory.
void mast_linux_half_start(void) {
    const char *root = getenv("MAST_LINUX_HALF");
    if (!root || *root != '/') return;
    // One that only translates a program for later runs nothing of it, see `translating` in runtime/src/translations.rt.
    const char *translates = getenv("MAST_TRANSLATE");
    if (translates && !strcmp(translates, "1")) return;
    char path[PATH_MAX];
    Dl_info own;
    void *library = NULL;
    if (dladdr((void *)mast_linux_half_start, &own) && strlcpy(path, own.dli_fname, sizeof path) < sizeof path && strrchr(path, '/')) {
        strcpy(strrchr(path, '/'), "");
        if (strlcat(path, "/libmast-linux.dylib", sizeof path) < sizeof path) library = dlopen(path, RTLD_NOW | RTLD_LOCAL);
    }
    void (*start)(const char *) = library ? (void (*)(const char *))dlsym(library, "mast_linux_half") : NULL;
    if (!start) {
        fprintf(stderr, "mast: the Linux half of this program can't be loaded: %s\n", dlerror());
        _exit(126);
    }
    start(root);
}
