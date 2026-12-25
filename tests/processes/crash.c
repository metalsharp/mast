// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// tests/processes/crash.c: a program that stops with an exception, for what crash.sh looks for in the report of it.

#define _WIN32_WINNT 0x0A00
#include <windows.h>
#include <string.h>

static DWORD WINAPI idle(void *p) { (void)p; Sleep(100000); return 0; }
#ifdef FAR_AWAY
// 21 MB before the place where it stops: an offset there has seven digits.
__asm__(".section .text$y, \"xr\"\n.space 0x1500000, 0xCC\n.text\n");
__attribute__((section(".text$z")))
#endif
__declspec(noinline) void third(int *volatile *p) { **p = 7; }
__declspec(noinline) void second(int *volatile *p) { third(p); Sleep(0); }
int main(int argc, char **argv) {
    CreateThread(NULL, 0, idle, NULL, 0, NULL);
    Sleep(20);
    if (argc > 1 && !strcmp(argv[1], "raise")) { ULONG_PTR with[3] = {1, 2, 0xABC}; RaiseException(0xE0001234, 0, 3, with); }
    int *volatile nowhere = (int *)0x44;
    second(&nowhere);
    return 0;
}
