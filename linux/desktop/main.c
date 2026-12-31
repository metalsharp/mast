// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only

// mast-desktop PROCESS SERVICE FOLDER, with three sockets as descriptors 3 to 5: what a Linux program's windows, sound and controllers
// are on the Mac. mast-linux starts it, and it does nothing, and nobody sees it, until a program connects. It ends with the program's first process.
#include <errno.h>
#include <ftw.h>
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

static int take(const char *path, const struct stat *s, int kind, struct FTW *at) { return remove(path), 0; }
static void tidy(void) {
    // The session's own folder, which mast-linux made with a name of its own.
    if (strstr(folder, "/mast-linux.")) nftw(folder, take, 16, FTW_PHYS | FTW_DEPTH);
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
static void *pads(void *of) { pads_main(5, folder); return NULL; }

static void wait_for(int socket) { struct pollfd p = {socket, POLLIN, 0}; while (poll(&p, 1, -1) < 1) {} }
static void *later_sound(void *of) { wait_for(4); return sound(of); }
static void *later_pads(void *of) { wait_for(5); return pads(of); }

int main(int argc, char **argv) {
    if (argc != 4 || !(first = atoi(argv[1]))) { fprintf(stderr, "mast-desktop: mast-linux starts this\n"); return 2; }
    service = argv[2], folder = argv[3];
    desktop_hidden = getenv("MAST_LINUX_HIDDEN") != NULL;
    // The terminal's Control-C is for the program.
    signal(SIGINT, SIG_IGN), signal(SIGPIPE, SIG_IGN), signal(SIGHUP, SIG_IGN);
    begin(watch);
    struct pollfd all[] = {{3, POLLIN, 0}, {4, POLLIN, 0}, {5, POLLIN, 0}};
    for (bool shown = false; !shown;) {
        if (poll(all, 3, -1) < 0) continue;
        if (all[1].revents) { all[1].fd = -1; begin(sound); }
        // The Mac's framework tells of controllers on the main thread, so that has to run from then on.
        if (all[2].revents) { all[2].fd = -1; begin(pads); shown = true; }
        if (all[0].revents) shown = true;
    }
    if (all[1].fd >= 0) begin(later_sound);
    if (all[2].fd >= 0) begin(later_pads);
    begin(windows);
    ui_main(service);
}
