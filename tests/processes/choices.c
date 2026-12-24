// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
// What tests/processes/choices.sh starts. `choices start PATH` starts another program and waits for it, as a launcher does; without that
// it says which Direct3D 11 there is.
#include <stdio.h>
#include <windows.h>
int main(int count, char **arguments) {
    if (count > 2) {
        STARTUPINFOA s = { sizeof s };
        PROCESS_INFORMATION p;
        char line[1024];
        snprintf(line, sizeof line, "\"%s\"", arguments[2]);
        for (int i = 3; i < count; i++) snprintf(line + strlen(line), sizeof line - strlen(line), " \"%s\"", arguments[i]);
        if (!CreateProcessA(arguments[2], line, NULL, NULL, TRUE, 0, NULL, NULL, &s, &p)) { printf("no start: %lu\n", GetLastError()); return 9; }
        WaitForSingleObject(p.hProcess, INFINITE);
        DWORD code = 9;
        GetExitCodeProcess(p.hProcess, &code);
        return (int)code;
    }
    HMODULE d = LoadLibraryA("d3d11.dll");
    int there = d && GetProcAddress(d, "D3D11CreateDevice");
    if (there) {
        HRESULT (WINAPI *create)(void *, int, HMODULE, UINT, void *, UINT, UINT, void **, void *, void **) = (void *)GetProcAddress(d, "D3D11CreateDevice");
        void *device = NULL;
        create(NULL, 1, NULL, 0, NULL, 0, 7, &device, NULL, NULL);
    }
    printf("Direct3D 11: %s\n", there ? "there" : "none");
    return there ? 0 : 3;
}
