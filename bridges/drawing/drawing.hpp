// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// What the parts of the drawing bridge have for each other: each DLL's exports and interfaces for bridge.cpp, Core
// Foundation's objects, and streams.
#pragma once
// Core Foundation's own IUnknown isn't wanted.
#define __COREFOUNDATION_CFPLUGINCOM__ 1
#include "../common/windows.hpp"
#include <CoreGraphics/CoreGraphics.h>
#include <functional>
#include <memory>
#include <vector>

std::vector<mbi_module> wic_modules();
std::vector<mbi_interface> wic_interfaces();
std::vector<mbi_module> dwrite_modules();
std::vector<mbi_interface> dwrite_interfaces();
std::vector<mbi_module> d2d_modules();
std::vector<mbi_interface> d2d_interfaces();

// A reference to an object of Core Foundation's that is let go of by itself.
template <class T> class CF {
    T p = nullptr;
public:
    CF() = default;
    CF(T take) : p(take) {}
    CF(const CF &o) : p(o.p) { if (p) CFRetain(p); }
    CF(CF &&o) noexcept : p(std::exchange(o.p, nullptr)) {}
    ~CF() { if (p) CFRelease(p); }
    CF &operator=(CF o) { std::swap(p, o.p); return *this; }
    static CF share(T o) { if (o) CFRetain(o); return CF(o); }
    T get() const { return p; }
    operator T() const { return p; }
    explicit operator bool() const { return p != nullptr; }
    T give() { return std::exchange(p, nullptr); }
};
CF<CFStringRef> cf_text(const WCHAR *text, size_t count);
inline CF<CFStringRef> cf_text(const std::u16string &t) { return cf_text(t.data(), t.size()); }
CF<CFStringRef> cf_text(const char *utf8);
std::u16string text_of(CFStringRef t);
CF<CFNumberRef> cf_number(double n);
double number_of(CFTypeRef n, double otherwise = 0);

// Says once in the log that a program asked for what isn't here.
void missing(const char *what);
#define MISSING(what) do { static std::atomic<bool> said; if (!said.exchange(true)) missing(what); } while (0)
// An object without an interface that it was asked for.
void no_interface(const char *object, const GUID &iid);
std::string guid_text(const GUID &g);

inline bool same_text(const WCHAR *a, const WCHAR *b) {     // but for the case of ASCII's letters
    auto low = [](WCHAR c) { return c >= 'A' && c <= 'Z' ? WCHAR(c + 32) : c; };
    while (*a && low(*a) == low(*b)) a++, b++;
    return low(*a) == low(*b);
}
// Text into a program's buffer of `room` units, with its end, as the interfaces that give names do.
HRESULT give_text(const std::u16string &t, UINT room, WCHAR *to, UINT *actual);

// Rows or anything else of many equal parts, on as many processors as it is worth.
void in_parts(size_t count, size_t least, const std::function<void(size_t from, size_t to)> &work);

// The COM interfaces that more than one of the DLLs takes.
MBI_FORWARD(ISequentialStream) MBI_FORWARD(IStream)
struct STATSTG { WCHAR *pwcsName; DWORD type; uint64_t cbSize, mtime, ctime, atime; DWORD grfMode, grfLocksSupported; GUID clsid; DWORD grfStateBits, reserved; };
MBI_STRUCTURE(STATSTG, "name:ptr type:u32 size:u64 times:u64*3 mode:u32 locks:u32 clsid:u32*4 state:u32 reserved:u32")
static_assert(sizeof(STATSTG) == 80);
struct ISequentialStream : IUnknown {
    virtual HRESULT Read(mbi::out<BYTE, mbi::times(2)> to, ULONG size, mbi::out<ULONG> read) = 0;
    virtual HRESULT Write(mbi::in<BYTE, mbi::times(2)> from, ULONG size, mbi::out<ULONG> written) = 0;
};
struct IStream : ISequentialStream {
    virtual HRESULT Seek(int64_t by, DWORD from, mbi::out<uint64_t> now) = 0;
    virtual HRESULT SetSize(uint64_t size) = 0;
    virtual HRESULT CopyTo(IStream *to, uint64_t size, mbi::out<uint64_t> read, mbi::out<uint64_t> written) = 0;
    virtual HRESULT Commit(DWORD flags) = 0;
    virtual HRESULT Revert() = 0;
    virtual HRESULT LockRegion(uint64_t at, uint64_t size, DWORD type) = 0;
    virtual HRESULT UnlockRegion(uint64_t at, uint64_t size, DWORD type) = 0;
    virtual HRESULT Stat(mbi::out<STATSTG> out, DWORD flags) = 0;
    virtual HRESULT Clone(IStream **out) = 0;
};
MBI_INTERFACE(ISequentialStream, IUnknown, "0C733A30-2A1C-11CE-ADE5-00AA0044773D", Read, Write)
MBI_INTERFACE(IStream, ISequentialStream, "0000000C-0000-0000-C000-000000000046", Seek, SetSize, CopyTo, Commit, Revert, LockRegion, UnlockRegion, Stat, Clone)

using Bytes = std::vector<uint8_t>;
CF<CFDataRef> cf_data(Bytes &&bytes);
// Everything of a stream from its beginning, and all of it onto one.
HRESULT read_all(IStream *stream, Bytes &out);
HRESULT write_all(IStream *stream, const void *from, size_t size);

// A function of gdi32's, user32's or kernel32's, for what a program draws with GDI. `types` are mbi_function's, by which a
// 32-bit program's function gets its arguments.
uint64_t call_module(const char *module, const char *name, const char *types, const uint64_t *arguments);
template <class T> uint64_t argument(T v) { if constexpr (std::is_pointer_v<T>) return reinterpret_cast<uint64_t>(v); else return static_cast<uint64_t>(v); }
template <class... A> uint64_t gdi(const char *name, const char *types, A... a) { uint64_t list[] = { argument(a)..., 0 }; return call_module("gdi32.dll", name, types, list); }
template <class... A> uint64_t user(const char *name, const char *types, A... a) { uint64_t list[] = { argument(a)..., 0 }; return call_module("user32.dll", name, types, list); }
template <class... A> uint64_t kernel(const char *name, const char *types, A... a) { uint64_t list[] = { argument(a)..., 0 }; return call_module("kernel32.dll", name, types, list); }
// The bridge's memory for the program, which gets it by a pointer: where a 32-bit program reaches all of it.
template <class T> T *shown(T *at, size_t size) { return host->narrow && at && size ? static_cast<T *>(host->low(at, size)) : at; }
// A picture of 32 bits for each pixel, blue first and the top row first, that GDI and native code both draw in.
struct GdiPicture {
    uint64_t dc = 0, bitmap = 0, before = 0;
    uint8_t *pixels = nullptr;
    int width = 0, height = 0;
    bool make(int w, int h);
    void drop();
    ~GdiPicture() { drop(); }
};
