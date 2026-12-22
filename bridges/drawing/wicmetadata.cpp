// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// windowscodecs.dll's metadata: a tree of names and values that a codec fills from its file, and the queries that go
// through it, such as "/app1/ifd/{ushort=274}" or "/tEXt/{str=Comment}". From Microsoft's documentation of the
// metadata query language and of the native image format metadata queries.
#include "wicmetadata.hpp"
#include <algorithm>
#include <mutex>

namespace wic {

Value Value::text(const std::string &t, bool wide) {
    Value v;
    v.type = wide ? VT_LPWSTR : VT_LPSTR;
    if (wide) { auto w = widen(t); v.bytes.assign(reinterpret_cast<const uint8_t *>(w.data()), reinterpret_cast<const uint8_t *>(w.data() + w.size())); }
    else v.bytes.assign(t.begin(), t.end());
    return v;
}
size_t size_of(uint16_t type) {
    switch (type) {
    case VT_I1: case VT_UI1: return 1;
    case VT_I2: case VT_UI2: case VT_BOOL: return 2;
    case VT_I4: case VT_UI4: case VT_R4: return 4;
    case VT_I8: case VT_UI8: case VT_R8: case 64: return 8;
    }
    return 0;
}

HRESULT give(const Value &v, PROPVARIANT *out, const std::shared_ptr<Metadata> &m, const std::u16string &at) {
    memset(out, 0, sizeof *out);
    if (v.type == VT_UNKNOWN) {
        out->vt = VT_UNKNOWN;
        auto *q = new_query_reader(m, at);
        out->punkVal = q;
        // The program finds it in a structure, where nothing says what it is.
        host->expose_object(q, &mbi::interface<IWICMetadataQueryReader>);
        return S_OK;
    }
    out->vt = v.type;
    if (v.type == VT_LPSTR || v.type == VT_LPWSTR) {
        size_t n = v.bytes.size(), end = v.type == VT_LPSTR ? 1 : 2;
        auto *p = static_cast<uint8_t *>(task_memory(n + end));
        if (!p) return E_OUTOFMEMORY;
        memcpy(p, v.bytes.data(), n);
        memset(p + n, 0, end);
        out->pointer = p;
    } else if (v.type == VT_BLOB || v.type & VT_VECTOR) {
        size_t each = v.type == VT_BLOB ? 1 : size_of(v.type & 0xFF);
        void *p = task_memory(std::max<size_t>(1, v.bytes.size()));
        if (!p) return E_OUTOFMEMORY;
        memcpy(p, v.bytes.data(), v.bytes.size());
        out->list.count = static_cast<uint32_t>(v.bytes.size() / std::max<size_t>(1, each));
        out->list.at = p;
    } else out->uhVal = v.number;
    return S_OK;
}
HRESULT take(const PROPVARIANT &p, Value &out) {
    out = {};
    out.type = p.vt;
    if (p.vt == VT_LPSTR) { if (!p.pszVal) return E_INVALIDARG; out.bytes.assign(p.pszVal, p.pszVal + strlen(p.pszVal)); }
    else if (p.vt == VT_LPWSTR || p.vt == VT_BSTR) {
        if (!p.pwszVal) return E_INVALIDARG;
        out.type = VT_LPWSTR;
        size_t n = std::char_traits<WCHAR>::length(p.pwszVal);
        out.bytes.assign(reinterpret_cast<const uint8_t *>(p.pwszVal), reinterpret_cast<const uint8_t *>(p.pwszVal + n));
    } else if (p.vt == VT_UNKNOWN) {
        if (!p.punkVal) return E_INVALIDARG;
        // A block that the program made with CreateQueryWriter.
        void *q = nullptr;
        if (p.punkVal->QueryInterface(mbi::iid<IWICMetadataQueryReader>, { &q }) < 0) return WINCODEC_ERR_PROPERTYUNEXPECTEDTYPE;
        Ref<IWICMetadataQueryReader> hold(static_cast<IWICMetadataQueryReader *>(q));
        if (auto m = metadata_of(hold.get())) out.below = m->values;
    } else if (p.vt == VT_BLOB || p.vt & VT_VECTOR) {
        size_t each = p.vt == VT_BLOB ? 1 : size_of(p.vt & 0xFF);
        if (!each) return WINCODEC_ERR_PROPERTYUNEXPECTEDTYPE;
        auto *b = static_cast<const uint8_t *>(p.list.at);
        out.bytes.assign(b, b + (b ? each * p.list.count : 0));
    } else {
        size_t n = size_of(p.vt);
        if (!n && p.vt != VT_EMPTY && p.vt != VT_NULL) return WINCODEC_ERR_PROPERTYUNEXPECTEDTYPE;
        memcpy(&out.number, &p.uhVal, n);
    }
    return S_OK;
}

// The names that Windows' property system has for the common ones, in each kind of file.
struct Policy { const char *name; int tag; bool exif; const char *png; };
static const Policy policies[] = {
    { "System.Photo.Orientation", 274, false, nullptr }, { "System.Photo.CameraManufacturer", 271, false, nullptr }, { "System.Photo.CameraModel", 272, false, nullptr },
    { "System.ApplicationName", 305, false, "Software" }, { "System.Author", 315, false, "Author" }, { "System.Copyright", 33432, false, "Copyright" }, { "System.Title", 270, false, "Title" },
    { "System.Subject", 270, false, "Description" }, { "System.Comment", 37510, true, "Comment" }, { "System.Photo.DateTaken", 36867, true, "Creation Time" }, { "System.Photo.ExposureTime", 33434, true, nullptr },
    { "System.Photo.FNumber", 33437, true, nullptr }, { "System.Photo.ISOSpeed", 34855, true, nullptr }, { "System.Photo.FocalLength", 37386, true, nullptr }, { "System.Photo.Flash", 37385, true, nullptr },
    { "System.Photo.WhiteBalance", 41987, true, nullptr }, { "System.Photo.MeteringMode", 37383, true, nullptr }, { "System.Photo.ExposureProgram", 34850, true, nullptr }, { "System.Photo.ExposureBias", 37380, true, nullptr },
    { "System.Photo.MaxAperture", 37381, true, nullptr }, { "System.Photo.LightSource", 37384, true, nullptr }, { "System.Photo.LensModel", 42036, true, nullptr }, { "System.Photo.LensManufacturer", 42035, true, nullptr },
    { "System.Image.ColorSpace", 40961, true, nullptr },
};
static constexpr GUID png = mbi::guid_of("1B7CFAF4-713F-473C-BBCD-6137425FAEAF"), jpeg = mbi::guid_of("19E4A5AA-5662-4FC5-A0C0-1758028E1057");
static std::u16string low(std::u16string t) { for (auto &c : t) if (c >= 'A' && c <= 'Z') c += 32; return t; }
// A query as a path, whatever way the program wrote it.
static std::u16string path_of(const Metadata &m, const WCHAR *name) {
    std::u16string q = name;
    if (q.empty() || q[0] == '/') return q;
    for (auto &p : policies) {
        if (low(q) != low(widen(p.name))) continue;
        if (m.container == png) return p.png ? u"/tEXt/{str=" + widen(p.png) + u"}" : std::u16string();
        return (m.container == jpeg ? u"/app1" : u"") + std::u16string(p.exif ? u"/ifd/exif/{ushort=" : u"/ifd/{ushort=") + widen(std::to_string(p.tag)) + u"}";
    }
    return {};
}
// The next part of a path: its name, and which of those with the name.
static bool part_of(const std::u16string &path, size_t &at, std::u16string &name, size_t &index) {
    if (at >= path.size() || path[at] != '/') return false;
    at++;
    index = 0;
    if (at < path.size() && path[at] == '[') {
        size_t end = path.find(u']', at);
        if (end == path.npos) return false;
        for (size_t i = at + 1; i < end; i++) { if (path[i] < '0' || path[i] > '9') return false; index = index * 10 + (path[i] - '0'); }
        at = end + 1;
    }
    size_t from = at;
    int depth = 0;
    for (; at < path.size() && (depth || path[at] != '/'); at++) {
        if (path[at] == '\\' && at + 1 < path.size()) at++;
        else if (path[at] == '{') depth++;
        else if (path[at] == '}') depth--;
    }
    name = low(path.substr(from, at - from));
    std::erase(name, u'\\');
    return !name.empty();
}
template <class V> static auto walk(V &values, const std::u16string &path) -> decltype(&values[0].second) {
    auto *here = &values;
    decltype(&values[0].second) found = nullptr;
    size_t at = 0, index = 0;
    std::u16string name;
    if (path.empty()) return nullptr;
    while (at < path.size()) {
        if (!here || !part_of(path, at, name, index)) return nullptr;
        found = nullptr;
        for (auto &[n, v] : *here) if (low(n) == name && !index--) { found = &v; break; }
        if (!found) return nullptr;
        here = found->type == VT_UNKNOWN ? &found->below : nullptr;
    }
    return found;
}
const Value *find(const Values &v, const std::u16string &path) { return walk(v, path); }

class Strings final : public Object<IEnumString> {
    std::vector<std::u16string> all;
    size_t at = 0;
public:
    explicit Strings(std::vector<std::u16string> a, size_t at = 0) : all(std::move(a)), at(at) {}
    HRESULT Next(ULONG n, mbi::out<WCHAR *, mbi::times(1)> out, ULONG *fetched) override {
        if (!out || (n > 1 && !fetched)) return E_INVALIDARG;
        ULONG i = 0;
        for (; i < n && at < all.size(); i++) out.to[i] = task_text(all[at++]);
        if (fetched) *fetched = i;
        return i == n ? S_OK : S_FALSE;
    }
    HRESULT Skip(ULONG n) override { size_t left = all.size() - at; at += std::min<size_t>(n, left); return n <= left ? S_OK : S_FALSE; }
    HRESULT Reset() override { at = 0; return S_OK; }
    HRESULT Clone(IEnumString **out) override { if (!out) return E_INVALIDARG; *out = new Strings(all, at); return S_OK; }
};

// A reader and a writer are the same but for the writer's own two methods. All of one file's share its tree.
static std::mutex tree;
// By this a reader of Mast's gives its tree. One of the program's own doesn't know it.
static constexpr GUID query_id = { 0x4D415354, 0x5149, 0x4443, { 1 } };
template <class I> class Query : public Object<I> {
protected:
    std::shared_ptr<Metadata> m;
    std::u16string at;
    Values *here() { Value *v = at.empty() ? nullptr : walk(m->values, at); return at.empty() ? &m->values : v ? &v->below : nullptr; }
    void *other(const GUID &iid) override {
        if (iid == query_id) return &m;
        no_interface("IWICMetadataQueryReader", iid);
        return nullptr;
    }
public:
    Query(std::shared_ptr<Metadata> m, std::u16string at) : m(std::move(m)), at(std::move(at)) {}
    HRESULT GetContainerFormat(GUID *f) override { if (!f) return E_INVALIDARG; *f = m->container; return S_OK; }
    HRESULT GetLocation(UINT room, WCHAR *to, UINT *actual) override {
        if (!actual) return E_INVALIDARG;
        return give_text(at.empty() ? u"/" : at, room, to, actual);
    }
    HRESULT GetMetadataByName(const WCHAR *name, mbi::io<PROPVARIANT> value) override {
        if (!name) return E_INVALIDARG;
        std::lock_guard hold(tree);
        std::u16string q = path_of(*m, name);
        if (q.empty()) return name[0] == '/' || !name[0] ? WINCODEC_ERR_INVALIDQUERYREQUEST : WINCODEC_ERR_PROPERTYNOTFOUND;
        const Value *v = walk(m->values, name[0] == '/' ? at + q : q);
        if (!v) return WINCODEC_ERR_PROPERTYNOTFOUND;
        return value ? give(*v, value, m, at + q) : S_OK;
    }
    HRESULT GetEnumerator(IEnumString **out) override {
        if (!out) return E_INVALIDARG;
        std::lock_guard hold(tree);
        std::vector<std::u16string> names;
        if (Values *v = here()) for (size_t i = 0; i < v->size(); i++) {
            size_t before = 0;
            for (size_t k = 0; k < i; k++) if ((*v)[k].first == (*v)[i].first) before++;
            names.push_back(u"/" + (before ? u"[" + widen(std::to_string(before)) + u"]" : u"") + (*v)[i].first);
        }
        *out = new Strings(std::move(names));
        return S_OK;
    }
};
class QueryReader final : public Query<IWICMetadataQueryReader> { using Query::Query; };
class QueryWriter final : public Query<IWICMetadataQueryWriter> {
    using Query::Query;
public:
    HRESULT SetMetadataByName(const WCHAR *name, const PROPVARIANT *value) override {
        if (!name || !value) return E_INVALIDARG;
        Value v;
        if (HRESULT r = take(*value, v); r < 0) return r;
        std::lock_guard hold(tree);
        std::u16string q = path_of(*m, name);
        if (q.empty()) return name[0] == '/' ? WINCODEC_ERR_INVALIDQUERYREQUEST : WINCODEC_ERR_PROPERTYNOTSUPPORTED;
        if (name[0] == '/') q = at + q;
        // The blocks on the way are made as they are needed.
        Values *here = &m->values;
        size_t p = 0, index = 0;
        std::u16string part;
        while (p < q.size()) {
            size_t from = p;
            if (!part_of(q, p, part, index)) return WINCODEC_ERR_INVALIDQUERYREQUEST;
            Value *found = nullptr;
            size_t left = index;
            for (auto &[n, k] : *here) if (low(n) == part && !left--) { found = &k; break; }
            if (!found) {
                std::u16string own = q.substr(from + 1, p - from - 1);
                if (size_t close = own.find(u']'); own[0] == '[' && close != own.npos) own = own.substr(close + 1);
                std::erase(own, u'\\');
                here->emplace_back(own, Value());
                found = &here->back().second;
                found->type = VT_UNKNOWN;
            }
            if (p >= q.size()) *found = std::move(v);
            else if (found->type != VT_UNKNOWN) return WINCODEC_ERR_INVALIDQUERYREQUEST;
            else here = &found->below;
        }
        return S_OK;
    }
    HRESULT RemoveMetadataByName(const WCHAR *name) override {
        if (!name) return E_INVALIDARG;
        std::lock_guard hold(tree);
        std::u16string q = path_of(*m, name);
        if (name[0] == '/') q = at + q;
        Value *v = walk(m->values, q);
        if (!v) return WINCODEC_ERR_PROPERTYNOTFOUND;
        std::function<bool(Values &)> drop = [&](Values &in) {
            for (auto i = in.begin(); i != in.end(); ++i) { if (&i->second == v) { in.erase(i); return true; } if (drop(i->second.below)) return true; }
            return false;
        };
        drop(m->values);
        return S_OK;
    }
};
IWICMetadataQueryReader *new_query_reader(std::shared_ptr<Metadata> m, const std::u16string &at) { return new QueryReader(std::move(m), at); }
IWICMetadataQueryWriter *new_query_writer(std::shared_ptr<Metadata> m) { return new QueryWriter(std::move(m), u""); }
std::shared_ptr<Metadata> metadata_of(IWICMetadataQueryReader *q) {
    void *found = nullptr;
    if (!q || q->QueryInterface(query_id, { &found }) < 0) return nullptr;
    auto m = *static_cast<std::shared_ptr<Metadata> *>(found);
    q->Release();
    std::lock_guard hold(tree);
    // A copy, from where the reader is.
    auto out = std::make_shared<Metadata>(*m);
    UINT n = 0;
    q->GetLocation(0, nullptr, &n);
    std::u16string at(n, 0);
    q->GetLocation(n, at.data(), &n);
    at.resize(n ? n - 1 : 0);
    if (at.size() > 1) { const Value *v = find(m->values, at); out->values = v ? v->below : Values(); }
    return out;
}

// TIFF's directories, which EXIF has too.

uint32_t Tiff::two(size_t i) const { return i + 2 > size ? 0 : little ? at[i] | at[i + 1] << 8 : at[i] << 8 | at[i + 1]; }
uint32_t Tiff::four(size_t i) const { return i + 4 > size ? 0 : little ? two(i) | two(i + 2) << 16 : two(i) << 16 | two(i + 2); }
bool Tiff::open(const uint8_t *data, size_t n) {
    at = data;
    size = n;
    if (n < 8 || !((data[0] == 'I' && data[1] == 'I') || (data[0] == 'M' && data[1] == 'M'))) return false;
    little = data[0] == 'I';
    return two(2) == 42;
}
std::u16string tag_name(uint32_t tag) { return u"{ushort=" + widen(std::to_string(tag)) + u"}"; }
uint32_t Tiff::read(uint32_t where, Values &out, int depth) const {
    static const uint8_t sizes[] = { 0, 1, 1, 2, 4, 8, 1, 1, 2, 4, 8, 4, 8, 4 };
    static const uint16_t types[] = { 0, VT_UI1, VT_LPSTR, VT_UI2, VT_UI4, VT_UI8, VT_I1, VT_BLOB, VT_I2, VT_I4, VT_I8, VT_R4, VT_R8, VT_UI4 };
    if (!where || where + 2 > size || depth > 3) return 0;
    uint32_t count = two(where);
    for (uint32_t i = 0; i < count; i++) {
        size_t e = where + 2 + 12 * static_cast<size_t>(i);
        if (e + 12 > size) return 0;
        uint32_t tag = two(e), type = two(e + 2), n = four(e + 4);
        if (!type || type > 13 || n > size) continue;
        uint64_t all = static_cast<uint64_t>(n) * sizes[type];
        size_t from = all <= 4 ? e + 8 : four(e + 8);
        if (from + all > size) continue;
        if (depth < 3 && (tag == 34665 || tag == 34853 || tag == 40965) && (type == 4 || type == 13)) {
            Value v;
            v.type = VT_UNKNOWN;
            read(four(e + 8), v.below, depth + 1);
            out.emplace_back(tag == 34665 ? u"exif" : tag == 34853 ? u"gps" : u"interop", std::move(v));
            continue;
        }
        Value v;
        v.type = types[type];
        v.bytes.resize(all);
        size_t each = type == 5 || type == 10 ? 4 : sizes[type];        // a fraction is two numbers
        for (size_t k = 0; k < all; k++) v.bytes[k] = at[from + (little || each < 2 ? k : k - k % each + each - 1 - k % each)];
        if (type == 2) while (!v.bytes.empty() && !v.bytes.back()) v.bytes.pop_back();
        else if (type != 7) {
            if (n == 1) { memcpy(&v.number, v.bytes.data(), all); v.bytes.clear(); }
            else v.type |= VT_VECTOR;
        }
        out.emplace_back(tag_name(tag), std::move(v));
    }
    return four(where + 2 + 12 * static_cast<size_t>(count));
}

// A directory at `base` of what is written, little-endian, and after it what didn't fit into its entries.
static void add(Bytes &b, uint64_t v, size_t n) { for (size_t i = 0; i < n; i++) b.push_back(static_cast<uint8_t>(v >> 8 * i)); }
static void write_directory(Bytes &b, size_t base, const Values &values) {
    struct Entry { uint32_t tag, type, count; Bytes data; const Values *below; };
    std::vector<Entry> all;
    for (auto &[name, v] : values) {
        Entry e = { 0, 0, 1, v.bytes, nullptr };
        std::u16string n = low(name);
        if (v.type == VT_UNKNOWN) { e.tag = n == u"exif" ? 34665 : n == u"gps" ? 34853 : n == u"interop" ? 40965 : 0; e.type = 4; e.below = &v.below; }
        else if (n.starts_with(u"{ushort=")) e.tag = static_cast<uint32_t>(atoi(narrow(n.c_str() + 8).c_str()));
        if (!e.tag) continue;
        uint16_t type = v.type & 0xFFF;
        if (type == VT_LPWSTR) { std::string t = narrow(std::u16string(reinterpret_cast<const WCHAR *>(v.bytes.data()), v.bytes.size() / 2).c_str()); e.data.assign(t.begin(), t.end()); type = VT_LPSTR; }
        switch (type) {
        case VT_UI1: e.type = 1; break; case VT_LPSTR: e.type = 2; e.data.push_back(0); break; case VT_UI2: e.type = 3; break; case VT_UI4: e.type = 4; break; case VT_UI8: e.type = 5; break;
        case VT_I1: e.type = 6; break; case VT_BLOB: e.type = 7; break; case VT_I2: e.type = 8; break; case VT_I4: e.type = 9; break; case VT_I8: e.type = 10; break; case VT_R4: e.type = 11; break; case VT_R8: e.type = 12; break;
        case VT_UNKNOWN: break;
        default: continue;
        }
        size_t each = type == VT_LPSTR || type == VT_BLOB ? 1 : type == VT_UNKNOWN ? 4 : size_of(type);
        if (e.data.empty() && !e.below) add(e.data, v.number, each);
        e.count = e.below ? 1 : static_cast<uint32_t>(e.data.size() / each);
        all.push_back(std::move(e));
    }
    std::sort(all.begin(), all.end(), [](auto &x, auto &y) { return x.tag < y.tag; });
    size_t start = b.size();
    b.resize(start + 2 + 12 * all.size() + 4);
    auto set = [&](size_t i, uint64_t v, size_t n) { for (size_t k = 0; k < n; k++) b[i + k] = static_cast<uint8_t>(v >> 8 * k); };
    set(start, all.size(), 2);
    for (size_t i = 0; i < all.size(); i++) {
        size_t e = start + 2 + 12 * i;
        set(e, all[i].tag, 2); set(e + 2, all[i].type, 2); set(e + 4, all[i].count, 4);
        if (b.size() & 1) b.push_back(0);
        if (all[i].below) { set(e + 8, b.size() - base, 4); write_directory(b, base, *all[i].below); }
        else if (all[i].data.size() <= 4) std::copy(all[i].data.begin(), all[i].data.end(), b.begin() + static_cast<long>(e) + 8);
        else { set(e + 8, b.size() - base, 4); b.insert(b.end(), all[i].data.begin(), all[i].data.end()); }
    }
}
Bytes write_tiff_block(const Values &values) {
    Bytes b = { 'I', 'I', 42, 0, 8, 0, 0, 0 };
    write_directory(b, 0, values);
    return b;
}

} // namespace wic
