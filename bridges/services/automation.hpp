// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// Automation for the services' objects: VARIANT, BSTR, arrays, and IDispatch made from the same declarations as the
// interfaces themselves. And the functions of the program's own system DLLs, called with types that the compiler checks.
// From Microsoft's documentation of oaidl.h and oleauto.h.
#pragma once
#include <functional>
#include <map>
#include <memory>
#include <mutex>
#include <string>
#include <vector>
#include "../common/windows.hpp"

constexpr HRESULT DISP_E_MEMBERNOTFOUND = hr(0x80020003), DISP_E_PARAMNOTFOUND = hr(0x80020004), DISP_E_TYPEMISMATCH = hr(0x80020005),
    DISP_E_UNKNOWNNAME = hr(0x80020006), DISP_E_NONAMEDARGS = hr(0x80020007), DISP_E_OVERFLOW = hr(0x8002000A), DISP_E_BADINDEX = hr(0x8002000B), DISP_E_BADPARAMCOUNT = hr(0x8002000E),
    CLASS_E_CLASSNOTAVAILABLE_ = CLASS_E_CLASSNOTAVAILABLE;
constexpr HRESULT from_win32(DWORD e) { return e ? hr(0x80070000 | (e & 0xFFFF)) : S_OK; }

enum VARIANT_BOOL : int16_t { VARIANT_FALSE = 0, VARIANT_TRUE = -1 };
constexpr VARIANT_BOOL truth(bool b) { return b ? VARIANT_TRUE : VARIANT_FALSE; }
enum : WORD { VT_EMPTY = 0, VT_NULL = 1, VT_I2 = 2, VT_I4 = 3, VT_R4 = 4, VT_R8 = 5, VT_CY = 6, VT_DATE = 7, VT_BSTR = 8, VT_DISPATCH = 9, VT_ERROR = 10, VT_BOOL = 11, VT_VARIANT = 12,
    VT_UNKNOWN = 13, VT_I1 = 16, VT_UI1 = 17, VT_UI2 = 18, VT_UI4 = 19, VT_I8 = 20, VT_UI8 = 21, VT_INT = 22, VT_UINT = 23, VT_ARRAY = 0x2000, VT_BYREF = 0x4000 };

MBI_FORWARD(IDispatch) MBI_FORWARD(IEnumVARIANT)
struct VARIANT {
    WORD vt = 0, reserved[3] = {};
    union {
        int64_t llVal; int32_t lVal; int16_t iVal; int8_t cVal; uint8_t bVal; uint16_t uiVal; uint32_t ulVal; float fltVal; double dblVal; VARIANT_BOOL boolVal;
        WCHAR *bstrVal; IUnknown *punkVal; IDispatch *pdispVal; void *parray; void *byref; void *record[2];
    };
    VARIANT() : record{} {}
};
static_assert(sizeof(VARIANT) == 24);
// What a VARIANT has goes over by its kind. An array and what is given by reference are the program's own memory.
MBI_STRUCTURE(VARIANT, "vt:u16 reserved:u16*3 value:union:ptr@vt&0x6000|object:IUnknown@vt=13|object:IDispatch@vt=9|ptr@vt=8|size*2@vt=36|u64")
struct DISPPARAMS { VARIANT *rgvarg; int32_t *rgdispidNamedArgs; UINT cArgs, cNamedArgs; };
MBI_STRUCTURE(DISPPARAMS, "rgvarg:ptr>VARIANT*cArgs rgdispidNamedArgs:ptr cArgs:u32 cNamedArgs:u32")
struct EXCEPINFO { WORD wCode, wReserved; WCHAR *bstrSource, *bstrDescription, *bstrHelpFile; DWORD dwHelpContext; void *pvReserved, *pfnDeferredFillIn; int32_t scode; };
MBI_STRUCTURE(EXCEPINFO, "wCode:u16 wReserved:u16 bstrSource:ptr bstrDescription:ptr bstrHelpFile:ptr dwHelpContext:u32 pvReserved:ptr pfnDeferredFillIn:ptr scode:i32")

struct IDispatch : IUnknown {
    virtual HRESULT GetTypeInfoCount(UINT *count) = 0;
    virtual HRESULT GetTypeInfo(UINT which, DWORD locale, mbi::out<void *> out) = 0;
    virtual HRESULT GetIDsOfNames(const GUID *reserved, mbi::in<mbi::wide, mbi::times(3)> names, UINT count, DWORD locale, int32_t *ids) = 0;
    virtual HRESULT Invoke(int32_t id, const GUID *reserved, DWORD locale, WORD flags, mbi::in<DISPPARAMS> given, mbi::out<VARIANT> result, mbi::out<EXCEPINFO> exception, UINT *wrong) = 0;
};
MBI_INTERFACE(IDispatch, IUnknown, "00020400-0000-0000-C000-000000000046", GetTypeInfoCount, GetTypeInfo, GetIDsOfNames, Invoke)
struct IEnumVARIANT : IUnknown {
    virtual HRESULT Next(ULONG count, mbi::out<VARIANT, mbi::times(1)> to, ULONG *got) = 0;
    virtual HRESULT Skip(ULONG count) = 0;
    virtual HRESULT Reset() = 0;
    virtual HRESULT Clone(IEnumVARIANT **out) = 0;
};
MBI_INTERFACE(IEnumVARIANT, IUnknown, "00020404-0000-0000-C000-000000000046", Next, Skip, Reset, Clone)

// The program's own system functions. The types of the arguments are what Mast converts by, see mbi.hpp.
template <class T> uint64_t as_value(const T &v) {
    if constexpr (requires { v.to; }) return reinterpret_cast<uint64_t>(v.to);
    else if constexpr (requires { v.at; }) return reinterpret_cast<uint64_t>(v.at);
    else if constexpr (mbi::is_handle<T>) return v.value;
    else if constexpr (std::is_pointer_v<T>) return reinterpret_cast<uint64_t>(v);
    else if constexpr (std::is_floating_point_v<T>) { uint64_t out = 0; memcpy(&out, &v, sizeof v); return out; }
    else return static_cast<uint64_t>(v);
}
mbi_addr system_function(const char *module, const char *name);
template <class R, class... A> R program(const char *module, const char *name, A... a) {
    mbi_addr f = system_function(module, name);
    if (!f) { if constexpr (std::is_void_v<R>) return; else return R{}; }
    uint64_t values[] = { as_value(a)..., 0 };
    uint64_t r = host->call_program(f, mbi::function<R (*)(A...)>::named_types.at, values);
    if constexpr (std::is_void_v<R>) return;
    else if constexpr (std::is_pointer_v<R>) return reinterpret_cast<R>(r);
    else if constexpr (std::is_floating_point_v<R>) { R out; memcpy(&out, &r, sizeof out); return out; }
    else return static_cast<R>(r);
}

// Text that the program frees with SysFreeString.
WCHAR *new_bstr(const std::u16string &text);
void free_bstr(WCHAR *text);
std::u16string text_of(const WCHAR *bstr);              // of a BSTR or of zero-ended text; empty for NULL
HRESULT give(mbi::out<WCHAR *> out, const std::u16string &text);        // as a BSTR
HRESULT give_task(mbi::out<WCHAR *> out, const std::u16string &text);   // from CoTaskMemAlloc
std::u16string lower(std::u16string t);
bool same(const std::u16string &a, const std::u16string &b);            // without regard to case
std::u16string number(int64_t n);
std::u16string guid_text(const GUID &id);                               // {…}
bool read_guid(const std::u16string &text, GUID &out);

// VARIANTs. Those that `put` makes belong to who gets them.
template <class I> const mbi_interface *known_as() { return &mbi::interface<I>; }
VARIANT of_text(const std::u16string &t);
VARIANT of_number(int32_t n);
VARIANT of_bool(bool b);
VARIANT of_object(IDispatch *taken);                    // takes the reference
VARIANT of_unknown(IUnknown *taken, const mbi_interface *as);
VARIANT copy_of(const VARIANT &v);
void clear(VARIANT &v);
// The value itself, where a VARIANT leads to another or to a value by reference.
VARIANT plain(const VARIANT &v);
bool missing(const VARIANT &v);                         // empty, or an argument that was left out
HRESULT to_number(const VARIANT &v, int64_t &out);
HRESULT to_real(const VARIANT &v, double &out);
HRESULT to_text(const VARIANT &v, std::u16string &out);
HRESULT to_truth(const VARIANT &v, bool &out);
HRESULT to_object(const VARIANT &v, const GUID &iid, void **out);       // with a reference
std::u16string as_text(const VARIANT &v);
int32_t as_number(const VARIANT &v, int32_t otherwise = 0);

// Arrays are the program's oleaut32's own.
VARIANT array_of(WORD kind, const std::vector<VARIANT> &elements);      // the elements stay the caller's
bool elements_of(const VARIANT &v, std::vector<VARIANT> &out);          // each to be cleared
VARIANT bytes_array(const void *data, size_t size);
bool bytes_of(const VARIANT &v, std::string &out);

// IDispatch. What each kind of argument becomes on its way in, and each result on its way out.
template <class T> struct In;
template <> struct In<int32_t> { int64_t v = 0; HRESULT take(const VARIANT &a) { return to_number(a, v); } int32_t get() { return static_cast<int32_t>(v); } };
template <> struct In<uint32_t> { int64_t v = 0; HRESULT take(const VARIANT &a) { return to_number(a, v); } uint32_t get() { return static_cast<uint32_t>(v); } };
template <> struct In<int16_t> { int64_t v = 0; HRESULT take(const VARIANT &a) { return to_number(a, v); } int16_t get() { return static_cast<int16_t>(v); } };
template <> struct In<uint8_t> { int64_t v = 0; HRESULT take(const VARIANT &a) { return to_number(a, v); } uint8_t get() { return static_cast<uint8_t>(v); } };
template <> struct In<double> { double v = 0; HRESULT take(const VARIANT &a) { return to_real(a, v); } double get() { return v; } };
template <> struct In<VARIANT_BOOL> { bool v = false; HRESULT take(const VARIANT &a) { return to_truth(a, v); } VARIANT_BOOL get() { return truth(v); } };
template <> struct In<const WCHAR *> {
    std::u16string v; bool given = false;
    HRESULT take(const VARIANT &a) { given = true; return to_text(a, v); }
    const WCHAR *get() { return given ? v.c_str() : nullptr; }
};
template <> struct In<VARIANT> { VARIANT v; HRESULT take(const VARIANT &a) { v = a; return S_OK; } VARIANT get() { if (!v.vt) { v.vt = VT_ERROR; v.lVal = DISP_E_PARAMNOTFOUND; } return v; } };
template <class I> requires mbi::known<I> struct In<I *> {
    Ref<I> v;
    HRESULT take(const VARIANT &a) { void *p = nullptr; HRESULT r = to_object(a, mbi::iid<I>, &p); v = Ref<I>(static_cast<I *>(p)); return r; }
    I *get() { return v.get(); }
};
template <class T> struct Out { static constexpr bool is = false; };
template <> struct Out<int32_t *> { static constexpr bool is = true; int32_t v = 0; int32_t *get() { return &v; } VARIANT give() { return of_number(v); } };
template <> struct Out<int16_t *> { static constexpr bool is = true; int16_t v = 0; int16_t *get() { return &v; } VARIANT give() { VARIANT r; r.vt = VT_I2; r.iVal = v; return r; } };
template <> struct Out<double *> { static constexpr bool is = true; double v = 0; double *get() { return &v; } VARIANT give() { VARIANT r; r.vt = VT_R8; r.dblVal = v; return r; } };
template <> struct Out<VARIANT_BOOL *> { static constexpr bool is = true; VARIANT_BOOL v{}; VARIANT_BOOL *get() { return &v; } VARIANT give() { return of_bool(v != 0); } };
template <> struct Out<mbi::out<WCHAR *>> { static constexpr bool is = true; WCHAR *v = nullptr; mbi::out<WCHAR *> get() { return { &v }; } VARIANT give() { VARIANT r; r.vt = VT_BSTR; r.bstrVal = v; return r; } };
template <> struct Out<mbi::out<VARIANT>> { static constexpr bool is = true; VARIANT v; mbi::out<VARIANT> get() { return { &v }; } VARIANT give() { return v; } };
template <class I> requires mbi::known<I> struct Out<I **> {
    static constexpr bool is = true;
    I *v = nullptr;
    I **get() { return &v; }
    VARIANT give() { if constexpr (std::is_base_of_v<IDispatch, I>) return of_object(v); else return of_unknown(v, known_as<I>()); }
};
// Date is a double with a kind of its own: days since 30 December 1899, local time.
struct DATE { double value; };
template <> struct Out<DATE *> { static constexpr bool is = true; DATE v{}; DATE *get() { return &v; } VARIANT give() { VARIANT r; r.vt = VT_DATE; r.dblVal = v.value; return r; } };
template <> struct Out<uint32_t *> { static constexpr bool is = true; uint32_t v = 0; uint32_t *get() { return &v; } VARIANT give() { return of_number(int32_t(v)); } };

struct Member {
    const char *name;           // as declared: get_Name, put_Name, putref_Name or a method's
    HRESULT (*call)(void *self, const std::vector<VARIANT> &given, VARIANT *result);
};
template <auto M> struct Caller;
template <class C, class... A, HRESULT (C::*M)(A...)> struct Caller<M> {
    using All = std::tuple<A...>;
    static constexpr size_t count = sizeof...(A);
    template <size_t i> using At = std::tuple_element_t<i, All>;
    static constexpr bool gives = [] { if constexpr (count == 0) return false; else return Out<At<count - 1>>::is; }();
    template <size_t... i> static HRESULT with(C *self, const std::vector<VARIANT> &given, VARIANT *result, std::index_sequence<i...>) {
        std::tuple<In<At<i>>...> in;
        HRESULT r = S_OK;
        ((void)(r >= 0 && i < given.size() && !(given[i].vt == VT_ERROR && given[i].lVal == DISP_E_PARAMNOTFOUND) && (r = std::get<i>(in).take(given[i])) < 0), ...);
        if (r < 0) return r;
        if constexpr (gives) {
            Out<At<count - 1>> out;
            r = (self->*M)(std::get<i>(in).get()..., out.get());
            if (r >= 0) { VARIANT v = out.give(); if (result) *result = v; else clear(v); }
        } else r = (self->*M)(std::get<i>(in).get()...);
        return r;
    }
    static HRESULT call(void *self, const std::vector<VARIANT> &given, VARIANT *result) {
        constexpr size_t n = gives ? count - 1 : count;
        if (given.size() > n) return DISP_E_BADPARAMCOUNT;
        return with(static_cast<C *>(self), given, result, std::make_index_sequence<n>{});
    }
};
template <class T> struct automation;
template <class T> inline constexpr const char *value_member = "Item";      // the one that an object stands for by itself
template <class T> void collect(std::vector<Member> &all) {
    using B = typename mbi::describe<T>::base;
    if constexpr (!std::is_same_v<B, IDispatch> && !std::is_same_v<B, IUnknown>) collect<B>(all);
    for (auto &m : automation<T>::own()) all.push_back(m);
}
template <class T> const std::vector<Member> &members() { static const auto all = [] { std::vector<Member> a; collect<T>(a); return a; }(); return all; }

// The members of one interface, or of several of an object: which has them, and by which address it is called.
struct Face { const std::vector<Member> *members; void *self; const char *value; };
HRESULT find_names(const std::vector<Face> &faces, const mbi::wide *names, UINT count, int32_t *ids);
HRESULT call_member(const std::vector<Face> &faces, int32_t id, WORD flags, const DISPPARAMS *given, VARIANT *result, EXCEPINFO *exception, const char *source);

// Of an interface that is for scripts too: MBI_INTERFACE's line, and the members of its IDispatch from the same names.
#define DUAL_EACH(...) __VA_OPT__(MBI_EXPAND(DUAL_ONE(__VA_ARGS__)))
#define DUAL_ONE(m, ...) Member{ #m, Caller<&self::m>::call } __VA_OPT__(, DUAL_AGAIN MBI_PARENS (__VA_ARGS__))
#define DUAL_AGAIN() DUAL_ONE
#define DUAL(type, parent, id, ...) \
    MBI_INTERFACE(type, parent, id, __VA_ARGS__) \
    template <> struct automation<type> { using self = type; static std::vector<Member> own() { return { DUAL_EACH(__VA_ARGS__) }; } };
// A property that can be set, in a list of names; and in a declaration, with what `get` fills and what `put` takes.
#define RW(name) get_##name, put_##name
#define PROPERTY(out_type, in_type, name) virtual HRESULT get_##name(out_type out) = 0; virtual HRESULT put_##name(in_type in) = 0;
#define TEXT_PROPERTY(name) PROPERTY(mbi::out<WCHAR *>, const WCHAR *, name)
#define BOOL_PROPERTY(name) PROPERTY(VARIANT_BOOL *, VARIANT_BOOL, name)
#define NUMBER_PROPERTY(name) PROPERTY(int32_t *, int32_t, name)

// An object of dual interfaces, D first. Those that aren't dual come after.
template <class T> inline constexpr bool is_dual = requires { automation<T>::own(); };
template <class D, class... More> class Automation : public Object<D, More...> {
    std::vector<Face> faces() {
        std::vector<Face> f{ { &members<D>(), static_cast<D *>(this), value_member<D> } };
        ([&] { if constexpr (is_dual<More>) f.push_back({ &members<More>(), static_cast<More *>(this), nullptr }); }(), ...);
        return f;
    }
public:
    HRESULT GetTypeInfoCount(UINT *count) override { if (!count) return E_POINTER; *count = 0; return S_OK; }
    HRESULT GetTypeInfo(UINT, DWORD, mbi::out<void *> out) override { if (out) *out = nullptr; return DISP_E_BADINDEX; }
    HRESULT GetIDsOfNames(const GUID *, mbi::in<mbi::wide, mbi::times(3)> names, UINT count, DWORD, int32_t *ids) override { return !names || !ids ? E_POINTER : find_names(faces(), names, count, ids); }
    HRESULT Invoke(int32_t id, const GUID *, DWORD, WORD flags, mbi::in<DISPPARAMS> given, mbi::out<VARIANT> result, mbi::out<EXCEPINFO> exception, UINT *) override {
        return call_member(faces(), id, flags, given, result, exception, mbi::describe<D>::name + 1);
    }
};

// What For Each goes through.
class Enumeration final : public Object<IEnumVARIANT> {
    std::vector<VARIANT> all;
    size_t next = 0;
public:
    explicit Enumeration(std::vector<VARIANT> taken) : all(std::move(taken)) {}
    ~Enumeration() override { for (auto &v : all) clear(v); }
    HRESULT Next(ULONG count, mbi::out<VARIANT, mbi::times(1)> to, ULONG *got) override;
    HRESULT Skip(ULONG count) override { if (count > all.size() - next) { next = all.size(); return S_FALSE; } next += count; return S_OK; }
    HRESULT Reset() override { next = 0; return S_OK; }
    HRESULT Clone(IEnumVARIANT **out) override;
};
template <class T> HRESULT enumerate(const std::vector<Ref<T>> &all, IUnknown **out) {
    if (!out) return E_POINTER;
    std::vector<VARIANT> v;
    for (auto &o : all) v.push_back(of_object(Ref<T>(o).give()));
    *out = static_cast<IEnumVARIANT *>(new Enumeration(std::move(v)));
    host->expose_object(*out, &mbi::interface<IEnumVARIANT>);
    return S_OK;
}

// Files of the container, by the program's names. Empty if there is no such place.
std::string mac_path(const std::u16string &path);
std::u16string windows_folder();
// C: is the container's folder over the package's own, which nobody may write: what is made here goes through the program's
// functions, so that it is in the container, and only then has a Mac path that may be written.
bool make_folders(const std::u16string &path);
std::string writable(const std::u16string &path, DWORD *error = nullptr);   // the Mac's path of a file, made if it isn't there; or empty
DWORD move_file(const std::u16string &from, const std::u16string &to);      // over what is there; 0 or an error
bool delete_file(const std::u16string &path);
std::u16string system_folder();                                             // System32, for 32-bit programs too
bool read_file(const std::string &path, std::string &out);
bool write_file(const std::string &path, const std::string &data);      // all of it or nothing
std::u16string user_name();
std::u16string computer_name();
std::u16string user_sid();
std::u16string expanded(const std::u16string &text);                    // %NAME%
uint64_t file_time();                                                   // now, in units of 100 ns since 1601
// Starts a program as CreateProcess does. The process's handle is the caller's to close, if it wants it.
DWORD start_program(const std::u16string &application, const std::u16string &command, const std::u16string &folder, DWORD *id, HANDLE *process, int show = -1);
// A thread that may call the program: with a large stack, in the multithreaded apartment.
void start_thread(std::function<void()> what);
extern std::atomic<bool> leaving;                                       // the program ends: no more calls of its code

// Registry, below a root: 0x80000002 HKEY_LOCAL_MACHINE, 0x80000001 HKEY_CURRENT_USER.
constexpr uint32_t HKLM = 0x80000002, HKCU = 0x80000001;
class Key {
    HANDLE h{0};
public:
    Key() = default;
    Key(HANDLE parent, const std::u16string &path, bool make = false, bool gone_with_process = false);
    static HANDLE root(uint32_t which) { return HANDLE(uint64_t(int64_t(int32_t(which)))); }
    Key(Key &&o) noexcept : h(std::exchange(o.h, HANDLE(0))) {}
    Key &operator=(Key o) noexcept { std::swap(h.value, o.h.value); return *this; }
    ~Key();
    explicit operator bool() const { return h.value != 0; }
    HANDLE handle() const { return h; }
    bool get(const std::u16string &name, DWORD &kind, std::string &data) const;
    bool text(const std::u16string &name, std::u16string &out) const;
    bool number(const std::u16string &name, uint64_t &out) const;
    bool set(const std::u16string &name, DWORD kind, const void *data, size_t size) const;
    bool set(const std::u16string &name, const std::u16string &text) const { return set(name, 1, text.c_str(), text.size() * 2 + 2); }
    std::vector<std::u16string> keys() const;
    std::vector<std::u16string> values() const;
    bool remove_value(const std::u16string &name) const;
    bool remove_tree(const std::u16string &name) const;
};
