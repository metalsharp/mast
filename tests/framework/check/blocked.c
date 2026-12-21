// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only

#include <windows.h>
__declspec(dllimport) int helper(void);
int main(void) { UserHandleGrantAccess(0, 0, 0); return helper(); }
