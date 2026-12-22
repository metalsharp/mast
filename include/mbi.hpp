// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// mbi.hpp: the tables of mbi.h, made by the compiler from C++ declarations, so that a function's types can't differ
// from what Mast is told about it. C++20.
//
// An interface is a class of virtual functions without a destructor, in vtable order, with a line before it and one
// after it:
//
//     MBI_FORWARD(IThing)
//     struct IThing : IUnknown { virtual int32_t Get(int32_t *value) = 0; virtual int32_t Clone(IThing **out) = 0; };
//     MBI_INTERFACE(IThing, IUnknown, "01234567-89AB-CDEF-0123-456789ABCDEF", Get, Clone)
//
// and `mbi::interface<IThing>` is its mbi_interface. An export is `MBI_EXPORT(name, function)`.
//
// Of a function's arguments, a pointer to an interface is given ('O'), a pointer to such a pointer is taken ('o'), a
// `const mbi::guid &` is an IID, and an mbi::any after it is where the interface of that IID goes. A pointer to a
// function is the program's. size_t and uintptr_t, which the Mac has as `unsigned long`, are 'Z', and intptr_t, its
// `long`, is 'z': a number that always has 64 bits is a uint64_t or int64_t. Everything else is itself.
//
// For 32-bit programs, structures with pointers and the like are described, once, before the functions that use them:
//
//     struct Item { const char *name; size_t size; IThing *thing; };
//     MBI_STRUCTURE(Item, "name:str size:size thing:object:IThing")
//
// and `mbi::structure<Item>` is its mbi_structure. By value and as `const Item *` such a structure is then converted by
// itself. A pointer that isn't const says which way it goes, with one of these, which are pointers to the function:
//
//     mbi::out<Item> item                      the function fills it
//     mbi::io<Item> item                       it reads it and may change it
//     mbi::in<Item, mbi::times(1)> items       an array: argument 1 says how many, the first being 0, for a method its object
//     mbi::out<IThing *, mbi::at(2)> things    with as many as the 32-bit number that argument 2 points to says
//     mbi::in<void *, mbi::fixed(4)> buffers   with 4
//
// mbi::handle is a handle, mbi::string and mbi::wide are text. A type of the bridge's own that is a handle too, such as
// GpImage *, says so before it is used: template <> inline constexpr bool mbi::is_handle<GpImage *> = true;
//
// With MBI_STRICT defined before this file, a plain pointer to what has another size in 32-bit programs, such as a
// HANDLE * or a void **, is an error of the compiler's.
#pragma once
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <type_traits>
#include <utility>
#include "mbi.h"

namespace mbi {

struct guid {
    uint32_t a; uint16_t b, c; uint8_t d[8];
    friend bool operator==(const guid &x, const guid &y) { return !memcmp(&x, &y, 16); }
};

// Where a function puts an interface whose IID was given: void ** on Windows.
struct any {
    void **at;
    explicit operator bool() const { return at != nullptr; }
    void *&operator*() const { return *at; }
};

constexpr uint8_t digit(char c) { return uint8_t(c <= '9' ? c - '0' : (c | 32) - 'a' + 10); }
constexpr std::array<uint8_t, 16> bytes_of(const char *t) {
    // The first three parts are numbers, little-endian in memory.
    constexpr int order[16] = { 3, 2, 1, 0, 5, 4, 7, 6, 8, 9, 10, 11, 12, 13, 14, 15 };
    std::array<uint8_t, 16> out{};
    int n = 0;
    for (; *t && n < 16; ) { if (*t == '-') { t++; continue; } out[order[n++]] = uint8_t(digit(t[0]) << 4 | digit(t[1])); t += 2; }
    return out;
}
constexpr guid guid_of(const char *t) {
    auto b = bytes_of(t);
    return { uint32_t(b[0] | b[1] << 8 | b[2] << 16) | uint32_t(b[3]) << 24, uint16_t(b[4] | b[5] << 8), uint16_t(b[6] | b[7] << 8),
             { b[8], b[9], b[10], b[11], b[12], b[13], b[14], b[15] } };
}

// What a pointer leads to: how many, and whether the function reads or fills it.
struct count { char kind; uint32_t number; };
constexpr count times(uint32_t argument) { return { '*', argument }; }
constexpr count at(uint32_t argument) { return { '@', argument }; }
constexpr count fixed(uint32_t number) { return { '=', number }; }
template <class T, count N = count{}> struct in { const T *to; operator const T *() const { return to; } const T *operator->() const { return to; } };
template <class T, count N = count{}> struct out { T *to; operator T *() const { return to; } T *operator->() const { return to; } };
template <class T, count N = count{}> struct io { T *to; operator T *() const { return to; } T *operator->() const { return to; } };
struct handle { void *value; operator void *() const { return value; } };
template <class T> inline constexpr bool is_handle = false;
template <> inline constexpr bool is_handle<handle> = true;
struct string { const char *at; operator const char *() const { return at; } };
struct wide { const char16_t *at; operator const char16_t *() const { return at; } };

template <class T> inline constexpr const char *way = nullptr;
template <class T, count N> inline constexpr const char *way<in<T, N>> = "{in:";
template <class T, count N> inline constexpr const char *way<out<T, N>> = "{out:";
template <class T, count N> inline constexpr const char *way<io<T, N>> = "{io:";

template <class T> struct describe;
template <class T> inline constexpr const char *structure_name = nullptr;
template <class T> extern const mbi_structure structure;
template <class T> inline constexpr bool known = false;
template <class T> inline constexpr const char *interface_name = nullptr;     // known before the interface is described
template <class T> concept an_interface = known<std::remove_cv_t<T>>;

// How many floats (positive) or doubles (negative) a structure is, for one that has nothing else.
template <class T> inline constexpr int reals = 0;

template <class T> extern const mbi_interface interface;

template <size_t N> struct text { char at[N + 1]{}; size_t size = 0;
    constexpr void add(char c) { if (N) at[size] = c; size++; }     // with N 0 it only counts
    constexpr void add(const char *t) { while (*t) add(*t++); }
    constexpr void number(size_t n) { if (n >= 10) number(n / 10); add(char('0' + n % 10)); } };

template <class T> constexpr const char *name_of_interface() {
    if constexpr (interface_name<T> != nullptr) return interface_name<T>; else return describe<T>::name;
}
// What an array's elements are, as {in:…} names it.
template <class T> constexpr const char *name_of() {
    using U = std::remove_cv_t<T>;
    if constexpr (structure_name<U> != nullptr) return structure_name<U>;
    else if constexpr (is_handle<U>) return "handle";
    else if constexpr (std::is_same_v<U, string>) return "str";
    else if constexpr (std::is_same_v<U, wide>) return "wstr";
    else if constexpr (std::is_pointer_v<U>) {
        if constexpr (an_interface<std::remove_pointer_t<U>>) return name_of_interface<std::remove_cv_t<std::remove_pointer_t<U>>>();
        else return "ptr";
    }
    else if constexpr (std::is_enum_v<U>) return name_of<std::underlying_type_t<U>>();
    else if constexpr (std::is_same_v<U, float>) return "f32";
    else if constexpr (std::is_same_v<U, double>) return "f64";
    else if constexpr (std::is_same_v<U, unsigned long>) return "size";
    else if constexpr (std::is_same_v<U, long>) return "long";
    else {
        static_assert(std::is_integral_v<U>, "MBI_STRUCTURE describes it first");
        constexpr const char *names[2][9] = { { "", "u8", "u16", "", "u32", "", "", "", "u64" }, { "", "i8", "i16", "", "i32", "", "", "", "i64" } };
        return names[std::is_signed_v<U>][sizeof(U)];
    }
}
template <class T, count N, class Text> constexpr void array_of(Text &t) {
    t.add(name_of<T>());
    if (N.kind) { t.add('*'); if (N.kind != '*') t.add(N.kind); t.number(N.number); }
}
template <class T, count N, class Text> constexpr void elements(Text &t, std::type_identity<in<T, N>>) { array_of<T, N>(t); }
template <class T, count N, class Text> constexpr void elements(Text &t, std::type_identity<out<T, N>>) { array_of<T, N>(t); }
template <class T, count N, class Text> constexpr void elements(Text &t, std::type_identity<io<T, N>>) { array_of<T, N>(t); }

template <class F> struct function;
template <class R, class... A> struct function<R (*)(A...)> {
    template <class T> static constexpr bool refers = [] {
        if constexpr (std::is_pointer_v<T>) {
            using P = std::remove_pointer_t<T>;
            if constexpr (std::is_function_v<P> || an_interface<P>) return true;
            else if constexpr (std::is_pointer_v<P>) return an_interface<std::remove_pointer_t<P>>;
            else return false;
        } else return false;
    }();
    // `named`: as text without refs, for a callback, where the text has the names of interfaces.
    template <class T, bool result = false, bool named = false, class Text> static constexpr void letter(Text &t) {
        using U = std::remove_cv_t<T>;
        if constexpr (std::is_void_v<U>) t.add('v');
        else if constexpr (std::is_same_v<U, const guid &>) t.add('q');
        else if constexpr (std::is_same_v<U, any>) t.add('Q');
        else if constexpr (is_handle<U>) t.add('k');
        else if constexpr (std::is_same_v<U, string>) t.add('S');
        else if constexpr (std::is_same_v<U, wide>) t.add('W');
        else if constexpr (way<U> != nullptr) { t.add(way<U>); elements(t, std::type_identity<U>{}); t.add('}'); }
        else if constexpr (structure_name<U> != nullptr) { t.add("{by:"); t.add(structure_name<U>); t.add('}'); }
        else if constexpr (std::is_reference_v<U>) t.add('p');
        else if constexpr (std::is_pointer_v<U>) {
            using P = std::remove_pointer_t<U>;
            if constexpr (std::is_function_v<P>) t.add('c');
            else if constexpr (named && !result && an_interface<P>) { t.add("{by:"); t.add(name_of_interface<std::remove_cv_t<P>>()); t.add('}'); }
            else if constexpr (named && !result && std::is_pointer_v<P> && an_interface<std::remove_pointer_t<P>>) { t.add("{out:"); t.add(name_of<P>()); t.add('}'); }
            else if constexpr (an_interface<P>) t.add('O');
            else if constexpr (std::is_pointer_v<P> && !result && an_interface<std::remove_pointer_t<P>>) t.add('o');
            else if constexpr (structure_name<std::remove_cv_t<P>> != nullptr) {
                static_assert(result || std::is_const_v<P>, "mbi::out or mbi::io says which way a described structure goes");
                if constexpr (result) t.add('p'); else { t.add("{in:"); t.add(structure_name<std::remove_cv_t<P>>); t.add('}'); }
            }
            else {
#ifdef MBI_STRICT
                using V = std::remove_cv_t<P>;
                static_assert(!is_handle<V> && !std::is_pointer_v<V> && !std::is_same_v<V, string> && !std::is_same_v<V, wide>
                    && !std::is_same_v<V, unsigned long> && !std::is_same_v<V, long>, "mbi::in, mbi::out or mbi::io says which way it goes");
#endif
                t.add('p');
            }
        }
        else if constexpr (std::is_enum_v<U>) letter<std::underlying_type_t<U>, result, named>(t);
        else if constexpr (std::is_same_v<U, float>) t.add('f');
        else if constexpr (std::is_same_v<U, double>) t.add('d');
        else if constexpr (std::is_same_v<U, unsigned long>) t.add('Z');
        else if constexpr (std::is_same_v<U, long>) t.add('z');
        else if constexpr (std::is_integral_v<U>) t.add((std::is_signed_v<U> ? "?bh?i???l" : "?BH?I???L")[sizeof(U)]);
        else {
            static_assert(std::is_trivially_copyable_v<U>, "a structure that can be passed by value");
            if (reals<U> > 0) { t.add('F'); t.number(size_t(reals<U>)); }
            else if (reals<U> < 0) { t.add('D'); t.number(size_t(-reals<U>)); }
            else { t.add('s'); t.number(sizeof(U)); t.add(';'); }
        }
    }
    template <bool named = false, class Text> static constexpr void all(Text &t) { letter<R, true, named>(t); (letter<A, false, named>(t), ...); }
    static constexpr size_t length = [] { text<0> t; all(t); return t.size; }();
    static constexpr auto types = [] { text<length> t; all(t); return t; }();
    static constexpr auto named_types = [] {
        constexpr size_t size = [] { text<0> t; all<true>(t); return t.size; }();
        text<size> t; all<true>(t); return t;
    }();
    static constexpr auto c_types = [] { text<length + 1> t; t.add('_'); all(t); return t; }();
    template <class T> static constexpr const void *ref() {
        using P = std::remove_pointer_t<T>;
        if constexpr (std::is_function_v<P>) return function<T>::named_types.at;
        else if constexpr (an_interface<P>) return &interface<std::remove_cv_t<P>>;
        else return &interface<std::remove_cv_t<std::remove_pointer_t<P>>>;
    }
    static constexpr size_t ref_count = (size_t(refers<R>) + ... + size_t(refers<A>));
    static constexpr auto refs = [] {
        std::array<const void *, ref_count + 1> r{};
        size_t n = 0;
        auto one = [&]<class T>(std::type_identity<T>) { if constexpr (refers<T>) r[n++] = ref<T>(); };
        one(std::type_identity<R>{});
        (one(std::type_identity<A>{}), ...);
        return r;
    }();
    static constexpr mbi_function row(const char *name) { return { name, types.at, ref_count ? refs.data() : nullptr }; }
};
// A method's first argument is its object, which needs no look.
template <class R, class C, class... A> struct function<R (C::*)(A...)> : function<R (*)(const void *, A...)> {};

template <class... F> constexpr std::array<mbi_function, sizeof...(F)> rows(F... f) { return { f... }; }
template <class T> constexpr auto methods_of() {
    if constexpr (std::is_void_v<typename describe<T>::base>) return describe<T>::own();
    else {
        constexpr auto base = methods_of<typename describe<T>::base>();
        constexpr auto own = describe<T>::own();
        std::array<mbi_function, base.size() + own.size()> all{};
        for (size_t i = 0; i < base.size(); i++) all[i] = base[i];
        for (size_t i = 0; i < own.size(); i++) all[base.size() + i] = own[i];
        return all;
    }
}
template <class T> inline constexpr auto methods = methods_of<T>();
template <class T> constexpr mbi_interface make() {
    mbi_interface i{};
    auto b = bytes_of(describe<T>::iid);
    for (int k = 0; k < 16; k++) i.iid[k] = b[size_t(k)];
    i.name = describe<T>::name;
    i.methods = methods<T>.data();
    i.method_count = uint32_t(methods<T>.size());
    return i;
}
template <class T> constinit const mbi_interface interface = make<T>();
template <class T> inline constexpr guid iid = guid_of(describe<T>::iid);

template <class F> mbi_export row(const char *name, F f, uint32_t ordinal = 0, bool c = false) {
    constexpr size_t n = function<F>::ref_count;
    return { name, reinterpret_cast<void *>(f), c ? function<F>::c_types.at : function<F>::types.at, n ? function<F>::refs.data() : nullptr, ordinal };
}

} // namespace mbi

#define MBI_PARENS ()
#define MBI_EXPAND(...) MBI_EXPAND3(MBI_EXPAND3(MBI_EXPAND3(MBI_EXPAND3(__VA_ARGS__))))
#define MBI_EXPAND3(...) MBI_EXPAND2(MBI_EXPAND2(MBI_EXPAND2(MBI_EXPAND2(__VA_ARGS__))))
#define MBI_EXPAND2(...) MBI_EXPAND1(MBI_EXPAND1(MBI_EXPAND1(MBI_EXPAND1(__VA_ARGS__))))
#define MBI_EXPAND1(...) __VA_ARGS__
#define MBI_EACH(...) __VA_OPT__(MBI_EXPAND(MBI_EACH_ONE(__VA_ARGS__)))
#define MBI_EACH_ONE(m, ...) mbi::function<decltype(&self::m)>::row(#m) __VA_OPT__(, MBI_EACH_AGAIN MBI_PARENS (__VA_ARGS__))
#define MBI_EACH_AGAIN() MBI_EACH_ONE

// Says that a class, which may be declared later, is an interface.
#define MBI_FORWARD(type) struct type; template <> inline constexpr bool mbi::known<type> = true; \
    template <> inline constexpr const char *mbi::interface_name<type> = #type;
// Of an interface: its class, what it inherits (void for none), its IID and its own methods in order.
#define MBI_INTERFACE(type, parent, id, ...) \
    template <> struct mbi::describe<type> { \
        static_assert(mbi::known<type>, "MBI_FORWARD comes first"); \
        using self = type; \
        using base = parent; \
        static constexpr const char *iid = id, *name = #type; \
        static constexpr auto own() { return mbi::rows(MBI_EACH(__VA_ARGS__)); } \
    };
#define MBI_EXPORT(name, function) mbi::row(#name, function)
// Of a function that is __cdecl in a 32-bit program.
#define MBI_EXPORT_C(name, function) mbi::row(#name, function, 0, true)
// Of a structure: its fields as mbi_structure has them, and the tag that it has in a chain, if it has one.
#define MBI_STRUCTURE(type, fields_of, ...) \
    template <> inline constexpr const char *mbi::structure_name<type> = #type; \
    template <> inline constinit const mbi_structure mbi::structure<type> = { #type, fields_of, sizeof(type), 0 __VA_OPT__(+) __VA_ARGS__ };
