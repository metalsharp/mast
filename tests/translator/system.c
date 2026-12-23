// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// The instructions that read what the kernel has in registers of its own, which any program may use: SGDT, SIDT, SLDT, STR and SMSW.
#include <windows.h>
#include <stdio.h>
#include <string.h>

static int checks, failed;
#define CHECK(x) do { checks++; if (!(x)) { failed++; printf("line %d: %s\n", __LINE__, #x); } } while (0)
int main(void) {
    unsigned char t[16];
    int size = sizeof(void *) + 2;
    unsigned short limit;
    ULONG_PTR base;
    memset(t, 0xCC, sizeof t); base = 0;
    __asm__ volatile("sgdt %0" : "+m"(t));
    memcpy(&limit, t, 2); memcpy(&base, t + 2, sizeof base);
    CHECK(limit == 0x57 && t[size] == 0xCC && t[size - 1] != 0xCC);
#ifdef _WIN64
    CHECK(base >> 47 == 0x1FFFF);       // the kernel's half
#endif
    memset(t, 0xCC, sizeof t); base = 0;
    __asm__ volatile("sidt %0" : "+m"(t));
    memcpy(&limit, t, 2);
    CHECK(limit == 0xFFF && t[size] == 0xCC);
    unsigned int whole = 0xAAAAAAAA; unsigned short half = 0xAAAA;
    __asm__ volatile("smsw %0" : "=r"(whole)); CHECK((whole & 0xFFFF) == 0x33);
    __asm__ volatile("smsw %0" : "=m"(half)); CHECK(half == 0x33);
    __asm__ volatile("str %0" : "=r"(whole)); CHECK(whole == 0x40);
    __asm__ volatile("str %0" : "=m"(half)); CHECK(half == 0x40);
    __asm__ volatile("sldt %0" : "=r"(whole)); CHECK(whole == 0);
    half = 0xAAAA; __asm__ volatile("sldt %0" : "=m"(half)); CHECK(half == 0);
    printf("system: %d checks, %d failed\n", checks, failed);
    return failed != 0;
}
