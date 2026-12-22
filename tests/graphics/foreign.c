// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// Direct3D 11 in a window of another process: the first process has the window and paints it white, the second draws in
// it. `child`: a child window of the second's own, which the first puts into its window; `direct`: a swap chain for the
// first's window itself. The frames are orange, with a blue square that moves; tests/graphics/foreign.sh looks at them.
#define _WIN32_WINNT 0x0A00
#define COBJMACROS
#include <initguid.h>
#include <windows.h>
#include <d3d11_1.h>
#include <dxgi1_2.h>

void *memset(void *to, int c, size_t n) { char *p = to; while (n--) *p++ = (char)c; return to; }
void *memcpy(void *to, const void *from, size_t n) { char *p = to; const char *q = from; while (n--) *p++ = *q++; return to; }
static void say(const char *format, ...) {
    char text[600];
    DWORD did;
    va_list list;
    va_start(list, format);
    int n = wvsprintfA(text, format, list);
    va_end(list);
    WriteFile(GetStdHandle(STD_OUTPUT_HANDLE), text, n, &did, NULL);
}
static HWND child;
static LRESULT CALLBACK first(HWND h, UINT m, WPARAM w, LPARAM l) {
    if (m == WM_APP) {
        child = (HWND)w;
        SetParent(child, h);
        SetWindowPos(child, NULL, 40, 30, 300, 200, SWP_NOZORDER | SWP_SHOWWINDOW);
        return 1;
    }
    if (m == WM_APP + 1) { SetWindowPos(child, NULL, 100, 60, 240, 160, SWP_NOZORDER); return 1; }
    if (m == WM_DESTROY) PostQuitMessage(0);
    return DefWindowProcW(h, m, w, l);
}
static LRESULT CALLBACK second(HWND h, UINT m, WPARAM w, LPARAM l) {
    if (m == WM_LBUTTONDOWN) { SetFocus(h); say("button at %d %d\r\n", (short)LOWORD(l), (short)HIWORD(l)); return 0; }
    if (m == WM_CHAR) { say("character %c\r\n", (int)w); return 0; }
    return DefWindowProcW(h, m, w, l);
}
static HWND make(const WCHAR *class, WNDPROC proc, DWORD style, HWND parent, int w, int h) {
    WNDCLASSW c = { 0 };
    c.lpfnWndProc = proc;
    c.hInstance = GetModuleHandleW(NULL);
    c.lpszClassName = class;
    c.hbrBackground = proc == first ? GetStockObject(WHITE_BRUSH) : NULL;
    RegisterClassW(&c);
    return CreateWindowExW(0, class, L"Direct3D in another's window", style, 100, 100, w, h, parent, NULL, c.hInstance, NULL);
}
static void draw(HWND h) {
    DXGI_SWAP_CHAIN_DESC d = { 0 };
    d.BufferDesc.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
    d.SampleDesc.Count = 1;
    d.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
    d.BufferCount = 2;
    d.OutputWindow = h;
    d.Windowed = TRUE;
    d.SwapEffect = DXGI_SWAP_EFFECT_FLIP_DISCARD;
    IDXGISwapChain *chain = NULL;
    ID3D11Device *device = NULL;
    ID3D11DeviceContext *context = NULL;
    ID3D11DeviceContext1 *more = NULL;
    HRESULT r = D3D11CreateDeviceAndSwapChain(NULL, D3D_DRIVER_TYPE_HARDWARE, NULL, 0, NULL, 0, D3D11_SDK_VERSION, &d, &chain, &device, NULL, &context);
    say("swap chain %x\r\n", (int)r);
    if (FAILED(r)) ExitProcess(1);
    ID3D11DeviceContext_QueryInterface(context, &IID_ID3D11DeviceContext1, (void **)&more);
    DWORD begun = GetTickCount();
    int frames = 0, bad = 0, w = 0, height = 0;
    while (GetTickCount() - begun < 9000 && IsWindow(h)) {
        MSG m;
        while (PeekMessageW(&m, NULL, 0, 0, PM_REMOVE)) { TranslateMessage(&m); DispatchMessageW(&m); }
        RECT now;
        GetClientRect(h, &now);
        if (now.right != w || now.bottom != height) {
            if (w) bad += FAILED(IDXGISwapChain_ResizeBuffers(chain, 0, now.right, now.bottom, 0, 0));
            w = now.right;
            height = now.bottom;
        }
        ID3D11Texture2D *back = NULL;
        ID3D11RenderTargetView *view = NULL;
        IDXGISwapChain_GetBuffer(chain, 0, &IID_ID3D11Texture2D, (void **)&back);
        ID3D11Device_CreateRenderTargetView(device, (ID3D11Resource *)back, NULL, &view);
        const float orange[4] = { 1, 0.5f, 0, 1 }, blue[4] = { 0, 0, 1, 1 };
        ID3D11DeviceContext_ClearRenderTargetView(context, view, orange);
        D3D11_RECT box = { 20 + frames % 40, 20, 80 + frames % 40, 80 };
        if (more) ID3D11DeviceContext1_ClearView(more, (ID3D11View *)view, blue, &box, 1);
        ID3D11RenderTargetView_Release(view);
        ID3D11Texture2D_Release(back);
        bad += FAILED(IDXGISwapChain_Present(chain, 1, 0));
        if (++frames == 200 && GetAncestor(h, GA_ROOT) != h) SendMessageW(GetAncestor(h, GA_ROOT), WM_APP + 1, 0, 0);
    }
    say("frames %d, bad %d, size %d %d\r\n", frames, bad, w, height);
}
void start(void) {
    const WCHAR *line = GetCommandLineW();
    BOOL direct = FALSE;
    UINT number = 0;
    while (*line) line++;
    while (line[-1] >= '0' && line[-1] <= '9') line--;
    if (line[-1] == '=') while (*line) number = 10 * number + (*line++ - '0');
    for (line = GetCommandLineW(); *line; line++) if (line[0] == ' ' && line[1] == 'd') direct = TRUE;
    if (number) {
        HWND owner = (HWND)(ULONG_PTR)number, h = owner;
        if (!direct) { h = make(L"Intermediate", second, WS_POPUP, NULL, 300, 200); say("put in %d\r\n", (int)SendMessageW(owner, WM_APP, (WPARAM)h, 0)); }
        draw(h);
        ExitProcess(0);
    }
    HWND h = make(L"Owner", first, WS_OVERLAPPEDWINDOW | WS_VISIBLE, NULL, 500, 400);
    WCHAR program[400], command[600];
    GetModuleFileNameW(NULL, program, 400);
    wsprintfW(command, L"\"%s\" %s =%u", program, direct ? L"direct" : L"child", (UINT)(ULONG_PTR)h);
    STARTUPINFOW si = { sizeof si };
    PROCESS_INFORMATION pi;
    if (!CreateProcessW(program, command, NULL, NULL, TRUE, 0, NULL, NULL, &si, &pi)) ExitProcess(2);
    MSG m;
    while (MsgWaitForMultipleObjects(1, &pi.hProcess, FALSE, INFINITE, QS_ALLINPUT) == WAIT_OBJECT_0 + 1)
        while (PeekMessageW(&m, NULL, 0, 0, PM_REMOVE)) { TranslateMessage(&m); DispatchMessageW(&m); }
    say("window left %d\r\n", child ? IsWindow(child) : 0);
    ExitProcess(0);
}
