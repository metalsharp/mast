// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// The services bridge's table, see include/mbi.h. Its DLLs have classes, and nothing else that programs call.
#include "bits.hpp"
#include "tasks.hpp"
#include "wmi.hpp"
#include "speech.hpp"

std::vector<mbi_structure> automation_structures();

static mbi_status attach(const mbi_host *h) {
    if (h->abi_version != MBI_ABI_VERSION || h->size < sizeof(mbi_host)) return MBI_FAILED;
    host = h;
    return MBI_OK;
}
static void detach() { leaving = true; }

template <class T> static std::vector<T> joined(std::initializer_list<std::vector<T>> parts) {
    std::vector<T> all;
    for (auto &p : parts) all.insert(all.end(), p.begin(), p.end());
    return all;
}

using Classes = HRESULT (*)(const GUID &clsid, const GUID &iid, mbi::any out);
template <Classes classes> static HRESULT get_class_object(const GUID &clsid, const GUID &iid, mbi::any out) {
    if (!out) return E_POINTER;
    *out = nullptr;
    return classes(clsid, iid, out);
}
// The threads of these DLLs stay, and what the registry has of their classes is there from the start.
static HRESULT can_unload() { return S_FALSE; }
static HRESULT registered() { return S_OK; }
static HRESULT register_voices() { speech::put_voices(); return S_OK; }     // which the runtime calls as a program opens their keys
template <Classes classes> static const std::vector<mbi_export> &exports() {
    static const std::vector<mbi_export> all = { MBI_EXPORT(DllGetClassObject, get_class_object<classes>), MBI_EXPORT(DllCanUnloadNow, can_unload), MBI_EXPORT(DllRegisterServer, registered), MBI_EXPORT(DllUnregisterServer, registered) };
    if (classes == schedule_class) { static const std::vector<mbi_export> own = { all[0], all[1], all[2], all[3], MBI_EXPORT(MastSchtasks, schtasks) }; return own; }       // for schtasks.exe
    if (classes == sapi_class) { static const std::vector<mbi_export> own = { all[0], all[1], MBI_EXPORT(DllRegisterServer, register_voices), all[3] }; return own; }
    return all;
}
template <Classes classes> static mbi_module module(const char *name, const char *version) { return { name, exports<classes>().data(), exports<classes>().size(), version }; }

extern "C" __attribute__((visibility("default"))) const mbi_bridge *mbi_bridge_entry() {
    static const std::vector<mbi_module> modules = {
        module<bits_class>("qmgrprxy.dll", "7.8.19041.1"),
        module<schedule_class>("taskschd.dll", "10.0.19041.1"),
        module<mstask_class>("mstask.dll", "10.0.19041.1"),
        module<wbemprox_class>("wbemprox.dll", "10.0.19041.1"),
        module<wbemdisp_class>("wbemdisp.dll", "10.0.19041.1"),
        module<sapi_class>("sapi.dll", "5.3.19041.1"),
    };
    static const std::vector<mbi_interface> interfaces = joined<mbi_interface>({ { mbi::interface<IDispatch>, mbi::interface<IEnumVARIANT>, mbi::interface<IClassFactory>, mbi::interface<IUnknown> }, bits_interfaces(), tasks_interfaces(), wmi_interfaces(), wbemdisp_interfaces(), speech_interfaces() });
    static const std::vector<mbi_structure> structures = joined<mbi_structure>({ automation_structures(), bits_structures(), speech_structures() });
    static const mbi_bridge bridge = { MBI_ABI_VERSION, sizeof(mbi_bridge), "services", "1.0", "AGPL-3.0-only", modules.data(), modules.size(), interfaces.data(), interfaces.size(), attach, detach, structures.data(), structures.size() };
    return &bridge;
}
