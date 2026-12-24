// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// DirectDraw's interfaces and structures, from Microsoft's documentation of each, in all the versions that programs ask for:
// 1, 2, 4 and 7, and of surfaces 3 too.
#pragma once
#include "../common/windows.hpp"

struct RECT { LONG left, top, right, bottom; };
struct SIZE_ { LONG x, y; };
struct DDCOLORKEY { DWORD low, high; };
struct DDPIXELFORMAT { DWORD size, flags, fourcc, bits, r, g, b, a; };
struct DDSCAPS { DWORD caps; };
struct DDSCAPS2 { DWORD caps, caps2, caps3, caps4; };
struct DDSURFACEDESC {
    DWORD size, flags, height, width;
    LONG pitch;
    DWORD backs, mips, alpha, reserved;     // `mips` is also the depth of a z-buffer, or the refresh rate
    void *surface;
    DDCOLORKEY dest_overlay, dest_blt, src_overlay, src_blt;
    DDPIXELFORMAT format;
    DDSCAPS caps;
};
struct DDSURFACEDESC2 {
    DWORD size, flags, height, width;
    LONG pitch;
    DWORD backs, mips, alpha, reserved;
    void *surface;
    DDCOLORKEY dest_overlay, dest_blt, src_overlay, src_blt;
    DDPIXELFORMAT format;
    DDSCAPS2 caps;
    DWORD stage;
};
static_assert(sizeof(DDSURFACEDESC) == 120 && sizeof(DDSURFACEDESC2) == 136);
struct DDBLTFX {
    DWORD size, fx, rop, ddrop, angle, z_op, z_low, z_high, z_base, z_dest_bits;
    size_t z_dest;                          // a number or a surface, as the next ones
    DWORD z_src_bits;
    size_t z_src;
    DWORD edge_bits, edge, reserved, alpha_dest_bits;
    size_t alpha_dest;
    DWORD alpha_src_bits;
    size_t alpha_src;
    size_t fill;
    DDCOLORKEY dest_key, src_key;
};
struct DDCAPS {
    DWORD size, caps, caps2, key, fx, fx_alpha, palette, stereo, alpha_bits[6], z_bits, total, free, overlays, overlays_now, fourccs,
        align[5], rops[8], old_caps, overlay_stretch[6], reserved[3], svb[11], vsb[11], ssb[11], ports[2], svb2, nlvb[12];
    DDSCAPS2 surfaces;
};
static_assert(sizeof(DDCAPS) == 380);
struct DDDEVICEIDENTIFIER { char driver[512], text[512]; int64_t version; DWORD vendor, device, subsystem, revision; GUID id; };
struct DDDEVICEIDENTIFIER2 : DDDEVICEIDENTIFIER { DWORD whql; };
struct DDGAMMARAMP { WORD red[256], green[256], blue[256]; };
struct PALETTEENTRY { BYTE red, green, blue, flags; };
MBI_STRUCTURE(DDSURFACEDESC, "size:self flags:u32 height:u32 width:u32 pitch:i32 backs:u32 mips:u32 alpha:u32 reserved:u32 surface:ptr keys:u32*8 format:u32*8 caps:u32")
MBI_STRUCTURE(DDSURFACEDESC2, "size:self flags:u32 height:u32 width:u32 pitch:i32 backs:u32 mips:u32 alpha:u32 reserved:u32 surface:ptr keys:u32*8 format:u32*8 caps:u32*4 stage:u32")
MBI_STRUCTURE(DDBLTFX, "size:self fx:u32 rop:u32 ddrop:u32 angle:u32 z:u32*5 z_dest:size z_src_bits:u32 z_src:size edge:u32*3 alpha_dest_bits:u32 alpha_dest:size alpha_src_bits:u32 alpha_src:size fill:size keys:u32*4")

constexpr HRESULT dd(uint32_t code) { return hr(0x88760000 | code); }
constexpr HRESULT DD_OK = 0, DDERR_ALREADYINITIALIZED = dd(5), DDERR_CANNOTATTACHSURFACE = dd(10), DDERR_CANNOTDETACHSURFACE = dd(20), DDERR_INVALIDCAPS = dd(100), DDERR_INVALIDCLIPLIST = dd(110),
    DDERR_INVALIDMODE = dd(120), DDERR_INVALIDOBJECT = dd(130), DDERR_INVALIDPARAMS = E_INVALIDARG, DDERR_INVALIDPIXELFORMAT = dd(145), DDERR_INVALIDRECT = dd(150), DDERR_LOCKEDSURFACES = dd(160),
    DDERR_NOCLIPLIST = dd(205), DDERR_NOCOOPERATIVELEVELSET = dd(212), DDERR_NOCOLORKEY = dd(215), DDERR_NOEXCLUSIVEMODE = dd(225), DDERR_NOTFOUND = dd(255), DDERR_NOOVERLAYHW = dd(260), DDERR_NORASTEROPHW = dd(280),
    DDERR_NOZBUFFERHW = dd(290), DDERR_SURFACEALREADYATTACHED = dd(410), DDERR_SURFACEBUSY = dd(430), DDERR_SURFACENOTATTACHED = dd(460), DDERR_UNSUPPORTED = E_NOTIMPL, DDERR_VERTICALBLANKINPROGRESS = dd(537),
    DDERR_PRIMARYSURFACEALREADYEXISTS = dd(564), DDERR_REGIONTOOSMALL = dd(566), DDERR_CLIPPERISUSINGHWND = dd(567), DDERR_NOCLIPPERATTACHED = dd(568), DDERR_NOPALETTEATTACHED = dd(572), DDERR_BLTFASTCANTCLIP = dd(574),
    DDERR_NODDROPSHW = dd(576), DDERR_NOTAOVERLAYSURFACE = dd(580), DDERR_NOTFLIPPABLE = dd(582), DDERR_NOTLOCKED = dd(584), DDERR_CANTCREATEDC = dd(585), DDERR_NODC = dd(586), DDERR_NOTPALETTIZED = dd(589),
    DDERR_DCALREADYCREATED = dd(620), DDERR_MOREDATA = dd(690);

enum : DWORD {
    DDSCL_FULLSCREEN = 1, DDSCL_NORMAL = 8, DDSCL_EXCLUSIVE = 0x10, DDSCL_SETFOCUSWINDOW = 0x80, DDSCL_SETDEVICEWINDOW = 0x100,
    DDSD_CAPS = 1, DDSD_HEIGHT = 2, DDSD_WIDTH = 4, DDSD_PITCH = 8, DDSD_BACKBUFFERCOUNT = 0x20, DDSD_ZBUFFERBITDEPTH = 0x40, DDSD_LPSURFACE = 0x800, DDSD_PIXELFORMAT = 0x1000, DDSD_CKDESTOVERLAY = 0x2000,
    DDSD_CKDESTBLT = 0x4000, DDSD_CKSRCOVERLAY = 0x8000, DDSD_CKSRCBLT = 0x10000, DDSD_MIPMAPCOUNT = 0x20000, DDSD_REFRESHRATE = 0x40000, DDSD_LINEARSIZE = 0x80000, DDSD_TEXTURESTAGE = 0x100000,
    DDSCAPS_BACKBUFFER = 4, DDSCAPS_COMPLEX = 8, DDSCAPS_FLIP = 0x10, DDSCAPS_FRONTBUFFER = 0x20, DDSCAPS_OFFSCREENPLAIN = 0x40, DDSCAPS_OVERLAY = 0x80, DDSCAPS_PRIMARYSURFACE = 0x200, DDSCAPS_SYSTEMMEMORY = 0x800,
    DDSCAPS_TEXTURE = 0x1000, DDSCAPS_3DDEVICE = 0x2000, DDSCAPS_VIDEOMEMORY = 0x4000, DDSCAPS_VISIBLE = 0x8000, DDSCAPS_ZBUFFER = 0x20000, DDSCAPS_OWNDC = 0x40000, DDSCAPS_MIPMAP = 0x400000, DDSCAPS_LOCALVIDMEM = 0x10000000,
    DDSCAPS_NONLOCALVIDMEM = 0x20000000, DDSCAPS2_TEXTUREMANAGE = 0x10, DDSCAPS2_D3DTEXTUREMANAGE = 0x20000, DDSCAPS2_CUBEMAP = 0x200, DDSCAPS2_ALLFACES = 0xFC00, DDSCAPS2_MIPMAPSUBLEVEL = 0x10000, DDSCAPS2_VOLUME = 0x200000,
    DDPF_ALPHAPIXELS = 1, DDPF_FOURCC = 4, DDPF_INDEXED4 = 8, DDPF_INDEXED8 = 0x20, DDPF_RGB = 0x40, DDPF_ZBUFFER = 0x400, DDPF_INDEXED1 = 0x800, DDPF_INDEXED2 = 0x1000,
    DDBLT_COLORFILL = 0x400, DDBLT_DDFX = 0x800, DDBLT_DDROPS = 0x1000, DDBLT_KEYDEST = 0x2000, DDBLT_KEYDESTOVERRIDE = 0x4000, DDBLT_KEYSRC = 0x8000, DDBLT_KEYSRCOVERRIDE = 0x10000, DDBLT_ROP = 0x20000, DDBLT_DEPTHFILL = 0x2000000,
    DDPCAPS_4BIT = 1, DDPCAPS_8BITENTRIES = 2, DDPCAPS_8BIT = 4, DDPCAPS_ALLOW256 = 0x40, DDPCAPS_1BIT = 0x100, DDPCAPS_2BIT = 0x200, DDPCAPS_ALPHA = 0x400,
};

MBI_FORWARD(IDirectDrawClipper)
struct IDirectDrawClipper : IUnknown {
    virtual HRESULT GetClipList(const RECT *box, void *region, DWORD *size) = 0;
    virtual HRESULT GetHWnd(mbi::out<HANDLE> window) = 0;
    virtual HRESULT Initialize(void *draw, DWORD flags) = 0;
    virtual HRESULT IsClipListChanged(BOOL *changed) = 0;
    virtual HRESULT SetClipList(const void *region, DWORD flags) = 0;
    virtual HRESULT SetHWnd(DWORD flags, HWND window) = 0;
};
MBI_INTERFACE(IDirectDrawClipper, IUnknown, "6C14DB85-A733-11CE-A521-0020AF0BE560", GetClipList, GetHWnd, Initialize, IsClipListChanged, SetClipList, SetHWnd)

MBI_FORWARD(IDirectDrawPalette)
struct IDirectDrawPalette : IUnknown {
    virtual HRESULT GetCaps(DWORD *caps) = 0;
    virtual HRESULT GetEntries(DWORD flags, DWORD first, DWORD count, void *entries) = 0;
    virtual HRESULT Initialize(void *draw, DWORD flags, void *entries) = 0;
    virtual HRESULT SetEntries(DWORD flags, DWORD first, DWORD count, const void *entries) = 0;
};
MBI_INTERFACE(IDirectDrawPalette, IUnknown, "6C14DB84-A733-11CE-A521-0020AF0BE560", GetCaps, GetEntries, Initialize, SetEntries)

MBI_FORWARD(IDirectDrawGammaControl)
struct IDirectDrawGammaControl : IUnknown {
    virtual HRESULT GetGammaRamp(DWORD flags, DDGAMMARAMP *ramp) = 0;
    virtual HRESULT SetGammaRamp(DWORD flags, const DDGAMMARAMP *ramp) = 0;
};
MBI_INTERFACE(IDirectDrawGammaControl, IUnknown, "69C11C3E-B46B-11D1-AD7A-00C04FC29B4E", GetGammaRamp, SetGammaRamp)

// What every version of a surface has, with its own version's types.
#define SURFACE_METHODS(S, D, C, U) \
    virtual HRESULT AddAttachedSurface(S *other) = 0; \
    virtual HRESULT AddOverlayDirtyRect(const RECT *box) = 0; \
    virtual HRESULT Blt(const RECT *to, S *source, const RECT *from, DWORD flags, const DDBLTFX *fx) = 0; \
    virtual HRESULT BltBatch(void *list, DWORD count, DWORD flags) = 0; \
    virtual HRESULT BltFast(DWORD x, DWORD y, S *source, const RECT *from, DWORD flags) = 0; \
    virtual HRESULT DeleteAttachedSurface(DWORD flags, S *other) = 0; \
    virtual HRESULT EnumAttachedSurfaces(void *context, HRESULT (*each)(S *, const D *, void *)) = 0; \
    virtual HRESULT EnumOverlayZOrders(DWORD flags, void *context, HRESULT (*each)(S *, const D *, void *)) = 0; \
    virtual HRESULT Flip(S *target, DWORD flags) = 0; \
    virtual HRESULT GetAttachedSurface(const C *caps, S **out) = 0; \
    virtual HRESULT GetBltStatus(DWORD flags) = 0; \
    virtual HRESULT GetCaps(C *caps) = 0; \
    virtual HRESULT GetClipper(IDirectDrawClipper **out) = 0; \
    virtual HRESULT GetColorKey(DWORD flags, DDCOLORKEY *key) = 0; \
    virtual HRESULT GetDC(mbi::out<HANDLE> dc) = 0; \
    virtual HRESULT GetFlipStatus(DWORD flags) = 0; \
    virtual HRESULT GetOverlayPosition(LONG *x, LONG *y) = 0; \
    virtual HRESULT GetPalette(IDirectDrawPalette **out) = 0; \
    virtual HRESULT GetPixelFormat(DDPIXELFORMAT *format) = 0; \
    virtual HRESULT GetSurfaceDesc(mbi::io<D> desc) = 0; \
    virtual HRESULT Initialize(void *draw, void *desc) = 0; \
    virtual HRESULT IsLost() = 0; \
    virtual HRESULT Lock(const RECT *box, mbi::io<D> desc, DWORD flags, HANDLE event) = 0; \
    virtual HRESULT ReleaseDC(HANDLE dc) = 0; \
    virtual HRESULT Restore() = 0; \
    virtual HRESULT SetClipper(IDirectDrawClipper *clipper) = 0; \
    virtual HRESULT SetColorKey(DWORD flags, const DDCOLORKEY *key) = 0; \
    virtual HRESULT SetOverlayPosition(LONG x, LONG y) = 0; \
    virtual HRESULT SetPalette(IDirectDrawPalette *palette) = 0; \
    virtual HRESULT Unlock(U what) = 0; \
    virtual HRESULT UpdateOverlay(const RECT *from, S *dest, const RECT *to, DWORD flags, void *fx) = 0; \
    virtual HRESULT UpdateOverlayDisplay(DWORD flags) = 0; \
    virtual HRESULT UpdateOverlayZOrder(DWORD flags, S *reference) = 0;
#define SURFACE_NAMES AddAttachedSurface, AddOverlayDirtyRect, Blt, BltBatch, BltFast, DeleteAttachedSurface, EnumAttachedSurfaces, EnumOverlayZOrders, Flip, \
    GetAttachedSurface, GetBltStatus, GetCaps, GetClipper, GetColorKey, GetDC, GetFlipStatus, GetOverlayPosition, GetPalette, GetPixelFormat, GetSurfaceDesc, Initialize, \
    IsLost, Lock, ReleaseDC, Restore, SetClipper, SetColorKey, SetOverlayPosition, SetPalette, Unlock, UpdateOverlay, UpdateOverlayDisplay, UpdateOverlayZOrder
#define SURFACE_METHODS2 \
    virtual HRESULT GetDDInterface(IUnknown **out) = 0; \
    virtual HRESULT PageLock(DWORD flags) = 0; \
    virtual HRESULT PageUnlock(DWORD flags) = 0;
#define SURFACE_METHODS3(D) virtual HRESULT SetSurfaceDesc(const D *desc, DWORD flags) = 0;
#define SURFACE_METHODS4 \
    virtual HRESULT SetPrivateData(const GUID &tag, void *data, DWORD size, DWORD flags) = 0; \
    virtual HRESULT GetPrivateData(const GUID &tag, void *data, DWORD *size) = 0; \
    virtual HRESULT FreePrivateData(const GUID &tag) = 0; \
    virtual HRESULT GetUniquenessValue(DWORD *value) = 0; \
    virtual HRESULT ChangeUniquenessValue() = 0;

MBI_FORWARD(IDirectDrawSurface)
struct IDirectDrawSurface : IUnknown { SURFACE_METHODS(IDirectDrawSurface, DDSURFACEDESC, DDSCAPS, void *) };
MBI_INTERFACE(IDirectDrawSurface, IUnknown, "6C14DB81-A733-11CE-A521-0020AF0BE560", SURFACE_NAMES)
MBI_FORWARD(IDirectDrawSurface2)
struct IDirectDrawSurface2 : IUnknown { SURFACE_METHODS(IDirectDrawSurface2, DDSURFACEDESC, DDSCAPS, void *) SURFACE_METHODS2 };
MBI_INTERFACE(IDirectDrawSurface2, IUnknown, "57805885-6EEC-11CF-9441-A82303C10E27", SURFACE_NAMES, GetDDInterface, PageLock, PageUnlock)
MBI_FORWARD(IDirectDrawSurface3)
struct IDirectDrawSurface3 : IUnknown { SURFACE_METHODS(IDirectDrawSurface3, DDSURFACEDESC, DDSCAPS, void *) SURFACE_METHODS2 SURFACE_METHODS3(DDSURFACEDESC) };
MBI_INTERFACE(IDirectDrawSurface3, IUnknown, "DA044E00-69B2-11D0-A1D5-00AA00B8DFBB", SURFACE_NAMES, GetDDInterface, PageLock, PageUnlock, SetSurfaceDesc)
MBI_FORWARD(IDirectDrawSurface4)
struct IDirectDrawSurface4 : IUnknown { SURFACE_METHODS(IDirectDrawSurface4, DDSURFACEDESC2, DDSCAPS2, const RECT *) SURFACE_METHODS2 SURFACE_METHODS3(DDSURFACEDESC2) SURFACE_METHODS4 };
MBI_INTERFACE(IDirectDrawSurface4, IUnknown, "0B2B8630-AD35-11D0-8EA6-00609797EA5B", SURFACE_NAMES, GetDDInterface, PageLock, PageUnlock, SetSurfaceDesc,
    SetPrivateData, GetPrivateData, FreePrivateData, GetUniquenessValue, ChangeUniquenessValue)
MBI_FORWARD(IDirectDrawSurface7)
struct IDirectDrawSurface7 : IUnknown {
    SURFACE_METHODS(IDirectDrawSurface7, DDSURFACEDESC2, DDSCAPS2, const RECT *) SURFACE_METHODS2 SURFACE_METHODS3(DDSURFACEDESC2) SURFACE_METHODS4
    virtual HRESULT SetPriority(DWORD value) = 0;
    virtual HRESULT GetPriority(DWORD *value) = 0;
    virtual HRESULT SetLOD(DWORD value) = 0;
    virtual HRESULT GetLOD(DWORD *value) = 0;
};
MBI_INTERFACE(IDirectDrawSurface7, IUnknown, "06675A80-3B9B-11D2-B92F-00609797EA5B", SURFACE_NAMES, GetDDInterface, PageLock, PageUnlock, SetSurfaceDesc,
    SetPrivateData, GetPrivateData, FreePrivateData, GetUniquenessValue, ChangeUniquenessValue, SetPriority, GetPriority, SetLOD, GetLOD)

#define DRAW_METHODS_A(S, D) \
    virtual HRESULT Compact() = 0; \
    virtual HRESULT CreateClipper(DWORD flags, IDirectDrawClipper **out, IUnknown *outer) = 0; \
    virtual HRESULT CreatePalette(DWORD flags, const void *entries, IDirectDrawPalette **out, IUnknown *outer) = 0; \
    virtual HRESULT CreateSurface(const D *desc, S **out, IUnknown *outer) = 0; \
    virtual HRESULT DuplicateSurface(S *surface, S **out) = 0; \
    virtual HRESULT EnumDisplayModes(DWORD flags, const D *like, void *context, HRESULT (*each)(const D *, void *)) = 0; \
    virtual HRESULT EnumSurfaces(DWORD flags, const D *like, void *context, HRESULT (*each)(S *, const D *, void *)) = 0; \
    virtual HRESULT FlipToGDISurface() = 0; \
    virtual HRESULT GetCaps(DDCAPS *driver, DDCAPS *emulation) = 0; \
    virtual HRESULT GetDisplayMode(mbi::io<D> desc) = 0; \
    virtual HRESULT GetFourCCCodes(DWORD *count, DWORD *codes) = 0; \
    virtual HRESULT GetGDISurface(S **out) = 0; \
    virtual HRESULT GetMonitorFrequency(DWORD *hertz) = 0; \
    virtual HRESULT GetScanLine(DWORD *line) = 0; \
    virtual HRESULT GetVerticalBlankStatus(BOOL *in) = 0; \
    virtual HRESULT Initialize(const void *device) = 0; \
    virtual HRESULT RestoreDisplayMode() = 0; \
    virtual HRESULT SetCooperativeLevel(HWND window, DWORD flags) = 0;
#define DRAW_METHODS_2 \
    virtual HRESULT SetDisplayMode(DWORD width, DWORD height, DWORD bits, DWORD rate, DWORD flags) = 0; \
    virtual HRESULT WaitForVerticalBlank(DWORD flags, HANDLE event) = 0;
#define DRAW_METHODS_4(I) \
    virtual HRESULT GetSurfaceFromDC(HANDLE dc, IDirectDrawSurface##I **out) = 0; \
    virtual HRESULT RestoreAllSurfaces() = 0; \
    virtual HRESULT TestCooperativeLevel() = 0; \
    virtual HRESULT GetDeviceIdentifier(void *id, DWORD flags) = 0;
#define DRAW_NAMES Compact, CreateClipper, CreatePalette, CreateSurface, DuplicateSurface, EnumDisplayModes, EnumSurfaces, FlipToGDISurface, GetCaps, GetDisplayMode, \
    GetFourCCCodes, GetGDISurface, GetMonitorFrequency, GetScanLine, GetVerticalBlankStatus, Initialize, RestoreDisplayMode, SetCooperativeLevel, SetDisplayMode, WaitForVerticalBlank

MBI_FORWARD(IDirectDraw)
struct IDirectDraw : IUnknown {
    DRAW_METHODS_A(IDirectDrawSurface, DDSURFACEDESC)
    virtual HRESULT SetDisplayMode(DWORD width, DWORD height, DWORD bits) = 0;
    virtual HRESULT WaitForVerticalBlank(DWORD flags, HANDLE event) = 0;
};
MBI_INTERFACE(IDirectDraw, IUnknown, "6C14DB80-A733-11CE-A521-0020AF0BE560", DRAW_NAMES)
MBI_FORWARD(IDirectDraw2)
struct IDirectDraw2 : IUnknown {
    DRAW_METHODS_A(IDirectDrawSurface, DDSURFACEDESC) DRAW_METHODS_2
    virtual HRESULT GetAvailableVidMem(DDSCAPS *caps, DWORD *total, DWORD *free) = 0;
};
MBI_INTERFACE(IDirectDraw2, IUnknown, "B3A6F3E0-2B43-11CF-A2DE-00AA00B93356", DRAW_NAMES, GetAvailableVidMem)
MBI_FORWARD(IDirectDraw4)
struct IDirectDraw4 : IUnknown {
    DRAW_METHODS_A(IDirectDrawSurface4, DDSURFACEDESC2) DRAW_METHODS_2
    virtual HRESULT GetAvailableVidMem(DDSCAPS2 *caps, DWORD *total, DWORD *free) = 0;
    DRAW_METHODS_4(4)
};
MBI_INTERFACE(IDirectDraw4, IUnknown, "9C59509A-39BD-11D1-8C4A-00C04FD930C5", DRAW_NAMES, GetAvailableVidMem, GetSurfaceFromDC, RestoreAllSurfaces, TestCooperativeLevel, GetDeviceIdentifier)
MBI_FORWARD(IDirectDraw7)
struct IDirectDraw7 : IUnknown {
    DRAW_METHODS_A(IDirectDrawSurface7, DDSURFACEDESC2) DRAW_METHODS_2
    virtual HRESULT GetAvailableVidMem(DDSCAPS2 *caps, DWORD *total, DWORD *free) = 0;
    DRAW_METHODS_4(7)
    virtual HRESULT StartModeTest(const SIZE_ *sizes, DWORD count, DWORD flags) = 0;
    virtual HRESULT EvaluateMode(DWORD flags, DWORD *seconds) = 0;
};
MBI_INTERFACE(IDirectDraw7, IUnknown, "15E65EC0-3B9C-11D2-B92F-00609797EA5B", DRAW_NAMES, GetAvailableVidMem, GetSurfaceFromDC, RestoreAllSurfaces, TestCooperativeLevel, GetDeviceIdentifier,
    StartModeTest, EvaluateMode)
