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

static void wasapi() {
    CoInitializeEx(NULL, COINIT_MULTITHREADED);
    IMMDeviceEnumerator *e; IMMDevice *d; IAudioClient *c; IAudioRenderClient *r; WAVEFORMATEX *mix; IAudioClock *clock;
    OK(CoCreateInstance(CLSID_MMDeviceEnumerator, NULL, CLSCTX_ALL, IID_IMMDeviceEnumerator, (void **)&e));
    OK(e->GetDefaultAudioEndpoint(eRender, eConsole, &d));
    OK(d->Activate(IID_IAudioClient, CLSCTX_ALL, NULL, (void **)&c));
    OK(c->GetMixFormat(&mix));
    CHECK(mix->wFormatTag == WAVE_FORMAT_EXTENSIBLE && mix->wBitsPerSample == 32);
    HANDLE event = CreateEventW(NULL, FALSE, FALSE, NULL);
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

int main(int count, char **names) {
    static const struct { const char *name; void (*run)(); } all[] = { { "wasapi", wasapi }, { "device", device }, { "capture", capture }, { "xaudio2", xaudio2 }, { "xaudio27", xaudio27 }, { "dsound", dsound }, { "waveout", waveout }, { "timers", timers }, { "midi", midi }, { "files", files } };
    for (int i = 1; i < count; i++) for (auto &t : all) if (!strcmp(names[i], t.name)) { t.run(); printf("%s: done\n", t.name); }
    return failures != 0;
}
