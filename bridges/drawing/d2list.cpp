// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// Command lists: what a program draws while one is the target, kept to be drawn again. Brushes and what else can change
// are kept as they were.
#include "d2.hpp"
#include <algorithm>
#include <cmath>

namespace d2 {

HRESULT ListCore::play(Drawer &d) {
    HRESULT first = S_OK;
    for (auto &c : calls) if (HRESULT r = c(d); r < 0 && first >= 0) first = r;
    return first;
}
CGRect ListCore::bounds(Scale s) {
    Painter p(nullptr, CGAffineTransformMakeScale(s.x, s.y));
    p.dpi = s;
    p.replay([&](Drawer &d) { return play(d); });
    if (CGRectIsNull(p.seen)) return CGRectNull;
    CGRect r = CGRectIsInfinite(p.seen) ? CGRectMake(-ENDLESS, -ENDLESS, 2 * ENDLESS, 2 * ENDLESS) : p.seen;
    return CGRectMake(r.origin.x / s.x, r.origin.y / s.y, r.size.width / s.x, r.size.height / s.y);
}
HRESULT ListCore::render(const Box &want, Scale s, Picture &out) {
    out = Picture(want);
    if (want.empty()) return S_OK;
    auto r = std::make_shared<Raster>();
    r->width = UINT(want.width()); r->height = UINT(want.height()); r->format = 2; r->stride = size_t(want.width()) * 16;
    r->at = reinterpret_cast<uint8_t *>(out.px.data());
    Painter p(r, CGAffineTransformMakeScale(s.x, s.y), want.x0, want.y0);
    p.dpi = s;
    return p.replay([&](Drawer &d) { return play(d); });
}
HRESULT ListCore::paint(Painter &p, UINT interpolation, const CGRect *part) {
    auto all = [&](Drawer &d) {
        if (part) d.push_clip(d2(*part), 0);
        HRESULT r = play(d);
        if (part) d.pop_clip();
        return r;
    };
    if (plain) return p.replay(all);
    return p.replay([&](Drawer &d) {                    // what looks at what is below sees only the list's own
        D2D_LAYER_PARAMETERS l{ d2(CGRectMake(-ENDLESS, -ENDLESS, 2 * ENDLESS, 2 * ENDLESS)), nullptr, 0, IDENTITY, 1, nullptr, 0 };
        d.push_layer(l);
        HRESULT r = all(d);
        d.pop_layer();
        return r;
    });
}

namespace {
struct Run {                                            // a run's arrays, kept
    Ref<IDWriteFontFace> face;
    std::vector<uint16_t> glyphs, clusters;
    std::vector<float> advances;
    std::vector<DWRITE_GLYPH_OFFSET> offsets;
    std::u16string locale, text;
    DWRITE_GLYPH_RUN run;
    DWRITE_GLYPH_RUN_DESCRIPTION about{};
    bool described = false;
    Run(const DWRITE_GLYPH_RUN &r, const DWRITE_GLYPH_RUN_DESCRIPTION *a) : face(Ref<IDWriteFontFace>::share(r.fontFace)), run(r) {
        if (r.glyphIndices) glyphs.assign(r.glyphIndices, r.glyphIndices + r.glyphCount);
        if (r.glyphAdvances) advances.assign(r.glyphAdvances, r.glyphAdvances + r.glyphCount);
        if (r.glyphOffsets) offsets.assign(r.glyphOffsets, r.glyphOffsets + r.glyphCount);
        if (a) {
            described = true;
            about = *a;
            if (a->localeName) locale = a->localeName;
            if (a->string) text.assign(a->string, a->stringLength);
            if (a->clusterMap) clusters.assign(a->clusterMap, a->clusterMap + a->stringLength);
        }
        run.glyphIndices = glyphs.data();
        run.glyphAdvances = r.glyphAdvances ? advances.data() : nullptr;
        run.glyphOffsets = r.glyphOffsets ? offsets.data() : nullptr;
        about.localeName = a && a->localeName ? locale.c_str() : nullptr;
        about.string = a && a->string ? text.c_str() : nullptr;
        about.clusterMap = a && a->clusterMap ? clusters.data() : nullptr;
    }
    Run(const Run &) = delete;
};
template <class T> struct Maybe {
    bool there = false;
    T v{};
    Maybe(const T *p) : there(p != nullptr) { if (p) v = *p; }
    const T *get() const { return there ? &v : nullptr; }
};

class Recorder final : public Drawer {
    Held<ListCore> list;
    template <class F> HRESULT add(F f) { list->calls.push_back(std::move(f)); return S_OK; }
    static Ref<ID2D1Brush> kept(ID2D1Brush *b, HRESULT &r) { Held<BrushCore> c(b); if (!c) { if (b) r = D2DERR_WRONG_FACTORY; return {}; } return Ref<ID2D1Brush>(c->copy()); }
    template <class T> static Ref<T> held(T *o) { return Ref<T>::share(o); }
public:
    explicit Recorder(Held<ListCore> l) : list(std::move(l)) {}
    HRESULT antialias(UINT v) override { return add([=](Drawer &d) { return d.antialias(v); }); }
    HRESULT text_antialias(UINT v) override { return add([=](Drawer &d) { return d.text_antialias(v); }); }
    HRESULT text_params(IDWriteRenderingParams *p) override { return add([p = held(p)](Drawer &d) { return d.text_params(p.get()); }); }
    HRESULT tags(uint64_t a, uint64_t b) override { return add([=](Drawer &d) { return d.tags(a, b); }); }
    HRESULT transform(const D2D_MATRIX &m) override { return add([=](Drawer &d) { return d.transform(m); }); }
    HRESULT blend(UINT v) override { if (v) list->plain = false; return add([=](Drawer &d) { return d.blend(v); }); }
    HRESULT units(UINT v) override { return add([=](Drawer &d) { return d.units(v); }); }
    HRESULT clear(const D2D_COLOR *c) override { list->plain = false; return add([c = Maybe(c)](Drawer &d) { return d.clear(c.get()); }); }
    HRESULT glyphs(D2D_POINT at, const DWRITE_GLYPH_RUN &run, const DWRITE_GLYPH_RUN_DESCRIPTION *about, ID2D1Brush *brush, UINT measuring) override {
        HRESULT r = S_OK;
        auto b = kept(brush, r);
        auto k = std::make_shared<Run>(run, about);
        return r < 0 ? r : add([=](Drawer &d) { return d.glyphs(at, k->run, k->described ? &k->about : nullptr, b.get(), measuring); });
    }
    HRESULT line(D2D_POINT p, D2D_POINT q, ID2D1Brush *brush, float width, ID2D1StrokeStyle *style) override {
        HRESULT r = S_OK;
        auto b = kept(brush, r);
        return r < 0 ? r : add([=, s = held(style)](Drawer &d) { return d.line(p, q, b.get(), width, s.get()); });
    }
    HRESULT draw(ID2D1Geometry *g, ID2D1Brush *brush, float width, ID2D1StrokeStyle *style) override {
        HRESULT r = S_OK;
        auto b = kept(brush, r);
        return r < 0 ? r : add([=, g = held(g), s = held(style)](Drawer &d) { return d.draw(g.get(), b.get(), width, s.get()); });
    }
    HRESULT draw(const D2D_RECT &v, ID2D1Brush *brush, float width, ID2D1StrokeStyle *style) override {
        HRESULT r = S_OK;
        auto b = kept(brush, r);
        return r < 0 ? r : add([=, s = held(style)](Drawer &d) { return d.draw(v, b.get(), width, s.get()); });
    }
    HRESULT bitmap(ID2D1Bitmap *b, const D2D_RECT *to, float opacity, UINT interpolation, const D2D_RECT *from, const D2D_MATRIX4 *perspective) override {
        return add([b = held(b), to = Maybe(to), opacity, interpolation, from = Maybe(from), perspective = Maybe(perspective)](Drawer &d) { return d.bitmap(b.get(), to.get(), opacity, interpolation, from.get(), perspective.get()); });
    }
    HRESULT image(ID2D1Image *i, const D2D_POINT *to, const D2D_RECT *part, UINT interpolation, UINT composite) override {
        if (composite) list->plain = false;
        return add([i = held(i), to = Maybe(to), part = Maybe(part), interpolation, composite](Drawer &d) { return d.image(i.get(), to.get(), part.get(), interpolation, composite); });
    }
    HRESULT mesh(ID2D1Mesh *m, ID2D1Brush *brush) override {
        HRESULT r = S_OK;
        auto b = kept(brush, r);
        return r < 0 ? r : add([m = held(m), b](Drawer &d) { return d.mesh(m.get(), b.get()); });
    }
    HRESULT mask(ID2D1Bitmap *m, ID2D1Brush *brush, const D2D_RECT *to, const D2D_RECT *from) override {
        HRESULT r = S_OK;
        auto b = kept(brush, r);
        return r < 0 ? r : add([m = held(m), b, to = Maybe(to), from = Maybe(from)](Drawer &d) { return d.mask(m.get(), b.get(), to.get(), from.get()); });
    }
    HRESULT fill(ID2D1Geometry *g, ID2D1Brush *brush, ID2D1Brush *opacity) override {
        HRESULT r = S_OK;
        auto b = kept(brush, r), o = kept(opacity, r);
        return r < 0 ? r : add([g = held(g), b, o](Drawer &d) { return d.fill(g.get(), b.get(), o.get()); });
    }
    HRESULT fill(const D2D_RECT &v, ID2D1Brush *brush) override {
        HRESULT r = S_OK;
        auto b = kept(brush, r);
        return r < 0 ? r : add([=](Drawer &d) { return d.fill(v, b.get()); });
    }
    HRESULT push_clip(const D2D_RECT &v, UINT antialias) override { return add([=](Drawer &d) { return d.push_clip(v, antialias); }); }
    HRESULT push_layer(const D2D_LAYER_PARAMETERS &how) override {
        HRESULT r = S_OK;
        auto b = kept(how.opacityBrush, r);
        if (how.layerOptions & 1) list->plain = false;
        return r < 0 ? r : add([=, g = held(how.geometricMask)](Drawer &d) { D2D_LAYER_PARAMETERS l = how; l.geometricMask = g.get(); l.opacityBrush = b.get(); return d.push_layer(l); });
    }
    HRESULT pop_clip() override { return add([](Drawer &d) { return d.pop_clip(); }); }
    HRESULT pop_layer() override { return add([](Drawer &d) { return d.pop_layer(); }); }
};

// A program's own object that takes a list.
class SinkDrawer final : public Drawer {
    ID2D1CommandSink *s;
    Ref<ID2D1CommandSink1> later;
public:
    explicit SinkDrawer(ID2D1CommandSink *s) : s(s) { ID2D1CommandSink1 *l = nullptr; if (s->QueryInterface(mbi::iid<ID2D1CommandSink1>, { reinterpret_cast<void **>(&l) }) >= 0) later = l; }
    HRESULT antialias(UINT v) override { return s->SetAntialiasMode(v); }
    HRESULT text_antialias(UINT v) override { return s->SetTextAntialiasMode(v); }
    HRESULT text_params(IDWriteRenderingParams *p) override { return s->SetTextRenderingParams(p); }
    HRESULT tags(uint64_t a, uint64_t b) override { return s->SetTags(a, b); }
    HRESULT transform(const D2D_MATRIX &m) override { return s->SetTransform(&m); }
    HRESULT blend(UINT v) override { return v > 1 ? later ? later->SetPrimitiveBlend1(v) : E_NOTIMPL : s->SetPrimitiveBlend(v); }
    HRESULT units(UINT v) override { return s->SetUnitMode(v); }
    HRESULT clear(const D2D_COLOR *c) override { return s->Clear(c); }
    HRESULT glyphs(D2D_POINT at, const DWRITE_GLYPH_RUN &run, const DWRITE_GLYPH_RUN_DESCRIPTION *about, ID2D1Brush *brush, UINT measuring) override { host->expose_object(run.fontFace, &mbi::interface<IDWriteFontFace>); return s->DrawGlyphRun(at, &run, about, brush, measuring); }
    HRESULT line(D2D_POINT a, D2D_POINT b, ID2D1Brush *brush, float width, ID2D1StrokeStyle *style) override { return s->DrawLine(a, b, brush, width, style); }
    HRESULT draw(ID2D1Geometry *g, ID2D1Brush *brush, float width, ID2D1StrokeStyle *style) override { return s->DrawGeometry(g, brush, width, style); }
    HRESULT draw(const D2D_RECT &r, ID2D1Brush *brush, float width, ID2D1StrokeStyle *style) override { return s->DrawRectangle(&r, brush, width, style); }
    HRESULT bitmap(ID2D1Bitmap *b, const D2D_RECT *to, float opacity, UINT interpolation, const D2D_RECT *from, const D2D_MATRIX4 *perspective) override { return s->DrawBitmap(b, to, opacity, interpolation, from, perspective); }
    HRESULT image(ID2D1Image *i, const D2D_POINT *to, const D2D_RECT *part, UINT interpolation, UINT composite) override { return s->DrawImage(i, to, part, interpolation, composite); }
    HRESULT mesh(ID2D1Mesh *m, ID2D1Brush *brush) override { return s->FillMesh(m, brush); }
    HRESULT mask(ID2D1Bitmap *m, ID2D1Brush *brush, const D2D_RECT *to, const D2D_RECT *from) override { return s->FillOpacityMask(m, brush, to, from); }
    HRESULT fill(ID2D1Geometry *g, ID2D1Brush *brush, ID2D1Brush *opacity) override { return s->FillGeometry(g, brush, opacity); }
    HRESULT fill(const D2D_RECT &r, ID2D1Brush *brush) override { return s->FillRectangle(&r, brush); }
    HRESULT push_clip(const D2D_RECT &r, UINT antialias) override { return s->PushAxisAlignedClip(&r, antialias); }
    HRESULT push_layer(const D2D_LAYER_PARAMETERS &how) override {
        if (how.geometricMask) host->expose_object(how.geometricMask, &mbi::interface<ID2D1Geometry>);
        if (how.opacityBrush) host->expose_object(how.opacityBrush, &mbi::interface<ID2D1Brush>);
        return s->PushLayer(&how, nullptr);
    }
    HRESULT pop_clip() override { return s->PopAxisAlignedClip(); }
    HRESULT pop_layer() override { return s->PopLayer(); }
};

class CommandList final : public Resource<ID2D1CommandList>, public ListCore {
public:
    using Resource::Resource;
    void *other(const GUID &g) override { return g == ListCore::id ? static_cast<void *>(static_cast<ListCore *>(this)) : g == ImageCore::id ? static_cast<ImageCore *>(this) : nullptr; }
    HRESULT Stream(ID2D1CommandSink *sink) override {
        if (!sink) return E_INVALIDARG;
        if (!closed) return D2DERR_WRONG_STATE;
        if (HRESULT r = sink->BeginDraw(); r < 0) return r;
        SinkDrawer d(sink);
        for (auto &c : calls) if (HRESULT r = c(d); r < 0) return r;
        return sink->EndDraw();
    }
    HRESULT Close() override { if (closed) return D2DERR_WRONG_STATE; closed = true; return S_OK; }
};
}
ID2D1CommandList *new_list(Root *r) { return new CommandList(r); }
std::unique_ptr<Drawer> new_recorder(Held<ListCore> list) { return std::make_unique<Recorder>(std::move(list)); }

} // namespace d2
