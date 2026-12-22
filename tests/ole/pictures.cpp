// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// OLE fonts and pictures: from handles, files and streams, drawn and saved.
#include "check.h"
#include <olectl.h>
static const GUID StdFont_ = {0x0BE35203, 0x8F91, 0x11CE, {0x9D, 0xE3, 0x00, 0xAA, 0x00, 0x4B, 0xB8, 0x51}};

static std::vector<BYTE> bmp(int w, int h) {
    std::vector<BYTE> f(54 + 4 * w * h); BITMAPFILEHEADER *a = (BITMAPFILEHEADER *)f.data(); BITMAPINFOHEADER *b = (BITMAPINFOHEADER *)(f.data() + 14);
    a->bfType = 0x4D42; a->bfSize = (DWORD)f.size(); a->bfOffBits = 54; b->biSize = 40; b->biWidth = w; b->biHeight = h; b->biPlanes = 1; b->biBitCount = 32;
    DWORD *p = (DWORD *)(f.data() + 54); for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) p[y * w + x] = y == h - 1 ? 0xFF0000 : 0x0000FF;   // the top row red, the others blue
    return f;
}
static IStream *stream(const void *p, ULONG n) { IStream *s; LARGE_INTEGER z = {}; CreateStreamOnHGlobal(NULL, TRUE, &s); s->Write(p, n, NULL); s->Seek(z, STREAM_SEEK_SET, NULL); return s; }
static void fonts() {
    FONTDESC d = {sizeof d, (LPOLESTR)L"Arial", {}, FW_BOLD, DEFAULT_CHARSET, TRUE, FALSE, FALSE}; d.cySize.int64 = 120000; IFont *f, *g; BOOL b; HFONT h; LOGFONTW l; TEXTMETRICW m;
    IS(OleCreateFontIndirect(&d, IID_IFont, (void **)&f), S_OK); BSTR n; IS(f->get_Name(&n), S_OK); TEXT_IS(n, L"Arial"); SysFreeString(n); IS(f->get_Bold(&b), S_OK); CHECK(b); IS(f->get_hFont(&h), S_OK); CHECK(GetObjectW(h, sizeof l, &l)); CHECK(l.lfHeight == -16 && l.lfWeight == 700 && l.lfItalic);
    IS(f->QueryTextMetrics(&m), S_OK); CHECK(m.tmHeight > 12); IS(f->Clone(&g), S_OK); IS(f->IsEqual(g), S_OK); g->put_Italic(FALSE); IS(f->IsEqual(g), S_FALSE);
    IPersistStream *p; IS(f->QueryInterface(IID_IPersistStream, (void **)&p), S_OK); IStream *s = stream("", 0); IS(p->Save(s, TRUE), S_OK); LARGE_INTEGER z = {}; s->Seek(z, STREAM_SEEK_SET, NULL); IPersistStream *q; IS(g->QueryInterface(IID_IPersistStream, (void **)&q), S_OK); IS(q->Load(s), S_OK); IS(f->IsEqual(g), S_OK); s->Release(); p->Release(); q->Release();
    IDispatch *o; IS(f->QueryInterface(IID_IDispatch, (void **)&o), S_OK); VARIANT v; VariantInit(&v); DISPPARAMS none = {}; IS(o->Invoke(DISPID_FONT_SIZE, IID_NULL, 0, DISPATCH_PROPERTYGET, &none, &v, NULL, NULL), S_OK); CHECK(V_VT(&v) == VT_CY && V_CY(&v).int64 == 120000); o->Release();
    IFont *c; IS(CoCreateInstance(StdFont_, NULL, CLSCTX_INPROC_SERVER, IID_IFont, (void **)&c), S_OK); if (c) c->Release(); CHECK(g->Release() == 0); CHECK(f->Release() == 0);
}
static void look(IPicture *p, int w, int h) {
    OLE_XSIZE_HIMETRIC x; OLE_YSIZE_HIMETRIC y; IS(p->get_Width(&x), S_OK); IS(p->get_Height(&y), S_OK); CHECK(x == MulDiv(w, 2540, 96)); CHECK(y == MulDiv(h, 2540, 96));
    BITMAPINFO i = {}; i.bmiHeader.biSize = 40; i.bmiHeader.biWidth = 2 * w; i.bmiHeader.biHeight = -2 * h; i.bmiHeader.biPlanes = 1; i.bmiHeader.biBitCount = 32; DWORD *bits; HDC dc = CreateCompatibleDC(NULL); HBITMAP b = CreateDIBSection(NULL, &i, 0, (void **)&bits, NULL, 0); HGDIOBJ old = SelectObject(dc, b);
    IS(p->Render(dc, 0, 0, 2 * w, 2 * h, 0, y, x, -y, NULL), S_OK); GdiFlush(); CHECK((bits[0] & 0xFFFFFF) == 0xFF0000); CHECK((bits[2 * w * (2 * h - 1)] & 0xFFFFFF) == 0x0000FF); SelectObject(dc, old); DeleteObject(b); DeleteDC(dc);
}
static void pictures() {
    std::vector<BYTE> f = bmp(8, 4); IStream *s = stream(f.data(), (ULONG)f.size()); IPicture *p, *q; SHORT t; LONG n;
    IS(OleLoadPicture(s, (LONG)f.size(), FALSE, IID_IPicture, (void **)&p), S_OK); if (!p) return; s->Release(); IS(p->get_Type(&t), S_OK); CHECK(t == PICTYPE_BITMAP); look(p, 8, 4);
    s = stream("", 0); IS(p->SaveAsFile(s, TRUE, &n), S_OK); CHECK(n == (LONG)f.size()); s->Release();
    IPersistStream *a; IS(p->QueryInterface(IID_IPersistStream, (void **)&a), S_OK); s = stream("", 0); IS(a->Save(s, TRUE), S_OK); LARGE_INTEGER z = {}; s->Seek(z, STREAM_SEEK_SET, NULL); IS(OleLoadPicture(s, 0, FALSE, IID_IPicture, (void **)&q), S_OK); if (q) { look(q, 8, 4); q->Release(); } s->Release(); a->Release(); CHECK(p->Release() == 0);
    // From a handle, whose file is made; from a file; and nothing that is one.
    PICTDESC d = {sizeof d, PICTYPE_BITMAP}; BITMAPINFO i = {}; i.bmiHeader = *(BITMAPINFOHEADER *)(f.data() + 14); HDC dc = GetDC(NULL); d.bmp.hbitmap = CreateDIBitmap(dc, &i.bmiHeader, CBM_INIT, f.data() + 54, &i, 0); ReleaseDC(NULL, dc);
    IS(OleCreatePictureIndirect(&d, IID_IPicture, TRUE, (void **)&p), S_OK); look(p, 8, 4); IDispatch *o; IS(p->QueryInterface(IID_IDispatch, (void **)&o), S_OK); IS(OleSavePictureFile(o, (BSTR)L"saved.bmp"), S_OK); o->Release(); p->Release();
    VARIANT v; V_VT(&v) = VT_BSTR; V_BSTR(&v) = SysAllocString(L"saved.bmp"); IS(OleLoadPictureFile(v, &o), S_OK); if (o) { IS(o->QueryInterface(IID_IPicture, (void **)&p), S_OK); look(p, 8, 4); p->Release(); o->Release(); } VariantClear(&v);
    WCHAR path[MAX_PATH]; GetFullPathNameW(L"saved.bmp", MAX_PATH, path, NULL); IS(OleLoadPicturePath(path, NULL, 0, 0, IID_IPicture, (void **)&p), S_OK); if (p) p->Release();
    s = stream("nothing here at all", 19); IS(OleLoadPicture(s, 19, FALSE, IID_IPicture, (void **)&p), CTL_E_INVALIDPICTURE); CHECK(!p); s->Release();
}
static void icons_and_metafiles() {
    PICTDESC d = {sizeof d, PICTYPE_ICON}; d.icon.hicon = LoadIconW(NULL, (LPCWSTR)IDI_WARNING); IPicture *p; SHORT t; DWORD at; IS(OleCreatePictureIndirect(&d, IID_IPicture, FALSE, (void **)&p), S_OK); IS(p->get_Type(&t), S_OK); CHECK(t == PICTYPE_ICON); IS(p->get_Attributes(&at), S_OK); CHECK(at & PICTURE_TRANSPARENT); p->Release();
    RECT r = {0, 0, 2540, 1270}; HDC m = CreateEnhMetaFileW(NULL, NULL, &r, NULL); Rectangle(m, 0, 0, 50, 25); PICTDESC e = {sizeof e, PICTYPE_ENHMETAFILE}; e.emf.hemf = CloseEnhMetaFile(m); OLE_XSIZE_HIMETRIC x; IS(OleCreatePictureIndirect(&e, IID_IPicture, TRUE, (void **)&p), S_OK); if (p) { IS(p->get_Width(&x), S_OK); CHECK(x > 2500 && x < 2580); p->Release(); }
    COLORREF c; IS(OleTranslateColor(0x80000000 | COLOR_WINDOW, NULL, &c), S_OK); CHECK(c == GetSysColor(COLOR_WINDOW)); IS(OleTranslateColor(0x123456, NULL, &c), S_OK); CHECK(c == 0x123456); IS(OleTranslateColor(0x80000099, NULL, &c), E_INVALIDARG);
}
static const Test tests[] = { { "fonts", fonts }, { "pictures", pictures }, { "icons and metafiles", icons_and_metafiles } };
int main(int n, char **v) { CoInitialize(NULL); return run_all(tests, 3, n, v); }
