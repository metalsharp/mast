// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// What d3d7.cpp, d3d6.cpp, d3d5.cpp and d3d3.cpp share: a window, DirectDraw with the interfaces of VERSION's time, a z-buffer,
// textures, and a scene that only looks right with a texture and depth:
//   a triangle with a red, a green and a blue corner, drawn first,
//   a wall of dark squares behind it, drawn after it, which must not cover it,
//   and a square with yellow squares that turns in the triangle, so that a half of it is in front and the other hidden.
// PROGRAM [FRAMES [full [BITS]]]: 500 frames in a window, or the whole screen at 640 x 480 with 16 bits a pixel.
#pragma once
#define WIN32_LEAN_AND_MEAN
#define INITGUID
#include <windows.h>
#include <ddraw.h>
#include <d3d.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>

#if VERSION == 7
typedef IDirectDraw7 Draw; typedef IDirectDrawSurface7 Surface; typedef DDSURFACEDESC2 Desc; typedef DDSCAPS2 Caps;
#elif VERSION == 6
typedef IDirectDraw4 Draw; typedef IDirectDrawSurface4 Surface; typedef DDSURFACEDESC2 Desc; typedef DDSCAPS2 Caps;
#elif VERSION == 5
typedef IDirectDraw2 Draw; typedef IDirectDrawSurface Surface; typedef DDSURFACEDESC Desc; typedef DDSCAPS Caps;
#else
typedef IDirectDraw Draw; typedef IDirectDrawSurface Surface; typedef DDSURFACEDESC Desc; typedef DDSCAPS Caps;
#endif

enum { WIDTH = 640, HEIGHT = 480, LOOK = 39, SIDE = 64 };
static HWND window;
static Draw *draw;
static Surface *primary, *back, *depth;
static bool full;
static int frames = 500, bits = 16;

[[noreturn]] static void failed(const char *what, long code) {
    printf("FAILED: %s: %08lx\n", what, (unsigned long)code);
    fflush(stdout);
    ExitProcess(1);
}
#define TRY(what) do { HRESULT result_ = (what); if (FAILED(result_)) failed(#what, result_); } while (0)

static LRESULT CALLBACK handle(HWND w, UINT m, WPARAM a, LPARAM b) {
    if (m == WM_DESTROY) PostQuitMessage(0);
    if (m == WM_ERASEBKGND) return 1;
    return DefWindowProcA(w, m, a, b);
}
static bool pump() {
    MSG m;
    while (PeekMessageA(&m, 0, 0, 0, PM_REMOVE)) {
        if (m.message == WM_QUIT) return false;
        TranslateMessage(&m);
        DispatchMessageA(&m);
    }
    return true;
}
template <typename T> static T zero() { T t; memset(&t, 0, sizeof t); return t; }
template <typename T> static T sized() { T t = zero<T>(); t.dwSize = sizeof t; return t; }

static Surface *surface(Desc &d, const char *what) {
    Surface *s = nullptr;
    HRESULT r = draw->CreateSurface(&d, &s, nullptr);
    if (FAILED(r) || !s) failed(what, r);
    return s;
}

static int seen_modes;
static HRESULT CALLBACK mode(Desc *d, void *context) {
    if (context != &seen_modes || d->dwSize != sizeof *d) failed("EnumDisplayModes gives something else", d->dwSize);
    if (d->dwWidth == WIDTH && d->dwHeight == HEIGHT && int(d->ddpfPixelFormat.dwRGBBitCount) == bits) seen_modes++;
    return DDENUMRET_OK;
}

// The window, DirectDraw, and what is shown and drawn to, with its z-buffer.
static void begin(int count, char **arguments) {
    if (count > 1) frames = atoi(arguments[1]);
    full = count > 2 && !strcmp(arguments[2], "full");
    if (count > 3) bits = atoi(arguments[3]);
    WNDCLASSA c = zero<WNDCLASSA>();
    c.lpfnWndProc = handle;
    c.hInstance = GetModuleHandleA(0);
    c.hCursor = LoadCursorA(0, (LPCSTR)IDC_ARROW);
    c.lpszClassName = "d3dold";
    RegisterClassA(&c);
    RECT r = { 0, 0, WIDTH, HEIGHT };
    DWORD style = full ? WS_POPUP : WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU;
    AdjustWindowRect(&r, style, FALSE);
    window = CreateWindowA("d3dold", "Direct3D", style | WS_VISIBLE, full ? 0 : 80, full ? 0 : 80, r.right - r.left, r.bottom - r.top, 0, 0, c.hInstance, 0);
    if (!window) failed("CreateWindow", GetLastError());
    pump();

#if VERSION == 7
    TRY(DirectDrawCreateEx(nullptr, (void **)&draw, IID_IDirectDraw7, nullptr));
#else
    IDirectDraw *first = nullptr;
    TRY(DirectDrawCreate(nullptr, &first, nullptr));
    TRY(first->QueryInterface(VERSION == 6 ? IID_IDirectDraw4 : VERSION == 5 ? IID_IDirectDraw2 : IID_IDirectDraw, (void **)&draw));
    first->Release();
#endif
    DDCAPS caps = sized<DDCAPS>();
    TRY(draw->GetCaps(&caps, nullptr));
    if (!(caps.dwCaps & DDCAPS_3D)) failed("DirectDraw says that there is no Direct3D", caps.dwCaps);
    TRY(draw->SetCooperativeLevel(window, full ? DDSCL_EXCLUSIVE | DDSCL_FULLSCREEN : DDSCL_NORMAL));

    Desc d = sized<Desc>();
    Caps wanted = zero<Caps>();
    if (full) {
        TRY(draw->EnumDisplayModes(0, nullptr, &seen_modes, mode));
        if (!seen_modes) failed("there is no such mode", bits);
#if VERSION == 3
        TRY(draw->SetDisplayMode(WIDTH, HEIGHT, bits));
#else
        TRY(draw->SetDisplayMode(WIDTH, HEIGHT, bits, 0, 0));
#endif
        d.dwFlags = DDSD_CAPS | DDSD_BACKBUFFERCOUNT;
        d.ddsCaps.dwCaps = DDSCAPS_PRIMARYSURFACE | DDSCAPS_FLIP | DDSCAPS_COMPLEX | DDSCAPS_3DDEVICE | DDSCAPS_VIDEOMEMORY;
        d.dwBackBufferCount = 1;
        primary = surface(d, "the primary surface with a back buffer");
        wanted.dwCaps = DDSCAPS_BACKBUFFER;
        TRY(primary->GetAttachedSurface(&wanted, &back));
    } else {
        d.dwFlags = DDSD_CAPS;
        d.ddsCaps.dwCaps = DDSCAPS_PRIMARYSURFACE;
        primary = surface(d, "the primary surface");
        IDirectDrawClipper *clipper = nullptr;
        TRY(draw->CreateClipper(0, &clipper, nullptr));
        TRY(clipper->SetHWnd(0, window));
        TRY(primary->SetClipper(clipper));
        clipper->Release();
        d = sized<Desc>();
        d.dwFlags = DDSD_CAPS | DDSD_WIDTH | DDSD_HEIGHT;
        d.ddsCaps.dwCaps = DDSCAPS_OFFSCREENPLAIN | DDSCAPS_3DDEVICE | DDSCAPS_VIDEOMEMORY;
        d.dwWidth = WIDTH;
        d.dwHeight = HEIGHT;
        back = surface(d, "the surface to draw to");
    }
    d = sized<Desc>();
    TRY(back->GetSurfaceDesc(&d));
    if (d.dwWidth != WIDTH || d.dwHeight != HEIGHT) failed("the back buffer has another size", d.dwWidth);
    bits = d.ddpfPixelFormat.dwRGBBitCount;
    d = sized<Desc>();
    d.dwWidth = WIDTH;
    d.dwHeight = HEIGHT;
    d.ddsCaps.dwCaps = DDSCAPS_ZBUFFER | DDSCAPS_VIDEOMEMORY;
#if VERSION >= 6
    d.dwFlags = DDSD_CAPS | DDSD_WIDTH | DDSD_HEIGHT | DDSD_PIXELFORMAT;
    d.ddpfPixelFormat.dwSize = sizeof d.ddpfPixelFormat;
    d.ddpfPixelFormat.dwFlags = DDPF_ZBUFFER;
    d.ddpfPixelFormat.dwZBufferBitDepth = 16;
    d.ddpfPixelFormat.dwZBitMask = 0xFFFF;
#else
    d.dwFlags = DDSD_CAPS | DDSD_WIDTH | DDSD_HEIGHT | DDSD_ZBUFFERBITDEPTH;
    d.dwZBufferBitDepth = 16;
#endif
    depth = surface(d, "the z-buffer");
    TRY(back->AddAttachedSurface(depth));
}

// The format of 5, 6 and 5 bits, found among those that the device says it has.
static DDPIXELFORMAT texture_format;
static void format(const DDPIXELFORMAT &f) {
    if ((f.dwFlags & (DDPF_RGB | DDPF_ALPHAPIXELS)) == DDPF_RGB && f.dwRGBBitCount == 16 && f.dwGBitMask == 0x7E0) texture_format = f;
}
#if VERSION >= 6
static HRESULT CALLBACK each_format(DDPIXELFORMAT *f, void *context) {
    if (context != &texture_format || f->dwSize != sizeof *f) failed("EnumTextureFormats gives something else", f->dwSize);
    format(*f);
    return D3DENUMRET_OK;
}
#else
static HRESULT CALLBACK each_format(DDSURFACEDESC *d, void *context) {
    if (context != &texture_format || d->dwSize != sizeof *d) failed("EnumTextureFormats gives something else", d->dwSize);
    format(d->ddpfPixelFormat);
    return D3DENUMRET_OK;
}
#endif

// Squares of two colors, in every one of the texture's `levels`.
static void paint(Surface *s, int levels, WORD one, WORD other) {
    Surface *level = s;
    level->AddRef();
    for (int side = SIDE; levels--; side /= 2) {
        Desc d = sized<Desc>();
        TRY(level->Lock(nullptr, &d, DDLOCK_WAIT, 0));
        if (int(d.dwWidth) != side) failed("a level has another size", d.dwWidth);
        for (int y = 0; y < side; y++) for (int x = 0; x < side; x++)
            ((WORD *)((char *)d.lpSurface + y * d.lPitch))[x] = (x * 4 / side + y * 4 / side) % 2 ? one : other;
        TRY(level->Unlock(nullptr));
        if (!levels) break;
        Caps next = zero<Caps>();
        next.dwCaps = DDSCAPS_TEXTURE | DDSCAPS_MIPMAP;
        Surface *smaller = nullptr;
        TRY(level->GetAttachedSurface(&next, &smaller));
        level->Release();
        level = smaller;
    }
    level->Release();
}
static Surface *texture(DWORD caps, int levels) {
    if (!texture_format.dwSize) failed("there is no texture format 565", 0);
    Desc d = sized<Desc>();
    d.dwFlags = DDSD_CAPS | DDSD_WIDTH | DDSD_HEIGHT | DDSD_PIXELFORMAT;
    d.dwWidth = d.dwHeight = SIDE;
    d.ddpfPixelFormat = texture_format;
    d.ddsCaps.dwCaps = DDSCAPS_TEXTURE | caps;
    if (levels > 1) {
        d.dwFlags |= DDSD_MIPMAPCOUNT;
        d.ddsCaps.dwCaps |= DDSCAPS_MIPMAP | DDSCAPS_COMPLEX;
        d.dwMipMapCount = levels;
    }
    return surface(d, "a texture");
}
enum : WORD { DARK = 0x2104, LILAC = 0x7BCF, YELLOW = 0xFFE0, WHITE = 0xFFFF };

// The scene, as Direct3D 3's D3DLVERTEX: a place, two colors and a place in the texture.
static D3DLVERTEX vertex(float x, float y, float z, DWORD color, float u, float v) {
    D3DLVERTEX a = zero<D3DLVERTEX>();
    a.x = x; a.y = y; a.z = z; a.color = 0xFF000000 | color; a.tu = u; a.tv = v;
    return a;
}
static D3DLVERTEX scene[11];
enum { TRIANGLE = 0, WALL = 3, SQUARE = 7 };        // the last two are strips
static void make_scene() {
    scene[0] = vertex(0, 1.2f, 3, 0xFF0000, 0, 0);
    scene[1] = vertex(1.4f, -1.1f, 3, 0x00FF00, 0, 0);
    scene[2] = vertex(-1.4f, -1.1f, 3, 0x0000FF, 0, 0);
    for (int i = 0; i < 4; i++) {
        float x = i & 1 ? 1.f : -1.f, y = i & 2 ? -1.f : 1.f;
        scene[WALL + i] = vertex(6 * x, 4.5f * y, 8, 0xFFFFFF, 4 * x, -3 * y);
        scene[SQUARE + i] = vertex(0.45f * x, 0.45f * y, 0, 0xFFFFFF, i & 1, i >> 1);
    }
}
static D3DMATRIX same() { D3DMATRIX m = zero<D3DMATRIX>(); m._11 = m._22 = m._33 = m._44 = 1; return m; }
static D3DMATRIX turned(int frame) {
    float a = frame * 0.785398f / float(LOOK);
    D3DMATRIX m = same();
    m._11 = cosf(a); m._13 = sinf(a); m._31 = -sinf(a); m._33 = cosf(a);
    m._42 = -0.35f; m._43 = 3;
    return m;
}
static D3DMATRIX seen() {
    D3DMATRIX m = zero<D3DMATRIX>();
    const float near_ = 0.5f, far_ = 10;
    m._11 = 1.5f; m._22 = 2; m._33 = far_ / (far_ - near_); m._34 = 1; m._43 = -near_ * far_ / (far_ - near_);
    return m;
}

// What was drawn, as the program can read it.
static Desc held;
static DWORD pixel(int x, int y) {
    const char *row = (const char *)held.lpSurface + y * held.lPitch;
    if (bits == 32) return ((const DWORD *)row)[x] & 0xFFFFFF;
    DWORD v = ((const WORD *)row)[x];
    return (v >> 11) * 255 / 31 << 16 | (v >> 5 & 63) * 255 / 63 << 8 | (v & 31) * 255 / 31;
}
static void expect(const char *what, int x, int y, int red_from, int red_to, int green_from, int green_to, int blue_from, int blue_to) {
    DWORD p = pixel(x, y);
    int r = p >> 16, g = p >> 8 & 255, b = p & 255;
    if (r < red_from || r > red_to || g < green_from || g > green_to || b < blue_from || b > blue_to) {
        printf("%s at %d, %d is %06lx\n", what, x, y, (unsigned long)p);
        failed(what, p);
    }
}
static void look() {
    held = sized<Desc>();
    TRY(back->Lock(nullptr, &held, DDLOCK_READONLY | DDLOCK_WAIT, 0));
    expect("the red corner", 320, 75, 180, 255, 0, 70, 0, 70);
    expect("the green corner", 520, 405, 0, 70, 180, 255, 0, 70);
    expect("the blue corner", 120, 405, 0, 70, 0, 70, 180, 255);
    expect("the near half of the square", 293, 290, 200, 255, 200, 255, 0, 255);
    expect("the triangle before the far half", 347, 290, 30, 160, 30, 160, 30, 160);
    int dark = 0, light = 0;
    for (int x = 4; x < WIDTH; x++) { int r = pixel(x, 20) >> 16; dark += r > 20 && r < 50; light += r > 100 && r < 140; }
    if (dark < 150 || light < 150) {
        printf("the wall is");
        for (int x = 20; x < WIDTH; x += 40) printf(" %06lx", (unsigned long)pixel(x, 20));
        printf("\n");
        failed("the wall has no squares", dark * 1000 + light);
    }
    TRY(back->Unlock(nullptr));
}

static void show() {
    if (full) { TRY(primary->Flip(nullptr, DDFLIP_WAIT)); return; }
    RECT r;
    GetClientRect(window, &r);
    MapWindowPoints(window, 0, (POINT *)&r, 2);
    TRY(draw->WaitForVerticalBlank(DDWAITVB_BLOCKBEGIN, 0));
    TRY(primary->Blt(&r, back, nullptr, DDBLT_WAIT, nullptr));
}
// Draws `frames` of them, looks at one, and says how many a second there were.
static double rate;
static void run(void (*frame)(int)) {
    LARGE_INTEGER unit, from, to;
    QueryPerformanceFrequency(&unit);
    QueryPerformanceCounter(&from);
    int first = 0, i = 0;
    for (; i < frames && pump(); i++) {
        frame(i);
        if (i == LOOK) look();
        show();
        // The first ones have shaders to make.
        if (i == LOOK) QueryPerformanceCounter(&from), first = i;
    }
    QueryPerformanceCounter(&to);
    if (to.QuadPart > from.QuadPart) rate = double(i - 1 - first) * unit.QuadPart / (to.QuadPart - from.QuadPart);
    if (i <= LOOK) failed("too few frames to look at one", i);
}
static int end() {
    DWORD hertz = 0;
    draw->GetMonitorFrequency(&hertz);
    if (full && hertz && rate > hertz * 1.1) failed("the flips are faster than the mode's refresh rate", long(rate));
    depth->Release();
    if (!full) back->Release();
    primary->Release();
    if (full) draw->RestoreDisplayMode();
    draw->SetCooperativeLevel(window, DDSCL_NORMAL);
    draw->Release();
    DestroyWindow(window);
    printf("ok: Direct3D %d drew %d frames %s, %d bits, %d-bit program, %d a second, the mode has %d Hz\n", VERSION, frames,
        full ? "on the whole screen" : "in a window", bits, int(sizeof(void *) * 8), int(rate + 0.5), int(hertz));
    return 0;
}
