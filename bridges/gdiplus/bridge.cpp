// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// gdiplus.dll's bridge, see include/mbi.h: its table, starting and stopping, memory, and streams on files.
#include <fcntl.h>
#include <malloc/malloc.h>
#include <set>
#include <sys/stat.h>
#include <unistd.h>
#include "gdiplus.hpp"

std::atomic<int> gdip_started{0};
std::vector<mbi_export> &gdip_exports() { static std::vector<mbi_export> all; return all; }
CGColorSpaceRef srgb() { static CGColorSpaceRef const s = CGColorSpaceCreateWithName(kCGColorSpaceSRGB); return s; }
Status not_done(const char *what) {
    static std::mutex lock;
    static std::set<std::string> told;
    std::lock_guard g(lock);
    if (told.insert(what).second) say(MBI_LOG_WARNING, "%s is not there", what);
    return NotImplemented;
}

struct StartupInput { UINT version; void *debug; BOOL no_thread, no_codecs; INT parameters; };
struct StartupOutput { mbi_addr hook, unhook; };
static Status startup(uint64_t *token, const StartupInput *in, StartupOutput *out) {
    NEED(token && in);
    if (in->version < 1 || in->version > 3) return UnsupportedGdiplusVersion;
    // Without the thread of GDI+'s own the program gets two functions to call in its place.
    NEED(!in->no_thread || out);
    if (in->no_thread) *out = { host->export_for_program("gdiplus.dll", "GdiplusNotificationHook"), host->export_for_program("gdiplus.dll", "GdiplusNotificationUnhook") };
    else if (out) *out = {};
    *token = uint64_t(0x67646970) + uint64_t(gdip_started++);
    return Ok;
}
static void shutdown(uint64_t) { int n = gdip_started; while (n > 0 && !gdip_started.compare_exchange_weak(n, n - 1)) {} }
static Status hook(uint64_t *token) { NEED(token); *token = 1; return Ok; }
static void unhook(uint64_t) {}
static void *allocate(size_t n) { return malloc(n ? n : 1); }
// What GdipAlloc never gave is left alone, where Windows' heap would only say no.
static void release(void *p) { if (p && malloc_size(p)) free(p); }
static const Exported rows[] = { mbi::row("GdiplusStartup", &startup), mbi::row("GdiplusShutdown", &shutdown), mbi::row("GdiplusNotificationHook", &hook), mbi::row("GdiplusNotificationUnhook", &unhook), mbi::row("GdipAlloc", &allocate), mbi::row("GdipFree", &release) };

// A file as a stream.
namespace {
constexpr HRESULT STG_E_INVALIDFUNCTION = hr(0x80030001), STG_E_ACCESSDENIED = hr(0x80030005);
class FileStream final : public Object<IStream> {
    int file;
    bool writes;
public:
    FileStream(int f, bool writes) : file(f), writes(writes) {}
    ~FileStream() override { close(file); }
    HRESULT Read(void *to, ULONG size, ULONG *done) override { if (!to) return E_POINTER; ssize_t n = read(file, to, size); if (done) *done = ULONG(std::max<ssize_t>(0, n)); return n < 0 ? E_FAIL : ULONG(n) < size ? S_FALSE : S_OK; }
    HRESULT Write(const void *from, ULONG size, ULONG *done) override { if (!from) return E_POINTER; if (!writes) return STG_E_ACCESSDENIED; ssize_t n = write(file, from, size); if (done) *done = ULONG(std::max<ssize_t>(0, n)); return n < 0 ? E_FAIL : S_OK; }
    HRESULT Seek(int64_t move, DWORD origin, uint64_t *place) override { if (origin > 2) return STG_E_INVALIDFUNCTION; off_t p = lseek(file, move, origin == 0 ? SEEK_SET : origin == 1 ? SEEK_CUR : SEEK_END); if (p < 0) return STG_E_INVALIDFUNCTION; if (place) *place = uint64_t(p); return S_OK; }
    HRESULT SetSize(uint64_t size) override { return ftruncate(file, off_t(size)) ? E_FAIL : S_OK; }
    HRESULT CopyTo(IStream *to, uint64_t size, uint64_t *got, uint64_t *put) override {
        if (!to) return E_POINTER;
        uint64_t r = 0, w = 0;
        Bytes b(65536);
        HRESULT result = S_OK;
        while (size && result >= 0) {
            ssize_t n = read(file, b.data(), size_t(std::min<uint64_t>(size, b.size())));
            if (n <= 0) break;
            ULONG k = 0;
            result = to->Write(b.data(), ULONG(n), &k);
            r += uint64_t(n); w += k; size -= uint64_t(n);
        }
        if (got) *got = r;
        if (put) *put = w;
        return result;
    }
    HRESULT Commit(DWORD) override { return S_OK; }
    HRESULT Revert() override { return S_OK; }
    HRESULT LockRegion(uint64_t, uint64_t, DWORD) override { return STG_E_INVALIDFUNCTION; }
    HRESULT UnlockRegion(uint64_t, uint64_t, DWORD) override { return STG_E_INVALIDFUNCTION; }
    HRESULT Stat(void *out, DWORD) override {
        // STATSTG: the name, the kind (a stream is 2), the size, three times, the mode, the locks, a class and two more.
        if (!out) return E_POINTER;
        struct { uint64_t name; DWORD type, pad; uint64_t size, times[3]; DWORD mode, locks; GUID id; DWORD state, more; } s{};
        static_assert(sizeof s == 80);
        struct stat f{};
        fstat(file, &f);
        s.type = 2; s.size = uint64_t(f.st_size); s.mode = writes ? 1 : 0;
        memcpy(out, &s, sizeof s);
        return S_OK;
    }
    HRESULT Clone(IStream **out) override { if (out) *out = nullptr; return E_NOTIMPL; }
};
}
GDIP(GdipCreateStreamOnFile, const WCHAR *file, UINT access, IStream **out) {
    NEED(file && out);
    *out = nullptr;
    // GENERIC_READ and GENERIC_WRITE.
    bool reads = access & 0x80000000, writes = access & 0x40000000;
    NEED(reads || writes);
    char path[4096] = "";
    size_t n = host->mac_path(reinterpret_cast<const uint16_t *>(file), path, sizeof path);
    int f = n && n < sizeof path ? open(path, (writes ? O_RDWR | O_CREAT | (reads ? 0 : O_TRUNC) : O_RDONLY) | O_CLOEXEC, 0666) : -1;
    if (f < 0) return writes ? AccessDenied : FileNotFound;
    *out = new FileStream(f, writes);
    return Ok;
}
GDIP(GdipPlayTSClientRecord, void *) { return not_done("GdipPlayTSClientRecord"); }

static mbi_status attach(const mbi_host *h) {
    if (h->abi_version != MBI_ABI_VERSION || h->size < sizeof(mbi_host)) return MBI_FAILED;
    host = h;
    return MBI_OK;
}
extern "C" __attribute__((visibility("default"))) const mbi_bridge *mbi_bridge_entry() {
    static const std::vector<mbi_export> exports = gdip_exports();
    static const mbi_module modules[] = { { "gdiplus.dll", exports.data(), exports.size(), "10.0.19041.1" } };
    static const mbi_interface interfaces[] = { mbi::interface<ISequentialStream>, mbi::interface<IStream> };
    static const mbi_bridge bridge = { MBI_ABI_VERSION, sizeof(mbi_bridge), "gdiplus", "1.0", "AGPL-3.0-only", modules, 1, interfaces, 2, attach, nullptr };
    return &bridge;
}
