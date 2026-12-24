// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
// A 32-bit program for `mast check`: InterlockedIncrement is an export in 32 bits only, and msvcp140.dll isn't Windows'.
extern long(__stdcall *const plus)(long volatile *) __asm__("__imp__InterlockedIncrement@4");
__declspec(dllimport) void other(void);
int main(void) { long n = 1; other(); return plus(&n) != 2; }
