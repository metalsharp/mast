// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// ddraw.dll's exports, and the same for an engine that has Direct3D 7 to 3 and leaves DirectDraw to this library: it opens
// it, calls mbi_bridge_entry and process_attach, and then the functions here whose names begin with mast_.
#include "objects.hpp"

namespace {

template <class T> HRESULT make(T **out, bool fresh) { Hold h(big); auto *d = new Draw; d->fresh = fresh; *out = d->face<T>(); (*out)->AddRef(); return DD_OK; }

HRESULT Create(const void *, IDirectDraw **out, IUnknown *outer) {
    if (!out) return DDERR_INVALIDPARAMS;
    *out = nullptr;
    return outer ? CLASS_E_NOAGGREGATION : make(out, false);
}
HRESULT CreateEx(const void *, IDirectDraw7 **out, const GUID &iid, IUnknown *outer) {
    if (!out) return DDERR_INVALIDPARAMS;
    *out = nullptr;
    if (outer) return CLASS_E_NOAGGREGATION;
    return iid == mbi::iid<IDirectDraw7> ? make(out, false) : DDERR_INVALIDPARAMS;
}
HRESULT CreateClipper(DWORD flags, IDirectDrawClipper **out, IUnknown *outer) {
    if (!out || flags) return DDERR_INVALIDPARAMS;
    *out = nullptr;
    if (outer) return CLASS_E_NOAGGREGATION;
    *out = new Clipper;
    return DD_OK;
}
using EachA = BOOL (*)(const void *, mbi::string, mbi::string, void *);
using EachW = BOOL (*)(const void *, mbi::wide, mbi::wide, void *);
using EachExA = BOOL (*)(const void *, mbi::string, mbi::string, void *, HANDLE);
using EachExW = BOOL (*)(const void *, mbi::wide, mbi::wide, void *, HANDLE);
HRESULT EnumerateA(EachA each, void *context) { if (!each) return DDERR_INVALIDPARAMS; each(nullptr, { "Primary Display Driver" }, { "display" }, context); return DD_OK; }
HRESULT EnumerateW(EachW each, void *context) { if (!each) return DDERR_INVALIDPARAMS; each(nullptr, { u"Primary Display Driver" }, { u"display" }, context); return DD_OK; }
HRESULT EnumerateExA(EachExA each, void *context, DWORD flags) { if (!each || flags & ~7u) return DDERR_INVALIDPARAMS; each(nullptr, { "Primary Display Driver" }, { "display" }, context, 0); return DD_OK; }
HRESULT EnumerateExW(EachExW each, void *context, DWORD flags) { if (!each || flags & ~7u) return DDERR_INVALIDPARAMS; each(nullptr, { u"Primary Display Driver" }, { u"display" }, context, 0); return DD_OK; }

HRESULT GetClass(const GUID &clsid, const GUID &iid, mbi::any out) {
    if (!out) return DDERR_INVALIDPARAMS;
    *out = nullptr;
    static constexpr GUID DRAW = mbi::guid_of("D7B70EE0-4340-11CF-B063-0020AFC2CD35"), DRAW7 = mbi::guid_of("3C305196-50DB-11D3-9CFE-00C04FD930C5"), CLIPPER = mbi::guid_of("593817A0-7DB3-11CF-A2DE-00AA00B93356");
    if (clsid == DRAW || clsid == DRAW7)
        return answer(new Factory([](const GUID &i, mbi::any o) { IDirectDraw7 *d; make(&d, true); return answer(d, i, o); }), iid, out);
    if (clsid == CLIPPER) return answer(new Factory([](const GUID &i, mbi::any o) { return answer(new Clipper, i, o); }), iid, out);
    return CLASS_E_CLASSNOTAVAILABLE;
}
HRESULT CanUnload() { return S_FALSE; }

const mbi_export exports[] = {
    MBI_EXPORT(DirectDrawCreate, Create), MBI_EXPORT(DirectDrawCreateEx, CreateEx), MBI_EXPORT(DirectDrawCreateClipper, CreateClipper),
    MBI_EXPORT(DirectDrawEnumerateA, EnumerateA), MBI_EXPORT(DirectDrawEnumerateW, EnumerateW), MBI_EXPORT(DirectDrawEnumerateExA, EnumerateExA),
    MBI_EXPORT(DirectDrawEnumerateExW, EnumerateExW), MBI_EXPORT(DllGetClassObject, GetClass), MBI_EXPORT(DllCanUnloadNow, CanUnload),
};
const mbi_module modules[] = { { "ddraw.dll", exports, std::size(exports), "10.0.19041.1" } };
const mbi_interface interfaces[] = {
    mbi::interface<IUnknown>, mbi::interface<IClassFactory>, mbi::interface<IDirectDraw>, mbi::interface<IDirectDraw2>, mbi::interface<IDirectDraw4>, mbi::interface<IDirectDraw7>,
    mbi::interface<IDirectDrawSurface>, mbi::interface<IDirectDrawSurface2>, mbi::interface<IDirectDrawSurface3>, mbi::interface<IDirectDrawSurface4>, mbi::interface<IDirectDrawSurface7>,
    mbi::interface<IDirectDrawPalette>, mbi::interface<IDirectDrawClipper>, mbi::interface<IDirectDrawGammaControl>,
};
const mbi_structure structures[] = { mbi::structure<DDSURFACEDESC>, mbi::structure<DDSURFACEDESC2>, mbi::structure<DDBLTFX> };

mbi_status attach(const mbi_host *h) {
    if (h->abi_version != MBI_ABI_VERSION || h->size < sizeof(mbi_host)) return MBI_FAILED;
    host = h;
    return MBI_OK;
}
const mbi_bridge bridge = { MBI_ABI_VERSION, sizeof(mbi_bridge), "ddraw", "1.0", "AGPL-3.0-only", modules, std::size(modules), interfaces, std::size(interfaces), attach, nullptr, structures, std::size(structures) };

} // namespace

#define NATIVE extern "C" __attribute__((visibility("default")))
NATIVE const mbi_bridge *mbi_bridge_entry() { return &bridge; }
NATIVE HRESULT mast_DirectDrawCreate(const void *guid, IDirectDraw **out, IUnknown *outer) { return Create(guid, out, outer); }
NATIVE HRESULT mast_DirectDrawCreateEx(const void *guid, void **out, const GUID *iid, IUnknown *outer) { return iid ? CreateEx(guid, reinterpret_cast<IDirectDraw7 **>(out), *iid, outer) : DDERR_INVALIDPARAMS; }
NATIVE HRESULT mast_DirectDrawCreateClipper(DWORD flags, IDirectDrawClipper **out, IUnknown *outer) { return CreateClipper(flags, out, outer); }
NATIVE HRESULT mast_DirectDrawEnumerateA(EachA each, void *context) { return EnumerateA(each, context); }
NATIVE HRESULT mast_DirectDrawEnumerateW(EachW each, void *context) { return EnumerateW(each, context); }
NATIVE HRESULT mast_DirectDrawEnumerateExA(EachExA each, void *context, DWORD flags) { return EnumerateExA(each, context, flags); }
NATIVE HRESULT mast_DirectDrawEnumerateExW(EachExW each, void *context, DWORD flags) { return EnumerateExW(each, context, flags); }
// Whether Direct3D draws in this window with its layer, which is above what GDI draws: then this library uses that too.
NATIVE void mast_DirectDrawLayer(uint64_t window, int on) { Hold h(big); if (on) layered[window] = true; else layered.erase(window); }
