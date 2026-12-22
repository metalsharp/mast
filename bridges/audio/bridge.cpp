// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// The audio bridge's table, see include/mbi.h.
#include "audio.hpp"

static mbi_status attach(const mbi_host *h) {
    if (h->abi_version != MBI_ABI_VERSION || h->size < sizeof(mbi_host)) return MBI_FAILED;
    host = h;
    return MBI_OK;
}

template <class T> static std::vector<T> joined(std::initializer_list<std::vector<T>> parts) {
    std::vector<T> all;
    for (auto &p : parts) all.insert(all.end(), p.begin(), p.end());
    return all;
}

extern "C" __attribute__((visibility("default"))) const mbi_bridge *mbi_bridge_entry() {
    static const std::vector<mbi_module> modules = joined<mbi_module>({ { { "mmdevapi.dll", wasapi_exports, wasapi_export_count, "10.0.19041.1" } }, xaudio2_modules(), dsound_modules(), winmm_modules() });
    static const std::vector<mbi_interface> interfaces = joined<mbi_interface>({ wasapi_interfaces(), xaudio2_interfaces(), dsound_interfaces() });
    static const std::vector<mbi_structure> structures = joined<mbi_structure>({ wasapi_structures(), xaudio2_structures(), x3daudio_structures(), dsound_structures(), winmm_structures() });
    static const mbi_bridge bridge = { MBI_ABI_VERSION, sizeof(mbi_bridge), "audio", "1.0", "AGPL-3.0-only", modules.data(), modules.size(), interfaces.data(), interfaces.size(), attach, audio::leave, structures.data(), structures.size() };
    return &bridge;
}
