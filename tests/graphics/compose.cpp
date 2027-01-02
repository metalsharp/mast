// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// DirectComposition: swap chains and a surface in a tree of visuals, moved, scaled, clipped, mixed and in front of each other, in a white window. See
// compose.sh, which looks at the window meanwhile. The interfaces are declared here from Microsoft's metadata, see CLEANROOM.md.
// With `refused`: no device where the engine has no layers for composition.
#include <windows.h>
#include <d3d11_1.h>
#include <d3d12.h>
#include <dxgi1_4.h>
#include <math.h>
#include <stdio.h>
#include <initializer_list>

struct Matrix { float m[6]; };
struct Box { float l, t, r, b; };
struct Animation : IUnknown {
    virtual HRESULT STDMETHODCALLTYPE Reset() = 0;
    virtual HRESULT STDMETHODCALLTYPE SetAbsoluteBeginTime(LARGE_INTEGER) = 0;
    virtual HRESULT STDMETHODCALLTYPE AddCubic(double, float, float, float, float) = 0;
    virtual HRESULT STDMETHODCALLTYPE AddSinusoidal(double, float, float, float, float) = 0;
    virtual HRESULT STDMETHODCALLTYPE AddRepeat(double, double) = 0;
    virtual HRESULT STDMETHODCALLTYPE End(double, float) = 0;
};
struct Scale : IUnknown {
    virtual HRESULT STDMETHODCALLTYPE AnimateX(Animation *) = 0;
    virtual HRESULT STDMETHODCALLTYPE X(float) = 0;
    virtual HRESULT STDMETHODCALLTYPE AnimateY(Animation *) = 0;
    virtual HRESULT STDMETHODCALLTYPE Y(float) = 0;
};
struct Effect : IUnknown {
    virtual HRESULT STDMETHODCALLTYPE AnimateOpacity(Animation *) = 0;
    virtual HRESULT STDMETHODCALLTYPE Opacity(float) = 0;
    virtual HRESULT STDMETHODCALLTYPE Transform3D(IUnknown *) = 0;
};
struct Surface : IUnknown {
    virtual HRESULT STDMETHODCALLTYPE BeginDraw(const RECT *, REFIID, void **, POINT *) = 0;
    virtual HRESULT STDMETHODCALLTYPE EndDraw() = 0;
    virtual HRESULT STDMETHODCALLTYPE SuspendDraw() = 0;
    virtual HRESULT STDMETHODCALLTYPE ResumeDraw() = 0;
    virtual HRESULT STDMETHODCALLTYPE Scroll(const RECT *, const RECT *, int, int) = 0;
};
struct Visual : IUnknown {
    virtual HRESULT STDMETHODCALLTYPE AnimateX(Animation *) = 0;
    virtual HRESULT STDMETHODCALLTYPE X(float) = 0;
    virtual HRESULT STDMETHODCALLTYPE AnimateY(Animation *) = 0;
    virtual HRESULT STDMETHODCALLTYPE Y(float) = 0;
    virtual HRESULT STDMETHODCALLTYPE Transform(IUnknown *) = 0;
    virtual HRESULT STDMETHODCALLTYPE TransformBy(const Matrix &) = 0;
    virtual HRESULT STDMETHODCALLTYPE TransformParent(Visual *) = 0;
    virtual HRESULT STDMETHODCALLTYPE SetEffect(IUnknown *) = 0;
    virtual HRESULT STDMETHODCALLTYPE Interpolation(int) = 0;
    virtual HRESULT STDMETHODCALLTYPE Border(int) = 0;
    virtual HRESULT STDMETHODCALLTYPE Clip(IUnknown *) = 0;
    virtual HRESULT STDMETHODCALLTYPE ClipBy(const Box &) = 0;
    virtual HRESULT STDMETHODCALLTYPE Content(IUnknown *) = 0;
    virtual HRESULT STDMETHODCALLTYPE Add(Visual *, BOOL, Visual *) = 0;
    virtual HRESULT STDMETHODCALLTYPE Remove(Visual *) = 0;
    virtual HRESULT STDMETHODCALLTYPE RemoveAll() = 0;
    virtual HRESULT STDMETHODCALLTYPE Composite(int) = 0;
};
struct Target : IUnknown { virtual HRESULT STDMETHODCALLTYPE SetRoot(Visual *) = 0; };
struct Device : IUnknown {
    virtual HRESULT STDMETHODCALLTYPE Commit() = 0;
    virtual HRESULT STDMETHODCALLTYPE WaitForCommit() = 0;
    virtual HRESULT STDMETHODCALLTYPE Statistics(void *) = 0;
    virtual HRESULT STDMETHODCALLTYPE ForWindow(HWND, BOOL, Target **) = 0;
    virtual HRESULT STDMETHODCALLTYPE NewVisual(Visual **) = 0;
    virtual HRESULT STDMETHODCALLTYPE NewSurface(UINT, UINT, DXGI_FORMAT, DXGI_ALPHA_MODE, Surface **) = 0;
    virtual HRESULT STDMETHODCALLTYPE NewVirtualSurface(UINT, UINT, DXGI_FORMAT, DXGI_ALPHA_MODE, IUnknown **) = 0;
    virtual HRESULT STDMETHODCALLTYPE FromHandle(HANDLE, IUnknown **) = 0;
    virtual HRESULT STDMETHODCALLTYPE FromWindow(HWND, IUnknown **) = 0;
    virtual HRESULT STDMETHODCALLTYPE NewTranslate(IUnknown **) = 0;
    virtual HRESULT STDMETHODCALLTYPE NewScale(Scale **) = 0;
    virtual HRESULT STDMETHODCALLTYPE NewRotate(IUnknown **) = 0;
    virtual HRESULT STDMETHODCALLTYPE NewSkew(IUnknown **) = 0;
    virtual HRESULT STDMETHODCALLTYPE NewMatrix(IUnknown **) = 0;
    virtual HRESULT STDMETHODCALLTYPE NewGroup(IUnknown **, UINT, IUnknown **) = 0;
    virtual HRESULT STDMETHODCALLTYPE NewTranslate3D(IUnknown **) = 0;
    virtual HRESULT STDMETHODCALLTYPE NewScale3D(IUnknown **) = 0;
    virtual HRESULT STDMETHODCALLTYPE NewRotate3D(IUnknown **) = 0;
    virtual HRESULT STDMETHODCALLTYPE NewMatrix3D(IUnknown **) = 0;
    virtual HRESULT STDMETHODCALLTYPE NewGroup3D(IUnknown **, UINT, IUnknown **) = 0;
    virtual HRESULT STDMETHODCALLTYPE NewEffect(Effect **) = 0;
    virtual HRESULT STDMETHODCALLTYPE NewClip(IUnknown **) = 0;
    virtual HRESULT STDMETHODCALLTYPE NewAnimation(Animation **) = 0;
    virtual HRESULT STDMETHODCALLTYPE Valid(BOOL *) = 0;
};
static const GUID IID_Device = { 0xC37EA93A, 0xE7AA, 0x450D, { 0xB1, 0x6F, 0x97, 0x46, 0xCB, 0x04, 0x07, 0xF3 } };
static const GUID IID_Transform = { 0xFD55FAA7, 0x37E0, 0x4C20, { 0x95, 0xD2, 0x9B, 0xE4, 0x5B, 0xC3, 0x3F, 0x55 } };

static int failed;
#define IS(got, wanted) do { HRESULT r_ = (HRESULT)(got); if (r_ != (HRESULT)(wanted)) { printf("FAILED: line %d: %s is %08lx, not %08lx\n", __LINE__, #got, (unsigned long)r_, (unsigned long)(wanted)); failed = 1; } } while (0)
#define NEED(call) do { HRESULT r_ = (call); if (FAILED(r_)) { printf("FAILED: line %d: %s is %08lx\n", __LINE__, #call, (unsigned long)r_); return 1; } } while (0)

static ID3D11Device *device;
static ID3D11DeviceContext *context;
static IDXGIFactory2 *factory;
static void paint(ID3D11Texture2D *to, float r, float g, float b, float a) {
    ID3D11RenderTargetView *view = NULL;
    const float color[4] = { r, g, b, a };
    if (SUCCEEDED(device->CreateRenderTargetView(to, NULL, &view))) { context->ClearRenderTargetView(view, color); view->Release(); } else failed = 1;
}
static IDXGISwapChain1 *chain(UINT w, UINT h, float r, float g, float b, float a) {
    DXGI_SWAP_CHAIN_DESC1 d = {};
    d.Width = w; d.Height = h; d.Format = DXGI_FORMAT_B8G8R8A8_UNORM; d.SampleDesc.Count = 1; d.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
    d.BufferCount = 2; d.SwapEffect = DXGI_SWAP_EFFECT_FLIP_SEQUENTIAL; d.AlphaMode = a < 1 ? DXGI_ALPHA_MODE_PREMULTIPLIED : DXGI_ALPHA_MODE_IGNORE;
    IDXGISwapChain1 *c = NULL;
    IS(factory->CreateSwapChainForComposition(device, &d, NULL, &c), S_OK);
    ID3D11Texture2D *buffer = NULL;
    if (!c || FAILED(c->GetBuffer(0, IID_PPV_ARGS(&buffer)))) return c;
    paint(buffer, r, g, b, a);
    buffer->Release();
    IS(c->Present(0, 0), S_OK);
    return c;
}
// The same with Direct3D 12.
static IDXGISwapChain1 *chain12(ID3D12Device *from, ID3D12CommandQueue *queue, UINT w, UINT h, float r, float g, float b) {
    DXGI_SWAP_CHAIN_DESC1 d = {};
    d.Width = w; d.Height = h; d.Format = DXGI_FORMAT_B8G8R8A8_UNORM; d.SampleDesc.Count = 1; d.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
    d.BufferCount = 2; d.SwapEffect = DXGI_SWAP_EFFECT_FLIP_DISCARD; d.AlphaMode = DXGI_ALPHA_MODE_IGNORE;
    IDXGISwapChain1 *c = NULL; ID3D12Resource *buffer = NULL; ID3D12CommandAllocator *room = NULL; ID3D12GraphicsCommandList *list = NULL; ID3D12DescriptorHeap *views = NULL; ID3D12Fence *fence = NULL;
    IS(factory->CreateSwapChainForComposition(queue, &d, NULL, &c), S_OK);
    if (!c) return NULL;
    const D3D12_DESCRIPTOR_HEAP_DESC one = { D3D12_DESCRIPTOR_HEAP_TYPE_RTV, 1, D3D12_DESCRIPTOR_HEAP_FLAG_NONE, 0 };
    IS(c->GetBuffer(0, IID_PPV_ARGS(&buffer)), S_OK);
    IS(from->CreateCommandAllocator(D3D12_COMMAND_LIST_TYPE_DIRECT, IID_PPV_ARGS(&room)), S_OK);
    IS(from->CreateCommandList(0, D3D12_COMMAND_LIST_TYPE_DIRECT, room, NULL, IID_PPV_ARGS(&list)), S_OK);
    IS(from->CreateDescriptorHeap(&one, IID_PPV_ARGS(&views)), S_OK);
    IS(from->CreateFence(0, D3D12_FENCE_FLAG_NONE, IID_PPV_ARGS(&fence)), S_OK);
    if (failed) return c;
    const D3D12_CPU_DESCRIPTOR_HANDLE view = views->GetCPUDescriptorHandleForHeapStart();
    from->CreateRenderTargetView(buffer, NULL, view);
    D3D12_RESOURCE_BARRIER to = {};
    to.Transition.pResource = buffer; to.Transition.Subresource = D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES;
    to.Transition.StateBefore = D3D12_RESOURCE_STATE_PRESENT; to.Transition.StateAfter = D3D12_RESOURCE_STATE_RENDER_TARGET;
    list->ResourceBarrier(1, &to);
    const float color[4] = { r, g, b, 1 };
    list->ClearRenderTargetView(view, color, 0, NULL);
    to.Transition.StateBefore = D3D12_RESOURCE_STATE_RENDER_TARGET; to.Transition.StateAfter = D3D12_RESOURCE_STATE_PRESENT;
    list->ResourceBarrier(1, &to);
    IS(list->Close(), S_OK);
    ID3D12CommandList *all[] = { list };
    queue->ExecuteCommandLists(1, all);
    IS(c->Present(0, 0), S_OK);
    queue->Signal(fence, 1);
    for (int i = 0; i < 1000 && fence->GetCompletedValue() < 1; i++) Sleep(1);
    fence->Release(); views->Release(); list->Release(); room->Release(); buffer->Release();
    return c;
}
static void wait(DWORD until) {
    static DWORD began;
    if (!began) began = GetTickCount();
    for (; GetTickCount() - began < until; Sleep(10)) { MSG m; while (PeekMessageW(&m, NULL, 0, 0, PM_REMOVE)) DispatchMessageW(&m); }
}

int main(int argc, char **) {
    HMODULE dll = LoadLibraryA("dcomp.dll");
    typedef HRESULT (WINAPI *Create)(IUnknown *, REFIID, void **);
    Create create = (Create)(void *)GetProcAddress(dll, "DCompositionCreateDevice"), create2 = (Create)(void *)GetProcAddress(dll, "DCompositionCreateDevice2");
    Device *d = NULL, *drawing = NULL;
    if (argc > 1) { IS(create(NULL, IID_Device, (void **)&d), E_NOTIMPL); return failed; }
    WNDCLASSW c = {};
    c.lpfnWndProc = DefWindowProcW; c.hInstance = GetModuleHandleW(NULL); c.hbrBackground = (HBRUSH)GetStockObject(WHITE_BRUSH); c.lpszClassName = L"compose";
    RegisterClassW(&c);
    HWND w = CreateWindowExW(0, L"compose", L"Compose", WS_POPUP | WS_VISIBLE, 100, 100, 400, 300, NULL, NULL, c.hInstance, NULL);
    wait(1);
    NEED(D3D11CreateDevice(NULL, D3D_DRIVER_TYPE_HARDWARE, NULL, D3D11_CREATE_DEVICE_BGRA_SUPPORT, NULL, 0, D3D11_SDK_VERSION, &device, NULL, &context));
    NEED(CreateDXGIFactory1(IID_PPV_ARGS(&factory)));
    IDXGIDevice *dxgi = NULL;
    NEED(device->QueryInterface(IID_PPV_ARGS(&dxgi)));

    // As the launcher of issue 228: a swap chain first, then a device without one of Direct3D's.
    IDXGISwapChain1 *red = chain(100, 100, 1, 0, 0, 1);
    NEED(create(NULL, IID_Device, (void **)&d));
    NEED(create(dxgi, IID_Device, (void **)&drawing));
    void *none = &none;
    IS(create2(NULL, IID_Device, &none), E_NOTIMPL);
    IS(create(NULL, IID_Transform, &none), E_NOINTERFACE);
    IS(create(NULL, IID_Device, NULL), E_INVALIDARG);
    BOOL valid = FALSE;
    IS(d->Valid(&valid), S_OK); IS(valid, TRUE);

    Target *target = NULL, *second = NULL;
    NEED(d->ForWindow(w, TRUE, &target));
    IS(d->ForWindow(w, TRUE, &second), 0x88980800);
    IS(d->ForWindow((HWND)0x12345678, TRUE, &second), E_INVALIDARG);
    Visual *root, *v[8];
    NEED(d->NewVisual(&root));
    for (Visual *&one : v) NEED(d->NewVisual(&one));
    IS(target->SetRoot(root), S_OK);

    // At 20,20 and 100 on a side. Magenta is behind it, as it goes above no sibling, and shows below and at the right. Yellow is in front,
    // from Direct3D 12.
    IS(v[0]->Content(red), S_OK); IS(v[0]->X(20), S_OK); IS(v[0]->Y(20), S_OK);
    IS(root->Add(v[0], FALSE, NULL), S_OK);
    IS(root->Add(v[0], FALSE, NULL), E_INVALIDARG);
    IS(v[0]->Add(root, FALSE, NULL), E_INVALIDARG);
    ID3D12Device *device12 = NULL; ID3D12CommandQueue *queue = NULL;
    const D3D12_COMMAND_QUEUE_DESC direct = { D3D12_COMMAND_LIST_TYPE_DIRECT, 0, D3D12_COMMAND_QUEUE_FLAG_NONE, 0 };
    NEED(D3D12CreateDevice(NULL, D3D_FEATURE_LEVEL_11_0, IID_PPV_ARGS(&device12)));
    NEED(device12->CreateCommandQueue(&direct, IID_PPV_ARGS(&queue)));
    IDXGISwapChain1 *magenta = chain(120, 120, 1, 0, 1, 1), *yellow = chain12(device12, queue, 30, 30, 1, 1, 0);
    IS(v[1]->Content(magenta), S_OK); IS(v[1]->X(20), S_OK); IS(v[1]->Y(20), S_OK);
    IS(root->Add(v[1], TRUE, NULL), S_OK);
    IS(v[2]->Content(yellow), S_OK); IS(v[2]->X(30), S_OK); IS(v[2]->Y(30), S_OK);
    IS(root->Add(v[2], TRUE, v[0]), S_OK);
    // The offset comes first, and then the transform: 320 and 100 wide become 160 and 50, by a group of the one scale.
    IDXGISwapChain1 *green = chain(100, 100, 0, 1, 0, 1);
    Scale *half; IUnknown *group;
    NEED(d->NewScale(&half));
    IS(half->X(0.5f), S_OK); IS(half->Y(NAN), E_INVALIDARG);
    IUnknown *members[1] = { half };
    NEED(d->NewGroup(members, 1, &group));
    IS(v[3]->Content(green), S_OK); IS(v[3]->X(320), S_OK); IS(v[3]->Y(20), S_OK); IS(v[3]->Transform(group), S_OK);
    IS(root->Add(v[3], FALSE, NULL), S_OK);
    // Blue, of which a clip leaves the left half, below the others; an animation brings it there.
    IDXGISwapChain1 *blue = chain(100, 100, 0, 0, 1, 1);
    Animation *slide; const Box left = { 0, 0, 50, 100 };
    NEED(d->NewAnimation(&slide));
    LARGE_INTEGER begin; begin.QuadPart = 0x123456789LL;
    IS(slide->SetAbsoluteBeginTime(begin), S_OK);
    IS(slide->AddCubic(0, 300, -280, 0, 0), S_OK); IS(slide->End(1, 20), S_OK);
    IS(v[4]->Content(blue), S_OK); IS(v[4]->AnimateX(slide), S_OK); IS(v[4]->Y(160), S_OK); IS(v[4]->ClipBy(left), S_OK);
    IS(root->Add(v[4], FALSE, NULL), S_OK);
    // Black at half its opacity, and a grey that is half transparent itself, with its colors multiplied already: two greys on the white window.
    IDXGISwapChain1 *black = chain(100, 100, 0, 0, 0, 1), *half_grey = chain(60, 100, .25f, .25f, .25f, .5f);
    Effect *faint;
    NEED(d->NewEffect(&faint));
    IS(faint->Opacity(.5f), S_OK);
    IS(v[5]->Content(black), S_OK); IS(v[5]->X(160), S_OK); IS(v[5]->Y(160), S_OK); IS(v[5]->SetEffect(faint), S_OK);
    IS(root->Add(v[5], FALSE, NULL), S_OK);
    IS(v[6]->Content(half_grey), S_OK); IS(v[6]->X(300), S_OK); IS(v[6]->Y(160), S_OK);
    IS(root->Add(v[6], FALSE, NULL), S_OK);

    // A surface of the other device's: cyan, and then its right half orange.
    Surface *surface = NULL;
    IS(d->NewSurface(60, 60, DXGI_FORMAT_B8G8R8A8_UNORM, DXGI_ALPHA_MODE_IGNORE, &surface), E_INVALIDARG);
    NEED(drawing->NewSurface(60, 60, DXGI_FORMAT_B8G8R8A8_UNORM, DXGI_ALPHA_MODE_IGNORE, &surface));
    ID3D11Texture2D *texture = NULL, *again = NULL; POINT at = { 7, 7 };
    const RECT right = { 30, 0, 60, 60 };
    IS(surface->EndDraw(), 0x88980802);
    IS(surface->BeginDraw(&right, IID_PPV_ARGS(&texture), &at), E_INVALIDARG);
    IS(surface->BeginDraw(NULL, IID_PPV_ARGS(&texture), &at), S_OK);
    if (!texture) return 1;
    IS(at.x, 0); IS(at.y, 0);
    IS(surface->BeginDraw(NULL, IID_PPV_ARGS(&again), &at), 0x88980801);
    IS(surface->SuspendDraw(), S_OK); IS(surface->SuspendDraw(), 0x88980801); IS(surface->ResumeDraw(), S_OK);
    paint(texture, 0, 1, 1, 1);
    texture->Release();
    IS(surface->EndDraw(), S_OK);
    // The rest of it stays when a part is drawn again.
    IS(surface->BeginDraw(&right, IID_PPV_ARGS(&texture), &at), S_OK);
    ID3D11RenderTargetView *view = NULL; ID3D11DeviceContext1 *more = NULL;
    NEED(device->CreateRenderTargetView(texture, NULL, &view)); NEED(context->QueryInterface(IID_PPV_ARGS(&more)));
    const float orange[4] = { 1, .5f, 0, 1 }; const RECT to = { at.x, at.y, at.x + 30, at.y + 60 };
    more->ClearView(view, orange, &to, 1);
    more->Release(); view->Release(); texture->Release();
    IS(surface->EndDraw(), S_OK);
    IS(v[7]->Content(surface), S_OK); IS(v[7]->X(300), S_OK); IS(v[7]->Y(20), S_OK);
    IS(root->Add(v[7], FALSE, NULL), S_OK);
    IS(d->Commit(), S_OK);
    puts("shown");
    wait(4000);

    // What isn't committed isn't seen.
    IS(v[0]->X(260), S_OK); IS(v[0]->Y(100), S_OK);
    IS(root->Remove(v[1]), S_OK); IS(root->Remove(v[1]), E_INVALIDARG);
    wait(8000);
    IS(d->Commit(), S_OK);
    wait(12000);
    // The target's end takes the picture away.
    IS(target->SetRoot(NULL), S_OK);
    IS(target->Release(), 0);
    NEED(d->ForWindow(w, TRUE, &target));
    IS(target->Release(), 0);
    wait(16000);
    for (Visual *one : v) { one->AddRef(); one->Release(); }
    IS(root->RemoveAll(), S_OK);
    for (Visual *one : v) IS(one->Release(), 0);
    IS(root->Release(), 0); IS(group->Release(), 0); IS(half->Release(), 0); IS(slide->Release(), 0); IS(faint->Release(), 0);
    IS(surface->Release(), 0); IS(drawing->Release(), 0); IS(d->Release(), 0);
    for (IDXGISwapChain1 *one : { red, magenta, yellow, green, blue, black, half_grey }) IS(one->Release(), 0);
    puts(failed ? "FAILED" : "fine");
    return failed;
}
