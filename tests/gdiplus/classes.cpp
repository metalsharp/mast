// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// GDI+ as programs use it: by the C++ classes of gdiplus.h. A chart is drawn, saved, opened and changed. Leaves
// classes.png for check.py.
#include "test.h"

static void chart() {
    Bitmap page(360, 240, PixelFormat32bppARGB); OK(page.GetLastStatus()); Graphics g(&page); OK(g.GetLastStatus()); g.SetSmoothingMode(SmoothingModeAntiAlias); g.SetTextRenderingHint(TextRenderingHintAntiAlias); OK(g.Clear(Color::White));
    LinearGradientBrush sky(Rect(0, 0, 360, 240), Color(255, 224, 236, 255), Color(255, 255, 255, 255), LinearGradientModeVertical); OK(g.FillRectangle(&sky, 0, 0, 360, 240)); Pen axis(Color(255, 64, 64, 64), 2); axis.SetEndCap(LineCapArrowAnchor); OK(g.DrawLine(&axis, 30, 210, 340, 210)); OK(g.DrawLine(&axis, 30, 210, 30, 20));
    FontFamily family(L"Arial"); CHECK(family.IsAvailable()); Font font(&family, 11, FontStyleRegular, UnitPixel), title(L"Times New Roman", 20, FontStyleBold, UnitPixel); CHECK(font.IsAvailable() && title.IsAvailable()); SolidBrush black(Color::Black); StringFormat middle; middle.SetAlignment(StringAlignmentCenter); OK(g.DrawString(L"Sales & Costs", -1, &title, RectF(0, 4, 360, 30), &middle, &black));
    static const int values[] = { 40, 90, 65, 130, 110, 150 }; static const Color colors[] = { Color::Tomato, Color::Orange, Color::Gold, Color::MediumSeaGreen, Color::SteelBlue, Color::MediumPurple };
    for (int i = 0; i < 6; i++) { Rect bar(45 + i * 48, 210 - values[i], 34, values[i]); SolidBrush b(colors[i]); HatchBrush h(HatchStyleWideUpwardDiagonal, Color(60, 255, 255, 255), Color(0, 0, 0, 0)); g.FillRectangle(&b, bar); g.FillRectangle(&h, bar); WCHAR n[8]; wsprintfW(n, L"%d", values[i]); g.DrawString(n, -1, &font, RectF(REAL(bar.X), REAL(bar.Y - 15), REAL(bar.Width), 14), &middle, &black); }
    GraphicsPath line; Point p[6]; for (int i = 0; i < 6; i++) p[i] = Point(62 + i * 48, 180 - values[5 - i] / 2); line.AddCurve(p, 6); Pen curve(Color(200, 200, 0, 0), 3); curve.SetDashStyle(DashStyleDash); curve.SetLineJoin(LineJoinRound); OK(g.DrawPath(&curve, &line)); CHECK(line.GetPointCount() == 16);
    Region r(Rect(300, 30, 50, 50)); GraphicsPath hole; hole.AddEllipse(Rect(310, 40, 30, 30)); r.Exclude(&hole); SolidBrush badge(Color(180, 0, 128, 128)); OK(g.FillRegion(&badge, &r)); Matrix turn; turn.RotateAt(45, PointF(80, 60)); g.SetTransform(&turn); OK(g.FillRectangle(&badge, 65, 45, 30, 30)); g.ResetTransform();
    CLSID png = *codec(L"image/png"); OK(page.Save(L"classes.png", &png, nullptr)); Color c; page.GetPixel(62, 200, &c); CHECK(c.GetR() > 200 && c.GetB() < 160);
}
static void again() {
    Bitmap *page = Bitmap::FromFile(L"classes.png"); CHECK(page && page->GetLastStatus() == Ok && page->GetWidth() == 360); Image *small = page->GetThumbnailImage(90, 60, nullptr, nullptr); CHECK(small->GetWidth() == 90); Bitmap *part = page->Clone(Rect(40, 40, 100, 100), PixelFormat24bppRGB); CHECK(part->GetPixelFormat() == PixelFormat24bppRGB); part->RotateFlip(Rotate90FlipNone); BitmapData d; Rect all(0, 0, 100, 100); OK(part->LockBits(&all, ImageLockModeRead, PixelFormat24bppRGB, &d)); CHECK(d.Stride == 300); OK(part->UnlockBits(&d));
    Color c; Bitmap none(L"nothing.png"); CHECK(none.GetLastStatus() != Ok); Font bad(L"No Such Font At All", 10); CHECK(bad.GetLastStatus() == FontFamilyNotFound || bad.IsAvailable()); Bitmap q(20, 20); Graphics *g = Graphics::FromImage(&q); ImageAttributes a; ColorMatrix m = { { { 1, 0, 0, 0, 0 }, { 0, 1, 0, 0, 0 }, { 0, 0, 1, 0, 0 }, { 0, 0, 0, 0.5f, 0 }, { 0, 0, 0, 0, 1 } } }; a.SetColorMatrix(&m); OK(g->DrawImage(page, Rect(0, 0, 20, 20), 45, 170, 20, 20, UnitPixel, &a)); q.GetPixel(10, 10, &c); CHECK(abs(int(c.GetA()) - 128) <= 1);
    RectF box; Font f(L"Arial", 12); OK(g->MeasureString(L"Measure", -1, &f, PointF(0, 0), &box)); CHECK(box.Width > 30 && box.Height > 10); InstalledFontCollection fonts; CHECK(fonts.GetFamilyCount() > 10); GraphicsPath s; FontFamily fam; f.GetFamily(&fam); OK(s.AddString(L"A", -1, &fam, 0, 40, Point(0, 0), StringFormat::GenericTypographic())); CHECK(s.GetPointCount() > 6); CachedBitmap k(page, g); OK(g->DrawCachedBitmap(&k, 0, 0)); delete g; delete part; delete small; delete page;
}
int main() {
    { Started s; chart(); again(); }
    return done("classes");
}
