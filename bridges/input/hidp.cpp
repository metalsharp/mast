// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// Report descriptors, and the HidP_ functions of hid.dll from Microsoft's documentation of hidpi.h.
//
// Partial: HidP_TranslateUsagesToI8042ScanCodes isn't there, and of delimiters only the first usage counts.
#include <algorithm>
#include <cmath>
#include "hidp.hpp"

// HIDP_LINK_COLLECTION_NODE. The last is the program's own pointer.
struct HIDP_NODE { WORD usage, page, parent, children, next, first; DWORD kind; uint64_t context; };
MBI_STRUCTURE(HIDP_NODE, "usage:u16 page:u16 parent:u16 children:u16 next:u16 first:u16 kind:u32 context:ptr")

namespace hid {

const Preparsed *check(const void *data) { auto *p = static_cast<const Preparsed *>(data); return p && !memcmp(p->magic, "MastHID", 8) ? p : nullptr; }

uint32_t bits(const uint8_t *r, size_t size, uint32_t at, uint32_t count) {
    uint64_t v = 0;
    for (uint32_t i = 0; i < 5 && at / 8 + i < size; i++) v |= static_cast<uint64_t>(r[at / 8 + i]) << (8 * i);
    return static_cast<uint32_t>(v >> (at % 8) & (count >= 32 ? 0xFFFFFFFF : (1ull << count) - 1));
}
static void put(uint8_t *r, size_t size, uint32_t at, uint32_t count, uint32_t v) {
    for (uint32_t i = 0; i < count; i++) {
        uint32_t b = at + i;
        if (b / 8 >= size) return;
        if (i < 32 && v >> i & 1) r[b / 8] |= static_cast<uint8_t>(1 << b % 8); else r[b / 8] &= static_cast<uint8_t>(~(1 << b % 8));
    }
}

std::vector<uint8_t> parse(const uint8_t *d, size_t size, WORD want_page, WORD want_usage, Sizes *sizes) {
    struct Global { WORD page = 0; int32_t low = 0, high = 0, plow = 0, phigh = 0; uint32_t exponent = 0, units = 0, size = 0, count = 0; uint8_t id = 0; };
    struct Usages { std::vector<uint32_t> list; uint32_t min = 0, max = 0; bool range = false; WORD smin = 0, smax = 0, dmin = 0, dmax = 0; bool ignore = false; };
    Global g;
    std::vector<Global> stack;
    Usages l;
    std::vector<Item> items;
    std::vector<Node> nodes;
    std::vector<int> path;              // the open collections, -1 for one of another top-level collection
    std::map<std::pair<int, int>, uint32_t> used;       // the bits of each report, by its kind and number
    bool in = false, done = false, numbered = false;
    WORD top_usage = 0, top_page = 0;
    int depth = 0;
    auto usage = [&](uint32_t i) -> uint32_t {
        if (l.range) return l.min + std::min(i, l.max - l.min);
        if (l.list.empty()) return static_cast<uint32_t>(g.page) << 16;
        return l.list[std::min<size_t>(i, l.list.size() - 1)];
    };
    for (size_t at = 0; at < size;) {
        uint8_t head = d[at++];
        if (head == 0xFE) { if (at + 2 > size) break; at += 2u + d[at]; continue; }     // a long item
        size_t n = (head & 3) == 3 ? 4 : head & 3;
        if (at + n > size) break;
        uint32_t v = 0;
        for (size_t i = 0; i < n; i++) v |= static_cast<uint32_t>(d[at + i]) << (8 * i);
        int32_t sv = n == 1 ? static_cast<int8_t>(v) : n == 2 ? static_cast<int16_t>(v) : static_cast<int32_t>(v);
        at += n;
        auto full = [&] { return n == 4 ? v : static_cast<uint32_t>(g.page) << 16 | v; };
        switch (head & 0xFC) {
        case 0x04: g.page = static_cast<WORD>(v); break;
        case 0x14: g.low = sv; break;
        case 0x24: g.high = g.low >= 0 ? static_cast<int32_t>(v) : sv; break;
        case 0x34: g.plow = sv; break;
        case 0x44: g.phigh = g.plow >= 0 ? static_cast<int32_t>(v) : sv; break;
        case 0x54: g.exponent = v; break;
        case 0x64: g.units = v; break;
        case 0x74: g.size = std::min(v, 4096u); break;
        case 0x84: g.id = static_cast<uint8_t>(v); numbered = true; break;
        case 0x94: g.count = std::min(v, 65535u); break;
        case 0xA4: stack.push_back(g); break;
        case 0xB4: if (!stack.empty()) { g = stack.back(); stack.pop_back(); } break;
        case 0x08: if (!l.ignore) l.list.push_back(full()); break;
        case 0x18: l.min = full(); l.range = true; break;
        case 0x28: l.max = full(); if (l.max < l.min) l.max = l.min; l.range = true; break;
        case 0x38: l.dmin = l.dmax = static_cast<WORD>(v); break;
        case 0x48: l.dmin = static_cast<WORD>(v); break;
        case 0x58: l.dmax = static_cast<WORD>(v); break;
        case 0x78: l.smin = l.smax = static_cast<WORD>(v); break;
        case 0x88: l.smin = static_cast<WORD>(v); break;
        case 0x98: l.smax = static_cast<WORD>(v); break;
        case 0xA8: l.ignore = v ? false : !l.list.empty(); break;
        case 0xA0: {
            uint32_t u = usage(0);
            if (depth++ == 0) {
                in = !done && ((!want_page && !want_usage) || (u >> 16 == want_page && (u & 0xFFFF) == want_usage));
                if (in) { top_usage = static_cast<WORD>(u); top_page = static_cast<WORD>(u >> 16); }
            }
            if (in && nodes.size() < 0xFFFF) {
                auto me = static_cast<WORD>(nodes.size());
                WORD parent = path.empty() ? 0 : static_cast<WORD>(path.back());
                nodes.push_back({ static_cast<WORD>(u), static_cast<WORD>(u >> 16), parent, 0, 0, 0, v & 0xFF });
                // The last child comes first, as Windows links them.
                if (!path.empty()) { nodes[me].next = nodes[parent].first; nodes[parent].first = me; nodes[parent].children++; }
                path.push_back(me);
            } else path.push_back(-1);
            l = {};
            break;
        }
        case 0xC0:
            if (depth && --depth == 0 && in) { in = false; done = true; }
            if (!path.empty()) path.pop_back();
            l = {};
            break;
        case 0x80: case 0x90: case 0xB0: {
            uint8_t kind = (head & 0xFC) == 0x80 ? INPUT : (head & 0xFC) == 0x90 ? OUTPUT : FEATURE;
            uint32_t &bit = used[{ kind, g.id }];
            uint32_t start = bit;
            bit += g.size * g.count;
            if (in && !(v & 1) && g.size && g.count) {
                Item i = {};
                i.report = kind; i.id = g.id; i.absolute = !(v & 4); i.null = (v & 0x40) != 0; i.bits = static_cast<WORD>(v);
                i.array = !(v & 2);
                i.button = i.array || g.size == 1;
                i.collection = static_cast<WORD>(path.back());
                i.size = static_cast<WORD>(g.size);
                i.low = g.low; i.high = g.high; i.physical_low = g.plow; i.physical_high = g.phigh; i.exponent = g.exponent; i.units = g.units;
                i.string_min = l.smin; i.string_max = std::max(l.smin, l.smax); i.designator_min = l.dmin; i.designator_max = std::max(l.dmin, l.dmax);
                // An array has all of its usages; of single fields, those whose usages follow each other are one item
                // for buttons, and values are one each unless they share a usage.
                auto add = [&](uint32_t from, uint32_t to, uint32_t first, uint32_t many) {
                    Item k = i;
                    k.page = static_cast<WORD>(from >> 16); k.usage_min = static_cast<WORD>(from); k.usage_max = static_cast<WORD>(to);
                    k.at = 8 + start + first * g.size;
                    k.count = static_cast<WORD>(many);
                    items.push_back(k);
                };
                if (i.array) {
                    if (l.range) add(l.min, l.max, 0, g.count);
                    else for (auto u : l.list) add(u, u, 0, g.count);
                } else if (l.range) {
                    uint32_t many = std::min(g.count, l.max - l.min + 1);
                    if (i.button) add(l.min, l.min + many - 1, 0, many); else for (uint32_t k = 0; k < many; k++) add(l.min + k, l.min + k, k, k + 1 == many ? g.count - k : 1);
                } else {
                    size_t many = l.list.size();
                    for (uint32_t k = 0; k < std::min<size_t>(many, g.count); k++) add(l.list[k], l.list[k], k, k + 1 == many ? g.count - k : 1);
                }
            }
            l = {};
            break;
        }
        }
    }
    if (sizes) *sizes = used;
    if (nodes.empty()) return {};
    Preparsed p = {};
    memcpy(p.magic, "MastHID", 8);
    p.usage = top_usage;
    p.page = top_page;
    for (auto &i : items) {
        p.length[i.report] = std::max(p.length[i.report], static_cast<WORD>(1 + (used[{ i.report, i.id }] + 7) / 8));
        i.index_min = p.indices[i.report];
        i.index_max = static_cast<WORD>(i.index_min + (i.usage_max - i.usage_min));
        p.indices[i.report] = static_cast<WORD>(i.index_max + 1);
    }
    (void)numbered;         // a report without a number has a 0 before it on Windows
    p.items = static_cast<WORD>(items.size());
    p.nodes = static_cast<WORD>(nodes.size());
    p.size = static_cast<uint32_t>(sizeof p + items.size() * sizeof(Item) + nodes.size() * sizeof(Node));
    std::vector<uint8_t> out(p.size);
    memcpy(out.data(), &p, sizeof p);
    memcpy(out.data() + sizeof p, items.data(), items.size() * sizeof(Item));
    memcpy(out.data() + sizeof p + items.size() * sizeof(Item), nodes.data(), nodes.size() * sizeof(Node));
    return out;
}

namespace {

using NTSTATUS = int32_t;
constexpr NTSTATUS st(uint32_t v) { return static_cast<NTSTATUS>(v); }
constexpr NTSTATUS SUCCESS = st(0x00110000), IS_NULL = st(0x80110001), BAD_DATA = st(0xC0110001), BAD_TYPE = st(0xC0110002), BAD_LENGTH = st(0xC0110003), NOT_FOUND = st(0xC0110004), OUT_OF_RANGE = st(0xC0110005), BAD_LIMITS = st(0xC0110006),
    SMALL = st(0xC0110007), OTHER_ID = st(0xC011000A), NOT_ARRAY = st(0xC011000B), IS_ARRAY = st(0xC011000C), NO_INDEX = st(0xC011000D), NOT_PRESSED = st(0xC011000F), NO_REPORT = st(0xC0110010);

struct CAPS { WORD usage, page, length[3], reserved[17], nodes, counts[3][3]; };
struct BUTTON_CAPS { WORD page; BYTE id, alias; WORD bits, collection, link_usage, link_page; BYTE range, strings, designators, absolute; WORD count, reserved2; DWORD reserved[9]; WORD usage_min, usage_max, string_min, string_max, designator_min, designator_max, index_min, index_max; };
struct VALUE_CAPS { WORD page; BYTE id, alias; WORD bits, collection, link_usage, link_page; BYTE range, strings, designators, absolute, null, reserved; WORD size, count, reserved2[5]; DWORD exponent, units; LONG low, high, physical_low, physical_high; WORD usage_min, usage_max, string_min, string_max, designator_min, designator_max, index_min, index_max; };
struct DATA { WORD index, reserved; DWORD value; };
struct USAGE_AND_PAGE { WORD usage, page; };
static_assert(sizeof(CAPS) == 64 && sizeof(BUTTON_CAPS) == 72 && sizeof(VALUE_CAPS) == 72 && sizeof(HIDP_NODE) == 24 && sizeof(DATA) == 8);

bool has(const Item &i, WORD usage) { return usage >= i.usage_min && usage <= i.usage_max; }
int32_t extended(uint32_t v, const Item &i) { return i.low < 0 && i.size < 32 && v >> (i.size - 1) & 1 ? static_cast<int32_t>(v | ~0u << i.size) : static_cast<int32_t>(v); }
// What the functions on a report begin with.
NTSTATUS begin(int type, const Preparsed *&p, const void *data, const char *report, ULONG length) {
    p = check(data);
    if (!p) return BAD_DATA;
    if (type < 0 || type > 2) return BAD_TYPE;
    if (!report || length != p->length[type]) return BAD_LENGTH;
    return SUCCESS;
}
// The items of a kind that a page, a collection (0 for any) and perhaps a usage name, in this report. `what` says why
// there is none.
template <class F> NTSTATUS each(const Preparsed *p, int type, bool button, WORD page, WORD collection, int usage, const uint8_t *report, F f) {
    bool other = false, found = false;
    for (WORD k = 0; k < p->items; k++) {
        auto &i = p->item()[k];
        if (i.report != type || i.button != button || (page && i.page != page) || (collection && i.collection != collection) || (usage >= 0 && !has(i, static_cast<WORD>(usage)))) continue;
        if (report && i.id != report[0]) { other = true; continue; }
        found = true;
        if (!f(i)) break;
    }
    return found ? SUCCESS : other ? OTHER_ID : NOT_FOUND;
}

NTSTATUS GetCaps(const void *data, CAPS *out) {
    auto *p = check(data);
    if (!p || !out) return BAD_DATA;
    *out = {};
    out->usage = p->usage; out->page = p->page; out->nodes = p->nodes;
    for (int t = 0; t < 3; t++) { out->length[t] = p->length[t]; out->counts[t][2] = p->indices[t]; }
    for (WORD k = 0; k < p->items; k++) out->counts[p->item()[k].report][p->item()[k].button ? 0 : 1]++;
    return SUCCESS;
}
template <class C> void common(const Preparsed *p, const Item &i, C &c) {
    c = {};
    c.page = i.page; c.id = i.id; c.alias = i.alias; c.bits = i.bits; c.collection = i.collection; c.absolute = i.absolute; c.count = i.count;
    c.link_usage = p->node()[i.collection].usage; c.link_page = p->node()[i.collection].page;
    c.range = i.usage_max != i.usage_min; c.strings = i.string_max != i.string_min; c.designators = i.designator_max != i.designator_min;
    c.usage_min = i.usage_min; c.usage_max = i.usage_max; c.string_min = i.string_min; c.string_max = i.string_max; c.designator_min = i.designator_min; c.designator_max = i.designator_max;
    c.index_min = i.index_min; c.index_max = i.index_max;
}
template <class C> NTSTATUS list_caps(int type, bool button, WORD page, WORD collection, WORD usage, C *out, WORD *count, const void *data) {
    auto *p = check(data);
    if (!p) return BAD_DATA;
    if (type < 0 || type > 2) return BAD_TYPE;
    if (!count) return BAD_LENGTH;
    WORD room = *count, n = 0;
    NTSTATUS r = each(p, type, button, page, collection, usage ? usage : -1, nullptr, [&](const Item &i) {
        if (n < room && out) {
            common(p, i, out[n]);
            if constexpr (std::is_same_v<C, VALUE_CAPS>) { auto &c = out[n]; c.null = i.null; c.size = i.size; c.exponent = i.exponent; c.units = i.units; c.low = i.low; c.high = i.high; c.physical_low = i.physical_low; c.physical_high = i.physical_high; }
        }
        n++;
        return true;
    });
    *count = n;
    return r != SUCCESS ? r : n > room ? SMALL : SUCCESS;
}
NTSTATUS GetButtonCaps(int t, BUTTON_CAPS *o, WORD *n, const void *d) { return list_caps(t, true, 0, 0, 0, o, n, d); }
NTSTATUS GetValueCaps(int t, VALUE_CAPS *o, WORD *n, const void *d) { return list_caps(t, false, 0, 0, 0, o, n, d); }
NTSTATUS GetSpecificButtonCaps(int t, WORD page, WORD c, WORD u, BUTTON_CAPS *o, WORD *n, const void *d) { return list_caps(t, true, page, c, u, o, n, d); }
NTSTATUS GetSpecificValueCaps(int t, WORD page, WORD c, WORD u, VALUE_CAPS *o, WORD *n, const void *d) { return list_caps(t, false, page, c, u, o, n, d); }

// Calls f with each usage that is on in an item of buttons.
template <class F> void pressed(const Item &i, const uint8_t *r, size_t size, F f) {
    for (WORD k = 0; k < i.count; k++) {
        uint32_t v = bits(r, size, i.at + k * i.size, i.size);
        if (!i.array) { if (v) f(static_cast<WORD>(std::min<uint32_t>(i.usage_min + k, i.usage_max))); continue; }
        int32_t s = extended(v, i);
        if (s < i.low || s > i.high) continue;
        uint32_t u = i.usage_min + static_cast<uint32_t>(s - i.low);
        if (u <= i.usage_max && u) f(static_cast<WORD>(u));
    }
}
NTSTATUS GetUsagesEx(int t, WORD collection, USAGE_AND_PAGE *out, ULONG *count, const void *data, const char *report, ULONG length) {
    const Preparsed *p;
    if (NTSTATUS r = begin(t, p, data, report, length); r != SUCCESS) return r;
    ULONG n = 0, room = *count;
    auto *b = reinterpret_cast<const uint8_t *>(report);
    NTSTATUS r = each(p, t, true, 0, collection, -1, b, [&](const Item &i) { pressed(i, b, length, [&](WORD u) { if (n < room && out) out[n] = { u, i.page }; n++; }); return true; });
    *count = n;
    return r != SUCCESS ? r : n > room ? SMALL : SUCCESS;
}
NTSTATUS GetUsages(int t, WORD page, WORD collection, WORD *out, ULONG *count, const void *data, const char *report, ULONG length) {
    const Preparsed *p;
    if (NTSTATUS r = begin(t, p, data, report, length); r != SUCCESS) return r;
    ULONG n = 0, room = *count;
    auto *b = reinterpret_cast<const uint8_t *>(report);
    NTSTATUS r = each(p, t, true, page, collection, -1, b, [&](const Item &i) { pressed(i, b, length, [&](WORD u) { if (n < room && out) out[n] = u; n++; }); return true; });
    *count = n;
    return r != SUCCESS ? r : n > room ? SMALL : SUCCESS;
}
// The values of a usage: its item, and the bits.
NTSTATUS value_item(int t, WORD page, WORD collection, WORD usage, const void *data, const char *report, ULONG length, const Item *&out) {
    const Preparsed *p;
    if (NTSTATUS r = begin(t, p, data, report, length); r != SUCCESS) return r;
    return each(p, t, false, page, collection, usage, reinterpret_cast<const uint8_t *>(report), [&](const Item &i) { out = &i; return false; });
}
NTSTATUS GetUsageValue(int t, WORD page, WORD collection, WORD usage, ULONG *out, const void *data, const char *report, ULONG length) {
    const Item *i = nullptr;
    if (NTSTATUS r = value_item(t, page, collection, usage, data, report, length, i); r != SUCCESS) return r;
    *out = bits(reinterpret_cast<const uint8_t *>(report), length, i->at, std::min<uint32_t>(i->size, 32));
    return SUCCESS;
}
NTSTATUS GetScaledUsageValue(int t, WORD page, WORD collection, WORD usage, LONG *out, const void *data, const char *report, ULONG length) {
    const Item *i = nullptr;
    if (NTSTATUS r = value_item(t, page, collection, usage, data, report, length, i); r != SUCCESS) return r;
    int32_t v = extended(bits(reinterpret_cast<const uint8_t *>(report), length, i->at, std::min<uint32_t>(i->size, 32)), *i);
    if (i->low > i->high || i->physical_low > i->physical_high) return BAD_LIMITS;
    if (v < i->low || v > i->high) { *out = 0; return i->null ? IS_NULL : OUT_OF_RANGE; }
    // Without physical limits, the logical ones count.
    if (!i->physical_low && !i->physical_high) *out = v;
    else if (i->high == i->low) return BAD_LIMITS;
    else *out = static_cast<LONG>(i->physical_low + (static_cast<int64_t>(v) - i->low) * (static_cast<int64_t>(i->physical_high) - i->physical_low) / (static_cast<int64_t>(i->high) - i->low));
    return SUCCESS;
}
NTSTATUS GetUsageValueArray(int t, WORD page, WORD collection, WORD usage, char *out, WORD size, const void *data, const char *report, ULONG length) {
    const Item *i = nullptr;
    if (NTSTATUS r = value_item(t, page, collection, usage, data, report, length, i); r != SUCCESS) return r;
    if (i->count < 2) return NOT_ARRAY;
    uint32_t all = static_cast<uint32_t>(i->count) * i->size;
    if (size < (all + 7) / 8) return SMALL;
    memset(out, 0, size);
    for (uint32_t b = 0; b < all; b += 8) out[b / 8] = static_cast<char>(bits(reinterpret_cast<const uint8_t *>(report), length, i->at + b, std::min(8u, all - b)));
    return SUCCESS;
}
NTSTATUS SetUsageValue(int t, WORD page, WORD collection, WORD usage, ULONG v, const void *data, char *report, ULONG length);
// A report that has no number yet gets that of what is put in it.
uint8_t *numbered(const void *data, int t, bool button, WORD page, WORD collection, WORD usage, char *report, ULONG length) {
    auto *p = check(data);
    auto *b = reinterpret_cast<uint8_t *>(report);
    if (p && b && length && !b[0]) each(p, t, button, page, collection, usage, nullptr, [&](const Item &i) { b[0] = i.id; return false; });
    return b;
}
NTSTATUS SetUsageValue(int t, WORD page, WORD collection, WORD usage, ULONG v, const void *data, char *report, ULONG length) {
    const Item *i = nullptr;
    auto *b = numbered(data, t, false, page, collection, usage, report, length);
    if (NTSTATUS r = value_item(t, page, collection, usage, data, report, length, i); r != SUCCESS) return r;
    if (i->count > 1) return IS_ARRAY;
    put(b, length, i->at, i->size, v);
    return SUCCESS;
}
NTSTATUS SetScaledUsageValue(int t, WORD page, WORD collection, WORD usage, LONG v, const void *data, char *report, ULONG length) {
    const Item *i = nullptr;
    auto *b = numbered(data, t, false, page, collection, usage, report, length);
    if (NTSTATUS r = value_item(t, page, collection, usage, data, report, length, i); r != SUCCESS) return r;
    int64_t to = v;
    if (i->physical_low || i->physical_high) {
        if (i->physical_high <= i->physical_low) return BAD_LIMITS;
        to = i->low + (static_cast<int64_t>(v) - i->physical_low) * (static_cast<int64_t>(i->high) - i->low) / (static_cast<int64_t>(i->physical_high) - i->physical_low);
    }
    if (to < i->low || to > i->high) return OUT_OF_RANGE;
    put(b, length, i->at, i->size, static_cast<uint32_t>(to));
    return SUCCESS;
}
NTSTATUS SetUsageValueArray(int t, WORD page, WORD collection, WORD usage, const char *in, WORD size, const void *data, char *report, ULONG length) {
    const Item *i = nullptr;
    auto *b = numbered(data, t, false, page, collection, usage, report, length);
    if (NTSTATUS r = value_item(t, page, collection, usage, data, report, length, i); r != SUCCESS) return r;
    if (i->count < 2) return NOT_ARRAY;
    uint32_t all = static_cast<uint32_t>(i->count) * i->size;
    if (size < (all + 7) / 8) return SMALL;
    for (uint32_t k = 0; k < all; k += 8) put(b, length, i->at + k, std::min(8u, all - k), static_cast<uint8_t>(in[k / 8]));
    return SUCCESS;
}
NTSTATUS turn(int t, WORD page, WORD collection, const WORD *usages, ULONG *count, const void *data, char *report, ULONG length, bool on) {
    ULONG many = count ? *count : 0;
    if (many) numbered(data, t, true, page, collection, usages[0], report, length);
    const Preparsed *p;
    if (NTSTATUS r = begin(t, p, data, report, length); r != SUCCESS) return r;
    auto *b = reinterpret_cast<uint8_t *>(report);
    for (ULONG n = 0; n < many; n++) {
        WORD u = usages[n];
        bool did = false;
        NTSTATUS r = each(p, t, true, page, collection, u, b, [&](const Item &i) {
            if (!i.array) { put(b, length, i.at + static_cast<uint32_t>(u - i.usage_min) * i.size, i.size, on); did = true; return false; }
            auto v = static_cast<uint32_t>(i.low + (u - i.usage_min));
            for (WORD k = 0; k < i.count && !did; k++) {
                uint32_t at = i.at + k * i.size, is = bits(b, length, at, i.size);
                bool free = extended(is, i) < i.low || extended(is, i) > i.high || (i.low == 0 && is == 0);
                if (on ? free || is == v : is == v) { put(b, length, at, i.size, on ? v : 0); did = true; }
            }
            return !did;
        });
        if (r != SUCCESS || !did) { *count = n; return r != SUCCESS ? r : on ? SMALL : NOT_PRESSED; }
    }
    return SUCCESS;
}
NTSTATUS SetUsages(int t, WORD page, WORD c, const WORD *u, ULONG *n, const void *d, char *r, ULONG l) { return turn(t, page, c, u, n, d, r, l, true); }
NTSTATUS UnsetUsages(int t, WORD page, WORD c, const WORD *u, ULONG *n, const void *d, char *r, ULONG l) { return turn(t, page, c, u, n, d, r, l, false); }
NTSTATUS GetData(int t, DATA *out, ULONG *count, const void *data, const char *report, ULONG length) {
    const Preparsed *p;
    if (NTSTATUS r = begin(t, p, data, report, length); r != SUCCESS) return r;
    ULONG n = 0, room = *count;
    auto *b = reinterpret_cast<const uint8_t *>(report);
    auto give = [&](DATA d) { if (n < room && out) out[n] = d; n++; };
    for (WORD k = 0; k < p->items; k++) {
        auto &i = p->item()[k];
        if (i.report != t || i.id != b[0]) continue;
        if (i.button) pressed(i, b, length, [&](WORD u) { give({ static_cast<WORD>(i.index_min + (u - i.usage_min)), 0, 1 }); });
        else if (i.count == 1) give({ i.index_min, 0, bits(b, length, i.at, std::min<uint32_t>(i.size, 32)) });
    }
    *count = n;
    return n > room ? SMALL : SUCCESS;
}
NTSTATUS SetData(int t, DATA *in, ULONG *count, const void *data, char *report, ULONG length) {
    auto *p = check(data);
    if (!p) return BAD_DATA;
    for (ULONG n = 0; n < *count; n++) {
        const Item *i = nullptr;
        for (WORD k = 0; k < p->items; k++) { auto &x = p->item()[k]; if (x.report == t && in[n].index >= x.index_min && in[n].index <= x.index_max) i = &x; }
        ULONG one = 1;
        WORD u = i ? static_cast<WORD>(i->usage_min + (in[n].index - i->index_min)) : 0;
        NTSTATUS r = !i ? NO_INDEX : i->button ? turn(t, i->page, i->collection, &u, &one, data, report, length, in[n].value & 0xFF) : SetUsageValue(t, i->page, i->collection, u, in[n].value, data, report, length);
        if (r != SUCCESS) { *count = n; return r; }
    }
    return SUCCESS;
}
ULONG MaxUsageListLength(int t, WORD page, const void *data) {
    auto *p = check(data);
    ULONG n = 0;
    if (p) for (WORD k = 0; k < p->items; k++) { auto &i = p->item()[k]; if (i.report == t && i.button && (!page || i.page == page)) n += i.count; }
    return n;
}
ULONG MaxDataListLength(int t, const void *data) {
    auto *p = check(data);
    ULONG n = 0;
    if (p) for (WORD k = 0; k < p->items; k++) { auto &i = p->item()[k]; if (i.report == t) n += i.button ? i.count : 1; }
    return n;
}
NTSTATUS GetLinkCollectionNodes(mbi::out<HIDP_NODE, mbi::at(1)> out, ULONG *count, const void *data) {
    auto *p = check(data);
    if (!p) return BAD_DATA;
    ULONG room = *count;
    *count = p->nodes;
    if (room < p->nodes) return SMALL;
    for (WORD k = 0; k < p->nodes; k++) { auto &n = p->node()[k]; out[k] = { n.usage, n.page, n.parent, n.children, n.next, n.first, n.kind, 0 }; }
    return SUCCESS;
}
NTSTATUS InitializeReportForID(int t, BYTE id, const void *data, char *report, ULONG length) {
    const Preparsed *p;
    if (NTSTATUS r = begin(t, p, data, report, length); r != SUCCESS) return r;
    bool any = false;
    memset(report, 0, length);
    report[0] = static_cast<char>(id);
    for (WORD k = 0; k < p->items; k++) {
        auto &i = p->item()[k];
        if (i.report != t || i.id != id) continue;
        any = true;
        // What can be null becomes so, where a value outside of the limits exists; everything else is 0.
        if (!i.button && i.null && i.count == 1 && i.size < 32 && (i.low > 0 || i.high < (1 << (i.size - 1)))) put(reinterpret_cast<uint8_t *>(report), length, i.at, i.size, i.low > 0 ? 0 : static_cast<uint32_t>(i.high + 1));
    }
    return any ? SUCCESS : NO_REPORT;
}
NTSTATUS UsageListDifference(const WORD *before, const WORD *now, WORD *broke, WORD *made, ULONG length) {
    auto none = [&](const WORD *of, const WORD *in, WORD *out) {
        ULONG n = 0;
        for (ULONG i = 0; i < length && of[i]; i++) if (!std::count(in, std::find(in, in + length, WORD(0)), of[i])) out[n++] = of[i];
        if (n < length) out[n] = 0;
    };
    none(before, now, broke);
    none(now, before, made);
    return SUCCESS;
}

} // namespace
} // namespace hid

#define P(name) MBI_EXPORT(HidP_##name, hid::name)
std::vector<mbi_structure> hidp_structures() { return { mbi::structure<HIDP_NODE> }; }
std::vector<mbi_export> hidp_exports() {
    return { P(GetCaps), P(GetButtonCaps), P(GetValueCaps), P(GetSpecificButtonCaps), P(GetSpecificValueCaps), P(GetUsages), P(GetUsagesEx), P(GetUsageValue), P(GetScaledUsageValue), P(GetUsageValueArray), P(SetUsages), P(UnsetUsages), P(SetUsageValue),
        P(SetScaledUsageValue), P(SetUsageValueArray), P(GetData), P(SetData), P(MaxUsageListLength), P(MaxDataListLength), P(GetLinkCollectionNodes), P(InitializeReportForID), P(UsageListDifference) };
}
