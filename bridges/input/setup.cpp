// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// setupapi.dll and cfgmgr32.dll, as far as programs look for devices with them, from Microsoft's documentation: the HID
// devices of hid.hpp, the display adapter and the monitors. Other classes of devices are empty.
//
// Partial: nothing installs a driver (SetupCopyOEMInf only copies its INF file), no device can be made or disabled, and
// CM_Register_Notification never calls back.
#include <algorithm>
#include <fstream>
#include <iterator>
#include "hid.hpp"
#include "sources.hpp"

struct DEVINFO { DWORD size; GUID kind; DWORD instance; uint64_t reserved; };
struct INTERFACE { DWORD size; GUID kind; DWORD flags; uint64_t reserved; };
struct PROPKEY { GUID set; DWORD id; };
static_assert(sizeof(DEVINFO) == 32 && sizeof(INTERFACE) == 32 && sizeof(PROPKEY) == 20);
MBI_STRUCTURE(DEVINFO, "size:self kind:bytes*16 instance:u32 reserved:size")
MBI_STRUCTURE(INTERFACE, "size:self kind:bytes*16 flags:u32 reserved:size")

namespace {

constexpr GUID HID_INTERFACE = mbi::guid_of("4D1E55B2-F16F-11CF-88CB-001111000030"), HID_CLASS = mbi::guid_of("745A17A0-74D3-11D0-B6FE-00A0C90F57DA"), DISPLAY_CLASS = mbi::guid_of("4D36E968-E325-11CE-BFC1-08002BE10318"),
    MONITOR_CLASS = mbi::guid_of("4D36E96E-E325-11CE-BFC1-08002BE10318"), MONITOR_INTERFACE = mbi::guid_of("E6F07B5F-EE97-4A90-B076-33F57BF4EAA7"),
    DISPLAY_INTERFACE = mbi::guid_of("5B45201D-F2F2-4F3B-85BB-30FF1F953599"), PCI_BUS = mbi::guid_of("C8EBDFB0-B510-11D0-80E5-00A0C92542E3"), USB_BUS = mbi::guid_of("9D7DEBBC-C85D-11D1-9EB4-006008C3A19A");
constexpr DWORD BAD_HANDLE = 6, BAD_DATA = 13, BAD_PARAMETER = 87, SMALL = 122, NO_MORE = 259, NO_SUCH = 1168, NO_SUCH_DEVINST = 0xE000020B, NO_SUCH_INTERFACE = 0xE0000225, INVALID_CLASS = 0xE0000206;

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

// The paths of the monitors' interfaces, by EnumDisplayDevices, which also puts what they are into the registry.
std::vector<std::string> monitors() {
    struct Display { DWORD size; WCHAR name[32], text[128]; DWORD flags; WCHAR id[128], key[128]; };
    static_assert(sizeof(Display) == 840);
    std::vector<std::string> all;
    mbi_addr f = program_function("user32.dll", "EnumDisplayDevicesW");
    if (!f) return all;
    for (DWORD i = 0; i < 9; i++) {
        Display of = { 840, {}, {}, 0, {}, {} }, its = of;
        uint64_t display[] = { 0, i, reinterpret_cast<uint64_t>(&of), 0 }, monitor[] = { reinterpret_cast<uint64_t>(of.name), 0, reinterpret_cast<uint64_t>(&its), 1 };
        if (!host->call_program(f, "iWI{io:u32*=210}I", display) || !host->call_program(f, "iWI{io:u32*=210}I", monitor)) break;
        all.push_back(narrow(its.id));
    }
    return all;
}

// Brings the nodes up to what is there now, and gives those that are.
std::vector<Node> update() {
    auto devices = hid::devices();
    auto screens = monitors();
    std::lock_guard g(lock);
    if (nodes.empty()) {
        nodes.push_back({ 1, "HTREE\\ROOT\\0", GUID_NULL, GUID_NULL, GUID_NULL, "", "", "", "", "", "", {}, {}, true });
        // The adapter as the graphics bridges name it, and as resources/registry.txt and user32's EnumDisplayDevices have it.
        nodes.push_back({ 2, "PCI\\VEN_10DE&DEV_2704&SUBSYS_16EB10DE&REV_A1\\4&1a2b3c4&0&0008", DISPLAY_CLASS, DISPLAY_INTERFACE, PCI_BUS, "\\\\?\\pci#ven_10de&dev_2704&subsys_16eb10de&rev_a1#4&1a2b3c4&0&0008#{5b45201d-f2f2-4f3b-85bb-30ff1f953599}", "NVIDIA GeForce RTX 4080", "NVIDIA", "Display", "PCI", "nvlddmkm",
            { "PCI\\VEN_10DE&DEV_2704&SUBSYS_16EB10DE&REV_A1", "PCI\\VEN_10DE&DEV_2704&SUBSYS_16EB10DE" }, { "PCI\\VEN_10DE&DEV_2704", "PCI\\VEN_10DE&CC_030000", "PCI\\VEN_10DE&CC_0300", "PCI\\VEN_10DE" }, true });
    }
    for (auto &n : nodes) if (n.kind == HID_CLASS || n.kind == MONITOR_CLASS) n.there = false;
    for (auto &path : screens) {
        auto at = std::find_if(nodes.begin(), nodes.end(), [&](const Node &n) { return n.path == path; });
        if (at != nodes.end()) { at->there = true; continue; }
        auto id = path.substr(4, path.rfind('#') - 4);
        std::replace(id.begin(), id.end(), '#', '\\');
        nodes.push_back({ static_cast<DWORD>(nodes.size() + 1), id, MONITOR_CLASS, MONITOR_INTERFACE, GUID_NULL, path, "Generic PnP Monitor", "(Standard monitor types)", "Monitor", "DISPLAY", "monitor", { "MONITOR\\MST0001" }, { "*PNP09FF" }, true });
    }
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
struct Set { std::vector<Node> devices; GUID kind; bool interfaces; DWORD selected = 0; std::map<DWORD, std::vector<uint8_t>> parameters = {}; };
std::map<uint64_t, Set> sets;
uint64_t next_set = 0x5E70000;
BOOL no(DWORD e) { host->set_last_error(e); return 0; }
constexpr uint64_t NO_HANDLE = ~0ull;

HANDLE class_devices(const GUID *kind, const std::string &enumerator, DWORD flags) {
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
HANDLE SetupDiGetClassDevsA(const GUID *k, const char *e, HWND, DWORD f) { return class_devices(k, e ? e : "", f); }
HANDLE SetupDiGetClassDevsW(const GUID *k, const WCHAR *e, HWND, DWORD f) { return class_devices(k, e ? narrow(e) : "", f); }
HANDLE SetupDiGetClassDevsExA(const GUID *k, const char *e, HWND, DWORD f, HANDLE, const char *, void *) { return class_devices(k, e ? e : "", f); }
HANDLE SetupDiGetClassDevsExW(const GUID *k, const WCHAR *e, HWND, DWORD f, HANDLE, const WCHAR *, void *) { return class_devices(k, e ? narrow(e) : "", f); }
HANDLE SetupDiCreateDeviceInfoList(const GUID *k, HWND) { std::lock_guard g(lock); sets[++next_set] = { {}, k ? *k : GUID_NULL, false }; return next_set; }
BOOL SetupDiDestroyDeviceInfoList(HANDLE h) { std::lock_guard g(lock); return sets.erase(h) ? 1 : no(BAD_HANDLE); }
BOOL SetupDiDeleteDeviceInfo(HANDLE h, const DEVINFO *of) {
    std::lock_guard g(lock);
    auto i = sets.find(h);
    if (i == sets.end()) return no(BAD_HANDLE);
    if (!of || of->size != sizeof *of) return no(1784);
    auto &d = i->second.devices;
    auto at = std::find_if(d.begin(), d.end(), [&](const Node &n) { return n.number == of->instance; });
    if (at == d.end()) return no(BAD_PARAMETER);
    d.erase(at);
    return 1;
}
// No device has a driver's folder: ERROR_FILE_NOT_FOUND.
BOOL SetupGetInfDriverStoreLocationW(const WCHAR *, const void *, const WCHAR *, WCHAR *, DWORD, DWORD *) { return no(2); }
BOOL SetupGetInfDriverStoreLocationA(const char *, const void *, const char *, char *, DWORD, DWORD *) { return no(2); }
bool set_of(HANDLE h, Set &out) { std::lock_guard g(lock); auto i = sets.find(h); if (i == sets.end()) return false; out = i->second; return true; }
void describe(const Node &n, mbi::io<DEVINFO> out) { out->kind = n.kind; out->instance = n.number; out->reserved = 0; }
BOOL SetupDiEnumDeviceInfo(HANDLE h, DWORD index, mbi::io<DEVINFO> out) {
    Set s;
    if (!set_of(h, s)) return no(BAD_HANDLE);
    if (!out || out->size != sizeof *out) return no(1784);      // ERROR_INVALID_USER_BUFFER
    if (index >= s.devices.size()) return no(NO_MORE);
    describe(s.devices[index], out);
    return 1;
}
BOOL SetupDiEnumDeviceInterfaces(HANDLE h, const DEVINFO *of, const GUID *kind, DWORD index, mbi::io<INTERFACE> out) {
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
template <class T> BOOL detail(HANDLE h, const INTERFACE *i, DWORD *out, DWORD room, DWORD *need, mbi::io<DEVINFO> device) {
    Node n;
    if (!i || i->size != sizeof *i || !node(static_cast<DWORD>(i->reserved), n)) return no(BAD_PARAMETER);
    // Its size is that of a DWORD and one character, which 32-bit programs have without padding.
    const DWORD fixed = host->narrow ? 4 + sizeof(T) : 8;
    if (out && (*out != fixed || room < fixed)) return no(1784);
    auto path = text_as<T>(n.path);
    auto bytes = static_cast<DWORD>(4 + (path.size() + 1) * sizeof(T));
    if (need) *need = bytes;
    if (device) { if (device->size != sizeof *device) return no(1784); describe(n, device); }
    if (!out || room < bytes) return no(SMALL);
    memcpy(out + 1, path.c_str(), bytes - 4);
    return 1;
}
BOOL SetupDiGetDeviceInterfaceDetailA(HANDLE h, const INTERFACE *i, DWORD *o, DWORD n, DWORD *need, mbi::io<DEVINFO> d) { return detail<char>(h, i, o, n, need, d); }
BOOL SetupDiGetDeviceInterfaceDetailW(HANDLE h, const INTERFACE *i, DWORD *o, DWORD n, DWORD *need, mbi::io<DEVINFO> d) { return detail<WCHAR>(h, i, o, n, need, d); }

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
BOOL SetupDiGetDeviceRegistryPropertyA(HANDLE, const DEVINFO *d, DWORD w, DWORD *t, uint8_t *o, DWORD n, DWORD *need) { return registry_property<char>(d, w, t, o, n, need); }
// The devices are the Mac's: what they say of themselves stays. ERROR_ACCESS_DENIED.
BOOL SetupDiSetDeviceRegistryPropertyA(HANDLE, const DEVINFO *, DWORD, const void *, DWORD) { return no(5); }
BOOL SetupDiSetDeviceRegistryPropertyW(HANDLE, const DEVINFO *, DWORD, const void *, DWORD) { return no(5); }
BOOL SetupDiGetDeviceRegistryPropertyW(HANDLE, const DEVINFO *d, DWORD w, DWORD *t, uint8_t *o, DWORD n, DWORD *need) { return registry_property<WCHAR>(d, w, t, o, n, need); }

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
BOOL SetupDiGetDevicePropertyW(HANDLE, const DEVINFO *d, const PROPKEY *k, DWORD *t, uint8_t *o, DWORD n, DWORD *need, DWORD) { return d ? property_of(d->instance, k, t, o, n, need) : no(BAD_PARAMETER); }
// Those that `property` has, asked for one by one.
BOOL SetupDiGetDevicePropertyKeys(HANDLE, const DEVINFO *d, PROPKEY *out, DWORD room, DWORD *need, DWORD flags) {
    static const std::vector<PROPKEY> all = [] {
        std::vector<PROPKEY> k = { { mbi::guid_of("78C34FC8-104A-4ACA-9EA4-524D52996E57"), 256 }, { mbi::guid_of("4340A6C5-93FA-4706-972C-7B648008A5A7"), 8 },
            { mbi::guid_of("540B947E-8B40-45BC-A8A2-6A0B894CBDA2"), 4 }, { mbi::guid_of("8C7ED206-3F8A-4827-B3AB-AE9E1FAEFC6C"), 2 } };
        for (DWORD i : { 3, 4, 9 }) k.push_back({ mbi::guid_of("A8B865DD-2E3D-4094-AD97-E593A70C75D6"), i });
        for (DWORD i : { 2, 3, 4, 6, 9, 10, 11, 13, 14, 15, 16, 21, 24 }) k.push_back({ mbi::guid_of("A45C254E-DF1C-4EFD-8020-67D146A850E0"), i });
        return k;
    }();
    Node n;
    if (!d || flags || (!out && room)) return no(BAD_PARAMETER);
    if (!node(d->instance, n)) return no(NO_SUCH_DEVINST);
    std::vector<PROPKEY> has;
    for (auto &k : all) { Value v; DWORD t = 0; if (property(n, k, v, t)) has.push_back(k); }
    if (need) *need = static_cast<DWORD>(has.size());
    if (room < has.size()) return no(SMALL);
    if (!has.empty()) memcpy(out, has.data(), has.size() * sizeof(PROPKEY));
    return 1;
}
// An interface has one name here, which is its alias of the same class. Of another class there is none.
BOOL SetupDiGetDeviceInterfaceAlias(HANDLE, const INTERFACE *i, const GUID *of, mbi::io<INTERFACE> out) {
    if (!i || !of || !out || out->size != i->size) return no(BAD_PARAMETER);
    if (!(*of == i->kind)) return no(NO_SUCH_INTERFACE);
    *out = *i;
    return 1;
}
BOOL SetupDiGetDeviceInterfacePropertyW(HANDLE, const INTERFACE *i, const PROPKEY *k, DWORD *t, uint8_t *o, DWORD n, DWORD *need, DWORD) { return i ? property_of(static_cast<DWORD>(i->reserved), k, t, o, n, need) : no(BAD_PARAMETER); }
template <class T> BOOL instance_id(const DEVINFO *d, T *out, DWORD room, DWORD *need) {
    Node n;
    if (!d || !node(d->instance, n)) return no(BAD_PARAMETER);
    auto t = text_as<T>(n.id);
    if (need) *need = static_cast<DWORD>(t.size() + 1);
    if (!out || room < t.size() + 1) return no(SMALL);
    memcpy(out, t.c_str(), (t.size() + 1) * sizeof(T));
    return 1;
}
BOOL SetupDiGetDeviceInstanceIdA(HANDLE, const DEVINFO *d, char *o, DWORD n, DWORD *need) { return instance_id(d, o, n, need); }
BOOL SetupDiGetDeviceInstanceIdW(HANDLE, const DEVINFO *d, WCHAR *o, DWORD n, DWORD *need) { return instance_id(d, o, n, need); }
// The key that a device's driver has for it (`software`), or the device's own.
DWORD open_key(const Node &n, bool software, DWORD access, bool make, HANDLE &out) {
    std::string of = software ? "Control\\Class\\" + guid_text(n.kind) + "\\0000" : "Enum\\" + n.id + "\\Device Parameters";
    if (software && n.kind != DISPLAY_CLASS) return 2;      // only the display adapter's driver has one
    auto path = widen("SYSTEM\\CurrentControlSet\\" + of);
    constexpr uint64_t MACHINE = 0xFFFFFFFF80000002;        // HKEY_LOCAL_MACHINE
    mbi_addr f = program_function("advapi32.dll", make ? "RegCreateKeyExW" : "RegOpenKeyExW");
    if (!f) return 2;
    out = 0;
    uint64_t open[] = { MACHINE, reinterpret_cast<uint64_t>(path.c_str()), 0, access, reinterpret_cast<uint64_t>(&out) };
    uint64_t create[] = { MACHINE, reinterpret_cast<uint64_t>(path.c_str()), 0, 0, 0, access, 0, reinterpret_cast<uint64_t>(&out), 0 };
    return static_cast<DWORD>(host->call_program(f, make ? "IkWIpIIp{out:handle}p" : "IkWII{out:handle}", make ? create : open));
}
HANDLE SetupDiOpenDevRegKey(HANDLE, const DEVINFO *d, DWORD, DWORD, DWORD type, DWORD access) {
    Node n;
    HANDLE key = 0;
    DWORD e = !d ? BAD_PARAMETER : !node(d->instance, n) ? NO_SUCH_DEVINST : type != 1 && type != 2 ? 1004u : open_key(n, type == 2, access, false, key);     // ERROR_INVALID_FLAGS
    if (!e) return key;
    host->set_last_error(e == 2 ? 0xE0000204u : e);         // ERROR_KEY_DOES_NOT_EXIST
    return NO_HANDLE;
}
HANDLE SetupDiOpenDeviceInterfaceRegKey(HANDLE, const INTERFACE *, DWORD, DWORD) { host->set_last_error(2); return NO_HANDLE; }
BOOL add_interface(HANDLE h, const std::string &path, mbi::io<INTERFACE> out) {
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
BOOL SetupDiOpenDeviceInterfaceA(HANDLE h, const char *p, DWORD, mbi::io<INTERFACE> o) { return p ? add_interface(h, p, o) : no(BAD_PARAMETER); }
BOOL SetupDiOpenDeviceInterfaceW(HANDLE h, const WCHAR *p, DWORD, mbi::io<INTERFACE> o) { return p ? add_interface(h, narrow(p), o) : no(BAD_PARAMETER); }
// Adds a device that is there to a set, by its instance's name.
BOOL add_device(HANDLE h, const std::string &id, mbi::io<DEVINFO> out) {
    if (out && out->size != sizeof(DEVINFO)) return no(1784);
    for (auto &n : update()) if (!strcasecmp(n.id.c_str(), id.c_str())) {
        std::lock_guard g(lock);
        auto i = sets.find(h);
        if (i == sets.end()) return no(BAD_HANDLE);
        auto &all = i->second.devices;
        if (std::none_of(all.begin(), all.end(), [&](const Node &o) { return o.number == n.number; })) all.push_back(n);
        if (out) describe(n, out);
        return 1;
    }
    return no(NO_SUCH_DEVINST);
}
BOOL SetupDiOpenDeviceInfoA(HANDLE h, const char *id, HWND, DWORD, mbi::io<DEVINFO> o) { return id ? add_device(h, id, o) : no(BAD_PARAMETER); }
BOOL SetupDiOpenDeviceInfoW(HANDLE h, const WCHAR *id, HWND, DWORD, mbi::io<DEVINFO> o) { return id ? add_device(h, narrow(id), o) : no(BAD_PARAMETER); }

// Drivers of devices: the Mac's own, of which there is no list, so each search finds none. The parameters of an
// installation are what Windows has before anything was set.
BOOL SetupDiBuildDriverInfoList(HANDLE h, mbi::io<DEVINFO>, DWORD kind) { std::lock_guard g(lock); return kind != 1 && kind != 2 ? no(BAD_PARAMETER) : sets.count(h) ? 1 : no(BAD_HANDLE); }
BOOL SetupDiDestroyDriverInfoList(HANDLE h, mbi::io<DEVINFO>, DWORD) { std::lock_guard g(lock); return sets.count(h) ? 1 : no(BAD_HANDLE); }
BOOL SetupDiEnumDriverInfoA(HANDLE h, mbi::io<DEVINFO>, DWORD, DWORD, void *) { std::lock_guard g(lock); return no(sets.count(h) ? 259 : BAD_HANDLE); }
BOOL SetupDiEnumDriverInfoW(HANDLE h, mbi::io<DEVINFO> d, DWORD kind, DWORD i, void *out) { return SetupDiEnumDriverInfoA(h, d, kind, i, out); }
BOOL install_parameters(HANDLE h, void *p, bool get) {
    std::lock_guard g(lock);
    if (!sets.count(h)) return no(BAD_HANDLE);
    // SP_DEVINSTALL_PARAMS: its size, numbers and handles, and a path of 260 characters at the end.
    DWORD size = p ? *static_cast<DWORD *>(p) : 0;
    if (size < 260 + 20 || size > 520 + 80) return no(1784);
    if (get) memset(static_cast<char *>(p) + 4, 0, size - 4);
    return 1;
}
BOOL SetupDiGetDeviceInstallParamsA(HANDLE h, mbi::io<DEVINFO>, void *p) { return install_parameters(h, p, true); }
BOOL SetupDiGetDeviceInstallParamsW(HANDLE h, mbi::io<DEVINFO>, void *p) { return install_parameters(h, p, true); }
BOOL SetupDiSetDeviceInstallParamsA(HANDLE h, mbi::io<DEVINFO>, void *p) { return install_parameters(h, p, false); }
BOOL SetupDiSetDeviceInstallParamsW(HANDLE h, mbi::io<DEVINFO>, void *p) { return install_parameters(h, p, false); }

// SetupCopyOEMInf: a copy of an INF file, and of its catalog, in Windows' Inf folder under a name such as oem3.inf, or the name
// that it has there already. Nothing reads them, and no signature is checked.
bool contents(const std::string &path, std::string &out) {
    char mac[1024];
    size_t n = host->mac_path(reinterpret_cast<const uint16_t *>(widen(path).c_str()), mac, sizeof mac);
    if (!n || n > sizeof mac) return false;
    std::ifstream f(mac, std::ios::binary);
    if (!f) return false;
    out.assign(std::istreambuf_iterator<char>(f), {});
    return true;
}
// What the [Version] section has for a key such as CatalogFile, or nothing. The file has UTF-16 or 8-bit text.
std::string version_of(const std::string &inf, const std::string &key) {
    std::string t;
    if (inf.size() > 1 && inf[0] == '\xFF' && inf[1] == '\xFE') t = narrow(std::u16string(reinterpret_cast<const char16_t *>(inf.data() + 2), inf.size() / 2 - 1).c_str());
    else t = inf;
    bool version = false;
    for (size_t at = 0; at < t.size();) {
        size_t end = std::min(t.find_first_of("\r\n", at), t.size());
        std::string line, wide = t.substr(at, end - at);
        at = end + 1;
        for (char c : wide.substr(0, wide.find(';'))) if (!isspace(static_cast<uint8_t>(c))) line += c;
        if (!line.empty() && line[0] == '[') { version = !strcasecmp(line.c_str(), "[Version]"); continue; }
        // The key, or one for a platform, such as CatalogFile.NTx86.
        size_t is = line.find('=');
        if (version && is != std::string::npos && !strncasecmp(line.c_str(), key.c_str(), key.size()) && (is == key.size() || line[key.size()] == '.')) {
            auto name = line.substr(is + 1);
            name.erase(std::remove(name.begin(), name.end(), '"'), name.end());
            if (!name.empty()) return name;
        }
    }
    return "";
}
template <class... A> bool file_call(const char *name, const char *types, A... a) {
    mbi_addr f = program_function("kernel32.dll", name);
    uint64_t v[] = { a... };
    return f && host->call_program(f, types, v) & 0xFFFFFFFF;
}
template <class T> BOOL copy_inf(const std::string &source, DWORD style, T *out, DWORD room, DWORD *need, mbi::out<T *> component) {
    constexpr DWORD DELETE_SOURCE = 1, REPLACE_ONLY = 2, NO_OVERWRITE = 8, CATALOG_ONLY = 0x40000;
    std::string inf, catalog, other;
    if (need) *need = 0;
    if (out && room) *out = 0;
    if (component) *component = nullptr;
    if (!contents(source, inf)) return no(2);
    size_t slash = source.find_last_of("\\/");
    auto folder = slash == std::string::npos ? "" : source.substr(0, slash + 1), own = source.substr(folder.size());
    auto named = version_of(inf, "CatalogFile");
    bool signed_ = !named.empty() && contents(folder + named, catalog);
    const std::string place = "C:\\Windows\\Inf\\";
    auto same = [&](const std::string &name) {
        if (!contents(place + name + ".inf", other) || other != inf) return false;
        return !signed_ || !contents(place + name + ".cat", other) || other == catalog;
    };
    std::string found, spare;
    int gap = 0;
    // Names are given in order, so a long row without one is the end.
    for (int i = 0; gap < 64 && found.empty(); i++) {
        auto name = "oem" + std::to_string(i);
        if (!contents(place + name + ".inf", other)) { gap++; if (spare.empty()) spare = name; continue; }
        gap = 0;
        if (same(name)) found = name;
    }
    if (auto bare = own.substr(0, own.rfind('.')); found.empty() && same(bare)) found = bare;
    bool existed = !found.empty();
    if (!existed && style & CATALOG_ONLY) return 1;
    if (!existed && style & REPLACE_ONLY) return no(2);
    if (!existed) found = spare;
    auto full = text_as<T>(place + found + ".inf");
    if (need) *need = static_cast<DWORD>(full.size() + 1);
    if (out && room < full.size() + 1) return no(SMALL);
    auto copy = [&](const std::string &from, const std::string &to) {
        auto a = widen(from), b = widen(to);
        return file_call("CopyFileW", "iWWi", reinterpret_cast<uint64_t>(a.c_str()), reinterpret_cast<uint64_t>(b.c_str()), uint64_t(0));
    };
    if (!existed) {
        auto where = widen(place.substr(0, place.size() - 1));
        file_call("CreateDirectoryW", "iWp", reinterpret_cast<uint64_t>(where.c_str()), uint64_t(0));
        // The error is CopyFile's.
        if ((signed_ && !copy(folder + named, place + found + ".cat")) || !copy(source, place + found + ".inf")) return 0;
    }
    if (out) {
        memcpy(out, full.c_str(), (full.size() + 1) * sizeof(T));
        if (component) *component = out + place.size();
    }
    if (existed && style & NO_OVERWRITE) return no(80);     // ERROR_FILE_EXISTS
    if (style & DELETE_SOURCE) { auto a = widen(source); file_call("DeleteFileW", "iW", reinterpret_cast<uint64_t>(a.c_str())); }
    return 1;
}
BOOL SetupCopyOEMInfA(const char *from, const char *, DWORD, DWORD style, char *o, DWORD n, DWORD *need, mbi::out<char *> part) { return from ? copy_inf<char>(from, style, o, n, need, part) : no(BAD_PARAMETER); }
BOOL SetupCopyOEMInfW(const WCHAR *from, const WCHAR *, DWORD, DWORD style, WCHAR *o, DWORD n, DWORD *need, mbi::out<WCHAR *> part) { return from ? copy_inf<WCHAR>(narrow(from), style, o, n, need, part) : no(BAD_PARAMETER); }
struct Kind { const char *name; GUID guid; };
constexpr Kind KINDS[] = { { "HIDClass", HID_CLASS }, { "Display", DISPLAY_CLASS }, { "Monitor", MONITOR_CLASS } };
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

// What installers of drivers ask. A program can't bring a driver to a Mac, so nothing is ever chosen or installed; but
// installers of ordinary programs, such as NVIDIA's for PhysX, need the functions to be there, and look around with them.
constexpr DWORD NOT_ALLOWED = 5, NO_DRIVER_SELECTED = 0xE0000203, NO_DEVICE_SELECTED = 0xE0000211, NO_PARAMETERS = 0xE0000215, IN_WOW64 = 0xE0000235, NOT_OEM_INF = 0xE000023C;
// The name of a section with .ntamd64 or .ntx86, with .nt, or as it is, whichever the INF file has; the last also if it has none.
struct Platform { DWORD size, platform, major, minor; WORD processor, flags; DWORD first_major, first_minor; };
template <class T> BOOL section_for(HANDLE inf, const T *name, const Platform *of, T *out, DWORD room, DWORD *need, mbi::out<T *> extension) {
    if (!name) return no(BAD_PARAMETER);
    std::string bare, more;
    if constexpr (sizeof(T) == 2) bare = narrow(name); else bare = name;
    if (bare.size() > 254) return no(BAD_PARAMETER);
    // Windows here is the 64-bit one, for 32-bit programs too.
    std::string machine = !of || of->processor == 9 ? ".ntamd64" : of->processor == 0 ? ".ntx86" : of->processor == 6 ? ".ntia64" : of->processor == 12 ? ".ntarm64" : "";
    mbi_addr count = program_function("setupinf.dll", "SetupGetLineCountW");
    for (auto &e : { machine, std::string(".nt") }) {
        if (e.empty() || !count) continue;
        auto w = widen(bare + e);
        uint64_t a[] = { inf, reinterpret_cast<uint64_t>(w.c_str()) };
        if (static_cast<int32_t>(host->call_program(count, "ikW", a)) >= 0) { more = e; break; }
    }
    auto all = text_as<T>(bare + more);
    if (need) *need = static_cast<DWORD>(all.size() + 1);
    if (!out) return 1;
    if (room < all.size() + 1) return no(SMALL);
    memcpy(out, all.c_str(), (all.size() + 1) * sizeof(T));
    if (extension) *extension = more.empty() ? nullptr : out + bare.size();
    return 1;
}
BOOL SetupDiGetActualSectionToInstallA(HANDLE h, const char *s, char *o, DWORD n, DWORD *need, mbi::out<char *> e) { return section_for(h, s, nullptr, o, n, need, e); }
BOOL SetupDiGetActualSectionToInstallW(HANDLE h, const WCHAR *s, WCHAR *o, DWORD n, DWORD *need, mbi::out<WCHAR *> e) { return section_for(h, s, nullptr, o, n, need, e); }
BOOL SetupDiGetActualSectionToInstallExA(HANDLE h, const char *s, const void *of, char *o, DWORD n, DWORD *need, mbi::out<char *> e, void *) { return section_for(h, s, static_cast<const Platform *>(of), o, n, need, e); }
BOOL SetupDiGetActualSectionToInstallExW(HANDLE h, const WCHAR *s, const void *of, WCHAR *o, DWORD n, DWORD *need, mbi::out<WCHAR *> e, void *) { return section_for(h, s, static_cast<const Platform *>(of), o, n, need, e); }

BOOL SetupDiBuildClassInfoList(DWORD, GUID *out, DWORD room, DWORD *need) {
    if (!need || (room && !out)) return no(BAD_PARAMETER);
    *need = static_cast<DWORD>(std::size(KINDS));
    for (DWORD i = 0; i < std::min(room, *need); i++) out[i] = KINDS[i].guid;
    return room < *need ? no(SMALL) : 1;
}
// No class has any of the properties that a driver's installation gives it.
BOOL SetupDiGetClassRegistryPropertyA(const GUID *g, DWORD, DWORD *, uint8_t *, DWORD, DWORD *need, const char *, void *) { if (need) *need = 0; return no(g ? BAD_DATA : BAD_PARAMETER); }
BOOL SetupDiGetClassRegistryPropertyW(const GUID *g, DWORD, DWORD *, uint8_t *, DWORD, DWORD *need, const WCHAR *, void *) { if (need) *need = 0; return no(g ? BAD_DATA : BAD_PARAMETER); }
BOOL SetupDiSetClassRegistryPropertyA(const GUID *g, DWORD, const void *, DWORD, const char *, void *) { return no(g ? NOT_ALLOWED : BAD_PARAMETER); }
BOOL SetupDiSetClassRegistryPropertyW(const GUID *g, DWORD, const void *, DWORD, const WCHAR *, void *) { return no(g ? NOT_ALLOWED : BAD_PARAMETER); }
HANDLE class_key(const GUID *g, DWORD access, DWORD flags) {
    constexpr DWORD INTERFACE_CLASS = 2;
    auto path = widen(std::string("SYSTEM\\CurrentControlSet\\Control\\") + (flags & INTERFACE_CLASS ? "DeviceClasses" : "Class") + (g ? "\\" + guid_text(*g) : ""));
    mbi_addr f = program_function("advapi32.dll", "RegOpenKeyExW");
    HANDLE key = 0;
    uint64_t a[] = { 0xFFFFFFFF80000002, reinterpret_cast<uint64_t>(path.c_str()), 0, access, reinterpret_cast<uint64_t>(&key) };
    DWORD e = f ? static_cast<DWORD>(host->call_program(f, "IkWII{out:handle}", a)) : 2;
    if (!e) return key;
    host->set_last_error(e == 2 && g ? INVALID_CLASS : e);
    return NO_HANDLE;
}
HANDLE SetupDiOpenClassRegKey(const GUID *g, DWORD access) { return class_key(g, access, 1); }
HANDLE SetupDiOpenClassRegKeyExA(const GUID *g, DWORD access, DWORD flags, const char *, void *) { return class_key(g, access, flags); }
HANDLE SetupDiOpenClassRegKeyExW(const GUID *g, DWORD access, DWORD flags, const WCHAR *, void *) { return class_key(g, access, flags); }

BOOL SetupDiSetSelectedDevice(HANDLE h, const DEVINFO *of) {
    std::lock_guard g(lock);
    auto i = sets.find(h);
    if (i == sets.end()) return no(BAD_HANDLE);
    if (!of || of->size != sizeof *of) return no(1784);
    auto &d = i->second.devices;
    if (std::none_of(d.begin(), d.end(), [&](const Node &n) { return n.number == of->instance; })) return no(BAD_PARAMETER);
    i->second.selected = of->instance;
    return 1;
}
BOOL SetupDiGetSelectedDevice(HANDLE h, mbi::io<DEVINFO> out) {
    Set s;
    if (!set_of(h, s)) return no(BAD_HANDLE);
    if (!out || out->size != sizeof(DEVINFO)) return no(1784);
    for (auto &n : s.devices) if (n.number == s.selected) { describe(n, out); return 1; }
    return no(NO_DEVICE_SELECTED);
}
bool is_set(HANDLE h) { std::lock_guard g(lock); return sets.count(h) != 0; }
// The lists of drivers are empty, so whatever a program names isn't in them.
BOOL no_driver(HANDLE h, DWORD e) { return no(is_set(h) ? e : BAD_HANDLE); }
BOOL SetupDiGetDriverInfoDetailA(HANDLE h, const DEVINFO *, const void *, void *, DWORD, DWORD *) { return no_driver(h, BAD_PARAMETER); }
BOOL SetupDiGetDriverInfoDetailW(HANDLE h, const DEVINFO *, const void *, void *, DWORD, DWORD *) { return no_driver(h, BAD_PARAMETER); }
BOOL SetupDiGetDriverInstallParamsA(HANDLE h, const DEVINFO *, const void *, void *) { return no_driver(h, BAD_PARAMETER); }
BOOL SetupDiGetDriverInstallParamsW(HANDLE h, const DEVINFO *, const void *, void *) { return no_driver(h, BAD_PARAMETER); }
BOOL SetupDiSetDriverInstallParamsA(HANDLE h, const DEVINFO *, const void *, const void *) { return no_driver(h, BAD_PARAMETER); }
BOOL SetupDiSetDriverInstallParamsW(HANDLE h, const DEVINFO *, const void *, const void *) { return no_driver(h, BAD_PARAMETER); }
BOOL SetupDiGetSelectedDriverA(HANDLE h, const DEVINFO *, void *) { return no_driver(h, NO_DRIVER_SELECTED); }
BOOL SetupDiGetSelectedDriverW(HANDLE h, const DEVINFO *, void *) { return no_driver(h, NO_DRIVER_SELECTED); }
BOOL SetupDiSetSelectedDriverA(HANDLE h, mbi::io<DEVINFO>, void *driver) { return !driver && is_set(h) ? 1 : no_driver(h, BAD_PARAMETER); }
BOOL SetupDiSetSelectedDriverW(HANDLE h, mbi::io<DEVINFO>, void *driver) { return !driver && is_set(h) ? 1 : no_driver(h, BAD_PARAMETER); }
// The parameters of a request to a class' installer are kept as they came: a header of two numbers, its size and the request.
BOOL SetupDiSetClassInstallParamsA(HANDLE h, const DEVINFO *of, const void *p, DWORD size) {
    std::lock_guard g(lock);
    auto i = sets.find(h);
    if (i == sets.end()) return no(BAD_HANDLE);
    DWORD device = of ? of->instance : 0;
    if (!p) { if (size) return no(BAD_PARAMETER); i->second.parameters.erase(device); return 1; }
    if (size < 8 || size > 0x10000 || *static_cast<const DWORD *>(p) != 8) return no(1784);
    auto *b = static_cast<const uint8_t *>(p);
    i->second.parameters[device].assign(b, b + size);
    return 1;
}
BOOL SetupDiSetClassInstallParamsW(HANDLE h, const DEVINFO *of, const void *p, DWORD size) { return SetupDiSetClassInstallParamsA(h, of, p, size); }
BOOL SetupDiGetClassInstallParamsA(HANDLE h, const DEVINFO *of, void *out, DWORD size, DWORD *need) {
    std::lock_guard g(lock);
    auto i = sets.find(h);
    if (i == sets.end()) return no(BAD_HANDLE);
    auto at = i->second.parameters.find(of ? of->instance : 0);
    if (at == i->second.parameters.end()) return no(NO_PARAMETERS);
    if (need) *need = static_cast<DWORD>(at->second.size());
    if (!out) return no(size ? BAD_PARAMETER : SMALL);
    if (size >= 8 && *static_cast<DWORD *>(out) != 8) return no(1784);
    if (size < at->second.size()) return no(SMALL);
    memcpy(out, at->second.data(), at->second.size());
    return 1;
}
BOOL SetupDiGetClassInstallParamsW(HANDLE h, const DEVINFO *of, void *out, DWORD size, DWORD *need) { return SetupDiGetClassInstallParamsA(h, of, out, size, need); }
// Installing and making devices: refused, as to somebody who isn't an administrator; and as Windows does to 32-bit programs.
BOOL refused(HANDLE h) { return no(!is_set(h) ? BAD_HANDLE : host->narrow ? IN_WOW64 : NOT_ALLOWED); }
BOOL SetupDiCallClassInstaller(DWORD, HANDLE h, const DEVINFO *) { return refused(h); }
BOOL SetupDiInstallDevice(HANDLE h, mbi::io<DEVINFO>) { return refused(h); }
BOOL SetupDiCreateDeviceInfoA(HANDLE h, const char *, const GUID *, const char *, HWND, DWORD, mbi::io<DEVINFO>) { return no(is_set(h) ? NOT_ALLOWED : BAD_HANDLE); }
BOOL SetupDiCreateDeviceInfoW(HANDLE h, const WCHAR *, const GUID *, const WCHAR *, HWND, DWORD, mbi::io<DEVINFO>) { return no(is_set(h) ? NOT_ALLOWED : BAD_HANDLE); }

// The class of an INF file, by its name or the class' GUID.
template <class T> BOOL class_of_inf(std::string path, GUID *g, T *name, DWORD room, DWORD *need) {
    std::string inf;
    if (!g || !name) return no(BAD_PARAMETER);
    if (path.find_first_of("\\/") == std::string::npos) path = "C:\\Windows\\Inf\\" + path;
    if (!contents(path, inf)) return no(2);
    auto id = version_of(inf, "ClassGUID"), kind = version_of(inf, "Class");
    *g = GUID_NULL;
    for (auto &k : KINDS) {
        if (kind.empty() && !strcasecmp(guid_text(k.guid).c_str(), id.c_str())) kind = k.name;
        if (id.empty() && !strcasecmp(k.name, kind.c_str())) id = guid_text(k.guid);
    }
    unsigned v[11];
    if (sscanf(id.c_str(), "{%8x-%4x-%4x-%2x%2x-%2x%2x%2x%2x%2x%2x}", v, v + 1, v + 2, v + 3, v + 4, v + 5, v + 6, v + 7, v + 8, v + 9, v + 10) == 11) {
        g->a = v[0]; g->b = static_cast<WORD>(v[1]); g->c = static_cast<WORD>(v[2]);
        for (int i = 0; i < 8; i++) g->d[i] = static_cast<uint8_t>(v[3 + i]);
    }
    auto t = text_as<T>(kind);
    if (need) *need = static_cast<DWORD>(t.size() + 1);
    if (room < t.size() + 1) return no(SMALL);
    memcpy(name, t.c_str(), (t.size() + 1) * sizeof(T));
    return 1;
}
BOOL SetupDiGetINFClassA(const char *p, GUID *g, char *o, DWORD n, DWORD *need) { return p ? class_of_inf(std::string(p), g, o, n, need) : no(BAD_PARAMETER); }
BOOL SetupDiGetINFClassW(const WCHAR *p, GUID *g, WCHAR *o, DWORD n, DWORD *need) { return p ? class_of_inf(narrow(p), g, o, n, need) : no(BAD_PARAMETER); }
// Takes away what SetupCopyOEMInf brought, oem<number>.inf and its catalog, and no other file.
BOOL remove_inf(const std::string &name) {
    auto low = name;
    for (auto &c : low) c = static_cast<char>(tolower(static_cast<uint8_t>(c)));
    if (low.size() < 8 || low.compare(0, 3, "oem") || low.compare(low.size() - 4, 4, ".inf") || low.substr(3, low.size() - 7).find_first_not_of("0123456789") != std::string::npos) return no(NOT_OEM_INF);
    std::string there, place = "C:\\Windows\\Inf\\" + low.substr(0, low.size() - 4);
    if (!contents(place + ".inf", there)) return no(2);
    auto inf = widen(place + ".inf"), cat = widen(place + ".cat");
    if (contents(place + ".cat", there)) file_call("DeleteFileW", "iW", reinterpret_cast<uint64_t>(cat.c_str()));
    return file_call("DeleteFileW", "iW", reinterpret_cast<uint64_t>(inf.c_str()));
}
BOOL SetupUninstallOEMInfA(const char *name, DWORD, void *) { return name ? remove_inf(name) : no(BAD_PARAMETER); }
BOOL SetupUninstallOEMInfW(const WCHAR *name, DWORD, void *) { return name ? remove_inf(narrow(name)) : no(BAD_PARAMETER); }
// Nothing is ever being installed: WAIT_OBJECT_0.
DWORD CMP_WaitNoPendingInstallEvents(DWORD) { return 0; }

// cfgmgr32. Its answers are CONFIGRETs.
constexpr DWORD CR_SUCCESS = 0, CR_INVALID_POINTER = 3, CR_INVALID_FLAG = 4, CR_NOT_DISABLEABLE = 40, CR_NO_SUCH_REGISTRY_KEY = 46, CR_INVALID_DEVNODE = 5, CR_NO_SUCH_DEVNODE = 13, CR_BUFFER_SMALL = 26, CR_NO_SUCH_VALUE = 37, CR_NO_SUCH_DEVICE_INTERFACE = 55;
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
// The configuration manager has the devices' part of a path in capitals, where SetupDiGetDeviceInterfaceDetail has all of it
// small: SDL looks for the pads that XInput has by an "&IG_" in these.
template <class T> std::basic_string<T> interfaces(const GUID *kind, const std::string &id) {
    std::basic_string<T> all;
    for (auto &n : update()) if (kind && n.interface == *kind && (id.empty() || !strcasecmp(id.c_str(), n.id.c_str()))) { all += text_as<T>(hid::spelled(n.path)); all += T(0); }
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
// The names of devices, by the filters of CM_GETIDLIST_FILTER_. No device here has relations to others.
template <class T> DWORD ids(const std::string &filter, ULONG flags, std::basic_string<T> &all) {
    constexpr ULONG ENUMERATOR = 1, SERVICE = 2, PRESENT = 0x100, CLASS = 0x200, NEEDED = ~PRESENT;
    if (flags & NEEDED && filter.empty()) return CR_INVALID_POINTER;
    auto now = update();
    if (!(flags & PRESENT)) { std::lock_guard g(lock); now.assign(nodes.begin() + 1, nodes.end()); }
    for (auto &n : now) {
        bool in = !(flags & NEEDED);
        if (flags & ENUMERATOR) in = !strcasecmp(n.enumerator.c_str(), filter.c_str()) || (upper(n.id).compare(0, filter.size(), upper(filter)) == 0 && n.id[filter.size()] == '\\');
        if (flags & SERVICE) in = !strcasecmp(n.service.c_str(), filter.c_str());
        if (flags & CLASS) in = !strcasecmp(guid_text(n.kind).c_str(), filter.c_str());
        if (in) { all += text_as<T>(n.id); all += T(0); }
    }
    all += T(0);
    return CR_SUCCESS;
}
template <class T> DWORD ids_size(ULONG *out, const std::string &filter, ULONG flags) { std::basic_string<T> all; if (!out) return CR_INVALID_POINTER; *out = 0; DWORD e = ids(filter, flags, all); if (!e) *out = static_cast<ULONG>(all.size()); return e; }
template <class T> DWORD ids_list(const std::string &filter, T *out, ULONG room, ULONG flags) { std::basic_string<T> all; DWORD e = ids(filter, flags, all); return e ? e : list(all, out, room); }
DWORD CM_Get_Device_ID_List_SizeA(ULONG *o, const char *filter, ULONG f) { return ids_size<char>(o, filter ? filter : "", f); }
DWORD CM_Get_Device_ID_List_SizeW(ULONG *o, const WCHAR *filter, ULONG f) { return ids_size<WCHAR>(o, filter ? narrow(filter) : "", f); }
DWORD CM_Get_Device_ID_ListA(const char *filter, char *o, ULONG n, ULONG f) { return ids_list(filter ? filter : "", o, n, f); }
DWORD CM_Get_Device_ID_ListW(const WCHAR *filter, WCHAR *o, ULONG n, ULONG f) { return ids_list(filter ? narrow(filter) : "", o, n, f); }
DWORD CM_Open_DevNode_Key(DWORD d, DWORD access, ULONG, DWORD disposition, mbi::out<HANDLE> out, ULONG flags) {
    constexpr ULONG SOFTWARE = 1, USER = 0x100, CONFIG = 0x200;
    Node n;
    if (!out) return CR_INVALID_POINTER;
    if (flags & ~(SOFTWARE | USER | CONFIG) || (flags & USER && flags & CONFIG)) return CR_INVALID_FLAG;
    if (!node(d, n)) return CR_INVALID_DEVNODE;
    HANDLE key = 0;
    // Nothing is kept for one person or one hardware profile.
    if (flags & (USER | CONFIG) || open_key(n, flags & SOFTWARE, access, disposition == 0, key)) return CR_NO_SUCH_REGISTRY_KEY;
    *out = key;
    return CR_SUCCESS;
}
// The devices are the Mac's, and always on.
DWORD CM_Enable_DevNode(DWORD d, ULONG) { Node n; return !node(d, n) ? CR_INVALID_DEVNODE : n.there ? CR_SUCCESS : CR_NO_SUCH_DEVNODE; }
DWORD CM_Disable_DevNode(DWORD d, ULONG) { Node n; return !node(d, n) ? CR_INVALID_DEVNODE : n.there ? CR_NOT_DISABLEABLE : CR_NO_SUCH_DEVNODE; }
DWORD CM_Register_Notification(const void *filter, void *, void *callback, mbi::out<HANDLE> out) { if (!filter || !callback || !out) return CR_INVALID_POINTER; static std::atomic<uint64_t> next{0xC0F0000}; *out = ++next; return CR_SUCCESS; }
DWORD CM_Unregister_Notification(HANDLE h) { return h ? CR_SUCCESS : CR_INVALID_POINTER; }

// CONFIGRET as an error of Windows', or the caller's own for the others.
DWORD CM_MapCrToWin32Err(DWORD r, DWORD other) {
    switch (r) {
    case CR_SUCCESS: return 0;
    case 0x02: return 14;           // CR_OUT_OF_MEMORY
    case CR_INVALID_POINTER: return 1784;
    case CR_INVALID_DEVNODE: case CR_NO_SUCH_DEVNODE: return 1168;     // ERROR_NOT_FOUND
    case CR_BUFFER_SMALL: return 122;
    case CR_NO_SUCH_REGISTRY_KEY: return 1010;
    case 0x33: return 5;            // CR_ACCESS_DENIED
    default: return other;
    }
}

#define E(name) MBI_EXPORT(name, name)
// INF files, file queues and cabinets are the core's, see runtime/src/inf.rt.
#define F(name) { #name, nullptr, "=setupinf." #name, nullptr, 0 }
#define CONFIG E(CM_Get_Device_ID_Size), E(CM_Get_Device_IDA), E(CM_Get_Device_IDW), E(CM_Get_Parent), E(CM_Get_Child), E(CM_Get_Sibling), E(CM_Locate_DevNodeA), E(CM_Locate_DevNodeW), E(CM_Get_DevNode_Status), \
    E(CM_Get_DevNode_Registry_PropertyA), E(CM_Get_DevNode_Registry_PropertyW), E(CM_Get_Device_Interface_List_SizeA), E(CM_Get_Device_Interface_List_SizeW), E(CM_Get_Device_Interface_ListA), E(CM_Get_Device_Interface_ListW), \
    E(CM_Get_Device_ID_List_SizeA), E(CM_Get_Device_ID_List_SizeW), E(CM_Get_Device_ID_ListA), E(CM_Get_Device_ID_ListW), E(CM_Open_DevNode_Key), E(CM_Enable_DevNode), E(CM_Disable_DevNode), E(CM_MapCrToWin32Err), E(CMP_WaitNoPendingInstallEvents)
const mbi_export setupapi[] = { E(SetupDiGetClassDevsA), E(SetupDiGetClassDevsW), E(SetupDiGetClassDevsExA), E(SetupDiGetClassDevsExW), E(SetupDiCreateDeviceInfoList), E(SetupDiDestroyDeviceInfoList), E(SetupDiEnumDeviceInfo), E(SetupDiEnumDeviceInterfaces),
    E(SetupDiGetDevicePropertyKeys), E(SetupDiGetDeviceInterfaceAlias), E(SetupDiGetDeviceInterfaceDetailA), E(SetupDiGetDeviceInterfaceDetailW), E(SetupDiGetDeviceRegistryPropertyA), E(SetupDiGetDeviceRegistryPropertyW), E(SetupDiSetDeviceRegistryPropertyA), E(SetupDiSetDeviceRegistryPropertyW), E(SetupDiGetDevicePropertyW), E(SetupDiGetDeviceInterfacePropertyW), E(SetupDiGetDeviceInstanceIdA),
    E(SetupDiGetDeviceInstanceIdW), E(SetupDiOpenDevRegKey), E(SetupDiOpenDeviceInterfaceRegKey), E(SetupDiOpenDeviceInterfaceA), E(SetupDiOpenDeviceInterfaceW), E(SetupDiClassNameFromGuidA), E(SetupDiClassNameFromGuidW), E(SetupDiClassGuidsFromNameA),
    E(SetupDiClassGuidsFromNameW), E(SetupDiOpenDeviceInfoA), E(SetupDiOpenDeviceInfoW), E(SetupCopyOEMInfA),
    E(SetupDiBuildDriverInfoList), E(SetupDiDestroyDriverInfoList), E(SetupDiEnumDriverInfoA), E(SetupDiEnumDriverInfoW), E(SetupDiGetDeviceInstallParamsA), E(SetupDiGetDeviceInstallParamsW), E(SetupDiSetDeviceInstallParamsA),
    E(SetupDiSetDeviceInstallParamsW), E(SetupCopyOEMInfW), E(SetupDiDeleteDeviceInfo), E(SetupGetInfDriverStoreLocationW), E(SetupGetInfDriverStoreLocationA),
    E(SetupDiGetActualSectionToInstallA), E(SetupDiGetActualSectionToInstallW), E(SetupDiGetActualSectionToInstallExA), E(SetupDiGetActualSectionToInstallExW), E(SetupDiGetClassRegistryPropertyA), E(SetupDiGetClassRegistryPropertyW), E(SetupDiSetClassRegistryPropertyA), E(SetupDiSetClassRegistryPropertyW), E(SetupDiBuildClassInfoList),
    E(SetupDiOpenClassRegKey), E(SetupDiOpenClassRegKeyExA), E(SetupDiOpenClassRegKeyExW), E(SetupDiSetSelectedDevice), E(SetupDiGetSelectedDevice), E(SetupDiGetDriverInfoDetailA), E(SetupDiGetDriverInfoDetailW), E(SetupDiGetDriverInstallParamsA), E(SetupDiGetDriverInstallParamsW),
    E(SetupDiSetDriverInstallParamsA), E(SetupDiSetDriverInstallParamsW), E(SetupDiGetSelectedDriverA), E(SetupDiGetSelectedDriverW), E(SetupDiSetSelectedDriverA), E(SetupDiSetSelectedDriverW), E(SetupDiSetClassInstallParamsA), E(SetupDiSetClassInstallParamsW), E(SetupDiGetClassInstallParamsA), E(SetupDiGetClassInstallParamsW),
    E(SetupDiCallClassInstaller), E(SetupDiInstallDevice), E(SetupDiCreateDeviceInfoA), E(SetupDiCreateDeviceInfoW), E(SetupDiGetINFClassA), E(SetupDiGetINFClassW), E(SetupUninstallOEMInfA), E(SetupUninstallOEMInfW),
    F(SetupOpenInfFileW), F(SetupOpenInfFileA), F(SetupOpenAppendInfFileW), F(SetupOpenAppendInfFileA), F(SetupCloseInfFile), F(SetupFindFirstLineW), F(SetupFindFirstLineA),
    F(SetupFindNextLine), F(SetupFindNextMatchLineW), F(SetupFindNextMatchLineA), F(SetupGetLineByIndexW), F(SetupGetLineByIndexA), F(SetupGetLineCountW), F(SetupGetLineCountA),
    F(SetupGetLineTextW), F(SetupGetLineTextA), F(SetupGetFieldCount), F(SetupGetStringFieldW), F(SetupGetStringFieldA), F(SetupGetIntField), F(SetupGetMultiSzFieldW),
    F(SetupGetMultiSzFieldA), F(SetupGetBinaryField), F(SetupGetInfInformationW), F(SetupGetInfInformationA), F(SetupQueryInfVersionInformationW), F(SetupQueryInfVersionInformationA),
    F(SetupSetDirectoryIdW), F(SetupSetDirectoryIdA), F(SetupInitDefaultQueueCallbackEx), F(SetupInitDefaultQueueCallback), F(SetupTermDefaultQueueCallback), F(SetupDefaultQueueCallbackW),
    F(SetupDefaultQueueCallbackA), F(SetupOpenFileQueue), F(SetupCloseFileQueue), F(SetupCommitFileQueueW), F(SetupCommitFileQueueA), F(SetupQueueCopyW), F(SetupQueueCopyA),
    F(SetupQueueDeleteW), F(SetupQueueDeleteA), F(SetupQueueRenameW), F(SetupQueueRenameA), F(SetupScanFileQueueW), F(SetupScanFileQueueA), F(SetupGetFileQueueCount),
    F(SetupGetFileQueueFlags), F(SetupSetFileQueueFlags), F(SetupPromptReboot), F(SetupQueueCopySectionW), F(SetupQueueCopySectionA), F(SetupQueueDeleteSectionW),
    F(SetupQueueDeleteSectionA), F(SetupQueueRenameSectionW), F(SetupQueueRenameSectionA), F(SetupQueueDefaultCopyW), F(SetupQueueDefaultCopyA), F(SetupInstallFilesFromInfSectionW),
    F(SetupInstallFilesFromInfSectionA), F(SetupGetTargetPathW), F(SetupGetTargetPathA), F(SetupGetSourceFileLocationW), F(SetupGetSourceFileLocationA), F(SetupGetSourceInfoW),
    F(SetupGetSourceInfoA), F(SetupInstallFileW), F(SetupInstallFileA), F(SetupInstallFileExW), F(SetupInstallFileExA), F(SetupDecompressOrCopyFileW), F(SetupDecompressOrCopyFileA),
    F(SetupIterateCabinetW), F(SetupIterateCabinetA), F(SetupInstallFromInfSectionW), F(SetupInstallFromInfSectionA), F(SetupInstallServicesFromInfSectionW),
    F(SetupInstallServicesFromInfSectionA), F(SetupInstallServicesFromInfSectionExW), F(SetupInstallServicesFromInfSectionExA), F(InstallHinfSectionW), F(InstallHinfSectionA),
    F(SetupOpenLog), F(SetupCloseLog), F(SetupLogErrorW), F(SetupLogErrorA),
    CONFIG };
const mbi_export cfgmgr32[] = { CONFIG, E(CM_Get_DevNode_PropertyW), E(CM_Get_Device_Interface_PropertyW), E(CM_Register_Notification), E(CM_Unregister_Notification) };

} // namespace

std::vector<mbi_module> setup_modules() { return { { "setupapi.dll", setupapi, std::size(setupapi), "10.0.19041.1" }, { "cfgmgr32.dll", cfgmgr32, std::size(cfgmgr32), "10.0.19041.1" } }; }
std::vector<mbi_structure> setup_structures() { return { mbi::structure<DEVINFO>, mbi::structure<INTERFACE> }; }
