// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// tests/cxx/eh.cpp: C++ exceptions as Microsoft's compiler makes them for x64, with __CxxFrameHandler3's tables,
// built by Clang for x86_64-pc-windows-msvc. tests/cxx/run.sh links it to each Visual C++ runtime, msvcr80.dll to
// vcruntime140.dll, which all have the same handler. It needs no headers and no C runtime of its own: puts, qsort
// and the handler come from the runtime it is linked to.
extern "C" int puts(const char *);
extern "C" void qsort(void *, decltype(sizeof 0), decltype(sizeof 0), int (*)(const void *, const void *));
extern "C" __declspec(dllimport) void exit(int);
// type_info's vftable, which the compiler's type descriptors point to. Exceptions don't read it.
void *type_info_table[2] __asm__("??_7type_info@@6B@") = {0, 0};
extern "C" int _fltused = 0;
// The deleting destructors of classes with virtual ones name it; nothing here is on the heap.
void operator delete(void *, decltype(sizeof 0)) noexcept {}

static int checks, failures;
static char line[96];
static void say(const char *a, int n) {
    int i = 0;
    while (*a && i < 64) line[i++] = *a++;
    line[i++] = ' ';
    char digits[16];
    int k = 0;
    unsigned v = n < 0 ? -n : n;
    do { digits[k++] = '0' + v % 10; v /= 10; } while (v);
    if (n < 0) line[i++] = '-';
    while (k) line[i++] = digits[--k];
    line[i] = 0;
    puts(line);
}
#define CHECK(c, what, n) do { checks++; if (!(c)) { failures++; say("FAIL " what, n); } } while (0)

static int made, copied, destroyed;
struct E { int v; E(int x) : v(x) { made++; } E(const E &o) : v(o.v) { copied++; } ~E() { destroyed++; } };
struct Other { int w; };
struct A { int a = 11; virtual ~A() {} };
struct B { int b = 22; virtual ~B() {} };
struct C : A, B { int c = 33; };
static C shared;
struct Guard { int *n; Guard(int *p) : n(p) {} ~Guard() { (*n)++; } };

__declspec(noinline) static void throw_e(int x) { if (x >= 0) throw E(x); }
__declspec(noinline) static void throw_int(int x) { if (x) throw x; }
__declspec(noinline) static void deep(int depth, int *guards) {
    Guard g(guards);
    if (depth == 0) throw_e(7);
    deep(depth - 1, guards);
}
__declspec(noinline) static int rethrows(int *inner) {
    try { throw_e(3); } catch (E &e) { (*inner) += e.v; throw; }
    return 0;
}
__declspec(noinline) static int compare(const void *a, const void *b) {
    if (*(const int *)a == 13 || *(const int *)b == 13) throw 13;
    return *(const int *)a - *(const int *)b;
}

extern "C" void entry() {
    // An int, by value.
    int got = 0;
    try { throw_int(42); } catch (int v) { got = v; }
    CHECK(got == 42, "int caught", got);

    // A class by reference: made once, destroyed once, never copied.
    made = copied = destroyed = 0;
    try { throw_e(5); } catch (E &e) { got = e.v; }
    CHECK(got == 5, "by reference", got);
    CHECK(made == 1 && copied == 0 && destroyed == 1, "by reference lifetime", made * 100 + copied * 10 + destroyed);

    // By value: the copy constructor runs, and both are destroyed.
    made = copied = destroyed = 0;
    try { throw_e(6); } catch (E e) { got = e.v; }
    CHECK(got == 6, "by value", got);
    CHECK(made == 1 && copied == 1 && destroyed == 2, "by value lifetime", made * 100 + copied * 10 + destroyed);

    // The first handler that fits, past one that doesn't.
    got = 0;
    try { throw_e(8); } catch (Other &) { got = -1; } catch (int) { got = -2; } catch (const E &e) { got = e.v; }
    CHECK(got == 8, "handler order", got);

    // catch (...).
    got = 0;
    try { throw_int(9); } catch (E &) { got = -1; } catch (...) { got = 9; }
    CHECK(got == 9, "catch all", got);

    // A base that isn't the first: the reference points at its part.
    got = 0;
    try { throw C(); } catch (B &b) { got = b.b; }
    CHECK(got == 22, "second base by reference", got);
    try { throw C(); } catch (A &a) { got = a.a; }
    CHECK(got == 11, "first base by reference", got);

    // A pointer to the derived class caught as one to the second base.
    B *bp = 0;
    try { throw &shared; } catch (B *p) { bp = p; }
    CHECK(bp == static_cast<B *>(&shared), "pointer to base", (int)(bp != 0));
    void *vp = 0;
    try { throw &shared; } catch (void *p) { vp = p; }
    CHECK(vp == &shared, "pointer to void", (int)(vp != 0));

    // A pointer to const isn't caught as one to non-const.
    static const int fixed = 3;
    got = 0;
    try { throw &fixed; } catch (int *) { got = -1; } catch (const int *p) { got = *p; }
    CHECK(got == 3, "pointer to const", got);

    // Unwinding destroys what the frames between have.
    int guards = 0;
    made = copied = destroyed = 0;
    try { deep(10, &guards); } catch (E &e) { got = e.v; }
    CHECK(got == 7 && guards == 11, "unwinding destroys", guards);
    CHECK(destroyed == 1, "thrown once destroyed once", destroyed);

    // throw; in a catch block goes to the caller's handler, with the same object.
    int inner = 0;
    made = copied = destroyed = 0;
    try { rethrows(&inner); } catch (E &e) { got = e.v + inner; }
    CHECK(got == 6, "rethrow", got);
    CHECK(made == 1 && copied == 0 && destroyed == 1, "rethrow lifetime", made * 100 + copied * 10 + destroyed);

    // A try block in a catch block, and an exception from a catch block to an outer try.
    got = 0;
    try {
        try { throw_e(1); }
        catch (E &e) {
            try { throw_int(e.v + 1); } catch (int v) { got = v; }
            throw_int(got * 10);
        }
    } catch (int v) { got += v; }
    CHECK(got == 22, "nested in catch", got);

    // An exception from a catch block isn't caught by its own try block's handlers.
    got = 0;
    try {
        try { throw_int(1); } catch (int) { throw_e(4); } catch (E &) { got = -1; }
    } catch (E &e) { got = e.v; }
    CHECK(got == 4, "not by its own try", got);

    // Many, so that nothing is left behind on the stack or in the list of catches.
    int sum = 0;
    made = copied = destroyed = 0;
    for (int i = 0; i < 2000; i++) { try { throw_e(i & 7); } catch (E &e) { sum += e.v; } }
    CHECK(sum == 7000 && destroyed == 2000, "many", sum);

    // So many that a stack that didn't come back after each would be full.
    sum = 0;
    for (int i = 0; i < 30000; i++) { try { throw_int(1); } catch (int v) { sum += v; } }
    CHECK(sum == 30000, "a stack that comes back", sum);

    // The same with a catch block in a catch block, after which the outer one goes on with its exception, and with one that
    // an exception leaves for a try block around it.
    sum = 0;
    made = copied = destroyed = 0;
    int early = 0;
    for (int i = 0; i < 10000; i++) {
        int before = destroyed;
        try { throw_e(2); }
        catch (E &e) {
            try { throw_int(3); } catch (int v) { sum += v; }
            if (destroyed != before) early++;
            sum += e.v;
        }
    }
    CHECK(sum == 50000 && made == 10000 && destroyed == 10000, "a catch block in a catch block", sum);
    CHECK(early == 0, "the outer exception stays meanwhile", early);
    sum = 0;
    made = copied = destroyed = 0;
    for (int i = 0; i < 10000; i++) {
        try {
            try { throw_e(2); }
            catch (E &e) {
                try { throw_int(3); } catch (int v) { sum += v; }
                throw_int(e.v);
            }
        } catch (int v) { sum += v; }
    }
    CHECK(sum == 50000 && made == 10000 && destroyed == 10000, "out of a catch block", sum);

    // Through the runtime's qsort, which calls the program's comparison.
    int numbers[8] = {5, 3, 13, 1, 8, 2, 9, 4};
    got = 0;
    try { qsort(numbers, 8, sizeof(int), compare); } catch (int v) { got = v; }
    CHECK(got == 13, "through qsort", got);

    say(failures ? "eh: failed" : "eh: all passed", checks);
    exit(failures ? 1 : 0);
}
