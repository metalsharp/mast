// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// Direct2D without a window: geometries by their numbers, drawing by its pixels, effects, command lists and errors. With
// a second argument, `pictures` writes PNG files for pictures.py there.
#include "test.hpp"
#include <d2d1_3.h>
#include <d2d1effects_2.h>
#include <dwrite_3.h>
#include <wincodec.h>
#include <functional>
#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

static ID2D1Factory1 *factory;
static IWICImagingFactory *wic;
static IDWriteFactory *writes;
static const char *folder;
#define PP(x) reinterpret_cast<void **>(&(x))
// What the headers don't have: numbers of properties by Microsoft's documentation, and functions that are looked up.
enum { NO_PROPERTY = -1, SCALE_SCALE = 0, PERSPECTIVE_ROTATION = 7, BRIGHTNESS_WHITE = 0, HISTOGRAM_BINS = 0, HISTOGRAM_OUTPUT = 2, SOURCE_WIC = 0, SOURCE_SCALE = 1 };
template <class F> static F *function(const wchar_t *dll, const char *name) { auto f = (F *)(void *)GetProcAddress(GetModuleHandleW(dll), name); if (!f) { printf("%s isn't there\n", name); ExitProcess(1); } return f; }
typedef D2D1::ColorF Color;

// Geometry.

struct Sink : Own<ID2D1SimplifiedGeometrySink> {
    int figures = 0, lines = 0, curves = 0, closed = 0, hollow = 0;
    D2D1_FILL_MODE mode = D2D1_FILL_MODE_ALTERNATE;
    std::vector<D2D1_POINT_2F> points;
    STDMETHOD_(void, SetFillMode)(D2D1_FILL_MODE m) override { mode = m; }
    STDMETHOD_(void, SetSegmentFlags)(D2D1_PATH_SEGMENT) override {}
    STDMETHOD_(void, BeginFigure)(D2D1_POINT_2F p, D2D1_FIGURE_BEGIN b) override { figures++; hollow += b == D2D1_FIGURE_BEGIN_HOLLOW; points.push_back(p); }
    STDMETHOD_(void, AddLines)(const D2D1_POINT_2F *p, UINT32 n) override { lines += n; points.insert(points.end(), p, p + n); }
    STDMETHOD_(void, AddBeziers)(const D2D1_BEZIER_SEGMENT *b, UINT32 n) override { curves += n; for (UINT32 i = 0; i < n; i++) points.push_back(b[i].point3); }
    STDMETHOD_(void, EndFigure)(D2D1_FIGURE_END e) override { closed += e == D2D1_FIGURE_END_CLOSED; }
    STDMETHOD(Close)() override { return S_OK; }
};
struct Triangles : Own<ID2D1TessellationSink> {
    double area = 0;
    int count = 0;
    STDMETHOD_(void, AddTriangles)(const D2D1_TRIANGLE *t, UINT32 n) override { count += n; for (UINT32 i = 0; i < n; i++) area += fabs((t[i].point2.x - t[i].point1.x) * (t[i].point3.y - t[i].point1.y) - (t[i].point2.y - t[i].point1.y) * (t[i].point3.x - t[i].point1.x)) / 2; }
    STDMETHOD(Close)() override { return S_OK; }
};
static ID2D1PathGeometry *path(std::function<void(ID2D1GeometrySink *)> make) {
    ID2D1PathGeometry *p = nullptr;
    ID2D1GeometrySink *s = nullptr;
    if (FAILED(factory->CreatePathGeometry(&p)) || FAILED(p->Open(&s))) return nullptr;
    make(s);
    s->Close();
    s->Release();
    return p;
}

static void geometry() {
    ID2D1RectangleGeometry *r;
    OK(factory->CreateRectangleGeometry(D2D1::RectF(10, 20, 110, 70), &r));
    D2D1_RECT_F b;
    r->GetRect(&b);
    CHECK(b.left == 10 && b.top == 20 && b.right == 110 && b.bottom == 70);
    OK(r->GetBounds(D2D1::Matrix3x2F::Scale(2, 3), &b));
    CHECK(b.left == 20 && b.top == 60 && b.right == 220 && b.bottom == 210);
    float v;
    OK(r->ComputeArea(NULL, &v)); NEAR(v, 5000, 0.01);
    OK(r->ComputeLength(NULL, &v)); NEAR(v, 300, 0.01);
    OK(r->GetWidenedBounds(4, NULL, NULL, &b));
    NEAR(b.left, 8, 0.01); NEAR(b.bottom, 72, 0.01);
    BOOL in;
    OK(r->FillContainsPoint(D2D1::Point2F(11, 21), NULL, &in)); CHECK(in);
    OK(r->FillContainsPoint(D2D1::Point2F(9, 21), NULL, &in)); CHECK(!in);
    OK(r->StrokeContainsPoint(D2D1::Point2F(9, 21), 4, NULL, NULL, &in)); CHECK(in);
    OK(r->StrokeContainsPoint(D2D1::Point2F(20, 40), 4, NULL, NULL, &in)); CHECK(!in);
    D2D1_POINT_2F at, way;
    OK(r->ComputePointAtLength(110, NULL, &at, &way));
    NEAR(at.x, 110, 0.01); NEAR(at.y, 30, 0.01); NEAR(way.x, 0, 1e-4); NEAR(way.y, 1, 1e-4);

    ID2D1EllipseGeometry *e;
    OK(factory->CreateEllipseGeometry(D2D1::Ellipse(D2D1::Point2F(50, 50), 40, 20), &e));
    OK(e->ComputeArea(NULL, 0.01f, &v)); NEAR(v, M_PI * 800, 3);
    ID2D1EllipseGeometry *circle;
    OK(factory->CreateEllipseGeometry(D2D1::Ellipse(D2D1::Point2F(0, 0), 10, 10), &circle));
    OK(circle->ComputeLength(NULL, 0.01f, &v)); NEAR(v, 2 * M_PI * 10, 0.05);
    ID2D1RoundedRectangleGeometry *rr;
    OK(factory->CreateRoundedRectangleGeometry(D2D1::RoundedRect(D2D1::RectF(0, 0, 100, 50), 10, 10), &rr));
    OK(rr->ComputeArea(NULL, 0.01f, &v)); NEAR(v, 5000 - (4 - M_PI) * 100, 1);

    // One with another: outside, inside, around, across.
    ID2D1RectangleGeometry *small, *far_, *cross;
    OK(factory->CreateRectangleGeometry(D2D1::RectF(20, 30, 30, 40), &small));
    OK(factory->CreateRectangleGeometry(D2D1::RectF(200, 200, 210, 210), &far_));
    OK(factory->CreateRectangleGeometry(D2D1::RectF(100, 60, 200, 100), &cross));
    D2D1_GEOMETRY_RELATION rel;
    OK(r->CompareWithGeometry(small, NULL, &rel)); CHECK(rel == D2D1_GEOMETRY_RELATION_CONTAINS);
    OK(small->CompareWithGeometry(r, NULL, &rel)); CHECK(rel == D2D1_GEOMETRY_RELATION_IS_CONTAINED);
    OK(r->CompareWithGeometry(far_, NULL, &rel)); CHECK(rel == D2D1_GEOMETRY_RELATION_DISJOINT);
    OK(r->CompareWithGeometry(cross, NULL, &rel)); CHECK(rel == D2D1_GEOMETRY_RELATION_OVERLAP);
    double wanted[] = { 5000 + 4000 - 100, 100, 5000 + 4000 - 200, 4900 };
    for (int mode = 0; mode < 4; mode++) {
        ID2D1PathGeometry *p;
        ID2D1GeometrySink *s;
        OK(factory->CreatePathGeometry(&p));
        OK(p->Open(&s));
        OK(r->CombineWithGeometry(cross, (D2D1_COMBINE_MODE)mode, NULL, s));
        OK(s->Close());
        s->Release();
        OK(p->ComputeArea(NULL, &v)); NEAR(v, wanted[mode], 0.5);
        GONE(p);
    }

    // A path: its figures, its state, and what it has of arcs.
    ID2D1PathGeometry *p;
    ID2D1GeometrySink *s, *s2 = nullptr;
    OK(factory->CreatePathGeometry(&p));
    IS(p->ComputeArea(NULL, &v), D2DERR_WRONG_STATE);
    OK(p->Open(&s));
    IS(p->Open(&s2), D2DERR_WRONG_STATE);
    s->BeginFigure(D2D1::Point2F(0, 0), D2D1_FIGURE_BEGIN_FILLED);
    s->AddLine(D2D1::Point2F(100, 0));
    s->AddArc(D2D1::ArcSegment(D2D1::Point2F(0, 0), D2D1::SizeF(50, 50), 0, D2D1_SWEEP_DIRECTION_CLOCKWISE, D2D1_ARC_SIZE_SMALL));
    s->EndFigure(D2D1_FIGURE_END_CLOSED);
    s->BeginFigure(D2D1::Point2F(200, 0), D2D1_FIGURE_BEGIN_HOLLOW);
    s->AddQuadraticBezier(D2D1::QuadraticBezierSegment(D2D1::Point2F(250, 100), D2D1::Point2F(300, 0)));
    s->EndFigure(D2D1_FIGURE_END_OPEN);
    OK(s->Close());
    IS(s->Close(), D2DERR_WRONG_STATE);
    s->Release();
    UINT32 n;
    OK(p->GetFigureCount(&n)); CHECK(n == 2);
    OK(p->GetSegmentCount(&n)); CHECK(n == 3);
    OK(p->ComputeArea(NULL, 0.01f, &v)); NEAR(v, M_PI * 1250, 3);
    OK(p->GetBounds(NULL, &b));
    NEAR(b.left, 0, 0.1); NEAR(b.right, 300, 0.1); NEAR(b.top, 0, 0.1); NEAR(b.bottom, 50, 0.1);
    Sink *k = new Sink;
    OK(p->Simplify(D2D1_GEOMETRY_SIMPLIFICATION_OPTION_CUBICS_AND_LINES, NULL, k));
    CHECK(k->figures == 2 && k->hollow == 1 && k->closed == 1 && k->curves >= 3);
    GONE(k);
    k = new Sink;
    OK(p->Simplify(D2D1_GEOMETRY_SIMPLIFICATION_OPTION_LINES, D2D1::Matrix3x2F::Translation(5, 0), k));
    CHECK(k->curves == 0 && k->lines > 10 && k->points[0].x == 5);
    GONE(k);
    ID2D1PathGeometry1 *p1;
    OK(p->QueryInterface(__uuidof(ID2D1PathGeometry1), PP(p1)));
    D2D1_POINT_DESCRIPTION d;
    OK(p1->ComputePointAndSegmentAtLength(150, 0, NULL, &d));
    CHECK(d.endSegment == 1 && d.endFigure == 0); NEAR(d.lengthToEndSegment, 100, 0.1);
    p1->Release();
    GONE(p);
    // A figure left open makes the path useless.
    OK(factory->CreatePathGeometry(&p));
    OK(p->Open(&s));
    s->BeginFigure(D2D1::Point2F(0, 0), D2D1_FIGURE_BEGIN_FILLED);
    IS(s->Close(), D2DERR_WRONG_STATE);
    s->Release();
    IS(p->GetFigureCount(&n), D2DERR_WRONG_STATE);
    GONE(p);

    // A star that crosses itself has a hole or not, by the mode.
    auto star = [](D2D1_FILL_MODE m) { return path([=](ID2D1GeometrySink *s) { s->SetFillMode(m); D2D1_POINT_2F q[5]; for (int i = 0; i < 5; i++) q[i] = D2D1::Point2F(100 * sinf(i * 4 * M_PI / 5), -100 * cosf(i * 4 * M_PI / 5)); s->BeginFigure(q[0], D2D1_FIGURE_BEGIN_FILLED); s->AddLines(q + 1, 4); s->EndFigure(D2D1_FIGURE_END_CLOSED); }); };
    ID2D1PathGeometry *odd = star(D2D1_FILL_MODE_ALTERNATE), *full = star(D2D1_FILL_MODE_WINDING);
    float a1, a2;
    OK(odd->ComputeArea(NULL, &a1)); OK(full->ComputeArea(NULL, &a2));
    CHECK(a2 > a1 * 1.2);
    OK(odd->FillContainsPoint(D2D1::Point2F(0, 0), NULL, &in)); CHECK(!in);
    OK(full->FillContainsPoint(D2D1::Point2F(0, 0), NULL, &in)); CHECK(in);
    Triangles *t = new Triangles;
    OK(odd->Tessellate(NULL, t)); NEAR(t->area, a1, 1);
    GONE(t);
    k = new Sink;
    OK(full->Outline(NULL, k)); CHECK(k->figures == 1 && k->lines + k->curves >= 9);
    GONE(k);
    ID2D1Geometry *two[] = { r, e };
    ID2D1GeometryGroup *g;
    OK(factory->CreateGeometryGroup(D2D1_FILL_MODE_WINDING, two, 2, &g));
    CHECK(g->GetSourceGeometryCount() == 2 && g->GetFillMode() == D2D1_FILL_MODE_WINDING && count(r) == 2);
    ID2D1Geometry *back[2];
    g->GetSourceGeometries(back, 2);
    CHECK(back[0] == r && back[1] == e);
    OK(back[1]->GetBounds(NULL, &b)); NEAR(b.left, 10, 0.01);
    back[0]->Release(); back[1]->Release();
    OK(g->GetBounds(NULL, &b)); NEAR(b.left, 10, 0.01); NEAR(b.right, 110, 0.01);
    GONE(g);
    ID2D1TransformedGeometry *tg;
    OK(factory->CreateTransformedGeometry(r, D2D1::Matrix3x2F::Rotation(90), &tg));
    OK(tg->GetBounds(NULL, &b)); NEAR(b.left, -70, 0.01); NEAR(b.top, 10, 0.01);
    GONE(tg);

    // Strokes: caps, dashes, and lines that keep their width.
    float dashes[] = { 2, 1 };
    ID2D1StrokeStyle *st;
    IS(factory->CreateStrokeStyle(D2D1::StrokeStyleProperties(), dashes, 2, &st), E_INVALIDARG);
    IS(factory->CreateStrokeStyle(D2D1::StrokeStyleProperties(D2D1_CAP_STYLE_FLAT, D2D1_CAP_STYLE_FLAT, D2D1_CAP_STYLE_FLAT, D2D1_LINE_JOIN_MITER, 10, D2D1_DASH_STYLE_CUSTOM), NULL, 0, &st), E_INVALIDARG);
    OK(factory->CreateStrokeStyle(D2D1::StrokeStyleProperties(D2D1_CAP_STYLE_TRIANGLE, D2D1_CAP_STYLE_ROUND, D2D1_CAP_STYLE_SQUARE, D2D1_LINE_JOIN_ROUND, 3, D2D1_DASH_STYLE_CUSTOM, 0.5f), dashes, 2, &st));
    CHECK(st->GetStartCap() == D2D1_CAP_STYLE_TRIANGLE && st->GetEndCap() == D2D1_CAP_STYLE_ROUND && st->GetDashCap() == D2D1_CAP_STYLE_SQUARE && st->GetLineJoin() == D2D1_LINE_JOIN_ROUND && st->GetMiterLimit() == 3 && st->GetDashOffset() == 0.5f && st->GetDashStyle() == D2D1_DASH_STYLE_CUSTOM && st->GetDashesCount() == 2);
    float got[3];
    st->GetDashes(got, 3);
    CHECK(got[0] == 2 && got[1] == 1 && got[2] == 0);
    GONE(st);
    ID2D1PathGeometry *l = path([](ID2D1GeometrySink *s) { s->BeginFigure(D2D1::Point2F(0, 0), D2D1_FIGURE_BEGIN_HOLLOW); s->AddLine(D2D1::Point2F(100, 0)); s->EndFigure(D2D1_FIGURE_END_OPEN); });
    struct { D2D1_CAP_STYLE a, b; double area, left, right; } caps[] = { { D2D1_CAP_STYLE_FLAT, D2D1_CAP_STYLE_FLAT, 1000, 0, 100 }, { D2D1_CAP_STYLE_SQUARE, D2D1_CAP_STYLE_SQUARE, 1100, -5, 105 }, { D2D1_CAP_STYLE_ROUND, D2D1_CAP_STYLE_ROUND, 1000 + M_PI * 25, -5, 105 },
        { D2D1_CAP_STYLE_TRIANGLE, D2D1_CAP_STYLE_FLAT, 1025, -5, 100 }, { D2D1_CAP_STYLE_FLAT, D2D1_CAP_STYLE_SQUARE, 1050, 0, 105 } };
    auto stroked = [&](ID2D1Geometry *g, float width, ID2D1StrokeStyle *st, const D2D1_MATRIX_3X2_F &m) { ID2D1PathGeometry *p; ID2D1GeometrySink *s; float v = -1; factory->CreatePathGeometry(&p); p->Open(&s); g->Widen(width, st, m, 0.01f, s); s->Close(); s->Release(); p->ComputeArea(NULL, 0.01f, &v); p->Release(); return v; };
    for (auto &c : caps) {
        OK(factory->CreateStrokeStyle(D2D1::StrokeStyleProperties(c.a, c.b), NULL, 0, &st));
        OK(l->GetWidenedBounds(10, st, NULL, &b));
        NEAR(b.left, c.left, 0.05); NEAR(b.right, c.right, 0.05);
        NEAR(stroked(l, 10, st, D2D1::Matrix3x2F::Identity()), c.area, 0.7);
        GONE(st);
    }
    OK(factory->CreateStrokeStyle(D2D1::StrokeStyleProperties(D2D1_CAP_STYLE_FLAT, D2D1_CAP_STYLE_FLAT, D2D1_CAP_STYLE_FLAT, D2D1_LINE_JOIN_MITER, 10, D2D1_DASH_STYLE_CUSTOM), dashes, 2, &st));
    NEAR(stroked(l, 10, st, D2D1::Matrix3x2F::Identity()), 700, 1);       // 20 on, 10 off
    GONE(st);
    ID2D1StrokeStyle1 *s1;
    D2D1_STROKE_STYLE_PROPERTIES1 q = {};
    q.miterLimit = 10;
    q.transformType = D2D1_STROKE_TRANSFORM_TYPE_FIXED;
    OK(factory->CreateStrokeStyle(q, NULL, 0, &s1));
    CHECK(s1->GetStrokeTransformType() == D2D1_STROKE_TRANSFORM_TYPE_FIXED);
    NEAR(stroked(l, 10, NULL, D2D1::Matrix3x2F::Scale(3, 3)), 9000, 1);
    NEAR(stroked(l, 10, s1, D2D1::Matrix3x2F::Scale(3, 3)), 3000, 1);
    GONE(s1);
    GONE(l);

    ID2D1Factory *f;
    r->GetFactory(&f); CHECK(f == factory); f->Release();
    GONE(r); GONE(e); GONE(circle); GONE(rr); GONE(small); GONE(far_); GONE(cross); GONE(odd); GONE(full);
}

static void functions() {
    D2D1_MATRIX_3X2_F m;
    D2D1MakeRotateMatrix(90, D2D1::Point2F(10, 10), &m);
    CHECK(m._11 == 0 && m._12 == 1 && m._21 == -1 && m._22 == 0 && m._31 == 20 && m._32 == 0);
    D2D1MakeSkewMatrix(45, 0, D2D1::Point2F(0, 10), &m);
    NEAR(m._21, 1, 1e-5); NEAR(m._31, -10, 1e-4); NEAR(m._12, 0, 1e-6);
    m = D2D1::Matrix3x2F(2, 0, 0, 4, 6, 8);
    CHECK(D2D1IsMatrixInvertible(&m) && D2D1InvertMatrix(&m));
    CHECK(m._11 == 0.5f && m._22 == 0.25f && m._31 == -3 && m._32 == -2);
    m = D2D1::Matrix3x2F(1, 1, 1, 1, 0, 0);
    CHECK(!D2D1IsMatrixInvertible(&m) && !D2D1InvertMatrix(&m));
    auto convert = function<D2D1_COLOR_F WINAPI(D2D1_COLOR_SPACE, D2D1_COLOR_SPACE, const D2D1_COLOR_F *)>(L"d2d1.dll", "D2D1ConvertColorSpace");
    auto sincos_ = function<void WINAPI(float, float *, float *)>(L"d2d1.dll", "D2D1SinCos");
    auto tan_ = function<float WINAPI(float)>(L"d2d1.dll", "D2D1Tan");
    auto length = function<float WINAPI(float, float, float)>(L"d2d1.dll", "D2D1Vec3Length");
    D2D1_COLOR_F half = { 0.5f, 1, 0, 0.25f }, c = convert(D2D1_COLOR_SPACE_SRGB, D2D1_COLOR_SPACE_SCRGB, &half);
    NEAR(c.r, 0.21404, 1e-4); NEAR(c.g, 1, 1e-5); CHECK(c.b == 0 && c.a == 0.25f);
    float s, k;
    sincos_(1, &s, &k);
    NEAR(s, sin(1), 1e-6); NEAR(k, cos(1), 1e-6); NEAR(tan_(1), tan(1), 1e-5); NEAR(length(2, 3, 6), 7, 1e-5);
    m = D2D1::Matrix3x2F::Scale(2, 5) * D2D1::Matrix3x2F::Rotation(30);
    NEAR(D2D1ComputeMaximumScaleFactor(&m), 5, 1e-4);
    // Of a square, whose inner points are at thirds.
    D2D1_POINT_2F p[4][4], i11, i12, i21, i22;
    for (int i = 0; i < 4; i++) for (int j = 0; j < 4; j++) p[i][j] = { (float)j, (float)i };
    D2D1GetGradientMeshInteriorPointsFromCoonsPatch(&p[0][0], &p[0][1], &p[0][2], &p[0][3], &p[1][0], &p[1][3], &p[2][0], &p[2][3], &p[3][0], &p[3][1], &p[3][2], &p[3][3], &i11, &i12, &i21, &i22);
    NEAR(i11.x, 1, 1e-4); NEAR(i11.y, 1, 1e-4); NEAR(i12.x, 2, 1e-4); NEAR(i12.y, 1, 1e-4); NEAR(i21.x, 1, 1e-4); NEAR(i21.y, 2, 1e-4); NEAR(i22.x, 2, 1e-4); NEAR(i22.y, 2, 1e-4);

    ID2D1Factory *f = nullptr;
    IS(D2D1CreateFactory((D2D1_FACTORY_TYPE)7, __uuidof(ID2D1Factory), NULL, PP(f)), E_INVALIDARG);
    IS(D2D1CreateFactory(D2D1_FACTORY_TYPE_SINGLE_THREADED, __uuidof(IWICBitmap), NULL, PP(f)), E_NOINTERFACE);
    // Programs may import the first five by number.
    HMODULE d2 = GetModuleHandleA("d2d1.dll"); const char *numbered[] = { "D2D1CreateFactory", "D2D1MakeRotateMatrix", "D2D1MakeSkewMatrix", "D2D1IsMatrixInvertible", "D2D1InvertMatrix" };
    for (int i = 0; i < 5; i++) CHECK(GetProcAddress(d2, MAKEINTRESOURCEA(i + 1)) && GetProcAddress(d2, MAKEINTRESOURCEA(i + 1)) == GetProcAddress(d2, numbered[i]));
    OK(D2D1CreateFactory(D2D1_FACTORY_TYPE_MULTI_THREADED, __uuidof(ID2D1Factory), NULL, PP(f)));
    ID2D1Multithread *mt;
    OK(f->QueryInterface(__uuidof(ID2D1Multithread), PP(mt)));
    CHECK(mt->GetMultithreadProtected());
    mt->Enter(); mt->Enter(); mt->Leave(); mt->Leave();
    mt->Release();
    GONE(f);
    OK(factory->QueryInterface(__uuidof(ID2D1Multithread), PP(mt))); CHECK(!mt->GetMultithreadProtected()); mt->Release();
    ID2D1Factory5 *f5;
    OK(factory->QueryInterface(__uuidof(ID2D1Factory5), PP(f5))); f5->Release();
    ID2D1DrawingStateBlock1 *b;
    OK(factory->CreateDrawingStateBlock(&b));
    D2D1_DRAWING_STATE_DESCRIPTION1 d;
    b->GetDescription(&d);
    CHECK(d.antialiasMode == D2D1_ANTIALIAS_MODE_PER_PRIMITIVE && d.transform._11 == 1 && d.unitMode == D2D1_UNIT_MODE_DIPS);
    GONE(b);
    UINT32 given, there;
    std::vector<CLSID> ids(100);
    OK(factory->GetRegisteredEffects(ids.data(), 100, &given, &there)); CHECK(given == there && there > 40);
    IS(factory->UnregisterEffect(CLSID_D2D1Flood), D2DERR_EFFECT_IS_NOT_REGISTERED);
}

// A picture to draw in, and its pixels as numbers 0xAARRGGBB.
struct Canvas {
    IWICBitmap *bitmap = nullptr;
    ID2D1RenderTarget *t = nullptr;
    ID2D1DeviceContext *c = nullptr;
    UINT w, h;
    Canvas(UINT w, UINT h, float dpi = 96, REFGUID format = GUID_WICPixelFormat32bppPBGRA) : w(w), h(h) {
        HRESULT r = wic->CreateBitmap(w, h, format, WICBitmapCacheOnLoad, &bitmap);
        checks++;
        if (SUCCEEDED(r)) r = factory->CreateWicBitmapRenderTarget(bitmap, D2D1::RenderTargetProperties(D2D1_RENDER_TARGET_TYPE_DEFAULT, D2D1::PixelFormat(), dpi, dpi), &t);
        if (SUCCEEDED(r)) r = t->QueryInterface(__uuidof(ID2D1DeviceContext), PP(c));
        if (FAILED(r)) { fail("a target", __LINE__, r); ExitProcess(1); }
        t->BeginDraw();
        t->Clear(Color(Color::White));
    }
    ~Canvas() { if (c) c->Release(); if (t) { ULONG n = t->Release(); checks++; if (n) fail("the target has references left", __LINE__, n); } if (bitmap) { ULONG n = bitmap->Release(); checks++; if (n) fail("the bitmap has references left", __LINE__, n); } }
    std::vector<UINT32> px;
    HRESULT end() { HRESULT r = t->EndDraw(); px.assign(w * h, 0); bitmap->CopyPixels(NULL, w * 4, w * h * 4, (BYTE *)px.data()); return r; }
    void again(D2D1_COLOR_F c = Color(Color::White)) { t->BeginDraw(); t->SetTransform(D2D1::Matrix3x2F::Identity()); t->Clear(c); }
    UINT32 at(int x, int y) { return px[y * w + x]; }
    void save(const char *name) {
        if (!folder) return;
        IWICStream *s; IWICBitmapEncoder *e; IWICBitmapFrameEncode *f; IPropertyBag2 *b;
        wchar_t to[MAX_PATH];
        swprintf(to, MAX_PATH, L"%hs\\%hs.png", folder, name);
        OK(wic->CreateStream(&s)); OK(s->InitializeFromFilename(to, GENERIC_WRITE));
        OK(wic->CreateEncoder(GUID_ContainerFormatPng, NULL, &e)); OK(e->Initialize(s, WICBitmapEncoderNoCache));
        OK(e->CreateNewFrame(&f, &b)); OK(f->Initialize(b)); OK(f->WriteSource(bitmap, NULL)); OK(f->Commit()); OK(e->Commit());
        f->Release(); b->Release(); e->Release(); s->Release();
    }
};
static bool like(UINT32 a, UINT32 b, int by) { for (int i = 0; i < 32; i += 8) if (abs((int)(a >> i & 255) - (int)(b >> i & 255)) > by) return false; return true; }
#define PIXEL(c, x, y, wanted, by) do { UINT32 p_ = (c).at(x, y); checks++; if (!like(p_, wanted, by)) { char t_[200]; snprintf(t_, sizeof t_, "pixel %d, %d is %08x, not %08x", x, y, p_, (UINT32)(wanted)); fail(t_, __LINE__, 0); } } while (0)
static ID2D1SolidColorBrush *solid(ID2D1RenderTarget *t, D2D1_COLOR_F c) { ID2D1SolidColorBrush *b = nullptr; t->CreateSolidColorBrush(c, &b); return b; }
static ID2D1Bitmap1 *bits(ID2D1DeviceContext *c, UINT w, UINT h, std::function<UINT32(int, int)> f, D2D1_BITMAP_OPTIONS o = D2D1_BITMAP_OPTIONS_NONE) {
    std::vector<UINT32> p(w * h);
    for (UINT y = 0; y < h; y++) for (UINT x = 0; x < w; x++) p[y * w + x] = f(x, y);
    ID2D1Bitmap1 *b = nullptr;
    HRESULT r = c->CreateBitmap(D2D1::SizeU(w, h), p.data(), w * 4, D2D1::BitmapProperties1(o, D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED)), &b);
    if (FAILED(r)) fail("a bitmap", __LINE__, r);
    return b;
}

static void shapes() {
    Canvas v(200, 200);
    ID2D1SolidColorBrush *red = solid(v.t, Color(1, 0, 0)), *blue = solid(v.t, Color(0, 0, 1, 0.5f));
    D2D1_COLOR_F c = blue->GetColor();
    CHECK(c.b == 1 && c.a == 0.5f);
    v.t->FillRectangle(D2D1::RectF(10, 10, 50, 50), red);
    v.t->FillRectangle(D2D1::RectF(30, 30, 70, 70), blue);
    v.t->FillRectangle(D2D1::RectF(100.5f, 10, 110, 20), red);
    v.t->FillEllipse(D2D1::Ellipse(D2D1::Point2F(150, 50), 30, 30), red);
    v.t->DrawRectangle(D2D1::RectF(20, 100, 80, 160), red, 4);
    v.t->DrawLine(D2D1::Point2F(100, 100), D2D1::Point2F(180, 100), red, 2);
    v.t->FillRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(100, 120, 180, 180), 20, 20), blue);
    OK(v.end());
    PIXEL(v, 10, 10, 0xffff0000, 0); PIXEL(v, 9, 10, 0xffffffff, 0); PIXEL(v, 49, 20, 0xffff0000, 0); PIXEL(v, 50, 20, 0xffffffff, 0);
    PIXEL(v, 40, 40, 0xff7f007f, 1); PIXEL(v, 60, 60, 0xff7f7fff, 1);
    PIXEL(v, 100, 15, 0xffff7f7f, 1); PIXEL(v, 101, 15, 0xffff0000, 0);
    PIXEL(v, 150, 50, 0xffff0000, 0); PIXEL(v, 122, 22, 0xffffffff, 0); PIXEL(v, 121, 50, 0xffff0000, 40);
    PIXEL(v, 18, 130, 0xffff0000, 0); PIXEL(v, 21, 130, 0xffff0000, 0); PIXEL(v, 22, 130, 0xffffffff, 0); PIXEL(v, 17, 130, 0xffffffff, 0);
    PIXEL(v, 140, 99, 0xffff0000, 0); PIXEL(v, 140, 100, 0xffff0000, 0); PIXEL(v, 140, 101, 0xffffffff, 0);
    PIXEL(v, 101, 121, 0xffffffff, 0); PIXEL(v, 140, 150, 0xff7f7fff, 1);
    // Another resolution, a transform, no antialiasing, a clip.
    v.again();
    v.t->SetDpi(192, 192);
    D2D1_SIZE_F s = v.t->GetSize();
    CHECK(s.width == 100 && s.height == 100);
    v.t->FillRectangle(D2D1::RectF(0, 0, 10, 10), red);
    v.t->SetDpi(96, 96);
    v.t->SetTransform(D2D1::Matrix3x2F::Rotation(90) * D2D1::Matrix3x2F::Translation(100, 50));
    v.t->FillRectangle(D2D1::RectF(0, 0, 20, 10), red);
    v.t->SetTransform(D2D1::Matrix3x2F::Identity());
    v.t->SetAntialiasMode(D2D1_ANTIALIAS_MODE_ALIASED);
    v.t->FillRectangle(D2D1::RectF(150.4f, 10.4f, 160.6f, 20.6f), red);
    v.t->SetAntialiasMode(D2D1_ANTIALIAS_MODE_PER_PRIMITIVE);
    v.t->PushAxisAlignedClip(D2D1::RectF(20, 100, 40, 120), D2D1_ANTIALIAS_MODE_PER_PRIMITIVE);
    v.t->FillRectangle(D2D1::RectF(0, 90, 200, 200), blue);
    v.t->Clear(Color(0, 1, 0));
    v.t->PopAxisAlignedClip();
    OK(v.end());
    PIXEL(v, 19, 19, 0xffff0000, 0); PIXEL(v, 20, 20, 0xffffffff, 0);
    PIXEL(v, 95, 60, 0xffff0000, 0); PIXEL(v, 89, 60, 0xffffffff, 0); PIXEL(v, 95, 71, 0xffffffff, 0);
    PIXEL(v, 150, 10, 0xffff0000, 0); PIXEL(v, 160, 20, 0xffff0000, 0); PIXEL(v, 161, 20, 0xffffffff, 0); PIXEL(v, 149, 10, 0xffffffff, 0);
    PIXEL(v, 20, 100, 0xff00ff00, 0); PIXEL(v, 39, 119, 0xff00ff00, 0); PIXEL(v, 40, 119, 0xffffffff, 0); PIXEL(v, 19, 100, 0xffffffff, 0);
    // The five blends.
    UINT32 wanted[] = { 0xff7f7fff, 0x7f00007f, 0xff7f7fff, 0xffffffff, 0xffffffff };
    v.again();
    for (int i = 0; i < 5; i++) { v.c->SetPrimitiveBlend((D2D1_PRIMITIVE_BLEND)i); v.t->FillRectangle(D2D1::RectF(i * 20, 0, i * 20 + 10, 10), blue); }
    v.c->SetPrimitiveBlend(D2D1_PRIMITIVE_BLEND_SOURCE_OVER);
    OK(v.end());
    for (int i = 0; i < 5; i++) PIXEL(v, i * 20 + 5, 5, wanted[i], 1);
    v.c->SetUnitMode(D2D1_UNIT_MODE_PIXELS);
    CHECK(v.c->GetUnitMode() == D2D1_UNIT_MODE_PIXELS);
    v.c->SetUnitMode(D2D1_UNIT_MODE_DIPS);
    // A mesh and a path with a hole.
    v.again();
    ID2D1Mesh *m;
    ID2D1TessellationSink *ts;
    OK(v.t->CreateMesh(&m)); OK(m->Open(&ts));
    D2D1_TRIANGLE tr[] = { { { 0, 0 }, { 40, 0 }, { 0, 40 } }, { { 40, 0 }, { 0, 40 }, { 40, 40 } } };
    ts->AddTriangles(tr, 2); OK(ts->Close()); ts->Release();
    v.t->SetAntialiasMode(D2D1_ANTIALIAS_MODE_ALIASED);
    v.t->FillMesh(m, blue);
    v.t->SetAntialiasMode(D2D1_ANTIALIAS_MODE_PER_PRIMITIVE);
    ID2D1PathGeometry *g = path([](ID2D1GeometrySink *s) { for (int i : { 0, 10 }) { s->BeginFigure(D2D1::Point2F(100 + i, 100 + i), D2D1_FIGURE_BEGIN_FILLED); s->AddLine(D2D1::Point2F(150 - i, 100 + i)); s->AddLine(D2D1::Point2F(150 - i, 150 - i)); s->AddLine(D2D1::Point2F(100 + i, 150 - i)); s->EndFigure(D2D1_FIGURE_END_CLOSED); } });
    v.t->FillGeometry(g, red);
    OK(v.end());
    PIXEL(v, 20, 20, 0xff7f7fff, 1); PIXEL(v, 19, 20, 0xff7f7fff, 1); PIXEL(v, 39, 39, 0xff7f7fff, 1); PIXEL(v, 41, 20, 0xffffffff, 0);
    PIXEL(v, 105, 105, 0xffff0000, 0); PIXEL(v, 125, 125, 0xffffffff, 0);
    GONE(m); GONE(g); GONE(red); GONE(blue);
}

static void brushes() {
    Canvas v(200, 100);
    ID2D1GradientStopCollection *s;
    D2D1_GRADIENT_STOP stops[] = { { 0, Color(1, 0, 0) }, { 1, Color(0, 0, 1) } };
    OK(v.t->CreateGradientStopCollection(stops, 2, D2D1_GAMMA_2_2, D2D1_EXTEND_MODE_CLAMP, &s));
    CHECK(s->GetGradientStopCount() == 2 && s->GetExtendMode() == D2D1_EXTEND_MODE_CLAMP);
    ID2D1LinearGradientBrush *l;
    OK(v.t->CreateLinearGradientBrush(D2D1::LinearGradientBrushProperties(D2D1::Point2F(50, 0), D2D1::Point2F(150, 0)), s, &l));
    D2D1_POINT_2F e = l->GetEndPoint(); CHECK(e.x == 150);
    v.t->FillRectangle(D2D1::RectF(0, 0, 200, 50), l);
    ID2D1RadialGradientBrush *r;
    OK(v.t->CreateRadialGradientBrush(D2D1::RadialGradientBrushProperties(D2D1::Point2F(100, 75), D2D1::Point2F(0, 0), 20, 20), s, &r));
    CHECK(r->GetRadiusX() == 20);
    v.t->FillRectangle(D2D1::RectF(0, 50, 200, 100), r);
    OK(v.end());
    PIXEL(v, 10, 10, 0xffff0000, 1); PIXEL(v, 190, 10, 0xff0000ff, 1); PIXEL(v, 100, 10, 0xff7e0080, 2); PIXEL(v, 75, 10, 0xffbf0040, 2);
    PIXEL(v, 100, 75, 0xfff60009, 4); PIXEL(v, 110, 75, 0xff790086, 4); PIXEL(v, 130, 75, 0xff0000ff, 1);
    v.save("gradients");
    // Bitmap brushes: again and again, mirrored, clamped; and from a list.
    v.again();
    ID2D1Bitmap1 *b = bits(v.c, 4, 4, [](int x, int y) { return x < 2 ? 0xffff0000 : 0xff00ff00; });
    ID2D1BitmapBrush *bb;
    OK(v.t->CreateBitmapBrush(b, D2D1::BitmapBrushProperties(D2D1_EXTEND_MODE_WRAP, D2D1_EXTEND_MODE_CLAMP, D2D1_BITMAP_INTERPOLATION_MODE_NEAREST_NEIGHBOR), &bb));
    v.t->FillRectangle(D2D1::RectF(0, 0, 40, 10), bb);
    bb->SetExtendModeX(D2D1_EXTEND_MODE_MIRROR);
    v.t->FillRectangle(D2D1::RectF(0, 10, 40, 20), bb);
    bb->SetExtendModeX(D2D1_EXTEND_MODE_CLAMP);
    v.t->FillRectangle(D2D1::RectF(0, 20, 40, 30), bb);
    bb->SetExtendModeX(D2D1_EXTEND_MODE_WRAP); bb->SetTransform(D2D1::Matrix3x2F::Scale(5, 5)); bb->SetOpacity(0.5f);
    v.t->FillRectangle(D2D1::RectF(0, 30, 40, 40), bb);
    OK(v.end());
    PIXEL(v, 5, 5, 0xffff0000, 0); PIXEL(v, 7, 5, 0xff00ff00, 0); PIXEL(v, 5, 15, 0xff00ff00, 0); PIXEL(v, 7, 15, 0xffff0000, 0); PIXEL(v, 30, 25, 0xff00ff00, 0);
    PIXEL(v, 5, 35, 0xffff7f7f, 1); PIXEL(v, 15, 35, 0xff7fff7f, 1); PIXEL(v, 25, 35, 0xffff7f7f, 1);
    ID2D1ImageBrush *ib;
    OK(v.c->CreateImageBrush(b, D2D1::ImageBrushProperties(D2D1::RectF(1, 0, 3, 4), D2D1_EXTEND_MODE_WRAP, D2D1_EXTEND_MODE_WRAP, D2D1_INTERPOLATION_MODE_NEAREST_NEIGHBOR), &ib));
    v.again();
    v.t->FillRectangle(D2D1::RectF(0, 0, 40, 40), ib);
    OK(v.end());
    PIXEL(v, 0, 0, 0xffff0000, 0); PIXEL(v, 1, 0, 0xff00ff00, 0); PIXEL(v, 2, 9, 0xffff0000, 0); PIXEL(v, 39, 39, 0xff00ff00, 0);
    GONE(ib); GONE(bb); GONE(b); GONE(l); GONE(r); GONE(s);
}

static void bitmaps() {
    Canvas v(100, 100);
    ID2D1Bitmap1 *b = bits(v.c, 10, 10, [](int x, int y) { return 0xff000000 | x * 20 << 16 | y * 20 << 8; });
    D2D1_SIZE_F s = b->GetSize();
    CHECK(s.width == 10 && b->GetPixelSize().height == 10 && b->GetPixelFormat().format == DXGI_FORMAT_B8G8R8A8_UNORM);
    v.t->DrawBitmap(b, D2D1::RectF(5, 5, 15, 15));
    v.t->DrawBitmap(b, D2D1::RectF(20, 0, 60, 40), 1, D2D1_BITMAP_INTERPOLATION_MODE_NEAREST_NEIGHBOR);
    v.t->DrawBitmap(b, D2D1::RectF(60, 0, 100, 40), 0.5f, D2D1_BITMAP_INTERPOLATION_MODE_LINEAR, D2D1::RectF(2, 2, 6, 6));
    v.c->DrawBitmap(b, D2D1::RectF(0, 50, 5, 55), 1, D2D1_INTERPOLATION_MODE_HIGH_QUALITY_CUBIC, NULL, NULL);
    v.c->DrawImage(b, D2D1::Point2F(50, 50), D2D1::RectF(5, 5, 10, 10));
    OK(v.end());
    PIXEL(v, 5, 5, 0xff000000, 0); PIXEL(v, 14, 5, 0xffb40000, 0); PIXEL(v, 14, 14, 0xffb4b400, 0); PIXEL(v, 15, 14, 0xffffffff, 0);
    PIXEL(v, 20, 0, 0xff000000, 0); PIXEL(v, 59, 0, 0xffb40000, 0); PIXEL(v, 24, 4, 0xff141400, 0);
    PIXEL(v, 80, 20, 0xffa3a37f, 1); PIXEL(v, 1, 51, 0xff323200, 4); PIXEL(v, 50, 50, 0xff646400, 0); PIXEL(v, 54, 54, 0xffb4b400, 0); PIXEL(v, 55, 54, 0xffffffff, 0);
    // Copies, and Map.
    ID2D1Bitmap1 *cpu;
    OK(v.c->CreateBitmap(D2D1::SizeU(10, 10), NULL, 0, D2D1::BitmapProperties1(D2D1_BITMAP_OPTIONS_CPU_READ | D2D1_BITMAP_OPTIONS_CANNOT_DRAW, b->GetPixelFormat()), &cpu));
    OK(cpu->CopyFromBitmap(NULL, b, NULL));
    D2D1_POINT_2U to = { 5, 5 };
    D2D1_RECT_U part = { 0, 0, 2, 2 };
    OK(cpu->CopyFromBitmap(&to, b, &part));
    D2D1_RECT_U far_ = { 0, 0, 11, 2 };
    IS(cpu->CopyFromBitmap(NULL, b, &far_), E_INVALIDARG);
    UINT32 one = 0x12345678;
    D2D1_RECT_U dot = { 9, 9, 10, 10 };
    OK(cpu->CopyFromMemory(&dot, &one, 4));
    D2D1_MAPPED_RECT m, no;
    OK(cpu->Map(D2D1_MAP_OPTIONS_READ, &m));
    IS(cpu->Map(D2D1_MAP_OPTIONS_READ, &no), D2DERR_WRONG_STATE);
    auto at = [&](int x, int y) { return *(UINT32 *)(m.bits + y * m.pitch + x * 4); };
    CHECK(at(4, 4) == 0xff505000 && at(5, 5) == 0xff000000 && at(6, 5) == 0xff140000 && at(9, 9) == 0x12345678);
    OK(cpu->Unmap());
    IS(cpu->Unmap(), D2DERR_WRONG_STATE);
    IS(b->Map(D2D1_MAP_OPTIONS_READ, &no), E_INVALIDARG);
    OK(cpu->CopyFromRenderTarget(NULL, v.t, &part));
    v.again();
    v.t->DrawBitmap(cpu);
    IS(v.end(), D2DERR_BITMAP_CANNOT_DRAW);
    ID2D1Bitmap *bad;
    IS(v.t->CreateBitmap(D2D1::SizeU(4, 4), NULL, 0, D2D1::BitmapProperties(D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_STRAIGHT)), &bad), D2DERR_UNSUPPORTED_PIXEL_FORMAT);
    IS(v.t->CreateBitmap(D2D1::SizeU(4, 4), NULL, 0, D2D1::BitmapProperties(D2D1::PixelFormat(DXGI_FORMAT_D32_FLOAT, D2D1_ALPHA_MODE_PREMULTIPLIED)), &bad), D2DERR_UNSUPPORTED_PIXEL_FORMAT);
    // Every format that can be drawn from: one pixel of half red.
    struct { DXGI_FORMAT f; D2D1_ALPHA_MODE a; BYTE at[16]; UINT size; UINT32 wanted; } formats[] = {
        { DXGI_FORMAT_R8G8B8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED, { 128, 0, 0, 128 }, 4, 0xffff7f7f }, { DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_IGNORE, { 0, 0, 128, 0 }, 4, 0xff800000 }, { DXGI_FORMAT_B8G8R8X8_UNORM, D2D1_ALPHA_MODE_IGNORE, { 0, 0, 128, 0 }, 4, 0xff800000 },
        { DXGI_FORMAT_R16G16B16A16_FLOAT, D2D1_ALPHA_MODE_PREMULTIPLIED, { 0, 0x38, 0, 0, 0, 0, 0, 0x38 }, 8, 0xffff8080 }, { DXGI_FORMAT_R32G32B32A32_FLOAT, D2D1_ALPHA_MODE_PREMULTIPLIED, { 0, 0, 0, 0x3f, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0x3f }, 16, 0xffff8080 },
        { DXGI_FORMAT_R16G16B16A16_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED, { 0, 0x80, 0, 0, 0, 0, 0, 0x80 }, 8, 0xffff7f7f }, { DXGI_FORMAT_A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED, { 128 }, 1, 0xff7f7f7f } };
    for (auto &f : formats) {
        ID2D1Bitmap *o;
        OK(v.t->CreateBitmap(D2D1::SizeU(1, 1), f.at, f.size, D2D1::BitmapProperties(D2D1::PixelFormat(f.f, f.a)), &o));
        v.again();
        v.t->DrawBitmap(o, D2D1::RectF(0, 0, 10, 10));
        OK(v.end());
        PIXEL(v, 5, 5, f.wanted, 1);
        GONE(o);
    }
    // A block of BC1: both colors, and what is between.
    BYTE block[8] = { 0x00, 0xf8, 0x1f, 0x00, 0xE4, 0xE4, 0xE4, 0xE4 };
    ID2D1Bitmap *bc;
    OK(v.t->CreateBitmap(D2D1::SizeU(4, 4), block, 8, D2D1::BitmapProperties(D2D1::PixelFormat(DXGI_FORMAT_BC1_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED)), &bc));
    CHECK(bc->GetPixelFormat().format == DXGI_FORMAT_BC1_UNORM);
    v.again();
    v.t->DrawBitmap(bc);
    OK(v.end());
    PIXEL(v, 0, 0, 0xffff0000, 0); PIXEL(v, 1, 1, 0xff0000ff, 0); PIXEL(v, 2, 2, 0xffaa0055, 1); PIXEL(v, 3, 3, 0xff5500aa, 1);
    GONE(bc);
    // An opacity mask, and a compatible target.
    BYTE alpha[2] = { 0, 255 };
    ID2D1Bitmap *mask;
    OK(v.t->CreateBitmap(D2D1::SizeU(2, 1), alpha, 2, D2D1::BitmapProperties(D2D1::PixelFormat(DXGI_FORMAT_A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED)), &mask));
    ID2D1SolidColorBrush *red = solid(v.t, Color(1, 0, 0));
    ID2D1BitmapRenderTarget *rt;
    OK(v.t->CreateCompatibleRenderTarget(D2D1::SizeF(20, 20), &rt));
    CHECK(rt->GetPixelSize().width == 20);
    ID2D1Bitmap *inner;
    OK(rt->GetBitmap(&inner));
    rt->BeginDraw(); rt->Clear(Color(0, 0, 0, 0)); rt->FillEllipse(D2D1::Ellipse(D2D1::Point2F(10, 10), 10, 10), red); OK(rt->EndDraw());
    v.again();
    v.t->SetAntialiasMode(D2D1_ANTIALIAS_MODE_ALIASED);
    v.t->FillOpacityMask(mask, red, D2D1_OPACITY_MASK_CONTENT_GRAPHICS, D2D1::RectF(0, 0, 2, 1), D2D1::RectF(0, 0, 2, 1));
    v.t->SetAntialiasMode(D2D1_ANTIALIAS_MODE_PER_PRIMITIVE);
    v.t->DrawBitmap(inner, D2D1::RectF(40, 40, 60, 60));
    OK(v.end());
    PIXEL(v, 0, 0, 0xffffffff, 0); PIXEL(v, 1, 0, 0xffff0000, 0); PIXEL(v, 50, 50, 0xffff0000, 0); PIXEL(v, 40, 40, 0xffffffff, 0);
    GONE(rt); GONE(inner); GONE(mask); GONE(red); GONE(cpu);
    // The same pixels under another object.
    ID2D1Bitmap *shared;
    OK(v.t->CreateSharedBitmap(__uuidof(ID2D1Bitmap), b, NULL, &shared));
    OK(b->CopyFromMemory(&dot, &one, 4));
    v.again(Color(0, 0, 0, 0));
    v.t->DrawBitmap(shared);
    OK(v.end());
    PIXEL(v, 9, 9, 0x12345678, 0);
    GONE(shared);
    GONE(b);
    // From WIC.
    IWICFormatConverter *fc;
    OK(wic->CreateFormatConverter(&fc));
    OK(fc->Initialize(v.bitmap, GUID_WICPixelFormat32bppPBGRA, WICBitmapDitherTypeNone, NULL, 0, WICBitmapPaletteTypeCustom));
    OK(v.t->CreateBitmapFromWicBitmap(fc, &shared)); CHECK(shared->GetPixelSize().width == 100);
    GONE(shared); fc->Release();
}

static void layers() {
    Canvas v(100, 100);
    ID2D1SolidColorBrush *red = solid(v.t, Color(1, 0, 0)), *blue = solid(v.t, Color(0, 0, 1));
    ID2D1EllipseGeometry *e;
    OK(factory->CreateEllipseGeometry(D2D1::Ellipse(D2D1::Point2F(50, 50), 30, 30), &e));
    ID2D1Layer *l;
    OK(v.t->CreateLayer(&l));
    v.t->PushLayer(D2D1::LayerParameters(D2D1::InfiniteRect(), e, D2D1_ANTIALIAS_MODE_PER_PRIMITIVE, D2D1::IdentityMatrix(), 0.5f), l);
    v.t->FillRectangle(D2D1::RectF(0, 0, 100, 100), red);
    v.t->FillRectangle(D2D1::RectF(50, 0, 100, 100), blue);
    v.t->PopLayer();
    v.t->PushLayer(D2D1::LayerParameters(D2D1::RectF(0, 0, 10, 10)), NULL);
    v.t->Clear(Color(0, 1, 0));
    v.t->PopLayer();
    OK(v.end());
    PIXEL(v, 40, 50, 0xffff7f7f, 1); PIXEL(v, 60, 50, 0xff7f7fff, 1); PIXEL(v, 15, 50, 0xffffffff, 0); PIXEL(v, 25, 25, 0xffffffff, 0); PIXEL(v, 5, 5, 0xff00ff00, 0); PIXEL(v, 11, 5, 0xffffffff, 0);
    // With a brush for the opacity, inside another layer and a clip.
    ID2D1GradientStopCollection *s;
    D2D1_GRADIENT_STOP stops[] = { { 0, Color(0, 0, 0, 0) }, { 1, Color(0, 0, 0, 1) } };
    OK(v.t->CreateGradientStopCollection(stops, 2, &s));
    ID2D1LinearGradientBrush *g;
    OK(v.t->CreateLinearGradientBrush(D2D1::LinearGradientBrushProperties(D2D1::Point2F(0, 0), D2D1::Point2F(100, 0)), s, &g));
    v.again();
    v.t->PushAxisAlignedClip(D2D1::RectF(0, 0, 100, 50), D2D1_ANTIALIAS_MODE_ALIASED);
    v.t->PushLayer(D2D1::LayerParameters(D2D1::InfiniteRect(), NULL, D2D1_ANTIALIAS_MODE_PER_PRIMITIVE, D2D1::IdentityMatrix(), 1, g), NULL);
    v.t->FillRectangle(D2D1::RectF(0, 0, 100, 100), red);
    v.t->PopLayer();
    v.t->PopAxisAlignedClip();
    OK(v.end());
    PIXEL(v, 0, 25, 0xfffffefe, 2); PIXEL(v, 50, 25, 0xffff7f7f, 2); PIXEL(v, 99, 25, 0xffff0101, 2); PIXEL(v, 50, 75, 0xffffffff, 0);
    GONE(g); GONE(s); GONE(l); GONE(e); GONE(red); GONE(blue);
}

static void errors() {
    Canvas v(20, 20);
    ID2D1SolidColorBrush *red = solid(v.t, Color(1, 0, 0));
    OK(v.end());
    D2D1_TAG a, b;
    v.t->BeginDraw();
    v.t->SetTags(1, 2);
    v.t->PopLayer();
    v.t->SetTags(3, 4);
    v.t->FillRectangle(D2D1::RectF(0, 0, 20, 20), red);           // not drawn any more
    IS(v.t->EndDraw(&a, &b), D2DERR_POP_CALL_DID_NOT_MATCH_PUSH);
    CHECK(a == 1 && b == 2);
    v.t->BeginDraw();
    v.t->PushAxisAlignedClip(D2D1::RectF(0, 0, 5, 5), D2D1_ANTIALIAS_MODE_ALIASED);
    v.t->PopLayer();
    IS(v.t->EndDraw(), D2DERR_POP_CALL_DID_NOT_MATCH_PUSH);
    v.t->BeginDraw();
    v.t->PushAxisAlignedClip(D2D1::RectF(0, 0, 5, 5), D2D1_ANTIALIAS_MODE_ALIASED);
    IS(v.t->EndDraw(), D2DERR_PUSH_POP_UNBALANCED);
    IS(v.t->EndDraw(), D2DERR_WRONG_STATE);
    v.t->FillRectangle(D2D1::RectF(0, 0, 20, 20), red);
    v.t->BeginDraw();
    IS(v.t->EndDraw(), D2DERR_WRONG_STATE);
    v.t->BeginDraw();
    OK(v.end());
    PIXEL(v, 10, 10, 0xffffffff, 0);
    // Another factory's things.
    ID2D1Factory *f;
    OK(D2D1CreateFactory(D2D1_FACTORY_TYPE_SINGLE_THREADED, &f));
    ID2D1EllipseGeometry *e;
    OK(f->CreateEllipseGeometry(D2D1::Ellipse(D2D1::Point2F(5, 5), 5, 5), &e));
    v.t->BeginDraw(); v.t->FillGeometry(e, red);
    IS(v.t->EndDraw(), D2DERR_WRONG_FACTORY);
    CHECK(count(f) == 2);
    GONE(e); GONE(f);
    // The state, kept and put back.
    ID2D1DrawingStateBlock *s;
    factory->CreateDrawingStateBlock((D2D1_DRAWING_STATE_DESCRIPTION *)NULL, NULL, &s);
    v.t->SetTransform(D2D1::Matrix3x2F::Scale(3, 3)); v.t->SetAntialiasMode(D2D1_ANTIALIAS_MODE_ALIASED); v.t->SetTags(7, 8);
    v.t->SaveDrawingState(s);
    v.t->SetTransform(D2D1::Matrix3x2F::Identity()); v.t->SetAntialiasMode(D2D1_ANTIALIAS_MODE_PER_PRIMITIVE); v.t->SetTags(0, 0);
    v.t->RestoreDrawingState(s);
    D2D1_MATRIX_3X2_F m;
    v.t->GetTransform(&m); v.t->GetTags(&a, &b);
    CHECK(m._11 == 3 && v.t->GetAntialiasMode() == D2D1_ANTIALIAS_MODE_ALIASED && a == 7 && b == 8);
    GONE(s); GONE(red);
    ID2D1HwndRenderTarget *h = nullptr;
    IS(v.t->QueryInterface(__uuidof(ID2D1BitmapRenderTarget), PP(h)), E_NOINTERFACE);
}

static void text() {
    Canvas v(300, 120);
    ID2D1SolidColorBrush *black = solid(v.t, Color(0, 0, 0)), *red = solid(v.t, Color(1, 0, 0));
    IDWriteTextFormat *f;
    OK(writes->CreateTextFormat(L"Segoe UI", NULL, DWRITE_FONT_WEIGHT_NORMAL, DWRITE_FONT_STYLE_NORMAL, DWRITE_FONT_STRETCH_NORMAL, 32, L"en-us", &f));
    v.t->DrawText(L"Drawn text", 10, f, D2D1::RectF(10, 10, 290, 60), black);
    IDWriteTextLayout *l;
    OK(writes->CreateTextLayout(L"A red word here", 15, f, 280, 50, &l));
    DWRITE_TEXT_RANGE r = { 2, 3 };
    OK(l->SetDrawingEffect(red, r)); OK(l->SetUnderline(TRUE, r));
    v.t->DrawTextLayout(D2D1::Point2F(10, 60), l, black);
    OK(v.end());
    v.save("text");
    auto ink = [&](int x0, int y0, int x1, int y1, bool colored) { int n = 0; for (int y = y0; y < y1; y++) for (int x = x0; x < x1; x++) { UINT32 p = v.at(x, y); int cr = p >> 16 & 255, cg = p >> 8 & 255; n += colored ? cr > 200 && cg < 100 : cr < 100; } return n; };
    CHECK(ink(0, 0, 300, 60, false) > 400 && ink(0, 0, 300, 60, true) == 0);
    CHECK(ink(0, 60, 300, 120, false) > 300 && ink(0, 60, 300, 120, true) > 150);
    // Cut at its box, and through a glyph run by hand.
    v.again();
    v.t->DrawText(L"WWWWWWWWWWWWWW", 14, f, D2D1::RectF(10, 10, 60, 40), black, D2D1_DRAW_TEXT_OPTIONS_CLIP);
    IDWriteFontCollection *c; IDWriteFontFamily *fam; IDWriteFont *font; IDWriteFontFace *face;
    OK(writes->GetSystemFontCollection(&c)); OK(c->GetFontFamily(0, &fam)); OK(fam->GetFont(0, &font)); OK(font->CreateFontFace(&face));
    UINT32 code = 'H'; UINT16 glyph; float advance = 50;
    OK(face->GetGlyphIndices(&code, 1, &glyph));
    DWRITE_GLYPH_RUN run = { face, 60, 1, &glyph, &advance, NULL, FALSE, 0 };
    v.t->DrawGlyphRun(D2D1::Point2F(100, 100), &run, black);
    v.t->SetTextAntialiasMode(D2D1_TEXT_ANTIALIAS_MODE_ALIASED);
    v.t->DrawGlyphRun(D2D1::Point2F(200, 100), &run, black);
    v.t->SetTextAntialiasMode(D2D1_TEXT_ANTIALIAS_MODE_DEFAULT);
    D2D1_RECT_F b;
    OK(v.c->GetGlyphRunWorldBounds(D2D1::Point2F(100, 100), &run, DWRITE_MEASURING_MODE_NATURAL, &b));
    CHECK(b.left >= 95 && b.right < 160 && b.bottom < 102 && b.top > 40 && b.top < 70);
    OK(v.end());
    CHECK(ink(0, 0, 60, 60, false) > 50 && ink(60, 0, 100, 60, false) == 0);
    CHECK(ink(95, 40, 160, 105, false) > 200);
    int between = 0;
    for (int y = 40; y < 105; y++) for (int x = 195; x < 280; x++) { UINT32 p = v.at(x, y) & 0xffffff; between += p && p != 0xffffff; }
    CHECK(between == 0);
    face->Release(); font->Release(); fam->Release(); c->Release();
    GONE(l); GONE(f); GONE(black); GONE(red);
}

// Effects.

static ID2D1Effect *effect(ID2D1DeviceContext *c, REFCLSID id, ID2D1Image *in = nullptr) { ID2D1Effect *e = nullptr; HRESULT r = c->CreateEffect(id, &e); checks++; if (FAILED(r)) fail("an effect", __LINE__, r); else if (in) e->SetInput(0, in); return e; }
static void effects() {
    Canvas v(100, 100);
    OK(v.end());
    ID2D1Bitmap1 *b = bits(v.c, 20, 20, [](int, int) { return 0xffff8000; });
    auto draw = [&](ID2D1Effect *e, float x = 0, float y = 0, D2D1_COLOR_F back = Color(0, 0, 0, 0)) { v.again(back); v.c->DrawImage(e, D2D1::Point2F(x, y)); HRESULT r = v.end(); checks++; if (FAILED(r)) fail("drawing an effect", __LINE__, r); };
    auto bounds = [&](ID2D1Effect *e) { ID2D1Image *i; D2D1_RECT_F r = {}; e->GetOutput(&i); v.c->GetImageLocalBounds(i, &r); i->Release(); return r; };
    ID2D1Effect *e = effect(v.c, CLSID_D2D1GaussianBlur, b);
    CHECK(e->GetPropertyCount() == 3 && e->GetInputCount() == 1 && e->GetPropertyIndex(L"BorderMode") == D2D1_GAUSSIANBLUR_PROP_BORDER_MODE && e->GetPropertyIndex(L"Nothing") == (UINT32)NO_PROPERTY);
    CHECK(e->GetValue<float>(D2D1_GAUSSIANBLUR_PROP_STANDARD_DEVIATION) == 3 && e->GetType(0) == D2D1_PROPERTY_TYPE_FLOAT && e->GetValueSize(0) == 4);
    WCHAR name[40];
    OK(e->GetPropertyName(0, name, 40)); CHECK(!wcscmp(name, L"StandardDeviation") && e->GetPropertyNameLength(0) == 17);
    OK(e->GetValue(D2D1_PROPERTY_DISPLAYNAME, D2D1_PROPERTY_TYPE_STRING, (BYTE *)name, sizeof name)); CHECK(!wcscmp(name, L"Gaussian Blur"));
    CLSID id; OK(e->GetValue(D2D1_PROPERTY_CLSID, &id)); CHECK(id == CLSID_D2D1GaussianBlur);
    IS(e->SetValue(9, 1.0f), D2DERR_INVALID_PROPERTY);
    IS(e->SetValue(0, D2D1_PROPERTY_TYPE_FLOAT, (const BYTE *)name, 8), E_INVALIDARG);
    IS(e->SetInputCount(2), E_INVALIDARG);
    ID2D1Properties *sub;
    OK(e->GetSubProperties(0, &sub));
    float def; OK(sub->GetValue(D2D1_SUBPROPERTY_DEFAULT, &def)); CHECK(def == 3);
    sub->Release();
    OK(e->SetValue(0, 2.0f));
    OK(e->SetValueByName(L"StandardDeviation", 2.0f));
    float by = 0;
    OK(e->GetValueByName(L"StandardDeviation", &by)); CHECK(by == 2);
    IS(e->SetValueByName(L"Nothing", 2.0f), D2DERR_INVALID_PROPERTY);
    D2D1_RECT_F r = bounds(e);
    CHECK(r.left == -6 && r.right == 26);
    draw(e, 30, 30);
    PIXEL(v, 40, 40, 0xffff8000, 1); PIXEL(v, 30, 40, 0x99994d00, 4); PIXEL(v, 23, 40, 0, 0); PIXEL(v, 29, 40, 0x66663300, 4);
    OK(e->SetValue(D2D1_GAUSSIANBLUR_PROP_BORDER_MODE, D2D1_BORDER_MODE_HARD));
    draw(e, 30, 30);
    PIXEL(v, 30, 30, 0xffff8000, 1); PIXEL(v, 29, 40, 0, 0);
    CHECK(count(b) == 2);
    GONE(e);
    e = effect(v.c, CLSID_D2D1Shadow, b);
    OK(e->SetValue(D2D1_SHADOW_PROP_COLOR, D2D1::Vector4F(0, 0, 1, 0.5f)));
    draw(e, 40, 40); PIXEL(v, 50, 50, 0x80000080, 1);
    GONE(e);
    e = effect(v.c, CLSID_D2D1ColorMatrix, b);
    D2D1_MATRIX_5X4_F m = D2D1::Matrix5x4F(0, 0, 1, 0, 0, 1, 0, 0, 1, 0, 0, 0, 0, 0, 0, 1, 0, 0, 0, 0);
    OK(e->SetValue(D2D1_COLORMATRIX_PROP_COLOR_MATRIX, m));
    draw(e); PIXEL(v, 5, 5, 0xff0080ff, 1); PIXEL(v, 25, 5, 0, 0);
    GONE(e);
    // Two inputs.
    ID2D1Bitmap1 *half = bits(v.c, 20, 20, [](int x, int) { return x < 10 ? 0x80000080 : 0; });
    struct { D2D1_COMPOSITE_MODE m; UINT32 left, right; } comp[] = { { D2D1_COMPOSITE_MODE_SOURCE_OVER, 0xff7f4080, 0xffff8000 }, { D2D1_COMPOSITE_MODE_DESTINATION_OVER, 0xffff8000, 0xffff8000 }, { D2D1_COMPOSITE_MODE_SOURCE_IN, 0x80000080, 0 }, { D2D1_COMPOSITE_MODE_DESTINATION_IN, 0x80804000, 0 },
        { D2D1_COMPOSITE_MODE_SOURCE_OUT, 0, 0 }, { D2D1_COMPOSITE_MODE_DESTINATION_OUT, 0x7f7f4000, 0xffff8000 }, { D2D1_COMPOSITE_MODE_SOURCE_COPY, 0x80000080, 0 }, { D2D1_COMPOSITE_MODE_XOR, 0x7f7f4000, 0xffff8000 }, { D2D1_COMPOSITE_MODE_PLUS, 0xffff8080, 0xffff8000 } };
    for (auto &c : comp) {
        e = effect(v.c, CLSID_D2D1Composite, b);
        OK(e->SetInputCount(2));
        e->SetInput(1, half);
        OK(e->SetValue(D2D1_COMPOSITE_PROP_MODE, c.m));
        draw(e); PIXEL(v, 5, 5, c.left, 1); PIXEL(v, 15, 5, c.right, 1);
        GONE(e);
        // The same with DrawImage's own mode.
        v.again(Color(0, 0, 0, 0)); v.c->DrawImage(b); v.c->DrawImage(half, NULL, NULL, D2D1_INTERPOLATION_MODE_LINEAR, c.m); OK(v.end());
        PIXEL(v, 5, 5, c.left, 1); PIXEL(v, 15, 5, c.right, 1);
    }
    ID2D1Bitmap1 *gray = bits(v.c, 20, 20, [](int, int) { return 0xff404040; });
    struct { D2D1_BLEND_MODE m; UINT32 wanted; } blends[] = { { D2D1_BLEND_MODE_MULTIPLY, 0xff402000 }, { D2D1_BLEND_MODE_SCREEN, 0xffffa040 }, { D2D1_BLEND_MODE_DARKEN, 0xff404000 }, { D2D1_BLEND_MODE_LIGHTEN, 0xffff8040 }, { D2D1_BLEND_MODE_DIFFERENCE, 0xffbf4040 },
        { D2D1_BLEND_MODE_LINEAR_DODGE, 0xffffc040 }, { D2D1_BLEND_MODE_SUBTRACT, 0xffbf4000 }, { D2D1_BLEND_MODE_EXCLUSION, 0xffbf8040 }, { D2D1_BLEND_MODE_HARD_LIGHT, 0xff804000 } };
    for (auto &c : blends) { e = effect(v.c, CLSID_D2D1Blend, b); e->SetInput(1, gray); OK(e->SetValue(D2D1_BLEND_PROP_MODE, c.m)); draw(e); PIXEL(v, 5, 5, c.wanted, 2); GONE(e); }
    e = effect(v.c, CLSID_D2D1ArithmeticComposite, b); e->SetInput(1, gray);
    OK(e->SetValue(D2D1_ARITHMETICCOMPOSITE_PROP_COEFFICIENTS, D2D1::Vector4F(0, 0.5f, 0.5f, 0)));
    draw(e); PIXEL(v, 5, 5, 0xff9f6020, 1); GONE(e);
    e = effect(v.c, CLSID_D2D1CrossFade, b); e->SetInput(1, gray); OK(e->SetValue(0, 0.25f)); draw(e); PIXEL(v, 5, 5, 0xff705030, 1); GONE(e);
    e = effect(v.c, CLSID_D2D1AlphaMask, b); e->SetInput(1, half); draw(e); PIXEL(v, 5, 5, 0x80804000, 1); PIXEL(v, 15, 5, 0, 0); GONE(e);
    // Places.
    e = effect(v.c, CLSID_D2D12DAffineTransform, b);
    OK(e->SetValue(D2D1_2DAFFINETRANSFORM_PROP_TRANSFORM_MATRIX, D2D1::Matrix3x2F::Scale(2, 1) * D2D1::Matrix3x2F::Translation(30, 5)));
    r = bounds(e); NEAR(r.left, 30, 1.01); NEAR(r.right, 70, 1.01);
    draw(e); PIXEL(v, 32, 10, 0xffff8000, 1); PIXEL(v, 67, 10, 0xffff8000, 1); PIXEL(v, 75, 10, 0, 0); PIXEL(v, 40, 2, 0, 0); GONE(e);
    e = effect(v.c, CLSID_D2D1Scale, b); OK(e->SetValue(SCALE_SCALE, D2D1::Vector2F(0.5f, 0.5f))); draw(e); PIXEL(v, 5, 5, 0xffff8000, 1); PIXEL(v, 12, 5, 0, 0); GONE(e);
    e = effect(v.c, CLSID_D2D13DTransform, b); draw(e); PIXEL(v, 5, 5, 0xffff8000, 1); GONE(e);
    e = effect(v.c, CLSID_D2D13DPerspectiveTransform, b); OK(e->SetValue(PERSPECTIVE_ROTATION, D2D1::Vector3F(0, 60, 0))); draw(e); PIXEL(v, 5, 10, 0xffff8000, 1); PIXEL(v, 15, 10, 0, 0); GONE(e);
    e = effect(v.c, CLSID_D2D1Crop, b); OK(e->SetValue(D2D1_CROP_PROP_RECT, D2D1::RectF(5, 5, 10, 10))); r = bounds(e); CHECK(r.left == 5 && r.bottom == 10);
    draw(e); PIXEL(v, 4, 7, 0, 0); PIXEL(v, 5, 5, 0xffff8000, 0); PIXEL(v, 10, 9, 0, 0);
    ID2D1Effect *border = effect(v.c, CLSID_D2D1Border);
    border->SetInputEffect(0, e);
    draw(border); PIXEL(v, 90, 90, 0xffff8000, 0);
    CHECK(bounds(border).right > 1e6f);
    GONE(border); GONE(e);
    ID2D1Bitmap1 *check_ = bits(v.c, 2, 2, [](int x, int y) { return (x + y) & 1 ? 0xffffffff : 0xff000000; });
    e = effect(v.c, CLSID_D2D1Tile, check_); OK(e->SetValue(D2D1_TILE_PROP_RECT, D2D1::RectF(0, 0, 2, 2))); draw(e); PIXEL(v, 50, 50, 0xff000000, 0); PIXEL(v, 51, 50, 0xffffffff, 0); PIXEL(v, 99, 98, 0xffffffff, 0); GONE(e); GONE(check_);
    e = effect(v.c, CLSID_D2D1Flood); OK(e->SetValue(D2D1_FLOOD_PROP_COLOR, D2D1::Vector4F(0, 1, 0, 1))); draw(e); PIXEL(v, 0, 0, 0xff00ff00, 0); PIXEL(v, 99, 99, 0xff00ff00, 0); GONE(e);
    e = effect(v.c, CLSID_D2D1Turbulence); OK(e->SetValue(D2D1_TURBULENCE_PROP_SIZE, D2D1::Vector2F(50, 50))); OK(e->SetValue(D2D1_TURBULENCE_PROP_BASE_FREQUENCY, D2D1::Vector2F(0.1f, 0.1f))); draw(e); CHECK(v.at(10, 10) != v.at(20, 20)); PIXEL(v, 60, 60, 0, 0); GONE(e);
    // Shapes and colors.
    e = effect(v.c, CLSID_D2D1Morphology, b); OK(e->SetValue(D2D1_MORPHOLOGY_PROP_MODE, D2D1_MORPHOLOGY_MODE_DILATE)); OK(e->SetValue(D2D1_MORPHOLOGY_PROP_WIDTH, 5u)); draw(e, 10, 10); PIXEL(v, 8, 15, 0xffff8000, 0); PIXEL(v, 7, 15, 0, 0); PIXEL(v, 31, 15, 0xffff8000, 0); PIXEL(v, 15, 9, 0, 0);
    OK(e->SetValue(D2D1_MORPHOLOGY_PROP_MODE, D2D1_MORPHOLOGY_MODE_ERODE)); draw(e, 10, 10); PIXEL(v, 11, 15, 0, 0); PIXEL(v, 12, 15, 0xffff8000, 0); PIXEL(v, 28, 15, 0, 0); GONE(e);
    e = effect(v.c, CLSID_D2D1ConvolveMatrix, b); float kernel[9] = { 1, 1, 1, 1, 1, 1, 1, 1, 1 }; OK(e->SetValue(D2D1_CONVOLVEMATRIX_PROP_KERNEL_MATRIX, (BYTE *)kernel, sizeof kernel)); OK(e->SetValue(D2D1_CONVOLVEMATRIX_PROP_DIVISOR, 9.0f)); draw(e, 10, 10); PIXEL(v, 20, 20, 0xffff8000, 1); PIXEL(v, 10, 20, 0xaaaa5500, 1); PIXEL(v, 9, 20, 0x55552b00, 1); GONE(e);
    e = effect(v.c, CLSID_D2D1Saturation, b); OK(e->SetValue(0, 0.0f)); draw(e); PIXEL(v, 5, 5, 0xff929292, 2); GONE(e);
    e = effect(v.c, CLSID_D2D1HueRotation, b); draw(e); PIXEL(v, 5, 5, 0xffff8000, 1); GONE(e);
    e = effect(v.c, CLSID_D2D1LuminanceToAlpha, b); draw(e); PIXEL(v, 5, 5, 0x92000000, 2); GONE(e);
    e = effect(v.c, CLSID_D2D1Invert, b); draw(e); PIXEL(v, 5, 5, 0xff007fff, 1); GONE(e);
    e = effect(v.c, CLSID_D2D1Opacity, b); OK(e->SetValue(0, 0.5f)); draw(e); PIXEL(v, 5, 5, 0x80804000, 1); GONE(e);
    e = effect(v.c, CLSID_D2D1Tint, b); OK(e->SetValue(0, D2D1::Vector4F(0.5f, 1, 1, 1))); draw(e); PIXEL(v, 5, 5, 0xff808000, 1); GONE(e);
    e = effect(v.c, CLSID_D2D1Exposure, b); OK(e->SetValue(0, -1.0f)); draw(e); PIXEL(v, 5, 5, 0xff804000, 1); GONE(e);
    e = effect(v.c, CLSID_D2D1Brightness, b); OK(e->SetValue(BRIGHTNESS_WHITE, D2D1::Vector2F(1, 0.5f))); draw(e); PIXEL(v, 5, 5, 0xff804000, 1); GONE(e);
    e = effect(v.c, CLSID_D2D1LinearTransfer, b); OK(e->SetValue(D2D1_LINEARTRANSFER_PROP_GREEN_SLOPE, 0.0f)); OK(e->SetValue(D2D1_LINEARTRANSFER_PROP_BLUE_Y_INTERCEPT, 1.0f)); draw(e); PIXEL(v, 5, 5, 0xffff00ff, 1); GONE(e);
    e = effect(v.c, CLSID_D2D1GammaTransfer, b); OK(e->SetValue(D2D1_GAMMATRANSFER_PROP_GREEN_EXPONENT, 2.0f)); draw(e); PIXEL(v, 5, 5, 0xffff4000, 1); GONE(e);
    float steps[] = { 0.25f, 0.75f };
    e = effect(v.c, CLSID_D2D1DiscreteTransfer, b); OK(e->SetValue(D2D1_DISCRETETRANSFER_PROP_RED_TABLE, (BYTE *)steps, sizeof steps)); draw(e); PIXEL(v, 5, 5, 0xffbf8000, 128); PIXEL(v, 5, 5, 0xffbfff00, 1); GONE(e);
    e = effect(v.c, CLSID_D2D1TableTransfer, b); OK(e->SetValue(D2D1_TABLETRANSFER_PROP_GREEN_TABLE, (BYTE *)steps, sizeof steps)); draw(e); PIXEL(v, 5, 5, 0xffff8000, 1); GONE(e);
    e = effect(v.c, CLSID_D2D1Histogram, b); OK(e->SetValue(HISTOGRAM_BINS, 2u)); draw(e); float bins[2]; OK(e->GetValue(HISTOGRAM_OUTPUT, (BYTE *)bins, sizeof bins)); CHECK(bins[0] == 0 && bins[1] == 1); GONE(e);
    e = effect(v.c, CLSID_D2D1RgbToHue, b); ID2D1Effect *back = effect(v.c, CLSID_D2D1HueToRgb); back->SetInputEffect(0, e); draw(back); PIXEL(v, 5, 5, 0xffff8000, 1); GONE(back); GONE(e);
    e = effect(v.c, CLSID_D2D1DisplacementMap, b); e->SetInput(1, gray); OK(e->SetValue(D2D1_DISPLACEMENTMAP_PROP_SCALE, 10.0f)); draw(e, 10, 10); PIXEL(v, 14, 15, 0xffff8000, 1); PIXEL(v, 27, 15, 0, 0); GONE(e);
    e = effect(v.c, CLSID_D2D1DistantDiffuse, b); OK(e->SetValue(D2D1_DISTANTDIFFUSE_PROP_ELEVATION, 30.0f)); draw(e); PIXEL(v, 10, 10, 0xff808080, 1); GONE(e);
    e = effect(v.c, CLSID_D2D1BitmapSource); IWICBitmap *w; OK(wic->CreateBitmapFromMemory(1, 1, GUID_WICPixelFormat32bppBGRA, 4, 4, (BYTE *)"\x00\xff\x00\xff", &w)); OK(e->SetValue(SOURCE_WIC, w)); OK(e->SetValue(SOURCE_SCALE, D2D1::Vector2F(10, 10))); draw(e); PIXEL(v, 5, 5, 0xff00ff00, 0); PIXEL(v, 11, 5, 0, 0); CHECK(count(w) == 2); GONE(e); GONE(w);
    // One that has itself as its input doesn't run forever, and one that nobody knows is an error.
    e = effect(v.c, CLSID_D2D1Opacity); ID2D1Image *self; e->GetOutput(&self); e->SetInput(0, self); v.again(); v.c->DrawImage(e); v.t->EndDraw(); e->SetInput(0, nullptr); self->Release(); GONE(e);
    IS(v.c->CreateEffect(IID_IUnknown, &e), D2DERR_EFFECT_IS_NOT_REGISTERED);
    GONE(b); GONE(half); GONE(gray);
    // Every one that says it is there can be made, with its CLSID, and drawn.
    CLSID ids[100]; UINT32 n;
    OK(factory->GetRegisteredEffects(ids, 100, &n, NULL));
    b = bits(v.c, 20, 20, [](int, int) { return 0xffff8000; });
    for (UINT32 i = 0; i < n; i++) { OK(v.c->CreateEffect(ids[i], &e)); for (UINT32 k = 0; k < e->GetInputCount(); k++) e->SetInput(k, b); draw(e); GONE(e); }
    GONE(b);
}

struct Lines : Own<ID2D1CommandSink> {
    std::string all;
    HRESULT add(const char *t) { all += t; all += ' '; return S_OK; }
    STDMETHOD(BeginDraw)() override { return add("begin"); }
    STDMETHOD(EndDraw)() override { return add("end"); }
    STDMETHOD(SetAntialiasMode)(D2D1_ANTIALIAS_MODE) override { return add("antialias"); }
    STDMETHOD(SetTags)(D2D1_TAG, D2D1_TAG) override { return add("tags"); }
    STDMETHOD(SetTextAntialiasMode)(D2D1_TEXT_ANTIALIAS_MODE) override { return add("text"); }
    STDMETHOD(SetTextRenderingParams)(IDWriteRenderingParams *) override { return add("params"); }
    STDMETHOD(SetTransform)(const D2D1_MATRIX_3X2_F *m) override { return add(m->_31 == 7 ? "move7" : "transform"); }
    STDMETHOD(SetPrimitiveBlend)(D2D1_PRIMITIVE_BLEND) override { return add("blend"); }
    STDMETHOD(SetUnitMode)(D2D1_UNIT_MODE) override { return add("units"); }
    STDMETHOD(Clear)(const D2D1_COLOR_F *c) override { return add(c ? "clear" : "clear0"); }
    STDMETHOD(DrawGlyphRun)(D2D1_POINT_2F, const DWRITE_GLYPH_RUN *r, const DWRITE_GLYPH_RUN_DESCRIPTION *d, ID2D1Brush *, DWRITE_MEASURING_MODE) override { return add(r->glyphCount == 2 && d && d->stringLength == 2 && d->string[1] == 'i' && r->fontFace->GetGlyphCount() ? "glyphs" : "wrong"); }
    STDMETHOD(DrawLine)(D2D1_POINT_2F a, D2D1_POINT_2F b, ID2D1Brush *, FLOAT w, ID2D1StrokeStyle *) override { return add(a.x == 1 && a.y == 2 && b.x == 3 && b.y == 4 && w == 5 ? "line" : "wrong"); }
    STDMETHOD(DrawGeometry)(ID2D1Geometry *, ID2D1Brush *, FLOAT, ID2D1StrokeStyle *) override { return add("drawgeometry"); }
    STDMETHOD(DrawRectangle)(const D2D1_RECT_F *, ID2D1Brush *, FLOAT, ID2D1StrokeStyle *) override { return add("drawrect"); }
    STDMETHOD(DrawBitmap)(ID2D1Bitmap *, const D2D1_RECT_F *, FLOAT o, D2D1_INTERPOLATION_MODE, const D2D1_RECT_F *, const D2D1_MATRIX_4X4_F *) override { return add(o == 0.25f ? "bitmap" : "wrong"); }
    STDMETHOD(DrawImage)(ID2D1Image *, const D2D1_POINT_2F *, const D2D1_RECT_F *, D2D1_INTERPOLATION_MODE, D2D1_COMPOSITE_MODE) override { return add("image"); }
    STDMETHOD(DrawGdiMetafile)(ID2D1GdiMetafile *, const D2D1_POINT_2F *) override { return add("metafile"); }
    STDMETHOD(FillMesh)(ID2D1Mesh *, ID2D1Brush *) override { return add("mesh"); }
    STDMETHOD(FillOpacityMask)(ID2D1Bitmap *, ID2D1Brush *, const D2D1_RECT_F *, const D2D1_RECT_F *) override { return add("mask"); }
    STDMETHOD(FillGeometry)(ID2D1Geometry *, ID2D1Brush *, ID2D1Brush *) override { return add("fillgeometry"); }
    STDMETHOD(FillRectangle)(const D2D1_RECT_F *r, ID2D1Brush *b) override { ID2D1SolidColorBrush *s; b->QueryInterface(__uuidof(ID2D1SolidColorBrush), PP(s)); D2D1_COLOR_F c = s->GetColor(); s->Release(); return add(r->right == 10 && c.r == 1 ? "fillrect" : "wrong"); }
    STDMETHOD(PushAxisAlignedClip)(const D2D1_RECT_F *, D2D1_ANTIALIAS_MODE) override { return add("clip"); }
    STDMETHOD(PushLayer)(const D2D1_LAYER_PARAMETERS1 *p, ID2D1Layer *) override { return add(p->opacity == 0.5f && p->geometricMask ? "layer" : "wrong"); }
    STDMETHOD(PopAxisAlignedClip)() override { return add("popclip"); }
    STDMETHOD(PopLayer)() override { return add("poplayer"); }
};
static void lists() {
    Canvas v(100, 100);
    OK(v.end());
    ID2D1Device *d;
    ID2D1DeviceContext *c;
    v.c->GetDevice(&d);
    OK(d->CreateDeviceContext(D2D1_DEVICE_CONTEXT_OPTIONS_NONE, &c));
    ID2D1CommandList *l;
    OK(c->CreateCommandList(&l));
    ID2D1SolidColorBrush *b = solid(c, Color(1, 0, 0));
    ID2D1EllipseGeometry *e;
    OK(factory->CreateEllipseGeometry(D2D1::Ellipse(D2D1::Point2F(5, 5), 5, 5), &e));
    IDWriteTextFormat *f;
    OK(writes->CreateTextFormat(L"Arial", NULL, DWRITE_FONT_WEIGHT_NORMAL, DWRITE_FONT_STYLE_NORMAL, DWRITE_FONT_STRETCH_NORMAL, 12, L"", &f));
    ID2D1Bitmap1 *bm = bits(c, 2, 2, [](int, int) { return 0xffffffff; });
    c->BeginDraw();
    c->Clear();
    IS(c->EndDraw(), D2DERR_INVALID_TARGET);
    c->SetTarget(l);
    c->BeginDraw();
    c->FillRectangle(D2D1::RectF(0, 0, 10, 10), b);
    b->SetColor(Color(0, 0, 1));                                 // which the list doesn't see
    c->SetTransform(D2D1::Matrix3x2F::Translation(7, 0));
    c->DrawLine(D2D1::Point2F(1, 2), D2D1::Point2F(3, 4), b, 5);
    c->PushLayer(D2D1::LayerParameters1(D2D1::InfiniteRect(), e, D2D1_ANTIALIAS_MODE_PER_PRIMITIVE, D2D1::IdentityMatrix(), 0.5f), NULL);
    c->DrawBitmap(bm, NULL, 0.25f, D2D1_INTERPOLATION_MODE_LINEAR);
    c->PopLayer();
    c->PushAxisAlignedClip(D2D1::RectF(0, 0, 50, 50), D2D1_ANTIALIAS_MODE_ALIASED);
    c->DrawText(L"Hi", 2, f, D2D1::RectF(0, 0, 100, 100), b);
    c->PopAxisAlignedClip();
    OK(c->EndDraw());
    c->SetTarget(NULL);
    Lines *s = new Lines;
    IS(l->Stream(s), D2DERR_WRONG_STATE);
    OK(l->Close());
    IS(l->Close(), D2DERR_WRONG_STATE);
    OK(l->Stream(s));
    CHECK(s->all == "begin fillrect move7 line layer bitmap poplayer clip glyphs popclip end ");
    if (s->all != "begin fillrect move7 line layer bitmap poplayer clip glyphs popclip end ") printf("  %s\n", s->all.c_str());
    GONE(s);
    D2D1_RECT_F r;
    OK(v.c->GetImageLocalBounds(l, &r));
    NEAR(r.left, 0, 0.01); CHECK(r.right > 15 && r.right < 40);
    v.again();
    v.t->SetTransform(D2D1::Matrix3x2F::Scale(2, 2));
    v.c->DrawImage(l, D2D1::Point2F(20, 20));
    OK(v.end());
    PIXEL(v, 41, 41, 0xffff0000, 0); PIXEL(v, 39, 41, 0xffffffff, 0); PIXEL(v, 45, 58, 0xffff0000, 0); PIXEL(v, 45, 61, 0xffffffff, 0);
    // As an effect's input and a brush.
    ID2D1Effect *blur = effect(v.c, CLSID_D2D1GaussianBlur, l);
    v.again(); v.c->DrawImage(blur, D2D1::Point2F(30, 30)); OK(v.end());
    CHECK(v.at(28, 35) != 0xffffffff);
    GONE(blur);
    GONE(l); GONE(b); GONE(e); GONE(f); GONE(bm); GONE(c); d->Release();
}

// What later versions have.
static void later() {
    Canvas v(100, 100);
    ID2D1DeviceContext4 *c;
    OK(v.t->QueryInterface(__uuidof(ID2D1DeviceContext4), PP(c)));
    ID2D1SolidColorBrush *red = solid(v.t, Color(1, 0, 0));
    ID2D1EllipseGeometry *e;
    OK(factory->CreateEllipseGeometry(D2D1::Ellipse(D2D1::Point2F(20, 20), 10, 10), &e));
    ID2D1GeometryRealization *full, *ring;
    OK(c->CreateFilledGeometryRealization(e, 0.1f, &full)); OK(c->CreateStrokedGeometryRealization(e, 0.1f, 4, NULL, &ring));
    c->DrawGeometryRealization(full, red);
    c->SetTransform(D2D1::Matrix3x2F::Translation(40, 0));
    c->DrawGeometryRealization(ring, red);
    c->SetTransform(D2D1::Matrix3x2F::Identity());
    ID2D1Ink *ink; ID2D1InkStyle *style;
    D2D1_INK_POINT start = { 20, 60, 5 };
    D2D1_INK_BEZIER_SEGMENT seg = { { 30, 60, 5 }, { 40, 60, 5 }, { 50, 60, 10 } };
    OK(c->CreateInk(&start, &ink)); OK(c->CreateInkStyle(NULL, &style)); OK(ink->AddSegments(&seg, 1)); CHECK(ink->GetSegmentCount() == 1 && ink->GetStartPoint().radius == 5);
    D2D1_RECT_F r; OK(ink->GetBounds(style, NULL, &r)); NEAR(r.left, 15, 0.2); NEAR(r.right, 60, 0.2); NEAR(r.bottom, 70, 0.2);
    c->DrawInk(ink, red, style);
    ID2D1SpriteBatch *batch;
    ID2D1Bitmap1 *b = bits(v.c, 4, 2, [](int x, int) { return x < 2 ? 0xff00ff00 : 0xffffffff; });
    OK(c->CreateSpriteBatch(&batch));
    D2D1_RECT_F to[] = { { 0, 80, 10, 90 }, { 20, 80, 30, 90 } }; D2D1_RECT_U from[] = { { 0, 0, 2, 2 }, { 2, 0, 4, 2 } }; D2D1_COLOR_F tint[] = { { 1, 1, 1, 1 }, { 0, 0, 1, 1 } };
    OK(batch->AddSprites(2, to, from, tint)); CHECK(batch->GetSpriteCount() == 2);
    c->SetAntialiasMode(D2D1_ANTIALIAS_MODE_ALIASED); c->DrawSpriteBatch(batch, b); c->SetAntialiasMode(D2D1_ANTIALIAS_MODE_PER_PRIMITIVE);
    ID2D1ImageSourceFromWic *src; ID2D1TransformedImageSource *turned;
    BYTE two[8] = { 0, 0, 255, 255, 255, 0, 0, 255 }; IWICBitmap *w;
    OK(wic->CreateBitmapFromMemory(2, 1, GUID_WICPixelFormat32bppPBGRA, 8, 8, two, &w)); OK(c->CreateImageSourceFromWic(w, &src));
    D2D1_TRANSFORMED_IMAGE_SOURCE_PROPERTIES tp = { D2D1_ORIENTATION_ROTATE_CLOCKWISE180, 10, 10, D2D1_INTERPOLATION_MODE_NEAREST_NEIGHBOR, D2D1_TRANSFORMED_IMAGE_SOURCE_OPTIONS_NONE };
    OK(c->CreateTransformedImageSource(src, &tp, &turned)); c->DrawImage(turned, D2D1::Point2F(70, 70));
    OK(v.end());
    PIXEL(v, 20, 20, 0xffff0000, 0); PIXEL(v, 60, 20, 0xffffffff, 0); PIXEL(v, 60, 10, 0xffff0000, 1); PIXEL(v, 22, 60, 0xffff0000, 0); PIXEL(v, 50, 68, 0xffff0000, 0); PIXEL(v, 22, 67, 0xffffffff, 0);
    PIXEL(v, 5, 85, 0xff00ff00, 0); PIXEL(v, 25, 85, 0xff0000ff, 1); PIXEL(v, 72, 72, 0xff0000ff, 0); PIXEL(v, 85, 75, 0xffff0000, 0);
    ID2D1GradientMesh *gm; D2D1_GRADIENT_MESH_PATCH patch = {};
    IS(c->CreateGradientMesh(&patch, 1, &gm), E_NOTIMPL);
    // WIC writes a list or a bitmap.
    IWICImagingFactory2 *w2; IWICImageEncoder *ie; ID2D1Device *d; Memory *m = new Memory; IWICBitmapEncoder *en; IWICBitmapFrameEncode *fr;
    v.c->GetDevice(&d);
    OK(wic->QueryInterface(__uuidof(IWICImagingFactory2), PP(w2))); OK(w2->CreateImageEncoder(d, &ie));
    OK(wic->CreateEncoder(GUID_ContainerFormatPng, NULL, &en)); OK(en->Initialize(m, WICBitmapEncoderNoCache)); OK(en->CreateNewFrame(&fr, NULL)); OK(fr->Initialize(NULL));
    OK(ie->WriteFrame(b, fr, NULL)); OK(fr->Commit()); OK(en->Commit()); CHECK(m->bytes.size() > 60);
    fr->Release(); en->Release(); ie->Release(); w2->Release(); d->Release(); m->Release();
    GONE(turned); GONE(src); GONE(w); GONE(batch); GONE(b); GONE(ink); GONE(style); GONE(full); GONE(ring); GONE(e); GONE(red); c->Release();
}

// Shown to pictures.py: much of it at once.
static void pictures() {
    if (!folder) return;
    Canvas v(400, 300);
    ID2D1SolidColorBrush *ink = solid(v.t, Color(0.1f, 0.2f, 0.5f));
    ID2D1GradientStopCollection *s;
    D2D1_GRADIENT_STOP stops[] = { { 0, Color(1, 0.9f, 0.3f) }, { 0.5f, Color(1, 0.3f, 0.2f) }, { 1, Color(0.4f, 0, 0.5f) } };
    OK(v.t->CreateGradientStopCollection(stops, 3, &s));
    ID2D1RadialGradientBrush *r;
    OK(v.t->CreateRadialGradientBrush(D2D1::RadialGradientBrushProperties(D2D1::Point2F(80, 80), D2D1::Point2F(-20, -20), 60, 60), s, &r));
    v.t->FillEllipse(D2D1::Ellipse(D2D1::Point2F(80, 80), 60, 60), r);
    float dashes[] = { 3, 2 };
    ID2D1StrokeStyle *st;
    OK(factory->CreateStrokeStyle(D2D1::StrokeStyleProperties(D2D1_CAP_STYLE_ROUND, D2D1_CAP_STYLE_TRIANGLE, D2D1_CAP_STYLE_ROUND, D2D1_LINE_JOIN_ROUND, 10, D2D1_DASH_STYLE_CUSTOM), dashes, 2, &st));
    v.t->DrawRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(170, 20, 380, 140), 30, 30), ink, 6, st);
    IDWriteTextFormat *f;
    OK(writes->CreateTextFormat(L"Georgia", NULL, DWRITE_FONT_WEIGHT_BOLD, DWRITE_FONT_STYLE_ITALIC, DWRITE_FONT_STRETCH_NORMAL, 36, L"en-us", &f));
    f->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_CENTER); f->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
    v.t->DrawText(L"Direct2D", 8, f, D2D1::RectF(170, 20, 380, 140), ink);
    ID2D1CommandList *l; ID2D1Device *d; ID2D1DeviceContext *c;
    v.c->GetDevice(&d); OK(d->CreateDeviceContext(D2D1_DEVICE_CONTEXT_OPTIONS_NONE, &c)); OK(c->CreateCommandList(&l));
    c->SetTarget(l); c->BeginDraw(); c->FillRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(0, 0, 120, 80), 16, 16), r); c->DrawText(L"Shadow", 6, f, D2D1::RectF(-20, 0, 140, 80), ink); OK(c->EndDraw()); OK(l->Close());
    ID2D1Effect *shadow = effect(v.c, CLSID_D2D1Shadow, l);
    shadow->SetValue(D2D1_SHADOW_PROP_BLUR_STANDARD_DEVIATION, 5.0f);
    v.c->DrawImage(shadow, D2D1::Point2F(46, 186)); v.c->DrawImage(l, D2D1::Point2F(40, 180));
    v.t->SetTransform(D2D1::Matrix3x2F::Rotation(-15, D2D1::Point2F(300, 220)));
    v.t->DrawText(L"Emoji \xD83D\xDE00 color", 14, f, D2D1::RectF(200, 190, 400, 250), ink, D2D1_DRAW_TEXT_OPTIONS_ENABLE_COLOR_FONT);
    OK(v.end());
    v.save("everything");
    GONE(shadow); c->Release(); GONE(l); d->Release(); GONE(st); GONE(f); GONE(r); GONE(s); GONE(ink);
}

int main(int argc, char **argv) {
    if (argc > 2) { folder = argv[2]; CreateDirectoryA(folder, NULL); }
    LoadLibraryW(L"windowscodecs.dll");
    CoInitializeEx(NULL, COINIT_MULTITHREADED);
    HRESULT r = D2D1CreateFactory(D2D1_FACTORY_TYPE_SINGLE_THREADED, __uuidof(ID2D1Factory1), NULL, PP(factory));
    if (SUCCEEDED(r)) r = function<HRESULT WINAPI(UINT, IWICImagingFactory **)>(L"windowscodecs.dll", "WICCreateImagingFactory_Proxy")(0x236, &wic);
    if (SUCCEEDED(r)) r = DWriteCreateFactory(DWRITE_FACTORY_TYPE_ISOLATED, __uuidof(IDWriteFactory), (IUnknown **)&writes);
    if (FAILED(r)) { printf("the factories: 0x%08lx\n", (unsigned long)r); return 1; }
    static const Named tests[] = { { "geometry", geometry }, { "functions", functions }, { "shapes", shapes }, { "brushes", brushes }, { "bitmaps", bitmaps }, { "layers", layers }, { "errors", errors }, { "text", text }, { "effects", effects }, { "lists", lists }, { "later", later }, { "pictures", pictures } };
    if (argc > 1 && !strcmp(argv[1], "all")) argc = 1;
    int result = run_named(tests, argc, argv);
    ULONG n = factory->Release();
    if (n) { printf("the factory has %lu references left\n", n); result = 1; }
    return result;
}
