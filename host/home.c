// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// host/home.c: where mast-host is started from. The Dock keeps an icon of what ran from /Applications among its recent apps, once it is a
// few seconds in the Dock and whatever it does at its end, and that icon is no use: mast-host starts nothing by itself. It keeps none of
// what runs from elsewhere. So for a framework in /Applications the four mast-host apps, a few megabytes, are copied to
// ~/Library/Application Support/Mast/Host, beside a link to the framework's libraries. A new version of the framework gets a new copy.
// MAST_HOST_HOME, for tests, is a folder to use for it wherever the framework is.

#include <copyfile.h>
#include <dirent.h>
#include <errno.h>
#include <limits.h>
#include <removefile.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

static uint64_t mixed(uint64_t h, const void *at, size_t n) {
    for (const uint8_t *p = at; n--; p++) h = (h ^ *p) * 0x100000001B3;
    return h;
}

// `root` is the folder that has Helpers; the answer is the one to take them from, and stays until the next call.
const char *mast_host_home(const char *root) {
    static _Thread_local char home[PATH_MAX];
    char real[PATH_MAX], from[PATH_MAX], all[PATH_MAX], made[PATH_MAX], to[PATH_MAX];
    const char *given = getenv("MAST_HOST_HOME"), *user = getenv("HOME");
    if (!realpath(root, real)) return root;
    if (given && *given) snprintf(all, sizeof all, "%s", given);
    else if (!strncmp(real, "/Applications/", 14) && user && *user == '/') {
        snprintf(all, sizeof all, "%s/Library/Application Support/Mast", user);
        mkdir(all, 0755);
        snprintf(all, sizeof all, "%s/Library/Application Support/Mast/Host", user);
    } else return root;
    struct stat s;
    if (snprintf(from, sizeof from, "%s/Helpers/mast-host.app/Contents/MacOS/mast-host", real) >= (int)sizeof from || stat(from, &s)) return root;
    uint64_t h = mixed(0xCBF29CE484222325, real, strlen(real));
    h = mixed(h, &s.st_mtimespec, sizeof s.st_mtimespec);
    h = mixed(h, &s.st_ino, sizeof s.st_ino);
    h = mixed(h, &s.st_size, sizeof s.st_size);
    if (snprintf(home, sizeof home, "%s/%016llx", all, (unsigned long long)h) >= (int)sizeof home - 80) return root;
    if (!access(home, X_OK)) return home;
    // Made under another name first, so that nobody finds half of it.
    mkdir(all, 0755);
    snprintf(made, sizeof made, "%s/new.%d.%llx", all, getpid(), (unsigned long long)(uintptr_t)home);
    snprintf(from, sizeof from, "%s/Helpers", real);
    snprintf(to, sizeof to, "%s/Helpers", made);
    int good = !mkdir(made, 0755) && !mkdir(to, 0755);
    static const char *const apps[] = {"mast-host.app", "mast-host-game.app", "mast-host-arm.app", "mast-host-arm-game.app"};
    for (int i = 0; good && i < 4; i++) {
        snprintf(from, sizeof from, "%s/Helpers/%s", real, apps[i]);
        snprintf(to, sizeof to, "%s/Helpers/%s", made, apps[i]);
        good = !copyfile(from, to, NULL, COPYFILE_DATA | COPYFILE_STAT | COPYFILE_RECURSIVE | COPYFILE_NOFOLLOW);
    }
    snprintf(from, sizeof from, "%s/Libraries", real);
    snprintf(to, sizeof to, "%s/Libraries", made);
    good = good && !symlink(from, to);
    if (good && rename(made, home)) good = !access(home, X_OK);
    if (!access(made, F_OK)) removefile(made, NULL, REMOVEFILE_RECURSIVE);
    if (!good) return root;
    // Those of versions that are gone: their libraries aren't there, or are newer than the copy.
    DIR *d = opendir(all);
    for (struct dirent *e; d && (e = readdir(d));) {
        if (strlen(e->d_name) != 16 || strspn(e->d_name, "0123456789abcdef") != 16 || !strcmp(e->d_name, home + strlen(home) - 16)) continue;
        snprintf(from, sizeof from, "%s/%s/Libraries", all, e->d_name);
        snprintf(to, sizeof to, "%s/Libraries", real);
        char leads[PATH_MAX];
        if (realpath(from, leads) && strcmp(leads, to)) continue;
        snprintf(from, sizeof from, "%s/%s", all, e->d_name);
        removefile(from, NULL, REMOVEFILE_RECURSIVE);
    }
    if (d) closedir(d);
    return home;
}
