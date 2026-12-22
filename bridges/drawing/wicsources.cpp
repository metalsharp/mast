// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// windowscodecs.dll's sources of pixels: bitmaps, and what turns one source into another; its streams; and its color
// contexts. From Microsoft's documentation of each interface.
#include "wic.hpp"
#include <algorithm>
#include <cerrno>
#include <cmath>
#include <fcntl.h>
#include <mutex>
#include <sys/stat.h>
#include <unistd.h>

namespace wic {

HRESULT checked(const WICRect *part, UINT width, UINT height, const Format &f, UINT stride, UINT size, const BYTE *to, WICRect &out) {
    out = part ? *part : WICRect{ 0, 0, static_cast<int32_t>(width), static_cast<int32_t>(height) };
    if (!to) return E_INVALIDARG;
    if (out.X < 0 || out.Y < 0 || out.Width <= 0 || out.Height <= 0 || static_cast<uint64_t>(out.X) + static_cast<uint64_t>(out.Width) > width || static_cast<uint64_t>(out.Y) + static_cast<uint64_t>(out.Height) > height) return E_INVALIDARG;
    size_t row = stride_of(f, static_cast<size_t>(out.Width));
    if (stride < row) return E_INVALIDARG;
    if (static_cast<uint64_t>(stride) * static_cast<uint64_t>(out.Height - 1) + row > size) return WINCODEC_ERR_INSUFFICIENTBUFFER;
    return S_OK;
}

// Pixels of any number of bits from one row to another.
static void copy_row(const uint8_t *in, size_t from, uint8_t *out, size_t count, size_t bits) {
    if (bits * from % 8 == 0) {
        size_t whole = count * bits / 8, rest = count * bits % 8;
        in += from * bits / 8;
        memcpy(out, in, whole);
        if (rest) out[whole] = static_cast<uint8_t>(in[whole] & 0xFF00 >> rest);
        return;
    }
    memset(out, 0, (count * bits + 7) / 8);
    for (size_t i = 0; i < count * bits; i++) if (in[(from * bits + i) / 8] >> (7 - (from * bits + i) % 8) & 1) out[i / 8] |= static_cast<uint8_t>(0x80 >> i % 8);
}

HRESULT all_pixels(IWICBitmapSource *source, const WICRect *part, Bytes &out, UINT &stride, UINT &width, UINT &height) {
    GUID id;
    UINT w = 0, h = 0;
    if (HRESULT r = source->GetSize(&w, &h); r < 0) return r;
    if (HRESULT r = source->GetPixelFormat(&id); r < 0) return r;
    const Format *f = format_of(id);
    if (!f) return WINCODEC_ERR_UNSUPPORTEDPIXELFORMAT;
    width = part ? static_cast<UINT>(part->Width) : w;
    height = part ? static_cast<UINT>(part->Height) : h;
    uint64_t row = (stride_of(*f, width) + 3) & ~3ull, all = row * height;
    if (all > 0xFFFFFFFF) return INTSAFE_E_ARITHMETIC_OVERFLOW;
    stride = static_cast<UINT>(row);
    out.assign(all, 0);
    return all ? source->CopyPixels(part, stride, static_cast<UINT>(all), { out.data() }) : S_OK;
}
static std::vector<uint32_t> colors_from(IWICBitmapSource *source) {
    Ref<IWICPalette> p(new_palette({}));
    return source->CopyPalette(p.get()) < 0 ? std::vector<uint32_t>() : colors_of(p.get());
}

// What the sources that take another source have in common.
template <class I> class Derived : public Object<I> {
protected:
    std::recursive_mutex lock;
    Ref<IWICBitmapSource> source;
    const Format *from = nullptr, *format = nullptr;
    UINT width = 0, height = 0, from_width = 0, from_height = 0;
    HRESULT begin(IWICBitmapSource *s) {
        if (!s) return E_INVALIDARG;
        if (source) return WINCODEC_ERR_WRONGSTATE;
        GUID id;
        if (HRESULT r = s->GetSize(&from_width, &from_height); r < 0) return r;
        if (HRESULT r = s->GetPixelFormat(&id); r < 0) return r;
        const Format *f = format_of(id);
        if (!f) { say(MBI_LOG_WARNING, "a bitmap has the pixel format %s, which isn't known", guid_text(id).c_str()); return WINCODEC_ERR_UNSUPPORTEDPIXELFORMAT; }
        from = format = f;
        width = from_width;
        height = from_height;
        return S_OK;
    }
    virtual HRESULT rows(const WICRect &part, UINT stride, UINT size, BYTE *to) = 0;
    virtual HRESULT palette(IWICPalette *p) { return source->CopyPalette(p); }
    void *other(const GUID &iid) override { no_interface("a WIC source", iid); return nullptr; }
public:
    HRESULT GetSize(UINT *w, UINT *h) override {
        if (!w || !h) return E_INVALIDARG;
        if (!source) return WINCODEC_ERR_NOTINITIALIZED;
        *w = width; *h = height;
        return S_OK;
    }
    HRESULT GetPixelFormat(GUID *f) override {
        if (!f) return E_INVALIDARG;
        if (!source) return WINCODEC_ERR_NOTINITIALIZED;
        *f = format->id;
        return S_OK;
    }
    HRESULT GetResolution(double *x, double *y) override {
        if (!x || !y) return E_INVALIDARG;
        return source ? source->GetResolution(x, y) : WINCODEC_ERR_NOTINITIALIZED;
    }
    HRESULT CopyPalette(IWICPalette *p) override {
        if (!p) return E_INVALIDARG;
        return source ? palette(p) : WINCODEC_ERR_NOTINITIALIZED;
    }
    HRESULT CopyPixels(const WICRect *part, UINT stride, UINT size, mbi::out<BYTE, mbi::times(3)> to) override {
        std::lock_guard hold(lock);
        if (!source) return WINCODEC_ERR_NOTINITIALIZED;
        WICRect r;
        if (HRESULT e = checked(part, width, height, *format, stride, size, to, r); e < 0) return e;
        return rows(r, stride, size, to);
    }
};

class Converter final : public Derived<IWICFormatConverter> {
    std::vector<uint32_t> in_colors, out_colors;
    Conversion c{};
    Bytes whole;
    HRESULT rows(const WICRect &r, UINT stride, UINT size, BYTE *to) override {
        if (from == format && (from->kind != Indexed || in_colors == out_colors)) return source->CopyPixels(&r, stride, size, { to });
        // Diffusion goes over the whole image.
        if (format->depth && format->depth <= 8 && c.dither == 8 && (format->kind == Indexed || format->depth < 8)) {
            size_t row = stride_of(*format, width);
            if (whole.empty()) {
                Bytes b;
                UINT s, w, h;
                if (HRESULT e = all_pixels(source.get(), nullptr, b, s, w, h); e < 0) return e;
                whole.resize(row * height);
                convert(c, b.data(), s, whole.data(), row, width, height);
            }
            for (int y = 0; y < r.Height; y++) copy_row(whole.data() + static_cast<size_t>(r.Y + y) * row, static_cast<size_t>(r.X), to + static_cast<size_t>(y) * stride, static_cast<size_t>(r.Width), format->bits);
            return S_OK;
        }
        // In parts, so that a large image needs little room.
        size_t row = (stride_of(*from, static_cast<size_t>(r.Width)) + 3) & ~size_t(3);
        int step = static_cast<int>(std::clamp<size_t>(0x400000 / row, 1, static_cast<size_t>(r.Height)));
        Bytes b(row * static_cast<size_t>(step));
        for (int y = 0; y < r.Height; y += step) {
            WICRect part = { r.X, r.Y + y, r.Width, std::min(step, r.Height - y) };
            if (HRESULT e = source->CopyPixels(&part, static_cast<UINT>(row), static_cast<UINT>(b.size()), { b.data() }); e < 0) return e;
            convert(c, b.data(), row, to + static_cast<size_t>(y) * stride, stride, static_cast<size_t>(r.Width), static_cast<size_t>(part.Height), static_cast<size_t>(part.Y));
        }
        return S_OK;
    }
    HRESULT palette(IWICPalette *p) override {
        if (format->kind != Indexed) return WINCODEC_ERR_PALETTEUNAVAILABLE;
        return p->InitializeCustom(out_colors.data(), static_cast<UINT>(out_colors.size()));
    }
public:
    HRESULT Initialize(IWICBitmapSource *s, const GUID &to, UINT dither, IWICPalette *p, double threshold, UINT translate) override {
        std::lock_guard hold(lock);
        if (HRESULT r = begin(s); r < 0) return r;
        const Format *f = format_of(to);
        if (!f || !can_convert(*from, *f)) { say(MBI_LOG_WARNING, "no conversion from %s to %s", from->name, f ? f->name : guid_text(to).c_str()); return WINCODEC_ERR_UNSUPPORTEDPIXELFORMAT; }
        if (from->kind == Indexed) in_colors = colors_from(s);
        if (f->kind == Indexed) {
            out_colors = colors_of(p);
            // An image that already has colors of its own keeps them, and a gray one gets grays.
            if (out_colors.empty() && translate >= 2 && translate <= 12) out_colors = predefined(translate, false);
            if (out_colors.empty() && from->kind == Indexed && from->depth <= f->depth) out_colors = in_colors;
            if (out_colors.empty() && from->kind == Gray) out_colors = f->depth == 1 ? predefined(2, false) : f->depth == 8 ? predefined(12, false) : predefined(f->depth == 4 ? 11 : 10, false);
            if (out_colors.empty() && translate == 1) {
                Ref<IWICPalette> own(new_palette({}));
                if (own->InitializeFromBitmap(s, 1u << f->depth, 0) >= 0) out_colors = colors_of(own.get());
            }
            if (out_colors.empty()) return E_INVALIDARG;
            if (out_colors.size() > 1u << f->depth) out_colors.resize(1u << f->depth);
        }
        c = { from, f, &in_colors, &out_colors, static_cast<int>(dither), threshold };
        format = f;
        source = Ref<IWICBitmapSource>::share(s);
        return S_OK;
    }
    HRESULT CanConvert(const GUID &a, const GUID &b, BOOL *can) override {
        if (!can) return E_INVALIDARG;
        const Format *x = format_of(a), *y = format_of(b);
        *can = x && y && can_convert(*x, *y);
        return S_OK;
    }
};
IWICFormatConverter *new_converter() { return new Converter; }

HRESULT converted(IWICBitmapSource *source, const GUID &to, IWICBitmapSource **out) {
    *out = nullptr;
    GUID id;
    if (HRESULT r = source->GetPixelFormat(&id); r < 0) return r;
    if (id == to) { source->AddRef(); *out = source; return S_OK; }
    auto *c = new Converter;
    HRESULT r = c->Initialize(source, to, 0, nullptr, 0, 0);
    if (r < 0) { c->Release(); return r; }
    *out = c;
    return S_OK;
}

// A new size by a filter of each direction: for each place, where its first source pixel is and what each counts.
struct Weights { std::vector<uint32_t> first; std::vector<float> weight; size_t each; };
static Weights weigh(size_t in, size_t out, Filter filter) {
    double scale = static_cast<double>(in) / static_cast<double>(out);
    bool wide = (filter == Fant || filter == HighQualityCubic) && scale > 1;
    double stretch = wide ? scale : 1, reach = (filter == Cubic || filter == HighQualityCubic ? 2 : filter == Fant && scale > 1 ? 0.5 : 1) * stretch;
    Weights w;
    w.each = filter == NearestNeighbor ? 1 : static_cast<size_t>(ceil(reach)) * 2 + 1;
    w.first.resize(out);
    w.weight.assign(out * w.each, 0);
    for (size_t i = 0; i < out; i++) {
        double center = (static_cast<double>(i) + 0.5) * scale - 0.5;
        if (filter == NearestNeighbor) { w.first[i] = static_cast<uint32_t>(std::min<double>((static_cast<double>(i) + 0.5) * scale, static_cast<double>(in - 1))); w.weight[i] = 1; continue; }
        long from = static_cast<long>(floor(center - reach)) + 1, to = std::min(static_cast<long>(floor(center + reach)) + 1, from + static_cast<long>(w.each) - 1);
        long base = std::clamp<long>(from, 0, std::max<long>(0, static_cast<long>(in) - static_cast<long>(w.each)));
        w.first[i] = static_cast<uint32_t>(base);
        double sum = 0;
        std::vector<double> v(w.each, 0);
        for (long k = from; k <= to; k++) {
            double d, x = fabs(static_cast<double>(k) - center) / stretch;
            if (filter == Fant && scale > 1) d = std::max(0., std::min(static_cast<double>(k) + 0.5, center + reach) - std::max(static_cast<double>(k) - 0.5, center - reach));
            else if (filter == Linear || filter == Fant) d = std::max(0., 1 - x);
            else d = x < 1 ? (1.5 * x - 2.5) * x * x + 1 : x < 2 ? ((-0.5 * x + 2.5) * x - 4) * x + 2 : 0;
            long at = std::clamp<long>(k, 0, static_cast<long>(in) - 1) - base;
            if (at >= 0 && at < static_cast<long>(w.each)) { v[static_cast<size_t>(at)] += d; sum += d; }
        }
        for (size_t k = 0; k < w.each; k++) w.weight[i * w.each + k] = static_cast<float>(sum ? v[k] / sum : 0);
    }
    return w;
}
std::vector<float> resampled(const std::vector<float> &in, size_t width, size_t height, size_t to_width, size_t to_height, Filter filter) {
    Weights across = weigh(width, to_width, filter), down = weigh(height, to_height, filter);
    std::vector<float> middle(4 * to_width * height), out(4 * to_width * to_height);
    in_parts(height, 1 + 20000 / (to_width + 1), [&](size_t a, size_t b) {
        for (size_t y = a; y < b; y++) for (size_t x = 0; x < to_width; x++) {
            float *o = &middle[4 * (y * to_width + x)];
            for (size_t k = 0; k < across.each && across.first[x] + k < width; k++) { const float *p = &in[4 * (y * width + across.first[x] + k)], w = across.weight[x * across.each + k]; for (int i = 0; i < 4; i++) o[i] += w * p[i]; }
        }
    });
    in_parts(to_height, 1 + 20000 / (to_width + 1), [&](size_t a, size_t b) {
        for (size_t y = a; y < b; y++) for (size_t k = 0; k < down.each && down.first[y] + k < height; k++) {
            const float *p = &middle[4 * (down.first[y] + k) * to_width], w = down.weight[y * down.each + k];
            float *o = &out[4 * y * to_width];
            if (w != 0) for (size_t i = 0; i < 4 * to_width; i++) o[i] += w * p[i];
        }
    });
    return out;
}

class Scaler final : public Derived<IWICBitmapScaler> {
    Filter filter = NearestNeighbor;
    Bytes done;
    size_t row = 0;
    HRESULT scale() {
        Bytes b;
        UINT s, w, h;
        if (HRESULT r = all_pixels(source.get(), nullptr, b, s, w, h); r < 0) return r;
        row = (stride_of(*format, width) + 3) & ~size_t(3);
        done.assign(row * height, 0);
        if (filter == NearestNeighbor || (width == w && height == h && from == format)) {
            size_t each = from->bits / 8;
            for (size_t y = 0; y < height; y++) {
                const uint8_t *in = b.data() + s * std::min<size_t>((2 * y + 1) * h / (2 * height), h - 1);
                uint8_t *out = done.data() + y * row;
                for (size_t x = 0; x < width; x++) {
                    size_t at = std::min<size_t>((2 * x + 1) * w / (2 * static_cast<size_t>(width)), w - 1);
                    if (each) memcpy(out + x * each, in + at * each, each);
                    else out[x * from->bits / 8] |= static_cast<uint8_t>((in[at * from->bits / 8] >> (8 - from->bits - at * from->bits % 8) & ((1 << from->bits) - 1)) << (8 - from->bits - x * from->bits % 8));
                }
            }
            return S_OK;
        }
        auto colors = from->kind == Indexed ? colors_from(source.get()) : std::vector<uint32_t>();
        std::vector<float> pixels(4 * static_cast<size_t>(w) * h);
        in_parts(h, 16, [&](size_t a, size_t e) {
            for (size_t y = a; y < e; y++) {
                float *p = &pixels[4 * y * w];
                unpack(*from, b.data() + y * s, w, p, &colors);
                if (from->alpha()) for (size_t x = 0; x < w; x++, p += 4) { p[0] *= p[3]; p[1] *= p[3]; p[2] *= p[3]; }
            }
        });
        auto out = resampled(pixels, w, h, width, height, filter);
        in_parts(height, 16, [&](size_t a, size_t e) {
            for (size_t y = a; y < e; y++) {
                float *p = &out[4 * y * width];
                if (from->alpha()) for (size_t x = 0; x < width; x++) { float *q = p + 4 * x, k = q[3] > 0 ? 1 / q[3] : 0; q[0] *= k; q[1] *= k; q[2] *= k; }
                pack(*format, p, width, done.data() + y * row);
            }
        });
        return S_OK;
    }
    HRESULT rows(const WICRect &r, UINT stride, UINT, BYTE *to) override {
        if (done.empty()) if (HRESULT e = scale(); e < 0) return e;
        for (size_t y = 0; y < static_cast<size_t>(r.Height); y++) copy_row(done.data() + (static_cast<size_t>(r.Y) + y) * row, static_cast<size_t>(r.X), to + y * stride, static_cast<size_t>(r.Width), format->bits);
        return S_OK;
    }
    HRESULT palette(IWICPalette *p) override { return format->kind == Indexed ? source->CopyPalette(p) : WINCODEC_ERR_PALETTEUNAVAILABLE; }
public:
    HRESULT Initialize(IWICBitmapSource *s, UINT w, UINT h, UINT mode) override {
        std::lock_guard hold(lock);
        if (!w || !h || mode > HighQualityCubic) return E_INVALIDARG;
        if (HRESULT r = begin(s); r < 0) return r;
        filter = static_cast<Filter>(mode);
        if (filter != NearestNeighbor && (w != from_width || h != from_height)) {
            if (from->kind == Indexed) {
                auto c = colors_from(s);
                format = format_of(std::any_of(c.begin(), c.end(), [](uint32_t v) { return v >> 24 != 255; }) ? "32bppPBGRA" : "24bppBGR");
            } else if (from->kind == Gray && from->depth < 8) format = format_of("8bppGray");
        }
        width = w;
        height = h;
        source = Ref<IWICBitmapSource>::share(s);
        return S_OK;
    }
};
IWICBitmapScaler *new_scaler() { return new Scaler; }

class Clipper final : public Derived<IWICBitmapClipper> {
    WICRect clip{};
    HRESULT rows(const WICRect &r, UINT stride, UINT size, BYTE *to) override {
        WICRect part = { r.X + clip.X, r.Y + clip.Y, r.Width, r.Height };
        return source->CopyPixels(&part, stride, size, { to });
    }
public:
    HRESULT Initialize(IWICBitmapSource *s, const WICRect *part) override {
        std::lock_guard hold(lock);
        if (!part) return E_INVALIDARG;
        if (HRESULT r = begin(s); r < 0) return r;
        if (part->X < 0 || part->Y < 0 || part->Width < 0 || part->Height < 0 || static_cast<int64_t>(part->X) + part->Width > width || static_cast<int64_t>(part->Y) + part->Height > height) return E_INVALIDARG;
        clip = *part;
        width = static_cast<UINT>(clip.Width);
        height = static_cast<UINT>(clip.Height);
        source = Ref<IWICBitmapSource>::share(s);
        return S_OK;
    }
};
IWICBitmapClipper *new_clipper() { return new Clipper; }

class Rotator final : public Derived<IWICBitmapFlipRotator> {
    UINT options = 0;
    HRESULT rows(const WICRect &r, UINT stride, UINT size, BYTE *to) override {
        // Where a pixel of the result is in the source: first the turn, then the flips, taken back.
        int w = static_cast<int>(from_width), h = static_cast<int>(from_height), turn = options & 3;
        auto place = [&](int x, int y, int &sx, int &sy) {
            if (options & 8) x = static_cast<int>(width) - 1 - x;
            if (options & 16) y = static_cast<int>(height) - 1 - y;
            switch (turn) { case 0: sx = x; sy = y; break; case 1: sx = y; sy = h - 1 - x; break; case 2: sx = w - 1 - x; sy = h - 1 - y; break; default: sx = w - 1 - y; sy = x; }
        };
        int ax, ay, bx, by;
        place(r.X, r.Y, ax, ay);
        place(r.X + r.Width - 1, r.Y + r.Height - 1, bx, by);
        WICRect part = { std::min(ax, bx), std::min(ay, by), std::abs(ax - bx) + 1, std::abs(ay - by) + 1 };
        if (!options) return source->CopyPixels(&r, stride, size, { to });
        Bytes b;
        UINT s, pw, ph;
        if (HRESULT e = all_pixels(source.get(), &part, b, s, pw, ph); e < 0) return e;
        size_t bits = format->bits, each = bits / 8;
        for (int y = 0; y < r.Height; y++) {
            uint8_t *out = to + static_cast<size_t>(y) * stride;
            if (!each) memset(out, 0, stride_of(*format, static_cast<size_t>(r.Width)));
            for (int x = 0; x < r.Width; x++) {
                int sx, sy;
                place(r.X + x, r.Y + y, sx, sy);
                const uint8_t *in = b.data() + static_cast<size_t>(sy - part.Y) * s;
                size_t at = static_cast<size_t>(sx - part.X), n = static_cast<size_t>(x);
                if (each) memcpy(out + n * each, in + at * each, each);
                else out[n * bits / 8] |= static_cast<uint8_t>((in[at * bits / 8] >> (8 - bits - at * bits % 8) & ((1u << bits) - 1)) << (8 - bits - n * bits % 8));
            }
        }
        return S_OK;
    }
public:
    HRESULT Initialize(IWICBitmapSource *s, UINT o) override {
        std::lock_guard hold(lock);
        if (o & ~0x1Bu) return E_INVALIDARG;
        if (HRESULT r = begin(s); r < 0) return r;
        options = o;
        if (o & 1) std::swap(width, height);
        source = Ref<IWICBitmapSource>::share(s);
        return S_OK;
    }
};
IWICBitmapFlipRotator *new_rotator() { return new Rotator; }

// A bitmap in memory. Whoever holds a lock can use the memory itself.
class Bitmap final : public Object<IWICBitmap> {
    friend class BitmapLock;
    std::mutex lock;
    UINT width, height, stride;
    const Format &format;
    double x, y;
    std::vector<uint32_t> colors;
    uint8_t *pixels;
    int readers = 0;            // or -1 while one writes
    void *other(const GUID &iid) override { no_interface("IWICBitmap", iid); return nullptr; }
public:
    Bitmap(UINT w, UINT h, const Format &f, double x, double y) : width(w), height(h), stride(static_cast<UINT>((stride_of(f, w) + 3) & ~size_t(3))), format(f), x(x), y(y), pixels(static_cast<uint8_t *>(calloc(std::max<size_t>(1, h), stride))) {}
    ~Bitmap() override { free(pixels); }
    HRESULT GetSize(UINT *w, UINT *h) override { if (!w || !h) return E_INVALIDARG; *w = width; *h = height; return S_OK; }
    HRESULT GetPixelFormat(GUID *f) override { if (!f) return E_INVALIDARG; *f = format.id; return S_OK; }
    HRESULT GetResolution(double *a, double *b) override { if (!a || !b) return E_INVALIDARG; std::lock_guard hold(lock); *a = x; *b = y; return S_OK; }
    HRESULT CopyPalette(IWICPalette *p) override {
        if (!p) return E_INVALIDARG;
        std::unique_lock hold(lock);
        if (colors.empty()) return WINCODEC_ERR_PALETTEUNAVAILABLE;
        auto c = colors;
        hold.unlock();
        return p->InitializeCustom(c.data(), static_cast<UINT>(c.size()));
    }
    HRESULT CopyPixels(const WICRect *part, UINT to_stride, UINT size, mbi::out<BYTE, mbi::times(3)> to) override {
        WICRect r;
        if (HRESULT e = checked(part, width, height, format, to_stride, size, to, r); e < 0) return e;
        for (size_t i = 0; i < static_cast<size_t>(r.Height); i++) copy_row(pixels + (static_cast<size_t>(r.Y) + i) * stride, static_cast<size_t>(r.X), to + i * to_stride, static_cast<size_t>(r.Width), format.bits);
        return S_OK;
    }
    HRESULT Lock(const WICRect *part, DWORD how, IWICBitmapLock **out) override;
    HRESULT SetPalette(IWICPalette *p) override {
        if (!p) return E_INVALIDARG;
        auto c = colors_of(p);
        std::lock_guard hold(lock);
        colors = std::move(c);
        return S_OK;
    }
    HRESULT SetResolution(double a, double b) override { std::lock_guard hold(lock); x = a; y = b; return S_OK; }
};
class BitmapLock final : public Object<IWICBitmapLock> {
    Ref<Bitmap> of;
    WICRect part;
    bool writes;
public:
    BitmapLock(Bitmap *b, const WICRect &r, bool writes) : of(Ref<Bitmap>::share(b)), part(r), writes(writes) {}
    ~BitmapLock() override { std::lock_guard hold(of->lock); if (writes) of->readers = 0; else of->readers--; }
    HRESULT GetSize(UINT *w, UINT *h) override { if (!w || !h) return E_INVALIDARG; *w = static_cast<UINT>(part.Width); *h = static_cast<UINT>(part.Height); return S_OK; }
    HRESULT GetStride(UINT *s) override { if (!s) return E_INVALIDARG; *s = of->stride; return S_OK; }
    HRESULT GetDataPointer(UINT *size, mbi::out<BYTE *> at) override {
        if (!size || !at) return E_INVALIDARG;
        *size = static_cast<UINT>(of->stride * static_cast<size_t>(part.Height - 1) + stride_of(of->format, static_cast<size_t>(part.Width)));
        *at = shown(of->pixels + static_cast<size_t>(part.Y) * of->stride + static_cast<size_t>(part.X) * of->format.bits / 8, *size);
        return S_OK;
    }
    HRESULT GetPixelFormat(GUID *f) override { return of->GetPixelFormat(f); }
};
HRESULT Bitmap::Lock(const WICRect *part, DWORD how, IWICBitmapLock **out) {
    if (!out) return E_INVALIDARG;
    *out = nullptr;
    WICRect r;
    if (!(how & 3)) return E_INVALIDARG;
    if (HRESULT e = checked(part, width, height, format, 0xFFFFFFFF, 0xFFFFFFFF, pixels, r); e < 0 && e != WINCODEC_ERR_INSUFFICIENTBUFFER) return e;
    if (static_cast<size_t>(r.X) * format.bits % 8) return E_INVALIDARG;
    std::lock_guard hold(lock);
    if (readers < 0 || (readers && how & 2)) return WINCODEC_ERR_ALREADYLOCKED;
    if (how & 2) readers = -1; else readers++;
    *out = new BitmapLock(this, r, (how & 2) != 0);
    return S_OK;
}
IWICBitmap *new_bitmap(UINT w, UINT h, const Format &f, double x, double y) { return new Bitmap(w, h, f, x, y); }

// Streams over a file, memory, or a part of another stream.
class Stream final : public Object<IWICStream> {
    enum Kind { Nothing, File, Memory, Other } kind = Nothing;
    std::recursive_mutex lock;
    int file = -1;
    DWORD access = 0;
    std::u16string path;
    uint8_t *memory = nullptr;
    std::shared_ptr<Bytes> kept;
    Ref<IStream> inner;
    uint64_t start = 0, size = 0, at = 0;   // of memory, and of the part of another stream
    bool part = false;
    void *other(const GUID &iid) override { no_interface("IWICStream", iid); return nullptr; }
public:
    ~Stream() override { if (file >= 0) close(file); }
    void own(std::shared_ptr<Bytes> b) { kind = Memory; memory = b->data(); size = b->size(); kept = std::move(b); }
    HRESULT InitializeFromIStream(IStream *s) override {
        std::lock_guard hold(lock);
        if (!s) return E_INVALIDARG;
        if (kind) return WINCODEC_ERR_WRONGSTATE;
        inner = Ref<IStream>::share(s);
        kind = Other;
        return S_OK;
    }
    HRESULT InitializeFromFilename(const WCHAR *name, DWORD how) override {
        std::lock_guard hold(lock);
        if (!name) return E_INVALIDARG;
        if (kind) return WINCODEC_ERR_WRONGSTATE;
        char mac[2048];
        if (!host->mac_path(reinterpret_cast<const uint16_t *>(name), mac, sizeof mac)) return hr(0x80070003);
        bool writes = (how & 0x50000000) != 0, reads = (how & 0x90000000) != 0 || !writes;
        file = open(mac, writes ? (reads ? O_RDWR : O_WRONLY) | O_CREAT | O_TRUNC : O_RDONLY, 0666);
        struct stat info;
        if (file >= 0 && !fstat(file, &info) && S_ISDIR(info.st_mode)) { close(file); file = -1; errno = EACCES; }
        if (file < 0) return errno == ENOENT ? hr(0x80070002) : errno == ENOTDIR ? hr(0x80070003) : errno == EACCES || errno == EPERM || errno == EROFS ? E_ACCESSDENIED : E_FAIL;
        fcntl(file, F_SETFD, FD_CLOEXEC);
        path = name;
        access = how;
        kind = File;
        return S_OK;
    }
    HRESULT InitializeFromMemory(BYTE *from, DWORD n) override {
        std::lock_guard hold(lock);
        if (!from) return E_INVALIDARG;
        if (kind) return WINCODEC_ERR_WRONGSTATE;
        memory = from;
        size = n;
        kind = Memory;
        return S_OK;
    }
    HRESULT InitializeFromIStreamRegion(IStream *s, uint64_t from, uint64_t n) override {
        std::lock_guard hold(lock);
        if (!s) return E_INVALIDARG;
        if (kind) return WINCODEC_ERR_WRONGSTATE;
        inner = Ref<IStream>::share(s);
        start = from;
        size = n;
        part = true;
        kind = Other;
        return S_OK;
    }
    HRESULT Read(mbi::out<BYTE, mbi::times(2)> to, ULONG n, mbi::out<ULONG> read) override {
        std::lock_guard hold(lock);
        ULONG got = 0;
        HRESULT r = S_OK;
        if (read) *read = 0;
        if (!to && n) return E_INVALIDARG;
        if (kind == Nothing) return WINCODEC_ERR_NOTINITIALIZED;
        if (kind == File) {
            ssize_t k = ::read(file, to, n);
            if (k < 0) return errno == EBADF ? E_ACCESSDENIED : E_FAIL;
            got = static_cast<ULONG>(k);
        } else if (kind == Memory) {
            got = static_cast<ULONG>(at < size ? std::min<uint64_t>(n, size - at) : 0);
            if (got) memcpy(to, memory + at, got);
            at += got;
        } else if (part) {
            r = inner->Seek(static_cast<int64_t>(start + at), 0, { nullptr });
            if (r >= 0 && at < size) r = inner->Read(to, static_cast<ULONG>(std::min<uint64_t>(n, size - at)), { &got });
            at += got;
        } else r = inner->Read(to, n, { &got });
        if (read) *read = got;
        return r < 0 ? r : S_OK;
    }
    HRESULT Write(mbi::in<BYTE, mbi::times(2)> from, ULONG n, mbi::out<ULONG> written) override {
        std::lock_guard hold(lock);
        ULONG done = 0;
        HRESULT r = S_OK;
        if (written) *written = 0;
        if (!from && n) return E_INVALIDARG;
        if (kind == Nothing) return WINCODEC_ERR_NOTINITIALIZED;
        if (kind == File) {
            ssize_t k = ::write(file, from, n);
            if (k < 0) return errno == ENOSPC ? hr(0x80030070) : E_ACCESSDENIED;
            done = static_cast<ULONG>(k);
        } else if (kind == Memory) {
            if (kept) return E_ACCESSDENIED;
            if (at + n > size) return hr(0x80030070);           // STG_E_MEDIUMFULL
            memcpy(memory + at, from, n);
            at += done = n;
        } else if (part) {
            if (at + n > size) return hr(0x80030070);
            r = inner->Seek(static_cast<int64_t>(start + at), 0, { nullptr });
            if (r >= 0) r = inner->Write(from, n, { &done });
            at += done;
        } else r = inner->Write(from, n, { &done });
        if (written) *written = done;
        return r;
    }
    HRESULT Seek(int64_t by, DWORD from, mbi::out<uint64_t> now) override {
        std::lock_guard hold(lock);
        if (kind == Nothing) return WINCODEC_ERR_NOTINITIALIZED;
        if (from > 2) return E_INVALIDARG;
        if (kind == File) {
            off_t to = lseek(file, by, from == 0 ? SEEK_SET : from == 1 ? SEEK_CUR : SEEK_END);
            if (to < 0) return hr(0x80070083);                  // ERROR_NEGATIVE_SEEK
            if (now) *now = static_cast<uint64_t>(to);
            return S_OK;
        }
        if (kind == Other && !part) return inner->Seek(by, from, now);
        int64_t to = by + static_cast<int64_t>(from == 0 ? 0 : from == 1 ? at : size);
        if (to < 0 || static_cast<uint64_t>(to) > size) return E_INVALIDARG;
        at = static_cast<uint64_t>(to);
        if (now) *now = at;
        return S_OK;
    }
    HRESULT SetSize(uint64_t n) override {
        std::lock_guard hold(lock);
        if (kind == File) return ftruncate(file, static_cast<off_t>(n)) ? E_ACCESSDENIED : S_OK;
        return kind == Other && !part ? inner->SetSize(n) : kind ? E_NOTIMPL : WINCODEC_ERR_NOTINITIALIZED;
    }
    HRESULT CopyTo(IStream *to, uint64_t n, mbi::out<uint64_t> read, mbi::out<uint64_t> written) override {
        if (!to) return E_INVALIDARG;
        Bytes b(0x10000);
        uint64_t in = 0, out = 0;
        HRESULT r = S_OK;
        while (r >= 0 && in < n) {
            ULONG got = 0, put = 0;
            r = Read({ b.data() }, static_cast<ULONG>(std::min<uint64_t>(b.size(), n - in)), { &got });
            if (r < 0 || !got) break;
            in += got;
            r = to->Write({ b.data() }, got, { &put });
            out += put;
            if (put != got) break;
        }
        if (read) *read = in;
        if (written) *written = out;
        return r;
    }
    HRESULT Commit(DWORD flags) override { std::lock_guard hold(lock); return kind == Other ? inner->Commit(flags) : kind ? S_OK : WINCODEC_ERR_NOTINITIALIZED; }
    HRESULT Revert() override { std::lock_guard hold(lock); return kind == Other ? inner->Revert() : kind ? E_NOTIMPL : WINCODEC_ERR_NOTINITIALIZED; }
    HRESULT LockRegion(uint64_t a, uint64_t n, DWORD type) override { return kind == Other && !part ? inner->LockRegion(a, n, type) : E_NOTIMPL; }
    HRESULT UnlockRegion(uint64_t a, uint64_t n, DWORD type) override { return kind == Other && !part ? inner->UnlockRegion(a, n, type) : E_NOTIMPL; }
    HRESULT Stat(mbi::out<STATSTG> out, DWORD flags) override {
        std::lock_guard hold(lock);
        if (!out) return E_INVALIDARG;
        if (kind == Nothing) return WINCODEC_ERR_NOTINITIALIZED;
        if (kind == Other && !part) return inner->Stat(out, flags);
        *out = {};
        out->type = 2;
        out->cbSize = size;
        if (kind == File) {
            struct stat s;
            if (fstat(file, &s)) return E_FAIL;
            out->cbSize = static_cast<uint64_t>(s.st_size);
            auto time = [](const timespec &t) { return static_cast<uint64_t>(t.tv_sec) * 10000000 + static_cast<uint64_t>(t.tv_nsec) / 100 + 116444736000000000; };
            out->mtime = time(s.st_mtimespec); out->atime = time(s.st_atimespec); out->ctime = time(s.st_birthtimespec);
            out->grfMode = access & 0x40000000 ? access & 0x80000000 ? 2 : 1 : 0;
            if (!(flags & 1)) out->pwcsName = task_text(path);
        }
        return S_OK;
    }
    HRESULT Clone(IStream **out) override {
        std::lock_guard hold(lock);
        if (!out) return E_INVALIDARG;
        *out = nullptr;
        if (kind != Memory) return E_NOTIMPL;
        auto *s = new Stream;
        s->kind = Memory; s->memory = memory; s->kept = kept; s->size = size; s->at = at;
        *out = s;
        return S_OK;
    }
};
IWICStream *new_stream() { return new Stream; }
IStream *memory_stream(std::shared_ptr<Bytes> b) { auto *s = new Stream; s->own(std::move(b)); return s; }
HRESULT file_stream(const WCHAR *path, DWORD access, IWICStream **out) {
    auto *s = new Stream;
    HRESULT r = s->InitializeFromFilename(path, access);
    if (r < 0) { s->Release(); s = nullptr; }
    *out = s;
    return r;
}

class ColorContext final : public Object<IWICColorContext> {
    std::mutex lock;
    UINT type = 0, exif = 0;    // 1 a profile, 2 a number of EXIF's
    Bytes profile;
public:
    HRESULT InitializeFromFilename(const WCHAR *path) override {
        if (!path) return E_INVALIDARG;
        if (type) return WINCODEC_ERR_WRONGSTATE;
        IWICStream *s = nullptr;
        if (HRESULT r = file_stream(path, 0x80000000, &s); r < 0) return r;
        Ref<IWICStream> hold(s);
        Bytes b;
        if (HRESULT r = read_all(s, b); r < 0) return r;
        return InitializeFromMemory(b.data(), static_cast<UINT>(b.size()));
    }
    HRESULT InitializeFromMemory(const BYTE *at, UINT size) override {
        if (!at) return E_INVALIDARG;
        std::lock_guard hold(lock);
        if (type) return WINCODEC_ERR_WRONGSTATE;
        profile.assign(at, at + size);
        type = 1;
        return S_OK;
    }
    HRESULT InitializeFromExifColorSpace(UINT v) override {
        std::lock_guard hold(lock);
        if (type) return WINCODEC_ERR_WRONGSTATE;
        type = 2;
        exif = v;
        return S_OK;
    }
    HRESULT GetType(UINT *t) override { if (!t) return E_INVALIDARG; *t = type; return S_OK; }
    HRESULT GetProfileBytes(UINT room, BYTE *to, UINT *actual) override {
        if (!actual) return E_INVALIDARG;
        std::lock_guard hold(lock);
        if (type != 1) return WINCODEC_ERR_NOTINITIALIZED;
        *actual = static_cast<UINT>(profile.size());
        if (!to) return S_OK;
        if (room < profile.size()) return WINCODEC_ERR_INSUFFICIENTBUFFER;
        memcpy(to, profile.data(), profile.size());
        return S_OK;
    }
    HRESULT GetExifColorSpace(UINT *v) override {
        if (!v) return E_INVALIDARG;
        if (type != 2) return WINCODEC_ERR_NOTINITIALIZED;
        *v = exif;
        return S_OK;
    }
};
IWICColorContext *new_color_context() { return new ColorContext; }

static CF<CGColorSpaceRef> space_of(IWICColorContext *c) {
    UINT type = 0, n = 0;
    if (c->GetType(&type) < 0) return {};
    if (type == 2) { c->GetExifColorSpace(&n); return CGColorSpaceCreateWithName(n == 2 ? kCGColorSpaceAdobeRGB1998 : kCGColorSpaceSRGB); }
    if (c->GetProfileBytes(0, nullptr, &n) < 0 || !n) return {};
    Bytes b(n);
    if (c->GetProfileBytes(n, b.data(), &n) < 0) return {};
    CF<CFDataRef> d = CFDataCreate(nullptr, b.data(), static_cast<CFIndex>(b.size()));
    return CGColorSpaceCreateWithICCData(d);
}
class ColorTransform final : public Derived<IWICColorTransform> {
    CF<CGColorConversionInfoRef> info;
    HRESULT rows(const WICRect &r, UINT stride, UINT, BYTE *to) override {
        Bytes b;
        UINT s, w, h;
        if (HRESULT e = all_pixels(source.get(), &r, b, s, w, h); e < 0) return e;
        auto colors = from->kind == Indexed ? colors_from(source.get()) : std::vector<uint32_t>();
        std::vector<float> in(4 * w), out(4 * w);
        CGColorBufferFormat f = { 0, kCGImageAlphaNoneSkipLast | static_cast<uint32_t>(kCGBitmapFloatComponents) | static_cast<uint32_t>(kCGBitmapByteOrder32Little), 32, 128, 16 * static_cast<size_t>(w) };
        for (UINT y = 0; y < h; y++) {
            unpack(*from, b.data() + static_cast<size_t>(y) * s, w, in.data(), &colors);
            if (from->linear()) for (size_t i = 0; i < 4 * static_cast<size_t>(w); i++) if (i % 4 != 3) in[i] = to_srgb(in[i]);
            if (!info) out = in;                        // one space into itself
            else if (!CGColorConversionInfoConvertData(info, w, 1, out.data(), f, in.data(), f, nullptr)) return WINCODEC_ERR_INTERNALERROR;
            for (size_t x = 0; x < w; x++) out[4 * x + 3] = in[4 * x + 3];
            if (format->linear()) for (size_t i = 0; i < 4 * static_cast<size_t>(w); i++) if (i % 4 != 3) out[i] = to_linear(out[i]);
            pack(*format, out.data(), w, to + static_cast<size_t>(y) * stride);
        }
        return S_OK;
    }
    HRESULT palette(IWICPalette *) override { return WINCODEC_ERR_PALETTEUNAVAILABLE; }
public:
    HRESULT Initialize(IWICBitmapSource *s, IWICColorContext *a, IWICColorContext *b, const GUID &to) override {
        std::lock_guard hold(lock);
        if (!a || !b) return E_INVALIDARG;
        if (HRESULT r = begin(s); r < 0) return r;
        const Format *f = format_of(to);
        if (!f || f->kind == Unknown || f->kind == Indexed) return WINCODEC_ERR_UNSUPPORTEDPIXELFORMAT;
        auto x = space_of(a), y = space_of(b);
        if (!x || !y || CGColorSpaceGetModel(x) != kCGColorSpaceModelRGB || CGColorSpaceGetModel(y) != kCGColorSpaceModelRGB) return WINCODEC_ERR_UNSUPPORTEDOPERATION;
        info = CFEqual(x, y) ? nullptr : CGColorConversionInfoCreate(x, y);
        if (!info && !CFEqual(x, y)) return WINCODEC_ERR_UNSUPPORTEDOPERATION;
        format = f;
        source = Ref<IWICBitmapSource>::share(s);
        return S_OK;
    }
};
IWICColorTransform *new_color_transform() { return new ColorTransform; }

} // namespace wic
