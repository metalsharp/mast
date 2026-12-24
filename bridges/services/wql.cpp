// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// WMI's queries and paths, from Microsoft's documentation of WQL: SELECT with its WHERE. ASSOCIATORS OF, REFERENCES OF and
// queries for events aren't there.
#include "wmi.hpp"
#include <algorithm>
#include <cmath>

namespace wmi {

std::vector<const Class *> ancestors(const Class *c) { std::vector<const Class *> a; for (auto &k : classes()) if (c && k.space == c->space && same(k.name, c->super)) a.push_back(&k); return a; }
bool derives(const Class *c, const std::u16string &from) { return c && (same(c->name, from) || same(c->super, from)); }
// A class that others derive from is asked for by them, though nothing more is known of it.
const Class *find_class(const std::u16string &space, const std::u16string &name) {
    for (auto &c : classes()) if (c.space == space && same(c.name, name)) return &c;
    for (auto &c : classes()) if (c.space == space && !name.empty() && same(c.super, name)) return &c;
    return nullptr;
}
bool space_known(const std::u16string &s) { return s == u"root" || s == u"root\\cimv2" || s == u"root\\default" || s == u"root\\wmi" || s == u"root\\securitycenter" || s == u"root\\securitycenter2"; }
HRESULT connect(const std::u16string &given, std::u16string &space) {
    std::u16string s = lower(given);
    for (auto &c : s) if (c == '/') c = '\\';
    if (s.starts_with(u"\\\\")) {
        size_t e = s.find(u'\\', 2);
        std::u16string server = s.substr(2, e == s.npos ? s.npos : e - 2);
        if (server != u"." && server != u"localhost" && server != u"127.0.0.1" && !same(server, computer_name())) return hr(0x800706BA);     // RPC_S_SERVER_UNAVAILABLE
        s = e == s.npos ? u"" : s.substr(e + 1);
    }
    while (s.starts_with(u"\\")) s = s.substr(1);
    while (s.ends_with(u"\\")) s.pop_back();
    if (s.empty()) s = u"root\\cimv2";
    if (!space_known(s)) return INVALID_NAMESPACE;
    space = s;
    return S_OK;
}

static std::u16string escaped(const std::u16string &t) { std::u16string o; for (char16_t c : t) { if (c == '\\' || c == '"') o += '\\'; o += c; } return o; }
std::u16string to_text(const Value &v) {
    switch (v.kind) {
    case Value::NUMBER: return number(v.n);
    case Value::REAL: { char t[40]; snprintf(t, sizeof t, "%g", v.r); return widen(t); }
    case Value::TEXT: return v.t;
    case Value::TRUTH: return v.n ? u"True" : u"False";
    default: return {};
    }
}
std::u16string Thing::path() const {
    if (!of) return {};
    if (!instance) return of->name;
    if (of->singleton) return of->name + u"=@";
    std::u16string keys;
    for (auto &k : of->properties) if (k.key) {
        auto p = find(k.name);
        if (!p) return {};
        keys += (keys.empty() ? u"." : u",") + k.name + u"=" + (k.type == STRING ? u"\"" + escaped(p->value.t) + u"\"" : to_text(p->value));
    }
    return of->name + keys;
}
bool Thing::system(const std::u16string &given, Value &v, int32_t &type) const {
    std::u16string n = lower(given);
    std::u16string top = of ? (of->super.empty() ? of->name : of->super) : name, me = of ? of->name : name;
    type = STRING;
    v = {};
    if (n == u"__class") v = me;
    else if (n == u"__superclass") { if (of && !of->super.empty()) v = of->super; }
    else if (n == u"__dynasty") v = top;
    else if (n == u"__relpath") { auto p = path(); if (!p.empty()) v = p; }
    else if (n == u"__path") { auto p = path(); if (!p.empty()) { auto s = of->space; for (auto &c : s) if (c >= 'a' && c <= 'z') c -= 32; v = u"\\\\" + computer_name() + u"\\" + s + u":" + p; } }
    else if (n == u"__namespace") { if (of) { auto s = of->space; for (auto &c : s) if (c >= 'a' && c <= 'z') c -= 32; v = s; } }
    else if (n == u"__server") { if (of) v = computer_name(); }
    else if (n == u"__genus") { v = instance || !of ? (instance ? 2 : 1) : 1; type = SINT32; }
    else if (n == u"__property_count") { v = properties.size(); type = SINT32; }
    else if (n == u"__derivation") { std::vector<Value> d; if (of && !of->super.empty()) d.push_back(of->super); v = d; type = STRING | ARRAY; }
    else return false;
    return true;
}
Thing class_thing(const Class *c) { Thing t; t.of = c; t.name = c->name; t.properties = c->properties; return t; }
std::vector<Thing> instances(const std::u16string &space, const Class *c, bool) {
    std::vector<Thing> all;
    std::vector<Row> rows;
    if (c && c->space == space && c->rows) c->rows(rows);
    for (auto &r : rows) {
        Thing t = class_thing(c);
        t.instance = true;
        for (auto &p : t.properties) if (auto v = r.find(p.name); v != r.end()) p.value = std::move(v->second);
        all.push_back(std::move(t));
    }
    return all;
}

// WQL.

namespace {
struct Token { enum Kind { END, WORD, TEXT, NUMBER, SIGN } kind = END; std::u16string t; };
struct Parser {
    std::vector<Token> all;
    size_t at = 0;
    std::vector<std::u16string> asked;
    bool scan(const std::u16string &s) {
        for (size_t i = 0; i < s.size();) {
            char16_t c = s[i];
            if (c == ' ' || c == '\t' || c == '\r' || c == '\n') { i++; continue; }
            Token k;
            auto letter = [](char16_t c) { return (c | 32) >= 'a' && (c | 32) <= 'z' ? true : c == '_' || c >= 0x80; };
            auto digit = [](char16_t c) { return c >= '0' && c <= '9'; };
            if (c == '\'' || c == '"') {
                k.kind = Token::TEXT;
                for (i++;; i++) {
                    if (i >= s.size()) return false;
                    if (s[i] == '\\' && i + 1 < s.size()) { k.t += s[++i]; continue; }
                    if (s[i] == c) { i++; break; }
                    k.t += s[i];
                }
            } else if (digit(c) || ((c == '-' || c == '+' || c == '.') && i + 1 < s.size() && (digit(s[i + 1]) || s[i + 1] == '.'))) {
                k.kind = Token::NUMBER;
                do k.t += s[i++]; while (i < s.size() && (digit(s[i]) || s[i] == '.' || letter(s[i])));
            } else if (letter(c)) { k.kind = Token::WORD; while (i < s.size() && (letter(s[i]) || digit(s[i]) || s[i] == '.')) k.t += s[i++]; }
            else {
                k.kind = Token::SIGN;
                std::u16string two = s.substr(i, 2);
                if (two == u"<>" || two == u"!=" || two == u"<=" || two == u">=") { k.t = two; i += 2; }
                else if (c == '=' || c == '<' || c == '>' || c == '(' || c == ')' || c == ',' || c == '*') { k.t = c; i++; }
                else return false;
            }
            all.push_back(k);
        }
        all.push_back({});
        return true;
    }
    const Token &now() const { return all[at]; }
    bool word(const char16_t *w) { if (now().kind == Token::WORD && same(now().t, w)) { at++; return true; } return false; }
    bool sign(const char16_t *w) { if (now().kind == Token::SIGN && now().t == w) { at++; return true; } return false; }
    using Test = std::function<bool(const Thing &)>;
    bool either(Test &out) {
        Test a, b;
        if (!both(a)) return false;
        while (word(u"OR")) { if (!both(b)) return false; a = [a, b](const Thing &t) { return a(t) || b(t); }; }
        out = a;
        return true;
    }
    bool both(Test &out) {
        Test a, b;
        if (!one(a)) return false;
        while (word(u"AND")) { if (!one(b)) return false; a = [a, b](const Thing &t) { return a(t) && b(t); }; }
        out = a;
        return true;
    }
    struct Side { bool property = false, none = false; std::u16string name; Value v; };
    bool side(Side &s) {
        const Token &k = now();
        if (k.kind == Token::TEXT) s.v = k.t;
        else if (k.kind == Token::NUMBER) {
            std::string t = narrow(k.t.c_str());
            char *end;
            if (t.find_first_of(".") != t.npos) s.v = strtod(t.c_str(), &end);
            else s.v = t[0] == '-' ? int64_t(strtoll(t.c_str(), &end, 0)) : int64_t(strtoull(t.c_str(), &end, 0));
            if (*end) return false;
        } else if (k.kind == Token::WORD) {
            if (same(k.t, u"TRUE")) s.v = true; else if (same(k.t, u"FALSE")) s.v = false; else if (same(k.t, u"NULL")) s.none = true;
            else { s.property = true; s.name = k.t; asked.push_back(k.t); }
        } else return false;
        at++;
        return true;
    }
    static Value value(const Side &s, const Thing &t) {
        if (!s.property) return s.v;
        if (auto p = t.find(s.name)) return p->value;
        Value v;
        int32_t type;
        return t.system(s.name, v, type) ? v : Value();
    }
    static bool real(const Value &v, double &d) {
        if (v.kind == Value::NUMBER || v.kind == Value::TRUTH) { d = double(v.n); return true; }
        if (v.kind == Value::REAL) { d = v.r; return true; }
        if (v.kind != Value::TEXT || v.t.empty()) return false;
        std::string t = narrow(v.t.c_str());
        char *end;
        d = strtod(t.c_str(), &end);
        return !*end;
    }
    // Less than, equal or greater; false if they can't be compared.
    static bool compare(const Value &a, const Value &b, int &r) {
        if (a.kind == Value::NONE || b.kind == Value::NONE || a.kind == Value::LIST || b.kind == Value::LIST) return false;
        if (a.kind == Value::TEXT && b.kind == Value::TEXT) { auto x = lower(a.t), y = lower(b.t); r = x < y ? -1 : x > y; return true; }
        if (a.kind == Value::TRUTH || b.kind == Value::TRUTH) {
            auto truth = [](const Value &v, bool &o) { if (v.kind == Value::TEXT) { o = same(v.t, u"true"); return o || same(v.t, u"false"); } o = v.kind == Value::REAL ? v.r != 0 : v.n != 0; return true; };
            bool x, y;
            if (!truth(a, x) || !truth(b, y)) return false;
            r = int(x) - int(y);
            return true;
        }
        if (a.kind == Value::NUMBER && b.kind == Value::NUMBER) { r = a.n < b.n ? -1 : a.n > b.n; return true; }
        double x, y;
        if (!real(a, x) || !real(b, y)) { auto s = lower(to_text(a)), u = lower(to_text(b)); r = s < u ? -1 : s > u; return true; }
        r = x < y ? -1 : x > y;
        return true;
    }
    // LIKE: % for any text, _ for one character, [a-f] for one of these and [^a-f] for one of the others.
    static bool like(const char16_t *t, const char16_t *p) {
        for (;; t++, p++) {
            if (!*p) return !*t;
            if (*p == '%') { while (*p == '%') p++; if (!*p) return true; for (; *t; t++) if (like(t, p)) return true; return false; }
            if (!*t) return false;
            if (*p == '_') continue;
            if (*p == '[') {
                const char16_t *e = p + 1;
                bool no = *e == '^', in = false;
                if (no) e++;
                for (const char16_t *s = e; *e && (*e != ']' || e == s); e++) { if (e[1] == '-' && e[2] && e[2] != ']') { in |= *t >= *e && *t <= e[2]; e += 2; } else in |= *t == *e; }
                if (*e == ']') { if (in == no) return false; p = e; continue; }
            }
            if (*p != *t) return false;
        }
    }
    bool one(Test &out) {
        if (word(u"NOT")) { Test a; if (!one(a)) return false; out = [a](const Thing &t) { return !a(t); }; return true; }
        if (sign(u"(")) return either(out) && sign(u")");
        Side a, b;
        if (!side(a)) return false;
        if (word(u"IS")) {
            bool no = word(u"NOT");
            if (!word(u"NULL") || !a.property) return false;
            out = [a, no](const Thing &t) { return (value(a, t).kind == Value::NONE) != no; };
            return true;
        }
        bool no = word(u"NOT");
        if (word(u"LIKE")) {
            if (!side(b) || b.v.kind != Value::TEXT) return false;
            std::u16string pattern = lower(b.v.t);
            out = [a, pattern, no](const Thing &t) { Value v = value(a, t); return v.kind != Value::NONE && like(lower(to_text(v)).c_str(), pattern.c_str()) != no; };
            return true;
        }
        if (no) return false;
        if (word(u"ISA")) {
            if (!side(b) || b.v.kind != Value::TEXT) return false;
            out = [b](const Thing &t) { return derives(t.of, b.v.t); };
            return true;
        }
        std::u16string s = now().kind == Token::SIGN ? now().t : u"";
        if (s != u"=" && s != u"<>" && s != u"!=" && s != u"<" && s != u">" && s != u"<=" && s != u">=") return false;
        at++;
        if (!side(b) || (!a.property && !b.property)) return false;
        if (a.none || b.none) {
            // = NULL is as IS NULL.
            if (s != u"=" && s != u"<>" && s != u"!=") return false;
            Side p = a.none ? b : a;
            bool equal = s == u"=";
            out = [p, equal](const Thing &t) { return (value(p, t).kind == Value::NONE) == equal; };
            return true;
        }
        out = [a, b, s](const Thing &t) {
            int r;
            if (!compare(value(a, t), value(b, t), r)) return false;
            return s == u"=" ? r == 0 : s == u"<" ? r < 0 : s == u">" ? r > 0 : s == u"<=" ? r <= 0 : s == u">=" ? r >= 0 : r != 0;
        };
        return true;
    }
};
}
bool parse(const std::u16string &text, Query &out) {
    Parser p;
    if (!p.scan(text) || !p.word(u"SELECT")) return false;
    if (p.sign(u"*")) out.all = true;
    else do { if (p.now().kind != Token::WORD) return false; out.chosen.push_back(p.now().t); p.at++; } while (p.sign(u","));
    if (!p.word(u"FROM") || p.now().kind != Token::WORD) return false;
    out.from = p.now().t;
    p.at++;
    out.meta = same(out.from, u"meta_class");
    if (p.word(u"WHERE") && !p.either(out.fits)) return false;
    out.asked = p.asked;
    return p.now().kind == Token::END;
}
HRESULT ask(const std::u16string &space, const std::u16string &text, std::vector<Thing> &out) {
    Query q;
    if (!parse(text, q)) return INVALID_QUERY;
    if (q.meta) {
        for (auto &c : classes()) if (c.space == space) { Thing t = class_thing(&c); if (!q.fits || q.fits(t)) out.push_back(t); }
        return S_OK;
    }
    const Class *c = find_class(space, q.from);
    if (!c) return INVALID_CLASS;
    Thing shape = class_thing(c);
    Value v;
    int32_t type;
    for (auto *names : { &q.chosen, &q.asked }) for (auto &n : *names) if (!shape.find(n) && !shape.system(n, v, type)) return INVALID_QUERY;
    // Every class that has the name or derives from it.
    for (auto &k : classes()) {
        if (k.space != space || !derives(&k, q.from)) continue;
        for (auto &t : instances(space, &k)) {
            if (q.fits && !q.fits(t)) continue;
            if (!q.all) std::erase_if(t.properties, [&](const Property &p) { return std::none_of(q.chosen.begin(), q.chosen.end(), [&](auto &n) { return same(n, p.name); }); });
            out.push_back(std::move(t));
        }
    }
    return S_OK;
}

HRESULT by_path(const std::u16string &space, const std::u16string &given, Thing &out) {
    std::u16string path = given, at = space;
    // \\server\namespace:rest, where a colon in quotes isn't meant.
    size_t colon = path.find(u':'), quote = path.find_first_of(u"\"'"), dot = path.find_first_of(u".=");
    if (colon != path.npos && (quote == path.npos || colon < quote) && (path.starts_with(u"\\\\") || path.starts_with(u"//") || dot == path.npos || colon < dot)) {
        HRESULT r = connect(path.substr(0, colon), at);
        if (r < 0) return r;
        path = path.substr(colon + 1);
    }
    size_t e = path.find_first_of(u".=");
    std::u16string name = path.substr(0, e);
    if (name.empty()) return INVALID_OBJECT_PATH;
    const Class *c = find_class(at, name);
    if (!c) return e == path.npos ? NOT_FOUND : INVALID_CLASS;
    if (e == path.npos) { out = class_thing(c); return S_OK; }
    std::vector<std::pair<std::u16string, std::u16string>> keys;
    bool single = path[e] == '=';
    size_t i = e + 1;
    while (i <= path.size()) {
        std::u16string key, value;
        if (!single) { size_t q = path.find(u'=', i); if (q == path.npos || q == i) return INVALID_OBJECT_PATH; key = path.substr(i, q - i); i = q + 1; }
        if (i < path.size() && (path[i] == '"' || path[i] == '\'')) {
            char16_t q = path[i++];
            for (;; i++) { if (i >= path.size()) return INVALID_OBJECT_PATH; if (path[i] == '\\' && i + 1 < path.size()) { value += path[++i]; continue; } if (path[i] == q) { i++; break; } value += path[i]; }
        } else while (i < path.size() && path[i] != ',') value += path[i++];
        keys.push_back({ key, value });
        if (i >= path.size()) break;
        if (path[i++] != ',' || single) return INVALID_OBJECT_PATH;
    }
    for (auto &k : keys) if (!k.first.empty() && !class_thing(c).find(k.first)) return INVALID_OBJECT_PATH;
    for (auto &t : instances(at, c)) {
        bool fits = true;
        for (auto &k : keys) {
            if (k.first.empty()) {
                if (k.second == u"@") continue;
                for (auto &p : c->properties) if (p.key) { fits = same(to_text(t.find(p.name)->value), k.second); break; }
            } else fits &= same(to_text(t.find(k.first)->value), k.second);
        }
        if (fits) { out = std::move(t); return S_OK; }
    }
    return NOT_FOUND;
}
HRESULT call(const std::u16string &space, const std::u16string &path, const std::u16string &method, const Thing *in, Thing &out) {
    Thing of;
    HRESULT r = by_path(space, path, of);
    if (r < 0) return r;
    for (auto &m : of.of->methods) if (same(m.name, method)) {
        if (!of.instance && !m.of_class) return INVALID_METHOD_PARAMETERS;
        out = {};
        out.name = u"__PARAMETERS";
        out.instance = true;
        out.properties = m.out;
        return m.call(&of, in ? in->properties : std::vector<Property>(), out.properties);
    }
    return INVALID_METHOD;
}

VARIANT to_variant(const Value &v, int32_t type) {
    VARIANT o;
    if (v.kind == Value::NONE) { o.vt = VT_NULL; return o; }
    if (v.kind == Value::LIST) {
        std::vector<VARIANT> all;
        for (auto &e : v.list) all.push_back(to_variant(e, type & ~ARRAY));
        int32_t t = type & ~ARRAY;
        WORD kind = t == STRING || t == DATETIME || t == UINT64 || t == SINT64 ? VT_BSTR : t == BOOLEAN ? VT_BOOL : t == UINT8 ? VT_UI1 : t == SINT16 ? VT_I2 : VT_I4;
        o = array_of(kind, all);
        for (auto &e : all) clear(e);
        return o;
    }
    switch (type) {
    case BOOLEAN: return of_bool(v.n != 0);
    case UINT8: o.vt = VT_UI1; o.bVal = uint8_t(v.n); return o;
    case SINT16: o.vt = VT_I2; o.iVal = int16_t(v.n); return o;
    case UINT16: case SINT32: case UINT32: return of_number(int32_t(v.n));
    case REAL32: o.vt = VT_R4; o.fltVal = float(v.kind == Value::REAL ? v.r : double(v.n)); return o;
    case REAL64: o.vt = VT_R8; o.dblVal = v.kind == Value::REAL ? v.r : double(v.n); return o;
    case UINT64: return of_text(widen(std::to_string(uint64_t(v.n))));
    }
    return of_text(to_text(v));
}
bool from_variant(const VARIANT &given, int32_t type, Value &out) {
    VARIANT v = plain(given);
    out = {};
    if (v.vt == VT_NULL || missing(v)) return true;
    if (type & ARRAY) {
        std::vector<VARIANT> all;
        if (!elements_of(v, all)) return false;
        std::vector<Value> list;
        bool good = true;
        for (auto &e : all) { Value x; good &= from_variant(e, type & ~ARRAY, x); list.push_back(x); clear(e); }
        out = Value(list);
        return good;
    }
    int64_t n;
    double r;
    bool b;
    std::u16string t;
    switch (type) {
    case OBJECT: return v.vt == VT_UNKNOWN || v.vt == VT_DISPATCH;
    case BOOLEAN: if (to_truth(v, b) < 0) return false; out = b; return true;
    case REAL32: case REAL64: if (to_real(v, r) < 0) return false; out = r; return true;
    case STRING: case DATETIME: case REFERENCE: if (v.vt != VT_BSTR || to_text(v, t) < 0) return false; out = t; return true;
    }
    if (v.vt == VT_BSTR) { std::string s = narrow(text_of(v.bstrVal).c_str()); char *end; n = int64_t(strtoull(s.c_str(), &end, 0)); if (s.empty() || *end) return false; }
    else if (to_number(v, n) < 0) return false;
    out = n;
    return true;
}
std::u16string text_of_thing(const Thing &t) {
    static const std::map<int32_t, const char16_t *> names = { { SINT16, u"sint16" }, { SINT32, u"sint32" }, { STRING, u"string" }, { BOOLEAN, u"boolean" }, { UINT8, u"uint8" }, { UINT16, u"uint16" }, { UINT32, u"uint32" }, { UINT64, u"uint64" }, { DATETIME, u"datetime" },
        { OBJECT, u"object" }, { REAL32, u"real32" } };
    std::u16string me = t.of ? t.of->name : t.name, o = t.instance ? u"\ninstance of " + me + u"\n{\n" : u"\nclass " + me + (t.of && !t.of->super.empty() ? u" : " + t.of->super : u"") + u"\n{\n";
    for (auto &p : t.properties) {
        int32_t type = p.type & ~ARRAY;
        if (!t.instance) { o += u"\t" + std::u16string(p.key ? u"[key] " : u"") + names.at(type) + u" " + p.name + (p.type & ARRAY ? u"[]" : u"") + u";\n"; continue; }
        if (p.value.kind == Value::NONE) continue;
        auto one = [&](const Value &v) { return type == STRING || type == DATETIME || type == UINT64 ? u"\"" + escaped(to_text(v)) + u"\"" : type == BOOLEAN ? std::u16string(v.n ? u"TRUE" : u"FALSE") : to_text(v); };
        o += u"\t" + p.name + u" = ";
        if (p.value.kind == Value::LIST) { o += u"{"; bool more = false; for (auto &e : p.value.list) { if (more) o += u", "; o += one(e); more = true; } o += u"}"; } else o += one(p.value);
        o += u";\n";
    }
    return o + u"};\n";
}

} // namespace wmi
