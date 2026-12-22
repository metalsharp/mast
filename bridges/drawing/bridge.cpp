// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// The drawing bridge's table, see include/mbi.h.
#include "drawing.hpp"

static mbi_status attach(const mbi_host *h) {
    if (h->abi_version != MBI_ABI_VERSION || h->size < sizeof(mbi_host)) return MBI_FAILED;
    host = h;
    return MBI_OK;
}

extern "C" __attribute__((visibility("default"))) const mbi_bridge *mbi_bridge_entry() {
    static const std::vector<mbi_module> modules = [] {
        std::vector<mbi_module> all;
        for (auto &part : { wic_modules(), dwrite_modules(), d2d_modules() }) all.insert(all.end(), part.begin(), part.end());
        return all;
    }();
    static const std::vector<mbi_interface> interfaces = [] {
        std::vector<mbi_interface> all;
        for (auto &part : { wic_interfaces(), dwrite_interfaces(), d2d_interfaces() }) all.insert(all.end(), part.begin(), part.end());
        return all;
    }();
    static const mbi_bridge bridge = { MBI_ABI_VERSION, sizeof(mbi_bridge), "drawing", "1.0", "AGPL-3.0-only", modules.data(), modules.size(), interfaces.data(), interfaces.size(), attach, nullptr };
    return &bridge;
}
