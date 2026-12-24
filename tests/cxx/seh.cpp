// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// tests/cxx/seh.cpp: Windows' own exceptions in C++, as programs built with /EHa have them: catch (...) takes an
// access violation, and _set_se_translator's function turns one into a C++ exception. tests/cxx/run.sh builds it
// with -fasync-exceptions, Clang's /EHa, and links it to each Visual C++ runtime.
extern "C" int puts(const char *);
extern "C" __declspec(dllimport) void exit(int);
void *type_info_table[2] __asm__("??_7type_info@@6B@") = {0, 0};
extern "C" int _fltused = 0;

#ifdef _M_IX86
typedef unsigned Word;
#else
typedef unsigned long long Word;
#endif
struct _EXCEPTION_RECORD { unsigned code, flags; _EXCEPTION_RECORD *inner; void *address; unsigned count; Word info[15]; };
struct _EXCEPTION_POINTERS { _EXCEPTION_RECORD *record; void *context; };
typedef void (*Translator)(unsigned, _EXCEPTION_POINTERS *);
#ifdef LOCAL_NEW
extern "C" __declspec(dllimport) Translator _set_se_translator(Translator);
#else
__declspec(dllimport) Translator _set_se_translator(Translator);
#endif

static int checks, failures;
#define CHECK(c, what) do { checks++; if (!(c)) { failures++; puts("FAIL " what); } } while (0)

struct Fault { unsigned code; Word at; };
struct Guard { int *n; Guard(int *p) : n(p) {} ~Guard() { (*n)++; } };
static int calls;
static void translate(unsigned code, _EXCEPTION_POINTERS *p) {
    calls++;
    Fault f = { code, p->record->code == code && p->context ? p->record->info[1] : 0 };
    throw f;
}
static void looks(unsigned, _EXCEPTION_POINTERS *) { calls++; }

__declspec(noinline) static int load(volatile int *p) { return *p; }
#ifdef __aarch64__
// The processor gives 0 for it. Microsoft's compiler looks before it divides, and Clang doesn't.
__declspec(noinline) static int divide(volatile int *a, volatile int *b) { if (!*b) __asm__ volatile("brk #0xF004"); return *a / *b; }
#else
__declspec(noinline) static int divide(volatile int *a, volatile int *b) { return *a / *b; }
#endif
#ifdef _M_IX86
// Clang notes for x86 which `try` it is in only before calls that may throw: these are, by pointers that it can't follow.
static int (*volatile load_at)(volatile int *) = load;
static int (*volatile divide_at)(volatile int *, volatile int *) = divide;
#define load load_at
#define divide divide_at
#endif
__declspec(noinline) static int guarded(int *guards) { Guard g(guards); return load((volatile int *)0x18); }

extern "C" void entry() {
    int got = 0, guards = 0;
    // No translator: catch (...) alone.
    try { got = load((volatile int *)0x10); } catch (int) { got = -1; } catch (...) { got = 5; }
    CHECK(got == 5, "catch (...) takes an access violation");

    CHECK(_set_se_translator(translate) == 0, "no translator at first");
    got = 0; calls = 0;
    try { got = guarded(&guards); } catch (Fault &f) { got = f.code == 0xC0000005 && f.at == 0x18 ? 1 : -1; }
    CHECK(got == 1, "an access violation as a C++ exception");
    CHECK(guards == 1, "the frames between are unwound");
    CHECK(calls == 1, "the translator is called once");

    volatile int seven = 7, none = 0;
    got = 0;
    try { got = divide(&seven, &none); } catch (Fault &f) { got = f.code == 0xC0000094 ? 2 : -1; }
    CHECK(got == 2, "a division by zero");

    // Many, in a loop, and an ordinary throw beside them, which the translator doesn't see.
    int sum = 0;
    calls = 0;
    for (int i = 0; i < 500; i++) {
        try { if (i & 1) throw i; sum += load((volatile int *)(long long)(16 + i)); }
        catch (Fault &f) { sum += f.at == (unsigned long long)(16 + i); }
        catch (int v) { sum += v == i; }
    }
    CHECK(sum == 500 && calls == 250, "many");

    // One that returns changes nothing.
    CHECK(_set_se_translator(looks) == translate, "the one before is given back");
    got = 0; calls = 0;
    try { got = load((volatile int *)0x20); } catch (Fault &) { got = -1; } catch (...) { got = 3; }
    CHECK(got == 3 && calls == 1, "a translator that returns");
    _set_se_translator(0);

    puts(failures ? "seh: failed" : "seh: all passed");
    exit(failures ? 1 : 0);
}
