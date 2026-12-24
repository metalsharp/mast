// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// tests/winrt/foundation.cpp: Windows.Foundation: boxes, addresses, maps, deferrals and memory, and how classes are found.
#include "winrt.h"

#define VALUES(name) P name; OK(factory(L"Windows.Foundation.PropertyValue", I_VALUES, name))
struct Point { float x, y; };
struct Rect { float x, y, w, h; };

static void test_classes() {
    P f, g;
    OK(factory(L"Windows.Foundation.Uri", FACTORY, f)); OBJECT(f, L"Windows.Foundation.Uri");
    OK(factory(L"Windows.Foundation.Uri", I_URIS, g));
    P u, v; OK(u.ask(f, IID_IUnknown)); OK(v.ask(g, IID_IUnknown)); CHECK(u.p == v.p);
    // It isn't made without an argument, and other classes aren't there.
    P o; CHECK(FAILED(make(L"Windows.Foundation.Uri", o))); CHECK(!o.p);
    IS(factory(L"Windows.Foundation.Nothing", FACTORY, f), REGDB_E_CLASSNOTREG); CHECK(!f.p);
    IS(factory(L"Windows.UI.ViewManagement.UIViewSettings", FACTORY, f), REGDB_E_CLASSNOTREG);
    IS(factory(L"Windows.System.DispatcherQueueTimer", FACTORY, f), REGDB_E_CLASSNOTREG);
    IS(factory(L"Windows.Foundation.Uri", I_VALUES, f), E_NOINTERFACE);
    // The DLL's own way.
    HMODULE m = LoadLibraryW(L"wintypes.dll"); CHECK(m);
    auto get_it = (HRESULT (WINAPI *)(Text, void **))(void *)GetProcAddress(m, "DllGetActivationFactory"); CHECK(get_it);
    if (get_it) { OK(get_it(T(L"Windows.Foundation.Collections.PropertySet"), f.to())); OK(call(f, 6, o.to())); OBJECT(o, L"Windows.Foundation.Collections.PropertySet"); CHECK(FAILED(get_it(T(L"No.Class"), f.to()))); }
    FreeLibrary(m);
}
template <class V> static void box(void *f, int slot, int getter, int type, V v, const wchar_t *name, const GUID &iid) {
    P o; OK(call(f, slot, v, o.to())); OBJECT(o, name);
    P p, r; OK(p.ask(o, I_VALUE)); OK(r.ask(o, iid));
    IS(get<int>(p, 6), type); IS(get<bool>(p, 7), type >= 1 && type <= 9);
    V w; memset(&w, 0x55, sizeof w); OK(call(p, getter, &w)); if (memcmp(&v, &w, sizeof v)) fail("the value", type, 0);
    memset(&w, 0x55, sizeof w); OK(call(r, 6, &w)); if (memcmp(&v, &w, sizeof v)) fail("the reference's value", type, 0);
    // No other type: the documentation has no conversions.
    UINT64 other[2]; IS(call(p, getter == 8 ? 9 : 8, other), MISMATCH);
    release(p.p); p.p = NULL; release(r.p); r.p = NULL; LAST(o);
}
static void test_boxes() {
    VALUES(f);
    box<UINT8>(f, 7, 8, 1, 200, L"Windows.Foundation.IReference`1<UInt8>", REF_UINT8);
    box<INT16>(f, 8, 9, 2, -2, L"Windows.Foundation.IReference`1<Int16>", REF_INT16);
    box<UINT16>(f, 9, 10, 3, 60000, L"Windows.Foundation.IReference`1<UInt16>", REF_UINT16);
    box<INT32>(f, 10, 11, 4, -3, L"Windows.Foundation.IReference`1<Int32>", REF_INT32);
    box<UINT32>(f, 11, 12, 5, 4000000000u, L"Windows.Foundation.IReference`1<UInt32>", REF_UINT32);
    box<INT64>(f, 12, 13, 6, -5, L"Windows.Foundation.IReference`1<Int64>", REF_INT64);
    box<UINT64>(f, 13, 14, 7, 1ull << 63, L"Windows.Foundation.IReference`1<UInt64>", REF_UINT64);
    box<float>(f, 14, 15, 8, 1.5f, L"Windows.Foundation.IReference`1<Single>", REF_SINGLE);
    box<double>(f, 15, 16, 9, -2.25, L"Windows.Foundation.IReference`1<Double>", REF_DOUBLE);
    box<wchar_t>(f, 16, 17, 10, L'x', L"Windows.Foundation.IReference`1<Char16>", REF_CHAR16);
    box<bool>(f, 17, 18, 11, true, L"Windows.Foundation.IReference`1<Boolean>", REF_BOOLEAN);
    box<GUID>(f, 20, 20, 16, IID_IDispatch, L"Windows.Foundation.IReference`1<Guid>", REF_GUID);
    box<INT64>(f, 21, 21, 14, 123456789, L"Windows.Foundation.IReference`1<Windows.Foundation.DateTime>", REF_DATETIME);
    box<INT64>(f, 22, 22, 15, -7, L"Windows.Foundation.IReference`1<Windows.Foundation.TimeSpan>", REF_TIMESPAN);
    box<Point>(f, 23, 23, 17, { 1, 2 }, L"Windows.Foundation.IReference`1<Windows.Foundation.Point>", REF_POINT);
    box<Point>(f, 24, 24, 18, { 3, 4 }, L"Windows.Foundation.IReference`1<Windows.Foundation.Size>", REF_SIZE);
    box<Rect>(f, 25, 25, 19, { 1, 2, 3, 4 }, L"Windows.Foundation.IReference`1<Windows.Foundation.Rect>", REF_RECT);
    P s; OK(call(f, 18, (Text)T(L"a text"), s.to())); P p; OK(p.ask(s, I_VALUE)); IS(get<int>(p, 6), 12); WORDS_ARE(words(p, 19), L"a text"); P r; OK(r.ask(s, REF_STRING)); WORDS_ARE(words(r, 6), L"a text");
    // An empty one, and an object, which stays itself.
    P e; OK(call(f, 6, e.to())); OK(p.ask(e, I_VALUE)); IS(get<int>(p, 6), 0);
    Handler h; void *same = NULL; OK(call(f, 19, &h, &same)); CHECK(same == &h); IS(h.count, 2); release(same);
}
static void test_arrays() {
    VALUES(f);
    INT32 in[] = { 5, -6, 7 }; P o, p, r; OK(call(f, 29, 3u, in, o.to())); in[0] = 0;
    OBJECT(o, L"Windows.Foundation.IReferenceArray`1<Int32>");
    OK(p.ask(o, I_VALUE)); IS(get<int>(p, 6), 1028); CHECK(!get<bool>(p, 7));
    UINT32 n = 0; INT32 *v = NULL; OK(call(p, 29, &n, &v)); IS(n, 3); CHECK(v && v[0] == 5 && v[1] == -6 && v[2] == 7); CoTaskMemFree(v);
    OK(r.ask(o, REFS_INT32)); OK(call(r, 6, &n, &v)); IS(n, 3); CoTaskMemFree(v);
    IS(call(p, 30, &n, &v), MISMATCH); INT32 one; IS(call(p, 11, &one), MISMATCH);
    // Texts and objects have references of their own.
    { T a(L"one"), b(L"two"); Text both[] = { a, b }; OK(call(f, 37, 2u, both, o.to())); }
    OK(p.ask(o, I_VALUE)); IS(get<int>(p, 6), 1036); Text *t = NULL; OK(call(p, 37, &n, &t)); IS(n, 2);
    if (n == 2) { WORDS_ARE(taken(t[0]), L"one"); WORDS_ARE(taken(t[1]), L"two"); } CoTaskMemFree(t);
    Handler h; void *hs[] = { &h, NULL, &h }; OK(call(f, 38, 3u, hs, o.to())); IS(h.count, 3); OK(p.ask(o, I_VALUE)); IS(get<int>(p, 6), 1037);
    release(p.p); p.p = NULL; LAST(o); IS(h.count, 1);
    GUID g[] = { IID_IUnknown, IID_IDispatch }, *gs = NULL; OK(call(f, 39, 2u, g, o.to())); OK(p.ask(o, I_VALUE)); IS(get<int>(p, 6), 1040); OK(call(p, 39, &n, &gs)); IS(n, 2); CHECK(gs && gs[1] == IID_IDispatch); CoTaskMemFree(gs);
    OK(call(f, 26, 0u, (UINT8 *)NULL, o.to())); OK(p.ask(o, I_VALUE)); UINT8 *none = (UINT8 *)1; n = 9; OK(call(p, 26, &n, &none)); IS(n, 0); CHECK(!none);
}
static void test_uri() {
    P f; OK(factory(L"Windows.Foundation.Uri", I_URIS, f));
    P u; OK(call(f, 6, (Text)T(L"https://me:secret@www.Example.com:8080/a%20b/some file.tar.gz?x=1&y=two+2&z=%C3%A9#end"), u.to()));
    OBJECT(u, L"Windows.Foundation.Uri");
    WORDS_ARE(words(u, 6), L"https://me:secret@www.example.com:8080/a%20b/some%20file.tar.gz?x=1&y=two+2&z=%C3%A9#end");
    WORDS_ARE(words(u, 8), L"example.com"); WORDS_ARE(words(u, 9), L".gz"); WORDS_ARE(words(u, 10), L"#end"); WORDS_ARE(words(u, 11), L"www.example.com");
    WORDS_ARE(words(u, 12), L"secret"); WORDS_ARE(words(u, 13), L"/a%20b/some%20file.tar.gz"); WORDS_ARE(words(u, 14), L"?x=1&y=two+2&z=%C3%A9");
    WORDS_ARE(words(u, 17), L"https"); WORDS_ARE(words(u, 18), L"me"); IS(get<int>(u, 19), 8080); CHECK(!get<bool>(u, 20));
    CHECK(words(u, 16).find(L"some file") != std::wstring::npos);
    P s; OK(s.ask(u, I_STRINGABLE)); WORDS_ARE(words(s, 6), words(u, 6).c_str());
    P q; OK(call(u, 15, q.to())); OBJECT(q, L"Windows.Foundation.WwwFormUrlDecoder");
    WORDS_ARE(words(q, 6, (Text)T(L"y")), L"two 2"); WORDS_ARE(words(q, 6, (Text)T(L"z")), L"\u00e9");
    Text none = NULL; IS(call(q, 6, (Text)T(L"none"), &none), E_INVALIDARG);
    P l, e; OK(l.ask(q, VIEW_ENTRY)); IS(get<UINT32>(l, 7), 3); OK(call(l, 6, 1u, e.to())); WORDS_ARE(words(e, 6), L"y"); WORDS_ARE(words(e, 7), L"two 2");
    // What isn't there is empty, and a port that isn't named is the scheme's.
    P w; OK(call(f, 6, (Text)T(L"http://example.co.uk"), w.to()));
    WORDS_ARE(words(w, 6), L"http://example.co.uk/"); WORDS_ARE(words(w, 8), L"example.co.uk"); WORDS_ARE(words(w, 9), L""); WORDS_ARE(words(w, 10), L""); WORDS_ARE(words(w, 14), L""); IS(get<int>(w, 19), 80);
    OK(call(f, 6, (Text)T(L"http://127.0.0.1/x"), w.to())); WORDS_ARE(words(w, 8), L"");
    // Relative ones.
    IS(call(f, 6, (Text)T(L"/a/b"), w.to()), E_INVALIDARG); IS(call(f, 6, (Text)T(L"http://a:b/"), w.to()), E_INVALIDARG); CHECK(!w.p);
    OK(call(f, 7, (Text)T(L"http://a.com/b/c"), (Text)T(L"../d?e"), w.to())); WORDS_ARE(words(w, 6), L"http://a.com/d?e");
    P x; OK(call(w, 22, (Text)T(L"f"), x.to())); WORDS_ARE(words(x, 6), L"http://a.com/f");
    P y; OK(call(f, 6, (Text)T(L"HTTP://A.com/f"), y.to())); bool same = false; OK(call(x, 21, y.p, &same)); CHECK(same); OK(call(x, 21, w.p, &same)); CHECK(!same);
    OK(call(f, 6, (Text)T(L"http://b\u00fccher.de/\u00fc"), w.to())); P c; OK(c.ask(w, I_URI_CANONICAL)); WORDS_ARE(words(c, 6), L"http://xn--bcher-kva.de/%C3%BC"); WORDS_ARE(words(c, 7), L"http://b\u00fccher.de/\u00fc");
    P h; OK(factory(L"Windows.Foundation.Uri", I_URI_ESCAPES, h)); WORDS_ARE(words(h, 7, (Text)T(L"a b&c/\u00e9~")), L"a%20b%26c%2F%C3%A9~"); WORDS_ARE(words(h, 6, (Text)T(L"a%20b%26c%2F%C3%A9~")), L"a b&c/\u00e9~");
}
// The change and the key of each event of a map.
struct Changes : Handler { std::wstring all; Changes() { run = [this](void *, void *e) { all += std::to_wstring(get<int>(e, 6)) + words(e, 7) + L" "; }; } };
static void test_maps() {
    VALUES(f);
    P set, map, many, seen; OK(make(L"Windows.Foundation.Collections.PropertySet", set)); OBJECT(set, L"Windows.Foundation.Collections.PropertySet");
    OK(map.ask(set, MAP_OBJECT)); OK(many.ask(set, ITERABLE_PAIR)); OK(seen.ask(set, OBSERVABLE_OBJECT));
    IS(set.ask(set, MAP_STRING), E_NOINTERFACE);
    Changes h; INT64 token = 0; OK(call(seen, 6, &h, &token)); CHECK(token);
    Handler a, b; bool there = true;
    OK(call(map, 10, (Text)T(L"a"), &a, &there)); CHECK(!there); OK(call(map, 10, (Text)T(L"b"), &a, &there)); CHECK(!there); IS(a.count, 3);
    OK(call(map, 10, (Text)T(L"b"), &b, &there)); CHECK(there); IS(a.count, 2); IS(b.count, 2);
    IS(get<UINT32>(map, 7), 2); OK(call(map, 8, (Text)T(L"b"), &there)); CHECK(there); OK(call(map, 8, (Text)T(L"B"), &there)); CHECK(!there);
    void *v = NULL; OK(call(map, 6, (Text)T(L"b"), &v)); CHECK(v == &b); release(v); IS(call(map, 6, (Text)T(L"c"), &v), BOUNDS); CHECK(!v);
    P view; OK(call(map, 9, view.to())); OBJECT(view, L"Windows.Foundation.Collections.IMapView`2<String, Object>");
    P it, pair; OK(call(many, 6, it.to())); OBJECT(it, L"Windows.Foundation.Collections.IIterator`1<Windows.Foundation.Collections.IKeyValuePair`2<String, Object>>");
    OK(call(it, 6, pair.to())); WORDS_ARE(words(pair, 6), L"a"); OK(call(pair, 7, &v)); CHECK(v == &a); release(v);
    OK(call(map, 11, (Text)T(L"a"))); IS(call(map, 11, (Text)T(L"a")), BOUNDS); OK(call(map, 12)); IS(get<UINT32>(map, 7), 0);
    WORDS_ARE(h.all, L"1a 1b 3b 2a 0 ");
    // The view and the iterator have what was there then.
    IS(get<UINT32>(view, 7), 2); bool more = false; OK(call(it, 8, &more)); CHECK(more);
    OK(call(seen, 7, token)); IS(h.count, 1);
    for (P *p : { &view, &pair, &it }) { release(p->p); p->p = NULL; }
    IS(a.count, 1); IS(b.count, 1);

    P strings, texts; OK(make(L"Windows.Foundation.Collections.StringMap", strings)); OBJECT(strings, L"Windows.Foundation.Collections.StringMap"); OK(texts.ask(strings, MAP_STRING));
    OK(call(texts, 10, (Text)T(L"k"), (Text)T(L"v"), &there)); WORDS_ARE(words(texts, 6, (Text)T(L"k")), L"v");
    OK(many.ask(strings, ITERABLE_TEXT_PAIR)); OK(call(many, 6, it.to())); OK(call(it, 6, pair.to())); WORDS_ARE(words(pair, 7), L"v");

    P values; OK(make(L"Windows.Foundation.Collections.ValueSet", values)); OBJECT(values, L"Windows.Foundation.Collections.ValueSet"); OK(map.ask(values, MAP_OBJECT));
    P n; OK(call(f, 10, 5, n.to())); OK(call(map, 10, (Text)T(L"n"), n.p, &there)); OK(call(map, 10, (Text)T(L"set"), values.p, &there)); OK(call(map, 10, (Text)T(L"nothing"), (void *)NULL, &there));
    IS(call(map, 10, (Text)T(L"h"), strings.p, &there), E_INVALIDARG); IS(get<UINT32>(map, 7), 3);
    OK(call(map, 12));
}
static void test_deferral() {
    P f, d; OK(factory(L"Windows.Foundation.Deferral", I_DEFERRALS, f)); Handler h; OK(call(f, 6, &h, d.to())); OBJECT(d, L"Windows.Foundation.Deferral");
    IS(h.calls, 0); OK(call(d, 6)); IS(h.calls, 1); OK(call(d, 6)); IS(h.calls, 1); P c; OK(c.ask(d, I_CLOSABLE)); OK(call(c, 6)); IS(h.calls, 1); IS(h.count, 1);
}
static void test_memory() {
    P f, m, r, b; OK(factory(L"Windows.Foundation.MemoryBuffer", I_MEMORIES, f)); OK(call(f, 6, 100u, m.to())); OBJECT(m, L"Windows.Foundation.MemoryBuffer");
    OK(call(m, 6, r.to())); IS(get<UINT32>(r, 6), 100); OK(b.ask(r, I_MEMORY_BYTES)); UINT8 *at = NULL; UINT32 n = 0; OK(call(b, 3, &at, &n)); IS(n, 100); CHECK(at && !at[99]); if (!at) return; at[99] = 7;
    P r2; OK(call(m, 6, r2.to())); P b2; OK(b2.ask(r2, I_MEMORY_BYTES)); UINT8 *same = NULL; OK(call(b2, 3, &same, &n)); CHECK(same == at);
    Handler h; INT64 token; OK(call(r, 7, &h, &token)); P c; OK(c.ask(r, I_CLOSABLE)); OK(call(c, 6)); IS(h.calls, 1); OK(call(c, 6)); IS(h.calls, 1); CHECK(FAILED(call(b, 3, &at, &n)));
    OK(c.ask(m, I_CLOSABLE)); OK(call(c, 6)); IS(call(m, 6, r.to()), CLOSED);
    CHECK(same[99] == 7);
}

static const Test tests[] = { { "classes", test_classes }, { "boxes", test_boxes }, { "arrays", test_arrays }, { "uri", test_uri }, { "maps", test_maps }, { "deferral", test_deferral }, { "memory", test_memory } };
MAIN_RT(tests)
