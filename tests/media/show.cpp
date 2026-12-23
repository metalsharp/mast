// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// DirectShow: a file in a window of the renderer's own and in one of the program's, the sample grabber, a filter of the
// program's own, and the lists of filters.
#include "program.hpp"
#include <initguid.h>
#include <d3d9.h>
#include <vmr9.h>
#include <evr.h>
#include "qedit.h"

DEFINE_GUID(NULL_RENDERER, 0xC1F400A4, 0x3F08, 0x11D3, 0x9F, 0x0B, 0x00, 0x60, 0x08, 0x03, 0x9E, 0x37);
DEFINE_GUID(EVR_FILTER, 0xFA10746C, 0x9B63, 0x4B6C, 0xBC, 0x49, 0xFC, 0x30, 0x0E, 0xA5, 0xF2, 0x56);
// Interfaces whose IIDs the compiler's headers don't tie to them.
#define TIED(I) template <> const GUID &__mingw_uuidof<I>() { return IID_##I; }
TIED(IVMRWindowlessControl) TIED(IVMRFilterConfig) TIED(IMediaEvent) TIED(IMediaEventEx) TIED(IMediaPosition) TIED(IBasicAudio) TIED(IBasicVideo) TIED(IVideoWindow)
#define MAKE(id, to) CoCreateInstance(id, NULL, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&to))
static bool second_in(HWND w, int second, int x = 80, int y = 60) { Color c = pixel(w, x, y); bool good = is_color(c, second == 0 ? 255 : 0, second == 1 ? 255 : 0, second == 2 ? 255 : 0, 20); if (!good) printf("  %d,%d,%d\n", c.r, c.g, c.b); return good; }
static double seconds(DWORD since) { return (GetTickCount() - since) / 1000.0; }

void graph_part() {
    IGraphBuilder *g; OK(MAKE(CLSID_FilterGraph, g)); IMediaControl *c; IMediaEventEx *e; IMediaSeeking *s; IMediaPosition *p; IBasicAudio *a; IBasicVideo *v; IVideoWindow *w;
    OK(g->QueryInterface(IID_PPV_ARGS(&c))); OK(g->QueryInterface(IID_PPV_ARGS(&e))); OK(g->QueryInterface(IID_PPV_ARGS(&s))); OK(g->QueryInterface(IID_PPV_ARGS(&p))); OK(g->QueryInterface(IID_PPV_ARGS(&a))); OK(g->QueryInterface(IID_PPV_ARGS(&v))); OK(g->QueryInterface(IID_PPV_ARGS(&w)));
    IS(g->RenderFile(L"absent.mp4", NULL), 0x80070002); IS(g->RenderFile(L"not.wmv", NULL), VFW_E_UNSUPPORTED_STREAM); IS(w->put_Left(1), E_NOINTERFACE);
    IS(g->RenderFile(L"clip.mp4", NULL), S_OK); LONG x = 0, y = 0; OK(v->GetVideoSize(&x, &y)); CHECK(x == 320 && y == 240); double d = 0; OK(v->get_AvgTimePerFrame(&d)); NEAR(d, 1 / 30.0, 0.0001); OK(p->get_Duration(&d)); NEAR(d, 3, 0.1);
    LONGLONG t = 0; OK(s->GetDuration(&t)); NEAR((double)t / SECOND, 3, 0.1); OAFilterState f = 9; IS(c->GetState(100, &f), S_OK); CHECK(f == State_Stopped); LONG code = 9; IS(e->WaitForCompletion(0, &code), VFW_E_WRONG_STATE);
    int filters = 0, named = 0; IEnumFilters *list; OK(g->EnumFilters(&list)); IBaseFilter *b; while (list->Next(1, &b, NULL) == S_OK) { FILTER_INFO i; OK(b->QueryFilterInfo(&i)); if (i.pGraph) { IGraphBuilder *same = NULL; i.pGraph->QueryInterface(IID_PPV_ARGS(&same)); CHECK(same == g); same->Release(); i.pGraph->Release(); } named += i.achName[0] != 0; filters++; b->Release(); } list->Release(); IS(filters, 4); IS(named, 4);
    // Into a window of the program's.
    HWND own = a_window(400, 300); OK(w->put_Owner((OAHWND)own)); OK(w->put_WindowStyle(WS_CHILD | WS_CLIPSIBLINGS)); OK(w->SetWindowPosition(40, 30, 320, 240)); OAHWND back = 0; OK(w->get_Owner(&back)); CHECK(back == (OAHWND)own); LONG l, u, r, h; OK(w->GetWindowPosition(&l, &u, &r, &h)); CHECK(l == 40 && u == 30 && r == 320 && h == 240);
    BSTR text = SysAllocString(L"a film"), read = NULL; OK(w->put_Caption(text)); OK(w->get_Caption(&read)); CHECK(read && !wcscmp(read, L"a film")); SysFreeString(text); SysFreeString(read);
    OK(e->SetNotifyWindow((OAHWND)own, WM_APP + 5, 77)); OK(c->Run()); IS(c->GetState(1000, &f), S_OK); CHECK(f == State_Running); pump(500); OK(p->get_CurrentPosition(&d)); NEAR(d, 0.5, 0.15); CHECK(second_in(own, 0, 120, 90)); Color q = pixel(own, 120, 210); NEAR(q.r / 8.0 / 30, d, 0.12); CHECK(is_color(pixel(own, 10, 10), 128, 128, 128, 5));
    LONG level = 1; OK(a->get_Volume(&level)); IS(level, 0); OK(a->put_Volume(-600)); OK(a->get_Volume(&level)); IS(level, -600); IS(a->put_Volume(1), E_INVALIDARG); OK(a->put_Balance(-10000)); OK(a->put_Balance(0));
    // A pause, and a picture of another time in it.
    OK(c->Pause()); IS(c->GetState(2000, &f), S_OK); CHECK(f == State_Paused); OK(p->get_CurrentPosition(&d)); pump(150); double d2 = 0; OK(p->get_CurrentPosition(&d2)); NEAR(d2, d, 0.001); t = SECOND * 5 / 4; OK(s->SetPositions(&t, AM_SEEKING_AbsolutePositioning, NULL, AM_SEEKING_NoPositioning)); IS(c->GetState(2000, &f), S_OK); pump(50); CHECK(second_in(own, 1, 120, 90)); OK(p->get_CurrentPosition(&d)); NEAR(d, 1.25, 0.001);
    LONG size = 0; OK(v->GetCurrentImage(&size, NULL)); IS(size, 40 + 320 * 240 * 4); std::vector<BYTE> dib(size); OK(v->GetCurrentImage(&size, (long *)dib.data())); CHECK(clip_picture(37, [&](int X, int Y) { return rgb_at(dib.data() + 40, 1280, X, 239 - Y); }));
    DWORD begun = GetTickCount(); OK(c->Run()); LONG_PTR A, B; bool ended = false; int posts = 0; while (!ended && seconds(begun) < 5) { MSG m; while (PeekMessageW(&m, NULL, 0, 0, PM_REMOVE)) { if (m.message == WM_APP + 5 && m.lParam == 77) { posts++; while (e->GetEvent(&code, &A, &B, 0) == S_OK) { if (code == EC_COMPLETE) ended = true; e->FreeEventParams(code, A, B); } } DispatchMessageW(&m); } Sleep(2); }
    CHECK(ended); CHECK(posts > 0); NEAR(seconds(begun), 1.75, 0.25); CHECK(second_in(own, 2, 120, 90)); OK(p->get_CurrentPosition(&d)); NEAR(d, 3, 0.1);
    // Twice as fast, to a time where it stops.
    OK(e->SetNotifyWindow(0, 0, 0)); OK(p->put_CurrentPosition(0)); OK(s->SetRate(2)); LONGLONG stop = 2 * SECOND; OK(s->SetPositions(NULL, 0, &stop, AM_SEEKING_AbsolutePositioning)); begun = GetTickCount(); IS(e->WaitForCompletion(100, &code), E_ABORT); OK(e->WaitForCompletion(5000, &code)); IS(code, EC_COMPLETE); NEAR(seconds(begun), 1, 0.25); CHECK(second_in(own, 1, 120, 90));
    OK(c->Stop()); IS(c->GetState(0, &f), S_OK); CHECK(f == State_Stopped); OK(s->SetRate(1)); OK(w->put_Visible(OAFALSE)); OK(w->put_Owner(0));
    a->Release(); v->Release(); w->Release(); p->Release(); s->Release(); e->Release(); c->Release(); IS(g->Release(), 0); DestroyWindow(own);
    // Sound alone, and a window of the renderer's by itself.
    OK(MAKE(CLSID_FilterGraph, g)); OK(g->RenderFile(L"tone.wav", NULL)); OK(g->QueryInterface(IID_PPV_ARGS(&c))); OK(g->QueryInterface(IID_PPV_ARGS(&e))); begun = GetTickCount(); OK(c->Run()); OK(e->WaitForCompletion(INFINITE, &code)); IS(code, EC_COMPLETE); printf("  tone.wav took %g s\n", seconds(begun)); CHECK(seconds(begun) > 0.8); c->Release(); e->Release(); IS(g->Release(), 0);
    OK(MAKE(CLSID_FilterGraph, g)); OK(g->RenderFile(L"raw.avi", NULL)); OK(g->QueryInterface(IID_PPV_ARGS(&c))); OK(g->QueryInterface(IID_PPV_ARGS(&w))); OK(c->Run()); LONG shown = 0; OK(w->get_Visible(&shown)); IS(shown, -1); HWND found = FindWindowW(NULL, L"ActiveMovie Window"); CHECK(found != NULL); w->Release(); c->Release(); IS(g->Release(), 0); Sleep(50); CHECK(!IsWindow(found));
}

// VMR-7, VMR-9 and EVR in the program's own window.
static void windowless(int which) {
    HWND w = a_window(320, 240); IGraphBuilder *g; OK(MAKE(CLSID_FilterGraph, g)); IBaseFilter *r; if (which == 7) OK(MAKE(CLSID_VideoMixingRenderer, r)); else if (which == 9) OK(MAKE(CLSID_VideoMixingRenderer9, r)); else OK(MAKE(EVR_FILTER, r)); OK(g->AddFilter(r, L"renderer"));
    IVMRWindowlessControl *a = NULL; IVMRWindowlessControl9 *b = NULL; IMFVideoDisplayControl *d = NULL; RECT all = { 0, 0, 320, 240 }, half = { 0, 0, 160, 120 };
    if (which == 7) { IS(r->QueryInterface(IID_PPV_ARGS(&a)), E_NOINTERFACE); IVMRFilterConfig *c; OK(r->QueryInterface(IID_PPV_ARGS(&c))); OK(c->SetRenderingMode(VMRMode_Windowless)); c->Release(); OK(r->QueryInterface(IID_PPV_ARGS(&a))); OK(a->SetVideoClippingWindow(w)); OK(a->SetVideoPosition(NULL, &all)); }
    if (which == 9) { IVMRFilterConfig9 *c; OK(r->QueryInterface(IID_PPV_ARGS(&c))); OK(c->SetNumberOfStreams(1)); OK(c->SetRenderingMode(VMR9Mode_Windowless)); c->Release(); OK(r->QueryInterface(IID_PPV_ARGS(&b))); OK(b->SetVideoClippingWindow(w)); OK(b->SetVideoPosition(NULL, &all)); }
    if (which == 0) { IMFGetService *s; OK(r->QueryInterface(IID_PPV_ARGS(&s))); OK(s->GetService(MR_VIDEO_RENDER_SERVICE, IID_PPV_ARGS(&d))); s->Release(); OK(d->SetVideoWindow(w)); OK(d->SetVideoPosition(NULL, &all)); }
    IS(g->RenderFile(L"clip.mp4", NULL), S_OK); IPin *in; OK(r->FindPin(L"In", &in)); IPin *peer = NULL; OK(in->ConnectedTo(&peer)); peer->Release(); AM_MEDIA_TYPE t; OK(in->ConnectionMediaType(&t)); CHECK(t.majortype == MEDIATYPE_Video && t.formattype == FORMAT_VideoInfo && ((VIDEOINFOHEADER *)t.pbFormat)->bmiHeader.biWidth == 320); CoTaskMemFree(t.pbFormat); in->Release();
    LONG x = 0, y = 0; if (a) OK(a->GetNativeVideoSize(&x, &y, NULL, NULL)); if (b) OK(b->GetNativeVideoSize(&x, &y, NULL, NULL)); if (!d) CHECK(x == 320 && y == 240);
    IMediaControl *c; IMediaSeeking *s; OK(g->QueryInterface(IID_PPV_ARGS(&c))); OK(g->QueryInterface(IID_PPV_ARGS(&s))); OK(c->Run()); pump(300); CHECK(second_in(w, 0)); LONGLONG at = SECOND * 3 / 2; OK(s->SetPositions(&at, AM_SEEKING_AbsolutePositioning, NULL, 0)); pump(200); CHECK(second_in(w, 1)); CHECK(FindWindowW(NULL, L"ActiveMovie Window") == NULL);
    if (a) OK(a->SetVideoPosition(NULL, &half)); if (b) OK(b->SetVideoPosition(NULL, &half)); if (d) OK(d->SetVideoPosition(NULL, &half)); pump(100); CHECK(second_in(w, 1, 40, 30));
    BYTE *dib = NULL; if (a) OK(a->GetCurrentImage(&dib)); if (b) OK(b->GetCurrentImage(&dib)); if (dib) { CHECK(is_color(rgb_at(dib + 40, 1280, 80, 239 - 60), 0, 255, 0)); CoTaskMemFree(dib); }
    OK(c->Stop()); if (a) a->Release(); if (b) b->Release(); if (d) d->Release(); s->Release(); c->Release(); IS(g->Release(), 0); IS(r->Release(), 0); DestroyWindow(w);
}
void windowless_part() { windowless(7); windowless(9); windowless(0); }

struct Taken : Own<ISampleGrabberCB, &IID_ISampleGrabberCB> {
    std::vector<double> times; std::vector<BYTE> last; std::vector<float> sound; int bad = 0, samples = 0; bool video = true;
    STDMETHODIMP SampleCB(double t, IMediaSample *s) override { BYTE *p = NULL; s->GetPointer(&p); samples++; return BufferCB(t, p, s->GetActualDataLength()); }
    STDMETHODIMP BufferCB(double t, BYTE *p, long n) override {
        times.push_back(t); last.assign(p, p + n);
        if (video) { if (n != 320 * 240 * 3 || !clip_picture((int)lrint(t * 30), [&](int x, int y) { const BYTE *q = p + (239 - y) * 960 + x * 3; return Color{ q[2], q[1], q[0] }; })) bad++; }
        else for (long i = 0; i + 1 < n; i += 2) { short v; memcpy(&v, p + i, 2); sound.push_back(v / 32768.0f); }
        return S_OK;
    }
};
// The usual way to get at a film's pictures: RGB24 through a grabber into the null renderer, without a clock.
void grabber_part() {
    for (int how = 0; how < 2; how++) {
        IGraphBuilder *g; OK(MAKE(CLSID_FilterGraph, g)); IBaseFilter *f, *n; OK(MAKE(CLSID_SampleGrabber, f)); OK(MAKE(NULL_RENDERER, n)); ISampleGrabber *s; OK(f->QueryInterface(IID_PPV_ARGS(&s))); OK(g->AddFilter(n, L"null")); OK(g->AddFilter(f, L"grabber"));
        AM_MEDIA_TYPE t = {}; t.majortype = MEDIATYPE_Video; t.subtype = MEDIASUBTYPE_RGB24; t.formattype = FORMAT_VideoInfo; OK(s->SetMediaType(&t)); Taken heard; OK(s->SetBufferSamples(TRUE)); OK(s->SetCallback(&heard, how)); OK(g->RenderFile(L"clip.mp4", NULL));
        AM_MEDIA_TYPE c = {}; OK(s->GetConnectedMediaType(&c)); CHECK(c.subtype == MEDIASUBTYPE_RGB24 && c.cbFormat >= sizeof(VIDEOINFOHEADER)); if (c.pbFormat) { BITMAPINFOHEADER h = ((VIDEOINFOHEADER *)c.pbFormat)->bmiHeader; CHECK(h.biWidth == 320 && h.biHeight == 240 && h.biBitCount == 24); CoTaskMemFree(c.pbFormat); }
        // The sound isn't wanted here.
        IBaseFilter *a = NULL; OK(g->FindFilterByName(L"Default DirectSound Device", &a)); OK(g->RemoveFilter(a)); a->Release();
        IMediaFilter *m; OK(g->QueryInterface(IID_PPV_ARGS(&m))); OK(m->SetSyncSource(NULL)); m->Release(); IMediaControl *k; IMediaEvent *e; IMediaSeeking *p; OK(g->QueryInterface(IID_PPV_ARGS(&k))); OK(g->QueryInterface(IID_PPV_ARGS(&e))); OK(g->QueryInterface(IID_PPV_ARGS(&p))); DWORD begun = GetTickCount(); OK(k->Run()); long code = 0; OK(e->WaitForCompletion(10000, &code)); IS(code, EC_COMPLETE);
        IS(heard.times.size(), 90); IS(heard.bad, 0); IS(heard.samples, how ? 0 : 90); CHECK(seconds(begun) < 2.5); for (size_t i = 0; i < heard.times.size(); i++) if (fabs(heard.times[i] - i / 30.0) > 0.001) { NEAR(heard.times[i], i / 30.0, 0.001); break; }
        long size = 0; OK(s->GetCurrentBuffer(&size, NULL)); IS(size, 320 * 240 * 3); std::vector<BYTE> last(size); OK(s->GetCurrentBuffer(&size, (long *)last.data())); CHECK(last == heard.last);
        // One picture of a certain time: its times begin again there.
        OK(k->Stop()); heard.times.clear(); OK(s->SetOneShot(TRUE)); OK(s->SetCallback(NULL, 0)); LONGLONG at = SECOND * 5 / 2; OK(p->SetPositions(&at, AM_SEEKING_AbsolutePositioning, NULL, 0)); OK(k->Run()); OK(e->WaitForCompletion(5000, &code)); OK(s->GetCurrentBuffer(&size, (long *)last.data())); CHECK(clip_picture(75, [&](int x, int y) { const BYTE *q = last.data() + (239 - y) * 960 + x * 3; return Color{ q[2], q[1], q[0] }; }));
        OK(k->Stop()); p->Release(); k->Release(); e->Release(); s->Release(); IS(g->Release(), 0); IS(f->Release(), 0); IS(n->Release(), 0); IS(heard.count, 1);
    }
    // Sound, put together by hand.
    IGraphBuilder *g; OK(MAKE(CLSID_FilterGraph, g)); IBaseFilter *f, *n, *from; OK(MAKE(CLSID_SampleGrabber, f)); OK(MAKE(NULL_RENDERER, n)); ISampleGrabber *s; OK(f->QueryInterface(IID_PPV_ARGS(&s))); OK(g->AddFilter(f, L"grabber")); OK(g->AddFilter(n, L"null")); OK(g->AddSourceFilter(L"clip.mp4", L"file", &from));
    AM_MEDIA_TYPE t = {}; t.majortype = MEDIATYPE_Audio; t.subtype = MEDIASUBTYPE_PCM; t.formattype = FORMAT_WaveFormatEx; OK(s->SetMediaType(&t)); Taken heard; heard.video = false; OK(s->SetCallback(&heard, 1));
    auto pin = [&](IBaseFilter *b, PIN_DIRECTION d) { IEnumPins *all; IPin *p = NULL, *found = NULL; b->EnumPins(&all); while (!found && all->Next(1, &p, NULL) == S_OK) { PIN_DIRECTION is; p->QueryDirection(&is); if (is == d) found = p; else p->Release(); } all->Release(); return found; };
    IPin *a = pin(from, PINDIR_OUTPUT), *b = pin(f, PINDIR_INPUT), *c = pin(f, PINDIR_OUTPUT), *d = pin(n, PINDIR_INPUT); OK(g->Connect(a, b)); OK(g->Connect(c, d)); a->Release(); b->Release(); c->Release(); d->Release();
    AM_MEDIA_TYPE k = {}; OK(s->GetConnectedMediaType(&k)); WAVEFORMATEX w = *(WAVEFORMATEX *)k.pbFormat; CoTaskMemFree(k.pbFormat); CHECK(w.wFormatTag == 1 && w.nChannels == 2 && w.wBitsPerSample == 16); IMediaFilter *m; OK(g->QueryInterface(IID_PPV_ARGS(&m))); OK(m->SetSyncSource(NULL)); m->Release(); IMediaControl *q; IMediaEvent *e; OK(g->QueryInterface(IID_PPV_ARGS(&q))); OK(g->QueryInterface(IID_PPV_ARGS(&e))); OK(q->Run()); long code; OK(e->WaitForCompletion(10000, &code));
    NEAR(heard.sound.size() / 2.0 / w.nSamplesPerSec, 3, 0.1); if (heard.sound.size() > w.nSamplesPerSec * 2) { const float *x = heard.sound.data() + w.nSamplesPerSec; NEAR(strength(x, w.nSamplesPerSec / 2, 2, 0, w.nSamplesPerSec, 440), 0.25, 0.01); NEAR(strength(x, w.nSamplesPerSec / 2, 2, 1, w.nSamplesPerSec, 1000), 0.25, 0.01); NEAR(strength(x, w.nSamplesPerSec / 2, 2, 1, w.nSamplesPerSec, 440), 0, 0.02); }
    q->Release(); e->Release(); s->Release(); from->Release(); IS(g->Release(), 0); f->Release(); n->Release();
}

// A renderer of the program's own, as those are that put pictures into a texture: one filter with one pin.
struct OwnRenderer;
struct OwnPin : IPin, IMemInputPin {
    OwnRenderer *of; IPin *peer = NULL; IMemAllocator *memory = NULL; AM_MEDIA_TYPE type = {}; std::vector<BYTE> format; int samples = 0, bad = 0, ends = 0, flushes = 0; double first = -1;
    STDMETHODIMP QueryInterface(REFIID iid, void **to) override { *to = NULL; if (iid == IID_IUnknown || iid == IID_IPin) *to = (IPin *)this; else if (iid == IID_IMemInputPin) *to = (IMemInputPin *)this; else return E_NOINTERFACE; AddRef(); return S_OK; }
    STDMETHODIMP_(ULONG) AddRef() override; STDMETHODIMP_(ULONG) Release() override;
    STDMETHODIMP Connect(IPin *, const AM_MEDIA_TYPE *) override { return E_UNEXPECTED; }
    STDMETHODIMP ReceiveConnection(IPin *p, const AM_MEDIA_TYPE *t) override { if (QueryAccept(t) != S_OK) return VFW_E_TYPE_NOT_ACCEPTED; peer = p; p->AddRef(); type = *t; format.assign(t->pbFormat, t->pbFormat + t->cbFormat); return S_OK; }
    STDMETHODIMP Disconnect() override { if (!peer) return S_FALSE; peer->Release(); peer = NULL; if (memory) memory->Release(); memory = NULL; return S_OK; }
    STDMETHODIMP ConnectedTo(IPin **p) override { *p = peer; if (peer) peer->AddRef(); return peer ? S_OK : VFW_E_NOT_CONNECTED; }
    STDMETHODIMP ConnectionMediaType(AM_MEDIA_TYPE *) override { return E_NOTIMPL; }
    STDMETHODIMP QueryPinInfo(PIN_INFO *i) override; STDMETHODIMP QueryDirection(PIN_DIRECTION *d) override { *d = PINDIR_INPUT; return S_OK; } STDMETHODIMP QueryId(LPWSTR *) override { return E_NOTIMPL; }
    STDMETHODIMP QueryAccept(const AM_MEDIA_TYPE *t) override { return t->majortype == MEDIATYPE_Video && t->subtype == MEDIASUBTYPE_RGB32 && t->formattype == FORMAT_VideoInfo ? S_OK : S_FALSE; }
    STDMETHODIMP EnumMediaTypes(IEnumMediaTypes **) override { return E_NOTIMPL; } STDMETHODIMP QueryInternalConnections(IPin **, ULONG *) override { return E_NOTIMPL; }
    STDMETHODIMP EndOfStream() override; STDMETHODIMP BeginFlush() override { flushes++; return S_OK; } STDMETHODIMP EndFlush() override { return S_OK; } STDMETHODIMP NewSegment(REFERENCE_TIME, REFERENCE_TIME, double) override { return S_OK; }
    STDMETHODIMP GetAllocator(IMemAllocator **a) override { return CoCreateInstance(CLSID_MemoryAllocator, NULL, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(a)); }
    STDMETHODIMP NotifyAllocator(IMemAllocator *a, BOOL) override { a->AddRef(); if (memory) memory->Release(); memory = a; return S_OK; } STDMETHODIMP GetAllocatorRequirements(ALLOCATOR_PROPERTIES *) override { return E_NOTIMPL; }
    STDMETHODIMP Receive(IMediaSample *s) override {
        REFERENCE_TIME a = -1, b = -1; BYTE *p = NULL; if (s->GetTime(&a, &b) != S_OK || FAILED(s->GetPointer(&p)) || s->GetActualDataLength() != 320 * 240 * 4) { bad++; return S_OK; }
        if (first < 0) first = (double)a / SECOND; if (!clip_picture((int)lrint(a * 30.0 / SECOND), [&](int x, int y) { return rgb_at(p, 1280, x, 239 - y); })) bad++; samples++; return S_OK; }
    STDMETHODIMP ReceiveMultiple(IMediaSample **s, long n, long *done) override { for (*done = 0; *done < n; ++*done) Receive(s[*done]); return S_OK; } STDMETHODIMP ReceiveCanBlock() override { return S_FALSE; }
};
struct Pins final : Own<IEnumPins, &IID_IEnumPins> { IPin *pin; bool given = false; STDMETHODIMP Next(ULONG n, IPin **p, ULONG *got) override { if (got) *got = 0; if (given || !n) return S_FALSE; given = true; pin->AddRef(); *p = pin; if (got) *got = 1; return n == 1 ? S_OK : S_FALSE; } STDMETHODIMP Skip(ULONG) override { given = true; return S_OK; } STDMETHODIMP Reset() override { given = false; return S_OK; } STDMETHODIMP Clone(IEnumPins **) override { return E_NOTIMPL; } STDMETHODIMP_(ULONG) Release() override { ULONG n = InterlockedDecrement(&count); if (!n) delete this; return n; } };
struct OwnRenderer : IBaseFilter {
    LONG count = 1; OwnPin pin; IFilterGraph *graph = NULL; IReferenceClock *clock = NULL; WCHAR name[128] = {}; FILTER_STATE state = State_Stopped; int runs = 0; REFERENCE_TIME start = 0; OwnRenderer() { pin.of = this; }
    STDMETHODIMP QueryInterface(REFIID iid, void **to) override { *to = NULL; if (iid != IID_IUnknown && iid != IID_IPersist && iid != IID_IMediaFilter && iid != IID_IBaseFilter) return E_NOINTERFACE; *to = this; AddRef(); return S_OK; } STDMETHODIMP_(ULONG) AddRef() override { return InterlockedIncrement(&count); } STDMETHODIMP_(ULONG) Release() override { return InterlockedDecrement(&count); }
    STDMETHODIMP GetClassID(CLSID *id) override { *id = GUID_NULL; return S_OK; } STDMETHODIMP Stop() override { state = State_Stopped; return S_OK; } STDMETHODIMP Pause() override { state = State_Paused; return S_OK; } STDMETHODIMP Run(REFERENCE_TIME t) override { start = t; runs++; state = State_Running; return S_OK; } STDMETHODIMP GetState(DWORD, FILTER_STATE *s) override { *s = state; return S_OK; }
    STDMETHODIMP SetSyncSource(IReferenceClock *c) override { if (c) c->AddRef(); if (clock) clock->Release(); clock = c; return S_OK; } STDMETHODIMP GetSyncSource(IReferenceClock **c) override { *c = clock; if (clock) clock->AddRef(); return S_OK; }
    STDMETHODIMP EnumPins(IEnumPins **p) override { Pins *e = new Pins; e->pin = &pin; *p = e; return S_OK; } STDMETHODIMP FindPin(LPCWSTR, IPin **p) override { *p = NULL; return VFW_E_NOT_FOUND; } STDMETHODIMP QueryFilterInfo(FILTER_INFO *i) override { wcscpy(i->achName, name); i->pGraph = graph; if (graph) graph->AddRef(); return S_OK; }
    STDMETHODIMP JoinFilterGraph(IFilterGraph *g, LPCWSTR n) override { graph = g; wcscpy(name, n ? n : L""); return S_OK; } STDMETHODIMP QueryVendorInfo(LPWSTR *) override { return E_NOTIMPL; }
};
ULONG OwnPin::AddRef() { return of->AddRef(); } ULONG OwnPin::Release() { return of->Release(); }
HRESULT OwnPin::QueryPinInfo(PIN_INFO *i) { i->pFilter = of; of->AddRef(); i->dir = PINDIR_INPUT; wcscpy(i->achName, L"Input"); return S_OK; }
HRESULT OwnPin::EndOfStream() { ends++; IMediaEventSink *s; if (SUCCEEDED(of->graph->QueryInterface(IID_PPV_ARGS(&s)))) { s->Notify(EC_COMPLETE, S_OK, (LONG_PTR)(IBaseFilter *)of); s->Release(); } return S_OK; }
void custom_part() {
    OwnRenderer own; IGraphBuilder *g; OK(MAKE(CLSID_FilterGraph, g)); OK(g->AddFilter(&own, L"own")); CHECK(own.graph != NULL && !wcscmp(own.name, L"own")); OK(g->RenderFile(L"clip.mp4", NULL)); CHECK(own.pin.peer != NULL && own.pin.memory != NULL); CHECK(own.pin.format.size() == sizeof(VIDEOINFOHEADER) && ((VIDEOINFOHEADER *)own.pin.format.data())->bmiHeader.biHeight == 240); CHECK(own.clock != NULL);
    REFERENCE_TIME a = 0, b = 0; if (own.clock) { OK(own.clock->GetTime(&a)); HANDLE h = CreateEventW(NULL, FALSE, FALSE, NULL); DWORD_PTR id = 0; OK(own.clock->AdviseTime(a, SECOND / 10, (HEVENT)h, &id)); IS(WaitForSingleObject(h, 2000), WAIT_OBJECT_0); OK(own.clock->GetTime(&b)); NEAR((double)(b - a) / SECOND, 0.1, 0.03); CloseHandle(h); }
    IMediaControl *c; IMediaEvent *e; IMediaSeeking *s; OK(g->QueryInterface(IID_PPV_ARGS(&c))); OK(g->QueryInterface(IID_PPV_ARGS(&e))); OK(g->QueryInterface(IID_PPV_ARGS(&s))); OK(c->Run()); long code; OK(e->WaitForCompletion(8000, &code)); IS(own.runs, 1); IS(own.pin.ends, 1); IS(own.pin.bad, 0); IS(own.pin.samples, 90); NEAR(own.pin.first, 0, 0.001);
    int before = own.pin.samples; LONGLONG at = 0; OK(s->SetPositions(&at, AM_SEEKING_AbsolutePositioning, NULL, 0)); OK(e->WaitForCompletion(8000, &code)); IS(own.pin.samples, 2 * before); IS(own.pin.flushes, 1);
    OK(c->Stop()); CHECK(own.state == State_Stopped); c->Release(); e->Release(); s->Release(); IS(g->Release(), 0); CHECK(own.graph == NULL && own.pin.peer == NULL); IS(own.count, 1);
}

void devices_part() {
    ICreateDevEnum *d; OK(MAKE(CLSID_SystemDeviceEnum, d)); IEnumMoniker *e = (IEnumMoniker *)1; IS(d->CreateClassEnumerator(CLSID_VideoInputDeviceCategory, &e, 0), S_FALSE); CHECK(e == NULL); IS(d->CreateClassEnumerator(CLSID_AudioRendererCategory, &e, 0), S_OK);
    IMoniker *m; int n = 0; while (e->Next(1, &m, NULL) == S_OK) {
        n++; IPropertyBag *b; OK(m->BindToStorage(NULL, NULL, IID_PPV_ARGS(&b))); VARIANT v; VariantInit(&v); OK(b->Read(L"FriendlyName", &v, NULL)); CHECK(v.vt == VT_BSTR); if (v.vt == VT_BSTR) printf("  %ls\n", v.bstrVal); VariantClear(&v); OK(b->Read(L"CLSID", &v, NULL)); CLSID id; OK(CLSIDFromString(v.bstrVal, &id)); CHECK(id == CLSID_DSoundRender); VariantClear(&v); IS(b->Read(L"Nothing", &v, NULL), 0x80070002); b->Release();
        LPOLESTR t = NULL; OK(m->GetDisplayName(NULL, NULL, &t)); CHECK(!wcsncmp(t, L"@device:", 8)); CoTaskMemFree(t); IBaseFilter *f; OK(m->BindToObject(NULL, NULL, IID_PPV_ARGS(&f))); IBasicAudio *a; OK(f->QueryInterface(IID_PPV_ARGS(&a))); a->Release(); IS(f->Release(), 0); m->Release();
    }
    IS(n, 1); IS(e->Release(), 0); IS(d->Release(), 0); IFilterMapper2 *f; OK(MAKE(CLSID_FilterMapper2, f)); IS(f->Release(), 0);
}

// Whole files, whose sound run.sh measures in what the device was given: by DirectShow, and by MFPlay as the media session
// and the media engine have the same player.
void show_sound_part() { IGraphBuilder *g; OK(MAKE(CLSID_FilterGraph, g)); OK(g->RenderFile(L"tone.wav", NULL)); IMediaControl *c; IMediaEvent *e; OK(g->QueryInterface(IID_PPV_ARGS(&c))); OK(g->QueryInterface(IID_PPV_ARGS(&e))); OK(c->Run()); long code; OK(e->WaitForCompletion(8000, &code)); Sleep(300); OK(c->Stop()); c->Release(); e->Release(); IS(g->Release(), 0); }
void play_sound_part() {
    typedef HRESULT (WINAPI *Create)(const WCHAR *, BOOL, DWORD, IUnknown *, HWND, IUnknown **); Create create = (Create)GetProcAddress(LoadLibraryW(L"mfplay.dll"), "MFPCreateMediaPlayer"); IUnknown *p = NULL; OK(create(L"clip.mp4", TRUE, 0, NULL, NULL, &p)); pump(4000); p->Release();
}
