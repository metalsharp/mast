// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only

// What differs between 32-bit and 64-bit programs of a bridge's, whose native side is echo.m. This is built for both, and
// has to give the same in both.

#include <stddef.h>
#include <windows.h>
#include <setjmp.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#define API __stdcall
typedef struct { int32_t x, y; } Two;
typedef struct { uint8_t r, g, b; } Three;
typedef struct { int32_t a, b, c; } Twelve;
typedef struct { uint64_t a, b; } Sixteen;
typedef struct { uint64_t a, b, c; } Large;
typedef struct { float x, y, z, w; } Vector;
typedef struct { float x, y; } Pair;
typedef struct Thing Thing;
typedef struct Other Other;
typedef struct Guest Guest;
typedef struct Maker Maker;
#define UNKNOWN(T) HRESULT (API *QueryInterface)(T *, const GUID *, void **); ULONG (API *AddRef)(T *); ULONG (API *Release)(T *)
typedef struct { UNKNOWN(Thing); int32_t (API *Set)(Thing *, int32_t, float); int32_t (API *Get)(Thing *); int32_t (API *Clone)(Thing *, Thing **);
    void (API *Describe)(Thing *, uint64_t *); int32_t (API *Use)(Thing *, Guest *); } ThingMethods;
struct Thing { const ThingMethods *v; };
typedef struct { ThingMethods first; int32_t (API *Newer)(Thing *, int32_t); } NewerMethods;
struct Other { const struct { UNKNOWN(Other); double (API *Twice)(Other *, double); } *v; };
typedef struct { UNKNOWN(Guest); int32_t (API *Sum)(Guest *, int32_t, double); } GuestMethods;
struct Guest { const GuestMethods *v; int count; };
typedef struct { UNKNOWN(Maker); int32_t (API *Make)(Maker *, Guest **); float (API *Real)(Maker *, float, uint64_t); int32_t (API *Things)(Maker *, uint32_t, Thing *const *);
    Thing *(API *Give)(Maker *); } MakerMethods;
struct Maker { const MakerMethods *v; Guest *guest; Thing *seen; };

typedef struct Item { uint8_t kind; SIZE_T size; const char *name; void *data; HANDLE handle; uint64_t large; intptr_t small; Thing *thing; } Item;
typedef struct Part { uint32_t number; const Item *item; } Part;
typedef struct Whole {
    uint32_t size, which;
    union { uint32_t number; void *pointer; Item item; } u;
    uint32_t count;
    Part *parts;
    const char *const *names;
    int32_t (API *back)(struct Whole *, int32_t, double);
    void *two[2];
    uint32_t added;
    void *last;
} Whole;
typedef struct Link { uint32_t tag; void *next; } Link;
typedef struct LinkA { uint32_t tag; void *next; SIZE_T in, out; } LinkA;
typedef struct LinkB { uint32_t tag; void *next; uint64_t value; void *pointer; } LinkB;
typedef struct Mapped { uint32_t *data; uint32_t pitch; } Mapped;
typedef struct Place { SIZE_T at; } Place;
typedef struct Wide { void *a; SIZE_T b, c; } Wide;
typedef int64_t (API *Every)(int8_t, uint16_t, int64_t, float, double, SIZE_T, const void *, HANDLE, const char *, const wchar_t *, const Item *, Item *, Thing *, Vector, Three, uint32_t *);
typedef double (API *Typed)(int32_t, double, float, const int32_t *, int32_t, float);

#define FUNCTIONS(X) \
    X(uint64_t, Many, (int8_t, uint8_t, int16_t, uint16_t, int32_t, uint32_t, int64_t, uint64_t, int8_t, uint8_t, int16_t, uint16_t, int32_t, int64_t, uint8_t)) \
    X(double, Mixed, (int32_t, double, float, int64_t, float, double, int32_t, double, float, double, double, double, float)) \
    X(float, Half, (float)) X(int64_t, Structures, (Two, Three, Twelve, Sixteen, Large, Two, Sixteen)) X(float, Reals, (Vector, Pair, float, Vector)) \
    X(int8_t, Small, (int32_t)) X(void, Nothing, (void)) X(int32_t, MakeThing, (int32_t, const GUID *, void **)) X(Thing *, GiveThing, (int32_t)) X(int32_t, MakeNewer, (int32_t, Thing **)) \
    X(double, CallTyped, (Typed, int32_t)) X(void *, GetFunction, (const char *)) X(int32_t, Facts, (char *, uint32_t)) \
    X(int32_t, SumThings, (uint32_t, Thing *const *)) X(int32_t, MakeThings, (uint32_t *, Thing **)) X(Thing *, AsBase, (Thing *)) \
    X(void, KeepGuest, (Guest *)) X(Guest *, KeptGuest, (void)) X(int32_t, FailWith, (Thing **, Item *, int)) X(uint64_t, ReadItem, (const Item *)) \
    X(int32_t, FillItems, (uint32_t, Item *)) X(uint32_t, HandleNumber, (HANDLE)) X(uint32_t, WordNow, (void)) X(int64_t, ReadWhole, (Whole *)) \
    X(int32_t, Chain, (LinkA *)) X(int32_t, MapBuffer, (uint32_t, Mapped *)) X(uint32_t, GpuFill, (uint32_t, uint32_t)) X(uint32_t *, LowBuffer, (uint32_t)) \
    X(uint32_t *, PartOf, (uint32_t, uint32_t)) X(uint32_t *, Passing, (uint32_t, uint32_t)) X(uint64_t, PlaceSum, (Place, uint32_t, Wide, Place)) \
    X(void, VoidOut, (void **, uint64_t *, void *const *, uint32_t)) X(uint32_t, TextSize, (const char *, const wchar_t *)) \
    X(const char *, ConstantText, (void)) X(const wchar_t *, WideText, (void)) X(int64_t, CallEvery, (Every)) X(int32_t, UseMaker, (Maker *, Thing *)) \
    X(uint32_t, CallAndLeave, (uint32_t (API *)(void *), void *, uint32_t, const Item *)) X(int64_t, SumOnThreads, (int64_t (API *)(void *, int64_t), void *)) \
    X(uint64_t, CallNamed, (uint64_t (API *)(uint32_t, double), uint32_t, double)) X(int32_t, ByHand, (const Item *, Item *)) X(uint32_t, IsNarrow, (void)) \
    X(HANDLE, MakeSignal, (void)) X(int32_t, WaitForHandle, (HANDLE, uint32_t)) X(const char *, Text, (void)) X(uint32_t *, OwnMemory, (int))
#define X(result, name, arguments) static result (API *name) arguments;
FUNCTIONS(X)
#undef X
static uint32_t (__cdecl *ByC)(uint32_t, SIZE_T, intptr_t);

static const GUID IID_Unknown = { 0, 0, 0, { 0xC0, 0, 0, 0, 0, 0, 0, 0x46 } };
#define ID(n) { n, 0, 0, { 0, 0, 0, 0, 0, 0, 0, 0x71 } }
static const GUID IID_IThing = ID(1), IID_IOther = ID(2), IID_IGuest = ID(3), IID_None = ID(9);
#define SAME(a, b) (!memcmp(a, b, 16))

static int tests, failed;
#define CHECK(what, ...) do { tests++; if (!(what)) { failed++; printf("FAIL line %d: %s: ", __LINE__, #what); printf(" " __VA_ARGS__); printf("\n"); } } while (0)

static HRESULT API guest_query(Guest *g, const GUID *iid, void **out) { if (SAME(iid, &IID_IGuest)) { g->count++; *out = g; return 0; } *out = 0; return E_NOINTERFACE; }
static ULONG API guest_add(Guest *g) { return ++g->count; }
static ULONG API guest_release(Guest *g) { return --g->count; }
static int32_t API guest_sum(Guest *g, int32_t a, double b) { return (int32_t)(a * 10 + b * 100) + g->count; }
static const GuestMethods guest_methods = { guest_query, guest_add, guest_release, guest_sum };

static HRESULT API maker_query(Maker *m, const GUID *iid, void **out) { (void)m; (void)iid; *out = 0; return E_NOINTERFACE; }
static ULONG API maker_count(Maker *m) { (void)m; return 1; }
static int32_t API maker_make(Maker *m, Guest **out) { m->guest->count++; *out = m->guest; return 0; }
static float API maker_real(Maker *m, float a, uint64_t b) { (void)m; return a + (float)(b >> 30); }
static int32_t API maker_things(Maker *m, uint32_t n, Thing *const *t) { m->seen = t[0]; return n == 2 && !t[1] ? t[0]->v->Get(t[0]) : -1; }
static Thing *API maker_give(Maker *m) { return m->seen; }
static const MakerMethods maker_methods = { maker_query, maker_count, maker_count, maker_make, maker_real, maker_things, maker_give };

static double API typed(int32_t a, double b, float c, const int32_t *d, int32_t e, float f) { return a + b * 10 + c * 100 + d[0] * 1000 + d[3] * 10000 + e + f; }
static int32_t API whole_back(Whole *w, int32_t a, double b) { w->added = 7; return (int32_t)(a + 2 * b) + (w->count ? w->parts[0].number : 0); }
static int64_t API every(int8_t a, uint16_t d, int64_t f, float g, double h, SIZE_T i, const void *j, HANDLE k, const char *l, const wchar_t *m,
                         const Item *n, Item *o, Thing *p, Vector q, Three r, uint32_t *s) {
    int fine = a == -1 && d == 65000 && f == -5000000000 && g == 1.5f && h == 2.25 && i == 123;
    fine = fine && *(uint32_t *)j == WordNow() && HandleNumber(k) == 5 && !strcmp(l, "text") && !wcscmp(m, L"abc");
    fine = fine && n[0].kind == 1 && n[0].size == 2 && !strcmp(n[0].name, "three") && *(uint32_t *)n[0].data == WordNow() && HandleNumber(n[0].handle) == 4;
    fine = fine && n[1].kind == 7 && !strcmp(n[1].name, "nine") && !n[1].data && n[1].large == 10 && n[1].small == 11 && n[0].small == -6;
    fine = fine && p->v->Get(p) == 44 && q.x == 1 && q.w == 4 && r.r == 5 && r.b == 7 && s[0] == 1 && s[3] == 4;
    o->size = 4242;
    o->thing = p;
    o->small = -3;
    s[2] = 33;
    return fine ? 12345678901 : 0;
}
static int32_t API hooked(Thing *t) { (void)t; return 4711; }
static jmp_buf away;
static uint32_t API leaves(void *at) { if (at) longjmp(away, 1); return 5; }
static uint32_t API enters(void *at) {
    // Two calls of the bridge are left at once.
    static const Item item = { 1, 1, "x", 0, 0, 0, 0, 0 };
    return CallAndLeave(leaves, at, 100, &item);
}
static int64_t API adds(void *context, int64_t i) { InterlockedExchangeAdd((LONG *)context, (LONG)i); return i * 3000000000; }
static uint64_t API named(uint32_t a, double b) { return a * 5000000000ull + (uint64_t)b; }
static DWORD WINAPI in_parallel(void *at) {
    LONG *bad = at;
    for (int i = 0; i < 5000; i++) {
        if (Mixed(i, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12) != i + 2.0 + 6 + 12 + 20 + 30 + 42 + 56 + 72 + 90 + 110 + 132 + 156) InterlockedIncrement(bad);
        Thing *t = GiveThing(i), *u = 0, *two[2];
        if (t->v->Get(t) != i || t->v->QueryInterface(t, &IID_IThing, (void **)&u) || u != t || u->v->Release(u) != 1) InterlockedIncrement(bad);
        two[0] = two[1] = t;
        if (SumThings(2, two) != i * 11 || t->v->Release(t)) InterlockedIncrement(bad);
        Guest g = { &guest_methods, 1 };
        if (i % 10 == 0) { t = GiveThing(1); if (t->v->Use(t, &g) != 62 || g.count != 1) InterlockedIncrement(bad); t->v->Release(t); }
    }
    return 0;
}

static LARGE_INTEGER frequency;
static double now(void) { LARGE_INTEGER n; QueryPerformanceCounter(&n); return (double)n.QuadPart * 1e9 / (double)frequency.QuadPart; }

int main(void) {
    setvbuf(stdout, NULL, _IONBF, 0);
    HMODULE m = LoadLibraryA("mbiecho.dll");
    if (!m) { printf("no mbiecho.dll: %lu\n", GetLastError()); return 2; }
#define X(result, name, arguments) if (!(name = (void *)GetProcAddress(m, #name))) { printf("no %s\n", #name); return 2; }
    FUNCTIONS(X)
#undef X
    ByC = (void *)GetProcAddress(m, "ByC");
    CHECK(IsNarrow() == (sizeof(void *) == 4));

    // Arguments and results.
    int64_t v[] = { -5, 200, -30000, 60000, -2000000000, 4000000000u, -5000000000000, 6000000000000, -7, 250, -8, 65000, -9, -10, 255 };
    uint64_t sum = 0;
    for (int i = 0; i < 15; i++) sum = sum * 31 + (uint64_t)v[i];
    CHECK(Many(-5, 200, -30000, 60000, -2000000000, 4000000000u, -5000000000000, 6000000000000, -7, 250, -8, 65000, -9, -10, 255) == sum);
    CHECK(Mixed(1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13) == 1 + 4 + 9 + 16 + 25 + 36 + 49 + 64 + 81 + 100 + 121 + 144 + 169);
    CHECK(Half(5) == 2.5f && Half(-1e-40f) == -0.5e-40f);
    CHECK(Small(0x1FF) == -1 && Small(0x17F) == 127);
    Nothing();
    int64_t s = Structures((Two){ 1, 2 }, (Three){ 1, 2, 3 }, (Twelve){ 1, 2, 3 }, (Sixteen){ 1, 2 }, (Large){ 1, 2, 3 }, (Two){ 3, 4 }, (Sixteen){ 2, 3 });
    CHECK(s == 21 + 600 + 6000 + 300000 + 60000000 + 7000000000 + 500000000000, "%I64d", s);
    float r = Reals((Vector){ 1, 2, 3, 4 }, (Pair){ 5, 6 }, 7, (Vector){ 8, 9, 10, 11 });
    CHECK(r == 1 + 4 + 9 + 16 + 25 + 36 + 49 + 64 + 81 + 100 + 121, "%g", r);
    uint32_t hundred = 100;
    uint64_t places = PlaceSum((Place){ 5 }, 6, (Wide){ &hundred, 7, 8 }, (Place){ 9 });
    CHECK(places == 5 + 60 + 10000 + 7000 + 80000 + 900000, "%I64u", places);
    CHECK(ByC(1, 2, -2) == 1021);
    CHECK(TextSize("four", L"three") == 405);
    CHECK(!strcmp(ConstantText(), "a constant of the bridge's") && ConstantText() == ConstantText() && !wcscmp(WideText(), L"wide"));
    CHECK(!strcmp(Text(), "a constant of the bridge's"));
    int64_t (API *added)(int64_t, int64_t) = GetFunction("added");
    CHECK(added && added(5000000000, 6) == 5000000006 && added == GetFunction("added"));
    float (API *half)(float) = GetFunction("Half");
    CHECK(half && half(9) == 4.5f);
    added = (void *)GetProcAddress(m, MAKEINTRESOURCEA(42));
    CHECK(added && added(40, 2) == 42);
    char facts[256] = "";
    Facts(facts, sizeof facts);
    CHECK(GetLastError() == 1234, "%lu", GetLastError());
    CHECK(!strncmp(facts, "narrow", 6), "%s", facts);

    // Objects, and that each stays the same one.
    Thing *t = 0, *clone = 0, *same = 0, *base;
    Other *o = 0;
    void *unknown = 0, *again = 0;
    CHECK(MakeThing(21, &IID_IThing, (void **)&t) == 0 && t && t->v->Get(t) == 21);
    CHECK(t->v->Set(t, 10, 2.5f) == 0 && t->v->Get(t) == 25);
    CHECK(t->v->QueryInterface(t, &IID_IOther, (void **)&o) == 0 && o && (void *)o != (void *)t && o->v->Twice(o, 1.5) == 75);
    CHECK(o->v->QueryInterface(o, &IID_IThing, (void **)&same) == 0 && same == t);
    CHECK(t->v->QueryInterface(t, &IID_None, (void **)&same) == E_NOINTERFACE && !same);
    CHECK(t->v->Release(t) == 2 && o->v->Release(o) == 1);
    CHECK(t->v->Clone(t, &clone) == 0 && clone != t && clone->v->Get(clone) == 26 && clone->v->Release(clone) == 0);
    CHECK(t->v->QueryInterface(t, &IID_Unknown, &unknown) == t->v->QueryInterface(t, &IID_Unknown, &again) && unknown == again);
    // A method of a longer interface that the object has as itself, though it was given by the shorter one, twice: the second time
    // the vtable is the longer one's. Then a hook, for which a program makes the vtable's page writable and nothing more.
    Thing *newer = 0;
    DWORD was;
    CHECK(MakeNewer(6, &newer) == 0 && newer);
    CHECK(((const NewerMethods *)newer->v)->Newer(newer, 7) == 42 && ((const NewerMethods *)newer->v)->Newer(newer, 8) == 48);
    CHECK(newer->v->Get(newer) == 6);
    void **place = (void **)&newer->v->Get, *real = *place;
    CHECK(VirtualProtect(place, sizeof *place, PAGE_READWRITE, &was), "%lu", GetLastError());
    *place = (void *)hooked;
    CHECK(newer->v->Get(newer) == 4711 && t->v->Set(t, 25, 1) == 0 && t->v->Get(t) == 25);
    *place = real;
    CHECK(VirtualProtect(place, sizeof *place, was, &was) && newer->v->Get(newer) == 6 && newer->v->Release(newer) == 0);
    base = AsBase(t);
    CHECK(base == t && t->v->Get(t) == 25);
    uint64_t d[3] = { 0 };
    t->v->Describe(t, d);
    CHECK(d[0] == 7 && d[1] == 25 && d[2] == 9);
    Guest guest = { &guest_methods, 1 };
    int used = t->v->Use(t, &guest);
    CHECK(used == 302 && guest.count == 1, "%d %d", used, guest.count);
    KeepGuest(&guest);
    CHECK(KeptGuest() == &guest);
    KeepGuest(NULL);
    CHECK(!KeptGuest());
    Maker maker = { &maker_methods, &guest, 0 };
    used = UseMaker(&maker, t);
    CHECK(used == 77 && maker.seen == t && guest.count == 1, "%d", used);
    Thing *things[4] = { 0, 0, 0, (Thing *)99 };
    uint32_t n = 4;
    CHECK(MakeThings(&n, things) == 0 && n == 3 && things[3] == (Thing *)99);
    int32_t all = SumThings(3, things);
    CHECK(all == 100 * 100 + 101 * 10 + 102, "%d", all);
    for (int i = 0; i < 3; i++) CHECK(things[i]->v->Release(things[i]) == 0);
    things[1] = NULL;
    things[0] = things[2] = t;
    CHECK(SumThings(3, things) == 2525 && SumThings(0, NULL) == 0);

    // Structures.
    uint32_t word = 9;
    Item item = { 3, 4, "five5", &word, NULL, 6, -7, t };
    uint64_t read = ReadItem(&item);
    CHECK(read == 3 + 40 + 500 + 9000 + 600000 + 70000000 + 25000000000, "%I64u", read);
    CHECK(ReadItem(NULL) == 1);
    Item items[4];
    memset(items, 0x55, sizeof items);
    CHECK(FillItems(3, items) == 0);
    for (int i = 0; i < 3; i++) {
        static const char *const names[] = { "zero", "one", "two" };
        CHECK(items[i].kind == i && items[i].size == 1000u + i && !strcmp(items[i].name, names[i]) && items[i].large == 0x123456789A + i && items[i].small == -i);
        CHECK(*(uint32_t *)items[i].data == WordNow() && HandleNumber(items[i].handle) == (uint32_t)i && items[i].thing->v->Get(items[i].thing) == i);
        items[i].thing->v->Release(items[i].thing);
    }
    CHECK(items[3].kind == 0x55 && items[3].large == 0x5555555555555555);
    CHECK(HandleNumber(INVALID_HANDLE_VALUE) == 77);
    // The bridge's word, through its second address.
    *(uint32_t *)items[0].data = 6;
    CHECK(WordNow() == 6);
    *(uint32_t *)items[0].data = 5;
    memset(items, 0x55, sizeof items);
    Item kept = items[0];
    same = (Thing *)77;
    CHECK(FailWith(&same, items, 0) == E_FAIL && same == (Thing *)77 && !memcmp(&kept, items, sizeof kept));
    CHECK(FailWith(&same, items, 1) == E_FAIL && !same);
    const char *const names[2] = { "ab", "cde" };
    Part parts[2] = { { 2, &item }, { 3, NULL } };
    uint32_t words[2] = { 1, 2 };
    Whole w = { sizeof(Whole), 1, { 12 }, 2, parts, names, whole_back, { &words[0], &words[1] }, 0, 0 };
    int64_t whole = ReadWhole(&w);
    CHECK(whole == 1 + 120 + 1000 * (2 * 4 + 3) + 5000000 + 300000000 + 10000000000 * 6, "%I64d", whole);
    CHECK(w.u.number == 4321 && w.added == 7 && parts[0].number == 88 && parts[0].item == &item && w.parts == parts && w.names == names && w.two[1] == &words[1] && w.back == whole_back);
    // An older version, which ends before `added`, and where the program's memory may end.
    w.size = offsetof(Whole, added);
    w.which = 2;
    w.u.pointer = &word;
    w.count = 0;
    w.added = 55;
    whole = ReadWhole(&w);
    if (sizeof(void *) == 4) CHECK(w.added == 7 || w.added == 55, "%u", w.added);
    CHECK(whole == 2 + 90 + 5000000 + 300000000 + 10000000000 * 4, "%I64d", whole);
    w.size = sizeof w;
    w.which = 4 | 8;
    w.u.item = item;
    whole = ReadWhole(&w);
    CHECK(whole == 1 + 40 + 5000000 + 300000000 + 10000000000 * 4, "%I64d", whole);
    LinkB second = { 1001, 0, 34, 0 };
    LinkA first = { 1000, &second, 12, 0 };
    CHECK(Chain(&first) == 1234 && first.out == 24 && first.next == &second && second.pointer && *(uint32_t *)second.pointer == WordNow());
    if (sizeof(void *) == 4) {
        // One that the bridge doesn't know is left out.
        Link strange = { 5, &second };
        first.next = &strange;
        CHECK(Chain(&first) == 1234 && first.next == &strange && strange.next == &second);
    }
    void *data = 0, *in[2] = { &words[0], &words[1] };
    uint64_t number = 0;
    VoidOut(&data, &number, in, 2);
    CHECK(data && *(uint32_t *)data == WordNow() && number == 3);
    memset(items, 0, sizeof items);
    CHECK(ByHand(&item, items) == 4 && items[0].size == 33 && !strcmp(items[0].name, "by hand"));

    // Callbacks.
    if (sizeof(void *) == 8) { double x = CallTyped(typed, 3); CHECK(x == 3 + 15 + 250 + 5000 + 80000 + 100 + 0.25, "%g", x); }
    else { double x = CallTyped(typed, 3); CHECK(x == 3 + 15 + 250 + 5000 + 80000 + 100 + 0.25, "a window of the native stack: %g", x); }
    int64_t got = CallEvery(every);
    CHECK(got == 12345678901, "%I64d", got);
    CHECK(CallNamed(named, 3, 7.0) == 15000000007);
    LONG total = 0;
    int64_t made = SumOnThreads(adds, &total);
    CHECK(total == 4 * 4950 && made == 4 * 4950 * 3000000000, "%ld %I64d", total, made);
    // The program leaves the bridge's functions without returning, again and again, and goes on.
    volatile int left = 0;
    for (volatile int i = 0; i < 2000; i++) {
        if (setjmp(away)) { left++; continue; }
        CallAndLeave(enters, (void *)&left, 20000, &item);
    }
    CHECK(left == 2000 && CallAndLeave(leaves, 0, 10, &item) == 5 + 1 + 4 && Half(8) == 4);

    // Memory.
    Mapped map = { 0 };
    CHECK(MapBuffer(1 << 20, &map) == 0 && map.pitch == 1 << 18 && map.data[1] == 1 << 20);
    for (uint32_t i = 2; i < 1 << 18; i++) map.data[i] = i;
    CHECK(GpuFill(0xAB, 1000) == 1000 && map.data[(1 << 18) - 1] == 0xABABABAB && map.data[1000] == 1000);
    CHECK(MapBuffer(0, &map) == E_FAIL && map.pitch == 1 << 18);
    int fine = 1;
    for (uint32_t i = 1; i < 300 && fine; i++) {
        CHECK(MapBuffer(0x10000 * (i % 40 + 1), &map) == 0 && map.data[1] == 0x10000 * (i % 40 + 1));
        map.data[0x3000] = i;
        fine = GpuFill(1, 0x3000) == (map.data[0x3000]);
    }
    CHECK(fine);
    uint32_t *low = LowBuffer(0x40000);
    CHECK(low != 0);
    if (low) { low[3] = 17; CHECK(GpuFill(0x22, 3) == 17 && low[0xFFFF] == 0x22222222); }
    // Metal takes memory that lies where much smaller pieces were given back, one by one.
    void *pieces[64];
    for (int i = 0; i < 64; i++) pieces[i] = VirtualAlloc(NULL, 0x3000, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
    for (int i = 0; i < 64; i++) VirtualFree(pieces[i], 0, MEM_RELEASE);
    for (int i = 0; i < 6; i++) {
        low = LowBuffer(0x80000);
        CHECK(low != 0, "memory given back in pieces, %d", i);
        if (low) { low[3] = 18; CHECK(!low[0x1FFFF] && GpuFill(0x23, 3) == 18 && !low[0xFFFF] && low[0x1FFFF] == 0x23232323); }
    }
    for (uint32_t at = 0; at < 0x40000000; at += 0x3FF0000) { uint32_t *p = PartOf(0x4000, at + 0x100); fine &= p && *p == at + 0x100; }
    CHECK(fine);
    for (uint32_t i = 1; i < 3000; i++) { uint32_t *p = Passing(i, 0x4000 * (i % 50 + 1)); fine &= p && *p == i; if (!fine) break; }
    CHECK(fine, "memory that comes and goes");
    CHECK(OwnMemory(1)[0] == 77);

    // Handles and threads.
    HANDLE signal = MakeSignal();
    CHECK(signal && WaitForSingleObject(signal, 5000) == 0 && CloseHandle(signal));
    signal = CreateEventA(0, 0, 1, 0);
    CHECK(WaitForHandle(signal, 1000) == 0 && WaitForHandle(signal, 20) != 0);
    CloseHandle(signal);
    HANDLE threads[4];
    LONG bad = 0;
    for (int i = 0; i < 4; i++) threads[i] = CreateThread(0, 0, in_parallel, &bad, 0, 0);
    WaitForMultipleObjects(4, threads, TRUE, INFINITE);
    CHECK(bad == 0, "%ld", bad);
    t->v->Release(t);

    QueryPerformanceFrequency(&frequency);
    double a = now();
    for (int i = 0; i < 1000000; i++) WordNow();
    double b = now();
    t = GiveThing(1);
    Thing *four[4] = { t, t, t, t };
    for (int i = 0; i < 1000000; i++) t->v->Get(t);
    double c = now();
    for (int i = 0; i < 300000; i++) SumThings(4, four);
    double e = now();
    MapBuffer(1 << 20, &map);
    for (int i = 0; i < 100000; i++) VoidOut(&data, &number, in, 2);
    double f = now();
    printf("a call: %.0f ns, a method: %.0f ns, with an array of 4 objects: %.0f ns, with a pointer to memory: %.0f ns\n", (b - a) / 1e6, (c - b) / 1e6, (e - c) / 3e5, (f - e) / 1e5);
    printf("bridge, %d bits: %d tests, %d failed\n", 8 * (int)sizeof(void *), tests, failed);
    return failed != 0;
}
