// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// WMI: its interfaces, from Microsoft's documentation of wbemcli.h, and what is behind them: classes, their instances and queries.
#pragma once
#include "automation.hpp"

MBI_FORWARD(IWbemLocator) MBI_FORWARD(IWbemServices) MBI_FORWARD(IWbemClassObject) MBI_FORWARD(IEnumWbemClassObject) MBI_FORWARD(IWbemCallResult) MBI_FORWARD(IWbemObjectSink) MBI_FORWARD(IWbemQualifierSet) MBI_FORWARD(IWbemContext)
MBI_FORWARD(IUnsecuredApartment) MBI_FORWARD(IWbemStatusCodeText) MBI_FORWARD(IWbemRefresher) MBI_FORWARD(IWbemConfigureRefresher)

struct IWbemContext : IUnknown {
    virtual HRESULT Clone(IWbemContext **out) = 0;
    virtual HRESULT GetNames(int32_t flags, mbi::out<void *> names) = 0;
    virtual HRESULT BeginEnumeration(int32_t flags) = 0;
    virtual HRESULT Next(int32_t flags, mbi::out<WCHAR *> name, mbi::out<VARIANT> value) = 0;
    virtual HRESULT EndEnumeration() = 0;
    virtual HRESULT SetValue(const WCHAR *name, int32_t flags, mbi::in<VARIANT> value) = 0;
    virtual HRESULT GetValue(const WCHAR *name, int32_t flags, mbi::out<VARIANT> value) = 0;
    virtual HRESULT DeleteValue(const WCHAR *name, int32_t flags) = 0;
    virtual HRESULT DeleteAll() = 0;
};
MBI_INTERFACE(IWbemContext, IUnknown, "44ACA674-E8FC-11D0-A07C-00C04FB68820", Clone, GetNames, BeginEnumeration, Next, EndEnumeration, SetValue, GetValue, DeleteValue, DeleteAll)
struct IWbemQualifierSet : IUnknown {
    virtual HRESULT Get(const WCHAR *name, int32_t flags, mbi::out<VARIANT> value, int32_t *flavor) = 0;
    virtual HRESULT Put(const WCHAR *name, mbi::in<VARIANT> value, int32_t flavor) = 0;
    virtual HRESULT Delete(const WCHAR *name) = 0;
    virtual HRESULT GetNames(int32_t flags, mbi::out<void *> names) = 0;
    virtual HRESULT BeginEnumeration(int32_t flags) = 0;
    virtual HRESULT Next(int32_t flags, mbi::out<WCHAR *> name, mbi::out<VARIANT> value, int32_t *flavor) = 0;
    virtual HRESULT EndEnumeration() = 0;
};
MBI_INTERFACE(IWbemQualifierSet, IUnknown, "DC12A680-737F-11CF-884D-00AA004B2E24", Get, Put, Delete, GetNames, BeginEnumeration, Next, EndEnumeration)
struct IWbemClassObject : IUnknown {
    virtual HRESULT GetQualifierSet(IWbemQualifierSet **out) = 0;
    virtual HRESULT Get(const WCHAR *name, int32_t flags, mbi::out<VARIANT> value, int32_t *type, int32_t *flavor) = 0;
    virtual HRESULT Put(const WCHAR *name, int32_t flags, mbi::in<VARIANT> value, int32_t type) = 0;
    virtual HRESULT Delete(const WCHAR *name) = 0;
    virtual HRESULT GetNames(const WCHAR *qualifier, int32_t flags, mbi::in<VARIANT> value, mbi::out<void *> names) = 0;
    virtual HRESULT BeginEnumeration(int32_t flags) = 0;
    virtual HRESULT Next(int32_t flags, mbi::out<WCHAR *> name, mbi::out<VARIANT> value, int32_t *type, int32_t *flavor) = 0;
    virtual HRESULT EndEnumeration() = 0;
    virtual HRESULT GetPropertyQualifierSet(const WCHAR *property, IWbemQualifierSet **out) = 0;
    virtual HRESULT Clone(IWbemClassObject **out) = 0;
    virtual HRESULT GetObjectText(int32_t flags, mbi::out<WCHAR *> text) = 0;
    virtual HRESULT SpawnDerivedClass(int32_t flags, IWbemClassObject **out) = 0;
    virtual HRESULT SpawnInstance(int32_t flags, IWbemClassObject **out) = 0;
    virtual HRESULT CompareTo(int32_t flags, IWbemClassObject *other) = 0;
    virtual HRESULT GetPropertyOrigin(const WCHAR *name, mbi::out<WCHAR *> from) = 0;
    virtual HRESULT InheritsFrom(const WCHAR *ancestor) = 0;
    virtual HRESULT GetMethod(const WCHAR *name, int32_t flags, IWbemClassObject **in, IWbemClassObject **out) = 0;
    virtual HRESULT PutMethod(const WCHAR *name, int32_t flags, IWbemClassObject *in, IWbemClassObject *out) = 0;
    virtual HRESULT DeleteMethod(const WCHAR *name) = 0;
    virtual HRESULT BeginMethodEnumeration(int32_t flags) = 0;
    virtual HRESULT NextMethod(int32_t flags, mbi::out<WCHAR *> name, IWbemClassObject **in, IWbemClassObject **out) = 0;
    virtual HRESULT EndMethodEnumeration() = 0;
    virtual HRESULT GetMethodQualifierSet(const WCHAR *method, IWbemQualifierSet **out) = 0;
    virtual HRESULT GetMethodOrigin(const WCHAR *method, mbi::out<WCHAR *> from) = 0;
};
MBI_INTERFACE(IWbemClassObject, IUnknown, "DC12A681-737F-11CF-884D-00AA004B2E24", GetQualifierSet, Get, Put, Delete, GetNames, BeginEnumeration, Next, EndEnumeration, GetPropertyQualifierSet, Clone, GetObjectText, SpawnDerivedClass, SpawnInstance,
    CompareTo, GetPropertyOrigin, InheritsFrom, GetMethod, PutMethod, DeleteMethod, BeginMethodEnumeration, NextMethod, EndMethodEnumeration, GetMethodQualifierSet, GetMethodOrigin)
struct IWbemObjectSink : IUnknown {
    virtual HRESULT Indicate(int32_t count, mbi::in<IWbemClassObject *, mbi::times(1)> objects) = 0;
    virtual HRESULT SetStatus(int32_t flags, HRESULT result, const WCHAR *text, IWbemClassObject *object) = 0;
};
MBI_INTERFACE(IWbemObjectSink, IUnknown, "7C857801-7381-11CF-884D-00AA004B2E24", Indicate, SetStatus)
struct IEnumWbemClassObject : IUnknown {
    virtual HRESULT Reset() = 0;
    virtual HRESULT Next(int32_t timeout, ULONG count, mbi::out<IWbemClassObject *, mbi::times(2)> to, ULONG *got) = 0;
    virtual HRESULT NextAsync(ULONG count, IWbemObjectSink *sink) = 0;
    virtual HRESULT Clone(IEnumWbemClassObject **out) = 0;
    virtual HRESULT Skip(int32_t timeout, ULONG count) = 0;
};
MBI_INTERFACE(IEnumWbemClassObject, IUnknown, "027947E1-D731-11CE-A357-000000000001", Reset, Next, NextAsync, Clone, Skip)
struct IWbemCallResult : IUnknown {
    virtual HRESULT GetResultObject(int32_t timeout, IWbemClassObject **out) = 0;
    virtual HRESULT GetResultString(int32_t timeout, mbi::out<WCHAR *> out) = 0;
    virtual HRESULT GetResultServices(int32_t timeout, IWbemServices **out) = 0;
    virtual HRESULT GetCallStatus(int32_t timeout, int32_t *status) = 0;
};
MBI_INTERFACE(IWbemCallResult, IUnknown, "44ACA675-E8FC-11D0-A07C-00C04FB68820", GetResultObject, GetResultString, GetResultServices, GetCallStatus)
struct IWbemServices : IUnknown {
    virtual HRESULT OpenNamespace(const WCHAR *name, int32_t flags, IWbemContext *context, IWbemServices **out, IWbemCallResult **result) = 0;
    virtual HRESULT CancelAsyncCall(IWbemObjectSink *sink) = 0;
    virtual HRESULT QueryObjectSink(int32_t flags, IWbemObjectSink **out) = 0;
    virtual HRESULT GetObject(const WCHAR *path, int32_t flags, IWbemContext *context, IWbemClassObject **out, IWbemCallResult **result) = 0;
    virtual HRESULT GetObjectAsync(const WCHAR *path, int32_t flags, IWbemContext *context, IWbemObjectSink *sink) = 0;
    virtual HRESULT PutClass(IWbemClassObject *object, int32_t flags, IWbemContext *context, IWbemCallResult **result) = 0;
    virtual HRESULT PutClassAsync(IWbemClassObject *object, int32_t flags, IWbemContext *context, IWbemObjectSink *sink) = 0;
    virtual HRESULT DeleteClass(const WCHAR *name, int32_t flags, IWbemContext *context, IWbemCallResult **result) = 0;
    virtual HRESULT DeleteClassAsync(const WCHAR *name, int32_t flags, IWbemContext *context, IWbemObjectSink *sink) = 0;
    virtual HRESULT CreateClassEnum(const WCHAR *super, int32_t flags, IWbemContext *context, IEnumWbemClassObject **out) = 0;
    virtual HRESULT CreateClassEnumAsync(const WCHAR *super, int32_t flags, IWbemContext *context, IWbemObjectSink *sink) = 0;
    virtual HRESULT PutInstance(IWbemClassObject *object, int32_t flags, IWbemContext *context, IWbemCallResult **result) = 0;
    virtual HRESULT PutInstanceAsync(IWbemClassObject *object, int32_t flags, IWbemContext *context, IWbemObjectSink *sink) = 0;
    virtual HRESULT DeleteInstance(const WCHAR *path, int32_t flags, IWbemContext *context, IWbemCallResult **result) = 0;
    virtual HRESULT DeleteInstanceAsync(const WCHAR *path, int32_t flags, IWbemContext *context, IWbemObjectSink *sink) = 0;
    virtual HRESULT CreateInstanceEnum(const WCHAR *filter, int32_t flags, IWbemContext *context, IEnumWbemClassObject **out) = 0;
    virtual HRESULT CreateInstanceEnumAsync(const WCHAR *filter, int32_t flags, IWbemContext *context, IWbemObjectSink *sink) = 0;
    virtual HRESULT ExecQuery(const WCHAR *language, const WCHAR *query, int32_t flags, IWbemContext *context, IEnumWbemClassObject **out) = 0;
    virtual HRESULT ExecQueryAsync(const WCHAR *language, const WCHAR *query, int32_t flags, IWbemContext *context, IWbemObjectSink *sink) = 0;
    virtual HRESULT ExecNotificationQuery(const WCHAR *language, const WCHAR *query, int32_t flags, IWbemContext *context, IEnumWbemClassObject **out) = 0;
    virtual HRESULT ExecNotificationQueryAsync(const WCHAR *language, const WCHAR *query, int32_t flags, IWbemContext *context, IWbemObjectSink *sink) = 0;
    virtual HRESULT ExecMethod(const WCHAR *path, const WCHAR *method, int32_t flags, IWbemContext *context, IWbemClassObject *in, IWbemClassObject **out, IWbemCallResult **result) = 0;
    virtual HRESULT ExecMethodAsync(const WCHAR *path, const WCHAR *method, int32_t flags, IWbemContext *context, IWbemClassObject *in, IWbemObjectSink *sink) = 0;
};
MBI_INTERFACE(IWbemServices, IUnknown, "9556DC99-828C-11CF-A37E-00AA003240C7", OpenNamespace, CancelAsyncCall, QueryObjectSink, GetObject, GetObjectAsync, PutClass, PutClassAsync, DeleteClass, DeleteClassAsync, CreateClassEnum, CreateClassEnumAsync,
    PutInstance, PutInstanceAsync, DeleteInstance, DeleteInstanceAsync, CreateInstanceEnum, CreateInstanceEnumAsync, ExecQuery, ExecQueryAsync, ExecNotificationQuery, ExecNotificationQueryAsync, ExecMethod, ExecMethodAsync)
struct IWbemLocator : IUnknown {
    virtual HRESULT ConnectServer(const WCHAR *space, const WCHAR *user, const WCHAR *password, const WCHAR *locale, int32_t flags, const WCHAR *authority, IWbemContext *context, IWbemServices **out) = 0;
};
MBI_INTERFACE(IWbemLocator, IUnknown, "DC12A687-737F-11CF-884D-00AA004B2E24", ConnectServer)
struct IUnsecuredApartment : IUnknown { virtual HRESULT CreateObjectStub(IUnknown *object, IUnknown **stub) = 0; };
MBI_INTERFACE(IUnsecuredApartment, IUnknown, "1CFABA8C-1523-11D1-AD79-00C04FD8FDFF", CreateObjectStub)
struct IWbemStatusCodeText : IUnknown {
    virtual HRESULT GetErrorCodeText(HRESULT code, DWORD locale, int32_t flags, mbi::out<WCHAR *> text) = 0;
    virtual HRESULT GetFacilityCodeText(HRESULT code, DWORD locale, int32_t flags, mbi::out<WCHAR *> text) = 0;
};
MBI_INTERFACE(IWbemStatusCodeText, IUnknown, "EB87E1BC-3233-11D2-AEC9-00C04FB68820", GetErrorCodeText, GetFacilityCodeText)
struct IWbemRefresher : IUnknown { virtual HRESULT Refresh(int32_t flags) = 0; };
MBI_INTERFACE(IWbemRefresher, IUnknown, "49353C99-516B-11D1-AEA6-00C04FB68820", Refresh)
struct IWbemConfigureRefresher : IUnknown {
    virtual HRESULT AddObjectByPath(IWbemServices *space, const WCHAR *path, int32_t flags, IWbemContext *context, IWbemClassObject **out, int32_t *id) = 0;
    virtual HRESULT AddObjectByTemplate(IWbemServices *space, IWbemClassObject *of, int32_t flags, IWbemContext *context, IWbemClassObject **out, int32_t *id) = 0;
    virtual HRESULT AddRefresher(IWbemRefresher *refresher, int32_t flags, int32_t *id) = 0;
    virtual HRESULT Remove(int32_t id, int32_t flags) = 0;
    virtual HRESULT AddEnum(IWbemServices *space, const WCHAR *name, int32_t flags, IWbemContext *context, IUnknown **out, int32_t *id) = 0;
};
MBI_INTERFACE(IWbemConfigureRefresher, IUnknown, "49353C92-516B-11D1-AEA6-00C04FB68820", AddObjectByPath, AddObjectByTemplate, AddRefresher, Remove, AddEnum)

namespace wmi {
constexpr HRESULT FAILED_ = hr(0x80041001), NOT_FOUND = hr(0x80041002), TYPE_MISMATCH = hr(0x80041005), INVALID_PARAMETER = hr(0x80041008), NOT_SUPPORTED = hr(0x8004100C), INVALID_NAMESPACE = hr(0x8004100E),
    INVALID_CLASS = hr(0x80041010), INVALID_OPERATION = hr(0x80041016), INVALID_QUERY = hr(0x80041017), INVALID_QUERY_TYPE = hr(0x80041018), READ_ONLY = hr(0x80041023), NOT_CAPABLE = hr(0x80041024),
    INVALID_METHOD = hr(0x8004102E), INVALID_METHOD_PARAMETERS = hr(0x8004102F), INVALID_OBJECT_PATH = hr(0x8004103A), LOCAL_CREDENTIALS = hr(0x80041064), NO_MORE_DATA = 0x40005;
// CIMTYPE.
enum : int32_t { SINT16 = 2, SINT32 = 3, REAL32 = 4, REAL64 = 5, STRING = 8, BOOLEAN = 11, OBJECT = 13, UINT8 = 17, UINT16 = 18, UINT32 = 19, SINT64 = 20, UINT64 = 21, DATETIME = 101, REFERENCE = 102, ARRAY = 0x2000 };

struct Value {
    enum Kind { NONE, NUMBER, REAL, TEXT, TRUTH, LIST } kind = NONE;
    int64_t n = 0;
    double r = 0;
    std::u16string t;
    std::vector<Value> list;
    Value() = default;
    template <class T> requires(std::is_integral_v<T> && !std::is_same_v<T, bool>) Value(T v) : kind(NUMBER), n(int64_t(v)) {}
    Value(bool v) : kind(TRUTH), n(v) {}
    Value(double v) : kind(REAL), r(v) {}
    Value(const char16_t *v) : kind(TEXT), t(v) {}
    Value(std::u16string v) : kind(TEXT), t(std::move(v)) {}
    Value(std::vector<Value> v) : kind(LIST), list(std::move(v)) {}
};
struct Property { std::u16string name; int32_t type; bool key; Value value; };
struct Class;
struct Method { std::u16string name; std::vector<Property> in, out; HRESULT (*call)(const struct Thing *of, const std::vector<Property> &in, std::vector<Property> &out); bool of_class; };
using Row = std::map<std::u16string, Value>;
struct Class {
    std::u16string name, super, space;
    std::vector<Property> properties;
    std::function<void(std::vector<Row> &)> rows;           // or none, for a class that has no instances
    std::vector<Method> methods;
    bool singleton = false;
};
// An instance, a class, or the parameters of a method, which have no class of their own.
struct Thing {
    const Class *of = nullptr;
    bool instance = false;
    std::u16string name;                                    // for one without a class
    std::vector<Property> properties;
    Property *find(const std::u16string &n) { for (auto &p : properties) if (same(p.name, n)) return &p; return nullptr; }
    const Property *find(const std::u16string &n) const { return const_cast<Thing *>(this)->find(n); }
    std::u16string path() const;                            // Class.Key="value", or empty
    bool system(const std::u16string &n, Value &v, int32_t &type) const;
};
const std::vector<Class> &classes();
const Class *find_class(const std::u16string &space, const std::u16string &name);
std::vector<const Class *> ancestors(const Class *c);       // those that are known here
bool derives(const Class *c, const std::u16string &from);
bool space_known(const std::u16string &s);                  // in small letters, with single backslashes
std::vector<Thing> instances(const std::u16string &space, const Class *c, bool deep = true);
Thing class_thing(const Class *c);
struct Query { bool all = false; std::vector<std::u16string> chosen; std::u16string from; std::function<bool(const Thing &)> fits; std::vector<std::u16string> asked; bool meta = false; };
bool parse(const std::u16string &text, Query &out);
HRESULT ask(const std::u16string &space, const std::u16string &text, std::vector<Thing> &out);
HRESULT by_path(const std::u16string &space, const std::u16string &path, Thing &out);
HRESULT call(const std::u16string &space, const std::u16string &path, const std::u16string &method, const Thing *in, Thing &out);
VARIANT to_variant(const Value &v, int32_t type);
bool from_variant(const VARIANT &v, int32_t type, Value &out);
std::u16string text_of_thing(const Thing &t);
std::u16string to_text(const Value &v);
HRESULT connect(const std::u16string &given, std::u16string &space);
} // namespace wmi
HRESULT wbemprox_class(const GUID &clsid, const GUID &iid, mbi::any out);
HRESULT wbemdisp_class(const GUID &clsid, const GUID &iid, mbi::any out);
std::vector<mbi_interface> wmi_interfaces();
std::vector<mbi_interface> wbemdisp_interfaces();
