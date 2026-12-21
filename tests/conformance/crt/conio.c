// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only

// The console's keys, one at a time: _getch, _kbhit and their kin, with keys that WriteConsoleInputW gives the
// console, so that no one types them.

#include "crt.h"

/* A KEY_EVENT record: its type, whether the key went down, the repeat count, the virtual key and scan codes,
   then the character. */
static void key(void *h, u16 vk, u16 scan, u16 c, int down) {
    u8 r[20] = {0};
    *(u16 *)r = 1; *(u32 *)(r + 4) = down; *(u16 *)(r + 8) = 1; *(u16 *)(r + 10) = vk; *(u16 *)(r + 12) = scan; *(u16 *)(r + 14) = c;
    u32 n;
    WriteConsoleInputW(h, r, 1, &n);
}

void test(void) {
    _set_invalid_parameter_handler((void *)on_invalid);
    void *h = CreateFileW(L"CONIN$", 0xC0000000, 3, 0, 3, 0, 0);
    FlushConsoleInputBuffer(h);
    FOR(_kbhit); SEE("cpp/c-runtime-library/reference/kbhit");
    CASE("no key"); IS("result", _kbhit(), 0);
    CASE("a key going up alone"); key(h, 0x41, 0x1E, 'a', 0); IS("result", _kbhit(), 0);
    CASE("a key"); key(h, 0x41, 0x1E, 'a', 1); key(h, 0x41, 0x1E, 'a', 0); IS("result", _kbhit(), 1);
    FOR(_getch); SEE("cpp/c-runtime-library/reference/getch-getwch");
    CASE("its character"); IS("result", _getch(), 'a');
    CASE("Shift alone gives nothing, an arrow 0xE0 then its code"); key(h, 0x10, 0x2A, 0, 1); key(h, 0x26, 0x48, 0, 1); IS("first", _getch(), 0xE0); IS("second", _getch(), 0x48);
    CASE("F1: 0 then its code"); key(h, 0x70, 0x3B, 0, 1); IS("first", _getch(), 0); IS("second", _getch(), 0x3B);
    CASE("Enter"); key(h, 0x0D, 0x1C, 13, 1); IS("result", _getch(), 13);
    FOR(_ungetch); SEE("cpp/c-runtime-library/reference/ungetch-ungetwch-ungetch-nolock-ungetwch-nolock");
    CASE("one at a time"); key(h, 0x42, 0x30, 'b', 1); IS("result", _ungetch('z'), 'z'); IS("a second", _ungetch('y'), -1);
    FOR(_getch); CASE("what was put back comes first"); IS("put back", _getch(), 'z'); IS("then the key", _getch(), 'b');
    FOR(_getwch); CASE("a character outside ASCII"); key(h, 0, 0, 0xE9, 1); IS("result", _getwch(), 0xE9);
    CASE("an arrow"); key(h, 0x25, 0x4B, 0, 1); IS("first", _getwch(), 0xE0); IS("second", _getwch(), 0x4B);
    FOR(_ungetwch); CASE("comes back"); IS("result", _ungetwch(0x3B1), 0x3B1); IS("read", _getwch(), 0x3B1);
    FOR(_kbhit); CASE("all read"); IS("result", _kbhit(), 0);
}
