// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// XAudio2 2.0 to 2.9 on the audio engine. An engine has a thread that makes 10 ms of sound at a time: the source
// voices, then the submix voices by their stage, then the mastering voice, whose output goes to a stream.
//
// The thread holds the engine's lock while it computes and never while it calls the program, so a callback may use
// any function, and a program may hold a lock of its own that its callbacks take. DestroyVoice waits until the thread
// is not at the voice.
//
// Not there: xWMA and XMA buffers, as the Mac has no decoder for them.

#include "../common/realtime.hpp"
#include "xaudio2.hpp"
#include "audio.hpp"
#include <algorithm>
#include <cmath>
#include <condition_variable>
#include <list>
#include <map>
#include <mutex>
#include <pthread.h>
#include <thread>

using audio::Sample;

constexpr HRESULT XAUDIO2_E_INVALID_CALL = hr(0x88960001), XAUDIO2_E_XAPO_CREATION_FAILED = hr(0x88960003), XAUDIO2_E_DEVICE_INVALIDATED = hr(0x88960004);
constexpr UINT NOPITCH = 2, NOSRC = 4, USEFILTER = 8, PLAY_TAILS = 0x20, END_OF_STREAM = 0x40, SEND_USEFILTER = 0x80, NOSAMPLESPLAYED = 0x100, STOP_ENGINE_WHEN_IDLE = 0x2000;
constexpr UINT COMMIT_ALL = 0, LOOP_INFINITE = 255, MOST_QUEUED = 64, MOST_CHANNELS = 64, FOREVER = 0xFFFFFFFF;

namespace {

class Engine;
using Lock = std::unique_lock<std::mutex>;

// Microsoft's documentation of XAUDIO2_FILTER_PARAMETERS gives the filter: a state-variable one, and one of a pole.
struct Filter {
    XAUDIO2_FILTER_PARAMETERS p = { 0, 1, 1 };
    std::vector<float> low, band;
    void run(float *s, uint32_t channels, uint32_t frames) {
        if (p.Type == 0 && p.Frequency >= 1 && p.OneOverQ == 1) return;     // the default lets everything through
        low.resize(channels);
        band.resize(channels);
        for (uint32_t c = 0; c < channels; c++) {
            float l = low[c], b = band[c];
            for (uint32_t i = 0; i < frames; i++) {
                float &v = s[static_cast<size_t>(i) * channels + c];
                if (p.Type >= 4) { l += p.Frequency * (v - l); v = p.Type == 4 ? l : v - l; continue; }
                l += p.Frequency * b;
                float h = v - l - p.OneOverQ * b;
                b += p.Frequency * h;
                v = p.Type == 0 ? l : p.Type == 1 ? b : p.Type == 2 ? h : l + h;
            }
            low[c] = std::fabs(l) < 1e-20f ? 0 : l;
            band[c] = std::fabs(b) < 1e-20f ? 0 : b;
        }
    }
};
bool valid(const XAUDIO2_FILTER_PARAMETERS *p) { return p && p->Type <= 5 && p->Frequency >= 0 && p->Frequency <= 1 && p->OneOverQ >= 0 && p->OneOverQ <= 1.5f; }

class VoiceBase;
struct Send {
    VoiceBase *to;
    bool filtered;
    Filter filter;
    std::vector<float> levels, last;    // [out channel * in channels + in channel]
};
struct Effect {
    Ref<IXAPO> apo;
    Ref<IXAPOParameters> parameters;
    bool enabled, in_place;
    uint32_t in, out;
    std::vector<uint8_t> pending;       // parameters that wait for the engine's thread
    Reachable from, to;                 // the sound that it works with
};

// A voice as programs of 2.0 to 2.3 have it, see OldVoice below.
struct OldFace { IXAudio20Voice *as = nullptr; virtual ~OldFace() = default; };

// What every voice has. The interface's class is beside it, see Voice below.
class VoiceBase {
public:
    Engine &engine;
    UINT flags;
    uint32_t channels, rate;            // what comes in
    uint32_t out_channels;              // after the effects
    uint32_t stage;
    enum { source, submix, master } kind;
    float volume = 1, volume_last = 1;
    std::vector<float> levels, levels_last;
    Filter filter;
    std::vector<Send> sends;
    std::vector<Effect> effects;
    bool locked = false;
    std::vector<float> mix;             // the turn's sound, `frames` of it
    std::vector<float> history;
    uint32_t users = 0;                 // the voices that send to this one
    bool busy = false;                  // the thread is at it, perhaps calling the program
    std::unique_ptr<OldFace> old;

    VoiceBase(Engine &e, decltype(source) kind, UINT flags, uint32_t channels, uint32_t rate, uint32_t stage)
        : engine(e), flags(flags), channels(channels), rate(rate), out_channels(channels), stage(stage), kind(kind), levels(channels, 1), levels_last(channels, 1) {}
    virtual ~VoiceBase() { unlock_effects(); }
    uint32_t frames() const { return std::max(rate / 100, 1u); }
    void unlock_effects() { if (locked) for (auto &e : effects) e.apo->UnlockForProcess(); locked = false; }
    HRESULT set_sends(const XAUDIO2_VOICE_SENDS *s);
    HRESULT make_effects(const XAUDIO2_EFFECT_CHAIN *chain, std::vector<Effect> &made, uint32_t &last);
    void finish(Lock &l);               // effects, volumes and sends of the turn's sound in `mix`
    virtual IXAudio2Voice *face() = 0;
};

// A change that waits for CommitChanges, or for the engine's thread.
struct Operation { UINT set; VoiceBase *voice; std::function<void()> what; };

class Engine {
public:
    const int version;
    std::mutex lock;
    std::condition_variable left;       // the thread is done with a voice
    std::list<VoiceBase *> voices;
    VoiceBase *mastering = nullptr;
    std::vector<IXAudio2EngineCallback *> callbacks;
    std::vector<Operation> waiting;
    std::unique_ptr<audio::Stream> stream;
    audio::Device device;
    std::string wanted;                 // the device's name, or empty for whichever is the default
    std::atomic<bool> again{false};     // the default device is another now
    std::atomic<bool> ending{false};
    bool running = false;
    std::thread thread;
    std::thread::id me;
    dispatch_semaphore_t bell = dispatch_semaphore_create(0);
    int watch = 0;
    uint64_t busy_time = 0, asked = 0, least = 0, most = 0;
    UINT glitches = 0;
    std::atomic<ULONG> references{1};

    explicit Engine(int version) : version(version) {
        asked = audio::now();
        watch = audio::watch_devices([this](audio::Change what, const audio::Device &d) {
            if (what == audio::Change::default_changed && !d.input && wanted.empty()) { again = true; dispatch_semaphore_signal(bell); }
        });
        thread = std::thread([this] { run(); });
        me = thread.get_id();
    }
    ~Engine() {
        audio::unwatch_devices(watch);
        ending = true;
        dispatch_semaphore_signal(bell);
        if (std::this_thread::get_id() == me) thread.detach(); else thread.join();
        stream.reset();
        while (!voices.empty()) { VoiceBase *v = voices.front(); voices.pop_front(); delete v; }
        dispatch_release(bell);
    }
    bool has(const IXAudio2Voice *v) { for (auto *k : voices) if (k->face() == v) return true; return false; }
    VoiceBase *find(const IXAudio2Voice *v) { for (auto *k : voices) if (k->face() == v) return k; return nullptr; }

    // Does it now, or with others of its set when that is committed. The lock is held.
    void change(UINT set, VoiceBase *v, std::function<void()> what) { if (set == COMMIT_ALL) what(); else waiting.push_back({ set, v, std::move(what) }); }
    void commit(UINT set) {
        std::vector<Operation> now;
        for (auto i = waiting.begin(); i != waiting.end();) if (set == COMMIT_ALL || i->set == set) { now.push_back(std::move(*i)); i = waiting.erase(i); } else ++i;
        for (auto &o : now) o.what();
    }
    // Calls the program without the lock.
    template <class F> void call(Lock &l, F what) { l.unlock(); what(); l.lock(); }

    HRESULT open() {
        audio::Device d;
        if (wanted.empty() ? !audio::default_device(false, d) : !audio::find_device(wanted, false, d)) return E_NOTFOUND;
        device = d;
        audio::Format f = { Sample::f32, mastering->channels, mastering->rate, mastering->channels == d.channels ? d.mask : audio::default_mask(mastering->channels) };
        stream = audio::open(d, f, mastering->frames() * 3, 0);
        if (stream) stream->lenient();
        if (!stream) return XAUDIO2_E_DEVICE_INVALIDATED;
        stream->on_turn([this] { dispatch_semaphore_signal(bell); });
        return S_OK;
    }
    void run() {
        pthread_setname_np("mast.xaudio2");
        realtime();
        while (!ending) {
            dispatch_semaphore_wait(bell, dispatch_time(DISPATCH_TIME_NOW, 100000000));
            if (ending) return;
            Lock l(lock);
            if (!mastering) continue;
            if (stream && (again.exchange(false) || stream->lost())) {
                bool gone = stream->lost();
                auto old = std::move(stream);
                call(l, [&] { old.reset(); });
                if (!mastering) continue;
                if (gone && !wanted.empty()) {
                    auto all = callbacks;
                    call(l, [&] { for (auto *c : all) c->OnCriticalError(XAUDIO2_E_DEVICE_INVALIDATED); });
                    continue;
                }
                if (open() == S_OK && running) stream->start();
            }
            if (!stream || !running) continue;
            if (stream->running() && stream->dry() && stream->position(nullptr)) glitches++;
            while (running && mastering && stream && !ending && stream->waiting() < mastering->frames() * 2) turn(l);
            if (stream && running && !stream->running()) stream->start();
        }
    }
    void turn(Lock &l);
    void begin() { running = true; if (stream) stream->start(); dispatch_semaphore_signal(bell); }
    void stop() { running = false; if (stream) stream->stop(); }
    HRESULT destroy(VoiceBase *v) {
        Lock l(lock);
        if (std::this_thread::get_id() != me) left.wait(l, [&] { return !v->busy; });
        if (v->users) return XAUDIO2_E_INVALID_CALL;    // another voice still sends to it
        for (auto &s : v->sends) s.to->users--;
        voices.remove(v);
        waiting.erase(std::remove_if(waiting.begin(), waiting.end(), [&](Operation &o) { return o.voice == v; }), waiting.end());
        std::unique_ptr<audio::Stream> old;
        if (v == mastering) { mastering = nullptr; old = std::move(stream); }
        l.unlock();
        old.reset();
        delete v;
        return S_OK;
    }
};

// Mixes n frames of `in` channels into `out`, each level going from what it was to what it is.
void add(const float *from, uint32_t in, float *to, uint32_t out, uint32_t n, const float *levels, float *last) {
    for (uint32_t o = 0; o < out; o++)
        for (uint32_t i = 0; i < in; i++) {
            float g = last[o * in + i], end = levels[o * in + i];
            last[o * in + i] = end;
            if (g == 0 && end == 0) continue;
            float by = (end - g) / static_cast<float>(n);
            const float *f = from + i;
            float *t = to + o;
            for (uint32_t k = 0; k < n; k++) { g += by; t[static_cast<size_t>(k) * out] += g * f[static_cast<size_t>(k) * in]; }
        }
}

HRESULT VoiceBase::set_sends(const XAUDIO2_VOICE_SENDS *s) {
    std::vector<Send> now;
    if (!s) {
        if (!engine.mastering) return XAUDIO2_E_INVALID_CALL;
        now.push_back({ engine.mastering, false, {}, {}, {} });
    } else {
        if (s->SendCount && !s->pSends) return E_INVALIDARG;
        for (UINT i = 0; i < s->SendCount; i++) {
            VoiceBase *to = engine.find(s->pSends[i].pOutputVoice);
            if (!to || to == this || to->kind == source || s->pSends[i].Flags & ~SEND_USEFILTER) return XAUDIO2_E_INVALID_CALL;
            if (kind == submix && to->kind == submix && to->stage <= stage) return XAUDIO2_E_INVALID_CALL;
            if (!now.empty() && to->rate != now[0].to->rate) return XAUDIO2_E_INVALID_CALL;
            now.push_back({ to, (s->pSends[i].Flags & SEND_USEFILTER) != 0, {}, {}, {} });
        }
    }
    for (auto &k : now) {
        k.levels = audio::matrix(out_channels, audio::default_mask(out_channels), k.to->channels, audio::default_mask(k.to->channels));
        k.last = k.levels;
        k.to->users++;
    }
    for (auto &k : sends) k.to->users--;
    sends = std::move(now);
    return S_OK;
}

// Makes the chain's effects ready. The program's own are called, so the lock isn't held.
HRESULT VoiceBase::make_effects(const XAUDIO2_EFFECT_CHAIN *chain, std::vector<Effect> &made, uint32_t &last) {
    last = channels;
    if (!chain || !chain->EffectCount) return S_OK;
    if (!chain->pEffectDescriptors) return E_INVALIDARG;
    uint32_t hz = kind == source && !sends.empty() ? sends[0].to->rate : rate;
    for (UINT i = 0; i < chain->EffectCount; i++) {
        const auto &d = chain->pEffectDescriptors[i];
        if (!d.pEffect || !d.OutputChannels || d.OutputChannels > MOST_CHANNELS) return E_INVALIDARG;
        if (!host->narrow) host->expose_object(d.pEffect, &mbi::interface<IUnknown>);
        Effect e{};
        void *at = nullptr;
        // An effect that was made for 2.7 or before knows only the older IIDs.
        auto as = [&](const GUID &older, const GUID &iid) { at = nullptr; return (engine.version <= 7 && d.pEffect->QueryInterface(older, { &at }) >= 0 && at) || (d.pEffect->QueryInterface(iid, { &at }) >= 0 && at); };
        if (!as(IID_IXAPO27, mbi::iid<IXAPO>)) return XAUDIO2_E_XAPO_CREATION_FAILED;
        e.apo = Ref<IXAPO>(static_cast<IXAPO *>(at));
        if (as(IID_IXAPOParameters27, mbi::iid<IXAPOParameters>)) e.parameters = Ref<IXAPOParameters>(static_cast<IXAPOParameters *>(at));
        e.enabled = d.InitialState != 0;
        e.in = last;
        e.out = d.OutputChannels;
        XAPO_REGISTRATION_PROPERTIES *p = nullptr;
        e.in_place = false;
        if (e.apo->GetRegistrationProperties({ &p }) >= 0 && p) {
            e.in_place = (p->Flags & 0x10) != 0 && e.in == e.out;       // XAPO_FLAG_INPLACE_SUPPORTED
            static const mbi_addr free_it = program_function("ole32.dll", "CoTaskMemFree");
            uint64_t a[] = { reinterpret_cast<uint64_t>(p) };
            if (free_it) host->call_program(free_it, "vp", a);
        }
        auto in = audio::write({ Sample::f32, e.in, hz, audio::default_mask(e.in) }), out = audio::write({ Sample::f32, e.out, hz, audio::default_mask(e.out) });
        Reachable formats(sizeof in + sizeof out);
        if (formats.empty()) return E_OUTOFMEMORY;
        memcpy(formats.data(), &in, sizeof in);
        memcpy(formats.data() + sizeof in, &out, sizeof out);
        XAPO_LOCKFORPROCESS_PARAMETERS a = { reinterpret_cast<WAVEFORMATEX *>(formats.data()), hz / 100 }, b = { reinterpret_cast<WAVEFORMATEX *>(formats.data() + sizeof in), hz / 100 };
        HRESULT r = e.apo->LockForProcess(1, { &a }, 1, { &b });
        if (r < 0) { for (auto &k : made) k.apo->UnlockForProcess(); made.clear(); return r; }
        last = e.out;
        made.push_back(std::move(e));
    }
    return S_OK;
}

void VoiceBase::finish(Lock &l) {
    uint32_t n = static_cast<uint32_t>(mix.size() / channels);
    if (flags & USEFILTER) filter.run(mix.data(), channels, n);
    uint32_t now = channels;
    if (!effects.empty()) {
        // The effects may be the program's, which has its lock free then. They stay while `busy`.
        for (size_t i = 0; i < effects.size(); i++) {
            Effect &e = effects[i];
            // Both are at a multiple of 16, as effects expect. What the last turn left there goes.
            e.to.clear();
            if (!e.from.resize(static_cast<size_t>(n) * std::max(e.in, 1u) * 4) || !e.to.resize(static_cast<size_t>(n) * std::max(e.out, 1u) * 4)) return;
            float *from = reinterpret_cast<float *>(e.from.data()), *to = e.in_place ? from : reinterpret_cast<float *>(e.to.data());
            memcpy(from, mix.data(), static_cast<size_t>(n) * e.in * 4);
            XAPO_PROCESS_BUFFER_PARAMETERS a = { from, 1, n }, b = { to, 1, n };
            auto pending = std::move(e.pending);
            e.pending.clear();
            IXAPO *apo = e.apo.get();
            IXAPOParameters *p = e.parameters.get();
            bool on = e.enabled;
            uint32_t out = e.out;
            engine.call(l, [&] {
                if (!pending.empty() && p) p->SetParameters({ pending.data() }, static_cast<UINT>(pending.size()));
                apo->Process(1, { &a }, 1, { &b }, on);
            });
            mix.assign(static_cast<size_t>(n) * out, 0);
            if (b.BufferFlags & 1) memcpy(mix.data(), to, static_cast<size_t>(std::min(b.ValidFrameCount, n)) * out * 4);
            now = out;
        }
    }
    for (uint32_t c = 0; c < now; c++) {
        float g = (c < levels_last.size() ? levels_last[c] : 1) * volume_last, end = (c < levels.size() ? levels[c] : 1) * volume;
        if (g == 1 && end == 1) continue;
        float by = (end - g) / static_cast<float>(n);
        for (uint32_t i = 0; i < n; i++) { g += by; mix[static_cast<size_t>(i) * now + c] *= g; }
    }
    volume_last = volume;
    levels_last = levels;
    for (auto &s : sends) {
        VoiceBase *to = s.to;
        const float *from = mix.data();
        uint32_t have = n;
        std::vector<float> filtered, rated;
        if (s.filtered) { filtered = mix; s.filter.run(filtered.data(), now, n); from = filtered.data(); }
        if (kind == submix && rate != to->rate) {
            // Each turn is a whole number of frames on both sides, so the steps are the same in each. The three frames
            // before the turn are kept.
            uint32_t m = to->frames();
            history.resize(static_cast<size_t>(3) * now);
            std::vector<float> all(history);
            all.insert(all.end(), from, from + static_cast<size_t>(n) * now);
            rated.resize(static_cast<size_t>(m) * now);
            double step = static_cast<double>(n) / m;
            for (uint32_t i = 0; i < m; i++) {
                double p = 1 + step * i;
                auto k = static_cast<size_t>(p);
                auto t = static_cast<float>(p - static_cast<double>(k));
                for (uint32_t c = 0; c < now; c++) {
                    float a = all[(k - 1) * now + c], b = all[k * now + c], d = all[(k + 1) * now + c], e = all[(k + 2) * now + c];
                    rated[static_cast<size_t>(i) * now + c] = b + 0.5f * t * (d - a + t * (2 * a - 5 * b + 4 * d - e + t * (3 * (b - d) + e - a)));
                }
            }
            std::copy(all.end() - static_cast<ptrdiff_t>(3) * now, all.end(), history.begin());
            from = rated.data();
            have = m;
        }
        add(from, now, to->mix.data(), to->channels, std::min(have, static_cast<uint32_t>(to->mix.size() / to->channels)), s.levels.data(), s.last.data());
    }
}

// The methods that every voice has. `I` is its interface.
template <class I> class Voice : public I, public VoiceBase {
public:
    using VoiceBase::VoiceBase;
    IXAudio2Voice *face() override { return this; }
    void GetVoiceDetails(XAUDIO2_VOICE_DETAILS *out) override {
        if (!out) return;
        // 2.7 and before have no ActiveFlags.
        if (engine.version <= 7) { UINT v[] = { flags, channels, rate }; memcpy(out, v, sizeof v); }
        else *out = { flags, flags, channels, rate };
    }
    HRESULT SetOutputVoices(const XAUDIO2_VOICE_SENDS *s) override {
        if (kind == master) return XAUDIO2_E_INVALID_CALL;
        Lock l(engine.lock);
        if (std::this_thread::get_id() != engine.me) engine.left.wait(l, [&] { return !busy; });
        return set_sends(s);
    }
    HRESULT SetEffectChain(const XAUDIO2_EFFECT_CHAIN *chain) override {
        std::vector<Effect> made, old;
        uint32_t last = channels;
        HRESULT r = make_effects(chain, made, last);
        if (r < 0) return r;
        Lock l(engine.lock);
        if (std::this_thread::get_id() != engine.me) engine.left.wait(l, [&] { return !busy; });
        old = std::move(effects);
        bool was = locked;
        effects = std::move(made);
        locked = !effects.empty();
        if (last != out_channels) {
            out_channels = last;
            levels.assign(std::max(last, channels), 1);
            levels_last = levels;
            for (auto &s : sends) { s.levels = audio::matrix(last, audio::default_mask(last), s.to->channels, audio::default_mask(s.to->channels)); s.last = s.levels; }
        }
        l.unlock();
        if (was) for (auto &e : old) e.apo->UnlockForProcess();
        return S_OK;
    }
    HRESULT enable(UINT i, bool on, UINT set) {
        Lock l(engine.lock);
        if (i >= effects.size() || set == FOREVER) return XAUDIO2_E_INVALID_CALL;
        engine.change(set, this, [this, i, on] { if (i < effects.size()) effects[i].enabled = on; });
        return S_OK;
    }
    HRESULT EnableEffect(UINT i, UINT set) override { return enable(i, true, set); }
    HRESULT DisableEffect(UINT i, UINT set) override { return enable(i, false, set); }
    void GetEffectState(UINT i, BOOL *out) override { Lock l(engine.lock); if (out) *out = i < effects.size() && effects[i].enabled; }
    HRESULT SetEffectParameters(UINT i, const void *p, UINT size, UINT set) override {
        Lock l(engine.lock);
        if (!p || !size || i >= effects.size() || !effects[i].parameters) return XAUDIO2_E_INVALID_CALL;
        auto *b = static_cast<const uint8_t *>(p);
        engine.change(set, this, [this, i, v = std::vector<uint8_t>(b, b + size)] { if (i < effects.size()) effects[i].pending = v; });
        return S_OK;
    }
    HRESULT GetEffectParameters(UINT i, void *p, UINT size) override {
        Ref<IXAPOParameters> from;
        {
            Lock l(engine.lock);
            if (!p || i >= effects.size() || !effects[i].parameters) return XAUDIO2_E_INVALID_CALL;
            if (effects[i].pending.size() == size) { memcpy(p, effects[i].pending.data(), size); return S_OK; }
            from = effects[i].parameters;
        }
        from->GetParameters(p, size);
        return S_OK;
    }
    HRESULT SetFilterParameters(const XAUDIO2_FILTER_PARAMETERS *p, UINT set) override {
        if (!valid(p)) return E_INVALIDARG;
        Lock l(engine.lock);
        if (!(flags & USEFILTER)) return XAUDIO2_E_INVALID_CALL;
        engine.change(set, this, [this, v = *p] { filter.p = v; });
        return S_OK;
    }
    void GetFilterParameters(XAUDIO2_FILTER_PARAMETERS *p) override { Lock l(engine.lock); if (p) *p = filter.p; }
    Send *send(IXAudio2Voice *to) {
        if (!to) return sends.size() == 1 ? &sends[0] : nullptr;
        for (auto &s : sends) if (s.to->face() == to) return &s;
        return nullptr;
    }
    HRESULT SetOutputFilterParameters(IXAudio2Voice *to, const XAUDIO2_FILTER_PARAMETERS *p, UINT set) override {
        if (!valid(p)) return E_INVALIDARG;
        Lock l(engine.lock);
        Send *s = send(to);
        if (!s || !s->filtered) return XAUDIO2_E_INVALID_CALL;
        engine.change(set, this, [this, to, v = *p] { if (Send *k = send(to)) k->filter.p = v; });
        return S_OK;
    }
    void GetOutputFilterParameters(IXAudio2Voice *to, XAUDIO2_FILTER_PARAMETERS *p) override { Lock l(engine.lock); if (Send *s = send(to); s && p) *p = s->filter.p; }
    HRESULT SetVolume(float v, UINT set) override {
        if (!(std::fabs(v) <= 16777216.0f)) return E_INVALIDARG;
        Lock l(engine.lock);
        engine.change(set, this, [this, v] { volume = v; });
        return S_OK;
    }
    void GetVolume(float *out) override { Lock l(engine.lock); if (out) *out = volume; }
    HRESULT SetChannelVolumes(UINT n, const float *v, UINT set) override {
        Lock l(engine.lock);
        if (!v || n != out_channels) return XAUDIO2_E_INVALID_CALL;
        engine.change(set, this, [this, k = std::vector<float>(v, v + n)] { if (k.size() == out_channels) levels = k; });
        return S_OK;
    }
    void GetChannelVolumes(UINT n, float *out) override { Lock l(engine.lock); if (out && n == out_channels) std::copy_n(levels.begin(), n, out); }
    HRESULT SetOutputMatrix(IXAudio2Voice *to, UINT in, UINT out, const float *v, UINT set) override {
        Lock l(engine.lock);
        Send *s = send(to);
        if (!s || !v || in != out_channels || out != s->to->channels) return XAUDIO2_E_INVALID_CALL;
        engine.change(set, this, [this, to, k = std::vector<float>(v, v + static_cast<size_t>(in) * out)] { if (Send *x = send(to); x && x->levels.size() == k.size()) x->levels = k; });
        return S_OK;
    }
    void GetOutputMatrix(IXAudio2Voice *to, UINT in, UINT out, float *v) override {
        Lock l(engine.lock);
        Send *s = send(to);
        if (s && v && static_cast<size_t>(in) * out == s->levels.size()) std::copy(s->levels.begin(), s->levels.end(), v);
    }
    void DestroyVoice() override { engine.destroy(this); }
};

class SubmixVoice final : public Voice<IXAudio2SubmixVoice> { public: using Voice::Voice; };
class MasteringVoice final : public Voice<IXAudio2MasteringVoice> {
public:
    using Voice::Voice;
    HRESULT GetChannelMask(DWORD *out) override { if (!out) return E_POINTER; *out = channels == engine.device.channels ? engine.device.mask : audio::default_mask(channels); return S_OK; }
};

// MS ADPCM, from Microsoft's documentation of ADPCMWAVEFORMAT and the published algorithm: blocks that each begin with
// a predictor, a step and two samples for each channel, then 4 bits for each sample.
struct Adpcm {
    uint32_t channels = 0, block = 0, samples = 0;
    std::vector<int16_t> coefficients;
    void decode(const uint8_t *in, uint32_t size, std::vector<float> &out) const {
        static const int adapt[16] = { 230, 230, 230, 230, 307, 409, 512, 614, 768, 614, 512, 409, 307, 230, 230, 230 };
        for (uint32_t at = 0; at + 7 * channels <= size; at += block) {
            const uint8_t *b = in + at;
            uint32_t bytes = std::min(block, size - at), c = channels;
            int c1[2], c2[2], delta[2], s1[2], s2[2];
            auto word = [&](uint32_t i) { return static_cast<int16_t>(b[i] | b[i + 1] << 8); };
            for (uint32_t k = 0; k < c; k++) {
                uint32_t p = std::min<uint32_t>(b[k], static_cast<uint32_t>(coefficients.size() / 2 - 1));
                c1[k] = coefficients[2 * p];
                c2[k] = coefficients[2 * p + 1];
                delta[k] = word(c + 2 * k);
                s1[k] = word(3 * c + 2 * k);
                s2[k] = word(5 * c + 2 * k);
            }
            for (int *s : { s2, s1 }) for (uint32_t k = 0; k < c; k++) out.push_back(static_cast<float>(s[k]) / 32768);
            uint32_t total = (bytes - 7 * c) * 2, room = (samples - 2) * c;
            for (uint32_t i = 0; i < std::min(total, room); i++) {
                uint32_t k = i % c;
                int n = b[7 * c + i / 2];
                n = i & 1 ? n & 15 : n >> 4;
                int v = (s1[k] * c1[k] + s2[k] * c2[k]) / 256 + (n >= 8 ? n - 16 : n) * delta[k];
                v = std::clamp(v, -32768, 32767);
                s2[k] = s1[k];
                s1[k] = v;
                delta[k] = std::max(16, adapt[n] * delta[k] / 256);
                out.push_back(static_cast<float>(v) / 32768);
            }
        }
    }
};

class SourceVoice final : public Voice<IXAudio2SourceVoice> {
public:
    struct Queued { XAUDIO2_BUFFER b; std::vector<float> decoded; uint32_t frames, first, end, loop, loop_end, loops; };
    audio::Format format;
    Adpcm adpcm;
    IXAudio2VoiceCallback *callback;
    float ratio = 1, most;
    std::list<Queued> queue;
    bool playing = false, begun = false, tails = false;
    uint32_t at = 0;                    // the next frame of the first buffer
    uint64_t played = 0;
    double phase = 0;                   // where between `past`'s frames the next one is
    std::vector<float> past;            // four frames around the present place: [4][channels]
    uint32_t primed = 0;                // how many of them are there
    std::vector<float> chunk;

    SourceVoice(Engine &e, UINT flags, const audio::Format &f, float most, IXAudio2VoiceCallback *c) : Voice(e, VoiceBase::source, flags, f.channels, f.rate, 0), format(f), callback(c), most(most), past(static_cast<size_t>(4) * f.channels) {}
    uint32_t block() const { return adpcm.block ? adpcm.block : format.frame(); }
    uint32_t out_rate() const { return sends.empty() ? engine.mastering ? engine.mastering->rate : rate : sends[0].to->rate; }

    HRESULT Start(UINT f, UINT set) override { if (f) return E_INVALIDARG; Lock l(engine.lock); engine.change(set, this, [this] { playing = true; tails = false; }); return S_OK; }
    HRESULT Stop(UINT f, UINT set) override { if (f & ~PLAY_TAILS) return E_INVALIDARG; Lock l(engine.lock); engine.change(set, this, [this, f] { playing = false; tails = (f & PLAY_TAILS) != 0; }); return S_OK; }
    HRESULT SubmitSourceBuffer(const XAUDIO2_BUFFER *p, const XAUDIO2_BUFFER_WMA *) override {
        if (!p) return E_INVALIDARG;
        XAUDIO2_BUFFER b = *p;
        if (!b.pAudioData || !b.AudioBytes || b.LoopCount > LOOP_INFINITE) return E_INVALIDARG;
        Queued q{ b, {}, 0, 0, 0, 0, 0, b.LoopCount };
        if (adpcm.block) { adpcm.decode(b.pAudioData, b.AudioBytes, q.decoded); q.frames = static_cast<uint32_t>(q.decoded.size() / channels); }
        else q.frames = b.AudioBytes / format.frame();
        q.first = std::min(b.PlayBegin, q.frames);
        q.end = b.PlayLength ? std::min(b.PlayBegin + b.PlayLength, q.frames) : q.frames;
        q.loop = b.LoopBegin;
        q.loop_end = b.LoopLength ? b.LoopBegin + b.LoopLength : q.end;
        if (b.LoopCount && (q.loop >= q.end || q.loop_end > q.end || q.loop_end <= q.first || q.loop_end <= q.loop)) return XAUDIO2_E_INVALID_CALL;
        Lock l(engine.lock);
        if (queue.size() >= MOST_QUEUED) return XAUDIO2_E_INVALID_CALL;
        if (queue.empty()) { at = q.first; begun = false; }
        queue.push_back(std::move(q));
        return S_OK;
    }
    HRESULT FlushSourceBuffers() override {
        // The buffer that plays goes on. OnBufferEnd comes for each of the others, on the engine's thread.
        Lock l(engine.lock);
        auto keep = playing && begun ? std::next(queue.begin(), queue.empty() ? 0 : 1) : queue.begin();
        for (auto i = keep; i != queue.end(); ++i) flushed.push_back(i->b.pContext);
        queue.erase(keep, queue.end());
        if (queue.empty()) begun = false;
        return S_OK;
    }
    std::vector<void *> flushed;
    HRESULT Discontinuity() override { Lock l(engine.lock); if (!queue.empty()) queue.back().b.Flags |= END_OF_STREAM; return S_OK; }
    HRESULT ExitLoop(UINT set) override { Lock l(engine.lock); engine.change(set, this, [this] { if (!queue.empty()) queue.front().loops = 0; }); return S_OK; }
    void GetState(mbi::out<XAUDIO2_VOICE_STATE> out, UINT f) override {
        if (!out) return;
        Lock l(engine.lock);
        *out = { queue.empty() || !begun ? nullptr : queue.front().b.pContext, static_cast<UINT>(queue.size() + flushed.size()), engine.version > 7 && f & NOSAMPLESPLAYED ? 0 : played };
    }
    HRESULT SetFrequencyRatio(float r, UINT set) override {
        if (!(r >= 0)) return E_INVALIDARG;
        Lock l(engine.lock);
        if (flags & NOPITCH) return XAUDIO2_E_INVALID_CALL;
        engine.change(set, this, [this, r] { ratio = std::clamp(r, 1.0f / 1024, most); });
        return S_OK;
    }
    void GetFrequencyRatio(float *out) override { Lock l(engine.lock); if (out) *out = ratio; }
    HRESULT SetSourceSampleRate(UINT hz) override {
        if (hz < 1000 || hz > 200000) return E_INVALIDARG;
        Lock l(engine.lock);
        if (engine.version <= 7 || !queue.empty()) return XAUDIO2_E_INVALID_CALL;
        rate = format.rate = hz;
        return S_OK;
    }

    // Reads up to n frames of what is queued as floats into `to`, and calls the program as buffers begin and end.
    uint32_t pull(Lock &l, float *to, uint32_t n) {
        uint32_t done = 0;
        while (done < n && !queue.empty() && (playing || tails)) {
            Queued &q = queue.front();
            void *context = q.b.pContext;
            if (!begun) {
                begun = true;
                if (callback) { engine.call(l, [&] { callback->OnBufferStart(context); }); continue; }
            }
            bool looping = q.loops != 0;
            uint32_t stop = looping ? q.loop_end : q.end, k = std::min(n - done, stop > at ? stop - at : 0);
            if (k) {
                float *out = to + static_cast<size_t>(done) * channels;
                if (adpcm.block) memcpy(out, q.decoded.data() + static_cast<size_t>(at) * channels, static_cast<size_t>(k) * channels * 4);
                else audio::to_float(format.sample, q.b.pAudioData + static_cast<size_t>(at) * format.frame(), out, static_cast<size_t>(k) * channels);
                at += k;
                done += k;
                played += k;
                continue;
            }
            if (looping) {
                if (q.loops != LOOP_INFINITE) q.loops--;
                at = q.loop;
                if (callback) engine.call(l, [&] { callback->OnLoopEnd(context); });
                continue;
            }
            bool last = (q.b.Flags & END_OF_STREAM) != 0;
            queue.pop_front();
            begun = false;
            at = queue.empty() ? 0 : queue.front().first;
            if (last) played = 0;
            if (callback) engine.call(l, [&] { callback->OnBufferEnd(context); if (last) callback->OnStreamEnd(); });
        }
        return done;
    }
    void turn(Lock &l) {
        std::vector<void *> gone;
        gone.swap(flushed);
        if (callback) for (void *c : gone) engine.call(l, [&] { callback->OnBufferEnd(c); });
        if (!playing && !tails) return;
        uint32_t hz = out_rate(), n = std::max(hz / 100, 1u);
        // NOSRC is for a voice whose rate is that of where it goes; one with another rate must be converted all the same.
        double step = static_cast<double>(rate) / hz * (flags & (NOPITCH | NOSRC) ? 1.0 : static_cast<double>(ratio));
        if (callback) {
            // How much must come so that this turn is whole.
            uint64_t have = 0, need = static_cast<uint64_t>(step * n) + 1;
            for (auto &q : queue) { have += q.loops ? need : q.end - (&q == &queue.front() ? std::min(at, q.end) : q.first); if (have >= need) break; }
            UINT bytes = have >= need ? 0 : static_cast<UINT>(adpcm.block ? ((need - have + adpcm.samples - 1) / adpcm.samples) * adpcm.block : (need - have) * format.frame());
            engine.call(l, [&] { if (engine.version) callback->OnVoiceProcessingPassStart(bytes); else reinterpret_cast<IXAudio20VoiceCallback *>(callback)->OnVoiceProcessingPassStart(); });
        }
        mix.assign(static_cast<size_t>(n) * channels, 0);
        uint32_t made = 0;
        if (step == 1 && phase == 0 && !primed) made = pull(l, mix.data(), n);
        else {
            // `past` has the frame before the place, the one at it and the two after it.
            uint32_t c = channels;
            for (; made < n; made++) {
                while (primed < 4 || phase >= 1) {
                    if (primed == 4) { memmove(past.data(), past.data() + c, static_cast<size_t>(3) * c * 4); primed = 3; phase -= 1; }
                    if (primed == 0) { std::fill(past.begin(), past.end(), 0.0f); primed = 1; }
                    if (!next(l, past.data() + static_cast<size_t>(primed) * c, static_cast<uint32_t>(step * (n - made)) + 4)) break;
                    primed++;
                }
                if (primed < 4 || phase >= 1) break;
                auto t = static_cast<float>(phase);
                for (uint32_t k = 0; k < c; k++) {
                    float a = past[k], b = past[c + k], d = past[2 * c + k], e = past[3 * c + k];
                    mix[static_cast<size_t>(made) * c + k] = b + 0.5f * t * (d - a + t * (2 * a - 5 * b + 4 * d - e + t * (3 * (b - d) + e - a)));
                }
                phase += step;
            }
            if (made < n && queue.empty()) {    // the sound ended: its last frames go out as they are
                for (uint32_t i = 1; i < primed && made < n; i++, made++) memcpy(&mix[static_cast<size_t>(made) * c], &past[static_cast<size_t>(i) * c], c * 4);
                primed = 0;
                phase = 0;
            }
        }
        if (made || !effects.empty()) finish(l);
        if (tails && queue.empty()) tails = false;
        if (callback) engine.call(l, [&] { callback->OnVoiceProcessingPassEnd(); });
    }
    // One frame for the resampler, read many at a time.
    uint32_t chunk_at = 0, chunk_have = 0;
    bool next(Lock &l, float *to, uint32_t ahead) {
        if (chunk_at == chunk_have) {
            uint32_t n = std::clamp(ahead, 1u, 4096u);
            chunk.resize(static_cast<size_t>(n) * channels);
            chunk_at = 0;
            chunk_have = pull(l, chunk.data(), n);
            if (!chunk_have) return false;
        }
        memcpy(to, &chunk[static_cast<size_t>(chunk_at++) * channels], channels * 4);
        return true;
    }
};

void Engine::turn(Lock &l) {
    uint64_t start = audio::now();
    auto all = callbacks;
    if (!all.empty()) call(l, [&] { for (auto *c : all) c->OnProcessingPassStart(); });
    if (!mastering) return;
    for (auto *v : voices) if (v->kind != VoiceBase::source) v->mix.assign(static_cast<size_t>(v->frames()) * v->channels, 0);
    // The voices of now, in the order that sound goes. One that goes meanwhile is waited for in `destroy`, or is not
    // in the list any more.
    std::vector<VoiceBase *> order(voices.begin(), voices.end());
    std::stable_sort(order.begin(), order.end(), [](VoiceBase *a, VoiceBase *b) { return a->kind != b->kind ? a->kind < b->kind : a->stage < b->stage; });
    for (auto *v : order) {
        if (std::find(voices.begin(), voices.end(), v) == voices.end()) continue;
        if (v->kind != VoiceBase::source && v->mix.empty()) continue;       // it came during this turn
        v->busy = true;
        if (v->kind == VoiceBase::source) static_cast<SourceVoice *>(v)->turn(l); else v->finish(l);
        if (std::find(voices.begin(), voices.end(), v) != voices.end()) v->busy = false;
        left.notify_all();
    }
    if (mastering && stream) stream->write(mastering->mix.data(), static_cast<uint32_t>(mastering->mix.size() / std::max(mastering->out_channels, 1u)));
    uint64_t took = audio::now() - start;
    busy_time += took;
    least = least ? std::min(least, took) : took;
    most = std::max(most, took);
    if (!all.empty()) call(l, [&] { for (auto *c : all) c->OnProcessingPassEnd(); });
}

// What both versions' interfaces do.
struct Core {
    Engine e;
    explicit Core(int version) : e(version) {}
    HRESULT add_callback(IXAudio2EngineCallback *c) { if (!c) return E_INVALIDARG; Lock l(e.lock); e.callbacks.push_back(c); return S_OK; }
    void remove_callback(IXAudio2EngineCallback *c) { Lock l(e.lock); auto i = std::find(e.callbacks.begin(), e.callbacks.end(), c); if (i != e.callbacks.end()) e.callbacks.erase(i); }
    template <class V, class I> HRESULT add(V *v, I **out, const XAUDIO2_VOICE_SENDS *sends, const XAUDIO2_EFFECT_CHAIN *chain) {
        HRESULT r = S_OK;
        if (v->kind != VoiceBase::master) { Lock l(e.lock); r = v->set_sends(sends); }
        if (r >= 0) r = v->SetEffectChain(chain);
        if (r < 0) { { Lock l(e.lock); for (auto &s : v->sends) s.to->users--; } delete v; return r; }
        Lock l(e.lock);
        e.voices.push_back(v);
        *out = v;
        return S_OK;
    }
    HRESULT source(IXAudio2SourceVoice **out, const WAVEFORMATEX *w, UINT flags, float ratio, IXAudio2VoiceCallback *callback, const XAUDIO2_VOICE_SENDS *sends, const XAUDIO2_EFFECT_CHAIN *chain) {
        if (!out) return E_INVALIDARG;
        *out = nullptr;
        if (!w || flags & ~(NOPITCH | NOSRC | USEFILTER) || !(ratio >= 1.0f / 1024 && ratio <= 1024)) return E_INVALIDARG;
        auto f = audio::read(w);
        Adpcm a;
        if (w->wFormatTag == WAVE_FORMAT_ADPCM && w->cbSize >= 32 && w->nChannels <= 2 && w->nChannels) {
            // ADPCMWAVEFORMAT: the samples of a block, and pairs of coefficients.
            auto *x = reinterpret_cast<const uint8_t *>(w) + 18;
            uint16_t samples, count;
            memcpy(&samples, x, 2);
            memcpy(&count, x + 2, 2);
            if (samples < 2 || !count || w->cbSize < 4 + 4 * count || w->nBlockAlign <= 7 * w->nChannels) return E_INVALIDARG;
            a = { w->nChannels, w->nBlockAlign, samples, std::vector<int16_t>(static_cast<size_t>(count) * 2) };
            memcpy(a.coefficients.data(), x + 4, static_cast<size_t>(count) * 4);
            f.sample = Sample::f32;
        }
        if (f.sample == Sample::none) { say(MBI_LOG_WARNING, "xaudio2: a source voice of format 0x%x isn't supported", w->wFormatTag); return hr(0x88890008); }
        if (f.channels > MOST_CHANNELS || f.rate < 1000 || f.rate > 200000) return E_INVALIDARG;
        auto *v = new SourceVoice(e, flags, f, ratio, callback);
        v->adpcm = std::move(a);
        return add(v, out, sends, chain);
    }
    HRESULT submix(IXAudio2SubmixVoice **out, UINT channels, UINT rate, UINT flags, UINT stage, const XAUDIO2_VOICE_SENDS *sends, const XAUDIO2_EFFECT_CHAIN *chain) {
        if (!out) return E_INVALIDARG;
        *out = nullptr;
        if (!channels || channels > MOST_CHANNELS || rate < 1000 || rate > 200000 || flags & ~USEFILTER) return E_INVALIDARG;
        return add(new SubmixVoice(e, VoiceBase::submix, flags, channels, rate, stage), out, sends, chain);
    }
    HRESULT master(IXAudio2MasteringVoice **out, UINT channels, UINT rate, UINT flags, const std::string &device, const XAUDIO2_EFFECT_CHAIN *chain) {
        if (!out) return E_INVALIDARG;
        *out = nullptr;
        audio::Device d;
        if (device.empty() ? !audio::default_device(false, d) : !audio::find_device(device, false, d)) return E_NOTFOUND;
        if (!channels) channels = d.channels;
        if (!rate) rate = d.shown();
        if (flags || channels > MOST_CHANNELS || rate < 1000 || rate > 200000) return E_INVALIDARG;
        { Lock l(e.lock); if (e.mastering) return XAUDIO2_E_INVALID_CALL; e.wanted = device; }
        auto *v = new MasteringVoice(e, VoiceBase::master, 0, channels, rate, 0);
        IXAudio2MasteringVoice *made = nullptr;
        HRESULT r = add(v, &made, nullptr, chain);
        if (r < 0) return r;
        {
            Lock l(e.lock);
            e.mastering = v;
            r = e.open();
            if (r >= 0 && e.running) e.begin();
        }
        if (r < 0) { e.destroy(v); return r; }
        *out = made;
        return S_OK;
    }
    HRESULT start() { Lock l(e.lock); e.begin(); return S_OK; }
    void stop() { Lock l(e.lock); e.stop(); }
    HRESULT commit(UINT set) { Lock l(e.lock); e.commit(set); return S_OK; }
    void performance(XAUDIO2_PERFORMANCE_DATA *out) {
        if (!out) return;
        *out = {};
        Lock l(e.lock);
        uint64_t t = audio::now();
        out->AudioCyclesSinceLastQuery = e.busy_time;
        out->TotalCyclesSinceLastQuery = t - e.asked;
        out->MinimumCyclesPerQuantum = static_cast<UINT>(e.least);
        out->MaximumCyclesPerQuantum = static_cast<UINT>(e.most);
        out->CurrentLatencyInSamples = e.stream ? e.stream->waiting() + e.stream->latency() : 0;
        out->GlitchesSinceEngineStarted = e.glitches;
        for (auto *v : e.voices) {
            if (v->kind == VoiceBase::source) { out->TotalSourceVoiceCount++; if (static_cast<SourceVoice *>(v)->playing) out->ActiveSourceVoiceCount++; }
            if (v->kind == VoiceBase::submix) out->ActiveSubmixVoiceCount++;
        }
        e.busy_time = e.least = e.most = 0;
        e.asked = t;
    }
};

class XAudio2 final : public Object<IXAudio2, IXAudio2Extension> {
    Core c;
protected:
    // 2.8's interface has the same methods under another IID.
    void *other(const GUID &iid) override { return iid == mbi::guid_of("60D8DAC8-5AA1-4E8E-B597-2F5E2883D484") || iid == mbi::guid_of("2B02E3CF-2E0B-4EC3-BE45-1B2A3FE7210D") ? static_cast<IXAudio2 *>(this) : nullptr; }
public:
    explicit XAudio2(int version) : c(version) { c.start(); }
    HRESULT RegisterForCallbacks(IXAudio2EngineCallback *k) override { return c.add_callback(k); }
    void UnregisterForCallbacks(IXAudio2EngineCallback *k) override { c.remove_callback(k); }
    HRESULT CreateSourceVoice(IXAudio2SourceVoice **o, const WAVEFORMATEX *w, UINT f, float r, IXAudio2VoiceCallback *k, const XAUDIO2_VOICE_SENDS *s, const XAUDIO2_EFFECT_CHAIN *e) override { return c.source(o, w, f, r, k, s, e); }
    HRESULT CreateSubmixVoice(IXAudio2SubmixVoice **o, UINT n, UINT r, UINT f, UINT g, const XAUDIO2_VOICE_SENDS *s, const XAUDIO2_EFFECT_CHAIN *e) override { return c.submix(o, n, r, f, g, s, e); }
    HRESULT CreateMasteringVoice(IXAudio2MasteringVoice **o, UINT n, UINT r, UINT f, const WCHAR *id, const XAUDIO2_EFFECT_CHAIN *e, int32_t) override {
        audio::Device d;
        if (id && *id && !device_of(id, d)) return E_NOTFOUND;
        return c.master(o, n, r, f, d.id, e);
    }
    HRESULT StartEngine() override { return c.start(); }
    void StopEngine() override { c.stop(); }
    HRESULT CommitChanges(UINT set) override { return c.commit(set); }
    void GetPerformanceData(XAUDIO2_PERFORMANCE_DATA *out) override { c.performance(out); }
    void SetDebugConfiguration(const void *, void *) override {}
    void GetProcessingQuantum(UINT *n, UINT *d) override { if (n) *n = 1; if (d) *d = 100; }
    void GetProcessor(UINT *p) override { if (p) *p = 1; }
};
// Devices by number, as the versions until 2.7 have them: the default one first.
std::vector<audio::Device> old_devices() {
    auto all = audio::devices(false);
    audio::Device d;
    if (audio::default_device(false, d)) std::stable_partition(all.begin(), all.end(), [&](const audio::Device &x) { return x.id == d.id; });
    return all;
}
HRESULT old_details(UINT i, XAUDIO2_DEVICE_DETAILS *out) {
    auto all = old_devices();
    if (!out || i >= all.size()) return E_INVALIDARG;
    *out = {};
    auto id = endpoint_id(all[i]), name = widen("Speakers (" + all[i].name + ")");
    std::copy_n(id.begin(), std::min<size_t>(id.size(), 255), out->DeviceID);
    std::copy_n(name.begin(), std::min<size_t>(name.size(), 255), out->DisplayName);
    out->Role = i == 0 ? 0xF : 0;               // GlobalDefaultDevice
    out->OutputFormat = audio::write(all[i].mix());
    return S_OK;
}
HRESULT old_master(Core &c, IXAudio2MasteringVoice **o, UINT n, UINT r, UINT f, UINT device, const XAUDIO2_EFFECT_CHAIN *e) {
    auto all = old_devices();
    if (device >= std::max<size_t>(all.size(), 1)) return E_INVALIDARG;
    return c.master(o, n, r, f, device ? all[device].id : "", e);       // the first is whichever is the default
}
// A structure of the program's that its method's types don't tell.
template <class T> const T *given(const void *p) { Given<T> g(const_cast<void *>(p)); return g ? g.operator->() : nullptr; }

class XAudio27 final : public Object<IXAudio27> {
    Core c;
public:
    explicit XAudio27(int version) : c(version) {}
    HRESULT GetDeviceCount(UINT *out) override { if (!out) return E_INVALIDARG; *out = static_cast<UINT>(old_devices().size()); return S_OK; }
    HRESULT GetDeviceDetails(UINT i, XAUDIO2_DEVICE_DETAILS *out) override { return old_details(i, out); }
    HRESULT Initialize(UINT, UINT) override { return c.start(); }
    HRESULT RegisterForCallbacks(IXAudio2EngineCallback *k) override { return c.add_callback(k); }
    void UnregisterForCallbacks(IXAudio2EngineCallback *k) override { c.remove_callback(k); }
    HRESULT CreateSourceVoice(IXAudio27SourceVoice **o, const WAVEFORMATEX *w, UINT f, float r, IXAudio2VoiceCallback *k, const void *s, const XAUDIO2_EFFECT_CHAIN *e) override { return c.source(reinterpret_cast<IXAudio2SourceVoice **>(o), w, f, r, k, given<XAUDIO2_VOICE_SENDS>(s), e); }
    HRESULT CreateSubmixVoice(IXAudio2SubmixVoice **o, UINT n, UINT r, UINT f, UINT g, const void *s, const XAUDIO2_EFFECT_CHAIN *e) override { return c.submix(o, n, r, f, g, given<XAUDIO2_VOICE_SENDS>(s), e); }
    HRESULT CreateMasteringVoice(IXAudio2MasteringVoice **o, UINT n, UINT r, UINT f, UINT device, const XAUDIO2_EFFECT_CHAIN *e) override { return old_master(c, o, n, r, f, device, e); }
    HRESULT StartEngine() override { return c.start(); }
    void StopEngine() override { c.stop(); }
    HRESULT CommitChanges(UINT set) override { return c.commit(set); }
    void GetPerformanceData(XAUDIO2_PERFORMANCE_DATA *out) override { c.performance(out); }
    void SetDebugConfiguration(const void *, void *) override {}
};

// A voice of 2.0 to 2.3, which passes on what is asked of it.
template <class I, class V> class OldVoice : public I, public OldFace {
protected:
    Engine &engine;
    V *v;
public:
    OldVoice(Engine &e, V *v) : engine(e), v(v) { as = this; }
    static IXAudio2Voice *now(Engine &e, IXAudio20Voice *old) {
        if (!old) return nullptr;
        for (auto *k : e.voices) if (k->old && k->old->as == old) return k->face();
        return reinterpret_cast<IXAudio2Voice *>(old);      // which is none
    }
    void GetVoiceDetails(XAUDIO2_VOICE_DETAILS *out) override { v->GetVoiceDetails(out); }
    HRESULT SetOutputVoices(const XAUDIO20_VOICE_SENDS *s) override;
    HRESULT SetEffectChain(const XAUDIO2_EFFECT_CHAIN *c) override { return v->SetEffectChain(c); }
    HRESULT EnableEffect(UINT i, UINT set) override { return v->EnableEffect(i, set); }
    HRESULT DisableEffect(UINT i, UINT set) override { return v->DisableEffect(i, set); }
    void GetEffectState(UINT i, BOOL *on) override { v->GetEffectState(i, on); }
    HRESULT SetEffectParameters(UINT i, const void *p, UINT n, UINT set) override { return v->SetEffectParameters(i, p, n, set); }
    HRESULT GetEffectParameters(UINT i, void *p, UINT n) override { return v->GetEffectParameters(i, p, n); }
    HRESULT SetFilterParameters(const XAUDIO2_FILTER_PARAMETERS *p, UINT set) override { return v->SetFilterParameters(p, set); }
    void GetFilterParameters(XAUDIO2_FILTER_PARAMETERS *p) override { v->GetFilterParameters(p); }
    HRESULT SetVolume(float k, UINT set) override { return v->SetVolume(k, set); }
    void GetVolume(float *k) override { v->GetVolume(k); }
    HRESULT SetChannelVolumes(UINT n, const float *k, UINT set) override { return v->SetChannelVolumes(n, k, set); }
    void GetChannelVolumes(UINT n, float *k) override { v->GetChannelVolumes(n, k); }
    IXAudio2Voice *locked(IXAudio20Voice *old) { Lock l(engine.lock); return now(engine, old); }
    HRESULT SetOutputMatrix(IXAudio20Voice *to, UINT in, UINT out, const float *k, UINT set) override { return v->SetOutputMatrix(locked(to), in, out, k, set); }
    void GetOutputMatrix(IXAudio20Voice *to, UINT in, UINT out, float *k) override { v->GetOutputMatrix(locked(to), in, out, k); }
    void DestroyVoice() override { v->DestroyVoice(); }     // and this object with it
};
class OldSourceVoice final : public OldVoice<IXAudio20SourceVoice, IXAudio2SourceVoice> {
public:
    using OldVoice::OldVoice;
    HRESULT Start(UINT f, UINT set) override { return v->Start(f, set); }
    HRESULT Stop(UINT f, UINT set) override { return v->Stop(f, set); }
    HRESULT SubmitSourceBuffer(const XAUDIO2_BUFFER *b, const XAUDIO2_BUFFER_WMA *w) override { return v->SubmitSourceBuffer(b, w); }
    HRESULT FlushSourceBuffers() override { return v->FlushSourceBuffers(); }
    HRESULT Discontinuity() override { return v->Discontinuity(); }
    HRESULT ExitLoop(UINT set) override { return v->ExitLoop(set); }
    void GetState(mbi::out<XAUDIO2_VOICE_STATE> out) override { v->GetState(out, 0); }
    HRESULT SetFrequencyRatio(float r, UINT set) override { return v->SetFrequencyRatio(r, set); }
    void GetFrequencyRatio(float *r) override { v->GetFrequencyRatio(r); }
};
using OldPlainVoice = OldVoice<IXAudio20Voice, IXAudio2Voice>;
// Their sends as the later versions have them; false if they can't be right.
struct Sends {
    std::vector<XAUDIO2_SEND_DESCRIPTOR> list;
    XAUDIO2_VOICE_SENDS all{};
    const XAUDIO2_VOICE_SENDS *at = nullptr;
    bool read(Engine &e, const XAUDIO20_VOICE_SENDS *s) {
        if (!s) return true;
        if (s->OutputCount > MOST_CHANNELS || (s->OutputCount && !s->pOutputVoices)) return false;
        Lock l(e.lock);
        for (UINT i = 0; i < s->OutputCount; i++) list.push_back({ 0, OldPlainVoice::now(e, s->pOutputVoices[i]) });
        all = { s->OutputCount, list.data() };
        at = &all;
        return true;
    }
};
template <class I, class V> HRESULT OldVoice<I, V>::SetOutputVoices(const XAUDIO20_VOICE_SENDS *s) { Sends k; return k.read(engine, s) ? v->SetOutputVoices(k.at) : E_INVALIDARG; }

// 2.0 to 2.3. `I` is IXAudio20 or IXAudio21, and `Callback` its voices' callbacks.
template <class I, class Callback> class OldXAudio final : public Object<I> {
    Core c;
    template <class W, class V, class O> void dress(V *v, O **out) {
        auto w = std::make_unique<W>(c.e, v);
        Lock l(c.e.lock);
        if (VoiceBase *b = c.e.find(v)) { *out = w.get(); b->old = std::move(w); }
    }
protected:
    void *other(const GUID &iid) override {
        if (iid != mbi::iid<IXAudio27>) return nullptr;
        // The IID says 2.7's to Mast.
        I *as = this;
        if (host->narrow) return reinterpret_cast<void *>(host->object_for_program(as, &mbi::interface<I>));
        host->expose_object(as, &mbi::interface<I>);
        return as;
    }
public:
    explicit OldXAudio(int version) : c(version) {}
    HRESULT GetDeviceCount(UINT *out) override { if (!out) return E_INVALIDARG; *out = static_cast<UINT>(old_devices().size()); return S_OK; }
    HRESULT GetDeviceDetails(UINT i, XAUDIO2_DEVICE_DETAILS *out) override { return old_details(i, out); }
    HRESULT Initialize(UINT, UINT) override { return c.start(); }
    HRESULT RegisterForCallbacks(IXAudio2EngineCallback *k) override { return c.add_callback(k); }
    void UnregisterForCallbacks(IXAudio2EngineCallback *k) override { c.remove_callback(k); }
    HRESULT CreateSourceVoice(IXAudio20SourceVoice **o, const WAVEFORMATEX *w, UINT f, float r, Callback *k, const void *s, const XAUDIO2_EFFECT_CHAIN *e) override {
        Sends to;
        IXAudio2SourceVoice *v = nullptr;
        if (!o || !to.read(c.e, given<XAUDIO20_VOICE_SENDS>(s))) return E_INVALIDARG;
        *o = nullptr;
        HRESULT h = c.source(&v, w, f, r, reinterpret_cast<IXAudio2VoiceCallback *>(k), to.at, e);
        if (h >= 0) dress<OldSourceVoice>(v, o);
        return h;
    }
    HRESULT CreateSubmixVoice(IXAudio20Voice **o, UINT n, UINT r, UINT f, UINT g, const void *s, const XAUDIO2_EFFECT_CHAIN *e) override {
        Sends to;
        IXAudio2SubmixVoice *v = nullptr;
        if (!o || !to.read(c.e, given<XAUDIO20_VOICE_SENDS>(s))) return E_INVALIDARG;
        *o = nullptr;
        HRESULT h = c.submix(&v, n, r, f, g, to.at, e);
        if (h >= 0) dress<OldPlainVoice>(static_cast<IXAudio2Voice *>(v), o);
        return h;
    }
    HRESULT CreateMasteringVoice(IXAudio20Voice **o, UINT n, UINT r, UINT f, UINT device, const XAUDIO2_EFFECT_CHAIN *e) override {
        IXAudio2MasteringVoice *v = nullptr;
        if (!o) return E_INVALIDARG;
        *o = nullptr;
        HRESULT h = old_master(c, &v, n, r, f, device, e);
        if (h >= 0) dress<OldPlainVoice>(static_cast<IXAudio2Voice *>(v), o);
        return h;
    }
    HRESULT StartEngine() override { return c.start(); }
    void StopEngine() override { c.stop(); }
    HRESULT CommitChanges(UINT set) override { return c.commit(set); }
    void GetPerformanceData(XAUDIO2_PERFORMANCE_DATA *out) override {
        if (!out) return;
        XAUDIO2_PERFORMANCE_DATA p;
        c.performance(&p);
        if (c.e.version == 3) { *out = p; return; }
        XAUDIO20_PERFORMANCE_DATA q = { p.AudioCyclesSinceLastQuery, p.TotalCyclesSinceLastQuery, p.MinimumCyclesPerQuantum, p.MaximumCyclesPerQuantum, p.MemoryUsageInBytes, p.CurrentLatencyInSamples, p.GlitchesSinceEngineStarted,
            p.ActiveSourceVoiceCount, p.TotalSourceVoiceCount, p.ActiveSubmixVoiceCount, p.ActiveSubmixVoiceCount, 0, 0 };
        memcpy(out, &q, sizeof q);
    }
    void SetDebugConfiguration(const void *, void *) override {}
};

// Exports.

template <int V> HRESULT XAudio2Create(IXAudio2 **out, UINT flags, UINT) {
    if (!out || flags & ~(1u | STOP_ENGINE_WHEN_IDLE | 0x20u)) return E_INVALIDARG;
    *out = new XAudio2(V);
    return S_OK;
}
HRESULT XAudio2CreateWithVersionInfo(IXAudio2 **out, UINT flags, UINT processor, DWORD) { return XAudio2Create<9>(out, flags, processor); }
template <int V> HRESULT CreateAudioReverb(IUnknown **out) { if (!out) return E_POINTER; *out = new_reverb(V); return S_OK; }
HRESULT CreateAudioVolumeMeter(IUnknown **out) { if (!out) return E_POINTER; *out = new_meter(); return S_OK; }
HRESULT CreateFX(const GUID &id, IUnknown **out, const void *data, UINT size) {
    if (!out) return E_POINTER;
    *out = new_effect(id);
    if (!*out) return CLASS_E_CLASSNOTAVAILABLE;
    if (data) { void *a = nullptr; if ((*out)->QueryInterface(mbi::iid<IXAPO>, { &a }) >= 0) { static_cast<IXAPO *>(a)->Initialize(data, size); static_cast<IXAPO *>(a)->Release(); } }
    return S_OK;
}
HRESULT CreateFX15(const GUID &id, IUnknown **out) { return CreateFX(id, out, nullptr, 0); }

// The classes of each version: XAudio2, AudioVolumeMeter and AudioReverb. xaudio2_1.dll isn't here: Mast doesn't know its
// class of XAudio2.
constexpr struct { int version; GUID xaudio, meter, reverb; } old_classes[] = {
    { 0, mbi::guid_of("FAC23F48-31F5-45A8-B49B-5225D61401AA"), mbi::guid_of("C0C56F46-29B1-44E9-9939-A32CE86867E2"), mbi::guid_of("6F6EA3A9-2CF5-41CF-91C1-2170B1540063") },
    { 2, mbi::guid_of("B802058A-464A-42DB-BC10-B650D6F2586A"), mbi::guid_of("F5CA7B34-8055-42C0-B836-216129EB7E30"), mbi::guid_of("629CF0DE-3ECC-41E7-9926-F7E43EEBEC51") },
    { 3, mbi::guid_of("4C5E637A-16C7-4DE3-9C46-5ED22181962D"), mbi::guid_of("E180344B-AC83-4483-959E-18A5C56A5E19"), mbi::guid_of("9CAB402C-1D37-44B4-886D-FA4F36170A4C") },
    { 4, mbi::guid_of("03219E78-5BC3-44D1-B92E-F63D89CC6526"), mbi::guid_of("C7338B95-52B8-4542-AA79-42EB016C8C1C"), mbi::guid_of("8BB7778B-645B-4475-9A73-1DE3170BD3AF") },
    { 5, mbi::guid_of("4C9B6DDE-6809-46E6-A278-9B6A97588670"), mbi::guid_of("2139E6DA-C341-4774-9AC3-B4E026347F64"), mbi::guid_of("D06DF0D0-8518-441E-822F-5451D5C595B8") },
    { 6, mbi::guid_of("3EDA9B49-2085-498B-9BB2-39A6778493DE"), mbi::guid_of("E48C5A3F-93EF-43BB-A092-2C7CEB946F27"), mbi::guid_of("CECEC95A-D894-491A-BEE3-5E106FB59F2D") },
    { 7, mbi::guid_of("5A508685-A254-4FBA-9B82-9A24B00306AF"), mbi::guid_of("CAC1105F-619B-4D04-831A-44E1CBF12D57"), mbi::guid_of("6A93130E-1D53-41D1-A9CF-E758800BB179") },
};
template <int V> HRESULT make_old(const GUID &iid, mbi::any out) {
    if constexpr (V == 0) return answer(new OldXAudio<IXAudio20, IXAudio20VoiceCallback>(V), iid, out);
    else if constexpr (V <= 3) return answer(new OldXAudio<IXAudio21, IXAudio2VoiceCallback>(V), iid, out);
    else return answer(new XAudio27(V), iid, out);
}
template <int V> HRESULT GetClassOld(const GUID &id, const GUID &iid, mbi::any out) {
    if (!out) return E_POINTER;
    *out = nullptr;
    for (auto &c : old_classes) {
        if (c.version != V) continue;
        // 2.7's debug versions of the three have classes of their own.
        if (id == c.xaudio || (V == 7 && id == mbi::guid_of("DB05EA35-0329-4D4B-A53A-6DEAD03D3852"))) return answer(new Factory(make_old<V>), iid, out);
        if (id == c.reverb || (V == 7 && id == mbi::guid_of("C4F82DD4-CB4E-4CE1-8BDB-EE32D4198269"))) return answer(new Factory([](const GUID &i, mbi::any o) { return answer(new_reverb(7), i, o); }), iid, out);
        if (id == c.meter || (V == 7 && id == mbi::guid_of("2D9A0F9C-E67B-4B24-AB44-92B3E770C020"))) return answer(new Factory([](const GUID &i, mbi::any o) { return answer(new_meter(), i, o); }), iid, out);
    }
    return CLASS_E_CLASSNOTAVAILABLE;
}
HRESULT CanUnload() { return S_FALSE; }
// The classes are there without being registered; DirectX's setup asks for it.
HRESULT Register() { return S_OK; }

} // namespace

template <int V> static const mbi_export exports_old[] = { MBI_EXPORT(DllCanUnloadNow, CanUnload), MBI_EXPORT(DllGetClassObject, GetClassOld<V>),
    MBI_EXPORT(DllRegisterServer, Register), MBI_EXPORT(DllUnregisterServer, Register) };
static mbi_export at(uint32_t ordinal, mbi_export e) { e.ordinal = ordinal; return e; }
static const mbi_export exports8[] = { MBI_EXPORT(XAudio2Create, XAudio2Create<8>), MBI_EXPORT(CreateAudioReverb, CreateAudioReverb<8>), MBI_EXPORT(CreateAudioVolumeMeter, CreateAudioVolumeMeter), MBI_EXPORT_C(CreateFX, CreateFX),
    x3daudio_initialize(true), x3daudio_calculate(), MBI_EXPORT(DllCanUnloadNow, CanUnload) };
// Games import the first by its number.
static const mbi_export exports9[] = { at(1, MBI_EXPORT(XAudio2Create, XAudio2Create<9>)), MBI_EXPORT(XAudio2CreateWithVersionInfo, XAudio2CreateWithVersionInfo), MBI_EXPORT(CreateAudioReverb, CreateAudioReverb<9>),
    MBI_EXPORT(CreateAudioVolumeMeter, CreateAudioVolumeMeter), MBI_EXPORT_C(CreateFX, CreateFX), x3daudio_initialize(true), x3daudio_calculate(), MBI_EXPORT(DllCanUnloadNow, CanUnload) };
// The one that programs bring along has these six, and is linked by their numbers alone.
static const mbi_export exports_own[] = { at(1, MBI_EXPORT(XAudio2Create, XAudio2Create<9>)), at(2, MBI_EXPORT(CreateAudioReverb, CreateAudioReverb<9>)), at(3, MBI_EXPORT(CreateAudioVolumeMeter, CreateAudioVolumeMeter)),
    at(4, MBI_EXPORT_C(CreateFX, CreateFX)), at(5, x3daudio_calculate()), at(6, x3daudio_initialize(true)), at(7, MBI_EXPORT(XAudio2CreateWithVersionInfo, XAudio2CreateWithVersionInfo)) };
static const mbi_export exports_fx[] = { MBI_EXPORT_C(CreateFX, CreateFX15) };
static const mbi_export exports_3d[] = { x3daudio_initialize(false), x3daudio_calculate() };
std::vector<mbi_module> xaudio2_modules() {
    std::vector<mbi_module> all = { { "xaudio2_0.dll", exports_old<0>, std::size(exports_old<0>), "9.22.1284.0" }, { "xaudio2_2.dll", exports_old<2>, std::size(exports_old<2>), "9.24.1400.0" }, { "xaudio2_3.dll", exports_old<3>, std::size(exports_old<3>), "9.25.1476.0" }, { "xaudio2_4.dll", exports_old<4>, std::size(exports_old<4>), "9.26.1590.0" },
        { "xaudio2_5.dll", exports_old<5>, std::size(exports_old<5>), "9.27.1734.0" }, { "xaudio2_6.dll", exports_old<6>, std::size(exports_old<6>), "9.28.1886.0" }, { "xaudio2_7.dll", exports_old<7>, std::size(exports_old<7>), "9.29.1962.0" }, { "xaudio2_8.dll", exports8, std::size(exports8), "10.0.19041.1" }, { "xaudio2_9.dll", exports9, std::size(exports9), "10.0.19041.1" },
        { "xaudio2_9redist.dll", exports_own, std::size(exports_own), "1.2.11.0" } };
    // These kept their functions from version to version.
    for (const char *name : { "xapofx1_0.dll", "xapofx1_1.dll", "xapofx1_2.dll", "xapofx1_3.dll", "xapofx1_4.dll", "xapofx1_5.dll" }) all.push_back({ name, exports_fx, std::size(exports_fx), "9.29.1962.0" });
    for (const char *name : { "x3daudio1_3.dll", "x3daudio1_4.dll", "x3daudio1_5.dll", "x3daudio1_6.dll", "x3daudio1_7.dll" }) all.push_back({ name, exports_3d, std::size(exports_3d), "9.28.1886.0" });
    return all;
}
std::vector<mbi_interface> xaudio2_interfaces() {
    std::vector<mbi_interface> all = { mbi::interface<IXAudio2EngineCallback>, mbi::interface<IXAudio2VoiceCallback>, mbi::interface<IXAudio2Voice>, mbi::interface<IXAudio2SourceVoice>, mbi::interface<IXAudio27SourceVoice>, mbi::interface<IXAudio2SubmixVoice>,
        mbi::interface<IXAudio2MasteringVoice>, mbi::interface<IXAudio2>, mbi::interface<IXAudio2Extension>, mbi::interface<IXAudio27>, mbi::interface<IXAudio20>, mbi::interface<IXAudio21>, mbi::interface<IXAudio20Voice>, mbi::interface<IXAudio20SourceVoice>, mbi::interface<IXAudio20VoiceCallback>, mbi::interface<IXAPO>, mbi::interface<IXAPOParameters> };
    mbi_interface eight = mbi::interface<IXAudio2>;
    memcpy(eight.iid, mbi::bytes_of("60D8DAC8-5AA1-4E8E-B597-2F5E2883D484").data(), 16);
    all.push_back(eight);
    mbi_interface apo = mbi::interface<IXAPO>, parameters = mbi::interface<IXAPOParameters>;
    memcpy(apo.iid, &IID_IXAPO27, 16);
    memcpy(parameters.iid, &IID_IXAPOParameters27, 16);
    all.push_back(apo);
    all.push_back(parameters);
    return all;
}
std::vector<mbi_structure> xaudio2_structures() {
    return { mbi::structure<XAUDIO2_BUFFER>, mbi::structure<XAUDIO2_BUFFER_WMA>, mbi::structure<XAUDIO2_VOICE_STATE>, mbi::structure<XAUDIO2_SEND_DESCRIPTOR>, mbi::structure<XAUDIO2_VOICE_SENDS>, mbi::structure<XAUDIO20_VOICE_SENDS>, mbi::structure<XAUDIO2_EFFECT_DESCRIPTOR>,
        mbi::structure<XAUDIO2_EFFECT_CHAIN>, mbi::structure<XAPO_LOCKFORPROCESS_PARAMETERS>, mbi::structure<XAPO_PROCESS_BUFFER_PARAMETERS> };
}
