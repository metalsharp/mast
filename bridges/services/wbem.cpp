// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// wbemprox.dll: WMI's objects for programs. What they say is of wmidata.cpp and wql.cpp. From Microsoft's documentation of each
// interface. Nothing can be written, no provider can be added, and there are no events.
#include "wmi.hpp"
#include <algorithm>

using namespace wmi;

static HRESULT names_array(mbi::out<void *> out, const std::vector<std::u16string> &names) {
    if (!out) return INVALID_PARAMETER;
    std::vector<VARIANT> all;
    for (auto &n : names) all.push_back(of_text(n));
    *out = array_of(VT_BSTR, all).parray;
    for (auto &v : all) clear(v);
    return S_OK;
}

class Qualifiers final : public Object<IWbemQualifierSet> {
    std::vector<std::pair<std::u16string, Value>> all;
    size_t next = ~size_t(0);
    static VARIANT value(const Value &v) { return to_variant(v, v.kind == Value::TRUTH ? BOOLEAN : v.kind == Value::NUMBER ? SINT32 : STRING); }
public:
    explicit Qualifiers(std::vector<std::pair<std::u16string, Value>> all) : all(std::move(all)) {}
    HRESULT Get(const WCHAR *name, int32_t, mbi::out<VARIANT> out, int32_t *flavor) override {
        for (auto &q : all) if (same(q.first, text_of(name))) { if (out) *out = value(q.second); if (flavor) *flavor = 0; return S_OK; }
        return NOT_FOUND;
    }
    HRESULT Put(const WCHAR *, mbi::in<VARIANT>, int32_t) override { return READ_ONLY; }
    HRESULT Delete(const WCHAR *) override { return READ_ONLY; }
    HRESULT GetNames(int32_t, mbi::out<void *> names) override { std::vector<std::u16string> n; for (auto &q : all) n.push_back(q.first); return names_array(names, n); }
    HRESULT BeginEnumeration(int32_t) override { next = 0; return S_OK; }
    HRESULT Next(int32_t, mbi::out<WCHAR *> name, mbi::out<VARIANT> out, int32_t *flavor) override {
        if (next == ~size_t(0)) return INVALID_OPERATION;
        if (next >= all.size()) return NO_MORE_DATA;
        if (name) give(name, all[next].first);
        if (out) *out = value(all[next].second);
        if (flavor) *flavor = 0;
        next++;
        return S_OK;
    }
    HRESULT EndEnumeration() override { next = ~size_t(0); return S_OK; }
};

static const char16_t *const SYSTEM[] = { u"__GENUS", u"__CLASS", u"__SUPERCLASS", u"__DYNASTY", u"__RELPATH", u"__PROPERTY_COUNT", u"__DERIVATION", u"__SERVER", u"__NAMESPACE", u"__PATH" };
class ClassObject final : public Object<IWbemClassObject> {
    std::vector<std::u16string> walk;
    size_t next = ~size_t(0), next_method = ~size_t(0);
    std::vector<std::u16string> names(int32_t flags) const {
        std::vector<std::u16string> n;
        int32_t from = flags & 0x70;            // LOCAL_ONLY 0x10, PROPAGATED_ONLY 0x20, SYSTEM_ONLY 0x30, NONSYSTEM_ONLY 0x40
        if (!(flags & 4) && (from == 0 || from == 0x30)) for (auto s : SYSTEM) n.push_back(s);
        if (from != 0x30) for (auto &p : t.properties) if (!(flags & 4) || p.key) n.push_back(p.name);
        return n;
    }
    static std::u16string type_name(int32_t type) {
        static const std::map<int32_t, const char16_t *> all = { { SINT16, u"sint16" }, { SINT32, u"sint32" }, { STRING, u"string" }, { BOOLEAN, u"boolean" }, { UINT8, u"uint8" }, { UINT16, u"uint16" }, { UINT32, u"uint32" }, { UINT64, u"uint64" }, { DATETIME, u"datetime" },
            { OBJECT, u"object:Win32_ProcessStartup" }, { REAL32, u"real32" } };
        return all.at(type & ~ARRAY);
    }
    static ClassObject *parameters(const std::vector<Property> &p) { Thing o; o.name = u"__PARAMETERS"; o.properties = p; return new ClassObject(o); }
    static HRESULT give_method(const Method &m, IWbemClassObject **in, IWbemClassObject **out) {
        if (in) *in = m.in.empty() ? nullptr : parameters(m.in);
        if (out) *out = m.out.empty() ? nullptr : parameters(m.out);
        return S_OK;
    }
public:
    Thing t;
    explicit ClassObject(Thing t) : t(std::move(t)) {}
    HRESULT GetQualifierSet(IWbemQualifierSet **out) override {
        if (!out) return INVALID_PARAMETER;
        std::vector<std::pair<std::u16string, Value>> q;
        if (t.of) { q.push_back({ u"dynamic", true }); q.push_back({ u"provider", u"CIMWin32" }); if (t.of->singleton) q.push_back({ u"Singleton", true }); }
        *out = new Qualifiers(q);
        return S_OK;
    }
    HRESULT Get(const WCHAR *name, int32_t, mbi::out<VARIANT> value, int32_t *type, int32_t *flavor) override {
        if (!name) return INVALID_PARAMETER;
        Value v;
        int32_t kind;
        bool system = t.system(name, v, kind);
        if (!system) { auto p = t.find(name); if (!p) return NOT_FOUND; v = p->value; kind = p->type; }
        if (value) *value = to_variant(v, kind);
        if (type) *type = kind;
        if (flavor) *flavor = system ? 0x40 : 0;            // WBEM_FLAVOR_ORIGIN_SYSTEM
        return S_OK;
    }
    HRESULT Put(const WCHAR *name, int32_t, mbi::in<VARIANT> value, int32_t type) override {
        if (!name) return INVALID_PARAMETER;
        auto p = t.find(name);
        if (!p) {
            // One of the program's own, in an object without a class.
            if (t.of || !type) return NOT_FOUND;
            t.properties.push_back({ name, type, false, {} });
            p = &t.properties.back();
        }
        Value v;
        if (value && !from_variant(*value.operator->(), p->type, v)) return TYPE_MISMATCH;
        p->value = v;
        return S_OK;
    }
    HRESULT Delete(const WCHAR *name) override { auto p = t.find(text_of(name)); if (!p) return NOT_FOUND; if (t.instance) p->value = {}; else return READ_ONLY; return S_OK; }
    HRESULT GetNames(const WCHAR *qualifier, int32_t flags, mbi::in<VARIANT>, mbi::out<void *> out) override {
        std::vector<std::u16string> n = names(flags);
        // Only those that have the qualifier, or that don't.
        if (qualifier && flags & 3) {
            bool key = same(qualifier, u"key"), with = (flags & 3) != 2;
            std::erase_if(n, [&](auto &x) { auto p = t.find(x); bool has = p && (key ? p->key : same(qualifier, u"CIMTYPE")); return has != with; });
        }
        return names_array(out, n);
    }
    HRESULT BeginEnumeration(int32_t flags) override { walk = names(flags); next = 0; return S_OK; }
    HRESULT Next(int32_t, mbi::out<WCHAR *> name, mbi::out<VARIANT> value, int32_t *type, int32_t *flavor) override {
        if (name) *name = nullptr;
        if (next == ~size_t(0)) return INVALID_OPERATION;
        if (next >= walk.size()) return NO_MORE_DATA;
        const std::u16string &n = walk[next++];
        if (name) give(name, n);
        return Get(n.c_str(), 0, value, type, flavor);
    }
    HRESULT EndEnumeration() override { next = ~size_t(0); return S_OK; }
    HRESULT GetPropertyQualifierSet(const WCHAR *name, IWbemQualifierSet **out) override {
        if (!out || !name) return INVALID_PARAMETER;
        *out = nullptr;
        if (text_of(name).starts_with(u"__")) return hr(0x80041030);        // WBEM_E_SYSTEM_PROPERTY
        auto p = t.find(name);
        if (!p) return NOT_FOUND;
        std::vector<std::pair<std::u16string, Value>> q = { { u"CIMTYPE", type_name(p->type) } };
        if (p->key) q.push_back({ u"key", true });
        if (t.of) q.push_back({ u"read", true });
        *out = new Qualifiers(q);
        return S_OK;
    }
    HRESULT Clone(IWbemClassObject **out) override { if (!out) return INVALID_PARAMETER; *out = new ClassObject(t); return S_OK; }
    HRESULT GetObjectText(int32_t, mbi::out<WCHAR *> text) override { return give(text, text_of_thing(t)); }
    HRESULT SpawnDerivedClass(int32_t, IWbemClassObject **out) override { if (out) *out = nullptr; return NOT_SUPPORTED; }
    HRESULT SpawnInstance(int32_t, IWbemClassObject **out) override {
        if (!out) return INVALID_PARAMETER;
        *out = nullptr;
        if (t.instance) return INVALID_OPERATION;
        Thing n = t;
        n.instance = true;
        *out = new ClassObject(n);
        return S_OK;
    }
    HRESULT CompareTo(int32_t, IWbemClassObject *other) override {
        if (!other) return INVALID_PARAMETER;
        WCHAR *b = nullptr;
        HRESULT r = other->GetObjectText(0, { &b });
        if (r < 0) return r;
        bool equal = text_of(b) == text_of_thing(t);
        free_bstr(b);
        return equal ? S_OK : S_FALSE;                      // WBEM_S_SAME and WBEM_S_DIFFERENT
    }
    HRESULT GetPropertyOrigin(const WCHAR *name, mbi::out<WCHAR *> from) override { if (text_of(name).starts_with(u"__")) return give(from, u"___SYSTEM"); return t.find(text_of(name)) ? give(from, t.of ? t.of->name : t.name) : NOT_FOUND; }
    HRESULT InheritsFrom(const WCHAR *ancestor) override { return ancestor && (derives(t.of, ancestor) || same(t.name, ancestor)) ? S_OK : S_FALSE; }
    HRESULT GetMethod(const WCHAR *name, int32_t, IWbemClassObject **in, IWbemClassObject **out) override {
        if (in) *in = nullptr;
        if (out) *out = nullptr;
        if (t.instance) return INVALID_OPERATION;           // methods are asked of the class
        if (t.of) for (auto &m : t.of->methods) if (same(m.name, text_of(name))) return give_method(m, in, out);
        return NOT_FOUND;
    }
    HRESULT PutMethod(const WCHAR *, int32_t, IWbemClassObject *, IWbemClassObject *) override { return READ_ONLY; }
    HRESULT DeleteMethod(const WCHAR *) override { return READ_ONLY; }
    HRESULT BeginMethodEnumeration(int32_t) override { if (t.instance) return INVALID_OPERATION; next_method = 0; return S_OK; }
    HRESULT NextMethod(int32_t, mbi::out<WCHAR *> name, IWbemClassObject **in, IWbemClassObject **out) override {
        if (name) *name = nullptr;
        if (next_method == ~size_t(0)) return INVALID_OPERATION;
        if (!t.of || next_method >= t.of->methods.size()) return NO_MORE_DATA;
        auto &m = t.of->methods[next_method++];
        if (name) give(name, m.name);
        return give_method(m, in, out);
    }
    HRESULT EndMethodEnumeration() override { next_method = ~size_t(0); return S_OK; }
    HRESULT GetMethodQualifierSet(const WCHAR *name, IWbemQualifierSet **out) override {
        if (!out) return INVALID_PARAMETER;
        *out = nullptr;
        if (t.of) for (auto &m : t.of->methods) if (same(m.name, text_of(name))) { std::vector<std::pair<std::u16string, Value>> q = { { u"Implemented", true } }; if (m.of_class) q.push_back({ u"Static", true }); *out = new Qualifiers(q); return S_OK; }
        return NOT_FOUND;
    }
    HRESULT GetMethodOrigin(const WCHAR *name, mbi::out<WCHAR *> from) override { if (t.of) for (auto &m : t.of->methods) if (same(m.name, text_of(name))) return give(from, t.of->name); return NOT_FOUND; }
};

// An object of the program's hands, as a Thing: by its names, so that it need not be one of these.
static Thing thing_of(IWbemClassObject *o, const std::vector<Property> &wanted) {
    Thing t;
    t.instance = true;
    t.properties = wanted;
    for (auto &p : t.properties) {
        VARIANT v;
        if (o && o->Get(p.name.c_str(), 0, { &v }, nullptr, nullptr) >= 0) { from_variant(v, p.type, p.value); clear(v); }
    }
    return t;
}
// Gives them to the program's sink, on a thread of its own, and then the end.
static HRESULT deliver(IWbemObjectSink *sink, std::function<HRESULT(std::vector<Thing> &)> what) {
    if (!sink) return INVALID_PARAMETER;
    Ref<IWbemObjectSink> to = Ref<IWbemObjectSink>::share(sink);
    start_thread([to, what] {
        std::vector<Thing> all;
        HRESULT r = what(all);
        for (size_t i = 0; r >= 0 && i < all.size() && !leaving; i++) {
            Ref<IWbemClassObject> o(new ClassObject(std::move(all[i])));
            IWbemClassObject *one = o.get();
            host->expose_object(one, &mbi::interface<IWbemClassObject>);
            to->Indicate(1, { &one });
        }
        if (!leaving) to->SetStatus(0, r, nullptr, nullptr);        // WBEM_STATUS_COMPLETE
    });
    return S_OK;
}

class Things final : public Object<IEnumWbemClassObject> {
    std::vector<Thing> all;
    size_t next = 0;
    HRESULT error;
    bool forward;
public:
    Things(std::vector<Thing> all, HRESULT error, bool forward) : all(std::move(all)), error(error), forward(forward) {}
    HRESULT Reset() override { if (forward) return INVALID_OPERATION; next = 0; return S_OK; }
    HRESULT Next(int32_t, ULONG count, mbi::out<IWbemClassObject *, mbi::times(2)> to, ULONG *got) override {
        if (got) *got = 0;
        if (!to || !count) return INVALID_PARAMETER;
        // What the caller had there stays when there are no more: programs release their last object after the loop.
        if (error < 0) return error;
        ULONG n = 0;
        for (; n < count && next < all.size(); n++) {
            to[n] = new ClassObject(forward ? std::move(all[next]) : all[next]);
            host->expose_object(to[n], &mbi::interface<IWbemClassObject>);
            next++;
        }
        if (got) *got = n;
        return n == count ? S_OK : S_FALSE;
    }
    HRESULT NextAsync(ULONG count, IWbemObjectSink *sink) override {
        std::vector<Thing> some;
        for (ULONG n = 0; n < count && next < all.size(); n++) some.push_back(all[next++]);
        HRESULT e = error;
        return deliver(sink, [some, e](std::vector<Thing> &out) { out = some; return e; });
    }
    HRESULT Clone(IEnumWbemClassObject **out) override { if (!out) return INVALID_PARAMETER; *out = nullptr; if (forward) return INVALID_OPERATION; auto *t = new Things(all, error, false); t->next = next; *out = t; return S_OK; }
    HRESULT Skip(int32_t, ULONG count) override { if (error < 0) return error; size_t n = std::min<size_t>(count, all.size() - next); next += n; return n == count ? S_OK : S_FALSE; }
};

class CallResult final : public Object<IWbemCallResult> {
    HRESULT r;
    Ref<IWbemClassObject> object;
    Ref<IWbemServices> services;
public:
    CallResult(HRESULT r, Ref<IWbemClassObject> o, Ref<IWbemServices> s = {}) : r(r), object(std::move(o)), services(std::move(s)) {}
    HRESULT GetResultObject(int32_t, IWbemClassObject **out) override { if (!out) return INVALID_PARAMETER; *out = nullptr; if (r < 0) return r; if (!object) return INVALID_OPERATION; *out = Ref<IWbemClassObject>(object).give(); return S_OK; }
    HRESULT GetResultString(int32_t, mbi::out<WCHAR *> out) override { if (out) *out = nullptr; return INVALID_OPERATION; }
    HRESULT GetResultServices(int32_t, IWbemServices **out) override { if (!out) return INVALID_PARAMETER; *out = nullptr; if (!services) return INVALID_OPERATION; *out = Ref<IWbemServices>(services).give(); return S_OK; }
    HRESULT GetCallStatus(int32_t, int32_t *status) override { if (!status) return INVALID_PARAMETER; *status = r; return S_OK; }
};

class Services final : public Object<IWbemServices> {
    std::u16string space;
    static bool at_once(int32_t flags) { return flags & 0x10; }     // WBEM_FLAG_RETURN_IMMEDIATELY: errors come with the first object
    HRESULT many(HRESULT r, std::vector<Thing> &all, int32_t flags, IEnumWbemClassObject **out) {
        *out = nullptr;
        if (r < 0 && !at_once(flags)) return r;
        *out = new Things(std::move(all), r, flags & 0x20);
        return S_OK;
    }
    static HRESULT one(HRESULT r, Ref<IWbemClassObject> o, int32_t flags, IWbemClassObject **out, IWbemCallResult **result) {
        if (out) *out = nullptr;
        if (result) { *result = new CallResult(r, o); if (at_once(flags)) return S_OK; }
        if (r >= 0 && out) *out = o.give();
        return r;
    }
    static HRESULT classes_below(const std::u16string &space, const std::u16string &super, int32_t flags, std::vector<Thing> &all) {
        if (!super.empty() && !find_class(space, super)) return INVALID_CLASS;
        for (auto &c : classes()) if (c.space == space && (super.empty() ? !(flags & 1) || c.super.empty() : same(c.super, super))) all.push_back(class_thing(&c));
        return S_OK;
    }
    static HRESULT instances_of(const std::u16string &space, const std::u16string &name, std::vector<Thing> &all) {
        if (!find_class(space, name)) return INVALID_CLASS;
        for (auto &c : classes()) if (c.space == space && derives(&c, name)) for (auto &t : instances(space, &c)) all.push_back(std::move(t));
        return S_OK;
    }
    static HRESULT query(const std::u16string &space, const WCHAR *language, const WCHAR *text, std::vector<Thing> &all) { return !same(text_of(language), u"WQL") ? INVALID_QUERY_TYPE : !text || !*text ? INVALID_PARAMETER : ask(space, text, all); }
    static HRESULT method(const std::u16string &space, const std::u16string &path, const std::u16string &name, IWbemClassObject *in, Thing &out) {
        // What it takes is of its class.
        Thing of;
        const Class *c = nullptr;
        if (size_t e = path.find_first_of(u".="); by_path(space, path.substr(0, e), of) >= 0) c = of.of;
        std::vector<Property> wanted;
        if (c) for (auto &m : c->methods) if (same(m.name, name)) wanted = m.in;
        Thing given = thing_of(in, wanted);
        return call(space, path, name, &given, out);
    }
public:
    explicit Services(std::u16string space) : space(std::move(space)) {}
    HRESULT OpenNamespace(const WCHAR *name, int32_t flags, IWbemContext *, IWbemServices **out, IWbemCallResult **result) override {
        if (out) *out = nullptr;
        std::u16string s = lower(space + u"\\" + text_of(name));
        for (auto &c : s) if (c == '/') c = '\\';
        HRESULT r = space_known(s) ? S_OK : INVALID_NAMESPACE;
        if (result) *result = new CallResult(r, {}, r < 0 ? Ref<IWbemServices>() : Ref<IWbemServices>(new Services(s)));
        if (r >= 0 && out) *out = new Services(s);
        return result && at_once(flags) ? S_OK : r;
    }
    HRESULT CancelAsyncCall(IWbemObjectSink *sink) override { return sink ? S_OK : INVALID_PARAMETER; }
    HRESULT QueryObjectSink(int32_t, IWbemObjectSink **out) override { if (out) *out = nullptr; return NOT_SUPPORTED; }
    HRESULT GetObject(const WCHAR *path, int32_t flags, IWbemContext *, IWbemClassObject **out, IWbemCallResult **result) override {
        Thing t;
        HRESULT r = S_OK;
        if (path && *path) r = by_path(space, path, t);
        return one(r, r < 0 ? Ref<IWbemClassObject>() : Ref<IWbemClassObject>(new ClassObject(std::move(t))), flags, out, result);
    }
    HRESULT GetObjectAsync(const WCHAR *path, int32_t, IWbemContext *, IWbemObjectSink *sink) override {
        return deliver(sink, [s = space, p = text_of(path)](std::vector<Thing> &all) { Thing t; HRESULT r = by_path(s, p, t); if (r >= 0) all.push_back(t); return r; });
    }
    // Nothing here can be written.
    HRESULT PutClass(IWbemClassObject *, int32_t, IWbemContext *, IWbemCallResult **result) override { if (result) *result = nullptr; return NOT_SUPPORTED; }
    HRESULT PutClassAsync(IWbemClassObject *, int32_t, IWbemContext *, IWbemObjectSink *) override { return NOT_SUPPORTED; }
    HRESULT DeleteClass(const WCHAR *, int32_t, IWbemContext *, IWbemCallResult **result) override { if (result) *result = nullptr; return NOT_SUPPORTED; }
    HRESULT DeleteClassAsync(const WCHAR *, int32_t, IWbemContext *, IWbemObjectSink *) override { return NOT_SUPPORTED; }
    HRESULT PutInstance(IWbemClassObject *, int32_t, IWbemContext *, IWbemCallResult **result) override { if (result) *result = nullptr; return NOT_CAPABLE; }
    HRESULT PutInstanceAsync(IWbemClassObject *, int32_t, IWbemContext *, IWbemObjectSink *) override { return NOT_CAPABLE; }
    HRESULT DeleteInstance(const WCHAR *, int32_t, IWbemContext *, IWbemCallResult **result) override { if (result) *result = nullptr; return NOT_CAPABLE; }
    HRESULT DeleteInstanceAsync(const WCHAR *, int32_t, IWbemContext *, IWbemObjectSink *) override { return NOT_CAPABLE; }
    HRESULT CreateClassEnum(const WCHAR *super, int32_t flags, IWbemContext *, IEnumWbemClassObject **out) override { if (!out) return INVALID_PARAMETER; std::vector<Thing> all; HRESULT r = classes_below(space, text_of(super), flags, all); return many(r, all, flags, out); }
    HRESULT CreateClassEnumAsync(const WCHAR *super, int32_t flags, IWbemContext *, IWbemObjectSink *sink) override { return deliver(sink, [s = space, n = text_of(super), flags](std::vector<Thing> &all) { return classes_below(s, n, flags, all); }); }
    HRESULT CreateInstanceEnum(const WCHAR *name, int32_t flags, IWbemContext *, IEnumWbemClassObject **out) override { if (!out || !name) return INVALID_PARAMETER; std::vector<Thing> all; HRESULT r = instances_of(space, name, all); return many(r, all, flags, out); }
    HRESULT CreateInstanceEnumAsync(const WCHAR *name, int32_t, IWbemContext *, IWbemObjectSink *sink) override { return deliver(sink, [s = space, n = text_of(name)](std::vector<Thing> &all) { return instances_of(s, n, all); }); }
    HRESULT ExecQuery(const WCHAR *language, const WCHAR *text, int32_t flags, IWbemContext *, IEnumWbemClassObject **out) override {
        if (!out) return INVALID_PARAMETER;
        std::vector<Thing> all;
        HRESULT r = query(space, language, text, all);
        // What isn't a query at all is refused at once.
        if (r == INVALID_QUERY_TYPE || r == INVALID_PARAMETER) { *out = nullptr; return r; }
        return many(r, all, flags, out);
    }
    HRESULT ExecQueryAsync(const WCHAR *language, const WCHAR *text, int32_t, IWbemContext *, IWbemObjectSink *sink) override {
        return deliver(sink, [s = space, l = text_of(language), t = text_of(text)](std::vector<Thing> &all) { return query(s, l.c_str(), t.c_str(), all); });
    }
    HRESULT ExecNotificationQuery(const WCHAR *, const WCHAR *, int32_t, IWbemContext *, IEnumWbemClassObject **out) override { if (out) *out = nullptr; return NOT_SUPPORTED; }
    HRESULT ExecNotificationQueryAsync(const WCHAR *, const WCHAR *, int32_t, IWbemContext *, IWbemObjectSink *) override { return NOT_SUPPORTED; }
    HRESULT ExecMethod(const WCHAR *path, const WCHAR *name, int32_t flags, IWbemContext *, IWbemClassObject *in, IWbemClassObject **out, IWbemCallResult **result) override {
        if (!path || !name) return INVALID_PARAMETER;
        Thing t;
        HRESULT r = method(space, path, name, in, t);
        return one(r, r < 0 ? Ref<IWbemClassObject>() : Ref<IWbemClassObject>(new ClassObject(std::move(t))), flags, out, result);
    }
    HRESULT ExecMethodAsync(const WCHAR *path, const WCHAR *name, int32_t, IWbemContext *, IWbemClassObject *in, IWbemObjectSink *sink) override {
        if (!path || !name) return INVALID_PARAMETER;
        Thing t;
        HRESULT r = method(space, path, name, in, t);
        return deliver(sink, [t, r](std::vector<Thing> &all) { if (r >= 0) all.push_back(t); return r; });
    }
};

class Locator final : public Object<IWbemLocator> {
public:
    HRESULT ConnectServer(const WCHAR *given, const WCHAR *user, const WCHAR *, const WCHAR *, int32_t, const WCHAR *, IWbemContext *, IWbemServices **out) override {
        if (!out) return INVALID_PARAMETER;
        *out = nullptr;
        std::u16string space;
        HRESULT r = connect(text_of(given), space);
        if (r < 0) return r;
        if (user && *user) return LOCAL_CREDENTIALS;        // of this computer nobody else can ask
        *out = new Services(space);
        return S_OK;
    }
};

class Context final : public Object<IWbemContext> {
    std::vector<std::pair<std::u16string, VARIANT>> all;
    size_t next = ~size_t(0);
    auto find(const WCHAR *name) { return std::find_if(all.begin(), all.end(), [&](auto &v) { return same(v.first, text_of(name)); }); }
public:
    ~Context() override { DeleteAll(); }
    HRESULT Clone(IWbemContext **out) override { if (!out) return INVALID_PARAMETER; auto *c = new Context; for (auto &v : all) c->all.push_back({ v.first, copy_of(v.second) }); *out = c; return S_OK; }
    HRESULT GetNames(int32_t, mbi::out<void *> names) override { std::vector<std::u16string> n; for (auto &v : all) n.push_back(v.first); return names_array(names, n); }
    HRESULT BeginEnumeration(int32_t) override { next = 0; return S_OK; }
    HRESULT Next(int32_t, mbi::out<WCHAR *> name, mbi::out<VARIANT> value) override {
        if (next == ~size_t(0)) return INVALID_OPERATION;
        if (next >= all.size()) return NO_MORE_DATA;
        if (name) give(name, all[next].first);
        if (value) *value = copy_of(all[next].second);
        next++;
        return S_OK;
    }
    HRESULT EndEnumeration() override { next = ~size_t(0); return S_OK; }
    HRESULT SetValue(const WCHAR *name, int32_t, mbi::in<VARIANT> value) override {
        if (!name || !value) return INVALID_PARAMETER;
        VARIANT v = copy_of(plain(*value.operator->()));
        auto at = find(name);
        if (at == all.end()) all.push_back({ name, v }); else { clear(at->second); at->second = v; }
        return S_OK;
    }
    HRESULT GetValue(const WCHAR *name, int32_t, mbi::out<VARIANT> value) override { auto at = find(name); if (at == all.end()) return NOT_FOUND; if (value) *value = copy_of(at->second); return S_OK; }
    HRESULT DeleteValue(const WCHAR *name, int32_t) override { auto at = find(name); if (at == all.end()) return NOT_FOUND; clear(at->second); all.erase(at); return S_OK; }
    HRESULT DeleteAll() override { for (auto &v : all) clear(v.second); all.clear(); return S_OK; }
};
// A program's sink needs no stub: it is called in the program itself.
class Apartment final : public Object<IUnsecuredApartment> {
public:
    HRESULT CreateObjectStub(IUnknown *object, IUnknown **stub) override { if (!object || !stub) return INVALID_PARAMETER; *stub = Ref<IUnknown>::share(object).give(); return S_OK; }
};
class StatusText final : public Object<IWbemStatusCodeText> {
public:
    HRESULT GetErrorCodeText(HRESULT code, DWORD, int32_t, mbi::out<WCHAR *> text) override {
        static const std::map<uint32_t, const char16_t *> known = { { 0, u"Operation successful" }, { 0x80041001, u"Generic failure" }, { 0x80041002, u"Not found" }, { 0x80041003, u"Access denied" }, { 0x80041005, u"Type mismatch" },
            { 0x80041008, u"Invalid parameter" }, { 0x8004100C, u"Not supported" }, { 0x8004100E, u"Invalid namespace" }, { 0x80041010, u"Invalid class" }, { 0x80041017, u"Invalid query" }, { 0x8004102E, u"Invalid method" } };
        auto at = known.find(uint32_t(code));
        return give(text, at == known.end() ? u"Error " + number(uint32_t(code)) : std::u16string(at->second));
    }
    HRESULT GetFacilityCodeText(HRESULT code, DWORD, int32_t, mbi::out<WCHAR *> text) override { return give(text, (uint32_t(code) >> 16 & 0x7FF) == 4 ? u"WMI" : u"Windows"); }
};
class Refresher final : public Object<IWbemRefresher, IWbemConfigureRefresher> {
    struct One { int32_t id; std::u16string space, path; Ref<IWbemClassObject> object; };
    std::vector<One> all;
    int32_t last = 0;
    static std::u16string text(IWbemClassObject *o, const char16_t *name) { VARIANT v; if (o->Get(name, 0, { &v }, nullptr, nullptr) < 0) return {}; auto t = as_text(v); clear(v); return t; }
public:
    HRESULT Refresh(int32_t) override {
        for (auto &o : all) { Thing t; if (by_path(o.space, o.path, t) >= 0) static_cast<ClassObject *>(o.object.get())->t = t; }
        return S_OK;
    }
    HRESULT AddObjectByPath(IWbemServices *space, const WCHAR *path, int32_t, IWbemContext *, IWbemClassObject **out, int32_t *id) override {
        if (!space || !path || !out) return INVALID_PARAMETER;
        *out = nullptr;
        IWbemClassObject *o = nullptr;
        HRESULT r = space->GetObject(path, 0, nullptr, &o, nullptr);
        if (r < 0) return r;
        Ref<IWbemClassObject> hold(o);
        // Where it is says itself: it need not be in the namespace that was asked.
        std::u16string at = text(o, u"__PATH"), where;
        Thing t;
        if (at.empty() || (r = by_path(u"root\\cimv2", at, t)) < 0) return at.empty() ? INVALID_OBJECT_PATH : r;
        Ref<IWbemClassObject> mine(new ClassObject(t));
        all.push_back({ ++last, t.of->space, at, mine });
        if (id) *id = last;
        *out = mine.give();
        return S_OK;
    }
    HRESULT AddObjectByTemplate(IWbemServices *space, IWbemClassObject *of, int32_t flags, IWbemContext *c, IWbemClassObject **out, int32_t *id) override { if (!of) return INVALID_PARAMETER; return AddObjectByPath(space, text(of, u"__RELPATH").c_str(), flags, c, out, id); }
    HRESULT AddRefresher(IWbemRefresher *, int32_t, int32_t *) override { return NOT_SUPPORTED; }
    HRESULT AddEnum(IWbemServices *, const WCHAR *, int32_t, IWbemContext *, IUnknown **out, int32_t *) override { if (out) *out = nullptr; return NOT_SUPPORTED; }
    HRESULT Remove(int32_t id, int32_t) override { size_t n = all.size(); std::erase_if(all, [&](auto &o) { return o.id == id; }); return n == all.size() ? NOT_FOUND : S_OK; }
};

HRESULT wbemprox_class(const GUID &clsid, const GUID &iid, mbi::any out) {
    using Make = HRESULT (*)(const GUID &, mbi::any);
    static const std::pair<GUID, Make> known[] = {
        { mbi::guid_of("4590F811-1D3A-11D0-891F-00AA004B2E24"), [](const GUID &i, mbi::any o) { return answer(new Locator, i, o); } },
        { mbi::guid_of("674B6698-EE92-11D0-AD71-00C04FD8FDFF"), [](const GUID &i, mbi::any o) { return answer(new Context, i, o); } },
        { mbi::guid_of("49BD2028-1523-11D1-AD79-00C04FD8FDFF"), [](const GUID &i, mbi::any o) { return answer(new Apartment, i, o); } },
        { mbi::guid_of("EB87E1BD-3233-11D2-AEC9-00C04FB68820"), [](const GUID &i, mbi::any o) { return answer(new StatusText, i, o); } },
        { mbi::guid_of("C71566F2-561E-11D1-AD87-00C04FD8FDFF"), [](const GUID &i, mbi::any o) { return answer(new Refresher, i, o); } },
    };
    for (auto &k : known) if (k.first == clsid) return answer(new Factory(k.second), iid, out);
    return CLASS_E_CLASSNOTAVAILABLE;
}
std::vector<mbi_interface> wmi_interfaces() {
    return { mbi::interface<IWbemLocator>, mbi::interface<IWbemServices>, mbi::interface<IWbemClassObject>, mbi::interface<IEnumWbemClassObject>, mbi::interface<IWbemCallResult>, mbi::interface<IWbemObjectSink>, mbi::interface<IWbemQualifierSet>,
        mbi::interface<IWbemContext>, mbi::interface<IUnsecuredApartment>, mbi::interface<IWbemStatusCodeText>, mbi::interface<IWbemRefresher>, mbi::interface<IWbemConfigureRefresher> };
}
