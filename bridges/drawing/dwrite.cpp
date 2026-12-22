// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// dwrite.dll: DWriteCreateFactory and the factory.
#include "dwraster.hpp"
#include "dwtext.hpp"
#include <algorithm>
#include <cmath>

namespace dw {

// Fonts in the program's memory.
class MemoryLoader final : public Object<IDWriteInMemoryFontFileLoader> {
    struct Kept { FilePtr data; Ref<IUnknown> owner; };
    std::mutex lock;
    std::vector<Kept> files;
    class Stream final : public Object<IDWriteFontFileStream> {
        FilePtr data;
        Ref<IUnknown> owner;
    public:
        explicit Stream(const Kept &k) : data(k.data), owner(k.owner) {}
        HRESULT ReadFileFragment(mbi::out<const void *> start, uint64_t offset, uint64_t size, mbi::out<void *> context) override {
            if (!start || !context) return E_INVALIDARG;
            *start = *context = nullptr;
            if (offset > data->size || size > data->size - offset) return E_FAIL;
            *start = shown(data->at + offset, size);
            return S_OK;
        }
        void ReleaseFileFragment(void *) override {}
        HRESULT GetFileSize(uint64_t *size) override { if (!size) return E_INVALIDARG; *size = data->size; return S_OK; }
        HRESULT GetLastWriteTime(uint64_t *time) override { if (!time) return E_INVALIDARG; *time = 0; return S_OK; }
    };
public:
    HRESULT CreateStreamFromKey(const void *key, UINT size, IDWriteFontFileStream **out) override {
        if (!out) return E_INVALIDARG;
        *out = nullptr;
        UINT i;
        if (!key || size != sizeof i) return E_INVALIDARG;
        memcpy(&i, key, sizeof i);
        std::lock_guard hold(lock);
        if (i >= files.size()) return E_INVALIDARG;
        *out = new Stream(files[i]);
        return S_OK;
    }
    HRESULT CreateInMemoryFontFileReference(IDWriteFactory *factory, const void *data, UINT size, IUnknown *owner, IDWriteFontFile **out) override {
        if (!out) return E_INVALIDARG;
        *out = nullptr;
        if (!factory || !data || !size) return E_INVALIDARG;
        auto d = std::make_shared<FileData>();
        if (owner) d->at = static_cast<const uint8_t *>(data);
        else { d->own.assign(static_cast<const uint8_t *>(data), static_cast<const uint8_t *>(data) + size); d->at = d->own.data(); }
        d->size = size;
        UINT i;
        { std::lock_guard hold(lock); i = UINT(files.size()); files.push_back({ d, Ref<IUnknown>::share(owner) }); }
        return factory->CreateCustomFontFileReference(&i, sizeof i, this, out);
    }
    UINT GetFileCount() override { std::lock_guard hold(lock); return UINT(files.size()); }
};

// Every font is here already.
class DownloadQueue final : public Object<IDWriteFontDownloadQueue> {
    UINT token = 0;
public:
    HRESULT AddListener(IDWriteFontDownloadListener *l, UINT *t) override { if (!l || !t) return E_INVALIDARG; *t = ++token; return S_OK; }
    HRESULT RemoveListener(UINT) override { return S_OK; }
    BOOL IsEmpty() override { return 1; }
    HRESULT BeginDownload(IUnknown *) override { return S_FALSE; }
    HRESULT CancelDownload() override { return S_OK; }
    uint64_t GetGenerationCount() override { return 0; }
};

static CGAffineTransform matrix_of(const DWRITE_MATRIX *m) { return m ? CGAffineTransformMake(double(m->m11), double(m->m12), double(m->m21), double(m->m22), double(m->dx), double(m->dy)) : CGAffineTransformIdentity; }

class DWriteFactory final : public Object<IDWriteFactory7> {
    static inline std::mutex shared_lock;
    static inline DWriteFactory *shared = nullptr;
    std::mutex lock;
    std::vector<Ref<IDWriteFontFileLoader>> file_loaders;
    std::vector<Ref<IDWriteFontCollectionLoader>> collection_loaders;
    template <class T> static bool has(std::vector<Ref<T>> &list, T *o) { return std::any_of(list.begin(), list.end(), [&](auto &r) { return r.get() == o; }); }
    template <class T> HRESULT enter(std::vector<Ref<T>> &list, T *o) {
        if (!o) return E_INVALIDARG;
        std::lock_guard hold(lock);
        if (has(list, o)) return DWRITE_E_ALREADYREGISTERED;
        list.push_back(Ref<T>::share(o));
        return S_OK;
    }
    template <class T> HRESULT leave(std::vector<Ref<T>> &list, T *o) {
        if (!o) return E_INVALIDARG;
        Ref<T> gone;                                    // is let go of without the lock
        std::lock_guard hold(lock);
        for (auto i = list.begin(); i != list.end(); ++i) if (i->get() == o) { gone = *i; list.erase(i); return S_OK; }
        return E_INVALIDARG;
    }
    template <class T> static HRESULT as(HRESULT (*make)(std::vector<EntryPtr>, const GUID &, mbi::any), std::vector<EntryPtr> l, T **out) {
        if (!out) return E_INVALIDARG;
        void *p = nullptr;
        HRESULT r = make(std::move(l), mbi::iid<T>, { &p });
        *out = static_cast<T *>(p);
        return r;
    }
    template <class T> static HRESULT collection(FamiliesPtr f, T **out) {
        if (!out) return E_INVALIDARG;
        void *p = nullptr;
        HRESULT r = new_collection(std::move(f), mbi::iid<T>, { &p });
        *out = static_cast<T *>(p);
        return r;
    }
public:
    static HRESULT make(UINT type, const GUID &iid, mbi::any out) {
        if (type) return answer(new DWriteFactory, iid, out);
        DWriteFactory *f;
        {
            std::lock_guard hold(shared_lock);
            if (shared) shared->AddRef();
            else shared = new DWriteFactory;
            f = shared;
        }
        return answer(f, iid, out);
    }
    ULONG Release() override {
        std::unique_lock hold(shared_lock);
        ULONG left = references.fetch_sub(1) - 1;
        if (left) return left;
        if (shared == this) shared = nullptr;
        hold.unlock();
        delete this;
        return 0;
    }
    void *other(const GUID &g) override { no_interface("IDWriteFactory", g); return nullptr; }

    HRESULT GetSystemFontCollection(IDWriteFontCollection **out, BOOL) override { return collection(Families::system(), out); }
    HRESULT CreateCustomFontCollection(IDWriteFontCollectionLoader *loader, const void *key, UINT size, IDWriteFontCollection **out) override {
        if (!out) return E_INVALIDARG;
        *out = nullptr;
        { std::lock_guard hold(lock); if (!loader || !has(collection_loaders, loader)) return E_INVALIDARG; }
        IDWriteFontFileEnumerator *e = nullptr;
        if (HRESULT r = loader->CreateEnumeratorFromKey(this, key, size, &e); r < 0) return r;
        if (!e) return E_FAIL;
        Ref<IDWriteFontFileEnumerator> files(e);
        std::vector<EntryPtr> list;
        for (;;) {
            BOOL more = 0;
            if (HRESULT r = files->MoveNext(&more); r < 0) return r;
            if (!more) break;
            IDWriteFontFile *f = nullptr;
            if (HRESULT r = files->GetCurrentFontFile(&f); r < 0) return r;
            Ref<IDWriteFontFile> hold(f);
            Ref<FontFile> mine = own_file(f);
            // A file that isn't a font is left out; the others make the collection.
            if (HRESULT r = mine ? entries_of_file(mine, list) : E_INVALIDARG; r < 0) say(MBI_LOG_INFO, "dwrite: a file of a font collection can't be used: %08X", UINT(r));
        }
        return collection(Families::of(list), out);
    }
    HRESULT RegisterFontCollectionLoader(IDWriteFontCollectionLoader *l) override { return enter(collection_loaders, l); }
    HRESULT UnregisterFontCollectionLoader(IDWriteFontCollectionLoader *l) override { return leave(collection_loaders, l); }
    HRESULT CreateFontFileReference(const WCHAR *path, const uint64_t *time, IDWriteFontFile **out) override { return file_of_windows(path, time, out); }
    HRESULT CreateCustomFontFileReference(const void *key, UINT size, IDWriteFontFileLoader *loader, IDWriteFontFile **out) override {
        if (!out) return E_INVALIDARG;
        *out = nullptr;
        if (!loader || (size && !key)) return E_INVALIDARG;
        if (loader != local_loader()) { std::lock_guard hold(lock); if (!has(file_loaders, loader)) return E_INVALIDARG; }
        *out = new FontFile(Ref<IDWriteFontFileLoader>::share(loader), Bytes(static_cast<const uint8_t *>(key), static_cast<const uint8_t *>(key) + size));
        return S_OK;
    }
    HRESULT CreateFontFace(UINT type, UINT count, mbi::in<IDWriteFontFile *, mbi::times(2)> files, UINT index, UINT simulations, IDWriteFontFace **out) override {
        if (!out) return E_INVALIDARG;
        *out = nullptr;
        if (!files || !count || !files.to[0] || simulations > 3 || type > 7) return E_INVALIDARG;
        Ref<FontFile> f = own_file(files.to[0]);
        FilePtr d;
        if (!f) return E_INVALIDARG;
        if (HRESULT r = f->load(d); r < 0) return r;
        UINT t, kind, there = faces_of(*d, t, kind);
        if (!there) return DWRITE_E_FILEFORMAT;
        if (index >= there) return E_INVALIDARG;
        FontPtr font = open_font(d, index);
        if (!font) return DWRITE_E_FILEFORMAT;
        *out = new FontFace(std::make_shared<Entry>(font, f, index, simulations));
        return S_OK;
    }
    HRESULT CreateRenderingParams(IDWriteRenderingParams **out) override { if (!out) return E_INVALIDARG; *out = new_params({}); return S_OK; }
    HRESULT CreateMonitorRenderingParams(HANDLE, IDWriteRenderingParams **out) override { return CreateRenderingParams(out); }
    template <class T> static HRESULT params(const Params &p, UINT modes, T **out) {
        if (!out) return E_INVALIDARG;
        *out = nullptr;
        if (!(p.gamma > 0) || p.gamma > 256 || !(p.contrast >= 0) || !(p.gray_contrast >= 0) || !(p.level >= 0) || p.level > 1 || p.geometry > 2 || p.mode > modes || p.fit > 2) return E_INVALIDARG;
        *out = new_params(p);
        return S_OK;
    }
    HRESULT CreateCustomRenderingParams(float gamma, float contrast, float level, UINT geometry, UINT mode, IDWriteRenderingParams **out) override { return params({ gamma, contrast, contrast, level, geometry, mode, 0 }, 6, out); }
    HRESULT RegisterFontFileLoader(IDWriteFontFileLoader *l) override { return enter(file_loaders, l); }
    HRESULT UnregisterFontFileLoader(IDWriteFontFileLoader *l) override { return leave(file_loaders, l); }
    HRESULT CreateTextFormat(const WCHAR *family, IDWriteFontCollection *c, UINT weight, UINT style, UINT stretch, float size, const WCHAR *locale, IDWriteTextFormat **out) override {
        if (!out) return E_INVALIDARG;
        *out = nullptr;
        if (!family || !locale || weight > 999 || style > 2 || stretch > 9 || !(size > 0) || !std::isfinite(size)) return E_INVALIDARG;
        FormatData d;
        d.family = family;
        d.collection = c ? Ref<IDWriteFontCollection>::share(c) : Ref<IDWriteFontCollection>(system_collection().give());
        d.weight = weight;
        d.style = style;
        d.stretch = stretch;
        d.size = size;
        d.locale = locale;
        for (auto &k : d.locale) if (k >= 'A' && k <= 'Z') k = WCHAR(k + 32);
        *out = new_format(std::move(d));
        return S_OK;
    }
    HRESULT CreateTypography(IDWriteTypography **out) override { if (!out) return E_INVALIDARG; *out = new Typography; return S_OK; }
    HRESULT GetGdiInterop(IDWriteGdiInterop **out) override { if (!out) return E_INVALIDARG; *out = new_interop(this); return S_OK; }
    HRESULT CreateTextLayout(const WCHAR *text, UINT length, IDWriteTextFormat *format, float width, float height, IDWriteTextLayout **out) override {
        if (!out) return E_INVALIDARG;
        return new_layout(text, length, format, width, height, {}, out);
    }
    HRESULT CreateGdiCompatibleTextLayout(const WCHAR *text, UINT length, IDWriteTextFormat *format, float width, float height, float pixels, const DWRITE_MATRIX *m, BOOL natural, IDWriteTextLayout **out) override {
        if (!out) return E_INVALIDARG;
        *out = nullptr;
        if (!(pixels > 0)) return E_INVALIDARG;
        GdiLike g;
        g.on = true;
        g.natural = natural;
        g.pixel = 1 / (double(pixels) * (m && m->m11 != 0 ? fabs(double(m->m11)) : 1));
        return new_layout(text, length, format, width, height, g, out);
    }
    HRESULT CreateEllipsisTrimmingSign(IDWriteTextFormat *format, IDWriteInlineObject **out) override { if (!out) return E_INVALIDARG; return new_ellipsis(format, out); }
    HRESULT CreateTextAnalyzer(IDWriteTextAnalyzer **out) override { if (!out) return E_INVALIDARG; *out = new_analyzer(); return S_OK; }
    HRESULT CreateNumberSubstitution(UINT method, const WCHAR *locale, BOOL ignore, IDWriteNumberSubstitution **out) override {
        if (!out) return E_INVALIDARG;
        *out = nullptr;
        if (method > 4 || (method != 2 && !locale)) return E_INVALIDARG;
        *out = new NumberSubstitution(digits_of(method, locale, ignore));
        return S_OK;
    }
    HRESULT CreateGlyphRunAnalysis(const DWRITE_GLYPH_RUN *run, float pixels, const DWRITE_MATRIX *m, UINT mode, UINT measuring, float x, float y, IDWriteGlyphRunAnalysis **out) override {
        if (out) *out = nullptr;
        if (!(pixels > 0)) return E_INVALIDARG;
        CGAffineTransform to = CGAffineTransformConcat(CGAffineTransformConcat(CGAffineTransformMakeTranslation(double(x), double(y)), CGAffineTransformMakeScale(double(pixels), double(pixels))), matrix_of(m));
        return new_analysis(run, to, mode, measuring, 0, out);
    }

    HRESULT GetEudcFontCollection(IDWriteFontCollection **out, BOOL) override { return collection(std::make_shared<Families>(), out); }
    HRESULT CreateCustomRenderingParams_1(float gamma, float contrast, float gray, float level, UINT geometry, UINT mode, IDWriteRenderingParams1 **out) override { return params({ gamma, contrast, gray, level, geometry, mode, 0 }, 6, out); }

    HRESULT GetSystemFontFallback(IDWriteFontFallback **out) override { if (!out) return E_INVALIDARG; *out = system_fallback(); return S_OK; }
    HRESULT CreateFontFallbackBuilder(IDWriteFontFallbackBuilder **out) override { if (!out) return E_INVALIDARG; *out = new_fallback_builder(); return S_OK; }
    HRESULT TranslateColorGlyphRun(float x, float y, const DWRITE_GLYPH_RUN *run, const DWRITE_GLYPH_RUN_DESCRIPTION *about, UINT measuring, const DWRITE_MATRIX *, UINT palette, IDWriteColorGlyphRunEnumerator **out) override {
        if (!out) return E_INVALIDARG;
        IDWriteColorGlyphRunEnumerator1 *e = nullptr;
        HRESULT r = new_color_runs(x, y, run, about, 7, measuring, palette, &e);
        *out = e;
        return r;
    }
    HRESULT CreateCustomRenderingParams_2(float gamma, float contrast, float gray, float level, UINT geometry, UINT mode, UINT fit, IDWriteRenderingParams2 **out) override { return params({ gamma, contrast, gray, level, geometry, mode, fit }, 6, out); }
    HRESULT CreateGlyphRunAnalysis_1(const DWRITE_GLYPH_RUN *run, const DWRITE_MATRIX *m, UINT mode, UINT measuring, UINT fit, UINT antialias, float x, float y, IDWriteGlyphRunAnalysis **out) override {
        if (out) *out = nullptr;
        if (fit > 2) return E_INVALIDARG;
        return new_analysis(run, CGAffineTransformConcat(CGAffineTransformMakeTranslation(double(x), double(y)), matrix_of(m)), mode, measuring, antialias, out);
    }

    HRESULT CreateGlyphRunAnalysis_2(const DWRITE_GLYPH_RUN *run, const DWRITE_MATRIX *m, UINT mode, UINT measuring, UINT fit, UINT antialias, float x, float y, IDWriteGlyphRunAnalysis **out) override { return CreateGlyphRunAnalysis_1(run, m, mode, measuring, fit, antialias, x, y, out); }
    HRESULT CreateCustomRenderingParams_3(float gamma, float contrast, float gray, float level, UINT geometry, UINT mode, UINT fit, IDWriteRenderingParams3 **out) override { return params({ gamma, contrast, gray, level, geometry, mode, fit }, 7, out); }
    template <class T> static HRESULT reference(IDWriteFontFile *file, UINT index, UINT simulations, const std::vector<DWRITE_FONT_AXIS_VALUE> &axes, T **out) {
        if (!out) return E_INVALIDARG;
        *out = nullptr;
        Ref<FontFile> f = own_file(file);
        if (!f || simulations > 3) return E_INVALIDARG;
        FilePtr d;
        FontPtr font;
        if (f->load(d) >= 0) font = open_font(d, index, axes);
        auto e = std::make_shared<Entry>(font, f, index, simulations);      // a file that isn't there shows when its face is made
        e->axes = axes;
        void *p = nullptr;
        HRESULT r = new_reference(e, mbi::iid<T>, { &p });
        *out = static_cast<T *>(p);
        return r;
    }
    HRESULT CreateFontFaceReference_1(IDWriteFontFile *file, UINT index, UINT simulations, IDWriteFontFaceReference **out) override { return reference(file, index, simulations, {}, out); }
    HRESULT CreateFontFaceReference(const WCHAR *path, const uint64_t *time, UINT index, UINT simulations, IDWriteFontFaceReference **out) override {
        if (!out) return E_INVALIDARG;
        *out = nullptr;
        IDWriteFontFile *f = nullptr;
        if (HRESULT r = file_of_windows(path, time, &f); r < 0) return r;
        Ref<IDWriteFontFile> hold(f);
        return reference(f, index, simulations, {}, out);
    }
    HRESULT GetSystemFontSet(IDWriteFontSet **out) override { return as(new_set, system_fonts(), out); }
    template <class T> static HRESULT builder(T **out) {
        if (!out) return E_INVALIDARG;
        void *p = nullptr;
        HRESULT r = new_set_builder(mbi::iid<T>, { &p });
        *out = static_cast<T *>(p);
        return r;
    }
    HRESULT CreateFontSetBuilder(IDWriteFontSetBuilder **out) override { return builder(out); }
    HRESULT CreateFontCollectionFromFontSet(IDWriteFontSet *set, IDWriteFontCollection1 **out) override { return set ? collection(Families::of(entries_of(set)), out) : E_INVALIDARG; }
    HRESULT GetSystemFontCollection_1(BOOL, IDWriteFontCollection1 **out, BOOL) override { return collection(Families::system(), out); }
    HRESULT GetFontDownloadQueue(IDWriteFontDownloadQueue **out) override { if (!out) return E_INVALIDARG; *out = new DownloadQueue; return S_OK; }

    HRESULT TranslateColorGlyphRun_1(D2D_POINT origin, const DWRITE_GLYPH_RUN *run, const DWRITE_GLYPH_RUN_DESCRIPTION *about, UINT formats, UINT measuring, const DWRITE_MATRIX *, UINT palette, IDWriteColorGlyphRunEnumerator1 **out) override { return new_color_runs(origin.x, origin.y, run, about, formats, measuring, palette, out); }
    HRESULT ComputeGlyphOrigins_1(const DWRITE_GLYPH_RUN *run, D2D_POINT origin, D2D_POINT *out) override {
        if (!run || !out) return E_INVALIDARG;
        Ref<FontFace> f = own<FontFace>(run->fontFace);
        if (!f) return E_INVALIDARG;
        DWRITE_GLYPH_RUN plain = *run;
        plain.isSideways = 0;                           // where the pen is, not the turned glyph
        size_t i = 0;
        each_glyph(plain, *f.get(), [&](uint16_t, const CGAffineTransform &at) { out[i++] = { origin.x + float(at.tx), origin.y + float(at.ty) }; });
        return S_OK;
    }
    HRESULT ComputeGlyphOrigins(const DWRITE_GLYPH_RUN *run, UINT measuring, D2D_POINT origin, const DWRITE_MATRIX *m, D2D_POINT *out) override {
        HRESULT r = ComputeGlyphOrigins_1(run, origin, out);
        if (r >= 0 && measuring) for (UINT i = 0; i < run->glyphCount; i++) {
            double s = m && m->m11 != 0 ? fabs(double(m->m11)) : 1;
            out[i].x = float(round(double(out[i].x) * s) / s);
        }
        return r;
    }

    HRESULT CreateFontSetBuilder_1(IDWriteFontSetBuilder1 **out) override { return builder(out); }
    HRESULT CreateInMemoryFontFileLoader(IDWriteInMemoryFontFileLoader **out) override { if (!out) return E_INVALIDARG; *out = new MemoryLoader; return S_OK; }
    HRESULT CreateHttpFontFileLoader(const WCHAR *, const WCHAR *, mbi::out<void *> out) override { if (out) *out = nullptr; MISSING("IDWriteFactory5::CreateHttpFontFileLoader"); return E_NOTIMPL; }
    UINT AnalyzeContainerType(const void *data, UINT size) override { return !data || size < 4 ? 0 : !memcmp(data, "wOFF", 4) ? 1 : !memcmp(data, "wOF2", 4) ? 2 : 0; }
    HRESULT UnpackFontFile(UINT type, const void *data, UINT size, IDWriteFontFileStream **out) override {
        if (!out) return E_INVALIDARG;
        *out = nullptr;
        if (!data || !type || type != AnalyzeContainerType(data, size)) return E_INVALIDARG;
        CF<CFDataRef> d = CFDataCreate(nullptr, static_cast<const UInt8 *>(data), CFIndex(size));
        CF<CTFontDescriptorRef> one = CTFontManagerCreateFontDescriptorFromData(d);
        CF<CTFontRef> f = one ? CTFontCreateWithFontDescriptor(one, 12, nullptr) : nullptr;
        CF<CFArrayRef> tags = f ? CTFontCopyAvailableTables(f, kCTFontTableOptionNoOptions) : nullptr;
        if (!tags) return DWRITE_E_FILEFORMAT;
        // The same tables as a file without the container.
        std::vector<std::pair<uint32_t, CF<CFDataRef>>> tables;
        for (CFIndex i = 0; i < CFArrayGetCount(tags); i++) {
            uint32_t t = uint32_t(uintptr_t(CFArrayGetValueAtIndex(tags, i)));
            if (CF<CFDataRef> b = CTFontCopyTable(f, t, kCTFontTableOptionNoOptions)) tables.push_back({ t, b });
        }
        std::sort(tables.begin(), tables.end(), [](auto &a, auto &b) { return a.first < b.first; });
        bool cff = std::any_of(tables.begin(), tables.end(), [](auto &t) { return t.first == tag("CFF ") || t.first == tag("CFF2"); });
        Bytes b;
        auto u16 = [&](UINT v) { b.push_back(uint8_t(v >> 8)); b.push_back(uint8_t(v)); };
        auto u32 = [&](uint32_t v) { u16(v >> 16); u16(v & 0xFFFF); };
        UINT n = UINT(tables.size()), power = 0;
        while ((2u << power) <= n) power++;
        u32(cff ? tag("OTTO") : 0x10000);
        u16(n); u16(16u << power); u16(power); u16(16 * n - (16u << power));
        size_t at = 12 + 16 * size_t(n);
        for (auto &t : tables) {
            size_t length = size_t(CFDataGetLength(t.second));
            const uint8_t *p = CFDataGetBytePtr(t.second);
            uint32_t sum = 0;
            for (size_t i = 0; i < length; i++) sum += uint32_t(p[i]) << (24 - 8 * (i & 3));
            u32(t.first); u32(sum); u32(uint32_t(at)); u32(uint32_t(length));
            at += (length + 3) & ~size_t(3);
        }
        for (auto &t : tables) { b.insert(b.end(), CFDataGetBytePtr(t.second), CFDataGetBytePtr(t.second) + CFDataGetLength(t.second)); while (b.size() & 3) b.push_back(0); }
        Ref<MemoryLoader> loader(new MemoryLoader);
        IDWriteFontFile *file = nullptr;
        RegisterFontFileLoader(loader.get());
        HRESULT r = loader->CreateInMemoryFontFileReference(this, b.data(), UINT(b.size()), nullptr, &file);
        UnregisterFontFileLoader(loader.get());
        if (r < 0) return r;
        file->Release();
        UINT zero = 0;
        return loader->CreateStreamFromKey(&zero, sizeof zero, out);
    }

    HRESULT CreateFontFaceReference_2(IDWriteFontFile *file, UINT index, UINT simulations, const DWRITE_FONT_AXIS_VALUE *values, UINT count, IDWriteFontFaceReference1 **out) override { return count && !values ? E_INVALIDARG : reference(file, index, simulations, { values, values + count }, out); }
    HRESULT CreateFontResource(IDWriteFontFile *file, UINT index, IDWriteFontResource **out) override { return out ? new_resource(own_file(file), index, out) : E_INVALIDARG; }
    HRESULT GetSystemFontSet_1(BOOL, IDWriteFontSet1 **out) override { return as(new_set, system_fonts(), out); }
    HRESULT GetSystemFontCollection_2(BOOL, UINT model, IDWriteFontCollection2 **out) override { return model > 1 ? E_INVALIDARG : collection(Families::system(), out); }
    HRESULT CreateFontCollectionFromFontSet_1(IDWriteFontSet *set, UINT model, IDWriteFontCollection2 **out) override { return set && model <= 1 ? collection(Families::of(entries_of(set)), out) : E_INVALIDARG; }
    HRESULT CreateFontSetBuilder_2(IDWriteFontSetBuilder2 **out) override { return builder(out); }
    HRESULT CreateTextFormat_1(const WCHAR *family, IDWriteFontCollection *c, const DWRITE_FONT_AXIS_VALUE *values, UINT count, float size, const WCHAR *locale, IDWriteTextFormat3 **out) override {
        if (!out) return E_INVALIDARG;
        *out = nullptr;
        if (count && !values) return E_INVALIDARG;
        UINT weight = 400, style = 0;
        for (UINT i = 0; i < count; i++) {
            if (values[i].axisTag == CFSwapInt32(tag("wght"))) weight = UINT(std::clamp(values[i].value, 1.f, 999.f));
            if (values[i].axisTag == CFSwapInt32(tag("ital")) && values[i].value > 0) style = 2;
            if (values[i].axisTag == CFSwapInt32(tag("slnt")) && values[i].value != 0 && !style) style = 1;
        }
        IDWriteTextFormat *f = nullptr;
        if (HRESULT r = CreateTextFormat(family, c, weight, style, 5, size, locale, &f); r < 0) return r;
        *out = static_cast<IDWriteTextFormat3 *>(f);
        return (*out)->SetFontAxisValues(values, count);
    }
    HRESULT GetSystemFontSet_2(BOOL, IDWriteFontSet2 **out) override { return as(new_set, system_fonts(), out); }
    HRESULT GetSystemFontCollection_3(BOOL, UINT model, IDWriteFontCollection3 **out) override { return model > 1 ? E_INVALIDARG : collection(Families::system(), out); }
};

static HRESULT create_factory(UINT type, const GUID &iid, mbi::any out) {
    if (!out) return E_INVALIDARG;
    *out = nullptr;
    if (type > 2) return E_INVALIDARG;
    return DWriteFactory::make(type, iid, out);
}

} // namespace dw

std::vector<mbi_module> dwrite_modules() {
    static const mbi_export exports[] = { mbi::row("DWriteCreateFactory", dw::create_factory, 1) };
    return { { "dwrite.dll", exports, std::size(exports), "10.0.19041.1" } };
}

// IDWriteFont2 has the same IID as IDWriteFont3, whose table begins with it.
std::vector<mbi_interface> dwrite_interfaces(){
    using mbi::interface;
    return { interface<ID2D1SimplifiedGeometrySink>, interface<IDWriteFontFileLoader>, interface<IDWriteLocalFontFileLoader>, interface<IDWriteInMemoryFontFileLoader>, interface<IDWriteFontFileStream>, interface<IDWriteFontFile>, interface<IDWriteRenderingParams>, interface<IDWriteRenderingParams1>,
        interface<IDWriteRenderingParams2>, interface<IDWriteRenderingParams3>, interface<IDWriteFontFace>, interface<IDWriteFontFace1>, interface<IDWriteFontFace2>, interface<IDWriteFontFace3>, interface<IDWriteFontFace4>, interface<IDWriteFontFace5>,
        interface<IDWriteFontCollectionLoader>, interface<IDWriteFontFileEnumerator>, interface<IDWriteLocalizedStrings>, interface<IDWriteStringList>, interface<IDWriteFontCollection>, interface<IDWriteFontCollection1>, interface<IDWriteFontCollection2>, interface<IDWriteFontCollection3>,
        interface<IDWriteFontList>, interface<IDWriteFontList1>, interface<IDWriteFontList2>, interface<IDWriteFontFamily>, interface<IDWriteFontFamily1>, interface<IDWriteFontFamily2>, interface<IDWriteFont>, interface<IDWriteFont1>, interface<IDWriteFont3>,
        interface<IDWriteFontFaceReference>, interface<IDWriteFontFaceReference1>, interface<IDWriteFontResource>, interface<IDWriteFontSet>, interface<IDWriteFontSet1>, interface<IDWriteFontSet2>, interface<IDWriteFontSet3>, interface<IDWriteFontSetBuilder>, interface<IDWriteFontSetBuilder1>,
        interface<IDWriteFontSetBuilder2>, interface<IDWriteFontDownloadListener>, interface<IDWriteFontDownloadQueue>, interface<IDWriteTypography>, interface<IDWriteNumberSubstitution>, interface<IDWriteTextAnalysisSource>, interface<IDWriteTextAnalysisSource1>, interface<IDWriteTextAnalysisSink>,
        interface<IDWriteTextAnalysisSink1>, interface<IDWriteTextAnalyzer>, interface<IDWriteTextAnalyzer1>, interface<IDWriteTextAnalyzer2>, interface<IDWriteInlineObject>, interface<IDWritePixelSnapping>, interface<IDWriteTextRenderer>, interface<IDWriteTextRenderer1>, interface<IDWriteTextFormat>,
        interface<IDWriteTextFormat1>, interface<IDWriteTextFormat2>, interface<IDWriteTextFormat3>, interface<IDWriteTextLayout>, interface<IDWriteTextLayout1>, interface<IDWriteTextLayout2>, interface<IDWriteTextLayout3>, interface<IDWriteTextLayout4>, interface<IDWriteFontFallback>,
        interface<IDWriteFontFallback1>, interface<IDWriteFontFallbackBuilder>, interface<IDWriteBitmapRenderTarget>, interface<IDWriteBitmapRenderTarget1>, interface<IDWriteGdiInterop>, interface<IDWriteGdiInterop1>, interface<IDWriteGlyphRunAnalysis>, interface<IDWriteColorGlyphRunEnumerator>,
        interface<IDWriteColorGlyphRunEnumerator1>, interface<IDWriteFactory>, interface<IDWriteFactory1>, interface<IDWriteFactory2>, interface<IDWriteFactory3>, interface<IDWriteFactory4>, interface<IDWriteFactory5>, interface<IDWriteFactory6>, interface<IDWriteFactory7> };
}
