// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// Whether an app in the App Sandbox can run Windows programs with Mast, and how. Built twice by run.sh: as a
// sandboxed app (PROBE_APP), and as the XPC service in that app's bundle (PROBE_SERVICE), which isn't sandboxed.
//
// The app tries, and prints a line for each:
//   direct   mast_launch from inside the sandbox; a grant of a file that the sandbox gives the app, which the
//            program reads, and of one it doesn't, which is refused;
//   denied   that the sandbox is in force: it can't open a file outside what it was given;
//   service  a launch by the XPC service, of a program with a file that the app hands over as an open
//            descriptor, which the service grants to the program's container by the descriptor's path alone;
//   refused  that the service grants nothing the app hasn't opened: a path alone gets no grant.

#import <Foundation/Foundation.h>
#include <xpc/xpc.h>
#include <dlfcn.h>
#include <fcntl.h>
#include <sys/param.h>
#include <unistd.h>
#include <mast.h>

static struct {
    mast_status (*launch)(const char *, const char *const[], const mast_options *, mast_process **);
    mast_status (*wait)(mast_process *, int *);
    int (*stdio)(mast_process *, int);
    void (*release)(mast_process *);
    const char *(*strerror)(mast_status);
    mast_status (*container_for)(const char *, mast_container **);
    mast_status (*container_grant)(mast_container *, const char *, mast_access, char *, size_t);
    void (*container_free)(mast_container *);
} mast;

static int load(void) {
    // The app's Frameworks: the service's bundle is in the app's Contents/XPCServices.
    NSString *fw = [[[NSBundle mainBundle] privateFrameworksPath] stringByAppendingPathComponent:@"mast.framework/mast"];
#ifdef PROBE_SERVICE
    fw = [[[[NSBundle mainBundle] bundlePath] stringByAppendingPathComponent:@"../../Frameworks/mast.framework/mast"] stringByStandardizingPath];
#endif
    void *h = dlopen([fw fileSystemRepresentation], RTLD_NOW);
    if (!h) { fprintf(stderr, "probe: %s\n", dlerror()); return 0; }
    mast.launch = dlsym(h, "mast_launch");
    mast.wait = dlsym(h, "mast_wait");
    mast.stdio = dlsym(h, "mast_process_stdio");
    mast.release = dlsym(h, "mast_release");
    mast.strerror = dlsym(h, "mast_strerror");
    mast.container_for = dlsym(h, "mast_container_for");
    mast.container_grant = dlsym(h, "mast_container_grant");
    mast.container_free = dlsym(h, "mast_container_free");
    return 1;
}

// Runs a program to its end; its output into `out`.
static mast_status run(const char *exe, const char *const *argv, mast_container *c, int *code, char *out, size_t room) {
    mast_options o = {sizeof o, .container = c, .stdio = MAST_STDIO_PIPES};
    mast_process *p = NULL;
    mast_status s = mast.launch(exe, argv, &o, &p);
    out[0] = 0;
    if (s != MAST_OK) return s;
    int fd = mast.stdio(p, 1);
    size_t got = 0;
    ssize_t n;
    while (fd >= 0 && got + 1 < room && (n = read(fd, out + got, room - 1 - got)) > 0) got += (size_t)n;
    out[got] = 0;
    s = mast.wait(p, code);
    mast.release(p);
    return s;
}

#ifdef PROBE_SERVICE
static void serve(xpc_connection_t peer) {
    xpc_connection_set_event_handler(peer, ^(xpc_object_t m) {
        if (xpc_get_type(m) != XPC_TYPE_DICTIONARY) return;
        xpc_object_t reply = xpc_dictionary_create_reply(m);
        const char *exe = xpc_dictionary_get_string(m, "exe");
        int fd = xpc_dictionary_dup_fd(m, "file");
        char path[MAXPATHLEN] = "", seen[1024] = "", out[4096] = "";
        mast_container *c = NULL;
        mast_status s = mast.container_for(exe, &c);
        // Only what the app could open: the path of its descriptor, which the sandbox let it have.
        if (s == MAST_OK && fd >= 0 && fcntl(fd, F_GETPATH, path) == 0)
            s = mast.container_grant(c, path, MAST_ACCESS_READ, seen, sizeof seen);
        else if (s == MAST_OK) s = MAST_INVALID_ARGUMENT;
        if (fd >= 0) close(fd);
        int code = -1;
        if (s == MAST_OK) {
            const char *argv[] = {"file", seen, NULL};
            s = run(exe, argv, c, &code, out, sizeof out);
        }
        if (c) mast.container_free(c);
        xpc_dictionary_set_int64(reply, "status", s);
        xpc_dictionary_set_int64(reply, "code", code);
        xpc_dictionary_set_string(reply, "output", out);
        xpc_connection_send_message(peer, reply);
        xpc_release(reply);
    });
    xpc_connection_resume(peer);
}
int main(void) {
    if (!load()) return 1;
    xpc_main(serve);
}
#else
static xpc_object_t ask(xpc_connection_t c, const char *exe, int fd) {
    xpc_object_t m = xpc_dictionary_create(NULL, NULL, 0);
    xpc_dictionary_set_string(m, "exe", exe);
    if (fd >= 0) xpc_dictionary_set_fd(m, "file", fd);
    xpc_object_t r = xpc_connection_send_message_with_reply_sync(c, m);
    xpc_release(m);
    return r;
}
int main(int argc, char **argv) {
    if (argc < 4 || !load()) { fprintf(stderr, "probe EXE GRANTED-FILE OTHER-FILE\n"); return 2; }
    const char *exe = argv[1], *granted = argv[2], *other = argv[3];
    setvbuf(stdout, NULL, _IONBF, 0);
    // From inside the sandbox.
    mast_container *c = NULL;
    char out[4096];
    int code = -1;
    mast_status s = mast.container_for(exe, &c);
    char seen[1024] = "";
    mast_status g = MAST_INVALID_ARGUMENT, outside = MAST_OK;
    if (s == MAST_OK) {
        const char *a[] = {"3", NULL};
        s = run(exe, a, c, &code, out, sizeof out);
        // A grant of what the sandbox gives the app, and of what it doesn't.
        g = mast.container_grant(c, granted, MAST_ACCESS_READ, seen, sizeof seen);
        char other_seen[1024];
        outside = mast.container_grant(c, other, MAST_ACCESS_READ, other_seen, sizeof other_seen);
    }
    printf("direct %s %d\n", s == MAST_OK ? "ok" : mast.strerror(s), code);
    if (g == MAST_OK) {
        int gcode = -1;
        const char *a[] = {"file", seen, NULL};
        g = run(exe, a, c, &gcode, out, sizeof out);
        printf("direct-grant %s %d ", g == MAST_OK ? "ok" : mast.strerror(g), gcode);
        for (const char *o = out; *o; o++) putchar(*o == '\n' ? '|' : *o);
        putchar('\n');
    } else printf("direct-grant %s\n", mast.strerror(g));
    printf("direct-outside %s\n", outside == MAST_OK ? "granted" : "refused");
    if (c) mast.container_free(c);
    int denied = open(other, O_RDONLY);
    printf("denied %s\n", denied < 0 ? "yes" : "no");
    if (denied >= 0) close(denied);
    // Through the service.
    xpc_connection_t conn = xpc_connection_create("framework.mast.probe.session", NULL);
    xpc_connection_set_event_handler(conn, ^(xpc_object_t e) { (void)e; });
    xpc_connection_resume(conn);
    int fd = open(granted, O_RDONLY);
    xpc_object_t r = ask(conn, exe, fd);
    if (fd >= 0) close(fd);
    if (xpc_get_type(r) == XPC_TYPE_DICTIONARY) {
        const char *o = xpc_dictionary_get_string(r, "output");
        mast_status got = (mast_status)xpc_dictionary_get_int64(r, "status");
        printf("service %s %lld ", got == MAST_OK ? "ok" : mast.strerror(got), xpc_dictionary_get_int64(r, "code"));
        for (; o && *o; o++) putchar(*o == '\n' ? '|' : *o);
        putchar('\n');
    } else printf("service unreachable %s\n", xpc_dictionary_get_string(r, XPC_ERROR_KEY_DESCRIPTION));
    xpc_release(r);
    r = ask(conn, exe, -1);
    printf("refused %s\n", xpc_get_type(r) == XPC_TYPE_DICTIONARY && xpc_dictionary_get_int64(r, "status") != MAST_OK ? "yes" : "no");
    xpc_release(r);
    return 0;
}
#endif
