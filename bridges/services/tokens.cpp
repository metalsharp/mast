// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// SAPI's object tokens and their categories, which are keys of the registry, from Microsoft's documentation of each interface.
// The Mac's voices are put there by voices.mm.
#include "speech.hpp"
#include <algorithm>

namespace speech {

// HKEY_LOCAL_MACHINE\SOFTWARE\... as a root and a path.
struct Place {
    uint32_t root = 0;
    std::u16string path;
    std::shared_ptr<Key> base;                              // a program's key in place of a root
    static Place of(const std::u16string &id) {
        size_t e = id.find(u'\\');
        std::u16string r = id.substr(0, e), rest = e == id.npos ? u"" : id.substr(e + 1);
        while (rest.ends_with(u"\\")) rest.pop_back();
        return { same(r, u"HKEY_LOCAL_MACHINE") ? HKLM : same(r, u"HKEY_CURRENT_USER") ? HKCU : 0, rest, {} };
    }
    Key open(bool make = false) const { return base ? Key(base->handle(), path, make) : root ? Key(Key::root(root), path, make) : Key(); }
    Place below(const std::u16string &n) const { return { root, path.empty() ? n : path + u"\\" + n, base }; }
};

static HRESULT from_task(mbi::out<WCHAR *> out, bool good, const std::u16string &t) { if (!out) return E_POINTER; *out = nullptr; return good ? give_task(out, t) : NOT_FOUND; }
template <class Base> class DataKeyOf : public Base {
protected:
    Place at;
    virtual HRESULT ready() { return at.root || at.base ? S_OK : UNINITIALIZED; }
    Key key(bool make = false) { return at.open(make); }
public:
    HRESULT SetData(const WCHAR *name, ULONG size, mbi::in<BYTE, mbi::times(2)> data) override { if (HRESULT r = ready(); r < 0) return r; if (!data && size) return E_POINTER; return key(true).set(text_of(name), 3, data ? &data[0] : nullptr, size) ? S_OK : E_ACCESSDENIED; }
    HRESULT GetData(const WCHAR *name, ULONG *size, mbi::out<BYTE, mbi::at(2)> data) override {
        if (HRESULT r = ready(); r < 0) return r;
        if (!size) return E_POINTER;
        DWORD kind;
        std::string d;
        if (!key().get(text_of(name), kind, d)) return NOT_FOUND;
        ULONG room = std::exchange(*size, ULONG(d.size()));
        if (!data) return S_OK;
        if (room < d.size()) return hr(0x800700EA);         // ERROR_MORE_DATA
        for (size_t i = 0; i < d.size(); i++) data[i] = BYTE(d[i]);
        return S_OK;
    }
    HRESULT SetStringValue(const WCHAR *name, const WCHAR *value) override { if (HRESULT r = ready(); r < 0) return r; if (!value) return E_POINTER; return key(true).set(text_of(name), value) ? S_OK : E_ACCESSDENIED; }
    HRESULT GetStringValue(const WCHAR *name, mbi::out<WCHAR *> out) override { if (HRESULT r = ready(); r < 0) return r; std::u16string t; bool good = key().text(text_of(name), t); return from_task(out, good, t); }
    HRESULT SetDWORD(const WCHAR *name, DWORD value) override { if (HRESULT r = ready(); r < 0) return r; return key(true).set(text_of(name), 4, &value, 4) ? S_OK : E_ACCESSDENIED; }
    HRESULT GetDWORD(const WCHAR *name, DWORD *out) override { if (HRESULT r = ready(); r < 0) return r; if (!out) return E_POINTER; uint64_t v = 0; if (!key().number(text_of(name), v)) return NOT_FOUND; *out = DWORD(v); return S_OK; }
    HRESULT OpenKey(const WCHAR *name, ISpDataKey **out) override;
    HRESULT CreateKey(const WCHAR *name, ISpDataKey **out) override;
    HRESULT DeleteKey(const WCHAR *name) override { if (HRESULT r = ready(); r < 0) return r; return name && *name && key(true).remove_tree(name) ? S_OK : NOT_FOUND; }
    HRESULT DeleteValue(const WCHAR *name) override { if (HRESULT r = ready(); r < 0) return r; return key(true).remove_value(text_of(name)) ? S_OK : NOT_FOUND; }
    HRESULT EnumKeys(ULONG i, mbi::out<WCHAR *> out) override { if (HRESULT r = ready(); r < 0) return r; if (!out) return E_POINTER; *out = nullptr; auto all = key().keys(); return i < all.size() ? give_task(out, all[i]) : NO_MORE_ITEMS; }
    HRESULT EnumValues(ULONG i, mbi::out<WCHAR *> out) override { if (HRESULT r = ready(); r < 0) return r; if (!out) return E_POINTER; *out = nullptr; auto all = key().values(); return i < all.size() ? give_task(out, all[i]) : NO_MORE_ITEMS; }
    const Place &place() const { return at; }
};
class DataKey final : public DataKeyOf<Object<ISpDataKey>> { public: explicit DataKey(Place p) { at = std::move(p); } };
// SpDataKey: of a key that the program opened, which stays the program's to close.
class GivenKey final : public DataKeyOf<Object<ISpRegDataKey>> {
    bool fixed = false;
    HRESULT change() { return fixed ? E_ACCESSDENIED : S_OK; }
public:
    HRESULT SetKey(HANDLE key, BOOL read_only) override {
        if (!key.value) return E_INVALIDARG;
        if (at.base) return ALREADY_INITIALIZED;
        auto k = std::make_shared<Key>(key, u"");
        if (!*k) return E_INVALIDARG;
        at.base = std::move(k);
        fixed = read_only;
        return S_OK;
    }
    HRESULT SetData(const WCHAR *n, ULONG size, mbi::in<BYTE, mbi::times(2)> d) override { HRESULT r = change(); return r < 0 ? r : DataKeyOf::SetData(n, size, d); }
    HRESULT SetStringValue(const WCHAR *n, const WCHAR *v) override { HRESULT r = change(); return r < 0 ? r : DataKeyOf::SetStringValue(n, v); }
    HRESULT SetDWORD(const WCHAR *n, DWORD v) override { HRESULT r = change(); return r < 0 ? r : DataKeyOf::SetDWORD(n, v); }
    HRESULT CreateKey(const WCHAR *n, ISpDataKey **out) override { HRESULT r = change(); return r < 0 ? r : DataKeyOf::CreateKey(n, out); }
    HRESULT DeleteKey(const WCHAR *n) override { HRESULT r = change(); return r < 0 ? r : DataKeyOf::DeleteKey(n); }
    HRESULT DeleteValue(const WCHAR *n) override { HRESULT r = change(); return r < 0 ? r : DataKeyOf::DeleteValue(n); }
};
template <class B> HRESULT DataKeyOf<B>::OpenKey(const WCHAR *name, ISpDataKey **out) {
    if (HRESULT r = ready(); r < 0) return r;
    if (!name || !out) return E_POINTER;
    *out = nullptr;
    Place p = at.below(name);
    if (!p.open()) return NOT_FOUND;
    *out = new DataKey(p);
    return S_OK;
}
template <class B> HRESULT DataKeyOf<B>::CreateKey(const WCHAR *name, ISpDataKey **out) {
    if (HRESULT r = ready(); r < 0) return r;
    if (!name || !out) return E_POINTER;
    *out = nullptr;
    Place p = at.below(name);
    if (!p.open(true)) return E_ACCESSDENIED;
    *out = new DataKey(p);
    return S_OK;
}
// The same for scripts, around any data key.
class ScriptKey final : public Automation<ISpeechDataKey> {
    Ref<ISpDataKey> k;
    static HRESULT text(HRESULT r, WCHAR *t, mbi::out<WCHAR *> out) { if (r < 0) return r; std::u16string s = text_of(t); if (t) program<void>("ole32.dll", "CoTaskMemFree", static_cast<void *>(t)); return give(out, s); }
public:
    explicit ScriptKey(Ref<ISpDataKey> k) : k(std::move(k)) {}
    HRESULT SetBinaryValue(const WCHAR *name, VARIANT v) override { std::string d; if (!bytes_of(v, d)) return DISP_E_TYPEMISMATCH; return k->SetData(name, ULONG(d.size()), { reinterpret_cast<const BYTE *>(d.data()) }); }
    HRESULT GetBinaryValue(const WCHAR *name, mbi::out<VARIANT> out) override {
        if (!out) return E_POINTER;
        ULONG n = 0;
        HRESULT r = k->GetData(name, &n, { nullptr });
        if (r < 0) return r;
        std::vector<BYTE> d(n + 1);
        if ((r = k->GetData(name, &n, { d.data() })) >= 0) *out = bytes_array(d.data(), n);
        return r;
    }
    HRESULT SetStringValue(const WCHAR *name, const WCHAR *v) override { return k->SetStringValue(name, v ? v : u""); }
    HRESULT GetStringValue(const WCHAR *name, mbi::out<WCHAR *> out) override { WCHAR *t = nullptr; HRESULT r = k->GetStringValue(name, { &t }); return text(r, t, out); }
    HRESULT SetLongValue(const WCHAR *name, int32_t v) override { return k->SetDWORD(name, DWORD(v)); }
    HRESULT GetLongValue(const WCHAR *name, int32_t *out) override { return k->GetDWORD(name, reinterpret_cast<DWORD *>(out)); }
    HRESULT OpenKey(const WCHAR *name, ISpeechDataKey **out) override { if (!out) return E_POINTER; *out = nullptr; ISpDataKey *o = nullptr; HRESULT r = k->OpenKey(name, &o); if (r >= 0) *out = new ScriptKey(Ref<ISpDataKey>(o)); return r; }
    HRESULT CreateKey(const WCHAR *name, ISpeechDataKey **out) override { if (!out) return E_POINTER; *out = nullptr; ISpDataKey *o = nullptr; HRESULT r = k->CreateKey(name, &o); if (r >= 0) *out = new ScriptKey(Ref<ISpDataKey>(o)); return r; }
    HRESULT DeleteKey(const WCHAR *name) override { return k->DeleteKey(name); }
    HRESULT DeleteValue(const WCHAR *name) override { return k->DeleteValue(name); }
    HRESULT EnumKeys(int32_t i, mbi::out<WCHAR *> out) override { WCHAR *t = nullptr; HRESULT r = k->EnumKeys(ULONG(i), { &t }); return text(r, t, out); }
    HRESULT EnumValues(int32_t i, mbi::out<WCHAR *> out) override { WCHAR *t = nullptr; HRESULT r = k->EnumValues(ULONG(i), { &t }); return text(r, t, out); }
};

// Name=Ava;Gender=Female;Language!=409;Vendor : what each asks of the attributes. An attribute may have several values, with
// semicolons between them.
static std::vector<std::u16string> parts(const std::u16string &t) { std::vector<std::u16string> all; for (size_t i = 0; i <= t.size();) { size_t e = std::min(t.find(u';', i), t.size()); if (e > i) all.push_back(t.substr(i, e - i)); i = e + 1; } return all; }
static bool fits(const Key &attributes, const std::u16string &one) {
    size_t e = one.find(u'=');
    bool no = e != one.npos && e && one[e - 1] == '!';
    std::u16string name = one.substr(0, e == one.npos ? e : e - no), wanted = e == one.npos ? u"" : one.substr(e + 1), has;
    while (name.starts_with(u" ")) name.erase(0, 1);
    while (name.ends_with(u" ")) name.pop_back();
    bool there = attributes && attributes.text(name, has);
    if (e == one.npos) return there;
    bool same_one = false;
    if (there) for (auto &v : parts(has)) same_one |= same(v, wanted);
    return same_one != no;
}

class Token final : public DataKeyOf<Automation<ISpeechObjectToken, ISpObjectToken>> {
    std::u16string id;
    static std::u16string storage_name(const GUID *caller) { return u"Files\\" + (caller ? guid_text(*caller) : u""); }
public:
    Token() = default;
    Token(std::u16string i, Place p) : id(std::move(i)) { at = std::move(p); }
    using DataKeyOf::SetData;
    HRESULT SetId(const WCHAR *category, const WCHAR *given, BOOL create) override {
        (void)category;
        if (!given) return E_POINTER;
        if (at.root) return ALREADY_INITIALIZED;
        put_voices();
        Place p = Place::of(given);
        if (!p.root) return INVALID_TOKEN_ID;
        if (!p.open(create)) return NOT_FOUND;
        at = p;
        id = given;
        return S_OK;
    }
    HRESULT GetId(mbi::out<WCHAR *> out) override { if (HRESULT r = ready(); r < 0) return r; return from_task(out, true, id); }
    HRESULT GetCategory(ISpObjectTokenCategory **out) override;
    HRESULT CreateInstance(IUnknown *outer, DWORD context, const GUID &iid, mbi::any out) override {
        if (!out) return E_POINTER;
        *out = nullptr;
        if (HRESULT r = ready(); r < 0) return r;
        std::u16string t;
        GUID clsid;
        if (!key().text(u"CLSID", t) || !read_guid(t, clsid)) return NOT_FOUND;
        IUnknown *made = nullptr;
        HRESULT r = S_OK;
        // The classes that are here are made here; what a program installed is made as COM makes it.
        Ref<IClassFactory> f;
        if (void *own = nullptr; sapi_class(clsid, mbi::iid<IClassFactory>, { &own }) >= 0) { f = Ref<IClassFactory>(static_cast<IClassFactory *>(own)); void *o = nullptr; if ((r = f->CreateInstance(outer, mbi::iid<IUnknown>, { &o })) >= 0) made = static_cast<IUnknown *>(o); }
        else r = program<HRESULT>("ole32.dll", "CoCreateInstance", static_cast<const GUID *>(&clsid), outer, context ? context : 1u, static_cast<const GUID *>(&mbi::iid<IUnknown>), &made);
        if (r < 0 || !made) return r < 0 ? r : E_NOINTERFACE;
        Ref<IUnknown> hold(made);
        if (void *w = nullptr; made->QueryInterface(mbi::iid<ISpObjectWithToken>, { &w }) >= 0) { Ref<ISpObjectWithToken> with(static_cast<ISpObjectWithToken *>(w)); if ((r = with->SetObjectToken(this)) < 0) return r; }
        return made->QueryInterface(iid, out);
    }
    HRESULT GetStorageFileName(const GUID *caller, const WCHAR *value, const WCHAR *format, ULONG folder, mbi::out<WCHAR *> out) override {
        if (!value || !out) return E_POINTER;
        *out = nullptr;
        if (HRESULT r = ready(); r < 0) return r;
        Place files = at.below(storage_name(caller));
        std::u16string have;
        if (Key k = files.open(); k && k.text(value, have)) return give_task(out, have);
        if (!(folder & 0x8000)) return NOT_FOUND;           // CSIDL_FLAG_CREATE
        // The name asked for, whose %d gets a number, in the folder for speech files.
        std::u16string name = text_of(format);
        if (name.find(u'\\') == name.npos) {
            std::u16string dir = expanded(u"%APPDATA%\\Microsoft\\Speech\\Files\\") + (caller ? guid_text(*caller) : u"");
            make_folders(dir);
            name = dir + u"\\" + (name.empty() ? u"SP_%d.dat" : name);
        }
        if (size_t p = name.find(u"%d"); p != name.npos) for (int i = 1; i < 10000; i++) { auto n = name; n.replace(p, 2, number(i)); if (program<DWORD>("kernel32.dll", "GetFileAttributesW", n.c_str()) == ~0u) { name = n; break; } }
        if (!files.open(true).set(value, name)) return E_ACCESSDENIED;
        return give_task(out, name);
    }
    HRESULT RemoveStorageFileName(const GUID *caller, const WCHAR *value, BOOL file) override {
        if (!value) return E_POINTER;
        if (HRESULT r = ready(); r < 0) return r;
        Key k = at.below(storage_name(caller)).open(true);
        std::u16string name;
        if (!k.text(value, name)) return NOT_FOUND;
        if (file) delete_file(name);
        k.remove_value(value);
        return S_OK;
    }
    HRESULT Remove(const GUID *caller) override {
        if (HRESULT r = ready(); r < 0) return r;
        Place p = at;
        if (caller) { return key(true).remove_tree(storage_name(caller)) ? S_OK : NOT_FOUND; }
        size_t e = p.path.rfind(u'\\');
        std::u16string name = p.path.substr(e + 1);
        p.path = p.path.substr(0, e);
        if (!p.open(true).remove_tree(name)) return NOT_FOUND;
        at = {};
        return S_OK;
    }
    HRESULT IsUISupported(const WCHAR *, HANDLE, ULONG, IUnknown *, BOOL *out) override { if (!out) return E_POINTER; *out = 0; return S_OK; }
    HRESULT DisplayUI(HANDLE, const WCHAR *, const WCHAR *, HANDLE, ULONG, IUnknown *) override { return E_NOTIMPL; }
    HRESULT MatchesAttributes(const WCHAR *wanted, BOOL *out) override {
        if (!out) return E_POINTER;
        if (HRESULT r = ready(); r < 0) return r;
        Key a = at.below(u"Attributes").open();
        *out = 1;
        for (auto &one : parts(text_of(wanted))) if (!fits(a, one)) *out = 0;
        return S_OK;
    }
    // For scripts.
    HRESULT get_Id(mbi::out<WCHAR *> out) override { if (HRESULT r = ready(); r < 0) return r; return give(out, id); }
    HRESULT get_DataKey(ISpeechDataKey **out) override { if (!out) return E_POINTER; *out = new ScriptKey(Ref<ISpDataKey>::share(static_cast<ISpObjectToken *>(this))); return S_OK; }
    HRESULT get_Category(ISpeechObjectTokenCategory **out) override;
    HRESULT GetDescription(int32_t locale, mbi::out<WCHAR *> out) override {
        if (HRESULT r = ready(); r < 0) return r;
        Key k = key();
        std::u16string t;
        char hex[12];
        snprintf(hex, sizeof hex, "%X", uint32_t(locale));
        if (!locale || !k.text(widen(hex), t)) k.text(u"", t);
        return give(out, t);
    }
    HRESULT SetId(const WCHAR *i, const WCHAR *category, VARIANT_BOOL create) override { return SetId(category, i, BOOL(create != 0)); }
    HRESULT GetAttribute(const WCHAR *name, mbi::out<WCHAR *> out) override { if (!out) return E_POINTER; *out = nullptr; std::u16string t; if (!at.below(u"Attributes").open().text(text_of(name), t)) return NOT_FOUND; return give(out, t); }
    HRESULT CreateInstance(IUnknown *outer, int32_t context, IUnknown **out) override { void *o = nullptr; if (!out) return E_POINTER; HRESULT r = CreateInstance(outer, DWORD(context), mbi::iid<IUnknown>, { &o }); *out = static_cast<IUnknown *>(o); return r; }
    HRESULT Remove(const WCHAR *caller) override { GUID g; return Remove(caller && read_guid(caller, g) ? &g : nullptr); }
    HRESULT GetStorageFileName(const WCHAR *caller, const WCHAR *value, const WCHAR *name, int32_t folder, mbi::out<WCHAR *> out) override {
        GUID g;
        if (!read_guid(text_of(caller), g)) return E_INVALIDARG;
        WCHAR *t = nullptr;
        HRESULT r = GetStorageFileName(&g, value, name, ULONG(folder), { &t });
        if (r < 0) return r;
        r = give(out, text_of(t));
        program<void>("ole32.dll", "CoTaskMemFree", static_cast<void *>(t));
        return r;
    }
    HRESULT RemoveStorageFileName(const WCHAR *caller, const WCHAR *value, VARIANT_BOOL file) override { GUID g; return read_guid(text_of(caller), g) ? RemoveStorageFileName(&g, value, BOOL(file != 0)) : E_INVALIDARG; }
    HRESULT IsUISupported(const WCHAR *, mbi::in<VARIANT>, IUnknown *, VARIANT_BOOL *out) override { if (!out) return E_POINTER; *out = truth(false); return S_OK; }
    HRESULT DisplayUI(int32_t, const WCHAR *, const WCHAR *, mbi::in<VARIANT>, IUnknown *) override { return E_NOTIMPL; }
    HRESULT MatchesAttributes(const WCHAR *wanted, VARIANT_BOOL *out) override { if (!out) return E_POINTER; BOOL b = 0; HRESULT r = MatchesAttributes(wanted, &b); *out = truth(b != 0); return r; }
};
Ref<ISpObjectToken> open_token(const std::u16string &id) {
    put_voices();
    Place p = Place::of(id);
    if (!p.root || !p.open()) return {};
    return Ref<ISpObjectToken>(new Token(id, p));
}
std::u16string token_id(ISpObjectToken *t) { WCHAR *w = nullptr; if (!t || t->GetId({ &w }) < 0) return {}; auto s = text_of(w); program<void>("ole32.dll", "CoTaskMemFree", static_cast<void *>(w)); return s; }
std::u16string token_text(ISpObjectToken *t, const std::u16string &value, const std::u16string &below) {
    std::u16string out;
    Place p = Place::of(token_id(t));
    if (!below.empty()) p = p.below(below);
    if (Key k = p.open()) k.text(value, out);
    return out;
}
Ref<ISpeechObjectToken> for_scripts(const Ref<ISpObjectToken> &t) {
    void *o = nullptr;
    if (t && t->QueryInterface(mbi::iid<ISpeechObjectToken>, { &o }) >= 0) return Ref<ISpeechObjectToken>(static_cast<ISpeechObjectToken *>(o));
    return {};
}

static std::u16string default_of(const std::u16string &category) {
    Place p = Place::of(category);
    std::u16string id;
    // The user's choice is in the user's part of the registry.
    if (p.root == HKLM) { Key k(Key::root(HKCU), p.path); if (k && k.text(u"DefaultTokenId", id) && !id.empty() && Place::of(id).open()) return id; }
    if (Key k = p.open(); k && k.text(u"DefaultTokenId", id) && !id.empty() && Place::of(id).open()) return id;
    if (same(category, VOICES)) return default_voice();
    Key tokens = p.below(u"Tokens").open();
    auto all = tokens.keys();
    return all.empty() ? u"" : category + u"\\Tokens\\" + all[0];
}
std::vector<Ref<ISpObjectToken>> find_tokens(const std::u16string &category, const std::u16string &required, const std::u16string &optional, HRESULT &error) {
    put_voices();
    error = S_OK;
    struct Found { std::u16string id; Place at; std::vector<bool> has; };
    std::vector<Found> found;
    Place p = Place::of(category);
    if (!p.root) { error = INVALID_REGISTRY_KEY; return {}; }
    std::u16string first = default_of(category);
    for (auto &name : p.below(u"Tokens").open().keys()) {
        Found f{ category + u"\\Tokens\\" + name, p.below(u"Tokens\\" + name), {} };
        Key a = f.at.below(u"Attributes").open();
        bool good = true;
        for (auto &one : parts(required)) good &= fits(a, one);
        if (!good) continue;
        for (auto &one : parts(optional)) f.has.push_back(fits(a, one));
        f.has.push_back(same(f.id, first));                 // and the default before its equals
        found.push_back(std::move(f));
    }
    std::stable_sort(found.begin(), found.end(), [](auto &a, auto &b) { return a.has > b.has; });
    std::vector<Ref<ISpObjectToken>> all;
    for (auto &f : found) all.push_back(Ref<ISpObjectToken>(new Token(f.id, f.at)));
    return all;
}

class Tokens final : public Object<IEnumSpObjectTokens> {
    std::vector<Ref<ISpObjectToken>> all;
    size_t next = 0;
public:
    explicit Tokens(std::vector<Ref<ISpObjectToken>> a) : all(std::move(a)) {}
    HRESULT Next(ULONG count, mbi::out<ISpObjectToken *, mbi::times(1)> to, ULONG *got) override {
        if (!to) return E_POINTER;
        ULONG n = 0;
        for (; n < count && next < all.size(); n++) { to[n] = Ref<ISpObjectToken>(all[next++]).give(); host->expose_object(to[n], &mbi::interface<ISpObjectToken>); }
        for (ULONG i = n; i < count; i++) to[i] = nullptr;
        if (got) *got = n;
        return n == count ? S_OK : S_FALSE;
    }
    HRESULT Skip(ULONG count) override { size_t n = std::min<size_t>(count, all.size() - next); next += n; return n == count ? S_OK : S_FALSE; }
    HRESULT Reset() override { next = 0; return S_OK; }
    HRESULT Clone(IEnumSpObjectTokens **out) override { if (!out) return E_POINTER; auto *t = new Tokens(all); t->next = next; *out = t; return S_OK; }
    HRESULT Item(ULONG i, ISpObjectToken **out) override { if (!out) return E_POINTER; *out = nullptr; if (i >= all.size()) return NO_MORE_ITEMS; *out = Ref<ISpObjectToken>(all[i]).give(); return S_OK; }
    HRESULT GetCount(ULONG *out) override { if (!out) return E_POINTER; *out = ULONG(all.size()); return S_OK; }
};
class ScriptTokens final : public Automation<ISpeechObjectTokens> {
    std::vector<Ref<ISpeechObjectToken>> all;
public:
    explicit ScriptTokens(std::vector<Ref<ISpeechObjectToken>> a) : all(std::move(a)) {}
    HRESULT get_Count(int32_t *out) override { if (!out) return E_POINTER; *out = int32_t(all.size()); return S_OK; }
    HRESULT Item(int32_t i, ISpeechObjectToken **out) override { if (!out) return E_POINTER; *out = nullptr; if (i < 0 || size_t(i) >= all.size()) return E_INVALIDARG; *out = Ref<ISpeechObjectToken>(all[size_t(i)]).give(); return S_OK; }
    HRESULT get__NewEnum(IUnknown **out) override { return enumerate(all, out); }
};
HRESULT speech_tokens(const std::u16string &category, const WCHAR *required, const WCHAR *optional, ISpeechObjectTokens **out) {
    if (!out) return E_POINTER;
    *out = nullptr;
    HRESULT r;
    std::vector<Ref<ISpeechObjectToken>> all;
    for (auto &t : find_tokens(category, text_of(required), text_of(optional), r)) all.push_back(for_scripts(t));
    if (r >= 0) *out = new ScriptTokens(std::move(all));
    return r;
}

class Category final : public DataKeyOf<Automation<ISpeechObjectTokenCategory, ISpObjectTokenCategory>> {
    std::u16string id;
public:
    Category() = default;
    explicit Category(const std::u16string &i) : id(i) { at = Place::of(i); }
    HRESULT SetId(const WCHAR *given, BOOL create) override {
        if (!given) return E_POINTER;
        if (at.root) return ALREADY_INITIALIZED;
        put_voices();
        Place p = Place::of(given);
        if (!p.root) return INVALID_REGISTRY_KEY;
        if (!p.open(create)) return NOT_FOUND;
        at = p;
        id = given;
        return S_OK;
    }
    HRESULT GetId(mbi::out<WCHAR *> out) override { if (HRESULT r = ready(); r < 0) return r; return from_task(out, true, id); }
    HRESULT GetDataKey(int32_t location, ISpDataKey **out) override {
        if (!out) return E_POINTER;
        *out = nullptr;
        if (HRESULT r = ready(); r < 0) return r;
        // SPDKL_DefaultLocation 0, SPDKL_CurrentUser 1, SPDKL_LocalMachine 2
        Place p = at;
        if (location) p.root = location == 1 ? HKCU : HKLM;
        if (!p.open(p.root == HKCU)) return NOT_FOUND;
        *out = new DataKey(p);
        return S_OK;
    }
    HRESULT EnumTokens(const WCHAR *required, const WCHAR *optional, IEnumSpObjectTokens **out) override {
        if (!out) return E_POINTER;
        *out = nullptr;
        if (HRESULT r = ready(); r < 0) return r;
        HRESULT r;
        auto all = find_tokens(id, text_of(required), text_of(optional), r);
        if (r < 0) return r;
        bool some = !all.empty();
        *out = new Tokens(std::move(all));
        return some ? S_OK : S_FALSE;
    }
    HRESULT SetDefaultTokenId(const WCHAR *t) override {
        if (!t) return E_POINTER;
        if (HRESULT r = ready(); r < 0) return r;
        if (!Place::of(t).open()) return NOT_FOUND;
        return Key(Key::root(HKCU), at.path, true).set(u"DefaultTokenId", t) ? S_OK : E_ACCESSDENIED;
    }
    HRESULT GetDefaultTokenId(mbi::out<WCHAR *> out) override { if (HRESULT r = ready(); r < 0) return r; auto t = default_of(id); return from_task(out, !t.empty(), t); }
    // For scripts.
    HRESULT get_Id(mbi::out<WCHAR *> out) override { if (HRESULT r = ready(); r < 0) return r; return give(out, id); }
    HRESULT put_Default(const WCHAR *t) override { return SetDefaultTokenId(t); }
    HRESULT get_Default(mbi::out<WCHAR *> out) override { if (!out) return E_POINTER; *out = nullptr; if (HRESULT r = ready(); r < 0) return r; auto t = default_of(id); return t.empty() ? NOT_FOUND : give(out, t); }
    HRESULT SetId(const WCHAR *i, VARIANT_BOOL create) override { return SetId(i, BOOL(create != 0)); }
    HRESULT GetDataKey(int32_t location, ISpeechDataKey **out) override { if (!out) return E_POINTER; *out = nullptr; ISpDataKey *k = nullptr; HRESULT r = GetDataKey(location, &k); if (r >= 0) *out = new ScriptKey(Ref<ISpDataKey>(k)); return r; }
    HRESULT EnumerateTokens(const WCHAR *required, const WCHAR *optional, ISpeechObjectTokens **out) override { if (HRESULT r = ready(); r < 0) return r; return speech_tokens(id, required, optional, out); }
};
static std::u16string category_of(const std::u16string &id) { size_t e = id.rfind(u"\\Tokens\\"); return e == id.npos ? u"" : id.substr(0, e); }
HRESULT Token::GetCategory(ISpObjectTokenCategory **out) { if (!out) return E_POINTER; *out = nullptr; if (HRESULT r = ready(); r < 0) return r; auto c = category_of(id); if (c.empty()) return NOT_FOUND; *out = new Category(c); return S_OK; }
HRESULT Token::get_Category(ISpeechObjectTokenCategory **out) { if (!out) return E_POINTER; *out = nullptr; if (HRESULT r = ready(); r < 0) return r; auto c = category_of(id); if (c.empty()) return NOT_FOUND; *out = new Category(c); return S_OK; }

HRESULT token_class(const GUID &clsid, const GUID &iid, mbi::any out) {
    if (clsid == mbi::guid_of("EF411752-3736-4CB4-9C8C-8EF4CCB58EFE")) return answer(new Factory([](const GUID &i, mbi::any o) { return answer(new Token, i, o); }), iid, out);
    if (clsid == mbi::guid_of("A910187F-0C7A-45AC-92CC-59EDAFB77B53")) return answer(new Factory([](const GUID &i, mbi::any o) { return answer(new Category, i, o); }), iid, out);
    if (clsid == mbi::guid_of("D9F6EE60-58C9-458B-88E1-2F908FD7F87C")) return answer(new Factory([](const GUID &i, mbi::any o) { return answer(new GivenKey, i, o); }), iid, out);
    return CLASS_E_CLASSNOTAVAILABLE;
}

} // namespace speech
