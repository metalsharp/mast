// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// Mast's own SDL2.dll, for a program that brings none: each of its parts starts, which needs the DLL's own start to have run and
// DirectInput's classes to be registered. No part opens a window or makes a sound.
#include <windows.h>
#include <stdio.h>
int main(void) {
    HMODULE m = LoadLibraryA("SDL2.dll");
    if (!m) { printf("no SDL2.dll: %lu\n", GetLastError()); return 1; }
    int (*init)(unsigned) = (int (*)(unsigned))(void *)GetProcAddress(m, "SDL_InitSubSystem");
    const char *(*why)(void) = (const char *(*)(void))(void *)GetProcAddress(m, "SDL_GetError");
    void (*quit)(void) = (void (*)(void))(void *)GetProcAddress(m, "SDL_Quit");
    static const struct { const char *name; unsigned bit; } parts[] = { { "timer", 1 }, { "audio", 0x10 }, { "video", 0x20 }, { "joystick", 0x200 }, { "haptic", 0x1000 }, { "controller", 0x2000 }, { "events", 0x4000 }, { "sensor", 0x8000 } };
    int failed = 0;
    for (int i = 0; i < 8; i++) if (init(parts[i].bit)) { printf("SDL's %s: %s\n", parts[i].name, why()); failed++; }
    quit();
    printf("sdl: done, %d failed\n", failed);
    return failed;
}
