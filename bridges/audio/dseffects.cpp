// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// DirectSound's nine effects: gargle, chorus, flanger, echo, distortion, compressor, equalizer and the two reverbs.
// Their interfaces, parameters, limits and defaults are from Microsoft's documentation of dsound.h, and the reverb's
// environments those of the I3DL2 guideline. How each sounds is Mast's own design by what the documentation says of its
// parameters.

#include "dseffects.hpp"
#include "room.hpp"
#include <mutex>

struct DSFXGargle { DWORD dwRateHz, dwWaveShape; };
struct DSFXChorus { float fWetDryMix, fDepth, fFeedback, fFrequency; LONG lWaveform; float fDelay; LONG lPhase; };
struct DSFXFlanger { float fWetDryMix, fDepth, fFeedback, fFrequency; LONG lWaveform; float fDelay; LONG lPhase; };
struct DSFXEcho { float fWetDryMix, fFeedback, fLeftDelay, fRightDelay; LONG lPanDelay; };
struct DSFXDistortion { float fGain, fEdge, fPostEQCenterFrequency, fPostEQBandwidth, fPreLowpassCutoff; };
struct DSFXCompressor { float fGain, fAttack, fRelease, fThreshold, fRatio, fPredelay; };
struct DSFXParamEq { float fCenter, fBandwidth, fGain; };
struct DSFXI3DL2Reverb { LONG lRoom, lRoomHF; float flRoomRolloffFactor, flDecayTime, flDecayHFRatio; LONG lReflections; float flReflectionsDelay; LONG lReverb; float flReverbDelay, flDiffusion, flDensity, flHFReference; };
struct DSFXWavesReverb { float fInGain, fReverbMix, fReverbTime, fHighFreqRTRatio; };

MBI_FORWARD(IDirectSoundFXGargle) MBI_FORWARD(IDirectSoundFXChorus) MBI_FORWARD(IDirectSoundFXFlanger) MBI_FORWARD(IDirectSoundFXEcho) MBI_FORWARD(IDirectSoundFXDistortion)
MBI_FORWARD(IDirectSoundFXCompressor) MBI_FORWARD(IDirectSoundFXParamEq) MBI_FORWARD(IDirectSoundFXI3DL2Reverb) MBI_FORWARD(IDirectSoundFXWavesReverb)
struct IDirectSoundFXGargle : IUnknown { virtual HRESULT SetAllParameters(const DSFXGargle *p) = 0; virtual HRESULT GetAllParameters(DSFXGargle *p) = 0; };
struct IDirectSoundFXChorus : IUnknown { virtual HRESULT SetAllParameters(const DSFXChorus *p) = 0; virtual HRESULT GetAllParameters(DSFXChorus *p) = 0; };
struct IDirectSoundFXFlanger : IUnknown { virtual HRESULT SetAllParameters(const DSFXFlanger *p) = 0; virtual HRESULT GetAllParameters(DSFXFlanger *p) = 0; };
struct IDirectSoundFXEcho : IUnknown { virtual HRESULT SetAllParameters(const DSFXEcho *p) = 0; virtual HRESULT GetAllParameters(DSFXEcho *p) = 0; };
struct IDirectSoundFXDistortion : IUnknown { virtual HRESULT SetAllParameters(const DSFXDistortion *p) = 0; virtual HRESULT GetAllParameters(DSFXDistortion *p) = 0; };
struct IDirectSoundFXCompressor : IUnknown { virtual HRESULT SetAllParameters(const DSFXCompressor *p) = 0; virtual HRESULT GetAllParameters(DSFXCompressor *p) = 0; };
struct IDirectSoundFXParamEq : IUnknown { virtual HRESULT SetAllParameters(const DSFXParamEq *p) = 0; virtual HRESULT GetAllParameters(DSFXParamEq *p) = 0; };
struct IDirectSoundFXI3DL2Reverb : IUnknown {
    virtual HRESULT SetAllParameters(const DSFXI3DL2Reverb *p) = 0;
    virtual HRESULT GetAllParameters(DSFXI3DL2Reverb *p) = 0;
    virtual HRESULT SetPreset(DWORD preset) = 0;
    virtual HRESULT GetPreset(DWORD *preset) = 0;
    virtual HRESULT SetQuality(LONG quality) = 0;
    virtual HRESULT GetQuality(LONG *quality) = 0;
};
struct IDirectSoundFXWavesReverb : IUnknown { virtual HRESULT SetAllParameters(const DSFXWavesReverb *p) = 0; virtual HRESULT GetAllParameters(DSFXWavesReverb *p) = 0; };
MBI_INTERFACE(IDirectSoundFXGargle, IUnknown, "D616F352-D622-11CE-AAC5-0020AF0B99A3", SetAllParameters, GetAllParameters)
MBI_INTERFACE(IDirectSoundFXChorus, IUnknown, "880842E3-145F-43E6-A934-A71806E50547", SetAllParameters, GetAllParameters)
MBI_INTERFACE(IDirectSoundFXFlanger, IUnknown, "903E9878-2C92-4072-9B2C-EA68F5396783", SetAllParameters, GetAllParameters)
MBI_INTERFACE(IDirectSoundFXEcho, IUnknown, "8BD28EDF-50DB-4E92-A2BD-445488D1ED42", SetAllParameters, GetAllParameters)
MBI_INTERFACE(IDirectSoundFXDistortion, IUnknown, "8ECF4326-455F-4D8B-BDA9-8D5D3E9E3E0B", SetAllParameters, GetAllParameters)
MBI_INTERFACE(IDirectSoundFXCompressor, IUnknown, "4BBD1154-62F6-4E2C-A15C-D3B6C417F7A0", SetAllParameters, GetAllParameters)
MBI_INTERFACE(IDirectSoundFXParamEq, IUnknown, "C03CA9FE-FE90-4204-8078-82334CD177DA", SetAllParameters, GetAllParameters)
MBI_INTERFACE(IDirectSoundFXI3DL2Reverb, IUnknown, "4B166A6A-0D66-43F3-80E3-EE6280DEE1A4", SetAllParameters, GetAllParameters, SetPreset, GetPreset, SetQuality, GetQuality)
MBI_INTERFACE(IDirectSoundFXWavesReverb, IUnknown, "46858C3A-0DC6-45E3-B760-D4EEF16CB325", SetAllParameters, GetAllParameters)

namespace {

constexpr float PI = 3.14159265f;
template <class T> bool within(T v, T a, T b) { return v >= a && v <= b; }

// What each has: its parameters, which the mixer's thread takes as they are at the begin of its turn.
template <class I, class P> class Effect : public Object<I>, public SoundEffect {
protected:
    std::mutex lock;
    P set;
    uint32_t channels = 1;
    float rate = 44100;
    bool changed = true;                // since the last turn: what is computed of the parameters is made again
    explicit Effect(const P &p) : set(p) {}
    virtual bool valid(const P &p) const = 0;
    virtual void prepare() = 0;
    virtual void work(float *s, uint32_t n, const P &p, bool now) = 0;
public:
    HRESULT SetAllParameters(const P *p) override { if (!p || !valid(*p)) return E_INVALIDARG; std::lock_guard g(lock); set = *p; changed = true; return S_OK; }
    HRESULT GetAllParameters(P *p) override { if (!p) return E_INVALIDARG; std::lock_guard g(lock); *p = set; return S_OK; }
    IUnknown *object() override { return static_cast<I *>(this); }
    void ready(uint32_t c, uint32_t hz) override { std::lock_guard g(lock); channels = c; rate = static_cast<float>(hz); changed = true; prepare(); }
    void run(float *s, uint32_t n) override {
        P p;
        bool now;
        { std::lock_guard g(lock); p = set; now = std::exchange(changed, false); }
        work(s, n, p, now);
    }
};

class Gargle final : public Effect<IDirectSoundFXGargle, DSFXGargle> {
    float phase = 0;
    bool valid(const DSFXGargle &p) const override { return within<DWORD>(p.dwRateHz, 1, 1000) && p.dwWaveShape <= 1; }
    void prepare() override { phase = 0; }
    void work(float *s, uint32_t n, const DSFXGargle &p, bool) override {
        for (uint32_t i = 0; i < n; i++) {
            float g = p.dwWaveShape ? phase < 0.5f ? 1.0f : 0.0f : 1 - std::fabs(2 * phase - 1);       // a triangle, or on and off
            for (uint32_t c = 0; c < channels; c++) *s++ *= g;
            phase += static_cast<float>(p.dwRateHz) / rate;
            if (phase >= 1) phase -= std::floor(phase);
        }
    }
public:
    Gargle() : Effect({ 20, 0 }) {}
};

// Chorus and flanger: a delay that swings, some of which goes round again. They differ in how long it may be.
template <class I, class P> class Swing final : public Effect<I, P> {
    using Base = Effect<I, P>;
    std::array<dsp::Delay, 2> lines;
    float phase = 0;
    float longest;
    bool valid(const P &p) const override {
        return within(p.fWetDryMix, 0.0f, 100.0f) && within(p.fDepth, 0.0f, 100.0f) && within(p.fFeedback, -99.0f, 99.0f) && within(p.fFrequency, 0.0f, 10.0f) && within(p.lWaveform, 0, 1)
            && within(p.fDelay, 0.0f, longest) && within(p.lPhase, 0, 4);
    }
    void prepare() override { for (auto &l : lines) l.size(static_cast<size_t>(longest * 2 * Base::rate / 1000) + 8); phase = 0; }
    void work(float *s, uint32_t n, const P &p, bool) override {
        float wet = p.fWetDryMix / 100, back = p.fFeedback / 100, apart = static_cast<float>(p.lPhase - 2) / 4;     // the right one's place in the swing
        for (uint32_t i = 0; i < n; i++) {
            for (uint32_t c = 0; c < Base::channels; c++) {
                float at = phase + (c ? apart : 0);
                at -= std::floor(at);
                float w = p.lWaveform ? std::sin(2 * PI * at) : 1 - 4 * std::fabs(at - 0.5f);
                float away = std::max(p.fDelay * (1 + p.fDepth / 100 * w) * Base::rate / 1000 - 1, 0.0f);      // the newest in the line is one frame old
                auto k = static_cast<size_t>(away);
                float t = away - static_cast<float>(k), late = lines[c].read(k) * (1 - t) + lines[c].read(k + 1) * t, x = *s;
                lines[c].write(x + late * back);
                *s++ = x * (1 - wet) + late * wet;
            }
            phase += p.fFrequency / Base::rate;
            if (phase >= 1) phase -= 1;
        }
    }
public:
    Swing(const P &p, float longest) : Base(p), longest(longest) {}
};

class Echo final : public Effect<IDirectSoundFXEcho, DSFXEcho> {
    std::array<dsp::Delay, 2> lines;
    bool valid(const DSFXEcho &p) const override { return within(p.fWetDryMix, 0.0f, 100.0f) && within(p.fFeedback, 0.0f, 100.0f) && within(p.fLeftDelay, 1.0f, 2000.0f) && within(p.fRightDelay, 1.0f, 2000.0f) && within(p.lPanDelay, 0, 1); }
    void prepare() override { for (auto &l : lines) l.size(static_cast<size_t>(2 * rate) + 2); }
    void work(float *s, uint32_t n, const DSFXEcho &p, bool) override {
        float wet = p.fWetDryMix / 100, back = p.fFeedback / 100;
        size_t away[2] = { std::max<size_t>(static_cast<size_t>(p.fLeftDelay * rate / 1000), 1) - 1, std::max<size_t>(static_cast<size_t>(p.fRightDelay * rate / 1000), 1) - 1 };
        for (uint32_t i = 0; i < n; i++, s += channels) {
            float late[2] = { lines[0].read(away[0]), lines[1].read(away[1]) };
            // With the pan delay on, each echo comes back on the other side.
            for (uint32_t c = 0; c < channels; c++) { lines[c].write(s[c] + back * late[p.lPanDelay && channels == 2 ? 1 - c : c]); s[c] = s[c] * (1 - wet) + late[c] * wet; }
        }
    }
public:
    Echo() : Effect({ 50, 50, 500, 500, 0 }) {}
};

class Distortion final : public Effect<IDirectSoundFXDistortion, DSFXDistortion> {
    std::array<dsp::Biquad, 2> before, after;
    bool valid(const DSFXDistortion &p) const override { return within(p.fGain, -60.0f, 0.0f) && within(p.fEdge, 0.0f, 100.0f) && within(p.fPostEQCenterFrequency, 100.0f, 8000.0f) && within(p.fPostEQBandwidth, 100.0f, 8000.0f) && within(p.fPreLowpassCutoff, 100.0f, 8000.0f); }
    void prepare() override { before = {}; after = {}; }
    void work(float *s, uint32_t n, const DSFXDistortion &p, bool now) override {
        if (now) for (uint32_t c = 0; c < 2; c++) { before[c].low(p.fPreLowpassCutoff, rate); after[c].band(p.fPostEQCenterFrequency, p.fPostEQBandwidth, rate); }
        float g = dsp::gain(p.fGain), a = std::min(p.fEdge / 100, 0.99f), k = 2 * a / (1 - a);
        for (uint32_t i = 0; i < n; i++) for (uint32_t c = 0; c < channels; c++, s++) {
            float x = before[c].run(*s);
            x = (1 + k) * x / (1 + k * std::fabs(x));
            *s = after[c].run(x) * g;
        }
    }
public:
    Distortion() : Effect({ -18, 15, 2400, 2400, 8000 }) {}
};

class Compressor final : public Effect<IDirectSoundFXCompressor, DSFXCompressor> {
    std::array<dsp::Delay, 2> lines;
    float level = 0;
    bool valid(const DSFXCompressor &p) const override { return within(p.fGain, -60.0f, 60.0f) && within(p.fAttack, 0.01f, 500.0f) && within(p.fRelease, 50.0f, 3000.0f) && within(p.fThreshold, -60.0f, 0.0f) && within(p.fRatio, 1.0f, 100.0f) && within(p.fPredelay, 0.0f, 4.0f); }
    void prepare() override { for (auto &l : lines) l.size(static_cast<size_t>(rate * 4 / 1000) + 2); level = 0; }
    void work(float *s, uint32_t n, const DSFXCompressor &p, bool) override {
        float up = 1 - std::exp(-1000 / (p.fAttack * rate)), down = 1 - std::exp(-1000 / (p.fRelease * rate)), make_up = dsp::gain(p.fGain), over = dsp::gain(p.fThreshold), power = 1 / p.fRatio - 1;
        auto wait = static_cast<size_t>(p.fPredelay * rate / 1000);
        for (uint32_t i = 0; i < n; i++, s += channels) {
            float top = 0;
            for (uint32_t c = 0; c < channels; c++) top = std::max(top, std::fabs(s[c]));
            level += (top > level ? up : down) * (top - level);
            float g = make_up * (level > over ? std::pow(level / over, power) : 1);
            for (uint32_t c = 0; c < channels; c++) { lines[c].write(s[c]); s[c] = lines[c].read(wait) * g; }
        }
    }
public:
    Compressor() : Effect({ 0, 10, 200, -20, 3, 4 }) {}
};

class ParamEq final : public Effect<IDirectSoundFXParamEq, DSFXParamEq> {
    std::array<dsp::Biquad, 2> filters;
    bool valid(const DSFXParamEq &p) const override { return within(p.fCenter, 80.0f, 16000.0f) && within(p.fBandwidth, 1.0f, 36.0f) && within(p.fGain, -15.0f, 15.0f); }
    void prepare() override { filters = {}; }
    void work(float *s, uint32_t n, const DSFXParamEq &p, bool now) override {
        // No higher than a third of the sound's rate.
        if (now) for (auto &f : filters) f.peak(std::min(p.fCenter, rate / 3), p.fBandwidth / 12, p.fGain, rate);
        for (uint32_t i = 0; i < n; i++) for (uint32_t c = 0; c < channels; c++, s++) *s = filters[c].run(*s);
    }
public:
    ParamEq() : Effect({ 8000, 12, 0 }) {}
};

// The environments of DSFX_I3DL2_ENVIRONMENT_PRESET_…, in their order. The rolloff is 0 and the reference 5000 Hz in all.
struct Environment { LONG room, room_hf; float decay, hf; LONG reflections; float reflections_delay; LONG reverb; float reverb_delay, diffusion, density; };
constexpr Environment environments[] = {
    { -1000, -100, 1.49f, 0.83f, -2602, 0.007f, 200, 0.011f, 100, 100 },        // the default
    { -1000, -100, 1.49f, 0.83f, -2602, 0.007f, 200, 0.011f, 100, 100 },        // generic
    { -1000, -6000, 0.17f, 0.10f, -1204, 0.001f, 207, 0.002f, 100, 100 },       // padded cell
    { -1000, -454, 0.40f, 0.83f, -1646, 0.002f, 53, 0.003f, 100, 100 },         // room
    { -1000, -1200, 1.49f, 0.54f, -370, 0.007f, 1030, 0.011f, 100, 60 },        // bathroom
    { -1000, -6000, 0.50f, 0.10f, -1376, 0.003f, -1104, 0.004f, 100, 100 },     // living room
    { -1000, -300, 2.31f, 0.64f, -711, 0.012f, 83, 0.017f, 100, 100 },          // stone room
    { -1000, -476, 4.32f, 0.59f, -789, 0.020f, -289, 0.030f, 100, 100 },        // auditorium
    { -1000, -500, 3.92f, 0.70f, -1230, 0.020f, -2, 0.029f, 100, 100 },         // concert hall
    { -1000, 0, 2.91f, 1.30f, -602, 0.015f, -302, 0.022f, 100, 100 },           // cave
    { -1000, -698, 7.24f, 0.33f, -1166, 0.020f, 16, 0.030f, 100, 100 },         // arena
    { -1000, -1000, 10.05f, 0.23f, -602, 0.020f, 198, 0.030f, 100, 100 },       // hangar
    { -1000, -4000, 0.30f, 0.10f, -1831, 0.002f, -1630, 0.030f, 100, 100 },     // carpeted hallway
    { -1000, -300, 1.49f, 0.59f, -1219, 0.007f, 441, 0.011f, 100, 100 },        // hallway
    { -1000, -237, 2.70f, 0.79f, -1214, 0.013f, 395, 0.020f, 100, 100 },        // stone corridor
    { -1000, -270, 1.49f, 0.86f, -1204, 0.007f, -4, 0.011f, 100, 100 },         // alley
    { -1000, -3300, 1.49f, 0.54f, -2560, 0.162f, -613, 0.088f, 79, 100 },       // forest
    { -1000, -800, 1.49f, 0.67f, -2273, 0.007f, -2217, 0.011f, 50, 100 },       // city
    { -1000, -2500, 1.49f, 0.21f, -2780, 0.300f, -2014, 0.100f, 27, 100 },      // mountains
    { -1000, -1000, 1.49f, 0.83f, -10000, 0.061f, 500, 0.025f, 100, 100 },      // quarry
    { -1000, -2000, 1.49f, 0.50f, -2466, 0.179f, -2514, 0.100f, 21, 100 },      // plain
    { -1000, 0, 1.65f, 1.50f, -1363, 0.008f, -1153, 0.012f, 100, 100 },         // parking lot
    { -1000, -1000, 2.81f, 0.14f, 429, 0.014f, 648, 0.021f, 80, 60 },           // sewer pipe
    { -1000, -4000, 1.49f, 0.10f, -449, 0.007f, 1700, 0.011f, 100, 100 },       // underwater
    { -1000, -600, 1.10f, 0.83f, -400, 0.005f, 500, 0.010f, 100, 100 },         // small room
    { -1000, -600, 1.30f, 0.83f, -1000, 0.010f, -200, 0.020f, 100, 100 },       // medium room
    { -1000, -600, 1.50f, 0.83f, -1600, 0.020f, -1000, 0.040f, 100, 100 },      // large room
    { -1000, -600, 1.80f, 0.70f, -1300, 0.015f, -800, 0.030f, 100, 100 },       // medium hall
    { -1000, -600, 1.80f, 0.70f, -2000, 0.030f, -1400, 0.060f, 100, 100 },      // large hall
    { -1000, -200, 1.30f, 0.90f, 0, 0.002f, 0, 0.010f, 100, 75 },               // plate
};
constexpr DSFXI3DL2Reverb parameters_of(const Environment &e) { return { e.room, e.room_hf, 0, e.decay, e.hf, e.reflections, e.reflections_delay, e.reverb, e.reverb_delay, e.diffusion, e.density, 5000 }; }

class RoomReverb final : public Effect<IDirectSoundFXI3DL2Reverb, DSFXI3DL2Reverb> {
    dsp::Room room;
    dsp::Delay early;
    float hf = 0;
    DWORD preset = 0;
    LONG quality = 2;
    bool valid(const DSFXI3DL2Reverb &p) const override {
        return within(p.lRoom, -10000, 0) && within(p.lRoomHF, -10000, 0) && within(p.flRoomRolloffFactor, 0.0f, 10.0f) && within(p.flDecayTime, 0.1f, 20.0f) && within(p.flDecayHFRatio, 0.1f, 2.0f) && within(p.lReflections, -10000, 1000)
            && within(p.flReflectionsDelay, 0.0f, 0.3f) && within(p.lReverb, -10000, 2000) && within(p.flReverbDelay, 0.0f, 0.1f) && within(p.flDiffusion, 0.0f, 100.0f) && within(p.flDensity, 0.0f, 100.0f) && within(p.flHFReference, 20.0f, 20000.0f);
    }
    void prepare() override { room.ready(static_cast<uint32_t>(rate)); early.size(static_cast<size_t>(rate * 0.4f)); hf = 0; }
    void work(float *s, uint32_t n, const DSFXI3DL2Reverb &p, bool) override {
        auto level = [](LONG hundredths) { return dsp::gain(static_cast<float>(hundredths) / 100); };
        float all = level(p.lRoom), high = level(p.lRoomHF), e = level(p.lReflections), r = level(p.lReverb), a = 1 - std::exp(-2 * PI * std::min(p.flHFReference, rate * 0.45f) / rate);
        float keep = std::clamp(0.35f + 0.5f * p.flDecayHFRatio, 0.05f, 0.98f);
        auto first = static_cast<size_t>(p.flReflectionsDelay * rate), late = first + static_cast<size_t>(p.flReverbDelay * rate);
        static constexpr float taps[4] = { 0, 0.0073f, 0.0139f, 0.0191f };
        for (uint32_t i = 0; i < n; i++, s += channels) {
            float x = channels == 2 ? (s[0] + s[1]) / 2 : s[0], near[2] = {}, l, q;
            hf += a * (x - hf);
            float f = all * (hf + high * (x - hf));
            early.write(f);
            for (int k = 0; k < 4; k++) near[k & 1] += early.read(first + static_cast<size_t>(taps[k] * rate)) * 0.6f;
            room.step(f, p.flDensity / 100, p.flDecayTime, keep, late, l, q);
            if (channels == 2) { s[0] += near[0] * e + l * r; s[1] += near[1] * e + q * r; }
            else s[0] += (near[0] + near[1]) * e + (l + q) * r / 2;
        }
    }
public:
    RoomReverb() : Effect(parameters_of(environments[0])) {}
    HRESULT SetPreset(DWORD n) override {
        if (n >= std::size(environments)) return E_INVALIDARG;
        std::lock_guard g(lock);
        preset = n;
        set = parameters_of(environments[n]);
        return S_OK;
    }
    HRESULT GetPreset(DWORD *out) override { if (!out) return E_INVALIDARG; std::lock_guard g(lock); *out = preset; return S_OK; }
    // It sounds the same in each.
    HRESULT SetQuality(LONG q) override { if (!within(q, 0, 3)) return E_INVALIDARG; std::lock_guard g(lock); quality = q; return S_OK; }
    HRESULT GetQuality(LONG *out) override { if (!out) return E_INVALIDARG; std::lock_guard g(lock); *out = quality; return S_OK; }
};

class WavesReverb final : public Effect<IDirectSoundFXWavesReverb, DSFXWavesReverb> {
    dsp::Room room;
    bool valid(const DSFXWavesReverb &p) const override { return within(p.fInGain, -96.0f, 0.0f) && within(p.fReverbMix, -96.0f, 0.0f) && within(p.fReverbTime, 0.001f, 3000.0f) && within(p.fHighFreqRTRatio, 0.001f, 0.999f); }
    void prepare() override { room.ready(static_cast<uint32_t>(rate)); }
    void work(float *s, uint32_t n, const DSFXWavesReverb &p, bool) override {
        float in = dsp::gain(p.fInGain), mix = dsp::gain(p.fReverbMix) * 0.5f, keep = std::clamp(0.3f + 0.65f * p.fHighFreqRTRatio, 0.05f, 0.95f);
        for (uint32_t i = 0; i < n; i++, s += channels) {
            float l, r;
            for (uint32_t c = 0; c < channels; c++) s[c] *= in;
            room.step(channels == 2 ? (s[0] + s[1]) / 2 : s[0], 0.5f, p.fReverbTime / 1000, keep, 0, l, r);
            if (channels == 2) { s[0] += l * mix; s[1] += r * mix; } else s[0] += (l + r) / 2 * mix;
        }
    }
public:
    WavesReverb() : Effect({ 0, 0, 1000, 0.001f }) {}
};

} // namespace

SoundEffect *new_sound_effect(const GUID &id) {
    SoundEffect *e = nullptr;
    if (id == mbi::guid_of("DAFD8210-5711-4B91-9FE3-F75B7AE279BF")) e = new Gargle;
    else if (id == mbi::guid_of("EFE6629C-81F7-4281-BD91-C9D604A95AF6")) e = new Swing<IDirectSoundFXChorus, DSFXChorus>({ 50, 10, 25, 1.1f, 1, 16, 3 }, 20);
    else if (id == mbi::guid_of("EFCA3D92-DFD8-4672-A603-7420894BAD98")) e = new Swing<IDirectSoundFXFlanger, DSFXFlanger>({ 50, 100, -50, 0.25f, 1, 2, 2 }, 4);
    else if (id == mbi::guid_of("EF3E932C-D40B-4F51-8CCF-3F98F1B29D5D")) e = new Echo;
    else if (id == mbi::guid_of("EF114C90-CD1D-484E-96E5-09CFAF912A21")) e = new Distortion;
    else if (id == mbi::guid_of("EF011F79-4000-406D-87AF-BFFB3FC39D57")) e = new Compressor;
    else if (id == mbi::guid_of("120CED89-3BF4-4173-A132-3CB406CF3231")) e = new ParamEq;
    else if (id == mbi::guid_of("EF985E71-D5C7-42D4-BA4D-2D073E2E96F4")) e = new RoomReverb;
    else if (id == mbi::guid_of("87FC0268-9A55-4360-95AA-004A1D9DE26C")) e = new WavesReverb;
    if (e) e->id = id;
    return e;
}
std::vector<mbi_interface> sound_effect_interfaces() {
    return { mbi::interface<IDirectSoundFXGargle>, mbi::interface<IDirectSoundFXChorus>, mbi::interface<IDirectSoundFXFlanger>, mbi::interface<IDirectSoundFXEcho>, mbi::interface<IDirectSoundFXDistortion>, mbi::interface<IDirectSoundFXCompressor>,
        mbi::interface<IDirectSoundFXParamEq>, mbi::interface<IDirectSoundFXI3DL2Reverb>, mbi::interface<IDirectSoundFXWavesReverb> };
}
