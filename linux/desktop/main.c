// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only

// mast-desktop PROCESS SERVICE FOLDER, with the two sockets as descriptors 3 and 4: what a Linux program's windows and sound are on the
// Mac. mast-linux starts it, and it does nothing, and nobody sees it, until a program connects. It ends with the program's first process.
#include <errno.h>
#include <poll.h>
#include <pthread.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/event.h>
#include <unistd.h>
#include "desktop.h"

static const char *folder, *service;
static pid_t first;

static void tidy(void) {
    static const char *const all[] = {"x11/X0", "x11", "sound/native", "sound", ""};
    char path[1024];
    for (size_t i = 0; i < sizeof all / sizeof *all; i++) {
        snprintf(path, sizeof path, "%s/%s", folder, all[i]);
        if (unlink(path)) rmdir(path);
    }
}
static void *watch(void *of) {
    int queue = kqueue();
    struct kevent e;
    EV_SET(&e, first, EVFILT_PROC, EV_ADD, NOTE_EXIT, 0, NULL);
    if (queue >= 0 && !kevent(queue, &e, 1, NULL, 0, NULL)) while (kevent(queue, NULL, 0, &e, 1, NULL) < 1) if (errno != EINTR) break;
    tidy();
    _exit(0);
}
static void begin(void *(*what)(void *)) {
    pthread_t t;
    if (pthread_create(&t, NULL, what, NULL)) _exit(1);
    pthread_detach(t);
}
static void *windows(void *of) { x11_main(3, service); return NULL; }
static void *sound(void *of) { sound_main(4); return NULL; }

int main(int argc, char **argv) {
    if (argc != 4 || !(first = atoi(argv[1]))) { fprintf(stderr, "mast-desktop: mast-linux starts this\n"); return 2; }
    service = argv[2], folder = argv[3];
    desktop_hidden = getenv("MAST_LINUX_HIDDEN") != NULL;
    // The terminal's Control-C is for the program.
    signal(SIGINT, SIG_IGN), signal(SIGPIPE, SIG_IGN), signal(SIGHUP, SIG_IGN);
    begin(watch);
    struct pollfd all[] = {{3, POLLIN, 0}, {4, POLLIN, 0}};
    for (;;) {
        if (poll(all, 2, -1) < 0) continue;
        if (all[1].revents) { all[1].fd = -1; begin(sound); }
        if (all[0].revents) break;
    }
    begin(windows);
    ui_main(service);
}
