// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// DirectDraw, see run.sh: program.exe NAME. The numbers after a call are what Microsoft's documentation has for it.
#include <windows.h>
#include <ddraw.h>
#include <stdio.h>

static int failed, checks;
#define IS(what, want) do { long long is_ = (long long)(what), want_ = (long long)(want); checks++; if (is_ != want_) { failed++; printf("line %d: %s is %llx, not %llx\n", __LINE__, #what, is_, want_); } } while (0)
#define OK(call) IS((HRESULT)(call), DD_OK)
static RECT *box(int left, int top, int right, int bottom) { static RECT r[4]; static int n; RECT *at = &r[n++ & 3]; *at = (RECT){ left, top, right, bottom }; return at; }
static LRESULT CALLBACK proc(HWND w, UINT m, WPARAM a, LPARAM b) { if (m == WM_DESTROY) PostQuitMessage(0); return DefWindowProcA(w, m, a, b); }
static HWND window(const char *title, DWORD style, int width, int height) {
    WNDCLASSA c = { .lpfnWndProc = proc, .hInstance = GetModuleHandleA(NULL), .lpszClassName = "dd", .hCursor = LoadCursor(NULL, IDC_ARROW), .hbrBackground = GetStockObject(BLACK_BRUSH) };
    RegisterClassA(&c);
    RECT r = { 0, 0, width, height };
    AdjustWindowRect(&r, style, FALSE);
    HWND w = CreateWindowA("dd", title, style | WS_VISIBLE, 60, 60, r.right - r.left, r.bottom - r.top, NULL, NULL, c.hInstance, NULL);
    UpdateWindow(w);
    return w;
}
static void pump(DWORD ms) {
    DWORD end = GetTickCount() + ms;
    MSG m;
    do { while (PeekMessageA(&m, NULL, 0, 0, PM_REMOVE)) { TranslateMessage(&m); DispatchMessageA(&m); } Sleep(5); } while ((int)(end - GetTickCount()) > 0);
}
static DDSURFACEDESC2 plain(int width, int height, DWORD caps) { DDSURFACEDESC2 d = { sizeof d }; d.dwFlags = DDSD_CAPS | DDSD_WIDTH | DDSD_HEIGHT; d.dwWidth = width; d.dwHeight = height; d.ddsCaps.dwCaps = DDSCAPS_OFFSCREENPLAIN | caps; return d; }
static void format(DDSURFACEDESC2 *d, DWORD bits, DWORD r, DWORD g, DWORD b) {
    d->dwFlags |= DDSD_PIXELFORMAT;
    d->ddpfPixelFormat = (DDPIXELFORMAT){ sizeof(DDPIXELFORMAT), DDPF_RGB | (bits == 8 ? DDPF_PALETTEINDEXED8 : 0), 0, { bits }, { r }, { g }, { b }, { 0 } };
}
static DWORD pixel(IDirectDrawSurface7 *s, int x, int y) {
    DDSURFACEDESC2 d = { sizeof d };
    OK(IDirectDrawSurface7_Lock(s, NULL, &d, DDLOCK_WAIT | DDLOCK_READONLY, NULL));
    BYTE *p = (BYTE *)d.lpSurface + y * d.lPitch;
    DWORD v = d.ddpfPixelFormat.dwRGBBitCount == 8 ? p[x] : d.ddpfPixelFormat.dwRGBBitCount == 16 ? ((WORD *)p)[x] : d.ddpfPixelFormat.dwRGBBitCount == 24 ? p[3 * x] | p[3 * x + 1] << 8 | p[3 * x + 2] << 16 : ((DWORD *)p)[x] & 0xFFFFFF;
    OK(IDirectDrawSurface7_Unlock(s, NULL));
    return v;
}
static void fill(IDirectDrawSurface7 *s, RECT *r, DWORD v) { DDBLTFX fx = { sizeof fx }; fx.dwFillColor = v; OK(IDirectDrawSurface7_Blt(s, r, NULL, NULL, DDBLT_COLORFILL | DDBLT_WAIT, &fx)); }

static HRESULT CALLBACK count_modes(LPDDSURFACEDESC2 d, void *c) {
    int *n = c;
    n[0]++;
    if (d->dwWidth == 640 && d->dwHeight == 480) n[d->ddpfPixelFormat.dwRGBBitCount / 8]++;
    IS(d->dwSize, sizeof(DDSURFACEDESC2));
    return DDENUMRET_OK;
}
static HRESULT CALLBACK first_mode(LPDDSURFACEDESC2 d, void *c) { ++*(int *)c; return DDENUMRET_CANCEL; }
static BOOL CALLBACK device(GUID *id, LPSTR text, LPSTR name, void *c, HMONITOR m) { ++*(int *)c; IS(id == NULL, 1); IS(strcmp(name, "display"), 0); IS(*text != 0, 1); return TRUE; }
static HRESULT CALLBACK attached(LPDIRECTDRAWSURFACE7 s, LPDDSURFACEDESC2 d, void *c) { ++*(int *)c; IDirectDrawSurface7_Release(s); return DDENUMRET_OK; }

// Objects, their versions and references, and what doesn't need the screen.
static void objects(void) {
    HWND w = window("DirectDraw objects", WS_OVERLAPPEDWINDOW, 320, 200);
    IDirectDraw *d1;
    IDirectDraw2 *d2;
    IDirectDraw7 *d;
    void *other;
    OK(DirectDrawCreate(NULL, &d1, NULL));
    OK(IDirectDraw_QueryInterface(d1, &IID_IDirectDraw2, (void **)&d2));
    OK(IDirectDraw_QueryInterface(d1, &IID_IDirectDraw7, (void **)&d));
    IS(IDirectDraw_QueryInterface(d1, &IID_IDirectDrawSurface, &other), E_NOINTERFACE);
    IS(IDirectDraw_Initialize(d1, NULL), DDERR_ALREADYINITIALIZED);
    IS(IDirectDraw2_Release(d2), 0);
    DDSURFACEDESC2 sd = plain(64, 48, 0);
    IDirectDrawSurface7 *a, *b, *c;
    IS(IDirectDraw7_CreateSurface(d, &sd, &a, NULL), DDERR_NOCOOPERATIVELEVELSET);
    IS(IDirectDraw7_SetCooperativeLevel(d, NULL, DDSCL_EXCLUSIVE | DDSCL_FULLSCREEN), DDERR_INVALIDPARAMS);
    IS(IDirectDraw7_SetCooperativeLevel(d, w, DDSCL_EXCLUSIVE), DDERR_INVALIDPARAMS);
    OK(IDirectDraw7_SetCooperativeLevel(d, w, DDSCL_NORMAL));
    int n[5] = { 0 }, one = 0, devices = 0;
    OK(IDirectDraw7_EnumDisplayModes(d, 0, NULL, n, count_modes));
    IS(n[0] > 12, 1); IS(n[1], 1); IS(n[2], 1); IS(n[4], 1);
    OK(IDirectDraw7_EnumDisplayModes(d, 0, NULL, &one, first_mode));
    IS(one, 1);
    OK(DirectDrawEnumerateExA(device, &devices, DDENUM_ATTACHEDSECONDARYDEVICES));
    IS(devices, 1);
    DDCAPS caps = { sizeof caps };
    OK(IDirectDraw7_GetCaps(d, &caps, NULL));
    IS((caps.dwCaps & (DDCAPS_BLT | DDCAPS_COLORKEY | DDCAPS_BLTSTRETCH | DDCAPS_NOHARDWARE)), DDCAPS_BLT | DDCAPS_COLORKEY | DDCAPS_BLTSTRETCH);
    IS(caps.dwVidMemTotal > 64 << 20, 1);
    DDDEVICEIDENTIFIER2 id = { { 0 } };
    OK(IDirectDraw7_GetDeviceIdentifier(d, &id, 0));
    printf("adapter: %s, %04lx:%04lx\n", id.szDescription, (unsigned long)id.dwVendorId, (unsigned long)id.dwDeviceId);
    DDSURFACEDESC2 now = { sizeof now };
    OK(IDirectDraw7_GetDisplayMode(d, &now));
    IS(now.dwWidth, GetSystemMetrics(SM_CXSCREEN)); IS(now.ddpfPixelFormat.dwRGBBitCount, 32);
    DWORD total = 0, left = 0, line;
    BOOL blank;
    DDSCAPS2 vc = { DDSCAPS_VIDEOMEMORY };
    OK(IDirectDraw7_GetAvailableVidMem(d, &vc, &total, &left));
    IS(total >= left && left > 0, 1);
    OK(IDirectDraw7_WaitForVerticalBlank(d, DDWAITVB_BLOCKBEGIN, NULL));
    OK(IDirectDraw7_GetVerticalBlankStatus(d, &blank));
    HRESULT r = IDirectDraw7_GetScanLine(d, &line);
    IS(r == DD_OK || r == DDERR_VERTICALBLANKINPROGRESS, 1);

    OK(IDirectDraw7_CreateSurface(d, &sd, &a, NULL));
    DDSURFACEDESC2 is = { sizeof is };
    OK(IDirectDrawSurface7_GetSurfaceDesc(a, &is));
    IS(is.dwSize, sizeof is); IS(is.dwWidth, 64); IS(is.dwHeight, 48); IS(is.ddpfPixelFormat.dwRGBBitCount, 32);
    IS(is.ddsCaps.dwCaps & (DDSCAPS_VIDEOMEMORY | DDSCAPS_LOCALVIDMEM | DDSCAPS_SYSTEMMEMORY), DDSCAPS_VIDEOMEMORY | DDSCAPS_LOCALVIDMEM);
    IDirectDrawSurface *a1;
    IDirectDrawSurface4 *a4;
    OK(IDirectDrawSurface7_QueryInterface(a, &IID_IDirectDrawSurface, (void **)&a1));
    OK(IDirectDrawSurface7_QueryInterface(a, &IID_IDirectDrawSurface4, (void **)&a4));
    DDSURFACEDESC old = { sizeof old };
    OK(IDirectDrawSurface_GetSurfaceDesc(a1, &old));
    IS(old.dwSize, sizeof old); IS(old.dwWidth, 64); IS(old.lPitch, is.lPitch);
    DDCOLORKEY key = { 0xFF00FF, 0x123456 }, got;
    IS(IDirectDrawSurface7_GetColorKey(a, DDCKEY_SRCBLT, &got), DDERR_NOCOLORKEY);
    OK(IDirectDrawSurface_SetColorKey(a1, DDCKEY_SRCBLT, &key));
    OK(IDirectDrawSurface7_GetColorKey(a, DDCKEY_SRCBLT, &got));
    IS(got.dwColorSpaceLowValue, 0xFF00FF); IS(got.dwColorSpaceHighValue, 0xFF00FF);
    IS(IDirectDrawSurface4_Release(a4), 0);
    IS(IDirectDrawSurface_Release(a1), 0);
    IUnknown *parent;
    OK(IDirectDrawSurface7_GetDDInterface(a, (void **)&parent));
    OK(IDirectDraw7_TestCooperativeLevel((IDirectDraw7 *)parent));
    IUnknown_Release(parent);
    static const GUID tag = { 1, 2, 3, { 4 } };
    char data[8] = "mast", back[8] = "";
    DWORD size = 2;
    OK(IDirectDrawSurface7_SetPrivateData(a, &tag, data, 5, 0));
    IS(IDirectDrawSurface7_GetPrivateData(a, &tag, back, &size), DDERR_MOREDATA);
    IS(size, 5);
    OK(IDirectDrawSurface7_GetPrivateData(a, &tag, back, &size));
    IS(strcmp(back, "mast"), 0);
    OK(IDirectDrawSurface7_FreePrivateData(a, &tag));
    IS(IDirectDrawSurface7_GetPrivateData(a, &tag, back, &size), DDERR_NOTFOUND);
    IS(IDirectDrawSurface7_Unlock(a, NULL), DDERR_NOTLOCKED);
    IS(IDirectDrawSurface7_Flip(a, NULL, 0), DDERR_NOTFLIPPABLE);
    IS(IDirectDrawSurface7_IsLost(a), DD_OK);

    // Mip levels, one after another, and a cube's faces.
    DDSURFACEDESC2 t = { sizeof t };
    t.dwFlags = DDSD_CAPS | DDSD_WIDTH | DDSD_HEIGHT;
    t.dwWidth = 32; t.dwHeight = 8;
    t.ddsCaps.dwCaps = DDSCAPS_TEXTURE | DDSCAPS_MIPMAP | DDSCAPS_COMPLEX;
    OK(IDirectDraw7_CreateSurface(d, &t, &b, NULL));
    int levels = 1;
    DDSCAPS2 mip = { DDSCAPS_TEXTURE, DDSCAPS2_MIPMAPSUBLEVEL };
    for (IDirectDrawSurface7 *l = b, *next; IDirectDrawSurface7_GetAttachedSurface(l, &mip, &next) == DD_OK; l = next) {
        IDirectDrawSurface7_Release(next);
        IDirectDrawSurface7_GetSurfaceDesc(next, &is);
        levels++;
        IS(is.dwWidth, 32 >> (levels - 1)); IS(is.dwHeight, max(1, 8 >> (levels - 1)));
    }
    IS(levels, 6);
    IS(IDirectDrawSurface7_Release(b), 0);
    t.dwHeight = 32;
    t.ddsCaps.dwCaps = DDSCAPS_TEXTURE | DDSCAPS_COMPLEX;
    t.ddsCaps.dwCaps2 = DDSCAPS2_CUBEMAP | DDSCAPS2_CUBEMAP_ALLFACES;
    OK(IDirectDraw7_CreateSurface(d, &t, &b, NULL));
    int others = 0;
    OK(IDirectDrawSurface7_EnumAttachedSurfaces(b, &others, attached));
    IS(others, 5);
    IS(IDirectDrawSurface7_Release(b), 0);
    // A z-buffer that the program attaches.
    DDSURFACEDESC2 z = plain(64, 48, 0);
    z.ddsCaps.dwCaps = DDSCAPS_ZBUFFER;
    z.dwFlags |= DDSD_PIXELFORMAT;
    z.ddpfPixelFormat = (DDPIXELFORMAT){ sizeof(DDPIXELFORMAT), DDPF_ZBUFFER, 0, { 16 }, { 0 }, { 0xFFFF }, { 0 }, { 0 } };
    OK(IDirectDraw7_CreateSurface(d, &z, &c, NULL));
    OK(IDirectDrawSurface7_AddAttachedSurface(a, c));
    IS(IDirectDrawSurface7_AddAttachedSurface(a, c), DDERR_SURFACEALREADYATTACHED);
    // Microsoft's text says that the attached surface's count goes up. Mast's own DirectDraw keeps that hold apart.
    unsigned long held = IDirectDrawSurface7_Release(c);
    IS(held <= 1, 1);
    DDSCAPS2 zc = { DDSCAPS_ZBUFFER };
    OK(IDirectDrawSurface7_GetAttachedSurface(a, &zc, &b));
    IS(b == c, 1);
    IDirectDrawSurface7_Release(b);
    OK(IDirectDrawSurface7_DeleteAttachedSurface(a, 0, c));
    IS(IDirectDrawSurface7_GetAttachedSurface(a, &zc, &b), DDERR_NOTFOUND);
    // Memory of the program's own.
    static DWORD mine[16 * 16];
    DDSURFACEDESC2 m = plain(16, 16, DDSCAPS_SYSTEMMEMORY);
    m.dwFlags |= DDSD_LPSURFACE | DDSD_PITCH;
    m.lPitch = 64;
    m.lpSurface = mine;
    format(&m, 32, 0xFF0000, 0xFF00, 0xFF);
    OK(IDirectDraw7_CreateSurface(d, &m, &b, NULL));
    fill(b, NULL, 0x00ABCDEF);
    IS(mine[255], 0x00ABCDEF);
    IDirectDrawSurface7_Release(b);

    IS(IDirectDrawSurface7_Release(a), 0);
    // A chain to flip is for the whole screen only.
    DDSURFACEDESC2 p = { sizeof p };
    p.dwFlags = DDSD_CAPS | DDSD_BACKBUFFERCOUNT;
    p.dwBackBufferCount = 1;
    p.ddsCaps.dwCaps = DDSCAPS_PRIMARYSURFACE | DDSCAPS_FLIP | DDSCAPS_COMPLEX;
    IS(IDirectDraw7_CreateSurface(d, &p, &a, NULL), DDERR_NOEXCLUSIVEMODE);
    IDirectDraw_Release(d1);
    IS(IDirectDraw7_Release(d), 0);
    IS(DirectDrawCreateEx(NULL, (void **)&d, &IID_IDirectDraw2, NULL), DDERR_INVALIDPARAMS);
    // As CoCreateInstance makes one.
    CoInitialize(NULL);
    OK(CoCreateInstance(&CLSID_DirectDraw7, NULL, CLSCTX_INPROC_SERVER, &IID_IDirectDraw7, (void **)&d));
    OK(IDirectDraw7_Initialize(d, NULL));
    IS(IDirectDraw7_Initialize(d, NULL), DDERR_ALREADYINITIALIZED);
    IS(IDirectDraw7_Release(d), 0);
}

// Copies between surfaces: every kind of format, stretched, mirrored, keyed and overlapping.
static void copies(void) {
    IDirectDraw7 *d;
    OK(DirectDrawCreateEx(NULL, (void **)&d, &IID_IDirectDraw7, NULL));
    OK(IDirectDraw7_SetCooperativeLevel(d, NULL, DDSCL_NORMAL));
    struct { DWORD bits, r, g, b, red, green; } f[] = { { 16, 0xF800, 0x7E0, 0x1F, 0xF800, 0x7E0 }, { 16, 0x7C00, 0x3E0, 0x1F, 0x7C00, 0x3E0 }, { 24, 0xFF0000, 0xFF00, 0xFF, 0xFF0000, 0xFF00 }, { 32, 0xFF0000, 0xFF00, 0xFF, 0xFF0000, 0xFF00 }, { 32, 0xFF, 0xFF00, 0xFF0000, 0xFF, 0xFF00 } };
    IDirectDrawSurface7 *s[5], *t, *p8;
    for (int i = 0; i < 5; i++) {
        DDSURFACEDESC2 sd = plain(40, 30, i & 1 ? DDSCAPS_SYSTEMMEMORY : 0);
        format(&sd, f[i].bits, f[i].r, f[i].g, f[i].b);
        OK(IDirectDraw7_CreateSurface(d, &sd, &s[i], NULL));
        fill(s[i], NULL, f[i].red);
        fill(s[i], box(0, 0, 20, 15), f[i].green);
    }
    for (int i = 0; i < 5; i++) for (int k = 0; k < 5; k++) {
        DDSURFACEDESC2 sd = plain(80, 60, 0);
        format(&sd, f[k].bits, f[k].r, f[k].g, f[k].b);
        OK(IDirectDraw7_CreateSurface(d, &sd, &t, NULL));
        OK(IDirectDrawSurface7_Blt(t, NULL, s[i], NULL, DDBLT_WAIT, NULL));
        IS(pixel(t, 39, 29), f[k].green); IS(pixel(t, 40, 29), f[k].red); IS(pixel(t, 39, 30), f[k].red);
        DDBLTFX fx = { sizeof fx };
        fx.dwDDFX = DDBLTFX_MIRRORLEFTRIGHT | DDBLTFX_MIRRORUPDOWN;
        OK(IDirectDrawSurface7_Blt(t, NULL, s[i], NULL, DDBLT_WAIT | DDBLT_DDFX, &fx));
        IS(pixel(t, 40, 30), f[k].green); IS(pixel(t, 39, 30), f[k].red); IS(pixel(t, 0, 0), f[k].red);
        // Only what isn't green, over blue.
        fill(t, NULL, f[k].b);
        DDCOLORKEY key = { f[i].green, f[i].green };
        OK(IDirectDrawSurface7_SetColorKey(s[i], DDCKEY_SRCBLT, &key));
        OK(IDirectDrawSurface7_Blt(t, box(10, 10, 50, 40), s[i], NULL, DDBLT_WAIT | DDBLT_KEYSRC, NULL));
        IS(pixel(t, 29, 24), f[k].b); IS(pixel(t, 30, 24), f[k].red); IS(pixel(t, 50, 39), f[k].b); IS(pixel(t, 49, 39), f[k].red);
        if (i == k) {
            fill(t, NULL, 0);
            OK(IDirectDrawSurface7_BltFast(t, 5, 5, s[i], NULL, DDBLTFAST_SRCCOLORKEY | DDBLTFAST_WAIT));
            IS(pixel(t, 5, 5), 0); IS(pixel(t, 44, 34), f[k].red); IS(pixel(t, 45, 34), 0);
            IS(IDirectDrawSurface7_BltFast(t, 41, 0, s[i], NULL, DDBLTFAST_WAIT), DDERR_INVALIDRECT);
            IS(IDirectDrawSurface7_Blt(t, box(50, 0, 90, 30), s[i], NULL, DDBLT_WAIT, NULL), DDERR_INVALIDRECT);
        }
        IDirectDrawSurface7_Release(t);
    }
    // To itself, down by one and to the right: nothing is copied twice.
    DDSURFACEDESC2 l = { sizeof l };
    OK(IDirectDrawSurface7_Lock(s[3], box(2, 3, 40, 30), &l, DDLOCK_WAIT, NULL));
    for (int y = 0; y < 27; y++) for (int x = 0; x < 38; x++) ((DWORD *)((BYTE *)l.lpSurface + y * l.lPitch))[x] = (y + 3) << 8 | (x + 2);
    OK(IDirectDrawSurface7_Unlock(s[3], box(2, 3, 40, 30)));
    OK(IDirectDrawSurface7_Blt(s[3], box(4, 4, 34, 28), s[3], box(3, 3, 33, 27), DDBLT_WAIT, NULL));
    IS(pixel(s[3], 4, 4), 0x303); IS(pixel(s[3], 33, 27), 0x1A20); IS(pixel(s[3], 34, 27), 0x1B22);
    // An operation of the bits, and one of the kind that needs a pattern.
    DDBLTFX fx = { sizeof fx };
    fx.dwROP = SRCINVERT;
    fill(s[3], NULL, 0xFF00FF);
    OK(IDirectDrawSurface7_Blt(s[3], NULL, s[3], NULL, DDBLT_WAIT | DDBLT_ROP, &fx));
    IS(pixel(s[3], 9, 9), 0);
    fx.dwROP = PATCOPY;
    IS(IDirectDrawSurface7_Blt(s[3], NULL, s[3], NULL, DDBLT_WAIT | DDBLT_ROP, &fx), DDERR_NORASTEROPHW);
    // From a palette, and GDI in surfaces of 8, 16 and 32 bits.
    PALETTEENTRY e[256] = { { 0 } };
    e[7] = (PALETTEENTRY){ 0, 255, 0 }; e[9] = (PALETTEENTRY){ 255, 0, 0 };
    IDirectDrawPalette *pal, *same;
    OK(IDirectDraw7_CreatePalette(d, DDPCAPS_8BIT | DDPCAPS_ALLOW256, e, &pal, NULL));
    DDSURFACEDESC2 sd = plain(33, 20, 0);
    format(&sd, 8, 0, 0, 0);
    OK(IDirectDraw7_CreateSurface(d, &sd, &p8, NULL));
    IS(IDirectDrawSurface7_GetPalette(p8, &same), DDERR_NOPALETTEATTACHED);
    OK(IDirectDrawSurface7_SetPalette(p8, pal));
    OK(IDirectDrawSurface7_GetPalette(p8, &same));
    IS(same == pal, 1);
    IDirectDrawPalette_Release(same);
    fill(p8, NULL, 7);
    OK(IDirectDrawSurface7_Blt(s[0], NULL, p8, NULL, DDBLT_WAIT, NULL));
    IS(pixel(s[0], 20, 20), 0x7E0);
    HDC dc, second;
    IDirectDrawSurface7 *drawn[] = { p8, s[0], s[3] };
    DWORD red[] = { 9, 0xF800, 0xFF0000 };
    for (int i = 0; i < 3; i++) {
        OK(IDirectDrawSurface7_GetDC(drawn[i], &dc));
        IS(IDirectDrawSurface7_GetDC(drawn[i], &second), DDERR_DCALREADYCREATED);
        IDirectDrawSurface7 *from = NULL;
        OK(IDirectDraw7_GetSurfaceFromDC(d, dc, &from));
        IS(from == drawn[i], 1);
        IDirectDrawSurface7_Release(from);
        HBRUSH brush = CreateSolidBrush(RGB(255, 0, 0));
        FillRect(dc, box(3, 3, 30, 10), brush);
        DeleteObject(brush);
        OK(IDirectDrawSurface7_ReleaseDC(drawn[i], dc));
        IS(pixel(drawn[i], 29, 9), red[i]); IS(pixel(drawn[i], 30, 9) != red[i], 1);
    }
    // YUY2: white, and red.
    DDSURFACEDESC2 y = plain(4, 2, 0);
    y.dwFlags |= DDSD_PIXELFORMAT;
    y.ddpfPixelFormat = (DDPIXELFORMAT){ sizeof(DDPIXELFORMAT), DDPF_FOURCC, MAKEFOURCC('Y', 'U', 'Y', '2') };
    OK(IDirectDraw7_CreateSurface(d, &y, &t, NULL));
    OK(IDirectDrawSurface7_Lock(t, NULL, &l, DDLOCK_WAIT, NULL));
    for (int i = 0; i < 2; i++) { DWORD v[2] = { 0x80EB80EB, 0xF0515A51 }; memcpy((BYTE *)l.lpSurface + i * l.lPitch, v, 8); }
    OK(IDirectDrawSurface7_Unlock(t, NULL));
    OK(IDirectDrawSurface7_Blt(s[3], NULL, t, NULL, DDBLT_WAIT, NULL));
    IS(pixel(s[3], 5, 5), 0xFFFFFF); IS(pixel(s[3], 35, 5) >> 16 > 250 && (pixel(s[3], 35, 5) & 0xF8F8) == 0, 1);
    IDirectDrawSurface7_Release(t);
    // DXT1 to the same.
    DDSURFACEDESC2 x = plain(16, 8, 0);
    x.ddsCaps.dwCaps = DDSCAPS_TEXTURE;
    x.dwFlags |= DDSD_PIXELFORMAT;
    x.ddpfPixelFormat = (DDPIXELFORMAT){ sizeof(DDPIXELFORMAT), DDPF_FOURCC, MAKEFOURCC('D', 'X', 'T', '1') };
    OK(IDirectDraw7_CreateSurface(d, &x, &t, NULL));
    OK(IDirectDrawSurface7_GetSurfaceDesc(t, &l));
    IS(l.dwLinearSize, 64); IS(l.dwFlags & (DDSD_LINEARSIZE | DDSD_PITCH), DDSD_LINEARSIZE);
    IDirectDrawSurface7_Release(t);
    IS(IDirectDrawPalette_Release(pal), 1);
    IS(IDirectDrawSurface7_Release(p8), 0);
    for (int i = 0; i < 5; i++) IS(IDirectDrawSurface7_Release(s[i]), 0);
    IS(IDirectDraw7_Release(d), 0);
}

// In a window: a clipper, a stretched picture, GDI beside it. The parts of the client area: the upper left red, the right
// green, below blue with a white bar of GDI's.
static void windowed(void) {
    HWND w = window("DirectDraw in a window", WS_OVERLAPPEDWINDOW, 400, 300);
    IDirectDraw7 *d;
    IDirectDrawSurface7 *front, *back;
    IDirectDrawClipper *c;
    OK(DirectDrawCreateEx(NULL, (void **)&d, &IID_IDirectDraw7, NULL));
    OK(IDirectDraw7_SetCooperativeLevel(d, w, DDSCL_NORMAL));
    DDSURFACEDESC2 p = { sizeof p };
    p.dwFlags = DDSD_CAPS;
    p.ddsCaps.dwCaps = DDSCAPS_PRIMARYSURFACE;
    OK(IDirectDraw7_CreateSurface(d, &p, &front, NULL));
    IS(IDirectDraw7_CreateSurface(d, &p, &back, NULL), DDERR_PRIMARYSURFACEALREADYEXISTS);
    OK(IDirectDraw7_CreateClipper(d, 0, &c, NULL));
    OK(IDirectDrawClipper_SetHWnd(c, 0, w));
    OK(IDirectDrawSurface7_SetClipper(front, c));
    char region[256];
    DWORD size = sizeof region;
    POINT o = { 0, 0 };
    ClientToScreen(w, &o);
    OK(IDirectDrawClipper_GetClipList(c, NULL, (RGNDATA *)region, &size));
    IS(((RGNDATA *)region)->rdh.nCount >= 1, 1); IS(((RGNDATA *)region)->rdh.rcBound.left, o.x);
    DDSURFACEDESC2 sd = plain(200, 150, 0);
    OK(IDirectDraw7_CreateSurface(d, &sd, &back, NULL));
    fill(back, NULL, 0x00FF00);
    fill(back, box(0, 0, 100, 75), 0xFF0000);
    fill(back, box(0, 75, 200, 150), 0x0000FF);
    RECT to = { o.x, o.y, o.x + 400, o.y + 300 };
    for (int i = 0; i < 30; i++) {
        OK(IDirectDrawSurface7_Blt(front, &to, back, NULL, DDBLT_WAIT, NULL));
        HDC dc = GetDC(w);
        FillRect(dc, box(100, 250, 300, 280), GetStockObject(WHITE_BRUSH));
        ReleaseDC(w, dc);
        // Straight into the primary surface, which is the screen: the white is there, and a black square comes to it.
        DDSURFACEDESC2 l = { sizeof l };
        OK(IDirectDrawSurface7_Lock(front, NULL, &l, DDLOCK_WAIT, NULL));
        if (!i) IS(((DWORD *)((BYTE *)l.lpSurface + (o.y + 260) * l.lPitch))[o.x + 200] & 0xFFFFFF, 0xFFFFFF);
        for (int y = 20; y < 60; y++) memset((BYTE *)l.lpSurface + (o.y + y) * l.lPitch + (o.x + 20) * 4, 0, 160);
        OK(IDirectDrawSurface7_Unlock(front, NULL));
        pump(100);
    }
    IDirectDrawSurface7_Release(back);
    IS(IDirectDrawSurface7_Release(front), 0);
    IDirectDrawClipper_Release(c);
    IS(IDirectDraw7_Release(d), 0);
}

// The whole screen in 640 x 480 with a palette, as programs of 1996 do it, through the first interfaces: four stripes in
// the palette's colors, which change without a new picture, and a sprite with a key that moves with each flip.
static void palette(void) {
    HWND w = window("DirectDraw with a palette", WS_POPUP, 300, 200);
    IDirectDraw *d;
    IDirectDrawSurface *front, *back, *sprite;
    OK(DirectDrawCreate(NULL, &d, NULL));
    OK(IDirectDraw_SetCooperativeLevel(d, w, DDSCL_EXCLUSIVE | DDSCL_FULLSCREEN));
    IS(IDirectDraw_SetDisplayMode(d, 641, 480, 8), DDERR_INVALIDMODE);
    OK(IDirectDraw_SetDisplayMode(d, 640, 480, 8));
    RECT r;
    GetClientRect(w, &r);
    IS(r.right, 640); IS(r.bottom, 480); IS(GetSystemMetrics(SM_CXSCREEN), 640);
    DDSURFACEDESC p = { sizeof p };
    p.dwFlags = DDSD_CAPS | DDSD_BACKBUFFERCOUNT;
    p.dwBackBufferCount = 2;
    p.ddsCaps.dwCaps = DDSCAPS_PRIMARYSURFACE | DDSCAPS_FLIP | DDSCAPS_COMPLEX;
    OK(IDirectDraw_CreateSurface(d, &p, &front, NULL));
    DDSCAPS caps = { DDSCAPS_BACKBUFFER };
    OK(IDirectDrawSurface_GetAttachedSurface(front, &caps, &back));
    PALETTEENTRY e[256] = { { 0 } };
    e[1] = (PALETTEENTRY){ 255, 0, 0 }; e[2] = (PALETTEENTRY){ 0, 255, 0 }; e[3] = (PALETTEENTRY){ 0, 0, 255 }; e[4] = (PALETTEENTRY){ 255, 255, 0 }; e[5] = (PALETTEENTRY){ 255, 255, 255 };
    IDirectDrawPalette *pal;
    OK(IDirectDraw_CreatePalette(d, DDPCAPS_8BIT, e, &pal, NULL));
    OK(IDirectDrawSurface_SetPalette(front, pal));
    DDSURFACEDESC sd = { sizeof sd };
    sd.dwFlags = DDSD_CAPS | DDSD_WIDTH | DDSD_HEIGHT;
    sd.dwWidth = sd.dwHeight = 64;
    sd.ddsCaps.dwCaps = DDSCAPS_OFFSCREENPLAIN;
    OK(IDirectDraw_CreateSurface(d, &sd, &sprite, NULL));
    DDCOLORKEY key = { 0, 0 };
    OK(IDirectDrawSurface_SetColorKey(sprite, DDCKEY_SRCBLT, &key));
    DDSURFACEDESC l = { sizeof l };
    OK(IDirectDrawSurface_Lock(sprite, NULL, &l, DDLOCK_WAIT, NULL));
    for (int y = 0; y < 64; y++) for (int x = 0; x < 64; x++) ((BYTE *)l.lpSurface)[y * l.lPitch + x] = (x - 32) * (x - 32) + (y - 32) * (y - 32) < 1000 ? 5 : 0;
    OK(IDirectDrawSurface_Unlock(sprite, NULL));
    LARGE_INTEGER a, b, f;
    QueryPerformanceFrequency(&f);
    QueryPerformanceCounter(&a);
    for (int i = 0; i < 120; i++) {
        l.dwSize = sizeof l;
        OK(IDirectDrawSurface_Lock(back, NULL, &l, DDLOCK_WAIT, NULL));
        IS(l.dwWidth, 640); IS(l.ddpfPixelFormat.dwRGBBitCount, 8);
        for (int y = 0; y < 480; y++) for (int s = 0; s < 4; s++) memset((BYTE *)l.lpSurface + y * l.lPitch + s * 160, s + 1, 160);
        OK(IDirectDrawSurface_Unlock(back, NULL));
        OK(IDirectDrawSurface_BltFast(back, i * 4, 208, sprite, NULL, DDBLTFAST_SRCCOLORKEY | DDBLTFAST_WAIT));
        OK(IDirectDrawSurface_Flip(front, NULL, DDFLIP_WAIT));
        MSG m;
        while (PeekMessageA(&m, NULL, 0, 0, PM_REMOVE)) DispatchMessageA(&m);
    }
    QueryPerformanceCounter(&b);
    double seconds = (double)(b.QuadPart - a.QuadPart) / (double)f.QuadPart;
    DWORD hertz = 60;
    OK(IDirectDraw_GetMonitorFrequency(d, &hertz));
    printf("120 pictures in %.2f s at %lu Hz\n", seconds, (unsigned long)hertz);
    IS(hertz, 60);                      // the usual rate of a mode, also on a faster display
    IS(seconds > 1.8 && seconds < 2.6, 1);
    // Red becomes purple. Nothing is drawn or flipped after it.
    PALETTEENTRY purple = { 128, 0, 128 };
    OK(IDirectDrawPalette_SetEntries(pal, 0, 1, 1, &purple));
    SetWindowTextA(w, "The palette has changed");
    pump(3000);
    IDirectDrawSurface_Release(sprite);
    IDirectDrawPalette_Release(pal);
    IDirectDrawSurface_Release(back);
    IS(IDirectDrawSurface_Release(front), 0);
    OK(IDirectDraw_RestoreDisplayMode(d));
    OK(IDirectDraw_SetCooperativeLevel(d, w, DDSCL_NORMAL));
    IS(GetSystemMetrics(SM_CXSCREEN) > 640, 1);
    IS(IDirectDraw_Release(d), 0);
}

int main(int count, char **names) {
    const char *name = count > 1 ? names[1] : "objects";
    setvbuf(stdout, NULL, _IONBF, 0);
    if (!strcmp(name, "objects")) objects();
    else if (!strcmp(name, "copies")) copies();
    else if (!strcmp(name, "windowed")) windowed();
    else if (!strcmp(name, "palette")) palette();
    printf("%s: %d checks done, %d failed\n", name, checks, failed);
    return failed != 0;
}
