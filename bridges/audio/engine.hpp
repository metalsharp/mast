// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// The audio engine: the Mac's devices, and streams that are mixed for each. WASAPI is a thin layer on it, and
// DirectSound, XAudio2 and winmm are clients of its streams, as they are of WASAPI on Windows.
#pragma once
#include <CoreAudio/CoreAudio.h>
#include <functional>
#include <memory>
#include <vector>
#include "../common/windows.hpp"

#pragma pack(push, 1)
struct WAVEFORMATEX {
    WORD wFormatTag, nChannels;
    DWORD nSamplesPerSec, nAvgBytesPerSec;
    WORD nBlockAlign, wBitsPerSample, cbSize;
};
struct WAVEFORMATEXTENSIBLE {
    WAVEFORMATEX Format;
    WORD wValidBitsPerSample;           // or wSamplesPerBlock
    DWORD dwChannelMask;
    GUID SubFormat;
};
#pragma pack(pop)
static_assert(sizeof(WAVEFORMATEX) == 18 && sizeof(WAVEFORMATEXTENSIBLE) == 40);
constexpr WORD WAVE_FORMAT_PCM = 1, WAVE_FORMAT_ADPCM = 2, WAVE_FORMAT_IEEE_FLOAT = 3, WAVE_FORMAT_EXTENSIBLE = 0xFFFE;
constexpr GUID KSDATAFORMAT_SUBTYPE_PCM = mbi::guid_of("00000001-0000-0010-8000-00AA00389B71"),
    KSDATAFORMAT_SUBTYPE_IEEE_FLOAT = mbi::guid_of("00000003-0000-0010-8000-00AA00389B71");

namespace audio {

enum class Sample : uint8_t { none, u8, s16, s24, s32, f32, f64 };
struct Format {
    Sample sample = Sample::none;
    uint32_t channels = 0, rate = 0, mask = 0;
    uint32_t bytes() const { return sample == Sample::u8 ? 1 : sample == Sample::s16 ? 2 : sample == Sample::s24 ? 3 : sample == Sample::f64 ? 8 : 4; }
    uint32_t frame() const { return bytes() * channels; }
    bool operator==(const Format &) const = default;
};
// What a format of Windows' is, with sample `none` for one that isn't plain samples.
Format read(const WAVEFORMATEX *format);
WAVEFORMATEXTENSIBLE write(const Format &format);
uint32_t default_mask(uint32_t channels);
void to_float(Sample from, const void *in, float *out, size_t samples);
void from_float(Sample to, const float *in, void *out, size_t samples);
// How loud each input channel is in each output channel: out * in gains, [o * in + i].
std::vector<float> matrix(uint32_t in, uint32_t in_mask, uint32_t out, uint32_t out_mask);

struct Device {
    std::string id;                     // the Mac's, which stays the same between runs
    std::string name;                   // what the person sees
    std::string maker;
    bool input = false;
    uint32_t rate = 48000, channels = 2, mask = 3;
    // What programs are told of its rate. A device of a higher one is shown as Windows sets devices up by itself, with 48000
    // or 44100, which is what programs are made for, and what they play is brought to the device's own rate.
    uint32_t shown() const { return rate <= 48000 ? rate : rate % 11025 ? 48000 : 44100; }
    uint32_t smallest = 128, largest = 4096;    // of what the device takes at a time, in frames
    uint32_t transport = 0;
    AudioObjectID object = 0;
    Format mix() const { return { Sample::f32, channels, shown(), mask }; }
};
std::vector<Device> devices(bool input);
bool default_device(bool input, Device &out);
bool find_device(const std::string &id, bool input, Device &out);

enum class Change { added, removed, default_changed, format };
// Calls `what` on a thread of its own at each change, until the number that this gives is taken to `unwatch`.
int watch_devices(std::function<void(Change, const Device &)> what);
void unwatch_devices(int number);

// One stream, to a device or from one. The client's side is a ring of frames in the client's own format.
class Stream {
public:
    virtual ~Stream() = default;
    virtual bool start() = 0;
    virtual void stop() = 0;
    virtual bool running() const = 0;
    virtual void reset() = 0;                   // what is in the ring goes
    // Out: how many frames wait to be played. In: how many wait to be read.
    virtual uint32_t waiting() const = 0;
    virtual uint32_t room() const = 0;          // the ring's size in frames
    // Out: a stream that ran dry and went on is given up to 80 ms more to have waiting than the client is told of, so that a client
    // that is late once in a while isn't heard to be. It costs those that never are late nothing.
    virtual void lenient() = 0;
    virtual bool dry() const = 0;               // there is nothing at all to be played
    // Copies between the ring and the client; gives how many frames it took. NULL writes silence.
    virtual uint32_t write(const void *frames, uint32_t count) = 0;
    virtual uint32_t read(void *frames, uint32_t count) = 0;
    // The frames played or taken in since the start, at this moment, and when that is in units of 100 ns.
    virtual uint64_t position(uint64_t *when) const = 0;
    virtual void volume(uint32_t channel, float gain) = 0;
    virtual void master(float gain) = 0;        // of the whole stream
    virtual void rate(double hz) = 0;           // plays the ring at another rate than its format's
    virtual float peak(uint32_t channel) = 0;   // the loudest since the last look
    // Called on the engine's thread (not the device's own) after each turn of the device's.
    virtual void on_turn(std::function<void()> what) = 0;
    virtual bool lost() const = 0;              // the device is gone
    virtual uint32_t turn() const = 0;          // the frames of the device's rate that each turn takes
    virtual uint32_t latency() const = 0;       // and those between the ring and the ear
};
// `turn` is how many frames of the device's rate it should take at a time, or 0 for 10 ms.
std::unique_ptr<Stream> open(const Device &device, const Format &format, uint32_t ring, uint32_t turn, bool loopback = false);
// Units of 100 ns, of QueryPerformanceCounter's clock.
uint64_t now();
void leave();

} // namespace audio
