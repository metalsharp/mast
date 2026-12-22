// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// X3DAudio: how loud a sound at a place is in each speaker, and its Doppler shift, filters and delays, from
// Microsoft's documentation of x3daudio.h.

#include "audio.hpp"
#include <algorithm>
#include <cmath>

struct Vector { float x, y, z; };
#pragma pack(push, 1)
struct CurvePoint { float distance, value; };
struct Curve { const CurvePoint *points; UINT count; };
struct Cone { float inner, outer, inner_volume, outer_volume, inner_lpf, outer_lpf, inner_reverb, outer_reverb; };
struct X3DAUDIO_LISTENER { Vector front, top, position, velocity; const Cone *cone; };
struct X3DAUDIO_EMITTER {
    const Cone *cone;
    Vector front, top, position, velocity;
    float inner_radius, inner_angle;
    UINT channels;
    float channel_radius;
    const float *azimuths;
    const Curve *volume, *lfe, *lpf_direct, *lpf_reverb, *reverb;
    float distance_scale, doppler_scale;
};
struct X3DAUDIO_DSP_SETTINGS { float *matrix, *delays; UINT sources, speakers; float lpf_direct, lpf_reverb, reverb, doppler, angle, distance, emitter_velocity, listener_velocity; };
struct Setup { UINT mask, speakers, center; float speed, unused; };
#pragma pack(pop)
MBI_STRUCTURE(Curve, "pack=1 points:ptr count:u32")
MBI_STRUCTURE(X3DAUDIO_LISTENER, "pack=1 vectors:f32*12 cone:ptr")
MBI_STRUCTURE(X3DAUDIO_EMITTER, "pack=1 cone:ptr vectors:f32*12 inner_radius:f32 inner_angle:f32 channels:u32 channel_radius:f32 azimuths:ptr volume:ptr>Curve lfe:ptr>Curve lpf_direct:ptr>Curve lpf_reverb:ptr>Curve reverb:ptr>Curve distance_scale:f32 doppler_scale:f32")
MBI_STRUCTURE(X3DAUDIO_DSP_SETTINGS, "pack=1 matrix:ptr delays:ptr sources:u32 speakers:u32 lpf_direct:f32 lpf_reverb:f32 reverb:f32 doppler:f32 angle:f32 distance:f32 emitter_velocity:f32 listener_velocity:f32")
static_assert(sizeof(Setup) == 20 && sizeof(X3DAUDIO_EMITTER) == 128 && sizeof(X3DAUDIO_LISTENER) == 56 && sizeof(X3DAUDIO_DSP_SETTINGS) == 56);

constexpr UINT MATRIX = 1, DELAY = 2, LPF_DIRECT = 4, LPF_REVERB = 8, REVERB = 16, DOPPLER = 32, ZEROCENTER = 0x10000, REDIRECT_TO_LFE = 0x20000;
constexpr UINT NO_CHANNEL = 0xFFFFFFFF;
constexpr float PI = 3.14159265f, ALL_ROUND = 2 * PI;

static float dot(Vector a, Vector b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
static Vector minus(Vector a, Vector b) { return { a.x - b.x, a.y - b.y, a.z - b.z }; }
static Vector cross(Vector a, Vector b) { return { a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x }; }
static float length(Vector a) { return std::sqrt(dot(a, a)); }
// A curve's value at a distance; without one, 1 up to the distance 1 and then its inverse.
static float at(const Curve *c, float d, float otherwise) {
    if (!c || !c->points || !c->count) return otherwise;
    if (d <= c->points[0].distance) return c->points[0].value;
    for (UINT i = 1; i < c->count; i++) {
        auto &a = c->points[i - 1], &b = c->points[i];
        if (d <= b.distance) return b.distance > a.distance ? a.value + (b.value - a.value) * (d - a.distance) / (b.distance - a.distance) : b.value;
    }
    return c->points[c->count - 1].value;
}
// Between a cone's inner and outer angle, which are the whole cone's.
static float cone(const Cone *c, float angle, float Cone::*inner, float Cone::*outer) {
    if (!c) return 1;
    float a = c->inner / 2, b = c->outer / 2;
    if (angle <= a) return c->*inner;
    if (angle >= b || b <= a) return c->*outer;
    return c->*inner + (c->*outer - c->*inner) * (angle - a) / (b - a);
}
static float angle_between(Vector a, Vector b) { float l = length(a) * length(b); return l > 1e-12f ? std::acos(std::clamp(dot(a, b) / l, -1.0f, 1.0f)) : 0; }

// Where the speakers of a mask are, clockwise from the front, in the mask's order.
static float azimuth_of(UINT speaker, bool sides) {
    switch (speaker) {
        case 0x1: return -PI / 4;
        case 0x2: return PI / 4;
        case 0x4: return 0;
        case 0x10: return sides ? -PI * 5 / 6 : -PI * 3 / 4;
        case 0x20: return sides ? PI * 5 / 6 : PI * 3 / 4;
        case 0x40: return -PI / 8;
        case 0x80: return PI / 8;
        case 0x100: return PI;
        case 0x200: return -PI / 2;
        case 0x400: return PI / 2;
        default: return 0;
    }
}

static int ring_size(UINT mask) { return __builtin_popcount(mask & 0x7F7); }
// How loud a sound that is `x` to the right and `z` to the front is in each channel of `layout`, of which only those in
// `used` are played on. `spread` goes from 0, where it comes from that direction, to 1, where it is all around.
static void pan(UINT layout, UINT used, UINT channels, float x, float z, float spread, float *levels) {
    struct Speaker { float azimuth; UINT channel; };
    std::vector<Speaker> ring;
    UINT channel = 0;
    std::fill_n(levels, channels, 0.0f);
    for (UINT bit = 0; bit < 18 && channel < channels; bit++) {
        UINT s = 1u << bit;
        if (!(layout & s)) continue;
        if (used & s & 0x7F7) ring.push_back({ azimuth_of(s, (layout & 0x600) != 0), channel });
        channel++;
    }
    size_t n = ring.size();
    if (!n) { std::fill_n(levels, channels, 1.0f); return; }
    if (n == 1) { levels[ring[0].channel] = 1; return; }
    std::sort(ring.begin(), ring.end(), [](auto &a, auto &b) { return a.azimuth < b.azimuth; });
    float flat = std::sqrt(x * x + z * z), a = std::atan2(x, z);
    std::vector<float> g(n);
    if (n == 2) {                               // both are in front: by how far to the right it is
        float t = ((flat < 1e-6f ? 0 : std::clamp(x / flat, -1.0f, 1.0f)) + 1) * PI / 4;
        g[0] = std::cos(t);
        g[1] = std::sin(t);
    } else
        for (size_t k = 0; k < n; k++) {
            float from = ring[k].azimuth, to = ring[(k + 1) % n].azimuth, w = a;
            if (k + 1 == n) { to += ALL_ROUND; if (w < from) w += ALL_ROUND; }
            if (w < from || w > to) continue;
            float t = to > from ? (w - from) / (to - from) * PI / 2 : 0;
            g[k] = std::cos(t);
            g[(k + 1) % n] = std::sin(t);
            break;
        }
    for (size_t k = 0; k < n; k++) levels[ring[k].channel] = std::sqrt(g[k] * g[k] * (1 - spread) + spread / static_cast<float>(n));
}
void audio_pan(uint32_t mask, uint32_t channels, float x, float z, float spread, float *levels) { pan(mask, mask, channels, x, z, spread, levels); }

static HRESULT X3DAudioInitialize(UINT mask, float speed, BYTE *out) {
    if (!out || !mask || !(speed >= 1.17549435e-38f)) return E_INVALIDARG;
    Setup h = { mask, static_cast<UINT>(__builtin_popcount(mask)), NO_CHANNEL, speed, 0 };
    if (mask & 0x4) h.center = static_cast<UINT>(__builtin_popcount(mask & 0x3));
    memcpy(out, &h, sizeof h);
    return S_OK;
}
static void X3DAudioInitialize17(UINT mask, float speed, BYTE *out) { X3DAudioInitialize(mask, speed, out); }

static void X3DAudioCalculate(const BYTE *handle, const X3DAUDIO_LISTENER *l, const X3DAUDIO_EMITTER *e, UINT flags, mbi::io<X3DAUDIO_DSP_SETTINGS> out) {
    if (!handle || !l || !e || !out) return;
    Setup h;
    memcpy(&h, handle, sizeof h);
    Vector way = minus(e->position, l->position);
    float distance = length(way), scale = e->distance_scale > 0 ? e->distance_scale : 1, far = distance / scale;
    out->distance = distance;
    Vector right = cross(l->top, l->front);
    auto place = [&](Vector v, float &x, float &z) { x = dot(v, right); z = dot(v, l->front); };
    float to_listener = angle_between(e->front, minus(l->position, e->position)), heard = angle_between(l->front, way);
    out->angle = to_listener;
    float falls = far <= 1 ? 1 : 1 / far;
    float volume = at(e->volume, far, falls) * (e->channels == 1 || !e->cone ? cone(e->cone, to_listener, &Cone::inner_volume, &Cone::outer_volume) : 1) * cone(l->cone, heard, &Cone::inner_volume, &Cone::outer_volume);

    if (flags & MATRIX && out->matrix) {
        UINT speakers = out->speakers, sources = out->sources;
        std::fill_n(out->matrix, static_cast<size_t>(speakers) * sources, 0.0f);
        UINT lfe = h.mask & 0x8 ? static_cast<UINT>(__builtin_popcount(h.mask & 0x7)) : NO_CHANNEL;
        if (lfe != NO_CHANNEL && lfe >= speakers) lfe = NO_CHANNEL;
        for (UINT i = 0; i < sources; i++) {
            float az = e->channels > 1 && e->azimuths ? e->azimuths[i] : 0;
            if (e->channels > 1 && e->azimuths && az >= ALL_ROUND) {       // the source's own low-frequency channel
                if (lfe != NO_CHANNEL) out->matrix[lfe * sources + i] = at(e->lfe, far, falls);
                continue;
            }
            Vector p = way;
            if (e->channels > 1) {              // the channels are around the emitter, on its own plane
                Vector side = cross(e->top, e->front);
                float s = std::sin(az) * e->channel_radius, c = std::cos(az) * e->channel_radius;
                p = { way.x + side.x * s + e->front.x * c, way.y + side.y * s + e->front.y * c, way.z + side.z * s + e->front.z * c };
            }
            float x, z;
            place(p, x, z);
            float flat = std::sqrt(x * x + z * z);
            float inner = std::max(e->inner_radius, 0.0f), spread = flat < 1e-6f ? 1 : inner > 0 && flat < inner ? 1 - flat / inner : 0;
            UINT mask = flags & ZEROCENTER && ring_size(h.mask) > 1 ? h.mask & ~0x4u : h.mask;
            std::vector<float> g(speakers);
            pan(h.mask, mask, speakers, x, z, spread, g.data());
            for (UINT o = 0; o < speakers; o++) out->matrix[o * sources + i] = volume * g[o];
            if (lfe != NO_CHANNEL && flags & REDIRECT_TO_LFE) out->matrix[lfe * sources + i] = at(e->lfe, far, falls) / static_cast<float>(sources);
        }
    }
    if (flags & DELAY && out->delays) {
        // Between the ears, for two speakers: as much as the head is wide, in milliseconds.
        float x, z;
        place(way, x, z);
        float flat = std::sqrt(x * x + z * z), pan = flat < 1e-6f ? 0 : x / flat;
        for (UINT o = 0; o < out->speakers; o++) out->delays[o] = 0;
        if (out->speakers >= 2) { out->delays[0] = std::max(0.0f, pan) * 0.6f; out->delays[1] = std::max(0.0f, -pan) * 0.6f; }
    }
    if (flags & LPF_DIRECT) out->lpf_direct = std::clamp(at(e->lpf_direct, far, far <= 1 ? 1 : std::max(0.75f, 1 - 0.25f * (far - 1))) * cone(e->cone, to_listener, &Cone::inner_lpf, &Cone::outer_lpf) * cone(l->cone, heard, &Cone::inner_lpf, &Cone::outer_lpf), 0.0f, 1.0f);
    if (flags & LPF_REVERB) out->lpf_reverb = std::clamp(at(e->lpf_reverb, far, 0.75f) * cone(e->cone, to_listener, &Cone::inner_lpf, &Cone::outer_lpf), 0.0f, 1.0f);
    if (flags & REVERB) out->reverb = at(e->reverb, far, falls) * cone(e->cone, to_listener, &Cone::inner_reverb, &Cone::outer_reverb);
    if (flags & DOPPLER) {
        // The speeds along the line between the two: a listener that comes and an emitter that comes raise it.
        float vl = 0, ve = 0;
        if (distance > 1e-6f) { vl = dot(way, l->velocity) / distance; ve = dot(way, e->velocity) / distance; }
        out->listener_velocity = vl;
        out->emitter_velocity = ve;
        float s = e->doppler_scale, most = h.speed * 0.9999f;
        vl = std::clamp(vl * s, -most, most);
        ve = std::clamp(ve * s, -most, most);
        out->doppler = e->doppler_scale > 0 ? (h.speed + vl) / (h.speed + ve) : 1;
    }
}

mbi_export x3daudio_initialize(bool gives) { return gives ? MBI_EXPORT_C(X3DAudioInitialize, X3DAudioInitialize) : MBI_EXPORT_C(X3DAudioInitialize, X3DAudioInitialize17); }
mbi_export x3daudio_calculate() { return MBI_EXPORT_C(X3DAudioCalculate, X3DAudioCalculate); }
std::vector<mbi_structure> x3daudio_structures() { return { mbi::structure<Curve>, mbi::structure<X3DAUDIO_LISTENER>, mbi::structure<X3DAUDIO_EMITTER>, mbi::structure<X3DAUDIO_DSP_SETTINGS> }; }
