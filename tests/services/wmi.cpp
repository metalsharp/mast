// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// WMI: what each class says beside what the functions of Windows tell this program, queries, methods, the forms without
// waiting, and scripts' objects.
#include "check.h"
#include <wbemidl.h>
#include <tlhelp32.h>
#include <iphlpapi.h>
#include <mmsystem.h>
#include <map>
#include <vector>
struct Thing { IWbemClassObject *o = nullptr; ~Thing() { if (o) o->Release(); } };
static IWbemServices *cim;
static std::wstring get(IWbemClassObject *o, const wchar_t *name) {
    Var v, t;
    if (FAILED(o->Get(name, 0, &v, nullptr, nullptr))) return L"(no property)";
    if (v.vt == VT_NULL) return L"(null)";
    if (v.vt & VT_ARRAY) {
        std::wstring all;
        LONG low, high;
        SafeArrayGetLBound(v.parray, 1, &low); SafeArrayGetUBound(v.parray, 1, &high);
        for (LONG i = low; i <= high; i++) { if ((v.vt & VT_TYPEMASK) == VT_BSTR) { Bstr b; SafeArrayGetElement(v.parray, &i, &b); all += (i > low ? L"," : L"") + std::wstring(b.b); } else { long n = 0; SafeArrayGetElement(v.parray, &i, &n); all += (i > low ? L"," : L"") + std::to_wstring(n); } }
        return all;
    }
    VariantChangeType(&t, &v, VARIANT_ALPHABOOL, VT_BSTR);
    return t.vt == VT_BSTR && t.bstrVal ? t.bstrVal : L"";
}
static std::vector<IWbemClassObject *> ask(const wchar_t *query, HRESULT wanted = S_OK, IWbemServices *of = nullptr) {
    std::vector<IWbemClassObject *> all;
    IEnumWbemClassObject *e = nullptr;
    HRESULT r = (of ? of : cim)->ExecQuery(Bstr(L"WQL"), Bstr(query), WBEM_FLAG_FORWARD_ONLY | WBEM_FLAG_RETURN_IMMEDIATELY, nullptr, &e);
    char what[300];
    snprintf(what, sizeof what, "ExecQuery %ls", query);
    if (!ok(r, what)) return all;
    CoSetProxyBlanket(e, RPC_C_AUTHN_WINNT, RPC_C_AUTHZ_NONE, nullptr, RPC_C_AUTHN_LEVEL_CALL, RPC_C_IMP_LEVEL_IMPERSONATE, nullptr, EOAC_NONE);
    for (;;) {
        IWbemClassObject *o = nullptr;
        ULONG n = 0;
        r = e->Next(WBEM_INFINITE, 1, &o, &n);
        if (r != S_OK || !n) break;
        all.push_back(o);
    }
    is(r, wanted == S_OK ? HRESULT(WBEM_S_FALSE) : wanted, what);
    // At the end, what the program has in its variable stays: many release their last object after the loop. It may be nothing, too.
    IWbemClassObject *stays = all.empty() ? reinterpret_cast<IWbemClassObject *>(size_t(0x7FF8)) : all.back(), *was = stays;
    ULONG none = 7;
    HRESULT again = e->Next(WBEM_INFINITE, 1, &stays, &none);
    if (wanted == S_OK && (again != HRESULT(WBEM_S_FALSE) || none || stays != was)) ok(E_FAIL, "Next at the end leaves the program's variable");
    e->Release();
    return all;
}
static void drop(std::vector<IWbemClassObject *> &all) { for (auto o : all) o->Release(); all.clear(); }
static void same_text(IWbemClassObject *o, const wchar_t *name, const std::wstring &wanted) { char w[80]; snprintf(w, sizeof w, "%ls", name); text(get(o, name).c_str(), wanted.c_str(), w); }
static std::wstring key(const wchar_t *path, const wchar_t *name) { wchar_t t[400] = L""; DWORD n = sizeof t; RegGetValueW(HKEY_LOCAL_MACHINE, path, name, RRF_RT_REG_SZ, nullptr, t, &n); return t; }
static std::map<int, std::vector<std::string>> firmware() {
    std::map<int, std::vector<std::string>> all;            // each kind's texts
    std::vector<BYTE> b(GetSystemFirmwareTable(0x52534D42, 0, nullptr, 0));
    if (b.empty()) return all;
    GetSystemFirmwareTable(0x52534D42, 0, b.data(), DWORD(b.size()));
    for (size_t at = 8; at + 4 < b.size();) {
        int kind = b[at];
        at += b[at + 1];
        std::vector<std::string> t;
        while (at < b.size() && b[at]) { t.push_back(reinterpret_cast<char *>(&b[at])); at += t.back().size() + 1; }
        at += t.empty() ? 2 : 1;
        all.try_emplace(kind, t);
    }
    return all;
}
static std::wstring wide(const std::string &t) { return std::wstring(t.begin(), t.end()); }

static void machine() {
    auto os = ask(L"SELECT * FROM Win32_OperatingSystem");
    if (number(os.size(), 1, "one operating system")) {
        auto o = os[0];
        OSVERSIONINFOEXW v = { sizeof v };
        reinterpret_cast<LONG(WINAPI *)(void *)>(reinterpret_cast<void *>(GetProcAddress(GetModuleHandleW(L"ntdll"), "RtlGetVersion")))(&v);
        same_text(o, L"Version", std::to_wstring(v.dwMajorVersion) + L"." + std::to_wstring(v.dwMinorVersion) + L"." + std::to_wstring(v.dwBuildNumber));
        same_text(o, L"BuildNumber", std::to_wstring(v.dwBuildNumber));
        same_text(o, L"Caption", L"Microsoft " + key(L"SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion", L"ProductName"));
        same_text(o, L"OSArchitecture", L"64-bit");
        wchar_t t[MAX_PATH];
        GetWindowsDirectoryW(t, MAX_PATH);
        check(!_wcsicmp(get(o, L"WindowsDirectory").c_str(), t), "WindowsDirectory");
        MEMORYSTATUSEX m = { sizeof m };
        GlobalMemoryStatusEx(&m);
        same_text(o, L"TotalVisibleMemorySize", std::to_wstring(m.ullTotalPhys / 1024));
        check(get(o, L"LastBootUpTime").size() == 25, "a date has 25 characters");
        SYSTEMTIME now;
        GetLocalTime(&now);
        wchar_t day[20];
        swprintf(day, 20, L"%04d%02d", now.wYear, now.wMonth);
        check(get(o, L"LocalDateTime").substr(0, 6) == day, "LocalDateTime");
        VARIANT raw;
        CIMTYPE type = 0;
        ok(o->Get(L"TotalVisibleMemorySize", 0, &raw, &type, nullptr), "Get with its type");
        number(type, CIM_UINT64, "uint64"); number(raw.vt, VT_BSTR, "a uint64 is text"); VariantClear(&raw);
        ok(o->Get(L"BuildNumber", 0, &raw, &type, nullptr), "Get"); number(type, CIM_STRING, "string"); VariantClear(&raw);
        ok(o->Get(L"OSLanguage", 0, &raw, &type, nullptr), "Get"); number(type, CIM_UINT32, "uint32"); number(raw.vt, VT_I4, "a uint32 is an I4"); VariantClear(&raw);
        is(o->Get(L"Nothing", 0, &raw, nullptr, nullptr), WBEM_E_NOT_FOUND, "no such property");
        same_text(o, L"__CLASS", L"Win32_OperatingSystem"); same_text(o, L"__RELPATH", L"Win32_OperatingSystem=@");
    }
    drop(os);
    wchar_t me[64], user[64];
    DWORD n = 64;
    GetComputerNameW(me, &n);
    n = 64;
    GetUserNameW(user, &n);
    auto f = firmware();
    SYSTEM_INFO s;
    GetNativeSystemInfo(&s);
    auto cs = ask(L"SELECT Name, Manufacturer, Model, TotalPhysicalMemory, NumberOfLogicalProcessors, UserName FROM Win32_ComputerSystem");
    if (number(cs.size(), 1, "one computer")) {
        auto o = cs[0];
        MEMORYSTATUSEX m = { sizeof m };
        GlobalMemoryStatusEx(&m);
        same_text(o, L"Name", me); same_text(o, L"UserName", std::wstring(me) + L"\\" + user); same_text(o, L"TotalPhysicalMemory", std::to_wstring(m.ullTotalPhys));
        same_text(o, L"Manufacturer", wide(f[1].at(0))); same_text(o, L"Model", wide(f[1].at(1)));
        check(get(o, L"Domain") == L"(no property)", "what wasn't chosen isn't there");
        // Its properties, one after another.
        ok(o->BeginEnumeration(WBEM_FLAG_NONSYSTEM_ONLY), "BeginEnumeration");
        int count = 0;
        for (;;) { Bstr name; Var v; if (o->Next(0, &name, &v, nullptr, nullptr) != WBEM_S_NO_ERROR) break; count++; }
        ok(o->EndEnumeration(), "EndEnumeration");
        number(count, 6, "the six that were chosen");
    }
    drop(cs);
    const wchar_t *cpu = L"HARDWARE\\DESCRIPTION\\System\\CentralProcessor\\0";
    auto p = ask(L"SELECT * FROM Win32_Processor");
    if (number(p.size(), 1, "one processor")) {
        DWORD mhz = 0, size = 4;
        RegGetValueW(HKEY_LOCAL_MACHINE, cpu, L"~MHz", RRF_RT_REG_DWORD, nullptr, &mhz, &size);
        same_text(p[0], L"Name", key(cpu, L"ProcessorNameString")); same_text(p[0], L"Manufacturer", key(cpu, L"VendorIdentifier")); same_text(p[0], L"MaxClockSpeed", std::to_wstring(mhz));
        same_text(p[0], L"NumberOfLogicalProcessors", std::to_wstring(s.dwNumberOfProcessors)); same_text(p[0], L"AddressWidth", L"64");
        int cores = _wtoi(get(p[0], L"NumberOfCores").c_str());
        check(cores > 0 && cores <= int(s.dwNumberOfProcessors), "NumberOfCores");
        number(get(p[0], L"ProcessorId").size(), 16, "ProcessorId");
    }
    drop(p);
    auto b = ask(L"SELECT * FROM Win32_BIOS");
    if (number(b.size(), 1, "one BIOS")) { same_text(b[0], L"Manufacturer", wide(f[0].at(0))); same_text(b[0], L"SMBIOSBIOSVersion", wide(f[0].at(1))); check(get(b[0], L"ReleaseDate").size() == 25, "ReleaseDate"); }
    drop(b);
    b = ask(L"SELECT * FROM Win32_BaseBoard");
    if (number(b.size(), 1, "one board")) { same_text(b[0], L"Manufacturer", wide(f[2].at(0))); same_text(b[0], L"Product", wide(f[2].at(1))); }
    drop(b);
    b = ask(L"SELECT UUID, Vendor FROM Win32_ComputerSystemProduct");
    if (number(b.size(), 1, "one product")) { number(get(b[0], L"UUID").size(), 36, "UUID"); same_text(b[0], L"Vendor", wide(f[1].at(0))); }
    drop(b);
    b = ask(L"SELECT Capacity FROM Win32_PhysicalMemory");
    check(!b.empty(), "physical memory");
    unsigned long long total = 0, installed = 0;
    for (auto o : b) total += _wcstoui64(get(o, L"Capacity").c_str(), nullptr, 10);
    GetPhysicallyInstalledSystemMemory(&installed);
    number(total, installed * 1024, "Capacity is what is installed");
    drop(b);
}
static void devices() {
    DISPLAY_DEVICEW d = { sizeof d };
    EnumDisplayDevicesW(nullptr, 0, &d, 0);
    DEVMODEW m = {};
    m.dmSize = sizeof m;
    EnumDisplaySettingsW(d.DeviceName, ENUM_CURRENT_SETTINGS, &m);
    auto all = ask(L"SELECT * FROM Win32_VideoController");
    if (check(!all.empty(), "a video controller")) {
        const wchar_t *k = L"SYSTEM\\CurrentControlSet\\Control\\Class\\{4d36e968-e325-11ce-bfc1-08002be10318}\\0000";
        same_text(all[0], L"Name", d.DeviceString); same_text(all[0], L"DriverVersion", key(k, L"DriverVersion"));
        same_text(all[0], L"CurrentHorizontalResolution", std::to_wstring(m.dmPelsWidth)); same_text(all[0], L"CurrentVerticalResolution", std::to_wstring(m.dmPelsHeight)); same_text(all[0], L"CurrentRefreshRate", std::to_wstring(m.dmDisplayFrequency));
        check(get(all[0], L"PNPDeviceID").starts_with(L"PCI\\VEN_"), "PNPDeviceID");
        check(get(all[0], L"AdapterRAM") != L"(null)" && get(all[0], L"AdapterRAM") != L"0", "AdapterRAM");
        // The same device among all the devices.
        std::wstring q = get(all[0], L"PNPDeviceID"), escaped;
        for (auto c : q) { if (c == '\\') escaped += c; escaped += c; }
        auto one = ask((L"SELECT * FROM Win32_PnPEntity WHERE DeviceID = '" + escaped + L"'").c_str());
        if (number(one.size(), 1, "the device by its id")) { same_text(one[0], L"Name", d.DeviceString); check(get(one[0], L"HardwareID").find(L"VEN_") != std::wstring::npos, "HardwareID"); }
        drop(one);
    }
    drop(all);
    all = ask(L"SELECT * FROM Win32_DesktopMonitor");
    check(!all.empty(), "a monitor");
    drop(all);
    all = ask(L"SELECT * FROM Win32_LogicalDisk WHERE DriveType = 3");
    unsigned fixed = 0;
    for (int i = 0; i < 26; i++) { wchar_t root[] = { wchar_t('A' + i), ':', '\\', 0 }; fixed += GetLogicalDrives() >> i & 1 && GetDriveTypeW(root) == DRIVE_FIXED; }
    number(all.size(), fixed, "the fixed drives");
    for (auto o : all) if (get(o, L"DeviceID") == L"C:") {
        wchar_t name[MAX_PATH], system[MAX_PATH], t[16];
        DWORD serial;
        GetVolumeInformationW(L"C:\\", name, MAX_PATH, &serial, nullptr, nullptr, system, MAX_PATH);
        swprintf(t, 16, L"%08lX", serial);
        ULARGE_INTEGER size;
        GetDiskFreeSpaceExW(L"C:\\", nullptr, &size, nullptr);
        same_text(o, L"VolumeSerialNumber", t); same_text(o, L"FileSystem", system); same_text(o, L"VolumeName", name); same_text(o, L"Size", std::to_wstring(size.QuadPart));
    }
    drop(all);
    all = ask(L"SELECT * FROM Win32_DiskDrive");
    if (number(all.size(), 1, "one disk")) { check(!get(all[0], L"Model").empty() && get(all[0], L"Model") != L"(null)", "Model"); check(_wcstoui64(get(all[0], L"Size").c_str(), nullptr, 10) > 1000000000, "the disk's size"); }
    drop(all);
    // The adapters as GetAdaptersAddresses has them.
    std::vector<BYTE> room(65536);
    ULONG size = ULONG(room.size());
    auto *a = reinterpret_cast<IP_ADAPTER_ADDRESSES *>(room.data());
    GetAdaptersAddresses(AF_UNSPEC, GAA_FLAG_INCLUDE_GATEWAYS, nullptr, a, &size);
    unsigned count = 0;
    for (auto *x = a; x; x = x->Next) count += x->IfType != IF_TYPE_SOFTWARE_LOOPBACK;
    all = ask(L"SELECT * FROM Win32_NetworkAdapter");
    number(all.size(), count, "the network adapters");
    for (auto o : all) for (auto *x = a; x; x = x->Next) if (get(o, L"InterfaceIndex") == std::to_wstring(x->IfIndex)) {
        same_text(o, L"NetConnectionID", x->FriendlyName); same_text(o, L"Description", x->Description); same_text(o, L"GUID", wide(x->AdapterName));
        if (x->PhysicalAddressLength == 6) { wchar_t t[20]; auto *p = x->PhysicalAddress; swprintf(t, 20, L"%02X:%02X:%02X:%02X:%02X:%02X", p[0], p[1], p[2], p[3], p[4], p[5]); same_text(o, L"MACAddress", t); }
    }
    drop(all);
    all = ask(L"SELECT * FROM Win32_NetworkAdapterConfiguration WHERE IPEnabled = TRUE");
    for (auto o : all) for (auto *x = a; x; x = x->Next) if (get(o, L"InterfaceIndex") == std::to_wstring(x->IfIndex)) {
        unsigned n = 1;
        for (auto c : get(o, L"IPAddress")) n += c == ',';
        unsigned wanted = 0;
        for (auto *u = x->FirstUnicastAddress; u; u = u->Next) {
            wanted++;
            if (u->Address.lpSockaddr->sa_family == AF_INET) {
                auto *b = reinterpret_cast<BYTE *>(u->Address.lpSockaddr) + 4;
                wchar_t t[20];
                swprintf(t, 20, L"%d.%d.%d.%d", b[0], b[1], b[2], b[3]);
                check(get(o, L"IPAddress").find(t) != std::wstring::npos, "IPAddress has the address");
            }
        }
        number(n, wanted, "as many addresses");
    }
    drop(all);
    all = ask(L"SELECT Name FROM Win32_SoundDevice");
    WAVEOUTCAPSW caps = {};
    if (!waveOutGetDevCapsW(0, &caps, sizeof caps) && check(!all.empty(), "a sound device")) same_text(all[0], L"Name", caps.szPname);
    drop(all);
    TIME_ZONE_INFORMATION z;
    GetTimeZoneInformation(&z);
    all = ask(L"SELECT * FROM Win32_TimeZone");
    if (number(all.size(), 1, "one time zone")) { same_text(all[0], L"StandardName", z.StandardName); same_text(all[0], L"Bias", std::to_wstring(-z.Bias)); }
    drop(all);
}
static void programs() {
    wchar_t q[200], path[MAX_PATH];
    swprintf(q, 200, L"SELECT * FROM Win32_Process WHERE ProcessId = %lu", GetCurrentProcessId());
    auto all = ask(q);
    if (number(all.size(), 1, "this process")) {
        GetModuleFileNameW(nullptr, path, MAX_PATH);
        same_text(all[0], L"Name", L"wmi.exe"); check(!_wcsicmp(get(all[0], L"ExecutablePath").c_str(), path), "ExecutablePath"); same_text(all[0], L"CommandLine", GetCommandLineW());
        HANDLE h = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
        PROCESSENTRY32W e = { sizeof e };
        for (BOOL more = Process32FirstW(h, &e); more; more = Process32NextW(h, &e)) if (e.th32ProcessID == GetCurrentProcessId()) same_text(all[0], L"ParentProcessId", std::to_wstring(e.th32ParentProcessID));
        CloseHandle(h);
    }
    drop(all);
    // Create, as launchers do it, and Terminate.
    IWbemClassObject *c = nullptr, *in = nullptr, *given = nullptr, *out = nullptr;
    ok(cim->GetObject(Bstr(L"Win32_Process"), 0, nullptr, &c, nullptr), "GetObject of a class");
    if (c && ok(c->GetMethod(L"Create", 0, &in, nullptr), "GetMethod") && ok(in->SpawnInstance(0, &given), "SpawnInstance")) {
        swprintf(q, 200, L"\"%ls\" wait", path);
        Var line(q);
        ok(given->Put(L"CommandLine", 0, &line, 0), "Put");
        if (ok(cim->ExecMethod(Bstr(L"Win32_Process"), Bstr(L"Create"), 0, nullptr, given, &out, nullptr), "ExecMethod Create")) {
            same_text(out, L"ReturnValue", L"0");
            std::wstring id = get(out, L"ProcessId");
            HANDLE h = OpenProcess(SYNCHRONIZE | PROCESS_QUERY_INFORMATION, FALSE, _wtoi(id.c_str()));
            check(h != nullptr, "the process is there");
            all = ask((L"SELECT CommandLine, Name FROM Win32_Process WHERE Handle = '" + id + L"' AND Name LIKE 'WMI%'").c_str());
            if (number(all.size(), 1, "the new process")) same_text(all[0], L"CommandLine", L"(null)");     // it is told of the asking process only
            drop(all);
            IWbemClassObject *result = nullptr, *reason = nullptr, *with = nullptr;
            ok(c->GetMethod(L"Terminate", 0, &reason, nullptr), "GetMethod"); ok(reason->SpawnInstance(0, &with), "SpawnInstance");
            Var seven(7L);
            ok(with->Put(L"Reason", 0, &seven, 0), "Put");
            ok(cim->ExecMethod(Bstr((L"Win32_Process.Handle=\"" + id + L"\"").c_str()), Bstr(L"Terminate"), 0, nullptr, with, &result, nullptr), "ExecMethod Terminate");
            number(WaitForSingleObject(h, 10000), WAIT_OBJECT_0, "it ended");
            DWORD code = 0;
            GetExitCodeProcess(h, &code);
            number(code, 7, "its exit code");
            CloseHandle(h);
            if (result) { same_text(result, L"ReturnValue", L"0"); result->Release(); }
            reason->Release(); with->Release(); out->Release();
        }
        given->Release(); in->Release();
        is(cim->ExecMethod(Bstr(L"Win32_Process"), Bstr(L"Nothing"), 0, nullptr, nullptr, nullptr, nullptr), WBEM_E_INVALID_METHOD, "no such method");
        c->Release();
    }
    // The services as the service manager has them.
    SC_HANDLE m = OpenSCManagerW(nullptr, nullptr, SC_MANAGER_ENUMERATE_SERVICE | SC_MANAGER_CONNECT);
    std::vector<BYTE> room(262144);
    DWORD need = 0, n = 0, more = 0;
    ok(EnumServicesStatusExW(m, SC_ENUM_PROCESS_INFO, SERVICE_WIN32, SERVICE_STATE_ALL, room.data(), DWORD(room.size()), &need, &n, &more, nullptr) ? S_OK : E_FAIL, "EnumServicesStatusEx");
    auto *s = reinterpret_cast<ENUM_SERVICE_STATUS_PROCESSW *>(room.data());
    all = ask(L"SELECT * FROM Win32_Service");
    number(all.size(), n, "as many services");
    for (DWORD i = 0; i < n && i < all.size(); i++) { same_text(all[i], L"Name", s[i].lpServiceName); same_text(all[i], L"DisplayName", s[i].lpDisplayName); same_text(all[i], L"Started", s[i].ServiceStatusProcess.dwCurrentState == SERVICE_RUNNING ? L"True" : L"False"); }
    drop(all);
    CloseServiceHandle(m);
}
static void queries() {
    auto count = [](const wchar_t *q) { auto a = ask(q); size_t n = a.size(); drop(a); return (long long)n; };
    number(count(L"select name from win32_logicaldisk where name = 'c:'"), 1, "small letters");
    number(count(L"SELECT * FROM Win32_LogicalDisk WHERE DeviceID <> 'C:' AND DeviceID = 'C:'"), 0, "AND");
    number(count(L"SELECT * FROM Win32_LogicalDisk WHERE NOT DeviceID <> 'C:' OR (DeviceID = 'q:' AND Size IS NULL)"), 1, "NOT, OR and brackets");
    number(count(L"SELECT * FROM Win32_LogicalDisk WHERE DeviceID LIKE '[B-C]:'"), 1, "LIKE with a range"); number(count(L"SELECT * FROM Win32_LogicalDisk WHERE DeviceID LIKE '_:' AND DeviceID LIKE '%C%'"), 1, "LIKE with _ and %");
    number(count(L"SELECT * FROM Win32_LogicalDisk WHERE DeviceID LIKE '[^C]:' AND DeviceID='C:'"), 0, "LIKE with all but one");
    number(count(L"SELECT * FROM Win32_LogicalDisk WHERE DeviceID='C:' AND Size > 1000000"), 1, "a uint64 is a number"); number(count(L"SELECT * FROM Win32_LogicalDisk WHERE DeviceID='C:' AND Size <= 1000000"), 0, "less or equal");
    number(count(L"SELECT * FROM Win32_LogicalDisk WHERE DeviceID='C:' AND ProviderName IS NULL"), 1, "IS NULL"); number(count(L"SELECT * FROM Win32_LogicalDisk WHERE ProviderName IS NOT NULL"), 0, "IS NOT NULL");
    number(count(L"SELECT * FROM Win32_QuickFixEngineering"), 0, "no updates"); number(count(L"SELECT * FROM CIM_LogicalDisk WHERE DeviceID='C:'"), 1, "by the class it derives from");
    number(count(L"SELECT * FROM meta_class WHERE __CLASS = 'Win32_Process'"), 1, "a class by a query");
    ask(L"SELECT * FROM Win32_Nothing", WBEM_E_INVALID_CLASS); ask(L"SELEKT * FROM Win32_Process", WBEM_E_INVALID_QUERY); ask(L"SELECT * FROM Win32_Process WHERE", WBEM_E_INVALID_QUERY); ask(L"SELECT Nothing FROM Win32_Process", WBEM_E_INVALID_QUERY);
    IEnumWbemClassObject *e = nullptr;
    is(cim->ExecQuery(Bstr(L"WQL"), Bstr(L"SELECT * FROM Win32_Nothing"), 0, nullptr, &e), WBEM_E_INVALID_CLASS, "a query that waits says so at once");
    is(cim->ExecQuery(Bstr(L"SQL"), Bstr(L"SELECT * FROM Win32_Process"), 0, nullptr, &e), WBEM_E_INVALID_QUERY_TYPE, "another language");
    if (ok(cim->CreateInstanceEnum(Bstr(L"Win32_Process"), 0, nullptr, &e), "CreateInstanceEnum")) {
        IWbemClassObject *o[2] = {}, *again = nullptr;
        ULONG n = 0;
        ok(e->Next(WBEM_INFINITE, 2, o, &n), "Next of two"); check(n >= 1, "there are some");
        ok(e->Reset(), "Reset"); ULONG one = 0; ok(e->Next(WBEM_INFINITE, 1, &again, &one), "Next again");
        if (again && o[0]) { is(again->CompareTo(0, o[0]) & ~1, S_OK, "CompareTo"); text(get(again, L"Handle").c_str(), get(o[0], L"Handle").c_str(), "the first again"); }
        for (auto x : { o[0], o[1], again }) if (x) x->Release();
        e->Release();
    }
    IWbemClassObject *o = nullptr;
    if (ok(cim->GetObject(Bstr(L"Win32_LogicalDisk.DeviceID=\"C:\""), 0, nullptr, &o, nullptr), "GetObject by its key")) {
        SAFEARRAY *names = nullptr;
        ok(o->GetNames(nullptr, WBEM_FLAG_KEYS_ONLY, nullptr, &names), "GetNames of the keys");
        LONG high = -1, zero = 0; Bstr k;
        if (names) { SafeArrayGetUBound(names, 1, &high); SafeArrayGetElement(names, &zero, &k); SafeArrayDestroy(names); }
        number(high, 0, "one key"); text(k, L"DeviceID", "the key");
        IWbemQualifierSet *set = nullptr;
        if (ok(o->GetPropertyQualifierSet(L"DeviceID", &set), "GetPropertyQualifierSet")) { Var v; ok(set->Get(L"CIMTYPE", 0, &v, nullptr), "CIMTYPE"); text(v.bstrVal, L"string", "its type"); set->Release(); }
        Bstr t; ok(o->GetObjectText(0, &t), "GetObjectText"); check(t.b && wcsstr(t, L"instance of Win32_LogicalDisk") && wcsstr(t, L"DeviceID = \"C:\""), "the text of an object");
        std::wstring whole = get(o, L"__PATH");
        o->Release(); o = nullptr;
        if (ok(cim->GetObject(Bstr(whole.c_str()), 0, nullptr, &o, nullptr), "GetObject by its whole path")) o->Release();
    }
    is(cim->GetObject(Bstr(L"Win32_LogicalDisk.DeviceID=\"9:\""), 0, nullptr, &o, nullptr), WBEM_E_NOT_FOUND, "no such object");
}
struct Sink final : IWbemObjectSink {
    LONG refs = 1, objects = 0; HRESULT end = E_PENDING; HANDLE event = CreateEventW(nullptr, TRUE, FALSE, nullptr); std::wstring name;
    STDMETHODIMP QueryInterface(REFIID iid, void **out) override { if (iid == IID_IUnknown || iid == IID_IWbemObjectSink) { *out = this; AddRef(); return S_OK; } *out = nullptr; return E_NOINTERFACE; }
    STDMETHODIMP_(ULONG) AddRef() override { return InterlockedIncrement(&refs); }
    STDMETHODIMP_(ULONG) Release() override { return InterlockedDecrement(&refs); }
    STDMETHODIMP Indicate(LONG n, IWbemClassObject **all) override { for (LONG i = 0; i < n; i++) name = get(all[i], L"Name"); objects += n; return S_OK; }
    STDMETHODIMP SetStatus(LONG flags, HRESULT r, BSTR, IWbemClassObject *) override { if (flags == WBEM_STATUS_COMPLETE) { end = r; SetEvent(event); } return S_OK; }
};
static void without_waiting() {
    Sink s, bad;
    ok(cim->ExecQueryAsync(Bstr(L"WQL"), Bstr(L"SELECT * FROM Win32_LogicalDisk WHERE DeviceID='C:'"), 0, nullptr, &s), "ExecQueryAsync");
    number(WaitForSingleObject(s.event, 20000), WAIT_OBJECT_0, "SetStatus came"); is(s.end, S_OK, "its result"); number(s.objects, 1, "one object came"); text(s.name.c_str(), L"C:", "which");
    ok(cim->ExecQueryAsync(Bstr(L"WQL"), Bstr(L"SELECT * FROM Win32_Nothing"), 0, nullptr, &bad), "ExecQueryAsync");
    WaitForSingleObject(bad.event, 20000); is(bad.end, WBEM_E_INVALID_CLASS, "its error");
    IWbemCallResult *r = nullptr;
    if (ok(cim->GetObject(Bstr(L"Win32_LogicalDisk.DeviceID='C:'"), WBEM_FLAG_RETURN_IMMEDIATELY, nullptr, nullptr, &r), "GetObject with a call's result")) {
        LONG status = 1; IWbemClassObject *o = nullptr;
        ok(r->GetCallStatus(WBEM_INFINITE, &status), "GetCallStatus"); number(status, 0, "the status");
        if (ok(r->GetResultObject(WBEM_INFINITE, &o), "GetResultObject")) { same_text(o, L"Name", L"C:"); o->Release(); }
        r->Release();
    }
}
static void more(IWbemLocator *l) {
    IWbemServices *s = nullptr, *none = nullptr;
    if (ok(l->ConnectServer(Bstr(L"root\\SecurityCenter2"), nullptr, nullptr, nullptr, 0, nullptr, nullptr, &s), "SecurityCenter2")) { auto a = ask(L"SELECT * FROM AntiVirusProduct", S_OK, s); number(a.size(), 0, "no antivirus"); drop(a); s->Release(); }
    is(l->ConnectServer(Bstr(L"root\\nothing"), nullptr, nullptr, nullptr, 0, nullptr, nullptr, &none), WBEM_E_INVALID_NAMESPACE, "no such namespace");
    is(l->ConnectServer(Bstr(L"root\\cimv2"), Bstr(L"somebody"), Bstr(L"x"), nullptr, 0, nullptr, nullptr, &none), WBEM_E_LOCAL_CREDENTIALS, "as another user");
    if (ok(l->ConnectServer(Bstr(L"\\\\.\\root"), nullptr, nullptr, nullptr, 0, nullptr, nullptr, &s), "root")) { IWbemServices *in = nullptr; if (ok(s->OpenNamespace(Bstr(L"cimv2"), 0, nullptr, &in, nullptr), "OpenNamespace")) in->Release(); s->Release(); }
    IWbemContext *c = nullptr;
    if (ok(CoCreateInstance(CLSID_WbemContext, nullptr, CLSCTX_INPROC_SERVER, IID_IWbemContext, reinterpret_cast<void **>(&c)), "WbemContext")) {
        Var v(64L), got;
        ok(c->SetValue(L"__ProviderArchitecture", 0, &v), "SetValue"); ok(c->GetValue(L"__ProviderArchitecture", 0, &got), "GetValue"); number(got.lVal, 64, "the value"); is(c->DeleteValue(L"nothing", 0), WBEM_E_NOT_FOUND, "DeleteValue"); c->Release();
    }
    IWbemRefresher *f = nullptr; IWbemConfigureRefresher *g = nullptr;
    if (ok(CoCreateInstance(CLSID_WbemRefresher, nullptr, CLSCTX_INPROC_SERVER, IID_IWbemRefresher, reinterpret_cast<void **>(&f)), "WbemRefresher") && ok(f->QueryInterface(IID_IWbemConfigureRefresher, reinterpret_cast<void **>(&g)), "IWbemConfigureRefresher")) {
        IWbemClassObject *o = nullptr; long id = 0;
        if (ok(g->AddObjectByPath(cim, L"Win32_OperatingSystem=@", 0, nullptr, &o, &id), "AddObjectByPath")) { std::wstring was = get(o, L"LocalDateTime"); Sleep(20); ok(f->Refresh(0), "Refresh"); check(get(o, L"LocalDateTime") != was, "it is refreshed"); o->Release(); }
        g->Release();
    }
    if (f) f->Release();
}
static void scripts() {
    IDispatch *w = nullptr;
    if (!ok(CoGetObject(L"winmgmts:{impersonationLevel=impersonate}!\\\\.\\root\\cimv2", nullptr, IID_IDispatch, reinterpret_cast<void **>(&w)), "winmgmts:")) return;
    Var q(L"SELECT * FROM Win32_LogicalDisk WHERE DeviceID='C:'"), set, count, each;
    if (ok(late(w, L"ExecQuery", DISPATCH_METHOD | DISPATCH_PROPERTYGET, &set, &q, 1), "ExecQuery by its name") && set.vt == VT_DISPATCH) {
        ok(late(set.pdispVal, L"Count", DISPATCH_PROPERTYGET, &count), "Count"); number(count.lVal, 1, "one drive");
        DISPPARAMS none = {};
        ok(set.pdispVal->Invoke(DISPID_NEWENUM, no_iid, 0, DISPATCH_PROPERTYGET | DISPATCH_METHOD, &none, &each, nullptr, nullptr), "For Each");
        IEnumVARIANT *e = nullptr;
        if (each.vt == VT_UNKNOWN && ok(each.punkVal->QueryInterface(IID_IEnumVARIANT, reinterpret_cast<void **>(&e)), "IEnumVARIANT")) {
            Var one; ULONG n = 0;
            ok(e->Next(1, &one, &n), "Next");
            if (number(one.vt, VT_DISPATCH, "an object")) {
                Var name, path, rel, props, p, value; Var size(L"Name");
                ok(late(one.pdispVal, L"Name", DISPATCH_PROPERTYGET, &name), "Name"); text(name.bstrVal, L"C:", "its name");
                ok(late(one.pdispVal, L"Path_", DISPATCH_PROPERTYGET, &path), "Path_"); ok(late(path.pdispVal, L"RelPath", DISPATCH_PROPERTYGET, &rel), "RelPath"); text(rel.bstrVal, L"Win32_LogicalDisk.DeviceID=\"C:\"", "its path");
                ok(late(one.pdispVal, L"Properties_", DISPATCH_PROPERTYGET, &props), "Properties_"); ok(late(props.pdispVal, L"Item", DISPATCH_METHOD, &p, &size, 1), "Item"); ok(late(p.pdispVal, L"Value", DISPATCH_PROPERTYGET, &value), "Value"); text(value.bstrVal, L"C:", "the value");
            }
            e->Release();
        }
    }
    w->Release();
    // The class, and its method, whose last argument gets the process's number.
    if (ok(CoGetObject(L"winmgmts:Win32_Process", nullptr, IID_IDispatch, reinterpret_cast<void **>(&w)), "winmgmts:Win32_Process")) {
        wchar_t path[MAX_PATH], line[MAX_PATH + 20];
        GetModuleFileNameW(nullptr, path, MAX_PATH); swprintf(line, MAX_PATH + 20, L"\"%ls\" code", path);
        VARIANT given[4], id; Var result;
        VariantInit(&id);
        given[3].vt = VT_BSTR; given[3].bstrVal = SysAllocString(line); given[2].vt = VT_NULL; given[1].vt = VT_NULL; given[0].vt = VT_BYREF | VT_VARIANT; given[0].pvarVal = &id;
        if (ok(late(w, L"Create", DISPATCH_METHOD | DISPATCH_PROPERTYGET, &result, given, 4), "Create")) { number(result.lVal, 0, "its result"); check(id.vt == VT_I4 && id.lVal > 0, "the number came back"); }
        SysFreeString(given[3].bstrVal);
        w->Release();
    }
    CLSID c;
    if (ok(CLSIDFromProgID(L"WbemScripting.SWbemLocator", &c), "WbemScripting.SWbemLocator") && ok(CoCreateInstance(c, nullptr, CLSCTX_INPROC_SERVER, IID_IDispatch, reinterpret_cast<void **>(&w)), "SWbemLocator")) {
        VARIANT a[2]; Var s, sec, os, all, v, name(L"Win32_OperatingSystem=@");
        a[1].vt = VT_BSTR; a[1].bstrVal = SysAllocString(L"."); a[0].vt = VT_BSTR; a[0].bstrVal = SysAllocString(L"root\\cimv2");
        ok(late(w, L"ConnectServer", DISPATCH_METHOD, &s, a, 2), "ConnectServer");
        SysFreeString(a[0].bstrVal); SysFreeString(a[1].bstrVal);
        if (s.vt == VT_DISPATCH) {
            Var three(3L);
            ok(late(s.pdispVal, L"Security_", DISPATCH_PROPERTYGET, &sec), "Security_"); ok(late(sec.pdispVal, L"ImpersonationLevel", DISPATCH_PROPERTYPUT, nullptr, &three, 1), "ImpersonationLevel");
            ok(late(s.pdispVal, L"Get", DISPATCH_METHOD, &os, &name, 1), "Get"); if (os.vt == VT_DISPATCH) { ok(late(os.pdispVal, L"OSArchitecture", DISPATCH_PROPERTYGET, &v), "OSArchitecture"); text(v.bstrVal, L"64-bit", "OSArchitecture"); }
        }
        w->Release();
    }
}
int wmain(int count, wchar_t **given) {
    if (count > 1 && !wcscmp(given[1], L"wait")) { Sleep(60000); return 1; }
    // `after`: another bridge's class was made first, by an IClassFactory which that bridge describes too, as a game's graphics are.
    bool after = count > 1 && !wcscmp(given[1], L"after");
    if (count > 1 && !after) return 0;
    CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    if (after) {
        static const GUID direct_input = { 0x25E609E4, 0xB259, 0x11CF, { 0xBF, 0xC7, 0x44, 0x45, 0x53, 0x54, 0, 0 } };
        IUnknown *u = nullptr;
        if (ok(CoCreateInstance(direct_input, nullptr, CLSCTX_INPROC_SERVER, IID_IUnknown, reinterpret_cast<void **>(&u)), "DirectInput's class")) u->Release();
    }
    ok(CoInitializeSecurity(nullptr, -1, nullptr, nullptr, RPC_C_AUTHN_LEVEL_DEFAULT, RPC_C_IMP_LEVEL_IMPERSONATE, nullptr, EOAC_NONE, nullptr), "CoInitializeSecurity");
    IWbemLocator *l = nullptr;
    if (!ok(CoCreateInstance(CLSID_WbemLocator, nullptr, CLSCTX_INPROC_SERVER, IID_IWbemLocator, reinterpret_cast<void **>(&l)), "WbemLocator") || !ok(l->ConnectServer(Bstr(L"ROOT\\CIMV2"), nullptr, nullptr, nullptr, 0, nullptr, nullptr, &cim), "ConnectServer")) return done(count > 1 ? "wmi-after" : "wmi");
    ok(CoSetProxyBlanket(cim, RPC_C_AUTHN_WINNT, RPC_C_AUTHZ_NONE, nullptr, RPC_C_AUTHN_LEVEL_CALL, RPC_C_IMP_LEVEL_IMPERSONATE, nullptr, EOAC_NONE), "CoSetProxyBlanket");
    machine(); devices(); programs(); queries(); without_waiting(); more(l); scripts();
    cim->Release(); l->Release();
    CoUninitialize();
    return done(after ? "wmi-after" : "wmi");
}
