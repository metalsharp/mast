// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// DirectInput's force feedback, from Microsoft's documentation of DIEFFECT, on a controller's two motors or on a wheel. A motor has a
// strength and no direction, so what an effect pushes with is what the motors turn with, whichever way it points. A wheel plays
// the effects itself, see wheel.hpp, and here is only kept which of them play.
#pragma once
#include <memory>
#include "wheel.hpp"

MBI_FORWARD(IDirectInputEffect)
struct IDirectInputEffect : IUnknown {
    virtual HRESULT Initialize(HANDLE module, DWORD version, const GUID &kind) = 0;
    virtual HRESULT GetEffectGuid(GUID *out) = 0;
    virtual HRESULT GetParameters(void *effect, DWORD flags) = 0;
    virtual HRESULT SetParameters(const void *effect, DWORD flags) = 0;
    virtual HRESULT Start(DWORD iterations, DWORD flags) = 0;
    virtual HRESULT Stop() = 0;
    virtual HRESULT GetEffectStatus(DWORD *out) = 0;
    virtual HRESULT Download() = 0;
    virtual HRESULT Unload() = 0;
    virtual HRESULT Escape(void *what) = 0;
};
MBI_INTERFACE(IDirectInputEffect, IUnknown, "E7E1F7C0-88D2-11D0-9AD0-00A0C9A06E35", Initialize, GetEffectGuid, GetParameters, SetParameters, Start, Stop, GetEffectStatus, Download, Unload, Escape)

constexpr HRESULT DIERR_NOTDOWNLOADED = hr(0x80040203), DIERR_NOTEXCLUSIVEACQUIRED = hr(0x80040205), DIERR_INCOMPLETEEFFECT = hr(0x80040206), DIERR_MOREDATA = hr(0x80040202), DIERR_DEVICEFULL = hr(0x80040201), DI_DOWNLOADSKIPPED = 3;

// The effects that there are.
struct EffectKind { GUID id; const char *name; DWORD type; };
extern const EffectKind effect_kinds[];
extern const size_t effect_kind_count;
constexpr DWORD EFFECT_FEATURES = 0x200 | 0x400 | 0x8000;       // of motors: envelopes, and a start later
constexpr DWORD CONDITION_FEATURES = 0x7800;                    // what only springs and their like have

class Effect;
// What plays on one opened device.
class Forces : public std::enable_shared_from_this<Forces> {
public:
    explicit Forces(std::shared_ptr<Source> s) : source(std::move(s)), with(source->driver()) {}
    // How the device names its controls: by the program's offsets (1) or by DirectInput's numbers (2). ~0 is none.
    std::function<uint32_t(DWORD what, DWORD how)> control;
    std::function<DWORD(uint32_t control, DWORD how)> name;
    HRESULT create(const GUID &kind, const void *effect, IDirectInputEffect **out);
    // Whether the program has the device for itself alone, without which nothing plays.
    void hold(bool on);
    void center(bool on) { std::lock_guard g(lock); centered = on; }     // for when it is held
    void close();                       // the device is let go of; effects that are left do nothing
    HRESULT command(DWORD what);
    HRESULT state(DWORD &out);
    DWORD gain() { std::lock_guard g(lock); return strength; }
    void gain(DWORD v) { std::lock_guard g(lock); strength = v; if (held && wheel) wheel->gain(v); }
    // Whether the device plays a kind of effect, and what it can do with all of them, or with this one.
    bool plays(const EffectKind &kind) const;
    DWORD features() const { return with ? with->features() : EFFECT_FEATURES; }
    DWORD features(const EffectKind &kind) const { return features() & (kind.type == 4 ? CONDITION_FEATURES | 0x8000 : EFFECT_FEATURES); }
    std::vector<IDirectInputEffect *> list();       // each with a reference more
private:
    friend class Effect;
    std::shared_ptr<Source> source;
    const std::shared_ptr<Wheel> with;  // the one that told what the device can do
    std::shared_ptr<Wheel> wheel;       // the one that plays, while the program has the device
    std::mutex lock;
    std::vector<Effect *> effects;
    DWORD strength = 10000;
    bool centered = true, held = false, paused = false, off = false, running = false;
    uint64_t clock = 0, last = 0;       // us that weren't paused
    uint16_t now[2] = {};
    uint64_t time();
    void begin();
    static void tick(void *self);
    bool turn();
};
