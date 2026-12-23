// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
// For tests/processes/options.sh. As `start PROGRAM ARGUMENTS...` it starts another program and gives its exit code. Else it prints a line for
// each thing that a person can set for a game. With -DDLL it is a DLL that says that it is the game's own.
#include <stdio.h>
#include <string.h>
#include <windows.h>
#ifdef DLL
__declspec(dllexport) int Own(void) { return 1; }
#else
typedef LONG(WINAPI *get_version)(OSVERSIONINFOEXW *);
static LRESULT CALLBACK proc(HWND w, UINT m, WPARAM a, LPARAM b) { return DefWindowProcA(w, m, a, b); }
int main(int count, char **words) {
    if (count > 2 && !strcmp(words[1], "start")) {
        char line[1000] = "";
        for (int i = 2; i < count; i++) snprintf(line + strlen(line), sizeof line - strlen(line), "%s\"%s\"", i > 2 ? " " : "", words[i]);
        STARTUPINFOA start = { sizeof start };
        PROCESS_INFORMATION p;
        if (!CreateProcessA(words[2], line, NULL, NULL, FALSE, 0, NULL, NULL, &start, &p)) return 90;
        DWORD code = 91;
        WaitForSingleObject(p.hProcess, 50000);
        GetExitCodeProcess(p.hProcess, &code);
        return code;
    }
    char text[MAX_PATH] = "", *name;
    GetModuleFileNameA(NULL, text, sizeof text);
    name = strrchr(text, '\\');
    printf("program %s\narguments", name ? name + 1 : text);
    for (int i = 1; i < count; i++) printf(" [%s]", words[i]);
    static const char *const names[] = { "OPTION_A", "OPTION_B", "DXVK_TEST", "NUMBER_OF_PROCESSORS" };
    for (int i = 0; i < 4; i++) printf("\n%s=%s", names[i], GetEnvironmentVariableA(names[i], text, sizeof text) ? text : "");
    OSVERSIONINFOEXW v = { .dwOSVersionInfoSize = sizeof v };
    ((get_version)(void *)GetProcAddress(GetModuleHandleA("ntdll.dll"), "RtlGetVersion"))(&v);
    OSVERSIONINFOEXA a = { .dwOSVersionInfoSize = sizeof a };
    GetVersionExA((OSVERSIONINFOA *)&a);
    OSVERSIONINFOEXW least = { sizeof least, 6, 2 };
    ULONGLONG how = VerSetConditionMask(VerSetConditionMask(0, VER_MAJORVERSION, VER_GREATER_EQUAL), VER_MINORVERSION, VER_GREATER_EQUAL);
    printf("\nwindows %lu.%lu.%lu %d %ls, %lu.%lu.%lu %s, %lx, eight %d", v.dwMajorVersion, v.dwMinorVersion, v.dwBuildNumber, v.wServicePackMajor, v.szCSDVersion,
        a.dwMajorVersion, a.dwMinorVersion, a.dwBuildNumber, a.szCSDVersion, GetVersion(), VerifyVersionInfoW(&least, VER_MAJORVERSION | VER_MINORVERSION, how));
    SYSTEM_INFO s;
    GetSystemInfo(&s);
    printf("\ncores %lu %llx", s.dwNumberOfProcessors, (unsigned long long)s.dwActiveProcessorMask);
    DEVMODEA now = { .dmSize = sizeof now }, mode = { .dmSize = sizeof mode };
    EnumDisplaySettingsA(NULL, ENUM_CURRENT_SETTINGS, &now);
    int listed = 0;
    for (DWORD i = 0; EnumDisplaySettingsA(NULL, i, &mode); i++) if (mode.dmPelsWidth == now.dmPelsWidth && mode.dmPelsHeight == now.dmPelsHeight) listed = 1;
    printf("\nscreen %d x %d, %lu x %lu, listed %d", GetSystemMetrics(SM_CXSCREEN), GetSystemMetrics(SM_CYSCREEN), now.dmPelsWidth, now.dmPelsHeight, listed);
    static const char *const dlls[] = { "version.dll", "winhttp.dll", "own.dll", "winmm.dll", "kernel32.dll" };
    for (int i = 0; i < 5; i++) {
        HMODULE d = LoadLibraryA(dlls[i]);
        printf("\n%s %s", dlls[i], !d ? "none" : GetProcAddress(d, "Own") ? "the game's" : "Mast's");
    }
    snprintf(text, sizeof text, "%s", words[0]);
    GetModuleFileNameA(NULL, text, sizeof text);
    if ((name = strrchr(text, '\\'))) strcpy(name + 1, "winhttp.dll");
    HMODULE d = LoadLibraryA(text);
    printf("\nwinhttp.dll with its folder %s\n", !d ? "none" : GetProcAddress(d, "Own") ? "the game's" : "Mast's");
    if (count > 1 && !strcmp(words[count - 1], "window")) {
        WNDCLASSA c = { .lpfnWndProc = proc, .hInstance = GetModuleHandleA(NULL), .lpszClassName = "options" };
        RegisterClassA(&c);
        HWND w = CreateWindowA("options", "options", WS_OVERLAPPEDWINDOW | WS_VISIBLE, 100, 100, 800, 600, NULL, NULL, c.hInstance, NULL);
        HMODULE dll = LoadLibraryA("d3d9.dll");
        void *(WINAPI *create)(UINT) = dll ? (void *)GetProcAddress(dll, "Direct3DCreate9") : NULL;
        // IDirect3D9::CreateDevice is function 16, and D3DPRESENT_PARAMETERS has 56 or 64 bytes.
        void **d3d = create ? create(32) : NULL, **device = NULL;
        struct { UINT width, height, format, count; int many; DWORD quality; int effect; HWND window; BOOL windowed, depth; int depth_format; DWORD flags; UINT rate, interval; } p =
            { 0, 0, 0, 1, 0, 0, 1, w, TRUE, FALSE, 0, 0, 0, 0 };
        HRESULT r = d3d ? ((HRESULT(WINAPI *)(void *, UINT, int, HWND, DWORD, void *, void ***))((void ***)d3d)[0][16])(d3d, 0, 1, w, 0x40, &p, &device) : -1;
        MSG m;
        for (int i = 0; i < 50; i++) { while (PeekMessageA(&m, NULL, 0, 0, PM_REMOVE)) DispatchMessageA(&m); Sleep(10); }
        RECT at;
        GetWindowRect(w, &at);
        printf("window %lx: %ld x %ld\n", r, at.right - at.left, at.bottom - at.top);
    }
    fflush(stdout);
    return 0;
}
#endif
