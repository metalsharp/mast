// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// tests/cxx/rtti.cpp: run-time type information and the runtime's C++ classes, in Microsoft's ABI. dynamic_cast
// down, across, to void and through virtual bases; typeid and type_info; bad_cast and bad_typeid, which the
// runtime throws; std::exception, which it exports; and operators new and delete. It has no headers: the classes
// are declared as Visual C++'s are, so the names the compiler gives them are the runtime's.

extern "C" __declspec(dllimport) int puts(const char *);
extern "C" __declspec(dllimport) void exit(int);
extern "C" __declspec(dllimport) void *__stdcall GetProcessHeap();
extern "C" __declspec(dllimport) void *__stdcall HeapAlloc(void *, unsigned, decltype(sizeof 0));
extern "C" __declspec(dllimport) int __stdcall HeapFree(void *, unsigned, void *);
extern "C" int _fltused = 0;
// The type descriptors that the compiler writes point to this; the program has its own.
void *type_info_table[2] __asm__("??_7type_info@@6B@");

class __declspec(dllimport) type_info {
public:
    virtual ~type_info();
    const char *name() const;
    const char *raw_name() const;
    bool operator==(const type_info &) const;
    bool operator!=(const type_info &) const;
private:
    mutable void *data;
    char decorated[1];
};
namespace std {
using ::type_info;
class __declspec(dllimport) exception {
public:
    exception();
    exception(const char *const &);
    exception(const exception &);
    exception &operator=(const exception &);
    virtual ~exception();
    virtual const char *what() const;
private:
    const char *text;
    int owns;
};
class __declspec(dllimport) bad_cast : public exception {
public:
    bad_cast(const char *message = "bad cast");
    bad_cast(const bad_cast &);
    virtual ~bad_cast();
};
class __declspec(dllimport) bad_typeid : public exception {
public:
    bad_typeid(const char *message = "bad typeid");
    bad_typeid(const bad_typeid &);
    virtual ~bad_typeid();
};
}

#ifdef LOCAL_NEW
// vcruntime140.dll has no operators new and delete: a program links its own.
void *operator new(decltype(sizeof 0) n) { return HeapAlloc(GetProcessHeap(), 0, n); }
void *operator new[](decltype(sizeof 0) n) { return HeapAlloc(GetProcessHeap(), 0, n); }
void operator delete(void *p) noexcept { HeapFree(GetProcessHeap(), 0, p); }
void operator delete[](void *p) noexcept { HeapFree(GetProcessHeap(), 0, p); }
void operator delete(void *p, decltype(sizeof 0)) noexcept { HeapFree(GetProcessHeap(), 0, p); }
void operator delete[](void *p, decltype(sizeof 0)) noexcept { HeapFree(GetProcessHeap(), 0, p); }
#endif

static int failures, checks;
static void check(bool ok, const char *what) {
    checks++;
    if (!ok) { failures++; puts(what); }
}
static bool same_text(const char *a, const char *b) {
    if (!a || !b) return false;
    while (*a && *a == *b) { a++; b++; }
    return *a == *b;
}

struct A { virtual ~A() {} int a = 1; };
struct B : A { int b = 2; };
struct C { virtual ~C() {} int c = 3; };
struct D : B, C { int d = 4; };
struct V { virtual ~V() {} int v = 5; };
struct E : virtual V { int e = 6; };
struct F : virtual V { int f = 7; };
struct G : E, F { int g = 8; };
struct H : private A { A *self() { return this; } };
struct I : A {};
struct J : A {};
struct K : I, J {};
struct Error : std::exception {
    Error() : std::exception("own") {}
    const char *what() const override { return "error"; }
};

// Kept from the optimiser, so that each cast is done at run time.
template <typename T> T *opaque(T *p) { T *volatile q = p; return q; }

extern "C" void entry() {
    D d;
    A *a = opaque<A>(&d);
    check(dynamic_cast<D *>(a) == &d, "FAIL down to D");
    check(dynamic_cast<C *>(a) == static_cast<C *>(&d), "FAIL across to C");
    C *c = opaque<C>(&d);
    check(dynamic_cast<B *>(c) == static_cast<B *>(&d), "FAIL across from C to B");
    check(dynamic_cast<D *>(c) == &d, "FAIL down from the second base");
    check(dynamic_cast<void *>(c) == static_cast<void *>(&d), "FAIL to void");
    A plain;
    check(dynamic_cast<D *>(opaque<A>(&plain)) == nullptr, "FAIL a wrong cast gives null");
    check(dynamic_cast<C *>(opaque<A>(&plain)) == nullptr, "FAIL a wrong cast across gives null");

    G g;
    V *v = opaque<V>(&g);
    check(dynamic_cast<G *>(v) == &g, "FAIL down from a virtual base");
    check(dynamic_cast<E *>(v) == static_cast<E *>(&g), "FAIL to E from a virtual base");
    check(dynamic_cast<F *>(v) == static_cast<F *>(&g), "FAIL to F from a virtual base");
    check(dynamic_cast<void *>(v) == static_cast<void *>(&g), "FAIL to void from a virtual base");
    E *e = opaque<E>(&g);
    check(dynamic_cast<F *>(e) == static_cast<F *>(&g), "FAIL across between virtual bases");

    H h;
    check(dynamic_cast<H *>(opaque<A>(h.self())) == nullptr, "FAIL down through a private base");
    K k;
    A *ka = opaque<A>(static_cast<I *>(&k));
    check(dynamic_cast<K *>(ka) == &k, "FAIL down with A twice");
    check(dynamic_cast<J *>(ka) == static_cast<J *>(&k), "FAIL across with A twice");

    check(typeid(*a) == typeid(D), "FAIL typeid of an object");
    check(typeid(*a) != typeid(A), "FAIL typeid differs");
    check(same_text(typeid(*a).name(), "struct D"), typeid(*a).name());
    check(same_text(typeid(*a).raw_name(), ".?AUD@@"), "FAIL raw_name");
    check(typeid(*v) == typeid(G), "FAIL typeid through a virtual base");

    int caught = 0;
    try { D &r = dynamic_cast<D &>(*opaque<A>(&plain)); (void)r; }
    catch (std::bad_cast &x) { caught = 1; check(x.what() != nullptr, "FAIL bad_cast's text"); }
    check(caught == 1, "FAIL bad_cast");
    caught = 0;
    try { D &r = dynamic_cast<D &>(*opaque<A>(&plain)); (void)r; }
    catch (std::exception &x) { caught = 2; check(same_text(x.what(), "Bad dynamic_cast!"), x.what()); }
    check(caught == 2, "FAIL bad_cast as std::exception");
    caught = 0;
    try { std::bad_cast b = std::bad_cast(); throw b; }
    catch (std::bad_cast x) { caught = 3; check(same_text(x.what(), "bad cast"), "FAIL bad_cast's own text"); }
    check(caught == 3, "FAIL a thrown bad_cast by value");
    caught = 0;
    try { A *none = opaque<A>(nullptr); (void)typeid(*none); }
    catch (std::bad_typeid &) { caught = 4; }
    check(caught == 4, "FAIL bad_typeid");

    caught = 0;
    try { throw std::exception("hello"); }
    catch (std::exception &x) { caught = 5; check(same_text(x.what(), "hello"), "FAIL std::exception's text"); }
    check(caught == 5, "FAIL std::exception");
    caught = 0;
    try { throw Error(); }
    catch (std::exception &x) { caught = 6; check(same_text(x.what(), "error"), "FAIL a class of the program's"); }
    check(caught == 6, "FAIL a program's exception class");
    std::exception empty;
    check(same_text(empty.what(), "Unknown exception"), "FAIL an exception without text");
    std::exception first("one"), second(first);
    second = std::exception("two");
    check(same_text(first.what(), "one") && same_text(second.what(), "two"), "FAIL copies of std::exception");

    int *many = new int[1000];
    for (int i = 0; i < 1000; i++) many[i] = i;
    check(many[999] == 999, "FAIL new[]");
    delete[] many;
    A *one = new D;
    check(dynamic_cast<D *>(one) != nullptr, "FAIL new");
    delete one;

    if (failures == 0) puts("rtti: all passed");
    exit(failures ? 1 : 0);
}
