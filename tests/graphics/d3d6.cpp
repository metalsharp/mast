// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// Direct3D 6: IDirect3DDevice3 with a viewport object, textures through IDirect3DTexture2, and DrawPrimitive with an FVF.
#define VERSION 6
#include "d3dold.hpp"

static IDirect3D3 *d3d;
static IDirect3DDevice3 *device;
static IDirect3DViewport3 *viewport;
static IDirect3DTexture2 *wall, *square;

static int devices, depths;
static HRESULT CALLBACK each_device(GUID *id, char *text, char *name, D3DDEVICEDESC *hal, D3DDEVICEDESC *hel, void *context) {
    if (context != &devices || !*text || !*name || !hel) failed("EnumDevices gives something else", 0);
    if (*id == IID_IDirect3DHALDevice && hal->dwFlags & D3DDD_DEVICEZBUFFERBITDEPTH) devices++;
    return D3DENUMRET_OK;
}
static HRESULT CALLBACK each_depth(DDPIXELFORMAT *f, void *context) {
    if (context == &depths && f->dwFlags & DDPF_ZBUFFER && f->dwZBufferBitDepth == 16) depths++;
    return D3DENUMRET_OK;
}

static void frame(int i) {
    D3DRECT all = { { 0 }, { 0 }, { WIDTH }, { HEIGHT } };
    TRY(viewport->Clear2(1, &all, D3DCLEAR_TARGET | D3DCLEAR_ZBUFFER, 0xFF404040, 1, 0));
    TRY(device->BeginScene());
    D3DMATRIX still = same(), turn = turned(i);
    TRY(device->SetTransform(D3DTRANSFORMSTATE_WORLD, &still));
    TRY(device->SetTexture(0, nullptr));
    TRY(device->DrawPrimitive(D3DPT_TRIANGLELIST, D3DFVF_LVERTEX, scene + TRIANGLE, 3, 0));
    // The wall by its parts, each with its own distance to the next.
    D3DDRAWPRIMITIVESTRIDEDDATA parts = zero<D3DDRAWPRIMITIVESTRIDEDDATA>();
    parts.position.lpvData = &scene[WALL].x;
    parts.diffuse.lpvData = &scene[WALL].color;
    parts.textureCoords[0].lpvData = &scene[WALL].tu;
    parts.position.dwStride = parts.diffuse.dwStride = parts.textureCoords[0].dwStride = sizeof(D3DLVERTEX);
    TRY(device->SetTexture(0, wall));
    TRY(device->DrawPrimitiveStrided(D3DPT_TRIANGLESTRIP, D3DFVF_XYZ | D3DFVF_DIFFUSE | D3DFVF_TEX1, &parts, 4, 0));
    TRY(device->SetTransform(D3DTRANSFORMSTATE_WORLD, &turn));
    TRY(device->SetTexture(0, square));
    TRY(device->DrawPrimitive(D3DPT_TRIANGLESTRIP, D3DFVF_LVERTEX, scene + SQUARE, 4, 0));
    TRY(device->EndScene());
}

static IDirect3DTexture2 *loaded(WORD one, WORD other, int levels) {
    Surface *system = texture(DDSCAPS_SYSTEMMEMORY, levels), *video = texture(DDSCAPS_VIDEOMEMORY, levels);
    paint(system, levels, one, other);
    IDirect3DTexture2 *from = nullptr, *to = nullptr;
    TRY(system->QueryInterface(IID_IDirect3DTexture2, (void **)&from));
    TRY(video->QueryInterface(IID_IDirect3DTexture2, (void **)&to));
    TRY(to->Load(from));
    from->Release();
    system->Release();
    video->Release();
    return to;
}

int main(int count, char **arguments) {
    begin(count, arguments);
    TRY(draw->QueryInterface(IID_IDirect3D3, (void **)&d3d));
    TRY(d3d->EnumDevices(each_device, &devices));
    if (devices != 1) failed("there isn't one HAL device", devices);
    TRY(d3d->EnumZBufferFormats(IID_IDirect3DHALDevice, each_depth, &depths));
    if (!depths) failed("there is no z-buffer of 16 bits", 0);
    TRY(d3d->CreateDevice(IID_IDirect3DHALDevice, back, &device, nullptr));
    TRY(device->EnumTextureFormats(each_format, &texture_format));
    TRY(d3d->CreateViewport(&viewport, nullptr));
    TRY(device->AddViewport(viewport));
    D3DVIEWPORT2 view = sized<D3DVIEWPORT2>();
    view.dwWidth = WIDTH; view.dwHeight = HEIGHT;
    view.dvClipX = -1; view.dvClipY = 1; view.dvClipWidth = view.dvClipHeight = 2; view.dvMaxZ = 1;
    TRY(viewport->SetViewport2(&view));
    TRY(device->SetCurrentViewport(viewport));
    wall = loaded(LILAC, DARK, 4);
    square = loaded(YELLOW, WHITE, 1);
    make_scene();
    D3DMATRIX still = same(), lens = seen();
    TRY(device->SetTransform(D3DTRANSFORMSTATE_VIEW, &still));
    TRY(device->SetTransform(D3DTRANSFORMSTATE_PROJECTION, &lens));
    TRY(device->SetRenderState(D3DRENDERSTATE_LIGHTING, FALSE));
    TRY(device->SetRenderState(D3DRENDERSTATE_CULLMODE, D3DCULL_NONE));
    TRY(device->SetRenderState(D3DRENDERSTATE_ZENABLE, D3DZB_TRUE));
    run(frame);
    wall->Release();
    square->Release();
    TRY(device->DeleteViewport(viewport));
    viewport->Release();
    device->Release();
    d3d->Release();
    return end();
}
