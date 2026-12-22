// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// The input bridge's table, see include/mbi.h.
#include "hid.hpp"

static mbi_status attach(const mbi_host *h) {
    if (h->abi_version != MBI_ABI_VERSION || h->size < sizeof(mbi_host)) return MBI_FAILED;
    host = h;
    return MBI_OK;
}
static void detach() { hid::leave(); pads::leave(); }

extern "C" __attribute__((visibility("default"))) const mbi_bridge *mbi_bridge_entry() {
    static const std::vector<mbi_module> modules = [] {
        std::vector<mbi_module> all;
        for (auto &part : { xinput_modules(), dinput_modules(), hid_modules(), setup_modules() }) all.insert(all.end(), part.begin(), part.end());
        return all;
    }();
    static const std::vector<mbi_interface> interfaces = [] {
        auto all = dinput_interfaces();
        all.push_back(mbi::interface<IClassFactory>);
        return all;
    }();
    static const std::vector<mbi_structure> structures = [] {
        std::vector<mbi_structure> all;
        for (auto &part : { dinput_structures(), hidp_structures(), setup_structures() }) all.insert(all.end(), part.begin(), part.end());
        return all;
    }();
    static const mbi_bridge bridge = { MBI_ABI_VERSION, sizeof(mbi_bridge), "input", "1.0", "AGPL-3.0-only", modules.data(), modules.size(), interfaces.data(), interfaces.size(), attach, detach, structures.data(), structures.size() };
    return &bridge;
}
