// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only

#include <windows.h>
__declspec(dllimport) int helper(void);
int main(void) { MessageBoxA(0, "x", "y", 0); return helper(); }
