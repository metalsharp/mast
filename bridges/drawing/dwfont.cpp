// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// dwrite.dll's font files and faces. A face's numbers come from the tables of its file, whose layout the OpenType
// specification has; its glyphs are Core Text's.
#include "dwfont.hpp"
#include <algorithm>
#include <cmath>
#include <fcntl.h>
#include <ImageIO/ImageIO.h>
#include <mach/mach.h>
#include <mach/mach_vm.h>
#include <set>
#include <sys/mman.h>
#include <sys/stat.h>
#include <unistd.h>

namespace dw {

// Files.

// The pages that these bytes are in. A process that runs a program for x86 has pages of 4 KB, and what follows a program's
// view of a file may not be readable.
static std::pair<uintptr_t, uintptr_t> pages(const void *at, size_t size) {
    uintptr_t last = uintptr_t(getpagesize()) - 1;
    return { uintptr_t(at) & ~last, (uintptr_t(at) + size + last) & ~last };
}
FileData::~FileData() {
    if (!mapped) return;
    auto [from, end] = pages(at, size);
    host->conceal(reinterpret_cast<void *>(from), end - from);
    munmap(reinterpret_cast<void *>(from), end - from);
}
FilePtr FileData::of(const void *start, size_t size) {
    auto d = std::make_shared<FileData>();
    d->size = size;
    // Less than this is quicker to copy.
    if (size >= 0x20000) {
        auto [from, end] = pages(start, size);
        mach_vm_address_t to = 0;
        vm_prot_t now, most;
        if (mach_vm_remap(mach_task_self(), &to, end - from, 0, VM_FLAGS_ANYWHERE, mach_task_self(), from, TRUE, &now, &most, VM_INHERIT_NONE) == KERN_SUCCESS) {
            void *base = reinterpret_cast<void *>(to);
            if (now & VM_PROT_READ && !mprotect(base, end - from, PROT_READ) && host->expose(base, end - from, MBI_READ) == MBI_OK) {
                d->at = reinterpret_cast<const uint8_t *>(to + (uintptr_t(start) - from));
                d->mapped = true;
                return d;
            }
            munmap(base, end - from);
        }
    }
    d->own.assign(static_cast<const uint8_t *>(start), static_cast<const uint8_t *>(start) + size);
    d->at = d->own.data();
    return d;
}
FilePtr FileData::open(const std::string &path) {
    static std::mutex lock;
    static std::map<std::string, std::weak_ptr<FileData>> known;
    int f = ::open(path.c_str(), O_RDONLY | O_CLOEXEC);
    if (f < 0) return nullptr;
    struct stat s;
    if (fstat(f, &s) || !S_ISREG(s.st_mode) || !s.st_size) { close(f); return nullptr; }
    uint64_t time = (uint64_t(s.st_mtimespec.tv_sec) + 11644473600u) * 10000000u + uint64_t(s.st_mtimespec.tv_nsec) / 100;
    std::lock_guard hold(lock);
    if (FilePtr had = known[path].lock(); had && had->time == time && had->size == size_t(s.st_size)) { close(f); return had; }
    auto d = std::make_shared<FileData>();
    d->size = size_t(s.st_size);
    d->time = time;
    void *at = mmap(nullptr, d->size, PROT_READ, MAP_PRIVATE, f, 0);
    if (at != MAP_FAILED && host->expose(at, pages(at, d->size).second - uintptr_t(at), MBI_READ) == MBI_OK) {
        d->at = static_cast<const uint8_t *>(at);
        d->mapped = true;
    } else {
        if (at != MAP_FAILED) munmap(at, d->size);
        d->own.resize(d->size);
        for (size_t n = 0; n < d->size;) {
            ssize_t got = pread(f, d->own.data() + n, d->size - n, off_t(n));
            if (got <= 0) { close(f); return nullptr; }
            n += size_t(got);
        }
        d->at = d->own.data();
    }
    close(f);
    known[path] = d;
    return d;
}

class FileStream final : public Object<IDWriteFontFileStream> {
    FilePtr data;
public:
    explicit FileStream(FilePtr d) : data(std::move(d)) {}
    HRESULT ReadFileFragment(mbi::out<const void *> start, uint64_t offset, uint64_t size, mbi::out<void *> context) override {
        if (!start || !context) return E_INVALIDARG;
        *start = *context = nullptr;
        if (offset > data->size || size > data->size - offset) return E_FAIL;
        *start = shown(data->at + offset, size);
        return S_OK;
    }
    void ReleaseFileFragment(void *) override {}
    HRESULT GetFileSize(uint64_t *size) override { if (!size) return E_INVALIDARG; *size = data->size; return S_OK; }
    HRESULT GetLastWriteTime(uint64_t *time) override { if (!time) return E_INVALIDARG; *time = data->time; return S_OK; }
};

// A local file's key: when it was written, how long the two paths are, the one of Windows with its end, and the Mac's.
struct LocalKey { uint64_t time; uint32_t windows, mac; };
class LocalLoader final : public Object<IDWriteLocalFontFileLoader> {
    static bool parts(const void *key, UINT size, LocalKey &k, const WCHAR *&windows, std::string &mac) {
        if (!key || size < sizeof k) return false;
        memcpy(&k, key, sizeof k);
        if (uint64_t(k.windows + 1) * 2 + k.mac + sizeof k != size) return false;
        windows = reinterpret_cast<const WCHAR *>(static_cast<const uint8_t *>(key) + sizeof k);
        mac.assign(reinterpret_cast<const char *>(windows + k.windows + 1), k.mac);
        return true;
    }
public:
    ULONG AddRef() override { return 2; }
    ULONG Release() override { return 1; }
    static Bytes make(uint64_t time, const std::u16string &windows, const std::string &mac) {
        LocalKey k = { time, uint32_t(windows.size()), uint32_t(mac.size()) };
        Bytes b(sizeof k + 2 * (windows.size() + 1) + mac.size());
        memcpy(b.data(), &k, sizeof k);
        memcpy(b.data() + sizeof k, windows.c_str(), 2 * (windows.size() + 1));
        memcpy(b.data() + sizeof k + 2 * (windows.size() + 1), mac.data(), mac.size());
        return b;
    }
    static HRESULT load(const void *key, UINT size, FilePtr &out) {
        LocalKey k;
        const WCHAR *w;
        std::string mac;
        if (!parts(key, size, k, w, mac)) return E_INVALIDARG;
        out = mac.empty() ? nullptr : FileData::open(mac);
        return out ? S_OK : access(mac.c_str(), F_OK) ? DWRITE_E_FILENOTFOUND : DWRITE_E_FILEACCESS;
    }
    HRESULT CreateStreamFromKey(const void *key, UINT size, IDWriteFontFileStream **out) override {
        if (!out) return E_INVALIDARG;
        *out = nullptr;
        FilePtr d;
        if (HRESULT r = load(key, size, d); r < 0) return r;
        *out = new FileStream(std::move(d));
        return S_OK;
    }
    HRESULT GetFilePathLengthFromKey(const void *key, UINT size, UINT *length) override {
        const WCHAR *w;
        std::string mac;
        LocalKey k;
        if (!length || !parts(key, size, k, w, mac)) return E_INVALIDARG;
        *length = k.windows;
        return S_OK;
    }
    HRESULT GetFilePathFromKey(const void *key, UINT size, WCHAR *path, UINT room) override {
        const WCHAR *w;
        std::string mac;
        LocalKey k;
        if (!path || !parts(key, size, k, w, mac)) return E_INVALIDARG;
        if (room < k.windows + 1) return DWRITE_E_INSUFFICIENT_BUFFER;
        memcpy(path, w, 2 * (k.windows + 1));
        return S_OK;
    }
    HRESULT GetLastWriteTimeFromKey(const void *key, UINT size, uint64_t *time) override {
        const WCHAR *w;
        std::string mac;
        LocalKey k;
        if (!time || !parts(key, size, k, w, mac)) return E_INVALIDARG;
        *time = k.time;
        return S_OK;
    }
};
IDWriteLocalFontFileLoader *local_loader() { static auto *one = new LocalLoader; return one; }

HRESULT FontFile::load(FilePtr &out) {
    std::lock_guard hold(lock);
    if (data) { out = data; return S_OK; }
    if (loader.get() == local_loader()) {
        HRESULT r = LocalLoader::load(key.data(), UINT(key.size()), data);
        out = data;
        return r;
    }
    IDWriteFontFileStream *s = nullptr;
    HRESULT r = loader->CreateStreamFromKey(key.data(), UINT(key.size()), &s);
    Ref<IDWriteFontFileStream> stream(r >= 0 ? s : nullptr);
    if (r < 0) return r;
    if (!stream) return DWRITE_E_FILENOTFOUND;
    uint64_t size = 0;
    if (r = stream->GetFileSize(&size); r < 0) return r;
    if (!size || size > 0x40000000) return DWRITE_E_FILEFORMAT;
    const void *at = nullptr;
    void *context = nullptr;
    if (r = stream->ReadFileFragment({ &at }, 0, size, { &context }); r < 0) return r;
    if (!at) return DWRITE_E_FILEACCESS;
    FilePtr d = FileData::of(at, size);
    stream->ReleaseFileFragment(context);
    if (stream->GetLastWriteTime(&d->time) < 0) d->time = 0;
    out = data = std::move(d);
    return S_OK;
}
HRESULT FontFile::GetReferenceKey(mbi::out<const void *> k, UINT *size) {
    if (!k || !size) return E_INVALIDARG;
    *k = key.data();
    *size = UINT(key.size());
    return S_OK;
}
HRESULT FontFile::GetLoader(IDWriteFontFileLoader **out) {
    if (!out) return E_INVALIDARG;
    *out = Ref(loader).give();
    return S_OK;
}
HRESULT FontFile::Analyze(BOOL *supported, UINT *type, UINT *face_type, UINT *faces) {
    if (!supported || !type || !faces) return E_INVALIDARG;
    *supported = 0;
    *type = 0;
    if (face_type) *face_type = 6;
    *faces = 0;
    FilePtr d;
    if (HRESULT r = load(d); r < 0) return r;
    UINT kind = 6;
    *faces = faces_of(*d, *type, kind);
    if (face_type) *face_type = kind;
    *supported = *faces != 0;
    return S_OK;
}
Ref<FontFile> own_file(IDWriteFontFile *f) {
    if (Ref<FontFile> mine = own<FontFile>(f)) return mine;
    const void *key = nullptr;
    UINT size = 0;
    IDWriteFontFileLoader *l = nullptr;
    if (!f || f->GetReferenceKey({ &key }, &size) < 0 || f->GetLoader(&l) < 0 || !l) return {};
    return new FontFile(l, Bytes(static_cast<const uint8_t *>(key), static_cast<const uint8_t *>(key) + size));
}

static std::u16string fonts_folder() { return u"C:\\Windows\\Fonts\\"; }
Ref<FontFile> file_of_mac(const std::string &path) {
    struct stat s{};
    stat(path.c_str(), &s);
    uint64_t time = (uint64_t(s.st_mtimespec.tv_sec) + 11644473600u) * 10000000u + uint64_t(s.st_mtimespec.tv_nsec) / 100;
    return new FontFile(Ref<IDWriteFontFileLoader>(local_loader()), LocalLoader::make(time, fonts_folder() + widen(path.substr(path.rfind('/') + 1)), path));
}
// The names of Windows' own font files, which programs open in its folder, and which font each is.
static const struct { const char *file, *family; UINT weight, style; } known_files[] = {
    { "arial.ttf", "Arial", 400, 0 }, { "arialbd.ttf", "Arial", 700, 0 }, { "ariali.ttf", "Arial", 400, 2 }, { "arialbi.ttf", "Arial", 700, 2 }, { "ariblk.ttf", "Arial Black", 900, 0 },
    { "cour.ttf", "Courier New", 400, 0 }, { "courbd.ttf", "Courier New", 700, 0 }, { "couri.ttf", "Courier New", 400, 2 }, { "courbi.ttf", "Courier New", 700, 2 },
    { "times.ttf", "Times New Roman", 400, 0 }, { "timesbd.ttf", "Times New Roman", 700, 0 }, { "timesi.ttf", "Times New Roman", 400, 2 }, { "timesbi.ttf", "Times New Roman", 700, 2 },
    { "verdana.ttf", "Verdana", 400, 0 }, { "verdanab.ttf", "Verdana", 700, 0 }, { "verdanai.ttf", "Verdana", 400, 2 }, { "verdanaz.ttf", "Verdana", 700, 2 },
    { "tahoma.ttf", "Tahoma", 400, 0 }, { "tahomabd.ttf", "Tahoma", 700, 0 }, { "georgia.ttf", "Georgia", 400, 0 }, { "georgiab.ttf", "Georgia", 700, 0 }, { "georgiai.ttf", "Georgia", 400, 2 }, { "georgiaz.ttf", "Georgia", 700, 2 },
    { "trebuc.ttf", "Trebuchet MS", 400, 0 }, { "trebucbd.ttf", "Trebuchet MS", 700, 0 }, { "trebucit.ttf", "Trebuchet MS", 400, 2 }, { "trebucbi.ttf", "Trebuchet MS", 700, 2 },
    { "segoeui.ttf", "Segoe UI", 400, 0 }, { "segoeuib.ttf", "Segoe UI", 700, 0 }, { "segoeuii.ttf", "Segoe UI", 400, 2 }, { "segoeuiz.ttf", "Segoe UI", 700, 2 }, { "segoeuil.ttf", "Segoe UI", 300, 0 }, { "seguisb.ttf", "Segoe UI", 600, 0 },
    { "calibri.ttf", "Calibri", 400, 0 }, { "calibrib.ttf", "Calibri", 700, 0 }, { "calibrii.ttf", "Calibri", 400, 2 }, { "calibriz.ttf", "Calibri", 700, 2 }, { "cambria.ttc", "Cambria", 400, 0 },
    { "consola.ttf", "Consolas", 400, 0 }, { "consolab.ttf", "Consolas", 700, 0 }, { "consolai.ttf", "Consolas", 400, 2 }, { "consolaz.ttf", "Consolas", 700, 2 }, { "lucon.ttf", "Lucida Console", 400, 0 },
    { "comic.ttf", "Comic Sans MS", 400, 0 }, { "comicbd.ttf", "Comic Sans MS", 700, 0 }, { "impact.ttf", "Impact", 400, 0 }, { "micross.ttf", "Microsoft Sans Serif", 400, 0 },
    { "symbol.ttf", "Symbol", 400, 0 }, { "webdings.ttf", "Webdings", 400, 0 }, { "wingding.ttf", "Wingdings", 400, 0 }, { "seguisym.ttf", "Segoe UI Symbol", 400, 0 }, { "seguiemj.ttf", "Segoe UI Emoji", 400, 0 },
    { "msgothic.ttc", "MS Gothic", 400, 0 }, { "meiryo.ttc", "Meiryo", 400, 0 }, { "msmincho.ttc", "MS Mincho", 400, 0 }, { "simsun.ttc", "SimSun", 400, 0 }, { "msyh.ttc", "Microsoft YaHei", 400, 0 }, { "malgun.ttf", "Malgun Gothic", 400, 0 }, { "gulim.ttc", "Gulim", 400, 0 },
};
HRESULT file_of_windows(const WCHAR *path, const uint64_t *time, IDWriteFontFile **out) {
    if (!out) return E_INVALIDARG;
    *out = nullptr;
    if (!path || !*path) return E_INVALIDARG;
    char mac[4096] = "";
    size_t n = host->mac_path(reinterpret_cast<const uint16_t *>(path), mac, sizeof mac);
    if (!n || n > sizeof mac) mac[0] = 0;
    std::string found = mac;
    if (found.empty() || access(mac, F_OK)) {
        std::u16string whole = path;
        std::u16string file = whole.substr(whole.find_last_of(u"\\/") == whole.npos ? 0 : whole.find_last_of(u"\\/") + 1);
        std::string folder = narrow(whole.substr(0, whole.size() - file.size()).c_str());
        if (strcasestr(folder.c_str(), "windows\\fonts")) {
            for (auto &k : known_files) if (same_text(file.c_str(), widen(k.file).c_str())) {
                FamilyPtr f = system_family(widen(k.family).c_str());
                EntryPtr e = f ? f->match(k.weight, 5, k.style) : nullptr;
                UINT index;
                Ref<FontFile> standing = e ? e->file(&index) : Ref<FontFile>();
                LocalKey key;
                if (standing) { memcpy(&key, standing->key.data(), sizeof key); found.assign(reinterpret_cast<char *>(standing->key.data()) + standing->key.size() - key.mac, key.mac); }
            }
            for (const char *place : { "/System/Library/Fonts/", "/System/Library/Fonts/Supplemental/", "/Library/Fonts/" })
                if (std::string p = place + narrow(file.c_str()); !access(p.c_str(), F_OK)) found = p;
        }
    }
    struct stat s{};
    uint64_t written = 0;
    if (time) written = *time;
    else if (!stat(found.c_str(), &s)) written = (uint64_t(s.st_mtimespec.tv_sec) + 11644473600u) * 10000000u + uint64_t(s.st_mtimespec.tv_nsec) / 100;
    *out = new FontFile(Ref<IDWriteFontFileLoader>(local_loader()), LocalLoader::make(written, path, found));
    return S_OK;
}

// Fonts in files.

static Table whole(const FileData &f) { return { f.at, f.size }; }
static uint32_t font_start(const Table &t, UINT index) {
    if (t.u32(0) != tag("ttcf")) return index ? ~0u : 0;
    return index < t.u32(8) ? t.u32(12 + 4 * size_t(index)) : ~0u;
}
UINT faces_of(const FileData &file, UINT &type, UINT &face_type) {
    Table t = whole(file);
    type = 0;
    face_type = 6;
    if (t.size < 12) return 0;
    uint32_t first = t.u32(0);
    UINT count = 1;
    size_t at = 0;
    if (first == tag("ttcf")) {
        count = t.u32(8);
        if (!count || count > 0x1000 || 12 + 4 * size_t(count) > t.size) return 0;
        at = t.u32(12);
        first = t.u32(at);
    }
    if (first != 0x10000 && first != tag("true") && first != tag("OTTO")) return 0;
    UINT tables = t.u16(at + 4);
    if (!tables || at + 12 + 16 * size_t(tables) > t.size) return 0;
    bool head = false, map = false;
    for (UINT i = 0; i < tables; i++) {
        size_t r = at + 12 + 16 * size_t(i);
        if (t.u32(r + 8) > t.size) return 0;
        head |= t.u32(r) == tag("head");
        map |= t.u32(r) == tag("cmap");
    }
    if (!head || !map) return 0;
    bool cff = first == tag("OTTO");
    type = t.u32(0) == tag("ttcf") ? 3 : cff ? 1 : 2;
    face_type = cff ? 0 : 1;
    return count;
}
// A file's bytes where they are, which stay as long as someone has them.
static CF<CFDataRef> bytes_of(const FilePtr &file) {
    CFAllocatorContext c = { 0, new FilePtr(file), nullptr, nullptr, nullptr, nullptr, nullptr, [](void *, void *info) { delete static_cast<FilePtr *>(info); }, nullptr };
    CF<CFAllocatorRef> free = CFAllocatorCreate(nullptr, &c);
    return CFDataCreateWithBytesNoCopy(nullptr, file->at, CFIndex(file->size), free);
}
// One font of a file by itself, as a file of its own.
static CF<CFDataRef> single(const FilePtr &file, UINT index) {
    Table t = whole(*file);
    size_t at = font_start(t, index);
    if (at == ~0u) return {};
    if (t.u32(0) != tag("ttcf")) return bytes_of(file);
    UINT tables = t.u16(at + 4);
    size_t head = 12 + 16 * size_t(tables);
    if (at + head > t.size) return {};
    size_t room = head;
    for (UINT i = 0; i < tables; i++) room += (size_t(t.u32(at + 24 + 16 * size_t(i))) + 3) & ~size_t(3);
    if (room > 2 * t.size + head) return {};
    Bytes b;
    b.reserve(room);
    b.insert(b.end(), t.at + at, t.at + at + head);
    for (UINT i = 0; i < tables; i++) {
        size_t r = 12 + 16 * size_t(i);
        uint32_t from = t.u32(at + r + 8), size = t.u32(at + r + 12);
        if (from > t.size || size > t.size - from) return {};
        while (b.size() & 3) b.push_back(0);
        uint32_t to = uint32_t(b.size());
        b.insert(b.end(), t.at + from, t.at + from + size);
        for (int k = 0; k < 4; k++) b[r + 8 + size_t(k)] = uint8_t(to >> (24 - 8 * k));
    }
    return cf_data(std::move(b));
}
FontPtr open_font(const FilePtr &file, UINT index, const std::vector<DWRITE_FONT_AXIS_VALUE> &axes) {
    static std::mutex lock;
    static std::map<std::pair<FileData *, UINT>, std::weak_ptr<FontData>> known;
    if (axes.empty()) {
        std::lock_guard hold(lock);
        if (FontPtr had = known[{ file.get(), index }].lock(); had && had->file == file) return had;
    }
    UINT type, kind;
    if (index >= faces_of(*file, type, kind)) return nullptr;
    // A collection's fonts are read from the collection, whose tables they share. One that Core Text doesn't open that way,
    // or finds another number of fonts in, is taken apart.
    CF<CTFontDescriptorRef> d;
    CF<CFDataRef> data;
    if (UINT count = faces_of(*file, type, kind); count > 1) {
        CF<CFArrayRef> all = CTFontManagerCreateFontDescriptorsFromData(bytes_of(file));
        if (all && CFArrayGetCount(all) == CFIndex(count)) d = CTFontDescriptorRef(CFRetain(CFArrayGetValueAtIndex(all, CFIndex(index))));
    }
    if (!d) {
        data = single(file, index);
        if (!data) return nullptr;
        d = CTFontManagerCreateFontDescriptorFromData(data);
    }
    CF<CTFontRef> f;
    if (d) {
        if (!axes.empty()) {
            CF<CFMutableDictionaryRef> v = CFDictionaryCreateMutable(nullptr, 0, &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
            for (auto &a : axes) {
                uint32_t t = CFSwapInt32(a.axisTag);            // a DWRITE_MAKE_FONT_AXIS_TAG has its first letter lowest
                CF<CFNumberRef> k = CFNumberCreate(nullptr, kCFNumberSInt32Type, &t);
                CFDictionarySetValue(v, k, cf_number(double(a.value)));
            }
            const void *keys[] = { kCTFontVariationAttribute }, *values[] = { v.get() };
            CF<CFDictionaryRef> more = CFDictionaryCreate(nullptr, keys, values, 1, &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
            d = CTFontDescriptorCreateCopyWithAttributes(d, more);
        }
        f = CTFontCreateWithFontDescriptor(d, 100, nullptr);
    }
    if (!f) {
        if (!data && !(data = single(file, index))) return nullptr;
        CF<CGDataProviderRef> p = CGDataProviderCreateWithCFData(data);
        CF<CGFontRef> g = CGFontCreateWithDataProvider(p);
        if (!g) return nullptr;
        f = CTFontCreateWithGraphicsFont(g, 100, nullptr, nullptr);
        if (!f) return nullptr;
    }
    FontPtr made = FontData::make(f, file);
    if (axes.empty()) { std::lock_guard hold(lock); known[{ file.get(), index }] = made; }
    return made;
}

// A font.

FontPtr FontData::make(CTFontRef any, FilePtr file) {
    auto f = std::make_shared<FontData>();
    f->units = std::max(1u, CTFontGetUnitsPerEm(any));
    f->font = CTFontCreateCopyWithAttributes(any, f->units, nullptr, nullptr);
    if (!f->font) return nullptr;
    f->file = std::move(file);
    f->read();
    return f;
}
FontPtr FontData::of(CTFontRef any) {
    static std::mutex lock;
    static std::map<std::string, FontPtr> known;
    CF<CFStringRef> name = CTFontCopyPostScriptName(any);
    std::string key = narrow(text_of(name).c_str());
    if (CF<CFTypeRef> url = CTFontCopyAttribute(any, kCTFontURLAttribute)) key += "|" + narrow(text_of(CFURLGetString(static_cast<CFURLRef>(url.get()))).c_str());
    if (CF<CFDictionaryRef> v = CTFontCopyVariation(any)) { CF<CFStringRef> t = CFCopyDescription(v); std::u16string s = text_of(t); if (size_t at = s.find(u'{'); at != s.npos) key += narrow(s.c_str() + at); }
    std::lock_guard hold(lock);
    FontPtr &f = known[key];
    if (!f) f = make(any, nullptr);
    return f;
}
FontData::~FontData() = default;

Table FontData::table(uint32_t t) {
    std::lock_guard hold(lock);
    if (auto at = tables.find(t); at != tables.end()) return at->second;
    Table made;
    if (CF<CFDataRef> d = CTFontCopyTable(font, t, kCTFontTableOptionNoOptions)) {
        const uint8_t *from = CFDataGetBytePtr(d);
        made.size = size_t(CFDataGetLength(d));
        if (file && made.size && from >= file->at && from + made.size <= file->at + file->size) made.at = from;     // the program can read the file
        else {
            FilePtr copy = FileData::of(from, made.size);
            static const uint8_t none = 0;
            made.at = made.size ? copy->at : &none;
            kept.push_back(std::move(copy));
        }
    }
    return tables[t] = made;
}
static UINT weight_of_trait(double w) {
    static const struct { double trait; UINT weight; } known[] = { { -0.8, 100 }, { -0.6, 200 }, { -0.4, 300 }, { 0, 400 }, { 0.23, 500 }, { 0.3, 600 }, { 0.4, 700 }, { 0.56, 800 }, { 0.62, 900 } };
    UINT best = 400;
    double far = 9;
    for (auto &k : known) if (double d = fabs(k.trait - w); d < far) { far = d; best = k.weight; }
    return best;
}
void FontData::read() {
    glyphs = uint16_t(std::min<CFIndex>(CTFontGetGlyphCount(font), 0xFFFF));
    Table head = table(tag("head")), hhea = table(tag("hhea")), os2 = table(tag("OS/2")), post = table(tag("post")), map = table(tag("cmap"));
    CF<CFArrayRef> all = CTFontCopyAvailableTables(font, kCTFontTableOptionNoOptions);
    std::set<uint32_t> there;
    for (CFIndex i = 0; all && i < CFArrayGetCount(all); i++) there.insert(uint32_t(uintptr_t(CFArrayGetValueAtIndex(all, i))));
    cff = there.count(tag("CFF ")) || there.count(tag("CFF2"));
    layers = there.count(tag("COLR")) && there.count(tag("CPAL"));
    pictures = there.count(tag("sbix")) || there.count(tag("CBDT"));
    varies = there.count(tag("fvar"));
    CTFontSymbolicTraits traits = CTFontGetSymbolicTraits(font);
    DWRITE_FONT_METRICS1 &m = metrics;
    m.designUnitsPerEm = uint16_t(units);
    int up = hhea ? hhea.s16(4) : int(lround(CTFontGetAscent(font))), down = hhea ? -hhea.s16(6) : int(lround(CTFontGetDescent(font))), gap = hhea ? hhea.s16(8) : int(lround(CTFontGetLeading(font)));
    if (os2.size >= 78) {
        UINT selection = os2.u16(62);
        m.hasTypographicMetrics = (selection >> 7) & 1;
        int wide = os2.u16(74) + os2.u16(76);
        if (m.hasTypographicMetrics && (os2.s16(68) || os2.s16(70))) { up = os2.s16(68); down = -os2.s16(70); gap = os2.s16(72); }
        else if (wide) { gap = std::max(0, up + down + gap - wide); up = os2.u16(74); down = os2.u16(76); }
        weight = os2.u16(4);
        if (weight && weight < 10) weight *= 100;
        weight = std::clamp(weight ? weight : 400, 1u, 999u);
        stretch = std::clamp<UINT>(os2.u16(6), 1, 9);
        style = selection & 1 ? 2 : selection & 0x200 ? 1 : 0;
        memcpy(panose, os2.at + 32, 10);
        m.subscriptSizeX = os2.s16(10); m.subscriptSizeY = os2.s16(12);
        m.subscriptPositionX = os2.s16(14); m.subscriptPositionY = int16_t(-os2.s16(16));
        m.superscriptSizeX = os2.s16(18); m.superscriptSizeY = os2.s16(20);
        m.superscriptPositionX = os2.s16(22); m.superscriptPositionY = os2.s16(24);
        m.strikethroughThickness = os2.u16(26);
        m.strikethroughPosition = os2.s16(28);
        if (os2.u16(0) >= 2 && os2.size >= 90) { m.xHeight = os2.u16(86); m.capHeight = os2.u16(88); }
    } else {
        weight = traits & kCTFontBoldTrait ? 700 : 400;
        style = traits & kCTFontItalicTrait ? 2 : 0;
    }
    if (varies || os2.size < 78) if (CF<CFDictionaryRef> t = CTFontCopyTraits(font)) {
        weight = weight_of_trait(number_of(CFDictionaryGetValue(t, kCTFontWeightTrait)));
        if (traits & kCTFontCondensedTrait) stretch = 3;
        if (traits & kCTFontExpandedTrait) stretch = 7;
    }
    m.ascent = uint16_t(std::max(0, up));
    m.descent = uint16_t(std::max(0, down));
    m.lineGap = int16_t(gap);
    auto height = [&](UINT c) { CGPathRef p = outline(glyph_of(c)); return p && !CGPathIsEmpty(p) ? uint16_t(std::max(0.0, round(CGRectGetMaxY(CGPathGetPathBoundingBox(p))))) : uint16_t(0); };
    if (!m.capHeight) m.capHeight = height('H');
    if (!m.xHeight) m.xHeight = height('x');
    if (!m.capHeight) m.capHeight = uint16_t(units * 7 / 10);
    if (!m.xHeight) m.xHeight = uint16_t(units / 2);
    if (post.size >= 16) { m.underlinePosition = post.s16(8); m.underlineThickness = post.u16(10); fixed = post.u32(12) != 0; }
    if (traits & kCTFontMonoSpaceTrait) fixed = true;
    if (!m.underlineThickness) m.underlineThickness = uint16_t(units / 20);
    if (!m.underlinePosition) m.underlinePosition = int16_t(-int(units) / 10);
    if (!m.strikethroughThickness) m.strikethroughThickness = m.underlineThickness;
    if (!m.strikethroughPosition) m.strikethroughPosition = int16_t(m.xHeight / 2);
    if (head.size >= 54) { m.glyphBoxLeft = head.s16(36); m.glyphBoxBottom = head.s16(38); m.glyphBoxRight = head.s16(40); m.glyphBoxTop = head.s16(42); }
    bool symbols = false, text = false;
    for (UINT i = 0; i < map.u16(2); i++) if (map.u16(4 + 8 * size_t(i)) == 3) (map.u16(6 + 8 * size_t(i)) == 0 ? symbols : text) = true;
    symbol = symbols && !text;
}

CGPathRef FontData::outline(uint16_t g) {
    std::lock_guard hold(lock);
    if (auto at = outlines.find(g); at != outlines.end()) return at->second;
    if (outlines.size() > 4096 && outlines.size() < 4100) outlines.reserve(65536);
    CF<CGPathRef> p = g < glyphs ? CTFontCreatePathForGlyph(font, g, nullptr) : nullptr;
    if (!p) p = CGPathCreateMutable();
    return outlines[g] = p;
}
CF<CTFontRef> FontData::sized(double em) {
    std::lock_guard hold(lock);
    if (auto at = sizes.find(em); at != sizes.end()) return at->second;
    if (sizes.size() > 64) sizes.clear();
    return sizes[em] = CTFontCreateCopyWithAttributes(font, em, nullptr, nullptr);
}
double FontData::advance(uint16_t g) {
    {
        std::lock_guard hold(lock);
        if (auto at = advances.find(g); at != advances.end()) return double(at->second);
    }
    CGSize s = {};
    if (g < glyphs) CTFontGetAdvancesForGlyphs(font, kCTFontOrientationHorizontal, &g, &s, 1);
    std::lock_guard hold(lock);
    advances[g] = float(s.width);
    return s.width;
}
double FontData::advance_down(uint16_t g) { return g < glyphs ? CTFontGetAdvancesForGlyphs(font, kCTFontOrientationVertical, &g, nullptr, 1) : 0; }
void FontData::glyphs_of(const UINT *codes, size_t count, uint16_t *out) {
    std::vector<UniChar> u(count);
    for (size_t i = 0; i < count; i++) u[i] = codes[i] < 0x10000 ? UniChar(codes[i]) : UniChar(0);
    CTFontGetGlyphsForCharacters(font, u.data(), out, CFIndex(count));
    for (size_t i = 0; i < count; i++) {
        if (codes[i] >= 0x10000 && codes[i] < 0x110000) {
            UniChar pair[2] = { UniChar(0xD800 + ((codes[i] - 0x10000) >> 10)), UniChar(0xDC00 + (codes[i] & 0x3FF)) };
            CGGlyph g[2] = {};
            out[i] = CTFontGetGlyphsForCharacters(font, pair, g, 2) ? g[0] : 0;
        } else if (codes[i] >= 0x110000) out[i] = 0;
        // The characters of a font of symbols are in the private area, where Windows also finds them by one byte.
        else if (!out[i] && symbol && codes[i] < 0x100) { UniChar c = UniChar(0xF000 + codes[i]); CTFontGetGlyphsForCharacters(font, &c, &out[i], 1); }
        if (out[i] == 0xFFFF || out[i] >= glyphs) out[i] = 0;
    }
}
const std::vector<DWRITE_UNICODE_RANGE> &FontData::ranges() {
    std::lock_guard hold(lock);
    if (std::exchange(ranged, true)) return covered;
    CF<CFCharacterSetRef> set = CTFontCopyCharacterSet(font);
    CF<CFDataRef> bits = set ? CFCharacterSetCreateBitmapRepresentation(nullptr, set) : nullptr;
    if (!bits) return covered;
    const uint8_t *at = CFDataGetBytePtr(bits);
    size_t size = size_t(CFDataGetLength(bits));
    auto plane = [&](const uint8_t *b, UINT base) {
        for (UINT i = 0; i < 0x10000; i++) {
            if (!(i & 7) && !b[i >> 3]) { i += 7; continue; }
            if (!(b[i >> 3] >> (i & 7) & 1)) continue;
            if (!covered.empty() && covered.back().last + 1 == base + i) covered.back().last++;
            else covered.push_back({ base + i, base + i });
        }
    };
    if (size >= 8192) plane(at, 0);
    for (size_t p = 8192; p + 8193 <= size; p += 8193) plane(at + p + 1, UINT(at[p]) << 16);
    return covered;
}
bool FontData::has(UINT code) { return glyph_of(code) != 0; }

static std::u16string locale_of(uint32_t language) {
    static std::mutex lock;
    static std::map<uint32_t, std::u16string> known;
    std::lock_guard hold(lock);
    if (auto at = known.find(language); at != known.end()) return at->second;
    CF<CFLocaleIdentifier> id = CFLocaleCreateLocaleIdentifierFromWindowsLocaleCode(nullptr, language);
    std::u16string t = text_of(id);
    for (auto &c : t) c = c == '_' ? WCHAR('-') : c >= 'A' && c <= 'Z' ? WCHAR(c + 32) : c;
    return known[language] = t;
}
Locales FontData::names(int id) {
    Locales out, mac;
    Table t = table(tag("name"));
    size_t texts = t.u16(4);
    for (UINT i = 0; i < t.u16(2); i++) {
        size_t r = 6 + 12 * size_t(i);
        if (t.u16(r + 6) != id) continue;
        UINT platform = t.u16(r), encoding = t.u16(r + 2), language = t.u16(r + 4);
        size_t size = t.u16(r + 8), at = texts + t.u16(r + 10);
        if (at + size > t.size || !size) continue;
        if (platform == 3 || platform == 0) {
            std::u16string s;
            for (size_t k = 0; k + 2 <= size; k += 2) if (WCHAR c = t.u16(at + k)) s += c;
            std::u16string l = platform == 3 && language < 0x8000 ? locale_of(language) : u"en-us";
            if (l.empty() || s.empty()) continue;
            if (std::none_of(out.begin(), out.end(), [&](auto &o) { return o.first == l; })) out.emplace_back(l, s);
        } else if (platform == 1 && (language == 0 || mac.empty())) {
            CF<CFStringRef> s = CFStringCreateWithBytes(nullptr, t.at + at, CFIndex(size), CFStringEncoding(encoding), false);
            if (s) mac = { { u"en-us", text_of(s) } };
        }
    }
    if (out.empty()) out = mac;
    std::stable_sort(out.begin(), out.end(), [](auto &a, auto &b) { return (a.first == u"en-us") > (b.first == u"en-us"); });
    return out;
}
std::u16string FontData::postscript() { CF<CFStringRef> t = CTFontCopyPostScriptName(font); return text_of(t); }

std::vector<DWRITE_FONT_AXIS_RANGE> axes_of(FontData &f) {
    std::vector<DWRITE_FONT_AXIS_RANGE> out;
    Table t = f.table(tag("fvar"));
    size_t at = t.u16(4), step = t.u16(10);
    for (UINT i = 0; i < t.u16(8); i++, at += step) if (at + 20 <= t.size) out.push_back({ CFSwapInt32(t.u32(at)), float(int32_t(t.u32(at + 4))) / 65536, float(int32_t(t.u32(at + 12))) / 65536 });
    return out;
}

// Tables with lists of glyphs.

static int covered_at(const Table &t, size_t at, uint16_t g) {
    UINT n = t.u16(at + 2);
    if (t.u16(at) == 1) {
        for (size_t low = 0, high = n; low < high;) {
            size_t mid = (low + high) / 2;
            uint16_t v = t.u16(at + 4 + 2 * mid);
            if (v == g) return int(mid);
            if (v < g) low = mid + 1; else high = mid;
        }
    } else if (t.u16(at) == 2) for (size_t i = 0; i < n; i++) {
        size_t r = at + 4 + 6 * i;
        if (g >= t.u16(r) && g <= t.u16(r + 2)) return t.u16(r + 4) + g - t.u16(r);
    }
    return -1;
}
uint16_t substitute(FontData &font, uint32_t feature, uint16_t g) {
    Table t = font.table(tag("GSUB"));
    if (!t) return g;
    size_t features = t.u16(6), lookups = t.u16(8);
    for (UINT i = 0; i < t.u16(features); i++) {
        size_t r = features + 2 + 6 * size_t(i);
        if (t.u32(r) != feature) continue;
        size_t f = features + t.u16(r + 4);
        for (UINT k = 0; k < t.u16(f + 2); k++) {
            size_t l = lookups + t.u16(lookups + 2 + 2 * size_t(t.u16(f + 4 + 2 * size_t(k))));
            for (UINT s = 0; s < t.u16(l + 4); s++) {
                size_t at = l + t.u16(l + 6 + 2 * size_t(s));
                UINT type = t.u16(l);
                if (type == 7) { type = t.u16(at + 2); at += t.u32(at + 4); }
                if (type != 1) continue;
                int place = covered_at(t, at + t.u16(at + 2), g);
                if (place < 0) continue;
                return t.u16(at) == 1 ? uint16_t(g + t.u16(at + 4)) : t.u16(at + 6 + 2 * size_t(place));
            }
        }
    }
    return g;
}
std::vector<uint32_t> features_of(FontData &font) {
    std::vector<uint32_t> out;
    for (uint32_t which : { tag("GSUB"), tag("GPOS") }) {
        Table t = font.table(which);
        size_t features = t.u16(6);
        for (UINT i = 0; t && i < t.u16(features); i++) {
            uint32_t f = CFSwapInt32(t.u32(features + 2 + 6 * size_t(i)));
            if (std::find(out.begin(), out.end(), f) == out.end()) out.push_back(f);
        }
    }
    return out;
}
// The pairs of the kern table's first horizontal list, of Microsoft's form of it or of Apple's.
static bool kerning(FontData &font, size_t &pairs, UINT &count) {
    Table t = font.table(tag("kern"));
    if (!t) return false;
    bool apple = t.u32(0) == 0x10000;
    size_t at = apple ? 8 : 4;
    UINT lists = apple ? t.u32(4) : t.u16(2);
    for (UINT i = 0; i < lists && at + 14 < t.size; i++) {
        UINT size = apple ? t.u32(at) : t.u16(at + 2), covers = t.u16(at + 4), head = apple ? 8 : 6;
        bool usable = apple ? !(covers & 0xE000) && !(covers & 0xFF) : (covers & 1) && !(covers & 6) && !(covers >> 8);
        if (usable && t.u16(at + head)) { count = t.u16(at + head); pairs = at + head + 8; return pairs + 6 * size_t(count) <= t.size + 5; }
        if (!size) break;
        at += size;
    }
    return false;
}

std::vector<Layer> layers_of(FontData &font, uint16_t g) {
    std::vector<Layer> out;
    if (!font.layers) return out;
    Table t = font.table(tag("COLR"));
    size_t base = t.u32(4), list = t.u32(8);
    for (size_t low = 0, high = t.u16(2); low < high;) {
        size_t mid = (low + high) / 2, r = base + 6 * mid;
        if (t.u16(r) == g) {
            for (UINT k = 0; k < t.u16(r + 4); k++) { size_t l = list + 4 * (size_t(t.u16(r + 2)) + k); out.push_back({ t.u16(l), t.u16(l + 2) }); }
            break;
        }
        if (t.u16(r) < g) low = mid + 1; else high = mid;
    }
    return out;
}
bool palette_color(FontData &font, UINT palette, UINT index, DWRITE_COLOR &c) {
    Table t = font.table(tag("CPAL"));
    if (!t || palette >= t.u16(4) || index >= t.u16(2)) return false;
    size_t at = t.u32(8) + 4 * (size_t(t.u16(12 + 2 * size_t(palette))) + index);
    if (at + 4 > t.size) return false;
    c = { float(t.at[at + 2]) / 255, float(t.at[at + 1]) / 255, float(t.at[at]) / 255, float(t.at[at + 3]) / 255 };
    return true;
}

// Paths.

void give_path(CGPathRef path, const CGAffineTransform &by, ID2D1SimplifiedGeometrySink *sink) {
    struct State { ID2D1SimplifiedGeometrySink *sink; CGAffineTransform by; bool open; CGPoint now; std::vector<D2D_POINT> lines; std::vector<D2D_BEZIER> curves; } s = { sink, by, false, {}, {}, {} };
    auto flush = [](State &s) {
        if (!s.lines.empty()) s.sink->AddLines(s.lines.data(), UINT(s.lines.size()));
        if (!s.curves.empty()) s.sink->AddBeziers(s.curves.data(), UINT(s.curves.size()));
        s.lines.clear();
        s.curves.clear();
    };
    static auto done = flush;
    CGPathApply(path, &s, [](void *info, const CGPathElement *e) {
        State &s = *static_cast<State *>(info);
        auto to = [&](CGPoint p) { CGPoint q = CGPointApplyAffineTransform(p, s.by); return D2D_POINT{ float(q.x), float(q.y) }; };
        CGPoint from = s.now;
        switch (e->type) {
        case kCGPathElementMoveToPoint:
            if (s.open) { done(s); s.sink->EndFigure(1); }
            s.open = true;
            s.now = e->points[0];
            s.sink->BeginFigure(to(s.now), 0);
            break;
        case kCGPathElementAddLineToPoint:
            if (!s.curves.empty()) done(s);
            s.now = e->points[0];
            s.lines.push_back(to(s.now));
            break;
        case kCGPathElementAddQuadCurveToPoint: {
            if (!s.lines.empty()) done(s);
            CGPoint c = e->points[0], end = e->points[1];
            s.now = end;
            s.curves.push_back({ to({ from.x + (c.x - from.x) * 2 / 3, from.y + (c.y - from.y) * 2 / 3 }), to({ end.x + (c.x - end.x) * 2 / 3, end.y + (c.y - end.y) * 2 / 3 }), to(end) });
            break;
        }
        case kCGPathElementAddCurveToPoint:
            if (!s.lines.empty()) done(s);
            s.now = e->points[2];
            s.curves.push_back({ to(e->points[0]), to(e->points[1]), to(e->points[2]) });
            break;
        case kCGPathElementCloseSubpath:
            if (s.open) { done(s); s.sink->EndFigure(1); }
            s.open = false;
            break;
        }
    });
    flush(s);
    if (s.open) sink->EndFigure(1);
}

// A face.

CGPathRef FontFace::outline(uint16_t g) {
    if (!simulations) return font->outline(g);
    std::lock_guard hold(lock);
    CF<CGPathRef> &made = changed[g];
    if (made) return made;
    CGPathRef plain = font->outline(g);
    CF<CGMutablePathRef> p = CGPathCreateMutable();
    CGAffineTransform t = simulations & OBLIQUE && !font->style ? CGAffineTransformMake(1, 0, slant, 1, 0, 0) : CGAffineTransformIdentity;
    CGPathAddPath(p, &t, plain);
    if (simulations & BOLD && !CGPathIsEmpty(plain)) {
        double line = font->units / 25.0;
        CF<CGPathRef> round = CGPathCreateCopyByStrokingPath(p, nullptr, line, kCGLineCapButt, kCGLineJoinMiter, 4);
        CF<CGPathRef> both = CGPathCreateCopyByUnioningPath(p, round, false);
        CGAffineTransform aside = CGAffineTransformMakeTranslation(line / 2, 0);
        made = CGPathCreateCopyByTransformingPath(both, &aside);
        return made;
    }
    made = CGPathCreateCopy(p);
    return made;
}
double FontFace::advance(uint16_t g, bool sideways) {
    double a = sideways ? font->advance_down(g) : font->advance(g);
    if (simulations & BOLD && a > 0 && !font->fixed) a += font->units / 50;
    return a;
}
void FontFace::measure(const uint16_t *g, UINT count, DWRITE_GLYPH_METRICS *out, bool) {
    std::vector<CGGlyph> safe(count);
    std::vector<CGRect> box(count);
    std::vector<CGSize> down(count), origin(count);
    for (UINT i = 0; i < count; i++) safe[i] = g[i] < font->glyphs ? g[i] : CGGlyph(0);
    CTFontGetBoundingRectsForGlyphs(font->font, kCTFontOrientationHorizontal, safe.data(), box.data(), count);
    CTFontGetAdvancesForGlyphs(font->font, kCTFontOrientationVertical, safe.data(), down.data(), count);
    CTFontGetVerticalTranslationsForGlyphs(font->font, safe.data(), origin.data(), count);
    for (UINT i = 0; i < count; i++) {
        DWRITE_GLYPH_METRICS m{};
        CGRect b = box[i];
        if (simulations && !CGRectIsEmpty(b)) b = CGPathGetPathBoundingBox(outline(safe[i]));
        double wide = advance(safe[i], false), high = down[i].width > 0 ? down[i].width : down[i].height > 0 ? down[i].height : double(font->metrics.ascent + font->metrics.descent);
        bool none = CGRectIsEmpty(b) || CGRectIsNull(b);
        double left = none ? 0 : CGRectGetMinX(b), right = none ? 0 : CGRectGetMaxX(b), top = none ? 0 : CGRectGetMaxY(b), bottom = none ? 0 : CGRectGetMinY(b);
        m.advanceWidth = UINT(lround(std::max(0.0, wide)));
        m.advanceHeight = UINT(lround(high));
        m.leftSideBearing = int32_t(lround(left));
        m.rightSideBearing = int32_t(m.advanceWidth) - int32_t(lround(right));
        m.verticalOriginY = int32_t(lround(-origin[i].height));
        m.topSideBearing = m.verticalOriginY - int32_t(lround(top));
        m.bottomSideBearing = int32_t(m.advanceHeight) - m.verticalOriginY + int32_t(lround(bottom));
        out[i] = m;
    }
}
void each_glyph(const DWRITE_GLYPH_RUN &run, FontFace &face, const std::function<void(uint16_t, const CGAffineTransform &)> &work) {
    double s = double(run.fontEmSize) / face.font->units, pen = 0;
    bool left = run.bidiLevel & 1;
    for (UINT i = 0; i < run.glyphCount; i++) {
        uint16_t g = run.glyphIndices[i];
        double advance = run.glyphAdvances ? double(run.glyphAdvances[i]) : face.advance(g, run.isSideways) * s;
        double along = run.glyphOffsets ? double(run.glyphOffsets[i].advanceOffset) : 0, up = run.glyphOffsets ? double(run.glyphOffsets[i].ascenderOffset) : 0;
        if (left) pen -= advance;
        double x = left ? pen - along : pen + along, y = -up;
        if (run.isSideways) {
            CGSize o = {};
            CGGlyph one = g;
            if (g < face.font->glyphs) CTFontGetVerticalTranslationsForGlyphs(face.font->font, &one, &o, 1);
            work(g, CGAffineTransformMake(0, -s, -s, 0, x - o.height * s, y - o.width * s));
        } else work(g, CGAffineTransformMake(s, 0, 0, -s, x, y));
        if (!left) pen += advance;
    }
}

HRESULT FontFace::GetFiles(UINT *count, mbi::out<IDWriteFontFile *, mbi::at(1)> files) {
    if (!count) return E_INVALIDARG;
    if (!files) { *count = 1; return S_OK; }
    if (*count < 1) return DWRITE_E_INSUFFICIENT_BUFFER;
    UINT index;
    Ref<FontFile> f = entry->file(&index);
    if (!f) return DWRITE_E_FILENOTFOUND;
    *count = 1;
    *files = f.give();
    // The rest of the program's array isn't used.
    return S_OK;
}
HRESULT FontFace::GetDesignGlyphMetrics(const uint16_t *g, UINT count, DWRITE_GLYPH_METRICS *out, BOOL sideways) {
    if (count && (!g || !out)) return E_INVALIDARG;
    for (UINT i = 0; i < count; i++) if (g[i] >= font->glyphs) return E_INVALIDARG;
    measure(g, count, out, sideways);
    return S_OK;
}
HRESULT FontFace::GetGlyphIndices(const UINT *codes, UINT count, uint16_t *g) {
    if (!count) return S_OK;
    if (!codes || !g) return E_INVALIDARG;
    font->glyphs_of(codes, count, g);
    return S_OK;
}
HRESULT FontFace::TryGetFontTable(UINT t, mbi::out<const void *> data, UINT *size, mbi::out<void *> context, BOOL *exists) {
    if (!data || !size || !context || !exists) return E_INVALIDARG;
    Table found = font->table(CFSwapInt32(t));
    *data = shown(found.at, found.size);
    *size = UINT(found.size);
    *context = nullptr;
    *exists = found.at != nullptr;
    return S_OK;
}
HRESULT FontFace::GetGlyphRunOutline(float em, const uint16_t *g, const float *advances, const DWRITE_GLYPH_OFFSET *offsets, UINT count, BOOL sideways, BOOL right_to_left, ID2D1SimplifiedGeometrySink *sink) {
    if (!sink || (count && !g)) return E_INVALIDARG;
    sink->SetFillMode(1);
    DWRITE_GLYPH_RUN run = { this, em, count, g, advances, offsets, sideways, UINT(right_to_left ? 1 : 0) };
    each_glyph(run, *this, [&](uint16_t glyph, const CGAffineTransform &to) { give_path(outline(glyph), to, sink); });
    return S_OK;
}
UINT rendering_mode(double pixels, UINT measuring, IDWriteRenderingParams *params) {
    if (UINT asked = params ? params->GetRenderingMode() : 0) return asked;
    if (pixels > 100) return 6;                             // DWRITE_RENDERING_MODE_OUTLINE
    if (measuring == 1) return 2;
    if (measuring == 2) return 3;
    return pixels > 16 ? 5 : 4;
}
HRESULT FontFace::GetRecommendedRenderingMode(float em, float pixels, UINT measuring, IDWriteRenderingParams *params, UINT *mode) {
    if (!mode) return E_INVALIDARG;
    *mode = 0;
    if (measuring > 2 || !(em > 0) || !(pixels > 0)) return E_INVALIDARG;
    *mode = rendering_mode(double(em * pixels), measuring, params);
    return S_OK;
}
static double size_of(double em, double x, double y, const DWRITE_MATRIX *m) { return em * (m ? std::max(hypot(double(m->m11), double(m->m12)) * x, hypot(double(m->m21), double(m->m22)) * y) : std::max(x, y)) / 96; }
HRESULT FontFace::GetRecommendedRenderingMode_1(float em, float x, float y, const DWRITE_MATRIX *m, BOOL, UINT outline, UINT measuring, UINT *mode) {
    if (!mode || measuring > 2) return E_INVALIDARG;
    double p = size_of(double(em), double(x), double(y), m);
    *mode = outline == 0 && p > 24 ? 6 : rendering_mode(p, measuring, nullptr);
    return S_OK;
}
HRESULT FontFace::GetRecommendedRenderingMode_2(float em, float x, float y, const DWRITE_MATRIX *m, BOOL, UINT outline, UINT measuring, IDWriteRenderingParams *params, UINT *mode, UINT *fit) {
    if (!mode || !fit || measuring > 2) return E_INVALIDARG;
    double p = size_of(double(em), double(x), double(y), m);
    UINT asked = params ? params->GetRenderingMode() : 0;
    *mode = !asked && outline == 0 && p > 24 ? 6 : rendering_mode(p, measuring, params);
    *fit = *mode == 1 ? 2 : 1;
    return S_OK;
}
HRESULT FontFace::GetRecommendedRenderingMode_3(float em, float x, float y, const DWRITE_MATRIX *m, BOOL sideways, UINT outline, UINT measuring, IDWriteRenderingParams *params, UINT *mode, UINT *fit) {
    return GetRecommendedRenderingMode_2(em, x, y, m, sideways, outline, measuring, params, mode, fit);
}

// GDI has whole pixels for everything.
static double units_of_pixel(FontData &f, float em, float pixels, const DWRITE_MATRIX *m) {
    double size = double(em) * double(pixels) * (m && m->m22 != 0 ? fabs(double(m->m22)) : 1);
    return size > 0 ? f.units / size : 1;
}
template <class T> static void whole_pixels(T &v, double unit) { v = T(lround(round(v / unit) * unit)); }
HRESULT FontFace::GetGdiCompatibleMetrics_1(float em, float pixels, const DWRITE_MATRIX *m, DWRITE_FONT_METRICS1 *out) {
    if (!out || !(em > 0) || !(pixels > 0)) return E_INVALIDARG;
    *out = font->metrics;
    double u = units_of_pixel(*font, em, pixels, m);
    whole_pixels(out->ascent, u); whole_pixels(out->descent, u); whole_pixels(out->lineGap, u); whole_pixels(out->capHeight, u); whole_pixels(out->xHeight, u);
    whole_pixels(out->underlinePosition, u); whole_pixels(out->strikethroughPosition, u);
    out->underlineThickness = uint16_t(lround(std::max(1.0, round(out->underlineThickness / u)) * u));
    out->strikethroughThickness = uint16_t(lround(std::max(1.0, round(out->strikethroughThickness / u)) * u));
    return S_OK;
}
HRESULT FontFace::GetGdiCompatibleMetrics(float em, float pixels, const DWRITE_MATRIX *m, DWRITE_FONT_METRICS *out) {
    if (!out) return E_INVALIDARG;
    DWRITE_FONT_METRICS1 all;
    HRESULT r = GetGdiCompatibleMetrics_1(em, pixels, m, &all);
    if (r >= 0) *out = all;
    return r;
}
HRESULT FontFace::GetGdiCompatibleGlyphMetrics(float em, float pixels, const DWRITE_MATRIX *m, BOOL, const uint16_t *g, UINT count, DWRITE_GLYPH_METRICS *out, BOOL sideways) {
    if (!(em > 0) || !(pixels > 0)) return E_INVALIDARG;
    if (HRESULT r = GetDesignGlyphMetrics(g, count, out, sideways); r < 0) return r;
    double u = units_of_pixel(*font, em, pixels, m);
    for (UINT i = 0; i < count; i++) {
        int32_t right = int32_t(out[i].advanceWidth) - out[i].rightSideBearing;
        whole_pixels(out[i].advanceWidth, u);
        out[i].rightSideBearing = int32_t(out[i].advanceWidth) - right;
    }
    return S_OK;
}
HRESULT FontFace::GetDesignGlyphAdvances(UINT count, const uint16_t *g, int32_t *advances, BOOL sideways) {
    if (count && (!g || !advances)) return E_INVALIDARG;
    for (UINT i = 0; i < count; i++) advances[i] = int32_t(lround(advance(g[i], sideways)));
    return S_OK;
}
HRESULT FontFace::GetGdiCompatibleGlyphAdvances(float em, float pixels, const DWRITE_MATRIX *m, BOOL, BOOL sideways, UINT count, const uint16_t *g, int32_t *advances) {
    if (!(em > 0) || !(pixels > 0)) return E_INVALIDARG;
    if (HRESULT r = GetDesignGlyphAdvances(count, g, advances, sideways); r < 0) return r;
    double u = units_of_pixel(*font, em, pixels, m);
    for (UINT i = 0; i < count; i++) whole_pixels(advances[i], u);
    return S_OK;
}
void FontFace::GetCaretMetrics(DWRITE_CARET_METRICS *out) {
    if (!out) return;
    Table h = font->table(tag("hhea"));
    *out = { h.size >= 24 ? h.s16(18) : int16_t(1), h.size >= 24 ? h.s16(20) : int16_t(0), h.size >= 24 ? h.s16(22) : int16_t(0) };
    if (!out->slopeRise) out->slopeRise = 1;
    if (simulations & OBLIQUE && !font->style) *out = { int16_t(font->units), int16_t(font->units * slant), 0 };
}
HRESULT FontFace::GetUnicodeRanges(UINT room, DWRITE_UNICODE_RANGE *ranges, UINT *actual) {
    if (!actual || (room && !ranges)) return E_INVALIDARG;
    auto &all = font->ranges();
    *actual = UINT(all.size());
    std::copy_n(all.begin(), std::min<size_t>(room, all.size()), ranges);
    return room < all.size() ? DWRITE_E_INSUFFICIENT_BUFFER : S_OK;
}
BOOL FontFace::HasKerningPairs() { size_t p; UINT n; return kerning(*font, p, n); }
HRESULT FontFace::GetKerningPairAdjustments(UINT count, const uint16_t *g, int32_t *out) {
    if (count && (!g || !out)) return E_INVALIDARG;
    std::fill_n(out, count, 0);
    size_t pairs;
    UINT n;
    if (!kerning(*font, pairs, n)) return S_OK;
    Table t = font->table(tag("kern"));
    for (UINT i = 0; i + 1 < count; i++) {
        uint32_t want = uint32_t(g[i]) << 16 | g[i + 1];
        for (size_t low = 0, high = n; low < high;) {
            size_t mid = (low + high) / 2;
            uint32_t v = t.u32(pairs + 6 * mid);
            if (v == want) { out[i] = t.s16(pairs + 6 * mid + 4); break; }
            if (v < want) low = mid + 1; else high = mid;
        }
    }
    return S_OK;
}
HRESULT FontFace::GetVerticalGlyphVariants(UINT count, const uint16_t *from, uint16_t *to) {
    if (count && (!from || !to)) return E_INVALIDARG;
    for (UINT i = 0; i < count; i++) to[i] = substitute(*font, tag("vert"), from[i]);
    return S_OK;
}
BOOL FontFace::HasVerticalGlyphVariants() {
    auto all = features_of(*font);
    return std::find(all.begin(), all.end(), CFSwapInt32(tag("vert"))) != all.end();
}

UINT FontFace::GetColorPaletteCount() { return font->layers ? font->table(tag("CPAL")).u16(4) : 0; }
UINT FontFace::GetPaletteEntryCount() { return font->layers ? font->table(tag("CPAL")).u16(2) : 0; }
HRESULT FontFace::GetPaletteEntries(UINT palette, UINT first, UINT count, DWRITE_COLOR *out) {
    if (!font->layers) return DWRITE_E_NOCOLOR;
    if (count && !out) return E_INVALIDARG;
    if (palette >= GetColorPaletteCount()) return DWRITE_E_NOCOLOR;
    if (uint64_t(first) + count > GetPaletteEntryCount()) return E_INVALIDARG;
    for (UINT i = 0; i < count; i++) palette_color(*font, palette, first + i, out[i]);
    return S_OK;
}

// Pictures of glyphs, of the sbix table: for each of some sizes, a list of where each glyph's picture is.
static bool picture_at(FontData &f, uint16_t g, UINT pixels, size_t &at, size_t &size, UINT &per_em) {
    Table t = f.table(tag("sbix"));
    if (!t) return false;
    size_t best = 0;
    per_em = 0;
    for (UINT i = 0; i < t.u32(4); i++) {
        size_t s = t.u32(8 + 4 * size_t(i));
        UINT p = t.u16(s);
        if (t.u32(s + 4 + 4 * size_t(g)) == t.u32(s + 8 + 4 * size_t(g))) continue;
        if (!best || (p >= pixels ? per_em < pixels || p < per_em : p > per_em && per_em < pixels)) { best = s; per_em = p; }
    }
    if (!best) return false;
    for (int hops = 0; hops < 4; hops++) {
        at = best + t.u32(best + 4 + 4 * size_t(g));
        size = t.u32(best + 8 + 4 * size_t(g)) - t.u32(best + 4 + 4 * size_t(g));
        if (at + size > t.size || size < 8) return false;
        if (t.u32(at + 4) != tag("dupe")) return true;
        g = t.u16(at + 8);
    }
    return false;
}
static UINT picture_format(uint32_t kind) { return kind == tag("jpg ") ? 0x20 : kind == tag("tiff") ? 0x40 : 0x10; }
HRESULT FontFace::GetGlyphImageFormats_1(uint16_t g, UINT first, UINT last, UINT *formats) {
    if (!formats || first > last) return E_INVALIDARG;
    *formats = 0;
    if (g >= font->glyphs) return E_INVALIDARG;
    size_t at, size;
    UINT per_em;
    if (picture_at(*font, g, last, at, size, per_em)) *formats |= picture_format(font->table(tag("sbix")).u32(at + 4));
    else if (font->pictures && CGPathIsEmpty(font->outline(g)) && !font->table(tag("sbix"))) *formats |= 0x10;
    if (!layers_of(*font, g).empty()) *formats |= 4;
    if (!CGPathIsEmpty(font->outline(g))) *formats |= font->cff ? 2 : 1;
    return S_OK;
}
UINT FontFace::GetGlyphImageFormats() { return (font->cff ? 2u : 1u) | (font->layers ? 4u : 0u) | (font->pictures ? 0x10u : 0u); }
HRESULT FontFace::GetGlyphImageData(uint16_t g, UINT pixels, UINT format, mbi::out<DWRITE_GLYPH_IMAGE_DATA> out, mbi::out<HANDLE> context) {
    if (!out || !context) return E_INVALIDARG;
    *out = {};
    *context = 0;
    if (g >= font->glyphs || !(format == 0x10 || format == 0x20 || format == 0x40 || format == 0x80)) return E_INVALIDARG;
    if (!font->pictures) return DWRITE_E_NOCOLOR;
    size_t at = 0, size = 0;
    UINT per_em = pixels ? pixels : 64;
    Table t = font->table(tag("sbix"));
    bool there = picture_at(*font, g, per_em, at, size, per_em);
    uint32_t kind = there ? t.u32(at + 4) : 0;
    auto *kept = new Bytes;
    double s = double(per_em) / font->units;
    CGRect box;
    CGGlyph one = g;
    if (there && format != 0x80 && (kind == tag("png ") || kind == tag("jpg ") || kind == tag("tiff")) && picture_format(kind) == format) {
        kept->assign(t.at + at + 8, t.at + at + size);
        CF<CFDataRef> d = CFDataCreate(nullptr, kept->data(), CFIndex(kept->size()));
        CF<CGImageSourceRef> source = CGImageSourceCreateWithData(d, nullptr);
        CF<CGImageRef> image = source ? CGImageSourceCreateImageAtIndex(source, 0, nullptr) : nullptr;
        box = CGRectMake(t.s16(at), t.s16(at + 2), image ? double(CGImageGetWidth(image)) : per_em, image ? double(CGImageGetHeight(image)) : per_em);
    } else {
        // Any other kind of picture is drawn, and given in a form that programs can read.
        CTFontGetBoundingRectsForGlyphs(font->font, kCTFontOrientationHorizontal, &one, &box, 1);
        box = CGRectIntegral(CGRectMake(box.origin.x * s, box.origin.y * s, box.size.width * s, box.size.height * s));
        if (CGRectIsEmpty(box)) { delete kept; return DWRITE_E_NOCOLOR; }
        size_t w = size_t(box.size.width), h = size_t(box.size.height);
        CF<CGColorSpaceRef> space = CGColorSpaceCreateWithName(kCGColorSpaceSRGB);
        Bytes raw(w * h * 4);
        CF<CGContextRef> c = CGBitmapContextCreate(raw.data(), w, h, 8, w * 4, space, uint32_t(kCGImageAlphaPremultipliedFirst) | uint32_t(kCGBitmapByteOrder32Little));
        CGPoint place = { -box.origin.x, -box.origin.y };
        CTFontDrawGlyphs(font->sized(per_em), &one, &place, 1, c);
        if (format == 0x80) *kept = std::move(raw);
        else {
            CF<CGImageRef> image = CGBitmapContextCreateImage(c);
            CF<CFMutableDataRef> d = CFDataCreateMutable(nullptr, 0);
            CF<CFStringRef> type = cf_text(format == 0x20 ? "public.jpeg" : format == 0x40 ? "public.tiff" : "public.png");
            CF<CGImageDestinationRef> to = CGImageDestinationCreateWithData(d, type, 1, nullptr);
            if (to) { CGImageDestinationAddImage(to, image, nullptr); CGImageDestinationFinalize(to); }
            kept->assign(CFDataGetBytePtr(d), CFDataGetBytePtr(d) + CFDataGetLength(d));
        }
    }
    out->imageData = shown(kept->data(), kept->size());
    out->imageDataSize = UINT(kept->size());
    out->uniqueDataId = UINT(per_em) << 16 | g;
    out->pixelsPerEm = per_em;
    out->width = UINT(box.size.width);
    out->height = UINT(box.size.height);
    int32_t base = int32_t(lround(box.origin.y + box.size.height)), wide = int32_t(lround(advance(g, false) * s));
    out->left[0] = int32_t(lround(-box.origin.x)); out->left[1] = base;
    out->right[0] = out->left[0] + wide; out->right[1] = base;
    out->top[0] = out->left[0] + wide / 2; out->top[1] = 0;
    out->bottom[0] = out->top[0]; out->bottom[1] = int32_t(per_em);
    *context = reinterpret_cast<uint64_t>(kept);
    return S_OK;
}

HRESULT FontFace::GetFontFaceReference(IDWriteFontFaceReference **out) {
    if (!out) return E_INVALIDARG;
    void *p = nullptr;
    HRESULT r = new_reference(entry, mbi::iid<IDWriteFontFaceReference>, { &p });
    *out = static_cast<IDWriteFontFaceReference *>(p);
    return r;
}
HRESULT FontFace::GetFamilyNames(IDWriteLocalizedStrings **out) { if (!out) return E_INVALIDARG; *out = new Strings(entry->family_names()); return S_OK; }
HRESULT FontFace::GetFaceNames(IDWriteLocalizedStrings **out) { if (!out) return E_INVALIDARG; *out = new Strings(entry->face_names()); return S_OK; }
HRESULT FontFace::GetInformationalStrings(UINT id, IDWriteLocalizedStrings **out, BOOL *exists) {
    if (!out || !exists) return E_INVALIDARG;
    *out = nullptr;
    *exists = 0;
    if (id > 21) return E_INVALIDARG;
    Locales l = entry->informational(id);
    if (l.empty()) return S_OK;
    *out = new Strings(std::move(l));
    *exists = 1;
    return S_OK;
}
// A font that doesn't vary says of itself what its axes would.
static std::vector<DWRITE_FONT_AXIS_VALUE> axis_values(FontFace &f) {
    std::vector<DWRITE_FONT_AXIS_VALUE> out;
    if (f.font->varies) {
        CF<CFDictionaryRef> now = CTFontCopyVariation(f.font->font);
        Table t = f.font->table(tag("fvar"));
        size_t at = t.u16(4), step = t.u16(10);
        for (auto &a : axes_of(*f.font)) {
            uint32_t k = CFSwapInt32(a.axisTag);
            CF<CFNumberRef> key = CFNumberCreate(nullptr, kCFNumberSInt32Type, &k);
            CFTypeRef v = now ? CFDictionaryGetValue(now, key) : nullptr;
            out.push_back({ a.axisTag, float(number_of(v, int32_t(t.u32(at + 8)) / 65536.0)) });
            at += step;
        }
        return out;
    }
    static const float widths[] = { 100, 50, 62.5f, 75, 87.5f, 100, 112.5f, 125, 150, 200 };
    out.push_back({ CFSwapInt32(tag("wght")), float(f.entry->weight()) });
    out.push_back({ CFSwapInt32(tag("wdth")), widths[f.entry->stretch() % 10] });
    out.push_back({ CFSwapInt32(tag("slnt")), f.entry->style() ? -20.f : 0.f });
    out.push_back({ CFSwapInt32(tag("ital")), f.entry->style() == 2 ? 1.f : 0.f });
    return out;
}
UINT FontFace::GetFontAxisValueCount() { return UINT(axis_values(*this).size()); }
HRESULT FontFace::GetFontAxisValues(DWRITE_FONT_AXIS_VALUE *values, UINT count) {
    auto all = axis_values(*this);
    if (count && !values) return E_INVALIDARG;
    if (count < all.size()) return DWRITE_E_INSUFFICIENT_BUFFER;
    std::copy(all.begin(), all.end(), values);
    return S_OK;
}
HRESULT FontFace::GetFontResource(IDWriteFontResource **out) {
    if (!out) return E_INVALIDARG;
    *out = nullptr;
    UINT index = 0;
    Ref<FontFile> f = entry->file(&index);
    return f ? new_resource(f, index, out) : DWRITE_E_FILENOTFOUND;
}
BOOL FontFace::Equals(IDWriteFontFace *o) {
    Ref<FontFace> f = own<FontFace>(o);
    return f && entry->same(*f->entry);
}

} // namespace dw
