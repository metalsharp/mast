// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// The client's side of NTLM, by Microsoft's open specification [MS-NLMP], and its wrapping for Negotiate by RFC 4178.
// Only NTLMv2, and never without a name and a password that the program gave. Needs nothing of the bridge, so that
// tests/net/vectors.cpp can compare it with the specification's examples.
#pragma once
#include <cstdint>
#include <string>

namespace net::ntlm {

struct Credentials { std::u16string user, domain, password; };
Credentials credentials(const std::u16string &user, const std::u16string &password);     // "DOMAIN\user", "user@domain" or "user"

// The keys and answers of 3.3.2, from numbers that are given.
struct Answer { std::string nt, lm, session_key; };
Answer answer(const Credentials &c, const std::string &server_challenge, const std::string &client_challenge, uint64_t time, const std::string &names);
std::string rc4(const std::string &key, const std::string &data);
std::string signing_key(const std::string &session_key);
std::string sealing_key(const std::string &session_key);

std::string negotiate_message();
// `service` is such as "HTTP/server". `certificate` is the TLS server's, or empty. Empty: the challenge is no good.
// `session_key` is for `signature`, or empty if the server has no need of one.
std::string authenticate_message(const Credentials &c, const std::string &negotiate, const std::string &challenge, const std::u16string &service, const std::string &certificate, std::string &session_key);
std::string signature(const std::string &session_key, const std::string &message);
// RFC 5929's tls-server-end-point.
std::string channel_binding(const std::string &certificate);

// Negotiate's tokens around them, with NTLM as the only mechanism.
std::string first_token(const std::string &message);
std::string next_token(const std::string &message, const std::string &session_key);
std::string message_of(const std::string &token);               // the mechanism's, or ""

} // namespace net::ntlm
