// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// mmdevapi.dll: the Mac's audio devices as Windows' endpoints, and WASAPI's streams on them. From Microsoft's
// documentation of each interface.
//
// The volume that IAudioEndpointVolume sets is of this program's sound alone, not of the Mac. Hardware offload
// and device topology are reported as not there.

#include "wasapi.hpp"
#include "audio.hpp"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <map>
#include <mutex>
#include <thread>
#include <unistd.h>

using audio::Device;
using audio::Sample;

constexpr HRESULT AUDCLNT_E_NOT_INITIALIZED = hr(0x88890001), AUDCLNT_E_ALREADY_INITIALIZED = hr(0x88890002), AUDCLNT_E_WRONG_ENDPOINT_TYPE = hr(0x88890003),
    AUDCLNT_E_DEVICE_INVALIDATED = hr(0x88890004), AUDCLNT_E_NOT_STOPPED = hr(0x88890005), AUDCLNT_E_BUFFER_TOO_LARGE = hr(0x88890006), AUDCLNT_E_OUT_OF_ORDER = hr(0x88890007),
    AUDCLNT_E_UNSUPPORTED_FORMAT = hr(0x88890008), AUDCLNT_E_INVALID_SIZE = hr(0x88890009), AUDCLNT_E_BUFFER_OPERATION_PENDING = hr(0x8889000B), AUDCLNT_E_ENDPOINT_CREATE_FAILED = hr(0x8889000F),
    AUDCLNT_E_EVENTHANDLE_NOT_EXPECTED = hr(0x88890011), AUDCLNT_E_BUFDURATION_PERIOD_NOT_EQUAL = hr(0x88890013), AUDCLNT_E_EVENTHANDLE_NOT_SET = hr(0x88890014),
    AUDCLNT_E_BUFFER_SIZE_ERROR = hr(0x88890016), AUDCLNT_E_INVALID_DEVICE_PERIOD = hr(0x88890020), AUDCLNT_E_INVALID_STREAM_FLAG = hr(0x88890021), AUDCLNT_S_BUFFER_EMPTY = hr(0x08890001);
constexpr DWORD LOOPBACK = 0x20000, EVENTCALLBACK = 0x40000, RATEADJUST = 0x100000, AUTOCONVERTPCM = 0x80000000;
constexpr int32_t SHARED = 0, EXCLUSIVE = 1;
constexpr DWORD DEVICE_ACTIVE = 1, DEVICE_NOTPRESENT = 4;

// A device's name for Windows: which way it goes and an id of its own that stays the same.
std::u16string endpoint_id(const Device &d) {
    uint64_t h[2] = { 0xCBF29CE484222325, 0x84222325CBF29CE4 };
    for (char c : d.id) for (auto &x : h) { x ^= static_cast<uint8_t>(c); x *= 0x100000001B3; x ^= x >> 29; }
    char t[80];
    snprintf(t, sizeof t, "{0.0.%d.00000000}.{%08x-%04x-%04x-%04x-%012llx}", d.input ? 1 : 0, static_cast<uint32_t>(h[0]), static_cast<uint32_t>(h[0] >> 32) & 0xFFFF,
             (static_cast<uint32_t>(h[0] >> 48) & 0x0FFF) | 0x4000, (static_cast<uint32_t>(h[1]) & 0x3FFF) | 0x8000, static_cast<unsigned long long>(h[1] >> 16));
    return widen(t);
}
static HRESULT give_text(mbi::out<WCHAR *> out, const std::u16string &t) { if (!out) return E_POINTER; *out = task_text(t); return *out ? S_OK : E_OUTOFMEMORY; }
static HRESULT give_format(mbi::out<WAVEFORMATEX *> out, const audio::Format &f) {
    auto w = audio::write(f);
    auto *at = static_cast<WAVEFORMATEX *>(task_memory(sizeof w));
    if (!at) return E_OUTOFMEMORY;
    memcpy(at, &w, sizeof w);
    *out = at;
    return S_OK;
}

// Sessions: a volume, a name and those who listen, for the streams of one GUID.
class Client;
struct Session {
    GUID id{}, grouping{};
    std::u16string name, icon;
    float level = 1;
    BOOL mute = 0;
    std::vector<float> channels;
    std::vector<Ref<IAudioSessionEvents>> events;
    int running = 0;
    bool ever = false;
};
// How loud the program's sound is on an endpoint.
struct Volume {
    float level = 1;
    BOOL mute = 0;
    std::vector<float> channels;
    std::vector<Ref<IAudioEndpointVolumeCallback>> callbacks;
};
static std::recursive_mutex state;
static std::map<std::string, std::shared_ptr<Session>> sessions;
static std::map<std::string, std::shared_ptr<Volume>> volumes;
static std::vector<Client *> clients;
static std::vector<Ref<IAudioSessionNotification>> session_watchers;

static std::shared_ptr<Session> session_of(const GUID *id) {
    std::lock_guard g(state);
    GUID k = id ? *id : GUID_NULL;
    auto &s = sessions[std::string(reinterpret_cast<const char *>(&k), 16)];
    if (!s) { s = std::make_shared<Session>(); s->id = k; }
    return s;
}
static std::shared_ptr<Volume> volume_of(const Device &d) {
    std::lock_guard g(state);
    auto &v = volumes[d.id];
    if (!v) { v = std::make_shared<Volume>(); v->channels.assign(d.channels, 1); }
    return v;
}
static void set_volumes();
// Calls each listener without the lock, as it may call back.
template <class T, class F> static void tell(std::vector<Ref<T>> &all, F what) {
    std::vector<Ref<T>> now;
    { std::lock_guard g(state); now = all; }
    for (auto &e : now) what(e.get());
}

class SessionControl final : public Object<IAudioSessionControl2, ISimpleAudioVolume, IChannelAudioVolume> {
    std::shared_ptr<Session> s;
    void changed(const GUID *context) { set_volumes(); tell(s->events, [&](IAudioSessionEvents *e) { e->OnSimpleVolumeChanged(s->level, s->mute, context); }); }
public:
    explicit SessionControl(std::shared_ptr<Session> s) : s(std::move(s)) {}
    HRESULT GetState(int32_t *out) override { if (!out) return E_POINTER; std::lock_guard g(state); *out = s->running > 0 ? 1 : 0; return S_OK; }
    HRESULT GetDisplayName(mbi::out<WCHAR *> out) override { std::lock_guard g(state); return give_text(out, s->name); }
    HRESULT SetDisplayName(const WCHAR *name, const GUID *context) override {
        if (!name) return E_POINTER;
        { std::lock_guard g(state); s->name = name; }
        tell(s->events, [&](IAudioSessionEvents *e) { e->OnDisplayNameChanged(name, context); });
        return S_OK;
    }
    HRESULT GetIconPath(mbi::out<WCHAR *> out) override { std::lock_guard g(state); return give_text(out, s->icon); }
    HRESULT SetIconPath(const WCHAR *path, const GUID *context) override {
        if (!path) return E_POINTER;
        { std::lock_guard g(state); s->icon = path; }
        tell(s->events, [&](IAudioSessionEvents *e) { e->OnIconPathChanged(path, context); });
        return S_OK;
    }
    HRESULT GetGroupingParam(GUID *out) override { if (!out) return E_POINTER; *out = s->grouping; return S_OK; }
    HRESULT SetGroupingParam(const GUID *g, const GUID *context) override {
        if (!g) return E_INVALIDARG;
        s->grouping = *g;
        tell(s->events, [&](IAudioSessionEvents *e) { e->OnGroupingParamChanged(g, context); });
        return S_OK;
    }
    HRESULT RegisterAudioSessionNotification(IAudioSessionEvents *e) override { if (!e) return E_POINTER; std::lock_guard g(state); s->events.push_back(Ref<IAudioSessionEvents>::share(e)); return S_OK; }
    HRESULT UnregisterAudioSessionNotification(IAudioSessionEvents *e) override {
        if (!e) return E_POINTER;
        Ref<IAudioSessionEvents> gone;
        std::lock_guard g(state);
        for (auto i = s->events.begin(); i != s->events.end(); ++i) if (i->get() == e) { gone = *i; s->events.erase(i); return S_OK; }
        return E_NOTFOUND;
    }
    HRESULT GetSessionIdentifier(mbi::out<WCHAR *> out) override { char n[300] = ""; host->program_name(n, sizeof n); return give_text(out, widen(std::string("mast|") + n)); }
    HRESULT GetSessionInstanceIdentifier(mbi::out<WCHAR *> out) override { char n[300] = ""; host->program_name(n, sizeof n); return give_text(out, widen(std::string("mast|") + n + "|1")); }
    HRESULT GetProcessId(DWORD *out) override {
        if (!out) return E_POINTER;
        static mbi_addr f = program_function("kernel32.dll", "GetCurrentProcessId");
        *out = f ? static_cast<DWORD>(host->call_program(f, "I", nullptr)) : 0;
        return S_OK;
    }
    HRESULT IsSystemSoundsSession() override { return S_FALSE; }
    HRESULT SetDuckingPreference(BOOL) override { return S_OK; }
    // ISimpleAudioVolume.
    HRESULT SetMasterVolume(float level, const GUID *context) override {
        if (!(level >= 0 && level <= 1)) return E_INVALIDARG;
        { std::lock_guard g(state); if (s->level == level) return S_OK; s->level = level; }
        changed(context);
        return S_OK;
    }
    HRESULT GetMasterVolume(float *out) override { if (!out) return E_POINTER; *out = s->level; return S_OK; }
    HRESULT SetMute(BOOL mute, const GUID *context) override {
        { std::lock_guard g(state); if ((s->mute != 0) == (mute != 0)) return S_OK; s->mute = mute != 0; }
        changed(context);
        return S_OK;
    }
    HRESULT GetMute(BOOL *out) override { if (!out) return E_POINTER; *out = s->mute; return S_OK; }
    // IChannelAudioVolume.
    HRESULT GetChannelCount(UINT *out) override { if (!out) return E_POINTER; std::lock_guard g(state); *out = static_cast<UINT>(s->channels.size()); return S_OK; }
    HRESULT SetChannelVolume(UINT c, float level, const GUID *context) override {
        std::vector<float> now;
        { std::lock_guard g(state); if (c >= s->channels.size() || !(level >= 0 && level <= 1)) return E_INVALIDARG; s->channels[c] = level; now = s->channels; }
        set_volumes();
        tell(s->events, [&](IAudioSessionEvents *e) { e->OnChannelVolumeChanged(static_cast<DWORD>(now.size()), { now.data() }, c, context); });
        return S_OK;
    }
    HRESULT GetChannelVolume(UINT c, float *out) override { if (!out) return E_POINTER; std::lock_guard g(state); if (c >= s->channels.size()) return E_INVALIDARG; *out = s->channels[c]; return S_OK; }
    HRESULT SetAllVolumes(UINT n, const float *levels, const GUID *context) override {
        if (!levels) return E_POINTER;
        std::vector<float> now;
        { std::lock_guard g(state); if (n != s->channels.size()) return E_INVALIDARG; for (UINT i = 0; i < n; i++) if (!(levels[i] >= 0 && levels[i] <= 1)) return E_INVALIDARG; s->channels.assign(levels, levels + n); now = s->channels; }
        set_volumes();
        tell(s->events, [&](IAudioSessionEvents *e) { e->OnChannelVolumeChanged(n, { now.data() }, n, context); });
        return S_OK;
    }
    HRESULT GetAllVolumes(UINT n, float *out) override { if (!out) return E_POINTER; std::lock_guard g(state); if (n != s->channels.size()) return E_INVALIDARG; std::copy(s->channels.begin(), s->channels.end(), out); return S_OK; }
};

// IAudioClient, and the services that it gives, which keep it.
class Client final : public Object<IAudioClient3> {
public:
    Device device;
    std::shared_ptr<Volume> volume;
    std::shared_ptr<Session> session;
    std::unique_ptr<audio::Stream> stream;
    audio::Format format;
    int32_t mode = SHARED;
    DWORD flags = 0;
    uint32_t frames = 0;                // the buffer that the program knows of
    Waitable event;
    std::mutex lock;                    // of the buffer that the program has
    Reachable staging;
    uint32_t lent = 0;                  // frames that the program has to write or read
    uint64_t taken = 0;                 // frames recorded and read
    bool fresh = true, started = false;
    std::vector<float> levels;          // IAudioStreamVolume's

    explicit Client(const Device &d) : device(d), volume(volume_of(d)) { std::lock_guard g(state); clients.push_back(this); }
    ~Client() override {
        if (started) running(-1);
        { std::lock_guard g(state); clients.erase(std::find(clients.begin(), clients.end(), this)); }
        stream.reset();
    }
    void running(int by) {
        int now;
        { std::lock_guard g(state); int was = session->running; session->running += by; now = session->running; if ((was > 0) == (now > 0)) return; }
        tell(session->events, [&](IAudioSessionEvents *e) { e->OnStateChanged(now > 0 ? 1 : 0); });
    }
    void set_levels() {                 // `state` is held
        if (!stream) return;
        stream->master(volume->mute || session->mute ? 0 : volume->level * session->level);
        for (uint32_t c = 0; c < format.channels; c++)
            stream->volume(c, levels[c] * (c < session->channels.size() ? session->channels[c] : 1) * (c < volume->channels.size() ? volume->channels[c] : 1));
    }
    uint32_t turn() const { return device.shown() / 100; }
    bool same_as_mix(const audio::Format &f) const { return f.rate == device.shown() && f.channels == device.channels; }
    static uint32_t to_frames(REFERENCE_TIME t, uint32_t rate) { return static_cast<uint32_t>((t * rate + 9999999) / 10000000); }

    HRESULT begin(int32_t how, DWORD with, uint32_t count, uint32_t period, const audio::Format &f, const GUID *id) {
        std::lock_guard g(state);
        // A ring of the program's buffer. In exclusive mode with events there are two, one played as the other fills.
        uint32_t ring = how == EXCLUSIVE && with & EVENTCALLBACK ? count * 2 : count;
        stream = audio::open(device, f, ring, period, (with & LOOPBACK) != 0);
        if (!stream) return AUDCLNT_E_ENDPOINT_CREATE_FAILED;
        mode = how;
        flags = with;
        frames = count;
        format = f;
        session = session_of(id);
        if (session->channels.size() < f.channels) session->channels.resize(f.channels, 1);
        levels.assign(f.channels, 1);
        if (!staging.resize(static_cast<size_t>(ring) * f.frame())) { stream.reset(); return E_OUTOFMEMORY; }
        set_levels();
        // The stream calls only while it is there, and it goes before what this uses does.
        if (how != EXCLUSIVE) stream->lenient();
        if (with & EVENTCALLBACK) stream->on_turn([this] { event.set(); });
        if (!session->ever) {
            session->ever = true;
            auto s = session;
            if (!session_watchers.empty()) std::thread([s] {
                Ref<IAudioSessionControl> c(new SessionControl(s));
                tell(session_watchers, [&](IAudioSessionNotification *n) { n->OnSessionCreated(c.get()); });
            }).detach();
        }
        return S_OK;
    }

    HRESULT Initialize(int32_t how, DWORD with, REFERENCE_TIME duration, REFERENCE_TIME period, const WAVEFORMATEX *w, const GUID *id) override {
        if (!w) return E_POINTER;
        if (stream) return AUDCLNT_E_ALREADY_INITIALIZED;
        if (how != SHARED && how != EXCLUSIVE) return E_INVALIDARG;
        if (with & ~0x881F0000u & ~0x70000000u) return E_INVALIDARG;
        if (with & LOOPBACK && (device.input || how == EXCLUSIVE)) return device.input ? AUDCLNT_E_WRONG_ENDPOINT_TYPE : AUDCLNT_E_INVALID_STREAM_FLAG;
        if (duration < 0 || period < 0) return E_INVALIDARG;
        auto f = audio::read(w);
        if (f.sample == Sample::none) return AUDCLNT_E_UNSUPPORTED_FORMAT;
        if (how == SHARED) {
            // With RATEADJUST it may have a rate of its own: Godot 3 opens its streams so.
            auto g = f;
            if (with & RATEADJUST && f.rate >= 8000 && f.rate <= 384000) g.rate = device.shown();
            if (!same_as_mix(g) && !(with & AUTOCONVERTPCM)) return AUDCLNT_E_UNSUPPORTED_FORMAT;
            uint32_t each = to_frames(100000, f.rate), count = to_frames(duration, f.rate);
            count = std::max(count, 2 * each + each / 5);       // Windows gives 22 ms at the least
            if (count > f.rate * 10) return AUDCLNT_E_BUFFER_SIZE_ERROR;
            return begin(how, with, count, 0, f, id);
        }
        if (f.rate < 8000 || f.rate > 384000 || f.channels > std::max(device.channels, 2u)) return AUDCLNT_E_UNSUPPORTED_FORMAT;
        if (!period) period = 100000;
        if (period < 26667 || period > 5000000) return AUDCLNT_E_INVALID_DEVICE_PERIOD;
        if (with & EVENTCALLBACK) { if (duration != period) return AUDCLNT_E_BUFDURATION_PERIOD_NOT_EQUAL; }
        else if (duration < period) duration = period;
        if (duration > (with & EVENTCALLBACK ? 5000000 : 20000000)) return AUDCLNT_E_BUFFER_SIZE_ERROR;
        return begin(how, with, to_frames(duration, f.rate), to_frames(period, device.rate), f, id);
    }
    HRESULT GetBufferSize(UINT *out) override { if (!out) return E_POINTER; if (!stream) return AUDCLNT_E_NOT_INITIALIZED; *out = frames; return S_OK; }
    HRESULT GetStreamLatency(REFERENCE_TIME *out) override { if (!out) return E_POINTER; if (!stream) return AUDCLNT_E_NOT_INITIALIZED; *out = static_cast<REFERENCE_TIME>(stream->latency()) * 10000000 / device.rate; return S_OK; }
    HRESULT GetCurrentPadding(UINT *out) override {
        if (!out) return E_POINTER;
        if (!stream) return AUDCLNT_E_NOT_INITIALIZED;
        if (stream->lost()) return AUDCLNT_E_DEVICE_INVALIDATED;
        *out = mode == EXCLUSIVE && flags & EVENTCALLBACK && !device.input ? std::min(stream->waiting(), frames) : stream->waiting();
        return S_OK;
    }
    HRESULT IsFormatSupported(int32_t how, const WAVEFORMATEX *w, mbi::out<WAVEFORMATEX *> closest) override {
        if (!w || (how == SHARED && !closest)) return E_POINTER;
        if (closest) *closest = nullptr;
        if (how != SHARED && how != EXCLUSIVE) return E_INVALIDARG;
        auto f = audio::read(w);
        if (how == EXCLUSIVE) return f.sample != Sample::none && f.rate >= 8000 && f.rate <= 384000 && f.channels <= std::max(device.channels, 2u) ? S_OK : AUDCLNT_E_UNSUPPORTED_FORMAT;
        if (f.sample != Sample::none && same_as_mix(f)) return S_OK;
        HRESULT r = give_format(closest, device.mix());
        return r == S_OK ? S_FALSE : r;
    }
    HRESULT GetMixFormat(mbi::out<WAVEFORMATEX *> out) override { return out ? give_format(out, device.mix()) : E_POINTER; }
    HRESULT GetDevicePeriod(REFERENCE_TIME *usual, REFERENCE_TIME *least) override {
        if (!usual && !least) return E_POINTER;
        if (usual) *usual = 100000;
        if (least) *least = 30000;
        return S_OK;
    }
    HRESULT Start() override {
        if (!stream) return AUDCLNT_E_NOT_INITIALIZED;
        if (stream->lost()) return AUDCLNT_E_DEVICE_INVALIDATED;
        if (started) return AUDCLNT_E_NOT_STOPPED;
        if (flags & EVENTCALLBACK && !event) return AUDCLNT_E_EVENTHANDLE_NOT_SET;
        if (!stream->start()) return AUDCLNT_E_DEVICE_INVALIDATED;
        started = true;
        running(1);
        return S_OK;
    }
    HRESULT Stop() override {
        if (!stream) return AUDCLNT_E_NOT_INITIALIZED;
        if (!started) return S_FALSE;
        stream->stop();
        started = false;
        running(-1);
        return S_OK;
    }
    HRESULT Reset() override {
        if (!stream) return AUDCLNT_E_NOT_INITIALIZED;
        if (started) return AUDCLNT_E_NOT_STOPPED;
        std::lock_guard g(lock);
        if (lent) return AUDCLNT_E_BUFFER_OPERATION_PENDING;
        stream->reset();
        taken = 0;
        fresh = true;
        return S_OK;
    }
    HRESULT SetEventHandle(HANDLE h) override {
        if (!stream) return AUDCLNT_E_NOT_INITIALIZED;
        if (!(flags & EVENTCALLBACK)) return AUDCLNT_E_EVENTHANDLE_NOT_EXPECTED;
        if (event) return hr(0x800700B7);       // it is set once
        event = Waitable(h);
        return event ? S_OK : E_INVALIDARG;
    }
    HRESULT GetService(const GUID &iid, mbi::any out) override;

    HRESULT IsOffloadCapable(int32_t, BOOL *out) override { if (!out) return E_INVALIDARG; *out = 0; return S_OK; }
    HRESULT SetClientProperties(const AudioClientProperties *p) override { if (!p) return E_POINTER; if (stream) return AUDCLNT_E_ALREADY_INITIALIZED; return p->cbSize < 12 ? E_INVALIDARG : p->bIsOffload ? hr(0x88890022) : S_OK; }
    HRESULT GetBufferSizeLimits(const WAVEFORMATEX *, BOOL, REFERENCE_TIME *, REFERENCE_TIME *) override { return hr(0x88890023); }   // AUDCLNT_E_OFFLOAD_MODE_ONLY

    uint32_t shortest() const { return std::min(std::max(device.smallest, 128u), turn()); }
    HRESULT GetSharedModeEnginePeriod(const WAVEFORMATEX *w, UINT *usual, UINT *fundamental, UINT *least, UINT *most) override {
        if (!w || !usual || !fundamental || !least || !most) return E_POINTER;
        if (!same_as_mix(audio::read(w))) return AUDCLNT_E_UNSUPPORTED_FORMAT;
        *usual = *most = turn();
        *least = shortest();
        // Any count between the two will do, in steps that both are multiples of.
        uint32_t a = *usual, b = *least;
        while (b) { uint32_t c = a % b; a = b; b = c; }
        *fundamental = a;
        return S_OK;
    }
    HRESULT GetCurrentSharedModeEnginePeriod(mbi::out<WAVEFORMATEX *> w, UINT *period) override {
        if (!w || !period) return E_POINTER;
        *period = stream ? static_cast<UINT>(static_cast<uint64_t>(stream->turn()) * device.shown() / device.rate) : turn();
        return give_format(w, device.mix());
    }
    HRESULT InitializeSharedAudioStream(DWORD with, UINT period, const WAVEFORMATEX *w, const GUID *id) override {
        if (!w) return E_POINTER;
        if (stream) return AUDCLNT_E_ALREADY_INITIALIZED;
        if (with & ~EVENTCALLBACK) return AUDCLNT_E_INVALID_STREAM_FLAG;
        auto f = audio::read(w);
        if (f.sample == Sample::none || !same_as_mix(f)) return AUDCLNT_E_UNSUPPORTED_FORMAT;
        if (period < shortest() || period > turn()) return AUDCLNT_E_INVALID_DEVICE_PERIOD;
        return begin(SHARED, with, std::max(period * 2, period + 128), static_cast<uint32_t>(static_cast<uint64_t>(period) * device.rate / device.shown()), f, id);
    }
};
static void set_volumes() { std::lock_guard g(state); for (Client *c : clients) c->set_levels(); }

class Render final : public Object<IAudioRenderClient> {
    Ref<Client> c;
public:
    explicit Render(Client *k) : c(Ref<Client>::share(k)) {}
    HRESULT GetBuffer(UINT count, mbi::out<BYTE *> out) override {
        if (!out) return E_POINTER;
        *out = nullptr;
        std::lock_guard g(c->lock);
        if (c->lent) return AUDCLNT_E_OUT_OF_ORDER;
        if (c->stream->lost()) return AUDCLNT_E_DEVICE_INVALIDATED;
        if (!count) return S_OK;
        if (count > c->stream->room() - c->stream->waiting()) return AUDCLNT_E_BUFFER_TOO_LARGE;
        c->lent = count;
        *out = c->staging.data();
        return S_OK;
    }
    HRESULT ReleaseBuffer(UINT count, DWORD flags) override {
        std::lock_guard g(c->lock);
        if (!c->lent) return count ? AUDCLNT_E_OUT_OF_ORDER : S_OK;
        if (count > c->lent) return AUDCLNT_E_INVALID_SIZE;
        c->lent = 0;
        c->stream->write(flags & 2 ? nullptr : c->staging.data(), count);
        return S_OK;
    }
};
class Capture final : public Object<IAudioCaptureClient> {
    Ref<Client> c;
    // A packet is what one turn of the device's gave, or all there is if that is less.
    uint32_t packet() const {
        if (c->lent) return c->lent;
        auto each = static_cast<uint32_t>((static_cast<uint64_t>(c->stream->turn()) * c->format.rate + c->device.rate - 1) / c->device.rate);
        return std::min(c->stream->waiting(), each);
    }
    bool out = false;
public:
    explicit Capture(Client *k) : c(Ref<Client>::share(k)) {}
    HRESULT GetBuffer(mbi::out<BYTE *> data, UINT *count, DWORD *flags, uint64_t *position, uint64_t *time) override {
        if (!data || !count || !flags) return E_POINTER;
        *data = nullptr;
        *count = 0;
        std::lock_guard g(c->lock);
        if (out) return AUDCLNT_E_OUT_OF_ORDER;
        if (c->stream->lost()) return AUDCLNT_E_DEVICE_INVALIDATED;
        uint32_t n = packet();
        *flags = 0;
        if (!n) return AUDCLNT_S_BUFFER_EMPTY;
        if (!c->lent) { c->stream->read(c->staging.data(), n); c->lent = n; }
        out = true;
        if (c->fresh) { *flags = 1; c->fresh = false; }         // the first follows nothing
        *data = c->staging.data();
        *count = n;
        if (position) *position = c->taken * c->device.shown() / c->format.rate;
        if (time) *time = audio::now() - static_cast<uint64_t>(c->stream->waiting() + n) * 10000000 / c->format.rate;
        return S_OK;
    }
    HRESULT ReleaseBuffer(UINT count) override {
        std::lock_guard g(c->lock);
        if (!out) return count ? AUDCLNT_E_OUT_OF_ORDER : S_OK;
        if (count && count != c->lent) return AUDCLNT_E_INVALID_SIZE;
        out = false;
        if (count) { c->taken += count; c->lent = 0; }
        return S_OK;
    }
    HRESULT GetNextPacketSize(UINT *count) override {
        if (!count) return E_POINTER;
        std::lock_guard g(c->lock);
        if (c->stream->lost()) return AUDCLNT_E_DEVICE_INVALIDATED;
        *count = packet();
        return S_OK;
    }
};
class Clock final : public Object<IAudioClock, IAudioClock2, IAudioClockAdjustment> {
    Ref<Client> c;
public:
    explicit Clock(Client *k) : c(Ref<Client>::share(k)) {}
    HRESULT GetFrequency(uint64_t *out) override { if (!out) return E_POINTER; *out = static_cast<uint64_t>(c->format.rate) * (c->mode == SHARED ? c->format.frame() : 1); return S_OK; }
    HRESULT GetPosition(uint64_t *position, uint64_t *time) override {
        if (!position) return E_POINTER;
        if (c->stream->lost()) return AUDCLNT_E_DEVICE_INVALIDATED;
        *position = c->stream->position(time) * (c->mode == SHARED ? c->format.frame() : 1);
        return S_OK;
    }
    HRESULT GetCharacteristics(DWORD *out) override { if (!out) return E_POINTER; *out = 1; return S_OK; }
    HRESULT GetDevicePosition(uint64_t *position, uint64_t *time) override {
        if (!position) return E_POINTER;
        if (c->stream->lost()) return AUDCLNT_E_DEVICE_INVALIDATED;
        *position = c->stream->position(time) * c->device.shown() / c->format.rate;
        return S_OK;
    }
    HRESULT SetSampleRate(float hz) override {
        if (!(c->flags & RATEADJUST)) return AUDCLNT_E_INVALID_STREAM_FLAG;
        if (!(hz >= 1000 && hz <= 768000)) return E_INVALIDARG;
        c->stream->rate(static_cast<double>(hz));
        return S_OK;
    }
};
class StreamVolume final : public Object<IAudioStreamVolume> {
    Ref<Client> c;
public:
    explicit StreamVolume(Client *k) : c(Ref<Client>::share(k)) {}
    HRESULT GetChannelCount(UINT *out) override { if (!out) return E_POINTER; *out = c->format.channels; return S_OK; }
    HRESULT SetChannelVolume(UINT i, float v) override { std::lock_guard g(state); if (i >= c->levels.size() || !(v >= 0 && v <= 1)) return E_INVALIDARG; c->levels[i] = v; c->set_levels(); return S_OK; }
    HRESULT GetChannelVolume(UINT i, float *out) override { if (!out) return E_POINTER; std::lock_guard g(state); if (i >= c->levels.size()) return E_INVALIDARG; *out = c->levels[i]; return S_OK; }
    HRESULT SetAllVolumes(UINT n, const float *v) override {
        if (!v) return E_POINTER;
        std::lock_guard g(state);
        if (n != c->levels.size()) return E_INVALIDARG;
        for (UINT i = 0; i < n; i++) if (!(v[i] >= 0 && v[i] <= 1)) return E_INVALIDARG;
        c->levels.assign(v, v + n);
        c->set_levels();
        return S_OK;
    }
    HRESULT GetAllVolumes(UINT n, float *out) override { if (!out) return E_POINTER; std::lock_guard g(state); if (n != c->levels.size()) return E_INVALIDARG; std::copy(c->levels.begin(), c->levels.end(), out); return S_OK; }
};
HRESULT Client::GetService(const GUID &iid, mbi::any out) {
    if (!out) return E_POINTER;
    *out = nullptr;
    if (!stream) return AUDCLNT_E_NOT_INITIALIZED;
    bool records = device.input || flags & LOOPBACK;
    if (iid == mbi::iid<IAudioRenderClient>) return records ? AUDCLNT_E_WRONG_ENDPOINT_TYPE : answer(new Render(this), iid, out);
    if (iid == mbi::iid<IAudioCaptureClient>) return !records ? AUDCLNT_E_WRONG_ENDPOINT_TYPE : answer(new Capture(this), iid, out);
    if (iid == mbi::iid<IAudioClock> || iid == mbi::iid<IAudioClock2> || iid == mbi::iid<IAudioClockAdjustment>) return answer(new Clock(this), iid, out);
    if (iid == mbi::iid<IAudioStreamVolume>) return answer(new StreamVolume(this), iid, out);
    if (iid == mbi::iid<ISimpleAudioVolume> || iid == mbi::iid<IChannelAudioVolume> || iid == mbi::iid<IAudioSessionControl> || iid == mbi::iid<IAudioSessionControl2>)
        return answer(new SessionControl(session), iid, out);
    return E_NOINTERFACE;
}

// Spatial sound. A program plays each speaker's channel by an object of its own and Mast puts them together for the speakers that there
// are. Objects that move are for headphones with a format such as Windows Sonic turned on. Here it is as on a PC with none: there are 0
// of them, and programs place their sounds themselves.
constexpr HRESULT SPTLAUDCLNT_E_DESTROYED = hr(0x88890100), SPTLAUDCLNT_E_OUT_OF_ORDER = hr(0x88890101), SPTLAUDCLNT_E_RESOURCES_INVALIDATED = hr(0x88890102),
    SPTLAUDCLNT_E_NO_MORE_OBJECTS = hr(0x88890103), SPTLAUDCLNT_E_PROPERTY_NOT_SUPPORTED = hr(0x88890104), SPTLAUDCLNT_E_METADATA_FORMAT_NOT_SUPPORTED = hr(0x88890106),
    SPTLAUDCLNT_E_STREAM_NOT_AVAILABLE = hr(0x88890107), SPTLAUDCLNT_E_STATIC_OBJECT_NOT_AVAILABLE = hr(0x8889010B), SPTLAUDCLNT_E_OBJECT_ALREADY_ACTIVE = hr(0x8889010C),
    SPTLAUDCLNT_E_STREAM_NOT_STOPPED = hr(0x8889010A);
constexpr uint32_t SPATIAL_RATE = 48000, SPATIAL_FRAMES = 480, BED = 0x73F, BED_SPEAKERS = 9;
// The speakers of AudioObjectType, from bit 1 on: which of Windows' speakers it is or, for those above and below, is played by, and where it
// is, in metres from the middle of the head: to the right, up, and back.
struct Speaker { uint32_t speaker; float x, y, z; };
static constexpr Speaker speakers[] = {
    { 0x1, -0.5f, 0, -0.866f }, { 0x2, 0.5f, 0, -0.866f }, { 0x4, 0, 0, -1 }, { 0x8, 0, 0, -1 }, { 0x200, -1, 0, 0 }, { 0x400, 1, 0, 0 }, { 0x10, -0.707f, 0, 0.707f }, { 0x20, 0.707f, 0, 0.707f },
    { 0x1, -0.5f, 0.707f, -0.5f }, { 0x2, 0.5f, 0.707f, -0.5f }, { 0x10, -0.5f, 0.707f, 0.5f }, { 0x20, 0.5f, 0.707f, 0.5f },
    { 0x1, -0.5f, -0.707f, -0.5f }, { 0x2, 0.5f, -0.707f, -0.5f }, { 0x10, -0.5f, -0.707f, 0.5f }, { 0x20, 0.5f, -0.707f, 0.5f },
    { 0x100, 0, 0, 1 }, { 0x1, -0.5f, 0, -0.866f }, { 0x2, 0.5f, 0, -0.866f } };
static const Speaker *speaker_of(int32_t type) {
    auto t = static_cast<uint32_t>(type);
    if (t < 2 || t & (t - 1) || t >> (std::size(speakers) + 1)) return nullptr;
    return &speakers[__builtin_ctz(t) - 1];
}
static bool object_format(const WAVEFORMATEX *w) { auto f = audio::read(w); return f.sample == Sample::f32 && f.channels == 1 && f.rate == SPATIAL_RATE; }

class SpatialObject;
struct Bed {                            // what a stream and its objects share
    std::mutex lock;
    std::vector<SpatialObject *> objects;
    bool updating = false, gone = false;
};
class SpatialObject final : public Object<ISpatialAudioObject> {
public:
    std::shared_ptr<Bed> bed;
    int32_t type;
    Reachable samples{ SPATIAL_FRAMES * sizeof(float) };
    float volume = 1;
    uint32_t end = SPATIAL_FRAMES;      // frames that this turn has of it
    bool active = true, begun = false, given = false, last = false;

    SpatialObject(std::shared_ptr<Bed> b, int32_t t) : bed(std::move(b)), type(t) {}    // the bed's lock is held
    ~SpatialObject() override { std::lock_guard g(bed->lock); std::erase(bed->objects, this); }
    HRESULT may() const { return bed->gone ? SPTLAUDCLNT_E_DESTROYED : !active ? SPTLAUDCLNT_E_RESOURCES_INVALIDATED : !bed->updating ? SPTLAUDCLNT_E_OUT_OF_ORDER : S_OK; }
    HRESULT GetBuffer(mbi::out<BYTE *> out, UINT *bytes) override {
        if (!out || !bytes) return E_POINTER;
        *out = nullptr;
        *bytes = 0;
        std::lock_guard g(bed->lock);
        if (HRESULT r = may(); r != S_OK) return r;
        if (!samples.data()) return E_OUTOFMEMORY;
        if (!given) memset(samples.data(), 0, samples.size());
        begun = given = true;
        *out = samples.data();
        *bytes = static_cast<UINT>(samples.size());
        return S_OK;
    }
    HRESULT SetEndOfStream(UINT frames) override {
        std::lock_guard g(bed->lock);
        if (HRESULT r = may(); r != S_OK) return r;
        if (frames > SPATIAL_FRAMES) return E_INVALIDARG;
        end = frames;
        last = true;
        return S_OK;
    }
    HRESULT IsActive(BOOL *out) override { if (!out) return E_POINTER; std::lock_guard g(bed->lock); *out = active && !bed->gone; return S_OK; }
    HRESULT GetAudioObjectType(int32_t *out) override { if (!out) return E_POINTER; *out = type; return S_OK; }
    HRESULT SetPosition(float, float, float) override { std::lock_guard g(bed->lock); HRESULT r = may(); return r != S_OK ? r : SPTLAUDCLNT_E_PROPERTY_NOT_SUPPORTED; }
    HRESULT SetVolume(float v) override {
        std::lock_guard g(bed->lock);
        if (HRESULT r = may(); r != S_OK) return r;
        if (!(v >= 0 && v <= 1)) return E_INVALIDARG;
        volume = v;
        return S_OK;
    }
};
class SpatialStream final : public Object<ISpatialAudioObjectRenderStream> {
    std::shared_ptr<Bed> bed = std::make_shared<Bed>();
    Waitable event;                     // goes after the client, whose stream sets it
    Ref<Client> client;
    uint32_t allowed, full = 0;
    std::vector<float> gains, mixed;
    // The device takes other counts than an object's turn has: the program is asked each time that there is room for one.
    void ask() const { if (client->stream->waiting() + SPATIAL_FRAMES <= full) event.set(); }
public:
    SpatialStream(const Device &d, uint32_t types, Waitable e) : event(std::move(e)), client(new Client(d)), allowed(types) {}
    ~SpatialStream() override {
        // A clock of the stream's may outlive it.
        if (client->stream) { client->Stop(); client->stream->on_turn({}); }
        std::lock_guard g(bed->lock);
        bed->gone = true;
    }
    HRESULT open() {
        const Device &d = client->device;
        audio::Format f{ Sample::f32, d.channels, SPATIAL_RATE, d.mask };
        uint32_t turn = SPATIAL_FRAMES * 2;
        HRESULT r = client->begin(SHARED, 0, turn * 8, 0, f, nullptr);
        if (r != S_OK) return r;
        turn = static_cast<uint32_t>((static_cast<uint64_t>(client->stream->turn()) * SPATIAL_RATE + d.rate - 1) / d.rate);
        full = std::min(std::max(2 * SPATIAL_FRAMES, turn + SPATIAL_FRAMES), client->stream->room());
        gains = audio::matrix(BED_SPEAKERS, BED, d.channels, d.mask);
        client->stream->on_turn([this] { ask(); });
        return S_OK;
    }
    HRESULT GetAvailableDynamicObjectCount(UINT *out) override { if (!out) return E_POINTER; *out = 0; return S_OK; }
    HRESULT GetService(const GUID &iid, mbi::any out) override {
        if (!out) return E_POINTER;
        *out = nullptr;
        if (iid == mbi::iid<IAudioRenderClient> || iid == mbi::iid<IAudioCaptureClient>) return E_NOINTERFACE;
        return client->GetService(iid, out);
    }
    HRESULT Start() override {
        HRESULT r = client->Start();
        if (r == AUDCLNT_E_NOT_STOPPED) return SPTLAUDCLNT_E_STREAM_NOT_STOPPED;
        if (r == S_OK) ask();
        return r;
    }
    HRESULT Stop() override { client->Stop(); return S_OK; }
    HRESULT Reset() override {
        if (client->started) return SPTLAUDCLNT_E_STREAM_NOT_STOPPED;
        { std::lock_guard g(bed->lock); bed->updating = false; for (auto *o : bed->objects) o->active = false; bed->objects.clear(); }
        return client->Reset();
    }
    HRESULT BeginUpdatingAudioObjects(UINT *dynamic, UINT *frames) override {
        if (!dynamic || !frames) return E_POINTER;
        *dynamic = *frames = 0;
        std::lock_guard g(bed->lock);
        if (client->stream->lost()) return AUDCLNT_E_DEVICE_INVALIDATED;
        if (bed->updating) return SPTLAUDCLNT_E_OUT_OF_ORDER;
        bed->updating = true;
        *frames = SPATIAL_FRAMES;
        return S_OK;
    }
    HRESULT ActivateSpatialAudioObject(int32_t type, ISpatialAudioObject **out) override {
        if (!out) return E_POINTER;
        *out = nullptr;
        if (type == 1) return SPTLAUDCLNT_E_NO_MORE_OBJECTS;
        if (type && !speaker_of(type)) return E_INVALIDARG;
        std::lock_guard g(bed->lock);
        if (client->stream->lost()) return AUDCLNT_E_DEVICE_INVALIDATED;
        if (type && !(allowed & static_cast<uint32_t>(type))) return SPTLAUDCLNT_E_STATIC_OBJECT_NOT_AVAILABLE;
        for (auto *o : bed->objects) if (type && o->active && o->type == type) return SPTLAUDCLNT_E_OBJECT_ALREADY_ACTIVE;
        auto *o = new SpatialObject(bed, type);
        bed->objects.push_back(o);
        *out = o;
        return S_OK;
    }
    HRESULT EndUpdatingAudioObjects() override {
        std::lock_guard g(bed->lock);
        if (!bed->updating) return SPTLAUDCLNT_E_OUT_OF_ORDER;
        bed->updating = false;
        uint32_t channels = client->format.channels;
        mixed.assign(static_cast<size_t>(SPATIAL_FRAMES) * channels, 0);
        for (auto *o : bed->objects) {
            if (!o->active || !o->begun) continue;
            if (o->given) {
                auto *in = reinterpret_cast<const float *>(o->samples.data());
                // One that belongs to no speaker is in both front ones.
                for (uint32_t s : { o->type ? speaker_of(o->type)->speaker : 1u, o->type ? 0u : 2u }) {
                    if (!s) continue;
                    uint32_t column = static_cast<uint32_t>(__builtin_popcount(BED & (s - 1)));
                    for (uint32_t c = 0; c < channels; c++) {
                        float g = gains[c * BED_SPEAKERS + column] * o->volume;
                        if (g != 0) for (uint32_t i = 0; i < o->end; i++) mixed[i * channels + c] += in[i] * g;
                    }
                }
            }
            // One that the program left out of a turn has ended.
            if (o->last || !o->given) o->active = false;
            o->given = false;
        }
        if (client->stream->lost()) return AUDCLNT_E_DEVICE_INVALIDATED;
        client->stream->write(mixed.data(), SPATIAL_FRAMES);
        ask();
        return S_OK;
    }
};
class SpatialFormats final : public Object<IAudioFormatEnumerator> {
public:
    HRESULT GetCount(UINT *out) override { if (!out) return E_POINTER; *out = 1; return S_OK; }
    HRESULT GetFormat(UINT i, mbi::out<WAVEFORMATEX *> out) override {
        if (!out) return E_POINTER;
        *out = nullptr;
        if (i) return E_INVALIDARG;
        auto *it = static_cast<WAVEFORMATEX *>(task_memory(sizeof(WAVEFORMATEX)));
        if (!it) return E_OUTOFMEMORY;
        *it = { WAVE_FORMAT_IEEE_FLOAT, 1, SPATIAL_RATE, SPATIAL_RATE * 4, 4, 32, 0 };
        *out = it;
        return S_OK;
    }
};
class SpatialClient final : public Object<ISpatialAudioClient> {
    Device d;
public:
    explicit SpatialClient(Device d) : d(std::move(d)) {}
    HRESULT GetStaticObjectPosition(int32_t type, float *x, float *y, float *z) override {
        if (!x || !y || !z) return E_POINTER;
        auto *s = speaker_of(type);
        if (!s) return E_INVALIDARG;
        *x = s->x; *y = s->y; *z = s->z;
        return S_OK;
    }
    HRESULT GetNativeStaticObjectTypeMask(int32_t *out) override {
        if (!out) return E_POINTER;
        uint32_t there = d.mask ? d.mask : audio::default_mask(d.channels), types = 0;
        for (uint32_t i = 0; i < std::size(speakers); i++) if ((i < 8 || i == 16) && there & speakers[i].speaker) types |= 2u << i;
        *out = static_cast<int32_t>(types ? types : 6);
        return S_OK;
    }
    HRESULT GetMaxDynamicObjectCount(UINT *out) override { if (!out) return E_POINTER; *out = 0; return S_OK; }
    HRESULT GetSupportedAudioObjectFormatEnumerator(IAudioFormatEnumerator **out) override { if (!out) return E_POINTER; *out = new SpatialFormats; return S_OK; }
    HRESULT GetMaxFrameCount(const WAVEFORMATEX *w, UINT *out) override { if (!w || !out) return E_POINTER; *out = 0; if (!object_format(w)) return AUDCLNT_E_UNSUPPORTED_FORMAT; *out = SPATIAL_FRAMES; return S_OK; }
    HRESULT IsAudioObjectFormatSupported(const WAVEFORMATEX *w) override { return !w ? E_POINTER : object_format(w) ? S_OK : AUDCLNT_E_UNSUPPORTED_FORMAT; }
    HRESULT IsSpatialAudioStreamAvailable(const GUID &iid, const PROPVARIANT *more) override {
        if (!(iid == mbi::iid<ISpatialAudioObjectRenderStream>)) return SPTLAUDCLNT_E_STREAM_NOT_AVAILABLE;
        return more && more->vt ? SPTLAUDCLNT_E_METADATA_FORMAT_NOT_SUPPORTED : S_OK;
    }
    HRESULT ActivateSpatialAudioStream(mbi::in<PROPVARIANT> p, const GUID &iid, mbi::any out) override {
        if (!p || !out) return E_POINTER;
        *out = nullptr;
        // SpatialAudioObjectRenderStreamActivationParams, which is no memory that types could describe. The object that hears of the count of
        // moving objects never has anything to hear.
        struct Wide { const WAVEFORMATEX *format; uint32_t types, least, most; int32_t category; uint64_t event, listener; };
        struct Narrow { uint32_t format, types, least, most; int32_t category; uint32_t event, listener; };
        static_assert(sizeof(Wide) == 40 && sizeof(Narrow) == 28);
        BLOB b;
        memcpy(&b, &p->blob, sizeof b);
        if (p->vt != 65 || !b.pBlobData || b.cbSize != (host->narrow ? sizeof(Narrow) : sizeof(Wide))) return E_INVALIDARG;
        Wide w;
        if (host->narrow) {
            Narrow n;
            memcpy(&n, b.pBlobData, sizeof n);
            w = { reinterpret_cast<const WAVEFORMATEX *>(static_cast<uintptr_t>(n.format)), n.types, n.least, n.most, n.category, host->handle_from_program(n.event), 0 };
        } else memcpy(&w, b.pBlobData, sizeof w);
        if (!(iid == mbi::iid<ISpatialAudioObjectRenderStream> || iid == mbi::iid<ISpatialAudioObjectRenderStreamBase>)) return SPTLAUDCLNT_E_STREAM_NOT_AVAILABLE;
        if (!w.format || w.least > w.most || w.types & 1) return E_INVALIDARG;
        if (!object_format(w.format)) return AUDCLNT_E_UNSUPPORTED_FORMAT;
        if (w.least) return SPTLAUDCLNT_E_NO_MORE_OBJECTS;
        Waitable event(w.event);
        if (!event) return E_INVALIDARG;
        Device now;
        if (!audio::find_device(d.id, false, now)) return AUDCLNT_E_DEVICE_INVALIDATED;
        Ref<SpatialStream> s(new SpatialStream(now, w.types, std::move(event)));
        if (HRESULT r = s->open(); r != S_OK) return r;
        return s->QueryInterface(iid, out);
    }
};

class SessionList final : public Object<IAudioSessionEnumerator> {
    std::vector<std::shared_ptr<Session>> all;
public:
    SessionList() { std::lock_guard g(state); for (auto &s : sessions) if (s.second->ever) all.push_back(s.second); }
    HRESULT GetCount(int32_t *out) override { if (!out) return E_POINTER; *out = static_cast<int32_t>(all.size()); return S_OK; }
    HRESULT GetSession(int32_t i, IAudioSessionControl **out) override {
        if (!out) return E_POINTER;
        *out = nullptr;
        if (i < 0 || static_cast<size_t>(i) >= all.size()) return E_INVALIDARG;
        *out = new SessionControl(all[static_cast<size_t>(i)]);
        return S_OK;
    }
};
class SessionManager final : public Object<IAudioSessionManager2> {
public:
    HRESULT GetAudioSessionControl(const GUID *id, DWORD, IAudioSessionControl **out) override { if (!out) return E_POINTER; *out = new SessionControl(session_of(id)); return S_OK; }
    HRESULT GetSimpleAudioVolume(const GUID *id, DWORD, ISimpleAudioVolume **out) override { if (!out) return E_POINTER; *out = new SessionControl(session_of(id)); return S_OK; }
    HRESULT GetSessionEnumerator(IAudioSessionEnumerator **out) override { if (!out) return E_POINTER; *out = new SessionList; return S_OK; }
    HRESULT RegisterSessionNotification(IAudioSessionNotification *n) override { if (!n) return E_POINTER; std::lock_guard g(state); session_watchers.push_back(Ref<IAudioSessionNotification>::share(n)); return S_OK; }
    HRESULT UnregisterSessionNotification(IAudioSessionNotification *n) override {
        Ref<IAudioSessionNotification> gone;
        std::lock_guard g(state);
        for (auto i = session_watchers.begin(); i != session_watchers.end(); ++i) if (i->get() == n) { gone = *i; session_watchers.erase(i); return S_OK; }
        return E_NOTFOUND;
    }
    // Nothing here lowers other programs' sound, so nobody is told of it.
    HRESULT RegisterDuckNotification(const WCHAR *, IAudioVolumeDuckNotification *n) override { return n ? S_OK : E_POINTER; }
    HRESULT UnregisterDuckNotification(IAudioVolumeDuckNotification *n) override { return n ? S_OK : E_POINTER; }
};

// From -65.25 dB, which is silence, to 0.
static float to_db(float level) { return level <= 0 ? -65.25f : std::max(-65.25f, 20 * std::log10(level)); }
static float from_db(float db) { return db <= -65.25f ? 0 : std::pow(10.0f, db / 20); }
class EndpointVolume final : public Object<IAudioEndpointVolume> {
    std::shared_ptr<Volume> v;
    HRESULT changed(const GUID *context) {
        set_volumes();
        Reachable b;
        {
            std::lock_guard g(state);
            size_t n = v->channels.size();
            if (!b.resize(sizeof(AUDIO_VOLUME_NOTIFICATION_DATA) + n * 4)) return E_OUTOFMEMORY;
            auto *d = reinterpret_cast<AUDIO_VOLUME_NOTIFICATION_DATA *>(b.data());
            d->guidEventContext = context ? *context : GUID_NULL;
            d->bMuted = v->mute;
            d->fMasterVolume = v->level;
            d->nChannels = static_cast<UINT>(n);
            for (size_t i = 0; i < n; i++) memcpy(b.data() + offsetof(AUDIO_VOLUME_NOTIFICATION_DATA, afChannelVolumes) + 4 * i, &v->channels[i], 4);
        }
        tell(v->callbacks, [&](IAudioEndpointVolumeCallback *c) { c->OnNotify(reinterpret_cast<AUDIO_VOLUME_NOTIFICATION_DATA *>(b.data())); });
        return S_OK;
    }
public:
    explicit EndpointVolume(std::shared_ptr<Volume> v) : v(std::move(v)) {}
    HRESULT RegisterControlChangeNotify(IAudioEndpointVolumeCallback *c) override { if (!c) return E_POINTER; std::lock_guard g(state); v->callbacks.push_back(Ref<IAudioEndpointVolumeCallback>::share(c)); return S_OK; }
    HRESULT UnregisterControlChangeNotify(IAudioEndpointVolumeCallback *c) override {
        Ref<IAudioEndpointVolumeCallback> gone;
        std::lock_guard g(state);
        for (auto i = v->callbacks.begin(); i != v->callbacks.end(); ++i) if (i->get() == c) { gone = *i; v->callbacks.erase(i); return S_OK; }
        return E_NOTFOUND;
    }
    HRESULT GetChannelCount(UINT *out) override { if (!out) return E_POINTER; *out = static_cast<UINT>(v->channels.size()); return S_OK; }
    HRESULT SetMasterVolumeLevel(float db, const GUID *g) override { return db >= -65.25f && db <= 0 ? SetMasterVolumeLevelScalar(from_db(db), g) : E_INVALIDARG; }
    HRESULT SetMasterVolumeLevelScalar(float level, const GUID *context) override { if (!(level >= 0 && level <= 1)) return E_INVALIDARG; { std::lock_guard g(state); v->level = level; } return changed(context); }
    HRESULT GetMasterVolumeLevel(float *out) override { if (!out) return E_POINTER; *out = to_db(v->level); return S_OK; }
    HRESULT GetMasterVolumeLevelScalar(float *out) override { if (!out) return E_POINTER; *out = v->level; return S_OK; }
    HRESULT SetChannelVolumeLevel(UINT c, float db, const GUID *g) override { return db >= -65.25f && db <= 0 ? SetChannelVolumeLevelScalar(c, from_db(db), g) : E_INVALIDARG; }
    HRESULT SetChannelVolumeLevelScalar(UINT c, float level, const GUID *context) override { if (c >= v->channels.size() || !(level >= 0 && level <= 1)) return E_INVALIDARG; { std::lock_guard g(state); v->channels[c] = level; } return changed(context); }
    HRESULT GetChannelVolumeLevel(UINT c, float *out) override { if (!out) return E_POINTER; if (c >= v->channels.size()) return E_INVALIDARG; *out = to_db(v->channels[c]); return S_OK; }
    HRESULT GetChannelVolumeLevelScalar(UINT c, float *out) override { if (!out) return E_POINTER; if (c >= v->channels.size()) return E_INVALIDARG; *out = v->channels[c]; return S_OK; }
    HRESULT SetMute(BOOL mute, const GUID *context) override { if ((v->mute != 0) == (mute != 0)) return S_FALSE; { std::lock_guard g(state); v->mute = mute != 0; } return changed(context); }
    HRESULT GetMute(BOOL *out) override { if (!out) return E_POINTER; *out = v->mute; return S_OK; }
    HRESULT GetVolumeStepInfo(UINT *step, UINT *count) override { if (!step && !count) return E_POINTER; if (step) *step = static_cast<UINT>(std::lround(v->level * 50)); if (count) *count = 51; return S_OK; }
    HRESULT VolumeStepUp(const GUID *g) override { return SetMasterVolumeLevelScalar(std::min(1.0f, v->level + 0.02f), g); }
    HRESULT VolumeStepDown(const GUID *g) override { return SetMasterVolumeLevelScalar(std::max(0.0f, v->level - 0.02f), g); }
    HRESULT QueryHardwareSupport(DWORD *out) override { if (!out) return E_POINTER; *out = 0; return S_OK; }
    HRESULT GetVolumeRange(float *least, float *most, float *step) override { if (!least || !most || !step) return E_POINTER; *least = -65.25f; *most = 0; *step = 0.03125f; return S_OK; }
};
class Meter final : public Object<IAudioMeterInformation> {
    Device d;
    std::vector<float> look() const {
        std::vector<float> p(d.channels);
        std::lock_guard g(state);
        for (Client *c : clients) if (c->device.id == d.id && c->stream) for (uint32_t i = 0; i < d.channels; i++) p[i] = std::max(p[i], std::min(1.0f, c->stream->peak(std::min(i, c->format.channels - 1))));
        return p;
    }
public:
    explicit Meter(const Device &d) : d(d) {}
    HRESULT GetPeakValue(float *out) override { if (!out) return E_POINTER; auto p = look(); *out = *std::max_element(p.begin(), p.end()); return S_OK; }
    HRESULT GetMeteringChannelCount(UINT *out) override { if (!out) return E_POINTER; *out = d.channels; return S_OK; }
    HRESULT GetChannelsPeakValues(UINT n, float *out) override { if (!out) return E_POINTER; if (n != d.channels) return E_INVALIDARG; auto p = look(); std::copy(p.begin(), p.end(), out); return S_OK; }
    HRESULT QueryHardwareSupport(DWORD *out) override { if (!out) return E_POINTER; *out = 0; return S_OK; }
};

// Devices.

constexpr GUID DEVICE_KEYS = mbi::guid_of("A45C254E-DF1C-4EFD-8020-67D146A850E0"), INTERFACE_KEYS = mbi::guid_of("026E516E-B814-414B-83CD-856D6FEF4822"),
    ENDPOINT_KEYS = mbi::guid_of("1DA5D803-D492-4EDD-8C23-E0C0FFEE7F0E"), ENGINE_KEYS = mbi::guid_of("F19F064D-082C-4E27-BC73-6882A1BB8E4C");
constexpr WORD VT_UI4 = 19, VT_LPWSTR = 31, VT_BLOB = 65;
class Properties final : public Object<IPropertyStore> {
    Device d;
    static constexpr PROPERTYKEY keys[] = { { DEVICE_KEYS, 14 }, { DEVICE_KEYS, 2 }, { INTERFACE_KEYS, 2 }, { ENDPOINT_KEYS, 0 }, { ENDPOINT_KEYS, 3 }, { ENDPOINT_KEYS, 4 }, { ENGINE_KEYS, 0 } };
public:
    explicit Properties(const Device &d) : d(d) {}
    HRESULT GetCount(DWORD *out) override { if (!out) return E_POINTER; *out = std::size(keys); return S_OK; }
    HRESULT GetAt(DWORD i, PROPERTYKEY *out) override { if (!out) return E_POINTER; if (i >= std::size(keys)) return E_INVALIDARG; *out = keys[i]; return S_OK; }
    HRESULT GetValue(const PROPERTYKEY *k, mbi::out<PROPVARIANT> out) override {
        if (!k || !out) return E_POINTER;
        *out = {};
        auto words = [&](const std::u16string &t) { out->p = task_text(t); if (!out->p) return E_OUTOFMEMORY; out->vt = VT_LPWSTR; return S_OK; };
        std::string kind = d.input ? "Microphone" : "Speakers";
        if (k->fmtid == DEVICE_KEYS && k->pid == 14) return words(widen(kind + " (" + d.name + ")"));
        if (k->fmtid == DEVICE_KEYS && k->pid == 2) return words(widen(kind));
        if (k->fmtid == INTERFACE_KEYS && k->pid == 2) return words(widen(d.name));
        if (k->fmtid == ENDPOINT_KEYS && k->pid == 0) {
            // EndpointFormFactor: Speakers 1, Headphones 3, Microphone 4, DigitalAudioDisplayDevice 9.
            bool display = d.transport == kAudioDeviceTransportTypeHDMI || d.transport == kAudioDeviceTransportTypeDisplayPort;
            bool ears = d.transport == kAudioDeviceTransportTypeBluetooth || d.transport == kAudioDeviceTransportTypeBluetoothLE;
            out->vt = VT_UI4;
            out->ulVal = d.input ? 4 : display ? 9 : ears ? 3 : 1;
            return S_OK;
        }
        if (k->fmtid == ENDPOINT_KEYS && k->pid == 3) { out->vt = VT_UI4; out->ulVal = d.mask; return S_OK; }
        if (k->fmtid == ENDPOINT_KEYS && k->pid == 4) { auto id = endpoint_id(d); return words(id.substr(id.rfind(u'{'))); }
        if (k->fmtid == ENGINE_KEYS && k->pid == 0) {
            auto w = audio::write({ Sample::s16, d.channels, d.shown(), d.mask });
            auto *at = static_cast<BYTE *>(task_memory(sizeof w));
            if (!at) return E_OUTOFMEMORY;
            memcpy(at, &w, sizeof w);
            out->vt = VT_BLOB;
            out->blob.cbSize = sizeof w;
            out->blob.pBlobData = at;
        }
        return S_OK;                    // one that isn't there is empty
    }
    HRESULT SetValue(const PROPERTYKEY *, const PROPVARIANT *) override { return E_ACCESSDENIED; }
    HRESULT Commit() override { return S_OK; }
};
class AudioDevice final : public Object<IMMDevice, IMMEndpoint> {
    Device d;
public:
    explicit AudioDevice(const Device &d) : d(d) {}
    HRESULT Activate(const GUID &iid, DWORD, mbi::in<PROPVARIANT>, mbi::any out) override {
        if (!out) return E_POINTER;
        *out = nullptr;
        Device now;
        if (!audio::find_device(d.id, d.input, now)) return AUDCLNT_E_DEVICE_INVALIDATED;
        if (iid == mbi::iid<IAudioClient> || iid == mbi::iid<IAudioClient2> || iid == mbi::iid<IAudioClient3>) return answer(new Client(now), iid, out);
        if (iid == mbi::iid<IAudioEndpointVolume>) return answer(new EndpointVolume(volume_of(now)), iid, out);
        if (iid == mbi::iid<IAudioMeterInformation>) return answer(new Meter(now), iid, out);
        if (iid == mbi::iid<IAudioSessionManager> || iid == mbi::iid<IAudioSessionManager2>) return answer(new SessionManager, iid, out);
        if (iid == mbi::iid<ISpatialAudioClient> && !now.input) return answer(new SpatialClient(now), iid, out);
        return E_NOINTERFACE;
    }
    HRESULT OpenPropertyStore(DWORD access, IPropertyStore **out) override { if (!out) return E_POINTER; *out = nullptr; if (access > 2) return E_INVALIDARG; if (access) return E_ACCESSDENIED; *out = new Properties(d); return S_OK; }
    HRESULT GetId(mbi::out<WCHAR *> out) override { return give_text(out, endpoint_id(d)); }
    HRESULT GetState(DWORD *out) override { if (!out) return E_POINTER; Device now; *out = audio::find_device(d.id, d.input, now) ? DEVICE_ACTIVE : DEVICE_NOTPRESENT; return S_OK; }
    HRESULT GetDataFlow(int32_t *out) override { if (!out) return E_POINTER; *out = d.input ? 1 : 0; return S_OK; }
};
class Collection final : public Object<IMMDeviceCollection> {
    std::vector<Device> all;
public:
    explicit Collection(std::vector<Device> a) : all(std::move(a)) {}
    HRESULT GetCount(UINT *out) override { if (!out) return E_POINTER; *out = static_cast<UINT>(all.size()); return S_OK; }
    HRESULT Item(UINT i, IMMDevice **out) override { if (!out) return E_POINTER; *out = nullptr; if (i >= all.size()) return E_INVALIDARG; *out = new AudioDevice(all[i]); return S_OK; }
};
bool device_of(const WCHAR *id, Device &out) {
    std::u16string wanted(id);
    for (bool input : { false, true }) for (auto &d : audio::devices(input)) if (endpoint_id(d) == wanted) { out = d; return true; }
    return false;
}

// RegisterEndpointNotificationCallback calls neither AddRef nor Release of the program's object, says Microsoft's page: the program keeps
// it alive until it takes it back. Rockstar's launcher stops itself when somebody counts on its. So these are plain pointers, and what
// tells of a change looks before each call whether the object is still wanted, and holds `telling` during it.
static std::vector<IMMNotificationClient *> device_watchers;
static std::recursive_timed_mutex telling;
template <class F> static void tell_watchers(F what) {
    std::vector<IMMNotificationClient *> now;
    { std::lock_guard g(state); now = device_watchers; }
    for (auto *c : now) {
        std::lock_guard t(telling);
        { std::lock_guard g(state); if (std::find(device_watchers.begin(), device_watchers.end(), c) == device_watchers.end()) continue; }
        what(c);
    }
}
static void device_changed(audio::Change what, const Device &d) {
    auto id = endpoint_id(d);
    const mbi::wide name = { d.id.empty() ? nullptr : id.c_str() };
    tell_watchers([&](IMMNotificationClient *c) {
        switch (what) {
            case audio::Change::added: c->OnDeviceAdded(name); c->OnDeviceStateChanged(name, DEVICE_ACTIVE); break;
            case audio::Change::removed: c->OnDeviceStateChanged(name, DEVICE_NOTPRESENT); c->OnDeviceRemoved(name); break;
            case audio::Change::default_changed: for (int32_t role = 0; role < 3; role++) c->OnDefaultDeviceChanged(d.input ? 1 : 0, role, name); break;
            case audio::Change::format: c->OnPropertyValueChanged(name, { ENGINE_KEYS, 0 }); break;
        }
    });
}
class Enumerator final : public Object<IMMDeviceEnumerator> {
public:
    HRESULT EnumAudioEndpoints(int32_t flow, DWORD states, IMMDeviceCollection **out) override {
        if (!out) return E_POINTER;
        *out = nullptr;
        if (flow < 0 || flow > 2 || !states || states & ~15u) return E_INVALIDARG;
        std::vector<Device> all;
        if (states & DEVICE_ACTIVE) for (bool input : { false, true }) if (flow == 2 || (flow == 1) == input) for (auto &d : audio::devices(input)) all.push_back(d);
        *out = new Collection(std::move(all));
        return S_OK;
    }
    HRESULT GetDefaultAudioEndpoint(int32_t flow, int32_t role, IMMDevice **out) override {
        if (!out) return E_POINTER;
        *out = nullptr;
        if (flow < 0 || flow > 1 || role < 0 || role > 2) return E_INVALIDARG;
        Device d;
        if (!audio::default_device(flow == 1, d)) return E_NOTFOUND;
        *out = new AudioDevice(d);
        return S_OK;
    }
    HRESULT GetDevice(const WCHAR *id, IMMDevice **out) override {
        if (!id || !out) return E_POINTER;
        *out = nullptr;
        Device d;
        if (!device_of(id, d)) return E_NOTFOUND;
        *out = new AudioDevice(d);
        return S_OK;
    }
    HRESULT RegisterEndpointNotificationCallback(IMMNotificationClient *c) override {
        if (!c) return E_POINTER;
        static std::once_flag once;
        std::call_once(once, [] { audio::watch_devices(device_changed); });
        std::lock_guard g(state);
        device_watchers.push_back(c);
        return S_OK;
    }
    HRESULT UnregisterEndpointNotificationCallback(IMMNotificationClient *c) override {
        if (!c) return E_POINTER;
        {
            std::lock_guard g(state);
            auto i = std::find(device_watchers.begin(), device_watchers.end(), c);
            if (i == device_watchers.end()) return E_NOTFOUND;
            device_watchers.erase(i);
        }
        // A call that is under way ends first, as the program may free the object then. Not for ever: a program that waits for this
        // thread in the call, which it mustn't, would stand still.
        if (telling.try_lock_for(std::chrono::seconds(1))) telling.unlock();
        return S_OK;
    }
};

// Exports.

static HRESULT DllGetClassObject(const GUID &class_id, const GUID &iid, mbi::any out) {
    if (!out) return E_POINTER;
    *out = nullptr;
    if (!(class_id == mbi::guid_of("BCDE0395-E52F-467C-8E3D-C4579291692E"))) return CLASS_E_CLASSNOTAVAILABLE;
    return answer(new Factory([](const GUID &i, mbi::any o) { return answer(new Enumerator, i, o); }), iid, out);
}
static HRESULT DllCanUnloadNow() { return S_FALSE; }

class Activation final : public Object<IActivateAudioInterfaceAsyncOperation> {
public:
    HRESULT result = E_FAIL;
    Ref<IUnknown> made;
    HRESULT GetActivateResult(HRESULT *r, IUnknown **out) override { if (!r || !out) return E_POINTER; *r = result; *out = Ref<IUnknown>(made).give(); return S_OK; }
};
static HRESULT ActivateAudioInterfaceAsync(const WCHAR *path, const GUID &iid, mbi::in<PROPVARIANT> parameters, IActivateAudioInterfaceCompletionHandler *handler, IActivateAudioInterfaceAsyncOperation **out) {
    if (!path || !handler || !out) return E_POINTER;
    Device d;
    std::string name = narrow(path);
    for (char &c : name) c = static_cast<char>(toupper(c));
    // DEVINTERFACE_AUDIO_RENDER and _CAPTURE are the default devices.
    bool found = name == "{E6327CAD-DCEC-4949-AE8A-991E976A79D2}" ? audio::default_device(false, d) : name == "{2EEF81BE-33FA-4800-9670-1CD474972C3F}" ? audio::default_device(true, d) : device_of(path, d);
    auto *a = new Activation;
    void *made = nullptr;
    a->result = found ? AudioDevice(d).Activate(iid, 0, parameters, { &made }) : E_NOTFOUND;
    if (made) {
        // What the program gets is known by its IID, not as the IUnknown that the operation gives.
        for (auto *i : { &mbi::interface<IAudioClient>, &mbi::interface<IAudioClient2>, &mbi::interface<IAudioClient3>, &mbi::interface<IAudioEndpointVolume>, &mbi::interface<ISpatialAudioClient> })
            if (!memcmp(i->iid, &iid, 16)) host->expose_object(made, i);
        a->made = Ref<IUnknown>(static_cast<IUnknown *>(made));
    }
    a->AddRef();
    *out = a;
    handler->AddRef();
    std::thread([a, handler] { handler->ActivateCompleted(a); handler->Release(); a->Release(); }).detach();
    return S_OK;
}

// Microsoft's xaudio2_9redist.dll imports it by this number, and nothing else.
static constexpr mbi_export numbered(uint32_t n, mbi_export e) { e.ordinal = n; return e; }
const mbi_export wasapi_exports[] = { numbered(17, MBI_EXPORT(ActivateAudioInterfaceAsync, ActivateAudioInterfaceAsync)), MBI_EXPORT(DllCanUnloadNow, DllCanUnloadNow), MBI_EXPORT(DllGetClassObject, DllGetClassObject) };
const size_t wasapi_export_count = std::size(wasapi_exports);
template <class... T> static std::vector<mbi_interface> all() { return { mbi::interface<T>... }; }
std::vector<mbi_interface> wasapi_interfaces() {
    return all<IUnknown, IClassFactory, IPropertyStore, IMMNotificationClient, IMMDevice, IMMEndpoint, IMMDeviceCollection, IMMDeviceEnumerator, IAudioClient, IAudioClient2, IAudioClient3, IAudioRenderClient,
        IAudioCaptureClient, IAudioClock, IAudioClock2, IAudioClockAdjustment, ISimpleAudioVolume, IAudioStreamVolume, IChannelAudioVolume, IAudioSessionEvents, IAudioSessionControl, IAudioSessionControl2,
        IAudioSessionManager, IAudioSessionManager2, IAudioSessionEnumerator, IAudioSessionNotification, IAudioVolumeDuckNotification, IAudioEndpointVolumeCallback, IAudioEndpointVolume, IAudioMeterInformation,
        IActivateAudioInterfaceAsyncOperation, IActivateAudioInterfaceCompletionHandler, IAudioFormatEnumerator, ISpatialAudioClient, ISpatialAudioObjectRenderStreamBase,
        ISpatialAudioObjectRenderStream, ISpatialAudioObjectBase, ISpatialAudioObject>();
}
std::vector<mbi_structure> wasapi_structures() { return { mbi::structure<BLOB>, mbi::structure<PROPVARIANT> }; }
