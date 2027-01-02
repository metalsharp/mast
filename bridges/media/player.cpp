// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
#include "player.hpp"
#include <algorithm>
#include <chrono>
#include <thread>

using media::Frame, media::SECOND, media::Time;
constexpr size_t AHEAD = 6;                             // pictures that are decoded before their time

struct Player::State {
    struct Way { Line is; std::unique_ptr<media::Decoder> decoder; std::deque<Frame> frames; bool ended = false, told = false, first = true, sound = false; };
    std::shared_ptr<media::Feed> feed;
    std::shared_ptr<Speaker> speaker;
    std::vector<Way> ways;
    std::recursive_mutex telling;
    std::shared_ptr<std::function<void(What, HRESULT)>> tell;
    std::mutex lock;                                    // of what is below
    Change changed;
    std::deque<std::function<void()>> wishes;
    bool quit = false, awake = false;
    bool going = false, starting = false, over = false;
    double speed = 1;
    Time first = 0, last = 0;                           // the part to play
    Time at = 0, since = 0;                             // the time that was, and the system's then
    // Only the thread's.
    Time target = 0;
    int steps = 0;

    static Time system() { return static_cast<Time>(clock_gettime_nsec_np(CLOCK_UPTIME_RAW) / 100); }
    void say(What w, HRESULT r = S_OK) {
        std::lock_guard hold(telling);
        if (auto t = tell) (*t)(w, r);
    }
    Time time() {                                       // under the lock
        if (!going) return at;
        Time now = system();
        if (speaker && !speaker->ended()) { at = std::max(at, speaker->time()); since = now; return at; }
        return at + static_cast<Time>(static_cast<double>(now - since) * speed);
    }
    void hold_clock() { std::lock_guard hold(lock); at = time(); going = starting = false; }
    void go_to(Time to) {
        hold_clock();
        if (feed->duration) to = std::min(to, feed->duration);
        to = std::max<Time>(to, 0);
        feed->seek(to);
        target = to;
        for (auto &w : ways) { w.decoder->flush(); w.frames.clear(); w.ended = w.told = false; w.first = true; if (!w.sound) w.is.to->flush(); }
        double s;
        { std::lock_guard hold(lock); at = to; over = false; s = speed; }
        if (speaker) speaker->begin(to, s);
    }
    bool open() {
        std::vector<int> used(feed->tracks.size());
        for (auto &w : ways) {
            auto i = static_cast<size_t>(w.is.track);
            if (i >= feed->tracks.size() || !(w.decoder = media::Decoder::make(feed->tracks[i].is.get()))) return false;
            used[i] = 1;
        }
        for (size_t i = 0; i < used.size(); i++) feed->want(static_cast<int>(i), used[i]);
        return true;
    }
    // Decodes one packet for a track that has room.
    bool fill(Way &w) {
        if (w.ended || (w.sound ? !speaker->room() : w.frames.size() >= AHEAD)) return false;
        int track = w.is.track;
        auto p = feed->read(track);
        w.decoder->send(p.get());
        if (!p) w.ended = true;
        while (Frame f = w.decoder->receive()) {
            // What comes before the place that was asked for is only there for the decoder.
            if (!w.sound && f->pts + std::max<Time>(f->duration, 1) <= target) { if (w.frames.empty() && w.ended) w.frames.push_back(f); continue; }
            if (w.sound) w.is.to->take(f); else w.frames.push_back(f);
        }
        return true;
    }
    // Gives away what is due, and says how long until the next is.
    double deliver(bool running, Time now, double rate) {
        double wait = 0.1;
        for (auto &w : ways) {
            if (!w.sound) {
                bool timed = w.is.to->timed();
                while (!w.frames.empty()) {
                    Frame f = w.frames.front();
                    if (timed) {
                        if (!w.first && (!running || f->pts > now + SECOND / 1000)) { if (running) wait = std::min(wait, static_cast<double>(f->pts - now) / SECOND / rate); break; }
                        // A later one is due as well.
                        if (!w.first && w.frames.size() > 1 && w.frames[1]->pts <= now && !w.is.to->all()) { w.frames.pop_front(); continue; }
                    } else if (!w.is.to->room()) break;
                    w.frames.pop_front();
                    w.first = false;
                    w.is.to->take(f);
                    if (steps && !--steps) { hold_clock(); { std::lock_guard hold(lock); at = f->pts; } if (speaker) speaker->stop(); say(PAUSED); return 0; }
                }
            }
            if (w.ended && w.frames.empty() && !w.told) { w.told = true; w.is.to->end(); }
        }
        return wait;
    }
    bool finished(Time now) {
        for (auto &w : ways) if (!w.told || !w.is.to->done()) return false;
        // The last picture has its time too.
        return now >= feed->duration || (speaker && ways.size() == 1);
    }
    void work() {
        if (!open()) { say(FAILED, MF_E_TOPO_CODEC_NOT_FOUND); return; }
        for (auto &w : ways) w.sound = w.is.to == speaker;
        for (;;) {
            std::unique_lock hold(lock);
            while (!wishes.empty() && !quit) {
                auto what = std::move(wishes.front());
                wishes.pop_front();
                hold.unlock();
                what();
                hold.lock();
            }
            if (quit) break;
            hold.unlock();
            bool busy = false;
            for (auto &w : ways) busy |= fill(w);
            if (speaker) speaker->pump();
            hold.lock();
            if (starting && std::all_of(ways.begin(), ways.end(), [&](Way &w) { return w.ended || (w.sound ? speaker->ready() : !w.frames.empty() || !w.first); })) {
                starting = false;
                going = true;
                since = system();
                if (speaker) speaker->start();
                hold.unlock();
                say(STARTED);
                hold.lock();
            }
            bool running = going;
            Time now = time(), end = last;
            double rate = speed;
            hold.unlock();
            double wait = deliver(running, now, rate);
            if (running && ((end && now >= end) || finished(now))) {
                hold_clock();
                { std::lock_guard inside(lock); over = true; if (end) at = end; else if (feed->duration) at = feed->duration; }
                if (speaker) speaker->stop();
                say(ENDED);
                continue;
            }
            hold.lock();
            if (quit || !wishes.empty() || busy) continue;
            if (going || starting) changed.wait_for(hold, std::chrono::duration<double>(std::clamp(wait, 0.0005, 0.01)), [&] { return quit || awake || !wishes.empty(); });
            else changed.wait(hold, [&] { return quit || awake || !wishes.empty(); });
            awake = false;
        }
        if (speaker) speaker->stop();
        for (auto &w : ways) w.decoder = nullptr;
    }
    void wish(std::function<void()> what) { std::lock_guard hold(lock); wishes.push_back(std::move(what)); changed.notify_all(); }
};

Player::Player(std::shared_ptr<media::Feed> feed, std::vector<Line> lines, std::shared_ptr<Speaker> speaker, std::function<void(What, HRESULT)> tell) : state(std::make_shared<State>()) {
    state->feed = std::move(feed);
    state->speaker = std::move(speaker);
    state->tell = std::make_shared<std::function<void(What, HRESULT)>>(std::move(tell));
    for (auto &l : lines) { State::Way w; w.is = l; state->ways.push_back(std::move(w)); }
    run([s = state] { s->work(); });
}
Player::~Player() {
    { std::lock_guard hold(state->lock); state->quit = true; state->changed.notify_all(); }
    std::lock_guard hold(state->telling);
    state->tell = nullptr;
}
void Player::play() {
    auto *s = state.get();
    s->wish([s] {
        bool again, already;
        Time to;
        { std::lock_guard hold(s->lock); to = s->first; again = s->over; already = s->going || s->starting; }
        if (again) s->go_to(to);
        if (already) { s->say(STARTED); return; }
        std::lock_guard hold(s->lock);
        s->starting = true;
    });
}
void Player::pause() { auto *s = state.get(); s->wish([s] { s->hold_clock(); if (s->speaker) s->speaker->stop(); s->say(PAUSED); }); }
void Player::stop() { auto *s = state.get(); s->wish([s] { Time to; { std::lock_guard hold(s->lock); to = s->first; } s->go_to(to); s->say(STOPPED); }); }
void Player::part(Time from, Time to) { std::lock_guard hold(state->lock); state->first = from; state->last = to; }
void Player::seek(Time to) {
    auto *s = state.get();
    s->wish([s, to] {
        bool was;
        { std::lock_guard hold(s->lock); was = s->going || s->starting; }
        s->go_to(to);
        { std::lock_guard hold(s->lock); s->starting = was; }
        s->say(SEEKED);
    });
}
void Player::step(int count) { auto *s = state.get(); s->wish([s, count] { s->steps = count; std::lock_guard hold(s->lock); if (!s->going) s->starting = true; }); }
void Player::rate(double speed) {
    auto *s = state.get();
    s->wish([s, speed] {
        bool was;
        Time to;
        { std::lock_guard hold(s->lock); if (s->speed == speed) return; to = s->time(); was = s->going || s->starting; s->speed = speed; }
        s->go_to(to);
        std::lock_guard hold(s->lock);
        s->starting = was;
    });
}
double Player::rate() const { std::lock_guard hold(state->lock); return state->speed; }
Time Player::now() const { std::lock_guard hold(state->lock); return state->time(); }
bool Player::playing() const { std::lock_guard hold(state->lock); return state->going || state->starting; }
bool Player::ended() const { std::lock_guard hold(state->lock); return state->over; }
void Player::wake() { std::lock_guard hold(state->lock); state->awake = true; state->changed.notify_all(); }
media::Feed &Player::feed() const { return *state->feed; }
