// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// Surfaces, palettes and clippers, from Microsoft's documentation of their methods.
//
// Partial: no overlays, and a surface is never lost.
#include <set>
#include <unordered_map>
#include "objects.hpp"

std::recursive_mutex big;

namespace {

std::unordered_map<void *, Surface *> faces;
std::set<void *> palettes, clippers;

// Small pieces of memory of one size come from blocks of 64 KB, which stay for the next ones.
constexpr size_t SMALL = 0x8000, BLOCK = 0x10000;
std::map<size_t, std::vector<uint8_t *>> spare;
size_t piece(size_t size) { size_t p = 64; while (p < size) p *= 2; return p; }

// The size of each version's structures is the program's to set; what isn't is left alone.
struct Region { DWORD size, type, count, bytes; RECT bounds; };

} // namespace

Pixels::Pixels(size_t n) : size(n) {
    Hold h(big);
    if (n <= SMALL) {
        size_t p = piece(n);
        auto &list = spare[p];
        if (list.empty()) {
            void *block = nullptr;
            if (host->allocate(BLOCK, &block) != MBI_OK || !block) return;
            for (size_t i = 0; i < BLOCK; i += p) list.push_back(static_cast<uint8_t *>(block) + i);
        }
        at = list.back();
        list.pop_back();
        memset(at, 0, p);
        return;
    }
    void *block = nullptr;
    if (host->allocate(n, &block) == MBI_OK) at = static_cast<uint8_t *>(block);
}
Pixels::~Pixels() {
    if (!own || !at) return;
    Hold h(big);
    if (size <= SMALL) spare[piece(size)].push_back(at);
    else host->release(at);
}

bool Dib::make(LONG w, LONG h, const DDPIXELFORMAT &f) {
    if (dc && w == width && h == height) return true;
    drop();
    DWORD bits = pixel_bits(f);
    struct { DWORD size; LONG width, height; WORD planes, bits; DWORD compression, image, x, y, used, important, colors[256]; } info = { 40, w, -h, 1, WORD(bits), 0, 0, 0, 0, 0, 0, {} };
    if (bits == 16 || (bits == 32 && f.r != 0xFF0000)) { info.compression = 3; info.colors[0] = f.r; info.colors[1] = f.g; info.colors[2] = f.b; }
    dc = gdi("CreateCompatibleDC", "kk", 0);
    void *to = nullptr;
    bitmap = dc ? gdi("CreateDIBSection", "kk{in:u32*=266}I{out:ptr}kI", dc, &info, 0, &to, 0, 0) : 0;
    if (!bitmap || !to) { drop(); return false; }
    before = gdi("SelectObject", "kkk", dc, bitmap);
    at = static_cast<uint8_t *>(to);
    pitch = (size_t(w) * bits / 8 + 3) & ~size_t(3);
    width = w;
    height = h;
    return true;
}
void Dib::colors(const PALETTEENTRY *p) {
    DWORD quads[256];
    for (DWORD i = 0; i < 256; i++) quads[i] = p ? DWORD(p[i].red << 16 | p[i].green << 8 | p[i].blue) : i * 0x010101;
    gdi("SetDIBColorTable", "IkII{in:u32*=256}", dc, 0, 256, quads);
}
void Dib::drop() {
    if (before) gdi("SelectObject", "kkk", dc, before);
    if (bitmap) gdi("DeleteObject", "ik", bitmap);
    if (dc) gdi("DeleteDC", "ik", dc);
    dc = bitmap = before = 0;
    at = nullptr;
    width = height = 0;
}

// Palettes.
Palette::Palette(DWORD c, const void *from) : caps(c), count(c & DDPCAPS_1BIT ? 2 : c & DDPCAPS_2BIT ? 4 : c & DDPCAPS_4BIT ? 16 : 256) {
    Hold h(big);
    palettes.insert(static_cast<IDirectDrawPalette *>(this));
    if (from) take(0, count, from);
}
Palette::~Palette() { Hold h(big); palettes.erase(static_cast<IDirectDrawPalette *>(this)); }
Palette *ours(IDirectDrawPalette *p) { Hold h(big); return palettes.count(p) ? static_cast<Palette *>(p) : nullptr; }
void Palette::take(DWORD first, DWORD n, const void *from) {
    if (caps & DDPCAPS_8BITENTRIES) memcpy(indexes + first, from, n);
    else memcpy(entries + first, from, n * sizeof(PALETTEENTRY));
}
HRESULT Palette::GetCaps(DWORD *out) { if (!out) return DDERR_INVALIDPARAMS; Hold h(big); *out = caps; return DD_OK; }
HRESULT Palette::GetEntries(DWORD flags, DWORD first, DWORD n, void *to) {
    if (!to || flags || first > count || n > count - first) return DDERR_INVALIDPARAMS;
    Hold h(big);
    if (caps & DDPCAPS_8BITENTRIES) memcpy(to, indexes + first, n);
    else memcpy(to, entries + first, n * sizeof(PALETTEENTRY));
    return DD_OK;
}
HRESULT Palette::SetEntries(DWORD, DWORD first, DWORD n, const void *from) {
    if (!from || first > count || n > count - first) return DDERR_INVALIDPARAMS;
    Hold h(big);
    take(first, n, from);
    for (auto *d : draws) for (auto *s : d->surfaces) if (s->palette.get() == this) { s->touched(); if (s->primary()) s->changed(s->all()); }
    return DD_OK;
}

// Clippers.
Clipper::Clipper() { Hold h(big); clippers.insert(static_cast<IDirectDrawClipper *>(this)); }
Clipper::~Clipper() { Hold h(big); clippers.erase(static_cast<IDirectDrawClipper *>(this)); }
Clipper *ours(IDirectDrawClipper *c) { Hold h(big); return clippers.count(c) ? static_cast<Clipper *>(c) : nullptr; }
std::vector<RECT> Clipper::now() const {
    if (!window) return list;
    mbi_window i = {};
    i.size = sizeof i;
    if (host->window_info(window, &i) != MBI_OK || !i.visible) return {};
    return { { i.screen_x, i.screen_y, i.screen_x + i.width, i.screen_y + i.height } };
}
HRESULT Clipper::GetClipList(const RECT *box, void *region, DWORD *size) {
    if (!size) return DDERR_INVALIDPARAMS;
    Hold h(big);
    if (!window && !listed) return DDERR_NOCLIPLIST;
    std::vector<RECT> out;
    for (auto r : now()) { if (box) r = meet(r, *box); if (!empty(r)) out.push_back(r); }
    auto need = DWORD(32 + out.size() * 16);
    if (!region) { *size = need; return DD_OK; }
    if (*size < need) { *size = need; return DDERR_REGIONTOOSMALL; }
    *size = need;
    Region r = { 32, 1, DWORD(out.size()), DWORD(out.size() * 16), out.empty() ? RECT{} : out[0] };
    for (auto &o : out) r.bounds = { std::min(r.bounds.left, o.left), std::min(r.bounds.top, o.top), std::max(r.bounds.right, o.right), std::max(r.bounds.bottom, o.bottom) };
    memcpy(region, &r, 32);
    if (!out.empty()) memcpy(static_cast<uint8_t *>(region) + 32, out.data(), out.size() * 16);
    return DD_OK;
}
HRESULT Clipper::GetHWnd(mbi::out<HANDLE> out) { if (!out) return DDERR_INVALIDPARAMS; Hold h(big); *out = window; return DD_OK; }
HRESULT Clipper::IsClipListChanged(BOOL *out) { if (!out) return DDERR_INVALIDPARAMS; Hold h(big); *out = std::exchange(changed, false); return DD_OK; }
HRESULT Clipper::SetClipList(const void *region, DWORD) {
    Hold h(big);
    if (window) return DDERR_CLIPPERISUSINGHWND;
    list.clear();
    listed = region != nullptr;
    changed = true;
    if (!region) return DD_OK;
    Region r;
    memcpy(&r, region, 32);
    if (r.size < 32 || r.type != 1 || r.count > 0x10000) { listed = false; return DDERR_INVALIDCLIPLIST; }
    list.resize(r.count);
    if (r.count) memcpy(list.data(), static_cast<const uint8_t *>(region) + r.size, r.count * 16);
    return DD_OK;
}
HRESULT Clipper::SetHWnd(DWORD flags, HWND w) { if (flags) return DDERR_INVALIDPARAMS; Hold h(big); window = w; changed = true; return DD_OK; }

// Surfaces.
DDSURFACEDESC2 newer(const DDSURFACEDESC *d) {
    DDSURFACEDESC2 n = {};
    memcpy(&n, d, offsetof(DDSURFACEDESC, caps));
    n.size = sizeof n;
    n.flags &= ~DDSD_TEXTURESTAGE;
    n.caps.caps = d->caps.caps;
    return n;
}
void older(const DDSURFACEDESC2 &d, DDSURFACEDESC *to) {
    memcpy(static_cast<void *>(to), &d, offsetof(DDSURFACEDESC, caps));
    to->size = sizeof *to;
    to->caps.caps = d.caps.caps;
    if (d.caps.caps & DDSCAPS_ZBUFFER) { to->flags |= DDSD_ZBUFFERBITDEPTH; to->mips = d.format.bits; }
}

Surface *surface_of(void *face) { auto at = faces.find(face); return at == faces.end() ? nullptr : at->second; }

Surface::Surface(Draw *draw, std::shared_ptr<Group> g, const DDSURFACEDESC2 &d) : draw(draw), group(std::move(g)), desc(d) {
    one.s = two.s = three.s = four.s = seven.s = gamma.s = this;
    for (void *f : { static_cast<void *>(&one), static_cast<void *>(&two), static_cast<void *>(&three), static_cast<void *>(&four), static_cast<void *>(&seven) }) faces[f] = this;
    group->all.push_back(this);
    draw->surfaces.push_back(this);
    draw->holds++;
}
Surface::~Surface() {
    for (void *f : { static_cast<void *>(&one), static_cast<void *>(&two), static_cast<void *>(&three), static_cast<void *>(&four), static_cast<void *>(&seven) }) faces.erase(f);
    for (auto &p : privates) if (p.object) if (auto *u = static_cast<IUnknown *>(host->object_from_program(p.pointer, &mbi::interface<IUnknown>))) u->Release();
}
HRESULT Surface::allocate() {
    bool blocks = is_blocks(desc.format);
    size_t row = row_bytes(desc.format, desc.width), size = picture_bytes(desc.format, row, desc.height);
    desc.flags = (desc.flags & ~(DDSD_PITCH | DDSD_LINEARSIZE | DDSD_LPSURFACE)) | (blocks ? DDSD_LINEARSIZE : DDSD_PITCH);
    desc.pitch = LONG(blocks ? size : row);
    // Programs were careless at the end of a surface.
    auto p = std::make_shared<Pixels>(size + 64);
    if (!p->at) return E_OUTOFMEMORY;
    pixels = p;
    return DD_OK;
}
void Surface::let_go() {
    Hold h(big);
    if (total) total--;
    if (total) return;
    auto g = group;
    if (g->all.front() == this && !g->gone) {
        // The rest goes with the first. One that the program still has a reference to stays, but belongs to nothing.
        g->gone = true;
        auto &list = draw->surfaces;
        for (auto *s : g->all) { list.erase(std::remove(list.begin(), list.end(), s), list.end()); if (!s->is(DDSCAPS_SYSTEMMEMORY)) draw->used -= std::min(draw->used, s->pixels ? s->pixels->size : 0); }
        for (auto *s : g->all) s->detach(nullptr);
        for (auto *s : g->all) s->desc.caps.caps &= ~DDSCAPS_VISIBLE;
    }
    if (!g->gone) return;
    for (auto *s : g->all) if (s->total) return;
    Draw *d = draw;
    auto all = std::move(g->all);
    for (auto *s : all) { delete s; d->holds--; }
    d->released();
}
const PALETTEENTRY *Surface::colors() const {
    if (!is_indexed(desc.format)) return nullptr;
    if (palette && !(palette->caps & DDPCAPS_8BITENTRIES)) return palette->entries;
    if (auto *p = draw->primary(); p && p != this) return p->colors();
    return nullptr;
}
void Surface::changed(const RECT &box) { touched(); if (primary()) draw->show(box); }

HRESULT Surface::blt(const RECT *to_, Surface *source, const RECT *from_, DWORD flags, const DDBLTFX *fx) {
    RECT to = to_ ? *to_ : all();
    if (empty(to)) return DDERR_INVALIDRECT;
    if (locks && !reads) return DDERR_SURFACEBUSY;
    if (flags & (DDBLT_COLORFILL | DDBLT_DEPTHFILL | DDBLT_ROP | DDBLT_KEYSRCOVERRIDE | DDBLT_KEYDESTOVERRIDE | DDBLT_DDFX) && !fx) return DDERR_INVALIDPARAMS;
    if (flags & DDBLT_DDROPS) return DDERR_NODDROPSHW;
    std::vector<RECT> parts;
    if (clipper) {
        if (!clipper->window && !clipper->listed) return DDERR_NOCLIPLIST;
        for (auto r : clipper->now()) { r = meet(meet(r, to), all()); if (!empty(r)) parts.push_back(r); }
    } else {
        // Without a clipper all of it must be inside, but in a window the screen's edge is where the window is.
        if (to.left < 0 || to.top < 0 || to.right > LONG(desc.width) || to.bottom > LONG(desc.height)) { if (!primary() || draw->exclusive()) return DDERR_INVALIDRECT; }
        parts.push_back(meet(to, all()));
    }
    RECT seen = { LONG(desc.width), LONG(desc.height), 0, 0 };
    for (auto &r : parts) seen = { std::min(seen.left, r.left), std::min(seen.top, r.top), std::max(seen.right, r.right), std::max(seen.bottom, r.bottom) };
    int rop = 0xCC;
    if (flags & DDBLT_ROP) {
        rop = fx->rop >> 16 & 0xFF;
        if (rop >> 4 != (rop & 15)) return DDERR_NORASTEROPHW;
    }
    if (flags & (DDBLT_COLORFILL | DDBLT_DEPTHFILL)) {
        for (auto &r : parts) fill_pixels(picture(), r, DWORD(fx->fill));
        if (!empty(seen)) changed(seen);
        return DD_OK;
    }
    if (rop == 0 || rop == 0xFF) {
        // Black and white by the palette's places 0 and 255, as GDI has them.
        for (auto &r : parts) fill_pixels(picture(), r, rop ? 0xFFFFFFFF : 0);
        if (!empty(seen)) changed(seen);
        return DD_OK;
    }
    if (!source) return DDERR_INVALIDPARAMS;
    if (source->locks && !source->reads) return DDERR_SURFACEBUSY;
    RECT from = from_ ? *from_ : source->all();
    if (empty(from) || from.left < 0 || from.top < 0 || from.right > LONG(source->desc.width) || from.bottom > LONG(source->desc.height)) return DDERR_INVALIDRECT;
    How how;
    how.rop = rop;
    if (flags & DDBLT_KEYSRCOVERRIDE) { how.source_key = true; how.source = { fx->src_key.low, fx->src_key.low }; }
    else if (flags & DDBLT_KEYSRC && source->desc.flags & DDSD_CKSRCBLT) { how.source_key = true; how.source = source->desc.src_blt; }
    if (flags & DDBLT_KEYDESTOVERRIDE) { how.dest_key = true; how.dest = { fx->dest_key.low, fx->dest_key.low }; }
    else if (flags & DDBLT_KEYDEST && desc.flags & DDSD_CKDESTBLT) { how.dest_key = true; how.dest = desc.dest_blt; }
    if (flags & DDBLT_DDFX) {
        if (fx->fx & 0x50) return DDERR_UNSUPPORTED;                    // a quarter of a turn
        how.mirror_x = fx->fx & 2;
        how.mirror_y = fx->fx & 4;
        if (fx->fx & 0x20) { how.mirror_x = !how.mirror_x; how.mirror_y = !how.mirror_y; }
    }
    if (primary() && !empty(seen) && (how.source_key || how.dest_key || rop != 0xCC)) draw->read_back(seen);
    if (source->primary()) source->draw->read_back(from);
    for (auto &r : parts) if (!copy_pixels(picture(), to, r, source->picture(), from, how)) return DDERR_UNSUPPORTED;
    if (!empty(seen)) changed(seen);
    return DD_OK;
}
HRESULT Surface::blt_fast(DWORD x, DWORD y, Surface *source, const RECT *from_, DWORD flags) {
    if (!source) return DDERR_INVALIDPARAMS;
    if (clipper) return DDERR_BLTFASTCANTCLIP;
    if ((locks && !reads) || (source->locks && !source->reads)) return DDERR_SURFACEBUSY;
    RECT from = from_ ? *from_ : source->all();
    if (empty(from) || from.left < 0 || from.top < 0 || from.right > LONG(source->desc.width) || from.bottom > LONG(source->desc.height)) return DDERR_INVALIDRECT;
    if (x > desc.width || y > desc.height || DWORD(from.right - from.left) > desc.width - x || DWORD(from.bottom - from.top) > desc.height - y) return DDERR_INVALIDRECT;
    RECT to = { LONG(x), LONG(y), LONG(x) + from.right - from.left, LONG(y) + from.bottom - from.top };
    How how;
    if (flags & 1 && source->desc.flags & DDSD_CKSRCBLT) { how.source_key = true; how.source = source->desc.src_blt; }
    if (flags & 2 && desc.flags & DDSD_CKDESTBLT) { how.dest_key = true; how.dest = desc.dest_blt; }
    if (primary() && (how.source_key || how.dest_key)) draw->read_back(to);
    if (source->primary()) source->draw->read_back(from);
    if (!copy_pixels(picture(), to, all(), source->picture(), from, how)) return DDERR_UNSUPPORTED;
    changed(to);
    return DD_OK;
}
// The surfaces keep their memory, and what is in it moves on.
HRESULT Surface::flip(Surface *target) {
    if (!is(DDSCAPS_FLIP) || is(DDSCAPS_BACKBUFFER)) return DDERR_NOTFLIPPABLE;
    std::vector<Surface *> chain = { this };
    for (Surface *at = this;;) {
        Surface *next = nullptr;
        for (auto *list : { &at->made, &at->added }) for (auto *s : *list) if (!next && s->is(DDSCAPS_FLIP) && std::find(chain.begin(), chain.end(), s) == chain.end()) next = s;
        if (!next) break;
        chain.push_back(at = next);
    }
    if (chain.size() < 2) return DDERR_NOTFLIPPABLE;
    for (auto *s : chain) if (s->locks) return DDERR_SURFACEBUSY;
    if (target) { if (std::find(chain.begin() + 1, chain.end(), target) == chain.end()) return DDERR_NOTFLIPPABLE; chain = { this, target }; }
    for (size_t i = 0; i + 1 < chain.size(); i++) {
        auto &a = *chain[i]->pixels, &b = *chain[i + 1]->pixels;
        size_t size = picture_bytes(desc.format, size_t(desc.pitch), desc.height);
        std::swap_ranges(a.at, a.at + size, b.at);
        chain[i + 1]->touched();
    }
    changed(all());
    return DD_OK;
}
HRESULT Surface::lock(const RECT *box, DDSURFACEDESC2 &out, DWORD flags) {
    if (box && (empty(*box) || box->left < 0 || box->top < 0 || box->right > LONG(desc.width) || box->bottom > LONG(desc.height))) return DDERR_INVALIDPARAMS;
    bool reading = flags & 0x10;                                        // DDLOCK_READONLY
    if (!locks && primary() && !(flags & 0x20)) draw->read_back(all());
    reads = locks ? reads && reading : reading;
    locks++;
    out = desc;
    out.flags |= DDSD_LPSURFACE;
    auto p = picture();
    size_t rows = is_blocks(desc.format) ? 4 : 1;
    out.surface = p.at;
    if (box) out.surface = p.at + size_t(box->top) / rows * p.pitch + (is_blocks(desc.format) ? size_t(box->left / 4) * pixel_bits(desc.format) * 2 : size_t(box->left) * pixel_bits(desc.format) / 8);
    return DD_OK;
}
HRESULT Surface::unlock() {
    if (!locks) return DDERR_NOTLOCKED;
    if (!--locks && !reads) changed(all());
    return DD_OK;
}
HRESULT Surface::get_dc(uint64_t &dc) {
    if (lent) return DDERR_DCALREADYCREATED;
    if (locks) return DDERR_SURFACEBUSY;
    DWORD bits = pixel_bits(desc.format);
    if (desc.format.flags & (DDPF_FOURCC | DDPF_ZBUFFER) || !(bits == 8 || bits == 16 || bits == 24 || bits == 32)) return DDERR_CANTCREATEDC;
    if (primary()) draw->read_back(all());
    if (!dib.make(LONG(desc.width), LONG(desc.height), desc.format)) return DDERR_CANTCREATEDC;
    if (bits == 8) dib.colors(colors());
    size_t row = size_t(desc.width) * bits / 8;
    for (DWORD y = 0; y < desc.height; y++) memcpy(dib.at + y * dib.pitch, pixels->at + y * size_t(desc.pitch), row);
    lent = true;
    dc = dib.dc;
    return DD_OK;
}
HRESULT Surface::release_dc(uint64_t dc) {
    if (!lent || dc != dib.dc) return DDERR_NODC;
    gdi("GdiFlush", "i");
    size_t row = size_t(desc.width) * pixel_bits(desc.format) / 8;
    for (DWORD y = 0; y < desc.height; y++) memcpy(pixels->at + y * size_t(desc.pitch), dib.at + y * dib.pitch, row);
    lent = false;
    changed(all());
    return DD_OK;
}
HRESULT Surface::attach(Surface *other) {
    if (!other || other == this) return DDERR_CANNOTATTACHSURFACE;
    for (auto *list : { &made, &added }) if (std::find(list->begin(), list->end(), other) != list->end()) return DDERR_SURFACEALREADYATTACHED;
    if (other->is(DDSCAPS_ZBUFFER)) for (auto *s : added) if (s->is(DDSCAPS_ZBUFFER)) return DDERR_SURFACEALREADYATTACHED;
    if (!other->is(DDSCAPS_ZBUFFER) && !other->is(DDSCAPS_TEXTURE)) {
        // Older programs make a chain to flip so.
        if (desc.width != other->desc.width || desc.height != other->desc.height || !same_format(desc.format, other->desc.format)) return DDERR_CANNOTATTACHSURFACE;
        desc.caps.caps |= DDSCAPS_FLIP | (is(DDSCAPS_BACKBUFFER) ? 0 : DDSCAPS_FRONTBUFFER);
        other->desc.caps.caps |= DDSCAPS_FLIP | (is(DDSCAPS_BACKBUFFER) ? 0 : DDSCAPS_BACKBUFFER);
    }
    added.push_back(other);
    other->hold();
    return DD_OK;
}
HRESULT Surface::detach(Surface *other) {
    if (other && std::find(made.begin(), made.end(), other) != made.end()) return DDERR_CANNOTDETACHSURFACE;
    if (other && std::find(added.begin(), added.end(), other) == added.end()) return DDERR_SURFACENOTATTACHED;
    auto list = other ? std::vector<Surface *>{ other } : added;
    for (auto *s : list) {
        added.erase(std::find(added.begin(), added.end(), s));
        if (!s->is(DDSCAPS_ZBUFFER) && !s->is(DDSCAPS_TEXTURE)) {
            s->desc.caps.caps &= ~(DDSCAPS_FLIP | DDSCAPS_BACKBUFFER);
            if (made.empty() && added.empty()) desc.caps.caps &= ~(DDSCAPS_FLIP | DDSCAPS_FRONTBUFFER);
        }
        s->let_go();
    }
    return DD_OK;
}
HRESULT Surface::set_desc(const DDSURFACEDESC2 &d) {
    if (!(d.flags & DDSD_LPSURFACE) || !d.surface || d.flags & (DDSD_CAPS | DDSD_BACKBUFFERCOUNT) || !is(DDSCAPS_SYSTEMMEMORY)) return DDERR_INVALIDPARAMS;
    if (locks || lent) return DDERR_SURFACEBUSY;
    if (d.flags & DDSD_PIXELFORMAT && !pixel_bits(d.format)) return DDERR_INVALIDPIXELFORMAT;
    if (d.flags & DDSD_WIDTH) desc.width = d.width;
    if (d.flags & DDSD_HEIGHT) desc.height = d.height;
    if (d.flags & DDSD_PIXELFORMAT) desc.format = d.format;
    if (d.flags & DDSD_PITCH) desc.pitch = d.pitch;
    pixels = std::make_shared<Pixels>(d.surface);
    dib.drop();
    touched();
    return DD_OK;
}

// The faces.
template <class I> HRESULT FaceBase<I>::QueryInterface(const GUID &iid, mbi::any out) {
    if (!out) return DDERR_INVALIDPARAMS;
    *out = nullptr;
    Hold h(big);
    auto give = [&](auto *f) { f->AddRef(); *out = f; return DD_OK; };
    if (iid == mbi::iid<IDirectDrawSurface> || iid == mbi::iid<IUnknown>) return give(&s->one);
    if (iid == mbi::iid<IDirectDrawSurface2>) return give(&s->two);
    if (iid == mbi::iid<IDirectDrawSurface3>) return give(&s->three);
    if (iid == mbi::iid<IDirectDrawSurface4>) return give(&s->four);
    if (iid == mbi::iid<IDirectDrawSurface7>) return give(&s->seven);
    if (iid == mbi::iid<IDirectDrawGammaControl> && s->is(DDSCAPS_PRIMARYSURFACE)) return give(&s->gamma);
    return E_NOINTERFACE;
}
template <class I> ULONG FaceBase<I>::AddRef() { Hold h(big); s->hold(); return ++references; }
template <class I> ULONG FaceBase<I>::Release() {
    Hold h(big);
    if (!references) return 0;                                          // a back buffer that was let go of too often
    ULONG left = --references;
    s->let_go();
    return left;
}
template <class I> HRESULT Face1<I>::AddAttachedSurface(I *other) { Hold h(big); return this->s->attach(surface_of(other)); }
template <class I> HRESULT Face1<I>::DeleteAttachedSurface(DWORD flags, I *other) {
    if (flags) return DDERR_INVALIDPARAMS;
    Hold h(big);
    Surface *o = surface_of(other);
    return other && !o ? DDERR_INVALIDOBJECT : this->s->detach(o);
}
template <class I> HRESULT Face1<I>::Blt(const RECT *to, I *source, const RECT *from, DWORD flags, const DDBLTFX *fx) {
    Hold h(big);
    Surface *o = surface_of(source);
    return source && !o ? DDERR_INVALIDOBJECT : this->s->blt(to, o, from, flags, fx);
}
template <class I> HRESULT Face1<I>::BltFast(DWORD x, DWORD y, I *source, const RECT *from, DWORD flags) { Hold h(big); return this->s->blt_fast(x, y, surface_of(source), from, flags); }
template <class I> HRESULT Face1<I>::EnumAttachedSurfaces(void *context, HRESULT (*each)(I *, const D *, void *)) {
    if (!each) return DDERR_INVALIDPARAMS;
    std::vector<std::pair<I *, D>> list;
    {
        Hold h(big);
        for (auto *l : { &this->s->made, &this->s->added }) for (auto *a : *l) { list.emplace_back(a->template face<I>(), D{}); older(a->desc, &list.back().second); list.back().first->AddRef(); }
    }
    bool on = true;
    for (auto &[f, d] : list) if (on) on = each(f, &d, context) != 0; else f->Release();
    return DD_OK;
}
template <class I> HRESULT Face1<I>::Flip(I *target, DWORD flags) {
    Draw *d = this->s->draw;
    if (this->s->primary() && !(flags & 8)) {                           // DDFLIP_NOVSYNC
        d->wait_shown(std::max<DWORD>(1, flags >> 24 & 7));             // DDFLIP_INTERVAL2 to 4: as many refreshes for each
    }
    Hold h(big);
    Surface *o = surface_of(target);
    return target && !o ? DDERR_INVALIDOBJECT : this->s->flip(o);
}
template <class I> HRESULT Face1<I>::GetAttachedSurface(const C *caps, I **out) {
    if (!caps || !out) return DDERR_INVALIDPARAMS;
    *out = nullptr;
    Hold h(big);
    DDSCAPS2 want = newer(caps);
    for (auto *l : { &this->s->made, &this->s->added }) for (auto *a : *l) {
        auto &has = a->desc.caps;
        if ((has.caps & want.caps) != want.caps || (has.caps2 & want.caps2) != want.caps2) continue;
        *out = a->template face<I>();
        (*out)->AddRef();
        return DD_OK;
    }
    return DDERR_NOTFOUND;
}
template <class I> HRESULT Face1<I>::GetCaps(C *caps) { if (!caps) return DDERR_INVALIDPARAMS; Hold h(big); older(this->s->desc.caps, caps); return DD_OK; }
template <class I> HRESULT Face1<I>::GetClipper(IDirectDrawClipper **out) {
    if (!out) return DDERR_INVALIDPARAMS;
    Hold h(big);
    *out = Ref<Clipper>(this->s->clipper).give();
    return *out ? DD_OK : DDERR_NOCLIPPERATTACHED;
}
template <class I> HRESULT Face1<I>::GetPalette(IDirectDrawPalette **out) {
    if (!out) return DDERR_INVALIDPARAMS;
    Hold h(big);
    *out = Ref<Palette>(this->s->palette).give();
    return *out ? DD_OK : DDERR_NOPALETTEATTACHED;
}
template <class I> HRESULT Face1<I>::SetClipper(IDirectDrawClipper *c) {
    Hold h(big);
    Clipper *o = c ? ours(c) : nullptr;
    if (c && !o) return DDERR_INVALIDOBJECT;
    if (!c && !this->s->clipper) return DDERR_NOCLIPPERATTACHED;
    this->s->clipper = Ref<Clipper>::share(o);
    return DD_OK;
}
template <class I> HRESULT Face1<I>::SetPalette(IDirectDrawPalette *p) {
    Hold h(big);
    Palette *o = p ? ours(p) : nullptr;
    if (p && !o) return DDERR_INVALIDOBJECT;
    if (!p && !this->s->palette) return DDERR_NOPALETTEATTACHED;
    if (!(this->s->desc.format.flags & (DDPF_INDEXED1 | DDPF_INDEXED2 | DDPF_INDEXED4 | DDPF_INDEXED8))) return DDERR_NOTPALETTIZED;
    this->s->palette = Ref<Palette>::share(o);
    if (o && this->s->primary()) o->caps |= 0x10;                       // DDPCAPS_PRIMARYSURFACE
    this->s->changed(this->s->all());
    return DD_OK;
}
constexpr DWORD KEY_DEST = 2, KEY_DEST_OVERLAY = 4, KEY_SOURCE = 8, KEY_SOURCE_OVERLAY = 0x10;
template <class I> HRESULT Face1<I>::GetColorKey(DWORD flags, DDCOLORKEY *key) {
    if (!key) return DDERR_INVALIDPARAMS;
    Hold h(big);
    auto &d = this->s->desc;
    auto give = [&](DWORD bit, const DDCOLORKEY &k) { if (!(d.flags & bit)) return DDERR_NOCOLORKEY; *key = k; return DD_OK; };
    switch (flags & ~1u) {
    case KEY_DEST: return give(DDSD_CKDESTBLT, d.dest_blt);
    case KEY_DEST_OVERLAY: return give(DDSD_CKDESTOVERLAY, d.dest_overlay);
    case KEY_SOURCE: return give(DDSD_CKSRCBLT, d.src_blt);
    case KEY_SOURCE_OVERLAY: return give(DDSD_CKSRCOVERLAY, d.src_overlay);
    }
    return DDERR_INVALIDPARAMS;
}
template <class I> HRESULT Face1<I>::SetColorKey(DWORD flags, const DDCOLORKEY *key) {
    Hold h(big);
    auto &d = this->s->desc;
    // Without DDCKEY_COLORSPACE it is one color, whatever the second says.
    auto take = [&](DWORD bit, DDCOLORKEY &k) { d.flags = key ? d.flags | bit : d.flags & ~bit; if (key) k = { key->low, flags & 1 ? key->high : key->low }; this->s->touched(); return DD_OK; };
    switch (flags & ~1u) {
    case KEY_DEST: return take(DDSD_CKDESTBLT, d.dest_blt);
    case KEY_DEST_OVERLAY: return take(DDSD_CKDESTOVERLAY, d.dest_overlay);
    case KEY_SOURCE: return take(DDSD_CKSRCBLT, d.src_blt);
    case KEY_SOURCE_OVERLAY: return take(DDSD_CKSRCOVERLAY, d.src_overlay);
    }
    return DDERR_INVALIDPARAMS;
}
template <class I> HRESULT Face1<I>::GetDC(mbi::out<HANDLE> dc) {
    if (!dc) return DDERR_INVALIDPARAMS;
    Hold h(big);
    uint64_t v = 0;
    HRESULT r = this->s->get_dc(v);
    if (r >= 0) *dc = v;
    return r;
}
template <class I> HRESULT Face1<I>::ReleaseDC(HANDLE dc) { Hold h(big); return this->s->release_dc(dc); }
template <class I> HRESULT Face1<I>::GetPixelFormat(DDPIXELFORMAT *format) { if (!format) return DDERR_INVALIDPARAMS; Hold h(big); *format = this->s->desc.format; return DD_OK; }
template <class I> HRESULT Face1<I>::GetSurfaceDesc(mbi::io<D> desc) { if (!desc) return DDERR_INVALIDPARAMS; Hold h(big); older(this->s->desc, static_cast<D *>(desc)); return DD_OK; }
template <class I> HRESULT Face1<I>::Lock(const RECT *box, mbi::io<D> desc, DWORD flags, HANDLE event) {
    if (!desc || event) return DDERR_INVALIDPARAMS;
    Hold h(big);
    DDSURFACEDESC2 d;
    HRESULT r = this->s->lock(box, d, flags);
    if (r >= 0) older(d, static_cast<D *>(desc));
    return r;
}
template <class I> HRESULT Face1<I>::Unlock(U) { Hold h(big); return this->s->unlock(); }
template <class I> HRESULT Face2<I>::GetDDInterface(IUnknown **out) {
    if (!out) return DDERR_INVALIDPARAMS;
    using P = typename Of<I>::Parent;
    Hold h(big);
    P *p = this->s->draw->template face<P>();
    p->AddRef();
    // The program uses it as that interface, which the function's types don't say.
    if (host->narrow) host->object_for_program(p, &mbi::interface<P>); else host->expose_object(p, &mbi::interface<P>);
    *out = p;
    return DD_OK;
}
template <class I> HRESULT Face3<I>::SetSurfaceDesc(const typename Of<I>::D *desc, DWORD flags) { if (!desc || flags) return DDERR_INVALIDPARAMS; Hold h(big); return this->s->set_desc(newer(desc)); }
template <class I> HRESULT Face4<I>::SetPrivateData(const GUID &tag, void *data, DWORD size, DWORD flags) {
    if (!data || flags & ~3u) return DDERR_INVALIDPARAMS;
    Hold h(big);
    FreePrivateData(tag);
    Private p = { tag, (flags & 1) != 0, (flags & 2) != 0, {}, 0 };
    if (p.object) {
        p.pointer = reinterpret_cast<uint64_t>(data);
        if (auto *u = static_cast<IUnknown *>(host->object_from_program(p.pointer, &mbi::interface<IUnknown>))) u->AddRef();
    } else p.bytes.assign(static_cast<uint8_t *>(data), static_cast<uint8_t *>(data) + size);
    if (p.fleeting) p.pointer = p.object ? p.pointer : this->s->unique;
    this->s->privates.push_back(std::move(p));
    return DD_OK;
}
template <class I> HRESULT Face4<I>::GetPrivateData(const GUID &tag, void *data, DWORD *size) {
    if (!size) return DDERR_INVALIDPARAMS;
    Hold h(big);
    for (auto &p : this->s->privates) if (p.tag == tag) {
        if (p.fleeting && !p.object && p.pointer != this->s->unique) return dd(691);    // DDERR_EXPIRED
        DWORD need = p.object ? (host->narrow ? 4 : 8) : DWORD(p.bytes.size());
        if (*size < need || !data) { bool asks = !data; *size = need; return asks ? DD_OK : DDERR_MOREDATA; }
        *size = need;
        if (need) memcpy(data, p.object ? reinterpret_cast<const uint8_t *>(&p.pointer) : p.bytes.data(), need);
        return DD_OK;
    }
    return DDERR_NOTFOUND;
}
template <class I> HRESULT Face4<I>::FreePrivateData(const GUID &tag) {
    Hold h(big);
    auto &list = this->s->privates;
    for (size_t i = 0; i < list.size(); i++) if (list[i].tag == tag) {
        if (list[i].object) if (auto *u = static_cast<IUnknown *>(host->object_from_program(list[i].pointer, &mbi::interface<IUnknown>))) u->Release();
        list.erase(list.begin() + long(i));
        return DD_OK;
    }
    return DDERR_NOTFOUND;
}
template <class I> HRESULT Face4<I>::GetUniquenessValue(DWORD *value) { if (!value) return DDERR_INVALIDPARAMS; Hold h(big); *value = this->s->unique; return DD_OK; }
template <class I> HRESULT Face4<I>::ChangeUniquenessValue() { Hold h(big); this->s->touched(); return DD_OK; }
HRESULT Face7::SetPriority(DWORD v) { Hold h(big); if (!(s->desc.caps.caps2 & (DDSCAPS2_TEXTUREMANAGE | DDSCAPS2_D3DTEXTUREMANAGE))) return DDERR_INVALIDOBJECT; s->priority = v; return DD_OK; }
HRESULT Face7::GetPriority(DWORD *v) { if (!v) return DDERR_INVALIDPARAMS; Hold h(big); if (!(s->desc.caps.caps2 & (DDSCAPS2_TEXTUREMANAGE | DDSCAPS2_D3DTEXTUREMANAGE))) return DDERR_INVALIDOBJECT; *v = s->priority; return DD_OK; }
HRESULT Face7::SetLOD(DWORD v) { Hold h(big); if (!(s->desc.caps.caps2 & (DDSCAPS2_TEXTUREMANAGE | DDSCAPS2_D3DTEXTUREMANAGE))) return DDERR_INVALIDOBJECT; s->lod = v; return DD_OK; }
HRESULT Face7::GetLOD(DWORD *v) { if (!v) return DDERR_INVALIDPARAMS; Hold h(big); if (!(s->desc.caps.caps2 & (DDSCAPS2_TEXTUREMANAGE | DDSCAPS2_D3DTEXTUREMANAGE))) return DDERR_INVALIDOBJECT; *v = s->lod; return DD_OK; }
HRESULT FaceGamma::GetGammaRamp(DWORD, DDGAMMARAMP *ramp) {
    if (!ramp) return DDERR_INVALIDPARAMS;
    Hold h(big);
    if (s->draw->ramp) *ramp = *s->draw->ramp;
    else for (DWORD i = 0; i < 256; i++) ramp->red[i] = ramp->green[i] = ramp->blue[i] = WORD(i * 257);
    return DD_OK;
}
HRESULT FaceGamma::SetGammaRamp(DWORD, const DDGAMMARAMP *ramp) {
    Hold h(big);
    s->draw->ramp = ramp ? std::make_unique<DDGAMMARAMP>(*ramp) : nullptr;
    s->changed(s->all());
    return DD_OK;
}
template struct Face1<IDirectDrawSurface>;
template struct Face2<IDirectDrawSurface2>;
template struct Face3<IDirectDrawSurface3>;
template struct Face4<IDirectDrawSurface4>;
template struct Face4<IDirectDrawSurface7>;
