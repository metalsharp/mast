// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only

// The order in which two threads see each other's plain loads and stores, which x86 promises and arm64 by itself doesn't.
//   own:   x = 1; a = y; b = x      beside  x = 2; y = 1      a = 1 and b = 1 leave x at 1
//   apart: x = 1; b = x; a = y      beside  x = 2; y = 1      nothing is ruled out, b is just never 0
//   pass:  x = 1; y = 1             beside  a = y; b = x      a = 1 gives b = 1
// In the first, a thread's store is read back after another load: b may come from the register that was stored only if nothing was
// loaded since. Each runs over many pairs of words, and the threads start each pair together, one of them a little later each time.
#include <windows.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#define PAIRS 8192
#define TURNS 60
typedef struct { _Alignas(64) volatile int x; _Alignas(64) volatile int y; } pair;
static pair pairs[PAIRS];
static volatile int seen[PAIRS][2];
static _Alignas(64) volatile LONG at[2][32];
static int kind;

static inline void meet(int me, LONG i) {
    at[me][0] = i + 1;
    while (at[!me][0] < i + 1) {}
    for (volatile int wait = me ? i & 31 : (i >> 5) & 7; wait; wait--) {}
}
static DWORD WINAPI one(void *nothing) {
    for (LONG i = 0; i < PAIRS; i++) {
        pair *p = &pairs[i];
        int a = 0, b = 0;
        meet(0, i);
        if (kind == 0) __asm__ volatile("movl $1, (%2)\n movl 64(%2), %0\n movl (%2), %1" : "=&r"(a), "=&r"(b) : "r"(p) : "memory");
        else if (kind == 1) __asm__ volatile("movl $1, (%2)\n movl (%2), %1\n movl 64(%2), %0" : "=&r"(a), "=&r"(b) : "r"(p) : "memory");
        else __asm__ volatile("movl 64(%2), %0\n movl (%2), %1" : "=&r"(a), "=&r"(b) : "r"(p) : "memory");
        seen[i][0] = a;
        seen[i][1] = b;
    }
    return 0;
}
static DWORD WINAPI other(void *nothing) {
    for (LONG i = 0; i < PAIRS; i++) {
        pair *p = &pairs[i];
        meet(1, i);
        __asm__ volatile("movl %1, (%0)\n movl $1, 64(%0)" : : "r"(p), "r"(kind == 2 ? 1 : 2) : "memory");
    }
    return 0;
}

int main(void) {
    static const char *names[] = {"own", "apart", "pass"};
    int bad = 0;
    for (kind = 0; kind < 3; kind++) {
        long wrong = 0, saw = 0;
        for (int turn = 0; turn < TURNS; turn++) {
            memset(pairs, 0, sizeof pairs);
            at[0][0] = at[1][0] = 0;
            HANDLE threads[] = {CreateThread(NULL, 0, one, NULL, 0, NULL), CreateThread(NULL, 0, other, NULL, 0, NULL)};
            WaitForMultipleObjects(2, threads, TRUE, INFINITE);
            CloseHandle(threads[0]);
            CloseHandle(threads[1]);
            for (int i = 0; i < PAIRS; i++) {
                int a = seen[i][0], b = seen[i][1];
                saw += a;
                wrong += kind == 0 ? b == 0 || (a == 1 && b == 1 && pairs[i].x == 2) : kind == 1 ? b == 0 : a == 1 && b == 0;
            }
        }
        printf("order: %s: %ld of %d saw the other thread, %ld wrongly\n", names[kind], saw, PAIRS * TURNS, wrong);
        bad |= wrong != 0;
    }
    return bad;
}
