// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// Direct3D 7: a device from IDirect3D7, managed textures with mipmaps, a vertex buffer, and DrawPrimitive with an FVF.
#define VERSION 7
#include "d3dold.hpp"

static IDirect3D7 *d3d;
static IDirect3DDevice7 *device;
static IDirect3DVertexBuffer7 *buffer;
static Surface *wall, *square;

static int devices, depths;
static HRESULT CALLBACK each_device(char *text, char *name, D3DDEVICEDESC7 *d, void *context) {
    if (context != &devices || !*text || !*name) failed("EnumDevices gives something else", 0);
    if (d->deviceGUID == IID_IDirect3DHALDevice && d->dwDeviceZBufferBitDepth & DDBD_16) devices++;
    return D3DENUMRET_OK;
}
static HRESULT CALLBACK each_depth(DDPIXELFORMAT *f, void *context) {
    if (context == &depths && f->dwFlags & DDPF_ZBUFFER && f->dwZBufferBitDepth == 16) depths++;
    return D3DENUMRET_OK;
}

static void frame(int i) {
    TRY(device->Clear(0, nullptr, D3DCLEAR_TARGET | D3DCLEAR_ZBUFFER, 0xFF404040, 1, 0));
    TRY(device->BeginScene());
    D3DMATRIX still = same(), turn = turned(i);
    TRY(device->SetTransform(D3DTRANSFORMSTATE_WORLD, &still));
    TRY(device->SetTexture(0, nullptr));
    TRY(device->DrawPrimitiveVB(D3DPT_TRIANGLELIST, buffer, TRIANGLE, 3, 0));
    TRY(device->SetTexture(0, wall));
    TRY(device->DrawPrimitiveVB(D3DPT_TRIANGLESTRIP, buffer, WALL, 4, 0));
    TRY(device->SetTransform(D3DTRANSFORMSTATE_WORLD, &turn));
    TRY(device->SetTexture(0, square));
    TRY(device->DrawPrimitive(D3DPT_TRIANGLESTRIP, D3DFVF_LVERTEX, scene + SQUARE, 4, 0));
    TRY(device->EndScene());
}

int main(int count, char **arguments) {
    begin(count, arguments);
    TRY(draw->QueryInterface(IID_IDirect3D7, (void **)&d3d));
    TRY(d3d->EnumDevices(each_device, &devices));
    if (devices != 1) failed("there isn't one HAL device", devices);
    TRY(d3d->EnumZBufferFormats(IID_IDirect3DHALDevice, each_depth, &depths));
    if (!depths) failed("there is no z-buffer of 16 bits", 0);
    TRY(d3d->CreateDevice(IID_IDirect3DHALDevice, back, &device));
    TRY(device->EnumTextureFormats(each_format, &texture_format));
    D3DVIEWPORT7 view = { 0, 0, WIDTH, HEIGHT, 0, 1 };
    TRY(device->SetViewport(&view));

    const int levels = 5;
    Surface *system = texture(DDSCAPS_SYSTEMMEMORY, levels);
    paint(system, levels, LILAC, DARK);
    wall = texture(DDSCAPS_VIDEOMEMORY, levels);
    TRY(device->Load(wall, nullptr, system, nullptr, 0));
    system->Release();
    Desc d = sized<Desc>();
    d.dwFlags = DDSD_CAPS | DDSD_WIDTH | DDSD_HEIGHT | DDSD_PIXELFORMAT;
    d.dwWidth = d.dwHeight = SIDE;
    d.ddpfPixelFormat = texture_format;
    d.ddsCaps.dwCaps = DDSCAPS_TEXTURE;
    d.ddsCaps.dwCaps2 = DDSCAPS2_TEXTUREMANAGE;
    square = surface(d, "a managed texture");
    paint(square, 1, YELLOW, WHITE);

    make_scene();
    D3DVERTEXBUFFERDESC v = sized<D3DVERTEXBUFFERDESC>();
    v.dwCaps = D3DVBCAPS_WRITEONLY;
    v.dwFVF = D3DFVF_LVERTEX;
    v.dwNumVertices = 11;
    TRY(d3d->CreateVertexBuffer(&v, &buffer, 0));
    void *at = nullptr;
    DWORD size = 0;
    TRY(buffer->Lock(DDLOCK_WAIT | DDLOCK_WRITEONLY, &at, &size));
    if (size < sizeof scene) failed("the vertex buffer is smaller", size);
    memcpy(at, scene, sizeof scene);
    TRY(buffer->Unlock());

    D3DMATRIX still = same(), lens = seen();
    TRY(device->SetTransform(D3DTRANSFORMSTATE_VIEW, &still));
    TRY(device->SetTransform(D3DTRANSFORMSTATE_PROJECTION, &lens));
    TRY(device->SetRenderState(D3DRENDERSTATE_LIGHTING, FALSE));
    TRY(device->SetRenderState(D3DRENDERSTATE_CULLMODE, D3DCULL_NONE));
    TRY(device->SetRenderState(D3DRENDERSTATE_ZENABLE, D3DZB_TRUE));
    TRY(device->SetTextureStageState(0, D3DTSS_MIPFILTER, D3DTFP_LINEAR));
    run(frame);
    buffer->Release();
    wall->Release();
    square->Release();
    device->Release();
    d3d->Release();
    return end();
}
