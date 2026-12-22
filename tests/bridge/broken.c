// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
#include "../../include/mbi.h"
static mbi_status attach(const mbi_host *host) { (void)host; return MBI_FAILED; }
static const mbi_bridge bridge = { MBI_ABI_VERSION, sizeof(mbi_bridge), "broken", "1", "AGPL-3.0-only", 0, 0, 0, 0, attach, 0 };
__attribute__((visibility("default"))) const mbi_bridge *mbi_bridge_entry(void) { return &bridge; }
