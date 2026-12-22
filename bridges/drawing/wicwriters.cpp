// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// windowscodecs.dll's encoders. ImageIO writes PNG, JPEG, TIFF and HEIF, and what a program set of the metadata goes
// into its file afterwards; BMP and GIF, which have few parts, are written here. From Microsoft's documentation of the
// encoders and of their options.
#include "wicmetadata.hpp"
#include <algorithm>
#include <cmath>
#include <ImageIO/ImageIO.h>
#include <map>
#include <mutex>

namespace wic {

static void add2(Bytes &b, uint32_t v) { b.push_back(static_cast<uint8_t>(v)); b.push_back(static_cast<uint8_t>(v >> 8)); }
static void add4(Bytes &b, uint32_t v) { add2(b, v); add2(b, v >> 16); }
static void add4_big(Bytes &b, uint32_t v) { for (int i = 24; i >= 0; i -= 8) b.push_back(static_cast<uint8_t>(v >> i)); }

// The options of a frame, which a program sets by their names.
class Options final : public Object<IPropertyBag2> {
    std::mutex lock;
    struct Option { const char *name; uint16_t type; uint64_t value; bool set; };
    std::vector<Option> all;
    Option *find(const PROPBAG2 &p) { for (auto &o : all) if (p.pstrName && same_text(p.pstrName, widen(o.name).c_str())) return &o; return nullptr; }
public:
    explicit Options(const Codec &c) {
        std::string n = c.name;
        if (n == "JPEG") all = { { "ImageQuality", VT_R4, 0x3F666666, false }, { "CompressionQuality", VT_R4, 0, false }, { "Lossless", VT_BOOL, 0, false }, { "BitmapTransform", VT_UI1, 0, false }, { "Luminance", VT_ARRAY | VT_I4, 0, false }, { "Chrominance", VT_ARRAY | VT_I4, 0, false }, { "JpegYCrCbSubsampling", VT_UI1, 0, false }, { "SuppressApp0", VT_BOOL, 0, false } };
        else if (n == "PNG") all = { { "InterlaceOption", VT_BOOL, 0, false }, { "FilterOption", VT_UI1, 0, false } };
        else if (n == "TIFF") all = { { "TiffCompressionMethod", VT_UI1, 0, false }, { "CompressionQuality", VT_R4, 0, false } };
        else if (n == "BMP") all = { { "EnableV5Header32bppBGRA", VT_BOOL, 0, false } };
        else if (n == "HEIF") all = { { "ImageQuality", VT_R4, 0x3F666666, false }, { "CompressionQuality", VT_R4, 0, false }, { "Lossless", VT_BOOL, 0, false }, { "HeifCompressionMethod", VT_UI1, 0, false }, { "EnableHeifHdr", VT_BOOL, 0, false } };
    }
    HRESULT Read(ULONG count, mbi::in<PROPBAG2, mbi::times(1)> which, void *, mbi::out<PROPVARIANT, mbi::times(1)> values, HRESULT *results) override {
        if (!which || !values) return E_INVALIDARG;
        std::lock_guard hold(lock);
        HRESULT r = S_OK;
        for (ULONG i = 0; i < count; i++) {
            Option *o = find(which.to[i]);
            if (results) results[i] = o ? S_OK : E_FAIL;
            values.to[i] = {};
            if (!o) { r = E_FAIL; continue; }
            values.to[i].vt = o->type;
            values.to[i].uhVal = o->value;
        }
        return r;
    }
    HRESULT Write(ULONG count, mbi::in<PROPBAG2, mbi::times(1)> which, mbi::in<PROPVARIANT, mbi::times(1)> values) override {
        if (!which || !values) return E_INVALIDARG;
        std::lock_guard hold(lock);
        for (ULONG i = 0; i < count; i++) {
            Option *o = find(which.to[i]);
            if (!o) return WINCODEC_ERR_PROPERTYNOTSUPPORTED;
            if (o->type != values.to[i].vt) return WINCODEC_ERR_PROPERTYUNEXPECTEDTYPE;
            o->value = o->type & VT_ARRAY ? 0 : values.to[i].uhVal;
            o->set = true;
        }
        return S_OK;
    }
    HRESULT CountProperties(ULONG *n) override { if (!n) return E_INVALIDARG; *n = static_cast<ULONG>(all.size()); return S_OK; }
    HRESULT GetPropertyInfo(ULONG first, ULONG count, mbi::out<PROPBAG2, mbi::times(2)> out, ULONG *actual) override {
        if (!out || !actual) return E_INVALIDARG;
        *actual = 0;
        if (first > all.size()) return WINCODEC_ERR_VALUEOUTOFRANGE;
        for (size_t i = first; i < all.size() && *actual < count; i++) out.to[(*actual)++] = { 1, all[i].type, 0, static_cast<DWORD>(i + 1), task_text(widen(all[i].name)), GUID_NULL };
        return S_OK;
    }
    HRESULT LoadObject(const WCHAR *, DWORD, IUnknown *, void *) override { return E_NOTIMPL; }
};
// An option's bits out of any bag, since the program may give one of its own.
static bool option(IPropertyBag2 *bag, const char *name, uint16_t type, uint64_t &value) {
    if (!bag) return false;
    std::u16string n = widen(name);
    PROPBAG2 p = { 0, type, 0, 0, n.data(), GUID_NULL };
    PROPVARIANT v = {};
    HRESULT r = S_OK;
    if (bag->Read(1, { &p }, nullptr, { &v }, &r) < 0 || r < 0 || v.vt != type) return false;
    value = v.uhVal;
    return true;
}
static float real(uint64_t bits) { float f; memcpy(&f, &bits, 4); return f; }

struct Picture {
    UINT width = 0, height = 0;
    const Format *format = nullptr;
    double x = 0, y = 0;
    std::vector<uint32_t> colors;
    Bytes profile, pixels;
    size_t stride = 0;
    std::shared_ptr<Metadata> data = std::make_shared<Metadata>();
    float quality = -1;
    int compression = 0;
    bool alpha_header = false, interlaced = false;
};

// The format that an encoder takes for one that it hasn't got.
static const Format *nearest(const Codec &c, const Format &f, bool alpha_header) {
    auto has = [&](const Format *w) { return w && std::any_of(c.formats.begin(), c.formats.end(), [&](const char *n) { return format_of(n) == w; }); };
    bool bmp = !strcmp(c.name, "BMP");
    if (has(&f) && !(bmp && !alpha_header && !strcmp(f.name, "32bppBGRA"))) return &f;
    std::vector<const char *> tries;
    bool deep = f.depth > 8 || (f.bits == 32 && !f.depth);
    if (f.kind == Indexed) tries = f.bits <= 1 ? std::vector<const char *>{ "1bppIndexed", "2bppIndexed", "4bppIndexed", "8bppIndexed" } : f.bits == 2 ? std::vector<const char *>{ "2bppIndexed", "4bppIndexed", "8bppIndexed" } : std::vector<const char *>{ "4bppIndexed", "8bppIndexed" };
    else if (f.kind == Gray) tries = deep ? std::vector<const char *>{ "16bppGray", "8bppGray" } : f.bits == 1 ? std::vector<const char *>{ "BlackWhite", "1bppIndexed", "8bppGray" } : std::vector<const char *>{ "4bppGray", "8bppGray", "8bppIndexed" };
    else if (f.kind == Cmyk) tries = { "32bppCMYK" };
    if (f.kind == Indexed && f.bits == 8) tries = { "8bppIndexed" };
    if (f.alpha() && f.kind != Indexed && !(bmp && !alpha_header)) { if (deep) tries.push_back("64bppRGBA"); tries.push_back("32bppBGRA"); }
    if (deep) tries.push_back("48bppRGB");
    if (bmp && f.bits == 32) tries.push_back("32bppBGR");
    for (auto t : { "24bppBGR", "8bppIndexed" }) tries.push_back(t);
    for (auto t : tries) if (has(format_of(t))) return format_of(t);
    return format_of(c.formats[0]);
}

// An image of Core Graphics' over a picture's pixels.
static CF<CGImageRef> image_of(const Picture &p) {
    const Format &f = *p.format;
    CF<CGColorSpaceRef> space;
    if (!p.profile.empty()) { CF<CFDataRef> icc = CFDataCreate(nullptr, p.profile.data(), static_cast<CFIndex>(p.profile.size())); space = CGColorSpaceCreateWithICCData(icc); }
    CGColorSpaceModel model = f.kind == Gray ? kCGColorSpaceModelMonochrome : f.kind == Cmyk ? kCGColorSpaceModelCMYK : kCGColorSpaceModelRGB;
    if (space && CGColorSpaceGetModel(space) != model) space = {};
    if (!space) space = f.kind == Gray ? CGColorSpaceCreateDeviceGray() : f.kind == Cmyk ? CGColorSpaceCreateDeviceCMYK() : CGColorSpaceCreateWithName(f.linear() ? kCGColorSpaceExtendedLinearSRGB : kCGColorSpaceSRGB);
    size_t bpc = f.depth, bpp = f.bits, stride = p.stride;
    uint32_t info = 0;
    Bytes b = p.pixels;
    if (f.kind == Indexed) {
        Bytes table;
        for (uint32_t c : p.colors) for (int s : { 16, 8, 0 }) table.push_back(static_cast<uint8_t>(c >> s));
        table.resize(3u << f.depth);
        // No entry for a number that the file has no color for, as PNG asks.
        size_t last = std::clamp<size_t>(p.colors.size(), 1, 1u << f.depth) - 1;
        space = CGColorSpaceCreateIndexed(space, last, table.data());
    } else if (f.kind == Color) {
        if (f.order[0] == 'b' && f.bits == 24) for (size_t y = 0; y < p.height; y++) for (size_t x = 0; x < p.width; x++) std::swap(b[y * stride + 3 * x], b[y * stride + 3 * x + 2]);
        bool alpha = f.alpha(), first = f.order[0] == 'b' && f.bits == 32;
        info = bpp == 3 * bpc ? static_cast<uint32_t>(kCGImageAlphaNone) : alpha ? static_cast<uint32_t>(f.premultiplied ? first ? kCGImageAlphaPremultipliedFirst : kCGImageAlphaPremultipliedLast : first ? kCGImageAlphaFirst : kCGImageAlphaLast) : static_cast<uint32_t>(first ? kCGImageAlphaNoneSkipFirst : kCGImageAlphaNoneSkipLast);
        if (first) info |= kCGBitmapByteOrder32Little;
    }
    if (bpc == 16) info |= kCGBitmapByteOrder16Little;
    if (f.number == Float) info |= static_cast<uint32_t>(kCGBitmapFloatComponents) | static_cast<uint32_t>(kCGBitmapByteOrder32Little);
    else if (f.number == Half) info |= kCGBitmapFloatComponents;
    CF<CFDataRef> d = cf_data(std::move(b));
    CF<CGDataProviderRef> provider = CGDataProviderCreateWithCFData(d);
    return CGImageCreate(p.width, p.height, bpc, bpp, stride, space, info, provider, nullptr, false, kCGRenderingIntentDefault);
}
static bool write_images(const Codec &c, const std::vector<std::shared_ptr<Picture>> &all, Bytes &out) {
    CF<CFMutableDataRef> data = CFDataCreateMutable(nullptr, 0);
    CF<CFStringRef> type = cf_text(c.type);
    CF<CGImageDestinationRef> to = CGImageDestinationCreateWithData(data, type, all.size(), nullptr);
    if (!to) return false;
    for (auto &p : all) {
        auto image = image_of(*p);
        if (!image) return false;
        CF<CFMutableDictionaryRef> how = CFDictionaryCreateMutable(nullptr, 0, &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
        auto set = [](CFMutableDictionaryRef d, CFStringRef k, CFTypeRef v) { if (v) CFDictionarySetValue(d, k, v); };
        if (p->x > 0 && p->y > 0) { set(how, kCGImagePropertyDPIWidth, cf_number(p->x)); set(how, kCGImagePropertyDPIHeight, cf_number(p->y)); }
        if (strcmp(c.name, "PNG")) set(how, kCGImageDestinationLossyCompressionQuality, cf_number(p->quality >= 0 ? static_cast<double>(p->quality) : 0.9));
        if (!strcmp(c.name, "TIFF")) {
            CF<CFMutableDictionaryRef> tiff = CFDictionaryCreateMutable(nullptr, 0, &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
            static const int methods[] = { 5, 1, 3, 4, 5, 32773, 8, 5 };
            set(tiff, kCGImagePropertyTIFFCompression, cf_number(methods[p->compression & 7]));
            static const struct { int tag; const CFStringRef *key; } keys[] = { { 270, &kCGImagePropertyTIFFImageDescription }, { 271, &kCGImagePropertyTIFFMake }, { 272, &kCGImagePropertyTIFFModel }, { 305, &kCGImagePropertyTIFFSoftware }, { 306, &kCGImagePropertyTIFFDateTime }, { 315, &kCGImagePropertyTIFFArtist }, { 33432, &kCGImagePropertyTIFFCopyright } };
            for (auto &k : keys) if (auto *v = find(p->data->values, u"/ifd/" + tag_name(static_cast<uint32_t>(k.tag)))) {
                std::string t = v->type == VT_LPWSTR ? narrow(std::u16string(reinterpret_cast<const WCHAR *>(v->bytes.data()), v->bytes.size() / 2).c_str()) : std::string(v->bytes.begin(), v->bytes.end());
                set(tiff, *k.key, cf_text(t.c_str()));
            }
            set(how, kCGImagePropertyTIFFDictionary, tiff);
        }
        for (auto at : { u"/ifd/{ushort=274}", u"/app1/ifd/{ushort=274}" }) if (auto *v = find(p->data->values, at); v && strcmp(c.name, "JPEG")) set(how, kCGImagePropertyOrientation, cf_number(static_cast<double>(v->number)));
        CGImageDestinationAddImage(to, image, how);
    }
    if (!CGImageDestinationFinalize(to)) return false;
    out.assign(CFDataGetBytePtr(data), CFDataGetBytePtr(data) + CFDataGetLength(data));
    return true;
}

// Puts a picture's own chunks into a PNG of ImageIO's, and takes out what ImageIO added.
static uint32_t big4(const uint8_t *p) { return static_cast<uint32_t>(p[0]) << 24 | static_cast<uint32_t>(p[1]) << 16 | static_cast<uint32_t>(p[2]) << 8 | p[3]; }
static Bytes finish_png(const Bytes &in, const Picture &p) {
    static const std::vector<uint32_t> table = [] { std::vector<uint32_t> t(256); for (uint32_t i = 0; i < 256; i++) { uint32_t c = i; for (int k = 0; k < 8; k++) c = c & 1 ? 0xEDB88320 ^ c >> 1 : c >> 1; t[i] = c; } return t; }();
    Bytes out(in.begin(), in.begin() + 8);
    auto chunk = [&](const char *kind, const Bytes &data) {
        add4_big(out, static_cast<uint32_t>(data.size()));
        size_t from = out.size();
        out.insert(out.end(), kind, kind + 4);
        out.insert(out.end(), data.begin(), data.end());
        uint32_t c = 0xFFFFFFFF;
        for (size_t i = from; i < out.size(); i++) c = table[(c ^ out[i]) & 255] ^ c >> 8;
        add4_big(out, ~c);
    };
    auto &v = p.data->values;
    auto text = [](const Value *v) { return !v ? std::string() : v->type == VT_LPWSTR ? narrow(std::u16string(reinterpret_cast<const WCHAR *>(v->bytes.data()), v->bytes.size() / 2).c_str()) : std::string(v->bytes.begin(), v->bytes.end()); };
    auto before = [&] {
        if (p.profile.empty()) {
            auto *i = find(v, u"/sRGB/RenderingIntent"), *g = find(v, u"/gAMA/ImageGamma");
            if (i || !g) chunk("sRGB", { static_cast<uint8_t>(i ? i->number : 0) });
            Bytes b;
            add4_big(b, g ? static_cast<uint32_t>(g->number) : 45455);
            chunk("gAMA", b);
        }
        if (auto *c = find(v, u"/cHRM"); c && c->below.size() == 8) { Bytes b; for (auto n : { u"WhitePointX", u"WhitePointY", u"RedX", u"RedY", u"GreenX", u"GreenY", u"BlueX", u"BlueY" }) { auto *k = find(c->below, u"/" + std::u16string(n)); add4_big(b, k ? static_cast<uint32_t>(k->number) : 0); } chunk("cHRM", b); }
        if (p.x > 0 && p.y > 0) { Bytes b; add4_big(b, static_cast<uint32_t>(lrint(p.x / 0.0254))); add4_big(b, static_cast<uint32_t>(lrint(p.y / 0.0254))); b.push_back(1); chunk("pHYs", b); }
    };
    auto after = [&] {
        for (auto &[name, block] : v) {
            if (name == u"tEXt") for (auto &[key, value] : block.below) {
                std::string k = narrow(key.c_str());
                if (!k.starts_with("{str=") || k.size() < 7) continue;
                k = k.substr(5, k.size() - 6) + '\0' + text(&value);
                chunk("tEXt", Bytes(k.begin(), k.end()));
            }
            if (name == u"iTXt") {
                std::string k = text(find(block.below, u"/Keyword")) + std::string(3, '\0') + text(find(block.below, u"/LanguageTag")) + '\0' + text(find(block.below, u"/TranslatedKeyword")) + '\0' + text(find(block.below, u"/TextEntry"));
                chunk("iTXt", Bytes(k.begin(), k.end()));
            }
            if (name == u"tIME") {
                auto one = [&](const char16_t *n) { auto *k = find(block.below, n); return k ? static_cast<uint32_t>(k->number) : 0; };
                uint32_t year = one(u"/Year");
                chunk("tIME", { static_cast<uint8_t>(year >> 8), static_cast<uint8_t>(year), static_cast<uint8_t>(one(u"/Month")), static_cast<uint8_t>(one(u"/Day")), static_cast<uint8_t>(one(u"/Hour")), static_cast<uint8_t>(one(u"/Minute")), static_cast<uint8_t>(one(u"/Second")) });
            }
        }
    };
    for (size_t at = 8; at + 12 <= in.size();) {
        size_t n = big4(&in[at]);
        if (n > in.size() - at - 12) break;
        std::string kind(reinterpret_cast<const char *>(&in[at + 4]), 4);
        bool keep = kind == "IHDR" || kind == "PLTE" || kind == "IDAT" || kind == "IEND" || (kind == "iCCP" && !p.profile.empty());
        if (kind == "IEND") after();
        if (keep) out.insert(out.end(), in.begin() + static_cast<long>(at), in.begin() + static_cast<long>(at + n + 12));
        if (kind == "IHDR") before();
        if (kind == "PLTE" && std::any_of(p.colors.begin(), p.colors.end(), [](uint32_t c) { return c >> 24 != 255; })) {
            Bytes b;
            for (size_t i = 0; i < std::min(p.colors.size(), n / 3); i++) b.push_back(static_cast<uint8_t>(p.colors[i] >> 24));
            chunk("tRNS", b);
        }
        at += n + 12;
    }
    return out;
}
static Bytes finish_jpeg(const Bytes &in, const Picture &p) {
    const Value *app = find(p.data->values, u"/app1"), *comment = find(p.data->values, u"/com/TextEntry");
    Bytes own;
    auto segment = [&](uint8_t kind, const Bytes &data) {
        if (data.size() > 65533) return;
        own.push_back(0xFF); own.push_back(kind); own.push_back(static_cast<uint8_t>((data.size() + 2) >> 8)); own.push_back(static_cast<uint8_t>(data.size() + 2));
        own.insert(own.end(), data.begin(), data.end());
    };
    if (auto *ifd = app ? find(app->below, u"/ifd") : nullptr) {
        Bytes b = { 'E', 'x', 'i', 'f', 0, 0 }, t = write_tiff_block(ifd->below);
        b.insert(b.end(), t.begin(), t.end());
        segment(0xE1, b);
    }
    if (comment) segment(0xFE, comment->bytes);
    Bytes out = { 0xFF, 0xD8 };
    bool put = false;
    for (size_t at = 2; at + 4 <= in.size();) {
        uint8_t kind = in[at + 1];
        size_t n = 2 + (static_cast<size_t>(in[at + 2]) << 8 | in[at + 3]);
        if (kind == 0xE0 && n >= 18 && at + n <= in.size() && !memcmp(&in[at + 4], "JFIF", 5)) {
            // How dense the pixels are, in dots per inch, which ImageIO leaves without a unit.
            Bytes head(in.begin() + static_cast<long>(at), in.begin() + static_cast<long>(at + n));
            uint32_t x = static_cast<uint32_t>(lrint(p.x > 0 ? p.x : 96)), y = static_cast<uint32_t>(lrint(p.y > 0 ? p.y : 96));
            head[11] = 1; head[12] = static_cast<uint8_t>(x >> 8); head[13] = static_cast<uint8_t>(x); head[14] = static_cast<uint8_t>(y >> 8); head[15] = static_cast<uint8_t>(y);
            out.insert(out.end(), head.begin(), head.end());
            at += n;
            continue;
        }
        if (!put && kind != 0xE0) { out.insert(out.end(), own.begin(), own.end()); put = true; }
        if (kind == 0xDA) { out.insert(out.end(), in.begin() + static_cast<long>(at), in.end()); break; }
        bool exif = kind == 0xE1 || kind == 0xED;
        if (!exif && !(kind == 0xE2 && p.profile.empty())) out.insert(out.end(), in.begin() + static_cast<long>(at), in.begin() + static_cast<long>(std::min(at + n, in.size())));
        at += n;
    }
    return out;
}

static Bytes write_bmp(const Picture &p) {
    const Format &f = *p.format;
    bool masks = !strcmp(f.name, "16bppBGR565"), v5 = f.alpha() && f.kind != Indexed;
    size_t row = (stride_of(f, p.width) + 3) & ~size_t(3), colors = f.kind == Indexed ? std::min<size_t>(p.colors.size(), 1u << f.depth) : 0, header = v5 ? 124 : 40, at = 14 + header + 4 * colors + (masks ? 12 : 0);
    Bytes b = { 'B', 'M' };
    add4(b, static_cast<uint32_t>(at + row * p.height)); add4(b, 0); add4(b, static_cast<uint32_t>(at));
    add4(b, static_cast<uint32_t>(header)); add4(b, p.width); add4(b, p.height); add2(b, 1); add2(b, f.bits); add4(b, masks || v5 ? 3 : 0); add4(b, static_cast<uint32_t>(row * p.height));
    add4(b, static_cast<uint32_t>(lrint((p.x > 0 ? p.x : 96) / 0.0254))); add4(b, static_cast<uint32_t>(lrint((p.y > 0 ? p.y : 96) / 0.0254))); add4(b, static_cast<uint32_t>(colors)); add4(b, 0);
    if (v5) { for (uint32_t m : { 0xFF0000u, 0xFF00u, 0xFFu, 0xFF000000u, 0x73524742u }) add4(b, m); b.resize(14 + 108); add4(b, 4); b.resize(14 + 124); }
    if (masks) for (uint32_t m : { 0xF800u, 0x7E0u, 0x1Fu }) add4(b, m);
    for (size_t i = 0; i < colors; i++) add4(b, p.colors[i] & 0xFFFFFF);
    b.resize(at + row * p.height);
    for (size_t y = 0; y < p.height; y++) memcpy(&b[at + (p.height - 1 - y) * row], &p.pixels[y * p.stride], stride_of(f, p.width));
    return b;
}

Bytes write_gif(const Gif &g) {
    Bytes b = { 'G', 'I', 'F', '8', '9', 'a' };
    auto bits_for = [](size_t n) { int bits = 0; while ((2u << bits) < n && bits < 7) bits++; return bits; };
    auto table = [&](const std::vector<uint32_t> &c) { for (size_t i = 0; i < 2u << bits_for(c.size()); i++) for (int s : { 16, 8, 0 }) b.push_back(i < c.size() ? static_cast<uint8_t>(c[i] >> s) : 0); };
    add2(b, g.width); add2(b, g.height);
    b.push_back(static_cast<uint8_t>(0x70 | (g.colors.empty() ? 0 : 0x80 | bits_for(g.colors.size())))); b.push_back(g.background); b.push_back(g.aspect);
    if (!g.colors.empty()) table(g.colors);
    if (!g.application.empty()) { b.push_back(0x21); b.push_back(0xFF); b.push_back(static_cast<uint8_t>(g.application.size())); b.insert(b.end(), g.application.begin(), g.application.end()); b.insert(b.end(), g.application_data.begin(), g.application_data.end()); size_t k = 0; while (k < g.application_data.size() && g.application_data[k]) k += 1 + size_t(g.application_data[k]); if (k >= g.application_data.size()) b.push_back(0); }
    auto blocks = [&](const uint8_t *at, size_t n) { for (size_t i = 0; i < n; i += 255) { size_t k = std::min<size_t>(255, n - i); b.push_back(static_cast<uint8_t>(k)); b.insert(b.end(), at + i, at + i + k); } b.push_back(0); };
    if (!g.comment.empty()) { b.push_back(0x21); b.push_back(0xFE); blocks(reinterpret_cast<const uint8_t *>(g.comment.data()), g.comment.size()); }
    for (auto &f : g.frames) {
        if (f.control) { for (int v : { 0x21, 0xF9, 4, f.disposal << 2 | (f.input ? 2 : 0) | (f.transparency ? 1 : 0) }) b.push_back(static_cast<uint8_t>(v)); add2(b, f.delay); b.push_back(f.transparent); b.push_back(0); }
        b.push_back(0x2C);
        add2(b, f.left); add2(b, f.top); add2(b, f.width); add2(b, f.height);
        b.push_back(static_cast<uint8_t>(f.colors.empty() ? 0 : 0x80 | bits_for(f.colors.size())));
        if (!f.colors.empty()) table(f.colors);
        unsigned least = std::max(2, bits_for((f.colors.empty() ? g.colors : f.colors).size()) + 1), clear = 1u << least, count = clear + 2, size = least + 1, held = 0;
        b.push_back(static_cast<uint8_t>(least));
        Bytes data;
        uint32_t bits = 0;
        auto put = [&](unsigned code) { bits |= code << held; held += size; while (held >= 8) { data.push_back(static_cast<uint8_t>(bits)); bits >>= 8; held -= 8; } };
        // For each code and value after it, the code of both: 0 for none.
        std::vector<uint16_t> next(4096 * 256);
        put(clear);
        if (!f.pixels.empty()) {
            unsigned now = f.pixels[0] & (clear - 1);
            for (size_t i = 1; i < f.pixels.size(); i++) {
                unsigned v = f.pixels[i] & (clear - 1);
                if (unsigned k = next[now << 8 | v]) { now = k; continue; }
                put(now);
                if (count < 4096) { next[now << 8 | v] = static_cast<uint16_t>(count); if (count++ == 1u << size) size++; }
                else { put(clear); std::fill(next.begin(), next.end(), 0); count = clear + 2; size = least + 1; }
                now = v;
            }
            put(now);
            // The reader's table is one behind.
            if (count == 1u << size && size < 12) size++;
        }
        put(clear + 1);
        if (held) data.push_back(static_cast<uint8_t>(bits));
        blocks(data.data(), data.size());
    }
    b.push_back(0x3B);
    return b;
}

class Encoder;
class FrameEncode final : public Object<IWICBitmapFrameEncode> {
    Ref<Encoder> encoder;
    const Codec &codec;
    std::shared_ptr<Picture> p;
    std::mutex lock;
    UINT written = 0;
    int state = 0;              // 1 after Initialize, 2 after Commit
    std::vector<uint32_t> *global;
    HRESULT ready() {
        if (state != 1) return state ? WINCODEC_ERR_WRONGSTATE : WINCODEC_ERR_NOTINITIALIZED;
        if (!p->format) p->format = nearest(codec, *format_of("32bppBGRA"), p->alpha_header);
        if (!p->width || !p->height) return WINCODEC_ERR_WRONGSTATE;
        if (p->pixels.empty()) {
            p->stride = (stride_of(*p->format, p->width) + 3) & ~size_t(3);
            p->pixels.resize(p->stride * p->height);
        }
        return S_OK;
    }
    void *other(const GUID &iid) override { no_interface("IWICBitmapFrameEncode", iid); return nullptr; }
public:
    FrameEncode(Encoder *e, const Codec &c, std::shared_ptr<Picture> p, std::vector<uint32_t> *global);
    ~FrameEncode() override;
    HRESULT Initialize(IPropertyBag2 *bag) override {
        std::lock_guard hold(lock);
        if (state) return WINCODEC_ERR_WRONGSTATE;
        uint64_t v = 0;
        if (option(bag, "ImageQuality", VT_R4, v) || (!strcmp(codec.name, "TIFF") && option(bag, "CompressionQuality", VT_R4, v))) p->quality = std::clamp(real(v), 0.f, 1.f);
        if (option(bag, "TiffCompressionMethod", VT_UI1, v)) p->compression = static_cast<int>(v & 255);
        if (option(bag, "EnableV5Header32bppBGRA", VT_BOOL, v)) p->alpha_header = (v & 0xFFFF) != 0;
        state = 1;
        return S_OK;
    }
    HRESULT SetSize(UINT w, UINT h) override {
        std::lock_guard hold(lock);
        if (state != 1 || !p->pixels.empty()) return state ? WINCODEC_ERR_WRONGSTATE : WINCODEC_ERR_NOTINITIALIZED;
        if (!w || !h || w > 0x7FFFFFFF || h > 0x7FFFFFFF) return E_INVALIDARG;
        p->width = w; p->height = h;
        return S_OK;
    }
    HRESULT SetResolution(double x, double y) override {
        std::lock_guard hold(lock);
        if (state != 1) return state ? WINCODEC_ERR_WRONGSTATE : WINCODEC_ERR_NOTINITIALIZED;
        p->x = x; p->y = y;
        return S_OK;
    }
    HRESULT SetPixelFormat(GUID *f) override {
        std::lock_guard hold(lock);
        if (!f) return E_INVALIDARG;
        if (state != 1 || !p->pixels.empty()) return state ? WINCODEC_ERR_WRONGSTATE : WINCODEC_ERR_NOTINITIALIZED;
        const Format *w = format_of(*f);
        p->format = nearest(codec, w && w->kind != Unknown ? *w : *format_of("32bppBGRA"), p->alpha_header);
        *f = p->format->id;
        return S_OK;
    }
    HRESULT SetColorContexts(UINT count, mbi::in<IWICColorContext *, mbi::times(1)> contexts) override {
        std::lock_guard hold(lock);
        if (state != 1) return state ? WINCODEC_ERR_WRONGSTATE : WINCODEC_ERR_NOTINITIALIZED;
        for (UINT i = 0; i < count; i++) {
            auto *c = contexts ? contexts.to[i] : nullptr;
            if (!c) return E_INVALIDARG;
            UINT type = 0, n = 0;
            if (c->GetType(&type) < 0 || type != 1 || c->GetProfileBytes(0, nullptr, &n) < 0) continue;
            p->profile.resize(n);
            c->GetProfileBytes(n, p->profile.data(), &n);
        }
        return S_OK;
    }
    HRESULT SetPalette(IWICPalette *c) override {
        std::lock_guard hold(lock);
        if (!c) return E_INVALIDARG;
        if (state != 1) return state ? WINCODEC_ERR_WRONGSTATE : WINCODEC_ERR_NOTINITIALIZED;
        p->colors = colors_of(c);
        return S_OK;
    }
    HRESULT SetThumbnail(IWICBitmapSource *) override { MISSING("IWICBitmapFrameEncode::SetThumbnail"); return WINCODEC_ERR_UNSUPPORTEDOPERATION; }
    HRESULT WritePixels(UINT lines, UINT stride, UINT size, const BYTE *from) override {
        std::lock_guard hold(lock);
        if (!from) return E_INVALIDARG;
        if (HRESULT r = ready(); r < 0) return r;
        size_t row = stride_of(*p->format, p->width);
        if (stride < row || !lines) return E_INVALIDARG;
        if (static_cast<uint64_t>(stride) * (lines - 1) + row > size) return WINCODEC_ERR_INSUFFICIENTBUFFER;
        if (static_cast<uint64_t>(written) + lines > p->height) return WINCODEC_ERR_CODECTOOMANYSCANLINES;
        if (p->format->kind == Indexed && p->colors.empty() && global->empty()) return WINCODEC_ERR_PALETTEUNAVAILABLE;
        for (UINT y = 0; y < lines; y++) memcpy(&p->pixels[(written + y) * p->stride], from + static_cast<size_t>(y) * stride, row);
        written += lines;
        return S_OK;
    }
    HRESULT WriteSource(IWICBitmapSource *source, const WICRect *part) override {
        std::lock_guard hold(lock);
        if (!source) return E_INVALIDARG;
        if (state != 1) return state ? WINCODEC_ERR_WRONGSTATE : WINCODEC_ERR_NOTINITIALIZED;
        UINT w = 0, h = 0;
        GUID id;
        if (HRESULT r = source->GetSize(&w, &h); r < 0) return r;
        if (HRESULT r = source->GetPixelFormat(&id); r < 0) return r;
        const Format *f = format_of(id);
        if (!f) return WINCODEC_ERR_UNSUPPORTEDPIXELFORMAT;
        WICRect all = part && part->Width > 0 && part->Height > 0 ? *part : WICRect{ 0, 0, static_cast<int32_t>(w), static_cast<int32_t>(h) };
        if (all.X < 0 || all.Y < 0 || static_cast<int64_t>(all.X) + all.Width > w || static_cast<int64_t>(all.Y) + all.Height > h) return E_INVALIDARG;
        if (!p->width) { p->width = static_cast<UINT>(all.Width); p->height = static_cast<UINT>(all.Height); }
        if (static_cast<UINT>(all.Width) != p->width) return WINCODEC_ERR_SOURCERECTDOESNOTMATCHDIMENSIONS;
        if (static_cast<uint64_t>(written) + static_cast<uint64_t>(all.Height) > p->height) return WINCODEC_ERR_SOURCERECTDOESNOTMATCHDIMENSIONS;
        if (!p->format) p->format = nearest(codec, *f, p->alpha_header);
        double x, y;
        if (p->x <= 0 && source->GetResolution(&x, &y) >= 0 && x > 0 && y > 0) { p->x = x; p->y = y; }
        Ref<IWICBitmapSource> from = Ref<IWICBitmapSource>::share(source);
        Ref<IWICPalette> palette(new_palette(!p->colors.empty() ? p->colors : *global));
        bool none = p->colors.empty() && global->empty();
        if (p->format->kind == Indexed && none) {
            if (f->kind != Indexed || source->CopyPalette(palette.get()) < 0)
                if (HRESULT r = palette->InitializeFromBitmap(source, 1u << p->format->depth, f->alpha()); r < 0) return r;
            p->colors = colors_of(palette.get());
        }
        if (f != p->format) {
            Ref<IWICFormatConverter> c(new_converter());
            if (HRESULT r = c->Initialize(source, p->format->id, p->format->kind == Indexed ? 8 : 0, palette.get(), 50, 0); r < 0) return r;
            from = Ref<IWICBitmapSource>(c.give());
        }
        if (HRESULT r = ready(); r < 0) return r;
        size_t size = p->stride * static_cast<size_t>(all.Height);
        if (HRESULT r = from->CopyPixels(&all, static_cast<UINT>(p->stride), static_cast<UINT>(size), { &p->pixels[written * p->stride] }); r < 0) return r;
        written += static_cast<UINT>(all.Height);
        return S_OK;
    }
    HRESULT Commit() override;
    HRESULT GetMetadataQueryWriter(IWICMetadataQueryWriter **out) override {
        if (!out) return E_INVALIDARG;
        *out = nullptr;
        if (!state) return WINCODEC_ERR_NOTINITIALIZED;
        if (!strcmp(codec.name, "BMP")) return WINCODEC_ERR_UNSUPPORTEDOPERATION;
        *out = new_query_writer(p->data);
        return S_OK;
    }
};

class Encoder final : public Object<IWICBitmapEncoder> {
    friend class FrameEncode;
    const Codec &codec;
    std::mutex lock;
    Ref<IStream> stream;
    std::vector<std::shared_ptr<Picture>> frames;
    std::vector<uint32_t> colors;
    std::shared_ptr<Metadata> data = std::make_shared<Metadata>();
    bool open = false, done = false;    // whether a frame isn't finished, and whether all is
    void *other(const GUID &iid) override { no_interface("IWICBitmapEncoder", iid); return nullptr; }
    Gif gif() {
        Gif g;
        auto of = [](const Metadata &m, const char16_t *q, uint64_t otherwise) { auto *v = find(m.values, q); return v ? v->number : otherwise; };
        for (auto &p : frames) {
            GifFrame f{};
            f.left = static_cast<uint16_t>(of(*p->data, u"/imgdesc/Left", 0)); f.top = static_cast<uint16_t>(of(*p->data, u"/imgdesc/Top", 0));
            f.width = static_cast<uint16_t>(p->width); f.height = static_cast<uint16_t>(p->height);
            f.colors = p->colors;
            f.control = find(p->data->values, u"/grctlext") != nullptr;
            f.delay = static_cast<uint16_t>(of(*p->data, u"/grctlext/Delay", 0)); f.disposal = of(*p->data, u"/grctlext/Disposal", 0) & 7; f.input = of(*p->data, u"/grctlext/UserInputFlag", 0) & 0xFFFF;
            f.transparency = of(*p->data, u"/grctlext/TransparencyFlag", 0) & 0xFFFF; f.transparent = static_cast<uint8_t>(of(*p->data, u"/grctlext/TransparentColorIndex", 0));
            auto &c = f.colors.empty() ? colors : f.colors;
            for (size_t i = 0; i < c.size() && !f.transparency; i++) if (c[i] >> 24 == 0) { f.control = f.transparency = true; f.transparent = static_cast<uint8_t>(i); }
            for (size_t y = 0; y < p->height; y++) f.pixels.insert(f.pixels.end(), p->pixels.begin() + static_cast<long>(y * p->stride), p->pixels.begin() + static_cast<long>(y * p->stride + p->width));
            g.width = std::max(g.width, static_cast<uint16_t>(f.left + f.width)); g.height = std::max(g.height, static_cast<uint16_t>(f.top + f.height));
            g.frames.push_back(std::move(f));
        }
        if (uint64_t w = of(*data, u"/logscrdesc/Width", 0)) g.width = static_cast<uint16_t>(w);
        if (uint64_t h = of(*data, u"/logscrdesc/Height", 0)) g.height = static_cast<uint16_t>(h);
        g.background = static_cast<uint8_t>(of(*data, u"/logscrdesc/BackgroundColorIndex", 0));
        g.colors = colors;
        if (auto *a = find(data->values, u"/appext/Application")) g.application = a->bytes;
        if (auto *a = find(data->values, u"/appext/Data")) g.application_data = a->bytes;
        if (auto *a = find(data->values, u"/commentext/TextEntry")) g.comment.assign(a->bytes.begin(), a->bytes.end());
        return g;
    }
public:
    explicit Encoder(const Codec &c) : codec(c) { data->container = c.container; }
    HRESULT Initialize(IStream *s, UINT) override {
        if (!s) return E_INVALIDARG;
        std::lock_guard hold(lock);
        if (stream) return WINCODEC_ERR_WRONGSTATE;
        stream = Ref<IStream>::share(s);
        return S_OK;
    }
    HRESULT GetContainerFormat(GUID *f) override { if (!f) return E_INVALIDARG; *f = codec.container; return S_OK; }
    HRESULT GetEncoderInfo(IWICBitmapEncoderInfo **out) override {
        if (!out) return E_INVALIDARG;
        IWICComponentInfo *i = nullptr;
        HRESULT r = component(codec.encoder, &i);
        *out = static_cast<IWICBitmapEncoderInfo *>(i);
        return r;
    }
    HRESULT SetColorContexts(UINT, mbi::in<IWICColorContext *, mbi::times(1)> ) override { return WINCODEC_ERR_UNSUPPORTEDOPERATION; }
    HRESULT SetPalette(IWICPalette *p) override {
        if (!p) return E_INVALIDARG;
        std::lock_guard hold(lock);
        if (!stream) return WINCODEC_ERR_NOTINITIALIZED;
        if (strcmp(codec.name, "GIF")) return WINCODEC_ERR_UNSUPPORTEDOPERATION;
        colors = colors_of(p);
        return S_OK;
    }
    HRESULT SetThumbnail(IWICBitmapSource *) override { return WINCODEC_ERR_UNSUPPORTEDOPERATION; }
    HRESULT SetPreview(IWICBitmapSource *) override { return WINCODEC_ERR_UNSUPPORTEDOPERATION; }
    HRESULT CreateNewFrame(IWICBitmapFrameEncode **out, IPropertyBag2 **options) override {
        if (!out) return E_INVALIDARG;
        *out = nullptr;
        if (options) *options = nullptr;
        std::lock_guard hold(lock);
        if (!stream) return WINCODEC_ERR_NOTINITIALIZED;
        if (open || done) return WINCODEC_ERR_WRONGSTATE;
        if (!frames.empty() && !codec.frames) return WINCODEC_ERR_UNSUPPORTEDOPERATION;
        auto p = std::make_shared<Picture>();
        p->data->container = codec.container;
        open = true;
        *out = new FrameEncode(this, codec, p, &colors);
        if (options) *options = new Options(codec);
        return S_OK;
    }
    HRESULT Commit() override {
        std::lock_guard hold(lock);
        if (!stream) return WINCODEC_ERR_NOTINITIALIZED;
        if (open || done) return WINCODEC_ERR_WRONGSTATE;
        if (frames.empty()) return WINCODEC_ERR_FRAMEMISSING;
        Bytes b;
        std::string n = codec.name;
        if (n == "BMP") b = write_bmp(*frames[0]);
        else if (n == "GIF") b = write_gif(gif());
        else if (!write_images(codec, frames, b)) return WINCODEC_ERR_INTERNALERROR;
        if (n == "PNG") b = finish_png(b, *frames[0]);
        if (n == "JPEG") b = finish_jpeg(b, *frames[0]);
        HRESULT r = write_all(stream.get(), b.data(), b.size());
        if (r >= 0) done = true;
        return r;
    }
    HRESULT GetMetadataQueryWriter(IWICMetadataQueryWriter **out) override {
        if (!out) return E_INVALIDARG;
        *out = nullptr;
        if (!stream) return WINCODEC_ERR_NOTINITIALIZED;
        if (strcmp(codec.name, "GIF")) return WINCODEC_ERR_UNSUPPORTEDOPERATION;
        *out = new_query_writer(data);
        return S_OK;
    }
};
FrameEncode::FrameEncode(Encoder *e, const Codec &c, std::shared_ptr<Picture> p, std::vector<uint32_t> *global) : encoder(Ref<Encoder>::share(e)), codec(c), p(std::move(p)), global(global) {}
FrameEncode::~FrameEncode() { if (state != 2) { std::lock_guard hold(encoder->lock); encoder->open = false; } }
HRESULT FrameEncode::Commit() {
    std::lock_guard hold(lock);
    if (state != 1) return state ? WINCODEC_ERR_WRONGSTATE : WINCODEC_ERR_NOTINITIALIZED;
    if (p->pixels.empty() || written != p->height) return WINCODEC_ERR_WRONGSTATE;
    if (p->format->kind == Indexed && !strcmp(codec.name, "GIF") && p->colors == *global) p->colors.clear();
    state = 2;
    std::lock_guard all(encoder->lock);
    encoder->frames.push_back(p);
    encoder->open = false;
    return S_OK;
}
IWICBitmapEncoder *new_encoder(const Codec &c) { return new Encoder(c); }

} // namespace wic
