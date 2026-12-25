// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// What a program shows outside its windows: its button of the taskbar, flashing, with a task's progress and a small icon, the
// display's ramp, and what it hears of the power; and streams on files. tests/gui/run.sh reads the host's log of the first.

#define COBJMACROS
#include <windows.h>
#include <initguid.h>
#include <shobjidl.h>
#include <shlwapi.h>
#include <stdio.h>

static int checks, failures;
#define CHECK(x, ...) do { checks++; if (!(x)) { failures++; printf("FAIL line %d: ", __LINE__); printf(__VA_ARGS__); printf(" (error %lu)\n", GetLastError()); } } while (0)
DEFINE_GUID(on_mains, 0x5D3E9A59, 0xE9D5, 0x4B00, 0xA6, 0xBD, 0xFF, 0x34, 0xFF, 0x51, 0x65, 0x48);
DEFINE_GUID(display_state, 0x6FE69556, 0x704A, 0x47A0, 0x8F, 0x24, 0xC2, 0x8D, 0x93, 0x6F, 0xDA, 0x47);

static int powers; static DWORD values[4]; static GUID asked[4];
static LRESULT CALLBACK proc(HWND h, UINT m, WPARAM w, LPARAM l) {
    if (m == WM_POWERBROADCAST && w == PBT_POWERSETTINGCHANGE) {
        POWERBROADCAST_SETTING *p = (POWERBROADCAST_SETTING *)l;
        if (powers < 4 && p->DataLength == 4) { asked[powers] = p->PowerSetting; values[powers++] = *(DWORD *)p->Data; }
        return TRUE;
    }
    return DefWindowProcW(h, m, w, l);
}
static void pump(void) { MSG m; while (PeekMessageW(&m, NULL, 0, 0, PM_REMOVE)) { TranslateMessage(&m); DispatchMessageW(&m); } }

static void streams(void) {
    IStream *s = NULL, *t = NULL; ULONG n = 0; char b[32] = ""; LARGE_INTEGER by; ULARGE_INTEGER at; STATSTG st;
    DeleteFileW(L"C:\\stream.bin");
    CHECK(SHCreateStreamOnFileEx(L"C:\\stream.bin", STGM_READWRITE, 0, FALSE, NULL, &s) == HRESULT_FROM_WIN32(ERROR_FILE_NOT_FOUND) && !s, "not there yet");
    CHECK(SHCreateStreamOnFileEx(L"C:\\stream.bin", STGM_READWRITE, FILE_ATTRIBUTE_NORMAL, TRUE, NULL, &s) == S_OK && s, "a new one");
    if (!s) return;
    CHECK(IStream_Write(s, "0123456789", 10, &n) == S_OK && n == 10, "Write");
    by.QuadPart = -4;
    CHECK(IStream_Seek(s, by, STREAM_SEEK_CUR, &at) == S_OK && at.QuadPart == 6, "Seek");
    CHECK(IStream_Read(s, b, 32, &n) == S_OK && n == 4 && !memcmp(b, "6789", 4), "Read: %lu", n);
    CHECK(IStream_Clone(s, &t) == S_OK && t, "Clone");
    by.QuadPart = 2;
    CHECK(IStream_Seek(t, by, STREAM_SEEK_SET, NULL) == S_OK && IStream_Write(t, "ab", 2, &n) == S_OK, "the copy's own place");
    CHECK(IStream_Read(s, b, 1, &n) == S_OK && n == 0, "the first's stays at the end");
    if (t) IStream_Release(t);
    at.QuadPart = 6;
    CHECK(IStream_SetSize(s, at) == S_OK, "SetSize");
    CHECK(IStream_Stat(s, &st, STATFLAG_DEFAULT) == S_OK && st.cbSize.QuadPart == 6 && st.type == STGTY_STREAM && st.pwcsName && !lstrcmpiW(st.pwcsName, L"C:\\stream.bin") && st.mtime.dwHighDateTime, "Stat");
    CoTaskMemFree(st.pwcsName);
    CHECK(IStream_Release(s) == 0, "gone");
    HANDLE h = CreateFileW(L"C:\\stream.bin", GENERIC_READ, 0, NULL, OPEN_EXISTING, 0, NULL); DWORD got = 0;
    CHECK(h != INVALID_HANDLE_VALUE && ReadFile(h, b, 32, &got, NULL) && got == 6 && !memcmp(b, "01ab45", 6), "the file: %lu", got);
    CloseHandle(h);
    CHECK(SHCreateStreamOnFileEx(L"C:\\stream.bin", STGM_READWRITE, 0, TRUE, NULL, &s) == HRESULT_FROM_WIN32(ERROR_FILE_EXISTS), "there already");
    CHECK(SHCreateStreamOnFileW(L"C:\\stream.bin", STGM_WRITE | STGM_CREATE, &s) == S_OK && s, "written anew");
    if (s) { CHECK(IStream_Stat(s, &st, STATFLAG_NONAME) == S_OK && st.cbSize.QuadPart == 0 && !st.pwcsName, "empty"); CHECK(FAILED(IStream_Read(s, b, 1, &n)), "only to write"); IStream_Release(s); }
}

/* A maximized window has the work area if it has a caption and all of the display if not: God of War Ragnarök takes its
   window's style away, gives it the display's rectangle and then maximizes it. */
static void maximized(void) {
    HWND h = CreateWindowExW(0, L"STATIC", L"maximized", WS_OVERLAPPEDWINDOW, 100, 100, 500, 400, NULL, NULL, GetModuleHandleW(NULL), NULL);
    MONITORINFO m = { sizeof m };
    RECT r, c;
    GetMonitorInfoW(MonitorFromWindow(h, MONITOR_DEFAULTTONEAREST), &m);
    ShowWindow(h, SW_SHOW);
    ShowWindow(h, SW_MAXIMIZE);
    GetWindowRect(h, &r);
    CHECK(IsZoomed(h) && EqualRect(&r, &m.rcWork), "maximized with a caption: %ld %ld %ld %ld", r.left, r.top, r.right, r.bottom);
    ShowWindow(h, SW_RESTORE);
    GetWindowRect(h, &r);
    CHECK(!IsZoomed(h) && r.left == 100 && r.right == 600 && r.bottom == 500, "restored: %ld %ld %ld %ld", r.left, r.top, r.right, r.bottom);
    SetWindowLongA(h, GWL_STYLE, 0);
    SetWindowPos(h, HWND_TOPMOST, m.rcMonitor.left, m.rcMonitor.top, m.rcMonitor.right - m.rcMonitor.left, m.rcMonitor.bottom - m.rcMonitor.top, SWP_FRAMECHANGED | SWP_NOACTIVATE);
    ShowWindow(h, SW_MAXIMIZE);
    GetWindowRect(h, &r);
    GetClientRect(h, &c);
    CHECK(IsZoomed(h) && EqualRect(&r, &m.rcMonitor), "maximized without a caption: %ld %ld %ld %ld", r.left, r.top, r.right, r.bottom);
    CHECK(c.right == m.rcMonitor.right && c.bottom == m.rcMonitor.bottom, "its client area: %ld x %ld", c.right, c.bottom);
    DestroyWindow(h);
}

int main(void) {
    WNDCLASSW c = { 0 }; c.lpfnWndProc = proc; c.lpszClassName = L"Dock"; c.hInstance = GetModuleHandleW(NULL);
    RegisterClassW(&c);
    HWND h = CreateWindowExW(0, L"Dock", L"Dock", WS_POPUP, 0, 0, 200, 100, NULL, NULL, c.hInstance, NULL);
    CoInitialize(NULL);
    streams();

    HPOWERNOTIFY a = RegisterPowerSettingNotification(h, &on_mains, DEVICE_NOTIFY_WINDOW_HANDLE), b = RegisterPowerSettingNotification(h, &display_state, DEVICE_NOTIFY_WINDOW_HANDLE);
    CHECK(a && b, "RegisterPowerSettingNotification");
    pump();
    SYSTEM_POWER_STATUS power;
    GetSystemPowerStatus(&power);
    CHECK(powers == 2 && IsEqualGUID(&asked[0], &on_mains) && values[0] == (power.ACLineStatus ? 0 : 1) && values[1] == 1, "the values now: %d, %lu, %lu", powers, values[0], values[1]);
    CHECK(UnregisterPowerSettingNotification(a) && UnregisterPowerSettingNotification(b), "and no more");

    FLASHWINFO f = { sizeof f, h, FLASHW_ALL | FLASHW_TIMERNOFG, 0, 0 };
    FlashWindowEx(&f);
    f.dwFlags = FLASHW_STOP;
    FlashWindowEx(&f);
    FlashWindow(h, TRUE);
    SetLastError(0);
    CHECK(!FlashWindow((HWND)0x1234, TRUE) && GetLastError() == ERROR_INVALID_WINDOW_HANDLE, "no window");

    ITaskbarList3 *t = NULL;
    CHECK(CoCreateInstance(&CLSID_TaskbarList, NULL, CLSCTX_INPROC_SERVER, &IID_ITaskbarList3, (void **)&t) == S_OK && t, "ITaskbarList3");
    if (t) {
        ITaskbarList3_HrInit(t);
        CHECK(ITaskbarList3_SetProgressState(t, h, TBPF_INDETERMINATE) == S_OK, "no end known");
        CHECK(ITaskbarList3_SetProgressValue(t, h, 30, 40) == S_OK, "three quarters");
        CHECK(ITaskbarList3_SetOverlayIcon(t, h, LoadIconW(NULL, (LPCWSTR)IDI_WARNING), L"!") == S_OK, "a small icon");
        CHECK(ITaskbarList3_SetProgressState(t, h, TBPF_ERROR) == S_OK, "an error");
        CHECK(ITaskbarList3_SetProgressValue(t, h, 0x4000000000000000ull, 0x8000000000000000ull) == S_OK, "a half, with large numbers");
        if (!GetEnvironmentVariableW(L"KEEP", NULL, 0)) {
            CHECK(ITaskbarList3_SetProgressState(t, h, TBPF_NOPROGRESS) == S_OK, "done");
            CHECK(ITaskbarList3_SetOverlayIcon(t, h, NULL, NULL) == S_OK, "without it");
        }
        CHECK(ITaskbarList3_SetProgressState(t, h, (TBPFLAG)0x100) == E_INVALIDARG, "no state");
        ITaskbarList3_Release(t);
    }

    WORD ramp[3][256], back[3][256]; HDC dc = GetDC(NULL);
    CHECK(GetDeviceGammaRamp(dc, ramp) && ramp[0][255] >= 0xFF00 && ramp[2][0] == 0, "GetDeviceGammaRamp");
    for (int i = 0; i < 256; i++) ramp[0][i] = ramp[1][i] = ramp[2][i] = (WORD)(i * 200);
    CHECK(SetDeviceGammaRamp(dc, ramp) && GetDeviceGammaRamp(dc, back) && !memcmp(ramp, back, sizeof ramp), "SetDeviceGammaRamp");
    ReleaseDC(NULL, dc);
    // In full screen it is the display's.
    MONITORINFO mi = { sizeof mi };
    GetMonitorInfoW(MonitorFromWindow(h, MONITOR_DEFAULTTOPRIMARY), &mi);
    SetWindowPos(h, HWND_TOP, 0, 0, mi.rcMonitor.right, mi.rcMonitor.bottom, SWP_SHOWWINDOW);
    for (int i = 0; i < 20; i++) { pump(); Sleep(20); }
    SetWindowPos(h, HWND_TOP, 10, 10, 200, 100, 0);
    for (int i = 0; i < 20; i++) { pump(); Sleep(20); }
    DestroyWindow(h);
    maximized();
    pump();
    printf("dock: %d checks, %d failures\n", checks, failures);
    return failures != 0;
}
