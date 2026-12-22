// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// The flat API's images: making, loading and saving them, their properties, palettes and frames.
#include "codec.hpp"
#include "metafile.hpp"

// Making.
static Bitmap *new_bitmap(INT w, INT h, INT format) { return w > 0 && h > 0 && w <= 65535 && h <= 65535 && int64_t(w) * h * bits_of(format) / 8 < 0x7FFFFFFF ? new Bitmap(w, h, format) : nullptr; }
GDIP(GdipCreateBitmapFromScan0, INT w, INT h, INT stride, INT format, BYTE *bits, mbi::out<Bitmap *> out) {
    NEED(out);
    *out = nullptr;
    NEED(known_format(format) && w > 0 && h > 0);
    if (bits) {
        NEED(stride && !(stride & 3) && std::abs(int64_t(stride)) >= (int64_t(w) * bits_of(format) + 7) / 8);
        *out = new Bitmap(w, h, format, stride, bits);
        return Ok;
    }
    *out = new_bitmap(w, h, format);
    return *out ? Ok : InvalidParameter;
}
GDIP(GdipCreateBitmapFromGraphics, INT w, INT h, Graphics *g, mbi::out<Bitmap *> out) {
    NEED(good(g) && out);
    *out = new_bitmap(w, h, FormatPARGB);
    NEED(*out);
    (*out)->dpi_x = g->dpi_x; (*out)->dpi_y = g->dpi_y;
    return Ok;
}
template <class T> static Status from_file(const WCHAR *file, T **out, Status (*open)(Bytes, T *&), Status bad, Status missing) {
    NEED(file && out);
    *out = nullptr;
    Bytes b;
    if (read_file(file, b) != Ok) return missing;
    return open(std::move(b), *out) == Ok ? Ok : bad;
}
template <class T> static Status from_stream(IStream *s, T **out, Status (*open)(Bytes, T *&)) {
    NEED(s && out);
    *out = nullptr;
    Bytes b;
    return read_stream(s, b) && open(std::move(b), *out) == Ok ? Ok : InvalidParameter;
}
GDIP(GdipLoadImageFromFile, const WCHAR *f, mbi::out<Image *> out) { return from_file(f, out.to, open_image, OutOfMemory, FileNotFound); }
GDIP(GdipLoadImageFromFileICM, const WCHAR *f, mbi::out<Image *> out) { return from_file(f, out.to, open_image, OutOfMemory, FileNotFound); }
GDIP(GdipLoadImageFromStream, IStream *s, mbi::out<Image *> out) { return from_stream(s, out.to, open_image); }
GDIP(GdipLoadImageFromStreamICM, IStream *s, mbi::out<Image *> out) { return from_stream(s, out.to, open_image); }
// A metafile that a Bitmap is made of is drawn in it.
static Status any_bitmap(Bytes b, Bitmap *&out) {
    FileKind k = kind_of(b);
    if (k != FileEMF && k != FileWMF) return open_bitmap(std::move(b), out);
    std::unique_ptr<Metafile> f(metafile_from(std::move(b)));
    if (!f) return UnknownImageFormat;
    int w = std::clamp(int(std::ceil(f->bounds.Width)), 1, 8192), h = std::clamp(int(std::ceil(f->bounds.Height)), 1, 8192);
    Pixels p = rendered(*f, w, h);
    out = new Bitmap(w, h, FormatARGB, false);
    out->set(p);
    out->dpi_x = f->dpi_x; out->dpi_y = f->dpi_y;
    return Ok;
}
GDIP(GdipCreateBitmapFromFile, const WCHAR *f, mbi::out<Bitmap *> out) { return from_file(f, out.to, any_bitmap, InvalidParameter, InvalidParameter); }
GDIP(GdipCreateBitmapFromFileICM, const WCHAR *f, mbi::out<Bitmap *> out) { return from_file(f, out.to, any_bitmap, InvalidParameter, InvalidParameter); }
GDIP(GdipCreateBitmapFromStream, IStream *s, mbi::out<Bitmap *> out) { return from_stream(s, out.to, any_bitmap); }
GDIP(GdipCreateBitmapFromStreamICM, IStream *s, mbi::out<Bitmap *> out) { return from_stream(s, out.to, any_bitmap); }

static void about(Bitmap &to, const Bitmap &from) { to.dpi_x = from.dpi_x; to.dpi_y = from.dpi_y; to.palette = from.palette; to.palette_flags = from.palette_flags; to.raw = from.raw; to.flags = from.flags; to.properties = from.properties; }
static std::unique_ptr<Bitmap> copy_of(const Bitmap &b, const Box &part, INT format) {
    auto n = std::make_unique<Bitmap>(part.w(), part.h(), format, false);
    int bits = bits_of(format);
    if (format == b.format && !(part.l * bits & 7)) for (int y = 0; y < n->h; y++) memcpy(n->row(y), b.row(part.t + y) + part.l * bits / 8, size_t((int64_t(n->w) * bits + 7) / 8));
    else { if (format == b.format) n->palette = b.palette; n->set(b.pixels(part)); }
    n->dpi_x = b.dpi_x; n->dpi_y = b.dpi_y; n->properties = b.properties;
    if (format == b.format) { n->palette = b.palette; n->palette_flags = b.palette_flags; }
    n->raw = b.raw;
    n->flags = (b.flags & ~2u) | (n->alpha() ? 2 : 0);
    return n;
}
static Status clone_area(Bitmap *b, Box part, INT format, Bitmap **out) {
    NEED(bitmap_of(b) && out);
    if (!format) format = b->format;
    NEED(known_format(format));
    if (part.empty() || part.l < 0 || part.t < 0 || part.r > b->w || part.b > b->h) return OutOfMemory;
    std::lock_guard g(b->lock);
    if (b->busy) return ObjectBusy;
    *out = copy_of(*b, part, format).release();
    return Ok;
}
GDIP(GdipCloneBitmapArea, REAL x, REAL y, REAL w, REAL h, INT format, Bitmap *b, mbi::out<Bitmap *> out) { NEED(std::isfinite(x + y + w + h) && std::abs(x) + std::abs(y) + std::abs(w) + std::abs(h) < 1e6f); return clone_area(b, { int(x), int(y), int(x + w), int(y + h) }, format, out); }
GDIP(GdipCloneBitmapAreaI, INT x, INT y, INT w, INT h, INT format, Bitmap *b, mbi::out<Bitmap *> out) { NEED(std::abs(int64_t(x)) + std::abs(int64_t(y)) + std::abs(int64_t(w)) + std::abs(int64_t(h)) < 1000000); return clone_area(b, { x, y, x + w, y + h }, format, out); }
GDIP(GdipCloneImage, Image *i, mbi::out<Image *> out) {
    NEED(good(i) && out);
    if (auto *b = bitmap_of(i)) {
        std::lock_guard g(b->lock);
        if (b->busy) return ObjectBusy;
        auto n = copy_of(*b, { 0, 0, b->w, b->h }, b->format);
        about(*n, *b);
        // It has its frames too; what reads them is told apart by its own frame.
        n->picture = b->picture; n->frame = b->frame;
        *out = n.release();
        return Ok;
    }
    auto *f = metafile_of(i);
    if (f->recorder) return ObjectBusy;
    auto *n = metafile_from(f->bytes);
    if (!n) return GenericError;
    n->header = f->header; n->bounds = f->bounds; n->limit = f->limit; n->dpi_x = f->dpi_x; n->dpi_y = f->dpi_y;
    *out = n;
    return Ok;
}
GDIP(GdipDisposeImage, Image *i) { NEED(good(i)); if (auto *f = metafile_of(i)) if (auto r = f->recorder) abandon(*r); delete i; return Ok; }
GDIP(GdipImageForceValidation, Image *i) { NEED(good(i)); return Ok; }

GDIP(GdipBitmapGetPixel, Bitmap *b, INT x, INT y, ARGB *out) { NEED(bitmap_of(b) && out && x >= 0 && y >= 0 && x < b->w && y < b->h); std::lock_guard g(b->lock); if (b->busy) return WrongState; b->load(y, x, 1, out); return Ok; }
GDIP(GdipBitmapSetPixel, Bitmap *b, INT x, INT y, ARGB c) { NEED(bitmap_of(b) && x >= 0 && y >= 0 && x < b->w && y < b->h && !(b->format & FormatIndexed)); std::lock_guard g(b->lock); if (b->busy) return WrongState; b->store(y, x, 1, &c); return Ok; }
GDIP(GdipBitmapSetResolution, Bitmap *b, REAL x, REAL y) { NEED(bitmap_of(b) && x > 0 && y > 0); b->dpi_x = x; b->dpi_y = y; b->flags |= 0x1000; return Ok; }

// What an image is.
GDIP(GdipGetImageBounds, Image *i, RectF *r, INT *unit) { NEED(good(i) && r && unit); *unit = UnitPixel; if (auto *b = bitmap_of(i)) *r = { 0, 0, REAL(b->w), REAL(b->h) }; else *r = metafile_of(i)->bounds; return Ok; }
GDIP(GdipGetImageDimension, Image *i, REAL *w, REAL *h) {
    NEED(good(i) && w && h);
    if (auto *b = bitmap_of(i)) { *w = REAL(b->w); *h = REAL(b->h); return Ok; }
    // A metafile's is in hundredths of a millimeter.
    auto *f = metafile_of(i);
    *w = REAL(f->bounds.Width / f->dpi_x * 2540); *h = REAL(f->bounds.Height / f->dpi_y * 2540);
    return Ok;
}
GDIP(GdipGetImageType, Image *i, INT *out) { NEED(good(i) && out); *out = i->kind; return Ok; }
static UINT side(Image *i, bool tall) {
    if (auto *b = bitmap_of(i)) return UINT(tall ? b->h : b->w);
    auto *f = metafile_of(i);
    return UINT(std::max(0, as_int(std::floor((tall ? f->bounds.Height : f->bounds.Width) + 0.5f))));
}
GDIP(GdipGetImageWidth, Image *i, UINT *out) { NEED(good(i) && out); *out = side(i, false); return Ok; }
GDIP(GdipGetImageHeight, Image *i, UINT *out) { NEED(good(i) && out); *out = side(i, true); return Ok; }
GDIP(GdipGetImageHorizontalResolution, Image *i, REAL *out) { NEED(good(i) && out); *out = REAL(i->dpi_x); return Ok; }
GDIP(GdipGetImageVerticalResolution, Image *i, REAL *out) { NEED(good(i) && out); *out = REAL(i->dpi_y); return Ok; }
GDIP(GdipGetImageFlags, Image *i, UINT *out) { NEED(good(i) && out); *out = i->flags; return Ok; }
GDIP(GdipGetImageRawFormat, Image *i, GUID *out) { NEED(good(i) && out); *out = i->raw; return Ok; }
GDIP(GdipGetImagePixelFormat, Image *i, INT *out) { NEED(good(i) && out); auto *b = bitmap_of(i); *out = b ? b->format : INT(Format32); return Ok; }

static std::unique_ptr<Bitmap> thumbnail(Image &i, int w, int h) {
    auto n = std::make_unique<Bitmap>(w, h, FormatPARGB);
    auto *b = bitmap_of(&i);
    if (!b) { n->set(rendered(*metafile_of(&i), w, h)); return n; }
    std::lock_guard g(b->lock);
    n->dpi_x = b->dpi_x; n->dpi_y = b->dpi_y;
    n->set(resized(b->pixels(), w, h));
    return n;
}
GDIP(GdipGetImageThumbnail, Image *i, UINT w, UINT h, mbi::out<Image *> out, Abort, void *) {
    NEED(good(i) && out && w < 65536 && h < 65536);
    // The file's own, if it has one and no size is asked for; else 120 pixels on its longer side.
    if (!w && !h) {
        if (auto *p = property(*i, 0x501B)) { Bitmap *b = nullptr; if (open_bitmap(p->value, b) == Ok) { *out = b; return Ok; } }
        double x = side(i, false), y = side(i, true), k = 120 / std::max({ 1.0, x, y });
        w = UINT(std::clamp(x * k, 1.0, 65535.0)); h = UINT(std::clamp(y * k, 1.0, 65535.0));
    }
    if (!w) w = std::max(1u, side(i, false) * h / std::max(1u, side(i, true)));
    if (!h) h = std::max(1u, side(i, true) * w / std::max(1u, side(i, false)));
    *out = thumbnail(*i, int(w), int(h)).release();
    return Ok;
}

// Palettes.
GDIP(GdipGetImagePaletteSize, Image *i, INT *out) { NEED(good(i) && out); auto *b = bitmap_of(i); if (!b) return GenericError; *out = INT(8 + 4 * std::max<size_t>(1, b->palette.size())); return Ok; }
GDIP(GdipGetImagePalette, Image *i, ColorPalette *p, INT size) {
    NEED(good(i) && p && size > 0);
    auto *b = bitmap_of(i);
    if (!b) return NotImplemented;
    NEED(size_t(size) >= 8 + 4 * b->palette.size());
    p->Flags = b->palette_flags; p->Count = UINT(b->palette.size());
    std::copy(b->palette.begin(), b->palette.end(), p->Entries);
    return Ok;
}
GDIP(GdipSetImagePalette, Image *i, const ColorPalette *p) {
    NEED(bitmap_of(i) && p && p->Count > 0 && p->Count <= 256);
    auto *b = bitmap_of(i);
    b->palette.assign(p->Entries, p->Entries + p->Count);
    b->palette_flags = p->Flags;
    return Ok;
}

// Turning: b's quarter turns to the right by the lower bits, then a flip across.
void turn(Bitmap &b, INT how) {
    if (!(how & 7)) return;
    bool side = how & 1;
    Bitmap n(side ? b.h : b.w, side ? b.w : b.h, b.format);
    n.palette = b.palette; n.palette_flags = b.palette_flags;
    int bits = bits_of(b.format);
    size_t each = size_t(bits / 8);
    for (int y = 0; y < b.h; y++) {
        const BYTE *from = b.row(y);
        for (int x = 0; x < b.w; x++) {
            int u, v;
            switch (how & 3) {
                case 0: u = x; v = y; break;
                case 1: u = b.h - 1 - y; v = x; break;
                case 2: u = b.w - 1 - x; v = b.h - 1 - y; break;
                default: u = y; v = b.w - 1 - x; break;
            }
            if (how & 4) u = n.w - 1 - u;
            BYTE *to = n.row(v);
            if (each) memcpy(to + size_t(u) * each, from + size_t(x) * each, each);
            else { int mask = (1 << bits) - 1, value = from[x * bits / 8] >> (8 - bits - x * bits % 8) & mask; to[u * bits / 8] |= BYTE(value << (8 - bits - u * bits % 8)); }
        }
    }
    b.replace(n);
    if (side) std::swap(b.dpi_x, b.dpi_y);
}
GDIP(GdipImageRotateFlip, Image *i, INT how) {
    NEED(good(i) && how >= 0 && how < 8);
    auto *b = bitmap_of(i);
    if (!b) return NotImplemented;
    std::lock_guard g(b->lock);
    if (b->busy) return ObjectBusy;
    turn(*b, how);
    return Ok;
}

// Frames.
GDIP(GdipImageGetFrameDimensionsCount, Image *i, UINT *out) { NEED(good(i) && out); *out = 1; return Ok; }
GDIP(GdipImageGetFrameDimensionsList, Image *i, GUID *to, UINT n) { NEED(good(i) && to && n == 1); auto *b = bitmap_of(i); *to = b && b->picture ? b->picture->dimension : DIMENSION_PAGE; return Ok; }
GDIP(GdipImageGetFrameCount, Image *i, const GUID *dimension, UINT *out) {
    NEED(good(i) && out);
    auto *b = bitmap_of(i);
    if (b && b->picture && dimension && !(*dimension == b->picture->dimension)) { NEED(*dimension == DIMENSION_PAGE || *dimension == DIMENSION_TIME || *dimension == DIMENSION_RESOLUTION); *out = 1; return b->picture->frames > 1 ? Win32Error : Ok; }
    *out = b && b->picture ? b->picture->frames : 1;
    return Ok;
}
GDIP(GdipImageSelectActiveFrame, Image *i, const GUID *dimension, UINT frame) {
    NEED(good(i) && dimension);
    auto *b = bitmap_of(i);
    if (!b) return Ok;
    std::lock_guard g(b->lock);
    if (b->busy) return ObjectBusy;
    if (!b->picture) return frame ? Win32Error : Ok;
    if (frame >= b->picture->frames) return Win32Error;
    NEED(*dimension == b->picture->dimension || !frame);
    if (frame != b->frame) reload(*b, frame);
    return Ok;
}

// Properties.
static size_t item_size() { return size_in_program<PropertyItem>(16); }
GDIP(GdipGetPropertyCount, Image *i, UINT *out) { NEED(good(i) && out); *out = UINT(i->properties.size()); return Ok; }
GDIP(GdipGetPropertyIdList, Image *i, UINT n, ULONG *to) { NEED(good(i) && to && n == i->properties.size()); for (auto &p : i->properties) *to++ = p.id; return Ok; }
GDIP(GdipGetPropertyItemSize, Image *i, ULONG id, UINT *out) { NEED(good(i) && out); auto *p = property(*i, id); *out = p ? UINT(item_size() + p->value.size()) : 0; return p ? Ok : PropertyNotFound; }
GDIP(GdipGetPropertyItem, Image *i, ULONG id, UINT size, void *out) {
    NEED(good(i) && out);
    auto *p = property(*i, id);
    if (!p) return PropertyNotFound;
    NEED(size == item_size() + p->value.size());
    auto *v = static_cast<BYTE *>(out) + item_size();
    put_structure(PropertyItem{ id, ULONG(p->value.size()), p->type, p->value.empty() ? nullptr : v }, out);
    memcpy(v, p->value.data(), p->value.size());
    return Ok;
}
static UINT properties_size(const Image &i) { size_t n = i.properties.size() * item_size(); for (auto &p : i.properties) n += p.value.size(); return UINT(n); }
GDIP(GdipGetPropertySize, Image *i, UINT *size, UINT *n) { NEED(good(i) && size && n); *size = properties_size(*i); *n = UINT(i->properties.size()); return Ok; }
GDIP(GdipGetAllPropertyItems, Image *i, UINT size, UINT n, void *out) {
    NEED(good(i) && out && n == i->properties.size() && size == properties_size(*i));
    auto *at = static_cast<BYTE *>(out), *v = at + n * item_size();
    for (auto &p : i->properties) { put_structure(PropertyItem{ p.id, ULONG(p.value.size()), p.type, p.value.empty() ? nullptr : v }, at); at += item_size(); memcpy(v, p.value.data(), p.value.size()); v += p.value.size(); }
    return Ok;
}
GDIP(GdipRemovePropertyItem, Image *i, ULONG id) { NEED(good(i)); auto &v = i->properties; auto p = std::find_if(v.begin(), v.end(), [&](auto &p) { return p.id == id; }); if (p == v.end()) return PropertyNotFound; v.erase(p); return Ok; }
GDIP(GdipSetPropertyItem, Image *i, const PropertyItem *p) { NEED(good(i) && p && (p->value || !p->length)); if (!bitmap_of(i)) return PropertyNotSupported; set_property(*i, p->id, p->type, p->value, p->length); return Ok; }

// Encoders and decoders.
struct Codec { FileKind kind; const char *name, *extensions, *mime; int count, size; const char *pattern, *mask; };
static constexpr Codec CODECS[] = {
    { FileBMP, "BMP", "*.BMP;*.DIB;*.RLE", "image/bmp", 1, 2, "BM", "\xFF\xFF" },
    { FileJPEG, "JPEG", "*.JPG;*.JPEG;*.JPE;*.JFIF", "image/jpeg", 1, 2, "\xFF\xD8", "\xFF\xFF" },
    { FileGIF, "GIF", "*.GIF", "image/gif", 2, 6, "GIF89aGIF87a", "\xFF\xFF\xFF\xFF\xFF\xFF\xFF\xFF\xFF\xFF\xFF\xFF" },
    { FileEMF, "EMF", "*.EMF", "image/x-emf", 1, 44, "\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0 EMF", "\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0\xFF\xFF\xFF\xFF" },
    { FileWMF, "WMF", "*.WMF", "image/x-wmf", 1, 4, "\xD7\xCD\xC6\x9A", "\xFF\xFF\xFF\xFF" },
    { FileTIFF, "TIFF", "*.TIF;*.TIFF", "image/tiff", 2, 2, "IIMM", "\xFF\xFF\xFF\xFF" },
    { FilePNG, "PNG", "*.PNG", "image/png", 1, 8, "\x89PNG\r\n\x1A\n", "\xFF\xFF\xFF\xFF\xFF\xFF\xFF\xFF" },
    { FileICO, "ICO", "*.ICO", "image/x-icon", 1, 4, "\0\0\1\0", "\xFF\xFF\xFF\xFF" },
};
static bool encodes(FileKind k) { return k == FileBMP || k == FileJPEG || k == FileGIF || k == FileTIFF || k == FilePNG; }
static GUID codec_id(FileKind k) { GUID g = mbi::guid_of("557CF400-1A04-11D3-9A73-0000F81EF32E"); g.a += uint32_t(k); return g; }
static Status codec_list(bool encoders, UINT *n, UINT *size, void *to, UINT room) {
    UINT count = 0;
    size_t need = 0;
    auto texts = [&](const Codec &c) {
        std::string name = c.name;
        return std::array<std::u16string, 4>{ widen("Built-in " + name + " Codec"), widen(name), widen(c.extensions), widen(c.mime) };
    };
    for (auto &c : CODECS) if (!encoders || encodes(c.kind)) { count++; need += size_in_program<CodecInfo>(76) + size_t(2 * c.count * c.size); for (auto &t : texts(c)) need += (t.size() + 1) * 2; }
    if (!to) { *n = count; *size = UINT(need); return Ok; }
    NEED(*n == count && room == need);
    auto *next = static_cast<BYTE *>(to), *at = next + count * size_in_program<CodecInfo>(76);
    for (auto &c : CODECS) if (!encoders || encodes(c.kind)) {
        CodecInfo i{};
        i.codec = codec_id(c.kind); i.format = raw_format(c.kind);
        auto t = texts(c);
        const WCHAR **places[] = { &i.name, &i.description, &i.extensions, &i.mime };
        for (size_t k = 0; k < 4; k++) { size_t bytes = (t[k].size() + 1) * 2; memcpy(at, t[k].c_str(), bytes); *places[k] = reinterpret_cast<const WCHAR *>(at); at += bytes; }
        bool vector = c.kind == FileEMF || c.kind == FileWMF;
        i.flags = 0x10000 | (encoders ? 1 : 0) | (encoders ? 0 : 2) | (vector ? 8 : 4);
        i.version = 1; i.count = DWORD(c.count); i.size = DWORD(c.size);
        size_t bytes = size_t(c.count * c.size);
        memcpy(at, c.pattern, bytes); i.pattern = at; at += bytes;
        memcpy(at, c.mask, bytes); i.mask = at; at += bytes;
        put_structure(i, next);
        next += size_in_program<CodecInfo>(76);
    }
    return Ok;
}
GDIP(GdipGetImageDecodersSize, UINT *n, UINT *size) { NEED(n && size); return codec_list(false, n, size, nullptr, 0); }
GDIP(GdipGetImageDecoders, UINT n, UINT size, void *to) { NEED(to); return codec_list(false, &n, &size, to, size); }
GDIP(GdipGetImageEncodersSize, UINT *n, UINT *size) { NEED(n && size); return codec_list(true, n, size, nullptr, 0); }
GDIP(GdipGetImageEncoders, UINT n, UINT size, void *to) { NEED(to); return codec_list(true, &n, &size, to, size); }
static FileKind encoder(const GUID *id) { for (auto &c : CODECS) if (id && *id == codec_id(c.kind)) return c.kind; return FileUnknown; }

struct ParameterList { std::vector<EncoderParameter> all; std::vector<std::vector<uint32_t>> values; };
static ParameterList parameters(FileKind k) {
    ParameterList l;
    auto add = [&](const char *id, ULONG count, ULONG type, std::vector<uint32_t> v) { l.all.push_back({ mbi::guid_of(id), count, type, nullptr }); l.values.push_back(std::move(v)); };
    if (k == FileJPEG) {
        add("8D0EB2D1-A58E-4EA8-AA14-108074B7B6F9", 5, 4, { 13, 14, 15, 16, 17 });
        add("1D5BE4B5-FA4A-452D-9CDD-5DB35105E7EB", 1, 6, { 0, 100 });
        add("EDB33BCE-0266-4A77-B904-27216099E717", 0, 3, {});
        add("F2E455DC-09B3-4316-8260-676ADA32481C", 0, 3, {});
    } else if (k == FileTIFF) {
        add("E09D739D-CCD4-44EE-8EBA-3FBF8BE4FC58", 5, 4, { 2, 3, 4, 5, 6 });
        add("66087055-AD66-4C7C-9A18-38A2310B8337", 5, 4, { 1, 4, 8, 24, 32 });
        add("292266FC-AC40-47BF-8CFC-A85B89A655DE", 1, 4, { 18 });
    }
    return l;
}
GDIP(GdipGetEncoderParameterListSize, Image *i, const GUID *codec, UINT *size) {
    NEED(good(i) && codec && size);
    *size = 0;
    FileKind k = encoder(codec);
    if (!encodes(k)) return FileNotFound;
    auto l = parameters(k);
    if (l.all.empty()) return NotImplemented;
    *size = UINT(parameters_size(l.all.size()));
    for (auto &v : l.values) *size += UINT(4 * v.size());
    return Ok;
}
GDIP(GdipGetEncoderParameterList, Image *i, const GUID *codec, UINT size, EncoderParameters *to) {
    NEED(good(i) && codec && to);
    auto l = parameters(encoder(codec));
    if (l.all.empty()) return NotImplemented;
    size_t need = parameters_size(l.all.size());
    for (auto &v : l.values) need += 4 * v.size();
    NEED(size == need);
    to->count = UINT(l.all.size());
    auto *at = reinterpret_cast<BYTE *>(to) + parameters_size(l.all.size());
    for (size_t k = 0; k < l.all.size(); k++) { EncoderParameter e = l.all[k]; e.value = l.values[k].empty() ? nullptr : at; memcpy(reinterpret_cast<BYTE *>(to) + parameters_size(k), &e, host->narrow ? 28 : 32); memcpy(at, l.values[k].data(), 4 * l.values[k].size()); at += 4 * l.values[k].size(); }
    return Ok;
}

// Saving.
static std::shared_ptr<Bitmap> shot(Image &i) {
    if (auto *b = bitmap_of(&i)) { std::lock_guard g(b->lock); std::shared_ptr<Bitmap> n = copy_of(*b, { 0, 0, b->w, b->h }, b->format); about(*n, *b); return n; }
    auto &f = *metafile_of(&i);
    int w = std::clamp(int(side(&i, false)), 1, 8192), h = std::clamp(int(side(&i, true)), 1, 8192);
    auto n = std::make_shared<Bitmap>(w, h, FormatARGB);
    n->set(rendered(f, w, h));
    n->dpi_x = f.dpi_x; n->dpi_y = f.dpi_y;
    return n;
}
static Status save(Image *i, const WCHAR *file, IStream *stream, const GUID *codec, const EncoderParameters *p) {
    NEED(good(i) && (file || stream) && codec);
    FileKind k = encoder(codec);
    if (!encodes(k)) return FileNotFound;
    if (auto *b = bitmap_of(i); b && b->busy) return WrongState;
    auto e = std::make_shared<Encoding>();
    e->kind = k;
    if (file) e->file = file; else e->stream = Ref<IStream>::share(stream);
    e->pages.push_back({ shot(*i), Options(p) });
    e->open = true;
    if (e->pages[0].o.flag == 18 && (k == FileTIFF || k == FileGIF)) {
        // More frames follow, and the file is written when the last is there.
        if (auto *b = bitmap_of(i)) { if (b->saving) b->saving->finish(); b->saving = e; return Ok; }
    }
    return e->finish();
}
GDIP(GdipSaveImageToFile, Image *i, const WCHAR *file, const GUID *codec, const EncoderParameters *p) { return save(i, file, nullptr, codec, p); }
GDIP(GdipSaveImageToStream, Image *i, IStream *s, const GUID *codec, const EncoderParameters *p) { return save(i, nullptr, s, codec, p); }
static Status save_more(Image *to, Image *from, const EncoderParameters *p) {
    auto *b = bitmap_of(to);
    NEED(b && good(from) && p);
    Options o(p);
    if (!b->saving) return GenericError;
    if (o.flag == 20) { auto e = std::exchange(b->saving, nullptr); return e->finish(); }
    if (!o.compression) o.compression = b->saving->pages.back().o.compression;
    // The first frame may have been changed or its next chosen: what is added is as it is now.
    b->saving->pages.push_back({ shot(*from), o });
    if (o.flag == 19) { auto e = std::exchange(b->saving, nullptr); return e->finish(); }
    return Ok;
}
GDIP(GdipSaveAdd, Image *i, const EncoderParameters *p) { return save_more(i, i, p); }
GDIP(GdipSaveAddImage, Image *i, Image *more, const EncoderParameters *p) { return save_more(i, more, p); }
GDIP(GdipFindFirstImageItem, Image *, void *) { return not_done("GdipFindFirstImageItem"); }
GDIP(GdipFindNextImageItem, Image *, void *) { return not_done("GdipFindNextImageItem"); }
GDIP(GdipGetImageItemData, Image *, void *) { return not_done("GdipGetImageItemData"); }

// Cached bitmaps: the pixels as they go to a device.
struct CachedBitmap { uint32_t tag = 0x43616368; std::unique_ptr<Bitmap> b; };
GDIP(GdipCreateCachedBitmap, Bitmap *b, Graphics *g, mbi::out<CachedBitmap *> out) {
    NEED(bitmap_of(b) && good(g) && out);
    std::lock_guard l(b->lock);
    auto *c = new CachedBitmap;
    c->b = std::make_unique<Bitmap>(b->w, b->h, FormatPARGB, false);
    c->b->set(b->pixels());
    *out = c;
    return Ok;
}
GDIP(GdipDeleteCachedBitmap, CachedBitmap *c) { NEED(good(c, 0x43616368)); c->tag = 0; delete c; return Ok; }
GDIP(GdipDrawCachedBitmap, Graphics *g, CachedBitmap *c, INT x, INT y) {
    NEED(good(g) && good(c, 0x43616368));
    if (g->busy) return ObjectBusy;
    // Only a translation is allowed.
    auto w = g->world();
    if (std::abs(w.a - 1) > 1e-5 || std::abs(w.d - 1) > 1e-5 || !w.straight()) return WrongState;
    State keep = g->s;
    g->s.interpolation = 5;
    PointF to[3] = { { REAL(x), REAL(y) }, { REAL(x + c->b->w), REAL(y) }, { REAL(x), REAL(y + c->b->h) } };
    Status s = draw_image(*g, *c->b, to, { 0, 0, REAL(c->b->w), REAL(c->b->h) }, UnitPixel, nullptr, nullptr, nullptr, nullptr);
    g->s = keep;
    return s;
}
