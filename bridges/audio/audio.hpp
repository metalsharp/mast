// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// What the parts of the audio bridge have for each other: each DLL's exports and interfaces, for bridge.cpp.
#pragma once
#include "engine.hpp"

extern const mbi_export wasapi_exports[];
extern const size_t wasapi_export_count;
std::vector<mbi_interface> wasapi_interfaces();
std::vector<mbi_structure> wasapi_structures();
std::vector<mbi_module> xaudio2_modules();
std::vector<mbi_interface> xaudio2_interfaces();
std::vector<mbi_structure> xaudio2_structures();
std::vector<mbi_module> dsound_modules();
std::vector<mbi_interface> dsound_interfaces();
std::vector<mbi_structure> dsound_structures();
std::vector<mbi_module> winmm_modules();
std::vector<mbi_structure> winmm_structures();
// X3DAudio's two functions. Initialize gave nothing in the DLLs of its own.
mbi_export x3daudio_initialize(bool gives);
mbi_export x3daudio_calculate();
std::vector<mbi_structure> x3daudio_structures();

// A device's name for Windows, and the device of one.
std::u16string endpoint_id(const audio::Device &device);
bool device_of(const WCHAR *id, audio::Device &out);
// How loud a sound from a direction is in each speaker, see x3daudio.cpp.
void audio_pan(uint32_t mask, uint32_t channels, float x, float z, float spread, float *levels);
