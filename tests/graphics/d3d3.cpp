// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// Direct3D 3: the device is another interface of the surface that it draws to, and everything goes through execute buffers.
#define VERSION 3
#include "d3dold.hpp"

static IDirect3D *d3d;
static IDirect3DDevice *device;
static IDirect3DViewport *viewport;
static IDirect3DExecuteBuffer *buffer;
static IDirect3DTexture *wall, *square;
static D3DTEXTUREHANDLE wall_handle, square_handle;
static D3DMATRIXHANDLE still_handle, turn_handle, lens_handle;

static GUID hal;
static int devices;
static HRESULT CALLBACK each_device(GUID *id, char *text, char *name, D3DDEVICEDESC *h, D3DDEVICEDESC *e, void *context) {
    if (context != &devices || !*text || !*name || !e) failed("EnumDevices gives something else", 0);
    if (h->dcmColorModel & D3DCOLOR_RGB && *id == IID_IDirect3DHALDevice) hal = *id, devices++;
    return D3DENUMRET_OK;
}

static char *at;
static void instruction(BYTE what, BYTE size, WORD count) {
    D3DINSTRUCTION i = { what, size, count };
    memcpy(at, &i, sizeof i);
    at += sizeof i;
}
static void state(BYTE what, DWORD which, DWORD value) {
    instruction(what, sizeof(D3DSTATE), 1);
    DWORD s[2] = { which, value };
    memcpy(at, s, sizeof s);
    at += sizeof s;
}
static void vertices(int first, int count) {
    instruction(D3DOP_PROCESSVERTICES, sizeof(D3DPROCESSVERTICES), 1);
    D3DPROCESSVERTICES p = zero<D3DPROCESSVERTICES>();
    p.dwFlags = D3DPROCESSVERTICES_TRANSFORM;
    p.wStart = p.wDest = first;
    p.dwCount = count;
    memcpy(at, &p, sizeof p);
    at += sizeof p;
}
static void triangles(int first, int count) {
    // The triangles are at a multiple of 8, with one instruction that does nothing before theirs if it needs that.
    if ((size_t)at % 8 == 0) instruction(D3DOP_TRIANGLE, sizeof(D3DTRIANGLE), 0);
    instruction(D3DOP_TRIANGLE, sizeof(D3DTRIANGLE), count);
    for (int i = 0; i < count; i++) {
        D3DTRIANGLE t = zero<D3DTRIANGLE>();
        t.v1 = first + i; t.v2 = first + i + 1; t.v3 = first + i + 2;
        t.wFlags = D3DTRIFLAG_EDGEENABLETRIANGLE;
        memcpy(at, &t, sizeof t);
        at += sizeof t;
    }
}

static void frame(int i) {
    D3DRECT all = { { 0 }, { 0 }, { WIDTH }, { HEIGHT } };
    TRY(viewport->Clear(1, &all, D3DCLEAR_TARGET | D3DCLEAR_ZBUFFER));
    D3DMATRIX turn = turned(i);
    TRY(device->SetMatrix(turn_handle, &turn));
    D3DEXECUTEBUFFERDESC d = sized<D3DEXECUTEBUFFERDESC>();
    TRY(buffer->Lock(&d));
    memcpy(d.lpData, scene, sizeof scene);
    char *start = at = (char *)d.lpData + sizeof scene;
    state(D3DOP_STATETRANSFORM, D3DTRANSFORMSTATE_VIEW, still_handle);
    state(D3DOP_STATETRANSFORM, D3DTRANSFORMSTATE_PROJECTION, lens_handle);
    state(D3DOP_STATETRANSFORM, D3DTRANSFORMSTATE_WORLD, still_handle);
    state(D3DOP_STATERENDER, D3DRENDERSTATE_CULLMODE, D3DCULL_NONE);
    state(D3DOP_STATERENDER, D3DRENDERSTATE_SHADEMODE, D3DSHADE_GOURAUD);
    state(D3DOP_STATERENDER, D3DRENDERSTATE_ZENABLE, TRUE);
    state(D3DOP_STATERENDER, D3DRENDERSTATE_ZWRITEENABLE, TRUE);
    state(D3DOP_STATERENDER, D3DRENDERSTATE_ZFUNC, D3DCMP_LESSEQUAL);
    state(D3DOP_STATERENDER, D3DRENDERSTATE_TEXTUREMAPBLEND, D3DTBLEND_MODULATE);
    vertices(TRIANGLE, 7);
    state(D3DOP_STATERENDER, D3DRENDERSTATE_TEXTUREHANDLE, 0);
    triangles(TRIANGLE, 1);
    state(D3DOP_STATERENDER, D3DRENDERSTATE_TEXTUREHANDLE, wall_handle);
    triangles(WALL, 2);
    state(D3DOP_STATETRANSFORM, D3DTRANSFORMSTATE_WORLD, turn_handle);
    vertices(SQUARE, 4);
    state(D3DOP_STATERENDER, D3DRENDERSTATE_TEXTUREHANDLE, square_handle);
    triangles(SQUARE, 2);
    instruction(D3DOP_EXIT, 0, 0);
    DWORD length = at - start;
    TRY(buffer->Unlock());
    D3DEXECUTEDATA e = sized<D3DEXECUTEDATA>();
    e.dwVertexCount = 11;
    e.dwInstructionOffset = sizeof scene;
    e.dwInstructionLength = length;
    TRY(buffer->SetExecuteData(&e));
    TRY(device->BeginScene());
    TRY(device->Execute(buffer, viewport, D3DEXECUTE_UNCLIPPED));
    TRY(device->EndScene());
}

static IDirect3DTexture *loaded(WORD one, WORD other, D3DTEXTUREHANDLE *handle) {
    Surface *system = texture(DDSCAPS_SYSTEMMEMORY, 1), *video = texture(DDSCAPS_VIDEOMEMORY | DDSCAPS_ALLOCONLOAD, 1);
    paint(system, 1, one, other);
    IDirect3DTexture *from = nullptr, *to = nullptr;
    TRY(system->QueryInterface(IID_IDirect3DTexture, (void **)&from));
    TRY(video->QueryInterface(IID_IDirect3DTexture, (void **)&to));
    TRY(to->Load(from));
    TRY(to->GetHandle(device, handle));
    from->Release();
    system->Release();
    video->Release();
    return to;
}
static D3DMATRIXHANDLE matrix(D3DMATRIX m) {
    D3DMATRIXHANDLE h = 0;
    TRY(device->CreateMatrix(&h));
    TRY(device->SetMatrix(h, &m));
    return h;
}

int main(int count, char **arguments) {
    begin(count, arguments);
    TRY(draw->QueryInterface(IID_IDirect3D, (void **)&d3d));
    TRY(d3d->EnumDevices(each_device, &devices));
    if (devices != 1) failed("there isn't one HAL device", devices);
    TRY(back->QueryInterface(hal, (void **)&device));
    TRY(device->EnumTextureFormats(each_format, &texture_format));
    TRY(d3d->CreateViewport(&viewport, nullptr));
    TRY(device->AddViewport(viewport));
    D3DVIEWPORT view = sized<D3DVIEWPORT>();
    view.dwWidth = WIDTH; view.dwHeight = HEIGHT;
    view.dvScaleX = WIDTH / 2; view.dvScaleY = HEIGHT / 2; view.dvMaxX = view.dvMaxY = view.dvMaxZ = 1;
    TRY(viewport->SetViewport(&view));
    wall = loaded(LILAC, DARK, &wall_handle);
    square = loaded(YELLOW, WHITE, &square_handle);
    make_scene();
    still_handle = matrix(same());
    turn_handle = matrix(same());
    lens_handle = matrix(seen());
    D3DEXECUTEBUFFERDESC d = sized<D3DEXECUTEBUFFERDESC>();
    d.dwFlags = D3DDEB_BUFSIZE;
    d.dwBufferSize = sizeof scene + 1024;
    TRY(device->CreateExecuteBuffer(&d, &buffer, nullptr));
    run(frame);
    buffer->Release();
    wall->Release();
    square->Release();
    TRY(device->DeleteViewport(viewport));
    viewport->Release();
    device->Release();
    d3d->Release();
    return end();
}
