// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// tests/cxx/classes.cpp: the classes that Visual C++ 2005's to 2013's runtimes export with their members: exception and what
// comes from it, type_info, operator new with its handler, and exception_ptr's functions. tests/narrow/cxx.sh builds it for
// x86, where a member function gets its object in ECX and takes its arguments away itself.
extern "C" int puts(const char *);
extern "C" int strcmp(const char *, const char *);
extern "C" __declspec(dllimport) void exit(int);
extern "C" int _fltused = 0;
typedef __SIZE_TYPE__ size_t;
#define IMPORT __declspec(dllimport)

class type_info {
public:
    IMPORT virtual ~type_info();
    IMPORT const char *name() const;
    IMPORT const char *raw_name() const;
    IMPORT bool operator==(const type_info &) const;
private:
    void *kept; char text[1];
};
namespace std {
class IMPORT exception {
public:
    exception(); exception(const char *const &); exception(const exception &); exception &operator=(const exception &);
    virtual ~exception(); virtual const char *what() const;
private:
    const char *text; int own;
};
class IMPORT bad_alloc : public exception { public: bad_alloc(const char *); bad_alloc(const bad_alloc &); virtual ~bad_alloc(); };
class IMPORT bad_cast : public exception { public: bad_cast(const char *); bad_cast(const bad_cast &); virtual ~bad_cast(); };
class IMPORT bad_typeid : public exception { public: bad_typeid(const char *); bad_typeid(const bad_typeid &); virtual ~bad_typeid(); };
}
IMPORT void *operator new(size_t);
IMPORT void operator delete(void *) noexcept;
typedef int (__cdecl *Handler)(size_t);
IMPORT Handler _set_new_handler(Handler);
IMPORT void (*set_terminate(void (*)()))();
IMPORT void terminate();
IMPORT void __ExceptionPtrCreate(void *);
IMPORT void __ExceptionPtrDestroy(void *);
IMPORT void __ExceptionPtrCopy(void *, const void *);
IMPORT void __ExceptionPtrCurrentException(void *);
IMPORT void __ExceptionPtrRethrow(const void *);
IMPORT bool __ExceptionPtrToBool(const void *);
IMPORT bool __ExceptionPtrCompare(const void *, const void *);

static int failures;
#define CHECK(c, what) do { if (!(c)) { failures++; puts("FAIL " what); } } while (0)
static bool same(const char *a, const char *b) { return strcmp(a, b) == 0; }

struct Mine : std::exception { int n; Mine(int n) : n(n) {} const char *what() const override { return "mine"; } };
struct Cast : std::bad_cast { int n; Cast() : std::bad_cast("a cast"), n(5) {} };
struct Counted { static int live; int n; Counted(int n) : n(n) { live++; } Counted(const Counted &o) : n(o.n) { live++; } ~Counted() { live--; } };
int Counted::live;
static int asked;
static int __cdecl handler(size_t) { return ++asked < 3; }
static void ended() { puts(failures ? "classes: failed" : "classes: all passed"); exit(failures ? 1 : 0); }

extern "C" void entry() {
    try { throw std::exception(); } catch (std::exception &e) { CHECK(same(e.what(), "Unknown exception"), "exception()"); }
    const char *text = "text";
    {
        std::exception a(text), b(a), c;
        CHECK(same(a.what(), text) && a.what() != text, "exception(text) has a copy");
        c = b;
        CHECK(same(b.what(), text) && same(c.what(), text) && b.what() != a.what(), "a copy of an exception");
    }
    try { throw Mine(4); } catch (std::exception &e) {
        CHECK(same(e.what(), "mine"), "a virtual function of the program's");
        CHECK(same(typeid(e).name(), "struct Mine") && same(typeid(e).raw_name(), ".?AUMine@@") && typeid(e) == typeid(Mine), "type_info");
    }
    try { throw Cast(); } catch (std::bad_cast e) { CHECK(same(e.what(), "a cast"), "caught by value"); }
    try { throw Cast(); } catch (std::exception e) { CHECK(same(e.what(), "a cast"), "caught by value as its base"); }
    std::exception *p = new std::bad_typeid("x");
    CHECK(same(typeid(*p).name(), "class std::bad_typeid"), "the runtime's own vftable");
    CHECK(dynamic_cast<std::bad_typeid *>(p) && !dynamic_cast<std::bad_cast *>(p), "dynamic_cast with the runtime's own types");
    delete p;
    Mine mine(1);
    std::exception *q = &mine;
    int got = 0;
    try { (void)dynamic_cast<std::bad_cast &>(*q); } catch (std::bad_cast &e) { got = same(e.what(), "Bad dynamic_cast!"); }
    CHECK(got, "bad_cast from dynamic_cast");
    _set_new_handler(handler);
    volatile size_t much = ~(size_t)0 / 2 - 15;
    got = 0;
    try { operator new(much); } catch (std::bad_alloc &e) { got = same(e.what(), "bad allocation"); }
    CHECK(got && asked == 3, "bad_alloc after the handler gave up");
    CHECK(_set_new_handler(0) == handler, "the handler before");
#ifdef EXCEPTION_PTR
    void *a[2], *b[2];
    __ExceptionPtrCreate(a);
    CHECK(!__ExceptionPtrToBool(a), "an empty exception_ptr");
    try { throw Counted(9); } catch (...) { __ExceptionPtrCurrentException(b); }
    CHECK(__ExceptionPtrToBool(b) && Counted::live == 1, "current_exception");
    __ExceptionPtrCopy(a, b);
    CHECK(__ExceptionPtrCompare(a, b), "a copy of an exception_ptr");
    got = 0;
    try { __ExceptionPtrRethrow(a); } catch (Counted &c) { got = c.n; }
    CHECK(got == 9, "rethrow_exception");
    __ExceptionPtrDestroy(a);
    CHECK(Counted::live == 1, "one is left");
    __ExceptionPtrDestroy(b);
    CHECK(Counted::live == 0, "none is left");
#endif
    set_terminate(ended);
    terminate();
}
