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
// function is the program's. Everything else is itself.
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

template <class T> struct describe;
template <class T> inline constexpr bool known = false;
template <class T> concept an_interface = known<std::remove_cv_t<T>>;

// How many floats (positive) or doubles (negative) a structure is, for one that has nothing else.
template <class T> inline constexpr int reals = 0;

template <class T> extern const mbi_interface interface;

template <size_t N> struct text { char at[N + 1]{}; size_t size = 0; constexpr void add(char c) { at[size++] = c; }
    constexpr void number(size_t n) { if (n >= 10) number(n / 10); add(char('0' + n % 10)); } };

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
    template <class T, class Text> static constexpr void letter(Text &t, bool result) {
        using U = std::remove_cv_t<T>;
        if constexpr (std::is_void_v<U>) t.add('v');
        else if constexpr (std::is_same_v<U, const guid &>) t.add('q');
        else if constexpr (std::is_same_v<U, any>) t.add('Q');
        else if constexpr (std::is_reference_v<U>) t.add('p');
        else if constexpr (std::is_pointer_v<U>) {
            using P = std::remove_pointer_t<U>;
            if constexpr (std::is_function_v<P>) t.add('c');
            else if constexpr (an_interface<P>) t.add('O');
            else if constexpr (std::is_pointer_v<P>) t.add(!result && an_interface<std::remove_pointer_t<P>> ? 'o' : 'p');
            else t.add('p');
        }
        else if constexpr (std::is_enum_v<U>) letter<std::underlying_type_t<U>>(t, result);
        else if constexpr (std::is_same_v<U, float>) t.add('f');
        else if constexpr (std::is_same_v<U, double>) t.add('d');
        else if constexpr (std::is_integral_v<U>) t.add((std::is_signed_v<U> ? "?bh?i???l" : "?BH?I???L")[sizeof(U)]);
        else {
            static_assert(std::is_trivially_copyable_v<U>, "a structure that can be passed by value");
            if (reals<U> > 0) { t.add('F'); t.number(size_t(reals<U>)); }
            else if (reals<U> < 0) { t.add('D'); t.number(size_t(-reals<U>)); }
            else { t.add('s'); t.number(sizeof(U)); t.add(';'); }
        }
    }
    static constexpr auto types = [] { text<8 * (sizeof...(A) + 1)> t; letter<R>(t, true); (letter<A>(t, false), ...); return t; }();
    template <class T> static constexpr const void *ref() {
        using P = std::remove_pointer_t<T>;
        if constexpr (std::is_function_v<P>) return function<T>::types.at;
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

template <class F> mbi_export row(const char *name, F f, uint32_t ordinal = 0) {
    constexpr size_t n = function<F>::ref_count;
    return { name, reinterpret_cast<void *>(f), function<F>::types.at, n ? function<F>::refs.data() : nullptr, ordinal };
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
#define MBI_FORWARD(type) struct type; template <> inline constexpr bool mbi::known<type> = true;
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
