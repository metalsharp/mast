// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// Direct2D where others draw too: in a window, in a device context of GDI's, on a texture of Direct3D's and in a swap
// chain. What is in the windows is for pictures.py, which gets them as the Mac shows them.
#include "test.hpp"
#include <d2d1_3.h>
#include <d3d11.h>
#include <dwrite.h>
#include <dxgi1_2.h>

static ID2D1Factory1 *factory;
static IDWriteFactory *writes;
#define PP(x) reinterpret_cast<void **>(&(x))
typedef D2D1::ColorF Color;

static LRESULT CALLBACK proc(HWND w, UINT m, WPARAM a, LPARAM b) { if (m == WM_PAINT) { ValidateRect(w, NULL); return 0; } return DefWindowProcW(w, m, a, b); }
static HWND window(const wchar_t *title, int w, int h) {
    WNDCLASSW c = {};
    c.lpfnWndProc = proc; c.hInstance = GetModuleHandleW(NULL); c.lpszClassName = L"drawing"; c.hCursor = LoadCursorW(NULL, (LPCWSTR)IDC_ARROW);
    RegisterClassW(&c);
    RECT r = { 0, 0, w, h };
    AdjustWindowRect(&r, WS_OVERLAPPEDWINDOW, FALSE);
    HWND o = CreateWindowW(L"drawing", title, WS_OVERLAPPEDWINDOW | WS_VISIBLE, 100, 100, r.right - r.left, r.bottom - r.top, NULL, NULL, c.hInstance, NULL);
    return o;
}
static void messages() { MSG m; while (PeekMessageW(&m, NULL, 0, 0, PM_REMOVE)) { TranslateMessage(&m); DispatchMessageW(&m); } }
// Four squares, a circle in the middle and a line of text: red and green, blue and yellow.
static void scene(ID2D1RenderTarget *t, float w, float h) {
    ID2D1SolidColorBrush *b;
    IDWriteTextFormat *f;
    OK(t->CreateSolidColorBrush(Color(1, 0, 0), &b));
    t->SetTransform(D2D1::Matrix3x2F::Identity());
    t->Clear(Color(1, 1, 1));
    t->FillRectangle(D2D1::RectF(0, 0, w / 2, h / 2), b);
    b->SetColor(Color(0, 1, 0)); t->FillRectangle(D2D1::RectF(w / 2, 0, w, h / 2), b);
    b->SetColor(Color(0, 0, 1)); t->FillRectangle(D2D1::RectF(0, h / 2, w / 2, h), b);
    b->SetColor(Color(1, 1, 0)); t->FillRectangle(D2D1::RectF(w / 2, h / 2, w, h), b);
    b->SetColor(Color(1, 1, 1)); t->FillEllipse(D2D1::Ellipse(D2D1::Point2F(w / 2, h / 2), h / 4, h / 4), b);
    b->SetColor(Color(0, 0, 0));
    OK(writes->CreateTextFormat(L"Segoe UI", NULL, DWRITE_FONT_WEIGHT_BOLD, DWRITE_FONT_STYLE_NORMAL, DWRITE_FONT_STRETCH_NORMAL, h / 10, L"en-us", &f));
    f->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_CENTER); f->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
    t->DrawText(L"Mast", 4, f, D2D1::RectF(0, 0, w, h), b);
    GONE(f); GONE(b);
}
static void hwnd() {
    HWND w = window(L"Direct2D window", 320, 240);
    ID2D1HwndRenderTarget *t, *again;
    OK(factory->CreateHwndRenderTarget(D2D1::RenderTargetProperties(), D2D1::HwndRenderTargetProperties(w, D2D1::SizeU(320, 240)), &t));
    // The headers have no IID for this one.
    static const GUID iid = { 0x2cd90698, 0x12e2, 0x11dc, { 0x9f, 0xed, 0x00, 0x11, 0x43, 0xa0, 0x55, 0xf9 } };
    OK(t->QueryInterface(iid, PP(again))); CHECK(again == t); again->Release();
    CHECK(t->GetHwnd() == w && t->GetPixelSize().width == 320);
    t->BeginDraw(); scene(t, 320, 240); OK(t->EndDraw());
    messages();
    SetWindowPos(w, NULL, 0, 0, 480 + 320, 360 + 240, SWP_NOMOVE | SWP_NOZORDER);
    RECT r;
    GetClientRect(w, &r);
    OK(t->Resize(D2D1::SizeU(r.right, r.bottom)));
    CHECK(t->GetPixelSize().width == (UINT)r.right);
    ID2D1DeviceContext *c;
    OK(t->QueryInterface(__uuidof(ID2D1DeviceContext), PP(c))); c->Release();
    DWORD from = GetTickCount();
    int frames = 0;
    while (GetTickCount() - from < 4000) { messages(); t->BeginDraw(); D2D1_SIZE_F s = t->GetSize(); scene(t, s.width, s.height); OK(t->EndDraw()); frames++; Sleep(5); }
    printf("  %d pictures of %ldx%ld in 4 s\n", frames, r.right, r.bottom);
    CHECK(frames > 40);
    CHECK(!(t->CheckWindowState() & D2D1_WINDOW_STATE_OCCLUDED));
    GONE(t);
    DestroyWindow(w);
}
static void dc() {
    HDC m = CreateCompatibleDC(NULL);
    BITMAPINFO i = {};
    i.bmiHeader = { sizeof i.bmiHeader, 200, -100, 1, 32, BI_RGB };
    UINT32 *bits;
    HBITMAP b = CreateDIBSection(m, &i, DIB_RGB_COLORS, PP(bits), NULL, 0), old = (HBITMAP)SelectObject(m, b);
    ID2D1DCRenderTarget *t;
    auto how = D2D1::RenderTargetProperties(D2D1_RENDER_TARGET_TYPE_DEFAULT, D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_IGNORE), 0, 0, D2D1_RENDER_TARGET_USAGE_GDI_COMPATIBLE);
    OK(factory->CreateDCRenderTarget(&how, &t));
    t->BeginDraw();
    IS(t->EndDraw(), D2DERR_WRONG_STATE);                         // nothing is bound
    RECT part = { 100, 0, 200, 100 };
    OK(t->BindDC(m, &part));
    CHECK(t->GetPixelSize().width == 100);
    ID2D1GdiInteropRenderTarget *g;
    OK(t->QueryInterface(__uuidof(ID2D1GdiInteropRenderTarget), PP(g)));
    HDC inner;
    t->BeginDraw();
    scene(t, 100, 100);
    // GDI's drawing between Direct2D's.
    OK(g->GetDC(D2D1_DC_INITIALIZE_MODE_COPY, &inner));
    CHECK(GetPixel(inner, 5, 5) == RGB(255, 0, 0));
    RECT q = { 0, 0, 10, 10 };
    HBRUSH h = CreateSolidBrush(RGB(1, 2, 3));
    FillRect(inner, &q, h); DeleteObject(h);
    OK(g->ReleaseDC(NULL));
    OK(t->EndDraw());
    g->Release();
    GdiFlush();
    CHECK(GetPixel(m, 105, 5) == RGB(1, 2, 3)); CHECK(GetPixel(m, 115, 15) == RGB(255, 0, 0)); CHECK(GetPixel(m, 190, 10) == RGB(0, 255, 0)); CHECK(GetPixel(m, 110, 90) == RGB(0, 0, 255)); CHECK(GetPixel(m, 195, 95) == RGB(255, 255, 0));
    CHECK(GetPixel(m, 50, 50) == RGB(0, 0, 0));
    GONE(t);
    SelectObject(m, old); DeleteObject(b); DeleteDC(m);
}
static void d3d() {
    typedef HRESULT WINAPI Create(IDXGIAdapter *, D3D_DRIVER_TYPE, HMODULE, UINT, const D3D_FEATURE_LEVEL *, UINT, UINT, ID3D11Device **, D3D_FEATURE_LEVEL *, ID3D11DeviceContext **);
    HMODULE l = LoadLibraryW(L"d3d11.dll");
    auto create = l ? (Create *)(void *)GetProcAddress(l, "D3D11CreateDevice") : NULL;
    if (!create) { printf("  no Direct3D 11 here\n"); return; }
    ID3D11Device *d; ID3D11DeviceContext *c;
    OK(create(NULL, D3D_DRIVER_TYPE_HARDWARE, NULL, D3D11_CREATE_DEVICE_BGRA_SUPPORT, NULL, 0, D3D11_SDK_VERSION, &d, NULL, &c));
    D3D11_TEXTURE2D_DESC td = { 128, 64, 1, 1, DXGI_FORMAT_B8G8R8A8_UNORM, { 1, 0 }, D3D11_USAGE_DEFAULT, D3D11_BIND_RENDER_TARGET | D3D11_BIND_SHADER_RESOURCE, 0, 0 };
    ID3D11Texture2D *x, *staging;
    OK(d->CreateTexture2D(&td, NULL, &x));
    td.Usage = D3D11_USAGE_STAGING; td.BindFlags = 0; td.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
    OK(d->CreateTexture2D(&td, NULL, &staging));
    std::vector<UINT32> px;
    auto read = [&] { px.assign(128 * 64, 0); c->CopyResource(staging, x); D3D11_MAPPED_SUBRESOURCE m; if (FAILED(c->Map(staging, 0, D3D11_MAP_READ, 0, &m))) return; for (int y = 0; y < 64; y++) memcpy(&px[y * 128], (BYTE *)m.pData + y * m.RowPitch, 512); c->Unmap(staging, 0); };
    IDXGISurface *s;
    OK(x->QueryInterface(__uuidof(IDXGISurface), PP(s)));
    // Direct3D's own drawing first, which Direct2D's goes over.
    ID3D11RenderTargetView *v;
    OK(d->CreateRenderTargetView(x, NULL, &v));
    float gray[] = { 0.2f, 0.4f, 0.6f, 1 };
    c->ClearRenderTargetView(v, gray);
    ID2D1RenderTarget *t;
    OK(factory->CreateDxgiSurfaceRenderTarget(s, D2D1::RenderTargetProperties(D2D1_RENDER_TARGET_TYPE_DEFAULT, D2D1::PixelFormat(DXGI_FORMAT_UNKNOWN, D2D1_ALPHA_MODE_PREMULTIPLIED)), &t));
    CHECK(t->GetPixelSize().width == 128 && t->GetPixelFormat().format == DXGI_FORMAT_B8G8R8A8_UNORM);
    ID2D1SolidColorBrush *b;
    OK(t->CreateSolidColorBrush(Color(1, 0, 0, 0.5f), &b));
    t->BeginDraw(); t->FillRectangle(D2D1::RectF(0, 0, 64, 64), b); OK(t->EndDraw());
    read();
    CHECK(px[70] == 0xff336699);
    UINT32 p = px[10];
    CHECK(abs((int)(p >> 16 & 255) - 153) < 3 && abs((int)(p >> 8 & 255) - 51) < 3 && abs((int)(p & 255) - 77) < 3);
    // Direct3D again, and then Direct2D sees it.
    c->ClearRenderTargetView(v, gray);
    t->BeginDraw(); t->FillRectangle(D2D1::RectF(64, 0, 128, 64), b); OK(t->EndDraw());
    read();
    CHECK(px[10] == 0xff336699 && px[70] != 0xff336699);
    GONE(b); GONE(t);
    // A device of Direct2D's, whose bitmap is the texture.
    IDXGIDevice *gd;
    OK(d->QueryInterface(__uuidof(IDXGIDevice), PP(gd)));
    ID2D1Device *dd, *own; ID2D1DeviceContext *dc, *short_; ID2D1Bitmap1 *target;
    OK(factory->CreateDevice(gd, &dd)); OK(dd->CreateDeviceContext(D2D1_DEVICE_CONTEXT_OPTIONS_NONE, &dc));
    typedef HRESULT WINAPI Device(IDXGIDevice *, const D2D1_CREATION_PROPERTIES *, ID2D1Device **); typedef HRESULT WINAPI Context(IDXGISurface *, const D2D1_CREATION_PROPERTIES *, ID2D1DeviceContext **);
    HMODULE d2 = GetModuleHandleW(L"d2d1.dll");
    OK(((Device *)(void *)GetProcAddress(d2, "D2D1CreateDevice"))(gd, NULL, &own)); GONE(own);
    OK(((Context *)(void *)GetProcAddress(d2, "D2D1CreateDeviceContext"))(s, NULL, &short_));
    short_->BeginDraw(); short_->Clear(Color(0, 0, 1)); OK(short_->EndDraw()); GONE(short_);
    read(); CHECK(px[0] == 0xff0000ff);
    OK(dc->CreateBitmapFromDxgiSurface(s, NULL, &target));
    CHECK(target->GetOptions() & D2D1_BITMAP_OPTIONS_TARGET);
    IDXGISurface *back;
    OK(target->GetSurface(&back)); CHECK(back == s); back->Release();
    ID2D1Device2 *d2_; IDXGIDevice *same;
    OK(dd->QueryInterface(__uuidof(ID2D1Device2), PP(d2_))); OK(d2_->GetDxgiDevice(&same)); CHECK(same == gd); same->Release(); d2_->Release();
    dc->SetTarget(target);
    dc->BeginDraw(); scene(dc, 128, 64); OK(dc->EndDraw());
    read();
    CHECK(px[0] == 0xffff0000 && px[127] == 0xff00ff00 && px[63 * 128] == 0xff0000ff && px[63 * 128 + 127] == 0xffffff00);
    dc->SetTarget(NULL);
    GONE(target);
    // In a window, through a swap chain.
    HWND w = window(L"Direct2D swap chain", 480, 360);
    IDXGIAdapter *a; IDXGIFactory2 *f; IDXGISwapChain1 *sc;
    OK(gd->GetAdapter(&a)); OK(a->GetParent(__uuidof(IDXGIFactory2), PP(f)));
    DXGI_SWAP_CHAIN_DESC1 sd = {};
    sd.Width = 480; sd.Height = 360; sd.Format = DXGI_FORMAT_B8G8R8A8_UNORM; sd.SampleDesc.Count = 1; sd.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT; sd.BufferCount = 2; sd.SwapEffect = DXGI_SWAP_EFFECT_FLIP_SEQUENTIAL; sd.Scaling = DXGI_SCALING_STRETCH;
    OK(f->CreateSwapChainForHwnd(d, w, &sd, NULL, NULL, &sc));
    IDXGISurface *buffer;
    OK(sc->GetBuffer(0, __uuidof(IDXGISurface), PP(buffer)));
    D2D1_BITMAP_PROPERTIES1 bp = D2D1::BitmapProperties1(D2D1_BITMAP_OPTIONS_TARGET | D2D1_BITMAP_OPTIONS_CANNOT_DRAW, D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_IGNORE));
    OK(dc->CreateBitmapFromDxgiSurface(buffer, &bp, &target));
    dc->SetTarget(target);
    DWORD from = GetTickCount();
    int frames = 0;
    while (GetTickCount() - from < 4000) { messages(); dc->BeginDraw(); scene(dc, 480, 360); OK(dc->EndDraw()); OK(sc->Present(1, 0)); frames++; }
    printf("  %d pictures of 480x360 in 4 s\n", frames);
    CHECK(frames > 40);
    dc->SetTarget(NULL);
    GONE(target); buffer->Release(); sc->Release(); f->Release(); a->Release(); GONE(dc); GONE(dd); gd->Release(); v->Release(); s->Release(); staging->Release(); x->Release(); c->Release(); d->Release();
    DestroyWindow(w);
}

int main(int argc, char **argv) {
    CoInitializeEx(NULL, COINIT_APARTMENTTHREADED);
    HRESULT r = D2D1CreateFactory(D2D1_FACTORY_TYPE_SINGLE_THREADED, __uuidof(ID2D1Factory1), NULL, PP(factory));
    if (SUCCEEDED(r)) r = DWriteCreateFactory(DWRITE_FACTORY_TYPE_SHARED, __uuidof(IDWriteFactory), (IUnknown **)&writes);
    if (FAILED(r)) { printf("the factories: 0x%08lx\n", (unsigned long)r); return 1; }
    static const Named tests[] = { { "hwnd", hwnd }, { "dc", dc }, { "d3d", d3d } };
    int result = run_named(tests, argc, argv);
    if (ULONG n = factory->Release()) { printf("the factory has %lu references left\n", n); result = 1; }
    return result;
}
