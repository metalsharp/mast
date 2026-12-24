// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// wbemdisp.dll: WMI for scripts, as `GetObject("winmgmts:...")` and WbemScripting.SWbemLocator give it, from Microsoft's
// documentation of the scripting API. Its objects are for late binding only: they answer IDispatch and not the ISWbem
// interfaces, which programs that are compiled don't use, having those of wbemprox.dll.
#include "wmi.hpp"
#include <algorithm>

using namespace wmi;

MBI_FORWARD(IParseDisplayName)
struct IParseDisplayName : IUnknown { virtual HRESULT ParseDisplayName(IUnknown *context, const WCHAR *name, ULONG *eaten, IUnknown **moniker) = 0; };
MBI_INTERFACE(IParseDisplayName, IUnknown, "0000011A-0000-0000-C000-000000000046", ParseDisplayName)

namespace {
constexpr WORD METHOD = 1, GET = 2, PUT = 4;
using Arguments = std::vector<VARIANT>;                     // in the order in which they are written
// Names have numbers, the same for every object here.
int32_t number_of(const std::u16string &name) {
    static std::mutex lock;
    static auto *all = new std::map<std::u16string, int32_t>;
    std::lock_guard g(lock);
    return all->try_emplace(lower(name), int32_t(all->size()) + 1).first->second;
}
class Script : public Object<IDispatch> {
protected:
    using Call = std::function<HRESULT(WORD how, const Arguments &given, VARIANT &out)>;
    std::map<int32_t, Call> members;
    Call itself, each;                                      // by its value, and For Each
    void method(const char16_t *name, Call c) { members[number_of(name)] = std::move(c); }
    void value(const char16_t *name, std::function<VARIANT()> get) { method(name, [get](WORD how, const Arguments &, VARIANT &out) { if (!(how & GET)) return READ_ONLY; out = get(); return S_OK; }); }
    // One that can be set, and that nothing comes of.
    void setting(const char16_t *name, int32_t at_first) {
        auto v = std::make_shared<int32_t>(at_first);
        method(name, [v](WORD how, const Arguments &given, VARIANT &out) { if (how & PUT) { if (given.empty()) return DISP_E_BADPARAMCOUNT; *v = as_number(given[0]); } else out = of_number(*v); return S_OK; });
    }
public:
    HRESULT GetTypeInfoCount(UINT *count) override { if (!count) return E_POINTER; *count = 0; return S_OK; }
    HRESULT GetTypeInfo(UINT, DWORD, mbi::out<void *> out) override { if (out) *out = nullptr; return DISP_E_BADINDEX; }
    HRESULT GetIDsOfNames(const GUID *, mbi::in<mbi::wide, mbi::times(3)> names, UINT count, DWORD, int32_t *ids) override {
        if (!names || !ids || !count) return E_POINTER;
        for (UINT i = 0; i < count; i++) ids[i] = -1;
        int32_t id = number_of(names[0].at);
        if (!members.count(id)) return DISP_E_UNKNOWNNAME;
        ids[0] = id;
        return count == 1 ? S_OK : DISP_E_UNKNOWNNAME;
    }
    HRESULT Invoke(int32_t id, const GUID *, DWORD, WORD flags, mbi::in<DISPPARAMS> given, mbi::out<VARIANT> result, mbi::out<EXCEPINFO> exception, UINT *) override {
        if (!given) return E_POINTER;
        if (exception) *exception = EXCEPINFO{};
        if (result) *result = VARIANT();
        auto at = members.find(id);
        const Call *c = id == 0 ? &itself : id == -4 ? &each : at == members.end() ? nullptr : &at->second;
        if (!c || !*c) return DISP_E_MEMBERNOTFOUND;
        Arguments a;
        const DISPPARAMS *p = given.operator->();
        for (UINT i = p->cArgs; i--;) a.push_back(p->rgvarg[i]);
        VARIANT out;
        HRESULT r = (*c)(flags & 12 ? PUT : flags & (METHOD | GET), a, out);
        if (r >= 0 && result) *result = out; else clear(out);
        return r;
    }
};
std::u16string argument(const Arguments &a, size_t i) { return i < a.size() && !missing(a[i]) ? as_text(a[i]) : std::u16string(); }

class Empty final : public Script {                         // a set with nothing in it, that takes what it is told
public:
    Empty() {
        value(u"Count", [] { return of_number(0); });
        auto nothing = [](WORD, const Arguments &, VARIANT &) { return S_OK; };
        method(u"Add", nothing); method(u"AddAsString", nothing); method(u"DeleteAll", nothing); method(u"Remove", nothing);
        each = [](WORD, const Arguments &, VARIANT &out) { out = of_unknown(static_cast<IEnumVARIANT *>(new Enumeration({})), &mbi::interface<IEnumVARIANT>); return S_OK; };
    }
};
class Security final : public Script {
public:
    Security() { setting(u"ImpersonationLevel", 3); setting(u"AuthenticationLevel", 0); value(u"Privileges", [] { return of_object(new Empty); }); }
};
class PropertyObject final : public Script {
public:
    explicit PropertyObject(Property p) {
        auto v = std::make_shared<Property>(std::move(p));
        auto get = [v](WORD how, const Arguments &, VARIANT &out) { if (how & PUT) return READ_ONLY; out = to_variant(v->value, v->type); return S_OK; };
        method(u"Value", get);
        itself = get;
        value(u"Name", [v] { return of_text(v->name); });
        value(u"CIMType", [v] { return of_number(v->type & ~ARRAY); });
        value(u"IsArray", [v] { return of_bool(v->type & ARRAY); });
        value(u"IsLocal", [] { return of_bool(true); });
        value(u"Qualifiers_", [] { return of_object(new Empty); });
    }
};
// A set of objects that are made as they are asked for.
class Set final : public Script {
public:
    using Make = std::function<IDispatch *(size_t)>;
    Set(size_t count, Make make, std::function<size_t(const std::u16string &)> find) {
        value(u"Count", [count] { return of_number(int32_t(count)); });
        method(u"Item", [=](WORD, const Arguments &a, VARIANT &out) { size_t i = find(argument(a, 0)); if (i >= count) return NOT_FOUND; out = of_object(make(i)); return S_OK; });
        method(u"ItemIndex", [=](WORD, const Arguments &a, VARIANT &out) { int32_t i = a.empty() ? -1 : as_number(a[0], -1); if (i < 0 || size_t(i) >= count) return NOT_FOUND; out = of_object(make(size_t(i))); return S_OK; });
        itself = members[number_of(u"Item")];
        value(u"Security_", [] { return of_object(new Security); });
        each = [=](WORD, const Arguments &, VARIANT &out) {
            std::vector<VARIANT> all;
            for (size_t i = 0; i < count; i++) all.push_back(of_object(make(i)));
            out = of_unknown(static_cast<IEnumVARIANT *>(new Enumeration(std::move(all))), &mbi::interface<IEnumVARIANT>);
            return S_OK;
        };
    }
};
class PathObject final : public Script {
public:
    explicit PathObject(const Thing &t) {
        auto text = [&](const char16_t *name, const char16_t *from) { Value v; int32_t type; t.system(from, v, type); value(name, [s = to_text(v)] { return of_text(s); }); };
        text(u"Path", u"__PATH"); text(u"RelPath", u"__RELPATH"); text(u"Class", u"__CLASS"); text(u"Server", u"__SERVER"); text(u"Namespace", u"__NAMESPACE");
        itself = members[number_of(u"Path")];
        bool instance = t.instance;
        value(u"IsClass", [instance] { return of_bool(!instance); });
        value(u"IsSingleton", [s = t.of && t.of->singleton] { return of_bool(s); });
    }
};
// Puts a result where an argument leads, as the program's VARIANT is: its kind first and its value after 8 bytes, in both widths.
void put_back(const VARIANT &to, VARIANT v) {
    if (to.vt != (VT_BYREF | VT_VARIANT) || !to.punkVal) { clear(v); return; }
    auto *at = reinterpret_cast<uint8_t *>(to.punkVal);
    program<int32_t>("oleaut32.dll", "VariantClear", static_cast<void *>(at));
    memcpy(at + 8, &v.llVal, 8);
    memcpy(at, &v.vt, 2);
}
IDispatch *object_of(Thing t);
IDispatch *set_of(std::vector<Thing> given) {
    auto all = std::make_shared<std::vector<Thing>>(std::move(given));
    // By a path, whole or without its namespace.
    return new Set(all->size(), [all](size_t i) { return object_of((*all)[i]); }, [all](const std::u16string &p) {
        for (size_t i = 0; i < all->size(); i++) { auto one = (*all)[i].path(); if (same(one, p) || (p.size() > one.size() && p[p.size() - one.size() - 1] == ':' && same(p.substr(p.size() - one.size()), one))) return i; }
        return ~size_t(0);
    });
}
HRESULT all_of(const std::u16string &space, const std::u16string &name, std::vector<Thing> &all) {
    if (!find_class(space, name)) return INVALID_CLASS;
    for (auto &c : classes()) if (c.space == space && derives(&c, name)) for (auto &t : instances(space, &c)) all.push_back(std::move(t));
    return S_OK;
}
// What a method takes, from an object of ours that a script filled, by its names.
void fill(const VARIANT &from, std::vector<Property> &to) {
    VARIANT v = plain(from);
    if (v.vt != VT_DISPATCH || !v.pdispVal) return;
    for (auto &p : to) {
        const WCHAR *name = p.name.c_str();
        mbi::wide names[1] = { { name } };
        int32_t id = 0;
        DISPPARAMS none{ nullptr, nullptr, 0, 0 };
        VARIANT got;
        if (v.pdispVal->GetIDsOfNames(&GUID_NULL, { names }, 1, 0x400, &id) < 0) continue;
        if (v.pdispVal->Invoke(id, &GUID_NULL, 0x400, GET, { &none }, { &got }, { nullptr }, nullptr) >= 0) { from_variant(got, p.type, p.value); clear(got); }
    }
}
HRESULT call_by_name(const std::u16string &space, const std::u16string &path, const std::u16string &name, const VARIANT *in, VARIANT &out) {
    Thing of, given, got;
    HRESULT r = by_path(space, path, of);
    if (r < 0) return r;
    for (auto &m : of.of->methods) if (same(m.name, name)) given.properties = m.in;
    if (in) fill(*in, given.properties);
    r = call(space, path, name, &given, got);
    if (r >= 0) out = of_object(object_of(std::move(got)));
    return r;
}
class MethodObject final : public Script {
public:
    explicit MethodObject(const Method &m) {
        value(u"Name", [m = &m] { return of_text(m->name); });
        value(u"InParameters", [m = &m] { if (m->in.empty()) return of_object(nullptr); Thing t; t.name = u"__PARAMETERS"; t.properties = m->in; return of_object(object_of(std::move(t))); });
        value(u"OutParameters", [m = &m] { if (m->out.empty()) return of_object(nullptr); Thing t; t.name = u"__PARAMETERS"; t.properties = m->out; return of_object(object_of(std::move(t))); });
    }
};
class ThingObject final : public Script {
public:
    explicit ThingObject(Thing given) {
        auto t = std::make_shared<Thing>(std::move(given));
        for (auto &p : t->properties) method(p.name.c_str(), [t, name = p.name](WORD how, const Arguments &a, VARIANT &out) {
            Property *p = t->find(name);
            if (how & PUT) { if (a.empty()) return DISP_E_BADPARAMCOUNT; Value v; if (!from_variant(a[0], p->type, v)) return TYPE_MISMATCH; p->value = v; return S_OK; }
            out = to_variant(p->value, p->type);
            return S_OK;
        });
        value(u"Path_", [t] { return of_object(new PathObject(*t)); });
        value(u"Properties_", [t] {
            return of_object(new Set(t->properties.size(), [t](size_t i) -> IDispatch * { return new PropertyObject(t->properties[i]); },
                [t](const std::u16string &n) { return size_t(std::find_if(t->properties.begin(), t->properties.end(), [&](auto &p) { return same(p.name, n); }) - t->properties.begin()); }));
        });
        value(u"Qualifiers_", [] { return of_object(new Empty); });
        value(u"Security_", [] { return of_object(new Security); });
        value(u"Derivation_", [t] { Value v; int32_t type; t->system(u"__DERIVATION", v, type); return to_variant(v, type); });
        method(u"GetObjectText_", [t](WORD, const Arguments &, VARIANT &out) { out = of_text(text_of_thing(*t)); return S_OK; });
        method(u"Put_", [](WORD, const Arguments &, VARIANT &) { return NOT_CAPABLE; });
        method(u"Delete_", [](WORD, const Arguments &, VARIANT &) { return NOT_CAPABLE; });
        if (!t->instance) method(u"SpawnInstance_", [t](WORD, const Arguments &, VARIANT &out) { Thing n = *t; n.instance = true; out = of_object(object_of(std::move(n))); return S_OK; });
        if (!t->of) return;
        method(u"Instances_", [t](WORD, const Arguments &, VARIANT &out) { std::vector<Thing> all; HRESULT r = all_of(t->of->space, t->of->name, all); if (r >= 0) out = of_object(set_of(std::move(all))); return r; });
        method(u"ExecMethod_", [t](WORD, const Arguments &a, VARIANT &out) { return call_by_name(t->of->space, t->path(), argument(a, 0), a.size() > 1 ? &a[1] : nullptr, out); });
        // What a method takes is made as Methods_("Create").InParameters.SpawnInstance_ in scripts.
        value(u"Methods_", [t] {
            auto *all = &t->of->methods;
            return of_object(new Set(all->size(), [all](size_t i) -> IDispatch * { return new MethodObject((*all)[i]); }, [all](const std::u16string &n) { return size_t(std::find_if(all->begin(), all->end(), [&](auto &m) { return same(m.name, n); }) - all->begin()); }));
        });
        // The class's own methods, called with what they take and then what they give; ReturnValue is the result.
        for (auto &m : t->of->methods) method(m.name.c_str(), [t, m = &m](WORD, const Arguments &a, VARIANT &out) {
            Thing in, got;
            in.properties = m->in;
            for (size_t i = 0; i < in.properties.size() && i < a.size(); i++) if (!from_variant(a[i], in.properties[i].type, in.properties[i].value)) return TYPE_MISMATCH;
            HRESULT r = call(t->of->space, t->path(), m->name, &in, got);
            if (r < 0) return r;
            size_t i = in.properties.size();
            for (auto &p : got.properties) {
                if (p.name == u"ReturnValue") out = to_variant(p.value, p.type);
                else if (i < a.size()) put_back(a[i++], to_variant(p.value, p.type));
            }
            return S_OK;
        });
    }
};
IDispatch *object_of(Thing t) { return new ThingObject(std::move(t)); }

class ScriptServices final : public Script {
    static HRESULT give_all(HRESULT r, std::vector<Thing> &all, VARIANT &out) { if (r >= 0) out = of_object(set_of(std::move(all))); return r; }
public:
    explicit ScriptServices(const std::u16string &s) {
        method(u"ExecQuery", [s](WORD, const Arguments &a, VARIANT &out) {
            auto language = argument(a, 1);
            if (!language.empty() && !same(language, u"WQL")) return INVALID_QUERY_TYPE;
            std::vector<Thing> all;
            return give_all(ask(s, argument(a, 0), all), all, out);
        });
        method(u"InstancesOf", [s](WORD, const Arguments &a, VARIANT &out) { std::vector<Thing> all; return give_all(all_of(s, argument(a, 0), all), all, out); });
        method(u"SubclassesOf", [s](WORD, const Arguments &a, VARIANT &out) {
            std::vector<Thing> all;
            auto super = argument(a, 0);
            for (auto &c : classes()) if (c.space == s && (super.empty() || same(c.super, super))) all.push_back(class_thing(&c));
            return give_all(S_OK, all, out);
        });
        method(u"Get", [s](WORD, const Arguments &a, VARIANT &out) { Thing t; HRESULT r = by_path(s, argument(a, 0), t); if (r >= 0) out = of_object(object_of(std::move(t))); return r; });
        method(u"ExecMethod", [s](WORD, const Arguments &a, VARIANT &out) { return call_by_name(s, argument(a, 0), argument(a, 1), a.size() > 2 ? &a[2] : nullptr, out); });
        for (auto n : { u"ExecNotificationQuery", u"ExecNotificationQueryAsync", u"AssociatorsOf", u"ReferencesTo", u"ExecQueryAsync", u"InstancesOfAsync", u"GetAsync", u"Delete" }) method(n, [](WORD, const Arguments &, VARIANT &) { return NOT_SUPPORTED; });
        value(u"Security_", [] { return of_object(new Security); });
    }
};
class ScriptLocator final : public Script {
public:
    ScriptLocator() {
        method(u"ConnectServer", [](WORD, const Arguments &a, VARIANT &out) {
            std::u16string server = argument(a, 0), name = argument(a, 1), space;
            HRESULT r = wmi::connect(server.empty() ? name : u"\\\\" + server + u"\\" + name, space);
            if (r < 0) return r;
            if (!argument(a, 2).empty()) return LOCAL_CREDENTIALS;
            out = of_object(new ScriptServices(space));
            return S_OK;
        });
        value(u"Security_", [] { return of_object(new Security); });
    }
};
// winmgmts:{impersonationLevel=impersonate}!\\.\root\cimv2:Win32_Process.Handle="4", where each part may be left out. The
// moniker is one of ole32's that leads to the object.
class Parser final : public Object<IParseDisplayName> {
public:
    HRESULT ParseDisplayName(IUnknown *, const WCHAR *name, ULONG *eaten, IUnknown **moniker) override {
        if (!name || !moniker) return E_POINTER;
        *moniker = nullptr;
        if (eaten) *eaten = 0;
        std::u16string all = name, rest = all.substr(std::min(all.size(), all.find(u':')) + (all.find(u':') != all.npos)), space;
        if (rest.starts_with(u"{")) {
            size_t end = rest.find(u'}');
            if (end == rest.npos) return hr(0x800401E4);        // MK_E_SYNTAX
            rest = rest.substr(end + 1);
        }
        if (rest.starts_with(u"[")) { size_t end = rest.find(u']'); if (end == rest.npos) return hr(0x800401E4); rest = rest.substr(end + 1); }      // the locale
        if (rest.starts_with(u"!")) rest = rest.substr(1);
        IDispatch *o = nullptr;
        HRESULT r = wmi::connect(rest, space);
        if (r >= 0) o = new ScriptServices(space);
        else if (Thing t; !rest.starts_with(u"\\\\") || rest.find(u':') != rest.npos) { if ((r = by_path(u"root\\cimv2", rest, t)) >= 0) o = object_of(std::move(t)); }
        if (!o) return r;
        Ref<IDispatch> hold(o);
        host->expose_object(o, &mbi::interface<IDispatch>);
        r = program<HRESULT>("ole32.dll", "CreatePointerMoniker", static_cast<IUnknown *>(o), moniker);
        if (r >= 0 && eaten) *eaten = ULONG(all.size());
        return r;
    }
};
}
HRESULT wbemdisp_class(const GUID &clsid, const GUID &iid, mbi::any out) {
    if (clsid == mbi::guid_of("76A64158-CB41-11D1-8B02-00600806D9B6")) return answer(new Factory([](const GUID &i, mbi::any o) { return answer(new ScriptLocator, i, o); }), iid, out);
    if (clsid == mbi::guid_of("172BDDF8-CEEA-11D1-8B05-00600806D9B6")) return answer(new Factory([](const GUID &i, mbi::any o) { return answer(new Parser, i, o); }), iid, out);
    return CLASS_E_CLASSNOTAVAILABLE;
}
std::vector<mbi_interface> wbemdisp_interfaces() { return { mbi::interface<IParseDisplayName> }; }
