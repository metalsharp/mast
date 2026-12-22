// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// XAudio2's own effects: the reverb, the volume meter, and XAPOFX's equalizer, limiter, reverb and echo. Their
// parameters are from Microsoft's documentation. The reverbs are Mast's own design (reflections, then a network of
// eight delay lines) and sound alike, not the same.

#include "xaudio2.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <mutex>

namespace {

// What every effect here has. P is its parameters, which `run` is given.
template <class P> class Base : public Object<IXAPO, IXAPOParameters> {
protected:
    std::mutex lock;
    P parameters;
    GUID id;
    const char16_t *name;
    uint32_t channels = 0, out_channels = 0, rate = 48000;
    size_t size = sizeof(P);
    virtual bool fits(uint32_t in, uint32_t out) const { return in == out; }
    virtual void ready() {}
    virtual void clear() {}
    virtual void run(const float *in, float *out, uint32_t frames, const P &p) = 0;
    Base(const GUID &id, const char16_t *name, const P &p) : parameters(p), id(id), name(name) {}
public:
    HRESULT GetRegistrationProperties(mbi::out<XAPO_REGISTRATION_PROPERTIES *> out) override {
        if (!out) return E_POINTER;
        auto *p = static_cast<XAPO_REGISTRATION_PROPERTIES *>(task_memory(sizeof(XAPO_REGISTRATION_PROPERTIES)));
        *out = p;
        if (!p) return E_OUTOFMEMORY;
        memset(p, 0, sizeof *p);
        p->clsid = id;
        for (int i = 0; name[i]; i++) p->FriendlyName[i] = name[i];
        p->MajorVersion = 1;
        p->Flags = 0x1F;
        p->MinInputBufferCount = p->MaxInputBufferCount = p->MinOutputBufferCount = p->MaxOutputBufferCount = 1;
        return S_OK;
    }
    HRESULT IsInputFormatSupported(const WAVEFORMATEX *, const WAVEFORMATEX *in, mbi::out<WAVEFORMATEX *> near) override { if (near) *near = nullptr; return audio::read(in).sample == audio::Sample::f32 ? S_OK : hr(0x88970001); }
    HRESULT IsOutputFormatSupported(const WAVEFORMATEX *, const WAVEFORMATEX *out, mbi::out<WAVEFORMATEX *> near) override { if (near) *near = nullptr; return audio::read(out).sample == audio::Sample::f32 ? S_OK : hr(0x88970001); }
    HRESULT Initialize(const void *p, UINT n) override { if (p && n >= size) SetParameters({ static_cast<const uint8_t *>(p) }, n); return S_OK; }
    void Reset() override { std::lock_guard g(lock); clear(); }
    HRESULT LockForProcess(UINT ins, mbi::in<XAPO_LOCKFORPROCESS_PARAMETERS, mbi::times(1)> in, UINT outs, mbi::in<XAPO_LOCKFORPROCESS_PARAMETERS, mbi::times(3)> out) override {
        if (ins != 1 || outs != 1 || !in || !out) return E_INVALIDARG;
        auto a = audio::read(in->pFormat), b = audio::read(out->pFormat);
        if (a.sample != audio::Sample::f32 || b.sample != audio::Sample::f32 || a.rate != b.rate || !fits(a.channels, b.channels)) return hr(0x88970001);    // XAPO_E_FORMAT_UNSUPPORTED
        std::lock_guard g(lock);
        channels = a.channels;
        out_channels = b.channels;
        rate = a.rate;
        ready();
        return S_OK;
    }
    void UnlockForProcess() override {}
    void Process(UINT, mbi::in<XAPO_PROCESS_BUFFER_PARAMETERS, mbi::times(1)> in, UINT, mbi::io<XAPO_PROCESS_BUFFER_PARAMETERS, mbi::times(3)> out, BOOL enabled) override {
        std::lock_guard g(lock);
        uint32_t n = in->ValidFrameCount;
        auto *from = static_cast<float *>(in->pBuffer), *to = static_cast<float *>(out->pBuffer);
        std::vector<float> quiet;
        if (!in->BufferFlags) { quiet.assign(static_cast<size_t>(n) * channels, 0); from = quiet.data(); }
        if (enabled) run(from, to, n, parameters);
        else if (from != to)
            for (uint32_t i = 0; i < n; i++) for (uint32_t c = 0; c < out_channels; c++) to[i * out_channels + c] = c < channels ? from[i * channels + c] : channels == 1 && c < 2 ? from[i] : 0;
        out->BufferFlags = 1;
        out->ValidFrameCount = n;
    }
    UINT CalcInputFrames(UINT n) override { return n; }
    UINT CalcOutputFrames(UINT n) override { return n; }
    void SetParameters(mbi::in<uint8_t, mbi::times(2)> p, UINT n) override { if (!p) return; std::lock_guard g(lock); memcpy(&parameters, p, std::min<size_t>(n, size)); }
    void GetParameters(void *p, UINT n) override { if (!p) return; std::lock_guard g(lock); memcpy(p, &parameters, std::min<size_t>(n, size)); }
};

// A delay that is read at any place behind its newest sample.
struct Delay {
    std::vector<float> b;
    size_t at = 0;
    void size(size_t n) { b.assign(std::max<size_t>(n, 1), 0); at = 0; }
    void clear() { std::fill(b.begin(), b.end(), 0.0f); }
    float read(size_t back) const { back = std::min(back, b.size() - 1); return b[(at + b.size() - back) % b.size()]; }
    void write(float v) { at = (at + 1) % b.size(); b[at] = v; }
};
float gain(float db) { return db <= -100 ? 0 : std::pow(10.0f, db / 20); }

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

// XAUDIO2FX_REVERB_PARAMETERS. 2.7 and 2.8 have no SideDelay, and 2.7 no DisableLateField.
struct ReverbParameters {
    float wet = 100;
    UINT reflections_delay = 5;
    BYTE reverb_delay = 5, rear_delay = 5, side_delay = 5, left = 6, right = 6, matrix_left = 27, matrix_right = 27, early = 8, late = 8, low_gain = 8, low_cutoff = 4, high_gain = 8, high_cutoff = 4;
    float filter_hz = 5000, filter_main = 0, filter_hf = 0, reflections = 0, reverb = 0, decay = 1, density = 100, size = 100;
    BOOL no_late = 0;
};
class Reverb final : public Base<ReverbParameters> {
    int version;
    Room room;
    Delay early;
    float hf = 0;
    bool fits(uint32_t in, uint32_t out) const override { return (in == 1 || in == 2) && (out == in || out == 2 || out == 6); }
    void ready() override { room.ready(rate); early.size(rate * 4 / 10); hf = 0; }
    void clear() override { room.clear(); early.clear(); hf = 0; }
    void run(const float *in, float *out, uint32_t n, const ReverbParameters &p) override {
        float wet = std::clamp(p.wet, 0.0f, 100.0f) / 100, main = gain(p.filter_main), high = gain(p.filter_hf), e = gain(p.reflections), r = p.no_late ? 0 : gain(p.reverb);
        float a = 1 - std::exp(-2 * static_cast<float>(M_PI) * std::clamp(p.filter_hz, 20.0f, 20000.0f) / static_cast<float>(rate));
        float keep = std::clamp(0.25f + 0.7f * static_cast<float>(p.high_gain) / 8, 0.05f, 0.95f);
        auto ms = [&](float t) { return static_cast<size_t>(t * static_cast<float>(rate) / 1000); };
        size_t first = ms(static_cast<float>(std::min(p.reflections_delay, 300u))), late = first + ms(static_cast<float>(p.reverb_delay));
        static constexpr float taps[4] = { 0, 7.3f, 13.9f, 19.1f };
        for (uint32_t i = 0; i < n; i++) {
            float l = in[i * channels], q = channels == 2 ? in[i * channels + 1] : l, x = (l + q) * 0.5f;
            hf += a * (x - hf);
            float f = main * (hf + high * (x - hf));
            early.write(f);
            float el = 0, er = 0, rl, rr;
            for (int k = 0; k < 4; k++) (k & 1 ? er : el) += early.read(first + ms(taps[k])) * 0.6f;
            room.step(f, std::clamp(p.size, 0.0f, 100.0f) / 100, p.decay, keep, late, rl, rr);
            float wl = wet * (el * e + rl * r), wr = wet * (er * e + rr * r), dry = 1 - wet;
            float *o = out + static_cast<size_t>(i) * out_channels;
            if (out_channels == 1) o[0] = dry * l + (wl + wr) * 0.5f;
            else {
                o[0] = dry * l + wl;
                o[1] = dry * q + wr;
                if (out_channels == 6) { o[2] = o[3] = 0; o[4] = wr; o[5] = wl; }
            }
        }
    }
public:
    explicit Reverb(int v) : Base(mbi::guid_of("6A93130E-1D53-41D1-A9CF-E758800BB179"), u"AudioReverb", {}), version(v) { size = v == 7 ? 52 : v == 8 ? 56 : 57; }
    void SetParameters(mbi::in<uint8_t, mbi::times(2)> from, UINT n) override {
        if (!from || n < size) return;
        std::array<uint8_t, 57> b;
        pack(b.data());
        memcpy(b.data(), from, std::min<size_t>(size, b.size()));
        std::lock_guard g(lock);
        unpack(b.data());
    }
    void GetParameters(void *to, UINT n) override { if (!to) return; std::array<uint8_t, 57> b; { std::lock_guard g(lock); pack(b.data()); } memcpy(to, b.data(), std::min<size_t>(n, size)); }
private:
    // The program's structure to ours and back, without what its version hasn't.
    template <class F> void each(uint8_t *b, F f) {
        auto &p = parameters;
        auto one = [&](auto &v) { f(b, &v, sizeof v); b += sizeof v; };
        one(p.wet); one(p.reflections_delay); one(p.reverb_delay); one(p.rear_delay);
        if (version == 9) one(p.side_delay);
        one(p.left); one(p.right); one(p.matrix_left); one(p.matrix_right); one(p.early); one(p.late); one(p.low_gain); one(p.low_cutoff); one(p.high_gain); one(p.high_cutoff);
        one(p.filter_hz); one(p.filter_main); one(p.filter_hf); one(p.reflections); one(p.reverb); one(p.decay); one(p.density); one(p.size);
        if (version >= 8) one(p.no_late);
    }
    void pack(uint8_t *b) { each(b, [](uint8_t *at, void *v, size_t n) { memcpy(at, v, n); }); }
    void unpack(uint8_t *b) { each(b, [](uint8_t *at, void *v, size_t n) { memcpy(v, at, n); }); }
};

struct Nothing { UINT none; };
class Meter final : public Base<Nothing> {
    std::vector<float> peak, rms;
    void ready() override { peak.assign(channels, 0); rms.assign(channels, 0); }
    void run(const float *in, float *out, uint32_t n, const Nothing &) override {
        for (uint32_t c = 0; c < channels; c++) {
            float top = 0, sum = 0;
            for (uint32_t i = 0; i < n; i++) { float v = in[i * channels + c]; top = std::max(top, std::fabs(v)); sum += v * v; }
            peak[c] = top;
            rms[c] = n ? std::sqrt(sum / static_cast<float>(n)) : 0;
        }
        if (in != out) memcpy(out, in, static_cast<size_t>(n) * channels * 4);
    }
public:
    Meter() : Base(mbi::guid_of("CAC1105F-619B-4D04-831A-44E1CBF12D57"), u"AudioVolumeMeter", {}) {}
    void SetParameters(mbi::in<uint8_t, mbi::times(2)>, UINT) override {}
    void GetParameters(void *to, UINT n) override {
        // Its pointers are the program's: 12 bytes in a 32-bit one.
        if (!to || n < (host->narrow ? 12 : sizeof(XAUDIO2FX_VOLUMEMETER_LEVELS))) return;
        XAUDIO2FX_VOLUMEMETER_LEVELS k, *l = &k;
        if (host->narrow) { UINT v[3]; memcpy(v, to, sizeof v); k = { reinterpret_cast<float *>(uintptr_t{v[0]}), reinterpret_cast<float *>(uintptr_t{v[1]}), v[2] }; }
        else memcpy(&k, to, sizeof k);
        std::lock_guard g(lock);
        for (UINT c = 0; c < l->ChannelCount; c++) {
            if (l->pPeakLevels) l->pPeakLevels[c] = c < peak.size() ? peak[c] : 0;
            if (l->pRMSLevels) l->pRMSLevels[c] = c < rms.size() ? rms[c] : 0;
        }
    }
};

struct EqParameters { float band[4][3] = { { 100, 1, 1 }, { 800, 1, 1 }, { 2000, 1, 1 }, { 10000, 1, 1 } }; };     // centre, gain, bandwidth
class Equalizer final : public Base<EqParameters> {
    std::vector<std::array<std::array<float, 4>, 4>> state;
    void ready() override { state.assign(channels, {}); }
    void clear() override { ready(); }
    void run(const float *in, float *out, uint32_t n, const EqParameters &p) override {
        if (in != out) memcpy(out, in, static_cast<size_t>(n) * channels * 4);
        for (size_t k = 0; k < 4; k++) {
            float g = std::clamp(p.band[k][1], 0.126f, 7.94f);
            if (g == 1) continue;
            // A peaking filter; its bandwidth is in octaves.
            float w = 2 * static_cast<float>(M_PI) * std::clamp(p.band[k][0], 20.0f, static_cast<float>(rate) * 0.45f) / static_cast<float>(rate), s = std::sin(w), a = std::sqrt(g);
            float alpha = s * std::sinh(std::log(2.0f) / 2 * std::clamp(p.band[k][2], 0.1f, 2.0f) * w / s), c = -2 * std::cos(w), d = 1 + alpha / a;
            float b0 = (1 + alpha * a) / d, b1 = c / d, b2 = (1 - alpha * a) / d, a2 = (1 - alpha / a) / d;
            for (uint32_t ch = 0; ch < channels; ch++) {
                auto &z = state[ch][k];
                for (uint32_t i = 0; i < n; i++) {
                    float &v = out[i * channels + ch], y = b0 * v + b1 * z[0] + b2 * z[1] - b1 * z[2] - a2 * z[3];
                    z = { v, z[0], y, z[2] };
                    v = y;
                }
            }
        }
    }
public:
    Equalizer() : Base(mbi::guid_of("F5E01117-D6C4-485A-A3F5-695196F3DBFA"), u"FXEQ", {}) {}
};

struct LimiterParameters { UINT release = 6, loudness = 1000; };
class Limiter final : public Base<LimiterParameters> {
    float level = 0;
    void run(const float *in, float *out, uint32_t n, const LimiterParameters &p) override {
        float up = static_cast<float>(std::clamp(p.loudness, 1u, 1800u)) / 1000, back = std::exp(-1 / (static_cast<float>(std::clamp(p.release, 1u, 20u)) * 0.02f * static_cast<float>(rate)));
        for (uint32_t i = 0; i < n; i++) {
            float top = 0;
            for (uint32_t c = 0; c < channels; c++) top = std::max(top, std::fabs(in[i * channels + c]) * up);
            level = std::max(top, level * back);
            float g = up * (level > 1 ? 1 / level : 1);
            for (uint32_t c = 0; c < channels; c++) out[i * channels + c] = in[i * channels + c] * g;
        }
    }
public:
    Limiter() : Base(mbi::guid_of("C4137916-2BE1-46FD-8599-441536F49856"), u"FXMasteringLimiter", {}) {}
};

struct RoomParameters { float diffusion = 0.9f, size = 0.6f; };
class SimpleReverb final : public Base<RoomParameters> {
    Room room;
    void ready() override { room.ready(rate); }
    void clear() override { room.clear(); }
    void run(const float *in, float *out, uint32_t n, const RoomParameters &p) override {
        for (uint32_t i = 0; i < n; i++) {
            float x = 0, l, r;
            for (uint32_t c = 0; c < channels; c++) x += in[i * channels + c];
            room.step(x / static_cast<float>(channels), p.size, 0.3f + 2.5f * p.size, 0.6f, 0, l, r);
            for (uint32_t c = 0; c < channels; c++) out[i * channels + c] = in[i * channels + c] * 0.7f + (c & 1 ? r : l) * 0.5f * (0.4f + 0.6f * p.diffusion);
        }
    }
public:
    SimpleReverb() : Base(mbi::guid_of("7D9ACA56-CB68-4807-B632-B137352E8596"), u"FXReverb", {}) {}
};

struct EchoParameters { float wet = 0.5f, feedback = 0.5f, delay = 500; };
class Echo final : public Base<EchoParameters> {
    std::vector<Delay> lines;
    void ready() override { lines.resize(channels); for (auto &l : lines) l.size(rate * 2 + 1); }
    void clear() override { for (auto &l : lines) l.clear(); }
    void run(const float *in, float *out, uint32_t n, const EchoParameters &p) override {
        auto back = static_cast<size_t>(std::clamp(p.delay, 1.0f, 2000.0f) * static_cast<float>(rate) / 1000) - 1;
        for (uint32_t i = 0; i < n; i++)
            for (uint32_t c = 0; c < channels; c++) {
                float x = in[i * channels + c], late = lines[c].read(back);
                lines[c].write(x + late * std::clamp(p.feedback, 0.0f, 1.0f));
                out[i * channels + c] = x * (1 - p.wet) + late * p.wet;
            }
    }
public:
    Echo() : Base(mbi::guid_of("5039D740-F736-449A-84D3-A56202557B87"), u"FXEcho", {}) {}
};

template <class T> IUnknown *plain(T *t) { return static_cast<IXAPO *>(t); }

} // namespace

IUnknown *new_reverb(int version) { return plain(new Reverb(version)); }
IUnknown *new_meter() { return plain(new Meter); }
IUnknown *new_effect(const GUID &id) {
    if (id == mbi::guid_of("F5E01117-D6C4-485A-A3F5-695196F3DBFA") || id == mbi::guid_of("A90BC001-E897-E897-7439-435500000000")) return plain(new Equalizer);
    if (id == mbi::guid_of("C4137916-2BE1-46FD-8599-441536F49856") || id == mbi::guid_of("A90BC001-E897-E897-7439-435500000001")) return plain(new Limiter);
    if (id == mbi::guid_of("7D9ACA56-CB68-4807-B632-B137352E8596") || id == mbi::guid_of("A90BC001-E897-E897-7439-435500000002")) return plain(new SimpleReverb);
    if (id == mbi::guid_of("5039D740-F736-449A-84D3-A56202557B87") || id == mbi::guid_of("A90BC001-E897-E897-7439-435500000003")) return plain(new Echo);
    return nullptr;
}
