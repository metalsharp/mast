// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// tests/winrt/streams.cpp: Windows.Storage.Streams in memory.
#include "winrt.h"

static UINT8 *bytes(void *buffer) { P b; OK(b.ask(buffer, I_BUFFER_BYTES)); UINT8 *at = NULL; OK(call(b, 3, &at)); return at; }
static int state(void *o) { P i; OK(i.ask(o, I_ASYNC_INFO)); return get<int>(i, 7); }
static HRESULT error(void *o) { P i; OK(i.ask(o, I_ASYNC_INFO)); return get<HRESULT>(i, 8); }

// A buffer of the program's own, as other runtimes make them.
struct Own : IUnknown {
    LONG count = 1; UINT32 length = 0; UINT8 b[16] = {};
    struct Bytes { virtual HRESULT STDMETHODCALLTYPE QueryInterface(REFIID i, void **to) { return o->QueryInterface(i, to); } virtual ULONG STDMETHODCALLTYPE AddRef() { return o->AddRef(); } virtual ULONG STDMETHODCALLTYPE Release() { return o->Release(); }
        virtual HRESULT STDMETHODCALLTYPE Buffer(UINT8 **to) { *to = o->b; return S_OK; } Own *o; } part;
    Own() { part.o = this; }
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID i, void **to) override { *to = i == I_BUFFER_BYTES ? (void *)&part : i == I_BUFFER || i == IID_IUnknown ? (void *)this : NULL; if (*to) { AddRef(); return S_OK; } return E_NOINTERFACE; }
    ULONG STDMETHODCALLTYPE AddRef() override { return InterlockedIncrement(&count); }
    ULONG STDMETHODCALLTYPE Release() override { return InterlockedDecrement(&count); }
    virtual HRESULT STDMETHODCALLTYPE GetIids(UINT32 *, GUID **) { return E_NOTIMPL; }
    virtual HRESULT STDMETHODCALLTYPE GetName(Text *) { return E_NOTIMPL; }
    virtual HRESULT STDMETHODCALLTYPE GetTrust(int *) { return E_NOTIMPL; }
    virtual HRESULT STDMETHODCALLTYPE Capacity(UINT32 *n) { *n = 16; return S_OK; }
    virtual HRESULT STDMETHODCALLTYPE Length(UINT32 *n) { *n = length; return S_OK; }
    virtual HRESULT STDMETHODCALLTYPE SetLength(UINT32 n) { length = n; return S_OK; }
    virtual ~Own() {}
};

static void test_buffer() {
    P f, b; OK(factory(L"Windows.Storage.Streams.Buffer", I_BUFFER_NEW, f)); OK(call(f, 6, 10u, b.to())); OBJECT(b, L"Windows.Storage.Streams.Buffer");
    IS(get<UINT32>(b, 6), 10); IS(get<UINT32>(b, 7), 0); OK(call(b, 8, 10u)); IS(get<UINT32>(b, 7), 10); IS(call(b, 8, 11u), E_INVALIDARG); IS(get<UINT32>(b, 7), 10);
    CHECK(bytes(b) && bytes(b) == bytes(b)); LAST(b);
    OK(call(f, 6, 0u, b.to())); IS(get<UINT32>(b, 6), 0);
    P s, ms, m, r, y; OK(factory(L"Windows.Foundation.MemoryBuffer", I_MEMORIES, ms)); OK(call(ms, 6, 8u, m.to())); OK(call(m, 6, r.to())); OK(y.ask(r, I_MEMORY_BYTES)); UINT8 *at; UINT32 n; OK(call(y, 3, &at, &n)); memcpy(at, "copy me!", 8);
    OK(factory(L"Windows.Storage.Streams.Buffer", I_BUFFERS, s)); OK(call(s, 6, m.p, b.to())); IS(get<UINT32>(b, 7), 8); CHECK(!memcmp(bytes(b), "copy me!", 8)); CHECK(bytes(b) != at);
}
static void test_writer() {
    P o, w, b; OK(make(L"Windows.Storage.Streams.DataWriter", o)); OBJECT(o, L"Windows.Storage.Streams.DataWriter"); OK(w.ask(o, I_WRITER));
    IS(get<int>(w, 7), 0);
    OK(call(w, 10, 1)); IS(get<int>(w, 9), 1);
    OK(call(w, 11, (UINT8)1)); OK(call(w, 21, 0x01020304u)); OK(call(w, 10, 0)); OK(call(w, 21, 0x01020304u)); OK(call(w, 15, true)); OK(call(w, 17, (INT16)-2));
    OK(call(w, 23, 1.0f)); OK(call(w, 24, 1.0)); OK(call(w, 12, 3u, (const UINT8 *)"abc")); OK(call(w, 16, IID_IUnknown));
    UINT32 n = 0; OK(call(w, 28, (Text)T(L"h\u00e9"), &n)); IS(n, 3); OK(call(w, 27, (Text)T(L"h\u00e9"), &n)); IS(n, 3); OK(call(w, 8, 1)); OK(call(w, 27, (Text)T(L"h\u00e9"), &n)); IS(n, 4);
    static const UINT8 want[] = { 1, 1, 2, 3, 4, 4, 3, 2, 1, 1, 0xFE, 0xFF, 0, 0, 0x80, 0x3F, 0, 0, 0, 0, 0, 0, 0xF0, 0x3F, 'a', 'b', 'c', 0, 0, 0, 0, 0, 0, 0, 0, 0xC0, 0, 0, 0, 0, 0, 0, 0x46, 'h', 0xC3, 0xA9, 'h', 0, 0xE9, 0 };
    IS(get<UINT32>(w, 6), sizeof want); OK(call(w, 31, b.to())); IS(get<UINT32>(b, 7), sizeof want); UINT8 *at = bytes(b);
    for (UINT32 i = 0; i < sizeof want; i++) if (at[i] != want[i]) { printf("  byte %u is %x, not %x\n", i, at[i], want[i]); failures++; }
    IS(get<UINT32>(w, 6), 0);
    // Parts of buffers, the program's own among them.
    Own own; memcpy(own.b, "0123456789", 10); own.length = 10; OK(call(w, 13, &own)); OK(call(w, 14, &own, 3u, 2u)); IS(call(w, 14, &own, 9u, 2u), BOUNDS); IS(own.count, 1);
    OK(call(w, 31, b.to())); IS(get<UINT32>(b, 7), 12); CHECK(!memcmp(bytes(b), "012345678934", 12));
    // Without a stream there is nowhere to store to.
    P a; CHECK(FAILED(call(w, 29, a.to())));
    P c; OK(c.ask(w, I_CLOSABLE)); OK(call(c, 6)); IS(call(w, 11, (UINT8)1), CLOSED);
}
static void test_reader() {
    P f, r, b, fb; OK(factory(L"Windows.Storage.Streams.DataReader", I_READERS, f)); OK(factory(L"Windows.Storage.Streams.Buffer", I_BUFFER_NEW, fb)); OK(call(fb, 6, 64u, b.to()));
    static const UINT8 in[] = { 1, 2, 3, 4, 1, 2, 3, 4, 7, 0, 0x3F, 0x80, 0, 0, 'h', 0xC3, 0xA9, 0xFF, 'x', 'h', 0, 0xE9, 0, 9, 9 }; memcpy(bytes(b), in, sizeof in); OK(call(b, 8, (UINT32)sizeof in));
    OK(call(f, 6, b.p, r.to())); OBJECT(r, L"Windows.Storage.Streams.DataReader"); IS(get<UINT32>(r, 6), sizeof in);
    OK(call(r, 10, 1)); IS(get<UINT32>(r, 22), 0x01020304); OK(call(r, 10, 0)); IS(get<UINT32>(r, 22), 0x04030201); CHECK(get<bool>(r, 16)); IS(get<UINT8>(r, 13), 0);
    OK(call(r, 10, 1)); CHECK(get<float>(r, 24) == 1.0f); OK(call(r, 10, 0));
    WORDS_ARE(words(r, 26, 3u), L"h\u00e9"); Text t = NULL; IS(call(r, 26, 2u, &t), 0x80070459); CHECK(!t);
    OK(call(r, 8, 1)); WORDS_ARE(words(r, 26, 2u), L"h\u00e9"); IS(get<UINT32>(r, 6), 2);
    // More than there is: nothing is taken.
    UINT32 v; IS(call(r, 22, &v), BOUNDS); IS(get<UINT32>(r, 6), 2); UINT8 two[2]; OK(call(r, 14, 2u, two)); IS(two[1], 9); IS(call(r, 13, two), BOUNDS);
    OK(call(f, 6, b.p, r.to())); P some; OK(call(r, 15, 4u, some.to())); IS(get<UINT32>(some, 7), 4); CHECK(!memcmp(bytes(some), in, 4)); OK(call(r, 30, some.to())); IS(get<UINT32>(some, 7), sizeof in - 4);
}
static void test_stream() {
    P o, s, in, out, w, a, b, wf, rf, r; OK(make(L"Windows.Storage.Streams.InMemoryRandomAccessStream", o)); OBJECT(o, L"Windows.Storage.Streams.InMemoryRandomAccessStream"); OK(s.ask(o, I_RANDOM));
    CHECK(get<bool>(s, 13) && get<bool>(s, 14)); IS(get<UINT64>(s, 6), 0);
    OK(call(s, 9, (UINT64)0, out.to())); OBJECT(out, L"Windows.Storage.Streams.IOutputStream"); OK(factory(L"Windows.Storage.Streams.DataWriter", I_WRITER_NEW, wf)); OK(call(wf, 6, out.p, w.to()));
    UINT32 n = 0; OK(call(w, 27, (Text)T(L"some text"), &n)); OK(call(w, 29, a.to())); OBJECT(a, L"Windows.Foundation.IAsyncOperation`1<UInt32>"); IS(state(a), 1); IS(get<UINT32>(a, 8), 9); IS(get<UINT64>(s, 6), 9); IS(get<UINT64>(s, 10), 0);
    OK(call(w, 30, a.to())); CHECK(get<bool>(a, 8)); P back; OK(call(w, 32, back.to())); CHECK(back.p == out.p);
    OK(call(s, 8, (UINT64)5, in.to())); OBJECT(in, L"Windows.Storage.Streams.IInputStream"); OK(factory(L"Windows.Storage.Streams.DataReader", I_READER_NEW, rf)); OK(call(rf, 6, in.p, r.to()));
    OK(call(r, 29, 100u, a.to())); IS(get<UINT32>(a, 8), 4); WORDS_ARE(words(r, 26, 4u), L"text"); OK(call(r, 29, 100u, a.to())); IS(get<UINT32>(a, 8), 0);
    // Straight, into a buffer of the program's.
    Own own; P i; OK(i.ask(s, I_INPUT)); OK(call(i, 6, &own, 4u, 0, a.to())); OBJECT(a, L"Windows.Foundation.IAsyncOperationWithProgress`2<Windows.Storage.Streams.IBuffer, UInt32>"); IS(own.length, 4); CHECK(!memcmp(own.b, "some", 4));
    void *same = NULL; OK(call(a, 10, &same)); CHECK(same == &own); release(same); IS(get<UINT64>(s, 10), 4); IS(call(i, 6, &own, 17u, 0, a.to()), E_INVALIDARG);
    P x; OK(x.ask(s, I_OUTPUT)); OK(call(x, 6, &own, a.to())); IS(get<UINT32>(a, 10), 4); IS(get<UINT64>(s, 10), 8); release(a.p); a.p = NULL; IS(own.count, 1);
    // Another over the same bytes, and sizes.
    P c; OK(call(s, 12, c.to())); IS(get<UINT64>(c, 10), 0); IS(get<UINT64>(c, 6), 9); OK(call(c, 7, (UINT64)20)); IS(get<UINT64>(s, 6), 20);
    OK(call(s, 11, (UINT64)21)); OK(call(i, 6, &own, 4u, 0, a.to())); IS(state(a), 3); CHECK(FAILED(error(a))); P none; CHECK(FAILED(call(a, 10, none.to())));
    P z; OK(z.ask(s, I_CLOSABLE)); OK(call(z, 6)); IS(call(s, 6, (UINT64 *)&n), CLOSED); CHECK(!get<bool>(s, 13)); IS(get<UINT64>(c, 6), 20);
    IS(call(wf, 6, &own, w.to()), E_NOTIMPL);
}

static const Test tests[] = { { "buffer", test_buffer }, { "writer", test_writer }, { "reader", test_reader }, { "stream", test_stream } };
MAIN_RT(tests)
