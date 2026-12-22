// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// gdiplus.dll's flat API: the types and objects that its parts share. Names, values and layouts are from Microsoft's
// documentation of GDI+ and from [MS-EMFPLUS].
//
// How drawing goes: a shape becomes polygons in the device's space (geometry.cpp, stroke.cpp), those become either
// whole pixels or a mask that Core Graphics makes (raster.cpp), a brush gives the colour of each pixel of a row
// (brush.cpp, resample.cpp), and compose.cpp puts that on the target in the target's own pixel format. In the device's
// space here a pixel's middle is at .5: GDI+'s default, where the middle is at the whole number, is a move by half a
// pixel, see Graphics::device().
#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <functional>
#include <map>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <vector>
#include <CoreFoundation/CoreFoundation.h>
#include <CoreGraphics/CoreGraphics.h>
#include <CoreText/CoreText.h>
#include "../common/windows.hpp"

enum Status : int32_t { Ok, GenericError, InvalidParameter, OutOfMemory, ObjectBusy, InsufficientBuffer, NotImplemented, Win32Error, WrongState, Aborted,
    FileNotFound, ValueOverflow, AccessDenied, UnknownImageFormat, FontFamilyNotFound, FontStyleNotFound, NotTrueTypeFont, UnsupportedGdiplusVersion,
    GdiplusNotInitialized, PropertyNotFound, PropertyNotSupported, ProfileNotFound };
using ARGB = uint32_t;
using REAL = float;
using INT = int32_t;

// The program has GDI+'s objects as addresses that only the bridge looks behind, which makes them handles in 32-bit programs.
#define GDIP_OBJECT(type) struct type; template <> inline constexpr bool mbi::is_handle<type *> = true; template <> inline constexpr bool mbi::is_handle<const type *> = true;
GDIP_OBJECT(Path) GDIP_OBJECT(PathIterator) GDIP_OBJECT(Region) GDIP_OBJECT(Matrix) GDIP_OBJECT(Image) GDIP_OBJECT(Bitmap) GDIP_OBJECT(Metafile) GDIP_OBJECT(CachedBitmap)
GDIP_OBJECT(ImageAttributes) GDIP_OBJECT(Brush) GDIP_OBJECT(Pen) GDIP_OBJECT(CustomCap) GDIP_OBJECT(Graphics) GDIP_OBJECT(Effect)
GDIP_OBJECT(Font) GDIP_OBJECT(FamilyHandle) GDIP_OBJECT(Collection) GDIP_OBJECT(StringFormat)

enum : INT { UnitWorld, UnitDisplay, UnitPixel, UnitPoint, UnitInch, UnitDocument, UnitMillimeter };
enum : INT { FillAlternate, FillWinding };
enum : INT { WrapTile, WrapTileFlipX, WrapTileFlipY, WrapTileFlipXY, WrapClamp };
enum : INT { CombineReplace, CombineIntersect, CombineUnion, CombineXor, CombineExclude, CombineComplement };
enum : BYTE { PointStart = 0, PointLine = 1, PointBezier = 3, PointKind = 7, PointDash = 0x10, PointMarker = 0x20, PointClose = 0x80 };
enum : INT { CapFlat = 0, CapSquare = 1, CapRound = 2, CapTriangle = 3, CapNoAnchor = 0x10, CapSquareAnchor = 0x11, CapRoundAnchor = 0x12, CapDiamondAnchor = 0x13, CapArrowAnchor = 0x14, CapCustom = 0xFF };
enum : INT { JoinMiter, JoinBevel, JoinRound, JoinMiterClipped };
enum : INT { DashSolid, DashDash, DashDot, DashDashDot, DashDashDotDot, DashCustom };
enum : INT { BrushSolid, BrushHatch, BrushTexture, BrushPathGradient, BrushLinearGradient };
enum : INT { StyleBold = 1, StyleItalic = 2, StyleUnderline = 4, StyleStrikeout = 8 };

// Pixel formats: an index, the bits of a pixel, and what is in one.
enum : INT { FormatIndexed = 0x10000, FormatGDI = 0x20000, FormatAlpha = 0x40000, FormatPAlpha = 0x80000, FormatExtended = 0x100000, FormatCanonical = 0x200000 };
enum : INT { Format1 = 0x30101, Format4 = 0x30402, Format8 = 0x30803, FormatGray16 = 0x101004, Format555 = 0x21005, Format565 = 0x21006, Format1555 = 0x61007, Format24 = 0x21808,
    Format32 = 0x22009, FormatARGB = 0x26200A, FormatPARGB = 0xE200B, Format48 = 0x10300C, Format64 = 0x34400D, FormatP64 = 0x1C400E, FormatCMYK = 0x200F };
inline int bits_of(INT format) { return format >> 8 & 0xFF; }
inline int stride_of(int width, INT format) { return int((int64_t(width) * bits_of(format) + 31) / 32 * 4); }
bool known_format(INT format);

struct PointF { REAL X, Y; friend bool operator==(PointF a, PointF b) { return a.X == b.X && a.Y == b.Y; } };
struct PointI { INT X, Y; };
struct SizeF { REAL Width, Height; };
struct RectF { REAL X, Y, Width, Height; REAL right() const { return X + Width; } REAL bottom() const { return Y + Height; } };
struct RectI { INT X, Y, Width, Height; };
inline RectF real(const RectI &r) { return { REAL(r.X), REAL(r.Y), REAL(r.Width), REAL(r.Height) }; }
std::vector<PointF> real(const PointI *p, INT n);
inline INT whole(REAL v) { return v >= 2147483520.f ? 0x7FFFFFFF : v <= -2147483648.f ? INT(0x80000000) : INT(std::floor(double(v) + 0.5)); }
inline int as_int(double v) { return v != v ? 0 : int(std::clamp(v, -1e9, 1e9)); }

struct Pt { double x, y; };
inline Pt operator+(Pt a, Pt b) { return { a.x + b.x, a.y + b.y }; }
inline Pt operator-(Pt a, Pt b) { return { a.x - b.x, a.y - b.y }; }
inline Pt operator*(Pt a, double k) { return { a.x * k, a.y * k }; }
inline double dot(Pt a, Pt b) { return a.x * b.x + a.y * b.y; }
inline double cross(Pt a, Pt b) { return a.x * b.y - a.y * b.x; }
inline double length(Pt a) { return std::hypot(a.x, a.y); }
inline Pt pt(PointF p) { return { p.X, p.Y }; }
inline PointF pf(Pt p) { return { REAL(p.x), REAL(p.y) }; }

// x' = a x + c y + e, y' = b x + d y + f: GDI+'s six elements in their order.
struct Xform {
    double a = 1, b = 0, c = 0, d = 1, e = 0, f = 0;
    Pt operator()(Pt p) const { return { a * p.x + c * p.y + e, b * p.x + d * p.y + f }; }
    Pt vector(Pt p) const { return { a * p.x + c * p.y, b * p.x + d * p.y }; }
    double det() const { return a * d - b * c; }
    bool identity() const { return a == 1 && b == 0 && c == 0 && d == 1 && e == 0 && f == 0; }
    bool straight() const { return std::abs(b) < 1e-9 && std::abs(c) < 1e-9; }
    bool invertible() const { return std::isfinite(det()) && std::abs(det()) > 1e-12; }
    Xform inverse() const { double k = 1 / det(); return { d * k, -b * k, -c * k, a * k, (c * f - d * e) * k, (b * e - a * f) * k }; }
    CGAffineTransform cg() const { return { a, b, c, d, e, f }; }
};
// First `x`, then `y`.
inline Xform then(const Xform &x, const Xform &y) {
    return { x.a * y.a + x.b * y.c, x.a * y.b + x.b * y.d, x.c * y.a + x.d * y.c, x.c * y.b + x.d * y.d, x.e * y.a + x.f * y.c + y.e, x.e * y.b + x.f * y.d + y.f };
}
inline Xform moved(double x, double y) { return { 1, 0, 0, 1, x, y }; }
inline Xform scaled(double x, double y) { return { x, 0, 0, y, 0, 0 }; }
Xform turned(double degrees);
// Multiplies as MatrixOrder says: 0 before what is there, 1 after it.
inline void put(Xform &m, const Xform &by, INT order) { m = order ? then(m, by) : then(by, m); }

struct Box { int l = 0, t = 0, r = 0, b = 0; bool empty() const { return l >= r || t >= b; } int w() const { return r - l; } int h() const { return b - t; }
    Box operator&(const Box &o) const { return { std::max(l, o.l), std::max(t, o.t), std::min(r, o.r), std::min(b, o.b) }; } };
constexpr int FARTHEST = 1 << 22;            // GDI+'s infinity
constexpr Box EVERYWHERE{ -FARTHEST, -FARTHEST, FARTHEST, FARTHEST };

// Whole pixels: bands of rows, each with the same pairs of x, in order.
struct Scans {
    struct Band { int t, b; std::vector<int> x; };
    std::vector<Band> bands;
    static Scans of(const Box &b) { Scans s; if (!b.empty()) s.bands.push_back({ b.t, b.b, { b.l, b.r } }); return s; }
    bool empty() const { return bands.empty(); }
    Box bounds() const;
    std::vector<Box> boxes() const;
    void add(int t, int b, std::vector<int> x);         // below what is there
    bool has(int x, int y) const;
    bool operator==(const Scans &o) const;
    const Band *at(int y) const;
};
Scans combine(const Scans &a, const Scans &b, INT how);

// Polygons of the device's space, each closed.
struct Shape {
    std::vector<std::vector<Pt>> polygons;
    bool winding = false;
    void add(std::vector<Pt> p) { if (p.size() > 2) polygons.push_back(std::move(p)); }
    void clear() { polygons.clear(); }
};
Scans scan(const Shape &s, const Box &within);
// How much of each pixel a shape covers.
struct Mask { Box box; std::vector<uint8_t> a; const uint8_t *row(int y) const { return a.data() + size_t(y - box.t) * size_t(box.w()); } uint8_t *row(int y) { return a.data() + size_t(y - box.t) * size_t(box.w()); } };
Mask cover(const Shape &s, const Box &within);
bool inside(const Shape &s, Pt p);
Box bounds_of(const Shape &s);

struct CustomCap;
struct Pen;
struct Path {
    uint32_t tag = 0x50617468;
    INT fill = FillAlternate;
    std::vector<PointF> points;
    std::vector<BYTE> types;
    bool open = false;                  // whether the next segment goes on with the last figure

    void start(PointF p) { points.push_back(p); types.push_back(PointStart); open = true; }
    void line(PointF p);                // from where the figure is, or starts one
    void bezier(PointF b, PointF c, PointF d);
    void close();
    void lines(const PointF *p, size_t n);
    void polygon(const PointF *p, size_t n);
    void rect(const RectF &r);
    void ellipse(const RectF &r);
    void arc(const RectF &r, double start, double sweep);
    void pie(const RectF &r, double start, double sweep);
    void curve(const PointF *p, size_t n, size_t from, size_t segments, double tension);
    void closed_curve(const PointF *p, size_t n, double tension);
    void add(const Path &o, bool connect);
    void transform(const Xform &m);
};
struct Figure { std::vector<Pt> points; bool closed = false; };
std::vector<Figure> flatten(const Path &p, const Xform &m, double flatness = 0.1);
Shape shape_of(const Path &p, const Xform &m, double flatness = 0.1);
Path path_of(const Shape &s);
Path outline_of(const Shape &s);
RectF bounds_of(const Path &p, const Xform &m);

// A stroke's polygons. `m` leads from the path's space to the device's; `unit` is how long the pen's unit is there, for a
// pen that isn't in world units.
struct StrokeTo { Xform m; double dpi_x = 96, dpi_y = 96; double page = 1; bool least = true; };
Shape stroke(const Path &p, const Pen &pen, const StrokeTo &to);
// The pixels of a line one pixel wide, both its ends among them, or false if the pen isn't that thin.
bool thin(const Path &p, const Pen &pen, const StrokeTo &to, const Box &within, Scans &out);

// The clip or a program's region: rectangles and paths, and how they are put together.
struct Node {
    enum Kind : uint32_t { And = 1, Or = 2, Xor = 3, Exclude = 4, Complement = 5, Rect = 0x10000000, OfPath = 0x10000001, Empty = 0x10000002, Infinite = 0x10000003 } kind = Infinite;
    RectF rect{};
    Path path;
    std::shared_ptr<const Node> a, b;
};
using NodeRef = std::shared_ptr<const Node>;
struct Region {
    uint32_t tag = 0x5267696F;
    NodeRef root = infinite();
    static NodeRef infinite();
    static NodeRef nothing();
    static NodeRef of(const RectF &r);
    static NodeRef of(const Path &p);
    void combine(NodeRef other, INT how);
    void transform(const Xform &m);
    bool everywhere() const { return root->kind == Node::Infinite; }
    Scans scans(const Xform &m, const Box &within) const;
    RectF bounds(const Xform &m) const;
    std::vector<uint8_t> data() const;
    static bool read(const uint8_t *&p, const uint8_t *end, NodeRef &out, int depth = 0);
};
NodeRef region_from_scans(const Scans &s);

struct Matrix { uint32_t tag = 0x4D617472; Xform m; };

struct ColorMatrix { REAL m[5][5]; };
struct ImageAttributes {
    uint32_t tag = 0x41747472;
    struct Part {
        bool set = false, none = false;
        std::optional<ColorMatrix> color, gray;
        INT flags = 0;
        std::optional<REAL> gamma, threshold;
        std::optional<std::pair<ARGB, ARGB>> keys;
        std::vector<std::pair<ARGB, ARGB>> remap;
        INT channel = -1;
    } parts[5];
    INT wrap = WrapClamp;
    ARGB outside = 0;
    bool clamp = false;
    const Part &part(INT which) const { return which > 0 && which < 5 && (parts[which].set) ? parts[which] : parts[0]; }
    bool changes(INT which) const { auto &p = part(which); return !p.none && (p.color || p.gamma || p.threshold || p.keys || !p.remap.empty() || p.channel >= 0); }
    void apply(INT which, ARGB *pixels, size_t n) const;
};

// An image's pixels without alpha in them (32 bits, not premultiplied), as drawing and the codecs use them.
struct Pixels { int w = 0, h = 0; std::vector<ARGB> at; bool opaque = false; ARGB *row(int y) { return at.data() + size_t(y) * size_t(w); } const ARGB *row(int y) const { return at.data() + size_t(y) * size_t(w); } };

struct Property { uint32_t id; uint16_t type; std::vector<uint8_t> value; };
struct Picture;                         // codec.cpp: a file's frames
struct Graphics;
struct Encoding;
enum : INT { ImageUnknown, ImageBitmap, ImageMetafile };
struct Image {
    uint32_t tag = 0x496D6167;
    INT kind;
    GUID raw{};
    double dpi_x = 96, dpi_y = 96;
    UINT flags = 0;
    std::vector<Property> properties;
    explicit Image(INT kind) : kind(kind) {}
    virtual ~Image() { tag = 0; }
};
struct ColorPalette { UINT Flags, Count; ARGB Entries[1]; };
struct BitmapData { UINT Width, Height; INT Stride, PixelFormat; BYTE *Scan0; uintptr_t Reserved; };
MBI_STRUCTURE(BitmapData, "Width:u32 Height:u32 Stride:i32 PixelFormat:i32 Scan0:ptr Reserved:size")
struct PathData { INT Count; PointF *Points; BYTE *Types; };
MBI_STRUCTURE(PathData, "Count:i32 Points:ptr Types:ptr")
struct PropertyItem { ULONG id, length; WORD type; void *value; };
MBI_STRUCTURE(PropertyItem, "id:u32 length:u32 type:u16 value:ptr")
static_assert(sizeof(PropertyItem) == 24);
struct CodecInfo { GUID codec, format; const WCHAR *name, *dll, *description, *extensions, *mime; DWORD flags, version, count, size; const BYTE *pattern, *mask; };
MBI_STRUCTURE(CodecInfo, "ids:u32*8 name:ptr dll:ptr description:ptr extensions:ptr mime:ptr flags:u32 version:u32 count:u32 size:u32 pattern:ptr mask:ptr")
static_assert(sizeof(CodecInfo) == 104);
struct StartupInput { UINT version; void *debug; BOOL no_thread, no_codecs; INT parameters; };
MBI_STRUCTURE(StartupInput, "version:u32 debug:ptr no_thread:i32 no_codecs:i32 parameters:i32")
struct StartupOutput { void *hook, *unhook; };
MBI_STRUCTURE(StartupOutput, "hook:ptr unhook:ptr")
// GDI's DIBSECTION, whose first fields are BITMAP's, and ICONINFO.
struct InfoHeader { DWORD size; INT width, height; WORD planes, depth; DWORD compression, bytes; INT x, y; DWORD used, important; };
struct Section { DWORD type; INT width, height, stride; WORD planes, depth; void *bits; InfoHeader info; DWORD masks[3]; HANDLE section; DWORD offset; };
MBI_STRUCTURE(Section, "type:u32 width:i32 height:i32 stride:i32 planes:u16 depth:u16 bits:ptr info:u32*10 masks:u32*3 section:handle offset:u32")
static_assert(sizeof(Section) == 104);
struct IconInfo { BOOL icon; DWORD x, y; HANDLE mask, color; };
MBI_STRUCTURE(IconInfo, "icon:i32 x:u32 y:u32 mask:handle color:handle")
static_assert(sizeof(IconInfo) == 32);
// STATSTG.
struct StreamState { WCHAR *name; DWORD type; uint64_t size; DWORD times[6], mode, locks; GUID id; DWORD state, more; };
MBI_STRUCTURE(StreamState, "name:ptr type:u32 size:u64 times:u32*6 mode:u32 locks:u32 id:u32*4 state:u32 more:u32")
static_assert(sizeof(StreamState) == 80);
// How large one is in the program, and writing it there.
template <class T> size_t size_in_program(size_t narrow) { return host->narrow ? narrow : sizeof(T); }
template <class T> void put_structure(const T &from, void *to) { if (host->narrow) host->structures_to_program(mbi::structure_name<T>, &from, reinterpret_cast<mbi_addr>(to), 1); else memcpy(to, &from, sizeof from); }
// The bridge's bytes for a function of the program's, which reads them at `at` while this lives.
class Shown {
    Reachable copy;
public:
    const void *at;
    Shown(const void *from, size_t size) : at(from) { if (host->narrow && size) { if (!copy.resize(size)) throw std::bad_alloc(); memcpy(copy.data(), from, size); at = copy.data(); } }
};
struct Bitmap : Image {
    int w, h;
    INT format;
    int stride = 0;
    BYTE *bits = nullptr;
    bool own = true;
    std::vector<ARGB> palette;
    UINT palette_flags = 0;
    std::shared_ptr<Picture> picture;
    UINT frame = 0;
    std::shared_ptr<Encoding> saving;   // what SaveAdd adds to
    std::recursive_mutex lock;
    bool busy = false;                  // LockBits, or a Graphics that has given its DC out
    struct { RectI r; UINT mode; INT format; bool direct, buffer; BYTE *made; } locked{};
    int drawn_on = 0;

    Bitmap(int w, int h, INT format, bool clear = true);
    Bitmap(int w, int h, INT format, int stride, BYTE *bits);
    ~Bitmap() override;
    BYTE *row(int y) const { return bits + int64_t(stride) * y; }
    void load(int y, int x, int n, ARGB *to) const;
    void store(int y, int x, int n, const ARGB *from);
    Pixels pixels(const Box &part) const;
    Pixels pixels() const { return pixels({ 0, 0, w, h }); }
    void set(const Pixels &p);
    void replace(Bitmap &o);            // takes its pixels
    bool alpha() const;
};
// A row of pixels in any format from and to 32 bits.
void load_row(INT format, const BYTE *row, const std::vector<ARGB> &palette, int x, int n, ARGB *to);
void store_row(INT format, BYTE *row, const std::vector<ARGB> &palette, int x, int n, const ARGB *from);
std::vector<ARGB> default_palette(INT format, UINT *flags = nullptr);
UINT nearest(const std::vector<ARGB> &palette, ARGB color);
Pixels resized(const Pixels &p, int w, int h);
// Brings pixels to a palette's colours by one of DitherType's ways; what is less opaque than `threshold` per cent goes.
void spread(Pixels &p, const std::vector<ARGB> &palette, INT dither, REAL threshold);

struct Metafile;
struct Brush {
    uint32_t tag = 0x42727368;
    INT kind;
    explicit Brush(INT kind) : kind(kind) {}
    virtual ~Brush() { tag = 0; }
    virtual Brush *clone() const = 0;
};
struct SolidBrush : Brush { ARGB color; explicit SolidBrush(ARGB c) : Brush(BrushSolid), color(c) {} Brush *clone() const override { return new SolidBrush(*this); } };
struct HatchBrush : Brush { INT style; ARGB fore, back; HatchBrush(INT s, ARGB f, ARGB b) : Brush(BrushHatch), style(s), fore(f), back(b) {} Brush *clone() const override { return new HatchBrush(*this); } };
struct TextureBrush : Brush {
    std::shared_ptr<Bitmap> image;
    std::shared_ptr<Pixels> pixels;     // with the attributes applied
    INT wrap = WrapTile;
    Xform m;
    TextureBrush() : Brush(BrushTexture) {}
    Brush *clone() const override { return new TextureBrush(*this); }
};
struct Blend { std::vector<REAL> factors{ 1 }, positions{ 0 }; std::vector<ARGB> colors; std::vector<REAL> stops; double at(double t) const; };
struct GradientBrush : Brush {
    Blend blend;
    INT wrap = WrapTile;
    bool gamma = false;
    Xform m;
    using Brush::Brush;
    // Of a place from 0 to 1 between two colours.
    ARGB color(double t, ARGB from, ARGB to) const;
};
struct LineBrush : GradientBrush {
    RectF rect{};
    Xform start;                        // from the unit square to the rectangle turned
    ARGB from = 0, to = 0;
    LineBrush() : GradientBrush(BrushLinearGradient) {}
    Brush *clone() const override { return new LineBrush(*this); }
};
struct PathBrush : GradientBrush {
    Path path;
    PointF center{};
    ARGB middle = 0xFFFFFFFF;
    std::vector<ARGB> around{ 0xFFFFFFFF };
    REAL focus_x = 0, focus_y = 0;
    PathBrush() : GradientBrush(BrushPathGradient) { wrap = WrapClamp; }
    Brush *clone() const override { return new PathBrush(*this); }
};
// Gives the colours of pixels, of rows in any order.
struct Paint { bool opaque = false; std::optional<ARGB> solid; virtual ~Paint() = default; virtual void row(int x, int y, int n, ARGB *to) = 0; };
std::unique_ptr<Paint> solid_paint(ARGB color);
std::unique_ptr<Paint> paint_of(const Brush &b, const Graphics &g, const Box &area);

struct CustomCap {
    uint32_t tag = 0x43617020;
    bool arrow = false, filled = true;
    REAL width = 0, height = 0, middle = 0;                     // the arrow's
    std::optional<Path> fill, line;
    INT base = CapFlat, start = CapFlat, end = CapFlat, join = JoinMiter;
    REAL inset = 0, scale = 1, miter = 10;
    void shape();                       // an arrow's paths from its numbers
};
struct Pen {
    uint32_t tag = 0x50656E20;
    REAL width = 1;
    INT unit = UnitWorld;
    std::shared_ptr<Brush> brush;
    INT start = CapFlat, end = CapFlat, dash_cap = CapFlat, join = JoinMiter, align = 0, dash = DashSolid;
    REAL miter = 10, offset = 0;
    std::vector<REAL> dashes, compound;
    std::shared_ptr<CustomCap> custom_start, custom_end;
    Xform m;
    std::vector<REAL> pattern() const;
};

struct Collection;
struct Face;                            // font.cpp: one of a family's four styles
struct Family {
    uint32_t tag = 0x466D6C79;
    std::u16string name;                // as asked for
    std::string mac;                    // the Mac's family, or empty for a private one
    std::array<std::shared_ptr<Face>, 4> faces;     // by bold and italic
    bool fixed = false;
    const Face *face(INT style) const;
    bool has(INT style) const;
};
using FamilyRef = std::shared_ptr<Family>;
struct FamilyHandle { uint32_t tag = 0x466D6C48; FamilyRef family; bool shared = false; };
struct Collection { uint32_t tag = 0x436F6C6C; bool installed = false; std::vector<FamilyRef> families; std::vector<std::unique_ptr<FamilyHandle>> handles; };
struct Face {
    CTFontRef font = nullptr;           // of the size of its em
    int em = 2048, ascent = 0, descent = 0, spacing = 0;
    double slant = 0;                   // for an italic that the Mac hasn't got
    bool embolden = false;
    int underline = 0, thickness = 0;
    ~Face() { if (font) CFRelease(font); }
};
struct Font {
    uint32_t tag = 0x466F6E74;
    FamilyRef family;
    REAL size;
    INT style, unit;
    const Face *face() const { return family->face(style); }
    double pixels(double dpi, double page) const;       // the em in units that a Graphics' page unit has
};
FamilyRef family_named(const std::u16string &name, Collection *in);
FamilyRef generic(int which);           // 0 serif, 1 sans serif, 2 monospace

struct CharacterRange { INT First, Length; };
struct StringFormat {
    uint32_t tag = 0x53747246;
    UINT flags = 0;
    WORD language = 0, digit_language = 0;
    INT align = 0, line_align = 0, trimming = 1, hotkey = 0, digits = 0;
    REAL first_tab = 0, leading = 1 / 6.f, trailing = 1 / 6.f, tracking = 1.03f;
    std::vector<REAL> tabs;
    std::vector<CharacterRange> ranges;
    bool shared = false;
};

struct Recorder;                        // record.cpp
struct State {
    Xform world, page, base;            // to the page, to the container's outside, to the device
    INT unit = UnitDisplay;
    REAL scale = 1;
    Region clip, outer;                 // of the device's space, where whole numbers are pixels' corners
    INT smoothing = 3, interpolation = 3, offset = 0, mode = 0, quality = 0, hint = 0, origin_x = 0, origin_y = 0;
    UINT contrast = 4;
};
// Where pixels are while something is drawn: the Graphics' box of the device's space.
struct Target { Box box; INT format = FormatPARGB; BYTE *bits = nullptr; int stride = 0; const std::vector<ARGB> *palette = nullptr; Scans clip; bool clipped = false;
    BYTE *row(int y) const { return bits + int64_t(stride) * (y - box.t); } };
// A DC of gdi32's, which a Graphics draws on: into the bits of a 32-bit DIB section that is selected in it, or else by
// taking the pixels out, drawing on them and putting them back.
struct DeviceDC {
    uint64_t hdc = 0;
    HWND window = 0;                    // whose GetDC it is
    uint64_t memory = 0, bitmap = 0, before = 0, region = 0;
    DWORD *bits = nullptr;
    int w = 0, h = 0;
    ~DeviceDC();
    Box visible();
    void draw(const Box &area, bool reads, const std::function<void(Target &)> &f);
};
struct Graphics {
    uint32_t tag = 0x47726170;
    State s;
    struct Saved { UINT id; State s; };
    std::vector<Saved> saved;
    UINT next_id = 1;
    double dpi_x = 96, dpi_y = 96;
    std::shared_ptr<Bitmap> keep;
    Bitmap *bitmap = nullptr;
    std::unique_ptr<DeviceDC> dc;
    std::shared_ptr<Recorder> recorder;
    bool busy = false;
    uint64_t given = 0;                 // the DC that GetDC gave
    Box size{};
    uint32_t aborted = 0;

    ~Graphics();
    Xform world() const { return then(then(s.world, s.page), s.base); }     // to the device, whole numbers being corners
    double shift() const { return s.offset == 4 || s.offset == 2 ? 0 : 0.5; }
    Xform device() const { auto m = world(); m.e += shift(); m.f += shift(); return m; }
    bool smooth() const { return s.smoothing == 4 || s.smoothing == 5; }
    void unit(INT unit, REAL scale);
    double to_pixels(INT unit, bool vertical = false) const;
    const Scans &clip();                // within the target
    void clip_changed() { known = false; }
    Box bounds();                       // of the clip
    StrokeTo stroking() const { return { device(), dpi_x, dpi_y, 1, true }; }
private:
    Scans cached;
    bool known = false;
};
// Draws `area` of the target: calls `f` with its pixels, which `reads` says whether it needs.
void with_target(Graphics &g, const Box &area, bool reads, const std::function<void(Target &)> &f);

void fill_shape(Graphics &g, const Shape &s, const Brush &b, bool smooth);
void fill_scans(Graphics &g, const Scans &s, Paint &p, bool gamma);
void fill_mask(Graphics &g, const Mask &m, Paint &p);
Status draw_path(Graphics &g, const Pen &pen, const Path &p);
Status fill_path(Graphics &g, const Brush &b, const Path &p);
Status fill_rects(Graphics &g, const Brush &b, const RectF *r, INT n);
Status fill_region(Graphics &g, const Brush &b, const Region &r);
Status clear(Graphics &g, ARGB color);
struct Effect;
using Abort = BOOL (*)(void *);
Status draw_image(Graphics &g, Image &image, const PointF (&to)[3], const RectF &from, INT unit, const ImageAttributes *attributes, Effect *effect, Abort abort, void *context);
Status draw_string(Graphics &g, const WCHAR *text, INT n, const Font &font, const RectF &layout, const StringFormat *format, const Brush *brush);
Status draw_driver_string(Graphics &g, const uint16_t *text, INT n, const Font &font, const Brush &brush, const PointF *at, INT flags, const Xform *m);
Status add_string(Path &p, const WCHAR *text, INT n, const Family &family, INT style, REAL em, const RectF &layout, const StringFormat *format, double dpi);
Shape glyph_shape(const Font &font, CGGlyph g);

// Images in files.
MBI_FORWARD(ISequentialStream)
struct ISequentialStream : IUnknown {
    virtual HRESULT Read(void *to, ULONG size, mbi::out<ULONG> done) = 0;
    virtual HRESULT Write(const void *from, ULONG size, mbi::out<ULONG> done) = 0;
};
MBI_INTERFACE(ISequentialStream, IUnknown, "0C733A30-2A1C-11CE-ADE5-00AA0044773D", Read, Write)
MBI_FORWARD(IStream)
struct IStream : ISequentialStream {
    virtual HRESULT Seek(int64_t move, DWORD origin, mbi::out<uint64_t> place) = 0;
    virtual HRESULT SetSize(uint64_t size) = 0;
    virtual HRESULT CopyTo(IStream *to, uint64_t size, mbi::out<uint64_t> read, mbi::out<uint64_t> written) = 0;
    virtual HRESULT Commit(DWORD flags) = 0;
    virtual HRESULT Revert() = 0;
    virtual HRESULT LockRegion(uint64_t at, uint64_t size, DWORD kind) = 0;
    virtual HRESULT UnlockRegion(uint64_t at, uint64_t size, DWORD kind) = 0;
    virtual HRESULT Stat(mbi::out<StreamState> out, DWORD flags) = 0;
    virtual HRESULT Clone(IStream **out) = 0;
};
MBI_INTERFACE(IStream, ISequentialStream, "0000000C-0000-0000-C000-000000000046", Seek, SetSize, CopyTo, Commit, Revert, LockRegion, UnlockRegion, Stat, Clone)
using Bytes = std::vector<uint8_t>;
bool read_stream(IStream *s, Bytes &out);
bool write_stream(IStream *s, const Bytes &b);
Status read_file(const WCHAR *path, Bytes &out);
Status write_file(const WCHAR *path, const Bytes &b);
Status open_image(Bytes bytes, Image *&out);
Status open_bitmap(Bytes bytes, Bitmap *&out);
bool encode_png(const Bitmap &b, Bytes &out);
void reload(Bitmap &b, UINT frame);     // another frame of its picture

// Metafiles.
#pragma pack(push, 4)
struct EnhHeader { DWORD type, size; INT bounds[4], frame[4]; DWORD signature, version, bytes, records; WORD handles, reserved; DWORD description, description_at, palette; INT device[2], millimeters[2]; };
struct WmfHeader { WORD type, header_words, version; DWORD words; WORD objects; DWORD largest; WORD parameters; } __attribute__((packed));
struct MetafileHeader { INT Type; UINT Size, Version, EmfPlusFlags; REAL DpiX, DpiY; INT X, Y, Width, Height; union { WmfHeader wmf; EnhHeader emf; }; INT EmfPlusHeaderSize, LogicalDpiX, LogicalDpiY; };
#pragma pack(pop)
struct Metafile : Image {
    Bytes bytes;                        // of the EMF or, without its placeable header, the WMF
    MetafileHeader header{};
    RectF bounds{};                     // in pixels of its own resolution
    std::shared_ptr<Recorder> recorder; // while it is recorded
    std::u16string file;                // what is written when the recording ends
    Ref<IStream> stream;
    UINT limit = 96;
    bool wmf = false;
    Metafile() : Image(ImageMetafile) {}
};
Metafile *metafile_from(Bytes bytes);
using EachRecord = BOOL (*)(INT type, UINT flags, UINT size, const BYTE *data, void *context);
Status play(Graphics &g, Metafile &f, const PointF (&to)[3], const RectF &from, INT unit, const ImageAttributes *attributes, EachRecord each, void *context);
struct Pixels rendered(Metafile &f, int w, int h);

// What a recording Graphics writes down.
struct Recorder {
    virtual ~Recorder() = default;
    virtual void state(Graphics &g) = 0;                // brings the file's state to the Graphics'
    virtual void draw_path(Graphics &g, const Pen &pen, const Path &p) = 0;
    virtual void fill_path(Graphics &g, const Brush &b, const Path &p) = 0;
    virtual void fill_rects(Graphics &g, const Brush &b, const RectF *r, INT n) = 0;
    virtual void fill_region(Graphics &g, const Brush &b, const Region &r) = 0;
    virtual void clear(Graphics &g, ARGB color) = 0;
    virtual void image(Graphics &g, Image &image, const PointF (&to)[3], const RectF &from, INT unit, const ImageAttributes *a) = 0;
    virtual void string(Graphics &g, const WCHAR *text, INT n, const Font &font, const RectF &layout, const StringFormat *format, const Brush &b) = 0;
    virtual void driver_string(Graphics &g, const uint16_t *text, INT n, const Font &font, const Brush &b, const PointF *at, INT flags, const Xform *m) = 0;
    virtual void comment(const BYTE *data, UINT n) = 0;
    virtual void finish() = 0;
};

// gdi32, user32 and others of the program's. What a function's name leads to is kept.
mbi_addr found_function(const char *module, const char *name);
template <class R = uint64_t, class... A> R program(const char *module, const char *name, const char *types, A... a) {
    mbi_addr f = found_function(module, name);
    if (!f) return R();
    uint64_t v[] = { (uint64_t)(a)..., 0 };
    return (R)host->call_program(f, types, v);
}
uint64_t bitmap_to_gdi(const Bitmap &b, std::optional<ARGB> background, DWORD **bits = nullptr);
uint64_t bitmap_to_icon(const Bitmap &b);
Bitmap *bitmap_from_gdi(uint64_t hbitmap, uint64_t hpalette, bool alpha = false);
Bitmap *bitmap_from_dib(const BYTE *info, const BYTE *bits, size_t room);       // `bits` null: right after the header
std::unique_ptr<Graphics> graphics_of_dc(uint64_t hdc);
std::unique_ptr<Graphics> graphics_of_window(HWND w);
uint64_t get_dc(Graphics &g);
void release_dc(Graphics &g);

// Exports: GDIP(name, arguments) { ... } defines one, with its row in the DLL's table. What throws answers OutOfMemory
// or GenericError.
std::vector<mbi_export> &gdip_exports();
extern std::atomic<int> gdip_started;
template <auto F, bool Always> struct Wrapped;
template <class... A, Status (*F)(A...), bool Always> struct Wrapped<F, Always> {
    static Status call(A... a) {
        if (!Always && !gdip_started) return GdiplusNotInitialized;
        try { return F(a...); }
        catch (const std::bad_alloc &) { return OutOfMemory; }
        catch (const std::exception &e) { say(MBI_LOG_ERROR, "%s", e.what()); return GenericError; }
    }
};
struct Exported { Exported(mbi_export e) { gdip_exports().push_back(e); } };
#define GDIP_(name, always, ...) static Status name(__VA_ARGS__); static const Exported name##_row(mbi::row(#name, &Wrapped<&name, always>::call)); static Status name(__VA_ARGS__)
#define GDIP(name, ...) GDIP_(name, false, __VA_ARGS__)
#define GDIP_ALWAYS(name, ...) GDIP_(name, true, __VA_ARGS__)
// The function of whole numbers that does as the one of reals.
#define NEED(condition) do { if (!(condition)) return InvalidParameter; } while (0)
Status not_done(const char *what);

template <class T> bool good(const T *t, uint32_t tag) { return t && !(reinterpret_cast<uintptr_t>(t) & 7) && t->tag == tag; }
inline bool good(const Path *p) { return good(p, 0x50617468); }
inline bool good(const Region *p) { return good(p, 0x5267696F); }
inline bool good(const Matrix *p) { return good(p, 0x4D617472); }
inline bool good(const Image *p) { return good(p, 0x496D6167); }
inline bool good(const Brush *p) { return good(p, 0x42727368); }
inline bool good(const Pen *p) { return good(p, 0x50656E20); }
inline bool good(const CustomCap *p) { return good(p, 0x43617020); }
inline bool good(const Font *p) { return good(p, 0x466F6E74); }
inline bool good(const FamilyHandle *p) { return good(p, 0x466D6C48); }
inline bool good(const Collection *p) { return good(p, 0x436F6C6C); }
inline bool good(const StringFormat *p) { return good(p, 0x53747246); }
inline bool good(const ImageAttributes *p) { return good(p, 0x41747472); }
inline bool good(const Graphics *p) { return good(p, 0x47726170); }
// A Bitmap or a Metafile behind an Image.
inline Bitmap *bitmap_of(Image *i) { return good(i) && i->kind == ImageBitmap ? static_cast<Bitmap *>(i) : nullptr; }
inline Metafile *metafile_of(Image *i) { return good(i) && i->kind == ImageMetafile ? static_cast<Metafile *>(i) : nullptr; }

template <class T> struct Held {        // of Core Foundation
    T p;
    Held(T p = nullptr) : p(p) {}
    Held(Held &&o) noexcept : p(std::exchange(o.p, nullptr)) {}
    Held &operator=(Held o) { std::swap(p, o.p); return *this; }
    ~Held() { if (p) CFRelease(p); }
    operator T() const { return p; }
};
inline Held<CFStringRef> cf(const std::u16string &s) { return CFStringCreateWithCharacters(nullptr, reinterpret_cast<const UniChar *>(s.data()), CFIndex(s.size())); }
std::u16string text_of(CFStringRef s);
CGColorSpaceRef srgb();

inline uint8_t byte(double v) { return v <= 0 ? 0 : v >= 255 ? 255 : uint8_t(v + 0.5); }
inline uint32_t over255(uint32_t v) { v += 128; return (v + (v >> 8)) >> 8; }     // v / 255, rounded
inline ARGB premultiplied(ARGB c) { uint32_t a = c >> 24; if (a == 255) return c; return a << 24 | over255((c >> 16 & 255) * a) << 16 | over255((c >> 8 & 255) * a) << 8 | over255((c & 255) * a); }
inline ARGB plain(ARGB c) { uint32_t a = c >> 24; if (a == 255) return c; if (!a) return 0; auto u = [&](uint32_t v) { return std::min(255u, (v * 255 + a / 2) / a); }; return a << 24 | u(c >> 16 & 255) << 16 | u(c >> 8 & 255) << 8 | u(c & 255); }
