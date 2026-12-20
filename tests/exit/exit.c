// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only

// M1's exit test: "A console x86-64 program prints and exits with the right code, from a container created in
// under 50 ms." exit PROGRAM, with MAST_CONTAINERS naming an empty folder.

#include <mach/mach_time.h>
#include <mast/mast.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

static double ms(uint64_t a, uint64_t b) { mach_timebase_info_data_t t; mach_timebase_info(&t); return (b - a) * (double)t.numer / t.denom / 1e6; }

static int run(const char *program, mast_container *c, const char *const *argv, char *text, size_t room, int *code) {
    mast_options o = {sizeof o, .container = c, .stdio = MAST_STDIO_PIPES};
    mast_process *p;
    if (mast_launch(program, argv, &o, &p) != MAST_OK) return 0;
    close(mast_process_stdio(p, 0));
    size_t n = 0; ssize_t got;
    while (n + 1 < room && (got = read(mast_process_stdio(p, 1), text + n, room - 1 - n)) > 0) n += got;
    text[n] = 0;
    close(mast_process_stdio(p, 1)); close(mast_process_stdio(p, 2));
    int ok = mast_wait(p, code) == MAST_OK;
    mast_release(p);
    return ok;
}

int main(int argc, char **argv) {
    const char *program = argv[1];
    mast_container *c = NULL;
    uint64_t start = mach_absolute_time();
    mast_status s = mast_container_for(program, &c);
    uint64_t made = mach_absolute_time();
    double took = ms(start, made);
    int pass = s == MAST_OK;
    printf("container %s, made in %.2f ms (under 50: %s)\n", pass ? mast_container_id(c) : mast_strerror(s), took, took < 50 ? "yes" : "no");
    pass = pass && took < 50;

    char text[256]; int code = -1;
    const char *const none[] = {NULL}, *one[] = {"x", NULL};
    int ran = run(program, c, none, text, sizeof text, &code);
    uint64_t ended = mach_absolute_time();
    printf("printed: %s", ran ? text : "(it didn't start)\n");
    printf("exit code %#x (42 wanted), from launch to exit %.1f ms\n", code, ms(made, ended));
    pass = pass && ran && !strcmp(text, "Hello from Windows, with 0 arguments.\r\n") && code == 42;
    ran = run(program, c, one, text, sizeof text, &code);
    printf("printed: %sexit code %#x (0xc0de0042 wanted)\n", ran ? text : "(it didn't start)\n", code);
    pass = pass && ran && !strcmp(text, "Hello from Windows, with 1 argument.\r\n") && (unsigned)code == 0xC0DE0042;
    if (c) { mast_container_delete(c); mast_container_free(c); }
    printf("M1 exit test: %s\n", pass ? "passed" : "FAILED");
    return !pass;
}
