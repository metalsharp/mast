// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// host/leftovers.c: takes away the shared memory of programs that are gone. The processes of a container share memory by files in a
// folder of the user's temporary one, see `session` in runtime/src/mac.rt. The last process that has a file deletes it, but one
// that is force quit deletes nothing, and Steam alone leaves some gigabytes in a day that way. Each process that has a file holds a
// shared lock on it, and holds `sections.lock` while it decides whether it is alone with one. So does this: a file whose lock is
// free while the folder's is held has no process. Folders stay, as a process that starts may have one open already.
//
// It runs once an hour at most, for all containers, some time after a program started. MAST_LEFTOVERS=now does it at once, and
// `none` never.

#include <dirent.h>
#include <fcntl.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/file.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

enum { WAIT = 20, EVERY = 3600, AT_ONCE = 128 };

// A letter of `first` and then only digits of hexadecimal numbers.
static int named(const char *name, const char *first) {
    if (!*name || !strchr(first, *name)) return 0;
    size_t n = strspn(name + 1, "0123456789abcdef");
    return n >= 8 && !name[1 + n];
}

// The folder's lock is given back now and then, as programs wait for it.
static void tidy(int parent, const char *name) {
    int folder = openat(parent, name, O_RDONLY | O_DIRECTORY | O_NOFOLLOW | O_CLOEXEC);
    struct stat s;
    if (folder < 0) return;
    // A program that starts at this moment made its folder but no lock yet; then there is nothing to do either.
    int guard = fstat(folder, &s) || s.st_uid != getuid() ? -1 : openat(folder, "sections.lock", O_RDWR | O_NOFOLLOW | O_CLOEXEC);
    int own = guard < 0 ? -1 : openat(folder, ".", O_RDONLY | O_DIRECTORY | O_CLOEXEC);
    DIR *d = own < 0 ? NULL : fdopendir(own);
    if (!d && own >= 0) close(own);
    int held = 0, looked = 0;
    for (struct dirent *e; d && (e = readdir(d));) {
        // Memory with a name, of windows, of processes, and pictures of windows.
        if (!named(e->d_name, "mnpw")) continue;
        if (!held && flock(guard, LOCK_EX | LOCK_NB)) break;
        held = 1;
        int f = openat(folder, e->d_name, O_RDWR | O_NOFOLLOW | O_NONBLOCK | O_CLOEXEC);
        if (f >= 0) {
            if (!fstat(f, &s) && S_ISREG(s.st_mode) && !flock(f, LOCK_EX | LOCK_NB)) unlinkat(folder, e->d_name, 0);
            close(f);
        }
        if (++looked % AT_ONCE == 0) { flock(guard, LOCK_UN); held = 0; usleep(2000); }
    }
    if (d) closedir(d);
    if (guard >= 0) close(guard);
    close(folder);
}

static void *leftovers(void *now) {
    pthread_setname_np("mast-leftovers");
    pthread_set_qos_class_self_np(QOS_CLASS_BACKGROUND, 0);
    if (!now) sleep(WAIT);
    const char *place = getenv("TMPDIR");
    int parent = open(place && *place && strlen(place) < 56 ? place : "/tmp/", O_RDONLY | O_DIRECTORY | O_CLOEXEC);
    if (parent < 0) return NULL;
    // The time of this file says when it was done last, and its lock that someone is at it.
    int last = -1;
    for (int i = 0; last < 0 && i < 8; i++) last = openat(parent, "mast-leftovers", O_RDWR | O_CREAT | O_NOFOLLOW | O_CLOEXEC, 0600); // see `opened` in tape.c
    struct stat s;
    if (last >= 0 && !flock(last, LOCK_EX | LOCK_NB) && !fstat(last, &s) && s.st_uid == getuid() && (now || !s.st_size || time(NULL) - s.st_mtimespec.tv_sec >= EVERY)) {
        pwrite(last, "1", 1, 0);
        int own = openat(parent, ".", O_RDONLY | O_DIRECTORY | O_CLOEXEC);
        DIR *d = own < 0 ? NULL : fdopendir(own);
        if (!d && own >= 0) close(own);
        for (struct dirent *e; d && (e = readdir(d));) if (!strncmp(e->d_name, "mast-", 5) && strlen(e->d_name) == 21 && strspn(e->d_name + 5, "0123456789abcdef") == 16) tidy(parent, e->d_name);
        if (d) closedir(d);
    }
    if (last >= 0) close(last);
    close(parent);
    return NULL;
}

void mast_leftovers(void) {
    const char *how = getenv("MAST_LEFTOVERS");
    if (how && !strcmp(how, "none")) return;
    pthread_t t;
    if (!pthread_create(&t, NULL, leftovers, how && !strcmp(how, "now") ? (void *)1 : NULL)) pthread_detach(t);
}
