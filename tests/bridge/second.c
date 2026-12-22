// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only

// A second bridge that works and has mbiother.dll too: for the order of bridges and bridge.conf's `with`.
#include "../../include/mbi.h"
static int64_t added(int64_t a, int64_t b) { return a + b + 100; }
static const mbi_export others[] = { { "Added", (void *)added, "lll", 0, 0 } };
static const mbi_module modules[] = { { "mbiother.dll", others, 1, 0 } };
static mbi_status attach(const mbi_host *host) { (void)host; return MBI_OK; }
static const mbi_bridge bridge = { MBI_ABI_VERSION, sizeof(mbi_bridge), "second", "1", "AGPL-3.0-only", modules, 1, 0, 0, attach, 0 };
__attribute__((visibility("default"))) const mbi_bridge *mbi_bridge_entry(void) { return &bridge; }
