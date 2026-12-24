// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only

// Gives the tests in runtime/src/trials.rt the system layer's registry.

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

uint64_t mast_test_effects(const void *hive, uint64_t size);
// The translator, which the fake effects never reach.
uint64_t x86_forget(uint64_t *state, uint64_t address, uint64_t size) { return 0; }
uint64_t x86_ahead(uint64_t *state, const uint64_t *starts, uint64_t count, uint64_t low, uint64_t high, void *out, uint64_t size) { return 0; }
uint64_t x86_load(uint64_t *state, const void *at, uint64_t size, uint64_t low) { return 0; }
uint64_t x86_version(void) { return 0; }
uint64_t x86_counts(void) { return 0; }
uint64_t x86_wants_collect(void) { return 0; }
uint64_t mast_span_quick(uint64_t t, uint64_t at, uint64_t size, uint64_t need) { return 0; }
uint64_t mast_ui(uint64_t w, uint64_t a, uint64_t b, uint64_t c, uint64_t d, uint64_t e, uint64_t f) { return 0; }
uint64_t x86_collect(uint64_t *state) { return 0; }
uint64_t x86_cache(uint64_t what) { return 0; }
uint64_t mast_keychain_names(uint64_t *out) { return 0; }
uint64_t mast_translations_room(uint64_t folder, const char *mine, uint64_t need) { return 0; }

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
