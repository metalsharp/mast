// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// The effects of DirectSound's buffers, for dsound.cpp.
#pragma once
#include "engine.hpp"

class SoundEffect {
public:
    GUID id{};                          // GUID_DSFX_…
    virtual IUnknown *object() = 0;     // whose references keep this
    virtual void ready(uint32_t channels, uint32_t rate) = 0;
    virtual void run(float *sound, uint32_t frames) = 0;        // in place
protected:
    ~SoundEffect() = default;
};
// The effect of a class, with a reference, or NULL if it isn't one of the nine.
SoundEffect *new_sound_effect(const GUID &id);
std::vector<mbi_interface> sound_effect_interfaces();
