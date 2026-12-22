// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// What GDI+ shares with GDI, by the functions that the program would call: DCs, bitmaps and icons.
#include "bytes.hpp"
#include <unordered_map>

mbi_addr found_function(const char *module, const char *name) {
    static std::mutex lock;
    static std::map<std::string, mbi_addr> known;
    {
        std::lock_guard g(lock);
        auto i = known.find(name);
        if (i != known.end()) return i->second;
    }
    mbi_addr f = program_function(module, name);
    if (!f) say(MBI_LOG_WARNING, "%s has no %s", module, name);
    std::lock_guard g(lock);
    return known[name] = f;
}
#define GDI(name, types, ...) program("gdi32.dll", #name, types, __VA_ARGS__)

namespace {
// A DC in its device's coordinates, for as long as this lives.
struct Neutral {
    uint64_t hdc;
    bool saved = false;
    explicit Neutral(uint64_t hdc) : hdc(hdc) {
        INT p[4] = { 0, 0, 4096, 4096 };
        GDI(LPtoDP, "ik{io:i32*=4}i", hdc, p, 2);
        if (!p[0] && !p[1] && p[2] == 4096 && p[3] == 4096) return;
        saved = true;
        GDI(SaveDC, "ik", hdc);
        GDI(SetMapMode, "iki", hdc, 1);
        GDI(SetWindowOrgEx, "ikiip", hdc, 0, 0, 0);
        GDI(SetViewportOrgEx, "ikiip", hdc, 0, 0, 0);
    }
    ~Neutral() { if (saved) GDI(RestoreDC, "iki", hdc, -1); }
};
uint64_t new_section(int w, int h, DWORD *&bits) {
    InfoHeader i{ 40, w, h, 1, 32, 0, 0, 0, 0, 0, 0 };
    void *at = nullptr;
    uint64_t b = GDI(CreateDIBSection, "kk{in:u8*=40}I{out:ptr}kI", 0, &i, 0, &at, 0, 0);
    bits = static_cast<DWORD *>(at);
    return b;
}
constexpr DWORD SRCCOPY = 0xCC0020;
// How much GetObject gives of a DIB section.
INT whole_section() { return host->narrow ? 84 : 104; }
bool section_of(uint64_t bitmap, Section &s) { s = {}; return GDI(GetObjectW, "iki{out:Section}", bitmap, whole_section(), &s) == uint64_t(whole_section()) && s.bits; }
INT format_of(const Section &s) {
    switch (s.info.depth) {
        case 32: return !s.masks[0] || s.masks[0] == 0xFF0000 ? INT(Format32) : 0;
        case 24: return Format24;
        case 16: return s.masks[0] == 0xF800 ? Format565 : Format555;
        case 8: return Format8;
        case 4: return Format4;
        case 1: return Format1;
        default: return 0;
    }
}
}

DeviceDC::~DeviceDC() {
    if (region) GDI(DeleteObject, "ik", region);
    if (memory) { GDI(SelectObject, "kkk", memory, before); GDI(DeleteDC, "ik", memory); }
    if (bitmap) GDI(DeleteObject, "ik", bitmap);
    if (window != ~0ull) program("user32.dll", "ReleaseDC", "ikk", window, hdc);
}
Box DeviceDC::visible() {
    Neutral n(hdc);
    Box b;
    GDI(GetClipBox, "ik{out:i32*=4}", hdc, &b);
    return b;
}
void DeviceDC::draw(const Box &area, bool reads, const std::function<void(Target &)> &f) {
    Neutral n(hdc);
    Target t;
    t.box = area;
    Section s;
    uint64_t selected = GDI(GetCurrentObject, "kkI", hdc, 7);
    if (selected && section_of(selected, s) && s.info.depth >= 16 && format_of(s)) {
        t.box = { 0, 0, s.width, std::abs(s.height) };
        bool down = s.info.height < 0;
        t.format = s.info.depth == 32 ? INT(FormatPARGB) : format_of(s);
        t.bits = reinterpret_cast<BYTE *>(s.bits) + (down ? 0 : int64_t(s.stride) * (t.box.b - 1));
        t.stride = down ? s.stride : -s.stride;
        if (!region) region = GDI(CreateRectRgn, "kiiii", 0, 0, 0, 0);
        if (INT(GDI(GetClipRgn, "ikk", hdc, region)) == 1) {
            uint32_t size = uint32_t(GDI(GetRegionData, "IkIp", region, 0, 0));
            Reachable b(size);
            if (b.size() >= 32) {
                GDI(GetRegionData, "IkIp", region, size, b.data());
                auto *u = reinterpret_cast<const uint32_t *>(b.data());
                for (uint32_t i = 0; i < u[2] && 48 + 16 * i <= size; i++) { Box r; memcpy(&r, b.data() + 32 + 16 * i, 16); t.clip = combine(t.clip, Scans::of(r), CombineUnion); }
                t.clipped = true;
            }
        }
        GDI(GdiFlush, "i", 0);
        f(t);
        return;
    }
    if (!memory) memory = GDI(CreateCompatibleDC, "kk", 0);
    if (!memory) return;
    if (area.w() > w || area.h() > h) {
        int nw = (std::max(w, area.w()) + 63) & ~63, nh = (std::max(h, area.h()) + 63) & ~63;
        DWORD *at;
        uint64_t made = new_section(nw, -nh, at);
        if (!made) return;
        uint64_t old = GDI(SelectObject, "kkk", memory, made);
        if (bitmap) GDI(DeleteObject, "ik", bitmap); else before = old;
        bitmap = made; bits = at; w = nw; h = nh;
    }
    if (reads) GDI(BitBlt, "ikiiiikiiI", memory, 0, 0, area.w(), area.h(), hdc, area.l, area.t, SRCCOPY);
    t.bits = reinterpret_cast<BYTE *>(bits);
    t.stride = 4 * w;
    f(t);
    GDI(BitBlt, "ikiiiikiiI", hdc, area.l, area.t, area.w(), area.h(), memory, 0, 0, SRCCOPY);
}
void with_target(Graphics &g, const Box &area, bool reads, const std::function<void(Target &)> &f) {
    if (g.dc) { g.dc->draw(area, reads, f); return; }
    if (!g.bitmap) return;
    std::lock_guard l(g.bitmap->lock);
    Target t;
    t.box = { 0, 0, g.bitmap->w, g.bitmap->h };
    t.format = g.bitmap->format;
    t.bits = g.bitmap->bits;
    t.stride = g.bitmap->stride;
    t.palette = &g.bitmap->palette;
    f(t);
}

std::unique_ptr<Graphics> graphics_of_dc(uint64_t hdc) {
    if (!GDI(GetObjectType, "Ik", hdc)) return nullptr;
    auto g = std::make_unique<Graphics>();
    g->dc = std::make_unique<DeviceDC>();
    g->dc->hdc = hdc;
    g->dc->window = ~0ull;
    INT x = INT(GDI(GetDeviceCaps, "iki", hdc, 88)), y = INT(GDI(GetDeviceCaps, "iki", hdc, 90)), p[2] = { 0, 0 };
    if (x > 0) g->dpi_x = x;
    if (y > 0) g->dpi_y = y;
    GDI(LPtoDP, "ik{io:i32*=2}i", hdc, p, 1);
    g->s.base = moved(p[0], p[1]);
    return g;
}
std::unique_ptr<Graphics> graphics_of_window(HWND w) {
    uint64_t hdc = program("user32.dll", "GetDC", "kk", w);
    if (!hdc) return nullptr;
    auto g = graphics_of_dc(hdc);
    if (g) g->dc->window = w;
    return g;
}

// A bitmap's DC: its pixels in a DIB section, which are looked at again when the program gives the DC back.
struct Lent { std::unique_ptr<DeviceDC> dc; std::vector<DWORD> was; };
static std::mutex lent_lock;
static std::map<uint64_t, Lent> lent;
uint64_t get_dc(Graphics &g) {
    if (g.dc) { g.given = g.dc->hdc; g.busy = true; return g.given; }
    int w = g.size.w(), h = g.size.h();
    if (g.recorder) { w = std::clamp(w, 1, 4096); h = std::clamp(h, 1, 4096); }
    auto dc = std::make_unique<DeviceDC>();
    dc->window = ~0ull;
    dc->memory = GDI(CreateCompatibleDC, "kk", 0);
    dc->bitmap = new_section(w, -h, dc->bits);
    if (!dc->memory || !dc->bitmap) return 0;
    dc->before = GDI(SelectObject, "kkk", dc->memory, dc->bitmap);
    dc->w = w; dc->h = h;
    Lent l;
    l.was.resize(size_t(w) * size_t(h));
    if (g.bitmap) for (int y = 0; y < h; y++) { g.bitmap->load(y, 0, w, l.was.data() + size_t(y) * size_t(w)); for (int x = 0; x < w; x++) { auto &c = l.was[size_t(y) * size_t(w) + size_t(x)]; c = premultiplied(c); } }
    else std::fill(l.was.begin(), l.was.end(), 0x00FFFFFF);
    memcpy(dc->bits, l.was.data(), l.was.size() * 4);
    g.given = dc->memory;
    g.busy = true;
    l.dc = std::move(dc);
    std::lock_guard k(lent_lock);
    uint64_t hdc = g.given;
    lent[hdc] = std::move(l);
    return hdc;
}
void release_dc(Graphics &g) {
    uint64_t hdc = std::exchange(g.given, 0);
    g.busy = false;
    if (g.dc) return;
    Lent l;
    {
        std::lock_guard k(lent_lock);
        auto i = lent.find(hdc);
        if (i == lent.end()) return;
        l = std::move(i->second);
        lent.erase(i);
    }
    int w = l.dc->w, h = l.dc->h;
    Box box{ w, h, 0, 0 };
    Pixels changed;
    if (g.recorder) { changed.w = w; changed.h = h; changed.at.resize(l.was.size()); }
    std::vector<ARGB> row(static_cast<size_t>(w));
    for (int y = 0; y < h; y++) {
        const DWORD *now = l.dc->bits + size_t(y) * size_t(w), *was = l.was.data() + size_t(y) * size_t(w);
        for (int x = 0; x < w;) {
            if (now[x] == was[x]) { x++; continue; }
            int e = x;
            // GDI knows of no alpha: what it drew is opaque.
            for (; e < w && now[e] != was[e]; e++) { ARGB c = now[e]; row[size_t(e - x)] = c >> 24 ? plain(c) : c | 0xFF000000; }
            if (g.bitmap) g.bitmap->store(y, x, e - x, row.data());
            else { std::copy_n(row.begin(), e - x, changed.row(y) + x); box = { std::min(box.l, x), std::min(box.t, y), std::max(box.r, e), y + 1 }; }
            x = e;
        }
    }
    if (!g.recorder || box.empty()) return;
    // A recording keeps what GDI drew as a picture.
    Bitmap b(box.w(), box.h(), FormatARGB, false);
    for (int y = 0; y < b.h; y++) b.store(y, 0, b.w, changed.row(box.t + y) + box.l);
    State keep = g.s;
    g.s.world = {}; g.s.page = {}; g.s.unit = UnitPixel; g.s.scale = 1; g.s.interpolation = 5;
    PointF to[3] = { { REAL(box.l), REAL(box.t) }, { REAL(box.r), REAL(box.t) }, { REAL(box.l), REAL(box.b) } };
    draw_image(g, b, to, { 0, 0, REAL(b.w), REAL(b.h) }, UnitPixel, nullptr, nullptr, nullptr, nullptr);
    g.s = keep;
}

uint64_t bitmap_to_gdi(const Bitmap &b, std::optional<ARGB> background, DWORD **bits) {
    DWORD *at;
    uint64_t made = new_section(b.w, b.h, at);
    if (!made) return 0;
    if (bits) *bits = at;
    std::vector<ARGB> row(static_cast<size_t>(b.w));
    ARGB back = background ? premultiplied(*background) : 0;
    for (int y = 0; y < b.h; y++) {
        b.load(y, 0, b.w, row.data());
        DWORD *to = at + size_t(b.h - 1 - y) * size_t(b.w);
        for (int x = 0; x < b.w; x++) {
            ARGB c = row[size_t(x)];
            if (background) {
                c = premultiplied(c);
                uint32_t rest = 255 - (c >> 24);
                if (rest && back) { ARGB o = 0; for (int k = 0; k < 32; k += 8) o |= std::min(255u, (c >> k & 255) + over255((back >> k & 255) * rest)) << k; c = o; }
            }
            to[x] = c;
        }
    }
    return made;
}
uint64_t bitmap_to_icon(const Bitmap &b) {
    uint64_t color = bitmap_to_gdi(b, std::nullopt);
    // The mask is black where the icon is.
    int stride = (b.w + 15) / 16 * 2;
    std::vector<ARGB> row(static_cast<size_t>(b.w));
    Bytes bits(size_t(stride) * size_t(b.h));
    for (int y = 0; y < b.h; y++) { b.load(y, 0, b.w, row.data()); for (int x = 0; x < b.w; x++) if (!(row[size_t(x)] >> 24)) bits[size_t(y * stride + x / 8)] |= uint8_t(0x80 >> (x & 7)); }
    uint64_t mask = GDI(CreateBitmap, "kiiIIp", b.w, b.h, 1, 1, Shown(bits.data(), bits.size()).at);
    IconInfo info{ 1, DWORD(b.w / 2), DWORD(b.h / 2), mask, color };
    uint64_t icon = color && mask ? program("user32.dll", "CreateIconIndirect", "k{in:IconInfo}", &info) : 0;
    GDI(DeleteObject, "ik", color);
    GDI(DeleteObject, "ik", mask);
    return icon;
}
static bool dib_bits(uint64_t bitmap, int w, int h, std::vector<DWORD> &out) {
    InfoHeader i{ 40, w, -h, 1, 32, 0, 0, 0, 0, 0, 0 };
    out.resize(size_t(w) * size_t(h));
    Reachable got;
    if (host->narrow && !got.resize(out.size() * 4)) return false;
    void *to = host->narrow ? static_cast<void *>(got.data()) : out.data();
    uint64_t dc = GDI(CreateCompatibleDC, "kk", 0);
    INT n = INT(GDI(GetDIBits, "ikkIIp{io:u8*=40}I", dc, bitmap, 0, h, to, &i, 0));
    if (host->narrow) memcpy(out.data(), to, out.size() * 4);
    GDI(DeleteDC, "ik", dc);
    return n != 0;
}
Bitmap *bitmap_from_gdi(uint64_t bitmap, uint64_t palette, bool alpha) {
    Section s{};
    INT n = INT(GDI(GetObjectW, "iki{out:Section}", bitmap, whole_section(), &s));
    int w = s.width, h = std::abs(s.height);
    if (n < 24 || w <= 0 || h <= 0) return nullptr;
    INT format = n == whole_section() && s.bits ? format_of(s) : s.depth == 1 ? INT(Format1) : INT(Format32);
    if (alpha) format = FormatARGB;
    if (!format) format = Format32;
    auto b = std::make_unique<Bitmap>(w, h, format);
    if (n == whole_section() && s.bits && !alpha && bits_of(format) == s.info.depth) {
        if (format & FormatIndexed) {
            ARGB colors[256] = {};
            uint64_t dc = GDI(CreateCompatibleDC, "kk", 0), old = GDI(SelectObject, "kkk", dc, bitmap);
            UINT count = UINT(GDI(GetDIBColorTable, "IkII{out:u32*2}", dc, 0, 1u << bits_of(format), colors));
            GDI(SelectObject, "kkk", dc, old);
            GDI(DeleteDC, "ik", dc);
            if (count) { b->palette.assign(colors, colors + std::min(count, 256u)); for (auto &c : b->palette) c |= 0xFF000000; }
        }
        for (int y = 0; y < h; y++) memcpy(b->row(y), reinterpret_cast<BYTE *>(s.bits) + int64_t(s.stride) * (s.info.height < 0 ? y : h - 1 - y), size_t(std::min(s.stride, b->stride)));
        return b.release();
    }
    std::vector<DWORD> bits;
    if (!dib_bits(bitmap, w, h, bits)) return nullptr;
    if (palette && format & FormatIndexed) {
        DWORD entries[256];
        UINT count = UINT(GDI(GetPaletteEntries, "IkII{out:u32*2}", palette, 0, 1u << bits_of(format), entries));
        for (UINT i = 0; i < count && i < b->palette.size(); i++) b->palette[i] = 0xFF000000 | (entries[i] & 255) << 16 | (entries[i] & 0xFF00) | (entries[i] >> 16 & 255);
    }
    for (int y = 0; y < h; y++) b->store(y, 0, w, bits.data() + size_t(y) * size_t(w));
    return b.release();
}

// A DIB: BITMAPINFO's header, masks and colours, then its rows.
Bitmap *bitmap_from_dib(const BYTE *at, const BYTE *bits, size_t room) {
    auto u32 = [&](size_t i) { uint32_t v; memcpy(&v, at + i, 4); return v; };
    auto u16 = [&](size_t i) { uint16_t v; memcpy(&v, at + i, 2); return v; };
    if (room < 12) return nullptr;
    uint32_t size = u32(0);
    if (size > room || (size != 12 && size < 40)) return nullptr;
    bool core = size == 12;
    int w = core ? u16(4) : INT(u32(4)), h = core ? int16_t(u16(6)) : INT(u32(8)), depth = core ? u16(10) : u16(14);
    uint32_t compression = core ? 0 : u32(16), used = core ? 0 : u32(32);
    bool down = h < 0;
    h = std::abs(h);
    if (w <= 0 || h <= 0 || w > 65536 || h > 65536) return nullptr;
    size_t place = size;
    uint32_t mask[4] = {};
    if (compression == 3 || compression == 6) {
        size_t from = size >= 52 ? 40 : size;
        if (from + 12 > room) return nullptr;
        for (size_t i = 0; i < 3; i++) mask[i] = u32(from + 4 * i);
        if (size >= 56) mask[3] = u32(52);
        if (size < 52) place += compression == 6 ? 16 : 12;
    } else if (compression > 2) return nullptr;
    uint32_t count = depth <= 8 ? (used && used <= 256 ? used : 1u << depth) : used;
    std::vector<ARGB> colors;
    size_t each = core ? 3 : 4;
    if (place + size_t(count) * each > room) return nullptr;
    if (depth <= 8) for (uint32_t i = 0; i < count; i++) { const BYTE *c = at + place + i * each; colors.push_back(0xFF000000 | uint32_t(c[2]) << 16 | uint32_t(c[1]) << 8 | c[0]); }
    place += size_t(count) * each;
    size_t left = SIZE_MAX;
    if (!bits) { bits = at + place; left = room > place ? room - place : 0; }
    INT format = depth == 1 ? INT(Format1) : depth == 4 ? INT(Format4) : depth == 8 ? INT(Format8) : depth == 16 ? (mask[1] == 0x7E0 ? INT(Format565) : INT(Format555)) : depth == 24 ? INT(Format24) : depth == 32 ? (mask[3] ? INT(FormatARGB) : INT(Format32)) : 0;
    if (!format) return nullptr;
    auto b = std::make_unique<Bitmap>(w, h, format);
    if (!colors.empty()) { b->palette = colors; b->palette_flags = 0; }
    if (!core && INT(u32(24)) > 0 && INT(u32(28)) > 0) { b->dpi_x = INT(u32(24)) * 0.0254; b->dpi_y = INT(u32(28)) * 0.0254; b->flags |= 0x1000; }
    if (compression == 1 || compression == 2) {
        // Runs of pixels, from the bottom up.
        const BYTE *p = bits, *end = left == SIZE_MAX ? bits + (u32(20) ? u32(20) : 0x7FFFFFF) : bits + left;
        bool four = compression == 2;
        int x = 0, y = 0;
        auto set = [&](int v) { if (x < w && y < h) { BYTE *r = b->row(h - 1 - y); if (four) r[x >> 1] = BYTE(x & 1 ? (r[x >> 1] & 0xF0) | v : (r[x >> 1] & 15) | v << 4); else r[x] = BYTE(v); } x++; };
        while (p + 1 < end && y < h) {
            int n = p[0], v = p[1];
            p += 2;
            if (n) { for (int i = 0; i < n; i++) set(four ? (i & 1 ? v & 15 : v >> 4) : v); continue; }
            if (v == 0) { x = 0; y++; } else if (v == 1) break;
            else if (v == 2) { if (p + 1 >= end) break; x += p[0]; y += p[1]; p += 2; }
            else { int take = four ? (v + 1) / 2 : v; if (p + take > end) break; for (int i = 0; i < v; i++) set(four ? (i & 1 ? p[i / 2] & 15 : p[i / 2] >> 4) : p[i]); p += (take + 1) & ~1; }
        }
        return b.release();
    }
    size_t stride = size_t((int64_t(w) * depth + 31) / 32 * 4);
    bool own = depth == 32 && mask[0] && !(mask[0] == 0xFF0000 && mask[1] == 0xFF00 && mask[2] == 0xFF);
    for (int y = 0; y < h; y++) {
        if (left != SIZE_MAX && stride * size_t(y + 1) > left) break;
        BYTE *to = b->row(down ? y : h - 1 - y);
        memcpy(to, bits + stride * size_t(y), size_t(std::min<int64_t>(int64_t(stride), b->stride)));
        if (own) {
            auto *q = reinterpret_cast<uint32_t *>(to);
            for (int x = 0; x < w; x++) { uint32_t v = q[x], o = 0; for (int k = 0; k < 4; k++) { uint32_t m = mask[k], c = 255; if (m) { int shift = __builtin_ctz(m); uint32_t top = m >> shift; c = uint32_t(uint64_t(v & m) >> shift) * 255 / top; } o |= c << (k == 3 ? 24 : 16 - 8 * k); } q[x] = o; }
        }
    }
    return b.release();
}

static Status made(Bitmap *b, Bitmap **out, Status bad = InvalidParameter) { if (!b) return bad; *out = b; return Ok; }
GDIP(GdipCreateBitmapFromHBITMAP, HANDLE bitmap, HANDLE palette, mbi::out<Bitmap *> out) { NEED(bitmap && out); return made(bitmap_from_gdi(bitmap, palette), out); }
GDIP(GdipCreateBitmapFromGdiDib, const BYTE *info, const BYTE *bits, mbi::out<Bitmap *> out) { NEED(info && bits && out); return made(bitmap_from_dib(info, bits, 0x7FFFFFFF), out); }
GDIP(GdipCreateHBITMAPFromBitmap, Bitmap *b, mbi::out<HANDLE> out, ARGB back) { NEED(bitmap_of(b) && out); std::lock_guard g(b->lock); *out = bitmap_to_gdi(*b, back); return *out ? Ok : Win32Error; }
GDIP(GdipCreateHICONFromBitmap, Bitmap *b, mbi::out<HANDLE> out) { NEED(bitmap_of(b) && out); std::lock_guard g(b->lock); *out = bitmap_to_icon(*b); return *out ? Ok : Win32Error; }
GDIP(GdipCreateBitmapFromHICON, HANDLE icon, mbi::out<Bitmap *> out) {
    NEED(icon && out);
    IconInfo info{};
    if (!program("user32.dll", "GetIconInfo", "ik{out:IconInfo}", icon, &info)) return InvalidParameter;
    std::unique_ptr<Bitmap> b(info.color ? bitmap_from_gdi(info.color, 0, true) : nullptr);
    Section s{};
    GDI(GetObjectW, "iki{out:Section}", info.mask, host->narrow ? 24 : 32, &s);
    std::vector<DWORD> mask;
    bool masked = info.mask && s.width > 0 && dib_bits(info.mask, s.width, s.height, mask);
    if (!b && masked) {
        // An icon of two colours has both its halves in the mask.
        int h = s.height / 2;
        b = std::make_unique<Bitmap>(s.width, h, FormatARGB);
        for (int y = 0; y < h; y++) for (int x = 0; x < s.width; x++) reinterpret_cast<ARGB *>(b->row(y))[x] = (mask[size_t(y * s.width + x)] & 0xFFFFFF ? 0 : 0xFF000000) | (mask[size_t((y + h) * s.width + x)] & 0xFFFFFF);
    } else if (b && masked && s.width >= b->w && s.height >= b->h) {
        auto *p = reinterpret_cast<ARGB *>(b->bits);
        size_t n = size_t(b->w) * size_t(b->h);
        bool any = std::any_of(p, p + n, [](ARGB c) { return c >> 24; });
        if (!any) for (int y = 0; y < b->h; y++) for (int x = 0; x < b->w; x++) p[y * b->w + x] = mask[size_t(y * s.width + x)] & 0xFFFFFF ? 0 : p[y * b->w + x] | 0xFF000000;
    }
    if (info.color) GDI(DeleteObject, "ik", info.color);
    if (info.mask) GDI(DeleteObject, "ik", info.mask);
    return made(b.release(), out);
}
GDIP(GdipCreateBitmapFromResource, HANDLE module, const WCHAR *name, mbi::out<Bitmap *> out) {
    NEED(name && out);
    uint64_t found = program("kernel32.dll", "FindResourceW", "kkpZ", module, name, 2);
    if (!found) return Win32Error;
    uint64_t loaded = program("kernel32.dll", "LoadResource", "kkk", module, found);
    auto *at = reinterpret_cast<const BYTE *>(program("kernel32.dll", "LockResource", "pk", loaded));
    size_t size = size_t(program<uint32_t>("kernel32.dll", "SizeofResource", "Ikk", module, found));
    return at ? made(bitmap_from_dib(at, nullptr, size), out) : Win32Error;
}
GDIP(GdipCreateBitmapFromDirectDrawSurface, void *, mbi::out<Bitmap *> ) { return not_done("GdipCreateBitmapFromDirectDrawSurface"); }
static HANDLE halftone_palette() {
    // LOGPALETTE of the 256 colours that an 8-bit bitmap begins with.
    Writer w;
    auto p = default_palette(Format8);
    w.put(uint16_t(0x300)); w.put(uint16_t(p.size()));
    for (ARGB c : p) w.put(uint32_t((c >> 16 & 255) | (c & 0xFF00) | (c & 255) << 16));
    return GDI(CreatePalette, "kp", Shown(w.b.data(), w.b.size()).at);
}
static const Exported palette_row(mbi::row("GdipCreateHalftonePalette", &halftone_palette));
