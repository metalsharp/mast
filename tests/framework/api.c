// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only

// Tests include/mast.h from the outside, as an app would use it: api PROGRAMS, the folder with the programs that
// `run.sh` built. MAST_CONTAINERS names an empty folder.

#include <dispatch/dispatch.h>
#include <mast/mast.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/xattr.h>
#include <time.h>
#include <unistd.h>

static int failures, checks;
#define CHECK(it) do { checks++; if (!(it)) { failures++; printf("api.c:%d: %s\n", __LINE__, #it); } } while (0)

static char *in(const char *folder, const char *name) { char *p; asprintf(&p, "%s/%s", folder, name); return p; }
static void copy(const char *from, const char *to) {
    FILE *a = fopen(from, "rb"), *b = fopen(to, "wb"); char buffer[65536]; size_t n;
    while ((n = fread(buffer, 1, sizeof buffer, a)) > 0) fwrite(buffer, 1, n, b);
    fclose(a); fclose(b);
}
// Runs a program and gives its exit code and what it wrote.
static int run(const char *program, const char *const argv[], mast_options *o, char *text, size_t room) {
    mast_options plain = {sizeof plain};
    if (!o) o = &plain;
    o->stdio = MAST_STDIO_PIPES;
    mast_process *p;
    mast_status s = mast_launch(program, argv, o, &p);
    if (s != MAST_OK) { printf("launch %s: %s\n", program, mast_strerror(s)); return -1; }
    close(mast_process_stdio(p, 0));
    size_t n = 0; ssize_t got;
    while (n + 1 < room && (got = read(mast_process_stdio(p, 1), text + n, room - 1 - n)) > 0) n += got;
    text[n] = 0;
    close(mast_process_stdio(p, 1)); close(mast_process_stdio(p, 2));
    int code = -1;
    CHECK(mast_wait(p, &code) == MAST_OK);
    mast_release(p);
    return code;
}

int main(int argc, char **argv) {
    const char *programs = argv[1];
    char *layers = in(programs, "layers.exe"), *exits = in(programs, "exits.exe"), *named = in(programs, "named.exe");
    char text[4096];
    mast_process *p = (void *)1;
    int code;

    // What isn't a program is refused before anything starts.
    CHECK(mast_launch(NULL, NULL, NULL, &p) == MAST_INVALID_ARGUMENT);
    CHECK(mast_launch(in(programs, "nothing.exe"), NULL, NULL, &p) == MAST_NOT_FOUND && p == NULL);
    CHECK(mast_launch(programs, NULL, NULL, &p) == MAST_NOT_A_PROGRAM);
    CHECK(mast_launch(argv[0], NULL, NULL, &p) == MAST_NOT_A_PROGRAM);
    for (int i = 0; i <= 10; i++) CHECK(strlen(mast_strerror(i)) > 10);

    // Looking changes nothing.
    mast_image_info info = {sizeof info};
    CHECK(mast_inspect(exits, &info) == MAST_OK && info.machine == 0x8664 && info.subsystem == 3 && !info.is_library && !info.company[0]);
    CHECK(!info.container_id[0] && !info.is_signed);
    CHECK(mast_inspect(named, &info) == MAST_OK && !strcmp(info.company, "Mast Tests") && !strcmp(info.product, "Named Program"));
    CHECK(strlen(info.container_id) == 32);
    mast_container **list; size_t count;
    CHECK(mast_container_list(&list, &count) == MAST_OK && count == 0);
    mast_container_list_free(list, count);

    // Exit codes have 32 bits, in both ways to wait.
    CHECK(run(exits, (const char *[]){"0", NULL}, NULL, text, sizeof text) == 0);
    CHECK(run(exits, (const char *[]){"3735928559", NULL}, NULL, text, sizeof text) == (int)0xDEADBEEF);
    CHECK(mast_launch(exits, (const char *[]){"77", NULL}, NULL, &p) == MAST_OK);
    dispatch_semaphore_t done = dispatch_semaphore_create(0);
    __block int seen = -1;
    CHECK(mast_wait_async(p, dispatch_get_global_queue(0, 0), ^(int it) { seen = it; dispatch_semaphore_signal(done); }) == MAST_OK);
    CHECK(mast_wait(p, &code) == MAST_OK && code == 77);
    CHECK(dispatch_semaphore_wait(done, dispatch_time(0, 5e9)) == 0 && seen == 77);
    CHECK(mast_wait(p, &code) == MAST_OK && code == 77);
    mast_release(p);
    // Ending one, and letting go of one that runs.
    CHECK(mast_launch(exits, (const char *[]){"sleep", NULL}, NULL, &p) == MAST_OK);
    mast_terminate(p);
    CHECK(mast_wait(p, &code) == MAST_OK && code == 1);
    mast_release(p);
    CHECK(mast_launch(exits, (const char *[]){"5", NULL}, NULL, &p) == MAST_OK);
    mast_release(p);

    // Arguments, variables and the folder arrive as they were.
    char folder[] = "/tmp/mast-api.XXXXXX";
    mkdtemp(folder);
    mast_options o = {sizeof o, .working_dir = folder, .env = (const char *[]){"FIRST=one", "SECOND=two words", NULL}};
    code = run(exits, (const char *[]){"show", "a b", "c\"d", "e\\", "", "\xC3\xA9", NULL}, &o, text, sizeof text);
    CHECK(code == 0 && !strcmp(text, "[a b]\n[c\"d]\n[e\\]\n[]\n[\xC3\xA9]\nE:\\\none\ntwo words\n"));
    if (failures) printf("%s", text);

    // Two folders are two containers, and one is the same each time.
    char *first = in(folder, "first"), *second = in(folder, "second");
    mkdir(first, 0755); mkdir(second, 0755);
    char *a = in(first, "layers.exe"), *b = in(second, "layers.exe");
    copy(layers, a); copy(layers, b);
    CHECK(run(a, (const char *[]){"first", NULL}, NULL, text, sizeof text) == 0); printf("%s", text);
    CHECK(run(a, (const char *[]){"again", NULL}, NULL, text, sizeof text) == 0); printf("%s", text);
    CHECK(run(b, (const char *[]){"first", NULL}, NULL, text, sizeof text) == 0); printf("%s", text);
    mast_container *c, *d;
    CHECK(mast_container_for(a, &c) == MAST_OK && mast_container_for(b, &d) == MAST_OK);
    CHECK(strcmp(mast_container_id(c), mast_container_id(d)) && !strcmp(mast_container_name(c), "layers.exe"));
    // It goes with the folder.
    char *moved = in(folder, "moved");
    rename(first, moved);
    CHECK(run(in(moved, "layers.exe"), (const char *[]){"again", NULL}, NULL, text, sizeof text) == 0);
    // A program that another one installed is in its container, and on its C:.
    char *inside = in(mast_container_path(c), "Program Files");
    mkdir(inside, 0755);
    char *tool = in(inside, "layers.exe");
    copy(layers, tool);
    CHECK(run(tool, (const char *[]){"again", NULL}, NULL, text, sizeof text) == 0);
    CHECK(run(tool, (const char *[]){"where", NULL}, NULL, text, sizeof text) == 0 && !strcmp(text, "C:\\Program Files\\layers.exe\r\n"));
    // The same product in two folders is one program.
    char *n1 = in(moved, "named.exe"), *n2 = in(second, "other.exe");
    copy(named, n1); copy(named, n2);
    mast_container *e, *f;
    CHECK(mast_container_for(n1, &e) == MAST_OK && mast_container_for(n2, &f) == MAST_OK && !strcmp(mast_container_id(e), mast_container_id(f)));
    CHECK(!strcmp(mast_container_name(e), "Named Program") && !strcmp(mast_container_id(e), info.container_id));

    // A container that a program uses stays. One that nothing uses goes, and the program starts afresh.
    o = (mast_options){sizeof o, .stdio = MAST_STDIO_PIPES};
    CHECK(mast_launch(in(moved, "layers.exe"), (const char *[]){"hold", NULL}, &o, &p) == MAST_OK);
    CHECK(read(mast_process_stdio(p, 1), text, 5) > 0);
    CHECK(mast_container_delete(c) == MAST_CONTAINER_IN_USE);
    mast_terminate(p); mast_wait(p, NULL); mast_release(p);
    CHECK(mast_container_delete(c) == MAST_OK && access(mast_container_path(c), F_OK) != 0);
    CHECK(run(in(moved, "layers.exe"), (const char *[]){"first", NULL}, NULL, text, sizeof text) == 0);
    CHECK(mast_container_open("../x", &c) == MAST_INVALID_ARGUMENT);

    // M1's budget for a new container is 50 ms. Each of these is for a folder that has none.
    double worst = 0, sum = 0;
    for (int i = 0; i < 100; i++) {
        char *at; asprintf(&at, "%s/new%d", folder, i);
        mkdir(at, 0755);
        char *program = in(at, "exits.exe");
        copy(exits, program);
        uint64_t start = clock_gettime_nsec_np(CLOCK_UPTIME_RAW);
        CHECK(mast_container_for(program, &c) == MAST_OK);
        double took = (clock_gettime_nsec_np(CLOCK_UPTIME_RAW) - start) / 1e6;
        sum += took; if (took > worst) worst = took;
        mast_container_free(c);
    }
    CHECK(worst < 50);
    printf("a new container takes %.2f ms on average and %.2f ms at worst, of 100\n", sum / 100, worst);

    mast_caps caps = {sizeof caps};
    CHECK(mast_capabilities(&caps) == MAST_OK && caps.pages_4k && caps.x86_ordering && caps.address_space);
    printf("framework: %d checks, %d failed\n", checks, failures);
    return failures != 0;
}
