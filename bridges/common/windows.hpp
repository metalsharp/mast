// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// What Mast's own bridges have in common: Windows' types with the sizes they have there, COM objects, and the host.
// From Microsoft's public documentation of each type.
#pragma once
#include <atomic>
#include <cstdlib>
#include <string>
#include "../../include/mbi.hpp"

using HRESULT = int32_t;
using BOOL = int32_t;
using WORD = uint16_t;
using DWORD = uint32_t;
using UINT = uint32_t;
using LONG = int32_t;
using ULONG = uint32_t;
using BYTE = uint8_t;
// A HANDLE, an HWND, an HMODULE and their like: a number for the bridge, and a handle in the types of functions, for 32-bit
// programs.
struct HANDLE {
    uint64_t value;
    HANDLE() = default;
    constexpr HANDLE(uint64_t value) : value(value) {}
    constexpr operator uint64_t() const { return value; }
};
template <> inline constexpr bool mbi::is_handle<HANDLE> = true;
using HWND = HANDLE;
using WCHAR = char16_t;
using GUID = mbi::guid;
using REFERENCE_TIME = int64_t;        // units of 100 ns

constexpr HRESULT hr(uint32_t code) { return static_cast<HRESULT>(code); }
constexpr HRESULT S_OK = 0, S_FALSE = 1;
constexpr HRESULT E_NOTIMPL = hr(0x80004001), E_NOINTERFACE = hr(0x80004002), E_POINTER = hr(0x80004003), E_FAIL = hr(0x80004005),
    E_UNEXPECTED = hr(0x8000FFFF), E_ACCESSDENIED = hr(0x80070005), E_OUTOFMEMORY = hr(0x8007000E), E_INVALIDARG = hr(0x80070057),
    E_NOTFOUND = hr(0x80070490), CLASS_E_NOAGGREGATION = hr(0x80040110), CLASS_E_CLASSNOTAVAILABLE = hr(0x80040111),
    CO_E_NOTINITIALIZED = hr(0x800401F0);

extern const mbi_host *host;
constexpr GUID GUID_NULL{};

MBI_FORWARD(IUnknown)
struct IUnknown {
    virtual HRESULT QueryInterface(const GUID &iid, mbi::any out) = 0;
    virtual ULONG AddRef() = 0;
    virtual ULONG Release() = 0;
};
MBI_INTERFACE(IUnknown, void, "00000000-0000-0000-C000-000000000046", QueryInterface, AddRef, Release)

MBI_FORWARD(IClassFactory)
struct IClassFactory : IUnknown {
    virtual HRESULT CreateInstance(IUnknown *outer, const GUID &iid, mbi::any out) = 0;
    virtual HRESULT LockServer(BOOL lock) = 0;
};
MBI_INTERFACE(IClassFactory, IUnknown, "00000001-0000-0000-C000-000000000046", CreateInstance, LockServer)

// An object that answers for the interfaces I, and for those that each inherits when `also` names them. Its last
// Release deletes it.
template <class... I> class Object : public I... {
    using First = std::tuple_element_t<0, std::tuple<I...>>;
public:
    HRESULT QueryInterface(const GUID &iid, mbi::any out) override {
        if (!out) return E_POINTER;
        *out = nullptr;
        void *found = nullptr;
        if (iid == mbi::iid<IUnknown>) found = static_cast<First *>(this);
        else ((void)(found || (found = is<I>(iid, static_cast<I *>(this)))), ...);
        if (!found) found = other(iid);
        if (!found) return E_NOINTERFACE;
        *out = found;
        AddRef();
        return S_OK;
    }
    ULONG AddRef() override { return references.fetch_add(1) + 1; }
    ULONG Release() override {
        ULONG left = references.fetch_sub(1) - 1;
        if (!left) delete this;
        return left;
    }
protected:
    virtual void *other(const GUID &) { return nullptr; }
    std::atomic<ULONG> references{1};
public:
    // The first interface's table ends before this one's, which is not in it for the program.
    virtual ~Object() = default;
private:
    template <class T> static void *is(const GUID &iid, T *as) {
        if (iid == mbi::iid<T>) return as;
        using B = typename mbi::describe<T>::base;
        if constexpr (!std::is_void_v<B> && !std::is_same_v<B, IUnknown>) return is<B>(iid, as);
        else return nullptr;
    }
};

// A reference that is let go of by itself.
template <class T> class Ref {
    T *p = nullptr;
public:
    Ref() = default;
    Ref(T *take) : p(take) {}
    Ref(const Ref &o) : p(o.p) { if (p) p->AddRef(); }
    Ref(Ref &&o) noexcept : p(std::exchange(o.p, nullptr)) {}
    ~Ref() { if (p) p->Release(); }
    Ref &operator=(Ref o) { std::swap(p, o.p); return *this; }
    static Ref share(T *o) { if (o) o->AddRef(); return Ref(o); }
    T *get() const { return p; }
    T *give() { return std::exchange(p, nullptr); }
    T *operator->() const { return p; }
    explicit operator bool() const { return p != nullptr; }
};

// A class object whose instances `make` makes.
class Factory final : public Object<IClassFactory> {
    HRESULT (*make)(const GUID &, mbi::any);
public:
    explicit Factory(HRESULT (*make)(const GUID &, mbi::any)) : make(make) {}
    HRESULT CreateInstance(IUnknown *outer, const GUID &iid, mbi::any out) override {
        if (!out) return E_POINTER;
        *out = nullptr;
        return outer ? CLASS_E_NOAGGREGATION : make(iid, out);
    }
    HRESULT LockServer(BOOL) override { return S_OK; }
};
// Gives an object's interface, and lets go of the reference that made it.
template <class T> HRESULT answer(T *made, const GUID &iid, mbi::any out) {
    HRESULT r = made->QueryInterface(iid, out);
    made->Release();
    return r;
}

// An event or another object that a HANDLE of the program's led to.
class Waitable {
    mbi_object *o = nullptr;
public:
    Waitable() = default;
    explicit Waitable(HANDLE h) { if (h) host->object_open(h, &o); }
    Waitable(Waitable &&w) noexcept : o(std::exchange(w.o, nullptr)) {}
    Waitable &operator=(Waitable w) { std::swap(o, w.o); return *this; }
    ~Waitable() { if (o) host->object_close(o); }
    explicit operator bool() const { return o != nullptr; }
    void set() const { if (o) host->event_set(o); }
};

// Memory that the program works with by a pointer that a function gave it: where a 32-bit program reaches it. What it grows
// by is zero.
class Reachable {
    uint8_t *at = nullptr;
    size_t used = 0, room = 0;
    void let_go() { if (host->narrow) { if (at) host->release(at); } else free(at); }
public:
    Reachable() = default;
    explicit Reachable(size_t size) { resize(size); }
    Reachable(Reachable &&r) noexcept : at(std::exchange(r.at, nullptr)), used(std::exchange(r.used, 0)), room(std::exchange(r.room, 0)) {}
    Reachable &operator=(Reachable r) noexcept { std::swap(at, r.at); std::swap(used, r.used); std::swap(room, r.room); return *this; }
    ~Reachable() { let_go(); }
    // What is there stays, though not always at the same place. Whether there was memory for it.
    bool resize(size_t size) {
        if (size > room) {
            void *now = nullptr;
            if (host->narrow) host->allocate(size, &now); else now = calloc(1, size);
            if (!now) return false;
            if (used) memcpy(now, at, used);
            let_go();
            at = static_cast<uint8_t *>(now);
            room = size;
        } else if (size > used) memset(at + used, 0, size - used);
        used = size;
        return true;
    }
    void clear() { used = 0; }
    uint8_t *data() const { return at; }
    size_t size() const { return used; }
    bool empty() const { return !used; }
};
// A described structure of the program's, where a function's types can't say that it is one. `give` writes it back.
template <class T> class Given {
    T *p;
    mbi_addr at;
public:
    explicit Given(void *program) : p(static_cast<T *>(program)), at(reinterpret_cast<mbi_addr>(program)) { if (host->narrow && p) p = static_cast<T *>(host->structures_from_program(mbi::structure_name<T>, at, 1)); }
    explicit operator bool() const { return p != nullptr; }
    T *operator->() const { return p; }
    void give() const { if (host->narrow && p) host->structures_to_program(mbi::structure_name<T>, p, at, 1); }
};

// Memory that the program frees with CoTaskMemFree.
void *task_memory(size_t size);
WCHAR *task_text(const std::u16string &text);
std::u16string widen(const std::string &utf8);
std::string narrow(const WCHAR *text);
// A function of one of the program's DLLs, as GetProcAddress gives it, or 0.
mbi_addr program_function(const char *module, const char *name);
void say(mbi_log_level level, const char *format, ...) __attribute__((format(printf, 2, 3)));
