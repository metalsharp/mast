// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// The classes of WMI and what their instances say, from Microsoft's documentation of the Win32 classes. Every value comes from
// the function or the key of the registry that tells the same program so, called as the program would: SMBIOS' table, the
// drives, the services, the processes. A property that nothing here answers is null, as it may be on Windows.
#include "wmi.hpp"
#include <algorithm>
#include <cmath>
#include <time.h>
#include <unistd.h>

namespace wmi {

// What functions fill, by its places: those that have pointers are other in a 32-bit program.
struct Block {
    uint8_t *at;
    size_t size;
    explicit Block(size_t size) : at(static_cast<uint8_t *>(task_memory(size))), size(at ? size : 0) { if (at) memset(at, 0, size); }
    ~Block() { if (at) program<void>("ole32.dll", "CoTaskMemFree", static_cast<void *>(at)); }
    Block(const Block &) = delete;
    template <class T> T get(size_t offset) const { T v{}; if (offset + sizeof v <= size) memcpy(&v, at + offset, sizeof v); return v; }
    template <class T> void put(size_t offset, T v) { if (offset + sizeof v <= size) memcpy(at + offset, &v, sizeof v); }
    std::u16string text(size_t offset, size_t most) const { std::u16string t; for (size_t i = 0; i < most; i++) { char16_t c = get<char16_t>(offset + 2 * i); if (!c) break; t += c; } return t; }
};
static void *pointer(const void *at) { uint64_t v = 0; memcpy(&v, at, host->narrow ? 4 : 8); return reinterpret_cast<void *>(v); }
static size_t by_width(size_t wide, size_t narrow) { return host->narrow ? narrow : wide; }
static std::u16string wide_at(const void *p) { return p ? std::u16string(static_cast<const char16_t *>(p)) : std::u16string(); }

static std::u16string registry(const std::u16string &key, const std::u16string &name) { Key k(Key::root(HKLM), key); std::u16string t; if (k) k.text(name, t); return t; }
static const std::u16string VERSION = u"SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion";

// yyyymmddhhmmss.mmmmmm+ooo, with the offset in minutes.
static std::u16string moment(uint64_t file_time) {
    if (!file_time) return {};
    time_t t = time_t(file_time / 10000000) - 11644473600;
    struct tm l;
    localtime_r(&t, &l);
    char out[64];
    snprintf(out, sizeof out, "%04d%02d%02d%02d%02d%02d.%06u%+04ld", l.tm_year + 1900, l.tm_mon + 1, l.tm_mday, l.tm_hour, l.tm_min, l.tm_sec, unsigned(file_time % 10000000 / 10), l.tm_gmtoff / 60);
    return widen(out);
}
static std::u16string day(const std::u16string &date) {      // of MM/DD/YYYY or M-D-YYYY
    int m, d, y;
    char out[40];
    if (sscanf(narrow(date.c_str()).c_str(), "%d%*[-/]%d%*[-/]%d", &m, &d, &y) != 3) return {};
    snprintf(out, sizeof out, "%04d%02d%02d000000.000000+000", y, m, d);
    return widen(out);
}

// SMBIOS: its structures as GetSystemFirmwareTable gives them.
struct Structure {
    std::string fields;
    std::vector<std::string> texts;
    template <class T> T get(size_t at) const { T v{}; if (at + sizeof v <= fields.size()) memcpy(&v, fields.data() + at, sizeof v); return v; }
    std::u16string text(size_t at) const { size_t i = get<uint8_t>(at); return i && i <= texts.size() ? widen(texts[i - 1]) : u""; }
};
static std::vector<Structure> firmware(uint8_t type) {
    std::vector<Structure> all;
    DWORD size = program<DWORD>("kernel32.dll", "GetSystemFirmwareTable", DWORD(0x52534D42), DWORD(0), static_cast<void *>(nullptr), DWORD(0));
    Block b(size);
    if (size < 8 || program<DWORD>("kernel32.dll", "GetSystemFirmwareTable", DWORD(0x52534D42), DWORD(0), static_cast<void *>(b.at), size) != size) return all;
    for (size_t at = 8; at + 4 <= size;) {
        uint8_t kind = b.at[at], length = b.at[at + 1];
        if (length < 4 || at + length > size) break;
        Structure s;
        s.fields.assign(reinterpret_cast<char *>(b.at + at), length);
        at += length;
        while (at < size && b.at[at]) { std::string t; while (at < size && b.at[at]) t += char(b.at[at++]); at++; s.texts.push_back(t); }
        at += s.texts.empty() ? 2 : 1;
        if (kind == type) all.push_back(s);
        if (kind == 127) break;
    }
    return all;
}
static Structure first(uint8_t type) { auto all = firmware(type); return all.empty() ? Structure() : all[0]; }

struct Memory { uint64_t total, free, page_total, page_free, virtual_total, virtual_free; };
static Memory memory() {
    Block b(64);
    b.put<DWORD>(0, 64);
    program<BOOL>("kernel32.dll", "GlobalMemoryStatusEx", static_cast<void *>(b.at));
    return { b.get<uint64_t>(8), b.get<uint64_t>(16), b.get<uint64_t>(24), b.get<uint64_t>(32), b.get<uint64_t>(40), b.get<uint64_t>(48) };
}
static uint32_t threads() { Block b(64); program<void>("kernel32.dll", "GetSystemInfo", static_cast<void *>(b.at)); return b.get<uint32_t>(by_width(32, 20)); }
static uint32_t cores() {
    DWORD size = 0;
    program<BOOL>("kernel32.dll", "GetLogicalProcessorInformationEx", int32_t(0), static_cast<void *>(nullptr), mbi::io<DWORD>{ &size });
    Block b(size);
    if (!size || !program<BOOL>("kernel32.dll", "GetLogicalProcessorInformationEx", int32_t(0), static_cast<void *>(b.at), mbi::io<DWORD>{ &size })) return threads();
    uint32_t n = 0;
    for (size_t at = 0; at + 8 <= size;) { uint32_t s = b.get<uint32_t>(at + 4); if (s < 8) break; n += b.get<uint32_t>(at) == 0; at += s; }
    return n ? n : threads();
}

static void operating_system(std::vector<Row> &rows) {
    Memory m = memory();
    Block v(284);
    v.put<DWORD>(0, 284);
    program<int32_t>("ntdll.dll", "RtlGetVersion", static_cast<void *>(v.at));
    std::u16string build = number(v.get<DWORD>(12)), version = number(v.get<DWORD>(4)) + u"." + number(v.get<DWORD>(8)) + u"." + build, caption = u"Microsoft " + registry(VERSION, u"ProductName");
    uint64_t up = program<uint64_t>("kernel32.dll", "GetTickCount64"), installed = 0;
    { Key k(Key::root(HKLM), VERSION); k.number(u"InstallDate", installed); }
    std::u16string windows = registry(VERSION, u"SystemRoot");
    if (windows.empty()) windows = windows_folder();
    int32_t bias = 0;
    { time_t t = time(nullptr); struct tm l; localtime_r(&t, &l); bias = int32_t(l.tm_gmtoff / 60); }
    rows.push_back({
        { u"Name", caption + u"|" + windows + u"|\\Device\\Harddisk0\\Partition1" }, { u"Caption", caption }, { u"Description", u"" }, { u"Version", version }, { u"BuildNumber", build }, { u"BuildType", u"Multiprocessor Free" },
        { u"OSArchitecture", u"64-bit" }, { u"Manufacturer", u"Microsoft Corporation" }, { u"CSName", computer_name() }, { u"CreationClassName", u"Win32_OperatingSystem" }, { u"CSCreationClassName", u"Win32_ComputerSystem" },
        { u"TotalVisibleMemorySize", m.total / 1024 }, { u"FreePhysicalMemory", m.free / 1024 }, { u"TotalVirtualMemorySize", m.page_total / 1024 }, { u"FreeVirtualMemory", m.page_free / 1024 },
        { u"SizeStoredInPagingFiles", (m.page_total - std::min(m.page_total, m.total)) / 1024 }, { u"FreeSpaceInPagingFiles", (m.page_total - std::min(m.page_total, m.total)) / 1024 },
        { u"MaxProcessMemorySize", 137438953344 }, { u"OSType", 18 }, { u"OSProductSuite", v.get<WORD>(280) }, { u"SuiteMask", v.get<WORD>(280) }, { u"ProductType", v.get<BYTE>(282) }, { u"OperatingSystemSKU", 48 },
        { u"ServicePackMajorVersion", v.get<WORD>(276) }, { u"ServicePackMinorVersion", v.get<WORD>(278) }, { u"SystemDirectory", windows + u"\\system32" }, { u"WindowsDirectory", windows }, { u"SystemDrive", windows.substr(0, 2) },
        { u"SystemDevice", u"\\Device\\HarddiskVolume1" }, { u"BootDevice", u"\\Device\\HarddiskVolume1" }, { u"LastBootUpTime", moment(file_time() - up * 10000) }, { u"LocalDateTime", moment(file_time()) },
        { u"InstallDate", installed ? Value(moment((installed + 11644473600) * 10000000)) : Value() }, { u"CurrentTimeZone", bias }, { u"Locale", u"0409" }, { u"OSLanguage", 1033 }, { u"CountryCode", u"1" }, { u"CodeSet", u"1252" },
        { u"MUILanguages", std::vector<Value>{ u"en-US" } }, { u"NumberOfUsers", 1 }, { u"NumberOfLicensedUsers", 0 }, { u"RegisteredUser", user_name() }, { u"Primary", true }, { u"Debug", false }, { u"Distributed", false },
        { u"PortableOperatingSystem", false }, { u"DataExecutionPrevention_Available", true }, { u"DataExecutionPrevention_32BitApplications", true }, { u"DataExecutionPrevention_Drivers", true }, { u"DataExecutionPrevention_SupportPolicy", 2 },
        { u"EncryptionLevel", 256 }, { u"ForegroundApplicationBoost", 2 }, { u"Status", u"OK" },
    });
}
static void computer_system(std::vector<Row> &rows) {
    Structure s = first(1);
    std::u16string me = computer_name();
    rows.push_back({
        { u"Name", me }, { u"Caption", me }, { u"DNSHostName", me }, { u"Description", u"AT/AT COMPATIBLE" }, { u"CreationClassName", u"Win32_ComputerSystem" }, { u"Manufacturer", s.text(4) }, { u"Model", s.text(5) }, { u"SystemFamily", s.text(26) },
        { u"SystemSKUNumber", s.text(25) }, { u"SystemType", u"x64-based PC" }, { u"TotalPhysicalMemory", memory().total }, { u"NumberOfProcessors", 1 }, { u"NumberOfLogicalProcessors", threads() }, { u"UserName", me + u"\\" + user_name() },
        { u"Domain", u"WORKGROUP" }, { u"Workgroup", u"WORKGROUP" }, { u"PartOfDomain", false }, { u"DomainRole", 0 }, { u"PCSystemType", 1 }, { u"PCSystemTypeEx", 1 }, { u"HypervisorPresent", false }, { u"BootupState", u"Normal boot" },
        { u"PrimaryOwnerName", user_name() }, { u"Status", u"OK" }, { u"ThermalState", 3 }, { u"PowerState", 0 }, { u"PowerSupplyState", 3 }, { u"ChassisBootupState", 3 }, { u"DaylightInEffect", false }, { u"BootROMSupported", true },
        { u"BootOptionOnLimit", Value() }, { u"AutomaticManagedPagefile", true }, { u"Roles", std::vector<Value>{ u"LM_Workstation", u"LM_Server", u"NT" } },
    });
}
static void computer_product(std::vector<Row> &rows) {
    Structure s = first(1);
    GUID id = s.get<GUID>(8);
    rows.push_back({ { u"Name", s.text(5) }, { u"Caption", u"Computer System Product" }, { u"Description", u"Computer System Product" }, { u"Vendor", s.text(4) }, { u"Version", s.text(6) }, { u"IdentifyingNumber", s.text(7) },
        { u"UUID", guid_text(id).substr(1, 36) } });
}
static void processor(std::vector<Row> &rows) {
    int n = 0;
    for (auto &s : firmware(4)) {
        std::u16string key = u"HARDWARE\\DESCRIPTION\\System\\CentralProcessor\\0", id = registry(key, u"Identifier"), name = registry(key, u"ProcessorNameString");
        uint64_t mhz = 0;
        { Key k(Key::root(HKLM), key); k.number(u"~MHz", mhz); }
        char sign[20];
        snprintf(sign, sizeof sign, "%08X%08X", s.get<uint32_t>(12), s.get<uint32_t>(8));
        int family = 0, model = 0, step = 0;
        sscanf(narrow(id.c_str()).c_str(), "%*s Family %d Model %d Stepping %d", &family, &model, &step);
        rows.push_back({
            { u"DeviceID", u"CPU" + number(n++) }, { u"Name", name }, { u"Caption", id }, { u"Description", id }, { u"Manufacturer", registry(key, u"VendorIdentifier") }, { u"ProcessorId", widen(sign) }, { u"MaxClockSpeed", mhz },
            { u"CurrentClockSpeed", mhz }, { u"ExtClock", s.get<uint16_t>(18) }, { u"NumberOfCores", cores() }, { u"NumberOfEnabledCore", cores() }, { u"NumberOfLogicalProcessors", threads() }, { u"ThreadCount", threads() }, { u"AddressWidth", 64 },
            { u"DataWidth", 64 }, { u"Architecture", 9 }, { u"Family", s.get<uint8_t>(6) }, { u"Level", family }, { u"Revision", model << 8 | step }, { u"Stepping", number(step) }, { u"ProcessorType", 3 }, { u"SocketDesignation", s.text(4) },
            { u"UpgradeMethod", s.get<uint8_t>(25) }, { u"CpuStatus", 1 }, { u"Availability", 3 }, { u"StatusInfo", 3 }, { u"Role", u"CPU" }, { u"Status", u"OK" }, { u"LoadPercentage", 0 }, { u"CreationClassName", u"Win32_Processor" },
            { u"SystemCreationClassName", u"Win32_ComputerSystem" }, { u"SystemName", computer_name() }, { u"PowerManagementSupported", false }, { u"VirtualizationFirmwareEnabled", false }, { u"VMMonitorModeExtensions", false },
            { u"SecondLevelAddressTranslationExtensions", false }, { u"L2CacheSize", Value() },
        });
    }
}
static void bios(std::vector<Row> &rows) {
    Structure s = first(0), system = first(1);
    std::u16string name = s.text(5);
    rows.push_back({
        { u"Name", name }, { u"Caption", name }, { u"Description", name }, { u"Manufacturer", s.text(4) }, { u"SMBIOSBIOSVersion", name }, { u"Version", s.text(4) + u" - 1" }, { u"BIOSVersion", std::vector<Value>{ s.text(4) + u" - 1", name } },
        { u"ReleaseDate", day(s.text(8)) }, { u"SerialNumber", system.text(7) }, { u"SoftwareElementID", name }, { u"SoftwareElementState", 3 }, { u"TargetOperatingSystem", 0 }, { u"PrimaryBIOS", true }, { u"SMBIOSPresent", true },
        { u"SMBIOSMajorVersion", 2 }, { u"SMBIOSMinorVersion", 8 }, { u"SystemBiosMajorVersion", 1 }, { u"SystemBiosMinorVersion", 0 }, { u"Status", u"OK" },
    });
}
static void base_board(std::vector<Row> &rows) {
    for (auto &s : firmware(2)) rows.push_back({ { u"Tag", u"Base Board" }, { u"Name", u"Base Board" }, { u"Caption", u"Base Board" }, { u"Description", u"Base Board" }, { u"CreationClassName", u"Win32_BaseBoard" }, { u"Manufacturer", s.text(4) },
        { u"Product", s.text(5) }, { u"Version", s.text(6) }, { u"SerialNumber", s.text(7) }, { u"HostingBoard", true }, { u"HotSwappable", false }, { u"PoweredOn", true }, { u"Removable", false }, { u"Replaceable", true },
        { u"RequiresDaughterBoard", false }, { u"Status", u"OK" } });
}
static void enclosure(std::vector<Row> &rows) {
    for (auto &s : firmware(3)) rows.push_back({ { u"Tag", u"System Enclosure 0" }, { u"Name", u"System Enclosure" }, { u"Caption", u"System Enclosure" }, { u"Description", u"System Enclosure" }, { u"CreationClassName", u"Win32_SystemEnclosure" },
        { u"Manufacturer", s.text(4) }, { u"ChassisTypes", std::vector<Value>{ s.get<uint8_t>(5) & 0x7F } }, { u"Version", s.text(6) }, { u"SerialNumber", s.text(7) } });
}
static void physical_memory(std::vector<Row> &rows) {
    int n = 0;
    for (auto &s : firmware(17)) {
        uint16_t size = s.get<uint16_t>(12);
        if (!size) continue;
        uint64_t bytes = size == 0x7FFF ? uint64_t(s.get<uint32_t>(28)) << 20 : uint64_t(size) << 20;
        uint16_t speed = s.get<uint16_t>(21);
        rows.push_back({ { u"Tag", u"Physical Memory " + number(n++) }, { u"Name", u"Physical Memory" }, { u"Caption", u"Physical Memory" }, { u"Description", u"Physical Memory" }, { u"CreationClassName", u"Win32_PhysicalMemory" }, { u"Capacity", bytes },
            { u"DeviceLocator", s.text(16) }, { u"BankLabel", s.text(17) }, { u"Manufacturer", s.text(23) }, { u"PartNumber", s.text(26) }, { u"SerialNumber", s.text(24) }, { u"FormFactor", 0 }, { u"MemoryType", 0 },
            { u"SMBIOSMemoryType", s.get<uint8_t>(18) }, { u"TypeDetail", s.get<uint16_t>(19) }, { u"TotalWidth", s.get<uint16_t>(8) }, { u"DataWidth", s.get<uint16_t>(10) }, { u"Speed", speed ? Value(speed) : Value() },
            { u"ConfiguredClockSpeed", s.get<uint16_t>(32) ? Value(s.get<uint16_t>(32)) : Value() } });
    }
}

struct Adapter { std::u16string name, text, id, key; uint32_t flags; };
static std::vector<Adapter> display_devices(const std::u16string &of) {
    std::vector<Adapter> all;
    for (DWORD i = 0; i < 16; i++) {
        Block b(840);
        b.put<DWORD>(0, 840);
        if (!program<BOOL>("user32.dll", "EnumDisplayDevicesW", mbi::wide{ of.empty() ? nullptr : of.c_str() }, i, static_cast<void *>(b.at), DWORD(0))) break;
        all.push_back({ b.text(4, 32), b.text(68, 128), b.text(328, 128), b.text(584, 128), b.get<uint32_t>(324) });
    }
    return all;
}
struct Mode { uint32_t width = 0, height = 0, bits = 0, hertz = 0; };
static Mode mode_of(const std::u16string &device) {
    Block b(220);
    b.put<WORD>(68, 220);
    if (!program<BOOL>("user32.dll", "EnumDisplaySettingsW", device.c_str(), DWORD(~0u), static_cast<void *>(b.at))) return {};
    return { b.get<uint32_t>(172), b.get<uint32_t>(176), b.get<uint32_t>(168), b.get<uint32_t>(184) };
}
// The devices of the registry's Enum key: the instance's path and its values.
struct Device { std::u16string id, path; };
static std::vector<Device> devices() {
    std::vector<Device> all;
    const std::u16string root = u"SYSTEM\\CurrentControlSet\\Enum";
    Key e(Key::root(HKLM), root);
    for (auto &bus : e.keys()) for (auto &device : Key(Key::root(HKLM), root + u"\\" + bus).keys()) for (auto &one : Key(Key::root(HKLM), root + u"\\" + bus + u"\\" + device).keys()) {
        std::u16string id = bus + u"\\" + device + u"\\" + one;
        all.push_back({ id, root + u"\\" + id });
    }
    return all;
}
static const std::u16string DISPLAY_CLASS = u"SYSTEM\\CurrentControlSet\\Control\\Class\\{4d36e968-e325-11ce-bfc1-08002be10318}\\0000";
static void video_controller(std::vector<Row> &rows) {
    std::vector<std::u16string> seen;
    for (auto &a : display_devices(u"")) {
        // An adapter has a device for each of its displays; the first says what its mode is.
        if (std::find(seen.begin(), seen.end(), a.text) != seen.end()) continue;
        seen.push_back(a.text);
        Mode m = mode_of(a.name);
        std::u16string pnp = a.id;
        for (auto &d : devices()) if (same(registry(d.path, u"DeviceDesc"), a.text)) pnp = d.id;
        uint64_t memory = 0;
        { Key k(Key::root(HKLM), DISPLAY_CLASS); k.number(u"HardwareInformation.qwMemorySize", memory); }
        std::u16string maker = registry(DISPLAY_CLASS, u"ProviderName"), number_ = number(int64_t(rows.size() + 1));
        rows.push_back({
            { u"DeviceID", u"VideoController" + number_ }, { u"Name", a.text }, { u"Caption", a.text }, { u"Description", a.text }, { u"VideoProcessor", a.text }, { u"AdapterCompatibility", maker },
            { u"AdapterRAM", std::min<uint64_t>(memory, 0xFFF00000) }, { u"AdapterDACType", registry(DISPLAY_CLASS, u"HardwareInformation.DacType") }, { u"DriverVersion", registry(DISPLAY_CLASS, u"DriverVersion") },
            { u"DriverDate", day(registry(DISPLAY_CLASS, u"DriverDate")) }, { u"InstalledDisplayDrivers", Value() }, { u"PNPDeviceID", pnp }, { u"CurrentHorizontalResolution", m.width }, { u"CurrentVerticalResolution", m.height },
            { u"CurrentBitsPerPixel", m.bits }, { u"CurrentRefreshRate", m.hertz }, { u"MaxRefreshRate", m.hertz }, { u"MinRefreshRate", m.hertz }, { u"CurrentNumberOfColors", m.bits ? Value(int64_t(1) << std::min(m.bits, 62u)) : Value() },
            { u"CurrentNumberOfColumns", 0 }, { u"CurrentNumberOfRows", 0 }, { u"CurrentScanMode", 4 },
            { u"VideoModeDescription", number(m.width) + u" x " + number(m.height) + u" x " + number(int64_t(1) << std::min(m.bits, 62u)) + u" colors" }, { u"VideoArchitecture", 5 }, { u"VideoMemoryType", 2 }, { u"Availability", 3 },
            { u"ConfigManagerErrorCode", 0 }, { u"ConfigManagerUserConfig", false }, { u"Monochrome", false }, { u"DitherType", 0 }, { u"Status", u"OK" }, { u"CreationClassName", u"Win32_VideoController" },
            { u"SystemCreationClassName", u"Win32_ComputerSystem" }, { u"SystemName", computer_name() },
        });
    }
}
static void desktop_monitor(std::vector<Row> &rows) {
    for (auto &a : display_devices(u"")) {
        if (!(a.flags & 1)) continue;
        Mode m = mode_of(a.name);
        for (auto &d : display_devices(a.name)) rows.push_back({ { u"DeviceID", u"DesktopMonitor" + number(int64_t(rows.size() + 1)) }, { u"Name", d.text }, { u"Caption", d.text }, { u"Description", d.text }, { u"MonitorType", d.text },
            { u"ScreenWidth", m.width }, { u"ScreenHeight", m.height }, { u"PNPDeviceID", d.id }, { u"Availability", 3 }, { u"ConfigManagerErrorCode", 0 }, { u"ConfigManagerUserConfig", false }, { u"Status", u"OK" },
            { u"CreationClassName", u"Win32_DesktopMonitor" }, { u"SystemCreationClassName", u"Win32_ComputerSystem" }, { u"SystemName", computer_name() } });
    }
}

static void disk_drive(std::vector<Row> &rows) {
    HANDLE h = program<HANDLE>("kernel32.dll", "CreateFileW", mbi::wide{ u"\\\\.\\PhysicalDrive0" }, DWORD(0), DWORD(3), static_cast<void *>(nullptr), DWORD(3), DWORD(0), HANDLE{ 0 });
    if (uint32_t(h.value) == 0xFFFFFFFF) return;
    auto ask = [&](DWORD code, Block &in, DWORD in_size, Block &out) {
        Block got(8);
        return program<BOOL>("kernel32.dll", "DeviceIoControl", h, code, static_cast<void *>(in.at), in_size, static_cast<void *>(out.at), DWORD(out.size), static_cast<void *>(got.at), static_cast<void *>(nullptr)) != 0;
    };
    // STORAGE_DEVICE_DESCRIPTOR: its texts by their places. DISK_GEOMETRY_EX: cylinders, tracks, sectors, bytes and the size.
    Block query(12), d(1024), none(8), g(256);
    bool described = ask(0x2D1400, query, 12, d), sized = ask(0x700A0, none, 0, g);
    program<BOOL>("kernel32.dll", "CloseHandle", h);
    auto text = [&](size_t at) { uint32_t p = d.get<uint32_t>(at); std::string t; while (described && p && p < d.size && d.at[p]) t += char(d.at[p++]); while (!t.empty() && t.back() == ' ') t.pop_back(); size_t s = t.find_first_not_of(' '); return widen(s == t.npos ? "" : t.substr(s)); };
    std::u16string vendor = text(12), model = text(16), serial = text(24);
    if (!vendor.empty()) model = vendor + u" " + model;
    uint64_t cylinders = g.get<uint64_t>(0), tracks = g.get<uint32_t>(12), sectors = g.get<uint32_t>(16), bytes = g.get<uint32_t>(20), size = g.get<uint64_t>(24);
    rows.push_back({
        { u"DeviceID", u"\\\\.\\PHYSICALDRIVE0" }, { u"Name", u"\\\\.\\PHYSICALDRIVE0" }, { u"Caption", model }, { u"Model", model }, { u"Description", u"Disk drive" }, { u"Index", 0 }, { u"InterfaceType", u"SCSI" }, { u"MediaType", u"Fixed hard disk media" },
        { u"MediaLoaded", true }, { u"Manufacturer", u"(Standard disk drives)" }, { u"SerialNumber", serial.empty() ? Value() : Value(serial) }, { u"FirmwareRevision", text(20) }, { u"Size", sized ? Value(size) : Value() },
        { u"BytesPerSector", sized ? Value(bytes) : Value() }, { u"SectorsPerTrack", sized ? Value(sectors) : Value() }, { u"TracksPerCylinder", sized ? Value(tracks) : Value() }, { u"TotalCylinders", sized ? Value(cylinders) : Value() },
        { u"TotalHeads", sized ? Value(tracks) : Value() }, { u"TotalSectors", sized ? Value(cylinders * tracks * sectors) : Value() }, { u"TotalTracks", sized ? Value(cylinders * tracks) : Value() }, { u"Partitions", 1 },
        { u"Capabilities", std::vector<Value>{ 3, 4 } }, { u"ConfigManagerErrorCode", 0 }, { u"ConfigManagerUserConfig", false }, { u"Status", u"OK" }, { u"CreationClassName", u"Win32_DiskDrive" }, { u"SystemCreationClassName", u"Win32_ComputerSystem" },
        { u"SystemName", computer_name() },
    });
}
static void logical_disk(std::vector<Row> &rows) {
    DWORD drives = program<DWORD>("kernel32.dll", "GetLogicalDrives");
    for (int i = 0; i < 26; i++) {
        if (!(drives >> i & 1)) continue;
        std::u16string letter = std::u16string(1, char16_t('A' + i)) + u":", root = letter + u"\\";
        DWORD type = program<DWORD>("kernel32.dll", "GetDriveTypeW", root.c_str());
        Block n(1100);
        bool known = program<BOOL>("kernel32.dll", "GetVolumeInformationW", root.c_str(), static_cast<void *>(n.at), DWORD(261), static_cast<void *>(n.at + 1088), static_cast<void *>(n.at + 1092), static_cast<void *>(n.at + 1096), static_cast<void *>(n.at + 524), DWORD(261));
        Block f(24);
        bool sized = program<BOOL>("kernel32.dll", "GetDiskFreeSpaceExW", root.c_str(), static_cast<void *>(f.at), static_cast<void *>(f.at + 8), static_cast<void *>(f.at + 16));
        char serial[12];
        snprintf(serial, sizeof serial, "%08X", n.get<uint32_t>(1088));
        static const char16_t *const kinds[] = { u"Unknown", u"No Root Directory", u"Removable Disk", u"Local Fixed Disk", u"Network Drive", u"CD-ROM Disc", u"RAM Disk" };
        rows.push_back({
            { u"DeviceID", letter }, { u"Name", letter }, { u"Caption", letter }, { u"Description", kinds[std::min(type, 6u)] }, { u"DriveType", type }, { u"MediaType", type == 3 ? 12 : type == 5 ? 11 : 0 },
            { u"FileSystem", known ? Value(n.text(524, 261)) : Value() }, { u"VolumeName", known ? Value(n.text(0, 261)) : Value() }, { u"VolumeSerialNumber", known ? Value(widen(serial)) : Value() },
            { u"MaximumComponentLength", known ? Value(n.get<uint32_t>(1092)) : Value() }, { u"Compressed", known ? Value((n.get<uint32_t>(1096) & 0x8000) != 0) : Value() }, { u"SupportsFileBasedCompression", known ? Value((n.get<uint32_t>(1096) & 0x10) != 0) : Value() },
            { u"Size", sized ? Value(f.get<uint64_t>(8)) : Value() }, { u"FreeSpace", sized ? Value(f.get<uint64_t>(16)) : Value() }, { u"SupportsDiskQuotas", false }, { u"CreationClassName", u"Win32_LogicalDisk" },
            { u"SystemCreationClassName", u"Win32_ComputerSystem" }, { u"SystemName", computer_name() },
        });
    }
}

struct Network { std::u16string name, description, friendly, mac; uint32_t index = 0, type = 0, status = 0, mtu = 0, metric = 0; uint64_t speed = 0; bool dhcp = false; std::vector<std::u16string> addresses, masks, gateways, dns; std::u16string suffix; };
static std::u16string address(const uint8_t *socket) {
    if (!socket) return {};
    uint16_t family = uint16_t(socket[0] | socket[1] << 8);
    char t[64] = {};
    if (family == 2) snprintf(t, sizeof t, "%d.%d.%d.%d", socket[4], socket[5], socket[6], socket[7]);
    else if (family == 23) {
        // The longest run of zeros is left out, as RFC 5952 says.
        uint16_t g[8];
        for (int i = 0; i < 8; i++) g[i] = uint16_t(socket[8 + 2 * i] << 8 | socket[9 + 2 * i]);
        int from = -1, most = 1;
        for (int i = 0; i < 8; i++) { int n = 0; while (i + n < 8 && !g[i + n]) n++; if (n > most) { most = n; from = i; } i += n; }
        std::string s;
        for (int i = 0; i < 8; i++) { if (i == from) { s += i ? ":" : "::"; i += most - 1; continue; } snprintf(t, sizeof t, "%x", g[i]); s += t; if (i < 7) s += ":"; }
        return widen(s);
    }
    return widen(t);
}
static std::vector<Network> networks() {
    std::vector<Network> all;
    DWORD size = 32768;
    for (int turn = 0; turn < 3; turn++) {
        Block b(size), n(4);
        n.put<DWORD>(0, size);
        // With the gateways.
        DWORD e = program<DWORD>("iphlpapi.dll", "GetAdaptersAddresses", DWORD(0), DWORD(0x80), static_cast<void *>(nullptr), static_cast<void *>(b.at), static_cast<void *>(n.at));
        if (e == 111) { size = n.get<DWORD>(0) + 4096; continue; }
        if (e) break;
        for (uint8_t *a = b.at; a; a = static_cast<uint8_t *>(pointer(a + 8))) {
            auto u32 = [&](size_t wide, size_t narrow) { uint32_t v; memcpy(&v, a + by_width(wide, narrow), 4); return v; };
            auto list = [](const uint8_t *from, std::vector<std::u16string> &to) { for (; from; from = static_cast<uint8_t *>(pointer(from + 8))) to.push_back(address(static_cast<uint8_t *>(pointer(from + by_width(16, 12))))); };
            Network w;
            if (auto p = static_cast<const char *>(pointer(a + by_width(16, 12)))) w.name = widen(p);
            w.suffix = wide_at(pointer(a + by_width(56, 32)));
            w.description = wide_at(pointer(a + by_width(64, 36)));
            w.friendly = wide_at(pointer(a + by_width(72, 40)));
            w.index = u32(4, 4); w.type = u32(100, 64); w.status = u32(104, 68); w.mtu = u32(96, 60); w.metric = u32(216, 168);
            w.dhcp = u32(92, 56) & 4;
            uint32_t length = std::min(u32(88, 52), 8u);
            for (uint32_t i = 0; i < length; i++) { char h[8]; snprintf(h, sizeof h, "%s%02X", i ? ":" : "", a[by_width(80, 44) + i]); w.mac += widen(h); }
            memcpy(&w.speed, a + by_width(184, 144), 8);
            for (auto *u = static_cast<uint8_t *>(pointer(a + by_width(24, 16))); u; u = static_cast<uint8_t *>(pointer(u + 8))) {
                auto *s = static_cast<uint8_t *>(pointer(u + by_width(16, 12)));
                if (!s) continue;
                w.addresses.push_back(address(s));
                int bits = u[by_width(56, 44)];
                if (s[0] == 2) { uint32_t m = bits ? ~0u << (32 - std::min(bits, 32)) : 0; char t[20]; snprintf(t, sizeof t, "%u.%u.%u.%u", m >> 24, m >> 16 & 255, m >> 8 & 255, m & 255); w.masks.push_back(widen(t)); }
                else w.masks.push_back(number(bits));
            }
            list(static_cast<uint8_t *>(pointer(a + by_width(48, 28))), w.dns);
            list(static_cast<uint8_t *>(pointer(a + by_width(208, 164))), w.gateways);
            all.push_back(w);
        }
        break;
    }
    return all;
}
static Value texts(const std::vector<std::u16string> &t) { if (t.empty()) return {}; std::vector<Value> v; for (auto &x : t) v.push_back(x); return v; }
static void network_adapter(std::vector<Row> &rows) {
    for (auto &n : networks()) {
        if (n.type == 24) continue;                         // the loopback isn't an adapter
        rows.push_back({ { u"DeviceID", number(n.index) }, { u"Index", n.index }, { u"InterfaceIndex", n.index }, { u"Name", n.description }, { u"Caption", n.description }, { u"Description", n.description }, { u"ProductName", n.description },
            { u"NetConnectionID", n.friendly }, { u"NetConnectionStatus", n.status == 1 ? 2 : 7 }, { u"NetEnabled", n.status == 1 }, { u"GUID", n.name }, { u"MACAddress", n.mac.empty() ? Value() : Value(n.mac) }, { u"AdapterType", u"Ethernet 802.3" },
            { u"AdapterTypeId", 0 }, { u"PhysicalAdapter", !n.mac.empty() }, { u"Speed", n.speed && n.speed != ~0ull ? Value(n.speed) : Value() }, { u"Installed", true }, { u"Availability", 3 }, { u"ConfigManagerErrorCode", 0 }, { u"Status", u"OK" },
            { u"CreationClassName", u"Win32_NetworkAdapter" }, { u"SystemCreationClassName", u"Win32_ComputerSystem" }, { u"SystemName", computer_name() } });
    }
}
static void network_configuration(std::vector<Row> &rows) {
    for (auto &n : networks()) {
        if (n.type == 24) continue;
        rows.push_back({ { u"Index", n.index }, { u"InterfaceIndex", n.index }, { u"Caption", n.description }, { u"Description", n.description }, { u"SettingID", n.name }, { u"MACAddress", n.mac.empty() ? Value() : Value(n.mac) },
            { u"IPEnabled", !n.addresses.empty() }, { u"IPAddress", texts(n.addresses) }, { u"IPSubnet", texts(n.masks) }, { u"DefaultIPGateway", texts(n.gateways) }, { u"DNSServerSearchOrder", texts(n.dns) }, { u"DNSHostName", computer_name() },
            { u"DNSDomain", n.suffix }, { u"DHCPEnabled", n.dhcp }, { u"IPConnectionMetric", n.metric }, { u"MTU", Value() } });
    }
}
static void sound_device(std::vector<Row> &rows) {
    DWORD n = program<DWORD>("winmm.dll", "waveOutGetNumDevs");
    std::vector<std::u16string> seen;
    for (DWORD i = 0; i < n && i < 32; i++) {
        Block b(84);
        if (host->narrow ? program<DWORD>("winmm.dll", "waveOutGetDevCapsW", DWORD(i), static_cast<void *>(b.at), DWORD(84)) : program<DWORD>("winmm.dll", "waveOutGetDevCapsW", uint64_t(i), static_cast<void *>(b.at), DWORD(84))) continue;
        std::u16string name = b.text(8, 32);
        if (std::find(seen.begin(), seen.end(), name) != seen.end()) continue;
        seen.push_back(name);
        std::u16string id = u"ROOT\\MEDIA\\" + number(1000 + i);
        rows.push_back({ { u"DeviceID", id }, { u"PNPDeviceID", id }, { u"Name", name }, { u"Caption", name }, { u"Description", name }, { u"ProductName", name }, { u"Manufacturer", u"MetalSharp" }, { u"ConfigManagerErrorCode", 0 }, { u"ConfigManagerUserConfig", false },
            { u"Status", u"OK" }, { u"StatusInfo", 3 }, { u"CreationClassName", u"Win32_SoundDevice" }, { u"SystemCreationClassName", u"Win32_ComputerSystem" }, { u"SystemName", computer_name() } });
    }
}
static void process(std::vector<Row> &rows) {
    HANDLE h = program<HANDLE>("kernel32.dll", "CreateToolhelp32Snapshot", DWORD(2), DWORD(0));
    if (uint32_t(h.value) == 0xFFFFFFFF) return;
    size_t size = by_width(568, 556);
    Block e(size);
    e.put<DWORD>(0, DWORD(size));
    DWORD me = program<DWORD>("kernel32.dll", "GetCurrentProcessId");
    std::u16string build = registry(VERSION, u"CurrentBuildNumber");
    for (BOOL more = program<BOOL>("kernel32.dll", "Process32FirstW", h, static_cast<void *>(e.at)); more; more = program<BOOL>("kernel32.dll", "Process32NextW", h, static_cast<void *>(e.at))) {
        DWORD id = e.get<DWORD>(8);
        std::u16string name = e.text(by_width(44, 36), 260);
        if (!id) name = u"System Idle Process";
        Value path, line, created, kernel, user, working;
        HANDLE p = id ? program<HANDLE>("kernel32.dll", "OpenProcess", DWORD(0x1000), BOOL(0), id) : HANDLE(0);
        if (p.value) {
            Block t(1040), n(4), times(32);
            n.put<DWORD>(0, 520);
            if (program<BOOL>("kernel32.dll", "QueryFullProcessImageNameW", p, DWORD(0), static_cast<void *>(t.at), static_cast<void *>(n.at))) path = t.text(0, 520);
            if (program<BOOL>("kernel32.dll", "GetProcessTimes", p, static_cast<void *>(times.at), static_cast<void *>(times.at + 8), static_cast<void *>(times.at + 16), static_cast<void *>(times.at + 24))) {
                if (times.get<uint64_t>(0)) created = moment(times.get<uint64_t>(0));
                kernel = times.get<uint64_t>(16); user = times.get<uint64_t>(24);
            }
            // PROCESS_MEMORY_COUNTERS: the working set after its peak.
            Block m(by_width(72, 40));
            m.put<DWORD>(0, DWORD(m.size));
            if (program<BOOL>("kernel32.dll", "K32GetProcessMemoryInfo", p, static_cast<void *>(m.at), DWORD(m.size))) working = host->narrow ? uint64_t(m.get<uint32_t>(12)) : m.get<uint64_t>(16);
            // ProcessCommandLineInformation: a UNICODE_STRING and its text.
            Block c(8192), got(4);
            if (id != me && program<int32_t>("ntdll.dll", "NtQueryInformationProcess", p, DWORD(60), static_cast<void *>(c.at), DWORD(c.size), static_cast<void *>(got.at)) >= 0)
                if (auto text = static_cast<const char16_t *>(pointer(c.at + by_width(8, 4)))) line = std::u16string(text, c.get<uint16_t>(0) / 2);
            program<BOOL>("kernel32.dll", "CloseHandle", p);
        }
        if (id == me) line = wide_at(program<void *>("kernel32.dll", "GetCommandLineW"));
        rows.push_back({
            { u"Handle", number(id) }, { u"ProcessId", id }, { u"Name", name }, { u"Caption", name }, { u"Description", name }, { u"ExecutablePath", path }, { u"CommandLine", line }, { u"ParentProcessId", e.get<DWORD>(by_width(32, 24)) },
            { u"ThreadCount", e.get<DWORD>(by_width(28, 20)) }, { u"Priority", e.get<DWORD>(by_width(36, 28)) }, { u"CreationDate", created }, { u"KernelModeTime", kernel }, { u"UserModeTime", user }, { u"WorkingSetSize", working }, { u"SessionId", 1 },
            { u"CreationClassName", u"Win32_Process" }, { u"CSCreationClassName", u"Win32_ComputerSystem" }, { u"CSName", computer_name() }, { u"OSCreationClassName", u"Win32_OperatingSystem" }, { u"WindowsVersion", u"10.0." + build },
        });
    }
    program<BOOL>("kernel32.dll", "CloseHandle", h);
}
static void service(std::vector<Row> &rows) {
    HANDLE manager = program<HANDLE>("advapi32.dll", "OpenSCManagerW", mbi::wide{ nullptr }, mbi::wide{ nullptr }, DWORD(5));
    if (!manager.value) return;
    size_t entry = by_width(56, 44), words = by_width(16, 8);
    Block b(262144), n(16);
    // Every service, whether it runs or not.
    if (program<BOOL>("advapi32.dll", "EnumServicesStatusExW", manager, int32_t(0), DWORD(0x30), DWORD(3), static_cast<void *>(b.at), DWORD(b.size), static_cast<void *>(n.at), static_cast<void *>(n.at + 4), static_cast<void *>(n.at + 8), mbi::wide{ nullptr })) {
        for (DWORD i = 0; i < n.get<DWORD>(4) && (i + 1) * entry <= b.size; i++) {
            size_t at = i * entry;
            std::u16string name = wide_at(pointer(b.at + at)), shown = wide_at(pointer(b.at + at + by_width(8, 4)));
            uint32_t state = b.get<uint32_t>(at + words + 4), accepts = b.get<uint32_t>(at + words + 8), code = b.get<uint32_t>(at + words + 12), special = b.get<uint32_t>(at + words + 16), id = b.get<uint32_t>(at + words + 28);
            Value path, start, account, about;
            uint32_t type = b.get<uint32_t>(at + words);
            HANDLE s = program<HANDLE>("advapi32.dll", "OpenServiceW", manager, name.c_str(), DWORD(1));
            if (s.value) {
                // QUERY_SERVICE_CONFIGW: type, start, error control, then the path, the group, the tag, what it needs and the account.
                Block c(8192), got(4);
                if (program<BOOL>("advapi32.dll", "QueryServiceConfigW", s, static_cast<void *>(c.at), DWORD(c.size), static_cast<void *>(got.at))) {
                    static const char16_t *const modes[] = { u"Boot", u"System", u"Auto", u"Manual", u"Disabled" };
                    start = modes[std::min(c.get<uint32_t>(4), 4u)];
                    path = wide_at(pointer(c.at + by_width(16, 12)));
                    account = wide_at(pointer(c.at + by_width(48, 28)));
                }
                Block d(8192);
                if (program<BOOL>("advapi32.dll", "QueryServiceConfig2W", s, DWORD(1), static_cast<void *>(d.at), DWORD(d.size), static_cast<void *>(got.at))) if (void *t = pointer(d.at)) about = wide_at(t);
                program<BOOL>("advapi32.dll", "CloseServiceHandle", s);
            }
            static const char16_t *const states[] = { u"Unknown", u"Stopped", u"Start Pending", u"Stop Pending", u"Running", u"Continue Pending", u"Pause Pending", u"Paused" };
            rows.push_back({ { u"Name", name }, { u"DisplayName", shown }, { u"Caption", shown }, { u"Description", about }, { u"State", states[std::min(state, 7u)] }, { u"Started", state == 4 }, { u"StartMode", start }, { u"PathName", path },
                { u"StartName", account }, { u"ProcessId", id }, { u"ServiceType", type & 0x20 ? u"Share Process" : u"Own Process" }, { u"AcceptStop", (accepts & 1) != 0 }, { u"AcceptPause", (accepts & 2) != 0 }, { u"ExitCode", code },
                { u"ServiceSpecificExitCode", special }, { u"ErrorControl", u"Normal" }, { u"DesktopInteract", false }, { u"Status", u"OK" }, { u"CreationClassName", u"Win32_Service" }, { u"SystemCreationClassName", u"Win32_ComputerSystem" },
                { u"SystemName", computer_name() } });
        }
    }
    program<BOOL>("advapi32.dll", "CloseServiceHandle", manager);
}
static void pnp_entity(std::vector<Row> &rows) {
    for (auto &d : devices()) {
        std::u16string name = registry(d.path, u"FriendlyName"), about = registry(d.path, u"DeviceDesc"), service_ = registry(d.path, u"Service");
        if (name.empty()) name = about;
        DWORD kind = 0;
        std::string raw;
        std::vector<Value> hardware;
        if (Key k(Key::root(HKLM), d.path); k.get(u"HardwareID", kind, raw)) {
            std::u16string all(raw.size() / 2, 0);
            memcpy(all.data(), raw.data(), all.size() * 2);
            for (size_t i = 0; i < all.size() && all[i];) { std::u16string one = all.c_str() + i; i += one.size() + 1; hardware.push_back(one); }
        }
        rows.push_back({ { u"DeviceID", d.id }, { u"PNPDeviceID", d.id }, { u"Name", name }, { u"Caption", name }, { u"Description", about }, { u"PNPClass", registry(d.path, u"Class") }, { u"ClassGuid", registry(d.path, u"ClassGUID") },
            { u"HardwareID", hardware.empty() ? Value() : Value(hardware) }, { u"Manufacturer", registry(d.path, u"Mfg") }, { u"Service", service_.empty() ? Value() : Value(service_) }, { u"Present", true }, { u"ConfigManagerErrorCode", 0 },
            { u"ConfigManagerUserConfig", false }, { u"Status", u"OK" }, { u"CreationClassName", u"Win32_PnPEntity" }, { u"SystemCreationClassName", u"Win32_ComputerSystem" }, { u"SystemName", computer_name() } });
    }
}
static void time_zone(std::vector<Row> &rows) {
    Block b(172);
    program<DWORD>("kernel32.dll", "GetTimeZoneInformation", static_cast<void *>(b.at));
    int32_t bias = b.get<int32_t>(0);
    std::u16string standard = b.text(4, 32);
    char t[40];
    snprintf(t, sizeof t, "(UTC%c%02d:%02d) ", bias > 0 ? '-' : '+', std::abs(bias) / 60, std::abs(bias) % 60);
    rows.push_back({ { u"Caption", widen(t) + standard }, { u"Description", widen(t) + standard }, { u"StandardName", standard }, { u"DaylightName", b.text(88, 32) }, { u"Bias", -bias }, { u"StandardBias", b.get<int32_t>(84) }, { u"DaylightBias", b.get<int32_t>(168) },
        { u"StandardYear", b.get<uint16_t>(68) }, { u"StandardMonth", b.get<uint16_t>(70) }, { u"StandardDayOfWeek", b.get<uint16_t>(72) }, { u"StandardDay", b.get<uint16_t>(74) }, { u"StandardHour", b.get<uint16_t>(76) },
        { u"DaylightYear", b.get<uint16_t>(152) }, { u"DaylightMonth", b.get<uint16_t>(154) }, { u"DaylightDayOfWeek", b.get<uint16_t>(156) }, { u"DaylightDay", b.get<uint16_t>(158) }, { u"DaylightHour", b.get<uint16_t>(160) }, { u"SettingID", standard } });
}

// Methods.

static const Property *find_in(const std::vector<Property> &all, const char16_t *name) { for (auto &p : all) if (same(p.name, name)) return &p; return nullptr; }
static void put(std::vector<Property> &all, const char16_t *name, Value v) { for (auto &p : all) if (same(p.name, name)) p.value = std::move(v); }
static HRESULT create_process(const Thing *, const std::vector<Property> &in, std::vector<Property> &out) {
    auto line = find_in(in, u"CommandLine"), folder = find_in(in, u"CurrentDirectory");
    if (!line || line->value.kind != Value::TEXT || line->value.t.empty()) { put(out, u"ReturnValue", 21); return S_OK; }
    DWORD id = 0, e = start_program(u"", line->value.t, folder && folder->value.kind == Value::TEXT ? folder->value.t : u"", &id, nullptr);
    put(out, u"ReturnValue", !e ? 0 : e == 5 ? 2 : e == 2 || e == 3 ? 9 : 8);
    if (!e) put(out, u"ProcessId", id);
    return S_OK;
}
static HRESULT terminate_process(const Thing *of, const std::vector<Property> &in, std::vector<Property> &out) {
    auto reason = find_in(in, u"Reason");
    HANDLE h = program<HANDLE>("kernel32.dll", "OpenProcess", DWORD(1), BOOL(0), DWORD(of->find(u"ProcessId")->value.n));
    uint32_t r = 2;
    if (h.value) { r = program<BOOL>("kernel32.dll", "TerminateProcess", h, uint32_t(reason ? reason->value.n : 0)) ? 0 : 2; program<BOOL>("kernel32.dll", "CloseHandle", h); }
    put(out, u"ReturnValue", r);
    return S_OK;
}
static HRESULT process_owner(const Thing *, const std::vector<Property> &, std::vector<Property> &out) { put(out, u"User", user_name()); put(out, u"Domain", computer_name()); put(out, u"ReturnValue", 0); return S_OK; }
static HRESULT process_owner_sid(const Thing *, const std::vector<Property> &, std::vector<Property> &out) { put(out, u"Sid", user_sid()); put(out, u"ReturnValue", 0); return S_OK; }

// The table. A property is NAME:TYPE, with a star before it if it is of the key.

static std::vector<Property> properties(const char *text) {
    static const std::map<std::string, int32_t> types = { { "s", STRING }, { "b", BOOLEAN }, { "u1", UINT8 }, { "u2", UINT16 }, { "u4", UINT32 }, { "u8", UINT64 }, { "i2", SINT16 }, { "i4", SINT32 }, { "d", DATETIME }, { "o", OBJECT }, { "r4", REAL32 } };
    std::vector<Property> all;
    for (const char *p = text; *p;) {
        while (*p == ' ') p++;
        std::string one;
        while (*p && *p != ' ') one += *p++;
        if (one.empty()) break;
        bool key = one[0] == '*', array = one.ends_with("[]");
        size_t colon = one.find(':');
        all.push_back({ widen(one.substr(key, colon - key)), types.at(one.substr(colon + 1, one.size() - colon - 1 - (array ? 2 : 0))) | (array ? ARRAY : 0), key, {} });
    }
    return all;
}
const std::vector<Class> &classes() {
#define CIM "Caption:s Description:s InstallDate:d Name:s Status:s "
#define DEVICE CIM "Availability:u2 ConfigManagerErrorCode:u4 ConfigManagerUserConfig:b CreationClassName:s *DeviceID:s ErrorCleared:b ErrorDescription:s LastErrorCode:u4 PNPDeviceID:s PowerManagementCapabilities:u2[] PowerManagementSupported:b StatusInfo:u2 " \
    "SystemCreationClassName:s SystemName:s "
    static const std::u16string cim = u"root\\cimv2", centre = u"root\\securitycenter2", old_centre = u"root\\securitycenter";
    static const std::vector<Class> all = {
        { u"Win32_OperatingSystem", u"CIM_OperatingSystem", cim, properties("BootDevice:s BuildNumber:s BuildType:s Caption:s CodeSet:s CountryCode:s CreationClassName:s CSCreationClassName:s CSDVersion:s CSName:s CurrentTimeZone:i2 "
            "DataExecutionPrevention_32BitApplications:b DataExecutionPrevention_Available:b DataExecutionPrevention_Drivers:b DataExecutionPrevention_SupportPolicy:u1 Debug:b Description:s Distributed:b EncryptionLevel:u4 ForegroundApplicationBoost:u1 "
            "FreePhysicalMemory:u8 FreeSpaceInPagingFiles:u8 FreeVirtualMemory:u8 InstallDate:d LargeSystemCache:u4 LastBootUpTime:d LocalDateTime:d Locale:s Manufacturer:s MaxNumberOfProcesses:u4 MaxProcessMemorySize:u8 MUILanguages:s[] *Name:s "
            "NumberOfLicensedUsers:u4 NumberOfProcesses:u4 NumberOfUsers:u4 OperatingSystemSKU:u4 Organization:s OSArchitecture:s OSLanguage:u4 OSProductSuite:u4 OSType:u2 OtherTypeDescription:s PAEEnabled:b PlusProductID:s PlusVersionNumber:s "
            "PortableOperatingSystem:b Primary:b ProductType:u4 RegisteredUser:s SerialNumber:s ServicePackMajorVersion:u2 ServicePackMinorVersion:u2 SizeStoredInPagingFiles:u8 Status:s SuiteMask:u4 SystemDevice:s SystemDirectory:s SystemDrive:s "
            "TotalSwapSpaceSize:u8 TotalVirtualMemorySize:u8 TotalVisibleMemorySize:u8 Version:s WindowsDirectory:s"), operating_system, {}, true },
        { u"Win32_ComputerSystem", u"CIM_UnitaryComputerSystem", cim, properties("AdminPasswordStatus:u2 AutomaticManagedPagefile:b AutomaticResetBootOption:b AutomaticResetCapability:b BootOptionOnLimit:u2 BootOptionOnWatchDog:u2 BootROMSupported:b BootupState:s "
            "Caption:s ChassisBootupState:u2 ChassisSKUNumber:s CreationClassName:s CurrentTimeZone:i2 DaylightInEffect:b Description:s DNSHostName:s Domain:s DomainRole:u2 EnableDaylightSavingsTime:b FrontPanelResetStatus:u2 HypervisorPresent:b "
            "InfraredSupported:b InstallDate:d KeyboardPasswordStatus:u2 LastLoadInfo:s Manufacturer:s Model:s *Name:s NameFormat:s NetworkServerModeEnabled:b NumberOfLogicalProcessors:u4 NumberOfProcessors:u4 PartOfDomain:b PCSystemType:u2 PCSystemTypeEx:u2 "
            "PowerOnPasswordStatus:u2 PowerState:u2 PowerSupplyState:u2 PrimaryOwnerContact:s PrimaryOwnerName:s ResetCapability:u2 Roles:s[] Status:s SystemFamily:s SystemSKUNumber:s SystemType:s ThermalState:u2 TotalPhysicalMemory:u8 UserName:s "
            "WakeUpType:u2 Workgroup:s"), computer_system, {} },
        { u"Win32_ComputerSystemProduct", u"CIM_Product", cim, properties("Caption:s Description:s *IdentifyingNumber:s *Name:s SKUNumber:s UUID:s Vendor:s *Version:s"), computer_product, {} },
        { u"Win32_Processor", u"CIM_Processor", cim, properties(DEVICE "AddressWidth:u2 Architecture:u2 AssetTag:s Characteristics:u4 CpuStatus:u2 CurrentClockSpeed:u4 CurrentVoltage:u2 DataWidth:u2 ExtClock:u4 Family:u2 L2CacheSize:u4 L2CacheSpeed:u4 "
            "L3CacheSize:u4 L3CacheSpeed:u4 Level:u2 LoadPercentage:u2 Manufacturer:s MaxClockSpeed:u4 NumberOfCores:u4 NumberOfEnabledCore:u4 NumberOfLogicalProcessors:u4 OtherFamilyDescription:s PartNumber:s ProcessorId:s ProcessorType:u2 Revision:u2 Role:s "
            "SecondLevelAddressTranslationExtensions:b SerialNumber:s SocketDesignation:s Stepping:s ThreadCount:u4 UniqueId:s UpgradeMethod:u2 Version:s VirtualizationFirmwareEnabled:b VMMonitorModeExtensions:b VoltageCaps:u4"), processor, {} },
        { u"Win32_VideoController", u"CIM_PCVideoController", cim, properties(DEVICE "AcceleratorCapabilities:u2[] AdapterCompatibility:s AdapterDACType:s AdapterRAM:u4 CapabilityDescriptions:s[] ColorTableEntries:u4 CurrentBitsPerPixel:u4 "
            "CurrentHorizontalResolution:u4 CurrentNumberOfColors:u8 CurrentNumberOfColumns:u4 CurrentNumberOfRows:u4 CurrentRefreshRate:u4 CurrentScanMode:u2 CurrentVerticalResolution:u4 DeviceSpecificPens:u4 DitherType:u4 DriverDate:d DriverVersion:s "
            "ICMIntent:u4 ICMMethod:u4 InfFilename:s InfSection:s InstalledDisplayDrivers:s MaxMemorySupported:u4 MaxNumberControlled:u4 MaxRefreshRate:u4 MinRefreshRate:u4 Monochrome:b NumberOfColorPlanes:u2 NumberOfVideoPages:u4 ProtocolSupported:u2 "
            "ReservedSystemPaletteEntries:u4 SpecificationVersion:u4 SystemPaletteEntries:u4 TimeOfLastReset:d VideoArchitecture:u2 VideoMemoryType:u2 VideoMode:u2 VideoModeDescription:s VideoProcessor:s"), video_controller, {} },
        { u"Win32_BIOS", u"CIM_BIOSElement", cim, properties("BiosCharacteristics:u2[] BIOSVersion:s[] BuildNumber:s Caption:s CodeSet:s CurrentLanguage:s Description:s EmbeddedControllerMajorVersion:u1 EmbeddedControllerMinorVersion:u1 IdentificationCode:s "
            "InstallableLanguages:u2 InstallDate:d LanguageEdition:s ListOfLanguages:s[] Manufacturer:s *Name:s OtherTargetOS:s PrimaryBIOS:b ReleaseDate:d SerialNumber:s SMBIOSBIOSVersion:s SMBIOSMajorVersion:u2 SMBIOSMinorVersion:u2 SMBIOSPresent:b "
            "*SoftwareElementID:s *SoftwareElementState:u2 Status:s SystemBiosMajorVersion:u1 SystemBiosMinorVersion:u1 *TargetOperatingSystem:u2 *Version:s"), bios, {} },
        { u"Win32_BaseBoard", u"CIM_Card", cim, properties(CIM "ConfigOptions:s[] CreationClassName:s Depth:r4 HostingBoard:b HotSwappable:b Manufacturer:s Model:s OtherIdentifyingInfo:s PartNumber:s PoweredOn:b Product:s Removable:b Replaceable:b "
            "RequirementsDescription:s RequiresDaughterBoard:b SerialNumber:s SKU:s SlotLayout:s SpecialRequirements:b *Tag:s Version:s"), base_board, {} },
        { u"Win32_SystemEnclosure", u"CIM_Chassis", cim, properties(CIM "ChassisTypes:u2[] CreationClassName:s LockPresent:b Manufacturer:s Model:s PartNumber:s SecurityStatus:u2 SerialNumber:s SKU:s SMBIOSAssetTag:s *Tag:s Version:s"), enclosure, {} },
        { u"Win32_PhysicalMemory", u"CIM_PhysicalMemory", cim, properties(CIM "Attributes:u4 BankLabel:s Capacity:u8 ConfiguredClockSpeed:u4 ConfiguredVoltage:u4 CreationClassName:s DataWidth:u2 DeviceLocator:s FormFactor:u2 HotSwappable:b InterleaveDataDepth:u2 "
            "InterleavePosition:u4 Manufacturer:s MaxVoltage:u4 MemoryType:u2 MinVoltage:u4 Model:s OtherIdentifyingInfo:s PartNumber:s PositionInRow:u4 PoweredOn:b Removable:b Replaceable:b SerialNumber:s SKU:s SMBIOSMemoryType:u4 Speed:u4 *Tag:s TotalWidth:u2 "
            "TypeDetail:u2 Version:s"), physical_memory, {} },
        { u"Win32_DiskDrive", u"CIM_DiskDrive", cim, properties(DEVICE "BytesPerSector:u4 Capabilities:u2[] CapabilityDescriptions:s[] CompressionMethod:s DefaultBlockSize:u8 ErrorMethodology:s FirmwareRevision:s Index:u4 InterfaceType:s Manufacturer:s "
            "MaxBlockSize:u8 MaxMediaSize:u8 MediaLoaded:b MediaType:s MinBlockSize:u8 Model:s NeedsCleaning:b NumberOfMediaSupported:u4 Partitions:u4 SCSIBus:u4 SCSILogicalUnit:u2 SCSIPort:u2 SCSITargetId:u2 SectorsPerTrack:u4 SerialNumber:s Signature:u4 Size:u8 "
            "TotalCylinders:u8 TotalHeads:u4 TotalSectors:u8 TotalTracks:u8 TracksPerCylinder:u4"), disk_drive, {} },
        { u"Win32_LogicalDisk", u"CIM_LogicalDisk", cim, properties(DEVICE "Access:u2 BlockSize:u8 Compressed:b DriveType:u4 ErrorMethodology:s FileSystem:s FreeSpace:u8 MaximumComponentLength:u4 MediaType:u4 NumberOfBlocks:u8 ProviderName:s Purpose:s "
            "QuotasDisabled:b QuotasIncomplete:b QuotasRebuilding:b Size:u8 SupportsDiskQuotas:b SupportsFileBasedCompression:b VolumeDirty:b VolumeName:s VolumeSerialNumber:s"), logical_disk, {} },
        { u"Win32_NetworkAdapter", u"CIM_NetworkAdapter", cim, properties(DEVICE "AdapterType:s AdapterTypeId:u2 AutoSense:b GUID:s Index:u4 Installed:b InterfaceIndex:u4 MACAddress:s Manufacturer:s MaxNumberControlled:u4 MaxSpeed:u8 NetConnectionID:s "
            "NetConnectionStatus:u2 NetEnabled:b NetworkAddresses:s[] PermanentAddress:s PhysicalAdapter:b ProductName:s ServiceName:s Speed:u8 TimeOfLastReset:d"), network_adapter, {} },
        { u"Win32_NetworkAdapterConfiguration", u"CIM_Setting", cim, properties("Caption:s Description:s SettingID:s DatabasePath:s DefaultIPGateway:s[] DefaultTTL:u1 DHCPEnabled:b DHCPLeaseExpires:d DHCPLeaseObtained:d DHCPServer:s DNSDomain:s "
            "DNSDomainSuffixSearchOrder:s[] DNSEnabledForWINSResolution:b DNSHostName:s DNSServerSearchOrder:s[] DomainDNSRegistrationEnabled:b FullDNSRegistrationEnabled:b GatewayCostMetric:u2[] *Index:u4 InterfaceIndex:u4 IPAddress:s[] IPConnectionMetric:u4 "
            "IPEnabled:b IPFilterSecurityEnabled:b IPSubnet:s[] MACAddress:s MTU:u4 ServiceName:s TcpipNetbiosOptions:u4 WINSPrimaryServer:s WINSSecondaryServer:s"), network_configuration, {} },
        { u"Win32_SoundDevice", u"CIM_LogicalDevice", cim, properties(DEVICE "DMABufferSize:u2 Manufacturer:s MPU401Address:u4 ProductName:s"), sound_device, {} },
        { u"Win32_Process", u"CIM_Process", cim, properties("Caption:s CommandLine:s CreationClassName:s CreationDate:d CSCreationClassName:s CSName:s Description:s ExecutablePath:s ExecutionState:u2 *Handle:s HandleCount:u4 InstallDate:d KernelModeTime:u8 "
            "MaximumWorkingSetSize:u4 MinimumWorkingSetSize:u4 Name:s OSCreationClassName:s OSName:s OtherOperationCount:u8 OtherTransferCount:u8 PageFaults:u4 PageFileUsage:u4 ParentProcessId:u4 PeakPageFileUsage:u4 PeakVirtualSize:u8 PeakWorkingSetSize:u4 "
            "Priority:u4 PrivatePageCount:u8 ProcessId:u4 QuotaNonPagedPoolUsage:u4 QuotaPagedPoolUsage:u4 ReadOperationCount:u8 ReadTransferCount:u8 SessionId:u4 Status:s TerminationDate:d ThreadCount:u4 UserModeTime:u8 VirtualSize:u8 WindowsVersion:s "
            "WorkingSetSize:u8 WriteOperationCount:u8 WriteTransferCount:u8"), process, {
                { u"Create", properties("CommandLine:s CurrentDirectory:s ProcessStartupInformation:o"), properties("ProcessId:u4 ReturnValue:u4"), create_process, true },
                { u"Terminate", properties("Reason:u4"), properties("ReturnValue:u4"), terminate_process, false },
                { u"GetOwner", {}, properties("User:s Domain:s ReturnValue:u4"), process_owner, false },
                { u"GetOwnerSid", {}, properties("Sid:s ReturnValue:u4"), process_owner_sid, false } } },
        { u"Win32_Service", u"Win32_BaseService", cim, properties("Caption:s Description:s InstallDate:d *Name:s Status:s "
            "AcceptPause:b AcceptStop:b CheckPoint:u4 CreationClassName:s DelayedAutoStart:b DesktopInteract:b DisplayName:s ErrorControl:s ExitCode:u4 PathName:s ProcessId:u4 ServiceSpecificExitCode:u4 "
            "ServiceType:s Started:b StartMode:s StartName:s State:s SystemCreationClassName:s SystemName:s TagId:u4 WaitHint:u4"), service, {} },
        { u"Win32_PnPEntity", u"CIM_LogicalDevice", cim, properties(DEVICE "ClassGuid:s CompatibleID:s[] HardwareID:s[] Manufacturer:s PNPClass:s Present:b Service:s"), pnp_entity, {} },
        { u"Win32_DesktopMonitor", u"CIM_DesktopMonitor", cim, properties(DEVICE "Bandwidth:u4 DisplayType:u2 IsLocked:b MonitorManufacturer:s MonitorType:s PixelsPerXLogicalInch:u4 PixelsPerYLogicalInch:u4 ScreenHeight:u4 ScreenWidth:u4"), desktop_monitor, {} },
        { u"Win32_TimeZone", u"CIM_Setting", cim, properties("Bias:i4 Caption:s DaylightBias:i4 DaylightDay:u4 DaylightDayOfWeek:u1 DaylightHour:u4 DaylightMillisecond:u4 DaylightMinute:u4 DaylightMonth:u4 DaylightName:s DaylightSecond:u4 DaylightYear:u4 "
            "Description:s SettingID:s StandardBias:u4 StandardDay:u4 StandardDayOfWeek:u1 StandardHour:u4 StandardMillisecond:u4 StandardMinute:u4 StandardMonth:u4 *StandardName:s StandardSecond:u4 StandardYear:u4"), time_zone, {} },
        // Those that have no instances here.
        { u"Win32_QuickFixEngineering", u"CIM_LogicalElement", cim, properties(CIM "CSName:s FixComments:s *HotFixID:s InstalledBy:s InstalledOn:s *ServicePackInEffect:s"), nullptr, {} },
        { u"Win32_ProcessStartup", u"Win32_MethodParameterClass", cim, properties("CreateFlags:u4 EnvironmentVariables:s[] ErrorMode:u2 FillAttribute:u4 PriorityClass:u4 ShowWindow:u2 Title:s WinstationDesktop:s X:u4 XCountChars:u4 XSize:u4 Y:u4 YCountChars:u4 "
            "YSize:u4"), nullptr, {} },
        { u"Win32_Battery", u"CIM_Battery", cim, properties(DEVICE "BatteryStatus:u2 Chemistry:u2 DesignCapacity:u4 EstimatedChargeRemaining:u2 EstimatedRunTime:u4"), nullptr, {} },
        { u"AntiVirusProduct", u"", centre, properties("displayName:s *instanceGuid:s pathToSignedProductExe:s pathToSignedReportingExe:s productState:u4 timestamp:s"), nullptr, {} },
        { u"AntiSpywareProduct", u"", centre, properties("displayName:s *instanceGuid:s pathToSignedProductExe:s pathToSignedReportingExe:s productState:u4 timestamp:s"), nullptr, {} },
        { u"FirewallProduct", u"", centre, properties("displayName:s *instanceGuid:s pathToSignedProductExe:s pathToSignedReportingExe:s productState:u4 timestamp:s"), nullptr, {} },
        { u"AntiVirusProduct", u"", old_centre, properties("companyName:s displayName:s *instanceGuid:s onAccessScanningEnabled:b productUptoDate:b versionNumber:s"), nullptr, {} },
    };
#undef CIM
#undef DEVICE
    return all;
}

} // namespace wmi
