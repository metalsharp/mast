// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// windowscodecs.dll's pixel formats, the conversions between them, and palettes. From Microsoft's documentation of the
// native pixel formats and of WICBitmapPaletteType.
//
// What has integers for its channels is sRGB, and what has fixed point or floats is scRGB, which is linear: a conversion
// between the two goes through sRGB's curve.
#include "wic.hpp"
#include <algorithm>
#include <cmath>
#include <mutex>

namespace wic {

static constexpr GUID base(uint8_t n) { return { 0x6FDDC324, 0x4E03, 0x4BFE, { 0xB1, 0x85, 0x3D, 0x77, 0x76, 0x8D, 0xC9, n } }; }
static constexpr GUID own(const char *t) { return mbi::guid_of(t); }

const Format formats[] = {
    { base(0x00), "DontCare", 0, 0, Unknown, None, 0, nullptr, false },
    { base(0x01), "1bppIndexed", 1, 1, Indexed, None, 1, "i", false },
    { base(0x02), "2bppIndexed", 2, 1, Indexed, None, 2, "i", false },
    { base(0x03), "4bppIndexed", 4, 1, Indexed, None, 4, "i", false },
    { base(0x04), "8bppIndexed", 8, 1, Indexed, None, 8, "i", false },
    { base(0x05), "BlackWhite", 1, 1, Gray, Integer, 1, "y", false },
    { base(0x06), "2bppGray", 2, 1, Gray, Integer, 2, "y", false },
    { base(0x07), "4bppGray", 4, 1, Gray, Integer, 4, "y", false },
    { base(0x08), "8bppGray", 8, 1, Gray, Integer, 8, "y", false },
    { own("E6CD0116-EEBA-4161-AA85-27DD9FB3A895"), "8bppAlpha", 8, 1, Alpha, Integer, 8, "a", false },
    { base(0x09), "16bppBGR555", 16, 3, Color, Integer, 0, "bgrx", false },
    { base(0x0A), "16bppBGR565", 16, 3, Color, Integer, 0, "bgr", false },
    { own("05EC7C2B-F1E6-4961-AD46-E1CC810A87D2"), "16bppBGRA5551", 16, 4, Color, Integer, 0, "bgra", false },
    { base(0x0B), "16bppGray", 16, 1, Gray, Integer, 16, "y", false },
    { base(0x0C), "24bppBGR", 24, 3, Color, Integer, 8, "bgr", false },
    { base(0x0D), "24bppRGB", 24, 3, Color, Integer, 8, "rgb", false },
    { base(0x0E), "32bppBGR", 32, 3, Color, Integer, 8, "bgrx", false },
    { base(0x0F), "32bppBGRA", 32, 4, Color, Integer, 8, "bgra", false },
    { base(0x10), "32bppPBGRA", 32, 4, Color, Integer, 8, "bgra", true },
    { base(0x11), "32bppGrayFloat", 32, 1, Gray, Float, 32, "y", false },
    { own("D98C6B95-3EFE-47D6-BB25-EB1748AB0CF1"), "32bppRGB", 32, 3, Color, Integer, 8, "rgbx", false },
    { own("F5C7AD2D-6A8D-43DD-A7A8-A29935261AE9"), "32bppRGBA", 32, 4, Color, Integer, 8, "rgba", false },
    { own("3CC4A650-A527-4D37-A916-3142C7EBEDBA"), "32bppPRGBA", 32, 4, Color, Integer, 8, "rgba", true },
    { base(0x15), "48bppRGB", 48, 3, Color, Integer, 16, "rgb", false },
    { own("E605A384-B468-46CE-BB2E-36F180E64313"), "48bppBGR", 48, 3, Color, Integer, 16, "bgr", false },
    { own("A1182111-186D-4D42-BC6A-9C8303A8DFF9"), "64bppRGB", 64, 3, Color, Integer, 16, "rgbx", false },
    { base(0x16), "64bppRGBA", 64, 4, Color, Integer, 16, "rgba", false },
    { own("1562FF7C-D352-46F9-979E-42976B792246"), "64bppBGRA", 64, 4, Color, Integer, 16, "bgra", false },
    { base(0x17), "64bppPRGBA", 64, 4, Color, Integer, 16, "rgba", true },
    { own("8C518E8E-A4EC-468B-AE70-C9A35A9C5530"), "64bppPBGRA", 64, 4, Color, Integer, 16, "bgra", true },
    { base(0x13), "16bppGrayFixedPoint", 16, 1, Gray, Fixed, 16, "y", false },
    { base(0x14), "32bppBGR101010", 32, 3, Color, Integer, 0, "bgrx", false },
    { base(0x12), "48bppRGBFixedPoint", 48, 3, Color, Fixed, 16, "rgb", false },
    { own("49CA140E-CAB6-493B-9DDF-60187C37532A"), "48bppBGRFixedPoint", 48, 3, Color, Fixed, 16, "bgr", false },
    { base(0x18), "96bppRGBFixedPoint", 96, 3, Color, Fixed, 32, "rgb", false },
    { own("E3FED78F-E8DB-4ACF-84C1-E97F6136B327"), "96bppRGBFloat", 96, 3, Color, Float, 32, "rgb", false },
    { base(0x19), "128bppRGBAFloat", 128, 4, Color, Float, 32, "rgba", false },
    { base(0x1A), "128bppPRGBAFloat", 128, 4, Color, Float, 32, "rgba", true },
    { base(0x1B), "128bppRGBFloat", 128, 3, Color, Float, 32, "rgbx", false },
    { base(0x1C), "32bppCMYK", 32, 4, Cmyk, Integer, 8, "cmyk", false },
    { base(0x1D), "64bppRGBAFixedPoint", 64, 4, Color, Fixed, 16, "rgba", false },
    { own("356DE33C-54D2-4A23-BB04-9B7BF9B1D42D"), "64bppBGRAFixedPoint", 64, 4, Color, Fixed, 16, "bgra", false },
    { base(0x40), "64bppRGBFixedPoint", 64, 3, Color, Fixed, 16, "rgbx", false },
    { base(0x1E), "128bppRGBAFixedPoint", 128, 4, Color, Fixed, 32, "rgba", false },
    { base(0x41), "128bppRGBFixedPoint", 128, 3, Color, Fixed, 32, "rgbx", false },
    { base(0x3A), "64bppRGBAHalf", 64, 4, Color, Half, 16, "rgba", false },
    { own("58AD26C2-C623-4D9D-B320-387E49F8C442"), "64bppPRGBAHalf", 64, 4, Color, Half, 16, "rgba", true },
    { base(0x42), "64bppRGBHalf", 64, 3, Color, Half, 16, "rgbx", false },
    { base(0x3B), "48bppRGBHalf", 48, 3, Color, Half, 16, "rgb", false },
    { base(0x3D), "32bppRGBE", 32, 4, Color, Exponent, 8, "rgbe", false },
    { base(0x3E), "16bppGrayHalf", 16, 1, Gray, Half, 16, "y", false },
    { base(0x3F), "32bppGrayFixedPoint", 32, 1, Gray, Fixed, 32, "y", false },
    { own("25238D72-FCF9-4522-B514-5578E5AD55E0"), "32bppRGBA1010102", 32, 4, Color, Integer, 0, "rgba", false },
    { own("00DE6B9A-C101-434B-B502-D0165EE1122C"), "32bppRGBA1010102XR", 32, 4, Color, Integer, 0, "rgba", false },
    { own("604E1BB5-8A3C-4B65-B11C-BC0B8DD75B7F"), "32bppR10G10B10A2", 32, 4, Color, Integer, 0, "rgba", false },
    { own("9C215C5D-1ACC-4F0E-A4BC-70FB3AE8FD28"), "32bppR10G10B10A2HDR10", 32, 4, Color, Integer, 0, "rgba", false },
    { base(0x1F), "64bppCMYK", 64, 4, Cmyk, Integer, 16, "cmyk", false },
};
const size_t format_count = sizeof formats / sizeof *formats;
const Format *format_of(const GUID &id) { for (auto &f : formats) if (f.id == id) return &f; return nullptr; }
const Format *format_of(const char *name) { for (auto &f : formats) if (!strcmp(f.name, name)) return &f; return nullptr; }

float to_linear(float v) {
    if (v <= 0) return v < 0 ? -to_linear(-v) : 0;
    return v <= 0.04045f ? v / 12.92f : powf((v + 0.055f) / 1.055f, 2.4f);
}
float to_srgb(float v) {
    if (v <= 0) return v < 0 ? -to_srgb(-v) : 0;
    return v <= 0.0031308f ? v * 12.92f : 1.055f * powf(v, 1 / 2.4f) - 0.055f;
}

static float bits_at(uint32_t v, int at, int n) { return static_cast<float>(v >> at & ((1u << n) - 1)) / static_cast<float>((1u << n) - 1); }
static uint32_t bits_of(float v, int at, int n) { return static_cast<uint32_t>(lrintf(std::clamp(v, 0.f, 1.f) * static_cast<float>((1u << n) - 1))) << at; }
#if defined(__x86_64__)
using half = _Float16;      // which can be passed there
#else
using half = __fp16;
#endif
template <class T> static T get(const uint8_t *at) { T v; memcpy(&v, at, sizeof v); return v; }
template <class T> static void put(uint8_t *at, T v) { memcpy(at, &v, sizeof v); }

// One channel of 8 bits or more.
static float channel(const Format &f, const uint8_t *at) {
    switch (f.number) {
    case Integer: return f.depth == 8 ? static_cast<float>(*at) / 255.f : static_cast<float>(get<uint16_t>(at)) / 65535.f;
    case Fixed: return f.depth == 16 ? static_cast<float>(get<int16_t>(at)) / 8192.f : static_cast<float>(static_cast<double>(get<int32_t>(at)) / 16777216.);
    case Half: return static_cast<float>(get<half>(at));
    default: return get<float>(at);
    }
}
static void channel_to(const Format &f, uint8_t *at, float v) {
    if (!(v == v)) v = 0;
    switch (f.number) {
    case Integer:
        v = std::clamp(v, 0.f, 1.f);
        if (f.depth == 8) *at = static_cast<uint8_t>(lrintf(v * 255.f)); else put(at, static_cast<uint16_t>(lrintf(v * 65535.f)));
        break;
    case Fixed:
        if (f.depth == 16) put(at, static_cast<int16_t>(lrintf(std::clamp(v * 8192.f, -32768.f, 32767.f))));
        else put(at, static_cast<int32_t>(std::clamp(llrint(static_cast<double>(v) * 16777216.), -2147483648LL, 2147483647LL)));
        break;
    case Half: put(at, static_cast<half>(v)); break;
    default: put(at, v);
    }
}

void unpack(const Format &f, const uint8_t *row, size_t width, float *o, const std::vector<uint32_t> *colors) {
    if (f.kind == Indexed || f.depth < 8) {
        if (f.depth) {
            float most = static_cast<float>((1u << f.depth) - 1);
            for (size_t x = 0; x < width; x++, o += 4) {
                uint32_t v = f.depth == 8 ? row[x] : row[x * f.depth / 8] >> (8 - f.depth - x * f.depth % 8) & ((1u << f.depth) - 1);
                if (f.kind == Indexed) {
                    uint32_t c = colors && v < colors->size() ? (*colors)[v] : 0xFF000000;
                    o[0] = bits_at(c, 16, 8); o[1] = bits_at(c, 8, 8); o[2] = bits_at(c, 0, 8); o[3] = bits_at(c, 24, 8);
                } else { o[0] = o[1] = o[2] = static_cast<float>(v) / most; o[3] = 1; }
            }
            return;
        }
        for (size_t x = 0; x < width; x++, o += 4) {
            uint32_t v = f.bits == 16 ? get<uint16_t>(row + 2 * x) : get<uint32_t>(row + 4 * x);
            o[3] = 1;
            if (f.bits == 32) {
                o[0] = bits_at(v, 0, 10); o[1] = bits_at(v, 10, 10); o[2] = bits_at(v, 20, 10);
                if (f.order[0] == 'b') std::swap(o[0], o[2]); else o[3] = bits_at(v, 30, 2);
            } else if (f.channels == 3 && f.order[3] == 0) { o[2] = bits_at(v, 0, 5); o[1] = bits_at(v, 5, 6); o[0] = bits_at(v, 11, 5); }
            else { o[2] = bits_at(v, 0, 5); o[1] = bits_at(v, 5, 5); o[0] = bits_at(v, 10, 5); if (f.channels == 4) o[3] = bits_at(v, 15, 1); }
        }
        return;
    }
    size_t each = f.bits / 8, step = f.depth / 8;
    if (f.number == Exponent) {
        for (size_t x = 0; x < width; x++, row += 4, o += 4) { float e = row[3] ? ldexpf(1, row[3] - 136) : 0; for (int i = 0; i < 3; i++) o[i] = row[i] * e; o[3] = 1; }
        return;
    }
    if (f.kind == Gray || f.kind == Alpha) {
        for (size_t x = 0; x < width; x++, row += each, o += 4) {
            float v = channel(f, row);
            if (f.kind == Gray) { o[0] = o[1] = o[2] = v; o[3] = 1; } else { o[0] = o[1] = o[2] = 0; o[3] = v; }
        }
        return;
    }
    if (f.kind == Cmyk) {
        for (size_t x = 0; x < width; x++, row += each, o += 4) { float k = 1 - channel(f, row + 3 * step); for (size_t i = 0; i < 3; i++) o[i] = (1 - channel(f, row + i * step)) * k; o[3] = 1; }
        return;
    }
    size_t red = f.order[0] == 'b' ? 2 * step : 0, blue = 2 * step - red;
    bool alpha = f.order[3] == 'a';
    for (size_t x = 0; x < width; x++, row += each, o += 4) {
        o[0] = channel(f, row + red); o[1] = channel(f, row + step); o[2] = channel(f, row + blue);
        o[3] = alpha ? channel(f, row + 3 * step) : 1;
        if (f.premultiplied && o[3] != 1) { float k = o[3] > 0 ? 1 / o[3] : 0; o[0] *= k; o[1] *= k; o[2] *= k; }
    }
}

static float luminance(const float *c) { return 0.2126f * c[0] + 0.7152f * c[1] + 0.0722f * c[2]; }

void pack(const Format &f, const float *in, size_t width, uint8_t *row) {
    if (f.kind == Gray && f.depth < 8) {
        memset(row, 0, stride_of(f, width));
        for (size_t x = 0; x < width; x++, in += 4) row[x * f.depth / 8] |= static_cast<uint8_t>(bits_of(luminance(in), 0, f.depth) << (8 - f.depth - x * f.depth % 8));
        return;
    }
    if (!f.depth) {
        for (size_t x = 0; x < width; x++, in += 4) {
            if (f.bits == 32) {
                float r = in[0], b = in[2];
                if (f.order[0] == 'b') std::swap(r, b);
                put(row + 4 * x, bits_of(r, 0, 10) | bits_of(in[1], 10, 10) | bits_of(b, 20, 10) | bits_of(f.order[3] == 'a' ? in[3] : 0, 30, 2));
            } else if (f.channels == 3 && f.order[3] == 0) put(row + 2 * x, static_cast<uint16_t>(bits_of(in[2], 0, 5) | bits_of(in[1], 5, 6) | bits_of(in[0], 11, 5)));
            else put(row + 2 * x, static_cast<uint16_t>(bits_of(in[2], 0, 5) | bits_of(in[1], 5, 5) | bits_of(in[0], 10, 5) | (f.channels == 4 ? bits_of(in[3], 15, 1) : 0)));
        }
        return;
    }
    size_t each = f.bits / 8, step = f.depth / 8;
    if (f.number == Exponent) {
        for (size_t x = 0; x < width; x++, row += 4, in += 4) {
            float most = std::max({ in[0], in[1], in[2] });
            int e = 0;
            if (!(most > 1e-32f)) { put(row, 0u); continue; }
            float k = frexpf(most, &e) * 256 / most;
            for (int i = 0; i < 3; i++) row[i] = static_cast<uint8_t>(std::max(in[i], 0.f) * k);
            row[3] = static_cast<uint8_t>(e + 128);
        }
        return;
    }
    if (f.kind == Gray || f.kind == Alpha) { for (size_t x = 0; x < width; x++, row += each, in += 4) channel_to(f, row, f.kind == Gray ? luminance(in) : in[3]); return; }
    if (f.kind == Cmyk) {
        for (size_t x = 0; x < width; x++, row += each, in += 4) {
            float most = std::clamp(std::max({ in[0], in[1], in[2] }), 0.f, 1.f);
            for (size_t i = 0; i < 3; i++) channel_to(f, row + i * step, most > 0 ? 1 - in[i] / most : 0);
            channel_to(f, row + 3 * step, 1 - most);
        }
        return;
    }
    size_t red = f.order[0] == 'b' ? 2 * step : 0, blue = 2 * step - red;
    char fourth = f.order[3];
    for (size_t x = 0; x < width; x++, row += each, in += 4) {
        float a = f.premultiplied ? std::clamp(in[3], 0.f, 1.f) : 1;
        channel_to(f, row + red, in[0] * a); channel_to(f, row + step, in[1] * a); channel_to(f, row + blue, in[2] * a);
        if (fourth == 'a') channel_to(f, row + 3 * step, in[3]);
        else if (fourth == 'x') channel_to(f, row + 3 * step, f.number == Integer ? 1.f : 0.f);
    }
}

bool can_convert(const Format &from, const Format &to) { return from.kind != Unknown && to.kind != Unknown; }

static bool plain(const Format &f) { return f.kind == Color && f.number == Integer && f.depth == 8; }

// Formats of 8 bits for each of red, green and blue, without a float.
static void bytes(const Format &from, const Format &to, const uint8_t *in, uint8_t *out, size_t width) {
    size_t a = from.bits / 8, b = to.bits / 8;
    bool swap = from.order[0] != to.order[0], had = from.order[3] == 'a', has = to.order[3] == 'a';
    for (size_t x = 0; x < width; x++, in += a, out += b) {
        uint32_t c0 = in[0], c1 = in[1], c2 = in[2], alpha = had ? in[3] : 255;
        if (from.premultiplied != to.premultiplied && had && alpha != 255) {
            // What loses its alpha keeps its color as it is without it.
            if (to.premultiplied) { c0 = (c0 * alpha + 127) / 255; c1 = (c1 * alpha + 127) / 255; c2 = (c2 * alpha + 127) / 255; }
            else if (alpha) { c0 = std::min(255u, (c0 * 255 + alpha / 2) / alpha); c1 = std::min(255u, (c1 * 255 + alpha / 2) / alpha); c2 = std::min(255u, (c2 * 255 + alpha / 2) / alpha); }
            else c0 = c1 = c2 = 0;
        }
        out[swap ? 2 : 0] = static_cast<uint8_t>(c0);
        out[1] = static_cast<uint8_t>(c1);
        out[swap ? 0 : 2] = static_cast<uint8_t>(c2);
        if (b == 4) out[3] = static_cast<uint8_t>(has ? alpha : 255);
    }
}

static size_t nearest(const std::vector<uint32_t> &colors, const float *c, float threshold) {
    size_t best = 0;
    float least = 1e9f;
    bool clear = c[3] * 100 < threshold;
    for (size_t i = 0; i < colors.size(); i++) {
        uint32_t k = colors[i];
        float a = bits_at(k, 24, 8);
        if (clear && a == 0) return i;
        if (!clear && a == 0) continue;
        float r = bits_at(k, 16, 8) - c[0], g = bits_at(k, 8, 8) - c[1], b = bits_at(k, 0, 8) - c[2], d = r * r + g * g + b * b;
        if (d < least) { least = d; best = i; }
    }
    return best;
}
// How much a dither moves a pixel, from -0.5 to 0.5: Bayer's matrix of 4, 8 or 16 pixels.
static float ordered(size_t x, size_t y, int size) {
    uint32_t v = 0;
    for (int bit = 1; bit < size; bit <<= 1) v = v << 2 | ((x ^ y) & static_cast<size_t>(bit) ? 2u : 0u) | (y & static_cast<size_t>(bit) ? 1u : 0u);
    return (static_cast<float>(v) + 0.5f) / static_cast<float>(size * size) - 0.5f;
}

void convert(const Conversion &c, const uint8_t *in, size_t in_stride, uint8_t *out, size_t out_stride, size_t width, size_t height, size_t first_row) {
    const Format &from = *c.from, &to = *c.to;
    size_t row = stride_of(to, width);
    if (&from == &to && (from.kind != Indexed || !c.to_colors || !c.from_colors || *c.to_colors == *c.from_colors)) { for (size_t y = 0; y < height; y++) memmove(out + y * out_stride, in + y * in_stride, row); return; }
    if (plain(from) && plain(to)) {
        in_parts(height, 1 + 100000 / (width + 1), [&](size_t a, size_t b) { for (size_t y = a; y < b; y++) bytes(from, to, in + y * in_stride, out + y * out_stride, width); });
        return;
    }
    bool indexed = to.kind == Indexed, few = indexed || (to.kind == Gray && to.depth < 8), diffused = few && c.dither == 8;
    static const std::vector<uint32_t> black_white = { 0xFF000000, 0xFFFFFFFF };
    const std::vector<uint32_t> &colors = indexed && c.to_colors && !c.to_colors->empty() ? *c.to_colors : black_white;
    float spread = indexed ? 1 / std::max(1.f, cbrtf(static_cast<float>(colors.size())) - 1) : 1.f / static_cast<float>(1 << to.depth);
    int matrix = c.dither == 1 ? 4 : c.dither == 3 ? 16 : 8;
    std::vector<float> error;
    if (diffused) error.assign(2 * 4 * (width + 2), 0);
    auto work = [&](size_t a, size_t b) {
        std::vector<float> line(4 * width);
        for (size_t y = a; y < b; y++) {
            unpack(from, in + y * in_stride, width, line.data(), c.from_colors);
            if (from.linear() != to.linear()) for (size_t x = 0; x < width; x++) for (size_t i = 0; i < 3; i++) line[4 * x + i] = to.linear() ? to_linear(line[4 * x + i]) : to_srgb(line[4 * x + i]);
            uint8_t *at = out + y * out_stride;
            if (!few) { pack(to, line.data(), width, at); continue; }
            memset(at, 0, row);
            // The errors that this row gets, and those of the next.
            float *now = diffused ? error.data() + 4 * (width + 2) * (y & 1) + 4 : nullptr, *next = diffused ? error.data() + 4 * (width + 2) * (~y & 1) + 4 : nullptr;
            if (diffused) std::fill(next - 4, next + 4 * (width + 1), 0.f);
            for (size_t x = 0; x < width; x++) {
                float *p = &line[4 * x], v[4] = { p[0], p[1], p[2], p[3] };
                if (!indexed) v[0] = v[1] = v[2] = luminance(p);
                if (diffused) for (int i = 0; i < 3; i++) v[i] += now[4 * x + static_cast<size_t>(i)];
                else if (c.dither) for (int i = 0; i < 3; i++) v[i] += ordered(x, y + first_row, matrix) * spread;
                size_t n;
                float got[3];
                if (indexed) { n = nearest(colors, v, static_cast<float>(c.threshold)); for (int i = 0; i < 3; i++) got[i] = bits_at(colors[n], 16 - 8 * i, 8); }
                else { n = bits_of(v[0], 0, to.depth); got[0] = got[1] = got[2] = static_cast<float>(n) / static_cast<float>((1 << to.depth) - 1); }
                if (diffused && p[3] > 0) for (size_t i = 0; i < 3; i++) {
                    float e = v[i] - got[i];
                    now[4 * (x + 1) + i] += e * 7 / 16;
                    next[4 * x + i - 4] += e * 3 / 16;
                    next[4 * x + i] += e * 5 / 16;
                    next[4 * (x + 1) + i] += e / 16;
                }
                n &= (1u << to.depth) - 1;
                at[x * to.depth / 8] |= static_cast<uint8_t>(n << (8 - to.depth - x * to.depth % 8));
            }
        }
    };
    if (diffused) work(0, height); else in_parts(height, 1 + (few ? 4000 : 30000) / (width + 1), work);
}

// Palettes.

std::vector<uint32_t> predefined(UINT type, bool transparent) {
    std::vector<uint32_t> c;
    auto cube = [&](uint32_t r, uint32_t g, uint32_t b) {
        for (uint32_t i = 0; i < r; i++) for (uint32_t j = 0; j < g; j++) for (uint32_t k = 0; k < b; k++)
            c.push_back(0xFF000000 | i * 255 / (r - 1) << 16 | j * 255 / (g - 1) << 8 | k * 255 / (b - 1));
        // The sixteen colors of the system.
        for (uint32_t s : { 0x000000u, 0x800000u, 0x008000u, 0x808000u, 0x000080u, 0x800080u, 0x008080u, 0xC0C0C0u, 0x808080u, 0xFF0000u, 0x00FF00u, 0xFFFF00u, 0x0000FFu, 0xFF00FFu, 0x00FFFFu, 0xFFFFFFu })
            if (c.size() < 256 && std::find(c.begin(), c.end(), 0xFF000000 | s) == c.end()) c.push_back(0xFF000000 | s);
    };
    auto grays = [&](uint32_t n) { for (uint32_t i = 0; i < n; i++) c.push_back(0xFF000000 | i * 255 / (n - 1) * 0x10101); };
    switch (type) {
    case 2: c = { 0xFF000000, 0xFFFFFFFF }; break;
    case 3: cube(2, 2, 2); break;
    case 4: cube(3, 3, 3); break;
    case 5: cube(4, 4, 4); break;
    case 6: cube(5, 5, 5); break;
    case 7: cube(6, 6, 6); break;
    case 8: cube(6, 7, 6); break;
    case 9: cube(8, 8, 4); break;
    case 10: grays(4); break;
    case 11: grays(16); break;
    case 12: grays(256); break;
    default: return c;
    }
    if (transparent) { if (c.size() < 256) c.push_back(0); else c.back() = 0; }
    return c;
}

// The colors that stand for all of an image's: its boxes of colors are cut in two at their middle until there are enough.
static std::vector<uint32_t> cut(std::vector<uint32_t> &all, size_t count) {
    struct Box { size_t from, to; int widest; uint32_t width; };
    auto look = [&](size_t from, size_t to) {
        Box b = { from, to, 0, 0 };
        for (int shift : { 0, 8, 16 }) {
            uint32_t low = 255, high = 0;
            for (size_t i = from; i < to; i++) { uint32_t v = all[i] >> shift & 255; low = std::min(low, v); high = std::max(high, v); }
            if (high - low > b.width) { b.width = high - low; b.widest = shift; }
        }
        return b;
    };
    std::vector<Box> boxes;
    if (!all.empty()) boxes.push_back(look(0, all.size()));
    while (boxes.size() < count) {
        auto b = std::max_element(boxes.begin(), boxes.end(), [](auto &x, auto &y) { return x.width * std::min<size_t>(x.to - x.from, 4096) < y.width * std::min<size_t>(y.to - y.from, 4096); });
        if (b == boxes.end() || !b->width) break;
        Box was = *b;
        std::sort(all.begin() + static_cast<long>(was.from), all.begin() + static_cast<long>(was.to), [&](uint32_t x, uint32_t y) { return (x >> was.widest & 255) < (y >> was.widest & 255); });
        size_t middle = (was.from + was.to) / 2;
        // Equal values stay together.
        while (middle < was.to && (all[middle] >> was.widest & 255) == (all[middle - 1] >> was.widest & 255)) middle++;
        if (middle == was.to) { middle = (was.from + was.to) / 2; while (middle > was.from + 1 && (all[middle] >> was.widest & 255) == (all[middle - 1] >> was.widest & 255)) middle--; }
        *b = look(was.from, middle);
        boxes.push_back(look(middle, was.to));
    }
    std::vector<uint32_t> out;
    for (auto &b : boxes) {
        uint64_t sum[3] = {}, n = b.to - b.from;
        for (size_t i = b.from; i < b.to; i++) for (int k = 0; k < 3; k++) sum[k] += all[i] >> 8 * k & 255;
        out.push_back(0xFF000000 | static_cast<uint32_t>((sum[2] + n / 2) / n) << 16 | static_cast<uint32_t>((sum[1] + n / 2) / n) << 8 | static_cast<uint32_t>((sum[0] + n / 2) / n));
    }
    return out;
}

class Palette final : public Object<IWICPalette> {
    std::mutex lock;
    std::vector<uint32_t> colors;
    UINT type = 0;
    bool made = false;
    HRESULT set(std::vector<uint32_t> c, UINT t) {
        std::lock_guard hold(lock);
        colors = std::move(c);
        type = t;
        made = true;
        return S_OK;
    }
    template <class F> HRESULT all(BOOL *out, F each) {
        if (!out) return E_INVALIDARG;
        std::lock_guard hold(lock);
        if (!made) { *out = 0; return WINCODEC_ERR_NOTINITIALIZED; }
        *out = each();
        return S_OK;
    }
public:
    Palette() = default;
    explicit Palette(const std::vector<uint32_t> &c) : colors(c), made(true) {}
    HRESULT InitializePredefined(UINT t, BOOL transparent) override {
        auto c = predefined(t, transparent != 0);
        return c.empty() ? E_INVALIDARG : set(std::move(c), t);
    }
    HRESULT InitializeCustom(const UINT *c, UINT count) override {
        if (!c || !count || count > 256) return E_INVALIDARG;
        return set({ c, c + count }, 0);
    }
    HRESULT InitializeFromBitmap(IWICBitmapSource *source, UINT count, BOOL transparent) override {
        if (!source || count < 2 || count > 256) return E_INVALIDARG;
        IWICBitmapSource *same = nullptr;
        if (HRESULT r = converted(source, format_of("32bppBGRA")->id, &same); r < 0) return r;
        Ref<IWICBitmapSource> hold(same);
        Bytes b;
        UINT stride, w, h;
        if (HRESULT r = all_pixels(same, nullptr, b, stride, w, h); r < 0) return r;
        std::vector<uint32_t> seen;
        bool clear = false;
        size_t step = std::max<size_t>(1, static_cast<size_t>(w) * h / 500000);
        for (size_t i = 0; i < static_cast<size_t>(w) * h; i += step) {
            auto v = get<uint32_t>(b.data() + 4 * i);
            if (v >> 24 < 128) clear = true; else seen.push_back(v | 0xFF000000);
        }
        bool last = transparent && clear;
        auto c = cut(seen, last ? count - 1 : count);
        if (last || c.empty()) c.push_back(c.empty() && !transparent ? 0xFF000000 : 0);
        return set(std::move(c), 1);
    }
    HRESULT InitializeFromPalette(IWICPalette *other) override {
        if (!other) return E_INVALIDARG;
        UINT n = 0, t = 0;
        if (HRESULT r = other->GetColorCount(&n); r < 0) return r;
        std::vector<uint32_t> c(n);
        if (n) if (HRESULT r = other->GetColors(n, c.data(), &n); r < 0) return r;
        other->GetType(&t);
        return set(std::move(c), t);
    }
    HRESULT GetType(UINT *t) override {
        if (!t) return E_INVALIDARG;
        std::lock_guard hold(lock);
        *t = type;
        return S_OK;
    }
    HRESULT GetColorCount(UINT *n) override {
        if (!n) return E_INVALIDARG;
        std::lock_guard hold(lock);
        *n = static_cast<UINT>(colors.size());
        return S_OK;
    }
    HRESULT GetColors(UINT room, UINT *to, UINT *actual) override {
        if (!to || !actual) return E_INVALIDARG;
        std::lock_guard hold(lock);
        if (!made) return WINCODEC_ERR_NOTINITIALIZED;
        UINT n = std::min(room, static_cast<UINT>(colors.size()));
        memcpy(to, colors.data(), 4 * n);
        *actual = n;
        return S_OK;
    }
    HRESULT IsBlackWhite(BOOL *is) override { return all(is, [&] { return colors.size() == 2 && std::min(colors[0], colors[1]) == 0xFF000000 && std::max(colors[0], colors[1]) == 0xFFFFFFFF; }); }
    HRESULT IsGrayscale(BOOL *is) override { return all(is, [&] { return std::all_of(colors.begin(), colors.end(), [](uint32_t c) { return c >> 24 == 255 && (c >> 16 & 255) == (c & 255) && (c >> 8 & 255) == (c & 255); }); }); }
    HRESULT HasAlpha(BOOL *has) override { return all(has, [&] { return std::any_of(colors.begin(), colors.end(), [](uint32_t c) { return c >> 24 != 255; }); }); }
};
IWICPalette *new_palette(const std::vector<uint32_t> &colors) { return colors.empty() ? new Palette : new Palette(colors); }

std::vector<uint32_t> colors_of(IWICPalette *p) {
    UINT n = 0;
    if (!p || p->GetColorCount(&n) < 0 || !n) return {};
    std::vector<uint32_t> c(n);
    if (p->GetColors(n, c.data(), &n) < 0) return {};
    c.resize(n);
    return c;
}

} // namespace wic
