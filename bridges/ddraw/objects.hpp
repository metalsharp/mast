// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// DirectDraw's objects. Each has one state and a face for each version of its interface, which counts its own references as
// Windows' do. One lock guards all of it.
#pragma once
#include <condition_variable>
#include <map>
#include <memory>
#include <mutex>
#include <vector>
#include "pixels.hpp"
#include "show.hpp"

struct Draw;
struct Surface;
using Hold = std::lock_guard<std::recursive_mutex>;
extern std::recursive_mutex big;

uint64_t call_module(const char *module, const char *name, const char *types, const uint64_t *arguments);
template <class T> uint64_t argument(T v) { if constexpr (std::is_pointer_v<T>) return reinterpret_cast<uint64_t>(v); else return static_cast<uint64_t>(v); }
template <class... A> uint64_t gdi(const char *name, const char *types, A... a) { uint64_t list[] = { argument(a)..., 0 }; return call_module("gdi32.dll", name, types, list); }
template <class... A> uint64_t user(const char *name, const char *types, A... a) { uint64_t list[] = { argument(a)..., 0 }; return call_module("user32.dll", name, types, list); }

// What a version of the interfaces has for each thing.
template <class I> struct Of;
template <> struct Of<IDirectDrawSurface> { using D = DDSURFACEDESC; using C = DDSCAPS; using U = void *; using Parent = IDirectDraw; static constexpr int version = 1; };
template <> struct Of<IDirectDrawSurface2> { using D = DDSURFACEDESC; using C = DDSCAPS; using U = void *; using Parent = IDirectDraw; static constexpr int version = 2; };
template <> struct Of<IDirectDrawSurface3> { using D = DDSURFACEDESC; using C = DDSCAPS; using U = void *; using Parent = IDirectDraw; static constexpr int version = 3; };
template <> struct Of<IDirectDrawSurface4> { using D = DDSURFACEDESC2; using C = DDSCAPS2; using U = const RECT *; using Parent = IDirectDraw4; static constexpr int version = 4; };
template <> struct Of<IDirectDrawSurface7> { using D = DDSURFACEDESC2; using C = DDSCAPS2; using U = const RECT *; using Parent = IDirectDraw7; static constexpr int version = 7; };
template <> struct Of<IDirectDraw> { using S = IDirectDrawSurface; using D = DDSURFACEDESC; using C = DDSCAPS; static constexpr int version = 1; };
template <> struct Of<IDirectDraw2> { using S = IDirectDrawSurface; using D = DDSURFACEDESC; using C = DDSCAPS; static constexpr int version = 2; };
template <> struct Of<IDirectDraw4> { using S = IDirectDrawSurface4; using D = DDSURFACEDESC2; using C = DDSCAPS2; static constexpr int version = 4; };
template <> struct Of<IDirectDraw7> { using S = IDirectDrawSurface7; using D = DDSURFACEDESC2; using C = DDSCAPS2; static constexpr int version = 7; };

DDSURFACEDESC2 newer(const DDSURFACEDESC *d);
inline DDSURFACEDESC2 newer(const DDSURFACEDESC2 *d) { return *d; }
void older(const DDSURFACEDESC2 &d, DDSURFACEDESC *to);
inline void older(const DDSURFACEDESC2 &d, DDSURFACEDESC2 *to) { *to = d; }
inline DDSCAPS2 newer(const DDSCAPS *c) { return { c->caps, 0, 0, 0 }; }
inline DDSCAPS2 newer(const DDSCAPS2 *c) { return *c; }
inline void older(const DDSCAPS2 &c, DDSCAPS *to) { to->caps = c.caps; }
inline void older(const DDSCAPS2 &c, DDSCAPS2 *to) { *to = c; }

class Palette final : public Object<IDirectDrawPalette> {
public:
    DWORD caps;
    DWORD count;
    PALETTEENTRY entries[256]{};
    BYTE indexes[256]{};                        // of one whose entries are places in another palette
    Palette(DWORD caps, const void *from);
    ~Palette() override;
    HRESULT GetCaps(DWORD *out) override;
    HRESULT GetEntries(DWORD flags, DWORD first, DWORD n, void *to) override;
    HRESULT Initialize(void *, DWORD, void *) override { return DDERR_ALREADYINITIALIZED; }
    HRESULT SetEntries(DWORD flags, DWORD first, DWORD n, const void *from) override;
private:
    void take(DWORD first, DWORD n, const void *from);
};
class Clipper final : public Object<IDirectDrawClipper> {
public:
    uint64_t window = 0;
    bool listed = false, changed = false;
    std::vector<RECT> list;
    Clipper();
    ~Clipper() override;
    // The rectangles that may be drawn in.
    std::vector<RECT> now() const;
    HRESULT GetClipList(const RECT *box, void *region, DWORD *size) override;
    HRESULT GetHWnd(mbi::out<HANDLE> out) override;
    HRESULT Initialize(void *, DWORD) override { return DDERR_ALREADYINITIALIZED; }
    HRESULT IsClipListChanged(BOOL *out) override;
    HRESULT SetClipList(const void *region, DWORD flags) override;
    HRESULT SetHWnd(DWORD flags, HWND w) override;
};
// Ours, or NULL for anything else.
Palette *ours(IDirectDrawPalette *p);
Clipper *ours(IDirectDrawClipper *c);

// The memory of a surface: below 4 GB in a 32-bit program, small ones many to a block.
class Pixels {
public:
    uint8_t *at = nullptr;
    size_t size = 0;
    explicit Pixels(size_t size);
    explicit Pixels(void *programs) : at(static_cast<uint8_t *>(programs)), own(false) {}
    ~Pixels();
private:
    bool own = true;
};
// A picture that GDI draws in.
struct Dib {
    uint64_t dc = 0, bitmap = 0, before = 0;
    uint8_t *at = nullptr;
    size_t pitch = 0;
    LONG width = 0, height = 0;
    bool make(LONG w, LONG h, const DDPIXELFORMAT &f);
    void colors(const PALETTEENTRY *palette);
    void drop();
    ~Dib() { drop(); }
};

// Those surfaces that were made together, by the first, and go together.
struct Group { std::vector<Surface *> all; bool gone = false; };

Surface *surface_of(void *face);

template <class I> struct FaceBase : I {
    Surface *s = nullptr;
    ULONG references = 0;
    HRESULT QueryInterface(const GUID &iid, mbi::any out) override;
    ULONG AddRef() override;
    ULONG Release() override;
};
template <class I> struct Face1 : FaceBase<I> {
    using D = typename Of<I>::D; using C = typename Of<I>::C; using U = typename Of<I>::U;
    HRESULT AddAttachedSurface(I *other) override;
    HRESULT AddOverlayDirtyRect(const RECT *) override { return DDERR_UNSUPPORTED; }
    HRESULT Blt(const RECT *to, I *source, const RECT *from, DWORD flags, const DDBLTFX *fx) override;
    HRESULT BltBatch(void *, DWORD, DWORD) override { return DDERR_UNSUPPORTED; }
    HRESULT BltFast(DWORD x, DWORD y, I *source, const RECT *from, DWORD flags) override;
    HRESULT DeleteAttachedSurface(DWORD flags, I *other) override;
    HRESULT EnumAttachedSurfaces(void *context, HRESULT (*each)(I *, const D *, void *)) override;
    HRESULT EnumOverlayZOrders(DWORD, void *, HRESULT (*)(I *, const D *, void *)) override { return DD_OK; }
    HRESULT Flip(I *target, DWORD flags) override;
    HRESULT GetAttachedSurface(const C *caps, I **out) override;
    HRESULT GetBltStatus(DWORD flags) override { return flags == 1 || flags == 2 ? DD_OK : DDERR_INVALIDPARAMS; }
    HRESULT GetCaps(C *caps) override;
    HRESULT GetClipper(IDirectDrawClipper **out) override;
    HRESULT GetColorKey(DWORD flags, DDCOLORKEY *key) override;
    HRESULT GetDC(mbi::out<HANDLE> dc) override;
    HRESULT GetFlipStatus(DWORD flags) override { return flags == 1 || flags == 2 ? DD_OK : DDERR_INVALIDPARAMS; }
    HRESULT GetOverlayPosition(LONG *, LONG *) override { return DDERR_NOTAOVERLAYSURFACE; }
    HRESULT GetPalette(IDirectDrawPalette **out) override;
    HRESULT GetPixelFormat(DDPIXELFORMAT *format) override;
    HRESULT GetSurfaceDesc(mbi::io<D> desc) override;
    HRESULT Initialize(void *, void *) override { return DDERR_ALREADYINITIALIZED; }
    HRESULT IsLost() override { return DD_OK; }
    HRESULT Lock(const RECT *box, mbi::io<D> desc, DWORD flags, HANDLE event) override;
    HRESULT ReleaseDC(HANDLE dc) override;
    HRESULT Restore() override { return DD_OK; }
    HRESULT SetClipper(IDirectDrawClipper *clipper) override;
    HRESULT SetColorKey(DWORD flags, const DDCOLORKEY *key) override;
    HRESULT SetOverlayPosition(LONG, LONG) override { return DDERR_NOTAOVERLAYSURFACE; }
    HRESULT SetPalette(IDirectDrawPalette *palette) override;
    HRESULT Unlock(U what) override;
    HRESULT UpdateOverlay(const RECT *, I *, const RECT *, DWORD, void *) override { return DDERR_NOTAOVERLAYSURFACE; }
    HRESULT UpdateOverlayDisplay(DWORD) override { return DDERR_UNSUPPORTED; }
    HRESULT UpdateOverlayZOrder(DWORD, I *) override { return DDERR_NOTAOVERLAYSURFACE; }
};
template <class I> struct Face2 : Face1<I> {
    HRESULT GetDDInterface(IUnknown **out) override;
    HRESULT PageLock(DWORD) override { return DD_OK; }
    HRESULT PageUnlock(DWORD) override { return DD_OK; }
};
template <class I> struct Face3 : Face2<I> { HRESULT SetSurfaceDesc(const typename Of<I>::D *desc, DWORD flags) override; };
template <class I> struct Face4 : Face3<I> {
    HRESULT SetPrivateData(const GUID &tag, void *data, DWORD size, DWORD flags) override;
    HRESULT GetPrivateData(const GUID &tag, void *data, DWORD *size) override;
    HRESULT FreePrivateData(const GUID &tag) override;
    HRESULT GetUniquenessValue(DWORD *value) override;
    HRESULT ChangeUniquenessValue() override;
};
struct Face7 : Face4<IDirectDrawSurface7> {
    HRESULT SetPriority(DWORD value) override;
    HRESULT GetPriority(DWORD *value) override;
    HRESULT SetLOD(DWORD value) override;
    HRESULT GetLOD(DWORD *value) override;
};
struct FaceGamma : FaceBase<IDirectDrawGammaControl> {
    HRESULT GetGammaRamp(DWORD flags, DDGAMMARAMP *ramp) override;
    HRESULT SetGammaRamp(DWORD flags, const DDGAMMARAMP *ramp) override;
};

struct Private { GUID tag; bool object = false, fleeting = false; std::vector<uint8_t> bytes; uint64_t pointer = 0; };
struct Surface {
    Draw *draw;
    std::shared_ptr<Group> group;
    DDSURFACEDESC2 desc;                        // without its memory
    std::shared_ptr<Pixels> pixels;
    std::vector<Surface *> made, added;         // attached since they were made together, and by the program
    Ref<Palette> palette;
    Ref<Clipper> clipper;
    ULONG total = 0;                            // references of all faces, and of the surfaces that it is attached to
    int locks = 0;
    bool reads = false;                         // the lock is only to read
    Dib dib;
    bool lent = false;
    std::vector<Private> privates;
    DWORD unique = 1, priority = 0, lod = 0;

    Face1<IDirectDrawSurface> one;
    Face2<IDirectDrawSurface2> two;
    Face3<IDirectDrawSurface3> three;
    Face4<IDirectDrawSurface4> four;
    Face7 seven;
    FaceGamma gamma;
    template <class I> I *face() {
        if constexpr (std::is_same_v<I, IDirectDrawSurface>) return &one;
        else if constexpr (std::is_same_v<I, IDirectDrawSurface2>) return &two;
        else if constexpr (std::is_same_v<I, IDirectDrawSurface3>) return &three;
        else if constexpr (std::is_same_v<I, IDirectDrawSurface4>) return &four;
        else return &seven;
    }

    Surface(Draw *draw, std::shared_ptr<Group> group, const DDSURFACEDESC2 &desc);
    ~Surface();
    void hold() { total++; }
    void let_go();                              // may delete it
    bool is(DWORD caps) const { return desc.caps.caps & caps; }
    bool primary() const { return is(DDSCAPS_PRIMARYSURFACE) && is(DDSCAPS_VISIBLE); }
    HRESULT allocate();
    RECT all() const { return { 0, 0, LONG(desc.width), LONG(desc.height) }; }
    const PALETTEENTRY *colors() const;
    Picture picture() const { return { pixels->at, size_t(desc.flags & DDSD_LINEARSIZE ? row_bytes(desc.format, desc.width) : size_t(desc.pitch)), LONG(desc.width), LONG(desc.height), &desc.format, colors() }; }
    HRESULT blt(const RECT *to, Surface *source, const RECT *from, DWORD flags, const DDBLTFX *fx);
    HRESULT blt_fast(DWORD x, DWORD y, Surface *source, const RECT *from, DWORD flags);
    HRESULT flip(Surface *target);
    HRESULT lock(const RECT *box, DDSURFACEDESC2 &out, DWORD flags);
    HRESULT unlock();
    HRESULT get_dc(uint64_t &dc);
    HRESULT release_dc(uint64_t dc);
    HRESULT attach(Surface *other);
    HRESULT detach(Surface *other);             // NULL: all that the program attached
    HRESULT set_desc(const DDSURFACEDESC2 &d);
    void changed(const RECT &box);              // shows it, if it is the primary surface
    void touched() { unique++; }
};

template <class I> struct DrawBase : I {
    Draw *d = nullptr;
    ULONG references = 0;
    using S = typename Of<I>::S; using D = typename Of<I>::D; using C = typename Of<I>::C;
    HRESULT QueryInterface(const GUID &iid, mbi::any out) override;
    ULONG AddRef() override;
    ULONG Release() override;
    HRESULT Compact() override { return DD_OK; }
    HRESULT CreateClipper(DWORD flags, IDirectDrawClipper **out, IUnknown *outer) override;
    HRESULT CreatePalette(DWORD flags, const void *entries, IDirectDrawPalette **out, IUnknown *outer) override;
    HRESULT CreateSurface(const D *desc, S **out, IUnknown *outer) override;
    HRESULT DuplicateSurface(S *surface, S **out) override;
    HRESULT EnumDisplayModes(DWORD flags, const D *like, void *context, HRESULT (*each)(const D *, void *)) override;
    HRESULT EnumSurfaces(DWORD flags, const D *like, void *context, HRESULT (*each)(S *, const D *, void *)) override;
    HRESULT FlipToGDISurface() override { return DD_OK; }
    HRESULT GetCaps(DDCAPS *driver, DDCAPS *emulation) override;
    HRESULT GetDisplayMode(mbi::io<D> desc) override;
    HRESULT GetFourCCCodes(DWORD *count, DWORD *codes) override;
    HRESULT GetGDISurface(S **out) override;
    HRESULT GetMonitorFrequency(DWORD *hertz) override;
    HRESULT GetScanLine(DWORD *line) override;
    HRESULT GetVerticalBlankStatus(BOOL *in) override;
    HRESULT Initialize(const void *device) override;
    HRESULT RestoreDisplayMode() override;
    HRESULT SetCooperativeLevel(HWND window, DWORD flags) override;
    HRESULT WaitForVerticalBlank(DWORD flags, HANDLE event) override;
};
struct Draw1 : DrawBase<IDirectDraw> { HRESULT SetDisplayMode(DWORD width, DWORD height, DWORD bits) override; };
template <class I> struct Draw2 : DrawBase<I> {
    HRESULT SetDisplayMode(DWORD width, DWORD height, DWORD bits, DWORD rate, DWORD flags) override;
    HRESULT GetAvailableVidMem(typename Of<I>::C *caps, DWORD *total, DWORD *free) override;
};
template <class I> struct Draw4 : Draw2<I> {
    HRESULT GetSurfaceFromDC(HANDLE dc, typename Of<I>::S **out) override;
    HRESULT RestoreAllSurfaces() override { return DD_OK; }
    HRESULT TestCooperativeLevel() override { return DD_OK; }
    HRESULT GetDeviceIdentifier(void *id, DWORD flags) override;
};
struct Draw7 : Draw4<IDirectDraw7> {
    HRESULT StartModeTest(const SIZE_ *, DWORD, DWORD) override { return DD_OK; }
    HRESULT EvaluateMode(DWORD, DWORD *seconds) override { if (seconds) *seconds = 0; return dd(692); }     // DDERR_TESTFINISHED
};

// What waits for its turn on the screen. It outlives its DirectDraw object, for the thread that shows it.
struct View {
    std::mutex m;
    std::condition_variable cv;
    uint64_t want = 0, done = 0;
    bool started = false, end = false;
    Draw *draw = nullptr;                       // under the big lock
};
struct Mode { DWORD width = 0, height = 0, bits = 0, rate = 0; };
struct Draw {
    ULONG total = 0, holds = 0;                 // references of the program's, and its surfaces
    bool fresh = false;                         // a class object made it, and Initialize wasn't called
    DWORD level = 0;
    uint64_t window = 0;
    Mode mode;                                  // that the program set, or nothing
    std::vector<Surface *> surfaces;
    size_t used = 0;                            // of what counts as video memory
    std::shared_ptr<View> view = std::make_shared<View>();
    Dib screen;                                 // what the window has, for what is drawn on top of it
    Reachable copy;
    std::unique_ptr<DDGAMMARAMP> ramp;

    Draw1 one;
    Draw2<IDirectDraw2> two;
    Draw4<IDirectDraw4> four;
    Draw7 seven;
    template <class I> I *face() {
        if constexpr (std::is_same_v<I, IDirectDraw>) return &one;
        else if constexpr (std::is_same_v<I, IDirectDraw2>) return &two;
        else if constexpr (std::is_same_v<I, IDirectDraw4>) return &four;
        else return &seven;
    }

    Draw();
    ~Draw();
    void released();                            // the last reference or surface may be gone
    bool exclusive() const { return level & DDSCL_EXCLUSIVE; }
    Mode now() const;
    Surface *primary() const;
    HRESULT create(DDSURFACEDESC2 want, int version, Surface **out);
    HRESULT set_mode(DWORD width, DWORD height, DWORD bits, DWORD rate);
    void refit();                               // the primary surface to a new mode
    uint64_t shown_in() const;                  // the window that the primary surface's pictures are in
    void show(const RECT &box);
    void read_back(const RECT &box);            // what others drew in the window goes into the primary surface
    uint64_t next_flip = 0;                     // when the next picture may come
    // Until the last picture is on the screen, and as long as the mode's rate has it; not under the lock.
    void wait_shown(DWORD refreshes);
    // For the thread: whether there is something to show, where and how large.
    bool target(uint64_t &window, RECT &part);
    bool fill(const RECT &part, uint8_t *to, size_t stride);
};
extern std::vector<Draw *> draws;
extern std::map<uint64_t, bool> layered;        // windows in which Direct3D draws with a layer

std::vector<Mode> all_modes();
