// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only

// What a program is kept from, by macOS itself: the network (MAST_NETWORK=off) and the user's files (MAST_SANDBOX=on). The Mac's
// sandbox is put on before any code of the program's runs. All that the program starts has it too, and nothing takes it off again.
//
// Without a network it reaches this Mac itself and nothing else, and Windows' functions tell it that no cable is in.
//
// With the sandbox the folders of users and other disks aren't there for it, but for its container, the folder that it is in, the
// one it was started in, those that the user granted it (see runtime/src/grants.rt), and Mast's own for reports. It
// writes nowhere else, starts no other program of the Mac's, tells other apps nothing, and doesn't reach the Keychain. Its translated
// code and its shaders are kept in its container, under a key of the container's own, not with those of other programs.

#include <Security/Security.h>
#include <arpa/inet.h>
#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <netinet/in.h>
#include <sandbox.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <unistd.h>

extern char **environ;

static const char no_network[] =
    "(deny mach-lookup (global-name \"com.apple.dnssd.service\"))\n"
    // Before those of addresses: after them it would hold for this Mac's own too.
    "(deny network-outbound (literal \"/private/var/run/mDNSResponder\"))\n"
    "(deny network-outbound (remote ip))\n(allow network-outbound (remote ip \"localhost:*\"))\n"
    "(deny network-inbound (local ip))\n(allow network-inbound (local ip \"localhost:*\"))\n";
static const char no_files[] =
    "(deny file-write*)\n(allow file-write* (subpath \"/dev\"))\n"
    "(deny file-read-data (subpath \"/Users\") (subpath \"/Volumes\") (subpath \"/private/var/folders\") (subpath \"/private/tmp\"))\n"
    "(deny process-exec*)\n(deny lsopen)\n(deny appleevent-send)\n(deny signal)\n(allow signal (target same-sandbox))\n"
    "(deny mach-lookup (global-name \"com.apple.SecurityServer\") (global-name \"com.apple.securityd.xpc\"))\n";
static int offline, alone;
static char own[PATH_MAX];                  // the folder in the container

// Whether the Mac refuses a way out: nothing is sent, as connecting a datagram socket only names the other end. 192.0.2.1 is
// an address for examples, RFC 5737.
static int shut(void) {
    int s = socket(AF_INET, SOCK_DGRAM, 0);
    struct sockaddr_in a = { .sin_len = sizeof a, .sin_family = AF_INET, .sin_port = htons(9), .sin_addr.s_addr = htonl(0xC0000201) };
    int r = connect(s, (struct sockaddr *)&a, sizeof a) && errno == EPERM;
    close(s);
    return r;
}
// Whether it refuses the users' folders, whose list anybody may read otherwise.
static int closed(void) {
    int f = open("/Users", O_RDONLY | O_DIRECTORY);
    if (f >= 0) close(f);
    return f < 0 && errno == EPERM;
}

typedef struct { char *at; size_t size, room; } Text;
static void add(Text *t, const char *s, size_t n) {
    if (t->size + n + 1 > t->room) { t->room = 2 * (t->size + n + 1); t->at = realloc(t->at, t->room); }
    memcpy(t->at + t->size, s, n);
    t->at[t->size += n] = 0;
}
static void say(Text *t, const char *s) { add(t, s, strlen(s)); }
// A folder and all in it, as it really is: the sandbox knows no links. The operation is the one that was denied: the Mac takes a
// rule about it before one about file-read*, wherever it stands. Not a whole disk's root, nor all users'.
static void allow(Text *t, const char *path, int writes) {
    char real[PATH_MAX];
    if (!path || !*path || !realpath(path, real)) return;
    if (!strcmp(real, "/") || !strcmp(real, "/Users") || !strcmp(real, "/Volumes")) return;
    say(t, writes ? "(allow file-read-data file-write* (subpath \"" : "(allow file-read-data (subpath \"");
    for (const char *c = real; *c; c++) { if (*c == '"' || *c == '\\') say(t, "\\"); add(t, c, 1); }
    say(t, "\"))\n");
}
static void allow_in_home(Text *t, const char *name, int writes) {
    char path[PATH_MAX];
    const char *home = getenv("HOME");
    if (!home || snprintf(path, sizeof path, "%s/%s", home, name) >= (int)sizeof path) return;
    if (writes) mkdir(path, 0755);
    allow(t, path, writes);
}
// The folders of a container's grants, a line each: a letter, a tab, and the path; or two tabs, then the path.
static void granted(Text *t, const char *container) {
    char path[PATH_MAX], line[PATH_MAX + 8];
    snprintf(path, sizeof path, "%s/.mast.grants", container);
    FILE *f = fopen(path, "r");
    if (!f) return;
    while (fgets(line, sizeof line, f)) {
        line[strcspn(line, "\n")] = 0;
        char *at = strchr(line, '\t');
        if (at && *++at == '\t') at++;
        if (at) allow(t, at, line[0] >= 'A' && line[0] <= 'Z');
    }
    fclose(f);
}

// Where the program's files are, for the menu that shows them in the Finder.
char mast_own_container[PATH_MAX];

// How much of a program's path is the folder that it sees as D:, with the slash. That is its own folder, but for one that only holds
// programs, as Binaries/Win64: what the game reads lies beside that, and it asks for it as `..`. It is never the user's home, one of the
// folders there, or a whole disk.
static int is_code(const char *name, size_t size) {
    static const char *const names[] = { "binaries", "bin", "bin32", "bin64", "win32", "win64", "win_x86", "win_x64", "x86", "x64", "wingdk", "system" };
    for (size_t i = 0; i < sizeof names / sizeof *names; i++) if (strlen(names[i]) == size && !strncasecmp(names[i], name, size)) return 1;
    return 0;
}
static size_t above(const char *path, size_t size) { // the folder over the one whose path with its slash has `size`, or 0
    if (size < 2) return 0;
    size--;
    while (size && path[size - 1] != '/') size--;
    size_t parts = 0;
    for (size_t i = 1; i < size; i++) parts += path[i] == '/';
    const char *home = getenv("HOME");
    size_t own_home = home ? strlen(home) : 0;
    while (own_home && home[own_home - 1] == '/') own_home--;
    if (own_home && size > own_home && !strncmp(path, home, own_home) && path[own_home] == '/') {
        size_t below = 0;
        for (size_t i = own_home + 1; i < size; i++) below += path[i] == '/';
        return below >= 2 ? size : 0;
    }
    return path[0] == '/' && parts >= 3 ? size : 0;
}
static size_t root_of(const char *program) {
    const char *slash = strrchr(program, '/');
    if (!slash) return 0;
    size_t size = (size_t)(slash - program) + 1, steps = 0;
    int binaries = 0;
    while (steps < 3) {
        size_t start = size - 1;
        while (start && program[start - 1] != '/') start--;
        if (!is_code(program + start, size - 1 - start)) break;
        size_t up = above(program, size);
        if (!up) break;
        binaries = size - 1 - start == 8 && !strncasecmp(program + start, "binaries", 8);
        size = up;
        steps++;
    }
    // Unreal Engine 4 and 5: Game/Binaries/Win64, with Engine beside Game.
    size_t up = binaries ? above(program, size) : 0;
    if (up) {
        char engine[PATH_MAX];
        struct stat st;
        snprintf(engine, sizeof engine, "%.*sEngine", (int)up, program);
        if (!stat(engine, &st) && S_ISDIR(st.st_mode)) size = up;
    }
    return size;
}

// At the process's start: 0, or which of the two can't be kept from the program: 1 the network, 2 the files. Above those eight bits is
// what `root_of` says.
int64_t mast_confine(const char *container, const char *resources, const char *program, const char *work) {
    const char *network = getenv("MAST_NETWORK"), *box = getenv("MAST_SANDBOX");
    int without = network && !strcmp(network, "off"), boxed = box && !strcmp(box, "on");
    snprintf(mast_own_container, sizeof mast_own_container, "%s", container);
    alone = boxed;
    size_t root = root_of(program);
    if (boxed) {
        char path[PATH_MAX + 32];
        snprintf(own, sizeof own, "%s/.mast.own", container);
        mkdir(own, 0700);
        snprintf(path, sizeof path, "%s/translations", own);
        setenv("MAST_TRANSLATIONS", path, 1);
        snprintf(path, sizeof path, "%s/caches", own);
        mkdir(path, 0700);
        setenv("MAST_CACHES", path, 1);
    }
    // A process that another one started has its sandbox already, and can't have a second.
    int cut = without && !shut(), shuts = boxed && !closed();
    if (cut || shuts) {
        Text t = { 0 };
        say(&t, "(version 1)\n(allow default)\n");
        if (without) say(&t, no_network);
        if (boxed) {
            char path[PATH_MAX];
            say(&t, no_files);
            // Mast itself, which is all that it may start.
            snprintf(path, sizeof path, "%s/..", resources);
            char real[PATH_MAX];
            if (realpath(path, real)) {
                allow(&t, real, 0);
                say(&t, "(allow process-exec* (subpath \"");
                for (const char *c = real; *c; c++) { if (*c == '"' || *c == '\\') say(&t, "\\"); add(&t, c, 1); }
                say(&t, "\"))\n");
            }
            allow(&t, container, 1);
            // What add-ons for every program installed, which start.rt opens beside it.
            snprintf(path, sizeof path, "%s/../shared", container);
            allow(&t, path, 0);
            granted(&t, container);
            snprintf(path, sizeof path, "%s", program);
            if (root) path[root > 1 && root < sizeof path ? root - 1 : 1] = 0; else snprintf(path, sizeof path, ".");
            allow(&t, path, 1);
            allow(&t, work, 1);
            allow_in_home(&t, "Library/Logs/Mast", 1);
            for (size_t n = 0; n < 2; n++) if (confstr(n ? _CS_DARWIN_USER_CACHE_DIR : _CS_DARWIN_USER_TEMP_DIR, path, sizeof path)) allow(&t, path, 1);
            // What macOS's own libraries read of the user's.
            const char *read[] = { "Library/Fonts", "Library/Preferences", "Library/Keyboard Layouts", "Library/Input Methods", "Library/ColorSync", "Library/Audio", "Library/Spelling" };
            for (size_t i = 0; i < sizeof read / sizeof *read; i++) allow_in_home(&t, read[i], 0);
            // The folders and files that whoever started Mast names, as for caches elsewhere.
            for (char **e = environ; *e; e++) {
                char *value = strchr(*e, '=');
                if (value && value[1] == '/' && !strncmp(*e, "MAST_", 5) && strncmp(*e, "MAST_GAME_", 10) && strncmp(*e, "MAST_SET_", 9)) allow(&t, value + 1, 1);
            }
        }
        char *why = NULL;
        if (sandbox_init(t.at, 0, &why)) { if (why) { if (getenv("MAST_LOG")) fprintf(stderr, "mast: the Mac's sandbox: %s\n", why); sandbox_free_error(why); } }
        free(t.at);
    }
    offline = without;
    return (without && !shut() ? 1 : boxed && !closed() ? 2 : 0) | (int64_t)root << 8;
}
int64_t mast_offline(void) { return offline; }
// Whether this build carries no developer's certificate, as those that people build for themselves. The Keychain knows an app by its
// certificate, or without one by its very bytes, so that it would ask the user again after every build.
static int unsigned_build(void) {
    SecCodeRef self = NULL;
    SecStaticCodeRef still = NULL;
    CFDictionaryRef facts = NULL;
    uint32_t flags = kSecCodeSignatureAdhoc;
    if (SecCodeCopySelf(kSecCSDefaultFlags, &self) == errSecSuccess && SecCodeCopyStaticCode(self, kSecCSDefaultFlags, &still) == errSecSuccess &&
        SecCodeCopySigningInformation(still, kSecCSDefaultFlags, &facts) == errSecSuccess) {
        CFNumberRef n = CFDictionaryGetValue(facts, kSecCodeInfoFlags);
        if (n) CFNumberGetValue(n, kCFNumberSInt32Type, &flags);
    }
    if (facts) CFRelease(facts);
    if (still) CFRelease(still);
    if (self) CFRelease(self);
    return (flags & kSecCodeSignatureAdhoc) != 0;
}
// The key for the tags of translated code: 0 if the Keychain's counts, 1 if it is in `key` now, or -1. In the sandbox it is a file of
// the container, and for a build that nobody signed one of the user's that only they can read. Several processes may make it at once:
// the first one's stays.
int64_t mast_own_key(uint8_t *key) {
    char path[PATH_MAX + 32], made[PATH_MAX + 32], at[PATH_MAX];
    if (alone) snprintf(at, sizeof at, "%s", own);
    else {
        if (!unsigned_build()) return 0;
        const char *tests = getenv("MAST_TRANSLATIONS"), *home = getenv("HOME");
        if (tests && *tests) snprintf(at, sizeof at, "%s", tests);
        else {
            if (!home || !*home) return -1;
            snprintf(at, sizeof at, "%s/Library/Application Support/Mast", home);
        }
        mkdir(at, 0755);
    }
    snprintf(path, sizeof path, "%s/key", at);
    snprintf(made, sizeof made, "%s/key.%d", at, getpid());
    for (int tries = 0; tries < 2; tries++) {
        int f = open(path, O_RDONLY | O_NOFOLLOW);
        ssize_t n = f < 0 ? -1 : read(f, key, 32);
        if (f >= 0) close(f);
        if (n == 32) return 1;
        arc4random_buf(key, 32);
        f = open(made, O_WRONLY | O_CREAT | O_EXCL, 0600);
        if (f < 0) return -1;
        n = write(f, key, 32);
        close(f);
        if (n == 32) link(made, path);
        unlink(made);
    }
    return -1;
}
