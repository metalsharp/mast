// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only

// The program of M1's exit test: it prints, and its exit code has all 32 bits.

#include <stdio.h>

int main(int argc, char **argv) {
    printf("Hello from Windows, with %d argument%s.\n", argc - 1, argc == 2 ? "" : "s");
    return argc == 2 ? 0xC0DE0042 : 42;
}
