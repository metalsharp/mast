// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only

// host/bridge-structures.c: the structures that bridges describe, see mbi_structure in include/mbi.h: their layouts in
// 32-bit and 64-bit programs, and the conversion from one to the other. "near" is the 32-bit layout, the program's, and
// "far" the 64-bit one, the bridge's. docs/specification.md has the design.

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "host/bridge-parts.h"

// Names.

static uint32_t name_hash(const char *name, size_t length) {
    uint32_t h = 2166136261u;
    for (size_t i = 0; i < length; i++) h = (h ^ (uint8_t)name[i]) * 16777619u;
    return h ^ h >> 15;
}
static Name *name_of(const Scope *s, const char *name, size_t length) {
    if (!s) return NULL;
    Name *n = s->names[name_hash(name, length) % 1024];
    while (n && (strncmp(n->name, name, length) || n->name[length])) n = n->next;
    return n;
}
static Name *name_add(Scope *s, const char *name) {
    Name *n = name_of(s, name, strlen(name));
    if (n) return n;
    Name **list = &s->names[name_hash(name, strlen(name)) % 1024];
    n = calloc(1, sizeof *n);
    n->name = name;
    n->next = *list;
    *list = n;
    return n;
}
void scope_structures(Scope *s, const mbi_structure *of, size_t count) {
    for (size_t i = 0; i < count; i++) {
        Name *n = name_add(s, of[i].name);
        if (n->of) continue;
        n->of = &of[i];
        if (of[i].tag) table_put(&s->by_tag, of[i].tag, (uint64_t)n);
    }
}
void scope_interfaces(Scope *s, const mbi_interface *of, size_t count) {
    for (size_t i = 0; i < count; i++) if (of[i].name) { Name *n = name_add(s, of[i].name); if (!n->interface) n->interface = &of[i]; }
}
const mbi_interface *scope_interface(const Scope *s, const char *name, size_t length) { Name *n = name_of(s, name, length); return n ? n->interface : NULL; }
uint32_t scope_size(const Scope *s, const char *name, size_t length) { Name *n = name_of(s, name, length); return n && n->of ? n->of->size : 0; }

// Layouts.

enum Kind { PLAIN, SIZE, LONG, POINTER, TEXT, WIDE_TEXT, HANDLE, OBJECT, CALL, NESTED, TO, CHAIN, SELF, SELF_SIZE };
typedef struct Field {
    uint8_t kind;
    uint8_t choice;                 // 0 always there; '=' if the selector has one of the values, '&' one of their bits, '?' if no other
    uint8_t first;                  // whether a choice begins here
    uint16_t near_unit, far_unit;   // the size of one
    uint32_t near, far;             // where it is
    uint32_t count;
    int counter, selector;          // the numbers of the fields that say how many TO leads to, and which member is there, or -1
    uint32_t fixed;                 // of TO without a counter
    uint32_t value_count;
    int64_t *values;
    Structure *other;               // of NESTED and TO
    const mbi_interface *interface;
    const char *types;              // of CALL
    char *counter_name, *selector_name, *name;
} Field;
struct Structure {
    const char *name;
    Scope *scope;
    int state;                      // 0 named only, 1 being made, 2 made, 3 it can't be used
    int same;
    uint32_t near_size, far_size, near_align, far_align;
    uint32_t near_pack, far_pack;
    int self;                       // the number of the field with the structure's own size, or -1
    int count;
    Field *fields;
#if defined(__x86_64__)
    int leads;                      // 0 not known, 1 asked now, 2 no, 3 yes
#endif
};

static const struct { const char *name; uint8_t kind, near, far; } kinds[] = {
    { "u8", PLAIN, 1, 1 }, { "i8", PLAIN, 1, 1 }, { "u16", PLAIN, 2, 2 }, { "i16", PLAIN, 2, 2 }, { "u32", PLAIN, 4, 4 }, { "i32", PLAIN, 4, 4 },
    { "u64", PLAIN, 8, 8 }, { "i64", PLAIN, 8, 8 }, { "f32", PLAIN, 4, 4 }, { "f64", PLAIN, 8, 8 }, { "bytes", PLAIN, 1, 1 },
    { "size", SIZE, 4, 8 }, { "long", LONG, 4, 8 }, { "ptr", POINTER, 4, 8 }, { "str", TEXT, 4, 8 }, { "wstr", WIDE_TEXT, 4, 8 },
    { "handle", HANDLE, 4, 8 }, { "chain", CHAIN, 4, 8 }, { "self", SELF, 4, 4 }, { "self:size", SELF_SIZE, 4, 8 },
};

static int make(Structure *s, const char *fields, uint32_t size);
static Structure *named(Scope *s, const char *name, size_t length);

// The end of a part of a description that goes on to one of `ends`, outside of braces.
static const char *part_end(const char *c, const char *end, const char *ends) {
    int depth = 0;
    for (; c < end; c++) {
        if (*c == '{') depth++;
        else if (*c == '}') depth--;
        else if (!depth && strchr(ends, *c)) break;
    }
    return c;
}
static char *part(const char *from, const char *end) { return strndup(from, end - from); }

// One kind, with its count. False if there is no such kind.
static int read_kind(Structure *s, Field *f, const char *c, const char *end) {
    f->count = 1;
    f->counter = f->selector = -1;
    f->fixed = 1;
    const char *star = NULL;
    for (const char *p = c; (p = part_end(p, end, "*")) < end; p++) star = p;
    if (end - c > 4 && !memcmp(c, "ptr>", 4)) {
        const char *to = star ? star : end;
        f->kind = TO;
        f->near_unit = 4;
        f->far_unit = 8;
        f->other = named(s->scope, c + 4, to - c - 4);
        if (star && star[1] == '=') f->fixed = (uint32_t)strtoul(star + 2, NULL, 0);
        else if (star) f->counter_name = part(star + 1, end);
        return f->other != NULL;
    }
    if (star) {
        char *stop;
        f->count = (uint32_t)strtoul(star + 1, &stop, 0);
        if (stop != end || !f->count) return 0;
        end = star;
    }
    size_t length = end - c;
    for (size_t i = 0; i < sizeof kinds / sizeof *kinds; i++)
        if (strlen(kinds[i].name) == length && !memcmp(kinds[i].name, c, length)) {
            f->kind = kinds[i].kind;
            f->near_unit = kinds[i].near;
            f->far_unit = kinds[i].far;
            return 1;
        }
    if (length > 5 && !memcmp(c, "call:", 5)) {
        *f = (Field){ .kind = CALL, .near_unit = 4, .far_unit = 8, .count = f->count, .counter = -1, .selector = -1, .types = part(c + 5, end) };
        return 1;
    }
    if (length > 7 && !memcmp(c, "object:", 7)) {
        f->kind = OBJECT;
        f->near_unit = 4;
        f->far_unit = 8;
        f->interface = scope_interface(s->scope, c + 7, length - 7);
        return f->interface != NULL;
    }
    f->kind = NESTED;
    f->other = named(s->scope, c, length);
    if (!f->other) return 0;
    if (f->other->near_size > 65535 || f->other->far_size > 65535) return 0;
    f->near_unit = (uint16_t)f->other->near_size;
    f->far_unit = (uint16_t)f->other->far_size;
    return 1;
}
static uint32_t align_of(const Structure *s, const Field *f, int wide) {
    uint32_t a = f->kind == NESTED ? (wide ? f->other->far_align : f->other->near_align) : wide ? f->far_unit : f->near_unit, most = wide ? s->far_pack : s->near_pack;
    return a < most ? a : most;
}
static int field_named(const Structure *s, const char *name) {
    for (int i = 0; i < s->count; i++) if (s->fields[i].name && !strcmp(s->fields[i].name, name)) return i;
    return -1;
}
static uint32_t rounded(uint32_t n, uint32_t unit) { return (n + unit - 1) / unit * unit; }

static int wrong(Structure *s, const char *from, const char *end) {
    bridge_say("the description of the structure %s has something that Mast doesn't know: %.*s", s->name, (int)(end - from), from);
    s->state = 3;
    return 0;
}
static int make(Structure *s, const char *c, uint32_t size) {
    s->state = 1;
    s->near_pack = s->far_pack = 16;
    s->self = -1;
    s->same = 1;
    int room = 0;
    while (*c) {
        if (isspace(*c)) { c++; continue; }
        const char *end = c;
        while (*end && !isspace(*end)) end++;
        if (end - c > 5 && !memcmp(c, "pack=", 5)) { s->near_pack = s->far_pack = (uint32_t)atoi(c + 5); if (!s->near_pack) return wrong(s, c, end); c = end; continue; }
        const char *colon = memchr(c, ':', end - c);
        if (!colon) return wrong(s, c, end);
        const char *kind = colon + 1;
        int members = end - kind > 6 && !memcmp(kind, "union:", 6), first = 1;
        if (members) kind += 6;
        do {
            const char *stop = members ? part_end(kind, end, "|") : end, *test = members ? part_end(kind, stop, "@") : stop;
            if (s->count == room) s->fields = realloc(s->fields, (room = room ? 2 * room : 8) * sizeof *s->fields);
            Field *f = &s->fields[s->count];
            *f = (Field){0};
            if (!read_kind(s, f, kind, test)) return wrong(s, c, end);
            f->name = first ? part(c, colon) : NULL;
            if (members) {
                f->first = (uint8_t)first;
                f->choice = '?';
                if (test < stop) {
                    const char *how = part_end(test, stop, "=&");
                    if (how == stop) return wrong(s, c, end);
                    f->choice = (uint8_t)*how;
                    f->selector_name = part(test + 1, how);
                    f->values = calloc(stop - how, sizeof *f->values);
                    for (const char *v = how + 1; v < stop; v++) { char *after; f->values[f->value_count++] = strtoll(v, &after, 0); if (after == v) return wrong(s, c, end); v = after; }
                }
            }
            if (f->kind == SELF || f->kind == SELF_SIZE) s->self = s->count;
            s->count++;
            first = 0;
            kind = stop + 1;
        } while (members && kind < end);
        c = end;
    }
    for (int i = 0; i < s->count; i++) {
        Field *f = &s->fields[i];
        if (f->counter_name && (f->counter = field_named(s, f->counter_name)) < 0) return wrong(s, f->counter_name, f->counter_name + strlen(f->counter_name));
        if (f->selector_name && (f->selector = field_named(s, f->selector_name)) < 0) return wrong(s, f->selector_name, f->selector_name + strlen(f->selector_name));
        if (f->kind != PLAIN && !(f->kind == NESTED && f->other->same)) s->same = 0;
    }
    for (int wide = 0; wide < 2; wide++) {
        uint32_t at = 0, most = 1;
        for (int i = 0; i < s->count; ) {
            // The members of a union share the place where the strictest of them may be.
            int last = i + 1;
            while (last < s->count && s->fields[last].choice && !s->fields[last].first) last++;
            uint32_t unit = 1, longest = 0;
            for (int k = i; k < last; k++) {
                uint32_t a = align_of(s, &s->fields[k], wide), n = (wide ? s->fields[k].far_unit : s->fields[k].near_unit) * s->fields[k].count;
                if (a > unit) unit = a;
                if (n > longest) longest = n;
            }
            at = rounded(at, unit);
            for (int k = i; k < last; k++) { if (wide) s->fields[k].far = at; else s->fields[k].near = at; }
            at += rounded(longest, last - i > 1 ? unit : 1);
            if (unit > most) most = unit;
            i = last;
        }
        if (wide) { s->far_size = rounded(at, most); s->far_align = most; } else { s->near_size = rounded(at, most); s->near_align = most; }
    }
    if (s->near_size != s->far_size) s->same = 0;
    if (size && size != s->far_size) {
        bridge_say("the description of the structure %s has %u bytes, and the bridge's has %u", s->name, s->far_size, size);
        s->state = 3;
        return 0;
    }
    s->state = 2;
    return 1;
}
// A structure by its name; and for a kind or an interface's name, one with a field of it.
static Structure *named(Scope *scope, const char *name, size_t length) {
    Name *n = name_of(scope, name, length);
    if (n && n->made) {
        // One that is being made can be led to, but not be a part of itself: its size is 0 still.
        return n->made->state == 3 ? NULL : n->made;
    }
    Structure *s = calloc(1, sizeof *s);
    s->scope = scope;
    if (n && n->of) {
        n->made = s;
        s->name = n->name;
        return make(s, n->of->fields, n->of->size) ? s : NULL;
    }
    char *own = NULL, *fields = NULL;
    asprintf(&own, "=%.*s", (int)length, name);
    asprintf(&fields, n && n->interface ? "value:object:%.*s" : "value:%.*s", (int)length, name);
    Name *simple = name_of(scope, own, strlen(own));
    if (simple) { free(s); free(own); free(fields); return simple->made; }
    s->name = own;
    // Not a name of nothing, which would be looked for again without end.
    int known = n != NULL || !strncmp(name, "ptr>", 4) || !strncmp(name, "object:", 7) || !strncmp(name, "call:", 5);
    for (size_t i = 0; !known && i < sizeof kinds / sizeof *kinds; i++) known = strlen(kinds[i].name) == length && !memcmp(kinds[i].name, name, length);
    if (!known || !make(s, fields, 0)) { free(fields); free(s); free(own); return NULL; }
    free(fields);
    name_add(scope, own)->made = s;
    return s;
}
Structure *structure_named(Scope *scope, const char *name, size_t length) { return scope ? named(scope, name, length) : NULL; }
size_t structure_size(const Structure *s, int wide) { return wide ? s->far_size : s->near_size; }
int structure_same(const Structure *s) { return s->same; }

// Room.

typedef struct Block { struct Block *next; uint64_t of; size_t size; uint8_t bytes[] __attribute__((aligned(16))); } Block;
static __thread Block *blocks;
static void drop(uint64_t below) {
    while (blocks && blocks->of <= below) { Block *b = blocks; blocks = b->next; free(b); }
}
// The stack grows down, so what belongs to a Room at this address or below is a call's that is over.
void room_begin(Room *r) { r->next = r->own; drop((uint64_t)r); }
void room_end(Room *r) { drop((uint64_t)r); }
void *room_get(Room *r, size_t size) {
    size = (size + 15) & ~(size_t)15;
    if (size <= (size_t)(r->own + sizeof r->own - r->next)) { void *at = r->next; r->next += size; memset(at, 0, size); return at; }
    Block *b = calloc(1, sizeof *b + size);
    if (!b) abort();
    *b = (Block){ blocks, (uint64_t)r, size };
    blocks = b;
    return b->bytes;
}
int room_has(const Room *r, uint64_t at) {
    if (at >= (uint64_t)r->own && at < (uint64_t)r->own + sizeof r->own) return 1;
    for (const Block *b = blocks; b && b->of == (uint64_t)r; b = b->next) if (at >= (uint64_t)b->bytes && at < (uint64_t)b->bytes + b->size) return 1;
    return 0;
}

// Conversion.

static uint64_t get(const void *at, uint32_t size) { uint64_t v = 0; memcpy(&v, at, size); return v; }
// Writes only what changes, since what a call only reads may lie where the program can't write.
static void put(void *at, uint64_t v, uint32_t size) { if (memcmp(at, &v, size)) memcpy(at, &v, size); }

static uint32_t number_at(const Structure *s, int i, const void *at, int wide) {
    const Field *f = &s->fields[i];
    uint32_t unit = wide ? f->far_unit : f->near_unit;
    return (uint32_t)get((const char *)at + (wide ? f->far : f->near), unit > 8 ? 8 : unit);
}
// Whether a member of a union is the one. `found` says whether one before it was.
static int is_there(const Structure *s, const Field *f, const void *at, int wide, int *found) {
    if (!f->choice) return 1;
    if (f->first) *found = 0;
    if (*found) return 0;
    if (f->choice == '?') return *found = 1;
    uint32_t v = number_at(s, f->selector, at, wide), unit = s->fields[f->selector].near_unit, mask = unit < 4 ? (1u << 8 * unit) - 1 : 0xFFFFFFFF;
    for (uint32_t i = 0; i < f->value_count; i++)
        if (f->choice == '=' ? v == ((uint32_t)f->values[i] & mask) : (v & (uint32_t)f->values[i]) != 0) return *found = 1;
    return 0;
}
static uint32_t many(const Structure *s, const Field *f, const void *at, int wide) { return f->counter < 0 ? f->fixed : number_at(s, f->counter, at, wide); }
// An older version of a structure ends where a field of the newer one begins: the same place in the other layout.
static uint32_t other_size(const Structure *s, uint32_t given, int wide) {
    if (given == (wide ? s->far_size : s->near_size)) return wide ? s->near_size : s->far_size;
    for (int i = 0; i < s->count; i++) if (given == (wide ? s->fields[i].far : s->fields[i].near)) return wide ? s->fields[i].near : s->fields[i].far;
    return given;
}
// How much of a structure is there: all of it, or what its field for that says. One of 0 is none that says anything.
static uint32_t extent(const Structure *s, const void *at, int wide) {
    uint32_t whole = wide ? s->far_size : s->near_size;
    if (s->self < 0) return whole;
    uint32_t n = number_at(s, s->self, at, wide);
    return n && n < whole ? n : whole;
}
#define MOST_STRUCTURES 0x100000

// The structure of a chain, by its tag; those without a description are passed over.
static const Structure *linked(const Structure *s, uint64_t *at, int wide) {
    for (int i = 0; *at && i < 1000; i++) {
        uint32_t tag = (uint32_t)get((const void *)*at, 4);
        bridge_lock();
        uint64_t *n = table_find(&s->scope->by_tag, tag);
        Structure *found = n ? named(s->scope, ((Name *)*n)->name, strlen(((Name *)*n)->name)) : NULL;
        bridge_unlock();
        if (found) return found;
        if (bridge_level >= MBI_LOG_INFO) bridge_say("a structure in a chain has the tag %u, which its bridge doesn't describe", tag);
        *at = wide ? get((const void *)(*at + 8), 8) : get((const void *)(*at + 4), 4);
    }
    return NULL;
}

void structure_widen(const Structure *s, const void *from, void *to, Maker *m, int raw, const void *before) {
    uint32_t end = extent(s, from, 0);
    int found = 0;
    for (int i = 0; i < s->count; i++) {
        const Field *f = &s->fields[i];
        if (!is_there(s, f, from, 0, &found) || f->near + (uint64_t)f->near_unit * f->count > end) continue;
        const char *p = (const char *)from + f->near, *old = before ? (const char *)before + f->near : NULL;
        char *q = (char *)to + f->far;
        if (f->kind == PLAIN) { if (!old || memcmp(p, old, f->near_unit * f->count)) memcpy(q, p, f->near_unit * f->count); continue; }
        for (uint32_t k = 0; k < f->count; k++, p += f->near_unit, q += f->far_unit, old = old ? old + f->near_unit : NULL) {
            if (f->kind == NESTED) { structure_widen(f->other, p, q, m, raw, old); continue; }
            uint32_t v = (uint32_t)get(p, 4);
            if (old && !memcmp(p, old, 4)) continue;
            uint64_t w = v;
            if (f->kind == SELF) { v = other_size(s, v, 0); memcpy(q, &v, 4); continue; }
            switch (raw && f->kind != SELF_SIZE ? POINTER : f->kind) {
            case SELF_SIZE: w = other_size(s, v, 0); break;
            case LONG: w = (uint64_t)(int64_t)(int32_t)v; break;
            case HANDLE: w = narrow_handle_in(v); break;
            case OBJECT: w = narrow_object_in(v, f->interface, s->scope); break;
            case CALL: if (v) { bridge_see_function(v, f->types, NULL, s->scope); w = bridge_door_in(v); } break;
            case TO: {
                uint32_t n = many(s, f, from, 0);
                // A resource's number is no address, and neither is a count without an array.
                if (v < 0x10000 || !n || n > MOST_STRUCTURES || f->other->same) break;
                char *copy = m->get(m, v, (size_t)n * f->other->far_size);
                for (uint32_t j = 0; j < n; j++) structure_widen(f->other, (const char *)(uint64_t)v + (size_t)j * f->other->near_size, copy + (size_t)j * f->other->far_size, m, 0, NULL);
                w = (uint64_t)copy;
                break;
            }
            case CHAIN: {
                uint64_t at = v;
                const Structure *next = v < 0x10000 ? NULL : linked(s, &at, 0);
                w = 0;
                if (!next) break;
                char *copy = m->get(m, at, next->far_size);
                structure_widen(next, (const void *)at, copy, m, 0, NULL);
                w = (uint64_t)copy;
                break;
            }
            }
            memcpy(q, &w, 8);
        }
    }
}

static uint32_t shrunk(const Structure *s, const Field *f, const void *from, uint64_t v, char *q, Maker *m, const Room *room, int failed) {
    // What is below 4 GB is the program's already, or comes back as it was.
    if (v >> 32 == 0) return (uint32_t)v;
    if (room && room_has(room, v)) {
        // The copy of what the program has: its results go there.
        uint64_t there = get(q, 4);
        const Structure *other = f->kind == TO ? f->other : linked(s, &there, 0);
        uint32_t n = 1;
        if (f->kind == TO && f->counter >= 0) {
            // No more than the program had room for: the count goes back after this.
            const char *mine = q - f->near;
            uint32_t had = number_at(s, f->counter, mine, 0);
            n = many(s, f, from, 1);
            if (had < n) n = had;
        } else if (f->kind == TO) n = f->fixed;
        if (other && there) for (uint32_t j = 0; j < n; j++) structure_shrink(other, (const char *)v + (size_t)j * other->far_size, (char *)there + (size_t)j * other->near_size, m, room, failed);
        return (uint32_t)get(q, 4);
    }
    uint64_t at = v;
    const Structure *other = f->kind == TO ? f->other : linked(s, &at, 1);
    uint32_t n = f->kind == TO ? many(s, f, from, 1) : 1;
    if (!other || !n || n > MOST_STRUCTURES) return 0;
    // To be the same memory is better than to be a copy that stays, where nothing has to change.
    if (f->kind == TO && other->same && m->stays) return narrow_pointer_out(v);
    char *copy = m->get(m, at, (size_t)n * other->near_size);
    if (!copy) return 0;
    memset(copy, 0, (size_t)n * other->near_size);
    for (uint32_t j = 0; j < n; j++) structure_shrink(other, (const char *)at + (size_t)j * other->far_size, copy + (size_t)j * other->near_size, m, NULL, failed);
    return (uint32_t)(uint64_t)copy;
}

void structure_shrink(const Structure *s, const void *from, void *to, Maker *m, const Room *room, int failed) {
    uint32_t end = extent(s, from, 1);
    // What pointers lead to first, while the program's own counts are still there.
    for (int pass = 0; pass < 2; pass++) {
        int found = 0;
        for (int i = 0; i < s->count; i++) {
            const Field *f = &s->fields[i];
            // Asked for in both passes, so that `found` is right in each.
            if (!is_there(s, f, from, 1, &found) || f->far + (uint64_t)f->far_unit * f->count > end) continue;
            if (pass == (f->kind == TO || f->kind == CHAIN)) continue;
            const char *p = (const char *)from + f->far;
            char *q = (char *)to + f->near;
            if (f->kind == PLAIN) { if (memcmp(q, p, f->far_unit * f->count)) memcpy(q, p, f->far_unit * f->count); continue; }
            for (uint32_t k = 0; k < f->count; k++, p += f->far_unit, q += f->near_unit) {
                if (f->kind == NESTED) { structure_shrink(f->other, p, q, m, room, failed); continue; }
                uint64_t v = get(p, f->far_unit), w = v;
                switch (f->kind) {
                case SELF: case SELF_SIZE: w = other_size(s, (uint32_t)v, 1); break;
                // More than a 32-bit program can count, such as a card's memory, is as much as it can.
                case SIZE: w = v >> 32 && (int64_t)v > 0 ? 0xFFFFFFFF : v; break;
                case HANDLE: w = narrow_handle_out(v); break;
                case POINTER: w = narrow_pointer_out(v); break;
                case TEXT: case WIDE_TEXT: w = narrow_text_out(v, f->kind == TEXT ? 1 : 2); break;
                case OBJECT: w = v >> 32 && failed ? 0 : narrow_object_out(v, f->interface, s->scope); break;
                case CALL: w = narrow_function_out(v, f->types, NULL, s->scope); break;
                case TO: case CHAIN: w = shrunk(s, f, from, v, q, m, room, failed); break;
                }
                put(q, w, 4);
            }
        }
    }
}

#if defined(__x86_64__)
int structure_leads(Structure *s) {
    if (s->leads) return s->leads == 3;
    s->leads = 1;
    int r = 0;
    for (int i = 0; i < s->count; i++) {
        const Field *f = &s->fields[i];
        r |= f->kind == OBJECT || f->kind == CALL || ((f->kind == NESTED || f->kind == TO) && f->other && structure_leads(f->other));
    }
    s->leads = r ? 3 : 2;
    return r;
}
void structure_walk(const Structure *s, uint64_t at, const Seen *seen) {
    uint32_t end = extent(s, (const void *)at, 1);
    int found = 0;
    for (int i = 0; i < s->count; i++) {
        const Field *f = &s->fields[i];
        if (!is_there(s, f, (const void *)at, 1, &found) || f->far + (uint64_t)f->far_unit * f->count > end) continue;
        if (f->kind != OBJECT && f->kind != CALL && !((f->kind == NESTED || f->kind == TO) && f->other->leads == 3)) continue;
        uint64_t p = at + f->far;
        for (uint32_t k = 0; k < f->count; k++, p += f->far_unit) {
            if (f->kind == NESTED) { structure_walk(f->other, p, seen); continue; }
            uint64_t v = get((const void *)p, 8);
            if (v < 0x10000) continue;
            if (f->kind == OBJECT) seen->object(seen->of, v, f->interface, s->scope);
            else if (f->kind == CALL) seen->function(seen->of, (uint64_t *)p, f->types, s->scope);
            else {
                uint32_t n = many(s, f, (const void *)at, 1);
                if (n <= MOST_STRUCTURES) for (uint32_t j = 0; j < n; j++) structure_walk(f->other, v + (uint64_t)j * f->other->far_size, seen);
            }
        }
    }
}
#endif
