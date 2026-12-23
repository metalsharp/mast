// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// The second program of tests/audio/run.sh: XAudio2 2.0 to 2.6, DirectSound's effects, MIDI input, and MCI's recorder
// and its devices that aren't there. As program.cpp, it runs the test that its first argument names.
#define INITGUID
#include <windows.h>
#include <mmsystem.h>
#include <mmreg.h>
#include <dsound.h>
#include <xaudio2.h>
#include <xapo.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

static int failures;
static void fail(const char *what, long line, long r) { printf("line %ld: %s: 0x%08lx\n", line, what, (unsigned long)r); fflush(stdout); failures++; }
#define OK(call) do { HRESULT r_ = (call); if (FAILED(r_)) { fail(#call, __LINE__, r_); return; } } while (0)
#define ZERO(call) do { long r_ = (long)(call); if (r_) { fail(#call, __LINE__, r_); return; } } while (0)
#define CHECK(what) do { if (!(what)) fail(#what, __LINE__, 0); } while (0)
#define IS(call, value) do { long r_ = (long)(call); if (r_ != (long)(value)) fail(#call, __LINE__, r_); } while (0)

static const double PI = 3.14159265358979;
static WAVEFORMATEX pcm(int channels, int rate, int bits) { WAVEFORMATEX f = { 1, (WORD)channels, (DWORD)rate, (DWORD)(rate * channels * bits / 8), (WORD)(channels * bits / 8), (WORD)bits, 0 }; return f; }
static short *tone(int rate, double hz, double level, int frames, int channels) {
    short *s = (short *)malloc(frames * channels * 2);
    for (int i = 0; i < frames; i++) for (int c = 0; c < channels; c++) s[i * channels + c] = (short)lrint(32767 * level * sin(2 * PI * hz * i / rate));
    return s;
}

// XAudio2 before 2.8: made by COM, with three methods more at the interface's begin. Until 2.3 a voice's sends are a list
// of voices, and its table has no filters for them.

struct OldVoice {
    virtual void STDMETHODCALLTYPE GetVoiceDetails(void *) = 0;
    virtual HRESULT STDMETHODCALLTYPE SetOutputVoices(const void *) = 0;
    virtual HRESULT STDMETHODCALLTYPE SetEffectChain(const void *) = 0;
    virtual HRESULT STDMETHODCALLTYPE EnableEffect(UINT32, UINT32) = 0;
    virtual HRESULT STDMETHODCALLTYPE DisableEffect(UINT32, UINT32) = 0;
    virtual void STDMETHODCALLTYPE GetEffectState(UINT32, BOOL *) = 0;
    virtual HRESULT STDMETHODCALLTYPE SetEffectParameters(UINT32, const void *, UINT32, UINT32) = 0;
    virtual HRESULT STDMETHODCALLTYPE GetEffectParameters(UINT32, void *, UINT32) = 0;
    virtual HRESULT STDMETHODCALLTYPE SetFilterParameters(const void *, UINT32) = 0;
    virtual void STDMETHODCALLTYPE GetFilterParameters(void *) = 0;
    virtual HRESULT STDMETHODCALLTYPE SetVolume(float, UINT32) = 0;
    virtual void STDMETHODCALLTYPE GetVolume(float *) = 0;
    virtual HRESULT STDMETHODCALLTYPE SetChannelVolumes(UINT32, const float *, UINT32) = 0;
    virtual void STDMETHODCALLTYPE GetChannelVolumes(UINT32, float *) = 0;
    virtual HRESULT STDMETHODCALLTYPE SetOutputMatrix(OldVoice *, UINT32, UINT32, const float *, UINT32) = 0;
    virtual void STDMETHODCALLTYPE GetOutputMatrix(OldVoice *, UINT32, UINT32, float *) = 0;
    virtual void STDMETHODCALLTYPE DestroyVoice() = 0;
    // A source voice's.
    virtual HRESULT STDMETHODCALLTYPE Start(UINT32, UINT32) = 0;
    virtual HRESULT STDMETHODCALLTYPE Stop(UINT32, UINT32) = 0;
    virtual HRESULT STDMETHODCALLTYPE SubmitSourceBuffer(const XAUDIO2_BUFFER *, const void *) = 0;
    virtual HRESULT STDMETHODCALLTYPE FlushSourceBuffers() = 0;
    virtual HRESULT STDMETHODCALLTYPE Discontinuity() = 0;
    virtual HRESULT STDMETHODCALLTYPE ExitLoop(UINT32) = 0;
    virtual void STDMETHODCALLTYPE GetState(XAUDIO2_VOICE_STATE *) = 0;
    virtual HRESULT STDMETHODCALLTYPE SetFrequencyRatio(float, UINT32) = 0;
    virtual void STDMETHODCALLTYPE GetFrequencyRatio(float *) = 0;
};
template <class Voice> struct Old : IUnknown {
    virtual HRESULT STDMETHODCALLTYPE GetDeviceCount(UINT32 *) = 0;
    virtual HRESULT STDMETHODCALLTYPE GetDeviceDetails(UINT32, void *) = 0;
    virtual HRESULT STDMETHODCALLTYPE Initialize(UINT32, UINT32) = 0;
    virtual HRESULT STDMETHODCALLTYPE RegisterForCallbacks(void *) = 0;
    virtual void STDMETHODCALLTYPE UnregisterForCallbacks(void *) = 0;
    virtual HRESULT STDMETHODCALLTYPE CreateSourceVoice(Voice **, const WAVEFORMATEX *, UINT32, float, void *, const void *, const void *) = 0;
    virtual HRESULT STDMETHODCALLTYPE CreateSubmixVoice(Voice **, UINT32, UINT32, UINT32, UINT32, const void *, const void *) = 0;
    virtual HRESULT STDMETHODCALLTYPE CreateMasteringVoice(Voice **, UINT32, UINT32, UINT32, UINT32, const void *) = 0;
    virtual HRESULT STDMETHODCALLTYPE StartEngine() = 0;
    virtual void STDMETHODCALLTYPE StopEngine() = 0;
    virtual HRESULT STDMETHODCALLTYPE CommitChanges(UINT32) = 0;
    virtual void STDMETHODCALLTYPE GetPerformanceData(void *) = 0;
    virtual void STDMETHODCALLTYPE SetDebugConfiguration(const void *, void *) = 0;
};
static int starts, ends, passes, bad_context;
struct Calls20 {        // 2.0's first callback has no argument
    virtual void STDMETHODCALLTYPE OnVoiceProcessingPassStart() { passes++; }
    virtual void STDMETHODCALLTYPE OnVoiceProcessingPassEnd() {}
    virtual void STDMETHODCALLTYPE OnStreamEnd() {}
    virtual void STDMETHODCALLTYPE OnBufferStart(void *c) { starts++; if (c != &starts) bad_context++; }
    virtual void STDMETHODCALLTYPE OnBufferEnd(void *c) { ends++; if (c != &starts) bad_context++; }
    virtual void STDMETHODCALLTYPE OnLoopEnd(void *) {}
    virtual void STDMETHODCALLTYPE OnVoiceError(void *, HRESULT) {}
};
struct Calls21 {
    virtual void STDMETHODCALLTYPE OnVoiceProcessingPassStart(UINT32) { passes++; }
    virtual void STDMETHODCALLTYPE OnVoiceProcessingPassEnd() {}
    virtual void STDMETHODCALLTYPE OnStreamEnd() {}
    virtual void STDMETHODCALLTYPE OnBufferStart(void *c) { starts++; if (c != &starts) bad_context++; }
    virtual void STDMETHODCALLTYPE OnBufferEnd(void *c) { ends++; if (c != &starts) bad_context++; }
    virtual void STDMETHODCALLTYPE OnLoopEnd(void *) {}
    virtual void STDMETHODCALLTYPE OnVoiceError(void *, HRESULT) {}
};
static const GUID old_xaudio = { 0x8bcf1f58, 0x9fe7, 0x4583, { 0x8a, 0xc6, 0xe2, 0xad, 0xc4, 0x65, 0xc8, 0xbb } }, old_apo = { 0xa90bc001, 0xe897, 0xe897, { 0x55, 0xe4, 0x9e, 0x47, 0, 0, 0, 0 } };
// An effect as the older SDK's have it, by the IID of then: it doubles the sound.
struct Twice : IXAPO {
    LONG references = 1; int locked = 0; UINT32 channels = 0;
    STDMETHODIMP QueryInterface(REFIID iid, void **out) override { if (iid == old_apo || iid == IID_IUnknown) { *out = this; AddRef(); return S_OK; } *out = NULL; return E_NOINTERFACE; }
    STDMETHODIMP_(ULONG) AddRef() override { return InterlockedIncrement(&references); }
    STDMETHODIMP_(ULONG) Release() override { return InterlockedDecrement(&references); }
    STDMETHODIMP GetRegistrationProperties(XAPO_REGISTRATION_PROPERTIES **out) override {
        auto *p = (XAPO_REGISTRATION_PROPERTIES *)CoTaskMemAlloc(sizeof(XAPO_REGISTRATION_PROPERTIES));
        memset(p, 0, sizeof *p);
        p->Flags = XAPO_FLAG_INPLACE_SUPPORTED;
        p->MinInputBufferCount = p->MaxInputBufferCount = p->MinOutputBufferCount = p->MaxOutputBufferCount = 1;
        *out = p;
        return S_OK;
    }
    STDMETHODIMP IsInputFormatSupported(const WAVEFORMATEX *, const WAVEFORMATEX *, WAVEFORMATEX **) override { return S_OK; }
    STDMETHODIMP IsOutputFormatSupported(const WAVEFORMATEX *, const WAVEFORMATEX *, WAVEFORMATEX **) override { return S_OK; }
    STDMETHODIMP Initialize(const void *, UINT32) override { return S_OK; }
    STDMETHODIMP_(void) Reset() override {}
    STDMETHODIMP LockForProcess(UINT32, const XAPO_LOCKFORPROCESS_BUFFER_PARAMETERS *in, UINT32, const XAPO_LOCKFORPROCESS_BUFFER_PARAMETERS *) override { channels = in->pFormat->nChannels; locked++; return S_OK; }
    STDMETHODIMP_(void) UnlockForProcess() override { locked--; }
    STDMETHODIMP_(void) Process(UINT32, const XAPO_PROCESS_BUFFER_PARAMETERS *in, UINT32, XAPO_PROCESS_BUFFER_PARAMETERS *out, WINBOOL on) override {
        const float *from = (const float *)in->pBuffer; float *to = (float *)out->pBuffer;
        for (UINT32 i = 0; i < in->ValidFrameCount * channels; i++) to[i] = on ? from[i] * 2 : from[i];
        out->ValidFrameCount = in->ValidFrameCount;
        out->BufferFlags = in->BufferFlags;
    }
    STDMETHODIMP_(UINT32) CalcInputFrames(UINT32 n) override { return n; }
    STDMETHODIMP_(UINT32) CalcOutputFrames(UINT32 n) override { return n; }
};
#pragma pack(push, 1)
struct OldSends { UINT32 count; OldVoice **voices; };
#pragma pack(pop)
// A tone at an eighth goes through a submix voice whose effect doubles it: a quarter, for one second.
static void old_xaudio2(const GUID &clsid, int version) {
    CoInitializeEx(NULL, COINIT_MULTITHREADED);
    static Twice twice;
    static Calls20 calls20; static Calls21 calls21;
    XAUDIO2_EFFECT_DESCRIPTOR each = { &twice, TRUE, 2 };
    XAUDIO2_EFFECT_CHAIN chain = { 1, &each };
    WAVEFORMATEX f = pcm(2, 48000, 16);
    XAUDIO2_BUFFER b = {};
    b.Flags = XAUDIO2_END_OF_STREAM; b.pAudioData = (BYTE *)tone(48000, 1000, 0.125, 48000, 2); b.AudioBytes = 48000 * 4; b.pContext = &starts;
    Old<OldVoice> *x; OldVoice *master, *mix, *voice; UINT32 n = 0;
    void *calls = version ? (void *)&calls21 : (void *)&calls20;
    OK(CoCreateInstance(clsid, NULL, CLSCTX_INPROC_SERVER, old_xaudio, (void **)&x));
    OK(x->Initialize(0, 1));
    OK(x->GetDeviceCount(&n)); CHECK(n >= 1);
    OK(x->CreateMasteringVoice(&master, 2, 48000, 0, 0, NULL));
    OK(x->CreateSubmixVoice(&mix, 2, 48000, 0, 0, NULL, &chain));
    CHECK(twice.locked == 1);
    XAUDIO2_SEND_DESCRIPTOR send = { 0, (IXAudio2Voice *)mix };
    XAUDIO2_VOICE_SENDS later = { 1, &send };
    OldSends sends = { 1, &mix };
    const void *to = version <= 3 ? (const void *)&sends : &later;
    OK(x->CreateSourceVoice(&voice, &f, 0, 2.0f, calls, to, NULL));
    float levels[4] = { 9, 9, 9, 9 };
    XAUDIO2_VOICE_STATE state = {};
    if (version <= 3) {
        voice->GetOutputMatrix(mix, 2, 2, levels); CHECK(levels[0] == 1 && levels[1] == 0 && levels[3] == 1);
        IS(voice->SetOutputMatrix(master, 2, 2, levels, 0), 0x88960001);    // it doesn't send there
        OK(voice->SetOutputVoices(&sends));
        OK(voice->SubmitSourceBuffer(&b, NULL));
        OK(voice->Start(0, 0));
        Sleep(1100);
        voice->GetState(&state);
    } else {
        // From 2.4 on, two methods for a send's filter are before the volume's.
        auto *v = (IXAudio2SourceVoice *)voice;
        v->GetOutputMatrix((IXAudio2Voice *)mix, 2, 2, levels); CHECK(levels[0] == 1 && levels[1] == 0 && levels[3] == 1);
        OK(v->SubmitSourceBuffer(&b));
        OK(v->Start());
        Sleep(1100);
        ((void (STDMETHODCALLTYPE *)(void *, XAUDIO2_VOICE_STATE *))(*(void ***)v)[25])(v, &state);
    }
    UINT32 data[20]; memset(data, 0x77, sizeof data);
    x->GetPerformanceData(data);
    CHECK(data[version <= 2 ? 15 : 16] == 0x77777777 && data[10] == 1);     // as long as it was; one source voice
    printf("2.%d: %llu left, %d starts, %d ends, %d passes\n", version, (unsigned long long)state.SamplesPlayed, starts, ends, passes);
    CHECK(state.BuffersQueued == 0 && starts == 1 && ends == 1 && passes >= 100 && !bad_context);
    if (version <= 3) { voice->DestroyVoice(); mix->DestroyVoice(); master->DestroyVoice(); }
    else { ((IXAudio2Voice *)voice)->DestroyVoice(); ((IXAudio2Voice *)mix)->DestroyVoice(); ((IXAudio2Voice *)master)->DestroyVoice(); }
    CHECK(x->Release() == 0);
    CHECK(twice.locked == 0 && twice.references == 1);
}
static void xaudio20() { old_xaudio2({ 0xfac23f48, 0x31f5, 0x45a8, { 0xb4, 0x9b, 0x52, 0x25, 0xd6, 0x14, 0x01, 0xaa } }, 0); }
static void xaudio23() { old_xaudio2({ 0x4c5e637a, 0x16c7, 0x4de3, { 0x9c, 0x46, 0x5e, 0xd2, 0x21, 0x81, 0x96, 0x2d } }, 3); }
static void xaudio26() { old_xaudio2({ 0x3eda9b49, 0x2085, 0x498b, { 0x9b, 0xb2, 0x39, 0xa6, 0x77, 0x84, 0x93, 0xde } }, 6); }

// DirectSound's effects. Each plays the same buffer: a tone on the left for half a second, and half a second of silence.

static IDirectSound8 *sound; static IDirectSoundBuffer8 *buffer;
static bool make_buffer(DWORD more) {
    WAVEFORMATEX f = pcm(2, 48000, 16);
    DSBUFFERDESC desc = { sizeof desc, DSBCAPS_GLOBALFOCUS | DSBCAPS_CTRLFX | more, 48000 * 4, 0, &f, {} };
    IDirectSoundBuffer *b; void *p; DWORD n;
    if (FAILED(DirectSoundCreate8(NULL, &sound, NULL)) || FAILED(sound->SetCooperativeLevel(GetDesktopWindow(), DSSCL_PRIORITY)) || FAILED(sound->CreateSoundBuffer(&desc, &b, NULL))
        || FAILED(b->QueryInterface(IID_IDirectSoundBuffer8, (void **)&buffer)) || FAILED(b->Lock(0, 0, &p, &n, NULL, NULL, DSBLOCK_ENTIREBUFFER))) { fail("no buffer", __LINE__, 0); return false; }
    b->Release();
    memset(p, 0, n);
    for (int i = 0; i < 24000; i++) ((short *)p)[2 * i] = (short)lrint(32767 * 0.25 * sin(2 * PI * 1000 * i / 48000));
    buffer->Unlock(p, n, NULL, 0);
    return true;
}
// One effect, whose parameters are given as they must read back.
template <class I, class P> static void effect(const GUID &id, const GUID &iid, const P &first, const P &wanted, const P &bad) {
    if (!make_buffer(0)) return;
    DSEFFECTDESC d = { sizeof d, 0, id, 0, 0 };
    DWORD result = 77;
    I *fx; P p;
    OK(buffer->SetFX(1, &d, &result)); CHECK(result == DSFXR_LOCSOFTWARE);
    OK(buffer->GetObjectInPath(id, 0, iid, (void **)&fx));
    OK(fx->GetAllParameters(&p)); CHECK(!memcmp(&p, &first, sizeof p));
    IS(fx->SetAllParameters(&bad), E_INVALIDARG);
    OK(fx->SetAllParameters(&wanted));
    OK(fx->GetAllParameters(&p)); CHECK(!memcmp(&p, &wanted, sizeof p));
    OK(buffer->Play(0, 0, 0));
    Sleep(1150);
    DWORD status; OK(buffer->GetStatus(&status)); CHECK(status == 0);
    CHECK(buffer->Release() == 0);
    CHECK(fx->Release() == 0);      // it outlived the buffer
    CHECK(sound->Release() == 0);
}
static void gargle() { effect<IDirectSoundFXGargle, DSFXGargle>(GUID_DSFX_STANDARD_GARGLE, IID_IDirectSoundFXGargle, { 20, DSFXGARGLE_WAVE_TRIANGLE }, { 20, DSFXGARGLE_WAVE_SQUARE }, { 1001, 0 }); }
static void chorus() { effect<IDirectSoundFXChorus, DSFXChorus>(GUID_DSFX_STANDARD_CHORUS, IID_IDirectSoundFXChorus, { 50, 10, 25, 1.1f, DSFXCHORUS_WAVE_SIN, 16, DSFXCHORUS_PHASE_90 }, { 50, 0, 0, 1, DSFXCHORUS_WAVE_SIN, 0.5f, 2 }, { 50, 0, 0, 1, 1, 20.5f, 2 }); }
static void flanger() { effect<IDirectSoundFXFlanger, DSFXFlanger>(GUID_DSFX_STANDARD_FLANGER, IID_IDirectSoundFXFlanger, { 50, 100, -50, 0.25f, DSFXFLANGER_WAVE_SIN, 2, DSFXFLANGER_PHASE_ZERO }, { 50, 100, 0, 2, DSFXFLANGER_WAVE_TRIANGLE, 0.5f, 2 }, { 50, 100, 0, 2, 0, 4.5f, 2 }); }
static void echo() { effect<IDirectSoundFXEcho, DSFXEcho>(GUID_DSFX_STANDARD_ECHO, IID_IDirectSoundFXEcho, { 50, 50, 500, 500, 0 }, { 50, 50, 250, 250, 1 }, { 50, 101, 250, 250, 1 }); }
static void distortion() { effect<IDirectSoundFXDistortion, DSFXDistortion>(GUID_DSFX_STANDARD_DISTORTION, IID_IDirectSoundFXDistortion, { -18, 15, 2400, 2400, 8000 }, { 0, 90, 3000, 300, 8000 }, { 1, 90, 3000, 300, 8000 }); }
static void compressor() { effect<IDirectSoundFXCompressor, DSFXCompressor>(GUID_DSFX_STANDARD_COMPRESSOR, IID_IDirectSoundFXCompressor, { 0, 10, 200, -20, 3, 4 }, { 0, 0.05f, 1000, -20, 100, 2 }, { 0, 0.05f, 1000, 1, 100, 2 }); }
static void equalizer() { effect<IDirectSoundFXParamEq, DSFXParamEq>(GUID_DSFX_STANDARD_PARAMEQ, IID_IDirectSoundFXParamEq, { 8000, 12, 0 }, { 1000, 12, -6.0206f }, { 1000, 12, -16 }); }
static void room() { effect<IDirectSoundFXI3DL2Reverb, DSFXI3DL2Reverb>(GUID_DSFX_STANDARD_I3DL2REVERB, IID_IDirectSoundFXI3DL2Reverb, { -1000, -100, 0, 1.49f, 0.83f, -2602, 0.007f, 200, 0.011f, 100, 100, 5000 }, { -300, -100, 0, 1, 0.83f, -1000, 0.007f, 200, 0.011f, 100, 100, 5000 }, { 1, -100, 0, 1, 0.83f, -1000, 0.007f, 200, 0.011f, 100, 100, 5000 }); }
static void waves() { effect<IDirectSoundFXWavesReverb, DSFXWavesReverb>(GUID_DSFX_WAVES_REVERB, IID_IDirectSoundFXWavesReverb, { 0, 0, 1000, 0.001f }, { -3, 0, 1000, 0.5f }, { 1, 0, 1000, 0.5f }); }
// What SetFX and its like refuse, several effects at once, and both directions with one call.
static void setfx() {
    if (!make_buffer(0)) return;
    static const GUID none = { 1, 2, 3, { 4 } };
    DSEFFECTDESC d[3] = { { sizeof *d, 0, GUID_DSFX_STANDARD_ECHO, 0, 0 }, { sizeof *d, 0, GUID_DSFX_STANDARD_PARAMEQ, 0, 0 }, { sizeof *d, DSFX_LOCSOFTWARE, GUID_DSFX_STANDARD_ECHO, 0, 0 } };
    DWORD r[3] = { 77, 77, 77 }, n; void *p; IUnknown *a, *b;
    OK(buffer->SetFX(3, d, r)); CHECK(r[0] == DSFXR_LOCSOFTWARE && r[1] == DSFXR_LOCSOFTWARE && r[2] == DSFXR_LOCSOFTWARE);
    OK(buffer->GetObjectInPath(GUID_DSFX_STANDARD_ECHO, 1, IID_IUnknown, (void **)&a));
    OK(buffer->GetObjectInPath(GUID_All_Objects, 2, IID_IUnknown, (void **)&b));
    CHECK(a == b); a->Release(); b->Release();
    IS(buffer->GetObjectInPath(GUID_DSFX_STANDARD_ECHO, 2, IID_IUnknown, (void **)&a), DSERR_OBJECTNOTFOUND); CHECK(!a);
    IS(buffer->GetObjectInPath(GUID_DSFX_STANDARD_ECHO, 0, IID_IDirectSoundFXGargle, (void **)&a), E_NOINTERFACE);
    r[0] = r[1] = r[2] = 77;
    OK(buffer->AcquireResources(0, 3, r)); CHECK(r[0] == DSFXR_LOCSOFTWARE && r[2] == DSFXR_LOCSOFTWARE);
    // One that isn't known: none is made, and those of before stay.
    d[1].guidDSFXClass = none;
    CHECK(FAILED(buffer->SetFX(3, d, r))); CHECK(r[0] == DSFXR_PRESENT && r[1] == DSFXR_UNKNOWN && r[2] == DSFXR_PRESENT);
    OK(buffer->GetObjectInPath(GUID_DSFX_STANDARD_PARAMEQ, 0, IID_IUnknown, (void **)&a)); a->Release();
    IDirectSoundFXI3DL2Reverb *reverb; DWORD preset; LONG quality; DSFXI3DL2Reverb v;
    d[0].guidDSFXClass = GUID_DSFX_STANDARD_I3DL2REVERB;
    OK(buffer->SetFX(1, d, NULL));
    OK(buffer->GetObjectInPath(GUID_All_Objects, 0, IID_IDirectSoundFXI3DL2Reverb, (void **)&reverb));
    OK(reverb->SetPreset(DSFX_I3DL2_ENVIRONMENT_PRESET_CAVE)); OK(reverb->GetPreset(&preset)); CHECK(preset == DSFX_I3DL2_ENVIRONMENT_PRESET_CAVE);
    OK(reverb->GetAllParameters(&v)); CHECK(v.lRoomHF == 0 && v.flDecayTime == 2.91f && v.flDecayHFRatio == 1.3f);
    IS(reverb->SetPreset(DSFX_I3DL2_ENVIRONMENT_PRESET_PLATE + 1), E_INVALIDARG);
    OK(reverb->SetQuality(3)); OK(reverb->GetQuality(&quality)); CHECK(quality == 3); IS(reverb->SetQuality(4), E_INVALIDARG);
    reverb->Release();
    // Not while it is locked or plays.
    OK(buffer->Lock(0, 400, &p, &n, NULL, NULL, 0)); IS(buffer->SetFX(0, NULL, NULL), DSERR_INVALIDCALL); OK(buffer->Unlock(p, n, NULL, 0));
    OK(buffer->Play(0, 0, DSBPLAY_LOOPING)); IS(buffer->SetFX(0, NULL, NULL), DSERR_INVALIDCALL);
    Sleep(50);
    OK(buffer->Stop()); OK(buffer->SetFX(0, NULL, NULL));
    IS(buffer->GetObjectInPath(GUID_All_Objects, 0, IID_IUnknown, (void **)&a), DSERR_OBJECTNOTFOUND);
    WAVEFORMATEX f = pcm(2, 48000, 16);
    DSBUFFERDESC small = { sizeof small, DSBCAPS_GLOBALFOCUS | DSBCAPS_CTRLFX, 4800 * 4, 0, &f, {} };
    IDirectSoundBuffer *plain; IDirectSoundBuffer8 *plain8;
    IS(sound->CreateSoundBuffer(&small, &plain, NULL), DSERR_BUFFERTOOSMALL);
    small.dwFlags = DSBCAPS_GLOBALFOCUS;
    OK(sound->CreateSoundBuffer(&small, &plain, NULL));
    OK(plain->QueryInterface(IID_IDirectSoundBuffer8, (void **)&plain8));
    IS(plain8->SetFX(1, d, r), DSERR_CONTROLUNAVAIL);
    plain8->Release(); plain->Release();
    CHECK(buffer->Release() == 0); CHECK(sound->Release() == 0);
    // Playing and recording by one object.
    IDirectSoundFullDuplex *both; IDirectSoundCaptureBuffer8 *recorder; IDirectSoundBuffer8 *player; IDirectSoundCapture *capture;
    DSCBUFFERDESC in = { sizeof in, 0, 48000 * 4, 0, &f, 0, NULL };
    small.dwFlags = DSBCAPS_GLOBALFOCUS;
    OK(DirectSoundFullDuplexCreate(NULL, NULL, &in, &small, GetDesktopWindow(), DSSCL_PRIORITY, &both, &recorder, &player, NULL));
    OK(both->QueryInterface(IID_IDirectSoundCapture, (void **)&capture)); capture->Release();
    OK(both->QueryInterface(IID_IDirectSound8, (void **)&sound)); sound->Release();
    OK(recorder->Start(DSCBSTART_LOOPING));
    Sleep(100);
    OK(recorder->GetCurrentPosition(&n, NULL)); CHECK(n > 0);
    OK(recorder->Stop());
    recorder->Release(); player->Release(); CHECK(both->Release() == 0);
}

// MIDI input, from the source that run.sh made: short messages, long ones into the program's buffers, and what is refused.
struct Heard { DWORD message; DWORD_PTR a, b; };
static Heard heard[32]; static volatile LONG heard_count;
static void CALLBACK midi_proc(HMIDIIN, UINT m, DWORD_PTR context, DWORD_PTR a, DWORD_PTR b) { if (context == 99 && heard_count < 32) { heard[heard_count] = { m, a, b }; InterlockedIncrement(&heard_count); } }
static void touch(const char *name) { CloseHandle(CreateFileA(name, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, 0, NULL)); }
static void midiin() {
    HMIDIIN h; MIDIINCAPSW caps; HMIDIOUT out; UINT id = 9; char text[128];
    if (midiInGetNumDevs() != 1) { fail("midiInGetNumDevs", __LINE__, midiInGetNumDevs()); return; }
    ZERO(midiInGetDevCapsW(0, &caps, sizeof caps)); CHECK(!wcsncmp(caps.szPname, L"mast.test", 9));
    IS(midiInGetDevCapsW(1, &caps, sizeof caps), MMSYSERR_BADDEVICEID);
    IS(midiInOpen(&h, 1, 0, 0, CALLBACK_NULL), MMSYSERR_BADDEVICEID);
    ZERO(midiInOpen(&h, 0, (DWORD_PTR)midi_proc, 99, CALLBACK_FUNCTION));
    ZERO(midiInGetID(h, &id)); CHECK(id == 0);
    static char data[3][8]; MIDIHDR b[3] = {};
    for (int i = 0; i < 3; i++) { b[i].lpData = data[i]; b[i].dwBufferLength = 8; }
    IS(midiInAddBuffer(h, &b[0], sizeof b[0]), MIDIERR_UNPREPARED);
    for (int i = 0; i < 3; i++) { ZERO(midiInPrepareHeader(h, &b[i], sizeof b[i])); ZERO(midiInAddBuffer(h, &b[i], sizeof b[i])); }
    IS(midiInAddBuffer(h, &b[0], sizeof b[0]), MIDIERR_STILLPLAYING); IS(midiInUnprepareHeader(h, &b[0], sizeof b[0]), MIDIERR_STILLPLAYING); IS(midiInClose(h), MIDIERR_STILLPLAYING);
    ZERO(midiOutOpen(&out, MIDI_MAPPER, 0, 0, CALLBACK_NULL));
    ZERO(midiConnect((HMIDI)h, out, NULL)); IS(midiConnect((HMIDI)h, out, NULL), MIDIERR_NOTREADY);
    ZERO(midiInStart(h));
    touch("go");
    for (int i = 0; i < 500 && heard_count < 8; i++) Sleep(10);
    ZERO(midiInStop(h));
    static const Heard want[] = { { MIM_OPEN, 0 }, { MIM_DATA, 0x643C90 }, { MIM_DATA, 0x403C80 }, { MIM_DATA, 0x5C1 }, { MIM_DATA, 0xFA }, { MIM_LONGDATA, (DWORD_PTR)&b[0] }, { MIM_LONGDATA, (DWORD_PTR)&b[1] }, { MIM_LONGDATA, (DWORD_PTR)&b[2] } };
    CHECK(heard_count == 8);
    for (int i = 0; i < 8 && i < heard_count; i++) if (heard[i].message != want[i].message || heard[i].a != want[i].a) printf("  message %d: %lx %lx\n", i, (long)heard[i].message, (long)heard[i].a), failures++;
    CHECK(heard[1].b < heard[4].b && heard[4].b < 5000);
    CHECK(b[0].dwBytesRecorded == 6 && !memcmp(data[0], "\xF0\x7E\x7F\x06\x01\xF7", 6) && b[0].dwFlags & MHDR_DONE && !(b[0].dwFlags & MHDR_INQUEUE));
    CHECK(b[1].dwBytesRecorded == 8 && !memcmp(data[1], "\xF0\1\2\3\4\5\6\7", 8) && b[2].dwBytesRecorded == 3 && !memcmp(data[2], "\x08\x09\xF7", 3));
    // A reset gives the buffers back empty.
    ZERO(midiInAddBuffer(h, &b[0], sizeof b[0])); ZERO(midiInReset(h)); CHECK(heard_count == 9 && b[0].dwBytesRecorded == 0 && b[0].dwFlags & MHDR_DONE);
    for (int i = 0; i < 3; i++) ZERO(midiInUnprepareHeader(h, &b[i], sizeof b[i]));
    ZERO(midiDisconnect((HMIDI)h, out, NULL)); IS(midiDisconnect((HMIDI)h, out, NULL), MMSYSERR_INVALHANDLE);
    ZERO(midiOutClose(out));
    ZERO(midiInClose(h)); CHECK(heard_count == 10 && heard[9].message == MIM_CLOSE);
    IS(midiInStart(h), MMSYSERR_INVALHANDLE);
    ZERO(midiInGetErrorTextA(MIDIERR_STILLPLAYING, text, sizeof text)); CHECK(strstr(text, "still playing") != NULL);
    IS(midiInGetErrorTextA(200, text, sizeof text), MMSYSERR_BADERRNUM);
    touch("bye");
}
// A stream: a tempo, two notes, a callback, and its place in each form of time.
static volatile LONG stream_places, stream_done;
static void CALLBACK stream_proc(HMIDIOUT, UINT m, DWORD_PTR, DWORD_PTR a, DWORD_PTR) { if (m == MOM_POSITIONCB) InterlockedExchangeAdd(&stream_places, ((MIDIHDR *)a)->dwOffset == 24 ? 1 : 100); if (m == MOM_DONE) InterlockedIncrement(&stream_done); }
static void stream() {
    HMIDISTRM h; UINT id = 0; MIDIPROPTIMEDIV division = { sizeof division, 480 }; MIDIPROPTEMPO tempo = { sizeof tempo, 0 }; MMTIME t = {};
    ZERO(midiStreamOpen(&h, &id, 1, (DWORD_PTR)stream_proc, 0, CALLBACK_FUNCTION));
    ZERO(midiStreamProperty(h, (BYTE *)&division, MIDIPROP_SET | MIDIPROP_TIMEDIV));
    ZERO(midiStreamProperty(h, (BYTE *)&tempo, MIDIPROP_GET | MIDIPROP_TEMPO)); CHECK(tempo.dwTempo == 500000);
    IS(midiStreamProperty(h, (BYTE *)&tempo, MIDIPROP_TEMPO), MMSYSERR_INVALPARAM);
    // Three words each: 250 ms a beat, a note, its end half a beat later with a callback, a beat more.
    static DWORD events[] = { 0, 0, MEVT_F_SHORT | (DWORD)MEVT_TEMPO << 24 | 250000, 0, 0, 0x643C90, 240, 0, MEVT_F_CALLBACK | 0x403C80, 480, 0, (DWORD)MEVT_NOP << 24 };
    MIDIHDR b = {}; b.lpData = (char *)events; b.dwBufferLength = b.dwBytesRecorded = sizeof events;
    ZERO(midiOutPrepareHeader((HMIDIOUT)h, &b, sizeof b));
    ZERO(midiStreamOut(h, &b, sizeof b));
    Sleep(50); CHECK(!stream_places && !stream_done);       // it begins paused
    ZERO(midiStreamRestart(h));
    for (int i = 0; i < 200 && !stream_done; i++) Sleep(10);
    ZERO(midiStreamPause(h));
    CHECK(stream_done == 1 && stream_places == 1);
    t.wType = TIME_TICKS; ZERO(midiStreamPosition(h, &t, sizeof t)); CHECK(t.wType == TIME_TICKS && t.u.ticks >= 720 && t.u.ticks < 900);
    t.wType = TIME_MIDI; ZERO(midiStreamPosition(h, &t, sizeof t)); CHECK(t.wType == TIME_MIDI && t.u.midi.songptrpos >= 6 && t.u.midi.songptrpos < 8);
    t.wType = TIME_MS; ZERO(midiStreamPosition(h, &t, sizeof t)); CHECK(t.u.ms >= 370 && t.u.ms < 480);
    t.wType = TIME_SMPTE; ZERO(midiStreamPosition(h, &t, sizeof t)); CHECK(t.wType == TIME_SMPTE && t.u.smpte.fps == 30 && t.u.smpte.sec == 0 && t.u.smpte.frame >= 11 && t.u.smpte.frame < 15);
    ZERO(midiOutUnprepareHeader((HMIDIOUT)h, &b, sizeof b));
    ZERO(midiStreamStop(h)); ZERO(midiStreamClose(h));
}

// MCI. `says` sends a command and compares its answer, `refuses` its error.
static char mci_answer[256];
static void says(long line, const char *command, const char *want) { MCIERROR e = mciSendStringA(command, mci_answer, sizeof mci_answer, NULL); if (e || (want && strcmp(mci_answer, want))) { printf("line %ld: %s: %lu, \"%s\"\n", line, command, e, mci_answer); fflush(stdout); failures++; } }
static void refuses(long line, const char *command, MCIERROR want) { MCIERROR e = mciSendStringA(command, mci_answer, sizeof mci_answer, NULL); if (e != want || *mci_answer) { printf("line %ld: %s: %lu, \"%s\"\n", line, command, e, mci_answer); fflush(stdout); failures++; } }
#define SAYS(command, want) says(__LINE__, command, want)
#define REFUSES(command, error) refuses(__LINE__, command, error)
static int notified[16], notices;
static LRESULT CALLBACK listener(HWND w, UINT m, WPARAM a, LPARAM b) { if (m == MM_MCINOTIFY && notices < 16) notified[notices++] = (int)a; return DefWindowProcW(w, m, a, b); }
static void pump(int ms) { MSG m; for (DWORD t = GetTickCount(); GetTickCount() - t < (DWORD)ms; Sleep(5)) while (PeekMessageW(&m, NULL, 0, 0, PM_REMOVE)) DispatchMessageW(&m); }

// The recorder: the null device's input is a tone of 440 Hz.
static void recorder() {
    REFUSES("open new type waveaudio", MCIERR_NEW_REQUIRES_ALIAS);
    SAYS("open new type waveaudio alias r", NULL);
    SAYS("status r bitspersample", "8"); SAYS("status r channels", "1"); SAYS("status r samplespersec", "11025"); SAYS("status r length", "0");
    SAYS("set r time format ms bitspersample 16 channels 1 samplespersec 22050 bytespersec 44100 alignment 2", "");
    SAYS("status r bytespersec", "44100"); SAYS("status r alignment", "2"); SAYS("status r formattag", "PCM");
    REFUSES("set r bitspersample 7", MCIERR_OUTOFRANGE); REFUSES("set r channels two", MCIERR_BAD_INTEGER);
    REFUSES("save r", MCIERR_FILENAME_REQUIRED);
    SAYS("record r", ""); SAYS("status r mode", "recording");
    Sleep(400);
    SAYS("pause r", ""); SAYS("status r mode", "paused"); SAYS("resume r", ""); SAYS("status r mode", "recording");
    SAYS("stop r", ""); SAYS("status r mode", "stopped"); SAYS("status r length", NULL);
    int n = atoi(mci_answer); printf("recorder: %d ms\n", n); CHECK(n > 250 && n < 700);
    // To an exact end, and in samples and bytes.
    SAYS("delete r from 0", ""); SAYS("status r length", "0");
    SAYS("set r time format samples", ""); SAYS("status r time format", "samples");
    SAYS("record r from 0 to 11025 wait", ""); SAYS("status r length", "11025"); SAYS("status r position", "11025");
    SAYS("set r time format bytes", ""); SAYS("status r length", "22050");
    SAYS("delete r from 2050 to 12050", ""); SAYS("status r length", "12050"); SAYS("status r position", "2050");
    SAYS("record r from 50 to 1050 overwrite wait", ""); SAYS("status r length", "12050");
    SAYS("record r from 50 to 1050 insert wait", ""); SAYS("status r length", "13050");
    REFUSES("set r channels 2", MCIERR_UNSUPPORTED_FUNCTION);
    SAYS("save r taken.wav", ""); SAYS("info r file", "taken.wav"); SAYS("close r", "");
    SAYS("open taken.wav alias r", NULL); SAYS("set r time format bytes", ""); SAYS("status r length", "13050"); SAYS("status r samplespersec", "22050");
    SAYS("play r to 2000 wait", ""); SAYS("status r position", "2000"); SAYS("close r", "");
    // By messages, with the end told to a window.
    WNDCLASSW c = {}; c.lpfnWndProc = listener; c.lpszClassName = L"listener"; RegisterClassW(&c);
    HWND w = CreateWindowW(L"listener", NULL, 0, 0, 0, 0, 0, HWND_MESSAGE, NULL, NULL, NULL);
    CHECK(w != NULL);
    MCI_WAVE_OPEN_PARMSW o = {}; o.lpstrDeviceType = (WCHAR *)MCI_DEVTYPE_WAVEFORM_AUDIO; o.lpstrElementName = (WCHAR *)L"";
    ZERO(mciSendCommandW(0, MCI_OPEN, MCI_OPEN_TYPE | MCI_OPEN_TYPE_ID | MCI_OPEN_ELEMENT, (DWORD_PTR)&o));
    MCI_WAVE_SET_PARMS s = {}; s.wBitsPerSample = 8; s.nChannels = 2; s.nSamplesPerSec = 8000; s.dwTimeFormat = MCI_FORMAT_MILLISECONDS;
    ZERO(mciSendCommandW(o.wDeviceID, MCI_SET, MCI_SET_TIME_FORMAT | MCI_WAVE_SET_BITSPERSAMPLE | MCI_WAVE_SET_CHANNELS | MCI_WAVE_SET_SAMPLESPERSEC, (DWORD_PTR)&s));
    MCI_RECORD_PARMS k = { (DWORD_PTR)w, 0, 200 };
    ZERO(mciSendCommandW(o.wDeviceID, MCI_RECORD, MCI_TO | MCI_NOTIFY, (DWORD_PTR)&k));
    pump(400); CHECK(notices == 1 && notified[0] == MCI_NOTIFY_SUCCESSFUL);
    MCI_STATUS_PARMS q = {}; q.dwItem = MCI_STATUS_LENGTH;
    ZERO(mciSendCommandW(o.wDeviceID, MCI_STATUS, MCI_STATUS_ITEM, (DWORD_PTR)&q)); CHECK(q.dwReturn == 200);
    q.dwItem = MCI_WAVE_STATUS_AVGBYTESPERSEC; ZERO(mciSendCommandW(o.wDeviceID, MCI_STATUS, MCI_STATUS_ITEM, (DWORD_PTR)&q)); CHECK(q.dwReturn == 16000);
    ZERO(mciSendCommandW(o.wDeviceID, MCI_SEEK, MCI_SEEK_TO_START, 0));
    MCI_PLAY_PARMS y = { (DWORD_PTR)w, 0, 0 };
    ZERO(mciSendCommandW(o.wDeviceID, MCI_PLAY, MCI_NOTIFY, (DWORD_PTR)&y));
    ZERO(mciSendCommandW(o.wDeviceID, MCI_STOP, 0, 0));
    pump(50); CHECK(notices == 2 && notified[1] == MCI_NOTIFY_ABORTED);
    MCI_SAVE_PARMSW f = { 0, L"taken8.wav" };
    ZERO(mciSendCommandW(o.wDeviceID, MCI_SAVE, MCI_SAVE_FILE | MCI_WAIT, (DWORD_PTR)&f));
    ZERO(mciSendCommandW(o.wDeviceID, MCI_CLOSE, 0, 0));
    IS(mciSendCommandW(o.wDeviceID, MCI_STATUS, MCI_STATUS_ITEM, (DWORD_PTR)&q), MCIERR_INVALID_DEVICE_ID);
    SAYS("open taken8.wav alias r", NULL); SAYS("status r bitspersample", "8"); SAYS("status r length", "200"); SAYS("close r", "");
    DestroyWindow(w);
}
// The other devices: a drive without a disc, a song, digital video's sound, and what MCI says of itself.
static BOOL no_wait;
static UINT CALLBACK impatient(MCIDEVICEID, DWORD d) { return d == 5 && no_wait; }
static void mci() {
    char small[4], text[128];
    SAYS("open cdaudio shareable", NULL);
    REFUSES("open cdaudio alias two", MCIERR_MUST_USE_SHAREABLE);
    SAYS("status cdaudio media present", "false"); SAYS("status cdaudio mode", "open"); SAYS("status cdaudio ready", "false"); SAYS("status cdaudio time format", "msf");
    REFUSES("status cdaudio number of tracks", MCIERR_HARDWARE); REFUSES("status cdaudio length track 1", MCIERR_HARDWARE); REFUSES("play cdaudio from 2", MCIERR_HARDWARE); REFUSES("info cdaudio identity", MCIERR_HARDWARE);
    SAYS("set cdaudio time format tmsf", ""); SAYS("status cdaudio time format", "tmsf"); SAYS("set cdaudio door open", ""); REFUSES("set cdaudio time format samples", MCIERR_BAD_TIME_FORMAT);
    SAYS("capability cdaudio can eject", "true"); SAYS("capability cdaudio device type", "cdaudio"); SAYS("capability cdaudio uses files", "false");
    SAYS("close cdaudio", "");
    MCI_OPEN_PARMSW o = {}; o.lpstrDeviceType = (WCHAR *)MCI_DEVTYPE_CD_AUDIO;
    ZERO(mciSendCommandW(0, MCI_OPEN, MCI_OPEN_TYPE | MCI_OPEN_TYPE_ID, (DWORD_PTR)&o));
    MCI_STATUS_PARMS q = {}; q.dwItem = MCI_STATUS_MEDIA_PRESENT; q.dwReturn = 7;
    ZERO(mciSendCommandW(o.wDeviceID, MCI_STATUS, MCI_STATUS_ITEM, (DWORD_PTR)&q)); CHECK(q.dwReturn == 0);
    ZERO(mciSendCommandW(o.wDeviceID, MCI_CLOSE, 0, 0));
    // A song of four beats at 120 a minute, then two at 60.
    static const BYTE song[] = { 'M','T','h','d',0,0,0,6,0,0,0,1,0,96, 'M','T','r','k',0,0,0,34, 0,0xFF,0x51,3,0x07,0xA1,0x20, 0,0x90,60,100, 0x83,0x00,0xFF,0x51,3,0x0F,0x42,0x40, 0,0x80,60,0, 0x81,0x40,0xB0,7,0, 0,0xFF,0x2F,0, 0,0 };
    DWORD n; HANDLE f = CreateFileA("song.mid", GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, 0, NULL); WriteFile(f, song, sizeof song - 2, &n, NULL); CloseHandle(f);
    SAYS("open song.mid alias s", NULL);
    SAYS("status s length", "4000"); SAYS("status s tempo", "120"); SAYS("status s division type", "PPQN"); SAYS("status s port", "mapper"); SAYS("status s slave", "file"); SAYS("status s master", "none"); SAYS("status s offset", "0");
    SAYS("set s time format song pointer", ""); SAYS("status s length", "24"); SAYS("seek s to 20", ""); SAYS("status s position", "20"); SAYS("status s tempo", "60");
    SAYS("set s time format ms", ""); SAYS("status s position", "3000"); SAYS("set s time format smpte 25", ""); SAYS("status s position", "00:00:03:00"); SAYS("seek s to 00:00:01:05", ""); SAYS("set s time format milliseconds", ""); SAYS("status s position", "1200");
    SAYS("seek s to start", ""); SAYS("set s tempo 240", "");
    DWORD began = GetTickCount(); SAYS("play s to 1000 wait", ""); DWORD took = GetTickCount() - began; printf("mci: %lu ms for 1000 at twice the tempo\n", took); CHECK(took > 400 && took < 800);
    REFUSES("record s", MCIERR_UNSUPPORTED_FUNCTION); REFUSES("seek s to 9999", MCIERR_OUTOFRANGE); REFUSES("set s time format bytes", MCIERR_BAD_TIME_FORMAT);
    // The program's yield function ends a wait.
    ZERO(!mciSetYieldProc(mciGetDeviceIDA("s"), impatient, 5)); no_wait = TRUE;
    began = GetTickCount(); SAYS("play s from 0 wait", ""); CHECK(GetTickCount() - began < 500); SAYS("status s mode", "playing"); SAYS("stop s", "");
    SAYS("close s", "");
    // Digital video's words, on a sound.
    WAVEFORMATEX w = pcm(1, 22050, 16); short *d = tone(22050, 440, 0.1, 6615, 1);
    f = CreateFileA("short.wav", GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, 0, NULL);
    DWORD head[] = { 0x46464952, 36 + 13230, 0x45564157, 0x20746D66, 16 }, data[] = { 0x61746164, 13230 };
    WriteFile(f, head, sizeof head, &n, NULL); WriteFile(f, &w, 16, &n, NULL); WriteFile(f, data, sizeof data, &n, NULL); WriteFile(f, d, 13230, &n, NULL); CloseHandle(f);
    SAYS("open \"short.wav\" type mpegvideo alias v", NULL); SAYS("capability v device type", "digitalvideo"); SAYS("status v volume", "1000"); SAYS("setaudio v volume to 300", ""); SAYS("status v volume", "300"); REFUSES("setaudio v volume to 1001", MCIERR_OUTOFRANGE);
    SAYS("set v audio all off", ""); SAYS("status v length", "300"); SAYS("status v position track 1", "0");
    REFUSES("open short.wav alias v", MCIERR_DUPLICATE_ALIAS); REFUSES("status v nothing", MCIERR_UNRECOGNIZED_KEYWORD); REFUSES("status v", MCIERR_MISSING_PARAMETER); REFUSES("dance v", MCIERR_UNRECOGNIZED_COMMAND); REFUSES("status \"v mode", MCIERR_NO_CLOSING_QUOTE);
    SAYS("sysinfo all quantity open", "1"); SAYS("sysinfo all name 1 open", "v"); SAYS("sysinfo waveaudio quantity", "1"); SAYS("sysinfo all name 1", "waveaudio"); REFUSES("sysinfo all name 9", MCIERR_OUTOFRANGE);
    DWORD many = 0; MCI_SYSINFO_PARMSW i = {}; i.lpstrReturn = (WCHAR *)&many; i.dwRetSize = sizeof many; i.wDeviceType = MCI_DEVTYPE_CD_AUDIO;
    ZERO(mciSendCommandW(0, MCI_SYSINFO, MCI_SYSINFO_QUANTITY, (DWORD_PTR)&i)); CHECK(many == 1);
    IS(mciSendStringA("status v length", small, 3, NULL), MCIERR_PARAM_OVERFLOW);
    SAYS("close all", ""); SAYS("sysinfo all quantity open", "0");
    // A file that isn't open is opened for one command.
    SAYS("status short.wav length", "300"); SAYS("play short.wav wait", ""); SAYS("sysinfo all quantity open", "0");
    SAYS("play short.wav", ""); SAYS("sysinfo all quantity open", "1"); Sleep(700); SAYS("sysinfo all quantity open", "0");
    REFUSES("play short.wav notify", MCIERR_NOTIFY_ON_AUTO_OPEN); REFUSES("play nothing.wav", MCIERR_INVALID_DEVICE_NAME); REFUSES("open nothing.wav", MCIERR_FILE_NOT_FOUND);
    CHECK(mciGetErrorStringA(MCIERR_BAD_TIME_FORMAT, text, sizeof text) && *text); CHECK(!mciGetErrorStringA(999, text, sizeof text));
    // The mapper's answers.
    DWORD best = 9, flags = 9; ZERO(waveOutMessage((HWAVEOUT)(UINT_PTR)WAVE_MAPPER, 0x2015, (DWORD_PTR)&best, (DWORD_PTR)&flags)); CHECK(best == 0 && flags == 0);
    ULONG size = 0; WCHAR name[256] = L""; ZERO(waveOutMessage((HWAVEOUT)0, 0x812, (DWORD_PTR)&size, 0)); CHECK(size > 2 && size < sizeof name);
    ZERO(waveOutMessage((HWAVEOUT)0, 0x811, (DWORD_PTR)name, size)); CHECK(wcslen(name) * 2 + 2 == size);
}

int main(int count, char **names) {
    static const struct { const char *name; void (*run)(); } all[] = { { "gargle", gargle }, { "chorus", chorus }, { "flanger", flanger }, { "echo", echo }, { "distortion", distortion }, { "compressor", compressor }, { "equalizer", equalizer }, { "room", room }, { "waves", waves }, { "setfx", setfx },
        { "midiin", midiin }, { "stream", stream }, { "recorder", recorder }, { "mci", mci },
         { "xaudio20", xaudio20 }, { "xaudio23", xaudio23 }, { "xaudio26", xaudio26 } };
    for (auto &t : all) if (count > 1 && !strcmp(names[1], t.name)) { t.run(); printf("%s: done, %d failed\n", t.name, failures); return failures != 0; }
    return 2;
}
