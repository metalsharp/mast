// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// resized.exe: a thread waits while another translates 40,000 small blocks, which grows the table that translated code looks
// addresses up in. When it goes on, its indirect jumps must find their targets as fast as a new thread's do: the mask that it
// looks up with has to be the new one though it came back from the runtime straight into its translated code. Each of four
// targets lands at another place in the grown table, so that some of them move.
#include <windows.h>
#include <stdio.h>
#define BLOCKS 40000
#define STR1(a) #a
#define STR(a) STR1(a)
extern void fill(void);
__asm__(".text\n.balign 16\nfill:\n leaq 1f(%rip), %rax\n"
        ".rept " STR(BLOCKS) "\n1: addq $8, %rax\n jmp *%rax\n nop\n nop\n.endr\n1: ret\n");
#define LOOP(N, PAD) extern void loop##N(int); \
    __asm__(".text\n.balign 128\nloop" #N ":\n leaq target" #N "(%rip), %rax\n.balign 16\n.rept " #PAD "\n nop\n.endr\ntarget" #N \
            ":\n decl %ecx\n jz 1f\n jmp *%rax\n1: ret\n");
LOOP(0, 0) LOOP(4, 20) LOOP(8, 40) LOOP(12, 60)
static void (*const loops[4])(int) = { loop0, loop4, loop8, loop12 };
static HANDLE ready, done;
static LARGE_INTEGER freq;
static double after[4], fresh_times[4];

static double timed(void (*f)(int)) {
    LARGE_INTEGER a, b;
    double best = 1e9;
    f(500);
    for (int round = 0; round < 3; round++) {
        QueryPerformanceCounter(&a);
        f(1000000);
        QueryPerformanceCounter(&b);
        double ns = (double)(b.QuadPart - a.QuadPart) * 1e9 / freq.QuadPart / 1000000;
        if (ns < best) best = ns;
    }
    return best;
}
static DWORD WINAPI worker(void *unused) {
    for (int i = 0; i < 4; i++) timed(loops[i]);
    SetEvent(ready);
    WaitForSingleObject(done, INFINITE);
    for (int i = 0; i < 4; i++) after[i] = timed(loops[i]);
    return 0;
}
static DWORD WINAPI fresh(void *unused) {
    for (int i = 0; i < 4; i++) fresh_times[i] = timed(loops[i]);
    return 0;
}
int main(void) {
    QueryPerformanceFrequency(&freq);
    ready = CreateEventA(NULL, 0, 0, NULL);
    done = CreateEventA(NULL, 0, 0, NULL);
    HANDLE t = CreateThread(NULL, 0, worker, NULL, 0, NULL);
    if (!t || WaitForSingleObject(ready, 30000)) return 2;
    Sleep(40);
    fill();
    SetEvent(done);
    if (WaitForSingleObject(t, 60000)) return 3;
    HANDLE u = CreateThread(NULL, 0, fresh, NULL, 0, NULL);
    if (!u || WaitForSingleObject(u, 30000)) return 4;
    int slow = 0;
    for (int i = 0; i < 4; i++) {
        // On main one of them took about 30 times as long. Four times leaves room for a busy Mac.
        if (after[i] > 4 * fresh_times[i] + 1) slow++;
        printf("target %d: %.2f ns a jump after the table grew, %.2f on a new thread\n", i, after[i], fresh_times[i]);
    }
    printf(slow ? "failed: %d targets are slow after the table grew\n" : "resized: all targets as fast as on a new thread\n", slow);
    return slow != 0;
}
