// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// What plays a file: one thread that decodes its tracks and gives each picture away at its time, by the sound's clock if
// there is sound. The media session, the media engine, MFPlay and DirectShow's renderers have their pictures and their
// sound from here.
#pragma once
#include <deque>
#include "../common/exact.hpp"
#include "kit.hpp"

// Where a track ends.
struct Outlet {
    virtual ~Outlet() = default;
    virtual bool timed() { return true; }               // each comes at its time; otherwise as soon as there is room
    virtual bool all() { return false; }                // also those that are late
    virtual bool room() { return true; }
    virtual void take(const media::Frame &f) = 0;
    virtual void flush() {}
    virtual void end() {}                               // no more come
    virtual bool done() { return true; }                // and everything is out
};

// Sound into the default device by WASAPI, as the program's own would go. Where the Mac has none, time goes on without it.
class Speaker final : public Outlet {
public:
    Speaker();
    ~Speaker() override;
    bool timed() override { return false; }
    bool room() override;
    void take(const media::Frame &f) override;
    void flush() override;
    void end() override;
    bool done() override;
    // Sound before this time is left out, and what is missing after it is silence.
    void begin(media::Time at, double speed);
    void start();
    void stop();
    void pump();                                        // gives the device what it has room for
    bool ready();                                       // enough is here to start
    bool ended();                                       // nothing comes any more, so that this is no clock
    media::Time time();                                 // of what is heard now
    // All of them from 0 to 1.
    void volume(float v);
    void balance(float left, float right);
private:
    struct Device;
    std::unique_ptr<Device> device;
    std::mutex lock;
    std::unique_ptr<media::Resampler> resampler;
    std::vector<uint8_t> waiting;
    media::Time base = 0;
    double speed = 1;
    uint64_t made = 0, given = 0;                       // frames since `base`
    bool ending = false, running = false;
    float level = 1, sides[2] = { 1, 1 };
};

// The interfaces that it uses of the audio bridge.
std::vector<mbi_interface> sound_interfaces();

// Pictures into a window, or a part of it.
class Screen final : public Outlet {
public:
    void take(const media::Frame &f) override;
    void window(HWND w);
    HWND window();
    // A part of the picture, from 0 to 1, into a rectangle of the window's; without one into all of it.
    void place(const NormalizedRect *from, const RECT *to);
    void placed(NormalizedRect &from, RECT &to);
    void fill();                                        // all of the window again
    bool fills();
    void keep_shape(bool on);
    void border(DWORD color);
    void repaint();
    void clear();
    media::Frame picture();                             // the last one
    SIZE size(SIZE *shape = nullptr);
private:
    void draw(const media::Frame &f);
    std::mutex lock, drawing;
    HWND to = 0;
    NormalizedRect from{ 0, 0, 1, 1 };
    RECT where{};
    bool whole = true, shaped = true;
    DWORD edge = 0;
    media::Frame last;
    Reachable pixels;
};
// A picture as a DIB with a BITMAPINFOHEADER of 32 bits a pixel, the last line first, in the program's memory for
// CoTaskMemFree; or into `to`, if there is room for it.
uint8_t *dib_of(const media::Frame &f, DWORD &size);

// A window of the bridge's own, on the thread that makes it. The handler says whether it has answered a message.
class OwnWindow {
public:
    using Handler = std::function<bool(HWND w, UINT message, uintptr_t a, intptr_t b, intptr_t &answer)>;
    OwnWindow(const char16_t *title, DWORD style, HWND parent, Handler handler);
    ~OwnWindow();
    OwnWindow(const OwnWindow &) = delete;
    HWND handle() const { return is; }
    void post(UINT message, uintptr_t a = 0, intptr_t b = 0) const;
private:
    HWND is = 0;
};
constexpr HWND MESSAGES_ONLY = static_cast<uint64_t>(-3);

class Player {
public:
    enum What { STARTED, PAUSED, STOPPED, SEEKED, ENDED, FAILED };
    struct Line { int track; std::shared_ptr<Outlet> to; };
    // `tell` hears what became of each wish, on the player's thread.
    Player(std::shared_ptr<media::Feed> feed, std::vector<Line> lines, std::shared_ptr<Speaker> speaker, std::function<void(What, HRESULT)> tell);
    ~Player();
    void play();
    void pause();
    void stop();                                        // and to the beginning
    void seek(media::Time to);
    void part(media::Time from, media::Time to);        // where its beginning and its end are; 0: the file's
    void step(int count);                               // pictures forward, and then a pause
    void rate(double speed);
    double rate() const;
    media::Time now() const;
    bool playing() const;
    bool ended() const;
    void wake();                                        // an outlet has room again
    media::Feed &feed() const;
private:
    struct State;
    std::shared_ptr<State> state;
};
