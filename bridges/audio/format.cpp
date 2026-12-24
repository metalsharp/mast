// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// What a format of Windows' is to the engine, and samples from one kind to another. The media bridge has this file too.
#include "engine.hpp"
#include <algorithm>
#include <cmath>

namespace audio {

uint32_t default_mask(uint32_t channels) {
    switch (channels) {
        case 1: return 0x4;
        case 2: return 0x3;
        case 3: return 0xB;
        case 4: return 0x33;
        case 5: return 0x37;
        case 6: return 0x3F;
        case 7: return 0x13F;
        case 8: return 0x63F;
        default: return 0;
    }
}
Format read(const WAVEFORMATEX *w) {
    Format f;
    if (!w || !w->nChannels || !w->nSamplesPerSec) return f;
    WORD tag = w->wFormatTag;
    f.channels = w->nChannels;
    f.rate = w->nSamplesPerSec;
    f.mask = default_mask(f.channels);
    if (tag == WAVE_FORMAT_EXTENSIBLE) {
        if (w->cbSize < 22) return f;
        auto *e = reinterpret_cast<const WAVEFORMATEXTENSIBLE *>(w);
        if (e->SubFormat == KSDATAFORMAT_SUBTYPE_PCM) tag = WAVE_FORMAT_PCM;
        else if (e->SubFormat == KSDATAFORMAT_SUBTYPE_IEEE_FLOAT) tag = WAVE_FORMAT_IEEE_FLOAT;
        else return f;
        if (e->dwChannelMask) f.mask = e->dwChannelMask;
    }
    Sample s = Sample::none;
    if (tag == WAVE_FORMAT_PCM)
        s = w->wBitsPerSample == 8 ? Sample::u8 : w->wBitsPerSample == 16 ? Sample::s16 : w->wBitsPerSample == 24 ? Sample::s24 : w->wBitsPerSample == 32 ? Sample::s32 : Sample::none;
    else if (tag == WAVE_FORMAT_IEEE_FLOAT) s = w->wBitsPerSample == 32 ? Sample::f32 : w->wBitsPerSample == 64 ? Sample::f64 : Sample::none;
    f.sample = s;
    if (s != Sample::none && w->nBlockAlign != f.frame()) f.sample = Sample::none;
    return f;
}
WAVEFORMATEXTENSIBLE write(const Format &f) {
    WAVEFORMATEXTENSIBLE e{};
    e.Format.wFormatTag = WAVE_FORMAT_EXTENSIBLE;
    e.Format.nChannels = static_cast<WORD>(f.channels);
    e.Format.nSamplesPerSec = f.rate;
    e.Format.wBitsPerSample = static_cast<WORD>(8 * f.bytes());
    e.Format.nBlockAlign = static_cast<WORD>(f.frame());
    e.Format.nAvgBytesPerSec = f.rate * f.frame();
    e.Format.cbSize = 22;
    e.wValidBitsPerSample = e.Format.wBitsPerSample;
    e.dwChannelMask = f.mask;
    e.SubFormat = f.sample == Sample::f32 || f.sample == Sample::f64 ? KSDATAFORMAT_SUBTYPE_IEEE_FLOAT : KSDATAFORMAT_SUBTYPE_PCM;
    return e;
}

void to_float(Sample from, const void *in, float *out, size_t n) {
    auto *b = static_cast<const uint8_t *>(in);
    switch (from) {
        case Sample::u8: for (size_t i = 0; i < n; i++) out[i] = (static_cast<float>(b[i]) - 128) / 128; break;
        case Sample::s16: { auto *p = static_cast<const int16_t *>(in); for (size_t i = 0; i < n; i++) out[i] = static_cast<float>(p[i]) / 32768; break; }
        case Sample::s24: for (size_t i = 0; i < n; i++) out[i] = static_cast<float>(static_cast<int32_t>(static_cast<uint32_t>(b[3 * i]) << 8 | static_cast<uint32_t>(b[3 * i + 1]) << 16 | static_cast<uint32_t>(b[3 * i + 2]) << 24)) / 2147483648.0f; break;
        case Sample::s32: { auto *p = static_cast<const int32_t *>(in); for (size_t i = 0; i < n; i++) out[i] = static_cast<float>(p[i]) / 2147483648.0f; break; }
        case Sample::f32: memcpy(out, in, n * 4); break;
        case Sample::f64: { auto *p = static_cast<const double *>(in); for (size_t i = 0; i < n; i++) out[i] = static_cast<float>(p[i]); break; }
        case Sample::none: memset(out, 0, n * 4); break;
    }
}
void from_float(Sample to, const float *in, void *out, size_t n) {
    auto *b = static_cast<uint8_t *>(out);
    auto whole = [](float v, double scale) { double x = std::round(static_cast<double>(v) * scale); return x < -scale ? -scale : x > scale - 1 ? scale - 1 : x; };
    switch (to) {
        case Sample::u8: for (size_t i = 0; i < n; i++) b[i] = static_cast<uint8_t>(whole(in[i], 128) + 128); break;
        case Sample::s16: { auto *p = static_cast<int16_t *>(out); for (size_t i = 0; i < n; i++) p[i] = static_cast<int16_t>(whole(in[i], 32768)); break; }
        case Sample::s24: for (size_t i = 0; i < n; i++) { auto v = static_cast<int32_t>(whole(in[i], 8388608)); b[3 * i] = static_cast<uint8_t>(v); b[3 * i + 1] = static_cast<uint8_t>(v >> 8); b[3 * i + 2] = static_cast<uint8_t>(v >> 16); } break;
        case Sample::s32: { auto *p = static_cast<int32_t *>(out); for (size_t i = 0; i < n; i++) p[i] = static_cast<int32_t>(whole(in[i], 2147483648.0)); break; }
        case Sample::f32: memcpy(out, in, n * 4); break;
        case Sample::f64: { auto *p = static_cast<double *>(out); for (size_t i = 0; i < n; i++) p[i] = static_cast<double>(in[i]); break; }
        case Sample::none: break;
    }
}

} // namespace audio
