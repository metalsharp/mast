// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
#include "xml.hpp"

namespace {
struct Reader {
    const std::u16string &t;
    bool mixed;
    size_t i = 0;
    static bool space(char16_t c) { return c == ' ' || c == '\t' || c == '\r' || c == '\n'; }
    void spaces() { while (i < t.size() && space(t[i])) i++; }
    bool has(const char16_t *s) const { return t.compare(i, std::char_traits<char16_t>::length(s), s) == 0; }
    bool past(const char16_t *s) { size_t e = t.find(s, i); if (e == t.npos) return false; i = e + std::char_traits<char16_t>::length(s); return true; }
    bool name(std::u16string &out) {
        size_t from = i;
        while (i < t.size() && !space(t[i]) && t[i] != '>' && t[i] != '/' && t[i] != '=' && t[i] != '<' && t[i] != '"' && t[i] != '\'' && t[i] != '&') i++;
        out = t.substr(from, i - from);
        return i > from && !(out[0] >= '0' && out[0] <= '9') && out[0] != '-' && out[0] != '.';
    }
    bool entity(std::u16string &out) {
        size_t e = t.find(u';', i);
        if (e == t.npos || e - i > 10) return false;
        std::u16string n = t.substr(i + 1, e - i - 1);
        i = e + 1;
        if (n == u"lt") out += u'<'; else if (n == u"gt") out += u'>'; else if (n == u"amp") out += u'&'; else if (n == u"quot") out += u'"'; else if (n == u"apos") out += u'\'';
        else {
            if (n.size() < 2 || n[0] != '#') return false;
            bool hex = n[1] == 'x';
            uint32_t c = 0;
            if (hex && n.size() < 3) return false;
            for (size_t k = hex ? 2 : 1; k < n.size(); k++) {
                uint32_t d = n[k] >= '0' && n[k] <= '9' ? n[k] - '0' : hex && (n[k] | 32) >= 'a' && (n[k] | 32) <= 'f' ? (n[k] | 32) - 'a' + 10 : 99;
                if (d == 99) return false;
                c = c * (hex ? 16 : 10) + d;
            }
            if (!c || c > 0x10FFFF) return false;
            if (c >= 0x10000) { out += char16_t(0xD7C0 + (c >> 10)); out += char16_t(0xDC00 | (c & 0x3FF)); } else out += char16_t(c);
        }
        return true;
    }
    // Comments, processing instructions and white space around the elements.
    bool between() {
        for (;;) { spaces(); if (has(u"<!--")) { if (!past(u"-->")) return false; } else if (has(u"<?")) { if (!past(u"?>")) return false; } else return true; }
    }
    void words(Xml &e, std::u16string &run, size_t from) {
        if (!mixed) { e.text += run; run.clear(); return; }
        if (run.empty()) return;
        auto w = std::make_shared<Xml>();
        w->text = run; w->at = from; w->length = i - from;
        e.children.push_back(w);
        run.clear();
    }
    Node element(int depth) {
        if (depth > 60 || i >= t.size() || t[i] != '<') return nullptr;
        auto e = std::make_shared<Xml>();
        e->at = i++;
        if (!name(e->name)) return nullptr;
        for (;;) {
            size_t before = i;
            spaces();
            if (i >= t.size()) return nullptr;
            if (has(u"/>")) { i += 2; e->length = i - e->at; return e; }
            if (t[i] == '>') { i++; break; }
            std::u16string n, v;
            if (before == i || !name(n) || e->attribute(n)) return nullptr;
            spaces();
            if (i >= t.size() || t[i++] != '=') return nullptr;
            spaces();
            if (i >= t.size() || (t[i] != '"' && t[i] != '\'')) return nullptr;
            char16_t q = t[i++];
            while (i < t.size() && t[i] != q) { if (t[i] == '<') return nullptr; if (t[i] == '&') { if (!entity(v)) return nullptr; } else v += t[i++]; }
            if (i++ >= t.size()) return nullptr;
            e->attributes.push_back({ n, v });
        }
        std::u16string run;
        size_t from = i;
        while (i < t.size()) {
            if (has(u"</")) {
                words(*e, run, from);
                i += 2;
                std::u16string n;
                if (!name(n) || n != e->name) return nullptr;
                spaces();
                if (i >= t.size() || t[i++] != '>') return nullptr;
                e->length = i - e->at;
                if (!mixed && !e->children.empty()) e->text.clear();        // the white space between them
                return e;
            }
            if (has(u"<!--")) { if (!past(u"-->")) return nullptr; }
            else if (has(u"<![CDATA[")) { size_t s = i + 9; if (!past(u"]]>")) return nullptr; run += t.substr(s, i - 3 - s); }
            else if (has(u"<?")) { if (!past(u"?>")) return nullptr; }
            else if (t[i] == '<') { words(*e, run, from); Node c = element(depth + 1); if (!c) return nullptr; e->children.push_back(c); from = i; }
            else if (t[i] == '&') { if (!entity(run)) return nullptr; }
            else run += t[i++];
        }
        return nullptr;
    }
};
void escape(std::u16string &out, const std::u16string &t, bool attribute) {
    for (char16_t c : t) switch (c) {
        case '<': out += u"&lt;"; break;
        case '>': out += u"&gt;"; break;
        case '&': out += u"&amp;"; break;
        case '"': out += attribute ? u"&quot;" : u"\""; break;
        default: out += c;
    }
}
void write(std::u16string &out, const Xml &e, size_t depth) {
    out.append(depth * 2, u' ');
    out += u"<" + e.name;
    for (auto &a : e.attributes) { out += u" " + a.first + u"=\""; escape(out, a.second, true); out += u"\""; }
    if (e.children.empty() && e.text.empty()) { out += u" />\r\n"; return; }
    out += u">";
    if (e.children.empty()) escape(out, e.text, false);
    else { out += u"\r\n"; for (auto &c : e.children) write(out, *c, depth + 1); out.append(depth * 2, u' '); }
    out += u"</" + e.name + u">\r\n";
}
} // namespace

Node xml_read(const std::u16string &text, bool mixed) {
    Reader r{ text, mixed };
    if (!text.empty() && text[0] == 0xFEFF) r.i = 1;
    if (!r.between()) return nullptr;
    Node n = r.element(0);
    if (!n || !r.between()) return nullptr;
    while (r.i < text.size() && !text[r.i]) r.i++;
    return r.i == text.size() ? n : nullptr;
}
std::u16string xml_text(const Node &root, bool declaration) {
    std::u16string out = declaration ? u"<?xml version=\"1.0\" encoding=\"UTF-16\"?>\r\n" : u"";
    if (root) write(out, *root, 0);
    if (out.ends_with(u"\r\n")) out.resize(out.size() - 2);
    return out;
}
Node xml_copy(const Node &n) {
    if (!n) return nullptr;
    auto c = std::make_shared<Xml>(*n);
    for (auto &k : c->children) k = xml_copy(k);
    return c;
}
std::u16string xml_trimmed(const std::u16string &t) {
    size_t a = 0, b = t.size();
    while (a < b && Reader::space(t[a])) a++;
    while (b > a && Reader::space(t[b - 1])) b--;
    return t.substr(a, b - a);
}
