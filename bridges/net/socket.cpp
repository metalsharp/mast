// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// WebSockets, see socket.hpp.
#include <CommonCrypto/CommonDigest.h>
#include <algorithm>
#include <chrono>
#include <cstring>
#include "socket.hpp"

namespace net {

enum : uint8_t { MORE = 0, TEXT = 1, BINARY = 2, CLOSE = 8, PING = 9, PONG = 10, FIN = 0x80 };
constexpr size_t PIECE = 65536;
constexpr DWORD PONG_TIME = 10000;                              // for frames that the program didn't ask for

bool Utf8::take(const void *data, size_t n) {
    for (auto *p = static_cast<const uint8_t *>(data), *end = p + n; p != end; p++) {
        uint8_t c = *p;
        if (left) {
            if (c < low || c > high) return false;
            low = 0x80;
            high = 0xBF;
            left--;
            continue;
        }
        if (c < 0x80) continue;
        if (c < 0xC2 || c > 0xF4) return false;
        left = c < 0xE0 ? 1 : c < 0xF0 ? 2 : 3;
        // Neither longer than needed, nor a surrogate, nor above U+10FFFF.
        low = c == 0xE0 ? 0xA0 : c == 0xF0 ? 0x90 : 0x80;
        high = c == 0xED ? 0x9F : c == 0xF4 ? 0x8F : 0xBF;
    }
    return true;
}

std::string Socket::new_key() {
    std::string k(16, 0);
    arc4random_buf(k.data(), k.size());
    return base64(k);
}
bool Socket::accepts(const Headers &h, const std::string &key) {
    auto text = key + "258EAFA5-E914-47DA-95CA-C5AB0DC85B11";
    uint8_t d[CC_SHA1_DIGEST_LENGTH];
    CC_SHA1(text.data(), static_cast<CC_LONG>(text.size()), d);
    auto *accept = find(h, "Sec-WebSocket-Accept");
    // No extension was asked for.
    return accept && *accept == base64(std::string(reinterpret_cast<char *>(d), sizeof d)) && has_token(h, "Upgrade", "websocket") && has_token(h, "Connection", "upgrade") && !find(h, "Sec-WebSocket-Extensions");
}

Socket::~Socket() {
    if (timer) { dispatch_source_cancel(timer); dispatch_release(timer); }
}
void Socket::start() {
    std::weak_ptr<Socket> self = weak_from_this();
    timer = dispatch_source_create(DISPATCH_SOURCE_TYPE_TIMER, 0, 0, dispatch_get_global_queue(QOS_CLASS_UTILITY, 0));
    uint64_t every = keep_alive * NSEC_PER_MSEC;
    dispatch_source_set_timer(timer, dispatch_time(DISPATCH_TIME_NOW, static_cast<int64_t>(every)), every, NSEC_PER_SEC);
    dispatch_source_set_event_handler(timer, ^{
        auto s = self.lock();
        if (!s) return;
        // A frame that goes out now does as well.
        std::unique_lock g(s->sending, std::try_to_lock);
        if (g && !s->shut_off) s->frame(FIN | PING, nullptr, 0, PONG_TIME);
    });
    dispatch_resume(timer);
}

DWORD Socket::frame(uint8_t first, const void *data, size_t n, DWORD timeout) {
    std::string out;
    out += static_cast<char>(first);
    if (n < 126) out += static_cast<char>(0x80 | n);
    else {
        int k = n < 65536 ? 2 : 8;
        out += static_cast<char>(0x80 | (k == 2 ? 126 : 127));
        while (k--) out += static_cast<char>(static_cast<uint64_t>(n) >> (8 * k));
    }
    uint8_t mask[4];
    arc4random_buf(mask, sizeof mask);
    out.append(reinterpret_cast<char *>(mask), sizeof mask);
    auto *at = static_cast<const uint8_t *>(data);
    size_t gone = 0;
    do {
        size_t k = std::min(n - gone, PIECE), head = out.size();
        out.resize(head + k);
        for (size_t i = 0; i < k; i++) out[head + i] = static_cast<char>(at[gone + i] ^ mask[(gone + i) & 3]);
        if (DWORD e = wire->put(out.data(), out.size(), timeout)) return e;
        out.clear();
        gone += k;
    } while (gone < n);
    return OK;
}

DWORD Socket::send(Kind kind, const void *data, DWORD n, DWORD timeout) {
    std::lock_guard g(sending);
    { std::lock_guard h(lock); if (stopped) return CANCELLED; }
    if (shut_off) return INVALID_OPERATION;
    int is = kind == text || kind == text_part ? TEXT : BINARY;
    bool whole = kind == text || kind == binary;
    if (sent_kind >= 0 && sent_kind != is) return BAD_PARAMETER;
    if (is == TEXT) {
        auto now = sent_text;
        if (!now.take(data, n) || (whole && !now.whole())) return BAD_PARAMETER;
        sent_text = whole ? Utf8() : now;
    }
    DWORD e = frame(static_cast<uint8_t>((whole ? FIN : 0) | (sent_kind >= 0 ? MORE : is)), data, n, timeout);
    sent_kind = whole ? -1 : is;
    return e;
}

// What the server did wrong ends the connection, after this side said why.
DWORD Socket::wrong(uint16_t status) {
    shut(status, "");
    std::lock_guard g(lock);
    if (!error) error = INVALID_RESPONSE;
    return error;
}
DWORD Socket::bytes(size_t n, Clock::time_point began, DWORD timeout) {
    // The server is alive as long as it answers pings, unless the program wants less patience than that.
    auto patience = timeout == FOREVER || !timeout ? 0 : static_cast<uint64_t>(timeout) + (timeout >= keep_alive ? keep_alive : 0);
    while (wire->have() < n) {
        if (wire->ended) return ABORTED;
        DWORD wait = FOREVER;
        if (patience) {
            auto gone = std::chrono::duration_cast<std::chrono::milliseconds>(Clock::now() - began).count();
            if (static_cast<uint64_t>(gone) >= patience) return TIMEOUT;
            wait = static_cast<DWORD>(std::min<uint64_t>(patience - static_cast<uint64_t>(gone), FOREVER - 1));
        }
        DWORD e = wire->fill(wait);
        if (e == TIMEOUT) continue;
        if (e) return e;
        began = Clock::now();
    }
    return OK;
}

// Reads up to some of a message, or the server's close.
DWORD Socket::next(void *to, DWORD n, DWORD *got, Kind *kind, Clock::time_point began, DWORD timeout) {
    for (;;) {
        if (!in_frame) {
            if (DWORD e = bytes(2, began, timeout)) return e;
            auto head = [&](size_t i) { return static_cast<uint8_t>(wire->in[wire->at + i]); };
            uint8_t first = head(0), second = head(1), op = first & 15;
            size_t more = (second & 127) == 126 ? 2 : (second & 127) == 127 ? 8 : 0;
            if (DWORD e = bytes(2 + more, began, timeout)) return e;
            uint64_t size = second & 127;
            if (more) { size = 0; for (size_t i = 0; i < more; i++) size = size << 8 | head(2 + i); }
            // A server masks nothing, and there are no extensions for the other bits.
            if (first & 0x70 || second & 0x80 || size >> 63) return wrong(1002);
            if (op >= CLOSE) {
                if (op > PONG || size > 125 || !(first & FIN)) return wrong(1002);
                if (DWORD e = bytes(2 + size, began, timeout)) return e;
                auto body = wire->in.substr(wire->at + 2, size);
                wire->at += 2 + size;
                if (op == PING) { std::lock_guard g(sending); if (!shut_off) frame(FIN | PONG, body.data(), body.size(), PONG_TIME); }
                if (op != CLOSE) { began = Clock::now(); continue; }
                uint16_t status = 1005;                         // none was given
                if (size == 1) return wrong(1002);
                if (size) {
                    status = static_cast<uint16_t>(static_cast<uint8_t>(body[0]) << 8 | static_cast<uint8_t>(body[1]));
                    if (status < 1000 || status > 4999 || (status > 1003 && status < 1007) || (status > 1014 && status < 3000)) return wrong(1002);
                    Utf8 check;
                    if (!check.take(body.data() + 2, body.size() - 2) || !check.whole()) return wrong(1007);
                }
                std::lock_guard g(lock);
                close_status = status;
                close_reason = size ? body.substr(2) : "";
                peer_closed = true;
                *got = 0;
                *kind = close_kind;
                return OK;
            }
            if (op > BINARY || (op == MORE) != in_message) return wrong(1002);
            wire->at += 2 + more;
            if (op != MORE) { message_is_text = op == TEXT; received_text = {}; in_message = true; }
            in_frame = true;
            left = size;
            last = first & FIN;
        }
        // As much of the frame as there is room for, though it may come in parts.
        auto want = static_cast<DWORD>(std::min<uint64_t>(left, n));
        *got = 0;
        while (*got < want) {
            if (DWORD e = bytes(1, began, timeout)) { if (*got && e == TIMEOUT) break; return e; }
            auto k = static_cast<DWORD>(std::min<size_t>(wire->have(), want - *got));
            memcpy(static_cast<char *>(to) + *got, wire->in.data() + wire->at, k);
            wire->at += k;
            *got += k;
            left -= k;
            began = Clock::now();
        }
        bool whole = !left && last;
        if (message_is_text && (!received_text.take(to, *got) || (whole && !received_text.whole()))) return wrong(1007);
        if (!left) in_frame = false;
        if (whole) in_message = false;
        if (!whole && !*got) continue;                          // an empty part tells nothing
        *kind = message_is_text ? whole ? text : text_part : whole ? binary : binary_part;
        return OK;
    }
}

DWORD Socket::receive(void *to, DWORD n, DWORD *got, Kind *kind, DWORD timeout) {
    *got = 0;
    {
        std::lock_guard g(lock);
        if (stopped) return CANCELLED;
        if (reading || closing || told_closed) return INVALID_OPERATION;
        if (error) return error;
        reading = true;
    }
    DWORD e;
    bool cancelled;
    for (;;) {
        e = next(to, n, got, kind, Clock::now(), timeout);
        std::lock_guard g(lock);
        // Once a close waits this thread reads for it, and what comes is thrown away.
        if (closing && !e && !peer_closed) continue;
        cancelled = closing || stopped;
        if (e && e != TIMEOUT && !error) error = e;
        if (!e && *kind == close_kind) told_closed = true;
        reading = false;
        changed.notify_all();
        break;
    }
    if (cancelled) { *got = 0; return CANCELLED; }
    return e;
}

DWORD Socket::shut(uint16_t status, const std::string &reason) {
    std::lock_guard g(sending);
    { std::lock_guard h(lock); if (stopped) return CANCELLED; if (error) return error; }
    if (shut_off.exchange(true)) return INVALID_OPERATION;
    std::string body;
    if (status != 1005) { body += static_cast<char>(status >> 8); body += static_cast<char>(status); body += reason; }
    return frame(FIN | CLOSE, body.data(), body.size(), PONG_TIME);
}

DWORD Socket::close(uint16_t status, const std::string &reason, DWORD timeout) {
    {
        std::lock_guard g(lock);
        if (stopped) return CANCELLED;
        if (closing) return INVALID_OPERATION;
        closing = true;
    }
    if (!shut_off) if (DWORD e = shut(status, reason)) { std::lock_guard g(lock); if (!peer_closed) return e; }
    auto began = Clock::now();
    auto until = began + std::chrono::milliseconds(timeout);
    std::unique_lock g(lock);
    auto over = [&] { return peer_closed || stopped || error || !reading; };
    if (timeout == FOREVER || !timeout) changed.wait(g, over);
    else if (!changed.wait_until(g, until, over)) {
        // The thread that reads would wait on for what doesn't come.
        g.unlock();
        cancel();
        return TIMEOUT;
    }
    if (!peer_closed && !stopped && !error) {
        reading = true;
        g.unlock();
        char thrown[4096];
        DWORD e, k;
        Kind kind = binary;
        do {
            DWORD rest = FOREVER;
            if (timeout != FOREVER && timeout) {
                auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(until - Clock::now()).count();
                if (ms <= 0) { e = TIMEOUT; break; }
                rest = static_cast<DWORD>(ms);
            }
            e = wire->have() || rest == FOREVER ? OK : wire->fill(rest);
            if (!e) e = next(thrown, sizeof thrown, &k, &kind, Clock::now(), rest);
        } while (!e && kind != close_kind);
        g.lock();
        reading = false;
        if (e && !error) error = e;
        changed.notify_all();
    }
    return peer_closed ? static_cast<DWORD>(OK) : stopped ? static_cast<DWORD>(CANCELLED) : error;
}
bool Socket::closed(uint16_t *status, std::string *reason) {
    std::lock_guard g(lock);
    if (!peer_closed) return false;
    *status = close_status;
    *reason = close_reason;
    return true;
}
void Socket::cancel() {
    { std::lock_guard g(lock); stopped = true; }
    wire->interrupt();
    changed.notify_all();
}

} // namespace net
