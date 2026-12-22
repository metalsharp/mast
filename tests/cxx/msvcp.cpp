// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// tests/cxx/msvcp.cpp: Microsoft's own C++ library, msvcp140.dll of Visual Studio 2015 to 2022 or msvcp120.dll of
// 2013, shipped beside the program as programs ship it, on Mast's C runtime. Its throwers' exceptions are caught
// here by their classes, which Mast's runtime matches with msvcp's own; and its clocks, threads and random device
// answer. The functions' types are those their exported names carry. tests/cxx/run.sh builds it with Clang for
// x86_64-pc-windows-msvc, as eh.cpp, when the redistributable's DLLs are in build/downloads.
// It also keeps an exception in an exception_ptr, through msvcp140's functions on Mast's vcruntime140, or Mast's own
// in msvcr120, rethrows it and lets it go; and, with msvcr120, uses Concurrency's locks, events and tasks.
extern "C" int puts(const char *);
extern "C" __declspec(dllimport) void exit(int);
void *type_info_table[2] __asm__("??_7type_info@@6B@") = {0, 0};
extern "C" int _fltused = 0;
void operator delete(void *, decltype(sizeof 0)) noexcept {}

// The standard's classes, as catch clauses name them: the order of their virtual functions is the standard's.
namespace std {
class exception { public: virtual ~exception(); virtual const char *what() const; };
class bad_alloc : public exception {};
class logic_error : public exception {};
class length_error : public logic_error {};
class out_of_range : public logic_error {};
class runtime_error : public exception {};
__declspec(dllimport) void _Xbad_alloc();
__declspec(dllimport) void _Xlength_error(const char *);
__declspec(dllimport) void _Xout_of_range(const char *);
__declspec(dllimport) void _Xruntime_error(const char *);
__declspec(dllimport) bool uncaught_exception();
__declspec(dllimport) unsigned _Random_device();
#ifdef V140
__declspec(dllimport) int uncaught_exceptions();
#endif
}
extern "C" __declspec(dllimport) long long _Xtime_get_ticks();
// exception_ptr's functions: msvcp140's, or msvcr120's.
__declspec(dllimport) void __ExceptionPtrCreate(void *);
__declspec(dllimport) void __ExceptionPtrDestroy(void *);
__declspec(dllimport) void __ExceptionPtrCopy(void *, const void *);
__declspec(dllimport) void __ExceptionPtrCurrentException(void *);
__declspec(dllimport) void __ExceptionPtrRethrow(const void *);
__declspec(dllimport) bool __ExceptionPtrToBool(const void *);
__declspec(dllimport) bool __ExceptionPtrCompare(const void *, const void *);
#ifndef V140
namespace Concurrency {
class __declspec(dllimport) critical_section { public: critical_section(); ~critical_section(); void lock(); bool try_lock(); void unlock(); private: void *room[8]; };
class __declspec(dllimport) event { public: event(); ~event(); void set(); void reset(); unsigned long long wait(unsigned); private: void *room[8]; };
class __declspec(dllimport) CurrentScheduler { public: static void ScheduleTask(void (*)(void *), void *); static unsigned GetNumberOfVirtualProcessors(); };
}
static Concurrency::critical_section *shared_lock;
static int task_ran;
static void task(void *e) { shared_lock->lock(); task_ran++; shared_lock->unlock(); static_cast<Concurrency::event *>(e)->set(); }
#endif
#ifdef V140
extern "C" __declspec(dllimport) long long _Query_perf_counter();
extern "C" __declspec(dllimport) long long _Query_perf_frequency();
extern "C" __declspec(dllimport) unsigned _Thrd_hardware_concurrency();
#endif

static int checks, failures;
static char line[96];
static void say(const char *a, long long n) {
    int i = 0;
    while (*a && i < 64) line[i++] = *a++;
    line[i++] = ' ';
    char digits[24];
    int k = 0;
    unsigned long long v = n < 0 ? -n : n;
    do { digits[k++] = '0' + v % 10; v /= 10; } while (v);
    if (n < 0) line[i++] = '-';
    while (k) line[i++] = digits[--k];
    line[i] = 0;
    puts(line);
}
#define CHECK(c, what, n) do { checks++; if (!(c)) { failures++; say("FAIL " what, n); } } while (0)
static bool same(const char *a, const char *b) { while (*a && *a == *b) { a++; b++; } return *a == *b; }

struct Counted { int *n; Counted(int *p) : n(p) {} ~Counted() { (*n)++; } };
// A thrown class that counts its copies and its ends.
static int made, ended;
struct Thing { int v; Thing(int x) : v(x) { made++; } Thing(const Thing &o) : v(o.v) { made++; } ~Thing() { ended++; } };
__declspec(noinline) static void long_one(int *unwound) { Counted c(unwound); std::_Xlength_error("too long"); }

extern "C" void entry() {
    int caught = 0;
    try { std::_Xbad_alloc(); } catch (std::bad_alloc &e) { caught = 1; CHECK(e.what() && *e.what(), "bad_alloc's what", 0); } catch (...) { caught = 2; }
    CHECK(caught == 1, "_Xbad_alloc caught as bad_alloc", caught);
    caught = 0;
    int unwound = 0;
    try { long_one(&unwound); } catch (std::logic_error &e) { caught = 1; CHECK(same(e.what(), "too long"), "length_error's what", 0); } catch (...) { caught = 2; }
    CHECK(caught == 1 && unwound == 1, "_Xlength_error caught as logic_error, unwinding a frame", caught * 10 + unwound);
    caught = 0;
    try { std::_Xout_of_range("out"); } catch (std::length_error &) { caught = 3; } catch (std::out_of_range &e) { caught = 1; CHECK(same(e.what(), "out"), "out_of_range's what", 0); }
    CHECK(caught == 1, "_Xout_of_range caught as out_of_range, not length_error", caught);
    caught = 0;
    try { std::_Xruntime_error("run"); } catch (std::logic_error &) { caught = 3; } catch (std::exception &e) { caught = 1; CHECK(same(e.what(), "run"), "runtime_error's what", 0); }
    CHECK(caught == 1, "_Xruntime_error caught as exception", caught);
    CHECK(!std::uncaught_exception(), "uncaught_exception", 0);
    unsigned a = std::_Random_device(), b = std::_Random_device(), c = std::_Random_device();
    CHECK(a != b || b != c, "_Random_device", a);
    long long t = _Xtime_get_ticks();
    CHECK(t > 0, "_Xtime_get_ticks", t);
#ifdef V140
    CHECK(std::uncaught_exceptions() == 0, "uncaught_exceptions", std::uncaught_exceptions());
    long long f = _Query_perf_frequency(), p1 = _Query_perf_counter(), p2 = _Query_perf_counter();
    CHECK(f > 0 && p2 >= p1, "_Query_perf_counter", f);
    CHECK(_Thrd_hardware_concurrency() >= 1, "_Thrd_hardware_concurrency", _Thrd_hardware_concurrency());
#endif
    // exception_ptr: kept from a catch, rethrown after it, compared, copied and let go.
#ifndef SKIP_EPTR
    {
        void *p[2], *q[2];
        __ExceptionPtrCreate(p);
        __ExceptionPtrCreate(q);
        CHECK(!__ExceptionPtrToBool(p), "an empty exception_ptr", 0);
        try { throw Thing(41); } catch (Thing &) { __ExceptionPtrCurrentException(p); }
        CHECK(__ExceptionPtrToBool(p), "current_exception in a catch", 0);
        __ExceptionPtrCopy(q, p);
        CHECK(__ExceptionPtrCompare(p, q), "a copy of an exception_ptr is equal", 0);
        int got = 0;
        try { __ExceptionPtrRethrow(q); } catch (Thing &t) { got = t.v; } catch (...) { got = -1; }
        CHECK(got == 41, "rethrow_exception", got);
        __ExceptionPtrDestroy(q);
        __ExceptionPtrDestroy(p);
        CHECK(made == ended && made >= 2, "every Thing made has ended", made * 100 + ended);
    }
#endif
#if !defined(V140) && !defined(SKIP_CONCRT)
    {
        Concurrency::critical_section cs;
        shared_lock = &cs;
        cs.lock();
        cs.unlock();
        CHECK(cs.try_lock(), "critical_section::try_lock", 0);
        cs.unlock();
        Concurrency::event e;
        CHECK(e.wait(0) == ~0ull, "an event not set times out", 0);
        Concurrency::CurrentScheduler::ScheduleTask(task, &e);
        CHECK(e.wait(10000) == 0, "a scheduled task ran and set the event", 0);
        CHECK(task_ran == 1, "the task took the lock", task_ran);
        CHECK(Concurrency::CurrentScheduler::GetNumberOfVirtualProcessors() >= 1, "virtual processors", 0);
    }
#endif
    say("checks", checks);
    say("failed", failures);
    exit(failures);
}
