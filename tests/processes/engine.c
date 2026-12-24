// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
// DLLs of a person's own engine for tests/processes/engines.sh. Built with -DDLL it is a d3d11.dll or a dxgi.dll that says who it
// is; as a d3d11.dll it also loads "d3d11.dll", which has to be the next engine's, and says whether that one is another. Without DLL it is
// the program: it loads each DLL that it is given and prints what that says.
#include <stdio.h>
#include <windows.h>
#ifdef DLL
__declspec(dllexport) const char *Who(void) {
    static char text[600];
    char own[MAX_PATH], next[MAX_PATH] = "none";
    HMODULE self = NULL, other = LoadLibraryA("d3d11.dll"), system = LoadLibraryA("C:\\Windows\\System32\\d3d11.dll");
    GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, (const char *)Who, &self);
    GetModuleFileNameA(self, own, sizeof own);
    int works = other && other != self && GetProcAddress(other, "D3D11CreateDevice") != NULL;
    snprintf(text, sizeof text, "%s, %s", DLL, other == self ? "itself" : works && system == other ? "over another" : other ? next : "no other");
    return text;
}
__declspec(dllexport) long D3D11CreateDevice(void) { return -1; }
#else
int main(int count, char **names) {
    for (int i = 1; i < count; i++) {
        HMODULE d = LoadLibraryA(names[i]);
        const char *(*who)(void) = d ? (void *)GetProcAddress(d, "Who") : NULL;
        printf("%s: %s\n", names[i], who ? who() : d ? "Mast's" : "none");
    }
    return 0;
}
#endif
