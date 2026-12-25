// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// The program of tests/audio/run.sh: plays or records a tone with the API that its first argument names. What came
// out is in a WAV file that the engine writes, which tests/audio/check.py measures.
#define INITGUID
#include <windows.h>
#include <mmsystem.h>
#include <mmreg.h>
#include <mmdeviceapi.h>
#include <audioclient.h>
#include <dsound.h>
#include <xaudio2.h>
#include <xaudio2fx.h>
#include <x3daudio.h>
#include <xapo.h>
#include <endpointvolume.h>
#include <functiondiscoverykeys_devpkey.h>
#include <initializer_list>
#include <math.h>
#include <stdio.h>
#include <string.h>

static int failures;
static void fail(const char *what, long line, long r) { printf("line %ld: %s: 0x%08lx\n", line, what, (unsigned long)r); fflush(stdout); failures++; }
#define OK(call) do { HRESULT r_ = (call); if (FAILED(r_)) { fail(#call, __LINE__, r_); return; } } while (0)
#define ZERO(call) do { long r_ = (long)(call); if (r_) { fail(#call, __LINE__, r_); return; } } while (0)
#define CHECK(what) do { if (!(what)) fail(#what, __LINE__, 0); } while (0)

static const double PI = 3.14159265358979;
static WAVEFORMATEX pcm(int channels, int rate, int bits) { WAVEFORMATEX f = { 1, (WORD)channels, (DWORD)rate, (DWORD)(rate * channels * bits / 8), (WORD)(channels * bits / 8), (WORD)bits, 0 }; return f; }
static short *tone(int rate, double hz, double level, int frames, int channels) {
    short *s = (short *)malloc(frames * channels * 2);
    for (int i = 0; i < frames; i++) for (int c = 0; c < channels; c++) s[i * channels + c] = (short)lrint(32767 * level * sin(2 * PI * hz * i / rate));
    return s;
}

struct Watcher final : IMMNotificationClient {
    int counted = 0;
    ULONG STDMETHODCALLTYPE AddRef() override { counted++; return 2; }
    ULONG STDMETHODCALLTYPE Release() override { counted++; return 1; }
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID, void **o) override { *o = this; return S_OK; }
    HRESULT STDMETHODCALLTYPE OnDeviceStateChanged(LPCWSTR, DWORD) override { return S_OK; }
    HRESULT STDMETHODCALLTYPE OnDeviceAdded(LPCWSTR) override { return S_OK; }
    HRESULT STDMETHODCALLTYPE OnDeviceRemoved(LPCWSTR) override { return S_OK; }
    HRESULT STDMETHODCALLTYPE OnDefaultDeviceChanged(EDataFlow, ERole, LPCWSTR) override { return S_OK; }
    HRESULT STDMETHODCALLTYPE OnPropertyValueChanged(LPCWSTR, const PROPERTYKEY) override { return S_OK; }
};

// Spatial sound, whose header the test's tools don't have: the methods in the order of Microsoft's pages.
struct Formats : IUnknown { virtual HRESULT STDMETHODCALLTYPE GetCount(UINT32 *) = 0; virtual HRESULT STDMETHODCALLTYPE GetFormat(UINT32, WAVEFORMATEX **) = 0; };
struct Spatial : IUnknown {
    virtual HRESULT STDMETHODCALLTYPE GetStaticObjectPosition(int, float *, float *, float *) = 0;
    virtual HRESULT STDMETHODCALLTYPE GetNativeStaticObjectTypeMask(int *) = 0;
    virtual HRESULT STDMETHODCALLTYPE GetMaxDynamicObjectCount(UINT32 *) = 0;
    virtual HRESULT STDMETHODCALLTYPE GetSupportedAudioObjectFormatEnumerator(Formats **) = 0;
    virtual HRESULT STDMETHODCALLTYPE GetMaxFrameCount(const WAVEFORMATEX *, UINT32 *) = 0;
    virtual HRESULT STDMETHODCALLTYPE IsAudioObjectFormatSupported(const WAVEFORMATEX *) = 0;
    virtual HRESULT STDMETHODCALLTYPE IsSpatialAudioStreamAvailable(REFIID, const PROPVARIANT *) = 0;
    virtual HRESULT STDMETHODCALLTYPE ActivateSpatialAudioStream(const PROPVARIANT *, REFIID, void **) = 0;
};
struct Thing : IUnknown {
    virtual HRESULT STDMETHODCALLTYPE GetBuffer(BYTE **, UINT32 *) = 0;
    virtual HRESULT STDMETHODCALLTYPE SetEndOfStream(UINT32) = 0;
    virtual HRESULT STDMETHODCALLTYPE IsActive(BOOL *) = 0;
    virtual HRESULT STDMETHODCALLTYPE GetAudioObjectType(int *) = 0;
    virtual HRESULT STDMETHODCALLTYPE SetPosition(float, float, float) = 0;
    virtual HRESULT STDMETHODCALLTYPE SetVolume(float) = 0;
};
struct Things : IUnknown {
    virtual HRESULT STDMETHODCALLTYPE GetAvailableDynamicObjectCount(UINT32 *) = 0;
    virtual HRESULT STDMETHODCALLTYPE GetService(REFIID, void **) = 0;
    virtual HRESULT STDMETHODCALLTYPE Start() = 0;
    virtual HRESULT STDMETHODCALLTYPE Stop() = 0;
    virtual HRESULT STDMETHODCALLTYPE Reset() = 0;
    virtual HRESULT STDMETHODCALLTYPE BeginUpdatingAudioObjects(UINT32 *, UINT32 *) = 0;
    virtual HRESULT STDMETHODCALLTYPE EndUpdatingAudioObjects() = 0;
    virtual HRESULT STDMETHODCALLTYPE ActivateSpatialAudioObject(int, Thing **) = 0;
};
struct Wanted { const WAVEFORMATEX *format; int types; UINT32 least, most; int category; HANDLE event; IUnknown *listener; };
static const GUID SPATIAL = { 0xBBF8E066, 0xAAAA, 0x49BE, { 0x9A, 0x4D, 0xFD, 0x2A, 0x85, 0x8E, 0xA2, 0x7F } };
static const GUID THINGS = { 0xBAB5F473, 0xB423, 0x477B, { 0x85, 0xF5, 0xB5, 0xA3, 0x32, 0xA0, 0x41, 0x53 } };
static void spatial() {
    CoInitializeEx(NULL, COINIT_MULTITHREADED);
    IMMDeviceEnumerator *e; IMMDevice *d;
    OK(CoCreateInstance(CLSID_MMDeviceEnumerator, NULL, CLSCTX_ALL, IID_IMMDeviceEnumerator, (void **)&e)); OK(e->GetDefaultAudioEndpoint(eRender, eConsole, &d));
    const int FL = 2, FR = 4, SIDE = 32;
    const HRESULT ORDER = 0x88890101, OVER = 0x88890102, NO_MORE = 0x88890103, FIXED = 0x88890104;
    Spatial *s; Formats *formats; WAVEFORMATEX *f; UINT32 n, moving; int mask; float x, y, z;
    HRESULT r = d->Activate(SPATIAL, CLSCTX_INPROC_SERVER, NULL, (void **)&s);
    OK(r);
    if (r) return;
    OK(s->GetSupportedAudioObjectFormatEnumerator(&formats)); OK(formats->GetCount(&n)); CHECK(n >= 1); OK(formats->GetFormat(0, &f));
    CHECK(f->wFormatTag == WAVE_FORMAT_IEEE_FLOAT && f->nChannels == 1 && f->nSamplesPerSec == 48000);
    OK(s->IsAudioObjectFormatSupported(f)); OK(s->GetMaxFrameCount(f, &n)); CHECK(n == 480);
    WAVEFORMATEX other = pcm(1, 48000, 16); CHECK(s->IsAudioObjectFormatSupported(&other) == AUDCLNT_E_UNSUPPORTED_FORMAT);
    OK(s->GetMaxDynamicObjectCount(&n)); CHECK(n == 0);
    OK(s->GetNativeStaticObjectTypeMask(&mask)); CHECK((mask & (FL | FR)) == (FL | FR) && !(mask & 1));
    OK(s->GetStaticObjectPosition(FL, &x, &y, &z)); CHECK(x < 0 && z < 0);
    CHECK(s->GetStaticObjectPosition(1, &x, &y, &z) == E_INVALIDARG);
    OK(s->IsSpatialAudioStreamAvailable(THINGS, NULL));
    HANDLE event = CreateEventW(NULL, FALSE, FALSE, NULL);
    Wanted w = { f, FL | FR | SIDE, 0, 0, 0, event, NULL };
    PROPVARIANT p; PropVariantInit(&p); p.vt = VT_BLOB; p.blob.cbSize = sizeof w; p.blob.pBlobData = (BYTE *)&w;
    Things *t; Thing *left, *right, *side, *third; BYTE *at; UINT32 bytes; BOOL active;
    w.least = w.most = 1; CHECK(s->ActivateSpatialAudioStream(&p, THINGS, (void **)&t) == NO_MORE); w.least = w.most = 0;
    OK(s->ActivateSpatialAudioStream(&p, THINGS, (void **)&t));
    CHECK(t->EndUpdatingAudioObjects() == ORDER);
    OK(t->ActivateSpatialAudioObject(FL, &left)); OK(t->ActivateSpatialAudioObject(FR, &right)); OK(t->ActivateSpatialAudioObject(SIDE, &side));
    CHECK(t->ActivateSpatialAudioObject(64, &third) == (HRESULT)0x8889010B);
    CHECK(t->ActivateSpatialAudioObject(FL, &third) == (HRESULT)0x8889010C);
    CHECK(t->ActivateSpatialAudioObject(1, &third) == NO_MORE);
    CHECK(left->GetBuffer(&at, &bytes) == ORDER);
    IAudioClock *clock; OK(t->GetService(__uuidof(IAudioClock), (void **)&clock));
    OK(t->Start()); CHECK(t->Start() == (HRESULT)0x8889010A || t->Start() < 0);
    DWORD start = GetTickCount();
    int turns = 0;
    for (; turns < 100; turns++) {
        CHECK(WaitForSingleObject(event, 1000) == 0);
        OK(t->BeginUpdatingAudioObjects(&moving, &n)); CHECK(moving == 0 && n == 480);
        if (!turns) CHECK(t->BeginUpdatingAudioObjects(&moving, &n) == ORDER);
        n = 480;
        for (Thing *o : { left, right, side }) {
            if (o == side && turns >= 40) continue;     // it ends by that
            OK(o->GetBuffer(&at, &bytes)); CHECK(bytes == n * 4);
            for (UINT32 i = 0; i < n; i++) ((float *)at)[i] = (float)((o == side ? 0 : o == left ? 0.5 : 0.25) * sin(2 * PI * 440 * (turns * 480 + i) / 48000));
        }
        if (!turns) { OK(left->SetVolume(0.5f)); CHECK(left->SetPosition(0, 0, 0) == FIXED); }
        OK(t->EndUpdatingAudioObjects());
    }
    DWORD took = GetTickCount() - start;
    CHECK(took > 850 && took < 1200);                   // a second of sound
    OK(side->IsActive(&active)); CHECK(!active); OK(left->IsActive(&active)); CHECK(active);
    OK(t->BeginUpdatingAudioObjects(&moving, &n)); CHECK(side->GetBuffer(&at, &bytes) == OVER); OK(t->EndUpdatingAudioObjects());
    UINT64 hz, position, when; OK(clock->GetFrequency(&hz)); OK(clock->GetPosition(&position, &when)); CHECK((double)position / hz > 0.85);
    Sleep(100);
    OK(t->Stop()); OK(t->Reset()); OK(left->IsActive(&active)); CHECK(!active);
    clock->Release(); right->Release(); side->Release(); CHECK(t->Release() == 0); CHECK(left->GetBuffer(&at, &bytes) < 0); CHECK(left->Release() == 0);
    CloseHandle(event); CoTaskMemFree(f); formats->Release(); CHECK(s->Release() == 0); d->Release(); e->Release();
}

static void wasapi() {
    CoInitializeEx(NULL, COINIT_MULTITHREADED);
    IMMDeviceEnumerator *e; IMMDevice *d; IAudioClient *c; IAudioRenderClient *r; WAVEFORMATEX *mix; IAudioClock *clock;
    OK(CoCreateInstance(CLSID_MMDeviceEnumerator, NULL, CLSCTX_ALL, IID_IMMDeviceEnumerator, (void **)&e));
    {   // Microsoft's page: registering calls neither AddRef nor Release of the program's object.
        static Watcher w;
        OK(e->RegisterEndpointNotificationCallback(&w));
        OK(e->UnregisterEndpointNotificationCallback(&w));
        CHECK(w.counted == 0);
        CHECK(e->UnregisterEndpointNotificationCallback(&w) == HRESULT_FROM_WIN32(ERROR_NOT_FOUND));
    }
    OK(e->GetDefaultAudioEndpoint(eRender, eConsole, &d));
    OK(d->Activate(IID_IAudioClient, CLSCTX_ALL, NULL, (void **)&c));
    OK(c->GetMixFormat(&mix));
    CHECK(mix->wFormatTag == WAVE_FORMAT_EXTENSIBLE && mix->wBitsPerSample == 32);
    HANDLE event = CreateEventW(NULL, FALSE, FALSE, NULL);
    // As Godot 3 opens its streams: another rate than the mixer's, with RATEADJUST and without a conversion of the format.
    {
        IAudioClient *g; WAVEFORMATEXTENSIBLE other = *(WAVEFORMATEXTENSIBLE *)mix;
        other.Format.nSamplesPerSec = mix->nSamplesPerSec == 44100 ? 48000 : 44100; other.Format.nAvgBytesPerSec = other.Format.nSamplesPerSec * mix->nBlockAlign;
        OK(d->Activate(IID_IAudioClient, CLSCTX_ALL, NULL, (void **)&g));
        CHECK(g->Initialize(AUDCLNT_SHAREMODE_SHARED, 0, 200000, 0, &other.Format, NULL) == AUDCLNT_E_UNSUPPORTED_FORMAT);
        OK(g->Initialize(AUDCLNT_SHAREMODE_SHARED, AUDCLNT_STREAMFLAGS_RATEADJUST, 200000, 0, &other.Format, NULL));
        g->Release();
    }
    OK(c->Initialize(AUDCLNT_SHAREMODE_SHARED, AUDCLNT_STREAMFLAGS_EVENTCALLBACK, 200000, 0, mix, NULL));
    OK(c->SetEventHandle(event));
    OK(c->GetService(IID_IAudioRenderClient, (void **)&r));
    OK(c->GetService(IID_IAudioClock, (void **)&clock));
    UINT32 size, waiting;
    OK(c->GetBufferSize(&size));
    UINT64 done = 0, total = mix->nSamplesPerSec, position, frequency;
    BYTE *p;
    OK(r->GetBuffer(size, &p));
    for (UINT32 i = 0; i < size; i++, done++) for (int k = 0; k < mix->nChannels; k++) ((float *)p)[i * mix->nChannels + k] = (float)(0.25 * sin(2 * PI * 1000 * done / mix->nSamplesPerSec));
    OK(r->ReleaseBuffer(size, 0));
    OK(c->Start());
    DWORD began = GetTickCount();
    while (done < total) {
        if (WaitForSingleObject(event, 1000)) { fail("no event", __LINE__, 0); return; }
        OK(c->GetCurrentPadding(&waiting));
        UINT32 n = size - waiting;
        if (!n) continue;
        OK(r->GetBuffer(n, &p));
        for (UINT32 i = 0; i < n; i++, done++) for (int k = 0; k < mix->nChannels; k++) ((float *)p)[i * mix->nChannels + k] = (float)(0.25 * sin(2 * PI * 1000 * done / mix->nSamplesPerSec));
        OK(r->ReleaseBuffer(n, 0));
    }
    DWORD took = GetTickCount() - began;
    OK(clock->GetFrequency(&frequency));
    OK(clock->GetPosition(&position, NULL));
    printf("wasapi: buffer %u, %lu ms for one second, clock at %.3f s\n", size, took, (double)position / frequency);
    CHECK(took > 850 && took < 1150);
    CHECK((double)position / frequency > 0.85 && (double)position / frequency < 1.1);
    Sleep(60);
    OK(c->Stop());
    CoTaskMemFree(mix);
    CHECK(clock->Release() >= 0); r->Release(); CHECK(c->Release() == 0); CHECK(d->Release() == 0); CHECK(e->Release() == 0);
}
// A game that writes 10 ms each time it is told to and is 35 ms late four times, as SDL's sound thread does under load. The
// first times are heard; from then on the engine keeps enough in reserve.
static void late() {
    CoInitializeEx(NULL, COINIT_MULTITHREADED);
    IMMDeviceEnumerator *e; IMMDevice *d; IAudioClient *c; IAudioRenderClient *r; WAVEFORMATEX *mix;
    OK(CoCreateInstance(CLSID_MMDeviceEnumerator, NULL, CLSCTX_ALL, IID_IMMDeviceEnumerator, (void **)&e));
    OK(e->GetDefaultAudioEndpoint(eRender, eConsole, &d));
    OK(d->Activate(IID_IAudioClient, CLSCTX_ALL, NULL, (void **)&c));
    OK(c->GetMixFormat(&mix));
    HANDLE event = CreateEventW(NULL, FALSE, FALSE, NULL);
    OK(c->Initialize(AUDCLNT_SHAREMODE_SHARED, AUDCLNT_STREAMFLAGS_EVENTCALLBACK, 200000, 0, mix, NULL));
    OK(c->SetEventHandle(event));
    OK(c->GetService(IID_IAudioRenderClient, (void **)&r));
    UINT32 size, waiting, each = mix->nSamplesPerSec / 100;
    OK(c->GetBufferSize(&size));
    UINT64 done = 0, total = mix->nSamplesPerSec * 3;
    int stops = 0;
    OK(c->Start());
    while (done < total) {
        if (WaitForSingleObject(event, 1000)) { fail("no event", __LINE__, 0); return; }
        if (stops < 4 && done >= mix->nSamplesPerSec * (UINT64)(1 + stops) / 2) { stops++; Sleep(35); }
        OK(c->GetCurrentPadding(&waiting));
        CHECK(waiting <= size);
        if (waiting > each) continue;
        BYTE *p;
        OK(r->GetBuffer(each, &p));
        for (UINT32 i = 0; i < each; i++, done++) for (int k = 0; k < mix->nChannels; k++) ((float *)p)[i * mix->nChannels + k] = (float)(0.25 * sin(2 * PI * 1000 * done / mix->nSamplesPerSec));
        OK(r->ReleaseBuffer(each, 0));
    }
    Sleep(200);
    OK(c->Stop());
    r->Release(); c->Release(); d->Release(); e->Release();
}
// The Mac's own device, with silence only: it takes what it is given in time, its clock goes as the Mac's does, and what
// is written waits no longer than the program's buffer and one of the device's.
static void device() {
    CoInitializeEx(NULL, COINIT_MULTITHREADED);
    IMMDeviceEnumerator *e; IMMDevice *d; IAudioClient *c; IAudioRenderClient *r; WAVEFORMATEX *mix; IAudioClock *clock;
    OK(CoCreateInstance(CLSID_MMDeviceEnumerator, NULL, CLSCTX_ALL, IID_IMMDeviceEnumerator, (void **)&e));
    OK(e->GetDefaultAudioEndpoint(eRender, eConsole, &d));
    OK(d->Activate(IID_IAudioClient, CLSCTX_ALL, NULL, (void **)&c));
    OK(c->GetMixFormat(&mix));
    REFERENCE_TIME period, least, latency;
    OK(c->GetDevicePeriod(&period, &least));
    HANDLE event = CreateEventW(NULL, FALSE, FALSE, NULL);
    OK(c->Initialize(AUDCLNT_SHAREMODE_SHARED, AUDCLNT_STREAMFLAGS_EVENTCALLBACK, 0, 0, mix, NULL));
    OK(c->SetEventHandle(event));
    OK(c->GetService(IID_IAudioRenderClient, (void **)&r));
    OK(c->GetService(IID_IAudioClock, (void **)&clock));
    OK(c->GetStreamLatency(&latency));
    UINT32 size, waiting; BYTE *p; UINT64 frequency, position, at, first = 0, first_at = 0, written = 0;
    OK(c->GetBufferSize(&size));
    OK(clock->GetFrequency(&frequency));
    OK(r->GetBuffer(size, &p)); OK(r->ReleaseBuffer(size, AUDCLNT_BUFFERFLAGS_SILENT)); written = size;
    OK(c->Start());
    double most = 0, sum = 0; int n = 0, dry = 0;
    for (DWORD end = GetTickCount() + 3000; (int)(end - GetTickCount()) > 0;) {
        if (WaitForSingleObject(event, 1000)) { fail("no event", __LINE__, 0); return; }
        OK(c->GetCurrentPadding(&waiting));
        if (!waiting && n) dry++;
        if (size > waiting) { OK(r->GetBuffer(size - waiting, &p)); OK(r->ReleaseBuffer(size - waiting, AUDCLNT_BUFFERFLAGS_SILENT)); written += size - waiting; }
        OK(clock->GetPosition(&position, &at));
        // The first periods are the device's to get going.
        if (GetTickCount() - (end - 3000) < 500) continue;
        if (!first) { first = position; first_at = at; }
        double behind = (double)written / mix->nSamplesPerSec - (double)position / frequency;
        sum += behind; n++; if (behind > most) most = behind;
    }
    double rate = ((double)(position - first) / frequency) / ((at - first_at) / 1e7);
    printf("device: %lu Hz, period %.2f ms, buffer %.2f ms, latency %.2f ms; written ahead of what is heard: %.2f ms, at most %.2f; clock %.5f; %d of %d periods dry\n",
        mix->nSamplesPerSec, period / 1e4, 1e3 * size / mix->nSamplesPerSec, latency / 1e4, 1e3 * sum / n, 1e3 * most, rate, dry, n);
    CHECK(rate > 0.998 && rate < 1.002);
    CHECK(sum / n < (double)size / mix->nSamplesPerSec + latency / 1e7 + period / 1e7);
    OK(c->Stop());
    r->Release(); clock->Release(); c->Release(); d->Release(); e->Release();
}

static void capture() {
    CoInitializeEx(NULL, COINIT_MULTITHREADED);
    IMMDeviceEnumerator *e; IMMDevice *d; IAudioClient *c; IAudioCaptureClient *r; WAVEFORMATEX *mix;
    OK(CoCreateInstance(CLSID_MMDeviceEnumerator, NULL, CLSCTX_ALL, IID_IMMDeviceEnumerator, (void **)&e));
    OK(e->GetDefaultAudioEndpoint(eCapture, eConsole, &d));
    OK(d->Activate(IID_IAudioClient, CLSCTX_ALL, NULL, (void **)&c));
    OK(c->GetMixFormat(&mix));
    OK(c->Initialize(AUDCLNT_SHAREMODE_SHARED, 0, 1000000, 0, mix, NULL));
    OK(c->GetService(IID_IAudioCaptureClient, (void **)&r));
    OK(c->Start());
    int crossings = 0, frames = 0;
    float last = 0;
    while (frames < (int)mix->nSamplesPerSec / 2) {
        UINT32 n; DWORD flags; BYTE *p;
        Sleep(10);
        OK(r->GetNextPacketSize(&n));
        while (n) {
            OK(r->GetBuffer(&p, &n, &flags, NULL, NULL));
            for (UINT32 i = 0; i < n; i++) { float v = ((float *)p)[i * mix->nChannels]; if (last < 0 && v >= 0) crossings++; last = v; }
            frames += n;
            OK(r->ReleaseBuffer(n));
            OK(r->GetNextPacketSize(&n));
        }
    }
    double hz = crossings / ((double)frames / mix->nSamplesPerSec);
    printf("capture: %d frames, %.0f Hz\n", frames, hz);
    CHECK(hz > 430 && hz < 450);
    c->Stop();
}

struct Callback : IXAudio2VoiceCallback {
    int starts = 0, ends = 0, passes = 0, streams = 0; void *last = NULL; HANDLE over = CreateEventW(NULL, FALSE, FALSE, NULL);
    void STDMETHODCALLTYPE OnVoiceProcessingPassStart(UINT32) override { passes++; }
    void STDMETHODCALLTYPE OnVoiceProcessingPassEnd() override {}
    void STDMETHODCALLTYPE OnStreamEnd() override { streams++; SetEvent(over); }
    void STDMETHODCALLTYPE OnBufferStart(void *) override { starts++; }
    void STDMETHODCALLTYPE OnBufferEnd(void *c) override { ends++; last = c; }
    void STDMETHODCALLTYPE OnLoopEnd(void *) override {}
    void STDMETHODCALLTYPE OnVoiceError(void *, HRESULT) override {}
};
static void xaudio2() {
    IXAudio2 *x; IXAudio2MasteringVoice *m; IXAudio2SourceVoice *s; IXAudio2SubmixVoice *sub;
    OK(XAudio2Create(&x, 0, XAUDIO2_DEFAULT_PROCESSOR));
    OK(x->CreateMasteringVoice(&m));
    XAUDIO2_VOICE_DETAILS details;
    m->GetVoiceDetails(&details);
    printf("xaudio2: %u channels, %u Hz\n", details.InputChannels, details.InputSampleRate);
    OK(x->CreateSubmixVoice(&sub, 2, 48000));
    XAUDIO2_SEND_DESCRIPTOR to = { 0, sub };
    XAUDIO2_VOICE_SENDS sends = { 1, &to };
    WAVEFORMATEX f = pcm(1, 22050, 16);
    Callback c;
    OK(x->CreateSourceVoice(&s, &f, 0, 2.0f, &c, &sends));
    short *data = tone(22050, 1000, 0.5, 22050, 1);
    // The second half first says where it is, then the whole goes out as two buffers.
    XAUDIO2_BUFFER b = {};
    b.pAudioData = (BYTE *)data; b.AudioBytes = 22050; b.pContext = (void *)1;
    OK(s->SubmitSourceBuffer(&b));
    b.pAudioData = (BYTE *)data + 22050; b.pContext = (void *)2; b.Flags = XAUDIO2_END_OF_STREAM;
    OK(s->SubmitSourceBuffer(&b));
    OK(s->SetVolume(0.5f));
    float got; s->GetVolume(&got); CHECK(got == 0.5f);
    XAUDIO2_VOICE_STATE state;
    s->GetState(&state); CHECK(state.BuffersQueued == 2 && state.SamplesPlayed == 0);
    OK(s->Start());
    CHECK(WaitForSingleObject(c.over, 3000) == 0);
    s->GetState(&state); CHECK(state.BuffersQueued == 0);
    printf("xaudio2: %d starts, %d ends, %d passes, %d stream ends\n", c.starts, c.ends, c.passes, c.streams);
    CHECK(c.starts == 2 && c.ends == 2 && c.streams == 1 && c.passes > 90 && c.last == (void *)2);
    Sleep(60);
    s->DestroyVoice(); sub->DestroyVoice(); m->DestroyVoice();
    CHECK(x->Release() == 0);

    // X3DAudio: a sound at the right goes to the right.
    X3DAUDIO_HANDLE h;
    HMODULE dll = LoadLibraryA("xaudio2_9.dll");    // mingw's header gives these two C++ names
    auto initialize = (HRESULT (*)(UINT32, float, BYTE *))(void *)GetProcAddress(dll, "X3DAudioInitialize");
    auto calculate = (void (*)(const BYTE *, const X3DAUDIO_LISTENER *, const X3DAUDIO_EMITTER *, UINT32, X3DAUDIO_DSP_SETTINGS *))(void *)GetProcAddress(dll, "X3DAudioCalculate");
    initialize(SPEAKER_STEREO, X3DAUDIO_SPEED_OF_SOUND, h);
    X3DAUDIO_LISTENER l = {}; X3DAUDIO_EMITTER em = {}; X3DAUDIO_DSP_SETTINGS d = {};
    l.OrientFront.z = 1; l.OrientTop.y = 1;
    em.OrientFront.z = 1; em.OrientTop.y = 1; em.Position.x = 4; em.ChannelCount = 1; em.CurveDistanceScaler = 1; em.DopplerScaler = 1; em.Velocity.x = -34.35f;
    float matrix[2]; d.pMatrixCoefficients = matrix; d.SrcChannelCount = 1; d.DstChannelCount = 2;
    calculate(h, &l, &em, X3DAUDIO_CALCULATE_MATRIX | X3DAUDIO_CALCULATE_DOPPLER, &d);
    printf("x3daudio: %.3f %.3f, distance %.1f, doppler %.3f\n", matrix[0], matrix[1], d.EmitterToListenerDistance, d.DopplerFactor);
    CHECK(matrix[0] < 0.01f && fabs(matrix[1] - 0.25f) < 0.01f && fabs(d.DopplerFactor - 1.111f) < 0.01f);
}
// A voice that asks for no conversion, as Wwise's does, into a mix of another rate: it's as long and as high as it should be.
static void unconverted() {
    IXAudio2 *x; IXAudio2MasteringVoice *m; IXAudio2SourceVoice *s;
    OK(XAudio2Create(&x, 0, XAUDIO2_DEFAULT_PROCESSOR));
    OK(x->CreateMasteringVoice(&m, 2, 44100));
    WAVEFORMATEX f = pcm(2, 48000, 16);
    Callback c;
    OK(x->CreateSourceVoice(&s, &f, XAUDIO2_VOICE_NOSRC | XAUDIO2_VOICE_NOPITCH, 1.0f, &c));
    XAUDIO2_BUFFER b = {};
    b.pAudioData = (BYTE *)tone(48000, 1000, 0.25, 48000, 2); b.AudioBytes = 48000 * 4; b.Flags = XAUDIO2_END_OF_STREAM;
    OK(s->SubmitSourceBuffer(&b));
    OK(s->Start());
    CHECK(WaitForSingleObject(c.over, 3000) == 0);
    Sleep(60);
    x->Release();
}
// 2.7 by COM, whose interface has three methods more at its begin.
struct Old2 : IUnknown {
    virtual HRESULT STDMETHODCALLTYPE GetDeviceCount(UINT32 *) = 0;
    virtual HRESULT STDMETHODCALLTYPE GetDeviceDetails(UINT32, void *) = 0;
    virtual HRESULT STDMETHODCALLTYPE Initialize(UINT32, UINT32) = 0;
    virtual HRESULT STDMETHODCALLTYPE RegisterForCallbacks(IXAudio2EngineCallback *) = 0;
    virtual void STDMETHODCALLTYPE UnregisterForCallbacks(IXAudio2EngineCallback *) = 0;
    virtual HRESULT STDMETHODCALLTYPE CreateSourceVoice(IXAudio2SourceVoice **, const WAVEFORMATEX *, UINT32, float, IXAudio2VoiceCallback *, const XAUDIO2_VOICE_SENDS *, const XAUDIO2_EFFECT_CHAIN *) = 0;
    virtual HRESULT STDMETHODCALLTYPE CreateSubmixVoice(IXAudio2SubmixVoice **, UINT32, UINT32, UINT32, UINT32, const XAUDIO2_VOICE_SENDS *, const XAUDIO2_EFFECT_CHAIN *) = 0;
    virtual HRESULT STDMETHODCALLTYPE CreateMasteringVoice(IXAudio2MasteringVoice **, UINT32, UINT32, UINT32, UINT32, const XAUDIO2_EFFECT_CHAIN *) = 0;
};
static void xaudio27() {
    CoInitializeEx(NULL, COINIT_MULTITHREADED);
    static const GUID clsid = { 0x5a508685, 0xa254, 0x4fba, { 0x9b, 0x82, 0x9a, 0x24, 0xb0, 0x03, 0x06, 0xaf } }, iid = { 0x8bcf1f58, 0x9fe7, 0x4583, { 0x8a, 0xc6, 0xe2, 0xad, 0xc4, 0x65, 0xc8, 0xbb } };
    Old2 *x; IXAudio2MasteringVoice *m; IXAudio2SourceVoice *s; UINT32 n = 0;
    OK(CoCreateInstance(clsid, NULL, CLSCTX_INPROC_SERVER, iid, (void **)&x));
    OK(x->Initialize(0, 1));
    OK(x->GetDeviceCount(&n)); CHECK(n >= 1);
    OK(x->CreateMasteringVoice(&m, 0, 0, 0, 0, NULL));
    WAVEFORMATEX f = pcm(1, 44100, 16);
    OK(x->CreateSourceVoice(&s, &f, 0, 2.0f, NULL, NULL, NULL));
    XAUDIO2_BUFFER b = {};
    // A hundredth of a second, a hundred times; half as fast again, so that 1000 Hz comes of 667.
    b.pAudioData = (BYTE *)tone(44100, 2000 / 3.0, 0.25, 6615, 1); b.AudioBytes = 6615 * 2; b.LoopCount = 9;
    OK(s->SubmitSourceBuffer(&b));
    OK(s->SetFrequencyRatio(1.5f));
    OK(s->Start());
    Sleep(1100);
    XAUDIO2_VOICE_STATE state = {};
    ((void (STDMETHODCALLTYPE *)(void *, XAUDIO2_VOICE_STATE *))(*(void ***)s)[25])(s, &state);
    printf("xaudio2.7: %llu samples played\n", (unsigned long long)state.SamplesPlayed);
    CHECK(state.SamplesPlayed == 66150);
    m->DestroyVoice(); // refused, as a voice still sends to it
    s->DestroyVoice(); m->DestroyVoice(); x->Release();
}

static void dsound() {
    IDirectSound8 *d; IDirectSoundBuffer *b, *copy; IDirectSoundNotify *notify; IDirectSoundBuffer8 *b8;
    OK(DirectSoundCreate8(NULL, &d, NULL));
    OK(d->SetCooperativeLevel(GetDesktopWindow(), DSSCL_PRIORITY));
    WAVEFORMATEX f = pcm(2, 44100, 16);
    DSBUFFERDESC desc = { sizeof desc, DSBCAPS_GLOBALFOCUS | DSBCAPS_CTRLVOLUME | DSBCAPS_CTRLFREQUENCY | DSBCAPS_CTRLPOSITIONNOTIFY | DSBCAPS_GETCURRENTPOSITION2, 17640, 0, &f, {} };
    OK(d->CreateSoundBuffer(&desc, &b, NULL));
    OK(b->QueryInterface(IID_IDirectSoundBuffer8, (void **)&b8)); b8->Release();
    OK(b->QueryInterface(IID_IDirectSoundNotify, (void **)&notify));
    // A ring of 100 ms in two halves, each written again as it has been played.
    HANDLE events[2] = { CreateEventW(NULL, FALSE, FALSE, NULL), CreateEventW(NULL, FALSE, FALSE, NULL) };
    DSBPOSITIONNOTIFY at[2] = { { 8820, events[0] }, { 0, events[1] } };
    OK(notify->SetNotificationPositions(2, at));
    short *data = tone(44100, 1000, 0.5, 44100 * 2, 2);
    void *p, *q; DWORD n, k;
    OK(b->Lock(0, 0, &p, &n, &q, &k, DSBLOCK_ENTIREBUFFER)); CHECK(n == 17640 && k == 0);
    memcpy(p, data, n);
    OK(b->Unlock(p, n, q, k));
    OK(b->SetVolume(-602));
    OK(b->Play(0, 0, DSBPLAY_LOOPING));
    DWORD began = GetTickCount(), play, write, before = 0; int backwards = 0;
    for (int half = 2; half < 22; half++) {
        if (WaitForSingleObject(events[half & 1], 1000)) { fail("no notification", __LINE__, half); break; }
        OK(b->GetCurrentPosition(&play, &write));
        if ((play + 17640 - (half & 1 ? 0 : 8820)) % 17640 > 8820) backwards++;
        OK(b->Lock((half & 1) * 8820, 8820, &p, &n, &q, &k, 0));
        memcpy(p, (char *)data + half * 8820, 8820);
        OK(b->Unlock(p, n, q, k));
    }
    (void)before;
    printf("dsound: %lu ms for 20 halves of 50 ms, %d cursors out of place\n", GetTickCount() - began, backwards);
    CHECK(GetTickCount() - began > 900 && GetTickCount() - began < 1150 && backwards == 0);
    OK(b->Stop());
    DWORD status;
    OK(b->GetStatus(&status)); CHECK(status == 0);
    // One that isn't looped ends by itself.
    OK(d->DuplicateSoundBuffer(b, &copy));
    OK(copy->SetVolume(-10000));
    OK(copy->Play(0, 0, 0));
    OK(copy->GetStatus(&status)); CHECK(status == DSBSTATUS_PLAYING);
    Sleep(250);
    OK(copy->GetStatus(&status)); CHECK(status == 0);
    copy->Release(); notify->Release(); CHECK(b->Release() == 0); CHECK(d->Release() == 0);
}

static int wave_done, wave_opened, wave_closed;
static void CALLBACK wave_proc(HWAVEOUT, UINT m, DWORD_PTR context, DWORD_PTR, DWORD_PTR) { if (context != 77) return; if (m == WOM_DONE) wave_done++; if (m == WOM_OPEN) wave_opened++; if (m == WOM_CLOSE) wave_closed++; }
static void waveout() {
    HWAVEOUT h; WAVEFORMATEX f = pcm(1, 11025, 16); WAVEHDR w[4] = {}; WAVEOUTCAPSW caps;
    CHECK(waveOutGetNumDevs() >= 1);
    ZERO(waveOutGetDevCapsW(0, &caps, sizeof caps));
    printf("wave: %ls\n", caps.szPname);
    ZERO(waveOutOpen(&h, WAVE_MAPPER, &f, (DWORD_PTR)wave_proc, 77, CALLBACK_FUNCTION));
    short *data = tone(11025, 1000, 0.25, 11025, 1);
    for (int i = 0; i < 4; i++) { w[i].lpData = (char *)(data + i * 2756); w[i].dwBufferLength = 2756 * 2; ZERO(waveOutPrepareHeader(h, &w[i], sizeof w[i])); ZERO(waveOutWrite(h, &w[i], sizeof w[i])); }
    CHECK(waveOutClose(h) == WAVERR_STILLPLAYING);
    DWORD began = GetTickCount();
    while (wave_done < 4 && GetTickCount() - began < 3000) Sleep(5);
    printf("wave: %d blocks in %lu ms\n", wave_done, GetTickCount() - began);
    CHECK(wave_done == 4 && GetTickCount() - began > 900 && GetTickCount() - began < 1200 && w[3].dwFlags & WHDR_DONE);
    MMTIME t = { TIME_BYTES, {} };
    ZERO(waveOutGetPosition(h, &t, sizeof t)); CHECK(t.wType == TIME_BYTES && t.u.cb == 2756 * 8);
    for (int i = 0; i < 4; i++) ZERO(waveOutUnprepareHeader(h, &w[i], sizeof w[i]));
    ZERO(waveOutReset(h));
    ZERO(waveOutClose(h));
    CHECK(wave_opened == 1 && wave_closed == 1);
}
static int ticks; static void CALLBACK tick(UINT, UINT, DWORD_PTR u, DWORD_PTR, DWORD_PTR) { if (u == 5) ticks++; }
static void timers() {
    DWORD a = timeGetTime(), b = GetTickCount();
    UINT id = timeSetEvent(10, 1, tick, 5, TIME_PERIODIC | TIME_KILL_SYNCHRONOUS);
    CHECK(id != 0);
    Sleep(500);
    ZERO(timeKillEvent(id));
    int n = ticks;
    Sleep(50);
    printf("timers: %d ticks of 10 ms in 500 ms\n", n);
    CHECK(n >= 45 && n <= 52 && ticks == n);
    CHECK(abs((int)(timeGetTime() - a) - (int)(GetTickCount() - b)) < 20);
}
static void midi() {
    HMIDIOUT h;
    CHECK(midiOutGetNumDevs() == 1);
    ZERO(midiOutOpen(&h, MIDI_MAPPER, 0, 0, CALLBACK_NULL));
    ZERO(midiOutShortMsg(h, 0xC0 | 80 << 8));       // a square wave
    ZERO(midiOutShortMsg(h, 0x90 | 69 << 8 | 127 << 16));
    Sleep(800);
    ZERO(midiOutShortMsg(h, 0x80 | 69 << 8));
    Sleep(200);
    ZERO(midiOutClose(h));
}
// A WAV file by mmio, then read back, then played by PlaySound and by MCI.
static void files() {
    WAVEFORMATEX f = pcm(1, 22050, 16);
    short *data = tone(22050, 1000, 0.25, 11025, 1);
    static char name[] = "tone.wav";
    HMMIO m = mmioOpenA(name, NULL, MMIO_CREATE | MMIO_WRITE | MMIO_ALLOCBUF);
    CHECK(m != NULL);
    MMCKINFO riff = {}, c = {};
    riff.fccType = mmioFOURCC('W', 'A', 'V', 'E');
    ZERO(mmioCreateChunk(m, &riff, MMIO_CREATERIFF));
    c.ckid = mmioFOURCC('f', 'm', 't', ' ');
    ZERO(mmioCreateChunk(m, &c, 0));
    CHECK(mmioWrite(m, (char *)&f, 16) == 16);
    ZERO(mmioAscend(m, &c, 0));
    c.ckid = mmioFOURCC('d', 'a', 't', 'a');
    ZERO(mmioCreateChunk(m, &c, 0));
    CHECK(mmioWrite(m, (char *)data, 22050) == 22050);
    ZERO(mmioAscend(m, &c, 0));
    ZERO(mmioAscend(m, &riff, 0));
    ZERO(mmioClose(m, 0));
    m = mmioOpenA(name, NULL, MMIO_READ | MMIO_ALLOCBUF);
    CHECK(m != NULL);
    memset(&riff, 0, sizeof riff);
    riff.fccType = mmioFOURCC('W', 'A', 'V', 'E');
    ZERO(mmioDescend(m, &riff, NULL, MMIO_FINDRIFF));
    CHECK(riff.cksize == 22050 + 36);
    c.ckid = mmioFOURCC('d', 'a', 't', 'a');
    ZERO(mmioDescend(m, &c, &riff, MMIO_FINDCHUNK));
    CHECK(c.cksize == 22050);
    // As the SDK's samples read: straight from the buffer.
    MMIOINFO info;
    ZERO(mmioGetInfo(m, &info, 0));
    int same = 0;
    for (DWORD i = 0; i < c.cksize; i++) {
        if (info.pchNext == info.pchEndRead) { ZERO(mmioAdvance(m, &info, MMIO_READ)); if (info.pchNext == info.pchEndRead) break; }
        same += *info.pchNext++ == ((char *)data)[i];
    }
    ZERO(mmioSetInfo(m, &info, 0));
    CHECK(same == 22050);
    ZERO(mmioClose(m, 0));
    DWORD began = GetTickCount();
    CHECK(PlaySoundA(name, NULL, SND_FILENAME | SND_SYNC | SND_NODEFAULT));
    DWORD took = GetTickCount() - began;
    printf("files: PlaySound took %lu ms for 500\n", took);
    CHECK(took > 450 && took < 800);
    char answer[64];
    ZERO(mciSendStringA("open tone.wav type waveaudio alias t", answer, 64, NULL));
    ZERO(mciSendStringA("status t length", answer, 64, NULL));
    CHECK(!strcmp(answer, "500"));
    ZERO(mciSendStringA("play t wait", NULL, 0, NULL));
    ZERO(mciSendStringA("status t mode", answer, 64, NULL));
    CHECK(!strcmp(answer, "stopped"));
    ZERO(mciSendStringA("close t", NULL, 0, NULL));
    CHECK(mciSendStringA("play t", NULL, 0, NULL) == MCIERR_INVALID_DEVICE_NAME);
}

// An effect of the program's own, which halves the sound where it is.
struct Half : IXAPO {
    LONG references = 1; int locked = 0, passes = 0; UINT32 channels = 0;
    STDMETHODIMP QueryInterface(REFIID iid, void **out) override { if (iid == __uuidof(IXAPO) || iid == IID_IUnknown) { *out = this; AddRef(); return S_OK; } *out = NULL; return E_NOINTERFACE; }
    STDMETHODIMP_(ULONG) AddRef() override { return InterlockedIncrement(&references); }
    STDMETHODIMP_(ULONG) Release() override { return InterlockedDecrement(&references); }
    STDMETHODIMP GetRegistrationProperties(XAPO_REGISTRATION_PROPERTIES **out) override {
        auto *p = (XAPO_REGISTRATION_PROPERTIES *)CoTaskMemAlloc(sizeof(XAPO_REGISTRATION_PROPERTIES));
        memset(p, 0, sizeof *p);
        p->MajorVersion = 1;
        p->Flags = XAPO_FLAG_CHANNELS_MUST_MATCH | XAPO_FLAG_FRAMERATE_MUST_MATCH | XAPO_FLAG_BITSPERSAMPLE_MUST_MATCH | XAPO_FLAG_BUFFERCOUNT_MUST_MATCH | XAPO_FLAG_INPLACE_SUPPORTED;
        p->MinInputBufferCount = p->MaxInputBufferCount = p->MinOutputBufferCount = p->MaxOutputBufferCount = 1;
        *out = p;
        return S_OK;
    }
    STDMETHODIMP IsInputFormatSupported(const WAVEFORMATEX *, const WAVEFORMATEX *, WAVEFORMATEX **) override { return S_OK; }
    STDMETHODIMP IsOutputFormatSupported(const WAVEFORMATEX *, const WAVEFORMATEX *, WAVEFORMATEX **) override { return S_OK; }
    STDMETHODIMP Initialize(const void *, UINT32) override { return S_OK; }
    STDMETHODIMP_(void) Reset() override {}
    STDMETHODIMP LockForProcess(UINT32 ins, const XAPO_LOCKFORPROCESS_BUFFER_PARAMETERS *in, UINT32 outs, const XAPO_LOCKFORPROCESS_BUFFER_PARAMETERS *out) override {
        CHECK(ins == 1 && outs == 1 && in->MaxFrameCount == out->MaxFrameCount && in->MaxFrameCount && in->pFormat->nSamplesPerSec == 48000);
        channels = in->pFormat->nChannels; locked++;
        return S_OK;
    }
    STDMETHODIMP_(void) UnlockForProcess() override { locked--; }
    STDMETHODIMP_(void) Process(UINT32, const XAPO_PROCESS_BUFFER_PARAMETERS *in, UINT32, XAPO_PROCESS_BUFFER_PARAMETERS *out, WINBOOL on) override {
        const float *from = (const float *)in->pBuffer; float *to = (float *)out->pBuffer;
        for (UINT32 i = 0; i < in->ValidFrameCount * channels; i++) to[i] = on ? from[i] / 2 : from[i];
        out->ValidFrameCount = in->ValidFrameCount;
        out->BufferFlags = in->BufferFlags;
        passes++;
    }
    STDMETHODIMP_(UINT32) CalcInputFrames(UINT32 n) override { return n; }
    STDMETHODIMP_(UINT32) CalcOutputFrames(UINT32 n) override { return n; }
};
#pragma pack(push, 1)
struct Levels { float *peak, *rms; UINT32 channels; };      // XAUDIO2FX_VOLUMEMETER_LEVELS
#pragma pack(pop)
// A tone at a half, through a submix voice with the program's own effect and a volume meter.
static void effects() {
    CoInitializeEx(NULL, COINIT_MULTITHREADED);
    IXAudio2 *x; IXAudio2MasteringVoice *master; IXAudio2SubmixVoice *mix; IXAudio2SourceVoice *voice; IUnknown *meter;
    OK(XAudio2Create(&x, 0, XAUDIO2_DEFAULT_PROCESSOR));
    OK(x->CreateMasteringVoice(&master, 2, 48000));
    static Half half;
    OK(CreateAudioVolumeMeter(&meter));
    XAUDIO2_EFFECT_DESCRIPTOR each[2] = { { &half, TRUE, 2 }, { meter, TRUE, 2 } };
    XAUDIO2_EFFECT_CHAIN chain = { 2, each };
    OK(x->CreateSubmixVoice(&mix, 2, 48000, 0, 0, NULL, &chain));
    XAUDIO2_SEND_DESCRIPTOR send = { 0, mix };
    XAUDIO2_VOICE_SENDS sends = { 1, &send };
    WAVEFORMATEX f = pcm(2, 48000, 16);
    OK(x->CreateSourceVoice(&voice, &f, 0, 2, NULL, &sends));
    XAUDIO2_BUFFER b = {};
    b.Flags = XAUDIO2_END_OF_STREAM;
    b.AudioBytes = 24000 * 4;
    b.pAudioData = (const BYTE *)tone(48000, 1000, 0.5, 24000, 2);
    b.pContext = &b;
    OK(voice->SubmitSourceBuffer(&b));
    OK(voice->Start());
    Sleep(250);
    XAUDIO2_VOICE_STATE state;
    voice->GetState(&state);
    CHECK(state.pCurrentBufferContext == &b && state.BuffersQueued == 1 && state.SamplesPlayed > 0);
    float peak[2] = {}, rms[2] = {};
    Levels levels = { peak, rms, 2 };
    OK(mix->GetEffectParameters(1, &levels, sizeof levels));
    printf("effects: peak %.3f %.3f, rms %.3f, %d passes\n", peak[0], peak[1], rms[0], half.passes);
    CHECK(fabs(peak[0] - 0.25) < 0.01 && fabs(peak[1] - 0.25) < 0.01 && fabs(rms[0] - 0.177) < 0.01 && half.locked == 1);
    WINBOOL on = FALSE;
    mix->GetEffectState(0, &on);
    CHECK(on);
    Sleep(400);
    voice->DestroyVoice(); mix->DestroyVoice(); master->DestroyVoice(); x->Release(); meter->Release();
    CHECK(half.locked == 0 && half.references == 1);
}

static int listed;
static BOOL CALLBACK list_a(GUID *g, const char *name, const char *module, void *context) { if (context == &listed && name[0] && module && (listed || !g)) listed++; return TRUE; }
static BOOL CALLBACK list_w(GUID *g, const WCHAR *name, const WCHAR *module, void *context) { if (context == &listed && name[0] && module && (listed || !g)) listed++; return TRUE; }
struct Volume : IAudioEndpointVolumeCallback {
    int calls = 0; float level = 0; UINT channels = 0;
    STDMETHODIMP QueryInterface(REFIID, void **out) override { *out = this; return S_OK; }
    STDMETHODIMP_(ULONG) AddRef() override { return 1; }
    STDMETHODIMP_(ULONG) Release() override { return 1; }
    STDMETHODIMP OnNotify(AUDIO_VOLUME_NOTIFICATION_DATA *d) override { calls++; level = d->fMasterVolume; channels = d->nChannels; return S_OK; }
};
// An I/O procedure of the program's: its file is memory.
static char file[1000]; static LONG file_at, file_size; static int file_calls;
static LRESULT CALLBACK io(LPSTR p, UINT m, LPARAM a, LPARAM b) {
    MMIOINFO *i = (MMIOINFO *)p;
    file_calls++;
    if (i->adwInfo[0] != 0x1234) return -1;
    if (m == MMIOM_READ) { LONG n = (LONG)b < file_size - file_at ? (LONG)b : file_size - file_at; memcpy((void *)a, file + file_at, n); file_at += n; i->lDiskOffset += n; return n; }
    if (m == MMIOM_WRITE || m == MMIOM_WRITEFLUSH) { memcpy(file + file_at, (void *)a, b); file_at += (LONG)b; if (file_at > file_size) file_size = file_at; i->lDiskOffset += (LONG)b; return b; }
    if (m == MMIOM_SEEK) { file_at = (LONG)(b == SEEK_SET ? a : b == SEEK_CUR ? file_at + a : file_size + a); i->lDiskOffset = file_at; return file_at; }
    return 0;
}
// What the parts before this one leave out.
static void more() {
    CoInitializeEx(NULL, COINIT_MULTITHREADED);
    IMMDeviceEnumerator *e; IMMDevice *d; IPropertyStore *store;
    OK(CoCreateInstance(CLSID_MMDeviceEnumerator, NULL, CLSCTX_ALL, IID_IMMDeviceEnumerator, (void **)&e));
    OK(e->GetDefaultAudioEndpoint(eRender, eConsole, &d));
    WCHAR *id = NULL;
    OK(d->GetId(&id));
    CHECK(id && id[0]);
    CoTaskMemFree(id);
    OK(d->OpenPropertyStore(STGM_READ, &store));
    PROPVARIANT v;
    memset(&v, 0, sizeof v);
    OK(store->GetValue(PKEY_Device_FriendlyName, &v));
    CHECK(v.vt == VT_LPWSTR && v.pwszVal[0]);
    PropVariantClear(&v);
    OK(store->GetValue(PKEY_AudioEngine_DeviceFormat, &v));
    CHECK(v.vt == VT_BLOB && v.blob.cbSize >= 18 && ((WAVEFORMATEX *)v.blob.pBlobData)->nChannels >= 1);
    PropVariantClear(&v);
    IAudioEndpointVolume *volume;
    static Volume heard;
    OK(d->Activate(__uuidof(IAudioEndpointVolume), CLSCTX_ALL, NULL, (void **)&volume));
    float was;
    OK(volume->GetMasterVolumeLevelScalar(&was));
    OK(volume->RegisterControlChangeNotify(&heard));
    OK(volume->SetMasterVolumeLevelScalar(0.5f, NULL));
    Sleep(100);
    OK(volume->SetMasterVolumeLevelScalar(was, NULL));
    OK(volume->UnregisterControlChangeNotify(&heard));
    printf("more: %d volume changes, %u channels\n", heard.calls, heard.channels);
    CHECK(heard.calls >= 1 && heard.channels >= 1);

    OK(DirectSoundEnumerateA(list_a, &listed)); CHECK(listed >= 2); listed = 0;
    OK(DirectSoundEnumerateW(list_w, &listed)); CHECK(listed >= 2); listed = 0;
    OK(DirectSoundCaptureEnumerateA(list_a, &listed)); CHECK(listed >= 2);
    IDirectSoundCapture *capture; IDirectSoundCaptureBuffer *ring; void *at, *other; DWORD n, rest;
    WAVEFORMATEX f = pcm(1, 48000, 16);
    DSCBUFFERDESC cd = { sizeof cd, 0, 48000, 0, &f, 0, NULL };
    OK(DirectSoundCaptureCreate(NULL, &capture, NULL));
    OK(capture->CreateCaptureBuffer(&cd, &ring, NULL));
    OK(ring->Start(DSCBSTART_LOOPING));
    Sleep(300);
    OK(ring->Stop());
    OK(ring->Lock(0, 9600, &at, &n, &other, &rest, 0));
    int loud = 0;
    for (DWORD i = 0; i < n / 2; i++) loud += abs(((short *)at)[i]) > 100;
    CHECK(n == 9600 && !other && loud > 100);
    OK(ring->Unlock(at, n, other, rest));
    ring->Release(); capture->Release();

    HWAVEIN in; static short sound[4800]; WAVEHDR h = {};
    ZERO(waveInOpen(&in, WAVE_MAPPER, &f, 0, 5, CALLBACK_NULL));
    h.lpData = (char *)sound; h.dwBufferLength = sizeof sound; h.dwUser = 9;
    ZERO(waveInPrepareHeader(in, &h, sizeof h));
    ZERO(waveInAddBuffer(in, &h, sizeof h));
    ZERO(waveInStart(in));
    for (int i = 0; i < 100 && !(h.dwFlags & WHDR_DONE); i++) Sleep(10);
    CHECK(h.dwFlags & WHDR_DONE && h.dwBytesRecorded == sizeof sound && h.dwUser == 9);
    ZERO(waveInReset(in));
    ZERO(waveInUnprepareHeader(in, &h, sizeof h));
    ZERO(waveInClose(in));

    HMIXER mixer; MIXERLINEA line = {}; MIXERCONTROLA controls[8]; MIXERLINECONTROLSA lc = {}; MIXERCONTROLDETAILS md = {}; MIXERCONTROLDETAILS_UNSIGNED level[2] = {};
    ZERO(mixerOpen(&mixer, 0, 0, 0, 0));
    line.cbStruct = sizeof line; line.dwComponentType = MIXERLINE_COMPONENTTYPE_DST_SPEAKERS;
    ZERO(mixerGetLineInfoA((HMIXEROBJ)mixer, &line, MIXER_GETLINEINFOF_COMPONENTTYPE));
    CHECK(line.szName[0] && line.cChannels >= 1 && line.Target.szPname[0]);
    lc.cbStruct = sizeof lc; lc.dwLineID = line.dwLineID; lc.dwControlType = MIXERCONTROL_CONTROLTYPE_VOLUME; lc.cControls = 1; lc.cbmxctrl = sizeof controls[0]; lc.pamxctrl = controls;
    ZERO(mixerGetLineControlsA((HMIXEROBJ)mixer, &lc, MIXER_GETLINECONTROLSF_ONEBYTYPE));
    CHECK(controls[0].Bounds.dwMaximum == 65535);
    md.cbStruct = sizeof md; md.dwControlID = controls[0].dwControlID; md.cChannels = 1; md.cbDetails = sizeof level[0]; md.paDetails = level;
    ZERO(mixerGetControlDetailsA((HMIXEROBJ)mixer, &md, MIXER_GETCONTROLDETAILSF_VALUE));
    CHECK(level[0].dwValue <= 65535);
    ZERO(mixerClose(mixer));

    MMIOINFO info = {};
    info.pIOProc = io; info.adwInfo[0] = 0x1234;
    HMMIO m = mmioOpenA(NULL, &info, MMIO_CREATE | MMIO_READWRITE | MMIO_ALLOCBUF);
    CHECK(m != NULL);
    if (m) {
        MMCKINFO riff = {}; char back[12];
        riff.fccType = mmioFOURCC('T', 'E', 'S', 'T');
        ZERO(mmioCreateChunk(m, &riff, MMIO_CREATERIFF));
        CHECK(mmioWrite(m, "twelve chars", 12) == 12);
        ZERO(mmioAscend(m, &riff, 0));
        ZERO(mmioFlush(m, 0));
        CHECK(file_size == 24 && !memcmp(file, "RIFF\x10\0\0\0TESTtwelve chars", 24));
        CHECK(mmioSeek(m, 12, SEEK_SET) == 12 && mmioRead(m, back, 12) == 12 && !memcmp(back, "twelve chars", 12));
        ZERO(mmioClose(m, 0));
        CHECK(file_calls > 2);
    }

    HMIDIOUT out; MIDIHDR mh = {}; char reset[] = "\xF0\x7E\x7F\x09\x01\xF7";
    ZERO(midiOutOpen(&out, MIDI_MAPPER, 0, 0, CALLBACK_NULL));
    mh.lpData = reset; mh.dwBufferLength = 6;
    ZERO(midiOutPrepareHeader(out, &mh, sizeof mh));
    ZERO(midiOutLongMsg(out, &mh, sizeof mh));
    for (int i = 0; i < 100 && !(mh.dwFlags & MHDR_DONE); i++) Sleep(10);
    CHECK(mh.dwFlags & MHDR_DONE);
    ZERO(midiOutUnprepareHeader(out, &mh, sizeof mh));
    ZERO(midiOutClose(out));
    HMIDISTRM stream; UINT which = 0; DWORD notes[] = { 0, 0, 0x403C90, 48, 0, 0x003C80 }; MIDIHDR sh = {};
    ZERO(midiStreamOpen(&stream, &which, 1, 0, 0, CALLBACK_NULL));
    sh.lpData = (char *)notes; sh.dwBufferLength = sh.dwBytesRecorded = sizeof notes;
    ZERO(midiOutPrepareHeader((HMIDIOUT)stream, &sh, sizeof sh));
    ZERO(midiStreamOut(stream, &sh, sizeof sh));
    ZERO(midiStreamRestart(stream));
    for (int i = 0; i < 200 && !(sh.dwFlags & MHDR_DONE); i++) Sleep(10);
    CHECK(sh.dwFlags & MHDR_DONE);
    ZERO(midiOutUnprepareHeader((HMIDIOUT)stream, &sh, sizeof sh));
    ZERO(midiStreamClose(stream));

    // The commands of MCI as messages, with a file that this makes.
    HMMIO w = mmioOpenA((char *)"more.wav", NULL, MMIO_CREATE | MMIO_WRITE);
    MMCKINFO riff = {}, c = {};
    WAVEFORMATEX wf = pcm(1, 22050, 16);
    riff.fccType = mmioFOURCC('W', 'A', 'V', 'E'); mmioCreateChunk(w, &riff, MMIO_CREATERIFF);
    c.ckid = mmioFOURCC('f', 'm', 't', ' '); mmioCreateChunk(w, &c, 0); mmioWrite(w, (char *)&wf, 16); mmioAscend(w, &c, 0);
    c.ckid = mmioFOURCC('d', 'a', 't', 'a'); mmioCreateChunk(w, &c, 0); mmioWrite(w, (char *)tone(22050, 500, 0.1, 4410, 1), 8820); mmioAscend(w, &c, 0);
    mmioAscend(w, &riff, 0); mmioClose(w, 0);
    MCI_OPEN_PARMSA open = {}; MCI_STATUS_PARMS status = {}; MCI_PLAY_PARMS play = {}; MCI_SET_PARMS set = {}; MCI_GETDEVCAPS_PARMS caps = {};
    open.lpstrDeviceType = "waveaudio"; open.lpstrElementName = "more.wav";
    ZERO(mciSendCommandA(0, MCI_OPEN, MCI_OPEN_TYPE | MCI_OPEN_ELEMENT, (DWORD_PTR)&open));
    CHECK(open.wDeviceID != 0);
    set.dwTimeFormat = MCI_FORMAT_MILLISECONDS;
    ZERO(mciSendCommandA(open.wDeviceID, MCI_SET, MCI_SET_TIME_FORMAT, (DWORD_PTR)&set));
    status.dwItem = MCI_STATUS_LENGTH;
    ZERO(mciSendCommandA(open.wDeviceID, MCI_STATUS, MCI_STATUS_ITEM, (DWORD_PTR)&status));
    CHECK(status.dwReturn == 200);
    caps.dwItem = MCI_GETDEVCAPS_CAN_PLAY;
    ZERO(mciSendCommandA(open.wDeviceID, MCI_GETDEVCAPS, MCI_GETDEVCAPS_ITEM, (DWORD_PTR)&caps));
    CHECK(caps.dwReturn);
    HWND window = CreateWindowA("STATIC", "", 0, 0, 0, 0, 0, HWND_MESSAGE, NULL, NULL, NULL);
    play.dwCallback = (DWORD_PTR)window; play.dwFrom = 100;
    ZERO(mciSendCommandA(open.wDeviceID, MCI_PLAY, MCI_NOTIFY | MCI_FROM, (DWORD_PTR)&play));
    MSG msg = {};
    for (int i = 0; i < 100 && msg.message != MM_MCINOTIFY; i++) if (!PeekMessageA(&msg, window, MM_MCINOTIFY, MM_MCINOTIFY, PM_REMOVE)) Sleep(10);
    CHECK(msg.message == MM_MCINOTIFY && msg.wParam == MCI_NOTIFY_SUCCESSFUL && (MCIDEVICEID)msg.lParam == open.wDeviceID);
    ZERO(mciSendCommandA(open.wDeviceID, MCI_CLOSE, 0, 0));
    store->Release(); volume->Release(); d->Release(); e->Release();
}

// waveOutReset while the engine gives blocks back, from four devices at once: neither may wait for the other for ever.
static LONG resets_now;
static DWORD WINAPI resetting(void *) {
    HWAVEOUT h; WAVEFORMATEX f = pcm(1, 22050, 16); static short none[64];
    if (waveOutOpen(&h, WAVE_MAPPER, &f, 0, 0, CALLBACK_NULL)) return 1;
    for (int n = 0; n < 1500; n++) {
        WAVEHDR w[8] = {};
        for (auto &b : w) { b.lpData = (char *)none; b.dwBufferLength = sizeof none; waveOutPrepareHeader(h, &b, sizeof b); waveOutWrite(h, &b, sizeof b); }
        if (n % 3 == 0) { waveOutPause(h); waveOutRestart(h); }
        if (n % 5 == 0) Sleep(1);
        waveOutReset(h);
        for (auto &b : w) if (!(b.dwFlags & WHDR_DONE) || waveOutUnprepareHeader(h, &b, sizeof b)) return 2;
        InterlockedIncrement(&resets_now);
    }
    return waveOutClose(h);
}
static void resets() {
    HANDLE t[4]; DWORD began = GetTickCount();
    for (auto &h : t) h = CreateThread(nullptr, 0, resetting, nullptr, 0, nullptr);
    if (WaitForMultipleObjects(4, t, TRUE, 30000) == WAIT_TIMEOUT) { printf("resets: stuck after %ld\n", resets_now); fflush(stdout); TerminateProcess(GetCurrentProcess(), 1); }
    for (HANDLE h : t) { DWORD c = 9; GetExitCodeThread(h, &c); ZERO(c); CloseHandle(h); }
    printf("resets: %ld in %lu ms\n", resets_now, GetTickCount() - began);
    CHECK(resets_now == 6000);
}
int main(int count, char **names) {
    static const struct { const char *name; void (*run)(); } all[] = { { "wasapi", wasapi }, { "spatial", spatial }, { "late", late }, { "device", device }, { "capture", capture }, { "xaudio2", xaudio2 }, { "xaudio27", xaudio27 }, { "unconverted", unconverted }, { "dsound", dsound }, { "waveout", waveout }, { "resets", resets }, { "timers", timers }, { "midi", midi }, { "files", files }, { "effects", effects }, { "more", more } };
    for (int i = 1; i < count; i++) for (auto &t : all) if (!strcmp(names[i], t.name)) { t.run(); printf("%s: done\n", t.name); }
    return failures != 0;
}
