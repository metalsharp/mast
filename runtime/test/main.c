// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only

// Gives the tests in runtime/src/trials.rt the system layer's registry.

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

uint64_t mast_test_effects(const void *hive, uint64_t size);
// The translator, which the fake effects never reach.
uint64_t x86_forget(uint64_t *state, uint64_t address, uint64_t size) { return 0; }

int main(int argc, char **argv) {
    FILE *f = argc == 2 ? fopen(argv[1], "rb") : NULL;
    if (!f) { fputs("effects SYSTEM.HIVE\n", stderr); return 2; }
    static char hive[1 << 24];
    size_t size = fread(hive, 1, sizeof hive, f);
    fclose(f);
    uint64_t bad = mast_test_effects(hive, size);
    printf("fake effects: %llu checks failed\n", bad);
    return bad != 0;
}
