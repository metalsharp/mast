// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// A WebSocket, by RFC 6455, on the connection whose request was answered with 101. As for exchanges its functions block,
// and `cancel` ends them. One thread may send while another receives.
//
// Nothing is read but while a receive or a close waits, so that a server can't send more than the program takes. Pings
// are answered then too. This side's own pings go out by a timer, and a receive's time begins anew with all that comes.
#pragma once
#include <chrono>
#include <dispatch/dispatch.h>
#include "net.hpp"

namespace net {

// Whether text is UTF-8, which may come in pieces that part a character.
class Utf8 {
    uint32_t left = 0, low = 0x80, high = 0xBF;
public:
    bool take(const void *data, size_t n);
    bool whole() const { return !left; }
};

class Socket : public std::enable_shared_from_this<Socket> {
public:
    enum Kind { binary, binary_part, text, text_part, close_kind };     // WINHTTP_WEB_SOCKET_BUFFER_TYPE
    Socket(std::shared_ptr<Wire> wire, DWORD keep_alive) : wire(std::move(wire)), keep_alive(keep_alive) {}
    ~Socket();
    void start();                                               // the pings
    DWORD send(Kind kind, const void *data, DWORD n, DWORD timeout);
    // Gives what is there of a message, up to the end of the server's frame.
    DWORD receive(void *to, DWORD n, DWORD *got, Kind *kind, DWORD timeout);
    // Says that nothing more will be sent. What the server still sends can be received.
    DWORD shut(uint16_t status, const std::string &reason);
    // The same if it wasn't said yet, and waits for the server's word. A receive that waits ends as cancelled.
    DWORD close(uint16_t status, const std::string &reason, DWORD timeout);
    // What the server closed with. False as long as it didn't.
    bool closed(uint16_t *status, std::string *reason);
    void cancel();

    // The handshake: the headers that ask for it, and whether an answer of 101 is right.
    static std::string new_key();
    static bool accepts(const Headers &answer, const std::string &key);

private:
    using Clock = std::chrono::steady_clock;
    std::shared_ptr<Wire> wire;
    const DWORD keep_alive;
    dispatch_source_t timer = nullptr;

    std::mutex sending;                                         // of the frames that go out, and of what goes with them
    int sent_kind = -1;                                         // of the message whose first parts have gone
    Utf8 sent_text;
    std::atomic<bool> shut_off{false};

    std::mutex lock;                                            // of what follows, but for the reader's own
    std::condition_variable changed;
    bool reading = false, closing = false, peer_closed = false, told_closed = false, stopped = false;
    DWORD error = OK;
    uint16_t close_status = 0;
    std::string close_reason;
    // The reader's own: the frame that is read, and the message that it belongs to.
    uint64_t left = 0;
    bool in_frame = false, last = false, message_is_text = false, in_message = false;
    Utf8 received_text;

    DWORD frame(uint8_t first, const void *data, size_t n, DWORD timeout);     // with `sending`
    DWORD bytes(size_t n, Clock::time_point began, DWORD timeout);
    DWORD next(void *to, DWORD n, DWORD *got, Kind *kind, Clock::time_point began, DWORD timeout);
    DWORD wrong(uint16_t status);
};

} // namespace net
