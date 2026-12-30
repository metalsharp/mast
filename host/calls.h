// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only

// What host/calls.c offers host/bridge.c and host/bridge-narrow.c, see there.
#pragma once
#include "host/bridge-parts.h"

// What a native function may do to a Direct3D 11 context: Native.call.
enum {
    CALL_FORGETS,                   // who knows; all functions but those that are known
    CALL_KEEPS,                     // nothing
    CALL_DROPS,                     // it may change all that is set
    CALL_CUTS,                      // it sets outputs, and what the shaders and the input stage read from may go
    CALL_GUARDS,                    // SetMultithreadProtected
    CALL_BUFFERS = 8,               // the constant buffers of a kind of shader change, and 8 is of the first of six kinds
    CALL_SETS = 16,                 // the setters that calls.s has, by the order there
    CALL_DRAWS = 56,                // the draws that it has
};
// Whether a function of a bridge calls nothing of the program's: Native.quiet. QUIET_ENDS is one after which none is known to be so.
enum { QUIET_NOT, QUIET, QUIET_ENDS };
#ifdef MAST_IOS
static inline uint8_t calls_quiet(const char *module, const char *name, const Types *types) { (void)module, (void)name, (void)types; return QUIET_NOT; }
static inline uint8_t calls_kind(const char *module, const char *name) { (void)module, (void)name; return CALL_KEEPS; }
static inline void calls_ahead(void) {}
static inline size_t calls_before_stub(uint8_t *to, const Native *n, uint32_t number) { (void)to, (void)n, (void)number; return 0; }
static inline uint8_t *calls_room(const Native *n) { (void)n; return NULL; }
static inline uint8_t calls_sight(const char *module, const char *name) { (void)module, (void)name; return 0; }
static inline void calls_drawn(const Native *n, uint64_t first) { (void)n, (void)first; }
#else
uint8_t calls_quiet(const char *module, const char *name, const Types *types);
#define CALL_MOST 128
typedef struct Crossing {
    uint32_t what, turn, start, count;
    uint64_t values[CALL_MOST];
    uint32_t more[16 * 6 + 2];
} Crossing;
extern int calls_on;                // whether there is a context whose settings are known
extern int calls_sleep[];
// Whether calls_begin and calls_end have to be there for a call.
static inline int calls_matter(uint8_t call) {
    if (call == CALL_KEEPS || call >= CALL_DRAWS) return 0;
    if (call < CALL_SETS) return 1;
    int left = __atomic_load_n(&calls_sleep[call - CALL_SETS], __ATOMIC_RELAXED);
    // Down to 0 and never up again from here, whatever other threads do: a kind that sleeps while the record has it would change unseen.
    while (left) if (__atomic_compare_exchange_n(&calls_sleep[call - CALL_SETS], &left, left - 1, 1, __ATOMIC_RELAXED, __ATOMIC_RELAXED)) return 0;
    return 1;
}
uint8_t calls_kind(const char *module, const char *name);
// Before every call of a native function, without the runtime's lock: the draws that wait go first if it could tell. `first` is the program's
// first argument. Native.sight says who can tell.
enum { SIGHT_ALL, SIGHT_NONE, SIGHT_OWN };      // SIGHT_OWN: a method of a context, which only sees its own draws
uint8_t calls_sight(const char *module, const char *name);
extern int calls_rings;
void calls_draw(const Native *n, uint64_t first);
static inline void calls_drawn(const Native *n, uint64_t first) { if (__atomic_load_n(&calls_rings, __ATOMIC_ACQUIRE) && n->sight != SIGHT_NONE) calls_draw(n, first); }
// The room that the next function needs, without any lock held.
void calls_ahead(void);
// Writes what stands before the stub of a setter or a draw with this number, and gives its size, which is 0 for all other functions. Without
// `to` it only gives the size.
size_t calls_before_stub(uint8_t *to, const Native *n, uint32_t number);
// A piece of the program's memory for code, 16 bytes longer than what stands before this function's stub, or NULL. A lock is held, always the same.
uint8_t *calls_room(const Native *n);
// Around a call of a function that isn't CALL_KEEPS: `arguments` are the program's first six.
void calls_begin(Crossing *c, const Native *n, const uint64_t *arguments);
void calls_end(Crossing *c, const uint64_t *arguments);
#endif
