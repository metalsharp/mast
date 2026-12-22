// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
#include "drawing.hpp"
#include <dispatch/dispatch.h>
#include <map>
#include <mutex>
#include <unistd.h>

CF<CFStringRef> cf_text(const WCHAR *t, size_t n) { return CFStringCreateWithCharacters(nullptr, reinterpret_cast<const UniChar *>(t), static_cast<CFIndex>(n)); }
CF<CFStringRef> cf_text(const char *t) { return CFStringCreateWithCString(nullptr, t, kCFStringEncodingUTF8); }
std::u16string text_of(CFStringRef t) {
    std::u16string out;
    if (!t) return out;
    out.resize(static_cast<size_t>(CFStringGetLength(t)));
    CFStringGetCharacters(t, CFRangeMake(0, CFStringGetLength(t)), reinterpret_cast<UniChar *>(out.data()));
    return out;
}
CF<CFNumberRef> cf_number(double n) { return CFNumberCreate(nullptr, kCFNumberDoubleType, &n); }
double number_of(CFTypeRef n, double otherwise) {
    if (!n) return otherwise;
    if (CFGetTypeID(n) == CFBooleanGetTypeID()) return CFBooleanGetValue(static_cast<CFBooleanRef>(n)) ? 1 : 0;
    if (CFGetTypeID(n) == CFStringGetTypeID()) return CFStringGetDoubleValue(static_cast<CFStringRef>(n));
    double v = otherwise;
    if (CFGetTypeID(n) == CFNumberGetTypeID()) CFNumberGetValue(static_cast<CFNumberRef>(n), kCFNumberDoubleType, &v);
    return v;
}

std::string guid_text(const GUID &g) {
    char t[40];
    snprintf(t, sizeof t, "%08X-%04X-%04X-%02X%02X-%02X%02X%02X%02X%02X%02X", g.a, g.b, g.c, g.d[0], g.d[1], g.d[2], g.d[3], g.d[4], g.d[5], g.d[6], g.d[7]);
    return t;
}
void missing(const char *what) { say(MBI_LOG_WARNING, "%s isn't there", what); }
void no_interface(const char *object, const GUID &iid) {
    static std::mutex lock;
    static std::map<std::string, bool> said;
    std::string what = std::string(object) + " has no interface " + guid_text(iid);
    std::lock_guard hold(lock);
    if (!std::exchange(said[what], true)) say(MBI_LOG_INFO, "%s", what.c_str());
}

HRESULT give_text(const std::u16string &t, UINT room, WCHAR *to, UINT *actual) {
    if (!to && !actual) return E_INVALIDARG;
    if (actual) *actual = static_cast<UINT>(t.size() + 1);
    if (!to) return S_OK;
    if (room < t.size() + 1) return hr(0x88982F8C);        // WINCODEC_ERR_INSUFFICIENTBUFFER
    memcpy(to, t.c_str(), 2 * (t.size() + 1));
    return S_OK;
}

void in_parts(size_t count, size_t least, const std::function<void(size_t, size_t)> &work) {
    static const size_t processors = static_cast<size_t>(sysconf(_SC_NPROCESSORS_ONLN));
    size_t parts = std::min(processors, count / std::max<size_t>(least, 1));
    if (parts < 2) { if (count) work(0, count); return; }
    dispatch_apply(parts, DISPATCH_APPLY_AUTO, ^(size_t i) { work(count * i / parts, count * (i + 1) / parts); });
}

CF<CFDataRef> cf_data(Bytes &&bytes) {
    auto *kept = new Bytes(std::move(bytes));
    CFAllocatorContext c = { 0, kept, nullptr, nullptr, nullptr, nullptr, nullptr, [](void *, void *info) { delete static_cast<Bytes *>(info); }, nullptr };
    CF<CFAllocatorRef> free = CFAllocatorCreate(nullptr, &c);
    return CFDataCreateWithBytesNoCopy(nullptr, kept->data(), static_cast<CFIndex>(kept->size()), free);
}

HRESULT read_all(IStream *stream, Bytes &out) {
    out.clear();
    if (HRESULT r = stream->Seek(0, 0, nullptr); r < 0) return r;
    for (size_t step = 0x10000;; step = std::min<size_t>(2 * step, 0x1000000)) {
        size_t had = out.size();
        out.resize(had + step);
        ULONG got = 0;
        HRESULT r = stream->Read(out.data() + had, static_cast<ULONG>(step), &got);
        out.resize(had + std::min<size_t>(got, step));
        if (r < 0) return r;
        if (!got) return S_OK;
    }
}
HRESULT write_all(IStream *stream, const void *from, size_t size) {
    auto *at = static_cast<const uint8_t *>(from);
    while (size) {
        ULONG written = 0;
        HRESULT r = stream->Write(at, static_cast<ULONG>(std::min<size_t>(size, 0x1000000)), &written);
        if (r < 0) return r;
        if (!written) return hr(0x88982F71);                // WINCODEC_ERR_STREAMWRITE
        at += written;
        size -= std::min<size_t>(written, size);
    }
    return S_OK;
}

uint64_t call_module(const char *module, const char *name, const uint64_t *arguments, size_t count) {
    static constexpr const char *all = "LLLLLLLLLLLLLLLLL";
    // Each count has a text of its own, which the host keeps by its address.
    static constexpr const char *types[] = { "L", "LL", "LLL", "LLLL", "LLLLL", "LLLLLL", "LLLLLLL", "LLLLLLLL", "LLLLLLLLL", "LLLLLLLLLL", "LLLLLLLLLLL", "LLLLLLLLLLLL", "LLLLLLLLLLLLL", "LLLLLLLLLLLLLL", "LLLLLLLLLLLLLLL", "LLLLLLLLLLLLLLLL", all };
    static std::mutex lock;
    static std::map<std::string, mbi_addr> known;
    mbi_addr f;
    {
        std::lock_guard hold(lock);
        auto at = known.find(name);
        f = at == known.end() ? 0 : at->second;
    }
    if (!f) {
        f = program_function(module, name);
        std::lock_guard hold(lock);
        known[name] = f;
    }
    if (!f || count > 16) return 0;
    return host->call_program(f, types[count], arguments);
}

bool GdiPicture::make(int w, int h) {
    if (dc && w == width && h == height) return true;
    drop();
    if (w <= 0 || h <= 0) return false;
    struct { uint32_t size; int32_t width, height; uint16_t planes, bits; uint32_t compression, image, x, y, used, important, colors[4]; } info = { 40, w, -h, 1, 32, 0, 0, 0, 0, 0, 0, {} };
    dc = gdi("CreateCompatibleDC", 0);
    void *at = nullptr;
    bitmap = dc ? gdi("CreateDIBSection", dc, reinterpret_cast<uint64_t>(&info), 0, reinterpret_cast<uint64_t>(&at), 0, 0) : 0;
    if (!bitmap || !at) { drop(); return false; }
    before = gdi("SelectObject", dc, bitmap);
    pixels = static_cast<uint8_t *>(at);
    width = w;
    height = h;
    return true;
}
void GdiPicture::drop() {
    if (before) gdi("SelectObject", dc, before);
    if (bitmap) gdi("DeleteObject", bitmap);
    if (dc) gdi("DeleteDC", dc);
    dc = bitmap = before = 0;
    pixels = nullptr;
    width = height = 0;
}
