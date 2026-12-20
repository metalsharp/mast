// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only

#include <windows.h>
__declspec(dllexport) int helper(void) { return (int)GetTickCount64() & 1; }
