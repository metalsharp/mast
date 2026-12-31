// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// host/linux.c: `mast run -linux`. Another program of the framework runs those, mast-linux, see linux/README.md, and
// takes this process's place: so the exit code, Control-C and the terminal are the program's own.

#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

extern char **environ;

static int is_elf(const char *path) {
    char begin[4];
    int file = open(path, O_RDONLY | O_CLOEXEC | O_NONBLOCK), is = 0;
    if (file < 0) return 0;
    struct stat s;
    if (!fstat(file, &s) && S_ISREG(s.st_mode)) is = pread(file, begin, 4, 0) == 4 && !memcmp(begin, "\177ELF", 4);
    close(file);
    return is;
}
// A program of Windows'.
static int is_pe(const char *path) {
    char begin[2];
    int file = open(path, O_RDONLY | O_CLOEXEC | O_NONBLOCK), is = 0;
    if (file < 0) return 0;
    struct stat s;
    if (!fstat(file, &s) && S_ISREG(s.st_mode)) is = pread(file, begin, 2, 0) == 2 && !memcmp(begin, "MZ", 2);
    close(file);
    return is;
}
// Whether the folder with Linux's files has something there. Links in it are for a program that has the folder as /, so none is followed.
static int in_root(const char *root, const char *path) {
    char all[PATH_MAX];
    struct stat s;
    return snprintf(all, sizeof all, "%s/%s", root, path) < (int)sizeof all && !lstat(all, &s) && !S_ISDIR(s.st_mode);
}
// Whether one of the variables has the name of this one, NAME=value.
static int is_named(const char *const *variables, const char *one) {
    size_t name = strcspn(one, "=") + 1;
    for (; variables && *variables; variables++) if (!strncmp(*variables, one, name)) return 1;
    return 0;
}
static int64_t refused(const char *program, const char *why, int code) {
    fprintf(stderr, "mast: %s: %s\n", program, why);
    return code;
}

// A program of Windows' runs on mast-host as always, which has a Linux process beside it, see host/linux-half.c. -1: go on with that.
static int64_t beside(const char *program, const char *root) {
    char usual[PATH_MAX], real[PATH_MAX], loader[PATH_MAX + 32];
    const char *home = getenv("HOME");
    if (!root) {
        snprintf(usual, sizeof usual, "%s/Library/Application Support/Mast/Linux", home ? home : "");
        root = usual;
    }
    if (!realpath(root, real)) return refused(root, strerror(errno), 127);
    struct stat s;
    snprintf(loader, sizeof loader, "%s/lib64/ld-linux-x86-64.so.2", real);
    if (lstat(loader, &s)) return refused(program, "there is no Linux system for its Linux half: mast run -linux --root FOLDER", 126);
    setenv("MAST_LINUX_HALF", real, 1);
    return -1;
}

// `arguments` begins with the program. `linux_root` is what --root says, or NULL; `variables` are those of --env, and `flags` the
// options of `mast run` as mast_options has them, with 0x100 for one that Windows programs alone have and 0x200 for
// -linux. -1: that isn't asked for, and the program isn't one for Linux.
int64_t mast_linux_run(const char *framework, const char *const *arguments, const char *linux_root, const char *folder,
                       const char *const *variables, uint64_t flags) {
    static const char *const places[] = {"/usr/local/sbin", "/usr/local/bin", "/usr/sbin", "/usr/bin", "/sbin", "/bin"};
    const char *program = arguments[0];
    char real_root[PATH_MAX], real[PATH_MAX], found[PATH_MAX], work[PATH_MAX], home[PATH_MAX + 8], name[PATH_MAX];
    if (!(flags & 0x200)) {
        if (linux_root) return refused(program, "--root is for Linux programs: mast run -linux --root FOLDER", 64);
        return is_elf(program) ? refused(program, "that is a Linux program: mast run -linux starts it", 126) : -1;
    }
    if (flags & 0x106 && !(is_pe(program) && !(flags & 6))) return refused(program, "a Linux program can't have --sandbox, --no-network or --container yet, nor trace, record or debug", 126);
    const char *file = NULL, *share = NULL;
    if (linux_root) {
        if (!realpath(linux_root, real_root)) return refused(linux_root, strerror(errno), 127);
        if (!strchr(program, '/'))
            for (size_t i = 0; !file && i < sizeof places / sizeof *places; i++) {
                snprintf(found, sizeof found, "%s/%s", places[i], program);
                if (in_root(real_root, found)) file = found;
            }
        else if (*program == '/' && in_root(real_root, program)) file = program;
    }
    // A file of the Mac's: the program sees the folder that has it, in its place.
    if (!file) {
        if (!realpath(program, real)) return refused(program, "there is no such program", 127);
        if (is_pe(real)) return beside(program, linux_root);
        if (!is_elf(real)) return refused(program, "that is no program for Linux", 126);
        file = real;
        if (linux_root) {
            snprintf(name, sizeof name, "%s", real);
            *strrchr(name, '/') = 0;
            // All of a game of Steam's, as its program may be some folders down in it.
            char *steam = strstr(name, "/steamapps/common/"), *end = steam ? strchr(steam + 18, '/') : NULL;
            if (end) *end = 0;
            if (!*name) return refused(program, "a program at the top of the disk has no folder to share", 126);
            share = name;
        }
    }
    if (folder ? !realpath(folder, work) : !getcwd(work, sizeof work)) return refused(folder ? folder : "this folder", strerror(errno), 127);
    char host[PATH_MAX];
    snprintf(host, sizeof host, "%s/Helpers/mast-linux.app/Contents/MacOS/mast-linux", framework);
    if (access(host, X_OK)) return refused(program, "this build of Mast doesn't run programs for Linux", 126);

    size_t many = 0, given = 0;
    while (arguments[many]) many++;
    while (variables && variables[given]) given++;
    const char **a = calloc(many + 2 * given + 32, sizeof *a);
    if (!a) return refused(program, strerror(ENOMEM), 126);
    size_t n = 0;
    a[n++] = "mast-linux";
    if (linux_root) { a[n++] = "--root"; a[n++] = real_root; }
    if (share) { a[n++] = "--share"; a[n++] = share; }
    // Work outside of the folder with Linux's files is there for the program too, unless that would be the whole disk.
    size_t length = linux_root ? strlen(real_root) : 0;
    const char *start = work;
    if (linux_root && !strncmp(work, real_root, length) && (!work[length] || work[length] == '/')) start = work[length] ? work + length : "/";
    else if (linux_root && !strcmp(work, "/")) start = "/";
    else if (linux_root && (!share || strcmp(share, work))) { a[n++] = "--share"; a[n++] = work; }
    a[n++] = "--folder"; a[n++] = start;
    // What programs expect. The Mac's own variables name places and programs that aren't there; those that say how to talk do go along.
    const char *of = getenv("HOME");
    snprintf(home, sizeof home, "HOME=%s", linux_root || !of ? "/root" : of);
    const char *usual[16] = {"PATH=/usr/local/sbin:/usr/local/bin:/usr/sbin:/usr/bin:/sbin:/bin", home};
    size_t set = 2;
    for (char **e = environ; *e && set < 5; e++)
        if (!strncmp(*e, "TERM=", 5) || !strncmp(*e, "LANG=", 5) || !strncmp(*e, "TZ=", 3)) usual[set++] = *e;
    for (size_t i = 0; i < set; i++)
        if (!is_named(variables, usual[i])) { a[n++] = "--set"; a[n++] = usual[i]; }
    for (size_t i = 0; i < given; i++) { a[n++] = "--set"; a[n++] = variables[i]; }
    a[n++] = file;
    for (size_t i = 1; i < many; i++) a[n++] = arguments[i];
    if (flags & 1) setenv("LKD_TRACE", "1", 1);
    execv(host, (char *const *)a);
    return refused(host, strerror(errno), 126);
}
