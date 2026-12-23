// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
#include "automation.hpp"
#include <cmath>
#include <condition_variable>
#include <deque>
#include <fcntl.h>
#include <pthread.h>
#include <sys/stat.h>
#include <unistd.h>

std::atomic<bool> leaving;

mbi_addr system_function(const char *module, const char *name) {
    static std::mutex lock;
    static std::map<std::string, mbi_addr> known;
    std::string key = std::string(module) + "!" + name;
    { std::lock_guard g(lock); if (auto at = known.find(key); at != known.end()) return at->second; }
    mbi_addr f = program_function(module, name);
    if (!f) say(MBI_LOG_WARNING, "%s has no %s", module, name);
    std::lock_guard g(lock);
    return known[key] = f;
}

// Text.

WCHAR *new_bstr(const std::u16string &t) { return program<WCHAR *>("oleaut32.dll", "SysAllocStringLen", mbi::in<WCHAR, mbi::times(1)>{ t.c_str() }, uint32_t(t.size())); }
void free_bstr(WCHAR *t) { if (t) program<void>("oleaut32.dll", "SysFreeString", t); }
std::u16string text_of(const WCHAR *t) { return t ? std::u16string(t) : std::u16string(); }
HRESULT give(mbi::out<WCHAR *> out, const std::u16string &t) { if (!out) return E_POINTER; *out = new_bstr(t); return *out ? S_OK : E_OUTOFMEMORY; }
HRESULT give_task(mbi::out<WCHAR *> out, const std::u16string &t) { if (!out) return E_POINTER; *out = task_text(t); return *out ? S_OK : E_OUTOFMEMORY; }
std::u16string lower(std::u16string t) {
    for (auto &c : t) if (c < 0x80) { if (c >= 'A' && c <= 'Z') c |= 32; } else c = static_cast<char16_t>(towlower_l(c, nullptr));
    return t;
}
bool same(const std::u16string &a, const std::u16string &b) { return a.size() == b.size() && lower(a) == lower(b); }
std::u16string number(int64_t n) { return widen(std::to_string(n)); }
std::u16string guid_text(const GUID &g) {
    char t[40];
    snprintf(t, sizeof t, "{%08X-%04X-%04X-%02X%02X-%02X%02X%02X%02X%02X%02X}", g.a, g.b, g.c, g.d[0], g.d[1], g.d[2], g.d[3], g.d[4], g.d[5], g.d[6], g.d[7]);
    return widen(t);
}
bool read_guid(const std::u16string &text, GUID &out) {
    std::string t = narrow(text.c_str());
    if (t.size() == 38 && t[0] == '{' && t[37] == '}') t = t.substr(1, 36);
    if (t.size() != 36) return false;
    for (size_t i = 0; i < 36; i++) if (i == 8 || i == 13 || i == 18 || i == 23 ? t[i] != '-' : !isxdigit(static_cast<unsigned char>(t[i]))) return false;
    out = mbi::guid_of(t.c_str());
    return true;
}

// VARIANTs.

VARIANT of_text(const std::u16string &t) { VARIANT v; v.vt = VT_BSTR; v.bstrVal = new_bstr(t); return v; }
VARIANT of_number(int32_t n) { VARIANT v; v.vt = VT_I4; v.lVal = n; return v; }
VARIANT of_bool(bool b) { VARIANT v; v.vt = VT_BOOL; v.boolVal = truth(b); return v; }
VARIANT of_object(IDispatch *o) { VARIANT v; v.vt = VT_DISPATCH; v.pdispVal = o; if (o) host->expose_object(o, &mbi::interface<IDispatch>); return v; }
VARIANT of_unknown(IUnknown *o, const mbi_interface *as) { VARIANT v; v.vt = VT_UNKNOWN; v.punkVal = o; if (o) host->expose_object(o, as); return v; }

// The description of a VARIANT converts the objects in it. An array has the program's own addresses.
VARIANT copy_of(const VARIANT &from) {
    VARIANT v = plain(from);
    if (v.vt == VT_BSTR) { UINT size = v.bstrVal ? reinterpret_cast<uint32_t *>(v.bstrVal)[-1] / 2 : 0; v.bstrVal = v.bstrVal ? new_bstr({ v.bstrVal, size }) : nullptr; }
    else if (v.vt == VT_DISPATCH || v.vt == VT_UNKNOWN) { if (v.punkVal) v.punkVal->AddRef(); }
    else if (v.vt & VT_ARRAY) {
        void *copy = nullptr;
        if (v.parray) program<HRESULT>("oleaut32.dll", "SafeArrayCopy", v.parray, mbi::out<void *>{ &copy });
        v.parray = copy;
    }
    return v;
}
void clear(VARIANT &v) {
    if (v.vt == VT_BSTR) free_bstr(v.bstrVal);
    else if (v.vt == VT_DISPATCH || v.vt == VT_UNKNOWN) { if (v.punkVal) v.punkVal->Release(); }
    else if (v.vt & VT_ARRAY && !(v.vt & VT_BYREF) && v.parray) program<HRESULT>("oleaut32.dll", "SafeArrayDestroy", v.parray);
    v = VARIANT();
}
static void *pointer_at(const void *at) {
    if (host->narrow) { uint32_t v; memcpy(&v, at, 4); return reinterpret_cast<void *>(uint64_t(v)); }
    void *v; memcpy(&v, at, 8); return v;
}
VARIANT plain(const VARIANT &given) {
    VARIANT v = given;
    for (int depth = 0; v.vt & VT_BYREF && depth < 4; depth++) {
        WORD kind = v.vt & ~VT_BYREF;
        const void *at = v.byref;
        if (!at) return VARIANT();
        VARIANT n;
        if (kind == VT_VARIANT) {
            Given<VARIANT> inner(const_cast<void *>(at));
            if (!inner) return n;
            n = *inner.operator->();
        } else {
            n.vt = kind;
            if (kind == VT_UNKNOWN || kind == VT_DISPATCH) {
                n.punkVal = static_cast<IUnknown *>(pointer_at(at));
                if (host->narrow && n.punkVal) n.punkVal = static_cast<IUnknown *>(host->object_from_program(reinterpret_cast<mbi_addr>(n.punkVal), kind == VT_DISPATCH ? &mbi::interface<IDispatch> : &mbi::interface<IUnknown>));
            }
            else if (kind == VT_BSTR || kind & VT_ARRAY) n.parray = pointer_at(at);
            else memcpy(&n.llVal, at, kind == VT_I1 || kind == VT_UI1 ? 1 : kind == VT_I2 || kind == VT_UI2 || kind == VT_BOOL ? 2
                : kind == VT_R8 || kind == VT_CY || kind == VT_DATE || kind == VT_I8 || kind == VT_UI8 ? 8 : 4);
        }
        v = n;
    }
    return v;
}
bool missing(const VARIANT &given) { VARIANT v = plain(given); return v.vt == VT_EMPTY || v.vt == VT_NULL || (v.vt == VT_ERROR && v.lVal == DISP_E_PARAMNOTFOUND); }

HRESULT to_real(const VARIANT &given, double &out) {
    VARIANT v = plain(given);
    out = 0;
    switch (v.vt) {
    case VT_EMPTY: return S_OK;
    case VT_I1: out = v.cVal; return S_OK;
    case VT_UI1: out = v.bVal; return S_OK;
    case VT_I2: out = v.iVal; return S_OK;
    case VT_BOOL: out = v.boolVal ? -1 : 0; return S_OK;
    case VT_UI2: out = v.uiVal; return S_OK;
    case VT_I4: case VT_INT: case VT_ERROR: out = v.lVal; return S_OK;
    case VT_UI4: case VT_UINT: out = v.ulVal; return S_OK;
    case VT_I8: out = double(v.llVal); return S_OK;
    case VT_UI8: out = double(uint64_t(v.llVal)); return S_OK;
    case VT_CY: out = double(v.llVal) / 10000; return S_OK;
    case VT_R4: out = v.fltVal; return S_OK;
    case VT_R8: case VT_DATE: out = v.dblVal; return S_OK;
    case VT_BSTR: {
        std::string t = narrow(v.bstrVal);
        char *end;
        size_t from = t.find_first_not_of(" \t");
        if (from == std::string::npos) return DISP_E_TYPEMISMATCH;
        out = t.size() > from + 2 && t[from] == '&' && (t[from + 1] | 32) == 'h' ? double(strtoull(t.c_str() + from + 2, &end, 16)) : strtod(t.c_str() + from, &end);
        while (*end == ' ' || *end == '\t') end++;
        return *end ? DISP_E_TYPEMISMATCH : S_OK;
    }
    }
    return DISP_E_TYPEMISMATCH;
}
HRESULT to_number(const VARIANT &given, int64_t &out) {
    VARIANT v = plain(given);
    if (v.vt == VT_I8 || v.vt == VT_UI8) { out = v.llVal; return S_OK; }
    double d;
    HRESULT r = to_real(v, d);
    out = r < 0 ? 0 : int64_t(nearbyint(d));
    return r;
}
HRESULT to_text(const VARIANT &given, std::u16string &out) {
    VARIANT v = plain(given);
    out.clear();
    if (v.vt == VT_BSTR) { if (v.bstrVal) out.assign(v.bstrVal, reinterpret_cast<uint32_t *>(v.bstrVal)[-1] / 2); return S_OK; }
    if (v.vt == VT_EMPTY || v.vt == VT_NULL) return S_OK;
    if (v.vt == VT_BOOL) { out = v.boolVal ? u"True" : u"False"; return S_OK; }
    if (v.vt == VT_UI8) { out = widen(std::to_string(uint64_t(v.llVal))); return S_OK; }
    double d;
    HRESULT r = to_real(v, d);
    if (r < 0) return r;
    char t[40];
    snprintf(t, sizeof t, d == floor(d) && fabs(d) < 1e15 ? "%.0f" : "%.15g", d);
    out = widen(t);
    return S_OK;
}
HRESULT to_truth(const VARIANT &given, bool &out) {
    VARIANT v = plain(given);
    if (v.vt == VT_BSTR) {
        std::u16string t = text_of(v.bstrVal);
        if (same(t, u"true")) { out = true; return S_OK; }
        if (same(t, u"false")) { out = false; return S_OK; }
    }
    double d;
    HRESULT r = to_real(v, d);
    out = r >= 0 && d != 0;
    return r;
}
HRESULT to_object(const VARIANT &given, const GUID &iid, void **out) {
    VARIANT v = plain(given);
    *out = nullptr;
    if (v.vt == VT_EMPTY || v.vt == VT_NULL) return S_OK;
    if (v.vt != VT_DISPATCH && v.vt != VT_UNKNOWN) return DISP_E_TYPEMISMATCH;
    return v.punkVal ? v.punkVal->QueryInterface(iid, { out }) < 0 ? DISP_E_TYPEMISMATCH : S_OK : S_OK;
}
std::u16string as_text(const VARIANT &v) { std::u16string t; to_text(v, t); return t; }
int32_t as_number(const VARIANT &v, int32_t otherwise) { int64_t n; return missing(v) || to_number(v, n) < 0 ? otherwise : int32_t(n); }

// Arrays.

VARIANT array_of(WORD kind, const std::vector<VARIANT> &elements) {
    VARIANT v;
    void *a = program<void *>("oleaut32.dll", "SafeArrayCreateVector", kind, int32_t(0), uint32_t(elements.size()));
    if (!a) return v;
    for (int32_t i = 0; i < int32_t(elements.size()); i++) {
        const VARIANT &e = elements[size_t(i)];
        mbi::in<int32_t> at{ &i };
        // A text and an object are given themselves, and everything else by its address.
        if (kind == VT_BSTR) program<HRESULT>("oleaut32.dll", "SafeArrayPutElement", a, at, e.bstrVal);
        else if (kind == VT_DISPATCH) program<HRESULT>("oleaut32.dll", "SafeArrayPutElement", a, at, e.pdispVal);
        else if (kind == VT_UNKNOWN) program<HRESULT>("oleaut32.dll", "SafeArrayPutElement", a, at, e.punkVal);
        else if (kind == VT_VARIANT) program<HRESULT>("oleaut32.dll", "SafeArrayPutElement", a, at, mbi::in<VARIANT>{ &e });
        else program<HRESULT>("oleaut32.dll", "SafeArrayPutElement", a, at, mbi::in<int64_t>{ &e.llVal });
    }
    v.vt = VT_ARRAY | kind;
    v.parray = a;
    return v;
}
static bool bounds(void *a, int32_t &low, int32_t &high) {
    low = high = 0;             // in a 32-bit process only what isn't zero comes back from a call
    if (program<UINT>("oleaut32.dll", "SafeArrayGetDim", a) != 1) return false;
    return program<HRESULT>("oleaut32.dll", "SafeArrayGetLBound", a, uint32_t(1), mbi::out<int32_t>{ &low }) >= 0
        && program<HRESULT>("oleaut32.dll", "SafeArrayGetUBound", a, uint32_t(1), mbi::out<int32_t>{ &high }) >= 0;
}
bool elements_of(const VARIANT &given, std::vector<VARIANT> &out) {
    VARIANT v = plain(given);
    int32_t low, high;
    if (!(v.vt & VT_ARRAY) || !v.parray || !bounds(v.parray, low, high)) return false;
    WORD kind = v.vt & 0xFFF;
    for (int32_t i = low; i <= high; i++) {
        VARIANT e;
        mbi::in<int32_t> at{ &i };
        if (kind == VT_VARIANT) program<HRESULT>("oleaut32.dll", "SafeArrayGetElement", v.parray, at, mbi::out<VARIANT>{ &e });
        else {
            e.vt = kind;
            if (kind == VT_BSTR) program<HRESULT>("oleaut32.dll", "SafeArrayGetElement", v.parray, at, mbi::out<WCHAR *>{ &e.bstrVal });
            else if (kind == VT_DISPATCH || kind == VT_UNKNOWN) program<HRESULT>("oleaut32.dll", "SafeArrayGetElement", v.parray, at, mbi::out<IUnknown *>{ &e.punkVal });
            else program<HRESULT>("oleaut32.dll", "SafeArrayGetElement", v.parray, at, mbi::out<int64_t>{ &e.llVal });
        }
        out.push_back(e);
    }
    return true;
}
VARIANT bytes_array(const void *data, size_t size) {
    VARIANT v;
    void *a = program<void *>("oleaut32.dll", "SafeArrayCreateVector", WORD(VT_UI1), int32_t(0), uint32_t(size)), *at = nullptr;
    if (!a) return v;
    if (program<HRESULT>("oleaut32.dll", "SafeArrayAccessData", a, mbi::out<void *>{ &at }) >= 0) { memcpy(at, data, size); program<HRESULT>("oleaut32.dll", "SafeArrayUnaccessData", a); }
    v.vt = VT_ARRAY | VT_UI1;
    v.parray = a;
    return v;
}
bool bytes_of(const VARIANT &given, std::string &out) {
    VARIANT v = plain(given);
    int32_t low, high;
    if (v.vt == VT_BSTR) { if (v.bstrVal) out.assign(reinterpret_cast<char *>(v.bstrVal), reinterpret_cast<uint32_t *>(v.bstrVal)[-1]); return true; }
    if ((v.vt & 0xFFF) != VT_UI1 || !(v.vt & VT_ARRAY) || !v.parray || !bounds(v.parray, low, high)) return false;
    void *at = nullptr;
    if (program<HRESULT>("oleaut32.dll", "SafeArrayAccessData", v.parray, mbi::out<void *>{ &at }) < 0) return false;
    out.assign(static_cast<char *>(at), size_t(high - low + 1));
    program<HRESULT>("oleaut32.dll", "SafeArrayUnaccessData", v.parray);
    return true;
}

// IDispatch. A member's number is that of the first with its name, from 1, with the interface's place above it; the
// value member is 0 and the enumeration -4, as the documentation of DISPID has them.

enum : WORD { CALL = 1, GET = 2, PUT = 4, PUTREF = 8 };
static WORD kind_of(const char *name) { return !strncmp(name, "get_", 4) ? GET : !strncmp(name, "put_", 4) ? PUT : !strncmp(name, "putref_", 7) ? PUTREF : CALL; }
static const char *bare(const char *name) { WORD k = kind_of(name); return name + (k == GET || k == PUT ? 4 : k == PUTREF ? 7 : 0); }

HRESULT find_names(const std::vector<Face> &faces, const mbi::wide *names, UINT count, int32_t *ids) {
    HRESULT r = S_OK;
    for (UINT i = 0; i < count; i++) {
        ids[i] = -1;
        // The names after the first are of arguments, which go by their places here.
        if (!i) {
            std::string wanted = narrow(names[0].at);
            for (size_t f = 0; f < faces.size() && ids[0] == -1; f++) {
                auto &m = *faces[f].members;
                for (size_t k = 0; k < m.size(); k++) if (!strcasecmp(bare(m[k].name), wanted.c_str())) {
                    ids[0] = faces[f].value && !strcmp(bare(m[k].name), faces[f].value) ? 0 : !strcmp(bare(m[k].name), "_NewEnum") ? -4 : int32_t(f << 16 | (k + 1));
                    break;
                }
            }
        }
        if (ids[i] == -1) r = DISP_E_UNKNOWNNAME;
    }
    return r;
}
HRESULT call_member(const std::vector<Face> &faces, int32_t id, WORD flags, const DISPPARAMS *given, VARIANT *result, EXCEPINFO *exception, const char *source) {
    if (!given) return E_POINTER;
    if (result) *result = VARIANT();
    if (exception) *exception = EXCEPINFO{};
    const Face *face = id < 0x10000 ? &faces[0] : size_t(id >> 16) < faces.size() ? &faces[size_t(id >> 16)] : nullptr;
    if (!face) return DISP_E_MEMBERNOTFOUND;
    const char *name = id == 0 ? face->value : id == -4 ? "_NewEnum" : (id & 0xFFFF) && size_t(id & 0xFFFF) <= face->members->size() ? bare((*face->members)[size_t(id & 0xFFFF) - 1].name) : nullptr;
    if (!name) return DISP_E_MEMBERNOTFOUND;
    const Member *found = nullptr;
    for (auto &m : *face->members) if (!strcmp(bare(m.name), name) && (kind_of(m.name) & flags || (flags & (PUT | PUTREF) && kind_of(m.name) & (PUT | PUTREF)) || (flags & (CALL | GET) && kind_of(m.name) & (CALL | GET)))) { found = &m; break; }
    if (!found) return DISP_E_MEMBERNOTFOUND;
    // The only named argument that is known is the value of a property that is set.
    if (given->cNamedArgs && !(given->cNamedArgs == 1 && flags & (PUT | PUTREF))) return DISP_E_NONAMEDARGS;
    std::vector<VARIANT> in;
    for (UINT i = given->cArgs; i--;) in.push_back(plain(given->rgvarg[i]));
    // A property without arguments, followed by arguments, means the value member of what it gives: Thing.Items(1).
    if (kind_of(found->name) == GET && !in.empty() && flags & GET) {
        VARIANT inner;
        HRESULT r = found->call(face->self, {}, &inner);
        if (r >= 0 && inner.vt == VT_DISPATCH && inner.pdispVal) {
            DISPPARAMS again{ given->rgvarg, nullptr, given->cArgs, 0 };
            VARIANT got;
            r = inner.pdispVal->Invoke(0, &GUID_NULL, 0x400, CALL | GET, { &again }, { &got }, { nullptr }, nullptr);
            clear(inner);
            if (r >= 0 && result) *result = got;
            else if (r >= 0) clear(got);
            return r;
        }
        clear(inner);
    }
    HRESULT r = found->call(face->self, in, result);
    if (r < 0 && (uint32_t(r) >> 16) != 0x8002 && exception) {
        exception->scode = r;
        exception->bstrSource = new_bstr(widen(source));
        char t[40];
        snprintf(t, sizeof t, "0x%08X", uint32_t(r));
        exception->bstrDescription = new_bstr(widen(t));
        return hr(0x80020009);      // DISP_E_EXCEPTION
    }
    return r;
}

HRESULT Enumeration::Next(ULONG count, mbi::out<VARIANT, mbi::times(1)> to, ULONG *got) {
    if (!to) return E_POINTER;
    ULONG n = 0;
    for (; n < count && next < all.size(); n++) to[n] = copy_of(all[next++]);
    for (ULONG i = n; i < count; i++) to[i] = VARIANT();
    if (got) *got = n;
    return n == count ? S_OK : S_FALSE;
}
HRESULT Enumeration::Clone(IEnumVARIANT **out) {
    if (!out) return E_POINTER;
    std::vector<VARIANT> v;
    for (auto &a : all) v.push_back(copy_of(a));
    auto *e = new Enumeration(std::move(v));
    e->next = next;
    *out = e;
    return S_OK;
}

// Files.

std::string mac_path(const std::u16string &path) {
    char at[4096];
    size_t n = host->mac_path(reinterpret_cast<const uint16_t *>(path.c_str()), at, sizeof at);
    return n && n <= sizeof at ? std::string(at) : std::string();
}
std::u16string windows_folder() { return u"C:\\Windows"; }
static DWORD last_error() { return host->get_last_error(); }
bool make_folders(const std::u16string &path) {
    DWORD a = program<DWORD>("kernel32.dll", "GetFileAttributesW", path.c_str());
    if (a != 0xFFFFFFFF) return a & 16;
    size_t slash = path.rfind(u'\\');
    if (slash == std::u16string::npos || slash < 3) return false;
    if (!make_folders(path.substr(0, slash))) return false;
    return program<BOOL>("kernel32.dll", "CreateDirectoryW", path.c_str(), static_cast<void *>(nullptr)) || last_error() == 183;
}
std::string writable(const std::u16string &path, DWORD *error) {
    // Everybody may share it, and it is made if it isn't there.
    HANDLE f = program<HANDLE>("kernel32.dll", "CreateFileW", path.c_str(), DWORD(0x40000000), DWORD(7), static_cast<void *>(nullptr), DWORD(4), DWORD(0x80), HANDLE{0});
    if (f.value == ~0ull || uint32_t(f.value) == 0xFFFFFFFF) { if (error) *error = last_error(); return {}; }
    program<BOOL>("kernel32.dll", "CloseHandle", f);
    if (error) *error = 0;
    return mac_path(path);
}
DWORD move_file(const std::u16string &from, const std::u16string &to) {
    // MOVEFILE_REPLACE_EXISTING and MOVEFILE_COPY_ALLOWED
    return program<BOOL>("kernel32.dll", "MoveFileExW", from.c_str(), to.c_str(), DWORD(3)) ? 0 : last_error();
}
bool delete_file(const std::u16string &path) { return program<BOOL>("kernel32.dll", "DeleteFileW", path.c_str()); }
std::u16string system_folder() { return host->narrow ? u"C:\\Windows\\Sysnative" : u"C:\\Windows\\System32"; }
bool read_file(const std::string &path, std::string &out) {
    int f = open(path.c_str(), O_RDONLY | O_CLOEXEC);
    if (f < 0) return false;
    out.clear();
    char block[65536];
    ssize_t n;
    while ((n = read(f, block, sizeof block)) > 0) out.append(block, size_t(n));
    close(f);
    return n == 0;
}
bool write_file(const std::string &path, const std::string &data) {
    static std::atomic<uint32_t> count;
    std::string next = path + "." + std::to_string(getpid()) + "." + std::to_string(count++) + ".new";
    int f = open(next.c_str(), O_WRONLY | O_CREAT | O_TRUNC | O_CLOEXEC, 0644);
    if (f < 0) return false;
    bool good = write(f, data.data(), data.size()) == ssize_t(data.size());
    close(f);
    if (good && !rename(next.c_str(), path.c_str())) return true;
    unlink(next.c_str());
    return false;
}

// What the program is told of itself.

static std::u16string name_by(const char *module, const char *function) {
    WCHAR t[260] = {};
    DWORD n = 260;
    program<BOOL>(module, function, mbi::out<WCHAR, mbi::fixed(260)>{ t }, mbi::io<DWORD>{ &n });
    return t;
}
std::u16string user_name() { return name_by("advapi32.dll", "GetUserNameW"); }
std::u16string computer_name() { return name_by("kernel32.dll", "GetComputerNameW"); }
std::u16string user_sid() {
    static std::u16string known = [] {
        std::u16string out;
        HANDLE token{0};
        if (!program<BOOL>("advapi32.dll", "OpenProcessToken", HANDLE(~0ull), DWORD(8), mbi::out<HANDLE>{ &token })) return out;
        Reachable user(256);
        DWORD n = 0;
        // TOKEN_USER begins with a pointer to the SID.
        if (program<BOOL>("advapi32.dll", "GetTokenInformation", token, int32_t(1), static_cast<void *>(user.data()), DWORD(256), mbi::out<DWORD>{ &n })) {
            void *text = nullptr;
            if (program<BOOL>("advapi32.dll", "ConvertSidToStringSidW", pointer_at(user.data()), mbi::out<void *>{ &text }) && text) {
                out = static_cast<WCHAR *>(text);
                program<void *>("kernel32.dll", "LocalFree", text);
            }
        }
        program<BOOL>("kernel32.dll", "CloseHandle", token);
        return out;
    }();
    return known;
}
std::u16string expanded(const std::u16string &t) {
    if (t.find('%') == std::u16string::npos) return t;
    std::vector<WCHAR> to(4096);
    DWORD n = program<DWORD>("kernel32.dll", "ExpandEnvironmentStringsW", mbi::wide{ t.c_str() }, mbi::out<WCHAR, mbi::times(2)>{ to.data() }, DWORD(to.size()));
    return n && n <= to.size() ? std::u16string(to.data()) : t;
}
uint64_t file_time() {
    struct timespec now;
    clock_gettime(CLOCK_REALTIME, &now);
    return uint64_t(now.tv_sec + 11644473600ll) * 10000000 + uint64_t(now.tv_nsec) / 100;
}

struct STARTUPINFOW {
    DWORD cb; WCHAR *reserved, *desktop, *title; DWORD x, y, width, height, columns, rows, fill, flags; WORD show, reserved2; void *reserved3; HANDLE in, out, error;
};
MBI_STRUCTURE(STARTUPINFOW, "cb:self reserved:ptr desktop:ptr title:ptr numbers:u32*8 show:u16 reserved2:u16 reserved3:ptr in:handle out:handle error:handle")
struct PROCESS_INFORMATION { HANDLE process, thread; DWORD process_id, thread_id; };
MBI_STRUCTURE(PROCESS_INFORMATION, "process:handle thread:handle process_id:u32 thread_id:u32")
std::vector<mbi_structure> automation_structures() { return { mbi::structure<VARIANT>, mbi::structure<DISPPARAMS>, mbi::structure<EXCEPINFO>, mbi::structure<STARTUPINFOW>, mbi::structure<PROCESS_INFORMATION> }; }

DWORD start_program(const std::u16string &application, const std::u16string &command, const std::u16string &folder, DWORD *id, HANDLE *process, int show) {
    STARTUPINFOW s{};
    s.cb = sizeof s;
    if (show >= 0) { s.flags = 1; s.show = WORD(show); }        // STARTF_USESHOWWINDOW
    PROCESS_INFORMATION p{};
    std::u16string line = command;      // CreateProcess may write to it
    BOOL ok = program<BOOL>("kernel32.dll", "CreateProcessW", mbi::wide{ application.empty() ? nullptr : application.c_str() }, mbi::wide{ line.c_str() }, static_cast<void *>(nullptr), static_cast<void *>(nullptr),
        BOOL(0), DWORD(0), static_cast<void *>(nullptr), mbi::wide{ folder.empty() ? nullptr : folder.c_str() }, mbi::in<STARTUPINFOW>{ &s }, mbi::out<PROCESS_INFORMATION>{ &p });
    if (!ok) { DWORD e = host->get_last_error(); return e ? e : 2; }
    program<BOOL>("kernel32.dll", "CloseHandle", p.thread);
    if (id) *id = p.process_id;
    if (process) *process = p.process; else program<BOOL>("kernel32.dll", "CloseHandle", p.process);
    return 0;
}

static void *thread_main(void *what) {
    std::unique_ptr<std::function<void()>> f(static_cast<std::function<void()> *>(what));
    pthread_setname_np("mast.services");
    program<HRESULT>("ole32.dll", "CoInitializeEx", static_cast<void *>(nullptr), DWORD(0));
    (*f)();
    if (!leaving) { program<void>("ole32.dll", "CoUninitialize"); host->thread_detach(); }
    return nullptr;
}
void start_thread(std::function<void()> what) {
    pthread_attr_t a;
    pthread_attr_init(&a);
    pthread_attr_setdetachstate(&a, PTHREAD_CREATE_DETACHED);
    pthread_attr_setstacksize(&a, 1 << 20);
    pthread_t t;
    auto *f = new std::function<void()>(std::move(what));
    if (pthread_create(&t, &a, thread_main, f)) { delete f; say(MBI_LOG_ERROR, "no thread"); }
    pthread_attr_destroy(&a);
}

// The registry.

Key::Key(HANDLE parent, const std::u16string &path, bool make, bool gone_with_process) {
    int32_t e;
    if (make) e = program<int32_t>("advapi32.dll", "RegCreateKeyExW", parent, mbi::wide{ path.c_str() }, DWORD(0), mbi::wide{ nullptr }, DWORD(gone_with_process), DWORD(0xF003F), static_cast<void *>(nullptr), mbi::out<HANDLE>{ &h }, static_cast<void *>(nullptr));
    else e = program<int32_t>("advapi32.dll", "RegOpenKeyExW", parent, mbi::wide{ path.c_str() }, DWORD(0), DWORD(0x20019), mbi::out<HANDLE>{ &h });
    if (e) h = HANDLE(0);
}
Key::~Key() { if (h.value) program<int32_t>("advapi32.dll", "RegCloseKey", h); }
bool Key::get(const std::u16string &name, DWORD &kind, std::string &data) const {
    if (!h.value) return false;
    std::vector<uint8_t> room(1024);
    for (int turn = 0; turn < 3; turn++) {
        kind = 0;
        std::fill(room.begin(), room.end(), 0);
        DWORD size = DWORD(room.size());
        int32_t e = program<int32_t>("advapi32.dll", "RegQueryValueExW", h, mbi::wide{ name.c_str() }, static_cast<void *>(nullptr), mbi::out<DWORD>{ &kind }, mbi::out<uint8_t, mbi::at(5)>{ room.data() }, mbi::io<DWORD>{ &size });
        if (e == 234) { room.resize(size + 2); continue; }      // ERROR_MORE_DATA
        if (e) return false;
        data.assign(reinterpret_cast<char *>(room.data()), size);
        return true;
    }
    return false;
}
bool Key::text(const std::u16string &name, std::u16string &out) const {
    DWORD kind;
    std::string d;
    if (!get(name, kind, d) || (kind != 1 && kind != 2 && kind != 7)) return false;
    out.assign(reinterpret_cast<const char16_t *>(d.data()), d.size() / 2);
    out = out.c_str();
    if (kind == 2) out = expanded(out);
    return true;
}
bool Key::number(const std::u16string &name, uint64_t &out) const {
    DWORD kind;
    std::string d;
    if (!get(name, kind, d) || (kind != 4 && kind != 11) || d.size() < 4) return false;
    out = 0;
    memcpy(&out, d.data(), kind == 4 ? 4 : std::min<size_t>(8, d.size()));
    return true;
}
bool Key::set(const std::u16string &name, DWORD kind, const void *data, size_t size) const {
    return h.value && !program<int32_t>("advapi32.dll", "RegSetValueExW", h, mbi::wide{ name.c_str() }, DWORD(0), kind, mbi::in<uint8_t, mbi::times(5)>{ static_cast<const uint8_t *>(data) }, DWORD(size));
}
std::vector<std::u16string> Key::keys() const {
    std::vector<std::u16string> all;
    for (DWORD i = 0; h.value; i++) {
        WCHAR name[256] = {};
        DWORD n = 256;
        if (program<int32_t>("advapi32.dll", "RegEnumKeyExW", h, i, mbi::out<WCHAR, mbi::fixed(256)>{ name }, mbi::io<DWORD>{ &n }, static_cast<void *>(nullptr), static_cast<void *>(nullptr), static_cast<void *>(nullptr), static_cast<void *>(nullptr))) break;
        all.push_back(name);
    }
    return all;
}
std::vector<std::u16string> Key::values() const {
    std::vector<std::u16string> all;
    for (DWORD i = 0; h.value; i++) {
        WCHAR name[1024] = {};
        DWORD n = 1024;
        if (program<int32_t>("advapi32.dll", "RegEnumValueW", h, i, mbi::out<WCHAR, mbi::fixed(1024)>{ name }, mbi::io<DWORD>{ &n }, static_cast<void *>(nullptr), static_cast<void *>(nullptr), static_cast<void *>(nullptr), static_cast<void *>(nullptr))) break;
        all.push_back(name);
    }
    return all;
}
bool Key::remove_value(const std::u16string &name) const { return h.value && !program<int32_t>("advapi32.dll", "RegDeleteValueW", h, mbi::wide{ name.c_str() }); }
bool Key::remove_tree(const std::u16string &name) const { return h.value && !program<int32_t>("advapi32.dll", "RegDeleteTreeW", h, mbi::wide{ name.c_str() }); }
