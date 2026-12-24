// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// Direct3D 5: IDirect3DDevice2, whose textures are handles in a render state, and DrawPrimitive with a kind of vertex.
#define VERSION 5
#include "d3dold.hpp"

static IDirect3D2 *d3d;
static IDirect3DDevice2 *device;
static IDirect3DViewport2 *viewport;
static IDirect3DTexture2 *wall, *square;
static D3DTEXTUREHANDLE wall_handle, square_handle;

static void frame(int i) {
    D3DRECT all = { { 0 }, { 0 }, { WIDTH }, { HEIGHT } };
    TRY(viewport->Clear(1, &all, D3DCLEAR_TARGET | D3DCLEAR_ZBUFFER));
    TRY(device->BeginScene());
    D3DMATRIX still = same(), turn = turned(i);
    TRY(device->SetTransform(D3DTRANSFORMSTATE_WORLD, &still));
    TRY(device->SetRenderState(D3DRENDERSTATE_TEXTUREHANDLE, 0));
    TRY(device->DrawPrimitive(D3DPT_TRIANGLELIST, D3DVT_LVERTEX, scene + TRIANGLE, 3, 0));
    TRY(device->SetRenderState(D3DRENDERSTATE_TEXTUREHANDLE, wall_handle));
    TRY(device->DrawPrimitive(D3DPT_TRIANGLESTRIP, D3DVT_LVERTEX, scene + WALL, 4, 0));
    TRY(device->SetTransform(D3DTRANSFORMSTATE_WORLD, &turn));
    TRY(device->SetRenderState(D3DRENDERSTATE_TEXTUREHANDLE, square_handle));
    TRY(device->Begin(D3DPT_TRIANGLESTRIP, D3DVT_LVERTEX, 0));
    for (int v = 0; v < 4; v++) TRY(device->Vertex(&scene[SQUARE + v]));
    TRY(device->End(0));
    TRY(device->EndScene());
}

static IDirect3DTexture2 *loaded(WORD one, WORD other, int levels, D3DTEXTUREHANDLE *handle) {
    Surface *system = texture(DDSCAPS_SYSTEMMEMORY, levels), *video = texture(DDSCAPS_VIDEOMEMORY | DDSCAPS_ALLOCONLOAD, levels);
    paint(system, levels, one, other);
    IDirect3DTexture2 *from = nullptr, *to = nullptr;
    TRY(system->QueryInterface(IID_IDirect3DTexture2, (void **)&from));
    TRY(video->QueryInterface(IID_IDirect3DTexture2, (void **)&to));
    TRY(to->Load(from));
    TRY(to->GetHandle(device, handle));
    from->Release();
    system->Release();
    video->Release();
    return to;
}

int main(int count, char **arguments) {
    begin(count, arguments);
    TRY(draw->QueryInterface(IID_IDirect3D2, (void **)&d3d));
    D3DFINDDEVICESEARCH search = sized<D3DFINDDEVICESEARCH>();
    search.dwFlags = D3DFDS_GUID;
    search.guid = IID_IDirect3DHALDevice;
    D3DFINDDEVICERESULT found = sized<D3DFINDDEVICERESULT>();
    TRY(d3d->FindDevice(&search, &found));
    if (found.guid != IID_IDirect3DHALDevice) failed("FindDevice found another", found.guid.Data1);
    TRY(d3d->CreateDevice(found.guid, back, &device));
    TRY(device->EnumTextureFormats(each_format, &texture_format));
    TRY(d3d->CreateViewport(&viewport, nullptr));
    TRY(device->AddViewport(viewport));
    D3DVIEWPORT2 view = sized<D3DVIEWPORT2>();
    view.dwWidth = WIDTH; view.dwHeight = HEIGHT;
    view.dvClipX = -1; view.dvClipY = 1; view.dvClipWidth = view.dvClipHeight = 2; view.dvMaxZ = 1;
    TRY(viewport->SetViewport2(&view));
    TRY(device->SetCurrentViewport(viewport));
    IDirect3DMaterial2 *behind = nullptr;
    TRY(d3d->CreateMaterial(&behind, nullptr));
    D3DMATERIAL grey = sized<D3DMATERIAL>();
    grey.diffuse.r = grey.diffuse.g = grey.diffuse.b = 0.25f;
    TRY(behind->SetMaterial(&grey));
    D3DMATERIALHANDLE behind_handle = 0;
    TRY(behind->GetHandle(device, &behind_handle));
    TRY(viewport->SetBackground(behind_handle));
    wall = loaded(LILAC, DARK, 4, &wall_handle);
    square = loaded(YELLOW, WHITE, 1, &square_handle);
    make_scene();
    D3DMATRIX still = same(), lens = seen();
    TRY(device->SetTransform(D3DTRANSFORMSTATE_VIEW, &still));
    TRY(device->SetTransform(D3DTRANSFORMSTATE_PROJECTION, &lens));
    TRY(device->SetRenderState(D3DRENDERSTATE_CULLMODE, D3DCULL_NONE));
    TRY(device->SetRenderState(D3DRENDERSTATE_ZENABLE, TRUE));
    TRY(device->SetRenderState(D3DRENDERSTATE_TEXTUREMAPBLEND, D3DTBLEND_MODULATE));
    run(frame);
    wall->Release();
    square->Release();
    TRY(device->DeleteViewport(viewport));
    viewport->Release();
    behind->Release();
    device->Release();
    d3d->Release();
    return end();
}
