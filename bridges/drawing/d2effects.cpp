// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// Direct2D's built-in effects, worked out on the processor as their documentation describes them. An effect is a row of
// the table at the end: its properties, how large its output is, and how a part of that comes from its inputs. Where the
// documentation gives no formula, SVG's of the same name is used, or else a plain one that has the described result.
#include "d2.hpp"
#include <algorithm>
#include <cmath>

namespace d2 {

namespace {
enum Type : UINT { Unknown = 0, String = 1, Bool = 2, UInt = 3, Int = 4, Real = 5, Vec2 = 6, Vec3 = 7, Vec4 = 8, Blob = 9, Interface = 10, Enum = 11, Array = 12, Class = 13, M32 = 14, M43 = 15, M44 = 16, M54 = 17, Context = 18 };
struct Property {
    const char *name;
    Type type;
    std::vector<uint8_t> value;
    bool fixed = false;                                 // can't be set
    template <class T> static std::vector<uint8_t> bytes(std::initializer_list<T> v) { std::vector<uint8_t> b(sizeof(T) * v.size()); memcpy(b.data(), v.begin(), b.size()); return b; }
    static Property real(const char *n, float v) { return { n, Real, bytes({ v }) }; }
    static Property flag(const char *n, BOOL v = 0) { return { n, Bool, bytes({ v }) }; }
    static Property pick(const char *n, UINT v = 0) { return { n, Enum, bytes({ v }) }; }
    static Property whole(const char *n, UINT v) { return { n, UInt, bytes({ v }) }; }
    static Property reals(const char *n, Type t, std::initializer_list<float> v) { return { n, t, bytes(v) }; }
    static Property object(const char *n, Type t = Interface) { return { n, t, bytes({ uint64_t(0) }) }; }
};
constexpr float INF = 3.4028235e38f;

class Effect;
struct Node {                                           // an effect as it is worked out: everything in pixels
    Effect &e;
    Scale s;
    float f(UINT p, UINT i = 0) const;
    UINT u(UINT p) const;
    IUnknown *object(UINT p) const;
    UINT inputs() const;
    CGRect in(UINT i) const;                            // nothing if there is no such input
    HRESULT get(UINT i, const Box &want, Picture &out) const;
    std::vector<float> list(UINT p) const;
};
struct Spec {
    GUID id;
    const char *name, *category;
    UINT least, most;
    std::vector<Property> properties;
    CGRect (*bounds)(Node &);
    HRESULT (*render)(Node &, const Box &, Picture &);
};
const std::vector<Spec> &specs();

class Output final : public Resource<ID2D1Image>, public ImageCore {
public:
    Ref<ID2D1Effect> keep;
    Effect *e;
    Output(Root *r, Effect *e);
    void *other(const GUID &g) override { return g == ImageCore::id ? static_cast<ImageCore *>(this) : nullptr; }
    CGRect bounds(Scale s) override;
    HRESULT render(const Box &want, Scale s, Picture &out) override;
};

constexpr UINT SYSTEM = 0x80000000;
// Properties of an effect, and those of a property.
template <class I> class PropertyObject : public Object<I> {
protected:
    virtual size_t count() = 0;
    virtual Property *at(UINT index) = 0;               // also from SYSTEM on
    virtual HRESULT changed(UINT, const Property &) { return S_OK; }
    static bool is_object(const Property &p) { return p.type == Interface || p.type == Context; }
    static size_t size_of(const Property &p) { return is_object(p) && !p.value.empty() && host->narrow ? 4 : p.value.size(); }
public:
    UINT GetPropertyCount() override { return UINT(count()); }
    HRESULT GetPropertyName(UINT i, WCHAR *to, UINT room) override {
        auto *p = at(i);
        if (!p) return D2DERR_INVALID_PROPERTY;
        std::u16string n = widen(p->name);
        if (!to) return E_INVALIDARG;
        if (room <= n.size()) return D2DERR_INSUFFICIENT_BUFFER;
        memcpy(to, n.c_str(), (n.size() + 1) * 2);
        return S_OK;
    }
    UINT GetPropertyNameLength(UINT i) override { auto *p = at(i); return p ? UINT(strlen(p->name)) : 0; }
    UINT GetType(UINT i) override { auto *p = at(i); return p ? p->type : Unknown; }
    UINT GetPropertyIndex(const WCHAR *name) override {
        std::string n = name ? narrow(name) : std::string();
        for (UINT i = 0; i < count(); i++) if (n == at(i)->name) return i;
        for (UINT i = SYSTEM; at(i); i++) if (n == at(i)->name) return i;
        return UINT(-1);
    }
    HRESULT SetValueByName(const WCHAR *name, UINT type, const BYTE *data, UINT size) override { UINT i = GetPropertyIndex(name); return i == UINT(-1) ? D2DERR_INVALID_PROPERTY : SetValue(i, type, data, size); }
    HRESULT SetValue(UINT i, UINT type, const BYTE *data, UINT size) override {
        auto *p = at(i);
        if (!p) return D2DERR_INVALID_PROPERTY;
        if (p->fixed) return E_ACCESSDENIED;
        if ((type && type != p->type) || (!data && size)) return E_INVALIDARG;
        if (p->type != Blob && p->type != String && size != size_of(*p)) return E_INVALIDARG;
        Property next = *p;
        if (is_object(*p) && host->narrow) {
            uint32_t at;
            memcpy(&at, data, 4);
            next.value = Property::bytes({ reinterpret_cast<uint64_t>(host->object_from_program(at, &mbi::interface<IUnknown>)) });
        } else next.value.assign(data, data + size);
        if (HRESULT r = changed(i, next); r < 0) return r;
        if (is_object(*p)) {
            IUnknown *a, *b;
            memcpy(&a, next.value.data(), 8);
            memcpy(&b, p->value.data(), 8);
            if (a) a->AddRef();
            if (b) b->Release();
        }
        p->value = std::move(next.value);
        return S_OK;
    }
    HRESULT GetValueByName(const WCHAR *name, UINT type, BYTE *data, UINT size) override { UINT i = GetPropertyIndex(name); return i == UINT(-1) ? D2DERR_INVALID_PROPERTY : GetValue(i, type, data, size); }
    HRESULT GetValue(UINT i, UINT type, BYTE *data, UINT size) override {
        auto *p = at(i);
        if (!p) return D2DERR_INVALID_PROPERTY;
        if ((type && type != p->type) || (!data && size)) return E_INVALIDARG;
        size_t need = size_of(*p);
        if (size < need) return D2DERR_INSUFFICIENT_BUFFER;
        if (size > need && p->type != Blob && p->type != String) return E_INVALIDARG;
        if (is_object(*p)) {
            IUnknown *o;
            memcpy(&o, p->value.data(), 8);
            if (o) o->AddRef();
            if (host->narrow) {
                auto at = static_cast<uint32_t>(o ? host->object_for_program(o, &mbi::interface<IUnknown>) : 0);
                memcpy(data, &at, 4);
                return S_OK;
            }
            if (o) host->expose_object(o, &mbi::interface<IUnknown>);
        }
        memcpy(data, p->value.data(), p->value.size());
        return S_OK;
    }
    UINT GetValueSize(UINT i) override { auto *p = at(i); return p ? UINT(size_of(*p)) : 0; }
};
std::vector<uint8_t> wide_bytes(const char *t) { std::u16string w = widen(t); std::vector<uint8_t> b((w.size() + 1) * 2); memcpy(b.data(), w.c_str(), b.size()); return b; }
class SubProperties final : public PropertyObject<ID2D1Properties> {
    std::vector<Property> list;
    size_t count() override { return 0; }
    Property *at(UINT i) override { return i >= SYSTEM && i - SYSTEM < list.size() ? &list[i - SYSTEM] : nullptr; }
public:
    SubProperties(const Property &of, const Property &first, UINT index) {
        list = { { "DisplayName", String, wide_bytes(of.name), true }, { "IsReadOnly", Bool, Property::bytes({ BOOL(of.fixed) }), true }, { "Min", of.type, {}, true }, { "Max", of.type, {}, true },
            { "Default", of.type, first.value, true }, { "Fields", Array, {}, true }, { "Index", UInt, Property::bytes({ index }), true } };
    }
    HRESULT GetSubProperties(UINT i, ID2D1Properties **out) override { if (out) *out = nullptr; return at(i) ? D2DERR_NO_SUBPROPERTIES : D2DERR_INVALID_PROPERTY; }
};

class Effect final : public PropertyObject<ID2D1Effect> {
public:
    RootRef root;
    const Spec &spec;
    std::vector<Property> properties, system;
    std::vector<Ref<ID2D1Image>> inputs;
    std::atomic<int> busy{ 0 };
    Effect(Root *r, const Spec &s) : root(r), spec(s), properties(s.properties), inputs(s.least) {
        system = { { "CLSID", Class, Property::bytes({ s.id }), true }, { "DisplayName", String, wide_bytes(s.name), true }, { "Author", String, wide_bytes("Mast"), true }, { "Category", String, wide_bytes(s.category), true },
            { "Description", String, wide_bytes(s.name), true }, { "Inputs", Array, Property::bytes({ s.least }), true }, { "Cached", Bool, Property::bytes({ BOOL(0) }) }, { "Precision", Enum, Property::bytes({ UINT(0) }) },
            { "MinInputs", UInt, Property::bytes({ s.least }), true }, { "MaxInputs", UInt, Property::bytes({ s.most }), true } };
    }
    ~Effect() override { for (auto &p : properties) if (p.type == Interface || p.type == Context) { IUnknown *o; memcpy(&o, p.value.data(), 8); if (o) o->Release(); } }
    size_t count() override { return properties.size(); }
    Property *at(UINT i) override { return i >= SYSTEM ? i - SYSTEM < system.size() ? &system[i - SYSTEM] : nullptr : i < properties.size() ? &properties[i] : nullptr; }
    HRESULT changed(UINT i, const Property &p) override {
        if (i < SYSTEM && p.type == Real) { float v; memcpy(&v, p.value.data(), 4); if (v != v) return E_INVALIDARG; }
        if (i < SYSTEM && p.type == Blob && p.value.size() % 4) return E_INVALIDARG;
        return S_OK;
    }
    HRESULT GetSubProperties(UINT i, ID2D1Properties **out) override {
        if (!out) return E_INVALIDARG;
        *out = nullptr;
        auto *p = at(i);
        if (!p) return D2DERR_INVALID_PROPERTY;
        *out = new SubProperties(*p, i < SYSTEM ? spec.properties[i] : *p, i);
        return S_OK;
    }
    void SetInput(UINT i, ID2D1Image *image, BOOL) override { Hold hold(root.get()); if (i < inputs.size()) inputs[i] = Ref<ID2D1Image>::share(image); }
    HRESULT SetInputCount(UINT n) override {
        if (n < spec.least || n > spec.most) return E_INVALIDARG;
        Hold hold(root.get());
        inputs.resize(n);
        system[5].value = Property::bytes({ n });
        return S_OK;
    }
    void GetInput(UINT i, ID2D1Image **out) override { if (out) *out = i < inputs.size() ? Ref<ID2D1Image>(inputs[i]).give() : nullptr; }
    UINT GetInputCount() override { return UINT(inputs.size()); }
    void GetOutput(ID2D1Image **out) override { if (out) *out = new Output(root.get(), this); }
};
Output::Output(Root *r, Effect *e) : Resource(r), keep(Ref<ID2D1Effect>::share(e)), e(e) {}

CGRect scaled(CGRect r, Scale s) { return CGRectIsNull(r) ? r : CGRectMake(r.origin.x * s.x, r.origin.y * s.y, r.size.width * s.x, r.size.height * s.y); }
const CGRect ENDLESS_RECT = CGRectMake(-ENDLESS, -ENDLESS, 2 * ENDLESS, 2 * ENDLESS);
CGRect Output::bounds(Scale s) {
    struct Busy { std::atomic<int> &n; ~Busy() { n--; } } busy{ e->busy };
    if (e->busy++ > 64) return CGRectNull;              // it is its own input
    Node n{ *e, s };
    return scaled(e->spec.bounds(n), { 1 / s.x, 1 / s.y });
}
HRESULT Output::render(const Box &want, Scale s, Picture &out) {
    struct Busy { std::atomic<int> &n; ~Busy() { n--; } } busy{ e->busy };
    out = Picture(want);
    if (e->busy++ > 64) return D2DERR_CYCLIC_GRAPH;
    Node n{ *e, s };
    Box b = Box::of(e->spec.bounds(n)).with(want);
    if (b.empty()) return S_OK;
    if (b.x0 == want.x0 && b.y0 == want.y0 && b.x1 == want.x1 && b.y1 == want.y1) return e->spec.render(n, want, out);
    Picture part(b);
    if (HRESULT r = e->spec.render(n, b, part); r < 0) return r;
    for (int y = b.y0; y < b.y1; y++) std::copy_n(part.row(y), size_t(b.width()), out.row(y) + (b.x0 - want.x0));
    return S_OK;
}

float Node::f(UINT p, UINT i) const { float v; memcpy(&v, e.properties[p].value.data() + i * 4, 4); return v; }
UINT Node::u(UINT p) const { UINT v; memcpy(&v, e.properties[p].value.data(), 4); return v; }
IUnknown *Node::object(UINT p) const { IUnknown *o; memcpy(&o, e.properties[p].value.data(), 8); return o; }
UINT Node::inputs() const { return UINT(e.inputs.size()); }
CGRect Node::in(UINT i) const { Held<ImageCore> c(i < e.inputs.size() ? e.inputs[i].get() : nullptr); return c ? scaled(c->bounds(s), s) : CGRectNull; }
HRESULT Node::get(UINT i, const Box &want, Picture &out) const {
    Held<ImageCore> c(i < e.inputs.size() ? e.inputs[i].get() : nullptr);
    out = Picture(want);
    if (!c || want.empty()) return S_OK;
    if (double(want.width()) * double(want.height()) > 2e8) return D2DERR_MAX_TEXTURE_SIZE_EXCEEDED;
    return c->render(want, s, out);
}
std::vector<float> Node::list(UINT p) const { auto &v = e.properties[p].value; std::vector<float> l(v.size() / 4); memcpy(l.data(), v.data(), l.size() * 4); return l; }

// Shared parts.

CGRect more(CGRect r, double x, double y) { return CGRectIsNull(r) ? r : CGRectInset(r, -x, -y); }
void rows(const Box &b, const std::function<void(int y)> &work) { in_parts(size_t(b.height()), 16, [&](size_t from, size_t to) { for (size_t i = from; i < to; i++) work(b.y0 + int(i)); }); }
float4 straight(float4 c) { return c.w > 0 ? float4{ c.x / c.w, c.y / c.w, c.z / c.w, c.w } : float4{}; }
float4 times(float4 c) { return float4{ c.x * c.w, c.y * c.w, c.z * c.w, c.w }; }
float4 held(float4 c) { return simd_clamp(c, float4(0.0f), float4(1.0f)); }
float luma(float4 c) { return 0.299f * c.x + 0.587f * c.y + 0.114f * c.z; }
CGRect same(Node &n) { return n.in(0); }
CGRect both(Node &n) { CGRect a = n.in(0), b = n.in(1); return CGRectUnion(a, b); }

// One that changes each pixel by itself. What makes a color of nothing has no end.
template <class F> HRESULT each(Node &n, const Box &want, Picture &out, F f) {
    Picture a;
    if (HRESULT r = n.get(0, want, a); r < 0) return r;
    rows(want, [&](int y) { auto *in = a.row(y); auto *to = out.row(y); for (int i = 0; i < want.width(); i++) to[i] = f(in[i]); });
    return S_OK;
}
template <class F> HRESULT each2(Node &n, const Box &want, Picture &out, F f) {
    Picture a, b;
    if (HRESULT r = n.get(0, want, a); r < 0) return r;
    if (HRESULT r = n.get(1, want, b); r < 0) return r;
    rows(want, [&](int y) { auto *p = a.row(y), *q = b.row(y); auto *to = out.row(y); for (int i = 0; i < want.width(); i++) to[i] = f(p[i], q[i]); });
    return S_OK;
}
struct Matrix { float m[5][4]; float4 operator()(float4 c) const { float4 o; for (int k = 0; k < 4; k++) o[k] = c.x * m[0][k] + c.y * m[1][k] + c.z * m[2][k] + c.w * m[3][k] + m[4][k]; return o; } };

// Pictures seen through a map from their pixels to others.
CGRect mapped(CGRect r, const Map &m) {
    if (CGRectIsNull(r)) return r;
    if (r.size.width > ENDLESS || r.size.height > ENDLESS) return ENDLESS_RECT;
    double x0 = 1e300, y0 = 1e300, x1 = -1e300, y1 = -1e300;
    for (double x : { CGRectGetMinX(r), CGRectGetMaxX(r) }) for (double y : { CGRectGetMinY(r), CGRectGetMaxY(r) }) {
        if (m.g * x + m.h * y + m.i <= 1e-6) return ENDLESS_RECT;       // behind the eye
        CGPoint p = m(x, y);
        x0 = std::min(x0, p.x); x1 = std::max(x1, p.x); y0 = std::min(y0, p.y); y1 = std::max(y1, p.y);
    }
    return CGRectIntersection(CGRectMake(x0, y0, x1 - x0, y1 - y0), ENDLESS_RECT);
}
HRESULT through(Node &n, const Map &m, UINT interpolation, bool hard, const Box &want, Picture &out) {
    Map back;
    CGRect b = n.in(0);
    if (!m.inverted(back) || CGRectIsNull(b)) return S_OK;
    CGRect need = more(mapped(want.rect(), back), 3, 3);
    Box part = Box::of(CGRectIntersection(need, more(b, hard ? 0 : 1, hard ? 0 : 1)));
    if (part.empty()) { if (!hard) return S_OK; part = Box::of(CGRectIntersection(b, CGRectMake(CGRectGetMidX(need), CGRectGetMidY(need), 1, 1))); if (part.empty()) return S_OK; }
    auto p = std::make_shared<Picture>();
    if (HRESULT r = n.get(0, part, *p); r < 0) return r;
    Map shift{ 1, 0, -double(part.x0), 0, 1, -double(part.y0), 0, 0, 1 };
    Between how{ back.then(shift), between(interpolation), 0, 0, 0, 0, double(part.width()), double(part.height()) };
    SamplerPtr s = of_raster(raster_of(p), how);
    if (s) rows(want, [&](int y) {
        s->row(want.x0, y, size_t(want.width()), out.row(y));
        // Nothing is behind the eye.
        if (!back.plain()) for (int i = 0; i < want.width(); i++) if (back.g * (want.x0 + i + 0.5) + back.h * (y + 0.5) + back.i <= 0) out.row(y)[i] = float4{};
    });
    return S_OK;
}
Map in_pixels(const CGAffineTransform &t, Scale s) { return Map::of(CGAffineTransformConcat(CGAffineTransformConcat(CGAffineTransformMakeScale(1 / s.x, 1 / s.y), t), CGAffineTransformMakeScale(s.x, s.y))); }
Map in_pixels(const float *m, Scale s) {                // a matrix of four rows, of what has no depth
    Map t{ double(m[0]), double(m[4]), double(m[12]), double(m[1]), double(m[5]), double(m[13]), double(m[3]), double(m[7]), double(m[15]) };
    return Map{ 1 / s.x, 0, 0, 0, 1 / s.y, 0, 0, 0, 1 }.then(t).then(Map{ s.x, 0, 0, 0, s.y, 0, 0, 0, 1 });
}

// Blur.
std::vector<float> bell(double sigma) {
    int r = int(ceil(3 * sigma));
    std::vector<float> k(size_t(2 * r + 1));
    double sum = 0;
    for (int i = -r; i <= r; i++) sum += double(k[size_t(i + r)] = float(exp(-double(i) * i / (2 * sigma * sigma))));
    for (auto &v : k) v = float(double(v) / sum);
    return k;
}
// `source` has at least what `out` needs around it, or with `hard` its edges go on.
void across(const Picture &in, Picture &out, const std::vector<float> &k) {
    int r = int(k.size() / 2);
    rows(out.box, [&](int y) {
        auto *p = in.row(y); auto *to = out.row(y);
        int w = in.box.width();
        for (int x = out.box.x0; x < out.box.x1; x++) { float4 s = {}; for (int i = -r; i <= r; i++) { int at = std::clamp(x + i - in.box.x0, 0, w - 1); s += p[at] * k[size_t(i + r)]; } to[x - out.box.x0] = s; }
    });
}
void down(const Picture &in, Picture &out, const std::vector<float> &k) {
    int r = int(k.size() / 2);
    rows(out.box, [&](int y) {
        auto *to = out.row(y);
        for (int i = -r; i <= r; i++) { auto *p = in.row(std::clamp(y + i, in.box.y0, in.box.y1 - 1)) + (out.box.x0 - in.box.x0); float v = k[size_t(i + r)]; for (int x = 0; x < out.box.width(); x++) to[x] += p[x] * v; }
    });
}
HRESULT blurred(Node &n, UINT input, double sx, double sy, bool hard, const Box &want, Picture &out) {
    sx = std::min(sx, 250.0); sy = std::min(sy, 250.0);
    int rx = sx > 0.01 ? int(ceil(3 * sx)) : 0, ry = sy > 0.01 ? int(ceil(3 * sy)) : 0;
    Box need = want.more(rx, ry);
    if (hard) { Box b = Box::of(n.in(input)); if (b.empty()) return S_OK; Box c = need.with(b); need = c.empty() ? b : c; }
    Picture a;
    if (HRESULT r = n.get(input, need, a); r < 0) return r;
    if (hard && (need.x0 > want.x0 || need.x1 < want.x1 || need.y0 > want.y0 || need.y1 < want.y1)) {
        Picture b(want.more(rx, ry));
        rows(b.box, [&](int y) { auto *from = a.row(std::clamp(y, need.y0, need.y1 - 1)); auto *to = b.row(y); for (int x = b.box.x0; x < b.box.x1; x++) to[x - b.box.x0] = from[std::clamp(x, need.x0, need.x1 - 1) - need.x0]; });
        a = std::move(b);
    }
    Picture b(Box{ want.x0, a.box.y0, want.x1, a.box.y1 });
    if (rx) across(a, b, bell(sx)); else rows(b.box, [&](int y) { std::copy_n(a.row(y) + (want.x0 - a.box.x0), size_t(want.width()), b.row(y)); });
    if (ry) down(b, out, bell(sy)); else rows(want, [&](int y) { std::copy_n(b.row(y), size_t(want.width()), out.row(y)); });
    return S_OK;
}
CGRect blur_bounds(Node &n) { double r = double(n.f(0)); CGRect b = n.in(0); return n.u(2) == 1 ? b : more(b, ceil(3 * r * n.s.x), ceil(3 * r * n.s.y)); }
HRESULT blur(Node &n, const Box &w, Picture &o) { return blurred(n, 0, double(n.f(0)) * n.s.x, double(n.f(0)) * n.s.y, n.u(2) == 1, w, o); }
CGRect shadow_bounds(Node &n) { double r = double(n.f(0)); return more(n.in(0), ceil(3 * r * n.s.x), ceil(3 * r * n.s.y)); }
HRESULT shadow(Node &n, const Box &w, Picture &o) {
    if (HRESULT r = blurred(n, 0, double(n.f(0)) * n.s.x, double(n.f(0)) * n.s.y, false, w, o); r < 0) return r;
    float4 c = times(float4{ n.f(1, 0), n.f(1, 1), n.f(1, 2), n.f(1, 3) });
    rows(w, [&](int y) { auto *p = o.row(y); for (int i = 0; i < w.width(); i++) p[i] = c * p[i].w; });
    return S_OK;
}
CGPoint along(Node &n) { double a = double(n.f(1)) * M_PI / 180; return { cos(a) * n.s.x, -sin(a) * n.s.y }; }
CGRect directional_bounds(Node &n) { CGPoint d = along(n); double r = 3 * double(n.f(0)); return n.u(3) == 1 ? n.in(0) : more(n.in(0), ceil(fabs(d.x) * r), ceil(fabs(d.y) * r)); }
HRESULT directional(Node &n, const Box &w, Picture &o) {
    CGPoint d = along(n);
    double sigma = double(n.f(0)), l = hypot(d.x, d.y);
    if (!(sigma * l > 0.01)) return n.get(0, w, o);
    auto k = bell(std::min(sigma * l, 250.0));
    int r = int(k.size() / 2);
    d.x /= l; d.y /= l;
    Box need = w.more(int(ceil(fabs(d.x) * r)) + 1, int(ceil(fabs(d.y) * r)) + 1);
    if (n.u(3) == 1) need = need.with(Box::of(n.in(0)));
    if (need.empty()) return S_OK;
    auto a = std::make_shared<Picture>();
    if (HRESULT e = n.get(0, need, *a); e < 0) return e;
    Between how{ Map{ 1, 0, -double(need.x0), 0, 1, -double(need.y0), 0, 0, 1 }, LINEAR, 0, 0, 0, 0, double(need.width()), double(need.height()) };
    for (int i = -r; i <= r; i++) {
        Between h = how;
        h.map.c += d.x * i; h.map.f += d.y * i;
        SamplerPtr s = of_raster(raster_of(a), h);
        float v = k[size_t(i + r)];
        rows(w, [&](int y) { std::vector<float4> line(size_t(w.width())); s->row(w.x0, y, line.size(), line.data()); auto *to = o.row(y); for (size_t x = 0; x < line.size(); x++) to[x] += line[x] * v; });
    }
    return S_OK;
}

// Colors.
Matrix matrix_of(Node &n) { Matrix m; for (int i = 0; i < 5; i++) for (int k = 0; k < 4; k++) m.m[i][k] = n.f(0, UINT(i * 4 + k)); return m; }
CGRect matrix_bounds(Node &n) { return n.f(0, 19) > 0 ? ENDLESS_RECT : n.in(0); }
HRESULT color_matrix(Node &n, const Box &w, Picture &o) {
    Matrix m = matrix_of(n);
    bool plain = n.u(1) == 2, clamp = n.u(2);
    return each(n, w, o, [=](float4 c) { c = m(plain ? c : straight(c)); if (clamp) c = held(c); return plain ? c : times(c); });
}
template <class F> HRESULT color(Node &n, const Box &w, Picture &o, F f) { return each(n, w, o, [=](float4 c) { return times(f(straight(c))); }); }
HRESULT saturation(Node &n, const Box &w, Picture &o) {
    float s = n.f(0);
    Matrix m = { { { 0.213f + 0.787f * s, 0.213f - 0.213f * s, 0.213f - 0.213f * s, 0 }, { 0.715f - 0.715f * s, 0.715f + 0.285f * s, 0.715f - 0.715f * s, 0 }, { 0.072f - 0.072f * s, 0.072f - 0.072f * s, 0.072f + 0.928f * s, 0 }, { 0, 0, 0, 1 }, {} } };
    return color(n, w, o, m);
}
HRESULT hue(Node &n, const Box &w, Picture &o) {
    float a = n.f(0) * float(M_PI / 180), c = cosf(a), s = sinf(a);
    Matrix m = { { { 0.213f + c * 0.787f - s * 0.213f, 0.213f - c * 0.213f + s * 0.143f, 0.213f - c * 0.213f - s * 0.787f, 0 }, { 0.715f - c * 0.715f - s * 0.715f, 0.715f + c * 0.285f + s * 0.140f, 0.715f - c * 0.715f + s * 0.715f, 0 },
        { 0.072f - c * 0.072f + s * 0.928f, 0.072f - c * 0.072f - s * 0.283f, 0.072f + c * 0.928f + s * 0.072f, 0 }, { 0, 0, 0, 1 }, {} } };
    return color(n, w, o, m);
}
HRESULT to_alpha(Node &n, const Box &w, Picture &o) { return each(n, w, o, [](float4 c) { return float4{ 0, 0, 0, 0.2125f * c.x + 0.7154f * c.y + 0.0721f * c.z }; }); }
HRESULT gray(Node &n, const Box &w, Picture &o) { return each(n, w, o, [](float4 c) { float l = luma(c); return float4{ l, l, l, c.w }; }); }
HRESULT invert(Node &n, const Box &w, Picture &o) { return each(n, w, o, [](float4 c) { return float4{ c.w - c.x, c.w - c.y, c.w - c.z, c.w }; }); }
HRESULT exposure(Node &n, const Box &w, Picture &o) { float k = exp2f(n.f(0)); return each(n, w, o, [=](float4 c) { return float4{ c.x * k, c.y * k, c.z * k, c.w }; }); }
HRESULT posterize(Node &n, const Box &w, Picture &o) {
    float k[3];
    for (UINT i = 0; i < 3; i++) k[i] = float(std::clamp(n.u(i), 2u, 16u) - 1);
    return color(n, w, o, [=](float4 c) { for (int i = 0; i < 3; i++) c[i] = floorf(c[i] * k[i] + 0.5f) / k[i]; return c; });
}
HRESULT sepia(Node &n, const Box &w, Picture &o) {
    float t = std::clamp(n.f(0), 0.0f, 1.0f);
    Matrix m = { { { 0.393f, 0.349f, 0.272f, 0 }, { 0.769f, 0.686f, 0.534f, 0 }, { 0.189f, 0.168f, 0.131f, 0 }, { 0, 0, 0, 1 }, {} } };
    return color(n, w, o, [=](float4 c) { float4 v = simd_min(m(c), float4(1.0f)); return c * (1 - t) + v * t; });
}
HRESULT opacity(Node &n, const Box &w, Picture &o) { float k = n.f(0); return each(n, w, o, [=](float4 c) { return c * k; }); }
HRESULT tint(Node &n, const Box &w, Picture &o) { float4 k = times(float4{ n.f(0, 0), n.f(0, 1), n.f(0, 2), n.f(0, 3) }); bool clamp = n.u(1); return each(n, w, o, [=](float4 c) { c *= k; return clamp ? held(c) : c; }); }
HRESULT warmth(Node &n, const Box &w, Picture &o) { float t = n.f(0) * 0.3f, g = n.f(1) * 0.3f; return each(n, w, o, [=](float4 c) { return float4{ c.x * (1 + t + g / 2), c.y * (1 - g), c.z * (1 - t + g / 2), c.w }; }); }
HRESULT chroma_key(Node &n, const Box &w, Picture &o) {
    float4 k = { n.f(0, 0), n.f(0, 1), n.f(0, 2), 0 };
    float t = n.f(1);
    bool turn = n.u(2), soft = n.u(3);
    return each(n, w, o, [=](float4 c) {
        float4 s = straight(c) - k;
        s.w = 0;
        float d = simd_length(s), a = d <= t ? 0.0f : soft ? std::min(1.0f, (d - t) / std::max(t, 1e-4f)) : 1.0f;
        return c * (turn ? 1 - a : a);
    });
}
HRESULT premultiply(Node &n, const Box &w, Picture &o) { return each(n, w, o, times); }
HRESULT unpremultiply(Node &n, const Box &w, Picture &o) { return each(n, w, o, straight); }
HRESULT brightness(Node &n, const Box &w, Picture &o) {
    float wx = n.f(0, 0), wy = n.f(0, 1), bx = n.f(1, 0), by = n.f(1, 1), k = wx > bx ? (wy - by) / (wx - bx) : 1;
    return color(n, w, o, [=](float4 c) { for (int i = 0; i < 3; i++) c[i] = c[i] <= bx ? by : c[i] >= wx ? wy : by + (c[i] - bx) * k; return c; });
}
// The four transfers: a function of each channel by itself, unless it is turned off.
template <class F> HRESULT transfer(Node &n, const Box &w, Picture &o, UINT per, F f) {
    bool off[4], clamp = n.u(4 * per);
    for (UINT i = 0; i < 4; i++) off[i] = n.u(i * per + per - 1);
    return color(n, w, o, [&](float4 c) { for (int i = 0; i < 4; i++) if (!off[i]) c[i] = f(i, c[i]); return clamp ? held(c) : c; });
}
HRESULT linear_transfer(Node &n, const Box &w, Picture &o) { float k[4][2]; for (UINT i = 0; i < 4; i++) for (UINT j = 0; j < 2; j++) k[i][j] = n.f(i * 3 + j); return transfer(n, w, o, 3, [&](int i, float v) { return v * k[i][1] + k[i][0]; }); }
HRESULT gamma_transfer(Node &n, const Box &w, Picture &o) { float k[4][3]; for (UINT i = 0; i < 4; i++) for (UINT j = 0; j < 3; j++) k[i][j] = n.f(i * 4 + j); return transfer(n, w, o, 4, [&](int i, float v) { return k[i][0] * powf(std::max(v, 0.0f), k[i][1]) + k[i][2]; }); }
template <bool STEPS> HRESULT table_transfer(Node &n, const Box &w, Picture &o) {
    std::vector<float> t[4];
    for (UINT i = 0; i < 4; i++) t[i] = n.list(i * 2);
    return transfer(n, w, o, 2, [&](int i, float v) {
        auto &l = t[i];
        if (l.empty()) return v;
        v = std::clamp(v, 0.0f, 1.0f);
        size_t m = l.size();
        if (STEPS) return l[std::min(m - 1, size_t(v * float(m)))];
        if (m == 1) return l[0];
        float at = v * float(m - 1);
        size_t k = std::min(m - 2, size_t(at));
        return l[k] + (at - float(k)) * (l[k + 1] - l[k]);
    });
}
HRESULT to_hue(Node &n, const Box &w, Picture &o) {
    bool hsl = n.u(0) == 1;
    return color(n, w, o, [=](float4 c) {
        float a = std::max({ c.x, c.y, c.z }), b = std::min({ c.x, c.y, c.z }), d = a - b, h = d <= 0 ? 0 : a == c.x ? fmodf((c.y - c.z) / d + 6, 6) : a == c.y ? (c.z - c.x) / d + 2 : (c.x - c.y) / d + 4, l = (a + b) / 2;
        return float4{ h / 6, hsl ? (d <= 0 ? 0 : d / (1 - fabsf(2 * l - 1))) : (a > 0 ? d / a : 0), hsl ? l : a, c.w };
    });
}
HRESULT from_hue(Node &n, const Box &w, Picture &o) {
    bool hsl = n.u(0) == 1;
    return color(n, w, o, [=](float4 c) {
        float d = hsl ? (1 - fabsf(2 * c.z - 1)) * c.y : c.z * c.y, m = hsl ? c.z - d / 2 : c.z - d;
        auto k = [&](float at) { float h = fmodf(c.x * 6 + at, 6); return m + d * std::clamp(fabsf(h - 3) - 1, 0.0f, 1.0f); };
        return float4{ k(0), k(4), k(2), c.w };
    });
}
HRESULT histogram(Node &n, const Box &w, Picture &o) {
    if (HRESULT r = n.get(0, w, o); r < 0) return r;
    UINT bins = std::clamp(n.u(0), 2u, 1024u), channel = std::min(n.u(1), 3u);
    std::vector<float> h(bins);
    for (auto c : o.px) h[std::min(bins - 1, UINT(std::clamp(straight(c)[int(channel)], 0.0f, 1.0f) * float(bins)))]++;
    for (auto &v : h) v /= float(std::max<size_t>(1, o.px.size()));
    n.e.properties[2].value.resize(bins * 4);
    memcpy(n.e.properties[2].value.data(), h.data(), bins * 4);
    return S_OK;
}
HRESULT pass(Node &n, const Box &w, Picture &o) { return n.get(0, w, o); }

// Two or more pictures.
HRESULT cross_fade(Node &n, const Box &w, Picture &o) { float k = n.f(0); return each2(n, w, o, [=](float4 a, float4 b) { return a * k + b * (1 - k); }); }
CGRect mask_bounds(Node &n) { return CGRectIntersection(n.in(0), n.in(1)); }
HRESULT alpha_mask(Node &n, const Box &w, Picture &o) { return each2(n, w, o, [](float4 a, float4 b) { return a * b.w; }); }
CGRect arithmetic_bounds(Node &n) { return n.f(0, 3) != 0 ? ENDLESS_RECT : n.f(0, 1) == 0 && n.f(0, 2) == 0 ? mask_bounds(n) : n.f(0, 1) == 0 && n.f(0, 0) == 0 ? n.in(1) : n.f(0, 2) == 0 ? n.in(0) : both(n); }
HRESULT arithmetic(Node &n, const Box &w, Picture &o) {
    float a = n.f(0, 0), b = n.f(0, 1), c = n.f(0, 2), d = n.f(0, 3);
    bool clamp = n.u(1);
    // The second input is the source, which the second number is for.
    return each2(n, w, o, [=](float4 to, float4 from) { float4 v = a * from * to + b * from + c * to + d; return clamp ? held(v) : v; });
}
float4 composed(UINT mode, float4 s, float4 d) {
    float sa = s.w, da = d.w;
    switch (mode) {
    case 0: return s + d * (1 - sa);
    case 1: return s * (1 - da) + d;
    case 2: return s * da;
    case 3: return d * sa;
    case 4: return s * (1 - da);
    case 5: return d * (1 - sa);
    case 6: return s * da + d * (1 - sa);
    case 7: return s * (1 - da) + d * sa;
    case 8: return s * (1 - da) + d * (1 - sa);
    case 9: return s + d;
    case 12: { float4 v = s * (1 - d) + d * (1 - s); v.w = da; return v; }
    default: return s;
    }
}
CGRect composite_bounds(Node &n) {
    CGRect d = n.in(0);
    UINT m = n.u(0);
    for (UINT i = 1; i < n.inputs(); i++) { CGRect s = n.in(i); d = m == 2 || m == 3 ? CGRectIntersection(s, d) : m == 4 || m == 7 || m == 10 ? s : m == 5 || m == 6 || m == 12 ? d : CGRectUnion(s, d); }
    return d;
}
HRESULT composite(Node &n, const Box &w, Picture &o) {
    if (HRESULT r = n.get(0, w, o); r < 0) return r;
    UINT mode = n.u(0);
    for (UINT i = 1; i < n.inputs(); i++) {
        Picture s;
        if (HRESULT r = n.get(i, w, s); r < 0) return r;
        Box in = Box::of(n.in(i));
        rows(w, [&](int y) { auto *p = s.row(y); auto *to = o.row(y); for (int x = 0; x < w.width(); x++) {
            if (mode == 11 && (x + w.x0 < in.x0 || x + w.x0 >= in.x1 || y < in.y0 || y >= in.y1)) continue;
            to[x] = composed(mode, p[x], to[x]);
        } });
    }
    return S_OK;
}
using float3 = simd_float3;
float lum(float3 c) { return 0.3f * c.x + 0.59f * c.y + 0.11f * c.z; }
float sat(float3 c) { return simd_reduce_max(c) - simd_reduce_min(c); }
float3 set_lum(float3 c, float l) {
    c += l - lum(c);
    float n = simd_reduce_min(c), x = simd_reduce_max(c);
    if (n < 0) c = l + (c - l) * l / (l - n);
    if (x > 1) c = l + (c - l) * (1 - l) / (x - l);
    return c;
}
float3 set_sat(float3 c, float s) { float n = simd_reduce_min(c), x = simd_reduce_max(c); return x > n ? (c - n) * s / (x - n) : float3{}; }
float blend1(UINT mode, float b, float s) {             // what is below, and what comes over it
    switch (mode) {
    case 0: return b * s;
    case 1: return b + s - b * s;
    case 2: return std::min(b, s);
    case 3: return std::max(b, s);
    case 5: return b >= 1 ? 1 : s <= 0 ? 0 : 1 - std::min(1.0f, (1 - b) / s);
    case 6: return std::max(0.0f, b + s - 1);
    case 9: return b <= 0 ? 0 : s >= 1 ? 1 : std::min(1.0f, b / (1 - s));
    case 10: return std::min(1.0f, b + s);
    case 11: return blend1(13, s, b);
    case 12: { if (s <= 0.5f) return b - (1 - 2 * s) * b * (1 - b); float d = b <= 0.25f ? ((16 * b - 12) * b + 4) * b : sqrtf(b); return b + (2 * s - 1) * (d - b); }
    case 13: return s <= 0.5f ? 2 * b * s : 1 - 2 * (1 - b) * (1 - s);
    case 14: return s <= 0.5f ? blend1(5, b, 2 * s) : blend1(9, b, 2 * s - 1);
    case 15: return std::clamp(b + 2 * s - 1, 0.0f, 1.0f);
    case 16: return s <= 0.5f ? std::min(b, 2 * s) : std::max(b, 2 * s - 1);
    case 17: return b + s >= 1 ? 1 : 0;
    case 18: return fabsf(b - s);
    case 19: return b + s - 2 * b * s;
    case 24: return std::max(0.0f, b - s);
    case 25: return s <= 0 ? 1 : std::min(1.0f, b / s);
    default: return s;
    }
}
HRESULT blend(Node &n, const Box &w, Picture &o) {
    UINT mode = n.u(0);
    Picture a, b;
    if (HRESULT r = n.get(0, w, a); r < 0) return r;
    if (HRESULT r = n.get(1, w, b); r < 0) return r;
    rows(w, [&](int y) {
        auto *p = a.row(y), *q = b.row(y); auto *to = o.row(y);
        for (int x = 0; x < w.width(); x++) {
            float4 d = straight(p[x]), s = straight(q[x]);
            float3 c;
            if (mode == 4) {                            // which of the two, by chance that is always the same
                uint32_t h = uint32_t(x + w.x0) * 374761393u + uint32_t(y) * 668265263u;
                h = (h ^ h >> 13) * 1274126177u;
                to[x] = float((h ^ h >> 16) & 0xFFFF) / 65536 < s.w ? float4{ s.x, s.y, s.z, 1 } : p[x];
                continue;
            }
            float3 D = d.xyz, S = s.xyz;
            switch (mode) {
            case 7: c = lum(S) < lum(D) ? S : D; break;
            case 8: c = lum(S) > lum(D) ? S : D; break;
            case 20: c = set_lum(set_sat(S, sat(D)), lum(D)); break;
            case 21: c = set_lum(set_sat(D, sat(S)), lum(D)); break;
            case 22: c = set_lum(S, lum(D)); break;
            case 23: c = set_lum(D, lum(S)); break;
            default: for (int i = 0; i < 3; i++) c[i] = blend1(mode, D[i], S[i]);
            }
            float4 v = simd_make_float4(c, 1) * (d.w * s.w) + q[x] * (1 - d.w) + p[x] * (1 - s.w);
            v.w = d.w + s.w - d.w * s.w;
            to[x] = v;
        }
    });
    return S_OK;
}

// Places.
CGAffineTransform affine_of(Node &n) { return CGAffineTransformMake(double(n.f(2, 0)), double(n.f(2, 1)), double(n.f(2, 2)), double(n.f(2, 3)), double(n.f(2, 4)), double(n.f(2, 5))); }
CGRect affine_bounds(Node &n) { return mapped(n.in(0), in_pixels(affine_of(n), n.s)); }
HRESULT affine(Node &n, const Box &w, Picture &o) { return through(n, in_pixels(affine_of(n), n.s), n.u(0), n.u(1) == 1, w, o); }
CGAffineTransform scale_of(Node &n) { double x = double(n.f(0, 0)), y = double(n.f(0, 1)), cx = double(n.f(1, 0)), cy = double(n.f(1, 1)); return CGAffineTransformMake(x, 0, 0, y, cx - cx * x, cy - cy * y); }
CGRect scale_bounds(Node &n) { return mapped(n.in(0), in_pixels(scale_of(n), n.s)); }
HRESULT scale(Node &n, const Box &w, Picture &o) { return through(n, in_pixels(scale_of(n), n.s), n.u(2), n.u(3) == 1, w, o); }
CGAffineTransform dpi_of(Node &n) { return CGAffineTransformMakeScale(n.f(2, 0) > 0 ? 96 / double(n.f(2, 0)) : 1, n.f(2, 1) > 0 ? 96 / double(n.f(2, 1)) : 1); }
CGRect dpi_bounds(Node &n) { return mapped(n.in(0), in_pixels(dpi_of(n), n.s)); }
HRESULT dpi(Node &n, const Box &w, Picture &o) { return through(n, in_pixels(dpi_of(n), n.s), n.u(0), n.u(1) == 1, w, o); }
Map space_of(Node &n) { float m[16]; for (UINT i = 0; i < 16; i++) m[i] = n.f(2, i); return in_pixels(m, n.s); }
CGRect space_bounds(Node &n) { return mapped(n.in(0), space_of(n)); }
HRESULT space(Node &n, const Box &w, Picture &o) { return through(n, space_of(n), n.u(0), n.u(1) == 1, w, o); }
Map perspective_of(Node &n) {
    simd_float4x4 m = matrix_identity_float4x4;         // of columns, so that what comes later is on the left
    auto move = [](float x, float y, float z) { simd_float4x4 t = matrix_identity_float4x4; t.columns[3] = float4{ x, y, z, 1 }; return t; };
    auto turn = [](float degrees, int a, int b) { float r = degrees * float(M_PI / 180); simd_float4x4 t = matrix_identity_float4x4; t.columns[a][a] = cosf(r); t.columns[a][b] = sinf(r); t.columns[b][a] = -sinf(r); t.columns[b][b] = cosf(r); return t; };
    simd_float4x4 eye = matrix_identity_float4x4;
    if (n.f(2) > 0) eye.columns[2][3] = -1 / n.f(2);
    for (auto &t : { move(n.f(4, 0), n.f(4, 1), n.f(4, 2)), move(-n.f(6, 0), -n.f(6, 1), -n.f(6, 2)), turn(n.f(7, 0), 1, 2), turn(n.f(7, 1), 2, 0), turn(n.f(7, 2), 0, 1), move(n.f(6, 0), n.f(6, 1), n.f(6, 2)), move(n.f(5, 0), n.f(5, 1), n.f(5, 2)),
        move(-n.f(3, 0), -n.f(3, 1), 0), eye, move(n.f(3, 0), n.f(3, 1), 0) }) m = simd_mul(t, m);
    float v[16];
    memcpy(v, &m, sizeof v);
    return in_pixels(v, n.s);
}
CGRect perspective_bounds(Node &n) { return mapped(n.in(0), perspective_of(n)); }
HRESULT perspective(Node &n, const Box &w, Picture &o) { return through(n, perspective_of(n), n.u(0), n.u(1) == 1, w, o); }

CGRect box_of(Node &n, UINT p) {                        // a rectangle of four numbers, in pixels
    auto in = [](float v) { return std::clamp(double(v), -ENDLESS, ENDLESS); };
    double x0 = in(n.f(p, 0)) * n.s.x, y0 = in(n.f(p, 1)) * n.s.y, x1 = in(n.f(p, 2)) * n.s.x, y1 = in(n.f(p, 3)) * n.s.y;
    return x1 > x0 && y1 > y0 ? CGRectIntersection(CGRectMake(x0, y0, x1 - x0, y1 - y0), ENDLESS_RECT) : CGRectNull;
}
CGRect crop_bounds(Node &n) { return CGRectIntersection(n.in(0), box_of(n, 0)); }
HRESULT crop(Node &n, const Box &w, Picture &o) {
    if (HRESULT r = n.get(0, w, o); r < 0) return r;
    if (n.u(1) == 1) return S_OK;
    CGRect b = box_of(n, 0);                            // pixels that are only partly in it
    rows(w, [&](int y) { auto *p = o.row(y); double v = std::clamp(std::min(y + 1.0, CGRectGetMaxY(b)) - std::max(double(y), CGRectGetMinY(b)), 0.0, 1.0);
        for (int x = w.x0; x < w.x1; x++) { double u = std::clamp(std::min(x + 1.0, CGRectGetMaxX(b)) - std::max(double(x), CGRectGetMinX(b)), 0.0, 1.0); if (u * v < 1) p[x - w.x0] *= float(u * v); } });
    return S_OK;
}
CGRect atlas_bounds(Node &n) { return CGRectIntersection(n.in(0), box_of(n, 0)); }
CGRect endless(Node &) { return ENDLESS_RECT; }
CGRect endless_input(Node &n) { return CGRectIsNull(n.in(0)) ? CGRectNull : ENDLESS_RECT; }
int folded(int v, int from, int to, UINT mode) {
    int m = to - from;
    if (v >= from && v < to) return v;
    if (mode == 0) return v < from ? from : to - 1;
    int k = (v - from) % (mode == 1 ? m : 2 * m);
    if (k < 0) k += mode == 1 ? m : 2 * m;
    return from + (k < m ? k : 2 * m - 1 - k);
}
HRESULT repeated(Node &n, const Box &b, UINT x_mode, UINT y_mode, const Box &w, Picture &o) {
    if (b.empty()) return S_OK;
    if (b.endless()) return n.get(0, w, o);
    Picture a;
    if (HRESULT r = n.get(0, b, a); r < 0) return r;
    rows(w, [&](int y) { auto *from = a.row(folded(y, b.y0, b.y1, y_mode)); auto *to = o.row(y); for (int x = w.x0; x < w.x1; x++) to[x - w.x0] = from[folded(x, b.x0, b.x1, x_mode) - b.x0]; });
    return S_OK;
}
HRESULT border(Node &n, const Box &w, Picture &o) { return repeated(n, Box::of(n.in(0)), n.u(0), n.u(1), w, o); }
HRESULT tile(Node &n, const Box &w, Picture &o) { CGRect b = box_of(n, 0); return repeated(n, Box::of(CGRectMake(round(b.origin.x), round(b.origin.y), round(b.size.width), round(b.size.height))), 1, 1, w, o); }
HRESULT flood(Node &n, const Box &w, Picture &o) { std::fill(o.px.begin(), o.px.end(), times(float4{ n.f(0, 0), n.f(0, 1), n.f(0, 2), n.f(0, 3) })); return S_OK; }

void morph_size(Node &n, int &x, int &y) { x = std::clamp(int(round(double(n.u(1)) * n.s.x)), 1, 1000); y = std::clamp(int(round(double(n.u(2)) * n.s.y)), 1, 1000); }
CGRect morphology_bounds(Node &n) { int x, y; morph_size(n, x, y); return n.u(0) == 1 ? more(n.in(0), x / 2, y / 2) : n.in(0); }
HRESULT morphology(Node &n, const Box &w, Picture &o) {
    int kx, ky;
    morph_size(n, kx, ky);
    bool grow = n.u(0) == 1;
    Picture a, b(Box{ w.x0, w.y0 - ky / 2, w.x1, w.y1 + ky / 2 });
    if (HRESULT r = n.get(0, w.more(kx / 2, ky / 2), a); r < 0) return r;
    auto pick = [=](float4 p, float4 q) { return grow ? simd_max(p, q) : simd_min(p, q); };
    rows(b.box, [&](int y) { auto *from = a.row(y); auto *to = b.row(y); for (int x = 0; x < w.width(); x++) { float4 v = from[x]; for (int i = 1; i < kx; i++) v = pick(v, from[std::min(x + i, a.box.width() - 1)]); to[x] = v; } });
    rows(w, [&](int y) { auto *to = o.row(y); std::copy_n(b.row(y - ky / 2), size_t(w.width()), to); for (int i = 1; i < ky; i++) { auto *from = b.row(std::min(y - ky / 2 + i, b.box.y1 - 1)); for (int x = 0; x < w.width(); x++) to[x] = pick(to[x], from[x]); } });
    return S_OK;
}
struct Kernel { int w, h; std::vector<float> k; float by = 1, bias = 0; bool alpha = true; };
HRESULT convolve(Node &n, const Kernel &k, int step_x, int step_y, int ox, int oy, bool hard, bool clamp, const Box &w, Picture &o) {
    int rx = k.w / 2, ry = k.h / 2;
    Picture a;
    Box b = Box::of(n.in(0));
    if (HRESULT r = n.get(0, w.more(rx * step_x + abs(ox), ry * step_y + abs(oy)), a); r < 0) return r;
    rows(w, [&](int y) { auto *to = o.row(y); for (int x = w.x0; x < w.x1; x++) {
        float4 sum = {}, middle = a.at(x, y);
        for (int j = 0; j < k.h; j++) for (int i = 0; i < k.w; i++) {
            int px = x + (i - rx) * step_x + ox, py = y + (j - ry) * step_y + oy;
            if (hard && !b.empty()) { px = std::clamp(px, b.x0, b.x1 - 1); py = std::clamp(py, b.y0, b.y1 - 1); }
            float4 v = a.at(px, py);
            sum += (k.alpha ? v : straight(v)) * k.k[size_t(j * k.w + i)];
        }
        sum = sum * k.by + k.bias;
        if (!k.alpha) { sum.w = middle.w; sum = times(sum); }
        to[x - w.x0] = clamp ? held(sum) : sum;
    } });
    return S_OK;
}
void kernel_steps(Node &n, int &x, int &y) { x = std::max(1, int(round(double(n.f(0)) * n.s.x))); y = std::max(1, int(round(double(n.f(0)) * n.s.y))); }
CGRect convolve_bounds(Node &n) { int x, y; kernel_steps(n, x, y); return n.f(6) != 0 && !n.u(8) ? ENDLESS_RECT : n.u(9) == 1 ? n.in(0) : more(n.in(0), double(n.u(2) / 2 * UINT(x)), double(n.u(3) / 2 * UINT(y))); }
HRESULT convolution(Node &n, const Box &w, Picture &o) {
    Kernel k{ int(std::clamp(n.u(2), 1u, 100u)), int(std::clamp(n.u(3), 1u, 100u)), n.list(4), n.f(5) != 0 ? 1 / n.f(5) : 1, n.f(6), !n.u(8) };
    if (k.k.size() != size_t(k.w) * size_t(k.h)) return D2DERR_BAD_NUMBER;
    int x, y;
    kernel_steps(n, x, y);
    return convolve(n, k, x, y, int(round(double(n.f(7, 0)) * n.s.x)), int(round(double(n.f(7, 1)) * n.s.y)), n.u(9) == 1, n.u(10), w, o);
}
HRESULT sharpen(Node &n, const Box &w, Picture &o) {
    Picture a, b(w);
    if (HRESULT r = n.get(0, w, a); r < 0) return r;
    if (HRESULT r = blurred(n, 0, n.s.x, n.s.y, true, w, b); r < 0) return r;
    float k = n.f(0), least = n.f(1);
    rows(w, [&](int y) { auto *p = a.row(y), *q = b.row(y); auto *to = o.row(y); for (int x = 0; x < w.width(); x++) { float4 d = p[x] - q[x]; float l = fabsf(luma(d)); float4 v = l < least ? p[x] : p[x] + d * k; v = simd_clamp(v, float4(0.0f), float4(p[x].w)); v.w = p[x].w; to[x] = v; } });
    return S_OK;
}
HRESULT edges(Node &n, const Box &w, Picture &o) {
    Picture a(w.more(1, 1));
    double sigma = double(n.f(1)) / 3;
    if (HRESULT r = sigma > 0 ? blurred(n, 0, sigma * n.s.x, sigma * n.s.y, true, w.more(1, 1), a) : n.get(0, w.more(1, 1), a); r < 0) return r;
    Picture plain;
    bool over = n.u(3);
    if (over) if (HRESULT r = n.get(0, w, plain); r < 0) return r;
    float k = n.f(0) * 4, side = n.u(2) == 1 ? 1 : 2;   // Prewitt's or Sobel's
    Box b = Box::of(n.in(0));
    rows(w, [&](int y) { auto *to = o.row(y); for (int x = w.x0; x < w.x1; x++) {
        auto at = [&](int i, int j) { return luma(a.at(std::clamp(x + i, b.x0, b.x1 - 1), std::clamp(y + j, b.y0, b.y1 - 1))); };
        float gx = at(1, -1) + side * at(1, 0) + at(1, 1) - at(-1, -1) - side * at(-1, 0) - at(-1, 1), gy = at(-1, 1) + side * at(0, 1) + at(1, 1) - at(-1, -1) - side * at(0, -1) - at(1, -1);
        float e = std::min(1.0f, hypotf(gx, gy) * k / (2 + side)), alpha = a.at(x, y).w;
        if (over) { float4 c = plain.row(y)[x - w.x0]; to[x - w.x0] = simd_min(c + float4{ e, e, e, 0 } * c.w, float4(c.w)); }
        else to[x - w.x0] = float4{ e, e, e, 1 } * alpha;
    } });
    return S_OK;
}
HRESULT emboss(Node &n, const Box &w, Picture &o) {
    float height = n.f(0), a = n.f(1) * float(M_PI / 180);
    int dx = int(roundf(cosf(a))), dy = -int(roundf(sinf(a)));
    Picture p;
    if (HRESULT r = n.get(0, w.more(1, 1), p); r < 0) return r;
    Box b = Box::of(n.in(0));
    rows(w, [&](int y) { auto *to = o.row(y); for (int x = w.x0; x < w.x1; x++) {
        auto at = [&](int i, int j) { return luma(p.at(std::clamp(x + i, b.x0, b.x1 - 1), std::clamp(y + j, b.y0, b.y1 - 1))); };
        float alpha = p.at(x, y).w, v = std::clamp(0.5f * alpha + (at(-dx, -dy) - at(dx, dy)) * height * 0.5f, 0.0f, alpha);
        to[x - w.x0] = float4{ v, v, v, alpha };
    } });
    return S_OK;
}
HRESULT displacement(Node &n, const Box &w, Picture &o) {
    double sx = double(n.f(0)) * n.s.x, sy = double(n.f(0)) * n.s.y;
    int cx = int(std::min(n.u(1), 3u)), cy = int(std::min(n.u(2), 3u));
    auto a = std::make_shared<Picture>();
    Picture by;
    Box need = w.more(int(ceil(fabs(sx) / 2)) + 1, int(ceil(fabs(sy) / 2)) + 1);
    if (HRESULT r = n.get(0, need, *a); r < 0) return r;
    if (HRESULT r = n.get(1, w, by); r < 0) return r;
    rows(w, [&](int y) { auto *p = by.row(y); auto *to = o.row(y); for (int x = w.x0; x < w.x1; x++) {
        float4 d = straight(p[x - w.x0]);
        double u = x + sx * (double(d[cx]) - 0.5), v = y + sy * (double(d[cy]) - 0.5), fu = floor(u), fv = floor(v);
        int iu = int(fu), iv = int(fv);
        float tu = float(u - fu), tv = float(v - fv);
        to[x - w.x0] = (a->at(iu, iv) * (1 - tu) + a->at(iu + 1, iv) * tu) * (1 - tv) + (a->at(iu, iv + 1) * (1 - tu) + a->at(iu + 1, iv + 1) * tu) * tv;
    } });
    return S_OK;
}
// Light on the alpha as heights, from far away.
HRESULT light(Node &n, const Box &w, Picture &o, bool shine) {
    UINT k = shine ? 3 : 2;
    float az = n.f(0) * float(M_PI / 180), el = n.f(1) * float(M_PI / 180), much = n.f(k), high = n.f(k + 1), power = shine ? n.f(2) : 1;
    float3 l = { cosf(az) * cosf(el), sinf(az) * cosf(el), sinf(el) }, c = { n.f(k + 2, 0), n.f(k + 2, 1), n.f(k + 2, 2) }, half = simd_normalize(l + float3{ 0, 0, 1 });
    Picture a;
    if (HRESULT r = n.get(0, w.more(1, 1), a); r < 0) return r;
    Box b = Box::of(n.in(0));
    rows(w, [&](int y) { auto *to = o.row(y); for (int x = w.x0; x < w.x1; x++) {
        auto at = [&](int i, int j) { return a.at(std::clamp(x + i, b.x0, b.x1 - 1), std::clamp(y + j, b.y0, b.y1 - 1)).w; };
        float gx = at(1, -1) + 2 * at(1, 0) + at(1, 1) - at(-1, -1) - 2 * at(-1, 0) - at(-1, 1), gy = at(-1, 1) + 2 * at(0, 1) + at(1, 1) - at(-1, -1) - 2 * at(0, -1) - at(1, -1);
        float3 normal = simd_normalize(float3{ -high * gx / 4, -high * gy / 4, 1 });
        float v = shine ? much * powf(std::max(0.0f, simd_dot(normal, half)), power) : much * std::max(0.0f, simd_dot(normal, l));
        float3 q = simd_clamp(c * v, float3(0.0f), float3(1.0f));
        to[x - w.x0] = simd_make_float4(q, shine ? simd_reduce_max(q) : 1);
    } });
    return S_OK;
}
HRESULT diffuse(Node &n, const Box &w, Picture &o) { return light(n, w, o, false); }
HRESULT specular(Node &n, const Box &w, Picture &o) { return light(n, w, o, true); }

// Perlin's noise with the numbers of SVG's feTurbulence, which its specification has as a program.
struct Noise {
    int lattice[514];
    double gradient[4][514][2];
    explicit Noise(int64_t seed) {
        auto next = [](int64_t s) { int64_t r = 16807 * (s % 127773) - 2836 * (s / 127773); return r <= 0 ? r + 2147483647 : r; };
        if (seed <= 0) seed = -(seed % 2147483646) + 1;
        if (seed > 2147483646) seed = 2147483646;
        for (int k = 0; k < 4; k++) for (int i = 0; i < 256; i++) {
            lattice[i] = i;
            for (int j = 0; j < 2; j++) { seed = next(seed); gradient[k][i][j] = double(seed % 512 - 256) / 256; }
            double l = hypot(gradient[k][i][0], gradient[k][i][1]);
            gradient[k][i][0] /= l; gradient[k][i][1] /= l;
        }
        for (int i = 255; i > 0; i--) { seed = next(seed); std::swap(lattice[i], lattice[seed % 256]); }
        for (int i = 0; i < 258; i++) { lattice[256 + i] = lattice[i]; for (auto &g : gradient) { g[256 + i][0] = g[i][0]; g[256 + i][1] = g[i][1]; } }
    }
    double at(int channel, double x, double y, int wrap_x, int wrap_y, int step_x, int step_y) const {
        double t = x + 4096, u = y + 4096;
        int x0 = int(t), x1 = x0 + 1, y0 = int(u), y1 = y0 + 1;
        double rx = t - x0, ry = u - y0;
        if (step_x) { if (x0 >= wrap_x) x0 -= step_x; if (x1 >= wrap_x) x1 -= step_x; if (y0 >= wrap_y) y0 -= step_y; if (y1 >= wrap_y) y1 -= step_y; }
        int i = lattice[x0 & 255], j = lattice[x1 & 255], a = lattice[i + (y0 & 255)], b = lattice[j + (y0 & 255)], c = lattice[i + (y1 & 255)], d = lattice[j + (y1 & 255)];
        double sx = rx * rx * (3 - 2 * rx), sy = ry * ry * (3 - 2 * ry);
        auto dot = [&](int g, double p, double q) { return p * gradient[channel][g][0] + q * gradient[channel][g][1]; };
        double top = dot(a, rx, ry) * (1 - sx) + dot(b, rx - 1, ry) * sx, low = dot(c, rx, ry - 1) * (1 - sx) + dot(d, rx - 1, ry - 1) * sx;
        return top * (1 - sy) + low * sy;
    }
};
CGRect turbulence_bounds(Node &n) { double w = double(n.f(1, 0)), h = double(n.f(1, 1)); return w > 0 && h > 0 ? CGRectIntersection(CGRectMake(double(n.f(0, 0)) * n.s.x, double(n.f(0, 1)) * n.s.y, std::min(w, ENDLESS) * n.s.x, std::min(h, ENDLESS) * n.s.y), ENDLESS_RECT) : CGRectNull; }
HRESULT turbulence(Node &n, const Box &w, Picture &o) {
    Noise noise(int32_t(n.u(4)));
    double fx = double(n.f(2, 0)), fy = double(n.f(2, 1)), width = double(n.f(1, 0)), height = double(n.f(1, 1)), left = double(n.f(0, 0)), top = double(n.f(0, 1));
    UINT octaves = std::clamp(n.u(3), 1u, 15u);
    bool sum = n.u(5) == 0, stitch = n.u(6) && width < ENDLESS && height < ENDLESS;
    int step_x = 0, step_y = 0;
    if (stitch) {
        auto fit = [](double f, double size) { if (f == 0) return f; double low = floor(size * f) / size, high = ceil(size * f) / size; return low > 0 && f / low < high / f ? low : high; };
        fx = fit(fx, width); fy = fit(fy, height);
        step_x = int(width * fx + 0.5); step_y = int(height * fy + 0.5);
    }
    rows(w, [&](int y) { auto *to = o.row(y); for (int x = w.x0; x < w.x1; x++) {
        float4 c;
        for (int k = 0; k < 4; k++) {
            double px = (x + 0.5) / n.s.x * fx, py = (y + 0.5) / n.s.y * fy, ratio = 1, all = 0;
            int sx = step_x, sy = step_y, wx = int(left * fx) + 4096 + sx, wy = int(top * fy) + 4096 + sy;
            for (UINT i = 0; i < octaves; i++) {
                double v = noise.at(k, px, py, wx, wy, sx, sy);
                all += (sum ? v : fabs(v)) / ratio;
                px *= 2; py *= 2; ratio *= 2;
                if (stitch) { sx *= 2; wx = 2 * wx - 4096; sy *= 2; wy = 2 * wy - 4096; }
            }
            c[k] = float(std::clamp(sum ? (all + 1) / 2 : all, 0.0, 1.0));
        }
        to[x - w.x0] = times(c);
    } });
    return S_OK;
}

// A picture of WIC's as a source.
Ref<ID2D1Image> wic_image(Node &n) {
    IUnknown *o = n.object(0);
    IWICBitmapSource *s = nullptr;
    if (!o || o->QueryInterface(mbi::iid<IWICBitmapSource>, { reinterpret_cast<void **>(&s) }) < 0) return {};
    Ref<IWICBitmapSource> hold(s);
    ID2D1ImageSourceFromWic *plain = nullptr;
    if (new_image_source(n.e.root.get(), s, n.u(4) == 2 ? 1 : n.u(4), &plain) < 0) return {};
    Ref<ID2D1ImageSourceFromWic> source(plain);
    double x = 96, y = 96;
    if (n.u(3)) s->GetResolution(&x, &y);
    D2D_TRANSFORMED_IMAGE_SOURCE how = { n.u(5), n.f(1, 0) * float(x > 0 ? 96 / x : 1), n.f(1, 1) * float(y > 0 ? 96 / y : 1), n.u(2), 0 };
    ID2D1TransformedImageSource *out = nullptr;
    if (new_transformed_source(n.e.root.get(), plain, how, &out) < 0) return {};
    return Ref<ID2D1Image>(out);
}
CGRect wic_bounds(Node &n) { auto i = wic_image(n); Held<ImageCore> c(i.get()); return c ? scaled(c->bounds(n.s), n.s) : CGRectNull; }
HRESULT wic_render(Node &n, const Box &w, Picture &o) { auto i = wic_image(n); Held<ImageCore> c(i.get()); return c ? c->render(w, n.s, o) : S_OK; }
HRESULT ycbcr(Node &n, const Box &w, Picture &o) {
    // The second input has the colors in its first two channels.
    return each2(n, w, o, [](float4 l, float4 c) { float y = l.x, b = c.x - 0.5f, r = c.y - 0.5f; return held(float4{ y + 1.402f * r, y - 0.344136f * b - 0.714136f * r, y + 1.772f * b, 1 }); });
}

using P = Property;
const std::initializer_list<float> UNIT54 = { 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0 }, UNIT44 = { 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1 }, UNIT32 = { 1, 0, 0, 1, 0, 0 };
std::vector<Property> tables() {
    std::vector<Property> l;
    static const char *names[4][2] = { { "RedTable", "RedDisable" }, { "GreenTable", "GreenDisable" }, { "BlueTable", "BlueDisable" }, { "AlphaTable", "AlphaDisable" } };
    for (auto &n : names) { l.push_back({ n[0], Blob, P::bytes({ 0.0f, 1.0f }) }); l.push_back(P::flag(n[1])); }
    l.push_back(P::flag("ClampOutput"));
    return l;
}
const std::vector<Spec> &specs() {
    static const std::vector<Spec> all = {
        { mbi::guid_of("1FEB6D69-2FE6-4AC9-8C58-1D7F93E7A6A5"), "Gaussian Blur", "Blur", 1, 1, { P::real("StandardDeviation", 3), P::pick("Optimization", 1), P::pick("BorderMode") }, blur_bounds, blur },
        { mbi::guid_of("174319A6-58E9-49B2-BB63-CAF2C811A3DB"), "Directional Blur", "Blur", 1, 1, { P::real("StandardDeviation", 3), P::real("Angle", 0), P::pick("Optimization", 1), P::pick("BorderMode") }, directional_bounds, directional },
        { mbi::guid_of("C67EA361-1863-4E69-89DB-695D3E9A5B6B"), "Shadow", "Stylize", 1, 1, { P::real("BlurStandardDeviation", 3), P::reals("Color", Vec4, { 0, 0, 0, 1 }), P::pick("Optimization", 1) }, shadow_bounds, shadow },
        { mbi::guid_of("921F03D6-641C-47DF-852D-B4BB6153AE11"), "Color Matrix", "Color", 1, 1, { P::reals("ColorMatrix", M54, UNIT54), P::pick("AlphaMode", 1), P::flag("ClampOutput") }, matrix_bounds, color_matrix },
        { mbi::guid_of("5CB2D9CF-327D-459F-A0CE-40C0B2086BF7"), "Saturation", "Color", 1, 1, { P::real("Saturation", 0.5f) }, same, saturation },
        { mbi::guid_of("0F4458EC-4B32-491B-9E85-BD73F44D3EB6"), "Hue Rotation", "Color", 1, 1, { P::real("Angle", 0) }, same, hue },
        { mbi::guid_of("41251AB7-0BEB-46F8-9DA7-59E93FCCE5DE"), "Luminance To Alpha", "Color", 1, 1, {}, same, to_alpha },
        { mbi::guid_of("8CEA8D1E-77B0-4986-B3B9-2F0C0EAE7887"), "Brightness", "Photo", 1, 1, { P::reals("WhitePoint", Vec2, { 1, 1 }), P::reals("BlackPoint", Vec2, { 0, 0 }) }, same, brightness },
        { mbi::guid_of("B56C8CFA-F634-41EE-BEE0-FFA617106004"), "Exposure", "Photo", 1, 1, { P::real("ExposureValue", 0) }, same, exposure },
        { mbi::guid_of("36DDE0EB-3725-42E0-836D-52FB20AEE644"), "Grayscale", "Photo", 1, 1, {}, same, gray },
        { mbi::guid_of("E0C3784D-CB39-4E84-B6FD-6B72F0810263"), "Invert", "Photo", 1, 1, {}, same, invert },
        { mbi::guid_of("2188945E-33A3-4366-B7BC-086BD02D0884"), "Posterize", "Stylize", 1, 1, { P::whole("RedValueCount", 4), P::whole("GreenValueCount", 4), P::whole("BlueValueCount", 4) }, same, posterize },
        { mbi::guid_of("3A1AF410-5F1D-4DBE-84DF-915DA79B7153"), "Sepia", "Photo", 1, 1, { P::real("Intensity", 0.5f), P::pick("AlphaMode", 1) }, same, sepia },
        { mbi::guid_of("C9B887CB-C5FF-4DC5-9779-273DCF417C7D"), "Sharpen", "Photo", 1, 1, { P::real("Sharpness", 0), P::real("Threshold", 0) }, same, sharpen },
        { mbi::guid_of("89176087-8AF9-4A08-AEB1-895F38DB1766"), "Temperature and Tint", "Photo", 1, 1, { P::real("Temperature", 0), P::real("Tint", 0) }, same, warmth },
        { mbi::guid_of("36312B17-F7DD-4014-915D-FFCA768CF211"), "Tint", "Color", 1, 1, { P::reals("Color", Vec4, { 1, 1, 1, 1 }), P::flag("ClampOutput") }, same, tint },
        { mbi::guid_of("811D79A4-DE28-4454-8094-C64685F8BD4C"), "Opacity", "Composition", 1, 1, { P::real("Opacity", 1) }, same, opacity },
        { mbi::guid_of("74C01F5B-2A0D-408C-88E2-C7A3C7197742"), "Chroma-key", "Photo", 1, 1, { P::reals("Color", Vec3, { 0, 0, 0 }), P::real("Tolerance", 0.1f), P::flag("InvertAlpha"), P::flag("Feather") }, same, chroma_key },
        { mbi::guid_of("06EAB419-DEED-4018-80D2-3E1D471ADEB2"), "Premultiply", "Color", 1, 1, {}, same, premultiply },
        { mbi::guid_of("FB9AC489-AD8D-41ED-9999-BB6347D110F7"), "Un-premultiply", "Color", 1, 1, {}, same, unpremultiply },
        { mbi::guid_of("AD47C8FD-63EF-4ACC-9B51-67979C036C06"), "Linear Transfer", "Color", 1, 1, { P::real("RedYIntercept", 0), P::real("RedSlope", 1), P::flag("RedDisable"), P::real("GreenYIntercept", 0), P::real("GreenSlope", 1), P::flag("GreenDisable"),
            P::real("BlueYIntercept", 0), P::real("BlueSlope", 1), P::flag("BlueDisable"), P::real("AlphaYIntercept", 0), P::real("AlphaSlope", 1), P::flag("AlphaDisable"), P::flag("ClampOutput") }, same, linear_transfer },
        { mbi::guid_of("409444C4-C419-41A0-B0C1-8CD0C0A18E42"), "Gamma Transfer", "Color", 1, 1, { P::real("RedAmplitude", 1), P::real("RedExponent", 1), P::real("RedOffset", 0), P::flag("RedDisable"), P::real("GreenAmplitude", 1), P::real("GreenExponent", 1), P::real("GreenOffset", 0), P::flag("GreenDisable"),
            P::real("BlueAmplitude", 1), P::real("BlueExponent", 1), P::real("BlueOffset", 0), P::flag("BlueDisable"), P::real("AlphaAmplitude", 1), P::real("AlphaExponent", 1), P::real("AlphaOffset", 0), P::flag("AlphaDisable"), P::flag("ClampOutput") }, same, gamma_transfer },
        { mbi::guid_of("5BF818C3-5E43-48CB-B631-868396D6A1D4"), "Table Transfer", "Color", 1, 1, tables(), same, table_transfer<false> },
        { mbi::guid_of("90866FCD-488E-454B-AF06-E5041B66C36C"), "Discrete Transfer", "Color", 1, 1, tables(), same, table_transfer<true> },
        { mbi::guid_of("23F3E5EC-91E8-4D3D-AD0A-AFADC1004AA1"), "RGB to Hue", "Color", 1, 1, { P::pick("OutputColorSpace") }, same, to_hue },
        { mbi::guid_of("7B78A6BD-0141-4DEF-8A52-6356EE0CBDD5"), "Hue to RGB", "Color", 1, 1, { P::pick("InputColorSpace") }, same, from_hue },
        { mbi::guid_of("881DB7D0-F7EE-4D4D-A6D2-4697ACC66EE8"), "Histogram", "Analysis", 1, 1, { P::whole("NumBins", 256), P::pick("ChannelSelect"), { "HistogramOutput", Blob, std::vector<uint8_t>(1024), true } }, same, histogram },
        { mbi::guid_of("1A28524C-FDD6-4AA4-AE8F-837EB8267B37"), "Color Management", "Color", 1, 1, { P::object("SourceColorContext", Context), P::pick("SourceRenderingIntent"), P::object("DestinationColorContext", Context), P::pick("DestinationRenderingIntent"), P::pick("AlphaMode", 1), P::pick("Quality", 1) }, same, pass },
        { mbi::guid_of("6C53006A-4450-4199-AA5B-AD1656FECE5E"), "Opacity Metadata", "Transform", 1, 1, { P::reals("InputOpaqueRect", Vec4, { -INF, -INF, INF, INF }) }, same, pass },
        { mbi::guid_of("48FC9F51-F6AC-48F1-8B58-3B28AC46F76D"), "Composite", "Composition", 1, 0x7FFFFFFF, { P::pick("Mode") }, composite_bounds, composite },
        { mbi::guid_of("81C5B77B-13F8-4CDD-AD20-C890547AC65D"), "Blend", "Composition", 2, 2, { P::pick("Mode") }, both, blend },
        { mbi::guid_of("FC151437-049A-4784-A24A-F1C4DAF20987"), "Arithmetic Composite", "Composition", 2, 2, { P::reals("Coefficients", Vec4, { 1, 0, 0, 0 }), P::flag("ClampOutput") }, arithmetic_bounds, arithmetic },
        { mbi::guid_of("12F575E8-4DB1-485F-9A84-03A07DD3829F"), "Cross-Fade", "Composition", 2, 2, { P::real("Weight", 0.5f) }, both, cross_fade },
        { mbi::guid_of("C80ECFF0-3FD5-4F05-8328-C5D1724B4F0A"), "Alpha Mask", "Composition", 2, 2, {}, mask_bounds, alpha_mask },
        { mbi::guid_of("EDC48364-0417-4111-9450-43845FA9F890"), "Displacement Map", "Transform", 2, 2, { P::real("Scale", 0), P::pick("XChannelSelect", 3), P::pick("YChannelSelect", 3) }, [](Node &n) { double r = fabs(double(n.f(0))) / 2; return more(n.in(0), ceil(r * n.s.x), ceil(r * n.s.y)); }, displacement },
        { mbi::guid_of("99503CC1-66C7-45C9-A875-8AD8A7914401"), "YCbCr", "Color", 2, 2, { P::pick("ChromaSubsampling"), P::reals("TransformMatrix", M32, UNIT32), P::pick("InterpolationMode", 1) }, same, ycbcr },
        { mbi::guid_of("6AA97485-6354-4CFC-908C-E4A74F62C96C"), "2D Affine Transform", "Transform", 1, 1, { P::pick("InterpolationMode", 1), P::pick("BorderMode"), P::reals("TransformMatrix", M32, UNIT32), P::real("Sharpness", 0) }, affine_bounds, affine },
        { mbi::guid_of("9DAF9369-3846-4D0E-A44E-0C607934A5D7"), "Scale", "Transform", 1, 1, { P::reals("Scale", Vec2, { 1, 1 }), P::reals("CenterPoint", Vec2, { 0, 0 }), P::pick("InterpolationMode", 1), P::pick("BorderMode"), P::real("Sharpness", 0) }, scale_bounds, scale },
        { mbi::guid_of("E8467B04-EC61-4B8A-B5DE-D4D73DEBEA5A"), "3D Transform", "Transform", 1, 1, { P::pick("InterpolationMode", 1), P::pick("BorderMode"), P::reals("TransformMatrix", M44, UNIT44) }, space_bounds, space },
        { mbi::guid_of("C2844D0B-3D86-46E7-85BA-526C9240F3FB"), "3D Perspective Transform", "Transform", 1, 1, { P::pick("InterpolationMode", 1), P::pick("BorderMode"), P::real("Depth", 1000), P::reals("PerspectiveOrigin", Vec2, { 0, 0 }), P::reals("LocalOffset", Vec3, { 0, 0, 0 }),
            P::reals("GlobalOffset", Vec3, { 0, 0, 0 }), P::reals("RotationOrigin", Vec3, { 0, 0, 0 }), P::reals("Rotation", Vec3, { 0, 0, 0 }) }, perspective_bounds, perspective },
        { mbi::guid_of("6C26C5C7-34E0-46FC-9CFD-E5823706E228"), "DPI Compensation", "Transform", 1, 1, { P::pick("InterpolationMode", 1), P::pick("BorderMode"), P::reals("InputDpi", Vec2, { 96, 96 }) }, dpi_bounds, dpi },
        { mbi::guid_of("E23F7110-0E9A-4324-AF47-6A2C0C46F35B"), "Crop", "Transform", 1, 1, { P::reals("Rect", Vec4, { -INF, -INF, INF, INF }), P::pick("BorderMode") }, crop_bounds, crop },
        { mbi::guid_of("913E2BE4-FDCF-4FE2-A5F0-2454F14FF408"), "Atlas", "Transform", 1, 1, { P::reals("InputRect", Vec4, { -INF, -INF, INF, INF }), P::reals("InputPaddingRect", Vec4, { -INF, -INF, INF, INF }) }, atlas_bounds, pass },
        { mbi::guid_of("2A2D49C0-4ACF-43C7-8C6A-7C4A27874D27"), "Border", "Transform", 1, 1, { P::pick("EdgeModeX"), P::pick("EdgeModeY") }, endless_input, border },
        { mbi::guid_of("B0784138-3B76-4BC5-B13B-0FA2AD02659F"), "Tile", "Transform", 1, 1, { P::reals("Rect", Vec4, { 0, 0, 100, 100 }) }, endless_input, tile },
        { mbi::guid_of("61C23C20-AE69-4D8E-94CF-50078DF638F2"), "Flood", "Source", 0, 0, { P::reals("Color", Vec4, { 0, 0, 0, 1 }) }, endless, flood },
        { mbi::guid_of("CF2BB6AE-889A-4AD7-BA29-A2FD732C9FC9"), "Turbulence", "Source", 0, 0, { P::reals("Offset", Vec2, { 0, 0 }), P::reals("Size", Vec2, { 0, 0 }), P::reals("BaseFrequency", Vec2, { 0.01f, 0.01f }), P::whole("NumOctaves", 1), { "Seed", Int, P::bytes({ int32_t(0) }) }, P::pick("Noise"), P::flag("Stitchable") }, turbulence_bounds, turbulence },
        { mbi::guid_of("5FB6C24D-C6DD-4231-9404-50F4D5C3252D"), "Bitmap Source", "Source", 0, 0, { P::object("WicBitmapSource"), P::reals("Scale", Vec2, { 1, 1 }), P::pick("InterpolationMode", 1), P::flag("EnableDPICorrection"), P::pick("AlphaMode", 1), P::pick("Orientation", 1) }, wic_bounds, wic_render },
        { mbi::guid_of("EAE6C40D-626A-4C2D-BFCB-391001ABE202"), "Morphology", "Stylize", 1, 1, { P::pick("Mode"), P::whole("Width", 1), P::whole("Height", 1) }, morphology_bounds, morphology },
        { mbi::guid_of("407F8C08-5533-4331-A341-23CC3877843E"), "Convolve Matrix", "Stylize", 1, 1, { P::real("KernelUnitLength", 1), P::pick("ScaleMode", 1), P::whole("KernelSizeX", 3), P::whole("KernelSizeY", 3), { "KernelMatrix", Blob, P::bytes({ 0.f, 0.f, 0.f, 0.f, 1.f, 0.f, 0.f, 0.f, 0.f }) },
            P::real("Divisor", 1), P::real("Bias", 0), P::reals("KernelOffset", Vec2, { 0, 0 }), P::flag("PreserveAlpha"), P::pick("BorderMode"), P::flag("ClampOutput") }, convolve_bounds, convolution },
        { mbi::guid_of("EFF583CA-CB07-4AA9-AC5D-2CC44C76460F"), "Edge Detection", "Stylize", 1, 1, { P::real("Strength", 0.5f), P::real("BlurRadius", 0), P::pick("Mode"), P::flag("OverlayEdges"), P::pick("AlphaMode", 1) }, same, edges },
        { mbi::guid_of("B1C5EB2B-0348-43F0-8107-4957CACBA2AE"), "Emboss", "Stylize", 1, 1, { P::real("Height", 1), P::real("Direction", 0) }, same, emboss },
        { mbi::guid_of("3E7EFD62-A32D-46D4-A83C-5278889AC954"), "Distant-diffuse Lighting", "Lighting", 1, 1, { P::real("Azimuth", 0), P::real("Elevation", 0), P::real("DiffuseConstant", 1), P::real("SurfaceScale", 1), P::reals("Color", Vec3, { 1, 1, 1 }), P::reals("KernelUnitLength", Vec2, { 1, 1 }), P::pick("ScaleMode", 1) }, same, diffuse },
        { mbi::guid_of("428C1EE5-77B8-4450-8AB5-72219C21ABDA"), "Distant-specular Lighting", "Lighting", 1, 1, { P::real("Azimuth", 0), P::real("Elevation", 0), P::real("SpecularExponent", 1), P::real("SpecularConstant", 1), P::real("SurfaceScale", 1), P::reals("Color", Vec3, { 1, 1, 1 }), P::reals("KernelUnitLength", Vec2, { 1, 1 }), P::pick("ScaleMode", 1) }, same, specular },
    };
    return all;
}
}

CGRect effect_input_bounds(ID2D1Effect *e, UINT input, Scale s) {
    ID2D1Image *i = nullptr;
    e->GetInput(input, &i);
    Ref<ID2D1Image> hold(i);
    Held<ImageCore> c(i);
    return c ? c->bounds(s) : CGRectNull;
}
HRESULT new_effect(Root *r, const GUID &id, ID2D1Effect **out) {
    if (!out) return E_INVALIDARG;
    *out = nullptr;
    for (auto &s : specs()) if (s.id == id) { *out = new Effect(r, s); return S_OK; }
    static std::mutex lock;
    static std::vector<GUID> said;
    std::lock_guard hold(lock);
    if (std::none_of(said.begin(), said.end(), [&](auto &g) { return g == id; })) { said.push_back(id); say(MBI_LOG_WARNING, "ID2D1DeviceContext::CreateEffect: there is no effect %s", guid_text(id).c_str()); }
    return D2DERR_EFFECT_IS_NOT_REGISTERED;
}
std::vector<GUID> effect_ids() { std::vector<GUID> l; for (auto &s : specs()) l.push_back(s.id); return l; }

} // namespace d2
