// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// hooks.c: a library that puts its own functions into the tables of a graphics API's objects, as NVIDIA's Streamline does to
// generate frames and overlays do to draw: it asks what the table's memory is, makes it writable, and puts a function of its own
// into it. Every object of that kind, also one that another call gives, then has to come through it, and what was there before
// has to work from it.
#define COBJMACROS
#define INITGUID
#include <windows.h>
#include <dxgi1_6.h>
#include <d3d12.h>
#include <stdio.h>
typedef HRESULT (STDMETHODCALLTYPE *Create)(IDXGIFactory2 *, IUnknown *, HWND, const DXGI_SWAP_CHAIN_DESC1 *, const DXGI_SWAP_CHAIN_FULLSCREEN_DESC *, IDXGIOutput *, IDXGISwapChain1 **);
typedef HRESULT (STDMETHODCALLTYPE *Show)(IDXGISwapChain *, UINT, UINT);
static Create create;
static Show show;
static int creates, shows, wrong;
static HRESULT STDMETHODCALLTYPE my_create(IDXGIFactory2 *a, IUnknown *b, HWND c, const DXGI_SWAP_CHAIN_DESC1 *d, const DXGI_SWAP_CHAIN_FULLSCREEN_DESC *e, IDXGIOutput *f, IDXGISwapChain1 **g) { creates++; return create(a, b, c, d, e, f, g); }
static HRESULT STDMETHODCALLTYPE my_show(IDXGISwapChain *a, UINT b, UINT c) { shows++; return show(a, b, c); }
static void check(int right, const char *what) { if (!right) { wrong++; printf("wrong: %s (error %lu)\n", what, GetLastError()); fflush(stdout); } }
static void hook(void *object, int slot, void *mine, void **before) {
  void **t = *(void ***)object;
  DWORD was = 0, x = 0;
  MEMORY_BASIC_INFORMATION m = {0};
  check(VirtualQuery(t + slot, &m, sizeof m) == sizeof m && m.State == MEM_COMMIT, "a table is memory that is there");
  check(VirtualProtect(t + slot, sizeof *t, PAGE_EXECUTE_READWRITE, &was), "a table can be made writable");
  *before = t[slot];
  if (wrong) return;
  t[slot] = mine;
  check(t[slot] == mine, "a table keeps what is put into it");
  check(VirtualProtect(t + slot, sizeof *t, was, &x), "a table can have its protection back");
  // Streamline looks at the function's own code too, and goes back to how it was.
  check(VirtualProtect(*before, 16, PAGE_READWRITE, &was) && VirtualProtect(*before, 16, was, &x), "a function's code can be looked at");
}
int main(void) {
  IDXGIFactory1 *first = 0;
  IDXGIFactory4 *other = 0;
  ID3D12Device *device = 0;
  ID3D12CommandQueue *queue = 0;
  IDXGISwapChain1 *chain = 0;
  IDXGISwapChain4 *newer = 0;
  if (FAILED(CreateDXGIFactory1(&IID_IDXGIFactory1, (void **)&first)) || FAILED(CreateDXGIFactory2(0, &IID_IDXGIFactory4, (void **)&other))) { puts("no factory"); return 1; }
  hook(first, 15, my_create, (void **)&create);
  if (wrong) return 1;
  if (FAILED(D3D12CreateDevice(0, D3D_FEATURE_LEVEL_12_0, &IID_ID3D12Device, (void **)&device))) { puts("no device"); return 1; }
  D3D12_COMMAND_QUEUE_DESC q = {0};
  ID3D12Device_CreateCommandQueue(device, &q, &IID_ID3D12CommandQueue, (void **)&queue);
  WNDCLASSA c = {0};
  c.lpfnWndProc = DefWindowProcA;
  c.lpszClassName = "hooks";
  RegisterClassA(&c);
  HWND w = CreateWindowA("hooks", "hooks", WS_OVERLAPPEDWINDOW, 0, 0, 320, 240, 0, 0, 0, 0);
  DXGI_SWAP_CHAIN_DESC1 d = {0};
  d.Width = 320; d.Height = 240; d.Format = DXGI_FORMAT_R8G8B8A8_UNORM; d.SampleDesc.Count = 1;
  d.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT; d.BufferCount = 2; d.SwapEffect = DXGI_SWAP_EFFECT_FLIP_DISCARD;
  HRESULT r = IDXGIFactory4_CreateSwapChainForHwnd(other, (IUnknown *)queue, w, &d, 0, 0, &chain);
  check(SUCCEEDED(r) && creates == 1, "another factory's swap chain comes through the hook");
  if (FAILED(r)) return 1;
  IDXGISwapChain1_QueryInterface(chain, &IID_IDXGISwapChain4, (void **)&newer);
  hook(chain, 8, my_show, (void **)&show);
  if (wrong) return 1;
  for (int i = 0; i < 5; i++) check(SUCCEEDED(IDXGISwapChain4_Present(newer, 0, 0)), "a frame is shown");
  check(shows == 5, "every frame comes through the hook, by the newer interface too");
  printf("%s: hooks: %d swap chain, %d of 5 frames\n", wrong ? "failed" : "ok", creates, shows);
  return wrong != 0;
}
