// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// tests/graphics/empty.c: swap chains of no size for windows with no client area, as the Epic Games Launcher makes for its notifications
// (popups of 0 x 1, then CreateSwapChain with a width and height of 0). DXGI takes the size from the window; an engine that refuses it
// made the launcher restart without end.
#include <windows.h>
#include <d3d11.h>
#include <dxgi.h>
#include <stdio.h>

static int checks, failed;
static void one(ID3D11Device *d, IDXGIFactory1 *f, int w, int h) {
    HWND win = CreateWindowExW(WS_EX_TOOLWINDOW, L"UnrealWindow", L"", WS_POPUP | WS_CLIPSIBLINGS | WS_CLIPCHILDREN, 960, 552, w, h, 0, 0, GetModuleHandleW(0), 0);
    DXGI_SWAP_CHAIN_DESC s = {0};
    s.BufferDesc.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
    s.SampleDesc.Count = 1; s.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT; s.BufferCount = 1; s.OutputWindow = win; s.Windowed = TRUE;
    s.SwapEffect = DXGI_SWAP_EFFECT_DISCARD;
    IDXGISwapChain *chain = 0;
    HRESULT e = f->lpVtbl->CreateSwapChain(f, (IUnknown *)d, &s, &chain);
    checks++;
    if (e != S_OK || !chain) { failed++; printf("  a window of %d x %d: %08lx\n", w, h, (unsigned long)e); }
    if (chain) chain->lpVtbl->Release(chain);
    DestroyWindow(win);
}
int main(void) {
    WNDCLASSW c = {0}; c.lpfnWndProc = DefWindowProcW; c.hInstance = GetModuleHandleW(0); c.lpszClassName = L"UnrealWindow";
    RegisterClassW(&c);
    ID3D11Device *d = 0; ID3D11DeviceContext *x = 0; IDXGIFactory1 *f = 0;
    if (D3D11CreateDevice(0, D3D_DRIVER_TYPE_HARDWARE, 0, D3D11_CREATE_DEVICE_BGRA_SUPPORT, 0, 0, D3D11_SDK_VERSION, &d, 0, &x) != S_OK || CreateDXGIFactory1(&IID_IDXGIFactory1, (void **)&f) != S_OK) { printf("empty: no device\n"); return 1; }
    one(d, f, 0, 1);
    one(d, f, 1, 0);
    one(d, f, 0, 0);
    one(d, f, 64, 64);
    printf("empty: %d checks, %d failed\n", checks, failed);
    return failed != 0;
}
