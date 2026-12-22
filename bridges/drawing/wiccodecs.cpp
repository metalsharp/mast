// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// windowscodecs.dll's decoders and what describes its components. ImageIO reads the pixels, without a change of their
// colors; the format that a frame says it has, and its metadata, come from the file's own headers, as Windows' decoders
// give them. GIF's frames are read here, since ImageIO puts each over those before it and WIC doesn't.
#include "wicmetadata.hpp"
#include <algorithm>
#include <cmath>
#include <ImageIO/ImageIO.h>
#include <mutex>

namespace wic {

static constexpr GUID g(const char *t) { return mbi::guid_of(t); }
#define SAME(n) "\xFF\xFF\xFF\xFF\xFF\xFF\xFF\xFF\xFF\xFF\xFF\xFF"
const std::vector<Codec> codecs = {
    { g("0AF1D87E-FCFE-4188-BDEB-A7906471CBE3"), g("6B462062-7CBF-400D-9FDB-813DD10F2778"), g("69BE8BB4-D66D-47C8-865A-ED1589433782"), "BMP", "com.microsoft.bmp", "image/bmp", ".bmp,.dib,.rle", false, true, false,
      { { 2, "BM", SAME(2), 0 } }, { "1bppIndexed", "4bppIndexed", "8bppIndexed", "16bppBGR555", "16bppBGR565", "24bppBGR", "32bppBGR", "32bppBGRA" } },
    { g("1B7CFAF4-713F-473C-BBCD-6137425FAEAF"), g("389EA17B-5078-4CDE-B6EF-25C15175C751"), g("27949969-876A-41D7-9447-568F6A35A4DC"), "PNG", "public.png", "image/png", ".png", false, true, false,
      { { 8, "\x89PNG\r\n\x1A\n", SAME(8), 0 } }, { "1bppIndexed", "2bppIndexed", "4bppIndexed", "8bppIndexed", "BlackWhite", "2bppGray", "4bppGray", "8bppGray", "16bppGray", "24bppBGR", "32bppBGRA", "48bppRGB", "64bppRGBA" } },
    { g("A3A860C4-338F-4C17-919A-FBA4B5628F21"), g("C61BFCDF-2E0F-4AAD-A8D7-E06BAFEBCDFE"), GUID_NULL, "ICO", "com.microsoft.ico", "image/ico,image/x-icon", ".ico,.icon", false, true, true,
      { { 4, "\0\0\1\0", SAME(4), 0 }, { 4, "\0\0\2\0", SAME(4), 0 } }, { "32bppBGRA" } },
    { g("19E4A5AA-5662-4FC5-A0C0-1758028E1057"), g("9456A480-E88B-43EA-9E73-0B2D9B71B1CA"), g("1A34F5C1-4A5A-46DC-B644-1F4567E7A676"), "JPEG", "public.jpeg", "image/jpeg,image/jpe,image/jpg", ".jpeg,.jpe,.jpg,.jfif,.exif", false, false, false,
      { { 3, "\xFF\xD8\xFF", SAME(3), 0 } }, { "8bppGray", "24bppBGR", "32bppCMYK" } },
    { g("163BCC30-E2E9-4F0B-961D-A3E9FDB788A3"), g("B54E85D9-FE23-499F-8B88-6ACEA713752B"), g("0131BE10-2001-4C5F-A9B0-CC88FAB64CE8"), "TIFF", "public.tiff", "image/tiff,image/tif", ".tiff,.tif", false, true, true,
      { { 4, "II*\0", SAME(4), 0 }, { 4, "MM\0*", SAME(4), 0 } }, { "1bppIndexed", "4bppIndexed", "8bppIndexed", "BlackWhite", "4bppGray", "8bppGray", "16bppGray", "24bppBGR", "32bppBGRA", "32bppPBGRA", "32bppCMYK", "48bppRGB", "64bppRGBA", "64bppPRGBA", "32bppGrayFloat", "128bppRGBAFloat", "128bppPRGBAFloat" } },
    { g("1F8A5601-7D4D-4CBD-9C82-1BC8D4EEB9A5"), g("381DDA3C-9CE9-4834-A23E-1F98F8FC52BE"), g("114F5598-0B22-40A0-86A1-C83EA495ADBD"), "GIF", "com.compuserve.gif", "image/gif", ".gif", true, true, true,
      { { 6, "GIF87a", SAME(6), 0 }, { 6, "GIF89a", SAME(6), 0 } }, { "8bppIndexed" } },
    { g("E1E62521-6787-405B-A339-500715B5763F"), g("E9A4A80A-44FE-4DE4-8971-7150B10A5199"), g("0DBECEC1-9EB3-4860-9C6F-DDBE86634575"), "HEIF", "public.heic", "image/heic,image/heif,image/avif", ".heic,.heif,.hif,.avif,.heics,.avci", false, false, true,
      { { 8, "ftypheic", SAME(8), 4 }, { 8, "ftypmif1", SAME(8), 4 }, { 8, "ftypavif", SAME(8), 4 }, { 8, "ftyphevc", SAME(8), 4 } }, { "24bppBGR", "32bppBGRA" } },
    { g("E094B0E2-67F2-45B3-B0EA-115337CA7CF3"), g("7693E886-51C9-4070-8419-9F70738EC8FA"), GUID_NULL, "WEBP", "org.webmproject.webp", "image/webp", ".webp", true, false, true,
      { { 12, "RIFF\0\0\0\0WEBP", "\xFF\xFF\xFF\xFF\0\0\0\0\xFF\xFF\xFF\xFF", 0 } }, { "24bppBGR", "32bppBGRA" } },
};
#undef SAME
const Codec *codec_of(const GUID &container) { for (auto &c : codecs) if (c.container == container) return &c; return nullptr; }
const Codec *codec_for(const uint8_t *head, size_t size) {
    for (auto &c : codecs) for (auto &p : c.patterns) {
        if (!p.size || size < static_cast<size_t>(p.at + p.size)) continue;
        bool same = true;
        for (int i = 0; i < p.size && same; i++) same = ((head[p.at + i] ^ static_cast<uint8_t>(p.bytes[i])) & static_cast<uint8_t>(p.mask[i])) == 0;
        if (same) return &c;
    }
    return nullptr;
}

static uint32_t big4(const uint8_t *p) { return static_cast<uint32_t>(p[0]) << 24 | static_cast<uint32_t>(p[1]) << 16 | static_cast<uint32_t>(p[2]) << 8 | p[3]; }
static uint32_t big2(const uint8_t *p) { return static_cast<uint32_t>(p[0]) << 8 | p[1]; }
static uint32_t little4(const uint8_t *p) { return static_cast<uint32_t>(p[3]) << 24 | static_cast<uint32_t>(p[2]) << 16 | static_cast<uint32_t>(p[1]) << 8 | p[0]; }
static uint16_t little2(const uint8_t *p) { return static_cast<uint16_t>(p[1] << 8 | p[0]); }
static Value block(Values &&v) { Value b; b.type = VT_UNKNOWN; b.below = std::move(v); return b; }

// GIF.

bool read_gif(const Bytes &in, Gif &out) {
    size_t at = 6, end = in.size();
    if (end < 13 || memcmp(in.data(), "GIF", 3)) return false;
    out.version.assign(reinterpret_cast<const char *>(in.data()), 6);
    out.width = little2(&in[6]); out.height = little2(&in[8]); out.flags = in[10]; out.background = in[11]; out.aspect = in[12];
    at = 13;
    auto table = [&](int bits, std::vector<uint32_t> &colors) {
        for (int i = 0; i < 2 << bits && at + 3 <= end; i++, at += 3) colors.push_back(0xFF000000 | static_cast<uint32_t>(in[at]) << 16 | static_cast<uint32_t>(in[at + 1]) << 8 | in[at + 2]);
    };
    auto blocks = [&](Bytes &to) { while (at < end) { size_t n = in[at++]; if (!n) break; n = std::min(n, end - at); to.insert(to.end(), in.begin() + static_cast<long>(at), in.begin() + static_cast<long>(at + n)); at += n; } };
    if (out.flags & 0x80) table(out.flags & 7, out.colors);
    GifFrame next{};
    while (at < end) {
        uint8_t kind = in[at++];
        if (kind == 0x3B) break;
        if (kind == 0x21 && at < end) {
            uint8_t label = in[at++];
            Bytes b;
            if (label == 0xFF && at < end) {
                size_t n = std::min<size_t>(in[at], end - at - 1);
                Bytes name(in.begin() + static_cast<long>(at) + 1, in.begin() + static_cast<long>(at + 1 + n));
                at += 1 + n;
                size_t from = at;
                blocks(b);
                if (out.application.empty()) {
                    // WIC gives the data with its blocks' sizes, as in the file.
                    out.application = name;
                    out.application_data.assign(in.begin() + static_cast<long>(from), in.begin() + static_cast<long>(at));
                }
                continue;
            }
            blocks(b);
            if (label == 0xF9 && b.size() >= 4) {
                next.control = true;
                next.disposal = b[0] >> 2 & 7; next.input = b[0] >> 1 & 1; next.transparency = b[0] & 1; next.delay = little2(&b[1]); next.transparent = b[3];
            } else if (label == 0xFE && out.comment.empty()) out.comment.assign(b.begin(), b.end());
            continue;
        }
        if (kind != 0x2C || at + 9 > end) { if (kind) break; continue; }
        GifFrame f = std::move(next);
        next = {};
        f.left = little2(&in[at]); f.top = little2(&in[at + 2]); f.width = little2(&in[at + 4]); f.height = little2(&in[at + 6]);
        uint8_t flags = in[at + 8];
        at += 9;
        f.interlaced = flags & 0x40; f.sorted = flags >> 5 & 1; f.bits = flags & 7;
        if (flags & 0x80) { f.own_colors = true; table(flags & 7, f.colors); }
        if (at >= end) break;
        unsigned least = in[at++];
        Bytes data;
        blocks(data);
        size_t all = static_cast<size_t>(f.width) * f.height;
        f.pixels.assign(all, f.transparency ? f.transparent : 0);
        // LZW: a code stands for the string of an earlier one and one more value.
        if (least >= 1 && least <= 11) {
            std::vector<uint16_t> before(4096);
            std::vector<uint8_t> last(4096), stack(4097);
            unsigned clear = 1u << least, stop = clear + 1, count = stop + 1, size = least + 1, old = 0xFFFF, first = 0, held = 0;
            uint32_t bits = 0;
            size_t written = 0;
            for (unsigned i = 0; i < clear; i++) last[i] = static_cast<uint8_t>(i);
            for (size_t i = 0; written < all;) {
                while (held < size && i < data.size()) { bits |= static_cast<uint32_t>(data[i++]) << held; held += 8; }
                if (held < size) break;
                unsigned code = bits & ((1u << size) - 1);
                bits >>= size;
                held -= size;
                if (code == clear) { count = stop + 1; size = least + 1; old = 0xFFFF; continue; }
                if (code == stop) break;
                if (old == 0xFFFF) { if (code >= clear) break; f.pixels[written++] = static_cast<uint8_t>(code); old = first = code; continue; }
                if (code > count) break;
                unsigned was = code;
                size_t n = 0;
                if (code == count) { stack[n++] = static_cast<uint8_t>(first); code = old; }
                while (code > stop && n < 4096) { stack[n++] = last[code]; code = before[code]; }
                first = last[code];
                stack[n++] = static_cast<uint8_t>(first);
                while (n && written < all) f.pixels[written++] = stack[--n];
                if (count < 4096) { before[count] = static_cast<uint16_t>(old); last[count++] = static_cast<uint8_t>(first); if (count == 1u << size && size < 12) size++; }
                old = was;
            }
        }
        if (f.interlaced) {
            Bytes p(all);
            size_t from = 0;
            for (auto [start, step] : { std::pair<size_t, size_t>{ 0, 8 }, { 4, 8 }, { 2, 4 }, { 1, 2 } }) for (size_t y = start; y < f.height; y += step) memcpy(p.data() + y * f.width, f.pixels.data() + from++ * f.width, f.width);
            f.pixels = std::move(p);
        }
        out.frames.push_back(std::move(f));
    }
    return true;
}

// The pixels of an image of ImageIO's as it read them, in the format of ours that they are in.
static bool raw_pixels(CGImageRef image, Bytes &out, size_t &stride, const Format *&format, std::vector<uint32_t> &colors) {
    size_t w = CGImageGetWidth(image), h = CGImageGetHeight(image), bpc = CGImageGetBitsPerComponent(image), bpp = CGImageGetBitsPerPixel(image);
    uint32_t info = CGImageGetBitmapInfo(image), alpha = info & kCGBitmapAlphaInfoMask, order = info & kCGBitmapByteOrderMask;
    bool real = info & kCGBitmapFloatComponents;
    CGColorSpaceRef space = CGImageGetColorSpace(image);
    CGColorSpaceModel model = space ? CGColorSpaceGetModel(space) : kCGColorSpaceModelMonochrome;
    format = nullptr;
    bool has = alpha == kCGImageAlphaLast || alpha == kCGImageAlphaPremultipliedLast || alpha == kCGImageAlphaFirst || alpha == kCGImageAlphaPremultipliedFirst;
    bool times = alpha == kCGImageAlphaPremultipliedLast || alpha == kCGImageAlphaPremultipliedFirst;
    bool first = alpha == kCGImageAlphaFirst || alpha == kCGImageAlphaPremultipliedFirst || alpha == kCGImageAlphaNoneSkipFirst;
    bool swapped = bpc == 16 && order != kCGBitmapByteOrder16Little && (order == kCGBitmapByteOrder16Big || order == 0);
    if (model == kCGColorSpaceModelIndexed && bpp <= 8) {
        format = format_of(bpp == 1 ? "1bppIndexed" : bpp == 2 ? "2bppIndexed" : bpp == 4 ? "4bppIndexed" : "8bppIndexed");
        size_t n = CGColorSpaceGetColorTableCount(space);
        CGColorSpaceRef under = CGColorSpaceGetBaseColorSpace(space);
        size_t each = under ? CGColorSpaceGetNumberOfComponents(under) : 3;
        Bytes table(n * each);
        CGColorSpaceGetColorTable(space, table.data());
        for (size_t i = 0; i < n; i++) { const uint8_t *c = &table[i * each]; colors.push_back(0xFF000000 | static_cast<uint32_t>(c[0]) << 16 | static_cast<uint32_t>(c[each > 2 ? 1 : 0]) << 8 | c[each > 2 ? 2 : 0]); }
    } else if (model == kCGColorSpaceModelMonochrome && !has && bpp == bpc) {
        format = format_of(real ? bpc == 32 ? "32bppGrayFloat" : "16bppGrayHalf" : bpc == 1 ? "BlackWhite" : bpc == 2 ? "2bppGray" : bpc == 4 ? "4bppGray" : bpc == 8 ? "8bppGray" : bpc == 16 ? "16bppGray" : "none");
    } else if (model == kCGColorSpaceModelRGB) {
        if (bpc == 8 && bpp == 24) format = format_of("24bppRGB");
        else if (bpc == 8 && bpp == 32) {
            if (!first && (order == 0 || order == kCGBitmapByteOrder32Big)) format = format_of(!has ? "32bppRGB" : times ? "32bppPRGBA" : "32bppRGBA");
            else if (first && order == kCGBitmapByteOrder32Little) format = format_of(!has ? "32bppBGR" : times ? "32bppPBGRA" : "32bppBGRA");
        } else if (bpc == 16 && !first && !real) format = format_of(bpp == 48 ? "48bppRGB" : !has ? "64bppRGB" : times ? "64bppPRGBA" : "64bppRGBA");
        else if (bpc == 16 && !first && real) format = format_of(bpp == 48 ? "48bppRGBHalf" : !has ? "64bppRGBHalf" : times ? "64bppPRGBAHalf" : "64bppRGBAHalf");
        else if (bpc == 32 && !first && real) format = format_of(bpp == 96 ? "96bppRGBFloat" : !has ? "128bppRGBFloat" : times ? "128bppPRGBAFloat" : "128bppRGBAFloat");
    } else if (model == kCGColorSpaceModelCMYK && bpc == 8 && bpp == 32 && !has) format = format_of("32bppCMYK");
    bool pair = model == kCGColorSpaceModelMonochrome && has && !first && bpp == 2 * bpc && (bpc == 8 || bpc == 16) && !real;
    if (format || pair) {
        CF<CFDataRef> d = CGDataProviderCopyData(CGImageGetDataProvider(image));
        stride = CGImageGetBytesPerRow(image);
        if (!d || !h || static_cast<size_t>(CFDataGetLength(d)) < stride * (h - 1) + (w * bpp + 7) / 8) return false;
        const uint8_t *p = CFDataGetBytePtr(d);
        out.assign(p, p + CFDataGetLength(d));
        out.resize(stride * h);
        if (swapped) for (size_t i = 0; i + 1 < out.size(); i += 2) std::swap(out[i], out[i + 1]);
        if (!pair) return true;
        // Gray with alpha, which no format of WIC's has.
        size_t n = bpc / 8;
        Bytes wide(w * h * 4 * n);
        for (size_t y = 0; y < h; y++) for (size_t x = 0; x < w; x++) for (size_t i = 0; i < 4; i++) memcpy(&wide[(y * w + x) * 4 * n + i * n], &out[y * stride + x * 2 * n + (i == 3 ? n : 0)], n);
        out = std::move(wide);
        stride = w * 4 * n;
        format = format_of(bpc == 8 ? times ? "32bppPRGBA" : "32bppRGBA" : times ? "64bppPRGBA" : "64bppRGBA");
        return true;
    }
    // Any other, drawn.
    format = format_of("32bppPBGRA");
    stride = 4 * w;
    out.assign(stride * h, 0);
    CF<CGColorSpaceRef> srgb = CGColorSpaceCreateWithName(kCGColorSpaceSRGB);
    CF<CGContextRef> c = CGBitmapContextCreate(out.data(), w, h, 8, stride, srgb, static_cast<uint32_t>(kCGImageAlphaPremultipliedFirst) | static_cast<uint32_t>(kCGBitmapByteOrder32Little));
    if (!c) return false;
    CGContextSetBlendMode(c, kCGBlendModeCopy);
    CGContextDrawImage(c, CGRectMake(0, 0, static_cast<double>(w), static_cast<double>(h)), image);
    return true;
}

// The pictures of an icon's file, each as 32bppBGRA. An entry is a PNG or a bitmap without its file header, with twice
// its height, as a mask of one bit for each pixel comes after the colors.
struct Icon { UINT width = 0, height = 0; Bytes pixels; };
static bool read_icon(const uint8_t *at, size_t size, Icon &out) {
    const Format *want = format_of("32bppBGRA");
    if (size > 24 && !memcmp(at, "\x89PNG", 4)) {
        CF<CFDataRef> d = CFDataCreateWithBytesNoCopy(nullptr, at, static_cast<CFIndex>(size), kCFAllocatorNull);
        CF<CGImageSourceRef> source = CGImageSourceCreateWithData(d, nullptr);
        CF<CGImageRef> image = source ? CGImageSourceCreateImageAtIndex(source, 0, nullptr) : nullptr;
        Bytes b;
        size_t stride = 0;
        const Format *f = nullptr;
        std::vector<uint32_t> colors;
        if (!image || !raw_pixels(image, b, stride, f, colors)) return false;
        out.width = static_cast<UINT>(CGImageGetWidth(image)); out.height = static_cast<UINT>(CGImageGetHeight(image));
        out.pixels.resize(4 * static_cast<size_t>(out.width) * out.height);
        convert({ f, want, &colors, nullptr, 0, 0 }, b.data(), stride, out.pixels.data(), 4 * out.width, out.width, out.height);
        return true;
    }
    if (size < 40) return false;
    size_t header = little4(at), w = little4(at + 4), h = little4(at + 8) / 2, bits = little2(at + 14), used = little4(at + 32);
    const char *name = bits == 1 ? "1bppIndexed" : bits == 4 ? "4bppIndexed" : bits == 8 ? "8bppIndexed" : bits == 16 ? "16bppBGR555" : bits == 24 ? "24bppBGR" : bits == 32 ? "32bppBGRA" : nullptr;
    if (!name || header < 40 || !w || !h || w > 4096 || h > 4096) return false;
    const Format *f = format_of(name);
    std::vector<uint32_t> colors;
    size_t from = header, row = (w * bits + 31) / 32 * 4, mask = (w + 31) / 32 * 4;
    if (bits <= 8) for (size_t n = used && used <= 1u << bits ? used : 1u << bits; colors.size() < n; from += 4) { if (from + 4 > size) return false; colors.push_back(0xFF000000 | little4(at + from)); }
    if (from + row * h > size) return false;
    Bytes b(row * h);
    for (size_t y = 0; y < h; y++) memcpy(&b[y * row], at + from + (h - 1 - y) * row, row);
    out.width = static_cast<UINT>(w); out.height = static_cast<UINT>(h);
    out.pixels.resize(4 * w * h);
    convert({ f, want, &colors, nullptr, 0, 0 }, b.data(), row, out.pixels.data(), 4 * w, w, h);
    from += row * h;
    // The mask says what is clear, unless the colors have an alpha of their own.
    bool own = false;
    if (bits == 32) for (size_t i = 3; i < out.pixels.size() && !own; i += 4) own = out.pixels[i];
    if (!own) for (size_t y = 0; y < h; y++) for (size_t x = 0; x < w; x++) {
        size_t k = from + (h - 1 - y) * mask + x / 8;
        out.pixels[4 * (y * w + x) + 3] = k < size && at[k] >> (7 - x % 8) & 1 ? 0 : 255;
    }
    return true;
}

// What a file's headers say of a frame.
struct Head {
    UINT width = 0, height = 0;
    const Format *format = nullptr;
    double x = 96, y = 96;
    std::vector<uint32_t> colors;
    bool profile = false;
    int exif_space = 0;
    std::shared_ptr<Metadata> data = std::make_shared<Metadata>();
    Bytes thumbnail;
};

static Value numbers(std::initializer_list<std::pair<const char16_t *, Value>> list) { Values v; for (auto &p : list) v.emplace_back(p.first, p.second); return block(std::move(v)); }

static void exif(const uint8_t *at, size_t size, Values &into, Head *h) {
    Tiff t;
    if (!t.open(at, size)) return;
    Values ifd;
    uint32_t next = t.read(t.four(4), ifd);
    into.emplace_back(u"ifd", block(std::move(ifd)));
    Values thumb;
    if (next && t.read(next, thumb) == 0 && !thumb.empty()) {
        auto *from = find(thumb, u"/{ushort=513}"), *n = find(thumb, u"/{ushort=514}");
        if (h && from && n && from->number + n->number <= size) h->thumbnail.assign(at + from->number, at + from->number + n->number);
        into.emplace_back(u"thumb", block(std::move(thumb)));
    }
}

static void png_head(const Bytes &in, Head &h) {
    size_t at = 8;
    int type = 0, depth = 0;
    bool clear = false;
    auto &v = h.data->values;
    while (at + 12 <= in.size()) {
        size_t n = big4(&in[at]);
        if (n > in.size() - at - 12) break;
        const uint8_t *d = &in[at + 8];
        std::string kind(reinterpret_cast<const char *>(&in[at + 4]), 4), all(reinterpret_cast<const char *>(d), n);
        size_t zero = all.find('\0');
        if (kind == "IHDR" && n >= 13) { h.width = big4(d); h.height = big4(d + 4); depth = d[8]; type = d[9]; }
        else if (kind == "PLTE") for (size_t i = 0; i + 3 <= n; i += 3) h.colors.push_back(0xFF000000 | static_cast<uint32_t>(d[i]) << 16 | static_cast<uint32_t>(d[i + 1]) << 8 | d[i + 2]);
        else if (kind == "tRNS") { clear = true; if (type == 3) for (size_t i = 0; i < n && i < h.colors.size(); i++) h.colors[i] = (h.colors[i] & 0xFFFFFF) | static_cast<uint32_t>(d[i]) << 24; }
        else if (kind == "pHYs" && n >= 9 && d[8] == 1) { h.x = big4(d) * 0.0254; h.y = big4(d + 4) * 0.0254; }
        else if (kind == "tEXt" && zero != all.npos) v.emplace_back(u"tEXt", numbers({ { (u"{str=" + widen(all.substr(0, zero)) + u"}").c_str(), Value::text(all.substr(zero + 1)) } }));
        else if (kind == "gAMA" && n >= 4) v.emplace_back(u"gAMA", numbers({ { u"ImageGamma", Value::of(VT_UI4, big4(d)) } }));
        else if (kind == "sRGB" && n >= 1) v.emplace_back(u"sRGB", numbers({ { u"RenderingIntent", Value::of(VT_UI1, d[0]) } }));
        else if (kind == "tIME" && n >= 7) v.emplace_back(u"tIME", numbers({ { u"Year", Value::of(VT_UI2, big2(d)) }, { u"Month", Value::of(VT_UI1, d[2]) }, { u"Day", Value::of(VT_UI1, d[3]) }, { u"Hour", Value::of(VT_UI1, d[4]) }, { u"Minute", Value::of(VT_UI1, d[5]) }, { u"Second", Value::of(VT_UI1, d[6]) } }));
        else if (kind == "cHRM" && n >= 32) {
            static const char16_t *names[] = { u"WhitePointX", u"WhitePointY", u"RedX", u"RedY", u"GreenX", u"GreenY", u"BlueX", u"BlueY" };
            Values c;
            for (size_t i = 0; i < 8; i++) c.emplace_back(names[i], Value::of(VT_UI4, big4(d + 4 * i)));
            v.emplace_back(u"cHRM", block(std::move(c)));
        } else if (kind == "bKGD") {
            if (type == 3 && n) v.emplace_back(u"bKGD", numbers({ { u"BackgroundColor", Value::of(VT_UI1, d[0]) } }));
            else if (n == 2) v.emplace_back(u"bKGD", numbers({ { u"BackgroundColor", Value::of(VT_UI2, big2(d)) } }));
            else if (n == 6) { Bytes b(6); for (size_t i = 0; i < 6; i++) b[i] = d[i ^ 1]; v.emplace_back(u"bKGD", numbers({ { u"BackgroundColor", Value::list(VT_UI2, std::move(b)) } })); }
        } else if (kind == "hIST") { Bytes b(n & ~size_t(1)); for (size_t i = 0; i < b.size(); i++) b[i] = d[i ^ 1]; v.emplace_back(u"hIST", numbers({ { u"Frequencies", Value::list(VT_UI2, std::move(b)) } })); }
        else if (kind == "iCCP" && zero != all.npos) {
            h.profile = true;
            Value data;
            data.type = VT_BLOB;
            data.bytes.assign(d + std::min(n, zero + 2), d + n);
            v.emplace_back(u"iCCP", numbers({ { u"ProfileName", Value::text(all.substr(0, zero)) }, { u"ProfileData", data } }));
        } else if (kind == "iTXt" && zero != all.npos && zero + 3 <= n) {
            size_t a = zero + 3, b = all.find('\0', a), c = b == all.npos ? all.npos : all.find('\0', b + 1);
            if (c != all.npos)
                v.emplace_back(u"iTXt", numbers({ { u"Keyword", Value::text(all.substr(0, zero)) }, { u"CompressionFlag", Value::of(VT_UI1, d[zero + 1]) }, { u"LanguageTag", Value::text(all.substr(a, b - a)) },
                    { u"TranslatedKeyword", Value::text(all.substr(b + 1, c - b - 1), true) }, { u"TextEntry", Value::text(all.substr(c + 1), true) } }));
        } else if (kind == "eXIf") exif(d, n, v, &h);
        else if (kind == "IEND") break;
        at += n + 12;
    }
    const char *f = "32bppBGRA";
    if (type == 3) f = depth == 1 ? "1bppIndexed" : depth == 2 ? "2bppIndexed" : depth == 4 ? "4bppIndexed" : "8bppIndexed";
    else if (type == 0 && !clear) f = depth == 1 ? "BlackWhite" : depth == 2 ? "2bppGray" : depth == 4 ? "4bppGray" : depth == 8 ? "8bppGray" : "16bppGray";
    else if (type == 2 && !clear) f = depth == 16 ? "48bppRGB" : "24bppBGR";
    else if (depth == 16) f = "64bppRGBA";
    h.format = format_of(f);
    if (type != 3) h.colors.clear();
}

static void jpeg_head(const Bytes &in, Head &h) {
    size_t at = 2;
    auto &v = h.data->values;
    int parts = 3;
    while (at + 4 <= in.size()) {
        if (in[at] != 0xFF) { at++; continue; }
        uint8_t kind = in[at + 1];
        if (kind == 0xFF || kind == 0 || kind == 1 || (kind >= 0xD0 && kind <= 0xD8)) { at += kind == 0xFF ? 1 : 2; continue; }
        if (kind == 0xD9 || kind == 0xDA) break;
        size_t n = big2(&in[at + 2]);
        if (n < 2 || at + 2 + n > in.size()) break;
        const uint8_t *d = &in[at + 4];
        n -= 2;
        if (kind >= 0xC0 && kind <= 0xCF && kind != 0xC4 && kind != 0xC8 && kind != 0xCC && n >= 6) { h.height = big2(d + 1); h.width = big2(d + 3); parts = d[5]; }
        else if (kind == 0xE0 && n >= 14 && !memcmp(d, "JFIF", 5)) {
            double k = d[7] == 1 ? 1 : d[7] == 2 ? 2.54 : 0, x = big2(d + 8), y = big2(d + 10);
            if (k && x > 0 && y > 0) { h.x = x * k; h.y = y * k; }
            v.emplace_back(u"app0", numbers({ { u"{ushort=0}", Value::of(VT_UI2, big2(d + 5)) }, { u"{ushort=1}", Value::of(VT_UI1, d[7]) }, { u"{ushort=2}", Value::of(VT_UI2, big2(d + 8)) }, { u"{ushort=3}", Value::of(VT_UI2, big2(d + 10)) } }));
        } else if (kind == 0xE1 && n > 6 && !memcmp(d, "Exif\0", 6)) {
            Values app;
            exif(d + 6, n - 6, app, &h);
            if (auto *s = find(app, u"/ifd/exif/{ushort=40961}")) h.exif_space = static_cast<int>(s->number);
            v.emplace_back(u"app1", block(std::move(app)));
        } else if (kind == 0xE2 && n > 14 && !memcmp(d, "ICC_PROFILE", 12)) h.profile = true;
        else if (kind == 0xFE) v.emplace_back(u"com", numbers({ { u"TextEntry", Value::text(std::string(reinterpret_cast<const char *>(d), n)) } }));
        at += n + 4;
    }
    h.format = format_of(parts == 1 ? "8bppGray" : parts == 4 ? "32bppCMYK" : "24bppBGR");
}

static void bmp_head(const Bytes &in, Head &h) {
    if (in.size() < 26) return;
    uint32_t size = little4(&in[14]);
    if (size == 12) { h.width = little2(&in[18]); h.height = little2(&in[20]); }
    else { h.width = static_cast<UINT>(std::abs(static_cast<int32_t>(little4(&in[18])))); h.height = static_cast<UINT>(std::abs(static_cast<int32_t>(little4(&in[22])))); }
    uint32_t bits = size == 12 ? little2(&in[24]) : in.size() > 30 ? little2(&in[28]) : 24, how = size >= 40 && in.size() > 54 ? little4(&in[30]) : 0;
    if (size >= 40 && in.size() > 54) { if (uint32_t x = little4(&in[38])) h.x = x * 0.0254; if (uint32_t y = little4(&in[42])) h.y = y * 0.0254; }
    bool masks = in.size() > 70 && (how == 3 || how == 6), alpha = masks && size >= 56 && little4(&in[66]) == 0xFF000000;
    h.format = format_of(bits == 1 ? "1bppIndexed" : bits == 4 ? "4bppIndexed" : bits == 8 ? "8bppIndexed" : bits == 16 ? masks && little4(&in[58]) == 0x7E0 ? "16bppBGR565" : "16bppBGR555" : bits == 24 ? "24bppBGR" : alpha ? "32bppBGRA" : "32bppBGR");
    if (bits <= 8) {
        size_t each = size == 12 ? 3 : 4, count = size >= 40 && in.size() > 54 && little4(&in[46]) ? little4(&in[46]) : 1u << bits, at = 14 + size;
        for (size_t i = 0; i < std::min<size_t>(count, 1u << bits) && at + each <= in.size(); i++, at += each) h.colors.push_back(0xFF000000 | static_cast<uint32_t>(in[at + 2]) << 16 | static_cast<uint32_t>(in[at + 1]) << 8 | in[at]);
    }
}

// What ImageIO says, for the kinds whose headers aren't read here, and the XMP of all.
static void other_head(CGImageSourceRef source, size_t index, const Codec &c, Head &h) {
    CF<CFDictionaryRef> p = CGImageSourceCopyPropertiesAtIndex(source, index, nullptr);
    if (!p) return;
    auto get = [&](CFStringRef k) { return CFDictionaryGetValue(p, k); };
    if (!h.width) { h.width = static_cast<UINT>(number_of(get(kCGImagePropertyPixelWidth))); h.height = static_cast<UINT>(number_of(get(kCGImagePropertyPixelHeight))); }
    if (!h.format) {
        double x = number_of(get(kCGImagePropertyDPIWidth)), y = number_of(get(kCGImagePropertyDPIHeight));
        if (x > 0 && y > 0) { h.x = x; h.y = y; }
        bool alpha = number_of(get(kCGImagePropertyHasAlpha)) != 0;
        h.format = format_of(alpha || !strcmp(c.name, "ICO") ? "32bppBGRA" : "24bppBGR");
        if (get(kCGImagePropertyOrientation)) h.data->values.emplace_back(u"ifd", numbers({ { u"{ushort=274}", Value::of(VT_UI2, static_cast<uint64_t>(number_of(get(kCGImagePropertyOrientation)))) } }));
    }
    CF<CGImageMetadataRef> m = CGImageSourceCopyMetadataAtIndex(source, index, nullptr);
    if (!m) return;
    __block Values xmp;
    CF<CFDictionaryRef> how = CFDictionaryCreate(nullptr, nullptr, nullptr, 0, &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
    CGImageMetadataEnumerateTagsUsingBlock(m, nullptr, how, ^bool(CFStringRef path, CGImageMetadataTagRef tag) {
        CF<CFTypeRef> v = CGImageMetadataTagCopyValue(tag);
        std::u16string name = text_of(path);
        // What ImageIO made of EXIF is there already.
        if (!v || CFGetTypeID(v) != CFStringGetTypeID() || name.starts_with(u"exif:") || name.starts_with(u"tiff:")) return true;
        xmp.emplace_back(name, Value::text(narrow(text_of(static_cast<CFStringRef>(v.get())).c_str()), true));
        return true;
    });
    if (!xmp.empty()) h.data->values.emplace_back(u"xmp", block(std::move(xmp)));
}

static void tiff_head(const Bytes &in, size_t index, Head &h) {
    Tiff t;
    if (!t.open(in.data(), in.size())) return;
    uint32_t at = t.four(4);
    for (size_t i = 0; i < index && at; i++) { uint32_t n = t.two(at); at = t.four(at + 2 + 12 * static_cast<size_t>(n)); }
    Values ifd;
    t.read(at, ifd);
    auto one = [&](int tag, uint64_t otherwise) { auto *v = find(ifd, u"/" + tag_name(static_cast<uint32_t>(tag))); return !v ? otherwise : v->bytes.empty() ? v->number : v->bytes.size() > 1 ? little2(v->bytes.data()) : v->bytes[0]; };
    auto ratio = [&](int tag) { uint64_t v = one(tag, 0); return v >> 32 ? static_cast<double>(v & 0xFFFFFFFF) / static_cast<double>(v >> 32) : 0; };
    h.width = static_cast<UINT>(one(256, 0)); h.height = static_cast<UINT>(one(257, 0));
    double k = one(296, 2) == 3 ? 2.54 : 1, x = ratio(282) * k, y = ratio(283) * k;
    if (x > 0 && y > 0) { h.x = x; h.y = y; }
    h.profile = find(ifd, u"/{ushort=34675}") != nullptr;
    uint64_t bits = one(258, 1), parts = one(277, 1), kind = one(262, 0), extra = one(338, 0), number = one(339, 1);
    const char *f = nullptr;
    if (kind == 3) f = bits == 1 ? "1bppIndexed" : bits <= 4 ? "4bppIndexed" : "8bppIndexed";
    else if (kind <= 1 && parts == 1) f = number == 3 ? bits == 32 ? "32bppGrayFloat" : "16bppGrayHalf" : bits == 1 ? "BlackWhite" : bits == 2 ? "2bppGray" : bits == 4 ? "4bppGray" : bits == 8 ? "8bppGray" : "16bppGray";
    else if (kind == 5) f = "32bppCMYK";
    else if (kind == 2 && number == 3) f = parts == 3 ? "96bppRGBFloat" : extra == 1 ? "128bppPRGBAFloat" : "128bppRGBAFloat";
    else if (kind == 2) f = bits == 16 ? parts == 3 ? "48bppRGB" : extra == 1 ? "64bppPRGBA" : "64bppRGBA" : parts == 3 ? "24bppBGR" : extra == 1 ? "32bppPBGRA" : "32bppBGRA";
    else f = parts > 3 ? "32bppBGRA" : "24bppBGR";
    h.format = format_of(f);
    h.data->values.emplace_back(u"ifd", block(std::move(ifd)));
}

// A decoder and its frames share the file.
struct File {
    const Codec &codec;
    Bytes bytes;
    CF<CGImageSourceRef> source;
    Gif gif;
    std::vector<Icon> icons;
    std::shared_ptr<Metadata> data = std::make_shared<Metadata>();
    size_t frames = 0;
    explicit File(const Codec &c) : codec(c) {}
};

static HRESULT bitmap_from(const Bytes &file, IWICBitmapSource **out);

class Frame final : public Object<IWICBitmapFrameDecode, IWICBitmapSourceTransform> {
    std::shared_ptr<File> file;
    size_t index;
    Head h;
    std::mutex lock;
    Bytes pixels;
    size_t stride = 0;
    HRESULT decode() {
        std::lock_guard hold(lock);
        if (!pixels.empty()) return S_OK;
        size_t row = (stride_of(*h.format, h.width) + 3) & ~size_t(3);
        if (!file->gif.frames.empty()) {
            auto &f = file->gif.frames[index];
            Bytes b(row * h.height);
            for (size_t y = 0; y < h.height; y++) memcpy(&b[y * row], &f.pixels[y * f.width], f.width);
            pixels = std::move(b);
            stride = row;
            return S_OK;
        }
        if (!file->icons.empty()) { pixels = file->icons[index].pixels; stride = 4 * size_t(h.width); return S_OK; }
        const void *keys[] = { kCGImageSourceShouldCache, kCGImageSourceShouldAllowFloat }, *values[] = { kCFBooleanFalse, kCFBooleanTrue };
        CF<CFDictionaryRef> how = CFDictionaryCreate(nullptr, keys, values, 2, &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
        CF<CGImageRef> image = CGImageSourceCreateImageAtIndex(file->source, index, how);
        if (!image) return WINCODEC_ERR_BADIMAGE;
        Bytes b;
        size_t s = 0;
        const Format *f = nullptr;
        std::vector<uint32_t> colors;
        if (CGImageGetWidth(image) != h.width || CGImageGetHeight(image) != h.height || !raw_pixels(image, b, s, f, colors)) return WINCODEC_ERR_BADIMAGE;
        if (f == h.format && f->kind != Indexed) { pixels = std::move(b); stride = s; return S_OK; }
        Bytes made(row * h.height);
        if (h.format->kind == Indexed && f->kind == Indexed) {
            // The numbers as they are, in as many bits as the file has.
            for (size_t y = 0; y < h.height; y++) for (size_t x = 0; x < h.width; x++) {
                uint32_t v = b[y * s + x * f->bits / 8] >> (8 - f->bits - x * f->bits % 8) & ((1u << f->bits) - 1);
                made[y * row + x * h.format->bits / 8] |= static_cast<uint8_t>((v & ((1u << h.format->bits) - 1)) << (8 - h.format->bits - x * h.format->bits % 8));
            }
        } else convert({ f, h.format, &colors, &h.colors, 0, 0 }, b.data(), s, made.data(), row, h.width, h.height);
        pixels = std::move(made);
        stride = row;
        return S_OK;
    }
    void *other(const GUID &iid) override { no_interface("a frame of a WIC decoder", iid); return nullptr; }
public:
    Frame(std::shared_ptr<File> f, size_t index) : file(std::move(f)), index(index) {}
    HRESULT look() {
        const Codec &c = file->codec;
        h.data->container = c.container;
        if (!file->gif.frames.empty()) {
            auto &f = file->gif.frames[index];
            h.width = f.width; h.height = f.height;
            h.format = format_of("8bppIndexed");
            h.colors = f.own_colors ? f.colors : file->gif.colors;
            if (f.transparency && f.transparent < h.colors.size()) h.colors[f.transparent] &= 0xFFFFFF;
            if (h.colors.empty()) h.colors = { 0xFF000000, 0xFFFFFFFF };
            auto &v = h.data->values;
            auto flag = [](bool b) { return Value::of(VT_BOOL, b ? 0xFFFF : 0); };
            v.emplace_back(u"imgdesc", numbers({ { u"Left", Value::of(VT_UI2, f.left) }, { u"Top", Value::of(VT_UI2, f.top) }, { u"Width", Value::of(VT_UI2, f.width) }, { u"Height", Value::of(VT_UI2, f.height) },
                { u"LocalColorTableFlag", flag(f.own_colors) }, { u"InterlaceFlag", flag(f.interlaced) }, { u"SortFlag", flag(f.sorted) }, { u"LocalColorTableSize", Value::of(VT_UI1, f.bits) } }));
            if (f.control) v.emplace_back(u"grctlext", numbers({ { u"Disposal", Value::of(VT_UI1, f.disposal) }, { u"UserInputFlag", flag(f.input) }, { u"TransparencyFlag", flag(f.transparency) }, { u"Delay", Value::of(VT_UI2, f.delay) }, { u"TransparentColorIndex", Value::of(VT_UI1, f.transparent) } }));
            return S_OK;
        }
        if (!file->icons.empty()) { h.width = file->icons[index].width; h.height = file->icons[index].height; h.format = format_of("32bppBGRA"); return S_OK; }
        std::string name = c.name;
        if (name == "PNG") png_head(file->bytes, h);
        else if (name == "JPEG") jpeg_head(file->bytes, h);
        else if (name == "BMP") bmp_head(file->bytes, h);
        else if (name == "TIFF") tiff_head(file->bytes, index, h);
        other_head(file->source, index, c, h);
        if (name == "TIFF" && h.format && h.format->kind == Indexed) {
            CF<CGImageRef> image = CGImageSourceCreateImageAtIndex(file->source, index, nullptr);
            Bytes b;
            size_t s;
            const Format *f;
            if (image) raw_pixels(image, b, s, f, h.colors);
        }
        return h.width && h.height && h.format ? S_OK : WINCODEC_ERR_BADHEADER;
    }
    HRESULT GetSize(UINT *w, UINT *e) override { if (!w || !e) return E_INVALIDARG; *w = h.width; *e = h.height; return S_OK; }
    HRESULT GetPixelFormat(GUID *f) override { if (!f) return E_INVALIDARG; *f = h.format->id; return S_OK; }
    HRESULT GetResolution(double *x, double *y) override { if (!x || !y) return E_INVALIDARG; *x = h.x; *y = h.y; return S_OK; }
    HRESULT CopyPalette(IWICPalette *p) override {
        if (!p) return E_INVALIDARG;
        return h.format->kind != Indexed || h.colors.empty() ? WINCODEC_ERR_PALETTEUNAVAILABLE : p->InitializeCustom(h.colors.data(), static_cast<UINT>(h.colors.size()));
    }
    HRESULT CopyPixels(const WICRect *part, UINT to_stride, UINT size, mbi::out<BYTE, mbi::times(3)> to) override {
        WICRect r;
        if (HRESULT e = checked(part, h.width, h.height, *h.format, to_stride, size, to, r); e < 0) return e;
        if (HRESULT e = decode(); e < 0) return e;
        size_t bits = h.format->bits;
        for (size_t y = 0; y < static_cast<size_t>(r.Height); y++) {
            const uint8_t *in = &pixels[(static_cast<size_t>(r.Y) + y) * stride];
            uint8_t *out = to + y * to_stride;
            size_t from = static_cast<size_t>(r.X) * bits, n = static_cast<size_t>(r.Width) * bits;
            if (from % 8 == 0) memcpy(out, in + from / 8, (n + 7) / 8);
            else { memset(out, 0, (n + 7) / 8); for (size_t i = 0; i < n; i++) if (in[(from + i) / 8] >> (7 - (from + i) % 8) & 1) out[i / 8] |= static_cast<uint8_t>(0x80 >> i % 8); }
        }
        return S_OK;
    }
    HRESULT GetMetadataQueryReader(IWICMetadataQueryReader **out) override {
        if (!out) return E_INVALIDARG;
        *out = nullptr;
        if (!strcmp(file->codec.name, "BMP") || !strcmp(file->codec.name, "ICO")) return WINCODEC_ERR_UNSUPPORTEDOPERATION;
        *out = new_query_reader(h.data, u"");
        return S_OK;
    }
    HRESULT GetColorContexts(UINT count, mbi::in<IWICColorContext *, mbi::times(1)> contexts, UINT *actual) override {
        if (!actual) return E_INVALIDARG;
        *actual = 0;
        if (h.profile && file->source) {
            *actual = 1;
            if (!contexts || !count) return S_OK;
            CF<CGImageRef> image = CGImageSourceCreateImageAtIndex(file->source, index, nullptr);
            CGColorSpaceRef space = image ? CGImageGetColorSpace(image) : nullptr;
            if (space && CGColorSpaceGetModel(space) == kCGColorSpaceModelIndexed) space = CGColorSpaceGetBaseColorSpace(space);
            CF<CFDataRef> icc = space ? CGColorSpaceCopyICCData(space) : nullptr;
            if (!icc || !contexts.to[0]) return icc ? E_INVALIDARG : WINCODEC_ERR_BADIMAGE;
            return contexts.to[0]->InitializeFromMemory(CFDataGetBytePtr(icc), static_cast<UINT>(CFDataGetLength(icc)));
        }
        if (h.exif_space) {
            *actual = 1;
            if (contexts && count) return contexts.to[0] ? contexts.to[0]->InitializeFromExifColorSpace(static_cast<UINT>(h.exif_space)) : E_INVALIDARG;
        }
        return S_OK;
    }
    HRESULT GetThumbnail(IWICBitmapSource **out) override {
        if (!out) return E_INVALIDARG;
        *out = nullptr;
        return h.thumbnail.empty() || bitmap_from(h.thumbnail, out) < 0 ? WINCODEC_ERR_CODECNOTHUMBNAIL : S_OK;
    }
    // IWICBitmapSourceTransform: the same through the objects that do each.
    HRESULT CopyPixels(const WICRect *part, UINT w, UINT e, const GUID *format, UINT transform, UINT to_stride, UINT size, mbi::out<BYTE, mbi::times(7)> to) override {
        if (!to || !w || !e) return E_INVALIDARG;
        Ref<IWICBitmapSource> at = Ref<IWICBitmapSource>::share(static_cast<IWICBitmapFrameDecode *>(this));
        if (w != h.width || e != h.height) {
            Ref<IWICBitmapScaler> s(new_scaler());
            if (HRESULT r = s->Initialize(at.get(), w, e, Fant); r < 0) return r;
            at = Ref<IWICBitmapSource>(s.give());
        }
        if (format) {
            IWICBitmapSource *c = nullptr;
            if (HRESULT r = converted(at.get(), *format, &c); r < 0) return r;
            at = Ref<IWICBitmapSource>(c);
        }
        if (transform) {
            Ref<IWICBitmapFlipRotator> s(new_rotator());
            if (HRESULT r = s->Initialize(at.get(), transform); r < 0) return r;
            at = Ref<IWICBitmapSource>(s.give());
        }
        return at->CopyPixels(part, to_stride, size, { to.to });
    }
    HRESULT GetClosestSize(UINT *w, UINT *e) override {
        if (!w || !e) return E_INVALIDARG;
        if (!*w || !*e || *w > h.width || *e > h.height) { *w = h.width; *e = h.height; }
        return S_OK;
    }
    HRESULT GetClosestPixelFormat(GUID *f) override { if (!f) return E_INVALIDARG; if (!format_of(*f)) *f = h.format->id; return S_OK; }
    HRESULT DoesSupportTransform(UINT t, BOOL *does) override { if (!does) return E_INVALIDARG; *does = t < 32; return S_OK; }
};

class Decoder final : public Object<IWICBitmapDecoder> {
    const Codec &codec;
    std::mutex lock;
    std::shared_ptr<File> file;
    void *other(const GUID &iid) override { no_interface("IWICBitmapDecoder", iid); return nullptr; }
public:
    explicit Decoder(const Codec &c) : codec(c) {}
    HRESULT QueryCapability(IStream *s, DWORD *what) override {
        if (!s || !what) return E_INVALIDARG;
        uint64_t was = 0;
        s->Seek(0, 1, { &was });
        uint8_t head[32];
        ULONG n = 0;
        s->Read({ head }, sizeof head, { &n });
        s->Seek(static_cast<int64_t>(was), 0, { nullptr });
        if (codec_for(head, n) != &codec) return WINCODEC_ERR_BADIMAGE;
        *what = 2 | (strcmp(codec.name, "BMP") && strcmp(codec.name, "ICO") ? 8u : 0u);       // all of its images, and metadata
        return S_OK;
    }
    HRESULT Initialize(IStream *s, UINT) override {
        if (!s) return E_INVALIDARG;
        std::lock_guard hold(lock);
        if (file) return WINCODEC_ERR_WRONGSTATE;
        auto f = std::make_shared<File>(codec);
        if (HRESULT r = read_all(s, f->bytes); r < 0) return r;
        if (codec_for(f->bytes.data(), f->bytes.size()) != &codec) return WINCODEC_ERR_BADHEADER;
        f->data->container = codec.container;
        if (!strcmp(codec.name, "GIF")) {
            if (!read_gif(f->bytes, f->gif) || f->gif.frames.empty()) return WINCODEC_ERR_BADIMAGE;
            f->frames = f->gif.frames.size();
            auto &g = f->gif;
            auto &v = f->data->values;
            Value signature;
            signature.type = VT_UI1 | VT_VECTOR;
            signature.bytes.assign(g.version.begin(), g.version.end());
            v.emplace_back(u"logscrdesc", numbers({ { u"Signature", signature }, { u"Width", Value::of(VT_UI2, g.width) }, { u"Height", Value::of(VT_UI2, g.height) }, { u"GlobalColorTableFlag", Value::of(VT_BOOL, g.flags & 0x80 ? 0xFFFF : 0) },
                { u"ColorResolution", Value::of(VT_UI1, g.flags >> 4 & 7) }, { u"SortFlag", Value::of(VT_BOOL, g.flags & 8 ? 0xFFFF : 0) }, { u"GlobalColorTableSize", Value::of(VT_UI1, g.flags & 7) }, { u"BackgroundColorIndex", Value::of(VT_UI1, g.background) }, { u"PixelAspectRatio", Value::of(VT_UI1, g.aspect) } }));
            if (!g.application.empty()) v.emplace_back(u"appext", numbers({ { u"Application", Value::list(VT_UI1, Bytes(g.application)) }, { u"Data", Value::list(VT_UI1, Bytes(g.application_data)) } }));
            if (!g.comment.empty()) v.emplace_back(u"commentext", numbers({ { u"TextEntry", Value::text(g.comment) } }));
        } else if (!strcmp(codec.name, "ICO")) {
            const Bytes &b = f->bytes;
            for (size_t i = 0, n = b.size() > 6 ? little2(&b[4]) : 0; i < n && 22 + 16 * i <= b.size(); i++) {
                size_t size = little4(&b[6 + 16 * i + 8]), at = little4(&b[6 + 16 * i + 12]);
                Icon one;
                if (at < b.size() && read_icon(&b[at], std::min(size, b.size() - at), one)) f->icons.push_back(std::move(one));
            }
            f->frames = f->icons.size();
            if (!f->frames) return WINCODEC_ERR_BADIMAGE;
        } else {
            CF<CFDataRef> d = CFDataCreateWithBytesNoCopy(nullptr, f->bytes.data(), static_cast<CFIndex>(f->bytes.size()), kCFAllocatorNull);
            f->source = CGImageSourceCreateWithData(d, nullptr);
            f->frames = f->source ? CGImageSourceGetCount(f->source) : 0;
            if (!f->frames) return WINCODEC_ERR_BADIMAGE;
        }
        file = std::move(f);
        return S_OK;
    }
    HRESULT GetContainerFormat(GUID *f) override { if (!f) return E_INVALIDARG; *f = codec.container; return S_OK; }
    HRESULT GetDecoderInfo(IWICBitmapDecoderInfo **out) override {
        if (!out) return E_INVALIDARG;
        IWICComponentInfo *i = nullptr;
        HRESULT r = component(codec.decoder, &i);
        *out = static_cast<IWICBitmapDecoderInfo *>(i);
        return r;
    }
    HRESULT CopyPalette(IWICPalette *p) override {
        if (!p) return E_INVALIDARG;
        if (!file) return WINCODEC_ERR_NOTINITIALIZED;
        if (file->gif.colors.empty()) return WINCODEC_ERR_PALETTEUNAVAILABLE;
        auto c = file->gif.colors;
        auto &first = file->gif.frames[0];
        if (first.transparency && !first.own_colors && first.transparent < c.size()) c[first.transparent] &= 0xFFFFFF;
        return p->InitializeCustom(c.data(), static_cast<UINT>(c.size()));
    }
    HRESULT GetMetadataQueryReader(IWICMetadataQueryReader **out) override {
        if (!out) return E_INVALIDARG;
        *out = nullptr;
        if (!file) return WINCODEC_ERR_NOTINITIALIZED;
        if (file->gif.frames.empty()) return WINCODEC_ERR_UNSUPPORTEDOPERATION;
        *out = new_query_reader(file->data, u"");
        return S_OK;
    }
    HRESULT GetPreview(IWICBitmapSource **out) override { if (!out) return E_INVALIDARG; *out = nullptr; return WINCODEC_ERR_UNSUPPORTEDOPERATION; }
    HRESULT GetColorContexts(UINT, mbi::in<IWICColorContext *, mbi::times(1)> , UINT *actual) override { if (!actual) return E_INVALIDARG; *actual = 0; return WINCODEC_ERR_UNSUPPORTEDOPERATION; }
    HRESULT GetThumbnail(IWICBitmapSource **out) override { if (!out) return E_INVALIDARG; *out = nullptr; return WINCODEC_ERR_CODECNOTHUMBNAIL; }
    HRESULT GetFrameCount(UINT *n) override { if (!n) return E_INVALIDARG; if (!file) { *n = 0; return WINCODEC_ERR_NOTINITIALIZED; } *n = static_cast<UINT>(file->frames); return S_OK; }
    HRESULT GetFrame(UINT index, IWICBitmapFrameDecode **out) override {
        if (!out) return E_INVALIDARG;
        *out = nullptr;
        if (!file) return WINCODEC_ERR_NOTINITIALIZED;
        if (index >= file->frames) return WINCODEC_ERR_FRAMEMISSING;
        auto *f = new Frame(file, index);
        if (HRESULT r = f->look(); r < 0) { f->Release(); return r; }
        *out = f;
        return S_OK;
    }
};
IWICBitmapDecoder *new_decoder(const Codec &c) { return new Decoder(c); }

static HRESULT bitmap_from(const Bytes &bytes, IWICBitmapSource **out) {
    const Codec *c = codec_for(bytes.data(), bytes.size());
    if (!c) return WINCODEC_ERR_UNKNOWNIMAGEFORMAT;
    Ref<IWICBitmapDecoder> d(new_decoder(*c));
    Ref<IStream> s(memory_stream(std::make_shared<Bytes>(bytes)));
    if (HRESULT r = d->Initialize(s.get(), 0); r < 0) return r;
    IWICBitmapFrameDecode *f = nullptr;
    HRESULT r = d->GetFrame(0, &f);
    *out = f;
    return r;
}

// What describes a component: its names, and for a codec what its files are.
static constexpr GUID converter_id = g("1A3F11DC-B514-4B17-8C5F-2154513852F1"), vendor = g("F0E749CA-EDEF-4589-A73A-EE0E626A2A2B");
template <class I> class Info : public Object<I> {
protected:
    GUID id;
    UINT type;
    std::u16string name;
    static HRESULT list(const std::vector<GUID> &all, UINT room, GUID *to, UINT *actual) {
        if (!actual) return E_INVALIDARG;
        if (!to) { *actual = static_cast<UINT>(all.size()); return S_OK; }
        *actual = std::min(room, static_cast<UINT>(all.size()));
        std::copy_n(all.begin(), *actual, to);
        return S_OK;
    }
    void *other(const GUID &iid) override { no_interface("IWICComponentInfo", iid); return nullptr; }
public:
    Info(const GUID &id, UINT type, std::u16string name) : id(id), type(type), name(std::move(name)) {}
    HRESULT GetComponentType(UINT *t) override { if (!t) return E_INVALIDARG; *t = type; return S_OK; }
    HRESULT GetCLSID(GUID *i) override { if (!i) return E_INVALIDARG; *i = id; return S_OK; }
    HRESULT GetSigningStatus(DWORD *s) override { if (!s) return E_INVALIDARG; *s = 4; return S_OK; }      // a part of the system
    HRESULT GetAuthor(UINT room, WCHAR *to, UINT *actual) override { return give_text(u"Microsoft", room, to, actual); }
    HRESULT GetVendorGUID(GUID *v) override { if (!v) return E_INVALIDARG; *v = vendor; return S_OK; }
    HRESULT GetVersion(UINT room, WCHAR *to, UINT *actual) override { return give_text(u"1.0.0.0", room, to, actual); }
    HRESULT GetSpecVersion(UINT room, WCHAR *to, UINT *actual) override { return give_text(u"1.0.0.0", room, to, actual); }
    HRESULT GetFriendlyName(UINT room, WCHAR *to, UINT *actual) override { return give_text(name, room, to, actual); }
};
template <class I> class CodecInfo : public Info<I> {
protected:
    const Codec &c;
public:
    CodecInfo(const Codec &c, bool encodes) : Info<I>(encodes ? c.encoder : c.decoder, encodes ? 2 : 1, widen(std::string(c.name) + (encodes ? " Encoder" : " Decoder"))), c(c) {}
    HRESULT GetContainerFormat(GUID *f) override { if (!f) return E_INVALIDARG; *f = c.container; return S_OK; }
    HRESULT GetPixelFormats(UINT room, GUID *to, UINT *actual) override { std::vector<GUID> all; for (auto n : c.formats) all.push_back(format_of(n)->id); return this->list(all, room, to, actual); }
    HRESULT GetColorManagementVersion(UINT room, WCHAR *to, UINT *actual) override { return give_text(u"", room, to, actual); }
    HRESULT GetDeviceManufacturer(UINT room, WCHAR *to, UINT *actual) override { return give_text(u"", room, to, actual); }
    HRESULT GetDeviceModels(UINT room, WCHAR *to, UINT *actual) override { return give_text(u"", room, to, actual); }
    HRESULT GetMimeTypes(UINT room, WCHAR *to, UINT *actual) override { return give_text(widen(c.mimes), room, to, actual); }
    HRESULT GetFileExtensions(UINT room, WCHAR *to, UINT *actual) override { return give_text(widen(c.extensions), room, to, actual); }
    HRESULT DoesSupportAnimation(BOOL *does) override { if (!does) return E_INVALIDARG; *does = c.animation; return S_OK; }
    HRESULT DoesSupportChromakey(BOOL *does) override { if (!does) return E_INVALIDARG; *does = !strcmp(c.name, "GIF"); return S_OK; }
    HRESULT DoesSupportLossless(BOOL *does) override { if (!does) return E_INVALIDARG; *does = c.lossless; return S_OK; }
    HRESULT DoesSupportMultiframe(BOOL *does) override { if (!does) return E_INVALIDARG; *does = c.frames; return S_OK; }
    HRESULT MatchesMimeType(const WCHAR *type, BOOL *matches) override {
        if (!type || !matches) return E_INVALIDARG;
        std::string all = "," + std::string(c.mimes) + ",", one = "," + narrow(type) + ",";
        *matches = all.find(one) != all.npos;
        return S_OK;
    }
};
class EncoderInfo final : public CodecInfo<IWICBitmapEncoderInfo> {
public:
    explicit EncoderInfo(const Codec &c) : CodecInfo(c, true) {}
    HRESULT CreateInstance(IWICBitmapEncoder **out) override { if (!out) return E_INVALIDARG; *out = new_encoder(c); return S_OK; }
};
class DecoderInfo final : public CodecInfo<IWICBitmapDecoderInfo> {
public:
    explicit DecoderInfo(const Codec &c) : CodecInfo(c, false) {}
    HRESULT GetPatterns(UINT size, void *to, UINT *count, UINT *actual) override {
        if (!count || !actual) return E_INVALIDARG;
        size_t n = 0, bytes = 0;
        for (auto &p : c.patterns) if (p.size) { n++; bytes += 2 * static_cast<size_t>(p.size); }
        size_t each = host->narrow ? 32 : sizeof(WICBitmapPattern), need = n * each + bytes;
        *count = static_cast<UINT>(n);
        *actual = static_cast<UINT>(need);
        if (!to) return S_OK;
        if (size < need) return WINCODEC_ERR_INSUFFICIENTBUFFER;
        // The bytes come after all of the structures, in the same memory.
        auto *place = static_cast<uint8_t *>(to), *at = place + n * each;
        for (auto &p : c.patterns) if (p.size) {
            memcpy(at, p.bytes, p.size);
            memcpy(at + p.size, p.mask, p.size);
            WICBitmapPattern one = { p.at, p.size, at, at + p.size, 0 };
            if (host->narrow) host->structures_to_program(mbi::structure_name<WICBitmapPattern>, &one, reinterpret_cast<mbi_addr>(place), 1);
            else memcpy(place, &one, sizeof one);
            place += each;
            at += 2 * p.size;
        }
        return S_OK;
    }
    HRESULT MatchesPattern(IStream *s, BOOL *matches) override {
        if (!s || !matches) return E_INVALIDARG;
        uint64_t was = 0;
        if (HRESULT r = s->Seek(0, 1, { &was }); r < 0) return r;
        uint8_t head[32];
        ULONG n = 0;
        HRESULT r = s->Read({ head }, sizeof head, { &n });
        s->Seek(static_cast<int64_t>(was), 0, { nullptr });
        if (r < 0) return r;
        *matches = codec_for(head, n) == &c;
        return S_OK;
    }
    HRESULT CreateInstance(IWICBitmapDecoder **out) override { if (!out) return E_INVALIDARG; *out = new_decoder(c); return S_OK; }
};
class ConverterInfo final : public Info<IWICFormatConverterInfo> {
public:
    ConverterInfo() : Info(converter_id, 8, u"Microsoft Default Format Converter") {}
    HRESULT GetPixelFormats(UINT room, GUID *to, UINT *actual) override { std::vector<GUID> all; for (size_t i = 1; i < format_count; i++) all.push_back(formats[i].id); return list(all, room, to, actual); }
    HRESULT CreateInstance(IWICFormatConverter **out) override { if (!out) return E_INVALIDARG; *out = new_converter(); return S_OK; }
};
class FormatInfo final : public Info<IWICPixelFormatInfo2> {
    const Format &f;
public:
    explicit FormatInfo(const Format &f) : Info(f.id, 0x10, widen(f.name)), f(f) {}
    HRESULT GetFormatGUID(GUID *i) override { if (!i) return E_INVALIDARG; *i = f.id; return S_OK; }
    HRESULT GetColorContext(IWICColorContext **out) override {
        if (!out) return E_INVALIDARG;
        CF<CGColorSpaceRef> space = CGColorSpaceCreateWithName(f.kind == Cmyk ? kCGColorSpaceGenericCMYK : f.linear() ? kCGColorSpaceLinearSRGB : kCGColorSpaceSRGB);
        CF<CFDataRef> icc = space ? CGColorSpaceCopyICCData(space) : nullptr;
        *out = new_color_context();
        return icc ? (*out)->InitializeFromMemory(CFDataGetBytePtr(icc), static_cast<UINT>(CFDataGetLength(icc))) : (*out)->InitializeFromExifColorSpace(1);
    }
    HRESULT GetBitsPerPixel(UINT *n) override { if (!n) return E_INVALIDARG; *n = f.bits; return S_OK; }
    HRESULT GetChannelCount(UINT *n) override { if (!n) return E_INVALIDARG; *n = f.channels; return S_OK; }
    HRESULT GetChannelMask(UINT channel, UINT room, BYTE *mask, UINT *actual) override {
        if (!actual || channel >= f.channels) return E_INVALIDARG;
        *actual = (f.bits + 7u) / 8;
        if (!mask) return S_OK;
        if (room < *actual) return WINCODEC_ERR_INSUFFICIENTBUFFER;
        memset(mask, 0, *actual);
        unsigned from = channel * f.depth, n = f.depth;
        if (!n) {
            static const uint8_t bits555[] = { 5, 5, 5, 1 }, bits565[] = { 5, 6, 5 }, bits10[] = { 10, 10, 10, 2 };
            const uint8_t *b = f.bits == 32 ? bits10 : f.channels == 3 && !f.order[3] ? bits565 : bits555;
            for (unsigned i = 0; i < channel; i++) from += b[i];
            n = b[channel];
        }
        for (unsigned i = from; i < from + n; i++) mask[i / 8] |= static_cast<BYTE>(1 << i % 8);
        return S_OK;
    }
    HRESULT SupportsTransparency(BOOL *does) override { if (!does) return E_INVALIDARG; *does = f.alpha(); return S_OK; }
    HRESULT GetNumericRepresentation(UINT *kind) override {
        if (!kind) return E_INVALIDARG;
        *kind = f.kind == Indexed ? 1 : f.number == Integer ? 2 : f.number == Fixed ? 4 : f.number == None ? 0 : 5;
        return S_OK;
    }
};
HRESULT component(const GUID &id, IWICComponentInfo **out) {
    *out = nullptr;
    if (id == GUID_NULL) return WINCODEC_ERR_COMPONENTNOTFOUND;
    for (auto &c : codecs) {
        if (id == c.decoder) *out = new DecoderInfo(c);
        else if (id == c.encoder) *out = new EncoderInfo(c);
    }
    if (id == converter_id) *out = new ConverterInfo;
    if (!*out) if (auto *f = format_of(id)) *out = new FormatInfo(*f);
    return *out ? S_OK : WINCODEC_ERR_COMPONENTNOTFOUND;
}

} // namespace wic
