// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// IMFMediaEngine, into a window and into a texture, and MFPlay.
#include "program.hpp"
#include <d3d11.h>
#include <mfmediaengine.h>
#include <mfplay.h>
#include <string>

struct Notify : Own<IMFMediaEngineNotify, &IID_IMFMediaEngineNotify> {
    CRITICAL_SECTION lock; std::string said; long error = 0;
    Notify() { InitializeCriticalSection(&lock); }
    STDMETHODIMP EventNotify(DWORD e, DWORD_PTR a, DWORD b) override { if (getenv("EVENTS")) printf("  engine %lu\n", e); EnterCriticalSection(&lock); char t[20]; snprintf(t, 20, " %lu ", e); said += t; if (e == MF_MEDIA_ENGINE_EVENT_ERROR) error = (long)a * 0x10000 + (b & 0xFFFF); LeaveCriticalSection(&lock); return S_OK; }
    int times(DWORD e) { char t[20]; snprintf(t, 20, " %lu ", e); EnterCriticalSection(&lock); int n = 0; for (size_t i = 0; (i = said.find(t, i)) != std::string::npos; i++) n++; LeaveCriticalSection(&lock); return n; }
    bool wait(DWORD e, int n = 1, DWORD ms = 8000) { for (DWORD from = GetTickCount(); GetTickCount() - from < ms;) { if (times(e) >= n) return true; pump(5); } printf("  no engine event %lu\n", e); failures++; return false; }
};
static IMFMediaEngine *engine_of(Notify *n, HWND w, DWORD flags) {
    IMFMediaEngineClassFactory *f = NULL; TRY(CoCreateInstance(CLSID_MFMediaEngineClassFactory, NULL, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&f))); if (!f) exit(1);
    IMFAttributes *a; MFCreateAttributes(&a, 3); a->SetUnknown(MF_MEDIA_ENGINE_CALLBACK, n); if (w) a->SetUINT64(MF_MEDIA_ENGINE_PLAYBACK_HWND, (UINT64)(UINT_PTR)w); else a->SetUINT32(MF_MEDIA_ENGINE_VIDEO_OUTPUT_FORMAT, DXGI_FORMAT_B8G8R8A8_UNORM); IMFMediaEngine *e = NULL; TRY(f->CreateInstance(flags, a, &e)); a->Release(); f->Release(); if (!e) exit(1); return e;
}
void engine_part() {
    HWND w = a_window(320, 240); Notify n; IMFMediaEngine *e = engine_of(&n, w, 0); CHECK(e->IsPaused()); CHECK(isnan(e->GetDuration())); BSTR url = SysAllocString(L"clip.mp4"), got = NULL; OK(e->SetSource(url)); if (!n.wait(MF_MEDIA_ENGINE_EVENT_CANPLAY)) return; OK(e->GetCurrentSource(&got)); CHECK(got && !wcscmp(got, url)); SysFreeString(got);
    NEAR(e->GetDuration(), 3, 0.05); CHECK(e->HasVideo() && e->HasAudio()); DWORD x = 0, y = 0; OK(e->GetNativeVideoSize(&x, &y)); CHECK(x == 320 && y == 240); OK(e->GetVideoAspectRatio(&x, &y)); CHECK(x == 4 && y == 3); IS(e->GetReadyState(), MF_MEDIA_ENGINE_READY_HAVE_ENOUGH_DATA);
    OK(e->Play()); n.wait(MF_MEDIA_ENGINE_EVENT_PLAYING); CHECK(!e->IsPaused()); double a = e->GetCurrentTime(); pump(500); NEAR(e->GetCurrentTime() - a, 0.5, 0.06); Color c = pixel(w, 80, 60); CHECK(is_color(c, 255, 0, 0, 20)); CHECK(n.times(MF_MEDIA_ENGINE_EVENT_TIMEUPDATE) >= 1);
    OK(e->Pause()); pump(50); a = e->GetCurrentTime(); pump(150); NEAR(e->GetCurrentTime(), a, 0); OK(e->SetCurrentTime(1.5)); n.wait(MF_MEDIA_ENGINE_EVENT_SEEKED); pump(100); NEAR(e->GetCurrentTime(), 1.5, 0.04); c = pixel(w, 80, 60); CHECK(is_color(c, 0, 255, 0, 20)); c = pixel(w, 80, 180); NEAR(c.g, 8 * 15, 9);
    OK(e->SetPlaybackRate(2)); OK(e->SetVolume(0.5)); NEAR(e->GetVolume(), 0.5, 0); OK(e->Play()); DWORD from = GetTickCount(); n.wait(MF_MEDIA_ENGINE_EVENT_ENDED); NEAR((GetTickCount() - from) / 1000.0, 0.75, 0.2); CHECK(e->IsEnded()); IMFMediaTimeRange *r; OK(e->GetSeekable(&r)); IS(r->GetLength(), 1); OK(r->GetEnd(0, &a)); NEAR(a, 3, 0.05); CHECK(r->ContainsTime(2) && !r->ContainsTime(4)); r->Release();
    OK(e->SetLoop(TRUE)); OK(e->SetPlaybackRate(4)); int seeks = n.times(MF_MEDIA_ENGINE_EVENT_SEEKED); OK(e->Play()); n.wait(MF_MEDIA_ENGINE_EVENT_SEEKED, seeks + 2); IS(n.times(MF_MEDIA_ENGINE_EVENT_ENDED), 1);
    SysFreeString(url); url = SysAllocString(L"not.wmv"); OK(e->SetSource(url)); n.wait(MF_MEDIA_ENGINE_EVENT_ERROR); CHECK(n.error == MF_MEDIA_ENGINE_ERR_SRC_NOT_SUPPORTED * 0x10000 + (MF_E_UNSUPPORTED_BYTESTREAM_TYPE & 0xFFFF)); IMFMediaError *error = NULL; OK(e->GetError(&error)); CHECK(error && error->GetErrorCode() == MF_MEDIA_ENGINE_ERR_SRC_NOT_SUPPORTED); if (error) error->Release(); SysFreeString(url);
    OK(e->Shutdown()); pump(300); IS(e->Release(), 0); IS(n.count, 1); DestroyWindow(w);
}

static Color texel(ID3D11Device *d, ID3D11Texture2D *t, int x, int y) {
    D3D11_TEXTURE2D_DESC k; t->GetDesc(&k); k.Usage = D3D11_USAGE_STAGING; k.BindFlags = 0; k.CPUAccessFlags = D3D11_CPU_ACCESS_READ; k.MiscFlags = 0; ID3D11Texture2D *s = NULL; TRY(d->CreateTexture2D(&k, NULL, &s)); if (!s) return {}; ID3D11DeviceContext *c; d->GetImmediateContext(&c); c->CopyResource(s, t); D3D11_MAPPED_SUBRESOURCE m = {}; TRY(c->Map(s, 0, D3D11_MAP_READ, 0, &m)); Color v = {};
    if (m.pData) v = k.Format == DXGI_FORMAT_NV12 ? nv12_at((BYTE *)m.pData, (int)m.RowPitch, (int)k.Height, x, y) : rgb_at((BYTE *)m.pData, (int)m.RowPitch, x, y); c->Unmap(s, 0); c->Release(); s->Release(); return v;
}
void texture_part() {
    ID3D11Device *d = NULL; HRESULT made = D3D11CreateDevice(NULL, D3D_DRIVER_TYPE_HARDWARE, NULL, D3D11_CREATE_DEVICE_BGRA_SUPPORT | D3D11_CREATE_DEVICE_VIDEO_SUPPORT, NULL, 0, D3D11_SDK_VERSION, &d, NULL, NULL); if (FAILED(made)) made = D3D11CreateDevice(NULL, D3D_DRIVER_TYPE_HARDWARE, NULL, D3D11_CREATE_DEVICE_BGRA_SUPPORT, NULL, 0, D3D11_SDK_VERSION, &d, NULL, NULL); OK(made);
    // The engine's picture, drawn into the program's texture.
    D3D11_TEXTURE2D_DESC k = {}; k.Width = 400; k.Height = 240; k.MipLevels = k.ArraySize = 1; k.Format = DXGI_FORMAT_B8G8R8A8_UNORM; k.SampleDesc.Count = 1; k.BindFlags = D3D11_BIND_RENDER_TARGET | D3D11_BIND_SHADER_RESOURCE; ID3D11Texture2D *t = NULL; OK(d->CreateTexture2D(&k, NULL, &t)); Notify n; IMFMediaEngine *e = engine_of(&n, NULL, 0); BSTR url = SysAllocString(L"clip.mp4"); OK(e->SetSource(url)); SysFreeString(url); n.wait(MF_MEDIA_ENGINE_EVENT_CANPLAY); OK(e->Play());
    LONGLONG at = 0, last = -1; int ticks = 0; for (DWORD from = GetTickCount(); GetTickCount() - from < 1500; pump(3)) if (e->OnVideoStreamTick(&at) == S_OK) { CHECK(at > last); last = at; ticks++; } NEAR(ticks, 45, 5); RECT all = { 0, 0, 400, 240 }; MFARGB edge = { 40, 30, 20, 255 }; OK(e->TransferVideoFrame(t, NULL, &all, &edge));
    Color c = texel(d, t, 10, 100); CHECK(is_color(c, 20, 30, 40, 2)); c = texel(d, t, 120, 60); CHECK(is_color(c, 0, 255, 0, 20)); c = texel(d, t, 280, 60); CHECK(is_color(c, 255, 255, 255)); e->Shutdown(); pump(50); e->Release(); t->Release();
    // The reader's samples as textures.
    IMFDXGIDeviceManager *m; UINT token; OK(MFCreateDXGIDeviceManager(&token, &m)); OK(m->ResetDevice(d, token)); IMFAttributes *a; MFCreateAttributes(&a, 2); a->SetUnknown(MF_SOURCE_READER_D3D_MANAGER, m); a->SetUINT32(MF_SOURCE_READER_ENABLE_ADVANCED_VIDEO_PROCESSING, TRUE); IMFSourceReader *r; OK(MFCreateSourceReaderFromURL(L"clip.mp4", a, &r));
    for (const GUID *g : { &MFVideoFormat_ARGB32, &MFVideoFormat_NV12 }) {
        IMFMediaType *y = type_of(MFMediaType_Video, *g); OK(r->SetCurrentMediaType(MF_SOURCE_READER_FIRST_VIDEO_STREAM, NULL, y)); y->Release(); DWORD f; IMFSample *s = NULL; OK(r->ReadSample(MF_SOURCE_READER_FIRST_VIDEO_STREAM, 0, NULL, &f, &at, &s)); if (!s) { fail("no sample", __LINE__, 0); return; } IMFMediaBuffer *b; IMFDXGIBuffer *x = NULL; OK(s->GetBufferByIndex(0, &b)); OK(b->QueryInterface(IID_PPV_ARGS(&x))); HRESULT h = x->GetResource(IID_PPV_ARGS(&t));
        if (FAILED(h)) printf("  no texture for %s: 0x%lx\n", g == &MFVideoFormat_NV12 ? "NV12" : "ARGB32", h); else { CHECK(clip_picture((int)lrint(at * 30.0 / SECOND), [&](int u, int v) { return texel(d, t, u, v); })); t->Release(); } if (g == &MFVideoFormat_ARGB32) CHECK(SUCCEEDED(h)); x->Release(); b->Release(); s->Release();
    }
    r->Release(); a->Release(); m->Release(); d->Release();
}

// The compiler's libraries don't have it.
extern const IID CALLBACK_IID = { 0x766C8FFB, 0x5FDB, 0x4FEA, { 0xA2, 0x8D, 0xB9, 0x12, 0x99, 0x6F, 0x51, 0xBD } };
struct Heard : Own<IMFPMediaPlayerCallback, &CALLBACK_IID> {
    std::vector<int> events; long error = 0; DWORD_PTR user = 0; IMFPMediaItem *item = NULL; bool other_thread = false; DWORD mine = GetCurrentThreadId();
    STDMETHODIMP_(void) OnMediaPlayerEvent(MFP_EVENT_HEADER *h) override {
        if (getenv("EVENTS")) printf("  play %d state %d\n", h->eEventType, h->eState);
        events.push_back(h->eEventType); if (FAILED(h->hrEvent)) error = h->hrEvent; if (GetCurrentThreadId() != mine) other_thread = true; if (!h->pMediaPlayer) error = -1;
        if (h->eEventType == MFP_EVENT_TYPE_MEDIAITEM_CREATED) { auto *c = MFP_GET_MEDIAITEM_CREATED_EVENT(h); user = c->dwUserData; item = c->pMediaItem; if (item) item->AddRef(); }
    }
    bool wait(int e, DWORD ms = 8000) { for (DWORD from = GetTickCount(); GetTickCount() - from < ms; pump(5)) for (size_t i = 0; i < events.size(); i++) if (events[i] == e) { events.erase(events.begin(), events.begin() + (int)i + 1); return true; } printf("  no player event %d\n", e); failures++; return false; }
};
typedef HRESULT(WINAPI *Create)(LPCWSTR, BOOL, MFP_CREATION_OPTIONS, IMFPMediaPlayerCallback *, HWND, IMFPMediaPlayer **);
void play_part() {
    Create create = (Create)GetProcAddress(LoadLibraryW(L"mfplay.dll"), "MFPCreateMediaPlayer"); CHECK(create); if (!create) return; HWND w = a_window(320, 240); Heard h; IMFPMediaPlayer *p = NULL; OK(create(NULL, FALSE, 0, &h, w, &p)); MFP_MEDIAPLAYER_STATE s; OK(p->GetState(&s)); IS(s, MFP_MEDIAPLAYER_STATE_EMPTY);
    OK(p->CreateMediaItemFromURL(L"clip.mp4", FALSE, 1234, NULL)); h.wait(MFP_EVENT_TYPE_MEDIAITEM_CREATED); CHECK(h.user == 1234); if (!h.item) return; BOOL has = 0, on = 0; OK(h.item->HasVideo(&has, &on)); CHECK(has && on); PROPVARIANT v; OK(h.item->GetDuration(MFP_POSITIONTYPE_100NS, &v)); NEAR((double)v.uhVal.QuadPart / SECOND, 3, 0.05); OK(p->SetMediaItem(h.item)); h.item->Release(); h.wait(MFP_EVENT_TYPE_MEDIAITEM_SET);
    OK(p->Play()); h.wait(MFP_EVENT_TYPE_PLAY); OK(p->GetState(&s)); IS(s, MFP_MEDIAPLAYER_STATE_PLAYING); pump(400); Color c = pixel(w, 80, 60); CHECK(is_color(c, 255, 0, 0, 20)); v.vt = VT_I8; v.hVal.QuadPart = 22 * SECOND / 10; OK(p->SetPosition(MFP_POSITIONTYPE_100NS, &v)); h.wait(MFP_EVENT_TYPE_POSITION_SET); pump(250); c = pixel(w, 80, 60); CHECK(is_color(c, 0, 0, 255, 20)); OK(p->GetPosition(MFP_POSITIONTYPE_100NS, &v)); NEAR((double)v.uhVal.QuadPart / SECOND, 2.4, 0.12);
    OK(p->Pause()); h.wait(MFP_EVENT_TYPE_PAUSE); OK(p->SetRate(2)); h.wait(MFP_EVENT_TYPE_RATE_SET); OK(p->Play()); h.wait(MFP_EVENT_TYPE_PLAYBACK_ENDED); OK(p->CreateMediaItemFromURL(L"not.wmv", FALSE, 0, NULL)); h.wait(MFP_EVENT_TYPE_MEDIAITEM_CREATED); IS(h.error, MF_E_UNSUPPORTED_BYTESTREAM_TYPE); CHECK(!h.other_thread); OK(p->Shutdown()); pump(50); IS(p->Release(), 0); IS(h.count, 1); DestroyWindow(w);
}
