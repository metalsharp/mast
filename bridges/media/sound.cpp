// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// The player's sound, by the audio bridge's WASAPI in shared mode: as programs do it, so that the engine mixes it, and so
// that MAST_AUDIO holds for it too.
#include "../audio/wasapi.hpp"
#include <algorithm>
#include <cmath>
#include "player.hpp"

using media::SECOND, media::Time;

struct Speaker::Device {
    Ref<IAudioClient> client;
    Ref<IAudioRenderClient> out;
    Ref<IAudioClock> clock;
    audio::Format is{ audio::Sample::f32, 2, 48000, 3 };
    uint64_t frequency = 0;
    UINT size = 0;
    // Without a device: how long it has run.
    Time ran = 0, since = 0;
    bool on = false;
    static Time system() { return static_cast<Time>(clock_gettime_nsec_np(CLOCK_UPTIME_RAW) / 100); }
    template <class T> Ref<T> service() { void *p = nullptr; client->GetService(mbi::iid<T>, { &p }); return Ref<T>(static_cast<T *>(p)); }
    Device() {
        constexpr GUID ENUMERATOR = mbi::guid_of("BCDE0395-E52F-467C-8E3D-C4579291692E");
        IClassFactory *f = nullptr;
        uint64_t a[] = { argument(&ENUMERATOR), argument(&mbi::iid<IClassFactory>), argument(&f) };
        call_module("mmdevapi.dll", "DllGetClassObject", "iqq{out:IClassFactory}", a);
        if (!f) return;
        Ref<IClassFactory> factory(f);
        void *p = nullptr;
        if (failed(f->CreateInstance(nullptr, mbi::iid<IMMDeviceEnumerator>, { &p })) || !p) return;
        Ref<IMMDeviceEnumerator> all(static_cast<IMMDeviceEnumerator *>(p));
        IMMDevice *d = nullptr;
        if (failed(all->GetDefaultAudioEndpoint(0, 0, &d)) || !d) return;
        Ref<IMMDevice> device(d);
        p = nullptr;
        if (failed(d->Activate(mbi::iid<IAudioClient>, 1, { nullptr }, { &p })) || !p) return;
        client = Ref<IAudioClient>(static_cast<IAudioClient *>(p));
        // Float in stereo: the engine makes of it what the device has.
        struct __attribute__((packed)) { WORD tag, channels; DWORD rate, bytes; WORD align, bits, extra; } f32 = { 3, 2, 48000, 384000, 8, 32, 0 };
        constexpr DWORD CONVERTS = 0x80000000 | 0x08000000;
        if (failed(client->Initialize(0, CONVERTS, SECOND / 5, 0, reinterpret_cast<const WAVEFORMATEX *>(&f32), nullptr)) || failed(client->GetBufferSize(&size))) { client = {}; return; }
        out = service<IAudioRenderClient>();
        clock = service<IAudioClock>();
        if (!out || !clock || failed(clock->GetFrequency(&frequency)) || !frequency) client = {};
    }
    uint64_t played() {
        if (client) {
            uint64_t at = 0, when = 0;
            clock->GetPosition(&at, &when);
            return static_cast<uint64_t>(std::llround(static_cast<double>(at) / static_cast<double>(frequency) * is.rate));
        }
        return static_cast<uint64_t>(ran + (on ? system() - since : 0)) * is.rate / SECOND;
    }
    void run(bool go) {
        if (client) { if (go) client->Start(); else client->Stop(); }
        if (go && !on) since = system();
        if (!go && on) ran += system() - since;
        on = go;
    }
    void reset() { run(false); ran = 0; if (client) client->Reset(); }
};

Speaker::Speaker() : device(std::make_unique<Device>()) {}
Speaker::~Speaker() { device->reset(); }
bool Speaker::room() { std::lock_guard hold(lock); return waiting.size() < device->is.rate * device->is.frame() / 2; }
bool Speaker::ready() { std::lock_guard hold(lock); return ending || made >= device->is.rate / 5; }
bool Speaker::ended() { std::lock_guard hold(lock); return ending && device->played() >= made; }
bool Speaker::done() { return ended(); }
void Speaker::end() { std::lock_guard hold(lock); if (resampler) resampler->convert(nullptr, waiting); made = given + waiting.size() / device->is.frame(); ending = true; }
void Speaker::take(const media::Frame &f) {
    std::lock_guard hold(lock);
    const size_t each = device->is.frame();
    if (!resampler) resampler = std::make_unique<media::Resampler>(device->is, speed);
    std::vector<uint8_t> some;
    resampler->convert(f.get(), some);
    // Where it belongs, in frames from `base`: gaps and overlaps of less than 50 ms are the file's rounding.
    int64_t at = std::llround(static_cast<double>(f->pts - base) / speed * device->is.rate / SECOND), off = at - static_cast<int64_t>(made), slack = device->is.rate / 20;
    if (off < 0 && (off < -slack || !made)) some.erase(some.begin(), some.begin() + static_cast<ptrdiff_t>(std::min(some.size(), static_cast<size_t>(-off) * each)));
    else if (off > slack && off < int64_t(device->is.rate) * 60) waiting.resize(waiting.size() + static_cast<size_t>(off) * each);
    waiting.insert(waiting.end(), some.begin(), some.end());
    made = given + waiting.size() / each;
}
void Speaker::flush() { std::lock_guard hold(lock); device->reset(); waiting.clear(); resampler = nullptr; made = given = 0; ending = running = false; }
void Speaker::begin(Time at, double s) { flush(); std::lock_guard hold(lock); base = at; speed = s; }
void Speaker::start() { pump(); std::lock_guard hold(lock); running = true; device->run(true); }
void Speaker::stop() { std::lock_guard hold(lock); running = false; device->run(false); }
void Speaker::pump() {
    std::lock_guard hold(lock);
    const size_t each = device->is.frame();
    size_t n = waiting.size() / each;
    if (!n) return;
    if (device->client) {
        UINT queued = 0;
        BYTE *to = nullptr;
        device->client->GetCurrentPadding(&queued);
        n = std::min<size_t>(n, device->size - std::min(queued, device->size));
        if (!n || failed(device->out->GetBuffer(static_cast<UINT>(n), { &to })) || !to) return;
        auto *from = reinterpret_cast<const float *>(waiting.data());
        auto *f = reinterpret_cast<float *>(to);
        for (size_t i = 0; i < 2 * n; i++) f[i] = from[i] * level * sides[i & 1];
        device->out->ReleaseBuffer(static_cast<UINT>(n), 0);
    }
    waiting.erase(waiting.begin(), waiting.begin() + static_cast<ptrdiff_t>(n * each));
    given += n;
}
Time Speaker::time() { std::lock_guard hold(lock); return base + static_cast<Time>(static_cast<double>(std::min(device->played(), made)) * speed * SECOND / device->is.rate); }
void Speaker::volume(float v) { std::lock_guard hold(lock); level = std::clamp(v, 0.0f, 1.0f); }
void Speaker::balance(float left, float right) { std::lock_guard hold(lock); sides[0] = std::clamp(left, 0.0f, 1.0f); sides[1] = std::clamp(right, 0.0f, 1.0f); }
