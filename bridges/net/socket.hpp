// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// A WebSocket, on NSURLSessionWebSocketTask. As for exchanges its functions block, and `cancel` ends them.
//
// That task gives and takes whole messages and closes both ways at once. So a message that the program sends in
// fragments is gathered and goes as one, fragments that come aren't told apart, and after `shut` nothing comes any more.
// When this side closes first, the task tells this side's own status and not the server's answer to it.
#pragma once
#include "net.hpp"

namespace net {

class Socket {
public:
    enum Kind { binary, binary_part, text, text_part, close_kind };     // WINHTTP_WEB_SOCKET_BUFFER_TYPE
    static std::shared_ptr<Socket> make();
    virtual ~Socket() = default;
    // The handshake. An answer other than 101 is no error: the response has it, without its body.
    virtual DWORD open(Exchange &facts, Events &events) = 0;
    virtual DWORD send(Kind kind, const void *data, DWORD n, DWORD timeout) = 0;
    virtual DWORD receive(void *to, DWORD n, DWORD *got, Kind *kind, DWORD timeout) = 0;
    virtual DWORD shut(uint16_t status, const std::string &reason) = 0;
    virtual DWORD close(uint16_t status, const std::string &reason, DWORD timeout) = 0;
    virtual bool closed(uint16_t *status, std::string *reason) = 0;
    virtual void cancel() = 0;
    std::atomic<DWORD> keep_alive{30000};
};

} // namespace net
