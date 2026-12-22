// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// setupapi.dll and cfgmgr32.dll, as far as programs look for devices with them, from Microsoft's documentation: the HID
// devices of hid.hpp and the display adapter. Other classes of devices are empty.
//
// Partial: nothing that installs drivers or reads INF files, and CM_Register_Notification never calls back.
#include <algorithm>
#include "hid.hpp"
#include "sources.hpp"

namespace {

constexpr GUID HID_INTERFACE = mbi::guid_of("4D1E55B2-F16F-11CF-88CB-001111000030"), HID_CLASS = mbi::guid_of("745A17A0-74D3-11D0-B6FE-00A0C90F57DA"), DISPLAY_CLASS = mbi::guid_of("4D36E968-E325-11CE-BFC1-08002BE10318"),
    DISPLAY_INTERFACE = mbi::guid_of("5B45201D-F2F2-4F3B-85BB-30FF1F953599"), PCI_BUS = mbi::guid_of("C8EBDFB0-B510-11D0-80E5-00A0C92542E3"), USB_BUS = mbi::guid_of("9D7DEBBC-C85D-11D1-9EB4-006008C3A19A");
constexpr DWORD BAD_HANDLE = 6, BAD_DATA = 13, BAD_PARAMETER = 87, SMALL = 122, NO_MORE = 259, NO_SUCH = 1168, NO_SUCH_DEVINST = 0xE000020B, INVALID_CLASS = 0xE0000206;
struct DEVINFO { DWORD size; GUID kind; DWORD instance; uint64_t reserved; };
struct INTERFACE { DWORD size; GUID kind; DWORD flags; uint64_t reserved; };
struct PROPKEY { GUID set; DWORD id; };
static_assert(sizeof(DEVINFO) == 32 && sizeof(INTERFACE) == 32 && sizeof(PROPKEY) == 20);

// A device node, by its number, which stays: 1 is the root, and what goes away keeps its number.
struct Node {
    DWORD number;
    std::string id;                     // the instance's, "HID\VID_...\7&..."
    GUID kind, interface, bus;
    std::string path;                   // of its interface
    std::string name, maker, class_name, enumerator, service;
    std::vector<std::string> hardware, compatible;
    bool there = true;
};
std::mutex lock;
std::vector<Node> nodes;
std::string upper(std::string s) { for (auto &c : s) c = static_cast<char>(toupper(c)); return s; }
std::string hex4(WORD v) { char t[8]; snprintf(t, sizeof t, "%04X", v); return t; }

// Brings the nodes up to what is there now, and gives those that are.
std::vector<Node> update() {
    auto devices = hid::devices();
    std::lock_guard g(lock);
    if (nodes.empty()) {
        nodes.push_back({ 1, "HTREE\\ROOT\\0", GUID_NULL, GUID_NULL, GUID_NULL, "", "", "", "", "", "", {}, {}, true });
        // The adapter as the graphics bridges name it: Metal's device, with Apple's PCI vendor.
        std::string name = pads::gpu();
        nodes.push_back({ 2, "PCI\\VEN_106B&DEV_0001&SUBSYS_0001106B&REV_01\\3&11583659&0&00", DISPLAY_CLASS, DISPLAY_INTERFACE, PCI_BUS, "\\\\?\\pci#ven_106b&dev_0001&subsys_0001106b&rev_01#3&11583659&0&00#{5b45201d-f2f2-4f3b-85bb-30ff1f953599}", name, "Apple", "Display", "PCI", "mast",
            { "PCI\\VEN_106B&DEV_0001&SUBSYS_0001106B&REV_01", "PCI\\VEN_106B&DEV_0001" }, { "PCI\\VEN_106B&CC_0300" }, true });
    }
    for (auto &n : nodes) if (n.kind == HID_CLASS) n.there = false;
    for (auto &d : devices) {
        auto at = std::find_if(nodes.begin(), nodes.end(), [&](const Node &n) { return n.path == d->path; });
        if (at != nodes.end()) { at->there = true; continue; }
        // "\\?\hid#a#b#{guid}" is the instance "HID\A\B".
        auto id = upper(d->path.substr(4, d->path.rfind('#') - 4));
        std::replace(id.begin(), id.end(), '#', '\\');
        auto *p = d->info();
        auto numbers = "HID\\VID_" + hex4(d->vendor) + "&PID_" + hex4(d->model);
        auto short_id = id.substr(0, id.rfind('\\'));
        std::vector<std::string> hardware = { short_id };
        if (numbers != short_id) hardware.push_back(numbers);
        hardware.push_back("HID_DEVICE_UP:" + hex4(p->page) + "_U:" + hex4(p->usage));
        hardware.push_back("HID_DEVICE");
        bool game = p->page == 1 && (p->usage == 4 || p->usage == 5);
        nodes.push_back({ static_cast<DWORD>(nodes.size() + 1), id, HID_CLASS, HID_INTERFACE, USB_BUS, d->path, game ? "HID-compliant game controller" : "HID-compliant device", d->maker.empty() ? "(Standard system devices)" : d->maker, "HIDClass", "HID", "", hardware, {}, true });
    }
    std::vector<Node> now;
    for (auto &n : nodes) if (n.there && n.number != 1) now.push_back(n);
    return now;
}
bool node(DWORD number, Node &out) { update(); std::lock_guard g(lock); if (!number || number > nodes.size()) return false; out = nodes[number - 1]; return true; }

// Sets of devices, which is what SetupDi's handles are.
struct Set { std::vector<Node> devices; GUID kind; bool interfaces; };
std::map<uint64_t, Set> sets;
uint64_t next_set = 0x5E70000;
BOOL no(DWORD e) { host->set_last_error(e); return 0; }
constexpr uint64_t NO_HANDLE = ~0ull;

uint64_t class_devices(const GUID *kind, const std::string &enumerator, DWORD flags) {
    constexpr DWORD ALL = 4, INTERFACES = 0x10;
    if (!kind && !(flags & ALL) && enumerator.empty()) { host->set_last_error(BAD_PARAMETER); return NO_HANDLE; }
    Set s = { {}, kind ? *kind : GUID_NULL, (flags & INTERFACES) != 0 };
    auto e = upper(enumerator);
    for (auto &n : update()) {
        if (kind && !(flags & ALL) && *kind != (s.interfaces ? n.interface : n.kind)) continue;
        // With DIGCF_DEVICEINTERFACE the enumerator is an instance's name; else a bus such as "PCI".
        if (!e.empty() && e != n.enumerator && upper(n.id).compare(0, e.size(), e)) continue;
        s.devices.push_back(n);
    }
    std::lock_guard g(lock);
    sets[++next_set] = std::move(s);
    return next_set;
}
uint64_t SetupDiGetClassDevsA(const GUID *k, const char *e, HWND, DWORD f) { return class_devices(k, e ? e : "", f); }
uint64_t SetupDiGetClassDevsW(const GUID *k, const WCHAR *e, HWND, DWORD f) { return class_devices(k, e ? narrow(e) : "", f); }
uint64_t SetupDiGetClassDevsExA(const GUID *k, const char *e, HWND, DWORD f, uint64_t, const char *, void *) { return class_devices(k, e ? e : "", f); }
uint64_t SetupDiGetClassDevsExW(const GUID *k, const WCHAR *e, HWND, DWORD f, uint64_t, const WCHAR *, void *) { return class_devices(k, e ? narrow(e) : "", f); }
uint64_t SetupDiCreateDeviceInfoList(const GUID *k, HWND) { std::lock_guard g(lock); sets[++next_set] = { {}, k ? *k : GUID_NULL, false }; return next_set; }
BOOL SetupDiDestroyDeviceInfoList(uint64_t h) { std::lock_guard g(lock); return sets.erase(h) ? 1 : no(BAD_HANDLE); }
bool set_of(uint64_t h, Set &out) { std::lock_guard g(lock); auto i = sets.find(h); if (i == sets.end()) return false; out = i->second; return true; }
void describe(const Node &n, DEVINFO *out) { out->kind = n.kind; out->instance = n.number; out->reserved = 0; }
BOOL SetupDiEnumDeviceInfo(uint64_t h, DWORD index, DEVINFO *out) {
    Set s;
    if (!set_of(h, s)) return no(BAD_HANDLE);
    if (!out || out->size != sizeof *out) return no(1784);      // ERROR_INVALID_USER_BUFFER
    if (index >= s.devices.size()) return no(NO_MORE);
    describe(s.devices[index], out);
    return 1;
}
BOOL SetupDiEnumDeviceInterfaces(uint64_t h, const DEVINFO *of, const GUID *kind, DWORD index, INTERFACE *out) {
    Set s;
    if (!set_of(h, s)) return no(BAD_HANDLE);
    if (!kind) return no(BAD_PARAMETER);
    if (!out || out->size != sizeof *out) return no(1784);
    for (auto &n : s.devices) {
        if (n.interface != *kind || (of && of->instance != n.number) || !s.interfaces) continue;
        if (index--) continue;
        out->kind = n.interface;
        out->flags = 1;     // SPINT_ACTIVE
        out->reserved = n.number;
        return 1;
    }
    return no(NO_MORE);
}
template <class T> std::basic_string<T> text_as(const std::string &s) { if constexpr (sizeof(T) == 2) return widen(s); else return s; }
template <class T> BOOL detail(uint64_t h, const INTERFACE *i, DWORD *out, DWORD room, DWORD *need, DEVINFO *device) {
    Node n;
    if (!i || i->size != sizeof *i || !node(static_cast<DWORD>(i->reserved), n)) return no(BAD_PARAMETER);
    if (out && (*out != 8 || room < 8)) return no(1784);
    auto path = text_as<T>(n.path);
    auto bytes = static_cast<DWORD>(4 + (path.size() + 1) * sizeof(T));
    if (need) *need = bytes;
    if (device) { if (device->size != sizeof *device) return no(1784); describe(n, device); }
    if (!out || room < bytes) return no(SMALL);
    memcpy(out + 1, path.c_str(), bytes - 4);
    return 1;
}
BOOL SetupDiGetDeviceInterfaceDetailA(uint64_t h, const INTERFACE *i, DWORD *o, DWORD n, DWORD *need, DEVINFO *d) { return detail<char>(h, i, o, n, need, d); }
BOOL SetupDiGetDeviceInterfaceDetailW(uint64_t h, const INTERFACE *i, DWORD *o, DWORD n, DWORD *need, DEVINFO *d) { return detail<WCHAR>(h, i, o, n, need, d); }

// A property's value: text, a list of text, or bytes, with its registry type.
struct Value { std::vector<std::string> text; std::vector<uint8_t> bytes; DWORD type = 0; };      // 1 a text, 7 a list, 4 a number, 3 bytes
template <class T> std::vector<uint8_t> flat(const Value &v) {
    if (v.type != 1 && v.type != 7) return v.bytes;
    std::basic_string<T> all;
    for (auto &t : v.text) { all += text_as<T>(t); all += T(0); }
    if (v.type == 7) all += T(0);
    auto *p = reinterpret_cast<const uint8_t *>(all.data());
    return { p, p + all.size() * sizeof(T) };
}
Value word(DWORD d) { Value v; v.type = 4; v.bytes.resize(4); memcpy(v.bytes.data(), &d, 4); return v; }
std::string guid_text(const GUID &g) { char t[40]; snprintf(t, sizeof t, "{%08x-%04x-%04x-%02x%02x-%02x%02x%02x%02x%02x%02x}", g.a, g.b, g.c, g.d[0], g.d[1], g.d[2], g.d[3], g.d[4], g.d[5], g.d[6], g.d[7]); return t; }
Value bytes(const GUID &g) { Value v; v.type = 3; v.bytes.resize(16); memcpy(v.bytes.data(), &g, 16); return v; }
// By the numbers of SPDRP_.
bool registry(const Node &n, DWORD which, Value &v) {
    auto one = [&](const std::string &s) { if (s.empty()) return false; v = { { s }, {}, 1 }; return true; };
    switch (which) {
    case 0: return one(n.name);
    case 1: if (n.hardware.empty()) return false; v = { n.hardware, {}, 7 }; return true;
    case 2: if (n.compatible.empty()) return false; v = { n.compatible, {}, 7 }; return true;
    case 4: return one(n.service);
    case 7: return one(n.class_name);
    case 8: return one(guid_text(n.kind));
    case 9: return one(guid_text(n.kind) + "\\0000");
    case 0xA: v = word(0); return true;
    case 0xB: return one(n.maker);
    case 0xC: return n.kind == DISPLAY_CLASS && one(n.name);
    case 0xD: return n.kind == DISPLAY_CLASS && one("PCI bus 0, device 0, function 0");
    case 0xE: return one("\\Device\\" + std::to_string(n.number));
    case 0xF: v = word(n.kind == HID_CLASS ? 0x80 : 0); return true;
    case 0x13: v = bytes(n.bus); return true;
    case 0x15: case 0x1C: v = word(0); return true;
    case 0x16: return one(n.enumerator);
    }
    return false;
}
template <class T> BOOL registry_property(const DEVINFO *d, DWORD which, DWORD *type, uint8_t *out, DWORD room, DWORD *need) {
    Node n;
    Value v;
    if (!d || d->size != sizeof *d) return no(BAD_PARAMETER);
    if (!node(d->instance, n)) return no(NO_SUCH_DEVINST);
    if (!registry(n, which, v)) return no(BAD_DATA);
    auto b = flat<T>(v);
    if (type) *type = v.type;
    if (need) *need = static_cast<DWORD>(b.size());
    if (!out || room < b.size()) return no(SMALL);
    memcpy(out, b.data(), b.size());
    return 1;
}
BOOL SetupDiGetDeviceRegistryPropertyA(uint64_t, const DEVINFO *d, DWORD w, DWORD *t, uint8_t *o, DWORD n, DWORD *need) { return registry_property<char>(d, w, t, o, n, need); }
BOOL SetupDiGetDeviceRegistryPropertyW(uint64_t, const DEVINFO *d, DWORD w, DWORD *t, uint8_t *o, DWORD n, DWORD *need) { return registry_property<WCHAR>(d, w, t, o, n, need); }

// By a DEVPROPKEY. The type is a DEVPROPTYPE.
bool property(const Node &n, const PROPKEY &k, Value &v, DWORD &type) {
    static constexpr GUID BASIC = mbi::guid_of("A45C254E-DF1C-4EFD-8020-67D146A850E0"), DRIVER = mbi::guid_of("A8B865DD-2E3D-4094-AD97-E593A70C75D6");
    auto as = [&](bool r) { type = v.type == 1 ? 0x12 : v.type == 7 ? 0x2012 : v.type == 4 ? 7 : 0xD; return r; };
    auto one = [&](const std::string &s) { if (s.empty()) return false; v = { { s }, {}, 1 }; return as(true); };
    if (k.set == mbi::guid_of("78C34FC8-104A-4ACA-9EA4-524D52996E57") && k.id == 256) return one(n.id);
    if (k.set == mbi::guid_of("4340A6C5-93FA-4706-972C-7B648008A5A7") && k.id == 8) return one("HTREE\\ROOT\\0");
    if (k.set == mbi::guid_of("540B947E-8B40-45BC-A8A2-6A0B894CBDA2") && k.id == 4) { auto d = hid::by_path(n.path); return one(d ? d->name : n.name); }
    if (k.set == mbi::guid_of("026E516E-B814-414B-83CD-856D6FEF4822")) { if (k.id == 2) { v = bytes(n.interface); return as(true); } return false; }
    if (k.set == mbi::guid_of("8C7ED206-3F8A-4827-B3AB-AE9E1FAEFC6C") && k.id == 2) { GUID g = n.kind; g.a ^= n.number; v = bytes(g); return as(true); }
    if (k.set == DRIVER) return k.id == 3 ? one("10.0.19041.1") : k.id == 4 ? one(n.name) : k.id == 9 ? one(n.maker) : false;
    if (k.set == BASIC) switch (k.id) {
        case 2: return as(registry(n, 0, v));
        case 3: return as(registry(n, 1, v));
        case 4: return as(registry(n, 2, v));
        case 6: return as(registry(n, 4, v));
        case 9: return as(registry(n, 7, v));
        case 10: v = bytes(n.kind); return as(true);
        case 11: return as(registry(n, 9, v));
        case 13: return as(registry(n, 0xB, v));
        case 14: return as(registry(n, 0xC, v));
        case 15: return as(registry(n, 0xD, v));
        case 16: return as(registry(n, 0xE, v));
        case 21: v = bytes(n.bus); return as(true);
        case 24: return as(registry(n, 0x16, v));
    }
    return false;
}
BOOL property_of(DWORD number, const PROPKEY *k, DWORD *type, uint8_t *out, DWORD room, DWORD *need) {
    Node n;
    Value v;
    DWORD t = 0;
    if (!k || !type) return no(BAD_PARAMETER);
    *type = 0;
    if (!node(number, n)) return no(NO_SUCH_DEVINST);
    if (!property(n, *k, v, t)) { if (need) *need = 0; return no(NO_SUCH); }
    auto b = flat<WCHAR>(v);
    *type = t;
    if (need) *need = static_cast<DWORD>(b.size());
    if (!out || room < b.size()) return no(SMALL);
    memcpy(out, b.data(), b.size());
    return 1;
}
BOOL SetupDiGetDevicePropertyW(uint64_t, const DEVINFO *d, const PROPKEY *k, DWORD *t, uint8_t *o, DWORD n, DWORD *need, DWORD) { return d ? property_of(d->instance, k, t, o, n, need) : no(BAD_PARAMETER); }
BOOL SetupDiGetDeviceInterfacePropertyW(uint64_t, const INTERFACE *i, const PROPKEY *k, DWORD *t, uint8_t *o, DWORD n, DWORD *need, DWORD) { return i ? property_of(static_cast<DWORD>(i->reserved), k, t, o, n, need) : no(BAD_PARAMETER); }
template <class T> BOOL instance_id(const DEVINFO *d, T *out, DWORD room, DWORD *need) {
    Node n;
    if (!d || !node(d->instance, n)) return no(BAD_PARAMETER);
    auto t = text_as<T>(n.id);
    if (need) *need = static_cast<DWORD>(t.size() + 1);
    if (!out || room < t.size() + 1) return no(SMALL);
    memcpy(out, t.c_str(), (t.size() + 1) * sizeof(T));
    return 1;
}
BOOL SetupDiGetDeviceInstanceIdA(uint64_t, const DEVINFO *d, char *o, DWORD n, DWORD *need) { return instance_id(d, o, n, need); }
BOOL SetupDiGetDeviceInstanceIdW(uint64_t, const DEVINFO *d, WCHAR *o, DWORD n, DWORD *need) { return instance_id(d, o, n, need); }
uint64_t SetupDiOpenDevRegKey(uint64_t, const DEVINFO *, DWORD, DWORD, DWORD, DWORD) { host->set_last_error(2); return NO_HANDLE; }
uint64_t SetupDiOpenDeviceInterfaceRegKey(uint64_t, const INTERFACE *, DWORD, DWORD) { host->set_last_error(2); return NO_HANDLE; }
BOOL add_interface(uint64_t h, const std::string &path, INTERFACE *out) {
    for (auto &n : update()) if (!strcasecmp(n.path.c_str(), path.c_str())) {
        std::lock_guard g(lock);
        auto i = sets.find(h);
        if (i == sets.end()) return no(BAD_HANDLE);
        i->second.interfaces = true;
        i->second.devices.push_back(n);
        if (out) { if (out->size != sizeof *out) return no(1784); out->kind = n.interface; out->flags = 1; out->reserved = n.number; }
        return 1;
    }
    return no(2);
}
BOOL SetupDiOpenDeviceInterfaceA(uint64_t h, const char *p, DWORD, INTERFACE *o) { return p ? add_interface(h, p, o) : no(BAD_PARAMETER); }
BOOL SetupDiOpenDeviceInterfaceW(uint64_t h, const WCHAR *p, DWORD, INTERFACE *o) { return p ? add_interface(h, narrow(p), o) : no(BAD_PARAMETER); }
struct Kind { const char *name; GUID guid; };
constexpr Kind KINDS[] = { { "HIDClass", HID_CLASS }, { "Display", DISPLAY_CLASS } };
template <class T> BOOL class_name(const GUID *g, T *out, DWORD room, DWORD *need) {
    for (auto &k : KINDS) if (g && k.guid == *g) { auto t = text_as<T>(k.name); if (need) *need = static_cast<DWORD>(t.size() + 1); if (!out || room < t.size() + 1) return no(SMALL); memcpy(out, t.c_str(), (t.size() + 1) * sizeof(T)); return 1; }
    return no(INVALID_CLASS);
}
BOOL SetupDiClassNameFromGuidA(const GUID *g, char *o, DWORD n, DWORD *need) { return class_name(g, o, n, need); }
BOOL SetupDiClassNameFromGuidW(const GUID *g, WCHAR *o, DWORD n, DWORD *need) { return class_name(g, o, n, need); }
BOOL class_guids(const std::string &name, GUID *out, DWORD room, DWORD *need) {
    if (!need) return no(BAD_PARAMETER);
    *need = 0;
    for (auto &k : KINDS) if (!strcasecmp(k.name, name.c_str())) { *need = 1; if (!out || !room) return no(SMALL); *out = k.guid; }
    return 1;
}
BOOL SetupDiClassGuidsFromNameA(const char *n, GUID *o, DWORD r, DWORD *need) { return class_guids(n ? n : "", o, r, need); }
BOOL SetupDiClassGuidsFromNameW(const WCHAR *n, GUID *o, DWORD r, DWORD *need) { return class_guids(n ? narrow(n) : "", o, r, need); }

// cfgmgr32. Its answers are CONFIGRETs.
constexpr DWORD CR_SUCCESS = 0, CR_INVALID_POINTER = 3, CR_INVALID_DEVNODE = 5, CR_NO_SUCH_DEVNODE = 13, CR_BUFFER_SMALL = 26, CR_NO_SUCH_VALUE = 37, CR_NO_SUCH_DEVICE_INTERFACE = 55;
template <class T> DWORD give_text(const std::basic_string<T> &t, T *out, ULONG room) { if (!out) return CR_INVALID_POINTER; if (room < t.size() + 1) return CR_BUFFER_SMALL; memcpy(out, t.c_str(), (t.size() + 1) * sizeof(T)); return CR_SUCCESS; }
DWORD CM_Get_Device_ID_Size(ULONG *out, DWORD d, ULONG) { Node n; if (!out) return CR_INVALID_POINTER; if (!node(d, n)) return CR_INVALID_DEVNODE; *out = static_cast<ULONG>(n.id.size()); return CR_SUCCESS; }
DWORD CM_Get_Device_IDA(DWORD d, char *o, ULONG r, ULONG) { Node n; return node(d, n) ? give_text(n.id, o, r) : CR_INVALID_DEVNODE; }
DWORD CM_Get_Device_IDW(DWORD d, WCHAR *o, ULONG r, ULONG) { Node n; return node(d, n) ? give_text(widen(n.id), o, r) : CR_INVALID_DEVNODE; }
DWORD CM_Get_Parent(DWORD *out, DWORD d, ULONG) { Node n; if (!out) return CR_INVALID_POINTER; if (!node(d, n)) return CR_INVALID_DEVNODE; if (d == 1) return CR_NO_SUCH_DEVNODE; *out = 1; return CR_SUCCESS; }
DWORD next_there(DWORD *out, DWORD after) { for (auto &n : update()) if (n.number > after) { *out = n.number; return CR_SUCCESS; } return CR_NO_SUCH_DEVNODE; }
DWORD CM_Get_Child(DWORD *out, DWORD d, ULONG) { return !out ? CR_INVALID_POINTER : d == 1 ? next_there(out, 1) : CR_NO_SUCH_DEVNODE; }
DWORD CM_Get_Sibling(DWORD *out, DWORD d, ULONG) { return !out ? CR_INVALID_POINTER : d == 1 ? CR_NO_SUCH_DEVNODE : next_there(out, d); }
DWORD locate(DWORD *out, const std::string &id) {
    if (!out) return CR_INVALID_POINTER;
    if (id.empty()) { *out = 1; return CR_SUCCESS; }
    for (auto &n : update()) if (!strcasecmp(n.id.c_str(), id.c_str())) { *out = n.number; return CR_SUCCESS; }
    if (!strcasecmp(id.c_str(), "HTREE\\ROOT\\0")) { *out = 1; return CR_SUCCESS; }
    return CR_NO_SUCH_DEVNODE;
}
DWORD CM_Locate_DevNodeA(DWORD *o, const char *id, ULONG) { return locate(o, id ? id : ""); }
DWORD CM_Locate_DevNodeW(DWORD *o, const WCHAR *id, ULONG) { return locate(o, id ? narrow(id) : ""); }
DWORD CM_Get_DevNode_Status(ULONG *status, ULONG *problem, DWORD d, ULONG) { Node n; if (!node(d, n)) return CR_INVALID_DEVNODE; if (status) *status = 0x0180200A; if (problem) *problem = 0; return n.there ? CR_SUCCESS : CR_NO_SUCH_DEVNODE; }
DWORD answer_of(BOOL ok) { if (ok) return CR_SUCCESS; uint32_t e = host->get_last_error(); return e == SMALL ? CR_BUFFER_SMALL : e == NO_SUCH || e == BAD_DATA ? CR_NO_SUCH_VALUE : e == NO_SUCH_DEVINST ? CR_INVALID_DEVNODE : CR_INVALID_POINTER; }
DWORD CM_Get_DevNode_PropertyW(DWORD d, const PROPKEY *k, DWORD *type, uint8_t *o, ULONG *size, ULONG) { return size ? answer_of(property_of(d, k, type, o, o ? *size : 0, size)) : CR_INVALID_POINTER; }
template <class T> DWORD node_registry(DWORD d, ULONG which, ULONG *type, uint8_t *o, ULONG *size) { DEVINFO i = { sizeof i, {}, d, 0 }; return size && which ? answer_of(registry_property<T>(&i, which - 1, type, o, o ? *size : 0, size)) : CR_INVALID_POINTER; }
DWORD CM_Get_DevNode_Registry_PropertyA(DWORD d, ULONG w, ULONG *t, uint8_t *o, ULONG *n, ULONG) { return node_registry<char>(d, w, t, o, n); }
DWORD CM_Get_DevNode_Registry_PropertyW(DWORD d, ULONG w, ULONG *t, uint8_t *o, ULONG *n, ULONG) { return node_registry<WCHAR>(d, w, t, o, n); }
template <class T> std::basic_string<T> interfaces(const GUID *kind, const std::string &id) {
    std::basic_string<T> all;
    for (auto &n : update()) if (kind && n.interface == *kind && (id.empty() || !strcasecmp(id.c_str(), n.id.c_str()))) { all += text_as<T>(n.path); all += T(0); }
    all += T(0);        // each path ends with a zero, and the list with one more
    return all;
}
template <class T> DWORD list(const std::basic_string<T> &all, T *out, ULONG room) { if (!out) return CR_INVALID_POINTER; if (room < all.size()) return CR_BUFFER_SMALL; memcpy(out, all.data(), all.size() * sizeof(T)); return CR_SUCCESS; }
DWORD CM_Get_Device_Interface_List_SizeA(ULONG *o, const GUID *k, const char *id, ULONG) { if (!o) return CR_INVALID_POINTER; *o = static_cast<ULONG>(interfaces<char>(k, id ? id : "").size()); return CR_SUCCESS; }
DWORD CM_Get_Device_Interface_List_SizeW(ULONG *o, const GUID *k, const WCHAR *id, ULONG) { if (!o) return CR_INVALID_POINTER; *o = static_cast<ULONG>(interfaces<WCHAR>(k, id ? narrow(id) : "").size()); return CR_SUCCESS; }
DWORD CM_Get_Device_Interface_ListA(const GUID *k, const char *id, char *o, ULONG n, ULONG) { return list(interfaces<char>(k, id ? id : ""), o, n); }
DWORD CM_Get_Device_Interface_ListW(const GUID *k, const WCHAR *id, WCHAR *o, ULONG n, ULONG) { return list(interfaces<WCHAR>(k, id ? narrow(id) : ""), o, n); }
DWORD CM_Get_Device_Interface_PropertyW(const WCHAR *path, const PROPKEY *k, DWORD *type, uint8_t *o, ULONG *size, ULONG) {
    if (!path || !size) return CR_INVALID_POINTER;
    auto p = narrow(path);
    for (auto &n : update()) if (!strcasecmp(n.path.c_str(), p.c_str())) return answer_of(property_of(n.number, k, type, o, o ? *size : 0, size));
    return CR_NO_SUCH_DEVICE_INTERFACE;
}
DWORD CM_Register_Notification(const void *filter, void *, void *callback, uint64_t *out) { if (!filter || !callback || !out) return CR_INVALID_POINTER; static std::atomic<uint64_t> next{0xC0F0000}; *out = ++next; return CR_SUCCESS; }
DWORD CM_Unregister_Notification(uint64_t h) { return h ? CR_SUCCESS : CR_INVALID_POINTER; }

#define E(name) MBI_EXPORT(name, name)
#define CONFIG E(CM_Get_Device_ID_Size), E(CM_Get_Device_IDA), E(CM_Get_Device_IDW), E(CM_Get_Parent), E(CM_Get_Child), E(CM_Get_Sibling), E(CM_Locate_DevNodeA), E(CM_Locate_DevNodeW), E(CM_Get_DevNode_Status), \
    E(CM_Get_DevNode_Registry_PropertyA), E(CM_Get_DevNode_Registry_PropertyW), E(CM_Get_Device_Interface_List_SizeA), E(CM_Get_Device_Interface_List_SizeW), E(CM_Get_Device_Interface_ListA), E(CM_Get_Device_Interface_ListW)
const mbi_export setupapi[] = { E(SetupDiGetClassDevsA), E(SetupDiGetClassDevsW), E(SetupDiGetClassDevsExA), E(SetupDiGetClassDevsExW), E(SetupDiCreateDeviceInfoList), E(SetupDiDestroyDeviceInfoList), E(SetupDiEnumDeviceInfo), E(SetupDiEnumDeviceInterfaces),
    E(SetupDiGetDeviceInterfaceDetailA), E(SetupDiGetDeviceInterfaceDetailW), E(SetupDiGetDeviceRegistryPropertyA), E(SetupDiGetDeviceRegistryPropertyW), E(SetupDiGetDevicePropertyW), E(SetupDiGetDeviceInterfacePropertyW), E(SetupDiGetDeviceInstanceIdA),
    E(SetupDiGetDeviceInstanceIdW), E(SetupDiOpenDevRegKey), E(SetupDiOpenDeviceInterfaceRegKey), E(SetupDiOpenDeviceInterfaceA), E(SetupDiOpenDeviceInterfaceW), E(SetupDiClassNameFromGuidA), E(SetupDiClassNameFromGuidW), E(SetupDiClassGuidsFromNameA),
    E(SetupDiClassGuidsFromNameW), CONFIG };
const mbi_export cfgmgr32[] = { CONFIG, E(CM_Get_DevNode_PropertyW), E(CM_Get_Device_Interface_PropertyW), E(CM_Register_Notification), E(CM_Unregister_Notification) };

} // namespace

std::vector<mbi_module> setup_modules() { return { { "setupapi.dll", setupapi, std::size(setupapi), "10.0.19041.1" }, { "cfgmgr32.dll", cfgmgr32, std::size(cfgmgr32), "10.0.19041.1" } }; }
