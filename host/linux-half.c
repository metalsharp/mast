// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only

// host/linux-half.c: `mast run -linux` with a Windows program. mast-host runs it as always, and has a Linux process beside it at
// addresses that Windows programs don't have, see linux/windows/half.c. MAST_LINUX_HALF names the folder with the Linux system. The
// processes that the program starts have the variable too, and so a Linux half each.
#include <dlfcn.h>
#include <limits.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include "../linux/windows/half.h"

extern void mast_runtime_lock(void), mast_runtime_unlock(void), mast_runtime_for_forked(void);
extern uint64_t mast_linux_collect(uint64_t thread);
extern uint64_t mast_linux_renew(uint64_t thread, uint64_t program, uint64_t arguments, uint64_t count);

static const struct linux_half *half;
static uint64_t first;          // the records of the first thread
static pthread_key_t joined;    // what each thread has of the Linux half, which gets it back as the thread ends

static void collect(void) {
    mast_runtime_lock();
    if (first) mast_linux_collect(first);
    mast_runtime_unlock();
}

// For the runtime, which has its lock. They do nothing without a Linux half.
uint64_t mast_linux_pages(void) { return half ? (uint64_t)half->pages : 0; }
uint64_t mast_linux_join(uint64_t t) {
    if (!half || pthread_getspecific(joined)) return 0;
    if (!first) first = t;
    mast_runtime_unlock();
    pthread_setspecific(joined, half->join((uint64_t *)t));
    mast_runtime_lock();
    return 0;
}
uint64_t mast_linux_call(uint64_t t) {
    if (!half) return 0;
    mast_runtime_unlock();
    uint64_t did = (uint64_t)half->call((uint64_t *)t);
    mast_runtime_lock();
    return did;
}
uint64_t mast_linux_reached(uint64_t at, uint64_t kind) { return half ? (uint64_t)half->reached(at, kind) : 0; }
uint64_t mast_linux_pid(void) { return (uint64_t)getpid(); }
uint64_t mast_linux_share(uint64_t folder, uint64_t file) { if (half) half->share((const char *)folder, (const char *)file); return 0; }
uint64_t mast_linux_show(uint64_t start, uint64_t end, uint64_t path, uint64_t name) { if (half && path && name) half->show(start, end, (const char *)path); return 0; }
uint64_t mast_linux_pause(uint64_t on) { if (half) half->pause((int)on); return 0; }
uint64_t mast_linux_ready(void) { if (half && half->ready) half->ready(); return 0; }
uint64_t mast_linux_mapper(void) { return half && half->mapper ? half->mapper() : 0; }
// __wine_set_unix_env: a variable of the process's Unix environment, set or (with no value) removed. The environment is the one
// the host and later processes of the Linux half see, including the one EAC's bootstrapper hands the game on to.
uint64_t mast_linux_env(uint64_t name, uint64_t value) {
    if (!name || !*(const char *)name) return 0;
    if (value && *(const char *)value) setenv((const char *)name, (const char *)value, 1);
    else unsetenv((const char *)name);
    return 0;
}
// __wine_get_unix_env: that variable's value, at a block of the host's that stands until the next call, or 0 when it isn't set.
static char *env_value;
uint64_t mast_linux_env_get(uint64_t name) {
    const char *v = name && *(const char *)name ? getenv((const char *)name) : NULL;
    free(env_value);
    env_value = v ? strdup(v) : NULL;
    return (uint64_t)env_value;
}

static void renew_half(uint64_t *cpu, const char *program, char **arguments, int count) {
    mast_linux_renew((uint64_t)cpu, (uint64_t)program, (uint64_t)arguments, (uint64_t)count);
}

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
    linux_half_begin start = library ? (linux_half_begin)dlsym(library, "mast_linux_half") : NULL;
    if (!start) {
        fprintf(stderr, "mast: the Linux half of this program can't be loaded: %s\n", dlerror());
        _exit(126);
    }
    const struct linux_half *it = start(root, collect);
    struct linux_half *running = (struct linux_half *)it;
    running->runtime_lock = mast_runtime_lock;
    running->runtime_unlock = mast_runtime_unlock;
    running->runtime_for_forked = mast_runtime_for_forked;
    running->renew = renew_half;
    pthread_key_create(&joined, it->leave);
    half = it;
}

