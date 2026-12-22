// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// The displays, however many the Mac has: what the functions say of them fits together.
#include <windows.h>

static void say(const char *format, ...) {
    char text[1000];
    DWORD did;
    va_list list;
    va_start(list, format);
    int n = wvsprintfA(text, format, list);
    va_end(list);
    WriteFile(GetStdHandle(STD_OUTPUT_HANDLE), text, n, &did, NULL);
}
static int count, primaries, bad;
static RECT around;
static void wrong(int ok, int line) { if (!ok) { bad++; say("wrong at line %d, display %d\n", line, count); } }
#define FITS(x) wrong(!!(x), __LINE__)
static BOOL CALLBACK each(HMONITOR m, HDC dc, LPRECT r, LPARAM data) {
    MONITORINFOEXA i;
    i.cbSize = sizeof i;
    FITS(GetMonitorInfoA(m, (MONITORINFO *)&i));
    FITS(EqualRect(&i.rcMonitor, r) && data == 7 && !dc);
    RECT both;
    FITS(IntersectRect(&both, &i.rcWork, &i.rcMonitor) && EqualRect(&both, &i.rcWork));
    if (i.dwFlags & MONITORINFOF_PRIMARY) {
        primaries++;
        FITS(!r->left && !r->top && r->right == GetSystemMetrics(SM_CXSCREEN) && r->bottom == GetSystemMetrics(SM_CYSCREEN));
        RECT work;
        FITS(SystemParametersInfoA(SPI_GETWORKAREA, 0, &work, 0) && EqualRect(&work, &i.rcWork));
    }
    POINT middle = { (r->left + r->right) / 2, (r->top + r->bottom) / 2 };
    FITS(MonitorFromPoint(middle, MONITOR_DEFAULTTONULL) == m && MonitorFromRect(r, MONITOR_DEFAULTTONULL) == m);
    // The same display by its name, its mode, and its place there.
    DISPLAY_DEVICEA d, its;
    d.cb = its.cb = sizeof d;
    FITS(EnumDisplayDevicesA(NULL, count, &d, 0) && !lstrcmpA(d.DeviceName, i.szDevice) && d.StateFlags & DISPLAY_DEVICE_ATTACHED_TO_DESKTOP);
    FITS(!(d.StateFlags & DISPLAY_DEVICE_PRIMARY_DEVICE) == !(i.dwFlags & MONITORINFOF_PRIMARY));
    FITS(EnumDisplayDevicesA(i.szDevice, 0, &its, 0) && !EnumDisplayDevicesA(i.szDevice, 1, &its, 0));
    DEVMODEA mode;
    mode.dmSize = sizeof mode;
    mode.dmDriverExtra = 0;
    FITS(EnumDisplaySettingsA(i.szDevice, ENUM_CURRENT_SETTINGS, &mode));
    FITS(mode.dmPosition.x == r->left && mode.dmPosition.y == r->top && mode.dmPelsWidth == (DWORD)(r->right - r->left) && mode.dmPelsHeight == (DWORD)(r->bottom - r->top));
    FITS(ChangeDisplaySettingsExA(i.szDevice, &mode, NULL, CDS_TEST, NULL) == DISP_CHANGE_SUCCESSFUL);
    UnionRect(&around, &around, r);
    count++;
    return TRUE;
}
static BOOL CALLBACK once(HMONITOR m, HDC dc, LPRECT r, LPARAM data) { ++*(int *)data; return FALSE; }

void start(void) {
    FITS(EnumDisplayMonitors(NULL, NULL, each, 7));
    say("displays %d, primary %d\n", count > 0, primaries);
    say("metrics %d, around all %d\n", GetSystemMetrics(SM_CMONITORS) == count,
        GetSystemMetrics(SM_XVIRTUALSCREEN) == around.left && GetSystemMetrics(SM_YVIRTUALSCREEN) == around.top
        && GetSystemMetrics(SM_CXVIRTUALSCREEN) == around.right - around.left && GetSystemMetrics(SM_CYVIRTUALSCREEN) == around.bottom - around.top);
    int n = 0;
    BOOL r = EnumDisplayMonitors(NULL, NULL, once, (LPARAM)&n);
    say("stopped %d after %d\n", r, n);
    DISPLAY_DEVICEA d;
    d.cb = sizeof d;
    say("one more %d\n", EnumDisplayDevicesA(NULL, count, &d, 0));
    // A place off them all: none, the primary, or the nearest, which is one of them.
    POINT off = { around.right + 5000, around.bottom + 5000 };
    HMONITOR closest = MonitorFromPoint(off, MONITOR_DEFAULTTONEAREST);
    MONITORINFO i;
    i.cbSize = sizeof i;
    say("off %d %d %d\n", MonitorFromPoint(off, MONITOR_DEFAULTTONULL) != NULL,
        MonitorFromPoint(off, MONITOR_DEFAULTTOPRIMARY) == MonitorFromPoint((POINT){ 0, 0 }, 0), closest && GetMonitorInfoA(closest, &i));
    SetLastError(0);
    r = GetMonitorInfoA((HMONITOR)(ULONG_PTR)0x1234, &i);
    say("no monitor %d, error %d\n", r, GetLastError());
    UINT32 paths = 0, modes = 0;
    LONG e = GetDisplayConfigBufferSizes(QDC_ONLY_ACTIVE_PATHS, &paths, &modes);
    static DISPLAYCONFIG_PATH_INFO path[16];
    static DISPLAYCONFIG_MODE_INFO mode[32];
    LONG q = QueryDisplayConfig(QDC_ONLY_ACTIVE_PATHS, &paths, path, &modes, mode, NULL);
    int fit = 0;
    for (UINT32 k = 0; k < paths && k < 16; k++) {
        DISPLAYCONFIG_SOURCE_DEVICE_NAME name;
        name.header.type = DISPLAYCONFIG_DEVICE_INFO_GET_SOURCE_NAME;
        name.header.size = sizeof name;
        name.header.adapterId = path[k].sourceInfo.adapterId;
        name.header.id = path[k].sourceInfo.id;
        DISPLAYCONFIG_SOURCE_MODE *m = &mode[path[k].sourceInfo.modeInfoIdx].sourceMode;
        DEVMODEW now;
        now.dmSize = sizeof now;
        now.dmDriverExtra = 0;
        fit += !DisplayConfigGetDeviceInfo(&name.header) && EnumDisplaySettingsW(name.viewGdiDeviceName, ENUM_CURRENT_SETTINGS, &now)
            && now.dmPosition.x == m->position.x && now.dmPosition.y == m->position.y && now.dmPelsWidth == m->width && now.dmPelsHeight == m->height;
    }
    say("configuration %d %d, paths %d, fit %d\n", e, q, paths == (UINT32)count, fit == count);
    // The screen's DC is the desktop's.
    HDC dc = GetDC(NULL);
    say("screen %d\n", WindowFromDC(dc) == GetDesktopWindow());
    ReleaseDC(NULL, dc);
    say("wrong %d\n", bad);
    ExitProcess(0);
}
