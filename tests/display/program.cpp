// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only

// The display as a program sees and changes it: its modes and configuration, the window that covers it, frames that
// come and go, and layered windows, which run.sh photographs.
#define INITGUID
#include <windows.h>
#include <dxgi1_6.h>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

static int failures;
static void fail(const char *what, int line, long long is) { printf("  line %d: %s: %llx\n", line, what, is); failures++; }
#define CHECK(x) do { if (!(x)) fail(#x, __LINE__, 0); } while (0)
#define IS(x, y) do { long long a_ = (long long)(x), b_ = (long long)(y); if (a_ != b_) { printf("  line %d: %s is %llx, not %llx\n", __LINE__, #x, a_, b_); failures++; } } while (0)

static int changes, change_w, change_h;
static LRESULT CALLBACK proc(HWND w, UINT m, WPARAM wp, LPARAM lp) {
    if (m == WM_DISPLAYCHANGE) { changes++; change_w = LOWORD(lp); change_h = HIWORD(lp); }
    if (m == WM_ERASEBKGND) return 1;
    if (m == WM_PAINT) {
        PAINTSTRUCT p; HDC d = BeginPaint(w, &p);
        RECT r; GetClientRect(w, &r);
        HBRUSH b = CreateSolidBrush((COLORREF)GetWindowLongPtrW(w, GWLP_USERDATA));
        FillRect(d, &r, b); DeleteObject(b);
        // A white square in the corner far from the origin, where it is only if the size is right.
        RECT s = { r.right - 40, r.bottom - 40, r.right, r.bottom };
        FillRect(d, &s, (HBRUSH)GetStockObject(WHITE_BRUSH));
        EndPaint(w, &p);
        return 0;
    }
    return DefWindowProcW(w, m, wp, lp);
}
static void pump(DWORD ms) {
    for (DWORD end = GetTickCount() + ms; (int)(end - GetTickCount()) > 0;) {
        MSG m;
        while (PeekMessageW(&m, NULL, 0, 0, PM_REMOVE)) { TranslateMessage(&m); DispatchMessageW(&m); }
        Sleep(5);
    }
}
static HWND window(const wchar_t *title, DWORD ex, DWORD style, int x, int y, int cx, int cy, COLORREF c) {
    static bool made;
    if (!made) { WNDCLASSW k = {}; k.lpfnWndProc = proc; k.lpszClassName = L"display"; k.hCursor = LoadCursor(NULL, IDC_ARROW); RegisterClassW(&k); made = true; }
    HWND w = CreateWindowExW(ex, L"display", title, style & ~WS_VISIBLE, x, y, cx, cy, NULL, NULL, NULL, NULL);
    SetWindowLongPtrW(w, GWLP_USERDATA, (LONG_PTR)c);
    if (style & WS_VISIBLE) ShowWindow(w, SW_SHOW);
    return w;
}

static void modes() {
    DEVMODEW d = {}; d.dmSize = sizeof d;
    CHECK(EnumDisplaySettingsW(NULL, ENUM_CURRENT_SETTINGS, &d));
    IS(d.dmPelsWidth, GetSystemMetrics(SM_CXSCREEN)); IS(d.dmPelsHeight, GetSystemMetrics(SM_CYSCREEN)); IS(d.dmBitsPerPel, 32);
    CHECK(d.dmDisplayFrequency >= 24 && d.dmDisplayFrequency <= 480);
    CHECK((d.dmFields & (DM_PELSWIDTH | DM_PELSHEIGHT | DM_DISPLAYFREQUENCY | DM_BITSPERPEL)) == (DM_PELSWIDTH | DM_PELSHEIGHT | DM_DISPLAYFREQUENCY | DM_BITSPERPEL));
    int n = 0; DEVMODEW m = {}, small = {};
    for (m.dmSize = sizeof m; EnumDisplaySettingsW(L"\\\\.\\DISPLAY1", n, &m); n++) {
        CHECK(m.dmPelsWidth >= 320 && m.dmPelsHeight >= 200);
        if (m.dmPelsWidth == 1280 && m.dmPelsHeight == 720) small = m;
    }
    printf("modes: %d, now %lu x %lu at %lu\n", n, d.dmPelsWidth, d.dmPelsHeight, d.dmDisplayFrequency);
    CHECK(n > 3); CHECK(small.dmPelsWidth == 1280);
    DEVMODEA a = {}; a.dmSize = sizeof a;
    CHECK(EnumDisplaySettingsA(NULL, ENUM_CURRENT_SETTINGS, &a)); IS(a.dmPelsWidth, d.dmPelsWidth); IS(a.dmDisplayFrequency, d.dmDisplayFrequency);
    CHECK(!EnumDisplaySettingsW(L"\\\\.\\DISPLAY9", ENUM_CURRENT_SETTINGS, &m));

    HWND w = window(L"Modes", 0, WS_OVERLAPPEDWINDOW | WS_VISIBLE, 60, 60, 300, 200, RGB(0, 0, 255));
    DEVMODEW odd = small; odd.dmPelsWidth = 1234;
    IS(ChangeDisplaySettingsW(&odd, CDS_TEST), DISP_CHANGE_BADMODE);
    IS(ChangeDisplaySettingsW(&small, CDS_TEST | CDS_FULLSCREEN), DISP_CHANGE_SUCCESSFUL); IS(changes, 0);
    IS(ChangeDisplaySettingsExW(NULL, &small, NULL, CDS_FULLSCREEN, NULL), DISP_CHANGE_SUCCESSFUL);
    IS(changes, 1); IS(change_w, 1280); IS(change_h, 720);
    IS(GetSystemMetrics(SM_CXSCREEN), 1280); IS(GetSystemMetrics(SM_CYSCREEN), 720);
    MONITORINFO i = { sizeof i }; CHECK(GetMonitorInfoW(MonitorFromWindow(w, MONITOR_DEFAULTTOPRIMARY), &i)); IS(i.rcMonitor.right, 1280); IS(i.rcMonitor.bottom, 720);
    HDC s = GetDC(NULL); IS(GetDeviceCaps(s, HORZRES), 1280); IS(GetDeviceCaps(s, VERTRES), 720); ReleaseDC(NULL, s);
    CHECK(EnumDisplaySettingsW(NULL, ENUM_CURRENT_SETTINGS, &m)); IS(m.dmPelsWidth, 1280);
    CHECK(EnumDisplaySettingsW(NULL, ENUM_REGISTRY_SETTINGS, &m)); IS(m.dmPelsWidth, d.dmPelsWidth);
    IS(ChangeDisplaySettingsW(NULL, 0), DISP_CHANGE_SUCCESSFUL); IS(changes, 2); IS(change_w, d.dmPelsWidth);
    IS(GetSystemMetrics(SM_CXSCREEN), d.dmPelsWidth);
    DestroyWindow(w);

    UINT32 paths = 0, sizes = 0;
    IS(GetDisplayConfigBufferSizes(QDC_ONLY_ACTIVE_PATHS, &paths, &sizes), ERROR_SUCCESS);
    std::vector<DISPLAYCONFIG_PATH_INFO> p(paths); std::vector<DISPLAYCONFIG_MODE_INFO> q(sizes);
    IS(QueryDisplayConfig(QDC_ONLY_ACTIVE_PATHS, &paths, p.data(), &sizes, q.data(), NULL), ERROR_SUCCESS);
    CHECK(paths == (UINT32)GetSystemMetrics(SM_CMONITORS) && sizes == 2 * paths);
    auto &src = q[p[0].sourceInfo.modeInfoIdx]; auto &dst = q[p[0].targetInfo.modeInfoIdx];
    IS(src.infoType, DISPLAYCONFIG_MODE_INFO_TYPE_SOURCE); IS(src.sourceMode.width, d.dmPelsWidth); IS(src.sourceMode.height, d.dmPelsHeight); IS(src.sourceMode.pixelFormat, DISPLAYCONFIG_PIXELFORMAT_32BPP);
    IS(dst.infoType, DISPLAYCONFIG_MODE_INFO_TYPE_TARGET); IS(dst.targetMode.targetVideoSignalInfo.activeSize.cx, d.dmPelsWidth);
    IS(p[0].targetInfo.refreshRate.Numerator / p[0].targetInfo.refreshRate.Denominator, d.dmDisplayFrequency); CHECK(p[0].targetInfo.targetAvailable); CHECK(p[0].flags & DISPLAYCONFIG_PATH_ACTIVE);
    DISPLAYCONFIG_SOURCE_DEVICE_NAME name = {}; name.header = { DISPLAYCONFIG_DEVICE_INFO_GET_SOURCE_NAME, sizeof name, p[0].sourceInfo.adapterId, p[0].sourceInfo.id };
    IS(DisplayConfigGetDeviceInfo(&name.header), ERROR_SUCCESS); CHECK(!wcscmp(name.viewGdiDeviceName, L"\\\\.\\DISPLAY1"));
    DISPLAYCONFIG_TARGET_DEVICE_NAME target = {}; target.header = { DISPLAYCONFIG_DEVICE_INFO_GET_TARGET_NAME, sizeof target, p[0].targetInfo.adapterId, p[0].targetInfo.id };
    IS(DisplayConfigGetDeviceInfo(&target.header), ERROR_SUCCESS); CHECK(target.monitorFriendlyDeviceName[0]);
    WCHAR k[32];
    CHECK(GetKeyNameTextW(0x1E << 16, k, 32) == 1 && k[0] == 'A'); CHECK(GetKeyNameTextW(0x39 << 16, k, 32) && !wcscmp(k, L"Space")); CHECK(GetKeyNameTextW(0x148 << 16, k, 32) && !wcscmp(k, L"Up"));
    CHECK(GetKeyboardLayoutNameW(k) && !wcscmp(k, L"00000409"));
}

// A borderless window over the whole screen at 1280 x 720, then the frame again: run.sh takes a picture of each.
static void full() {
    DEVMODEW m = {}; m.dmSize = sizeof m; m.dmPelsWidth = 1280; m.dmPelsHeight = 720; m.dmFields = DM_PELSWIDTH | DM_PELSHEIGHT;
    HWND w = window(L"Full screen", 0, WS_OVERLAPPEDWINDOW | WS_VISIBLE, 100, 100, 500, 400, RGB(255, 0, 0));
    pump(300);
    RECT before, r; GetWindowRect(w, &before);
    IS(ChangeDisplaySettingsW(&m, CDS_FULLSCREEN), DISP_CHANGE_SUCCESSFUL);
    LONG style = GetWindowLongW(w, GWL_STYLE);
    SetWindowLongW(w, GWL_STYLE, (style & ~WS_OVERLAPPEDWINDOW) | WS_POPUP);
    SetWindowPos(w, HWND_TOP, 0, 0, 1280, 720, SWP_FRAMECHANGED);
    GetClientRect(w, &r); IS(r.right, 1280); IS(r.bottom, 720);
    printf("full: covers\n"); fflush(stdout);
    SetWindowTextW(w, L"Covers");
    pump(2500);
    GetWindowRect(w, &r); IS(r.left, 0); IS(r.right, 1280); IS(r.bottom, 720);
    IS(ChangeDisplaySettingsW(NULL, 0), DISP_CHANGE_SUCCESSFUL);
    SetWindowLongW(w, GWL_STYLE, style | WS_VISIBLE);
    SetWindowPos(w, HWND_TOP, before.left, before.top, before.right - before.left, before.bottom - before.top, SWP_FRAMECHANGED);
    pump(200);
    GetWindowRect(w, &r); IS(r.right - r.left, before.right - before.left); IS(r.bottom - r.top, before.bottom - before.top);
    GetClientRect(w, &r); CHECK(r.bottom < before.bottom - before.top);
    SetWindowTextW(w, L"Framed again");
    pump(2000);
    DestroyWindow(w);
}

// Windows goes by the client area: a window whose frame lies outside of the screen fills it, and so does one that is layered with
// nothing seen through it.
static void client(const wchar_t *title, DWORD ex, DWORD style) {
    DEVMODEW m = {}; m.dmSize = sizeof m; m.dmPelsWidth = 1280; m.dmPelsHeight = 720; m.dmFields = DM_PELSWIDTH | DM_PELSHEIGHT;
    IS(ChangeDisplaySettingsW(&m, CDS_FULLSCREEN), DISP_CHANGE_SUCCESSFUL);
    RECT r = { 0, 0, 1280, 720 };
    AdjustWindowRectEx(&r, style, FALSE, ex);
    HWND w = window(title, ex, style, 100, 100, 500, 400, RGB(255, 0, 0));
    if (ex & WS_EX_LAYERED) CHECK(SetLayeredWindowAttributes(w, 0, 255, LWA_ALPHA));
    ShowWindow(w, SW_SHOW);
    SetWindowPos(w, HWND_TOP, r.left, r.top, r.right - r.left, r.bottom - r.top, SWP_FRAMECHANGED);
    pump(2500);
    RECT now; GetWindowRect(w, &now); CHECK(EqualRect(&r, &now));
    GetClientRect(w, &now); IS(now.right, 1280); IS(now.bottom, 720);
    POINT p = { 0, 0 }; ClientToScreen(w, &p); IS(p.x, 0); IS(p.y, 0);
    ChangeDisplaySettingsW(NULL, 0);
    DestroyWindow(w);
}
static void outside() { client(L"Frame outside", 0, WS_OVERLAPPEDWINDOW); }
static void solid() { client(L"Solid", WS_EX_LAYERED, WS_POPUP); }

// As the Source engine does it: the window has the screen only while the program is in front.
static int comings, goings;
static void take_screen(HWND w) {
    DEVMODEW m = {}; m.dmSize = sizeof m; m.dmPelsWidth = 1280; m.dmPelsHeight = 720; m.dmFields = DM_PELSWIDTH | DM_PELSHEIGHT;
    IS(ChangeDisplaySettingsW(&m, CDS_FULLSCREEN), DISP_CHANGE_SUCCESSFUL);
    SetWindowPos(w, HWND_TOP, 0, 0, 1280, 720, SWP_FRAMECHANGED);
}
static WNDPROC before_switched;
static LRESULT CALLBACK switched_procedure(HWND w, UINT m, WPARAM a, LPARAM b) {
    if (m == WM_ACTIVATEAPP && !a) { goings++; ChangeDisplaySettingsW(NULL, 0); ShowWindow(w, SW_MINIMIZE); }
    if (m == WM_ACTIVATEAPP && a) { comings++; ShowWindow(w, SW_RESTORE); take_screen(w); }
    return CallWindowProcW(before_switched, w, m, a, b);
}
static void switched() {
    HWND w = window(L"Switched", 0, WS_POPUP | WS_VISIBLE, 0, 0, 500, 400, RGB(255, 0, 0));
    pump(300);
    take_screen(w);
    before_switched = (WNDPROC)SetWindowLongPtrW(w, GWLP_WNDPROC, (LONG_PTR)switched_procedure);
    SetWindowTextW(w, L"In front");
    // Longer than the script takes, whose pictures may be slow.
    pump(8500);
    RECT r; GetWindowRect(w, &r);
    IS(goings, 1); IS(comings, 1); CHECK(!IsIconic(w)); IS(r.left, 0); IS(r.right, 1280); IS(r.bottom, 720);
    ChangeDisplaySettingsW(NULL, 0);
    DestroyWindow(w);
}

// Green behind; in front a layered window whose left half is half see-through red, and whose right half isn't there.
static void layered() {
    HWND back = window(L"Behind", 0, WS_POPUP | WS_VISIBLE, 200, 200, 400, 300, RGB(0, 255, 0));
    HWND w = window(L"Layered", WS_EX_LAYERED, WS_POPUP, 250, 250, 200, 100, 0);
    BITMAPINFO i = {}; i.bmiHeader = { sizeof i.bmiHeader, 200, -100, 1, 32, BI_RGB };
    DWORD *px; HDC d = CreateCompatibleDC(NULL); HBITMAP b = CreateDIBSection(d, &i, DIB_RGB_COLORS, (void **)&px, NULL, 0); SelectObject(d, b);
    for (int n = 0; n < 20000; n++) px[n] = n % 200 < 100 ? 0x80800000 : 0;
    SIZE size = { 200, 100 }; POINT at = { 0, 0 }, to = { 250, 250 }; BLENDFUNCTION f = { AC_SRC_OVER, 0, 255, AC_SRC_ALPHA };
    CHECK(UpdateLayeredWindow(w, NULL, &to, &size, d, &at, 0, &f, ULW_ALPHA));
    ShowWindow(w, SW_SHOWNOACTIVATE);
    BYTE alpha; COLORREF key; DWORD flags;
    CHECK(!GetLayeredWindowAttributes(w, &key, &alpha, &flags));
    // One whose color is a hole: the white square of its corner stays.
    HWND k = window(L"Keyed", WS_EX_LAYERED, WS_POPUP, 460, 380, 100, 100, RGB(255, 0, 255));
    CHECK(SetLayeredWindowAttributes(k, RGB(255, 0, 255), 0, LWA_COLORKEY));
    CHECK(GetLayeredWindowAttributes(k, &key, &alpha, &flags)); IS(key, RGB(255, 0, 255)); IS(flags, LWA_COLORKEY);
    ShowWindow(k, SW_SHOWNOACTIVATE);
    printf("layered: shown\n"); fflush(stdout);
    pump(2500);
    DestroyWindow(w); DestroyWindow(k); DestroyWindow(back);
    DeleteDC(d); DeleteObject(b);
}

// user32 and DXGI speak of the same display: its adapter, its name, its place and its modes, also once the program has
// changed the mode, and whether it shows HDR.
static void adapter() {
    HMODULE m = LoadLibraryW(L"dxgi.dll");
    if (!m) { printf("adapter: no bridge has dxgi.dll\n"); return; }
    auto make = (HRESULT (WINAPI *)(REFIID, void **))GetProcAddress(m, "CreateDXGIFactory1");
    IDXGIFactory1 *f; IDXGIAdapter1 *a; IDXGIOutput *o; IDXGIOutput6 *o6;
    IS(make(IID_IDXGIFactory1, (void **)&f), S_OK); IS(f->EnumAdapters1(0, &a), S_OK); IS(a->EnumOutputs(0, &o), S_OK); IS(o->QueryInterface(IID_IDXGIOutput6, (void **)&o6), S_OK);
    if (failures) return;
    DXGI_ADAPTER_DESC1 d; IS(a->GetDesc1(&d), S_OK);
    DXGI_OUTPUT_DESC1 od; IS(o6->GetDesc1(&od), S_OK);
    UINT32 paths = 16, count = 32; DISPLAYCONFIG_PATH_INFO p[16]; DISPLAYCONFIG_MODE_INFO q[32];
    IS(QueryDisplayConfig(QDC_ONLY_ACTIVE_PATHS, &paths, p, &count, q, NULL), ERROR_SUCCESS);
    IS(d.AdapterLuid.LowPart, p[0].sourceInfo.adapterId.LowPart); IS(d.AdapterLuid.HighPart, p[0].sourceInfo.adapterId.HighPart);
    CHECK(!wcscmp(od.DeviceName, L"\\\\.\\DISPLAY1"));
    POINT at = { 1, 1 }; CHECK(od.Monitor == MonitorFromPoint(at, MONITOR_DEFAULTTOPRIMARY));
    IS(od.DesktopCoordinates.right, GetSystemMetrics(SM_CXSCREEN)); IS(od.DesktopCoordinates.bottom, GetSystemMetrics(SM_CYSCREEN));
    DISPLAYCONFIG_GET_ADVANCED_COLOR_INFO c = {}; c.header = { DISPLAYCONFIG_DEVICE_INFO_GET_ADVANCED_COLOR_INFO, sizeof c, p[0].targetInfo.adapterId, p[0].targetInfo.id };
    IS(DisplayConfigGetDeviceInfo(&c.header), ERROR_SUCCESS);
    IS(c.advancedColorEnabled, od.ColorSpace == DXGI_COLOR_SPACE_RGB_FULL_G2084_NONE_P2020);
    printf("adapter: %ls, HDR %d, %u bits\n", d.Description, (int)c.advancedColorEnabled, od.BitsPerColor);
    DEVMODEW s = {}; s.dmSize = sizeof s; s.dmPelsWidth = 1280; s.dmPelsHeight = 720; s.dmFields = DM_PELSWIDTH | DM_PELSHEIGHT;
    IS(ChangeDisplaySettingsW(&s, CDS_FULLSCREEN), DISP_CHANGE_SUCCESSFUL);
    IS(o->GetDesc((DXGI_OUTPUT_DESC *)&od), S_OK); IS(od.DesktopCoordinates.right, 1280);
    ChangeDisplaySettingsW(NULL, 0);
    o6->Release(); o->Release(); a->Release(); f->Release();
}

// Requests on pipes that are cancelled, or whose pipe goes, say so before the call returns.
static void pipes() {
    HANDLE p = CreateNamedPipeW(L"\\\\.\\pipe\\mast-cancel", PIPE_ACCESS_DUPLEX | FILE_FLAG_OVERLAPPED, PIPE_TYPE_BYTE, 2, 4096, 4096, 0, NULL);
    CHECK(p != INVALID_HANDLE_VALUE);
    OVERLAPPED o = {}; o.hEvent = CreateEventW(NULL, TRUE, FALSE, NULL); DWORD n;
    CHECK(!ConnectNamedPipe(p, &o)); IS(GetLastError(), ERROR_IO_PENDING);
    CHECK(!GetOverlappedResult(p, &o, &n, FALSE)); IS(GetLastError(), ERROR_IO_INCOMPLETE);
    CHECK(CancelIoEx(p, &o)); CHECK(!GetOverlappedResult(p, &o, &n, TRUE)); IS(GetLastError(), ERROR_OPERATION_ABORTED);
    CHECK(!CancelIoEx(p, &o)); IS(GetLastError(), ERROR_NOT_FOUND);
    // The cancelled one doesn't take the next one's client.
    CHECK(!ConnectNamedPipe(p, &o)); IS(GetLastError(), ERROR_IO_PENDING);
    HANDLE c = CreateFileW(L"\\\\.\\pipe\\mast-cancel", GENERIC_READ | GENERIC_WRITE, 0, NULL, OPEN_EXISTING, 0, NULL); CHECK(c != INVALID_HANDLE_VALUE);
    IS(WaitForSingleObject(o.hEvent, 2000), WAIT_OBJECT_0); CHECK(GetOverlappedResult(p, &o, &n, FALSE));
    char b1[8] = {}, b2[8] = {}; OVERLAPPED o2 = {}; o2.hEvent = CreateEventW(NULL, TRUE, FALSE, NULL);
    CHECK(!ReadFile(p, b1, 4, NULL, &o)); IS(GetLastError(), ERROR_IO_PENDING);
    CHECK(!ReadFile(p, b2, 4, NULL, &o2)); IS(GetLastError(), ERROR_IO_PENDING);
    CHECK(CancelIoEx(p, &o));
    CHECK(WriteFile(c, "data", 4, &n, NULL));
    IS(WaitForSingleObject(o2.hEvent, 3000), WAIT_OBJECT_0); CHECK(!memcmp(b2, "data", 4)); CHECK(!b1[0]);
    CHECK(!ReadFile(p, b1, 4, NULL, &o)); IS(GetLastError(), ERROR_IO_PENDING);
    CloseHandle(p);
    IS(WaitForSingleObject(o.hEvent, 0), WAIT_OBJECT_0); IS((DWORD)o.Internal, 0xC0000120);
    CHECK(!ReadFile(c, b1, 4, &n, NULL)); IS(GetLastError(), ERROR_BROKEN_PIPE);
    CHECK(CreateFileW(L"\\\\.\\pipe\\mast-cancel", GENERIC_READ, 0, NULL, OPEN_EXISTING, 0, NULL) == INVALID_HANDLE_VALUE);
    CloseHandle(c);
}

int main(int count, char **a) {
    static const struct { const char *name; void (*run)(); } all[] = { { "modes", modes }, { "full", full }, { "outside", outside }, { "solid", solid }, { "switched", switched }, { "layered", layered }, { "adapter", adapter }, { "pipes", pipes } };
    for (auto &t : all) if (count > 1 && !strcmp(a[1], t.name)) { t.run(); printf("%s: done, %d failed\n", t.name, failures); }
    return failures != 0;
}
