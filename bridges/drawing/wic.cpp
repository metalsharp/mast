// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// windowscodecs.dll: the imaging factory and the DLL's exports. From Microsoft's documentation of each interface.
//
// The exports that end in _Proxy are how .NET's Windows Presentation Foundation calls WIC: each is a method as a
// function, with the object as its first argument.
#include "wicmetadata.hpp"
#include <algorithm>
#include <mutex>

using namespace wic;

class Unknowns final : public Object<IEnumUnknown> {
    std::vector<Ref<IUnknown>> all;
    size_t at = 0;
public:
    explicit Unknowns(std::vector<Ref<IUnknown>> a, size_t at = 0) : all(std::move(a)), at(at) {}
    HRESULT Next(ULONG n, IUnknown **out, ULONG *fetched) override {
        if (!out || (n > 1 && !fetched)) return E_INVALIDARG;
        ULONG i = 0;
        for (; i < n && at < all.size(); i++, at++) {
            out[i] = Ref<IUnknown>(all[at]).give();
            host->expose_object(out[i], &mbi::interface<IUnknown>);
        }
        if (fetched) *fetched = i;
        return i == n ? S_OK : S_FALSE;
    }
    HRESULT Skip(ULONG n) override { size_t left = all.size() - at; at += std::min<size_t>(n, left); return n <= left ? S_OK : S_FALSE; }
    HRESULT Reset() override { at = 0; return S_OK; }
    HRESULT Clone(IEnumUnknown **out) override { if (!out) return E_INVALIDARG; *out = new Unknowns(all, at); return S_OK; }
};

// All of an open file of the program's.
static HRESULT read_file(HANDLE file, Bytes &out) {
    auto kernel = [](const char *name, std::initializer_list<uint64_t> a) { return static_cast<uint32_t>(call_module("kernel32.dll", name, a.begin(), a.size())); };
    if (!kernel("SetFilePointerEx", { file, 0, 0, 0 })) return hr(0x80070006);
    for (;;) {
        size_t had = out.size();
        out.resize(had + 0x100000);
        uint32_t got = 0;
        if (!kernel("ReadFile", { file, reinterpret_cast<uint64_t>(out.data() + had), 0x100000, reinterpret_cast<uint64_t>(&got), 0 })) return hr(0x80070005);
        out.resize(had + std::min(got, 0x100000u));
        if (!got) return S_OK;
    }
}
static HRESULT too_large(UINT w, UINT h, const Format &f) { return static_cast<uint64_t>(stride_of(f, w) + 3) * h > 0xFFFFFFFF ? INTSAFE_E_ARITHMETIC_OVERFLOW : S_OK; }

class ImagingFactory final : public Object<IWICImagingFactory2> {
    void *other(const GUID &iid) override { no_interface("IWICImagingFactory", iid); return nullptr; }
    static HRESULT open(IStream *s, UINT cache, IWICBitmapDecoder **out) {
        uint64_t was = 0;
        s->Seek(0, 1, &was);
        s->Seek(0, 0, nullptr);
        uint8_t head[32] = {};
        ULONG n = 0;
        HRESULT r = s->Read(head, sizeof head, &n);
        s->Seek(static_cast<int64_t>(was), 0, nullptr);
        if (r < 0) return r;
        const Codec *c = codec_for(head, n);
        if (!c) { say(MBI_LOG_INFO, "no decoder for a file that begins with %02x %02x %02x %02x", head[0], head[1], head[2], head[3]); return WINCODEC_ERR_COMPONENTNOTFOUND; }
        IWICBitmapDecoder *d = new_decoder(*c);
        r = d->Initialize(s, cache);
        if (r < 0) { d->Release(); return r; }
        *out = d;
        return S_OK;
    }
    template <class T> static HRESULT give(T **out, T *made) { *out = made; return S_OK; }
public:
    HRESULT CreateDecoderFromFilename(const WCHAR *path, const GUID *, DWORD, UINT cache, IWICBitmapDecoder **out) override {
        if (!path || !out) return E_INVALIDARG;
        *out = nullptr;
        // Only what is read: to open it for writing would empty it.
        IWICStream *s = nullptr;
        if (HRESULT r = file_stream(path, 0x80000000, &s); r < 0) return r;
        Ref<IWICStream> hold(s);
        return open(s, cache, out);
    }
    HRESULT CreateDecoderFromStream(IStream *s, const GUID *, UINT cache, IWICBitmapDecoder **out) override {
        if (!s || !out) return E_INVALIDARG;
        *out = nullptr;
        return open(s, cache, out);
    }
    HRESULT CreateDecoderFromFileHandle(HANDLE file, const GUID *, UINT cache, IWICBitmapDecoder **out) override {
        if (!out) return E_INVALIDARG;
        *out = nullptr;
        auto b = std::make_shared<Bytes>();
        if (HRESULT r = read_file(file, *b); r < 0) return r;
        Ref<IStream> s(memory_stream(b));
        return open(s.get(), cache, out);
    }
    HRESULT CreateComponentInfo(const GUID &id, IWICComponentInfo **out) override { return out ? component(id, out) : E_INVALIDARG; }
    HRESULT CreateDecoder(const GUID &container, const GUID *, IWICBitmapDecoder **out) override {
        if (!out) return E_INVALIDARG;
        *out = nullptr;
        const Codec *c = codec_of(container);
        if (!c) { say(MBI_LOG_WARNING, "no decoder for %s", guid_text(container).c_str()); return WINCODEC_ERR_COMPONENTNOTFOUND; }
        return give(out, new_decoder(*c));
    }
    HRESULT CreateEncoder(const GUID &container, const GUID *, IWICBitmapEncoder **out) override {
        if (!out) return E_INVALIDARG;
        *out = nullptr;
        const Codec *c = codec_of(container);
        if (!c || c->encoder == GUID_NULL) { say(MBI_LOG_WARNING, "no encoder for %s", c ? c->name : guid_text(container).c_str()); return WINCODEC_ERR_COMPONENTNOTFOUND; }
        return give(out, new_encoder(*c));
    }
    HRESULT CreatePalette(IWICPalette **out) override { return out ? give(out, new_palette({})) : E_INVALIDARG; }
    HRESULT CreateFormatConverter(IWICFormatConverter **out) override { return out ? give(out, new_converter()) : E_INVALIDARG; }
    HRESULT CreateBitmapScaler(IWICBitmapScaler **out) override { return out ? give(out, new_scaler()) : E_INVALIDARG; }
    HRESULT CreateBitmapClipper(IWICBitmapClipper **out) override { return out ? give(out, new_clipper()) : E_INVALIDARG; }
    HRESULT CreateBitmapFlipRotator(IWICBitmapFlipRotator **out) override { return out ? give(out, new_rotator()) : E_INVALIDARG; }
    HRESULT CreateStream(IWICStream **out) override { return out ? give(out, new_stream()) : E_INVALIDARG; }
    HRESULT CreateColorContext(IWICColorContext **out) override { return out ? give(out, new_color_context()) : E_INVALIDARG; }
    HRESULT CreateColorTransformer(IWICColorTransform **out) override { return out ? give(out, new_color_transform()) : E_INVALIDARG; }
    HRESULT CreateBitmap(UINT w, UINT h, const GUID &format, UINT option, IWICBitmap **out) override {
        if (!out || !w || !h || option > 2) return E_INVALIDARG;
        *out = nullptr;
        const Format *f = format_of(format);
        if (!f || !f->bits) return WINCODEC_ERR_UNSUPPORTEDPIXELFORMAT;
        if (HRESULT r = too_large(w, h, *f); r < 0) return r;
        return give(out, new_bitmap(w, h, *f));
    }
    static HRESULT copy(IWICBitmapSource *source, const WICRect *part, UINT w, UINT h, IWICBitmap **out) {
        GUID id;
        if (HRESULT r = source->GetPixelFormat(&id); r < 0) return r;
        const Format *f = format_of(id);
        if (!f) return WINCODEC_ERR_UNSUPPORTEDPIXELFORMAT;
        if (HRESULT r = too_large(w, h, *f); r < 0) return r;
        double x = 0, y = 0;
        source->GetResolution(&x, &y);
        Ref<IWICBitmap> b(new_bitmap(w, h, *f, x, y));
        {
            IWICBitmapLock *l = nullptr;
            if (HRESULT r = b->Lock(nullptr, 2, &l); r < 0) return r;
            Ref<IWICBitmapLock> hold(l);
            UINT size = 0, stride = 0;
            BYTE *at = nullptr;
            l->GetStride(&stride);
            l->GetDataPointer(&size, &at);
            if (HRESULT r = source->CopyPixels(part, stride, size, at); r < 0) return r;
        }
        if (f->kind == Indexed) { Ref<IWICPalette> p(new_palette({})); if (source->CopyPalette(p.get()) >= 0) b->SetPalette(p.get()); }
        *out = b.give();
        return S_OK;
    }
    HRESULT CreateBitmapFromSource(IWICBitmapSource *source, UINT option, IWICBitmap **out) override {
        if (!source || !out || option > 2) return E_INVALIDARG;
        *out = nullptr;
        // A bitmap that is asked for without a copy is itself.
        void *same = nullptr;
        if (option == 0 && source->QueryInterface(mbi::iid<IWICBitmap>, { &same }) >= 0) { *out = static_cast<IWICBitmap *>(same); return S_OK; }
        UINT w = 0, h = 0;
        if (HRESULT r = source->GetSize(&w, &h); r < 0) return r;
        return copy(source, nullptr, w, h, out);
    }
    HRESULT CreateBitmapFromSourceRect(IWICBitmapSource *source, UINT x, UINT y, UINT w, UINT h, IWICBitmap **out) override {
        if (!source || !out || !w || !h) return E_INVALIDARG;
        *out = nullptr;
        UINT all_w = 0, all_h = 0;
        if (HRESULT r = source->GetSize(&all_w, &all_h); r < 0) return r;
        if (x >= all_w || y >= all_h) return E_INVALIDARG;
        w = std::min(w, all_w - x);
        h = std::min(h, all_h - y);
        WICRect part = { static_cast<int32_t>(x), static_cast<int32_t>(y), static_cast<int32_t>(w), static_cast<int32_t>(h) };
        return copy(source, &part, w, h, out);
    }
    HRESULT CreateBitmapFromMemory(UINT w, UINT h, const GUID &format, UINT stride, UINT size, const BYTE *from, IWICBitmap **out) override {
        if (!out || !from || !w || !h || !stride || !size) return E_INVALIDARG;
        *out = nullptr;
        const Format *f = format_of(format);
        if (!f || !f->bits) return WINCODEC_ERR_UNSUPPORTEDPIXELFORMAT;
        size_t row = stride_of(*f, w);
        if (stride < row) return E_INVALIDARG;
        if (static_cast<uint64_t>(stride) * (h - 1) + row > size) return WINCODEC_ERR_INSUFFICIENTBUFFER;
        IWICBitmap *b = new_bitmap(w, h, *f);
        IWICBitmapLock *l = nullptr;
        b->Lock(nullptr, 2, &l);
        UINT own = 0, n = 0;
        BYTE *at = nullptr;
        l->GetStride(&own);
        l->GetDataPointer(&n, &at);
        for (size_t y = 0; y < h; y++) memcpy(at + y * own, from + y * stride, row);
        l->Release();
        return give(out, b);
    }
    // GDI's bitmaps, as their 32 bits.
    static HRESULT gdi_pixels(uint64_t bitmap, UINT &w, UINT &h, uint16_t &bits, Bytes &out) {
        struct { int32_t type, width, height, stride; uint16_t planes, bits; void *at; } info = {};
        if (!gdi("GetObjectW", bitmap, 32, reinterpret_cast<uint64_t>(&info)) || info.width <= 0 || !info.height) return hr(0x80070006);
        w = static_cast<UINT>(info.width);
        h = static_cast<UINT>(std::abs(info.height));
        bits = info.bits;
        out.resize(static_cast<size_t>(w) * h * 4);
        struct { uint32_t size; int32_t width, height; uint16_t planes, bits; uint32_t compression, image, x, y, used, important, colors[256]; } head = { 40, info.width, -static_cast<int32_t>(h), 1, 32, 0, 0, 0, 0, 0, 0, {} };
        uint64_t dc = gdi("CreateCompatibleDC", 0), got = gdi("GetDIBits", dc, bitmap, 0, h, reinterpret_cast<uint64_t>(out.data()), reinterpret_cast<uint64_t>(&head), 0);
        gdi("DeleteDC", dc);
        return static_cast<uint32_t>(got) ? S_OK : E_FAIL;
    }
    HRESULT CreateBitmapFromHBITMAP(HANDLE bitmap, HANDLE, UINT alpha, IWICBitmap **out) override {
        if (!out || !bitmap) return E_INVALIDARG;
        *out = nullptr;
        UINT w, h;
        uint16_t bits;
        Bytes b;
        if (HRESULT r = gdi_pixels(bitmap, w, h, bits, b); r < 0) return r;
        const char *f = bits < 32 || alpha == 2 ? "32bppBGR" : alpha == 1 ? "32bppPBGRA" : "32bppBGRA";
        return CreateBitmapFromMemory(w, h, format_of(f)->id, 4 * w, static_cast<UINT>(b.size()), b.data(), out);
    }
    HRESULT CreateBitmapFromHICON(HANDLE icon, IWICBitmap **out) override {
        if (!out || !icon) return E_INVALIDARG;
        *out = nullptr;
        struct { int32_t icon; uint32_t x, y; uint64_t mask, color; } info = {};
        if (!static_cast<uint32_t>(user("GetIconInfo", icon, reinterpret_cast<uint64_t>(&info)))) return hr(0x8007057A);
        UINT w = 0, h = 0, mw = 0, mh = 0;
        uint16_t bits = 0;
        Bytes b, mask;
        HRESULT r = info.color ? gdi_pixels(info.color, w, h, bits, b) : E_FAIL;
        gdi_pixels(info.mask, mw, mh, bits, mask);
        gdi("DeleteObject", info.mask);
        if (info.color) gdi("DeleteObject", info.color);
        if (r < 0) return r;
        bool alpha = false;
        for (size_t i = 3; i < b.size(); i += 4) alpha |= b[i] != 0;
        // An icon without alpha has its mask alone.
        if (!alpha) for (size_t i = 0; i < b.size(); i += 4) b[i + 3] = i < mask.size() && mask[i] ? 0 : 255;
        return CreateBitmapFromMemory(w, h, format_of("32bppBGRA")->id, 4 * w, static_cast<UINT>(b.size()), b.data(), out);
    }
    HRESULT CreateComponentEnumerator(DWORD types, DWORD, IEnumUnknown **out) override {
        if (!out) return E_INVALIDARG;
        std::vector<Ref<IUnknown>> all;
        auto add = [&](const GUID &id) { IWICComponentInfo *i = nullptr; if (component(id, &i) >= 0) all.push_back(Ref<IUnknown>(i)); };
        if (types & 1) for (auto &c : codecs) add(c.decoder);
        if (types & 2) for (auto &c : codecs) add(c.encoder);
        if (types & 4) add(mbi::guid_of("1A3F11DC-B514-4B17-8C5F-2154513852F1"));
        if (types & 0x20) for (size_t i = 0; i < format_count; i++) add(formats[i].id);
        return give(out, static_cast<IEnumUnknown *>(new Unknowns(std::move(all))));
    }
    HRESULT CreateFastMetadataEncoderFromDecoder(IWICBitmapDecoder *, IWICFastMetadataEncoder **out) override { if (!out) return E_INVALIDARG; *out = nullptr; MISSING("IWICImagingFactory::CreateFastMetadataEncoderFromDecoder"); return WINCODEC_ERR_UNSUPPORTEDOPERATION; }
    HRESULT CreateFastMetadataEncoderFromFrameDecode(IWICBitmapFrameDecode *, IWICFastMetadataEncoder **out) override { if (!out) return E_INVALIDARG; *out = nullptr; MISSING("IWICImagingFactory::CreateFastMetadataEncoderFromFrameDecode"); return WINCODEC_ERR_UNSUPPORTEDOPERATION; }
    HRESULT CreateQueryWriter(const GUID &format, const GUID *, IWICMetadataQueryWriter **out) override {
        if (!out) return E_INVALIDARG;
        auto m = std::make_shared<Metadata>();
        m->container = format;
        return give(out, new_query_writer(m));
    }
    HRESULT CreateQueryWriterFromReader(IWICMetadataQueryReader *reader, const GUID *, IWICMetadataQueryWriter **out) override {
        if (!out || !reader) return E_INVALIDARG;
        *out = nullptr;
        auto m = metadata_of(reader);
        return m ? give(out, new_query_writer(m)) : E_INVALIDARG;
    }
    HRESULT CreateImageEncoder(IUnknown *device, IWICImageEncoder **out) override {
        if (!device || !out) return E_INVALIDARG;
        *out = nullptr;
        return give(out, new_image_encoder(device));
    }
};

// The DLL's functions.

static HRESULT create_factory(UINT, IWICImagingFactory **out) { if (!out) return E_INVALIDARG; *out = new ImagingFactory; return S_OK; }
static HRESULT make_factory(const GUID &iid, mbi::any out) { return answer(new ImagingFactory, iid, out); }
static HRESULT make_converter(const GUID &iid, mbi::any out) { return answer(new_converter(), iid, out); }
class CodecFactory final : public Object<IClassFactory> {
    const Codec &c;
    bool encodes;
public:
    CodecFactory(const Codec &c, bool encodes) : c(c), encodes(encodes) {}
    HRESULT CreateInstance(IUnknown *outer, const GUID &iid, mbi::any out) override {
        if (!out) return E_POINTER;
        *out = nullptr;
        if (outer) return CLASS_E_NOAGGREGATION;
        return encodes ? answer(new_encoder(c), iid, out) : answer(new_decoder(c), iid, out);
    }
    HRESULT LockServer(BOOL) override { return S_OK; }
};
static HRESULT class_object(const GUID &id, const GUID &iid, mbi::any out) {
    if (!out) return E_POINTER;
    *out = nullptr;
    // WICImagingFactory, which Windows 8 calls its second one, WICImagingFactory2, and the converter.
    if (id == mbi::guid_of("CACAF262-9370-4615-A13B-9F5539DA4C0A") || id == mbi::guid_of("317D06E8-5F24-433D-BDF7-79CE68D8ABC2")) return answer(new Factory(make_factory), iid, out);
    if (id == mbi::guid_of("1A3F11DC-B514-4B17-8C5F-2154513852F1")) return answer(new Factory(make_converter), iid, out);
    for (auto &c : codecs) if (id == c.decoder || (id == c.encoder && !(id == GUID_NULL))) return answer(new CodecFactory(c, id == c.encoder), iid, out);
    say(MBI_LOG_WARNING, "windowscodecs.dll has no class %s", guid_text(id).c_str());
    return CLASS_E_CLASSNOTAVAILABLE;
}
static HRESULT can_unload() { return S_FALSE; }

static HRESULT convert_source(const GUID &to, IWICBitmapSource *source, IWICBitmapSource **out) { return source && out ? converted(source, to, out) : E_INVALIDARG; }
static HRESULT bitmap_from_section_ex(UINT w, UINT h, const GUID &format, HANDLE section, UINT stride, UINT at, UINT access, IWICBitmap **out) {
    if (!out || !section) return E_INVALIDARG;
    *out = nullptr;
    const Format *f = format_of(format);
    if (!f) return WINCODEC_ERR_UNSUPPORTEDPIXELFORMAT;
    // A copy: what the program writes into the section later doesn't show.
    uint64_t size = static_cast<uint64_t>(stride) * h, a[] = { section, 4, 0, 0, 0 };
    auto *view = reinterpret_cast<const uint8_t *>(call_module("kernel32.dll", "MapViewOfFile", a, 5));
    if (!view) return hr(0x80070006);
    Ref<ImagingFactory> factory(new ImagingFactory);
    HRESULT r = size > 0xFFFFFFFF ? INTSAFE_E_ARITHMETIC_OVERFLOW : factory->CreateBitmapFromMemory(w, h, format, stride, static_cast<UINT>(size), view + at, out);
    uint64_t b[] = { reinterpret_cast<uint64_t>(view) };
    call_module("kernel32.dll", "UnmapViewOfFile", b, 1);
    return r;
}
static HRESULT bitmap_from_section(UINT w, UINT h, const GUID &format, HANDLE section, UINT stride, UINT at, IWICBitmap **out) { return bitmap_from_section_ex(w, h, format, section, stride, at, 0, out); }

// The metadata formats that queries name, by their GUIDs: Microsoft's documentation, "WIC GUIDs and CLSIDs".
struct ShortName { GUID id; const char *name; };
static constexpr ShortName short_names[] = {
    { mbi::guid_of("537396C6-2D8A-4BB6-9BF8-2F0A8E2A3ADF"), "ifd" }, { mbi::guid_of("58A2E128-2DB9-4E57-BB14-5177891ED331"), "sub" },
    { mbi::guid_of("1C3C4F9D-B84A-467D-9493-36CFBD59EA57"), "exif" }, { mbi::guid_of("7134AB8A-9351-44AD-AF62-448DB6B502EC"), "gps" },
    { mbi::guid_of("ED686F8E-681F-4C8B-BD41-A8ADDBF6B3FC"), "interop" }, { mbi::guid_of("79007028-268D-45D6-A3C2-354E6A504BC9"), "app0" },
    { mbi::guid_of("8FD3DFC3-F951-492B-817F-69C2E6D9A5B0"), "app1" }, { mbi::guid_of("326556A2-F502-4354-9CC0-8E3F48EAF6B5"), "app13" },
    { mbi::guid_of("4FAB0914-E129-4087-A1D1-BC812D45A7B5"), "iptc" }, { mbi::guid_of("16100D66-8570-4BB9-B92D-FDA4B23ECE67"), "irb" },
    { mbi::guid_of("0010568C-0852-4E6A-B191-5C33AC5B0430"), "8bimiptc" }, { mbi::guid_of("BB5ACC38-F216-4CEC-A6C5-5F6E739763A9"), "xmp" },
    { mbi::guid_of("243DCEE9-8703-40EE-8EF0-22A600B8058C"), "thumb" }, { mbi::guid_of("22383CF1-ED17-4E2E-AF17-D85B8F6B30D0"), "xmpstruct" },
    { mbi::guid_of("833CCA5F-DCB7-4516-806F-6596AB26DCE4"), "xmpbag" }, { mbi::guid_of("63E8DF02-EB6C-456C-A224-B25E794FD648"), "xmpseq" },
    { mbi::guid_of("7B08A675-91AA-481B-A798-4DA94908613B"), "xmpalt" }, { mbi::guid_of("E256031E-6299-4929-B98D-5AC884AFBA92"), "logscrdesc" },
    { mbi::guid_of("BD2BB086-4D52-48DD-9677-DB483E85AE8F"), "imgdesc" }, { mbi::guid_of("2A25CAD8-DEEB-4C69-A788-0EC2266DCAFD"), "grctlext" },
    { mbi::guid_of("2E043DC2-C967-4E05-875E-618BF67E85C3"), "appext" }, { mbi::guid_of("C4B6E0E0-CFB4-4AD3-AB33-9AAD2355A34A"), "commentext" },
    { mbi::guid_of("F73D0DCF-CEC6-4F85-9B0E-1C3956B1BEF7"), "chrominance" }, { mbi::guid_of("86908007-EDFC-4860-8D4B-4EE6E83E6058"), "luminance" },
    { mbi::guid_of("220E5F33-AFD3-474E-9D31-7D4FE730F557"), "com" }, { mbi::guid_of("568D8936-C0A9-4923-905D-DF2B38238FBC"), "tEXt" },
    { mbi::guid_of("F00935A5-1D5D-4CD1-81B2-9324D7ECA781"), "gAMA" }, { mbi::guid_of("E14D3571-6B47-4DEA-B60A-87CE0A78DFB7"), "bKGD" },
    { mbi::guid_of("C2BEC729-0B68-4B77-AA0E-6295A6AC1814"), "iTXt" }, { mbi::guid_of("9DB3655B-2842-44B3-8067-12E9B375556A"), "cHRM" },
    { mbi::guid_of("C59A82DA-DB74-48A4-BD6A-B69C4931EF95"), "hIST" }, { mbi::guid_of("EB4349AB-B685-450F-91B5-E802E892536C"), "iCCP" },
    { mbi::guid_of("C115FD36-CC6F-4E3F-8363-524B87C6B0D9"), "sRGB" }, { mbi::guid_of("6B00AE2D-E24B-460A-98B6-878BD03072FD"), "tIME" },
};
static HRESULT map_guid(const GUID &id, UINT room, WCHAR *to, UINT *actual) {
    for (auto &s : short_names) if (s.id == id) return give_text(widen(s.name), room, to, actual);
    return WINCODEC_ERR_PROPERTYNOTFOUND;
}
static HRESULT map_name(const WCHAR *name, GUID *id) {
    if (!name || !id) return E_INVALIDARG;
    for (auto &s : short_names) if (same_text(name, widen(s.name).c_str())) { *id = s.id; return S_OK; }
    return WINCODEC_ERR_PROPERTYNOTFOUND;
}
static HRESULT map_schema(const GUID &, WCHAR *, UINT, WCHAR *, UINT *) { MISSING("WICMapSchemaToName"); return WINCODEC_ERR_PROPERTYNOTFOUND; }
static HRESULT match_content(const GUID &, const GUID *, IStream *, GUID *) { MISSING("WICMatchMetadataContent"); return WINCODEC_ERR_UNSUPPORTEDOPERATION; }
static HRESULT serialize_content(const GUID &, IUnknown *, DWORD, IStream *) { MISSING("WICSerializeMetadataContent"); return WINCODEC_ERR_UNSUPPORTEDOPERATION; }
static HRESULT content_size(const GUID &, IUnknown *, uint64_t *) { MISSING("WICGetMetadataContentSize"); return WINCODEC_ERR_UNSUPPORTEDOPERATION; }

// A method as a function.
template <auto M> struct Method;
template <class C, class R, class... A, R (C::*M)(A...)> struct Method<M> { static R call(C *self, A... a) { return (self->*M)(a...); } };
static HRESULT lock_pointer(IWICBitmapLock *l, UINT *size, BYTE **at) { return l->GetDataPointer(size, at); }
static HRESULT create_color_context(IWICImagingFactory *f, IWICColorContext **out) { return f->CreateColorContext(out); }
static HRESULT create_color_transform(IWICColorTransform **out) { if (!out) return E_INVALIDARG; *out = new_color_transform(); return S_OK; }
static HRESULT set_encoder_format(IWICBitmapSource *source, IWICPalette *palette, IWICBitmapFrameEncode *frame, IWICBitmapSource **out) {
    if (!source || !frame || !out) return E_INVALIDARG;
    *out = nullptr;
    GUID f;
    if (HRESULT r = source->GetPixelFormat(&f); r < 0) return r;
    if (HRESULT r = frame->SetPixelFormat(&f); r < 0) return r;
    if (palette) frame->SetPalette(palette);
    return converted(source, f, out);
}
#define PROXY(type, method) mbi::row(#type "_" #method "_Proxy", Method<&type::method>::call)

std::vector<mbi_module> wic_modules() {
    static const mbi_export exports[] = {
        MBI_EXPORT(WICCreateImagingFactory_Proxy, create_factory), MBI_EXPORT(DllGetClassObject, class_object), MBI_EXPORT(DllCanUnloadNow, can_unload), MBI_EXPORT(WICConvertBitmapSource, convert_source),
        MBI_EXPORT(WICCreateBitmapFromSection, bitmap_from_section), MBI_EXPORT(WICCreateBitmapFromSectionEx, bitmap_from_section_ex), MBI_EXPORT(WICMapGuidToShortName, map_guid), MBI_EXPORT(WICMapShortNameToGuid, map_name),
        MBI_EXPORT(WICMapSchemaToName, map_schema), MBI_EXPORT(WICMatchMetadataContent, match_content), MBI_EXPORT(WICSerializeMetadataContent, serialize_content), MBI_EXPORT(WICGetMetadataContentSize, content_size),
        MBI_EXPORT(WICCreateColorContext_Proxy, create_color_context), MBI_EXPORT(WICCreateColorTransform_Proxy, create_color_transform), MBI_EXPORT(WICSetEncoderFormat_Proxy, set_encoder_format),
        MBI_EXPORT(IWICBitmapLock_GetDataPointer_STA_Proxy, lock_pointer), mbi::row("IEnumString_Next_WIC_Proxy", Method<&IEnumString::Next>::call), mbi::row("IEnumString_Reset_WIC_Proxy", Method<&IEnumString::Reset>::call),
        PROXY(IPropertyBag2, Write), PROXY(IWICBitmapClipper, Initialize), PROXY(IWICBitmapCodecInfo, DoesSupportAnimation), PROXY(IWICBitmapCodecInfo, DoesSupportLossless), PROXY(IWICBitmapCodecInfo, DoesSupportMultiframe),
        PROXY(IWICBitmapCodecInfo, GetContainerFormat), PROXY(IWICBitmapCodecInfo, GetDeviceManufacturer), PROXY(IWICBitmapCodecInfo, GetDeviceModels), PROXY(IWICBitmapCodecInfo, GetFileExtensions), PROXY(IWICBitmapCodecInfo, GetMimeTypes),
        PROXY(IWICBitmapDecoder, CopyPalette), PROXY(IWICBitmapDecoder, GetColorContexts), PROXY(IWICBitmapDecoder, GetDecoderInfo), PROXY(IWICBitmapDecoder, GetFrameCount), PROXY(IWICBitmapDecoder, GetFrame),
        PROXY(IWICBitmapDecoder, GetMetadataQueryReader), PROXY(IWICBitmapDecoder, GetPreview), PROXY(IWICBitmapDecoder, GetThumbnail), PROXY(IWICBitmapEncoder, Commit), PROXY(IWICBitmapEncoder, CreateNewFrame),
        PROXY(IWICBitmapEncoder, GetEncoderInfo), PROXY(IWICBitmapEncoder, GetMetadataQueryWriter), PROXY(IWICBitmapEncoder, Initialize), PROXY(IWICBitmapEncoder, SetPalette), PROXY(IWICBitmapEncoder, SetThumbnail),
        PROXY(IWICBitmapFlipRotator, Initialize), PROXY(IWICBitmapFrameDecode, GetColorContexts), PROXY(IWICBitmapFrameDecode, GetMetadataQueryReader), PROXY(IWICBitmapFrameDecode, GetThumbnail),
        PROXY(IWICBitmapFrameEncode, Commit), PROXY(IWICBitmapFrameEncode, GetMetadataQueryWriter), PROXY(IWICBitmapFrameEncode, Initialize), PROXY(IWICBitmapFrameEncode, SetColorContexts), PROXY(IWICBitmapFrameEncode, SetResolution),
        PROXY(IWICBitmapFrameEncode, SetSize), PROXY(IWICBitmapFrameEncode, SetThumbnail), PROXY(IWICBitmapFrameEncode, WriteSource), PROXY(IWICBitmapLock, GetStride), PROXY(IWICBitmapScaler, Initialize),
        PROXY(IWICBitmapSource, CopyPalette), PROXY(IWICBitmapSource, CopyPixels), PROXY(IWICBitmapSource, GetPixelFormat), PROXY(IWICBitmapSource, GetResolution), PROXY(IWICBitmapSource, GetSize),
        PROXY(IWICBitmap, Lock), PROXY(IWICBitmap, SetPalette), PROXY(IWICBitmap, SetResolution), PROXY(IWICColorContext, InitializeFromMemory), PROXY(IWICComponentInfo, GetAuthor), PROXY(IWICComponentInfo, GetCLSID),
        PROXY(IWICComponentInfo, GetFriendlyName), PROXY(IWICComponentInfo, GetSpecVersion), PROXY(IWICComponentInfo, GetVersion), PROXY(IWICFastMetadataEncoder, Commit), PROXY(IWICFastMetadataEncoder, GetMetadataQueryWriter),
        PROXY(IWICFormatConverter, Initialize), PROXY(IWICImagingFactory, CreateBitmapClipper), PROXY(IWICImagingFactory, CreateBitmapFlipRotator), PROXY(IWICImagingFactory, CreateBitmapFromHBITMAP),
        PROXY(IWICImagingFactory, CreateBitmapFromHICON), PROXY(IWICImagingFactory, CreateBitmapFromMemory), PROXY(IWICImagingFactory, CreateBitmapFromSource), PROXY(IWICImagingFactory, CreateBitmapScaler),
        PROXY(IWICImagingFactory, CreateBitmap), PROXY(IWICImagingFactory, CreateComponentInfo), PROXY(IWICImagingFactory, CreateDecoderFromFileHandle), PROXY(IWICImagingFactory, CreateDecoderFromFilename),
        PROXY(IWICImagingFactory, CreateDecoderFromStream), PROXY(IWICImagingFactory, CreateEncoder), PROXY(IWICImagingFactory, CreateFastMetadataEncoderFromDecoder), PROXY(IWICImagingFactory, CreateFastMetadataEncoderFromFrameDecode),
        PROXY(IWICImagingFactory, CreateFormatConverter), PROXY(IWICImagingFactory, CreatePalette), PROXY(IWICImagingFactory, CreateQueryWriterFromReader), PROXY(IWICImagingFactory, CreateQueryWriter), PROXY(IWICImagingFactory, CreateStream),
        PROXY(IWICMetadataQueryReader, GetContainerFormat), PROXY(IWICMetadataQueryReader, GetEnumerator), PROXY(IWICMetadataQueryReader, GetLocation), PROXY(IWICMetadataQueryReader, GetMetadataByName),
        PROXY(IWICMetadataQueryWriter, RemoveMetadataByName), PROXY(IWICMetadataQueryWriter, SetMetadataByName), PROXY(IWICPalette, GetColorCount), PROXY(IWICPalette, GetColors), PROXY(IWICPalette, GetType),
        PROXY(IWICPalette, HasAlpha), PROXY(IWICPalette, InitializeCustom), PROXY(IWICPalette, InitializeFromBitmap), PROXY(IWICPalette, InitializeFromPalette), PROXY(IWICPalette, InitializePredefined),
        PROXY(IWICPixelFormatInfo, GetBitsPerPixel), PROXY(IWICPixelFormatInfo, GetChannelCount), PROXY(IWICPixelFormatInfo, GetChannelMask), PROXY(IWICStream, InitializeFromIStream), PROXY(IWICStream, InitializeFromMemory),
    };
    return { { "windowscodecs.dll", exports, sizeof exports / sizeof *exports, "10.0.19041.1" } };
}
std::vector<mbi_interface> wic_interfaces() {
    using mbi::interface;
    return { interface<IUnknown>, interface<IClassFactory>, interface<ISequentialStream>, interface<IStream>, interface<IPropertyBag2>, interface<IEnumUnknown>, interface<IEnumString>, interface<IWICPalette>, interface<IWICBitmapSource>,
        interface<IWICFormatConverter>, interface<IWICBitmapScaler>, interface<IWICBitmapClipper>, interface<IWICBitmapFlipRotator>, interface<IWICBitmapLock>, interface<IWICBitmap>, interface<IWICColorContext>, interface<IWICColorTransform>,
        interface<IWICFastMetadataEncoder>, interface<IWICStream>, interface<IWICMetadataQueryReader>, interface<IWICMetadataQueryWriter>, interface<IWICBitmapEncoder>, interface<IWICBitmapFrameEncode>, interface<IWICBitmapDecoder>,
        interface<IWICBitmapSourceTransform>, interface<IWICBitmapFrameDecode>, interface<IWICComponentInfo>, interface<IWICFormatConverterInfo>, interface<IWICBitmapCodecInfo>, interface<IWICBitmapEncoderInfo>, interface<IWICBitmapDecoderInfo>,
        interface<IWICPixelFormatInfo>, interface<IWICPixelFormatInfo2>, interface<IWICImagingFactory>, interface<IWICImagingFactory2>, interface<IWICImageEncoder> };
}
