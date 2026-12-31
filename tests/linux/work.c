// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only

// What programs for the command line do: files, pipes, other processes, the next program in the same process, signals, threads and time.
#include <errno.h>
#include <fcntl.h>
#include <pthread.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

static int bad;
static void check(const char *what, int good) { if (!good) bad++; printf("%s %s\n", good ? "ok  " : "FAIL", what); fflush(stdout); }
static volatile sig_atomic_t heard;
static void hear(int number) { heard += number; }

static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
static long sum;
static void *count(void *unused) {
    for (int i = 0; i < 100000; i++) { pthread_mutex_lock(&lock); sum++; pthread_mutex_unlock(&lock); }
    return 0;
}

int main(int argc, char **argv) {
    char text[256], name[64];
    if (argc > 1 && !strcmp(argv[1], "again")) { printf("%s %s", argv[2], getenv("GIVEN")); return 41; }

    snprintf(name, sizeof name, "work.%d", getpid());
    int file = open(name, O_RDWR | O_CREAT | O_EXCL, 0640);
    struct stat s;
    check("a file is made", file >= 0 && write(file, "0123456789", 10) == 10 && !fstat(file, &s) && s.st_size == 10 && (s.st_mode & 0777) == 0640);
    char *seen = mmap(0, 4096, PROT_READ | PROT_WRITE, MAP_SHARED, file, 0);
    seen[3] = 'x';
    check("memory of a file is the file", pread(file, text, 10, 0) == 10 && !memcmp(text, "012x456789", 10));
    check("it goes", !unlink(name) && stat(name, &s) && errno == ENOENT);

    int ends[2];
    check("a pipe", !pipe(ends));
    pid_t child = fork();
    if (!child) {
        setenv("GIVEN", "variable", 1);
        dup2(ends[1], 1);
        close(ends[0]);
        execl(argv[0], argv[0], "again", "two words", (char *)0);
        _exit(1);
    }
    close(ends[1]);
    long got = 0, n;
    while ((n = read(ends[0], text + got, sizeof text - got - 1)) > 0) got += n;
    text[got] = 0;
    int how;
    check("another process runs the next program", waitpid(child, &how, 0) == child && WIFEXITED(how) && WEXITSTATUS(how) == 41);
    check("what it says comes through the pipe", !strcmp(text, "two words variable"));
    if (!(child = fork())) { *(volatile int *)8 = 1; _exit(0); }
    check("a fault ends one process alone", waitpid(child, &how, 0) == child && WIFSIGNALED(how) && WTERMSIG(how) == SIGSEGV);

    struct sigaction action = {.sa_handler = hear};
    sigaction(SIGUSR1, &action, 0);
    sigaction(SIGALRM, &action, 0);
    raise(SIGUSR1);
    check("a signal to itself", heard == SIGUSR1);
    if (!(child = fork())) { kill(getppid(), SIGUSR1); _exit(0); }
    while (waitpid(child, &how, 0) < 0 && errno == EINTR) {}
    check("one from another process", heard == 2 * SIGUSR1);
    alarm(1);
    struct timespec from, to, more = {5, 0};
    clock_gettime(CLOCK_MONOTONIC, &from);
    n = nanosleep(&more, &more);
    clock_gettime(CLOCK_MONOTONIC, &to);
    double took = to.tv_sec - from.tv_sec + (to.tv_nsec - from.tv_nsec) / 1e9;
    check("an alarm ends a sleep", n == -1 && errno == EINTR && took > 0.5 && took < 4 && heard == 2 * SIGUSR1 + SIGALRM);

    pthread_t threads[8];
    for (int i = 0; i < 8; i++) pthread_create(&threads[i], 0, count, 0);
    for (int i = 0; i < 8; i++) pthread_join(threads[i], 0);
    check("eight threads and a lock", sum == 800000);
    return bad != 0;
}
