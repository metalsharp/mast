// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// GetExtendedTcpTable and its kin: a program finds its own sockets, and who has the other end of a connection.
#include <winsock2.h>
#include <ws2tcpip.h>
#include <iphlpapi.h>

static void say(const char *format, ...) {
    char text[1000];
    DWORD did;
    va_list list;
    va_start(list, format);
    int n = wvsprintfA(text, format, list);
    va_end(list);
    WriteFile(GetStdHandle(STD_OUTPUT_HANDLE), text, n, &did, NULL);
}
static void *table(int udp, int family, int class) {
    DWORD size = 0, r = udp ? GetExtendedUdpTable(NULL, &size, TRUE, family, class, 0) : GetExtendedTcpTable(NULL, &size, TRUE, family, class, 0);
    if (r != ERROR_INSUFFICIENT_BUFFER) say("size: %lu\n", r);
    size += 4096;
    void *t = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, size);
    r = udp ? GetExtendedUdpTable(t, &size, TRUE, family, class, 0) : GetExtendedTcpTable(t, &size, TRUE, family, class, 0);
    if (r) { say("table: %lu\n", r); ExitProcess(1); }
    return t;
}
static USHORT port(SOCKET s) { struct sockaddr_in a; int n = sizeof a; getsockname(s, (void *)&a, &n); return a.sin_port; }
void start(void) {
    WSADATA d; WSAStartup(0x202, &d);
    struct sockaddr_in a = { AF_INET }; a.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    SOCKET l = socket(AF_INET, SOCK_STREAM, 0), c = socket(AF_INET, SOCK_STREAM, 0), u = socket(AF_INET, SOCK_DGRAM, 0);
    bind(l, (void *)&a, sizeof a); listen(l, 1); a.sin_port = port(l);
    connect(c, (void *)&a, sizeof a); SOCKET o = accept(l, NULL, NULL);
    a.sin_port = 0; bind(u, (void *)&a, sizeof a);
    DWORD me = GetCurrentProcessId();
    MIB_TCPTABLE_OWNER_PID *t = table(0, AF_INET, TCP_TABLE_OWNER_PID_ALL);
    int listens = 0, here = 0, there = 0, sorted = 1;
    for (DWORD i = 0; i < t->dwNumEntries; i++) {
        MIB_TCPROW_OWNER_PID *r = &t->table[i];
        if (r->dwOwningPid != me) continue;
        if (r->dwState == MIB_TCP_STATE_LISTEN && r->dwLocalPort == port(l)) listens++;
        if (r->dwState == MIB_TCP_STATE_ESTAB && r->dwLocalPort == port(c) && r->dwRemotePort == port(l) && r->dwRemoteAddr == a.sin_addr.s_addr) here++;
        if (r->dwState == MIB_TCP_STATE_ESTAB && r->dwLocalPort == port(l) && r->dwRemotePort == port(c)) there++;
        if (i && ntohl(r[-1].dwLocalAddr) > ntohl(r->dwLocalAddr)) sorted = 0;
    }
    say("listens %d, connected %d and %d, in order %d\n", listens, here, there, sorted);
    t = table(0, AF_INET, TCP_TABLE_OWNER_PID_LISTENER); int others = 0;
    for (DWORD i = 0; i < t->dwNumEntries; i++) others += t->table[i].dwState != MIB_TCP_STATE_LISTEN;
    MIB_TCPTABLE *p = table(0, AF_INET, TCP_TABLE_BASIC_CONNECTIONS); int plain = 0;
    for (DWORD i = 0; i < p->dwNumEntries; i++) { others += p->table[i].dwState == MIB_TCP_STATE_LISTEN; plain += p->table[i].dwLocalPort == port(c); }
    MIB_TCPTABLE_OWNER_MODULE *m = table(0, AF_INET, TCP_TABLE_OWNER_MODULE_CONNECTIONS); int module = 0;
    for (DWORD i = 0; i < m->dwNumEntries; i++) module += m->table[i].dwLocalPort == port(c) && m->table[i].dwOwningPid == me;
    say("wrong kind %d, plain %d, with module %d\n", others, plain, module);
    MIB_UDPTABLE_OWNER_PID *v = table(1, AF_INET, UDP_TABLE_OWNER_PID); int udp = 0;
    for (DWORD i = 0; i < v->dwNumEntries; i++) udp += v->table[i].dwLocalPort == port(u) && v->table[i].dwOwningPid == me;
    SOCKET s6 = socket(AF_INET6, SOCK_STREAM, 0); struct sockaddr_in6 b = { AF_INET6 }; b.sin6_addr = in6addr_loopback; int n = sizeof b;
    bind(s6, (void *)&b, sizeof b); listen(s6, 1); getsockname(s6, (void *)&b, &n);
    MIB_TCP6TABLE_OWNER_PID *w = table(0, AF_INET6, TCP_TABLE_OWNER_PID_LISTENER); int six = 0;
    for (DWORD i = 0; i < w->dwNumEntries; i++) six += w->table[i].dwLocalPort == b.sin6_port && w->table[i].dwOwningPid == me && w->table[i].ucLocalAddr[15] == 1;
    say("udp %d, six %d, sizes %u %u %u %u\n", udp, six, (int)sizeof *t->table, (int)sizeof *m->table, (int)sizeof *w->table, (int)sizeof *v->table);
    DWORD size = 0;
    say("bad family %lu, bad class %lu\n", GetExtendedTcpTable(NULL, &size, 0, 5, 5, 0), GetExtendedTcpTable(NULL, &size, 0, AF_INET, 9, 0));
    (void)o; ExitProcess(0);
}
