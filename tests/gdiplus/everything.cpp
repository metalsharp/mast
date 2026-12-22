// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// Every export by its name: it is there, and it survives being called with nothing, and with an object of another kind.
// names.h is a list of the names that run.sh makes of mingw's import library.
#include "test.h"
static const char *const names[] = {
#include "names.h"
};
int main() {
    HMODULE m = LoadLibraryW(L"gdiplus.dll"); using Any = UINT64(WINAPI *)(void *, UINT64, UINT64, UINT64, UINT64, UINT64, UINT64, UINT64, UINT64, UINT64, UINT64, UINT64, UINT64, UINT64); int n = 0, accepted = 0;
    {
        Started s; GpMatrix *other = nullptr; GdipCreateMatrix(&other); GpBrush *brush = solid(0);
        for (auto *name : names) {
            auto f = (Any)(void *)GetProcAddress(m, name); if (!f) { printf("  %s isn't there\n", name); failures++; continue; } n++; if (!strncmp(name, "Gdiplus", 7) || !strcmp(name, "GdipAlloc") || !strcmp(name, "GdipFree") || !strcmp(name, "GdipCreateHalftonePalette") || !strcmp(name, "GdipEmfToWmfBits") || !strcmp(name, "GdipCreateEffect")) continue;       // the last has a structure by value
            int a = int(f(nullptr, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0)); if (a < 0 || a > 21) { printf("  %s answers %d to nothing\n", name, a); failures++; } if (!a) { accepted++; printf("  %s accepts nothing\n", name); }
            bool of = strstr(name, "Matrix") && !strstr(name, "Get"), deletes = strstr(name, "Delete") || strstr(name, "Dispose"); void *wrong = of ? (void *)brush : (void *)other; if (!deletes && !strstr(name, "Get") && !strstr(name, "Create") && !strstr(name, "New") && !strstr(name, "Startup")) { a = int(f(wrong, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0)); if (a < 0 || a > 21) { printf("  %s answers %d to another kind\n", name, a); failures++; } }
        }
        BOOL one = FALSE; OK(GdipIsMatrixIdentity(other, &one)); CHECK(one); GdipDeleteBrush(brush); GdipDeleteMatrix(other);
    }
    printf("  %d functions\n", n); CHECK(n > 600); CHECK(accepted <= 3); return done("everything");
}
