// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// The media session: into a window with sound, to a sample grabber, and to a sink of the program's own.
#include "program.hpp"
#include <evr.h>
#include <string>

LRESULT CALLBACK plain(HWND w, UINT m, WPARAM a, LPARAM b) { return DefWindowProcW(w, m, a, b); }
HWND a_window(int width, int height) {
    static bool once; WNDCLASSW c = {}; c.lpfnWndProc = plain; c.lpszClassName = L"media"; c.hInstance = GetModuleHandleW(NULL); c.hbrBackground = (HBRUSH)GetStockObject(GRAY_BRUSH); if (!once) RegisterClassW(&c); once = true;
    HWND w = CreateWindowW(L"media", L"media", WS_POPUP | WS_VISIBLE, 40, 60, width, height, NULL, NULL, c.hInstance, NULL); pump(50); return w;
}
void pump(DWORD ms) { DWORD end = GetTickCount() + ms; MSG m; do { while (PeekMessageW(&m, NULL, 0, 0, PM_REMOVE)) { TranslateMessage(&m); DispatchMessageW(&m); } Sleep(2); } while ((int)(end - GetTickCount()) > 0); }
Color pixel(HWND w, int x, int y) { HDC dc = GetDC(w); COLORREF c = GetPixel(dc, x, y); ReleaseDC(w, dc); return { GetRValue(c), GetGValue(c), GetBValue(c) }; }

static bool wait_for(IMFMediaSession *s, MediaEventType type, HRESULT *status = NULL, DWORD ms = 8000) {
    for (DWORD from = GetTickCount(); GetTickCount() - from < ms;) {
        IMFMediaEvent *e = NULL; if (FAILED(s->GetEvent(MF_EVENT_FLAG_NO_WAIT, &e))) { pump(5); continue; }
        MediaEventType t = MEUnknown; HRESULT r = S_OK; e->GetType(&t); e->GetStatus(&r); UINT32 topo = 0; e->GetUINT32(MF_EVENT_TOPOLOGY_STATUS, &topo); e->Release();
        if (getenv("EVENTS")) printf("  event %d 0x%lx %u\n", (int)t, r, topo);
        if (t == MEError) fail("MEError", __LINE__, r);
        if (t == type) { if (status) *status = r; else if (FAILED(r)) fail("the event's status", __LINE__, r); return true; }
    }
    printf("  no event %d\n", (int)type); failures++; return false;
}
// A topology of a file with an object for each kind of track; NULL leaves it out.
static IMFTopology *topology(const wchar_t *file, IUnknown *video, IUnknown *sound, IMFMediaSource **out) {
    IMFSourceResolver *x; MFCreateSourceResolver(&x); MF_OBJECT_TYPE k; IUnknown *u = NULL; TRY(x->CreateObjectFromURL(file, MF_RESOLUTION_MEDIASOURCE, NULL, &k, &u)); x->Release(); IMFMediaSource *m; TRY(u->QueryInterface(IID_PPV_ARGS(&m))); u->Release();
    IMFTopology *t; TRY(MFCreateTopology(&t)); IMFPresentationDescriptor *p; TRY(m->CreatePresentationDescriptor(&p)); DWORD n; p->GetStreamDescriptorCount(&n);
    for (DWORD i = 0; i < n; i++) {
        BOOL on; IMFStreamDescriptor *s; IMFMediaTypeHandler *h; GUID g; p->GetStreamDescriptorByIndex(i, &on, &s); s->GetMediaTypeHandler(&h); h->GetMajorType(&g); h->Release(); IUnknown *to = g == MFMediaType_Video ? video : sound;
        if (to) { IMFTopologyNode *a, *b; TRY(MFCreateTopologyNode(MF_TOPOLOGY_SOURCESTREAM_NODE, &a)); TRY(a->SetUnknown(MF_TOPONODE_SOURCE, m)); TRY(a->SetUnknown(MF_TOPONODE_PRESENTATION_DESCRIPTOR, p)); TRY(a->SetUnknown(MF_TOPONODE_STREAM_DESCRIPTOR, s)); TRY(t->AddNode(a));
            TRY(MFCreateTopologyNode(MF_TOPOLOGY_OUTPUT_NODE, &b)); TRY(b->SetObject(to)); TRY(t->AddNode(b)); TRY(a->ConnectOutput(0, b, 0)); a->Release(); b->Release(); }
        s->Release();
    }
    p->Release(); *out = m; return t;
}
static bool shows_second(HWND w, int second) { Color c = pixel(w, 80, 60); return is_color(c, second == 0 ? 255 : 0, second == 1 ? 255 : 0, second == 2 ? 255 : 0, 20); }
static LONGLONG now_of(IMFPresentationClock *c) { MFTIME t = -1; TRY(c->GetTime(&t)); return t; }

void session_part() {
    HWND w = a_window(320, 300); IMFActivate *video, *sound; OK(MFCreateVideoRendererActivate(w, &video)); OK(MFCreateAudioRendererActivate(&sound)); IMFMediaSource *m; IMFTopology *t = topology(L"clip.mp4", video, sound, &m);
    WORD count = 0; OK(t->GetNodeCount(&count)); IS(count, 4); IMFTopoLoader *l; OK(MFCreateTopoLoader(&l)); IMFTopology *full = NULL; OK(l->Load(t, &full, NULL)); OK(full->GetNodeCount(&count)); IS(count, 6); l->Release(); full->Release();
    IMFMediaSession *s; OK(MFCreateMediaSession(NULL, &s)); OK(s->SetTopology(0, t)); wait_for(s, MESessionTopologySet); wait_for(s, MESessionTopologyStatus);
    IMFVideoDisplayControl *d = NULL; OK(MFGetService(s, MR_VIDEO_RENDER_SERVICE, IID_PPV_ARGS(&d))); IMFSimpleAudioVolume *v = NULL; OK(MFGetService(s, MR_POLICY_VOLUME_SERVICE, IID_PPV_ARGS(&v))); float level = 0; OK(v->GetMasterVolume(&level)); NEAR(level, 1, 0);
    IMFClock *c; IMFPresentationClock *k; OK(s->GetClock(&c)); OK(c->QueryInterface(IID_PPV_ARGS(&k))); c->Release(); PROPVARIANT from; PropVariantInit(&from); OK(s->Start(&GUID_NULL, &from)); if (!wait_for(s, MESessionStarted)) return;
    DWORD begun = GetTickCount(); LONGLONG a = now_of(k); pump(500); LONGLONG b = now_of(k); NEAR((double)(b - a) / SECOND, 0.5, 0.06); SIZE size; OK(d->GetNativeVideoSize(&size, NULL)); CHECK(size.cx == 320 && size.cy == 240);
    // 320 x 240 in the middle of 320 x 300, with black above and below.
    CHECK(is_color(pixel(w, 160, 10), 0, 0, 0)); Color p = pixel(w, 80, 90); CHECK(is_color(p, 255, 0, 0, 20)); p = pixel(w, 240, 90); CHECK(is_color(p, 255, 255, 255)); int gray = pixel(w, 80, 210).r; double shown = gray / 8.0 / 30; NEAR(shown, (double)now_of(k) / SECOND, 0.1);
    RECT where = { 0, 0, 160, 120 }; OK(d->SetVideoPosition(NULL, &where)); pump(100); p = pixel(w, 40, 30); CHECK(is_color(p, 255, 0, 0, 20)); where = { 0, 0, 320, 240 }; OK(d->SetVideoPosition(NULL, &where));
    OK(s->Pause()); wait_for(s, MESessionPaused); a = now_of(k); pump(200); CHECK(now_of(k) == a); BITMAPINFOHEADER h = { sizeof h }; BYTE *dib = NULL; DWORD bytes = 0; LONGLONG at = 0; OK(d->GetCurrentImage(&h, &dib, &bytes, &at)); CHECK(h.biWidth == 320 && h.biHeight == 240 && bytes == 320 * 240 * 4); if (dib) CHECK(clip_picture((int)lrint(at * 30.0 / SECOND), [&](int x, int y) { return rgb_at(dib, 1280, x, 239 - y); })); CoTaskMemFree(dib);
    from.vt = VT_I8; from.hVal.QuadPart = SECOND * 3 / 2; OK(s->Start(&GUID_NULL, &from)); wait_for(s, MESessionStarted); NEAR((double)now_of(k) / SECOND, 1.5, 0.05); pump(150); CHECK(shows_second(w, 1)); DWORD seeked = GetTickCount(); wait_for(s, MESessionEnded); NEAR((GetTickCount() - seeked) / 1000.0, 1.35, 0.15); CHECK(shows_second(w, 2)); (void)begun;
    OK(s->Close()); wait_for(s, MESessionClosed); d->Release(); v->Release(); k->Release(); t->Release(); OK(m->Shutdown()); OK(s->Shutdown()); IS(s->Start(&GUID_NULL, &from), MF_E_SHUTDOWN); pump(100); IS(s->Release(), 0); m->Release(); video->Release(); sound->Release(); DestroyWindow(w);
    OK(MFCreateMediaSession(NULL, &s)); OK(MFCreatePresentationClock(&k)); IS(k->Start(0), MF_E_CLOCK_NO_TIME_SOURCE); IMFPresentationTimeSource *y; OK(MFCreateSystemTimeSource(&y)); OK(k->SetTimeSource(y)); OK(k->Start(SECOND)); Sleep(100); NEAR((double)now_of(k) / SECOND, 1.1, 0.03); OK(k->Pause()); a = now_of(k); Sleep(50); CHECK(now_of(k) == a); OK(k->Start(0x7fffffffffffffffLL)); Sleep(50); NEAR((double)(now_of(k) - a) / SECOND, 0.05, 0.03); OK(k->Stop()); IS(k->Stop(), MF_E_CLOCK_STATE_ALREADY_SET); y->Release(); k->Release(); s->Shutdown(); s->Release();
}

struct Grabber : Own<IMFSampleGrabberSinkCallback, &IID_IMFSampleGrabberSinkCallback> {
    std::vector<float> sound; std::vector<LONGLONG> times; int pictures = 0, starts = 0, clocks = 0; bool video = false; DWORD begun = 0; double late = 0;
    STDMETHODIMP OnClockStart(MFTIME, LONGLONG) override { starts++; begun = GetTickCount(); return S_OK; } STDMETHODIMP OnClockStop(MFTIME) override { return S_OK; } STDMETHODIMP OnClockPause(MFTIME) override { return S_OK; } STDMETHODIMP OnClockRestart(MFTIME) override { return S_OK; } STDMETHODIMP OnClockSetRate(MFTIME, float) override { return S_OK; }
    STDMETHODIMP OnSetPresentationClock(IMFPresentationClock *) override { clocks++; return S_OK; } STDMETHODIMP OnShutdown() override { return S_OK; }
    STDMETHODIMP OnProcessSample(REFGUID major, DWORD, LONGLONG at, LONGLONG, const BYTE *p, DWORD n) override {
        if (major == MFMediaType_Video) { if (n != 320 * 240 * 4 || !clip_picture((int)lrint(at * 30.0 / SECOND), [&](int x, int y) { return rgb_at(p, 1280, x, y); })) fail("the grabbed picture", __LINE__, (long)n); times.push_back(at); if (starts) late = std::max(late, (GetTickCount() - begun) / 1000.0 - (double)at / SECOND); }
        else sound.insert(sound.end(), (const float *)p, (const float *)(p + n));
        return S_OK;
    }
};
void grab_part() {
    Grabber pictures, sound; IMFMediaType *t = type_of(MFMediaType_Video, MFVideoFormat_RGB32), *f = type_of(MFMediaType_Audio, MFAudioFormat_Float); t->SetUINT32(MF_MT_DEFAULT_STRIDE, 1280); f->SetUINT32(MF_MT_AUDIO_SAMPLES_PER_SECOND, 48000); f->SetUINT32(MF_MT_AUDIO_NUM_CHANNELS, 2); f->SetUINT32(MF_MT_AUDIO_BITS_PER_SAMPLE, 32);
    IMFActivate *a, *b; OK(MFCreateSampleGrabberSinkActivate(t, &pictures, &a)); OK(MFCreateSampleGrabberSinkActivate(f, &sound, &b)); OK(b->SetUINT32(MF_SAMPLEGRABBERSINK_IGNORE_CLOCK, TRUE)); IMFMediaSource *m; IMFTopology *y = topology(L"clip.mp4", a, b, &m);
    IMFMediaSession *s; OK(MFCreateMediaSession(NULL, &s)); OK(s->SetTopology(0, y)); PROPVARIANT v; PropVariantInit(&v); OK(s->Start(&GUID_NULL, &v)); wait_for(s, MESessionEnded); IS(pictures.times.size(), 90); for (size_t i = 0; i < pictures.times.size(); i++) NEAR((double)pictures.times[i], i * SECOND / 30.0, 200); CHECK(pictures.starts == 1 && pictures.clocks == 1); NEAR(pictures.late, 0, 0.1);
    NEAR(sound.sound.size() / 96000.0, 3, 0.05); if (sound.sound.size() > 200000) { NEAR(strength(&sound.sound[96000], 24000, 2, 0, 48000, 440), 0.25, 0.01); NEAR(strength(&sound.sound[96000], 24000, 2, 1, 48000, 1000), 0.25, 0.01); }
    s->Close(); wait_for(s, MESessionClosed); m->Shutdown(); s->Shutdown(); pump(50); s->Release(); y->Release(); a->Release(); b->Release(); m->Release(); t->Release(); f->Release(); IS(pictures.count, 1);
}

// A sink of the program's own with one stream, that asks for three pictures at a time.
struct Sink; struct Stream;
struct Types : Own<IMFMediaTypeHandler, &IID_IMFMediaTypeHandler> {
    IMFMediaType *now = NULL;
    STDMETHODIMP IsMediaTypeSupported(IMFMediaType *t, IMFMediaType **c) override { GUID g = GUID_NULL; if (c) *c = NULL; t->GetGUID(MF_MT_SUBTYPE, &g); return g == MFVideoFormat_YUY2 ? S_OK : MF_E_INVALIDMEDIATYPE; }
    STDMETHODIMP GetMediaTypeCount(DWORD *n) override { *n = 1; return S_OK; } STDMETHODIMP GetMediaTypeByIndex(DWORD i, IMFMediaType **t) override { if (i) return MF_E_NO_MORE_TYPES; *t = type_of(MFMediaType_Video, MFVideoFormat_YUY2); return S_OK; }
    STDMETHODIMP SetCurrentMediaType(IMFMediaType *t) override { now = t; t->AddRef(); return S_OK; } STDMETHODIMP GetCurrentMediaType(IMFMediaType **t) override { *t = now; if (now) now->AddRef(); return now ? S_OK : MF_E_NOT_INITIALIZED; } STDMETHODIMP GetMajorType(GUID *g) override { *g = MFMediaType_Video; return S_OK; }
};
struct Stream : Own<IMFStreamSink, &IID_IMFStreamSink> {
    IMFMediaEventQueue *q; Types types; IMFMediaSink *sink = NULL; int got = 0, markers = 0; LONGLONG last = -1; bool order = true;
    Stream() { MFCreateEventQueue(&q); }
    void ask() { q->QueueEventParamVar(MEStreamSinkRequestSample, GUID_NULL, S_OK, NULL); }
    STDMETHODIMP GetEvent(DWORD f, IMFMediaEvent **e) override { return q->GetEvent(f, e); } STDMETHODIMP BeginGetEvent(IMFAsyncCallback *c, IUnknown *s) override { return q->BeginGetEvent(c, s); } STDMETHODIMP EndGetEvent(IMFAsyncResult *r, IMFMediaEvent **e) override { return q->EndGetEvent(r, e); } STDMETHODIMP QueueEvent(MediaEventType t, REFGUID g, HRESULT s, const PROPVARIANT *v) override { return q->QueueEventParamVar(t, g, s, v); }
    STDMETHODIMP GetMediaSink(IMFMediaSink **s) override { *s = sink; sink->AddRef(); return S_OK; } STDMETHODIMP GetIdentifier(DWORD *i) override { *i = 7; return S_OK; } STDMETHODIMP GetMediaTypeHandler(IMFMediaTypeHandler **h) override { *h = &types; types.AddRef(); return S_OK; }
    STDMETHODIMP ProcessSample(IMFSample *s) override { LONGLONG t = -1; DWORD n = 0; s->GetSampleTime(&t); s->GetTotalLength(&n); if (t <= last || n != 320 * 240 * 2) order = false; last = t; got++; ask(); return S_OK; }
    STDMETHODIMP PlaceMarker(MFSTREAMSINK_MARKER_TYPE, const PROPVARIANT *, const PROPVARIANT *) override { markers++; return q->QueueEventParamVar(MEStreamSinkMarker, GUID_NULL, S_OK, NULL); } STDMETHODIMP Flush() override { return S_OK; }
};
struct Sink : IMFMediaSink, IMFClockStateSink {
    LONG count = 1; Stream stream; IMFPresentationClock *clock = NULL; int starts = 0, stops = 0; Sink() { stream.sink = this; }
    STDMETHODIMP QueryInterface(REFIID i, void **p) override { *p = NULL; if (i == IID_IUnknown || i == IID_IMFMediaSink) *p = static_cast<IMFMediaSink *>(this); else if (i == IID_IMFClockStateSink) *p = static_cast<IMFClockStateSink *>(this); else return E_NOINTERFACE; AddRef(); return S_OK; }
    STDMETHODIMP_(ULONG) AddRef() override { return InterlockedIncrement(&count); } STDMETHODIMP_(ULONG) Release() override { return InterlockedDecrement(&count); }
    STDMETHODIMP GetCharacteristics(DWORD *f) override { *f = MEDIASINK_FIXED_STREAMS; return S_OK; } STDMETHODIMP AddStreamSink(DWORD, IMFMediaType *, IMFStreamSink **) override { return MF_E_STREAMSINKS_FIXED; } STDMETHODIMP RemoveStreamSink(DWORD) override { return MF_E_STREAMSINKS_FIXED; } STDMETHODIMP GetStreamSinkCount(DWORD *n) override { *n = 1; return S_OK; }
    STDMETHODIMP GetStreamSinkByIndex(DWORD, IMFStreamSink **s) override { *s = &stream; stream.AddRef(); return S_OK; } STDMETHODIMP GetStreamSinkById(DWORD, IMFStreamSink **s) override { return GetStreamSinkByIndex(0, s); }
    STDMETHODIMP SetPresentationClock(IMFPresentationClock *c) override { if (clock) { clock->RemoveClockStateSink(this); clock->Release(); } clock = c; if (c) { c->AddRef(); c->AddClockStateSink(this); } return S_OK; } STDMETHODIMP GetPresentationClock(IMFPresentationClock **c) override { *c = clock; if (clock) clock->AddRef(); return clock ? S_OK : MF_E_NO_CLOCK; } STDMETHODIMP Shutdown() override { return S_OK; }
    STDMETHODIMP OnClockStart(MFTIME, LONGLONG) override { starts++; for (int i = 0; i < 3; i++) stream.ask(); return S_OK; } STDMETHODIMP OnClockStop(MFTIME) override { stops++; return S_OK; } STDMETHODIMP OnClockPause(MFTIME) override { return S_OK; } STDMETHODIMP OnClockRestart(MFTIME) override { return S_OK; } STDMETHODIMP OnClockSetRate(MFTIME, float) override { return S_OK; }
};
void sink_part() {
    Sink k; IMFMediaSource *m; IMFTopology *y = topology(L"clip.mp4", &k.stream, NULL, &m); IMFMediaSession *s; OK(MFCreateMediaSession(NULL, &s)); OK(s->SetTopology(0, y)); wait_for(s, MESessionTopologySet); PROPVARIANT v; PropVariantInit(&v); OK(s->Start(&GUID_NULL, &v)); wait_for(s, MESessionEnded); IS(k.stream.got, 90); CHECK(k.stream.order); IS(k.stream.markers, 1); IS(k.starts, 1);
    s->Close(); wait_for(s, MESessionClosed); m->Shutdown(); s->Shutdown(); pump(50); s->Release(); y->Release(); m->Release(); CHECK(!k.clock);
}
