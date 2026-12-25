// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// host/logs.c: what Mast writes for people to read. Its own lines go to standard error, or with MAST_TRACE_FILES to a file
// for each process in that folder. A program that stops with an exception nothing took leaves a report, which runtime/src/crash.rt
// writes the most of, in ~/Library/Logs/Mast. MAST_LOGS names another folder, and `none` turns reports off. They stay on the Mac:
// nothing sends them, and the user's folder and name aren't in them.

#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <pthread.h>
#include <pwd.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/sysctl.h>
#include <time.h>
#include <unistd.h>
#include "include/mast.h"

// The newest reports that stay.
#define REPORTS 40

extern char bridge_unknown[1024];

static int log_fd = 2;
static pthread_once_t log_once = PTHREAD_ONCE_INIT;

// The program's name, from the arguments of mast-host: container, resources, program.
extern char ***_NSGetArgv(void);
extern int *_NSGetArgc(void);
static void program_name(char *to, size_t room) {
    const char *path = *_NSGetArgc() > 3 ? (*_NSGetArgv())[3] : "mast", *slash = strrchr(path, '/');
    snprintf(to, room, "%s", slash ? slash + 1 : path);
    for (char *p = to; *p; p++) if ((unsigned char)*p < 32 || *p == ':') *p = '_';
}
static void folders(char *path) {
    for (char *p = path + 1; *p; p++) if (*p == '/') { *p = 0; mkdir(path, 0755); *p = '/'; }
    mkdir(path, 0755);
}

static void open_log(void) {
    const char *folder = getenv("MAST_TRACE_FILES");
    if (!folder || !*folder) return;
    char name[256], path[2048];
    program_name(name, sizeof name);
    snprintf(path, sizeof path, "%s/%s-%d.txt", folder, name, getpid());
    int fd = open(path, O_WRONLY | O_CREAT | O_APPEND | O_CLOEXEC, 0600);
    if (fd >= 0) log_fd = fd;
}
// One line of Mast's.
int64_t mast_log(const void *at, int64_t size) {
    pthread_once(&log_once, open_log);
    return write(log_fd, at, (size_t)size);
}

// For `mast trace`: what is started from now on writes its calls into files of this folder. `list` is MAST_TRACE's.
int64_t mast_trace_to(const char *folder, const char *list) {
    char path[2048];
    if (*folder == '/') snprintf(path, sizeof path, "%s", folder);
    else { char here[1024]; if (!getcwd(here, sizeof here)) return errno; snprintf(path, sizeof path, "%s/%s", here, folder); }
    folders(path);
    struct stat s;
    if (stat(path, &s) || !S_ISDIR(s.st_mode)) return ENOTDIR;
    setenv("MAST_TRACE_FILES", path, 1);
    setenv("MAST_TRACE", list && *list ? list : "*", 1);
    return 0;
}

// For `mast debug`: debugserver.exe starts the program that is started next, and serves on this port, see runtime/src/debugserver.rt.
int64_t mast_debug_on(const char *port) { return setenv("MAST_DEBUG_PORT", port, 1); }

static int newer(const void *a, const void *b) { return strcmp(*(char *const *)b, *(char *const *)a); }
// Names begin with the date, so that the last in order are the newest.
static void tidy(const char *folder) {
    DIR *d = opendir(folder);
    if (!d) return;
    char *names[1024];
    size_t n = 0;
    struct dirent *e;
    while ((e = readdir(d)) && n < 1024) {
        size_t l = strlen(e->d_name);
        if (l > 24 && e->d_name[4] == '-' && e->d_name[7] == '-' && !strcmp(e->d_name + l - 11, ".mast.crash")) names[n++] = strdup(e->d_name);
    }
    qsort(names, n, sizeof *names, newer);
    for (size_t i = 0; i < n; i++) { if (i >= REPORTS) unlinkat(dirfd(d), names[i], 0); free(names[i]); }
    closedir(d);
}

static void text_of(const char *name, char *to, size_t room) { size_t n = room; if (sysctlbyname(name, to, &n, NULL, 0)) snprintf(to, room, "?"); }

// Writes without the user's folder: `~` stands for it, and `user` for its name anywhere else in a path.
static void put(FILE *f, const char *at, size_t size) {
    const char *home = getenv("HOME");
    const struct passwd *who = getpwuid(getuid());
    size_t h = home ? strlen(home) : 0, u = who ? strlen(who->pw_name) : 0;
    for (size_t i = 0; i < size;) {
        if (h > 1 && size - i >= h && !memcmp(at + i, home, h)) { fputc('~', f); i += h; continue; }
        if (u > 2 && i && (at[i - 1] == '/' || at[i - 1] == '\\') && size - i > u && !strncasecmp(at + i, who->pw_name, u) && (at[i + u] == '/' || at[i + u] == '\\')) { fputs("user", f); i += u; continue; }
        fputc(at[i++], f);
    }
}

// The report of a crash. `told` is where its path goes, of 1024 bytes, or an empty text. 0, or an error number.
int64_t mast_crash_report(const char *body, int64_t size, char *told) {
    *told = 0;
    const char *given = getenv("MAST_LOGS"), *home = getenv("HOME");
    if (given && !strcmp(given, "none")) return 0;
    char folder[900], name[200], when[32], path[1024];
    if (given && *given) snprintf(folder, sizeof folder, "%s", given);
    else if (home && *home) snprintf(folder, sizeof folder, "%s/Library/Logs/Mast", home);
    else return ENOENT;
    folders(folder);
    program_name(name, sizeof name);
    time_t now = time(NULL);
    struct tm t;
    localtime_r(&now, &t);
    strftime(when, sizeof when, "%Y-%m-%d-%H%M%S", &t);
    snprintf(path, sizeof path, "%s/%s-%s-%d.mast.crash", folder, when, name, getpid());
    int fd = open(path, O_WRONLY | O_CREAT | O_EXCL | O_CLOEXEC, 0600);
    if (fd < 0) return errno;
    FILE *f = fdopen(fd, "w");
    char model[64], chip[128], system[32], build[32];
    text_of("hw.model", model, sizeof model);
    text_of("machdep.cpu.brand_string", chip, sizeof chip);
    text_of("kern.osproductversion", system, sizeof system);
    text_of("kern.osversion", build, sizeof build);
    strftime(when, sizeof when, "%Y-%m-%d %H:%M:%S %z", &t);
    fprintf(f, "Mast's report of a program that stopped\n\nMast        %s\nMac         %s, %s\nmacOS       %s (%s)\nWhen        %s\n", mast_version(), chip, model, system, build, when);
    put(f, body, (size_t)size);
    if (*bridge_unknown) { fputs("\nThe Mac's code that it called, which no bridge describes\n", f); put(f, bridge_unknown, strlen(bridge_unknown)); fputc('\n', f); }
    fclose(f);
    tidy(folder);
    snprintf(told, 1024, "%s", path);
    return 0;
}
