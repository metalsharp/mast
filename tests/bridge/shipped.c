// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only

// Whose mbiother.dll a program with one of its own gets: argv[1] is what Added(5, 2) is to be.
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
__declspec(dllimport) int64_t Added(int64_t, int64_t);
int main(int argc, char **argv) {
    long long got = Added(5, 2);
    printf("Added: %lld\n", got);
    return argc < 2 || got != atoi(argv[1]);
}
