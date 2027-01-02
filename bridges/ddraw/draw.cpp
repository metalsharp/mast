// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// The DirectDraw object: what the card can do, modes, new surfaces and what the screen shows, from Microsoft's
// documentation of its methods.
//
// In exclusive mode the primary surface is what the window's layer shows, scaled to the display. Otherwise it stands for the
// whole screen, and what is drawn in it where the program's window is goes there with GDI, under what GDI draws later.
#include <ctime>
#include <thread>
#include "../common/exact.hpp"
#include "objects.hpp"

std::vector<Draw *> draws;
std::map<uint64_t, bool> layered;

uint64_t call_module(const char *module, const char *name, const char *types, const uint64_t *arguments) {
    static std::mutex lock;
    static std::map<std::string, mbi_addr> known;
    mbi_addr f;
    {
        std::lock_guard hold(lock);
        auto at = known.find(name);
        f = at == known.end() ? 0 : at->second;
    }
    if (!f) {
        f = program_function(module, name);
        std::lock_guard hold(lock);
        known[name] = f;
    }
    return f ? host->call_program(f, types, arguments) : 0;
}

namespace {

void sleep_until(uint64_t ns) {
    for (;;) {
        uint64_t now = clock_gettime_nsec_np(CLOCK_UPTIME_RAW);
        if (now >= ns) return;
        nap(std::chrono::nanoseconds(ns - now));
    }
}

constexpr size_t VIDEO_MEMORY = 508u << 20;

struct Info40 { DWORD size; LONG width, height; WORD planes, bits; DWORD compression, image, x, y, used, important, colors[4]; };

mbi_display display() { mbi_display d = {}; d.size = sizeof d; if (host->display_info(0, &d) != MBI_OK) { d.width = 1920; d.height = 1080; d.mode = { 1920, 1080, 60, 1 }; } return d; }
DWORD rate_of(const mbi_display_mode &m) { return m.refresh_denominator ? (m.refresh_numerator + m.refresh_denominator / 2) / m.refresh_denominator : 60; }

// The refreshes of a mode's own rate, from the time of one of the display's: programs of DirectDraw's time go by them, so they
// come as often as the mode has them also on a display that is faster.
uint64_t first_refresh() {
    static uint64_t base;
    static std::once_flag once;
    std::call_once(once, [] { host->display_wait(0, &base); });
    return base;
}
uint64_t now_ns() { return clock_gettime_nsec_np(CLOCK_UPTIME_RAW); }
double period_of(DWORD rate) { return 1e9 / (rate ? rate : 60); }
// Where it is between two: from 0 to 1. The last part is the blank.
double phase(DWORD rate) {
    double t = double(now_ns() - first_refresh()) / period_of(rate);
    return t - double(int64_t(t));
}
void wait_refresh(DWORD rate) {
    if (rate >= rate_of(display().mode)) { host->display_wait(0, nullptr); return; }
    uint64_t base = first_refresh();
    double period = period_of(rate);
    sleep_until(base + uint64_t(double(uint64_t(double(now_ns() - base) / period) + 1) * period));
}
constexpr double SHOWN = 0.96;

DDSURFACEDESC2 mode_desc(const Mode &m, bool rated) {
    DDSURFACEDESC2 d = {};
    d.size = sizeof d;
    d.flags = DDSD_HEIGHT | DDSD_WIDTH | DDSD_PITCH | DDSD_PIXELFORMAT | DDSD_REFRESHRATE;
    d.width = m.width;
    d.height = m.height;
    d.mips = rated ? m.rate : 0;
    d.format = rgb_format(m.bits);
    d.pitch = LONG(row_bytes(d.format, d.width));
    return d;
}
bool like(const DDSURFACEDESC2 &d, const DDSURFACEDESC2 &want) {
    if (want.flags & DDSD_WIDTH && d.width != want.width) return false;
    if (want.flags & DDSD_HEIGHT && d.height != want.height) return false;
    if (want.flags & DDSD_REFRESHRATE && want.mips && d.mips && d.mips != want.mips) return false;
    if (want.flags & DDSD_PIXELFORMAT && !same_format(d.format, want.format)) return false;
    return !(want.flags & DDSD_CAPS) || (d.caps.caps & want.caps.caps) == want.caps.caps;
}

void show_loop(std::shared_ptr<View> v) {
    bool missed = false;
    for (;;) {
        uint64_t now;
        {
            std::unique_lock l(v->m);
            // A picture that couldn't be shown, as there was nothing to draw into, comes again: it may be the program's last.
            if (missed) v->cv.wait_for(l, std::chrono::milliseconds(100), [&] { return v->end || v->want != v->done; });
            else v->cv.wait(l, [&] { return v->end || v->want != v->done; });
            if (v->end) return;
            now = v->want;
        }
        uint64_t window = 0;
        RECT part{};
        bool there;
        { Hold h(big); there = v->draw && v->draw->target(window, part); }
        auto width = uint32_t(part.right - part.left), height = uint32_t(part.bottom - part.top);
        mbi_window i = {};
        i.size = sizeof i;
        void *layer = there && host->window_info(window, &i) == MBI_OK && i.visible && !i.occluded ? host->window_layer(window) : nullptr;
        bool shown = false;
        if (layer) {
            if (!layer_fits(layer, width, height)) {
                mbi_layer_config c = {};
                c.size = sizeof c;
                c.drawable_width = width;
                c.drawable_height = height;
                c.pixel_format = 80;                                    // BGRA8Unorm
                c.drawable_count = 3;
                c.opaque = 1;
                host->layer_configure(window, &c);
            }
            shown = show_picture(layer, width, height, [&](uint8_t *to, size_t stride) { Hold h(big); return v->draw && v->draw->fill(part, to, stride); });
            layer_release(layer);
        }
        // The program goes on at the display's speed also when nobody sees it.
        if (!shown) host->display_wait(0, nullptr);
        missed = !shown && there;
        { std::lock_guard l(v->m); v->done = now; }
        v->cv.notify_all();
    }
}

} // namespace

std::vector<Mode> all_modes() {
    std::vector<Mode> all;
    auto add = [&](DWORD w, DWORD h, DWORD rate) { for (auto &m : all) if (m.width == w && m.height == h && m.rate == rate) return; all.push_back({ w, h, 32, rate }); };
    DWORD usual = rate_of(display().mode);
    mbi_display_mode m;
    for (uint32_t i = 0; host->display_mode(0, i, &m) == MBI_OK; i++) add(m.width, m.height, rate_of(m));
    // Those that programs of DirectDraw's time expect of every card.
    static constexpr DWORD old[][2] = { { 320, 200 }, { 320, 240 }, { 400, 300 }, { 512, 384 }, { 640, 400 }, { 640, 480 }, { 800, 600 }, { 1024, 768 }, { 1152, 864 }, { 1280, 960 }, { 1280, 1024 } };
    auto d = display();
    for (auto &o : old) if (LONG(o[0]) <= d.width && LONG(o[1]) <= d.height) { add(o[0], o[1], 60); add(o[0], o[1], usual); }
    std::sort(all.begin(), all.end(), [](const Mode &a, const Mode &b) { return a.width != b.width ? a.width < b.width : a.height != b.height ? a.height < b.height : a.rate < b.rate; });
    return all;
}

Draw::Draw() {
    one.d = two.d = four.d = seven.d = this;
    view->draw = this;
    draws.push_back(this);
}
Draw::~Draw() {
    draws.erase(std::remove(draws.begin(), draws.end(), this), draws.end());
    view->draw = nullptr;
    { std::lock_guard l(view->m); view->end = true; }
    view->cv.notify_all();
}
void Draw::released() { if (!total && !holds) delete this; }
Mode Draw::now() const {
    if (mode.width) return mode;
    auto d = display();
    return { DWORD(d.width), DWORD(d.height), 32, rate_of(d.mode) };
}
Surface *Draw::primary() const { for (auto *s : surfaces) if (s->primary()) return s; return nullptr; }

HRESULT Draw::create(DDSURFACEDESC2 want, int version, Surface **out) {
    if (!level) return DDERR_NOCOOPERATIVELEVELSET;
    if (!(want.flags & DDSD_CAPS)) want.caps = {};
    DWORD caps = want.caps.caps;
    bool primary_ = caps & DDSCAPS_PRIMARYSURFACE;
    if (caps & DDSCAPS_OVERLAY) return DDERR_NOOVERLAYHW;
    if (caps & DDSCAPS_SYSTEMMEMORY && caps & DDSCAPS_VIDEOMEMORY) return DDERR_INVALIDCAPS;
    DDSURFACEDESC2 d = {};
    d.size = sizeof d;
    Mode m = now();
    if (primary_) {
        if (want.flags & (DDSD_WIDTH | DDSD_HEIGHT | DDSD_PIXELFORMAT)) return DDERR_INVALIDPARAMS;
        if (primary()) return DDERR_PRIMARYSURFACEALREADYEXISTS;
        d.width = m.width;
        d.height = m.height;
        d.format = rgb_format(m.bits);
    } else {
        if (!(want.flags & DDSD_WIDTH) || !(want.flags & DDSD_HEIGHT) || !want.width || !want.height || want.width > 16384 || want.height > 16384) return DDERR_INVALIDPARAMS;
        d.width = want.width;
        d.height = want.height;
        d.format = want.flags & DDSD_PIXELFORMAT ? want.format : rgb_format(m.bits);
        d.format.size = 32;
        if (caps & DDSCAPS_ZBUFFER && !(want.flags & DDSD_PIXELFORMAT)) {
            DWORD depth = want.flags & DDSD_ZBUFFERBITDEPTH ? want.mips : 16;
            // A mask is where Direct3D 7 has the depth's: r is the stencil's bits, and g the depth's.
            d.format = { 32, DDPF_ZBUFFER, 0, depth, 0, depth == 16 ? 0xFFFF : depth == 24 || depth == 32 ? 0xFFFFFF : 0u, 0, 0 };
            if (depth == 32) d.format.g = 0xFFFFFFFF;
        }
        if (!pixel_bits(d.format)) return DDERR_INVALIDPIXELFORMAT;
    }
    if (caps & DDSCAPS_FLIP && !(caps & DDSCAPS_COMPLEX)) return DDERR_INVALIDCAPS;
    DWORD backs = want.flags & DDSD_BACKBUFFERCOUNT ? want.backs : 0;
    if (caps & DDSCAPS_FLIP && !backs) return DDERR_INVALIDPARAMS;
    if (backs && !(caps & DDSCAPS_FLIP)) return DDERR_INVALIDCAPS;
    if (primary_ && backs && !exclusive()) return DDERR_NOEXCLUSIVEMODE;
    if (backs > 8) return DDERR_INVALIDPARAMS;
    bool cube = want.caps.caps2 & DDSCAPS2_CUBEMAP && caps & DDSCAPS_TEXTURE;
    DWORD levels = 1;
    if (caps & DDSCAPS_MIPMAP && caps & DDSCAPS_TEXTURE && (caps & DDSCAPS_COMPLEX || want.flags & DDSD_MIPMAPCOUNT)) {
        DWORD most = 1;
        for (DWORD s = std::max(d.width, d.height); s > 1; s /= 2) most++;
        levels = want.flags & DDSD_MIPMAPCOUNT && want.mips ? std::min(want.mips, most) : most;
    }
    if (!(caps & DDSCAPS_SYSTEMMEMORY)) caps |= DDSCAPS_VIDEOMEMORY | (caps & DDSCAPS_NONLOCALVIDMEM ? 0 : DDSCAPS_LOCALVIDMEM);
    if (!(caps & (DDSCAPS_PRIMARYSURFACE | DDSCAPS_TEXTURE | DDSCAPS_ZBUFFER | DDSCAPS_3DDEVICE | DDSCAPS_OFFSCREENPLAIN | DDSCAPS_FLIP))) caps |= DDSCAPS_OFFSCREENPLAIN;
    d.flags = DDSD_CAPS | DDSD_WIDTH | DDSD_HEIGHT | DDSD_PIXELFORMAT;
    static constexpr struct { DWORD flag; DDCOLORKEY DDSURFACEDESC2::*key; } keys[] = { { DDSD_CKDESTOVERLAY, &DDSURFACEDESC2::dest_overlay }, { DDSD_CKDESTBLT, &DDSURFACEDESC2::dest_blt }, { DDSD_CKSRCOVERLAY, &DDSURFACEDESC2::src_overlay }, { DDSD_CKSRCBLT, &DDSURFACEDESC2::src_blt } };
    for (auto &k : keys) if (want.flags & k.flag) { d.flags |= k.flag; d.*k.key = want.*k.key; }
    if (want.flags & DDSD_TEXTURESTAGE) { d.flags |= DDSD_TEXTURESTAGE; d.stage = want.stage; }
    auto group = std::make_shared<Group>();
    HRESULT r = DD_OK;
    auto add = [&](DDSURFACEDESC2 one) { auto *s = new Surface(this, group, one); if (r >= 0) r = s->allocate(); if (r >= 0 && !s->is(DDSCAPS_SYSTEMMEMORY)) used += s->pixels->size; return s; };
    if (want.flags & DDSD_LPSURFACE && want.surface) {
        if (caps & DDSCAPS_VIDEOMEMORY || !(want.flags & DDSD_PITCH) || levels > 1 || cube) return DDERR_INVALIDPARAMS;
        d.caps = want.caps;
        d.caps.caps = caps;
        d.flags |= DDSD_PITCH;
        d.pitch = want.pitch;
        auto *s = new Surface(this, group, d);
        s->pixels = std::make_shared<Pixels>(want.surface);
        *out = s;
        return DD_OK;
    }
    if (backs) {
        d.caps = want.caps;
        d.caps.caps = caps | DDSCAPS_FRONTBUFFER | (primary_ ? DDSCAPS_VISIBLE : 0);
        auto front = d;
        front.flags |= DDSD_BACKBUFFERCOUNT;
        front.backs = backs;
        Surface *first = add(front), *last = first;
        for (DWORD i = 0; i < backs; i++) {
            auto back = d;
            back.caps.caps = (caps & ~(DDSCAPS_PRIMARYSURFACE | DDSCAPS_FRONTBUFFER)) | (i ? 0 : DDSCAPS_BACKBUFFER);
            Surface *s = add(back);
            last->made.push_back(s);
            last = s;
        }
        last->made.push_back(first);
    } else {
        DWORD face = 0x400;                                             // DDSCAPS2_CUBEMAP_POSITIVEX, and the next five
        Surface *first = nullptr;
        for (int f = 0; f < (cube ? 6 : 1); f++, face <<= 1) {
            Surface *above = nullptr;
            for (DWORD l = 0; l < levels; l++) {
                auto one = d;
                one.caps = want.caps;
                one.caps.caps = caps | (primary_ ? DDSCAPS_VISIBLE : 0);
                one.width = std::max<DWORD>(1, d.width >> l);
                one.height = std::max<DWORD>(1, d.height >> l);
                if (caps & DDSCAPS_MIPMAP) { one.flags |= DDSD_MIPMAPCOUNT; one.mips = levels - l; }
                if (l) one.caps.caps2 |= DDSCAPS2_MIPMAPSUBLEVEL;
                if (cube) one.caps.caps2 = (one.caps.caps2 & ~DDSCAPS2_ALLFACES) | DDSCAPS2_CUBEMAP | face;
                Surface *s = add(one);
                if (above) above->made.push_back(s);
                else if (first) first->made.push_back(s);
                if (!first) first = s;
                above = s;
            }
        }
    }
    Surface *s = group->all.front();
    if (r < 0) { s->hold(); s->let_go(); return r; }
    *out = s;
    return DD_OK;
}

void Draw::refit() {
    Surface *p = primary();
    if (!p) return;
    Mode m = now();
    auto format = rgb_format(m.bits);
    if (p->desc.width == m.width && p->desc.height == m.height && same_format(p->desc.format, format)) return;
    for (auto *s : p->group->all) {
        s->desc.width = m.width;
        s->desc.height = m.height;
        s->desc.format = format;
        if (!is_indexed(format)) s->palette = {};
        s->dib.drop();
        s->lent = false;
        used -= std::min(used, s->pixels ? s->pixels->size : 0);
        s->allocate();
        used += s->pixels->size;
        s->touched();
    }
}
HRESULT Draw::set_mode(DWORD width, DWORD height, DWORD bits, DWORD rate) {
    if (bits != 8 && bits != 16 && bits != 24 && bits != 32) return DDERR_INVALIDMODE;
    // Without a rate Windows takes the usual one of 60, whatever else the display can do.
    DWORD best = 0;
    for (auto &m : all_modes()) if (m.width == width && m.height == height && (!rate || m.rate == rate) && (!best || (best > 60 && m.rate < best && m.rate >= 60) || (best < 60 && m.rate > best))) best = m.rate;
    if (!best) return DDERR_INVALIDMODE;
    uint64_t w = 0;
    {
        Hold h(big);
        if (!level) return DDERR_NOCOOPERATIVELEVELSET;
        mode = { width, height, bits, best };
        if (exclusive()) w = window;
    }
    // Messages go to the program's window now, which may call DirectDraw: not under the lock.
    if (w) {
        mbi_display_mode m = { width, height, best, 1 };
        host->window_full_screen(w, 1, &m);
    } else {
        // A DEVMODEA of 156 bytes, with the size and the depth.
        struct { char name[32]; WORD version, driver, size, extra; DWORD fields; BYTE rest[60]; DWORD bits, width, height, flags, rate, more[8]; } dev = {};
        static_assert(sizeof dev == 156 && offsetof(decltype(dev), bits) == 104);
        dev.size = 156;
        dev.fields = 0x40000 | 0x80000 | 0x100000;
        dev.bits = 32;
        dev.width = width;
        dev.height = height;
        user("ChangeDisplaySettingsA", "i{in:u8*=156}I", &dev, 4);
    }
    Hold h(big);
    refit();
    return DD_OK;
}

uint64_t Draw::shown_in() const {
    if (exclusive()) return window;
    if (auto *p = primary(); p && p->clipper && p->clipper->window) return p->clipper->window;
    return window ? window : user("GetForegroundWindow", "k");
}
bool Draw::target(uint64_t &w, RECT &part) {
    Surface *p = primary();
    if (!p || !(w = shown_in())) return false;
    part = p->all();
    if (exclusive()) return true;
    mbi_window i = {};
    i.size = sizeof i;
    if (host->window_info(w, &i) != MBI_OK) return false;
    part = meet(part, { i.screen_x, i.screen_y, i.screen_x + i.width, i.screen_y + i.height });
    return !empty(part);
}
bool Draw::fill(const RECT &part, uint8_t *to, size_t stride) {
    Surface *p = primary();
    if (!p || !p->pixels) return false;
    static constexpr DDPIXELFORMAT full = { 32, DDPF_RGB, 0, 32, 0xFF0000, 0xFF00, 0xFF, 0 };
    How how;
    Ramp r;
    if (ramp) {
        for (int i = 0; i < 256; i++) { r.red[i] = uint8_t(ramp->red[i] >> 8); r.green[i] = uint8_t(ramp->green[i] >> 8); r.blue[i] = uint8_t(ramp->blue[i] >> 8); }
        how.ramp = &r;
    }
    auto from = p->picture();
    PALETTEENTRY colors[256];
    if (from.palette && p->palette && !(p->palette->caps & DDPCAPS_ALLOW256)) {
        // The first and the last are black and white unless the palette may have all of them.
        memcpy(colors, from.palette, sizeof colors);
        colors[0] = { 0, 0, 0, 0 };
        colors[255] = { 255, 255, 255, 0 };
        from.palette = colors;
    }
    RECT inside = meet(part, p->all());
    if (empty(inside)) return false;
    Picture dest = { to, stride, part.right - part.left, part.bottom - part.top, &full, nullptr };
    RECT all = { 0, 0, inside.right - inside.left, inside.bottom - inside.top };
    return copy_pixels(dest, all, all, from, inside, how);
}
void Draw::show(const RECT &box) {
    uint64_t w = shown_in();
    if (!w) return;
    if (exclusive() || layered.count(w)) {
        if (!view->started) { view->started = true; std::thread(show_loop, view).detach(); }
        { std::lock_guard l(view->m); view->want++; }
        view->cv.notify_all();
        return;
    }
    mbi_window i = {};
    i.size = sizeof i;
    if (host->window_info(w, &i) != MBI_OK) return;
    RECT part = meet(box, { i.screen_x, i.screen_y, i.screen_x + i.width, i.screen_y + i.height });
    if (empty(part)) return;
    LONG width = part.right - part.left, height = part.bottom - part.top;
    if (!copy.resize(size_t(width) * 4 * size_t(height)) || !fill(part, copy.data(), size_t(width) * 4)) return;
    Info40 info = { 40, width, -height, 1, 32, 0, 0, 0, 0, 0, 0, {} };
    uint64_t dc = user("GetDC", "kk", w);
    if (!dc) return;
    gdi("SetDIBitsToDevice", "ikiiIIiiIIp{in:u32*=14}I", dc, part.left - i.screen_x, part.top - i.screen_y, width, height, 0, 0, 0, height, copy.data(), &info, 0);
    user("ReleaseDC", "ikk", w, dc);
}
void Draw::read_back(const RECT &box) {
    Surface *p = primary();
    if (!p || exclusive()) return;
    uint64_t w = shown_in();
    mbi_window i = {};
    i.size = sizeof i;
    if (!w || layered.count(w) || host->window_info(w, &i) != MBI_OK) return;
    RECT part = meet(meet(box, p->all()), { i.screen_x, i.screen_y, i.screen_x + i.width, i.screen_y + i.height });
    static constexpr DDPIXELFORMAT full = { 32, DDPF_RGB, 0, 32, 0xFF0000, 0xFF00, 0xFF, 0 };
    if (empty(part) || is_indexed(p->desc.format) || !screen.make(i.width, i.height, full)) return;
    LONG width = part.right - part.left, height = part.bottom - part.top, x = part.left - i.screen_x, y = part.top - i.screen_y;
    uint64_t dc = user("GetDC", "kk", w);
    if (!dc) return;
    gdi("BitBlt", "ikiiiikiiI", screen.dc, x, y, width, height, dc, x, y, 0x00CC0020);
    gdi("GdiFlush", "i");
    user("ReleaseDC", "ikk", w, dc);
    copy_pixels(p->picture(), part, part, { screen.at, screen.pitch, i.width, i.height, &full, nullptr }, { x, y, x + width, y + height }, {});
}
void Draw::wait_shown(DWORD refreshes) {
    DWORD rate;
    uint64_t at, close_by = 0;
    {
        Hold h(big);
        rate = now().rate;
        double period = period_of(rate) * refreshes;
        uint64_t t = now_ns();
        // From one to the next, so that being late once doesn't add up; but not for what is long ago.
        next_flip = next_flip && double(t) < double(next_flip) + period ? next_flip + uint64_t(period) : t;
        at = next_flip;
        // The layer waits for the display itself when the display is as slow as the mode. That is taken for the wait only
        // when it came close to the time: a display can refresh more often than it says (one that changes its rate does),
        // and a layer with free pictures doesn't wait at all, and neither may make the program faster than its mode.
        if (refreshes == 1 && rate >= rate_of(display().mode)) close_by = uint64_t(period / 4);
    }
    {
        std::unique_lock l(view->m);
        view->cv.wait_for(l, std::chrono::milliseconds(200), [&] { return view->done == view->want; });
    }
    if (now_ns() + close_by < at) sleep_until(at);
}

// The faces.
template <class I> HRESULT DrawBase<I>::QueryInterface(const GUID &iid, mbi::any out) {
    if (!out) return DDERR_INVALIDPARAMS;
    *out = nullptr;
    Hold h(big);
    auto give = [&](auto *f) { f->AddRef(); *out = f; return DD_OK; };
    if (iid == mbi::iid<IDirectDraw> || iid == mbi::iid<IUnknown>) return give(&d->one);
    if (iid == mbi::iid<IDirectDraw2>) return give(&d->two);
    if (iid == mbi::iid<IDirectDraw4>) return give(&d->four);
    if (iid == mbi::iid<IDirectDraw7>) return give(&d->seven);
    return E_NOINTERFACE;
}
template <class I> ULONG DrawBase<I>::AddRef() { Hold h(big); d->total++; return ++references; }
template <class I> ULONG DrawBase<I>::Release() {
    uint64_t back = 0;
    bool plain = false;
    ULONG left;
    {
        Hold h(big);
        if (!references) return 0;
        left = --references;
        if (!--d->total) {
            // The display is as it was when nobody has the object any more.
            if (d->exclusive()) back = d->window; else plain = d->mode.width != 0;
            d->level = 0;
            d->mode = {};
            d->released();
        }
    }
    if (back) host->window_full_screen(back, 0, nullptr);
    if (plain) user("ChangeDisplaySettingsA", "ipI", 0, 0);
    return left;
}
template <class I> HRESULT DrawBase<I>::CreateClipper(DWORD flags, IDirectDrawClipper **out, IUnknown *outer) {
    if (!out || flags) return DDERR_INVALIDPARAMS;
    *out = nullptr;
    if (outer) return CLASS_E_NOAGGREGATION;
    *out = new Clipper;
    return DD_OK;
}
template <class I> HRESULT DrawBase<I>::CreatePalette(DWORD flags, const void *entries, IDirectDrawPalette **out, IUnknown *outer) {
    if (!out || !entries) return DDERR_INVALIDPARAMS;
    *out = nullptr;
    if (outer) return CLASS_E_NOAGGREGATION;
    DWORD size = flags & (DDPCAPS_1BIT | DDPCAPS_2BIT | DDPCAPS_4BIT | DDPCAPS_8BIT);
    if (!size || size & (size - 1) || (flags & DDPCAPS_8BITENTRIES && size == DDPCAPS_8BIT)) return DDERR_INVALIDPARAMS;
    *out = new Palette(flags & (size | DDPCAPS_8BITENTRIES | DDPCAPS_ALLOW256 | DDPCAPS_ALPHA), entries);
    return DD_OK;
}
template <class I> HRESULT DrawBase<I>::CreateSurface(const D *desc, S **out, IUnknown *outer) {
    if (!out || !desc) return DDERR_INVALIDPARAMS;
    *out = nullptr;
    if (outer) return CLASS_E_NOAGGREGATION;
    Hold h(big);
    Surface *s = nullptr;
    HRESULT r = d->create(newer(desc), Of<I>::version, &s);
    if (r < 0) {
        say(MBI_LOG_INFO, "DirectDraw: no surface with flags %08x and caps %08x of %ux%u: %08x", desc->flags, desc->caps.caps, desc->width, desc->height, r);
        return r;
    }
    *out = s->template face<S>();
    (*out)->AddRef();
    return DD_OK;
}
template <class I> HRESULT DrawBase<I>::DuplicateSurface(S *surface, S **out) {
    if (!out) return DDERR_INVALIDPARAMS;
    *out = nullptr;
    Hold h(big);
    Surface *s = surface_of(surface);
    if (!s) return DDERR_INVALIDOBJECT;
    if (s->is(DDSCAPS_PRIMARYSURFACE | DDSCAPS_FLIP | DDSCAPS_COMPLEX)) return dd(610);                       // DDERR_CANTDUPLICATE
    auto *n = new Surface(d, std::make_shared<Group>(), s->desc);
    n->pixels = s->pixels;
    *out = n->template face<S>();
    (*out)->AddRef();
    return DD_OK;
}
template <class I> HRESULT DrawBase<I>::EnumDisplayModes(DWORD flags, const D *want, void *context, HRESULT (*each)(const D *, void *)) {
    if (!each) return DDERR_INVALIDPARAMS;
    DDSURFACEDESC2 w = want ? newer(want) : DDSURFACEDESC2{};
    w.flags &= DDSD_WIDTH | DDSD_HEIGHT | DDSD_PIXELFORMAT | DDSD_REFRESHRATE;
    auto modes = all_modes();
    for (DWORD bits : { 8, 16, 32 }) for (size_t i = 0; i < modes.size(); i++) {
        bool rates = flags & 1;                                         // DDEDM_REFRESHRATES
        if (!rates && i && modes[i - 1].width == modes[i].width && modes[i - 1].height == modes[i].height) continue;
        Mode m = modes[i];
        m.bits = bits;
        auto d2 = mode_desc(m, rates);
        if (!like(d2, w)) continue;
        D one;
        older(d2, &one);
        if (!each(&one, context)) return DD_OK;
    }
    return DD_OK;
}
template <class I> HRESULT DrawBase<I>::EnumSurfaces(DWORD flags, const D *want, void *context, HRESULT (*each)(S *, const D *, void *)) {
    if (!each) return DDERR_INVALIDPARAMS;
    bool all = flags & 1, no = flags & 4;
    if (!all && !want) return DDERR_INVALIDPARAMS;
    std::vector<std::pair<S *, D>> list;
    {
        Hold h(big);
        DDSURFACEDESC2 w = want ? newer(want) : DDSURFACEDESC2{};
        if (flags & 8) {                                                // DDENUMSURFACES_CANBECREATED
            Surface *s = nullptr;
            if (d->create(w, Of<I>::version, &s) < 0) return DD_OK;
            list.emplace_back(s->template face<S>(), D{});
            older(s->desc, &list.back().second);
        } else for (auto *s : d->surfaces) {
            if (!all && like(s->desc, w) == no) continue;
            list.emplace_back(s->template face<S>(), D{});
            older(s->desc, &list.back().second);
        }
        for (auto &l : list) l.first->AddRef();
    }
    bool on = true;
    for (auto &[f, one] : list) if (on) on = each(f, &one, context) != 0; else f->Release();
    return DD_OK;
}
template <class I> HRESULT DrawBase<I>::GetCaps(DDCAPS *driver, DDCAPS *emulation) {
    if (!driver && !emulation) return DDERR_INVALIDPARAMS;
    Hold h(big);
    DDCAPS c = {};
    // Blits of every kind, with stretching, keys, fills, from FOURCC formats and from system memory; palettes; the scan line.
    constexpr DWORD BLITS = 0x40 | 0x80 | 0x100 | 0x200 | 0x400000 | 0x4000000 | 0x10000000 | 0x20000000 | 0x40000000, KEYS = 1 | 2 | 0x200 | 0x400,
        EFFECTS = 0x40 | 0x80 | 0x400 | 0x800 | 0x1000 | 0x2000 | 0x4000 | 0x8000 | 0x10000 | 0x20000;
    c.caps = BLITS | 0x400 | 0x8000 | 0x10000 | 0x20000 | 0x80000000;
    c.caps2 = 1 | 0x1000 | 0x20000 | 0x80000 | 0x200000 | 0x400000;
    c.key = KEYS;
    c.fx = EFFECTS;
    c.palette = DDPCAPS_8BIT | DDPCAPS_ALLOW256 | 0x10 | 0x20;
    c.total = VIDEO_MEMORY;
    c.free = DWORD(VIDEO_MEMORY - std::min(VIDEO_MEMORY, d->used));
    c.fourccs = 2;
    for (int i = 0; i < 16; i++) { int rop = i * 17; c.rops[rop / 32] |= 1u << (rop % 32); }
    for (auto *part : { c.svb, c.vsb, c.ssb }) { part[0] = BLITS; part[1] = KEYS; part[2] = EFFECTS; memcpy(part + 3, c.rops, sizeof c.rops); }
    c.surfaces.caps = c.old_caps = DDSCAPS_BACKBUFFER | DDSCAPS_COMPLEX | DDSCAPS_FLIP | DDSCAPS_FRONTBUFFER | DDSCAPS_OFFSCREENPLAIN | 0x100 | DDSCAPS_PRIMARYSURFACE | DDSCAPS_SYSTEMMEMORY | DDSCAPS_VIDEOMEMORY | DDSCAPS_VISIBLE
        | DDSCAPS_OWNDC | DDSCAPS_LOCALVIDMEM | DDSCAPS_NONLOCALVIDMEM;
    // The structure grew with the versions: as much as the program has.
    for (auto *to : { driver, emulation }) if (to) {
        DWORD size = to->size;
        if (size < 8 || size > sizeof c) return DDERR_INVALIDPARAMS;
        memcpy(static_cast<void *>(to), &c, size);
        to->size = size;
    }
    return DD_OK;
}
template <class I> HRESULT DrawBase<I>::GetDisplayMode(mbi::io<D> desc) { if (!desc) return DDERR_INVALIDPARAMS; Hold h(big); older(mode_desc(d->now(), true), static_cast<D *>(desc)); return DD_OK; }
template <class I> HRESULT DrawBase<I>::GetFourCCCodes(DWORD *count, DWORD *codes) {
    if (!count) return DDERR_INVALIDPARAMS;
    static constexpr DWORD all[] = { fourcc("YUY2"), fourcc("UYVY") };
    for (DWORD i = 0; codes && i < 2 && i < *count; i++) codes[i] = all[i];
    *count = 2;
    return DD_OK;
}
template <class I> HRESULT DrawBase<I>::GetGDISurface(S **out) {
    if (!out) return DDERR_INVALIDPARAMS;
    *out = nullptr;
    Hold h(big);
    Surface *p = d->primary();
    if (!p) return DDERR_NOTFOUND;
    *out = p->template face<S>();
    (*out)->AddRef();
    return DD_OK;
}
template <class I> HRESULT DrawBase<I>::GetMonitorFrequency(DWORD *hertz) { if (!hertz) return DDERR_INVALIDPARAMS; Hold h(big); *hertz = d->now().rate; return DD_OK; }
template <class I> HRESULT DrawBase<I>::GetScanLine(DWORD *line) {
    if (!line) return DDERR_INVALIDPARAMS;
    DWORD height, rate;
    { Hold h(big); auto m = d->now(); height = m.height; rate = m.rate; }
    *line = DWORD(phase(rate) * height / SHOWN);
    return *line >= height ? DDERR_VERTICALBLANKINPROGRESS : DD_OK;
}
template <class I> HRESULT DrawBase<I>::GetVerticalBlankStatus(BOOL *in) { if (!in) return DDERR_INVALIDPARAMS; DWORD rate; { Hold h(big); rate = d->now().rate; } *in = phase(rate) >= SHOWN; return DD_OK; }
template <class I> HRESULT DrawBase<I>::Initialize(const void *) { Hold h(big); return std::exchange(d->fresh, false) ? DD_OK : DDERR_ALREADYINITIALIZED; }
template <class I> HRESULT DrawBase<I>::RestoreDisplayMode() {
    uint64_t w = 0;
    {
        Hold h(big);
        if (!d->mode.width) return DD_OK;
        d->mode = {};
        if (d->exclusive()) w = d->window;
    }
    if (w) host->window_full_screen(w, 1, nullptr); else user("ChangeDisplaySettingsA", "ipI", 0, 0);
    Hold h(big);
    d->refit();
    return DD_OK;
}
template <class I> HRESULT DrawBase<I>::SetCooperativeLevel(HWND window, DWORD flags) {
    if (flags & (DDSCL_SETFOCUSWINDOW | DDSCL_SETDEVICEWINDOW) && !(flags & (DDSCL_NORMAL | DDSCL_EXCLUSIVE))) return DD_OK;
    bool exclusive = flags & DDSCL_EXCLUSIVE;
    if (exclusive ? !(flags & DDSCL_FULLSCREEN) || flags & DDSCL_NORMAL || !window : !(flags & DDSCL_NORMAL)) return DDERR_INVALIDPARAMS;
    if (window && !user("IsWindow", "ik", uint64_t(window))) return DDERR_INVALIDPARAMS;
    uint64_t before = 0, now = window ? user("GetAncestor", "kkI", uint64_t(window), 2) : 0;
    if (!now) now = window;
    Mode m;
    bool reset = false;
    {
        Hold h(big);
        if (d->exclusive() && (!exclusive || d->window != now)) before = d->window;
        if (before && !exclusive) { reset = d->mode.width != 0; d->mode = {}; }
        bool stays = exclusive && d->exclusive() && d->window == now;
        d->level = flags;
        d->window = exclusive ? now : uint64_t(window);
        m = d->mode;
        if (stays) return DD_OK;
    }
    if (before) host->window_full_screen(before, 0, nullptr);
    if (exclusive) {
        mbi_display_mode mode = { m.width, m.height, m.rate, 1 };
        host->window_full_screen(now, 1, m.width ? &mode : nullptr);
    }
    if (reset) { Hold h(big); d->refit(); }
    return DD_OK;
}
template <class I> HRESULT DrawBase<I>::WaitForVerticalBlank(DWORD flags, HANDLE) {
    if (flags != 1 && flags != 4) return flags == 2 ? DDERR_UNSUPPORTED : DDERR_INVALIDPARAMS;
    DWORD rate;
    { Hold h(big); rate = d->now().rate; }
    wait_refresh(rate);
    // DDWAITVB_BLOCKEND: the blank is before the refresh, so that is its end. DDWAITVB_BLOCKBEGIN has the same moment.
    return DD_OK;
}
HRESULT Draw1::SetDisplayMode(DWORD width, DWORD height, DWORD bits) { return d->set_mode(width, height, bits, 0); }
template <class I> HRESULT Draw2<I>::SetDisplayMode(DWORD width, DWORD height, DWORD bits, DWORD rate, DWORD) { return this->d->set_mode(width, height, bits, rate); }
template <class I> HRESULT Draw2<I>::GetAvailableVidMem(typename Of<I>::C *, DWORD *total, DWORD *free) {
    Hold h(big);
    if (total) *total = VIDEO_MEMORY;
    if (free) *free = DWORD(VIDEO_MEMORY - std::min(VIDEO_MEMORY, this->d->used));
    return DD_OK;
}
template <class I> HRESULT Draw4<I>::GetSurfaceFromDC(HANDLE dc, typename Of<I>::S **out) {
    if (!out) return DDERR_INVALIDPARAMS;
    *out = nullptr;
    Hold h(big);
    for (auto *s : this->d->surfaces) if (s->lent && s->dib.dc == dc) { *out = s->template face<typename Of<I>::S>(); (*out)->AddRef(); return DD_OK; }
    return DDERR_NOTFOUND;
}
template <class I> HRESULT Draw4<I>::GetDeviceIdentifier(void *to, DWORD) {
    if (!to) return DDERR_INVALIDPARAMS;
    // The adapter as the graphics engines name it.
    DDDEVICEIDENTIFIER2 id = {};
    strcpy(id.driver, "nvldumd.dll");
    strcpy(id.text, "NVIDIA GeForce RTX 4080");
    id.version = int64_t(32) << 48 | int64_t(15) << 16 | 6094;
    id.vendor = 0x10DE;
    id.device = 0x2704;
    id.subsystem = 0x16EB10DE;
    id.revision = 0xA1;
    id.id = mbi::guid_of("D7B71E3E-6444-11CF-8E54-0B2517C2D435");
    id.whql = 1;
    memcpy(to, &id, Of<I>::version == 7 ? sizeof(DDDEVICEIDENTIFIER2) : sizeof(DDDEVICEIDENTIFIER));
    return DD_OK;
}
template struct DrawBase<IDirectDraw>;
template struct Draw2<IDirectDraw2>;
template struct Draw4<IDirectDraw4>;
template struct Draw4<IDirectDraw7>;
