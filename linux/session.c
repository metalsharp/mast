// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only

// The first process of a program starts mast-desktop, which has its windows and its sound, see desktop/. Programs reach that by sockets
// in places where Linux has them, and controllers by devices, see pads.c.
#include <errno.h>
#include <fcntl.h>
#include <mach-o/dyld.h>
#include <spawn.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/un.h>
#include <unistd.h>
#include "linux.h"

extern char **environ;

static int listen_at(const char *path) {
    struct sockaddr_un a = {.sun_family = AF_UNIX};
    if (strlen(path) >= sizeof a.sun_path) return -1;
    strcpy(a.sun_path, path);
    int s = socket(AF_UNIX, SOCK_STREAM, 0);
    if (s >= 0 && (bind(s, (struct sockaddr *)&a, sizeof a) || listen(s, 64))) { close(s); s = -1; }
    return s;
}

// What is in or beside this program's app, or without one beside this program itself.
static int find(char *path, size_t size, const char *with_app, const char *without) {
    char own[1024];
    uint32_t n = sizeof own;
    if (_NSGetExecutablePath(own, &n)) return 0;
    char *app = strstr(own, "/mast-linux.app/Contents/MacOS/"), *last = strrchr(own, '/');
    *(app ? app : last) = 0;
    snprintf(path, size, "%s/%s", own, app ? with_app : without);
    return !access(path, X_OK);
}
int session_libraries(int (*share)(const char *place, const char *folder)) {
    char path[1200];
    return find(path, sizeof path, "mast-linux.app/Contents/Resources/lib", "lib") && !share("/run/mast/lib", path);
}

// Whether there is one now. `share` tells LKD of a place that the program sees.
int session_begin(int (*share)(const char *place, const char *folder)) {
    char program[1100], base[512], folder[600], path[700], service[80], first[16];
    if (!find(program, sizeof program, "mast-desktop.app/Contents/MacOS/mast-desktop", "mast-desktop") || !confstr(_CS_DARWIN_USER_TEMP_DIR, base, sizeof base)) return 0;
    snprintf(folder, sizeof folder, "%smast-linux.XXXXXX", base);
    if (!mkdtemp(folder)) return 0;
    enum { SOCKETS = 3 };
    int sockets[SOCKETS] = {-1, -1, -1};
    static const char *const names[] = {"x11", "sound", "pads"}, *const files[] = {"X0", "native", "socket"}, *const places[] = {"/tmp/.X11-unix", "/run/mast/sound", NULL};
    for (int i = 0; i < SOCKETS; i++) {
        snprintf(path, sizeof path, "%s/%s", folder, names[i]);
        if (mkdir(path, 0700) || (places[i] && share(places[i], path))) return 0;
        snprintf(path, sizeof path, "%s/%s/%s", folder, names[i], files[i]);
        if ((sockets[i] = listen_at(path)) < 0) return 0;
    }
    // The places where Linux has controllers, which pads.cpp in desktop/ fills.
    static const char *const pads[][2] = {{"input", "/dev/input"}, {"class", "/sys/class/input"}, {"devices", "/sys/devices/virtual/input"}, {"udev", "/run/udev"}};
    for (int i = 0; i < 4; i++) {
        snprintf(path, sizeof path, "%s/pads/%s", folder, pads[i][0]);
        if (mkdir(path, 0755) || share(pads[i][1], path)) return 0;
    }
    uint32_t some[3];
    arc4random_buf(some, sizeof some);
    snprintf(service, sizeof service, "framework.mast.linux.%d.%08x%08x%08x", getpid(), some[0], some[1], some[2]);
    snprintf(first, sizeof first, "%d", getpid());
    posix_spawn_file_actions_t files_there;
    posix_spawnattr_t how;
    posix_spawn_file_actions_init(&files_there);
    // First out of the way, since one of them may be 3 or 4 already.
    int high[SOCKETS];
    for (int i = 0; i < SOCKETS; i++) high[i] = fcntl(sockets[i], F_DUPFD_CLOEXEC, 10);
    posix_spawn_file_actions_addopen(&files_there, 0, "/dev/null", O_RDWR, 0);
    posix_spawn_file_actions_adddup2(&files_there, 0, 1);
    posix_spawn_file_actions_adddup2(&files_there, 2, 2);
    for (int i = 0; i < SOCKETS; i++) posix_spawn_file_actions_adddup2(&files_there, high[i], 3 + i);
    posix_spawnattr_init(&how);
    posix_spawnattr_setflags(&how, POSIX_SPAWN_CLOEXEC_DEFAULT | POSIX_SPAWN_SETSID);
    pid_t child;
    int e = posix_spawn(&child, program, &files_there, &how, (char *[]){program, first, service, folder, NULL}, environ);
    for (int i = 0; i < SOCKETS; i++) close(sockets[i]), close(high[i]);
    posix_spawn_file_actions_destroy(&files_there);
    posix_spawnattr_destroy(&how);
    if (e) return 0;
    snprintf(path, sizeof path, "%s/x11/X0", folder);
    setenv("MAST_LINUX_DESKTOP", path, 1);
    return 1;
}
