// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// The network bridge's table, see include/mbi.h.
#include "handles.hpp"

static mbi_status attach(const mbi_host *h) {
    if (h->abi_version != MBI_ABI_VERSION || h->size < sizeof(mbi_host)) return MBI_FAILED;
    host = h;
    return MBI_OK;
}
static void detach() { net::leave_program(); }

extern "C" __attribute__((visibility("default"))) const mbi_bridge *mbi_bridge_entry() {
    static const std::vector<mbi_export> wininet = [] { auto all = net::wininet_exports(); auto more = net::cache_exports(); all.insert(all.end(), more.begin(), more.end()); return all; }();
    static const std::vector<mbi_export> winhttp = net::winhttp_exports();
    static const mbi_module modules[] = {
        { "wininet.dll", wininet.data(), wininet.size(), "11.0.19041.1" },
        { "winhttp.dll", winhttp.data(), winhttp.size(), "10.0.19041.1" },
    };
    static const std::vector<mbi_structure> structures = [] { auto all = net::wininet_structures(); auto more = net::winhttp_structures(); all.insert(all.end(), more.begin(), more.end()); return all; }();
    static const mbi_bridge bridge = { MBI_ABI_VERSION, sizeof(mbi_bridge), "net", "1.0", "AGPL-3.0-only", modules, 2, nullptr, 0, attach, detach, structures.data(), structures.size() };
    return &bridge;
}
