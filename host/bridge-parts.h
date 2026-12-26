// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only

// What host/bridge.c, host/bridge-narrow.c and host/bridge-structures.c share.
#pragma once
#include <stddef.h>
#include <stdint.h>

#include "host/bridge.h"
#include "host/state.h"
#include "include/mbi.h"

#define FIELD(t, offset) (*(uint64_t *)((t) + (offset)))

// A table from numbers to numbers, whose keys are never 0 and never go.
typedef struct { uint64_t *at; size_t room, count; } Table;
uint64_t *table_find(const Table *t, uint64_t key);
void table_put(Table *t, uint64_t key, uint64_t value);

// The structures and interfaces of one bridge, by their names. It is only added to, with the lock of `tables` held.
typedef struct Structure Structure;
typedef struct Name { const char *name; const mbi_structure *of; Structure *made; const mbi_interface *interface; struct Name *next; } Name;
typedef struct Scope { Name *names[1024]; Table by_tag; } Scope;
void scope_structures(Scope *s, const mbi_structure *of, size_t count);
Scope *scope_home(const mbi_interface *of, Scope *else_);
void scope_interfaces(Scope *s, const mbi_interface *of, size_t count);
const mbi_interface *scope_interface(const Scope *s, const char *name, size_t length);
// How many bytes a structure has in the bridge, or 0 if it is not described.
uint32_t scope_size(const Scope *s, const char *name, size_t length);

// Functions and their types.
#define MOST_ARGUMENTS 40
typedef struct {
    char kind;                      // the letter; '{' for a pointer to structures, 's' for {by:NAME} too
    uint8_t where;                  // 0 in x, 1 in d, 2 on the stack, 3 two of x
    uint16_t at;                    // the register, or the place on the stack
    uint16_t far;                   // the place on the stack of an ARM64 program, where each argument has 8 bytes or more
    uint16_t size;                  // of a structure, or how many reals it has
    char way;                       // of '{': i, o, or b for both
    char counted;                   // 0 one, '*' as argument `number` says, '@' as what it points to does, '=' `number`
    uint32_t number;
    uint32_t length;                // of `name`
    const char *name;               // what '{' leads to, or what {by:NAME} is
    const void *ref;                // the interface or the types that belong to the letter
    Structure *structure;           // what `name` is, in a 32-bit process
} Argument;
typedef struct Types {
    const char *text;
    const void *const *refs;
    Scope *scope;
    char result;
    uint8_t count, plain;           // plain: only integers and pointers, with nothing to look at before or after
    uint8_t before, after;          // whether arguments or results have interfaces to look at
    uint8_t cdecl;
    uint8_t windows;                // native code has x64 Windows' convention for it: only in the build for Rosetta 2
    uint16_t stack;                 // bytes of arguments on the Mac's stack, a multiple of 16
    uint16_t far;                   // and what all take there
    uint16_t slots;                 // of 4 bytes on the stack of a 32-bit program
    const void *result_ref;
    struct Types *next;
    Argument a[];
} Types;
typedef struct {
    void *function;                 // NULL for a method of what stands for an object: its vtable has it, at `slot`
    const Types *types;
    const char *name, *module;
    uint64_t stub;                  // the guest's stub, or 0 until it is wanted
    uint32_t slot;
} Native;

// host/bridge.c
extern int bridge_level, bridge_narrow;     // what is logged; whether the process is a 32-bit program's
extern int bridge_arm;                      // or an ARM64 program's
// Whether both sides could run the other's functions, with nothing to tell of it: then what each calls the other's by are doors.
#if defined(__x86_64__)
#define DOORED (!bridge_narrow)
// A 32-bit program's functions need one too, and what comes back may be one.
uint64_t bridge_door_in(uint64_t function);
uint64_t bridge_door_out(uint64_t at);
#else
#define bridge_door_in(function) (function)
#define bridge_door_out(at) (at)
#define DOORED bridge_arm
#endif
extern uint8_t **bridge_pages;              // the guest's page table
extern __thread uint64_t bridge_current;    // the records of this thread
void bridge_say(const char *format, ...) __attribute__((format(printf, 1, 2)));
uint64_t mast_bridge_asks(uint64_t what, uint64_t a, uint64_t b, uint64_t c, uint64_t d);     // without the runtime's lock
void bridge_lock(void);                     // of `tables`; it comes after the runtime's
void bridge_unlock(void);
const Types *bridge_types(const char *text, const void *const *refs, Scope *scope);     // with that lock held, as the next
uint32_t bridge_native(void *function, const Types *types, const char *module, const char *name, uint32_t slot);
const mbi_interface *bridge_interface(const uint8_t *iid);
const mbi_interface *bridge_longer(uint64_t object, const mbi_interface *of, uint32_t slot);     // without the lock of `tables`
void bridge_see_function(uint64_t function, const char *text, const void *const *refs, Scope *scope);
// The arguments of a call of the Mac's convention, whose registers are as mast_from_native has them, as narrow_call takes
// them. Structures that go by their address are in `wholes`.
void bridge_values(const Types *types, const uint64_t *registers, uint64_t *values, uint64_t (*wholes)[4]);
// Runs `function` on this thread with the records and the stack that the guest's code needs, or gives 0.
int bridge_enter(void (*function)(void *), void *argument);

// host/bridge-structures.c: structures in both layouts.

// Memory for the time of one call of the program's. What a call left that never returned, because the program went on
// elsewhere, is found by the next: its Room was lower on the stack.
typedef struct Room {
    uint8_t *next;
    uint8_t own[4096] __attribute__((aligned(16)));
} Room;
void room_begin(Room *r);
void *room_get(Room *r, size_t size);       // zeros, at a multiple of 16
int room_has(const Room *r, uint64_t at);
void room_end(Room *r);

// Gives memory for structures that a pointer leads to. `key` is where they come from.
typedef struct Maker { void *(*get)(struct Maker *m, uint64_t key, size_t size); void *of; int stays; } Maker;
// With the lock of `tables` held; the others run without it.
Structure *structure_named(Scope *s, const char *name, size_t length);
size_t structure_size(const Structure *s, int wide);
#if defined(__x86_64__)
// Whether a structure leads to objects or functions, and what a 64-bit program has of them there: see `lend_doors` in bridge.c.
int structure_leads(Structure *s);
typedef struct { void (*object)(void *of, uint64_t object, const mbi_interface *is, Scope *scope); void (*function)(void *of, uint64_t *place, const char *types, Scope *scope); void *of; } Seen;
void structure_walk(const Structure *s, uint64_t at, const Seen *seen);
#endif
int structure_same(const Structure *s);     // whether both layouts are one, with nothing in it to convert
// The program's structures at `from` in the 64-bit layout at `to`. With `raw`, what is in them has no meaning: it only comes
// back as it was unless the function changes it. With `before`, a copy of what `from` had, only what differs from that.
void structure_widen(const Structure *s, const void *from, void *to, Maker *m, int raw, const void *before);
// And the other way. `room` has the copies that `structure_widen` made of what pointers lead to: they go back to where the
// program has it. `failed`: the function failed, and gives no objects.
void structure_shrink(const Structure *s, const void *from, void *to, Maker *m, const Room *room, int failed);

// host/bridge-narrow.c: what the fields of a structure become.
uint64_t narrow_object_in(uint32_t object, const mbi_interface *of, Scope *scope);
uint32_t narrow_object_out(uint64_t object, const mbi_interface *of, Scope *scope);
uint64_t narrow_handle_in(uint32_t handle);
uint32_t narrow_handle_out(uint64_t handle);
uint32_t narrow_pointer_out(uint64_t at);                   // a window, if it needs one
uint32_t narrow_text_out(uint64_t at, int unit);            // a copy that stays
uint32_t narrow_function_out(uint64_t function, const char *types, const void *const *refs, Scope *scope);
// The calls, and what mbi_host has for 32-bit programs.
uint64_t mast_native_narrow(uint64_t t, const Native *n);
void narrow_stub(uint8_t *to, uint32_t number, const Types *types);
void *narrow_low(const void *at, size_t size);
void *narrow_structures_in(const Structure *s, uint64_t at, uint32_t count);
void narrow_structures_out(const Structure *s, const void *from, uint64_t to, uint32_t count);
// A call of the program's function on this thread, whose records it has. The values are as x64's convention has them: a
// structure of 1, 2, 4 or 8 bytes itself, and else its address.
typedef struct { uint64_t whole, real; } Result;
Result narrow_call(uint32_t function, const Types *types, const uint64_t *values);
