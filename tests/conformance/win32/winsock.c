// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only

// Winsock's conversions and its last error, which need no network. tests/sockets has the rest.

#include "../test.h"

static u8 data[512];

static void conversions(void) {
    FOR(htonl); SEE("windows/win32/api/winsock/nf-winsock-htonl"); CASE("bytes turned"); IS("result", htonl(0x01020304), 0x04030201);
    FOR(ntohl); SEE("windows/win32/api/winsock/nf-winsock-ntohl"); CASE("bytes turned"); IS("result", ntohl(0x01020304), 0x04030201);
    FOR(htons); SEE("windows/win32/api/winsock/nf-winsock-htons"); CASE("bytes turned"); IS("result", (u16)htons(0x0102), 0x0201);
    FOR(ntohs); SEE("windows/win32/api/winsock/nf-winsock-ntohs"); CASE("bytes turned"); IS("result", (u16)ntohs(0xABCD), 0xCDAB);
    FOR(inet_addr); SEE("windows/win32/api/winsock2/nf-winsock2-inet_addr");
    CASE("four parts"); IS("result", inet_addr("1.2.3.4"), 0x04030201);
    CASE("one number"); IS("result", inet_addr("0x7F000001"), 0x0100007F);
    CASE("not an address"); IS("result", inet_addr("one.two"), 0xFFFFFFFF);
    FOR(inet_ntoa); SEE("windows/win32/api/winsock2/nf-winsock2-inet_ntoa");
    CASE("an address"); TEXT("text", inet_ntoa(0x0100A8C0), "192.168.0.1");
}

static void with_a_socket(void) {
    u32 out = 0; u16 small = 0;
    FOR(WSAHtonl); SEE("windows/win32/api/winsock2/nf-winsock2-wsahtonl");
    CASE("before WSAStartup"); IS("result", WSAHtonl(1, 5, &out), -1); IS("WSAGetLastError", WSAGetLastError(), 10093);
    WSAStartup(0x202, data);
    u64 s = socket(2, 1, 6);
    CASE("a socket"); IS("result", WSAHtonl(s, 0x01020304, &out), 0); IS("value", out, 0x04030201);
    CASE("no socket"); IS("result", WSAHtonl(~0ull, 1, &out), -1); IS("WSAGetLastError", WSAGetLastError(), 10038);
    CASE("no place"); IS("result", WSAHtonl(s, 1, 0), -1); IS("WSAGetLastError", WSAGetLastError(), 10014);
    FOR(WSANtohl); SEE("windows/win32/api/winsock2/nf-winsock2-wsantohl"); CASE("a socket"); IS("result", WSANtohl(s, 0x0A0B0C0D, &out), 0); IS("value", out, 0x0D0C0B0A);
    FOR(WSAHtons); SEE("windows/win32/api/winsock2/nf-winsock2-wsahtons"); CASE("a socket"); IS("result", WSAHtons(s, 0x1234, &small), 0); IS("value", small, 0x3412);
    FOR(WSANtohs); SEE("windows/win32/api/winsock2/nf-winsock2-wsantohs"); CASE("a socket"); IS("result", WSANtohs(s, 0x1234, &small), 0); IS("value", small, 0x3412);
    FOR(__WSAFDIsSet); SEE("windows/win32/api/winsock/nf-winsock-__wsafdisset");
    // An fd_set: a count, then the sockets.
    u64 set[4] = { 2, 7, s, 0 };
    CASE("in the set"); TRUE_("result", __WSAFDIsSet(s, set));
    CASE("not in it"); IS("result", __WSAFDIsSet(9, set), 0);
    FOR(WSASetLastError); SEE("windows/win32/api/winsock/nf-winsock-wsasetlasterror"); CASE("a code"); WSASetLastError(10035);
    IS("GetLastError", GetLastError(), 10035);
    FOR(WSAGetLastError); SEE("windows/win32/api/winsock/nf-winsock-wsagetlasterror"); CASE("the thread's last error"); SetLastError(10054); IS("result", WSAGetLastError(), 10054);
    FOR(WSAIsBlocking); SEE("windows/win32/api/winsock2/nf-winsock2-wsaisblocking"); CASE("never, in Winsock 2"); IS("result", WSAIsBlocking(), 0);
    closesocket(s);
    WSACleanup();
}

void test(void) {
    conversions();
    with_a_socket();
}
