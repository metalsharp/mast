// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// What the effects of XAudio2 and of DirectSound are made of: delays, filters, and a room of eight delay lines.
#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace dsp {

// A delay that is read at any place behind its newest sample.
struct Delay {
    std::vector<float> b;
    size_t at = 0;
    void size(size_t n) { b.assign(std::max<size_t>(n, 1), 0); at = 0; }
    void clear() { std::fill(b.begin(), b.end(), 0.0f); }
    float read(size_t back) const { back = std::min(back, b.size() - 1); return b[(at + b.size() - back) % b.size()]; }
    void write(float v) { at = (at + 1) % b.size(); b[at] = v; }
};
inline float gain(float db) { return db <= -100 ? 0 : std::pow(10.0f, db / 20); }

// The network that both reverbs use.
struct Room {
    std::array<Delay, 8> lines;
    std::array<float, 8> damp{};
    Delay before;
    std::array<size_t, 8> lengths{};
    uint32_t rate = 48000;
    void ready(uint32_t hz) { rate = hz; before.size(hz * 4 / 10); for (auto &l : lines) l.size(hz / 5); damp = {}; }
    void clear() { before.clear(); for (auto &l : lines) l.clear(); damp = {}; }
    // `size` from 0 to 1, the decay's seconds to -60 dB, `hf` from 0 to 1 how much of the treble stays each time round.
    void step(float in, float size, float decay, float hf, size_t wait, float &left, float &right) {
        static constexpr float ms[8] = { 29.7f, 37.1f, 41.1f, 43.7f, 53.3f, 61.9f, 71.3f, 79.9f };
        before.write(in);
        float x = before.read(wait), out[8], sum = 0;
        for (size_t i = 0; i < 8; i++) {
            float t = ms[i] * (0.3f + 0.9f * size) / 1000;
            lengths[i] = static_cast<size_t>(t * static_cast<float>(rate));
            damp[i] += hf * (lines[i].read(lengths[i]) - damp[i]);
            out[i] = damp[i] * std::pow(0.001f, t / std::max(decay, 0.05f));
            sum += out[i];
        }
        for (size_t i = 0; i < 8; i++) lines[i].write(x + out[i] - sum / 4);     // a Householder matrix: nothing is lost
        left = (out[0] - out[2] + out[4] - out[6]) * 0.5f;
        right = (out[1] - out[3] + out[5] - out[7]) * 0.5f;
    }
};

// A filter of two poles, for one channel.
struct Biquad {
    float b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, x1 = 0, x2 = 0, y1 = 0, y2 = 0;
    float run(float x) { float y = b0 * x + b1 * x1 + b2 * x2 - a1 * y1 - a2 * y2; x2 = x1; x1 = x; y2 = y1; y1 = y; return y; }
    // Raises or lowers what is around `hz` by `db`; the bandwidth is in octaves.
    void peak(float hz, float octaves, float db, float rate) {
        float w = 2 * static_cast<float>(M_PI) * std::clamp(hz, 10.0f, rate * 0.49f) / rate, s = std::sin(w), a = std::pow(10.0f, db / 40), alpha = s * std::sinh(std::log(2.0f) / 2 * octaves * w / s), d = 1 + alpha / a;
        b0 = (1 + alpha * a) / d; b1 = a1 = -2 * std::cos(w) / d; b2 = (1 - alpha * a) / d; a2 = (1 - alpha / a) / d;
    }
    // Lets only what is around `hz` through.
    void band(float hz, float width, float rate) {
        float w = 2 * static_cast<float>(M_PI) * std::clamp(hz, 10.0f, rate * 0.49f) / rate, alpha = std::sin(w) / (2 * std::max(hz / std::max(width, 1.0f), 0.05f)), d = 1 + alpha;
        b0 = alpha / d; b1 = 0; b2 = -b0; a1 = -2 * std::cos(w) / d; a2 = (1 - alpha) / d;
    }
    void low(float hz, float rate) {
        float w = 2 * static_cast<float>(M_PI) * std::clamp(hz, 10.0f, rate * 0.49f) / rate, c = std::cos(w), alpha = std::sin(w) * 0.70710678f, d = 1 + alpha;
        b0 = b2 = (1 - c) / 2 / d; b1 = (1 - c) / d; a1 = -2 * c / d; a2 = (1 - alpha) / d;
    }
};

} // namespace dsp
