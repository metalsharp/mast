// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// DirectSound on the audio engine. Each DirectSound object has a thread that mixes its buffers, 10 ms at a time, into
// one stream of the device's format. A buffer's play cursor is what the device has played of it at that moment, and
// its write cursor what has been mixed.
//
// 3D sound is by the speakers' places, as X3DAudio does it, with DirectSound's own rules for distance and cones.
// A buffer's effects (dseffects.cpp) work on its sound before its rate and its levels are changed. Not there: the effects
// for capturing, echo cancellation and noise suppression: a buffer that asks for them records without.

#include "../common/realtime.hpp"
#include "audio.hpp"
#include "dseffects.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <list>
#include <mutex>
#include <pthread.h>
#include <thread>

using audio::Sample;

MBI_FORWARD(IDirectSound) MBI_FORWARD(IDirectSound8) MBI_FORWARD(IDirectSoundBuffer) MBI_FORWARD(IDirectSoundBuffer8) MBI_FORWARD(IDirectSound3DListener) MBI_FORWARD(IDirectSound3DBuffer)
MBI_FORWARD(IDirectSoundNotify) MBI_FORWARD(IDirectSoundCapture) MBI_FORWARD(IDirectSoundCaptureBuffer) MBI_FORWARD(IDirectSoundCaptureBuffer8) MBI_FORWARD(IKsPropertySet) MBI_FORWARD(IDirectSoundFullDuplex)

struct D3DVECTOR { float x, y, z; };
struct DSBUFFERDESC { DWORD dwSize, dwFlags, dwBufferBytes, dwReserved; const WAVEFORMATEX *lpwfxFormat; GUID guid3DAlgorithm; };
struct DSCAPS { DWORD v[24]; };
struct DSBCAPS { DWORD dwSize, dwFlags, dwBufferBytes, dwUnlockTransferRate, dwPlayCpuOverhead; };
struct DS3DLISTENER { DWORD dwSize; D3DVECTOR vPosition, vVelocity, vOrientFront, vOrientTop; float flDistanceFactor, flRolloffFactor, flDopplerFactor; };
struct DS3DBUFFER { DWORD dwSize; D3DVECTOR vPosition, vVelocity; DWORD dwInsideConeAngle, dwOutsideConeAngle; D3DVECTOR vConeOrientation; LONG lConeOutsideVolume; float flMinDistance, flMaxDistance; DWORD dwMode; };
struct DSBPOSITIONNOTIFY { DWORD dwOffset; HANDLE hEventNotify; };
struct DSEFFECTDESC { DWORD dwSize, dwFlags; GUID guidDSFXClass; uintptr_t dwReserved1, dwReserved2; };
struct DSCCAPS { DWORD dwSize, dwFlags, dwFormats, dwChannels; };
struct DSCBUFFERDESC { DWORD dwSize, dwFlags, dwBufferBytes, dwReserved; const WAVEFORMATEX *lpwfxFormat; DWORD dwFXCount; void *lpDSCFXDesc; };
struct DSCBCAPS { DWORD dwSize, dwFlags, dwBufferBytes, dwReserved; };
MBI_STRUCTURE(DSBUFFERDESC, "dwSize:self dwFlags:u32 dwBufferBytes:u32 dwReserved:u32 lpwfxFormat:ptr guid3DAlgorithm:bytes*16")
MBI_STRUCTURE(DSBPOSITIONNOTIFY, "dwOffset:u32 hEventNotify:handle")
MBI_STRUCTURE(DSEFFECTDESC, "dwSize:self dwFlags:u32 guidDSFXClass:bytes*16 dwReserved1:size dwReserved2:size")
MBI_STRUCTURE(DSCBUFFERDESC, "dwSize:self dwFlags:u32 dwBufferBytes:u32 dwReserved:u32 lpwfxFormat:ptr dwFXCount:u32 lpDSCFXDesc:ptr")
static_assert(sizeof(DSBUFFERDESC) == 40 && sizeof(DS3DLISTENER) == 64 && sizeof(DS3DBUFFER) == 64 && sizeof(DSBPOSITIONNOTIFY) == 16);

struct IDirectSound : IUnknown {
    virtual HRESULT CreateSoundBuffer(const DSBUFFERDESC *desc, IDirectSoundBuffer **out, IUnknown *outer) = 0;
    virtual HRESULT GetCaps(DSCAPS *caps) = 0;
    virtual HRESULT DuplicateSoundBuffer(IDirectSoundBuffer *of, IDirectSoundBuffer **out) = 0;
    virtual HRESULT SetCooperativeLevel(HWND window, DWORD level) = 0;
    virtual HRESULT Compact() = 0;
    virtual HRESULT GetSpeakerConfig(DWORD *config) = 0;
    virtual HRESULT SetSpeakerConfig(DWORD config) = 0;
    virtual HRESULT Initialize(const GUID *device) = 0;
};
struct IDirectSound8 : IDirectSound { virtual HRESULT VerifyCertification(DWORD *certified) = 0; };
struct IDirectSoundBuffer : IUnknown {
    virtual HRESULT GetCaps(DSBCAPS *caps) = 0;
    virtual HRESULT GetCurrentPosition(DWORD *play, DWORD *write) = 0;
    virtual HRESULT GetFormat(WAVEFORMATEX *format, DWORD size, DWORD *written) = 0;
    virtual HRESULT GetVolume(LONG *volume) = 0;
    virtual HRESULT GetPan(LONG *pan) = 0;
    virtual HRESULT GetFrequency(DWORD *hz) = 0;
    virtual HRESULT GetStatus(DWORD *status) = 0;
    virtual HRESULT Initialize(IDirectSound *sound, const DSBUFFERDESC *desc) = 0;
    virtual HRESULT Lock(DWORD offset, DWORD bytes, mbi::out<void *> a, DWORD *an, mbi::out<void *> b, DWORD *bn, DWORD flags) = 0;
    virtual HRESULT Play(DWORD reserved, DWORD priority, DWORD flags) = 0;
    virtual HRESULT SetCurrentPosition(DWORD at) = 0;
    virtual HRESULT SetFormat(const WAVEFORMATEX *format) = 0;
    virtual HRESULT SetVolume(LONG volume) = 0;
    virtual HRESULT SetPan(LONG pan) = 0;
    virtual HRESULT SetFrequency(DWORD hz) = 0;
    virtual HRESULT Stop() = 0;
    virtual HRESULT Unlock(void *a, DWORD an, void *b, DWORD bn) = 0;
    virtual HRESULT Restore() = 0;
};
struct IDirectSoundBuffer8 : IDirectSoundBuffer {
    virtual HRESULT SetFX(DWORD count, mbi::in<DSEFFECTDESC, mbi::times(1)> desc, DWORD *results) = 0;
    virtual HRESULT AcquireResources(DWORD flags, DWORD count, DWORD *results) = 0;
    virtual HRESULT GetObjectInPath(const GUID &object, DWORD index, const GUID &iid, mbi::any out) = 0;
};
struct IDirectSound3DListener : IUnknown {
    virtual HRESULT GetAllParameters(DS3DLISTENER *p) = 0;
    virtual HRESULT GetDistanceFactor(float *v) = 0;
    virtual HRESULT GetDopplerFactor(float *v) = 0;
    virtual HRESULT GetOrientation(D3DVECTOR *front, D3DVECTOR *top) = 0;
    virtual HRESULT GetPosition(D3DVECTOR *v) = 0;
    virtual HRESULT GetRolloffFactor(float *v) = 0;
    virtual HRESULT GetVelocity(D3DVECTOR *v) = 0;
    virtual HRESULT SetAllParameters(const DS3DLISTENER *p, DWORD apply) = 0;
    virtual HRESULT SetDistanceFactor(float v, DWORD apply) = 0;
    virtual HRESULT SetDopplerFactor(float v, DWORD apply) = 0;
    virtual HRESULT SetOrientation(float fx, float fy, float fz, float tx, float ty, float tz, DWORD apply) = 0;
    virtual HRESULT SetPosition(float x, float y, float z, DWORD apply) = 0;
    virtual HRESULT SetRolloffFactor(float v, DWORD apply) = 0;
    virtual HRESULT SetVelocity(float x, float y, float z, DWORD apply) = 0;
    virtual HRESULT CommitDeferredSettings() = 0;
};
struct IDirectSound3DBuffer : IUnknown {
    virtual HRESULT GetAllParameters(DS3DBUFFER *p) = 0;
    virtual HRESULT GetConeAngles(DWORD *inside, DWORD *outside) = 0;
    virtual HRESULT GetConeOrientation(D3DVECTOR *v) = 0;
    virtual HRESULT GetConeOutsideVolume(LONG *v) = 0;
    virtual HRESULT GetMaxDistance(float *v) = 0;
    virtual HRESULT GetMinDistance(float *v) = 0;
    virtual HRESULT GetMode(DWORD *v) = 0;
    virtual HRESULT GetPosition(D3DVECTOR *v) = 0;
    virtual HRESULT GetVelocity(D3DVECTOR *v) = 0;
    virtual HRESULT SetAllParameters(const DS3DBUFFER *p, DWORD apply) = 0;
    virtual HRESULT SetConeAngles(DWORD inside, DWORD outside, DWORD apply) = 0;
    virtual HRESULT SetConeOrientation(float x, float y, float z, DWORD apply) = 0;
    virtual HRESULT SetConeOutsideVolume(LONG v, DWORD apply) = 0;
    virtual HRESULT SetMaxDistance(float v, DWORD apply) = 0;
    virtual HRESULT SetMinDistance(float v, DWORD apply) = 0;
    virtual HRESULT SetMode(DWORD v, DWORD apply) = 0;
    virtual HRESULT SetPosition(float x, float y, float z, DWORD apply) = 0;
    virtual HRESULT SetVelocity(float x, float y, float z, DWORD apply) = 0;
};
struct IDirectSoundNotify : IUnknown { virtual HRESULT SetNotificationPositions(DWORD count, mbi::in<DSBPOSITIONNOTIFY, mbi::times(1)> at) = 0; };
struct IDirectSoundCapture : IUnknown {
    virtual HRESULT CreateCaptureBuffer(const DSCBUFFERDESC *desc, IDirectSoundCaptureBuffer **out, IUnknown *outer) = 0;
    virtual HRESULT GetCaps(DSCCAPS *caps) = 0;
    virtual HRESULT Initialize(const GUID *device) = 0;
};
struct IDirectSoundCaptureBuffer : IUnknown {
    virtual HRESULT GetCaps(DSCBCAPS *caps) = 0;
    virtual HRESULT GetCurrentPosition(DWORD *capture, DWORD *read) = 0;
    virtual HRESULT GetFormat(WAVEFORMATEX *format, DWORD size, DWORD *written) = 0;
    virtual HRESULT GetStatus(DWORD *status) = 0;
    virtual HRESULT Initialize(IDirectSoundCapture *capture, const DSCBUFFERDESC *desc) = 0;
    virtual HRESULT Lock(DWORD offset, DWORD bytes, mbi::out<void *> a, DWORD *an, mbi::out<void *> b, DWORD *bn, DWORD flags) = 0;
    virtual HRESULT Start(DWORD flags) = 0;
    virtual HRESULT Stop() = 0;
    virtual HRESULT Unlock(void *a, DWORD an, void *b, DWORD bn) = 0;
};
struct IDirectSoundCaptureBuffer8 : IDirectSoundCaptureBuffer {
    virtual HRESULT GetObjectInPath(const GUID &object, DWORD index, const GUID &iid, mbi::any out) = 0;
    virtual HRESULT GetFXStatus(DWORD count, DWORD *status) = 0;
};
struct IDirectSoundFullDuplex : IUnknown {
    virtual HRESULT Initialize(const GUID *capture, const GUID *render, const DSCBUFFERDESC *in, const DSBUFFERDESC *out, HWND window, DWORD level, IDirectSoundCaptureBuffer8 **recorder, IDirectSoundBuffer8 **player) = 0;
};
struct IKsPropertySet : IUnknown {
    virtual HRESULT Get(const GUID &set, ULONG id, void *instance, ULONG instance_size, void *data, ULONG size, ULONG *got) = 0;
    virtual HRESULT Set(const GUID &set, ULONG id, void *instance, ULONG instance_size, void *data, ULONG size) = 0;
    virtual HRESULT QuerySupport(const GUID &set, ULONG id, ULONG *support) = 0;
};
MBI_INTERFACE(IDirectSound, IUnknown, "279AFA83-4981-11CE-A521-0020AF0BE560", CreateSoundBuffer, GetCaps, DuplicateSoundBuffer, SetCooperativeLevel, Compact, GetSpeakerConfig, SetSpeakerConfig, Initialize)
MBI_INTERFACE(IDirectSound8, IDirectSound, "C50A7E93-F395-4834-9EF6-7FA99DE50966", VerifyCertification)
MBI_INTERFACE(IDirectSoundBuffer, IUnknown, "279AFA85-4981-11CE-A521-0020AF0BE560", GetCaps, GetCurrentPosition, GetFormat, GetVolume, GetPan, GetFrequency, GetStatus, Initialize, Lock, Play, SetCurrentPosition, SetFormat, SetVolume, SetPan, SetFrequency, Stop, Unlock, Restore)
MBI_INTERFACE(IDirectSoundBuffer8, IDirectSoundBuffer, "6825A449-7524-4D82-920F-50E36AB3AB1E", SetFX, AcquireResources, GetObjectInPath)
MBI_INTERFACE(IDirectSound3DListener, IUnknown, "279AFA84-4981-11CE-A521-0020AF0BE560", GetAllParameters, GetDistanceFactor, GetDopplerFactor, GetOrientation, GetPosition, GetRolloffFactor, GetVelocity, SetAllParameters, SetDistanceFactor, SetDopplerFactor, SetOrientation, SetPosition, SetRolloffFactor, SetVelocity, CommitDeferredSettings)
MBI_INTERFACE(IDirectSound3DBuffer, IUnknown, "279AFA86-4981-11CE-A521-0020AF0BE560", GetAllParameters, GetConeAngles, GetConeOrientation, GetConeOutsideVolume, GetMaxDistance, GetMinDistance, GetMode, GetPosition, GetVelocity, SetAllParameters, SetConeAngles, SetConeOrientation, SetConeOutsideVolume, SetMaxDistance, SetMinDistance, SetMode, SetPosition, SetVelocity)
MBI_INTERFACE(IDirectSoundNotify, IUnknown, "B0210783-89CD-11D0-AF08-00A0C925CD16", SetNotificationPositions)
MBI_INTERFACE(IDirectSoundCapture, IUnknown, "B0210781-89CD-11D0-AF08-00A0C925CD16", CreateCaptureBuffer, GetCaps, Initialize)
MBI_INTERFACE(IDirectSoundCaptureBuffer, IUnknown, "B0210782-89CD-11D0-AF08-00A0C925CD16", GetCaps, GetCurrentPosition, GetFormat, GetStatus, Initialize, Lock, Start, Stop, Unlock)
MBI_INTERFACE(IDirectSoundCaptureBuffer8, IDirectSoundCaptureBuffer, "00990DF4-0DBB-4872-833E-6D303E80AEB6", GetObjectInPath, GetFXStatus)
MBI_INTERFACE(IDirectSoundFullDuplex, IUnknown, "EDCB4C7A-DAAB-4216-A42E-6C50596DDC1D", Initialize)
MBI_INTERFACE(IKsPropertySet, IUnknown, "31EFAC30-515C-11D0-A9AA-00AA0061BE93", Get, Set, QuerySupport)

namespace {

constexpr HRESULT DSERR_ALLOCATED = hr(0x8878000A), DSERR_CONTROLUNAVAIL = hr(0x8878001E), DSERR_INVALIDCALL = hr(0x88780032), DSERR_PRIOLEVELNEEDED = hr(0x88780046),
    DSERR_BADFORMAT = hr(0x88780064), DSERR_NODRIVER = hr(0x88780078), DSERR_ALREADYINITIALIZED = hr(0x88780082), DSERR_UNINITIALIZED = hr(0x887800AA), DSERR_OBJECTNOTFOUND = hr(0x88781161), DSERR_BUFFERTOOSMALL = hr(0x887800B4);
constexpr DWORD DSFXR_PRESENT = 0, DSFXR_LOCSOFTWARE = 2, DSFXR_UNALLOCATED = 3, DSFXR_UNKNOWN = 5;
constexpr GUID ALL_OBJECTS = mbi::guid_of("AA114DE5-C262-4169-A1C8-23D698CC73B5");
constexpr DWORD PRIMARY = 1, CTRL3D = 0x10, CTRLFREQUENCY = 0x20, CTRLPAN = 0x40, CTRLVOLUME = 0x80, CTRLNOTIFY = 0x100, CTRLFX = 0x200, STICKYFOCUS = 0x4000, GLOBALFOCUS = 0x8000, MUTE_FAR = 0x20000, LOCDEFER = 0x40000;
constexpr DWORD DEFERRED = 1, AT_STOP = 0xFFFFFFFF, MODE_HEADRELATIVE = 1, MODE_DISABLE = 2;
constexpr GUID DEFAULT_PLAYBACK = mbi::guid_of("DEF00000-9C6D-47ED-AAF1-4DDA8F2B5C03"), DEFAULT_CAPTURE = mbi::guid_of("DEF00001-9C6D-47ED-AAF1-4DDA8F2B5C03"),
    DEFAULT_VOICE_PLAYBACK = mbi::guid_of("DEF00002-9C6D-47ED-AAF1-4DDA8F2B5C03"), DEFAULT_VOICE_CAPTURE = mbi::guid_of("DEF00003-9C6D-47ED-AAF1-4DDA8F2B5C03");

using Hold = std::unique_lock<std::mutex>;
float gain(LONG hundredths) { return hundredths <= -10000 ? 0 : std::pow(10.0f, static_cast<float>(hundredths) / 2000); }
float dot(D3DVECTOR a, D3DVECTOR b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
float length(D3DVECTOR a) { return std::sqrt(dot(a, a)); }

// The GUID of a device, which is the end of its name for WASAPI.
GUID guid_of_device(const audio::Device &d) {
    auto id = endpoint_id(d);
    std::string s;
    for (size_t i = id.rfind(u'{') + 1; i < id.size() && id[i] != u'}'; i++) s += static_cast<char>(id[i]);
    GUID g;
    auto b = mbi::bytes_of(s.c_str());
    memcpy(&g, b.data(), 16);
    return g;
}
bool device_for(const GUID *g, bool input, audio::Device &out) {
    if (!g || *g == GUID_NULL || *g == DEFAULT_PLAYBACK || *g == DEFAULT_CAPTURE || *g == DEFAULT_VOICE_PLAYBACK || *g == DEFAULT_VOICE_CAPTURE) return audio::default_device(input, out);
    for (auto &d : audio::devices(input)) if (guid_of_device(d) == *g) { out = d; return true; }
    return false;
}
// What a DirectSound program is told of a format: without the extension when plain fields say it all.
HRESULT give_format(const std::vector<uint8_t> &f, WAVEFORMATEX *out, DWORD size, DWORD *written) {
    if (!out && !written) return E_INVALIDARG;
    DWORD n = static_cast<DWORD>(f.size());
    if (out) { n = std::min(n, size); memcpy(out, f.data(), n); }
    if (written) *written = n;
    return S_OK;
}
std::vector<uint8_t> bytes_of_format(const WAVEFORMATEX *w) {
    size_t n = w->wFormatTag == WAVE_FORMAT_PCM ? 18 : 18 + w->cbSize;
    std::vector<uint8_t> v(n);
    memcpy(v.data(), w, w->wFormatTag == WAVE_FORMAT_PCM ? 16 : n);
    return v;
}
// Lock's two parts of a ring.
HRESULT lock_ring(Reachable &ring, DWORD at, DWORD bytes, mbi::out<void *> a, DWORD *an, mbi::out<void *> b, DWORD *bn) {
    auto size = static_cast<DWORD>(ring.size());
    if (!a || !an || at >= size || !bytes || bytes > size) return E_INVALIDARG;
    DWORD first = std::min(bytes, size - at);
    if (first < bytes && !b) bytes = first;
    *a = ring.data() + at;
    *an = first;
    if (b) *b = bytes > first ? ring.data() : nullptr;
    if (bn) *bn = b ? bytes - first : 0;
    return S_OK;
}
struct Mark { DWORD at; Waitable event; };
// Whether a cursor that went from `a` to `b` (excluded) in a ring passed `at`.
bool passed(uint64_t a, uint64_t b, uint64_t at, uint64_t size) { return b > a && (b - a >= size || (at + size - a % size) % size < b - a); }

class Buffer;

// The device's side, which outlives the DirectSound object for as long as buffers have it.
class Mixer {
public:
    std::mutex lock;
    std::list<Buffer *> buffers;
    audio::Device device;
    audio::Format format;
    std::unique_ptr<audio::Stream> stream;
    uint64_t written = 0;               // frames of the stream, since it was opened
    bool follows;                       // the default device
    std::atomic<bool> again{false}, ending{false}, active{true};
    DWORD level = 1;
    HWND window = 0;
    LONG volume = 0, pan = 0;           // the primary buffer's
    std::vector<uint8_t> primary_format;
    DS3DLISTENER now = { 64, {}, {}, { 0, 0, 1 }, { 0, 1, 0 }, 1, 1, 1 }, later = now;
    bool primary = false, primary_playing = false;
    int watch = 0;
    dispatch_semaphore_t bell = dispatch_semaphore_create(0);
    std::thread thread;

    Mixer(const audio::Device &d, bool follows) : device(d), follows(follows) {
        auto f = audio::write({ Sample::s16, 2, 44100, 3 });
        primary_format = bytes_of_format(&f.Format);
        f.Format.wFormatTag = WAVE_FORMAT_PCM;
        f.Format.cbSize = 0;
        primary_format = bytes_of_format(&f.Format);
        open();
        watch = audio::watch_devices([this](audio::Change what, const audio::Device &k) {
            if (what == audio::Change::default_changed && !k.input && this->follows) { again = true; dispatch_semaphore_signal(bell); }
        });
        thread = std::thread([this] { run(); });
    }
    ~Mixer() {
        audio::unwatch_devices(watch);
        focus(0);
        ending = true;
        dispatch_semaphore_signal(bell);
        thread.join();
        stream.reset();
        dispatch_release(bell);
    }
    void open() {
        format = device.mix();
        stream = audio::open(device, format, format.rate / 100 * 4, 0);
        if (stream) stream->lenient();
        written = 0;
        if (stream) { stream->on_turn([this] { dispatch_semaphore_signal(bell); }); stream->start(); }
    }
    static void changed(void *me, mbi_hwnd, mbi_window_event e) {
        auto *m = static_cast<Mixer *>(me);
        if (e == MBI_WINDOW_ACTIVATED) m->active = true;
        if (e == MBI_WINDOW_DEACTIVATED) m->active = false;
    }
    void focus(HWND w) {
        if (window) host->window_events_end(window, changed, this);
        window = w;
        if (!w) return;
        mbi_window i = {};
        i.size = sizeof i;
        // A window that isn't shown yet will be in front when it is.
        active = host->window_info(w, &i) != MBI_OK || !i.visible || i.active;
        host->window_events(w, changed, this);
    }
    // The frames of the stream that have been heard.
    uint64_t heard() const { return stream ? std::min(stream->position(nullptr), written) : written; }
    void run();
    void turn();
};

struct Shared { Reachable bytes; };

class Buffer final : public Object<IDirectSoundBuffer8, IDirectSound3DBuffer, IDirectSound3DListener, IDirectSoundNotify, IKsPropertySet> {
public:
    std::shared_ptr<Mixer> mixer;
    std::shared_ptr<Shared> sound;
    std::vector<uint8_t> format_bytes;
    audio::Format format;
    DWORD flags;
    LONG volume = 0, pan = 0;
    DWORD hz;
    bool playing = false, looping = false, done = false;    // done: all of it is mixed, and not yet heard
    uint64_t mixed = 0;                 // source frames mixed since the buffer began, not wrapped
    double phase = 0;
    uint64_t told = 0;                  // the play cursor that was last given, not wrapped
    uint64_t signalled = 0;             // up to where the notifications went out
    struct Piece { uint64_t written, mixed; double step; };
    std::list<Piece> pieces;            // which part of the sound is where in the stream
    std::vector<Mark> marks;
    std::vector<float> last;            // the levels at the end of the turn before
    DS3DBUFFER now = { 64, {}, {}, 360, 360, { 0, 0, 1 }, 0, 1, 1e9f, 0 }, later = now;
    std::vector<SoundEffect *> effects; // each with a reference
    std::vector<float> wet;             // what came out of them and isn't all mixed yet
    int64_t wet_from = 0;               // the frame that it begins with, counted as `mixed`
    std::atomic<int> locks{0};

    Buffer(std::shared_ptr<Mixer> m, std::shared_ptr<Shared> s, const DSBUFFERDESC &d, const audio::Format &f, std::vector<uint8_t> w)
        : mixer(std::move(m)), sound(std::move(s)), format_bytes(std::move(w)), format(f), flags(d.dwFlags), hz(f.rate) {
        Hold h(mixer->lock);
        if (flags & PRIMARY) mixer->primary = true; else mixer->buffers.push_back(this);
    }
    ~Buffer() override {
        Hold h(mixer->lock);
        if (flags & PRIMARY) mixer->primary = false; else mixer->buffers.remove(this);
        for (auto *e : effects) e->object()->Release();
    }
    HRESULT QueryInterface(const GUID &iid, mbi::any out) override {
        if (!out) return E_POINTER;
        *out = nullptr;
        bool first = (flags & PRIMARY) != 0;
        if (iid == mbi::iid<IDirectSound3DListener> && !(first && flags & CTRL3D)) return E_NOINTERFACE;
        if (iid == mbi::iid<IDirectSound3DBuffer> && (first || !(flags & CTRL3D))) return E_NOINTERFACE;
        if (iid == mbi::iid<IDirectSoundNotify> && !(flags & CTRLNOTIFY)) return E_NOINTERFACE;
        if (iid == mbi::iid<IDirectSoundBuffer8> && first) return E_NOINTERFACE;
        return Object::QueryInterface(iid, out);
    }
    uint64_t frames() const { return sound->bytes.size() / format.frame(); }
    // What the device has played of it, in frames that don't wrap. The lock is held.
    uint64_t cursor() {
        if (!playing) return told;
        uint64_t heard = mixer->heard(), at = told;
        for (auto &p : pieces) if (p.written <= heard) at = p.mixed + static_cast<uint64_t>(static_cast<double>(heard - p.written) * p.step);
        told = std::clamp(at, told, mixed);
        return told;
    }
    // Where the playing begins isn't a place that the cursor has reached: with a mark there, a program would fill the
    // half that hasn't been heard yet.
    void rewind(uint64_t at) { mixed = told = at; signalled = at + 1; phase = 0; pieces.clear(); done = false; wet.clear(); }
    void signal() {
        uint64_t at = cursor(), n = frames();
        if (at > signalled) for (auto &m : marks) if (m.at != AT_STOP && passed(signalled, at, m.at / format.frame(), n)) m.event.set();
        signalled = std::max(signalled, at);
    }
    void end() { if (playing) { playing = false; for (auto &m : marks) if (m.at == AT_STOP) m.event.set(); } }
    // The levels of each of its channels in each of the device's, and how much faster it sounds for its movement.
    std::vector<float> levels(float &shift) const {
        uint32_t in = format.channels, out = mixer->format.channels;
        auto m = audio::matrix(in, format.mask ? format.mask : audio::default_mask(in), out, mixer->format.mask);
        float g = gain(volume) * gain(mixer->volume);
        shift = 1;
        if (!mixer->active && !(flags & (GLOBALFOCUS | STICKYFOCUS)) && mixer->window) g = 0;
        if (flags & CTRL3D && now.dwMode != MODE_DISABLE) {
            auto &l = mixer->now;
            D3DVECTOR p = now.vPosition, v = now.vVelocity, f = l.vOrientFront, t = l.vOrientTop, lv = l.vVelocity;
            if (now.dwMode == MODE_HEADRELATIVE) { f = { 0, 0, 1 }; t = { 0, 1, 0 }; lv = {}; }
            else p = { p.x - l.vPosition.x, p.y - l.vPosition.y, p.z - l.vPosition.z };
            float d = length(p), nearest = std::max(now.flMinDistance, 1e-6f), away = std::min(d, now.flMaxDistance);
            if (away > nearest) g *= nearest / (nearest + l.flRolloffFactor * (away - nearest));
            if (flags & MUTE_FAR && d > now.flMaxDistance) g = 0;
            float cone = length(now.vConeOrientation);
            if (now.dwInsideConeAngle < 360 && d > 1e-6f && cone > 1e-6f) {
                float a = std::acos(std::clamp(-dot(p, now.vConeOrientation) / (d * cone), -1.0f, 1.0f)) * 360 / static_cast<float>(M_PI);      // the whole angle
                auto i = static_cast<float>(now.dwInsideConeAngle), o = static_cast<float>(now.dwOutsideConeAngle);
                float part = a <= i ? 0 : a >= o ? 1 : (a - i) / (o - i);
                g *= 1 + (gain(now.lConeOutsideVolume) - 1) * part;
            }
            D3DVECTOR right = { t.y * f.z - t.z * f.y, t.z * f.x - t.x * f.z, t.x * f.y - t.y * f.x };
            std::vector<float> s(out);
            audio_pan(mixer->format.mask, out, dot(p, right), dot(p, f), d < nearest ? 1 - d / nearest : 0, s.data());
            for (uint32_t o = 0; o < out; o++) for (uint32_t i = 0; i < in; i++) m[o * in + i] = s[o] / static_cast<float>(in);
            if (d > 1e-6f && l.flDopplerFactor > 0) {
                float speed = 343.3f / std::max(l.flDistanceFactor, 1e-6f), a = dot(p, lv) / d * l.flDopplerFactor, b = dot(p, v) / d * l.flDopplerFactor;
                shift = std::clamp((speed + std::clamp(a, -speed * 0.9f, speed * 0.9f)) / (speed + std::clamp(b, -speed * 0.9f, speed * 0.9f)), 0.25f, 4.0f);
            }
        } else if (out >= 2) {
            LONG p = std::clamp(pan + mixer->pan, -10000, 10000);
            float left = p > 0 ? gain(-p) : 1, r = p < 0 ? gain(p) : 1;
            for (uint32_t i = 0; i < in; i++) { m[i] *= left; m[in + i] *= r; }
        }
        for (auto &v : m) v *= g;
        return m;
    }
    // n of its frames as floats, from one that is counted as `mixed`. Beyond its ends there is silence.
    void read(int64_t from, uint32_t n, float *to) const {
        auto size = static_cast<int64_t>(frames());
        for (uint32_t i = 0; i < n;) {
            int64_t at = from + i;
            if (at < 0 || (!looping && at >= size)) { std::fill_n(to + static_cast<size_t>(i++) * format.channels, format.channels, 0.0f); continue; }
            auto run = static_cast<uint32_t>(std::min<int64_t>(n - i, size - at % size));
            audio::to_float(format.sample, sound->bytes.data() + static_cast<size_t>(at % size) * format.frame(), to + static_cast<size_t>(i) * format.channels, static_cast<size_t>(run) * format.channels);
            i += run;
        }
    }
    void mix(float *to, uint32_t n) {
        if (!playing || done) return;
        uint32_t c = format.channels, out = mixer->format.channels;
        uint64_t size = frames();
        float shift;
        auto want = levels(shift);
        if (last.size() != want.size()) last = want;
        double step = static_cast<double>(hz) * static_cast<double>(shift) / mixer->format.rate;
        if (pieces.size() > 16) pieces.pop_front();
        pieces.push_back({ mixer->written, mixed, step });
        // The frames that this turn needs, with one before and two after, as floats.
        auto need = static_cast<uint32_t>(phase + step * n) + 4;
        std::vector<float> in(static_cast<size_t>(need) * c);
        auto first = static_cast<int64_t>(mixed) - 1;
        if (effects.empty()) read(first, need, in.data());
        else {
            // The effects get each frame once, in order.
            if (wet.empty()) wet_from = first + 1;
            auto have = static_cast<int64_t>(wet.size() / c), more = first + need - wet_from - have;
            if (more > 0) {
                wet.resize(static_cast<size_t>(have + more) * c);
                float *fresh = &wet[static_cast<size_t>(have) * c];
                read(wet_from + have, static_cast<uint32_t>(more), fresh);
                for (auto *e : effects) e->run(fresh, static_cast<uint32_t>(more));
            }
            for (int64_t at = std::max(first, wet_from); at < first + need; at++) std::copy_n(&wet[static_cast<size_t>(at - wet_from) * c], c, &in[static_cast<size_t>(at - first) * c]);
            if (first > wet_from) { wet.erase(wet.begin(), wet.begin() + static_cast<ptrdiff_t>((first - wet_from) * c)); wet_from = first; }
        }
        std::vector<float> by(want.size());
        for (size_t i = 0; i < by.size(); i++) by[i] = (want[i] - last[i]) / static_cast<float>(n);
        uint32_t made = 0;
        for (; made < n; made++) {
            auto k = static_cast<uint32_t>(phase);
            if (!looping && mixed + k >= size) break;
            auto t = static_cast<float>(phase - k);
            for (uint32_t i = 0; i < c; i++) {
                const float *p = &in[static_cast<size_t>(k) * c + i];
                float v = p[c];
                if (t != 0) v += 0.5f * t * (p[2 * c] - p[0] + t * (2 * p[0] - 5 * p[c] + 4 * p[2 * c] - p[3 * c] + t * (3 * (p[c] - p[2 * c]) + p[3 * c] - p[0])));
                for (uint32_t o = 0; o < out; o++) to[static_cast<size_t>(made) * out + o] += v * (last[o * c + i] + by[o * c + i] * static_cast<float>(made));
            }
            phase += step;
        }
        auto whole = static_cast<uint64_t>(phase);
        mixed += whole;
        phase -= static_cast<double>(whole);
        last = want;
        if (!looping && mixed >= size) { mixed = size; done = true; }
    }

    // IDirectSoundBuffer.
    HRESULT GetCaps(DSBCAPS *out) override {
        if (!out || out->dwSize < sizeof *out) return E_INVALIDARG;
        out->dwFlags = flags | (flags & PRIMARY ? 0 : 8);
        out->dwBufferBytes = static_cast<DWORD>(sound->bytes.size());
        out->dwUnlockTransferRate = out->dwPlayCpuOverhead = 0;
        return S_OK;
    }
    HRESULT GetCurrentPosition(DWORD *play, DWORD *write) override {
        Hold h(mixer->lock);
        uint64_t n = frames(), f = format.frame();
        if (flags & PRIMARY) { auto at = static_cast<DWORD>(mixer->heard() % n * f); if (play) *play = at; if (write) *write = static_cast<DWORD>(mixer->written % n * f); return S_OK; }
        uint64_t at = cursor();
        if (play) *play = static_cast<DWORD>(at % n * f);
        // While it plays there is always something ahead that can't be changed any more.
        if (write) *write = static_cast<DWORD>((playing ? std::max(mixed, at + hz / 100) : at) % n * f);
        return S_OK;
    }
    HRESULT GetFormat(WAVEFORMATEX *out, DWORD size, DWORD *written) override { Hold h(mixer->lock); return give_format(flags & PRIMARY ? mixer->primary_format : format_bytes, out, size, written); }
    HRESULT GetVolume(LONG *v) override { if (!v) return E_INVALIDARG; if (!(flags & CTRLVOLUME)) return DSERR_CONTROLUNAVAIL; *v = flags & PRIMARY ? mixer->volume : volume; return S_OK; }
    HRESULT GetPan(LONG *v) override { if (!v) return E_INVALIDARG; if (!(flags & CTRLPAN)) return DSERR_CONTROLUNAVAIL; *v = flags & PRIMARY ? mixer->pan : pan; return S_OK; }
    HRESULT GetFrequency(DWORD *v) override { if (!v) return E_INVALIDARG; if (!(flags & CTRLFREQUENCY)) return DSERR_CONTROLUNAVAIL; *v = hz; return S_OK; }
    HRESULT GetStatus(DWORD *v) override {
        if (!v) return E_INVALIDARG;
        Hold h(mixer->lock);
        if (flags & PRIMARY) { *v = mixer->primary_playing ? 5 : 0; return S_OK; }
        if (done && cursor() >= mixed) end();
        *v = playing ? looping ? 5 : 1 : 0;
        return S_OK;
    }
    HRESULT Initialize(IDirectSound *, const DSBUFFERDESC *) override { return DSERR_ALREADYINITIALIZED; }
    HRESULT Lock(DWORD at, DWORD bytes, mbi::out<void *> a, DWORD *an, mbi::out<void *> b, DWORD *bn, DWORD f) override {
        if (flags & PRIMARY && mixer->level != 4) return DSERR_PRIOLEVELNEEDED;
        if (f & 1) GetCurrentPosition(nullptr, &at);        // DSBLOCK_FROMWRITECURSOR
        if (f & 2) bytes = static_cast<DWORD>(sound->bytes.size());
        HRESULT r = lock_ring(sound->bytes, at, bytes, a, an, b, bn);
        if (r >= 0) locks++;
        return r;
    }
    HRESULT Unlock(void *, DWORD, void *, DWORD) override { if (locks > 0) locks--; return S_OK; }
    HRESULT Play(DWORD, DWORD, DWORD f) override {
        Hold h(mixer->lock);
        if (flags & PRIMARY) { if (!(f & 1)) return E_INVALIDARG; mixer->primary_playing = true; return S_OK; }
        looping = (f & 1) != 0;
        if (playing && !done) return S_OK;
        if (done || told >= frames()) rewind(0); else rewind(told);
        playing = true;
        last.clear();
        return S_OK;
    }
    HRESULT Stop() override {
        Hold h(mixer->lock);
        if (flags & PRIMARY) { mixer->primary_playing = false; return S_OK; }
        uint64_t at = cursor() % frames();
        bool was = playing;
        end();
        if (was) rewind(at);
        return S_OK;
    }
    HRESULT SetCurrentPosition(DWORD at) override {
        if (flags & PRIMARY) return DSERR_INVALIDCALL;
        if (at >= sound->bytes.size()) return E_INVALIDARG;
        Hold h(mixer->lock);
        rewind(at / format.frame());
        return S_OK;
    }
    HRESULT SetFormat(const WAVEFORMATEX *w) override {
        if (!(flags & PRIMARY)) return DSERR_INVALIDCALL;
        if (!w) return E_INVALIDARG;
        if (mixer->level < 2) return DSERR_PRIOLEVELNEEDED;
        if (audio::read(w).sample == Sample::none) return DSERR_BADFORMAT;
        Hold h(mixer->lock);
        mixer->primary_format = bytes_of_format(w);     // the mix stays at the device's own format, as since Vista
        return S_OK;
    }
    HRESULT SetVolume(LONG v) override {
        if (!(flags & CTRLVOLUME)) return DSERR_CONTROLUNAVAIL;
        if (v > 0 || v < -10000) return E_INVALIDARG;
        Hold h(mixer->lock);
        (flags & PRIMARY ? mixer->volume : volume) = v;
        return S_OK;
    }
    HRESULT SetPan(LONG v) override {
        if (!(flags & CTRLPAN)) return DSERR_CONTROLUNAVAIL;
        if (v > 10000 || v < -10000) return E_INVALIDARG;
        Hold h(mixer->lock);
        (flags & PRIMARY ? mixer->pan : pan) = v;
        return S_OK;
    }
    HRESULT SetFrequency(DWORD v) override {
        if (!(flags & CTRLFREQUENCY) || flags & PRIMARY) return DSERR_CONTROLUNAVAIL;
        if (v && (v < 100 || v > 200000)) return E_INVALIDARG;
        Hold h(mixer->lock);
        hz = v ? v : format.rate;
        return S_OK;
    }
    HRESULT Restore() override { return S_OK; }
    HRESULT SetFX(DWORD n, mbi::in<DSEFFECTDESC, mbi::times(1)> d, DWORD *results) override {
        if (!(flags & CTRLFX)) return DSERR_CONTROLUNAVAIL;
        if (n > 256 || (n && !d)) return E_INVALIDARG;
        for (DWORD i = 0; i < n; i++) if (d[i].dwSize != sizeof *d.to || d[i].dwFlags & ~3u) return E_INVALIDARG;
        std::vector<SoundEffect *> made;
        for (DWORD i = 0; i < n; i++) {
            SoundEffect *e = new_sound_effect(d[i].guidDSFXClass);
            // All of them or none.
            if (e) { made.push_back(e); e->ready(format.channels, format.rate); }
            if (results) results[i] = !e ? DSFXR_UNKNOWN : flags & LOCDEFER ? DSFXR_UNALLOCATED : DSFXR_LOCSOFTWARE;
        }
        HRESULT r = S_OK;
        if (made.size() < n) { r = E_FAIL; if (results) for (DWORD i = 0; i < n; i++) if (results[i] != DSFXR_UNKNOWN) results[i] = DSFXR_PRESENT; }
        else {
            Hold h(mixer->lock);
            if (playing || locks) r = DSERR_INVALIDCALL;
            else { made.swap(effects); wet.clear(); }
        }
        for (auto *e : made) e->object()->Release();
        return r;
    }
    HRESULT AcquireResources(DWORD, DWORD n, DWORD *results) override {
        if (!(flags & CTRLFX)) return n ? DSERR_CONTROLUNAVAIL : S_OK;
        Hold h(mixer->lock);
        if (n && (n != effects.size() || !results)) return E_INVALIDARG;
        if (results) std::fill_n(results, n, DSFXR_LOCSOFTWARE);
        return S_OK;
    }
    HRESULT GetObjectInPath(const GUID &id, DWORD index, const GUID &iid, mbi::any out) override {
        if (!out) return E_INVALIDARG;
        *out = nullptr;
        if (!(flags & CTRLFX)) return DSERR_CONTROLUNAVAIL;
        Hold h(mixer->lock);
        for (auto *e : effects) if ((id == ALL_OBJECTS || id == e->id) && !index--) return e->object()->QueryInterface(iid, out);
        return DSERR_OBJECTNOTFOUND;
    }

    HRESULT SetNotificationPositions(DWORD n, mbi::in<DSBPOSITIONNOTIFY, mbi::times(1)> p) override {
        if (n && !p) return E_INVALIDARG;
        for (DWORD i = 0; i < n; i++) if (p[i].dwOffset != AT_STOP && p[i].dwOffset >= sound->bytes.size()) return E_INVALIDARG;
        std::vector<Mark> made;
        for (DWORD i = 0; i < n; i++) made.push_back({ p[i].dwOffset, Waitable(p[i].hEventNotify) });
        Hold h(mixer->lock);
        if (playing) return DSERR_INVALIDCALL;
        marks.swap(made);
        return S_OK;
    }

    // IKsPropertySet: what hardware's extensions were asked through. There are none.
    HRESULT Get(const GUID &, ULONG, void *, ULONG, void *, ULONG, ULONG *got) override { if (got) *got = 0; return hr(0x80070492); }
    HRESULT Set(const GUID &, ULONG, void *, ULONG, void *, ULONG) override { return hr(0x80070492); }
    HRESULT QuerySupport(const GUID &, ULONG, ULONG *s) override { if (s) *s = 0; return hr(0x80070492); }

    // IDirectSound3DBuffer. A deferred change waits for the listener's CommitDeferredSettings.
    template <class F> HRESULT change(DWORD apply, F f) { Hold h(mixer->lock); f(later); if (!(apply & DEFERRED)) f(now); return S_OK; }
    HRESULT GetAllParameters(DS3DBUFFER *p) override { if (!p || p->dwSize < 64) return E_INVALIDARG; Hold h(mixer->lock); *p = now; return S_OK; }
    HRESULT GetConeAngles(DWORD *i, DWORD *o) override { if (!i || !o) return E_INVALIDARG; *i = now.dwInsideConeAngle; *o = now.dwOutsideConeAngle; return S_OK; }
    HRESULT GetConeOrientation(D3DVECTOR *v) override { if (!v) return E_INVALIDARG; *v = now.vConeOrientation; return S_OK; }
    HRESULT GetConeOutsideVolume(LONG *v) override { if (!v) return E_INVALIDARG; *v = now.lConeOutsideVolume; return S_OK; }
    HRESULT GetMaxDistance(float *v) override { if (!v) return E_INVALIDARG; *v = now.flMaxDistance; return S_OK; }
    HRESULT GetMinDistance(float *v) override { if (!v) return E_INVALIDARG; *v = now.flMinDistance; return S_OK; }
    HRESULT GetMode(DWORD *v) override { if (!v) return E_INVALIDARG; *v = now.dwMode; return S_OK; }
    HRESULT GetPosition(D3DVECTOR *v) override { if (!v) return E_INVALIDARG; *v = flags & PRIMARY ? mixer->now.vPosition : now.vPosition; return S_OK; }
    HRESULT GetVelocity(D3DVECTOR *v) override { if (!v) return E_INVALIDARG; *v = flags & PRIMARY ? mixer->now.vVelocity : now.vVelocity; return S_OK; }
    HRESULT SetAllParameters(const DS3DBUFFER *p, DWORD a) override { if (!p || p->dwSize < 64) return E_INVALIDARG; return change(a, [&](DS3DBUFFER &b) { b = *p; b.dwSize = 64; }); }
    HRESULT SetConeAngles(DWORD i, DWORD o, DWORD a) override { if (o > 360 || i > o) return E_INVALIDARG; return change(a, [&](DS3DBUFFER &b) { b.dwInsideConeAngle = i; b.dwOutsideConeAngle = o; }); }
    HRESULT SetConeOrientation(float x, float y, float z, DWORD a) override { return change(a, [&](DS3DBUFFER &b) { b.vConeOrientation = { x, y, z }; }); }
    HRESULT SetConeOutsideVolume(LONG v, DWORD a) override { if (v > 0 || v < -10000) return E_INVALIDARG; return change(a, [&](DS3DBUFFER &b) { b.lConeOutsideVolume = v; }); }
    HRESULT SetMaxDistance(float v, DWORD a) override { if (!(v > 0)) return E_INVALIDARG; return change(a, [&](DS3DBUFFER &b) { b.flMaxDistance = v; }); }
    HRESULT SetMinDistance(float v, DWORD a) override { if (!(v > 0)) return E_INVALIDARG; return change(a, [&](DS3DBUFFER &b) { b.flMinDistance = v; }); }
    HRESULT SetMode(DWORD v, DWORD a) override { if (v > 2) return E_INVALIDARG; return change(a, [&](DS3DBUFFER &b) { b.dwMode = v; }); }
    // Both of the interfaces have these two; the listener is the primary buffer's.
    HRESULT SetPosition(float x, float y, float z, DWORD a) override { return flags & PRIMARY ? turn(a, [&](DS3DLISTENER &l) { l.vPosition = { x, y, z }; }) : change(a, [&](DS3DBUFFER &b) { b.vPosition = { x, y, z }; }); }
    HRESULT SetVelocity(float x, float y, float z, DWORD a) override { return flags & PRIMARY ? turn(a, [&](DS3DLISTENER &l) { l.vVelocity = { x, y, z }; }) : change(a, [&](DS3DBUFFER &b) { b.vVelocity = { x, y, z }; }); }

    // IDirectSound3DListener.
    template <class F> HRESULT turn(DWORD apply, F f) { Hold h(mixer->lock); f(mixer->later); if (!(apply & DEFERRED)) f(mixer->now); return S_OK; }
    HRESULT GetAllParameters(DS3DLISTENER *p) override { if (!p || p->dwSize < 64) return E_INVALIDARG; Hold h(mixer->lock); *p = mixer->now; return S_OK; }
    HRESULT GetDistanceFactor(float *v) override { if (!v) return E_INVALIDARG; *v = mixer->now.flDistanceFactor; return S_OK; }
    HRESULT GetDopplerFactor(float *v) override { if (!v) return E_INVALIDARG; *v = mixer->now.flDopplerFactor; return S_OK; }
    HRESULT GetRolloffFactor(float *v) override { if (!v) return E_INVALIDARG; *v = mixer->now.flRolloffFactor; return S_OK; }
    HRESULT GetOrientation(D3DVECTOR *f, D3DVECTOR *t) override { if (!f || !t) return E_INVALIDARG; *f = mixer->now.vOrientFront; *t = mixer->now.vOrientTop; return S_OK; }
    HRESULT SetAllParameters(const DS3DLISTENER *p, DWORD a) override { if (!p || p->dwSize < 64) return E_INVALIDARG; return turn(a, [&](DS3DLISTENER &l) { l = *p; l.dwSize = 64; }); }
    HRESULT SetDistanceFactor(float v, DWORD a) override { if (!(v > 0)) return E_INVALIDARG; return turn(a, [&](DS3DLISTENER &l) { l.flDistanceFactor = v; }); }
    HRESULT SetDopplerFactor(float v, DWORD a) override { if (!(v >= 0 && v <= 10)) return E_INVALIDARG; return turn(a, [&](DS3DLISTENER &l) { l.flDopplerFactor = v; }); }
    HRESULT SetRolloffFactor(float v, DWORD a) override { if (!(v >= 0 && v <= 10)) return E_INVALIDARG; return turn(a, [&](DS3DLISTENER &l) { l.flRolloffFactor = v; }); }
    HRESULT SetOrientation(float fx, float fy, float fz, float tx, float ty, float tz, DWORD a) override { return turn(a, [&](DS3DLISTENER &l) { l.vOrientFront = { fx, fy, fz }; l.vOrientTop = { tx, ty, tz }; }); }
    HRESULT CommitDeferredSettings() override { Hold h(mixer->lock); mixer->now = mixer->later; for (auto *b : mixer->buffers) b->now = b->later; return S_OK; }
};

void Mixer::turn() {
    uint32_t n = format.rate / 100;
    std::vector<float> all(static_cast<size_t>(n) * format.channels);
    for (auto *b : buffers) b->mix(all.data(), n);
    stream->write(all.data(), n);
    written += n;
}
void Mixer::run() {
    pthread_setname_np("mast.dsound");
    realtime();
    while (!ending) {
        dispatch_semaphore_wait(bell, dispatch_time(DISPATCH_TIME_NOW, 100000000));
        if (ending) return;
        Hold h(lock);
        if (again.exchange(false) || (stream && stream->lost())) {
            for (auto *b : buffers) if (b->playing) { uint64_t at = b->mixed; bool d = b->done; b->rewind(at); b->done = d; }
            audio::Device d;
            stream.reset();
            if (follows ? audio::default_device(false, d) : audio::find_device(device.id, false, d)) { device = d; open(); }
        }
        if (!stream) continue;
        while (!ending && stream->waiting() < format.rate / 100 * 2) turn();
        for (auto *b : buffers) if (b->playing) { b->signal(); if (b->done && b->cursor() >= b->mixed) b->end(); }
    }
}

class Sound final : public Object<IDirectSound8> {
    std::shared_ptr<Mixer> mixer;
    bool eight;
    DWORD speakers = 0;
public:
    explicit Sound(bool eight) : eight(eight) {}
    HRESULT QueryInterface(const GUID &iid, mbi::any out) override {
        if (!eight && iid == mbi::iid<IDirectSound8>) { if (out) *out = nullptr; return E_NOINTERFACE; }
        return Object::QueryInterface(iid, out);
    }
    HRESULT Initialize(const GUID *g) override {
        if (mixer) return DSERR_ALREADYINITIALIZED;
        audio::Device d;
        if (!device_for(g, false, d)) return DSERR_NODRIVER;
        mixer = std::make_shared<Mixer>(d, !g || *g == GUID_NULL || *g == DEFAULT_PLAYBACK || *g == DEFAULT_VOICE_PLAYBACK);
        return S_OK;
    }
    HRESULT CreateSoundBuffer(const DSBUFFERDESC *p, IDirectSoundBuffer **out, IUnknown *outer) override {
        if (!out) return E_INVALIDARG;
        *out = nullptr;
        if (!mixer) return DSERR_UNINITIALIZED;
        if (outer) return CLASS_E_NOAGGREGATION;
        if (!p || (p->dwSize != 40 && p->dwSize != 24)) return E_INVALIDARG;    // the older one has no 3D algorithm
        DSBUFFERDESC d = {};
        memcpy(&d, p, p->dwSize);
        if (d.dwFlags & PRIMARY) {
            if (d.dwBufferBytes || d.lpwfxFormat) return E_INVALIDARG;
            auto f = audio::read(reinterpret_cast<const WAVEFORMATEX *>(mixer->primary_format.data()));
            auto s = std::make_shared<Shared>();
            if (!s->bytes.resize(static_cast<size_t>(f.rate / 10) * f.frame())) return E_OUTOFMEMORY;
            *out = new Buffer(mixer, s, d, f, mixer->primary_format);
            return S_OK;
        }
        if (!d.lpwfxFormat || d.dwBufferBytes < 4 || d.dwBufferBytes > 0x0FFFFFFF) return E_INVALIDARG;
        if (d.dwFlags & CTRL3D && d.dwFlags & CTRLPAN) return E_INVALIDARG;
        auto f = audio::read(d.lpwfxFormat);
        if (f.sample == Sample::none || f.rate < 100 || f.rate > 200000) return DSERR_BADFORMAT;
        if (eight && d.dwFlags & CTRL3D && f.channels != 1) return E_INVALIDARG;
        if (d.dwFlags & CTRLFX) {
            // Effects take 8 and 16 bits, one channel or two, and a buffer of 150 ms or more.
            if ((f.sample != Sample::u8 && f.sample != Sample::s16) || f.channels > 2) return DSERR_BADFORMAT;
            if (static_cast<uint64_t>(d.dwBufferBytes) * 1000 < static_cast<uint64_t>(f.rate) * f.frame() * 150) return DSERR_BUFFERTOOSMALL;
        }
        auto s = std::make_shared<Shared>();
        size_t size = d.dwBufferBytes / f.frame() * f.frame();
        if (!size) return E_INVALIDARG;
        if (!s->bytes.resize(size)) return E_OUTOFMEMORY;
        if (f.sample == Sample::u8) memset(s->bytes.data(), 0x80, size);
        *out = new Buffer(mixer, s, d, f, bytes_of_format(d.lpwfxFormat));
        return S_OK;
    }
    HRESULT GetCaps(DSCAPS *c) override {
        if (!c || c->v[0] < sizeof *c) return E_INVALIDARG;
        if (!mixer) return DSERR_UNINITIALIZED;
        *c = {};
        // Certified, continuous rates, primary and secondary buffers in mono and stereo of 8 and 16 bits.
        c->v[0] = 96; c->v[1] = 0x00000F5F; c->v[2] = 100; c->v[3] = 200000; c->v[4] = 1;
        return S_OK;
    }
    HRESULT DuplicateSoundBuffer(IDirectSoundBuffer *of, IDirectSoundBuffer **out) override {
        if (!out) return E_INVALIDARG;
        *out = nullptr;
        if (!mixer) return DSERR_UNINITIALIZED;
        auto *b = static_cast<Buffer *>(static_cast<IDirectSoundBuffer8 *>(of));
        if (!b || b->flags & (PRIMARY | CTRLFX)) return DSERR_INVALIDCALL;
        DSBUFFERDESC d = {};
        d.dwFlags = b->flags;
        auto *n = new Buffer(mixer, b->sound, d, b->format, b->format_bytes);
        Hold h(mixer->lock);
        n->volume = b->volume;
        n->pan = b->pan;
        n->hz = b->hz;
        n->now = n->later = b->now;
        *out = n;
        return S_OK;
    }
    HRESULT SetCooperativeLevel(HWND w, DWORD level) override {
        if (!mixer) return DSERR_UNINITIALIZED;
        if (level < 1 || level > 4) return E_INVALIDARG;
        mixer->level = level;
        mixer->focus(w);
        return S_OK;
    }
    HRESULT Compact() override { return !mixer ? DSERR_UNINITIALIZED : mixer->level < 2 ? DSERR_PRIOLEVELNEEDED : S_OK; }
    HRESULT GetSpeakerConfig(DWORD *out) override {
        if (!out) return E_INVALIDARG;
        if (!mixer) return DSERR_UNINITIALIZED;
        uint32_t n = mixer->device.channels;
        *out = speakers ? speakers : n == 1 ? 2 : n == 4 ? 3 : n == 6 ? 9 : n >= 8 ? 8 : 0x140004;     // stereo at 20 degrees
        return S_OK;
    }
    HRESULT SetSpeakerConfig(DWORD v) override { if (!mixer) return DSERR_UNINITIALIZED; speakers = v; return S_OK; }
    HRESULT VerifyCertification(DWORD *out) override { if (!out) return E_INVALIDARG; if (!mixer) return DSERR_UNINITIALIZED; *out = 0; return S_OK; }
};

class CaptureBuffer final : public Object<IDirectSoundCaptureBuffer8, IDirectSoundNotify> {
    std::mutex lock;
    std::unique_ptr<audio::Stream> stream;
    Reachable bytes;
    std::vector<uint8_t> format_bytes;
    audio::Format format;
    DWORD flags;
    uint64_t taken = 0;                 // bytes, not wrapped
    bool running = false, looping = false;
    std::vector<Mark> marks;
    void turn() {
        Hold h(lock);
        if (!running) return;
        uint64_t before = taken, size = bytes.size();
        for (;;) {
            uint64_t at = taken % size, room = size - at;
            if (!looping) { if (taken >= size) break; room = size - taken; }
            uint32_t n = stream->read(bytes.data() + at, static_cast<uint32_t>(room / format.frame()));
            if (!n) break;
            taken += static_cast<uint64_t>(n) * format.frame();
        }
        for (auto &m : marks) if (m.at != AT_STOP && passed(before, taken, m.at, size)) m.event.set();
        if (!looping && taken >= size) finish();
    }
    void finish() { if (!running) return; running = false; stream->stop(); for (auto &m : marks) if (m.at == AT_STOP) m.event.set(); }
public:
    CaptureBuffer(std::unique_ptr<audio::Stream> s, const audio::Format &f, const DSCBUFFERDESC &d) : stream(std::move(s)), bytes(d.dwBufferBytes / f.frame() * f.frame()), format_bytes(bytes_of_format(d.lpwfxFormat)), format(f), flags(d.dwFlags) { stream->on_turn([this] { turn(); }); }
    ~CaptureBuffer() override { stream.reset(); }
    bool there() const { return !bytes.empty(); }
    HRESULT GetCaps(DSCBCAPS *c) override { if (!c || c->dwSize < sizeof *c) return E_INVALIDARG; c->dwFlags = flags; c->dwBufferBytes = static_cast<DWORD>(bytes.size()); c->dwReserved = 0; return S_OK; }
    HRESULT GetCurrentPosition(DWORD *capture, DWORD *read) override { Hold h(lock); auto at = static_cast<DWORD>(taken % bytes.size()); if (capture) *capture = at; if (read) *read = at; return S_OK; }
    HRESULT GetFormat(WAVEFORMATEX *out, DWORD size, DWORD *written) override { return give_format(format_bytes, out, size, written); }
    HRESULT GetStatus(DWORD *v) override { if (!v) return E_INVALIDARG; Hold h(lock); *v = running ? looping ? 3 : 1 : 0; return S_OK; }
    HRESULT Initialize(IDirectSoundCapture *, const DSCBUFFERDESC *) override { return DSERR_ALREADYINITIALIZED; }
    HRESULT Lock(DWORD at, DWORD n, mbi::out<void *> a, DWORD *an, mbi::out<void *> b, DWORD *bn, DWORD f) override { return lock_ring(bytes, at, f & 2 ? static_cast<DWORD>(bytes.size()) : n, a, an, b, bn); }
    HRESULT Start(DWORD f) override { Hold h(lock); looping = (f & 1) != 0; if (running) return S_OK; if (!looping || taken >= bytes.size()) taken = looping ? taken % bytes.size() : 0; stream->reset(); running = true; return stream->start() ? S_OK : E_FAIL; }
    HRESULT Stop() override { Hold h(lock); finish(); return S_OK; }
    HRESULT Unlock(void *, DWORD, void *, DWORD) override { return S_OK; }
    HRESULT GetObjectInPath(const GUID &, DWORD, const GUID &, mbi::any out) override { if (out) *out = nullptr; return DSERR_OBJECTNOTFOUND; }
    HRESULT GetFXStatus(DWORD, DWORD *) override { return DSERR_OBJECTNOTFOUND; }
    HRESULT SetNotificationPositions(DWORD n, mbi::in<DSBPOSITIONNOTIFY, mbi::times(1)> p) override {
        if (n && !p) return E_INVALIDARG;
        for (DWORD i = 0; i < n; i++) if (p[i].dwOffset != AT_STOP && p[i].dwOffset >= bytes.size()) return E_INVALIDARG;
        std::vector<Mark> made;
        for (DWORD i = 0; i < n; i++) made.push_back({ p[i].dwOffset, Waitable(p[i].hEventNotify) });
        Hold h(lock);
        if (running) return DSERR_INVALIDCALL;
        marks.swap(made);
        return S_OK;
    }
};
class Capture final : public Object<IDirectSoundCapture> {
    audio::Device device;
    bool ready = false;
public:
    HRESULT Initialize(const GUID *g) override { if (ready) return DSERR_ALREADYINITIALIZED; if (!device_for(g, true, device)) return DSERR_NODRIVER; ready = true; return S_OK; }
    HRESULT GetCaps(DSCCAPS *c) override { if (!c || c->dwSize < sizeof *c) return E_INVALIDARG; if (!ready) return DSERR_UNINITIALIZED; c->dwFlags = 0; c->dwFormats = 0xFFFFF; c->dwChannels = device.channels; return S_OK; }
    HRESULT CreateCaptureBuffer(const DSCBUFFERDESC *d, IDirectSoundCaptureBuffer **out, IUnknown *outer) override {
        if (!out) return E_INVALIDARG;
        *out = nullptr;
        if (!ready) return DSERR_UNINITIALIZED;
        if (outer) return CLASS_E_NOAGGREGATION;
        if (!d || d->dwSize < 24 || !d->lpwfxFormat || !d->dwBufferBytes) return E_INVALIDARG;
        auto f = audio::read(d->lpwfxFormat);
        if (f.sample == Sample::none || d->dwBufferBytes < f.frame()) return DSERR_BADFORMAT;
        auto s = audio::open(device, f, f.rate / 5, 0);
        if (!s) return DSERR_ALLOCATED;
        auto *b = new CaptureBuffer(std::move(s), f, *d);
        if (!b->there()) { b->Release(); return E_OUTOFMEMORY; }
        *out = b;
        return S_OK;
    }
};

// Both at once, for programs that speak and listen. What it was made of is found by its QueryInterface.
class FullDuplex final : public Object<IDirectSoundFullDuplex> {
    Ref<Sound> sound;
    Ref<Capture> capture;
public:
    HRESULT QueryInterface(const GUID &iid, mbi::any out) override {
        if (out && sound && (iid == mbi::iid<IDirectSound> || iid == mbi::iid<IDirectSound8>)) return sound->QueryInterface(iid, out);
        if (out && capture && iid == mbi::iid<IDirectSoundCapture>) return capture->QueryInterface(iid, out);
        return Object::QueryInterface(iid, out);
    }
    HRESULT Initialize(const GUID *from, const GUID *to, const DSCBUFFERDESC *in, const DSBUFFERDESC *out, HWND window, DWORD level, IDirectSoundCaptureBuffer8 **recorder, IDirectSoundBuffer8 **player) override {
        if (sound) return DSERR_ALREADYINITIALIZED;
        if (!recorder || !player) return E_INVALIDARG;
        *recorder = nullptr;
        *player = nullptr;
        Ref<Sound> s(new Sound(true));
        Ref<Capture> c(new Capture);
        IDirectSoundCaptureBuffer *a = nullptr;
        IDirectSoundBuffer *b = nullptr;
        HRESULT r = s->Initialize(to);
        if (r >= 0) r = c->Initialize(from);
        if (r >= 0) r = s->SetCooperativeLevel(window, level);
        if (r >= 0) r = c->CreateCaptureBuffer(in, &a, nullptr);
        if (r >= 0 && out && out->dwSize >= 24 && out->dwFlags & PRIMARY) r = E_INVALIDARG;
        if (r >= 0) r = s->CreateSoundBuffer(out, &b, nullptr);
        if (r < 0) { if (a) a->Release(); return r; }
        *recorder = static_cast<IDirectSoundCaptureBuffer8 *>(a);
        *player = static_cast<IDirectSoundBuffer8 *>(b);
        sound = s;
        capture = c;
        return S_OK;
    }
};

// Exports.

HRESULT create(const GUID *g, IDirectSound **out, IUnknown *outer, bool eight) {
    if (!out) return E_INVALIDARG;
    *out = nullptr;
    if (outer) return CLASS_E_NOAGGREGATION;
    auto *s = new Sound(eight);
    HRESULT r = s->Initialize(g);
    if (r < 0) { s->Release(); return r; }
    *out = s;
    return S_OK;
}
HRESULT DirectSoundCreate(const GUID *g, IDirectSound **out, IUnknown *outer) { return create(g, out, outer, false); }
HRESULT DirectSoundCreate8(const GUID *g, IDirectSound8 **out, IUnknown *outer) { IDirectSound *s = nullptr; HRESULT r = out ? create(g, &s, outer, true) : E_INVALIDARG; if (out) *out = static_cast<IDirectSound8 *>(s); return r; }
HRESULT DirectSoundCaptureCreate(const GUID *g, IDirectSoundCapture **out, IUnknown *outer) {
    if (!out) return E_INVALIDARG;
    *out = nullptr;
    if (outer) return CLASS_E_NOAGGREGATION;
    auto *c = new Capture;
    HRESULT r = c->Initialize(g);
    if (r < 0) { c->Release(); return r; }
    *out = c;
    return S_OK;
}
HRESULT DirectSoundFullDuplexCreate(const GUID *from, const GUID *to, const DSCBUFFERDESC *in, const DSBUFFERDESC *play, HWND window, DWORD level, IDirectSoundFullDuplex **out, IDirectSoundCaptureBuffer8 **recorder, IDirectSoundBuffer8 **player, IUnknown *outer) {
    if (!out) return E_INVALIDARG;
    *out = nullptr;
    if (outer) return CLASS_E_NOAGGREGATION;
    auto *d = new FullDuplex;
    HRESULT r = d->Initialize(from, to, in, play, window, level, recorder, player);
    if (r < 0) { d->Release(); return r; }
    *out = d;
    return S_OK;
}
// The callback, whose text and GUID a 32-bit program gets on its stack.
template <class Text> struct TextOf { using type = mbi::string; };
template <> struct TextOf<WCHAR> { using type = mbi::wide; };
template <class Text> using Listener = BOOL (*)(mbi::in<uint32_t, mbi::fixed(4)>, typename TextOf<Text>::type, typename TextOf<Text>::type, void *);
// The default first, by no GUID, then each device. The callback gives FALSE to stop.
template <class Text> HRESULT enumerate(bool input, Listener<Text> callback, void *context) {
    if (!callback) return E_INVALIDARG;
    auto text = [](const std::string &s) { if constexpr (sizeof(Text) == 2) return widen(s); else return s; };
    auto all = audio::devices(input);
    if (all.empty()) return S_OK;
    auto main = text(input ? "Primary Sound Capture Driver" : "Primary Sound Driver"), none = text("");
    if (!callback({ nullptr }, { main.c_str() }, { none.c_str() }, context)) return S_OK;
    for (auto &d : all) {
        GUID g = guid_of_device(d);
        auto name = text((input ? "Microphone (" : "Speakers (") + d.name + ")"), module = text("{0.0." + std::string(input ? "1" : "0") + ".00000000}");
        if (!callback({ &g.a }, { name.c_str() }, { module.c_str() }, context)) break;
    }
    return S_OK;
}
HRESULT DirectSoundEnumerateA(Listener<char> c, void *x) { return enumerate<char>(false, c, x); }
HRESULT DirectSoundEnumerateW(Listener<WCHAR> c, void *x) { return enumerate<WCHAR>(false, c, x); }
HRESULT DirectSoundCaptureEnumerateA(Listener<char> c, void *x) { return enumerate<char>(true, c, x); }
HRESULT DirectSoundCaptureEnumerateW(Listener<WCHAR> c, void *x) { return enumerate<WCHAR>(true, c, x); }
HRESULT GetDeviceID(const GUID *of, GUID *out) {
    if (!of || !out) return E_INVALIDARG;
    bool in = *of == DEFAULT_CAPTURE || *of == DEFAULT_VOICE_CAPTURE;
    if (!in && *of != DEFAULT_PLAYBACK && *of != DEFAULT_VOICE_PLAYBACK) { *out = *of; return S_OK; }
    audio::Device d;
    if (!audio::default_device(in, d)) return DSERR_NODRIVER;
    *out = guid_of_device(d);
    return S_OK;
}
HRESULT CanUnload() { return S_FALSE; }
HRESULT GetClass(const GUID &id, const GUID &iid, mbi::any out) {
    if (!out) return E_POINTER;
    *out = nullptr;
    // An object that CoCreateInstance makes waits for its Initialize.
    if (id == mbi::guid_of("47D4D946-62E8-11CF-93BC-444553540000")) return answer(new Factory([](const GUID &i, mbi::any o) { return answer(new Sound(false), i, o); }), iid, out);
    if (id == mbi::guid_of("3901CC3F-84B5-4FA4-BA35-AA8172B8A09B")) return answer(new Factory([](const GUID &i, mbi::any o) { return answer(new Sound(true), i, o); }), iid, out);
    if (id == mbi::guid_of("B0210780-89CD-11D0-AF08-00A0C925CD16") || id == mbi::guid_of("E4BCAC13-7F99-4908-9A8E-74E3BF24B6E1")) return answer(new Factory([](const GUID &i, mbi::any o) { return answer(new Capture, i, o); }), iid, out);
    if (id == mbi::guid_of("FEA4300C-7959-4147-B26A-2377B9E7A91D")) return answer(new Factory([](const GUID &i, mbi::any o) { return answer(new FullDuplex, i, o); }), iid, out);
    return CLASS_E_CLASSNOTAVAILABLE;
}
constexpr mbi_export at(uint32_t ordinal, mbi_export e) { e.ordinal = ordinal; return e; }

} // namespace

static const mbi_export exports[] = {
    at(1, MBI_EXPORT(DirectSoundCreate, DirectSoundCreate)), at(2, MBI_EXPORT(DirectSoundEnumerateA, DirectSoundEnumerateA)), at(3, MBI_EXPORT(DirectSoundEnumerateW, DirectSoundEnumerateW)),
    at(4, MBI_EXPORT(DllCanUnloadNow, CanUnload)), at(5, MBI_EXPORT(DllGetClassObject, GetClass)), at(6, MBI_EXPORT(DirectSoundCaptureCreate, DirectSoundCaptureCreate)),
    at(7, MBI_EXPORT(DirectSoundCaptureEnumerateA, DirectSoundCaptureEnumerateA)), at(8, MBI_EXPORT(DirectSoundCaptureEnumerateW, DirectSoundCaptureEnumerateW)), at(9, MBI_EXPORT(GetDeviceID, GetDeviceID)),
    at(10, MBI_EXPORT(DirectSoundFullDuplexCreate, DirectSoundFullDuplexCreate)), at(11, MBI_EXPORT(DirectSoundCreate8, DirectSoundCreate8)), at(12, MBI_EXPORT(DirectSoundCaptureCreate8, DirectSoundCaptureCreate)),
};
std::vector<mbi_module> dsound_modules() { return { { "dsound.dll", exports, std::size(exports), "10.0.19041.1" } }; }
std::vector<mbi_interface> dsound_interfaces() {
    std::vector<mbi_interface> all = { mbi::interface<IDirectSound>, mbi::interface<IDirectSound8>, mbi::interface<IDirectSoundBuffer>, mbi::interface<IDirectSoundBuffer8>, mbi::interface<IDirectSound3DListener>, mbi::interface<IDirectSound3DBuffer>,
        mbi::interface<IDirectSoundNotify>, mbi::interface<IDirectSoundCapture>, mbi::interface<IDirectSoundCaptureBuffer>, mbi::interface<IDirectSoundCaptureBuffer8>, mbi::interface<IDirectSoundFullDuplex>, mbi::interface<IKsPropertySet> };
    for (auto &i : sound_effect_interfaces()) all.push_back(i);
    return all;
}
std::vector<mbi_structure> dsound_structures() { return { mbi::structure<DSBUFFERDESC>, mbi::structure<DSBPOSITIONNOTIFY>, mbi::structure<DSEFFECTDESC>, mbi::structure<DSCBUFFERDESC> }; }
