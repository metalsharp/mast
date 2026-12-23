// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// HTTP/2, from RFC 9113. To an Exchange a stream is a Wire on which HTTP/1.1 is spoken: the request that it puts there
// becomes frames, and the answer's frames become a status line, headers and a body that the stream's end ends.
#pragma once
#include "net.hpp"

namespace net::http2 {

// A stream on a connection that is there for such requests, or null.
std::shared_ptr<Wire> on_known(const Target &target, const std::string &group, bool marked, bool queue);
// The first stream of a new connection, whose server chose HTTP/2. `keep_alive`: after so many milliseconds without a
// word from the server it is asked whether it is still there, 0 for never.
std::shared_ptr<Wire> on_new(std::shared_ptr<Wire> connection, DWORD keep_alive);
// Closes connections that nobody uses.
void close_idle();

} // namespace net::http2
