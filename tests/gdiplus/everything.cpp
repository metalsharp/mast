// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// Every export by its name: it is there, and it survives being called with nothing, and with an object of another kind.
// names.h is a list of the names that run.sh makes of mingw's import library, with the bytes that a 32-bit function takes off
// the stack: called with just as many, it has to leave the stack as it was.
#include "test.h"
static const struct { const char *name; size_t bytes; } names[] = {
#include "names.h"
};
#ifdef _WIN64
using Any = UINT64(WINAPI *)(void *, UINT64, UINT64, UINT64, UINT64, UINT64, UINT64, UINT64, UINT64, UINT64, UINT64, UINT64, UINT64, UINT64);
static int call(FARPROC f, void *first, size_t) { return int(((Any)(void *)f)(first, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0)); }
#else
static int call(FARPROC f, void *first, size_t bytes) {
    int result, moved;
    // The arguments, the stack before the call kept in a register that functions leave alone, and how far it is off after it.
    __asm__ volatile("movl %%esp, %%ebx\n\t1: cmpl $4, %%ecx\n\tjle 2f\n\tpushl $0\n\tsubl $4, %%ecx\n\tjmp 1b\n\t2: pushl %%edx\n\tcall *%%esi\n\tmovl %%ebx, %%edx\n\tsubl %%esp, %%edx\n\tmovl %%ebx, %%esp"
        : "=a"(result), "=&d"(moved), "+c"(bytes) : "S"(f), "1"(first) : "ebx", "cc", "memory");
    return moved ? -1000 - moved : result;
}
#endif
int main() {
    HMODULE m = LoadLibraryW(L"gdiplus.dll"); int n = 0, accepted = 0;
    {
        Started s; GpMatrix *other = nullptr; GdipCreateMatrix(&other); GpBrush *brush = solid(0);
        for (auto [name, bytes] : names) {
            auto f = GetProcAddress(m, name); if (!f) { printf("  %s isn't there\n", name); failures++; continue; } n++; if (!strncmp(name, "Gdiplus", 7) || !strcmp(name, "GdipAlloc") || !strcmp(name, "GdipFree") || !strcmp(name, "GdipCreateHalftonePalette") || !strcmp(name, "GdipEmfToWmfBits") || !strcmp(name, "GdipCreateEffect")) continue;       // the last has a structure by value
            int a = call(f, nullptr, bytes); if (a < 0 || a > 21) { printf("  %s answers %d to nothing\n", name, a); failures++; } if (!a) { accepted++; printf("  %s accepts nothing\n", name); }
            bool of = strstr(name, "Matrix") && !strstr(name, "Get"), deletes = strstr(name, "Delete") || strstr(name, "Dispose"); void *wrong = of ? (void *)brush : (void *)other; if (!deletes && !strstr(name, "Get") && !strstr(name, "Create") && !strstr(name, "New") && !strstr(name, "Startup")) { a = call(f, wrong, bytes); if (a < 0 || a > 21) { printf("  %s answers %d to another kind\n", name, a); failures++; } }
        }
        BOOL one = FALSE; OK(GdipIsMatrixIdentity(other, &one)); CHECK(one); GdipDeleteBrush(brush); GdipDeleteMatrix(other);
    }
    printf("  %d functions\n", n); CHECK(n > 600); CHECK(accepted <= 3); return done("everything");
}
