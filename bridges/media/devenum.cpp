// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// devenum.dll: which filters there are of a category, as monikers whose property bag says their names. The Mac's cameras
// aren't among them. And the filter mapper, for programs that register filters of their own.
#include "filters.hpp"

namespace {
constexpr GUID FILTERS = mbi::guid_of("083863F1-70DE-11D0-BD40-00A0C911CE86");      // CLSID_LegacyAmFilterCategory
struct Known { const GUID &category, &id; const char16_t *name; };
const Known known[] = {
    { CLSID_AudioRendererCategory, CLSID_DSoundRender, u"Default DirectSound Device" },
    { FILTERS, CLSID_VideoRenderer, u"Video Renderer" }, { FILTERS, CLSID_VideoMixingRenderer9, u"Video Mixing Renderer 9" }, { FILTERS, CLSID_EnhancedVideoRenderer, u"Enhanced Video Renderer" },
    { FILTERS, CLSID_AsyncReader, u"File Source (Async.)" }, { FILTERS, CLSID_SampleGrabber, u"SampleGrabber" }, { FILTERS, CLSID_NullRenderer, u"Null Renderer" },
};
std::u16string text_of(const GUID &g) {
    char t[40];
    snprintf(t, sizeof t, "{%08X-%04X-%04X-%02X%02X-%02X%02X%02X%02X%02X%02X}", g.a, g.b, g.c, g.d[0], g.d[1], g.d[2], g.d[3], g.d[4], g.d[5], g.d[6], g.d[7]);
    return widen(t);
}
class Bag final : public Object<IPropertyBag> {
    const Known &is;
public:
    explicit Bag(const Known &k) : is(k) {}
    HRESULT Read(mbi::wide name, void *variant, IUnknown *) override {
        if (!name || !variant) return E_POINTER;
        std::u16string n = name.at, v;
        if (n == u"FriendlyName") v = is.name; else if (n == u"CLSID") v = text_of(is.id); else return hr(0x80070002);
        uint64_t a[] = { argument(v.c_str()) }, s = call_module("oleaut32.dll", "SysAllocString", "pW", a);
        if (!s) return E_OUTOFMEMORY;
        uint16_t type = 8;                              // VT_BSTR
        memcpy(variant, &type, 2);
        memcpy(static_cast<uint8_t *>(variant) + 8, &s, host->narrow ? 4 : 8);
        return S_OK;
    }
    HRESULT Write(mbi::wide, const void *) override { return E_ACCESSDENIED; }
};
class Moniker final : public Object<IMoniker> {
    const Known &is;
    std::u16string text() const { return u"@device:sw:" + text_of(is.category) + u"\\" + text_of(is.id); }
public:
    explicit Moniker(const Known &k) : is(k) {}
    HRESULT GetClassID(mbi::out<uint32_t, mbi::fixed(4)> id) override { constexpr GUID CLSID_CDeviceMoniker = mbi::guid_of("4315D437-5B8C-11D0-BD3B-00A0C911CE86"); if (!id) return E_POINTER; memcpy(id.to, &CLSID_CDeviceMoniker, 16); return S_OK; }
    HRESULT IsDirty() override { return S_FALSE; }
    HRESULT Load(IStream *) override { return E_NOTIMPL; }
    HRESULT Save(IStream *, BOOL) override { return E_NOTIMPL; }
    HRESULT GetSizeMax(uint64_t *) override { return E_NOTIMPL; }
    HRESULT BindToObject(IUnknown *, IMoniker *, const GUID &iid, mbi::any out) override {
        if (!out) return E_POINTER;
        *out = nullptr;
        for (auto &c : show_classes()) if (c.id == is.id) return c.make(iid, out);
        return E_FAIL;
    }
    HRESULT BindToStorage(IUnknown *, IMoniker *, const GUID &iid, mbi::any out) override { return out ? answer(static_cast<IPropertyBag *>(new Bag(is)), iid, out) : E_POINTER; }
    HRESULT Reduce(IUnknown *, DWORD, IMoniker **, IMoniker **out) override { if (!out) return E_POINTER; AddRef(); *out = this; return 0x00040012; }        // MK_S_REDUCED_TO_SELF
    HRESULT ComposeWith(IMoniker *, BOOL, IMoniker **out) override { if (out) *out = nullptr; return E_NOTIMPL; }
    HRESULT Enum(BOOL, IEnumMoniker **out) override { if (out) *out = nullptr; return S_OK; }
    HRESULT IsEqual(IMoniker *o) override {
        WCHAR *t = nullptr;
        if (!o || failed(o->GetDisplayName(nullptr, nullptr, { &t })) || !t) return S_FALSE;
        bool same = text() == t;
        task_free(t);
        return same ? S_OK : S_FALSE;
    }
    HRESULT Hash(DWORD *h) override { if (!h) return E_POINTER; *h = is.id.a ^ is.category.a; return S_OK; }
    HRESULT IsRunning(IUnknown *, IMoniker *, IMoniker *) override { return S_FALSE; }
    HRESULT GetTimeOfLastChange(IUnknown *, IMoniker *, uint64_t *) override { return hr(0x800401E7); }      // MK_E_UNAVAILABLE
    HRESULT Inverse(IMoniker **out) override { if (out) *out = nullptr; return E_NOTIMPL; }
    HRESULT CommonPrefixWith(IMoniker *, IMoniker **out) override { if (out) *out = nullptr; return E_NOTIMPL; }
    HRESULT RelativePathTo(IMoniker *, IMoniker **out) override { if (out) *out = nullptr; return E_NOTIMPL; }
    HRESULT GetDisplayName(IUnknown *, IMoniker *, Out<WCHAR *> name) override { if (!name) return E_POINTER; *name = task_text(text()); return S_OK; }
    HRESULT ParseDisplayName(IUnknown *, IMoniker *, mbi::wide, ULONG *, IMoniker **out) override { if (out) *out = nullptr; return E_NOTIMPL; }
    HRESULT IsSystemMoniker(DWORD *w) override { if (w) *w = 0; return S_FALSE; }
};
class Devices final : public Object<ICreateDevEnum> {
public:
    HRESULT CreateClassEnumerator(const GUID &category, IEnumMoniker **out, DWORD) override {
        if (!out) return E_POINTER;
        *out = nullptr;
        std::vector<Ref<IMoniker>> all;
        for (auto &k : known) if (k.category == category) all.push_back(Ref<IMoniker>(new Moniker(k)));
        if (all.empty()) return S_FALSE;                // as for a category without any
        *out = new Enumerator<IEnumMoniker, Ref<IMoniker>>(std::move(all));
        return S_OK;
    }
};
class Mapper final : public Object<IFilterMapper2> {
public:
    HRESULT CreateCategory(const GUID &, DWORD, mbi::wide) override { return S_OK; }
    HRESULT UnregisterFilter(const GUID *, mbi::wide, const GUID &) override { return S_OK; }
    // Installers fail if this does. The graph doesn't look for registered filters.
    HRESULT RegisterFilter(const GUID &id, mbi::wide name, IMoniker **, const GUID *, mbi::wide, const void *) override {
        say(MBI_LOG_INFO, "media: the DirectShow filter %s (%08X) is registered, but graphs only have those that programs add", name ? narrow(name).c_str() : "", id.a);
        return S_OK;
    }
    HRESULT EnumMatchingFilters(IEnumMoniker **out, DWORD, BOOL, DWORD, BOOL, DWORD, const void *, const void *, const void *, BOOL, BOOL, DWORD, const void *, const void *, const void *) override {
        if (!out) return E_POINTER;
        *out = new Enumerator<IEnumMoniker, Ref<IMoniker>>({});
        return S_OK;
    }
};
} // namespace

std::vector<Class> device_classes() {
    return { { CLSID_SystemDeviceEnum, [](const GUID &iid, mbi::any out) { return answer(static_cast<ICreateDevEnum *>(new Devices), iid, out); } },
        { CLSID_FilterMapper2, [](const GUID &iid, mbi::any out) { return answer(static_cast<IFilterMapper2 *>(new Mapper), iid, out); } } };
}
