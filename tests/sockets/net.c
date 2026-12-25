// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// tests/sockets/net.c: Windows Sockets on loopback. Streams and datagrams that block and that don't, select and
// WSAPoll, overlapped requests with a completion port, events and routines, AcceptEx and ConnectEx, cancelling,
// options, names, and sockets that another process gets. The program is its own child: `net.exe child PORT`.
// With a name, only that check runs.

#include <winsock2.h>
#include <ws2tcpip.h>
#include <mswsock.h>
#include <mstcpip.h>
#include <iphlpapi.h>
#include <netioapi.h>
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int failures;
#define CHECK(c) do { if (!(c)) { printf("  failed: %s, line %d, error %d\n", #c, __LINE__, WSAGetLastError()); failures++; return; } } while (0)

// A listening socket on 127.0.0.1 or ::1 at a port the system picks, and its address.
static SOCKET listener(int family, struct sockaddr_storage *where, int *size) {
    SOCKET l = socket(family, SOCK_STREAM, IPPROTO_TCP);
    if (l == INVALID_SOCKET) return l;
    memset(where, 0, sizeof *where);
    if (family == AF_INET) {
        struct sockaddr_in *a = (struct sockaddr_in *)where;
        a->sin_family = AF_INET;
        a->sin_addr.s_addr = htonl(INADDR_LOOPBACK);
        *size = sizeof *a;
    } else {
        struct sockaddr_in6 *a = (struct sockaddr_in6 *)where;
        a->sin6_family = AF_INET6;
        a->sin6_addr = in6addr_loopback;
        *size = sizeof *a;
    }
    if (bind(l, (struct sockaddr *)where, *size) || listen(l, 8) || getsockname(l, (struct sockaddr *)where, size)) { closesocket(l); return INVALID_SOCKET; }
    return l;
}

// A connected pair over loopback: client and server.
static int pair(int family, SOCKET *client, SOCKET *server) {
    struct sockaddr_storage a;
    int n = sizeof a;
    SOCKET l = listener(family, &a, &n);
    if (l == INVALID_SOCKET) return 0;
    *client = socket(family, SOCK_STREAM, 0);
    if (connect(*client, (struct sockaddr *)&a, n)) { closesocket(l); return 0; }
    *server = accept(l, NULL, NULL);
    closesocket(l);
    return *server != INVALID_SOCKET;
}

// Whether the process takes next to no processor time for so many milliseconds.
static int quiet_for(DWORD ms) {
    FILETIME a, b, k[2], u[2];
    GetProcessTimes(GetCurrentProcess(), &a, &b, &k[0], &u[0]);
    Sleep(ms);
    GetProcessTimes(GetCurrentProcess(), &a, &b, &k[1], &u[1]);
    return (k[1].dwLowDateTime - k[0].dwLowDateTime) + (u[1].dwLowDateTime - u[0].dwLowDateTime) < ms * 10000 / 5;
}
static void streams(void) {
    SOCKET c, s;
    CHECK(pair(AF_INET, &c, &s));
    CHECK(send(c, "hello", 5, 0) == 5);
    char b[64] = {0};
    CHECK(recv(s, b, sizeof b, 0) == 5 && !memcmp(b, "hello", 5));
    // MSG_PEEK leaves it there.
    CHECK(send(s, "back", 4, 0) == 4);
    CHECK(recv(c, b, 2, MSG_PEEK) == 2 && !memcmp(b, "ba", 2));
    CHECK(recv(c, b, 4, MSG_WAITALL) == 4 && !memcmp(b, "back", 4));
    // Names of both ends agree.
    struct sockaddr_in mine, theirs;
    int n1 = sizeof mine, n2 = sizeof theirs;
    CHECK(!getsockname(c, (struct sockaddr *)&mine, &n1) && !getpeername(s, (struct sockaddr *)&theirs, &n2));
    CHECK(n1 == 16 && n2 == 16 && mine.sin_family == AF_INET && mine.sin_port == theirs.sin_port);
    // The end: shutdown sends it, and recv gives 0.
    CHECK(!shutdown(c, SD_SEND));
    CHECK(recv(s, b, sizeof b, 0) == 0);
    CHECK(send(c, "x", 1, 0) == SOCKET_ERROR && WSAGetLastError() == WSAESHUTDOWN);
    closesocket(c);
    closesocket(s);
    // A socket that isn't one.
    CHECK(send((SOCKET)0x1234, "x", 1, 0) == SOCKET_ERROR && WSAGetLastError() == WSAENOTSOCK);
    // Refused: nothing listens there now.
    struct sockaddr_storage a;
    int n = sizeof a;
    SOCKET l = listener(AF_INET, &a, &n);
    closesocket(l);
    c = socket(AF_INET, SOCK_STREAM, 0);
    CHECK(connect(c, (struct sockaddr *)&a, n) == SOCKET_ERROR && WSAGetLastError() == WSAECONNREFUSED);
    closesocket(c);
}

static void ipv6(void) {
    SOCKET c, s;
    CHECK(pair(AF_INET6, &c, &s));
    CHECK(send(s, "six", 3, 0) == 3);
    char b[8];
    CHECK(recv(c, b, sizeof b, 0) == 3 && !memcmp(b, "six", 3));
    struct sockaddr_in6 a;
    int n = sizeof a;
    CHECK(!getpeername(c, (struct sockaddr *)&a, &n) && n == 28 && a.sin6_family == AF_INET6);
    DWORD only = 0;
    int size = sizeof only;
    CHECK(!getsockopt(c, IPPROTO_IPV6, IPV6_V6ONLY, (char *)&only, &size) && only == 1);
    closesocket(c);
    closesocket(s);
}

static void nonblocking(void) {
    struct sockaddr_storage a;
    int n = sizeof a;
    SOCKET l = listener(AF_INET, &a, &n);
    CHECK(l != INVALID_SOCKET);
    SOCKET c = socket(AF_INET, SOCK_STREAM, 0);
    u_long on = 1;
    CHECK(!ioctlsocket(c, FIONBIO, &on));
    int r = connect(c, (struct sockaddr *)&a, n);
    CHECK(r == 0 || WSAGetLastError() == WSAEWOULDBLOCK);
    fd_set w, e;
    FD_ZERO(&w); FD_ZERO(&e);
    FD_SET(c, &w); FD_SET(c, &e);
    struct timeval t = {5, 0};
    CHECK(select(0, NULL, &w, &e, &t) == 1 && FD_ISSET(c, &w) && !FD_ISSET(c, &e));
    SOCKET s = accept(l, NULL, NULL);
    CHECK(s != INVALID_SOCKET);
    char b[16];
    CHECK(recv(c, b, sizeof b, 0) == SOCKET_ERROR && WSAGetLastError() == WSAEWOULDBLOCK);
    // Nothing to read: select times out.
    fd_set rd;
    FD_ZERO(&rd); FD_SET(c, &rd);
    struct timeval quick = {0, 20000};
    CHECK(select(0, &rd, NULL, NULL, &quick) == 0 && rd.fd_count == 0);
    // Nor does an error end the wait that doesn't come: the socket can send all the time, and nobody asked for that.
    struct timeval while_ = {0, 200000};
    FD_ZERO(&rd); FD_SET(c, &rd); FD_ZERO(&e); FD_SET(c, &e);
    ULONGLONG began = GetTickCount64();
    CHECK(select(0, &rd, NULL, &e, &while_) == 0 && !rd.fd_count && !e.fd_count && GetTickCount64() - began >= 150);
    send(s, "now", 3, 0);
    FD_ZERO(&rd); FD_SET(c, &rd);
    CHECK(select(0, &rd, NULL, NULL, &t) == 1);
    u_long waiting = 0;
    CHECK(!ioctlsocket(c, FIONREAD, &waiting) && waiting == 3);
    WSAPOLLFD p[2] = {{c, POLLRDNORM, 0}, {s, POLLRDNORM | POLLWRNORM, 0}};
    CHECK(WSAPoll(p, 2, 1000) == 2 && (p[0].revents & POLLRDNORM) && (p[1].revents & POLLWRNORM) && !(p[1].revents & POLLRDNORM));
    CHECK(recv(c, b, sizeof b, 0) == 3);
    // A failed connection that didn't wait: select's errors tell it.
    closesocket(l);
    SOCKET d = socket(AF_INET, SOCK_STREAM, 0);
    ioctlsocket(d, FIONBIO, &on);
    CHECK(connect(d, (struct sockaddr *)&a, n) == SOCKET_ERROR && WSAGetLastError() == WSAEWOULDBLOCK);
    for (int i = 0; i < 2; i++) {
        FD_ZERO(&w); FD_ZERO(&e);
        FD_SET(d, &w); FD_SET(d, &e);
        CHECK(select(0, NULL, &w, &e, &t) == 1 && FD_ISSET(d, &e) && !FD_ISSET(d, &w));
    }
    // The other end went: whoever waits for errors alone waits on.
    shutdown(s, SD_SEND);
    FD_ZERO(&rd); FD_SET(c, &rd);
    CHECK(select(0, &rd, NULL, NULL, &t) == 1);
    FD_ZERO(&e); FD_SET(c, &e);
    began = GetTickCount64();
    CHECK(select(0, NULL, NULL, &e, &while_) == 0 && GetTickCount64() - began >= 150);
    // And still sees what comes meanwhile on another socket.
    SOCKET u = socket(AF_INET, SOCK_DGRAM, 0);
    struct sockaddr_in ua = {.sin_family = AF_INET, .sin_addr.s_addr = htonl(INADDR_LOOPBACK)};
    int un = sizeof ua;
    CHECK(!bind(u, (struct sockaddr *)&ua, un) && !getsockname(u, (struct sockaddr *)&ua, &un));
    sendto(u, "x", 1, 0, (struct sockaddr *)&ua, un);
    FD_ZERO(&rd); FD_SET(u, &rd);
    CHECK(select(0, &rd, NULL, &e, &t) == 1 && FD_ISSET(u, &rd));
    closesocket(u);
    int error = 0, size = sizeof error;
    CHECK(!getsockopt(d, SOL_SOCKET, SO_ERROR, (char *)&error, &size) && error == WSAECONNREFUSED);
    closesocket(d);
    closesocket(c);
    closesocket(s);
}

static void datagrams(void) {
    SOCKET a = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP), b = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    struct sockaddr_in at = {0};
    at.sin_family = AF_INET;
    at.sin_addr.s_addr = inet_addr("127.0.0.1");
    CHECK(!bind(b, (struct sockaddr *)&at, sizeof at));
    int n = sizeof at;
    CHECK(!getsockname(b, (struct sockaddr *)&at, &n) && at.sin_port != 0);
    CHECK(sendto(a, "datagram", 8, 0, (struct sockaddr *)&at, sizeof at) == 8);
    char buf[64];
    struct sockaddr_in from;
    int fn = sizeof from;
    CHECK(recvfrom(b, buf, sizeof buf, 0, (struct sockaddr *)&from, &fn) == 8 && fn == 16 && from.sin_addr.s_addr == inet_addr("127.0.0.1"));
    // Too long for the buffer: the start of it, and WSAEMSGSIZE.
    CHECK(sendto(a, "0123456789", 10, 0, (struct sockaddr *)&at, sizeof at) == 10);
    CHECK(recvfrom(b, buf, 4, 0, NULL, NULL) == SOCKET_ERROR && WSAGetLastError() == WSAEMSGSIZE && !memcmp(buf, "0123", 4));
    int type = 0, size = sizeof type;
    CHECK(!getsockopt(a, SOL_SOCKET, SO_TYPE, (char *)&type, &size) && type == SOCK_DGRAM);
    unsigned int most = 0;
    size = sizeof most;
    CHECK(!getsockopt(a, SOL_SOCKET, SO_MAX_MSG_SIZE, (char *)&most, &size) && most == 65507);
    closesocket(a);
    closesocket(b);
}

// By default a socket for all addresses and one for a single address may have the same port, in either order, and two for the
// same address may not: the table of "Using SO_REUSEADDR and SO_EXCLUSIVEADDRUSE" for one user. Steam finds other devices so.
static void sharing(void) {
    for (int k = 0; k < 4; k++) {
        int type = k & 1 ? SOCK_DGRAM : SOCK_STREAM, all_first = k < 2, n = sizeof(struct sockaddr_in);
        struct sockaddr_in all = {.sin_family = AF_INET}, one = {.sin_family = AF_INET, .sin_addr.s_addr = htonl(INADDR_LOOPBACK)};
        struct sockaddr_in *first = all_first ? &all : &one, *second = all_first ? &one : &all;
        SOCKET a = socket(AF_INET, type, 0), b = socket(AF_INET, type, 0), c = socket(AF_INET, type, 0), d = socket(AF_INET, type, 0);
        CHECK(!bind(a, (struct sockaddr *)first, n) && !getsockname(a, (struct sockaddr *)first, &n) && first->sin_port);
        second->sin_port = first->sin_port;
        if (type == SOCK_STREAM) CHECK(!listen(a, 4));
        CHECK(!bind(b, (struct sockaddr *)second, n));
        if (type == SOCK_STREAM) CHECK(!listen(b, 4));
        CHECK(bind(c, (struct sockaddr *)&all, n) && WSAGetLastError() == WSAEADDRINUSE);
        CHECK(bind(d, (struct sockaddr *)&one, n) && WSAGetLastError() == WSAEADDRINUSE);
        if (type == SOCK_DGRAM) {
            // The one for this address gets what comes to it.
            char got[8] = "";
            DWORD wait = 2000;
            SOCKET mine = all_first ? b : a;
            setsockopt(mine, SOL_SOCKET, SO_RCVTIMEO, (char *)&wait, sizeof wait);
            CHECK(sendto(c, "hello", 5, 0, (struct sockaddr *)&one, n) == 5 && recv(mine, got, sizeof got, 0) == 5 && !memcmp(got, "hello", 5));
        }
        closesocket(a); closesocket(b); closesocket(c); closesocket(d);
    }
}
static void options(void) {
    SOCKET c, s;
    CHECK(pair(AF_INET, &c, &s));
    DWORD ms = 100;
    CHECK(!setsockopt(c, SOL_SOCKET, SO_RCVTIMEO, (char *)&ms, sizeof ms));
    DWORD got = 0;
    int size = sizeof got;
    CHECK(!getsockopt(c, SOL_SOCKET, SO_RCVTIMEO, (char *)&got, &size) && got == 100);
    // Every size of a buffer is taken, and told again.
    for (int i = 0; i < 4; i++) {
        int room = (int[]){ 0, 1000, 1 << 20, 1 << 30 }[i], now = -1, n = sizeof now;
        CHECK(!setsockopt(c, SOL_SOCKET, SO_SNDBUF, (char *)&room, sizeof room) && !getsockopt(c, SOL_SOCKET, SO_SNDBUF, (char *)&now, &n) && now == room);
    }
    char b[4];
    DWORD before = GetTickCount();
    CHECK(recv(c, b, sizeof b, 0) == SOCKET_ERROR && WSAGetLastError() == WSAETIMEDOUT);
    CHECK(GetTickCount() - before >= 80);
    BOOL yes = TRUE;
    CHECK(!setsockopt(c, IPPROTO_TCP, TCP_NODELAY, (char *)&yes, sizeof yes));
    int v = 0;
    size = sizeof v;
    CHECK(!getsockopt(c, IPPROTO_TCP, TCP_NODELAY, (char *)&v, &size) && v != 0);
    struct linger lg = {1, 5};
    CHECK(!setsockopt(c, SOL_SOCKET, SO_LINGER, (char *)&lg, sizeof lg));
    struct linger lg2 = {0};
    size = sizeof lg2;
    CHECK(!getsockopt(c, SOL_SOCKET, SO_LINGER, (char *)&lg2, &size) && size == 4 && lg2.l_onoff && lg2.l_linger == 5);
    int buf = 0;
    size = sizeof buf;
    CHECK(!getsockopt(c, SOL_SOCKET, SO_RCVBUF, (char *)&buf, &size) && buf > 0);
    WSAPROTOCOL_INFOW info;
    size = sizeof info;
    CHECK(!getsockopt(c, SOL_SOCKET, SO_PROTOCOL_INFOW, (char *)&info, &size) && info.iSocketType == SOCK_STREAM && info.iAddressFamily == AF_INET && info.iProtocol == IPPROTO_TCP);
    CHECK(setsockopt(c, SOL_SOCKET, 0x7777, (char *)&v, sizeof v) == SOCKET_ERROR && WSAGetLastError() == WSAENOPROTOOPT);
    struct tcp_keepalive k = {1, 30000, 1000};
    DWORD r;
    CHECK(!WSAIoctl(c, SIO_KEEPALIVE_VALS, &k, sizeof k, NULL, 0, &r, NULL, NULL));
    SOCKET base = 0;
    CHECK(!WSAIoctl(c, SIO_BASE_HANDLE, NULL, 0, &base, sizeof base, &r, NULL, NULL) && base == c && r == sizeof base);
    closesocket(c);
    closesocket(s);
}

static void overlapped_port(void) {
    SOCKET c, s;
    CHECK(pair(AF_INET, &c, &s));
    HANDLE port = CreateIoCompletionPort((HANDLE)s, NULL, 77, 0);
    CHECK(port != NULL);
    char b[32] = {0};
    WSABUF wb = {sizeof b, b};
    WSAOVERLAPPED o = {0};
    DWORD flags = 0, n = 0;
    // Nothing is there yet: it waits.
    CHECK(WSARecv(s, &wb, 1, &n, &flags, &o, NULL) == SOCKET_ERROR && WSAGetLastError() == WSA_IO_PENDING);
    DWORD count;
    ULONG_PTR key;
    LPOVERLAPPED done;
    CHECK(!GetQueuedCompletionStatus(port, &count, &key, &done, 50) && GetLastError() == WAIT_TIMEOUT);
    CHECK(send(c, "overlap", 7, 0) == 7);
    CHECK(GetQueuedCompletionStatus(port, &count, &key, &done, 5000) && key == 77 && done == &o && count == 7 && !memcmp(b, "overlap", 7));
    CHECK(WSAGetOverlappedResult(s, &o, &n, FALSE, &flags) && n == 7);
    // Something is there now: it ends at once, and the port hears of it too.
    CHECK(send(c, "again", 5, 0) == 5);
    Sleep(50);
    memset(&o, 0, sizeof o);
    CHECK(WSARecv(s, &wb, 1, &n, &flags, &o, NULL) == 0 && n == 5);
    CHECK(GetQueuedCompletionStatus(port, &count, &key, &done, 5000) && count == 5);
    // A send that is overlapped.
    WSABUF sb = {6, "reply!"};
    memset(&o, 0, sizeof o);
    int r = WSASend(s, &sb, 1, &n, 0, &o, NULL);
    CHECK(r == 0 || WSAGetLastError() == WSA_IO_PENDING);
    CHECK(GetQueuedCompletionStatus(port, &count, &key, &done, 5000) && count == 6);
    CHECK(recv(c, b, sizeof b, 0) == 6);
    // Cancelled: the port hears of it with ERROR_OPERATION_ABORTED.
    memset(&o, 0, sizeof o);
    CHECK(WSARecv(s, &wb, 1, &n, &flags, &o, NULL) == SOCKET_ERROR && WSAGetLastError() == WSA_IO_PENDING);
    CHECK(CancelIoEx((HANDLE)s, &o));
    CHECK(!GetQueuedCompletionStatus(port, &count, &key, &done, 5000) && done == &o && GetLastError() == ERROR_OPERATION_ABORTED);
    // closesocket ends what waits the same way.
    memset(&o, 0, sizeof o);
    CHECK(WSARecv(s, &wb, 1, &n, &flags, &o, NULL) == SOCKET_ERROR && WSAGetLastError() == WSA_IO_PENDING);
    closesocket(s);
    CHECK(!GetQueuedCompletionStatus(port, &count, &key, &done, 5000) && done == &o && GetLastError() == ERROR_OPERATION_ABORTED);
    // The peer goes: a receive that waits ends with nothing.
    SOCKET c2, s2;
    CHECK(pair(AF_INET, &c2, &s2));
    CHECK(CreateIoCompletionPort((HANDLE)s2, port, 78, 0) == port);
    memset(&o, 0, sizeof o);
    CHECK(WSARecv(s2, &wb, 1, &n, &flags, &o, NULL) == SOCKET_ERROR && WSAGetLastError() == WSA_IO_PENDING);
    closesocket(c2);
    CHECK(GetQueuedCompletionStatus(port, &count, &key, &done, 5000) && key == 78 && count == 0);
    closesocket(s2);
    closesocket(c);
    CloseHandle(port);
}

static volatile LONG routine_count, routine_bytes;
static void CALLBACK routine(DWORD error, DWORD bytes, LPWSAOVERLAPPED o, DWORD flags) {
    (void)o; (void)flags;
    if (!error) { InterlockedIncrement(&routine_count); InterlockedExchange(&routine_bytes, bytes); }
}

static void routines_and_events(void) {
    SOCKET c, s;
    CHECK(pair(AF_INET, &c, &s));
    char b[16];
    WSABUF wb = {sizeof b, b};
    WSAOVERLAPPED o = {0};
    DWORD flags = 0, n;
    CHECK(WSARecv(s, &wb, 1, &n, &flags, &o, routine) == SOCKET_ERROR && WSAGetLastError() == WSA_IO_PENDING);
    send(c, "apc", 3, 0);
    for (int i = 0; i < 50 && !routine_count; i++) SleepEx(100, TRUE);
    CHECK(routine_count == 1 && routine_bytes == 3);
    // An overlapped receive with an event.
    WSAEVENT ev = WSACreateEvent();
    memset(&o, 0, sizeof o);
    o.hEvent = ev;
    CHECK(WSARecv(s, &wb, 1, &n, &flags, &o, NULL) == SOCKET_ERROR && WSAGetLastError() == WSA_IO_PENDING);
    CHECK(WSAWaitForMultipleEvents(1, &ev, FALSE, 30, FALSE) == WSA_WAIT_TIMEOUT);
    send(c, "evt!", 4, 0);
    CHECK(WSAWaitForMultipleEvents(1, &ev, FALSE, 5000, FALSE) == WSA_WAIT_EVENT_0);
    CHECK(WSAGetOverlappedResult(s, &o, &n, TRUE, &flags) && n == 4);
    WSAResetEvent(ev);
    // WSAEventSelect: a read, a write, and the close.
    CHECK(!WSAEventSelect(s, ev, FD_READ | FD_WRITE | FD_CLOSE));
    WSANETWORKEVENTS ne;
    CHECK(WSAWaitForMultipleEvents(1, &ev, FALSE, 5000, FALSE) == WSA_WAIT_EVENT_0);
    CHECK(!WSAEnumNetworkEvents(s, ev, &ne) && (ne.lNetworkEvents & FD_WRITE) && !(ne.lNetworkEvents & FD_READ));
    send(c, "sel", 3, 0);
    CHECK(WSAWaitForMultipleEvents(1, &ev, FALSE, 5000, FALSE) == WSA_WAIT_EVENT_0);
    CHECK(!WSAEnumNetworkEvents(s, ev, &ne) && (ne.lNetworkEvents & FD_READ) && ne.iErrorCode[FD_READ_BIT] == 0);
    // With all told, something unread and room to send, nothing is left to watch for: no time goes by on that.
    CHECK(quiet_for(300));
    // It made the socket one that doesn't block, and it can't be undone while events are selected.
    u_long off = 0;
    CHECK(ioctlsocket(s, FIONBIO, &off) == SOCKET_ERROR && WSAGetLastError() == WSAEINVAL);
    CHECK(recv(s, b, sizeof b, 0) == 3);
    closesocket(c);
    CHECK(WSAWaitForMultipleEvents(1, &ev, FALSE, 5000, FALSE) == WSA_WAIT_EVENT_0);
    CHECK(!WSAEnumNetworkEvents(s, ev, &ne) && (ne.lNetworkEvents & FD_CLOSE));
    closesocket(s);
    // FD_ACCEPT and FD_CONNECT.
    struct sockaddr_storage a;
    int an = sizeof a;
    SOCKET l = listener(AF_INET, &a, &an);
    WSAEVENT le = WSACreateEvent(), ce = WSACreateEvent();
    CHECK(!WSAEventSelect(l, le, FD_ACCEPT));
    SOCKET d = socket(AF_INET, SOCK_STREAM, 0);
    CHECK(!WSAEventSelect(d, ce, FD_CONNECT | FD_WRITE));
    CHECK(connect(d, (struct sockaddr *)&a, an) == SOCKET_ERROR && WSAGetLastError() == WSAEWOULDBLOCK);
    CHECK(WSAWaitForMultipleEvents(1, &ce, FALSE, 5000, FALSE) == WSA_WAIT_EVENT_0);
    CHECK(!WSAEnumNetworkEvents(d, ce, &ne) && (ne.lNetworkEvents & FD_CONNECT) && ne.iErrorCode[FD_CONNECT_BIT] == 0);
    CHECK(WSAWaitForMultipleEvents(1, &le, FALSE, 5000, FALSE) == WSA_WAIT_EVENT_0);
    CHECK(!WSAEnumNetworkEvents(l, le, &ne) && (ne.lNetworkEvents & FD_ACCEPT));
    SOCKET t = accept(l, NULL, NULL);
    CHECK(t != INVALID_SOCKET);
    CHECK(quiet_for(300));
    // Only the close is wanted: it comes after what was sent before it was received.
    CHECK(!WSAEventSelect(d, ce, FD_CLOSE));
    send(t, "last", 4, 0);
    closesocket(t);
    CHECK(WSAWaitForMultipleEvents(1, &ce, FALSE, 200, FALSE) == WSA_WAIT_TIMEOUT);
    CHECK(quiet_for(300));
    CHECK(recv(d, b, sizeof b, 0) == 4);
    CHECK(WSAWaitForMultipleEvents(1, &ce, FALSE, 5000, FALSE) == WSA_WAIT_EVENT_0);
    CHECK(!WSAEnumNetworkEvents(d, ce, &ne) && ne.lNetworkEvents == FD_CLOSE);
    closesocket(d);
    closesocket(l);
    WSACloseEvent(le);
    WSACloseEvent(ce);
    WSACloseEvent(ev);
}

static void extensions(void) {
    struct sockaddr_storage a;
    int an = sizeof a;
    SOCKET l = listener(AF_INET, &a, &an);
    CHECK(l != INVALID_SOCKET);
    LPFN_ACCEPTEX accept_ex = NULL;
    LPFN_CONNECTEX connect_ex = NULL;
    LPFN_GETACCEPTEXSOCKADDRS addresses = NULL;
    GUID g1 = WSAID_ACCEPTEX, g2 = WSAID_CONNECTEX, g3 = WSAID_GETACCEPTEXSOCKADDRS;
    DWORD r;
    CHECK(!WSAIoctl(l, SIO_GET_EXTENSION_FUNCTION_POINTER, &g1, sizeof g1, &accept_ex, sizeof accept_ex, &r, NULL, NULL) && accept_ex);
    CHECK(!WSAIoctl(l, SIO_GET_EXTENSION_FUNCTION_POINTER, &g2, sizeof g2, &connect_ex, sizeof connect_ex, &r, NULL, NULL) && connect_ex);
    CHECK(!WSAIoctl(l, SIO_GET_EXTENSION_FUNCTION_POINTER, &g3, sizeof g3, &addresses, sizeof addresses, &r, NULL, NULL) && addresses);
    HANDLE port = CreateIoCompletionPort((HANDLE)l, NULL, 1, 0);
    SOCKET in = WSASocketW(AF_INET, SOCK_STREAM, 0, NULL, 0, WSA_FLAG_OVERLAPPED);
    char buf[64 + 2 * (sizeof(struct sockaddr_in) + 16)];
    WSAOVERLAPPED ao = {0}, co = {0};
    DWORD got = 0;
    // AcceptEx that wants the first data too.
    CHECK(!accept_ex(l, in, buf, 64, sizeof(struct sockaddr_in) + 16, sizeof(struct sockaddr_in) + 16, &got, &ao) && WSAGetLastError() == ERROR_IO_PENDING);
    SOCKET out = socket(AF_INET, SOCK_STREAM, 0);
    struct sockaddr_in any = {0};
    any.sin_family = AF_INET;
    CHECK(!bind(out, (struct sockaddr *)&any, sizeof any));
    CHECK(CreateIoCompletionPort((HANDLE)out, port, 2, 0) == port);
    BOOL now = connect_ex(out, (struct sockaddr *)&a, an, "first", 5, &got, &co);
    CHECK(now || WSAGetLastError() == ERROR_IO_PENDING);
    int seen = 0;
    for (int i = 0; i < 2; i++) {
        DWORD count;
        ULONG_PTR key;
        LPOVERLAPPED done;
        CHECK(GetQueuedCompletionStatus(port, &count, &key, &done, 5000));
        if (key == 1) { CHECK(done == &ao && count == 5 && !memcmp(buf, "first", 5)); seen |= 1; }
        if (key == 2) { CHECK(done == &co && count == 5); seen |= 2; }
    }
    CHECK(seen == 3);
    CHECK(!setsockopt(in, SOL_SOCKET, SO_UPDATE_ACCEPT_CONTEXT, (char *)&l, sizeof l));
    CHECK(!setsockopt(out, SOL_SOCKET, SO_UPDATE_CONNECT_CONTEXT, NULL, 0));
    struct sockaddr *local, *remote;
    int ln, rn;
    addresses(buf, 64, sizeof(struct sockaddr_in) + 16, sizeof(struct sockaddr_in) + 16, &local, &ln, &remote, &rn);
    CHECK(ln == 16 && rn == 16 && local->sa_family == AF_INET && ((struct sockaddr_in *)local)->sin_port == ((struct sockaddr_in *)&a)->sin_port);
    struct sockaddr_in mine;
    int mn = sizeof mine;
    getsockname(out, (struct sockaddr *)&mine, &mn);
    CHECK(((struct sockaddr_in *)remote)->sin_port == mine.sin_port);
    CHECK(send(in, "ok", 2, 0) == 2);
    char b[4];
    CHECK(recv(out, b, sizeof b, 0) == 2);
    closesocket(in);
    closesocket(out);
    closesocket(l);
    CloseHandle(port);
}

static DWORD WINAPI receiver(void *given) {
    SOCKET s = *(SOCKET *)given;
    static char all[600000];
    int n = 0, r;
    while ((r = recv(s, all + n, (int)sizeof all - n, 0)) > 0) n += r;
    int good = n == 300009 && !memcmp(all, "head", 4) && !memcmp(all + 300004, "tail!", 5);
    for (int i = 0; good && i < 300000; i++) good = all[4 + i] == (char)(i * 7 + i / 251);
    return good;
}
// TransmitFile: a head, a file larger than what a socket holds, and a tail; then a part of it as a request with an offset.
static void files(void) {
    SOCKET c, s;
    CHECK(pair(AF_INET, &c, &s));
    HANDLE f = CreateFileA("transmit.bin", GENERIC_READ | GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_FLAG_DELETE_ON_CLOSE, NULL);
    CHECK(f != INVALID_HANDLE_VALUE);
    static char data[300000];
    for (int i = 0; i < 300000; i++) data[i] = (char)(i * 7 + i / 251);
    DWORD n;
    CHECK(WriteFile(f, data, sizeof data, &n, NULL));
    SetFilePointer(f, 0, NULL, FILE_BEGIN);
    HANDLE t = CreateThread(NULL, 0, receiver, &s, 0, NULL);
    TRANSMIT_FILE_BUFFERS around = { (void *)"head", 4, (void *)"tail!", 5 };
    u_long on = 1;
    ioctlsocket(c, FIONBIO, &on);
    CHECK(TransmitFile(c, f, 0, 0, NULL, &around, TF_DISCONNECT));
    WaitForSingleObject(t, 20000);
    DWORD good = 0;
    GetExitCodeThread(t, &good);
    CHECK(good == 1);
    CloseHandle(t);
    closesocket(c);
    closesocket(s);
    CHECK(pair(AF_INET, &c, &s));
    WSAOVERLAPPED o = {0};
    o.Offset = 1000;
    CHECK(TransmitFile(c, f, 10, 0, &o, NULL, 0) || WSAGetLastError() == ERROR_IO_PENDING);
    DWORD flags;
    CHECK(WSAGetOverlappedResult(c, &o, &n, TRUE, &flags) && n == 10);
    char b[20];
    CHECK(recv(s, b, sizeof b, 0) == 10 && !memcmp(b, data + 1000, 10));
    shutdown(c, SD_BOTH);
    closesocket(c);
    CHECK(!TransmitFile(c, f, 0, 0, NULL, NULL, 0) && WSAGetLastError() == WSAENOTSOCK);
    closesocket(s);
    CloseHandle(f);
}

static void names(void) {
    struct addrinfo hints = {0}, *list = NULL;
    hints.ai_family = AF_INET;
    hints.ai_socktype = SOCK_STREAM;
    CHECK(getaddrinfo("localhost", "80", &hints, &list) == 0 && list);
    CHECK(list->ai_family == AF_INET && list->ai_addrlen == 16 && ((struct sockaddr_in *)list->ai_addr)->sin_port == htons(80));
    CHECK(((struct sockaddr_in *)list->ai_addr)->sin_addr.s_addr == htonl(INADDR_LOOPBACK));
    char host[NI_MAXHOST], service[NI_MAXSERV];
    CHECK(getnameinfo(list->ai_addr, (socklen_t)list->ai_addrlen, host, sizeof host, service, sizeof service, NI_NUMERICHOST | NI_NUMERICSERV) == 0);
    CHECK(!strcmp(host, "127.0.0.1") && !strcmp(service, "80"));
    freeaddrinfo(list);
    hints.ai_flags = AI_NUMERICHOST;
    hints.ai_family = AF_UNSPEC;
    CHECK(getaddrinfo("::1", NULL, &hints, &list) == 0 && list->ai_family == AF_INET6 && list->ai_addrlen == 28);
    freeaddrinfo(list);
    CHECK(getaddrinfo("no.such.name.invalid", NULL, NULL, &list) == WSAHOST_NOT_FOUND);
    ADDRINFOW wh = {0}, *wl = NULL;
    wh.ai_family = AF_INET;
    CHECK(GetAddrInfoW(L"127.0.0.1", L"443", &wh, &wl) == 0 && wl && ((struct sockaddr_in *)wl->ai_addr)->sin_port == htons(443));
    // One answer for each address when the kind of socket isn't given.
    CHECK(wl->ai_next == NULL && wl->ai_socktype == 0);
    wchar_t wide[NI_MAXHOST];
    CHECK(GetNameInfoW(wl->ai_addr, (socklen_t)wl->ai_addrlen, wide, NI_MAXHOST, NULL, 0, NI_NUMERICHOST) == 0 && !wcscmp(wide, L"127.0.0.1"));
    FreeAddrInfoW(wl);
    struct in_addr four;
    CHECK(inet_pton(AF_INET, "10.1.2.3", &four) == 1 && four.s_addr == inet_addr("10.1.2.3"));
    CHECK(inet_pton(AF_INET, "10.1.2", &four) == 0);
    CHECK(inet_addr("10.1.2") == htonl(0x0A010002) && inet_addr("0x7f.1") == htonl(0x7F000001) && inet_addr("1.2.3.256") == INADDR_NONE);
    struct in6_addr six;
    char text[64];
    CHECK(inet_pton(AF_INET6, "fe80::1:2", &six) == 1 && inet_ntop(AF_INET6, &six, text, sizeof text) && !strcmp(text, "fe80::1:2"));
    four.s_addr = htonl(0xC0A80001);
    CHECK(!strcmp(inet_ntoa(four), "192.168.0.1"));
    CHECK(htons(0x1234) == 0x3412 && ntohl(0x12345678) == 0x78563412);
    char me[256];
    CHECK(!gethostname(me, sizeof me) && me[0] && !strchr(me, '.') == !strstr(me, ".local"));
    CHECK(gethostname(me, 1) == SOCKET_ERROR && WSAGetLastError() == WSAEFAULT);
    DWORD here = htonl(INADDR_LOOPBACK);
    struct in6_addr this_one = IN6ADDR_LOOPBACK_INIT;
    struct hostent *named = gethostbyaddr((char *)&here, 4, AF_INET);
    CHECK(named && !strcmp(named->h_name, "localhost") && named->h_length == 4 && *(DWORD *)named->h_addr_list[0] == here && !named->h_addr_list[1]);
    named = gethostbyaddr((char *)&this_one, 16, AF_INET6);
    CHECK(named && !strcmp(named->h_name, "localhost") && named->h_addrtype == AF_INET6 && !memcmp(named->h_addr_list[0], &this_one, 16));
    struct hostent *h = gethostbyname("localhost");
    CHECK(h && h->h_addrtype == AF_INET && h->h_length == 4 && h->h_addr_list[0] && *(u_long *)h->h_addr_list[0] == htonl(INADDR_LOOPBACK));
    struct servent *sv = getservbyname("http", "tcp");
    CHECK(sv && sv->s_port == htons(80) && !strcmp(sv->s_proto, "tcp"));
    struct protoent *pe = getprotobyname("udp");
    CHECK(pe && pe->p_proto == 17);
    struct sockaddr_in6 s6;
    int s6n = sizeof s6;
    CHECK(!WSAStringToAddressA("[::1]:8080", AF_INET6, NULL, (struct sockaddr *)&s6, &s6n) && s6.sin6_port == htons(8080));
    DWORD tn = sizeof text;
    CHECK(!WSAAddressToStringA((struct sockaddr *)&s6, sizeof s6, NULL, text, &tn) && !strcmp(text, "[::1]:8080"));
}

// A socket that another process gets: inherited, and duplicated.
static void children(void) {
    struct sockaddr_storage a;
    int an = sizeof a;
    SOCKET l = listener(AF_INET, &a, &an);
    CHECK(l != INVALID_SOCKET);
    SOCKET c = socket(AF_INET, SOCK_STREAM, 0);
    CHECK(!connect(c, (struct sockaddr *)&a, an));
    SOCKET s = accept(l, NULL, NULL);
    CHECK(SetHandleInformation((HANDLE)c, HANDLE_FLAG_INHERIT, HANDLE_FLAG_INHERIT));
    wchar_t self[MAX_PATH], line[600];
    GetModuleFileNameW(NULL, self, MAX_PATH);
    swprintf(line, 600, L"\"%ls\" child inherit %llu", self, (unsigned long long)c);
    STARTUPINFOW si = {sizeof si};
    PROCESS_INFORMATION pi;
    CHECK(CreateProcessW(self, line, NULL, NULL, TRUE, 0, NULL, NULL, &si, &pi));
    char b[32] = {0};
    int n = recv(s, b, 8, MSG_WAITALL);
    WaitForSingleObject(pi.hProcess, 10000);
    DWORD code = 99;
    GetExitCodeProcess(pi.hProcess, &code);
    CloseHandle(pi.hThread);
    CloseHandle(pi.hProcess);
    CHECK(code == 0 && n >= 8 && !memcmp(b, "from kid", 8));
    // Duplicated: this process takes it, as another would.
    WSAPROTOCOL_INFOW info;
    CHECK(!WSADuplicateSocketW(c, GetCurrentProcessId(), &info));
    SOCKET d = WSASocketW(FROM_PROTOCOL_INFO, FROM_PROTOCOL_INFO, FROM_PROTOCOL_INFO, &info, 0, 0);
    CHECK(d != INVALID_SOCKET);
    CHECK(send(d, "dup", 3, 0) == 3);
    CHECK(recv(s, b, sizeof b, 0) == 3 && !memcmp(b, "dup", 3));
    closesocket(d);
    closesocket(c);
    closesocket(s);
    closesocket(l);
}

// The IP helper's notifications, with what tests/sockets/run.sh writes in the routing socket's place: that the first interface
// has a new address, 10.1.2.3, and a message for a route.
static volatile LONG address_news, interface_news, route_news, cancelled_news, address_right;
static void WINAPI on_address(void *context, MIB_UNICASTIPADDRESS_ROW *row, MIB_NOTIFICATION_TYPE how) {
    if (context == (void *)7 && how == MibAddInstance && row && row->InterfaceIndex == 1 && row->Address.Ipv4.sin_addr.s_addr == inet_addr("10.1.2.3")) address_right++;
    InterlockedIncrement(&address_news);
}
static void WINAPI on_six(void *context, MIB_UNICASTIPADDRESS_ROW *row, MIB_NOTIFICATION_TYPE how) { (void)context; (void)row; (void)how; InterlockedIncrement(&cancelled_news); }
static void WINAPI on_interface(void *context, MIB_IPINTERFACE_ROW *row, MIB_NOTIFICATION_TYPE how) { (void)context; if (how == MibParameterNotification && row && row->InterfaceIndex == 1) InterlockedIncrement(&interface_news); }
static void WINAPI on_route(void *context, MIB_IPFORWARD_ROW2 *row, MIB_NOTIFICATION_TYPE how) { (void)context; if (how == MibDeleteInstance && row) InterlockedIncrement(&route_news); }
static DWORD WINAPI blocked(void *unused) { (void)unused; return NotifyAddrChange(NULL, NULL); }
static void news(void) {
    HANDLE a, six, i, r, none, other, t = CreateThread(NULL, 0, blocked, NULL, 0, NULL);
    CHECK(NotifyUnicastIpAddressChange(AF_INET, on_address, (void *)7, FALSE, &a) == NO_ERROR);
    CHECK(NotifyUnicastIpAddressChange(AF_INET6, on_six, NULL, FALSE, &six) == NO_ERROR);
    CHECK(NotifyIpInterfaceChange(AF_UNSPEC, on_interface, NULL, FALSE, &i) == NO_ERROR);
    CHECK(NotifyRouteChange2(AF_UNSPEC, on_route, NULL, FALSE, &r) == NO_ERROR);
    OVERLAPPED one = { 0 }, two = { 0 };
    one.hEvent = CreateEventA(NULL, TRUE, FALSE, NULL);
    two.hEvent = CreateEventA(NULL, TRUE, FALSE, NULL);
    CHECK(NotifyAddrChange(&none, &one) == ERROR_IO_PENDING);
    CHECK(NotifyAddrChange(&other, &two) == ERROR_IO_PENDING);
    CHECK(CancelIPChangeNotify(&two));
    Sleep(200);
    printf("listening\n");
    CHECK(WaitForSingleObject(one.hEvent, 10000) == WAIT_OBJECT_0);
    CHECK(one.Internal == 0);
    CHECK(WaitForSingleObject(t, 5000) == WAIT_OBJECT_0);
    for (int n = 0; n < 100 && !(address_news && interface_news && route_news); n++) Sleep(20);
    CHECK(address_news == 1 && address_right == 1);
    CHECK(interface_news == 1);
    CHECK(route_news == 1);
    CHECK(cancelled_news == 0);
    CHECK(CancelMibChangeNotify2(a) == NO_ERROR && CancelMibChangeNotify2(i) == NO_ERROR);
}

static int child(char **argv) {
    WSADATA w;
    WSAStartup(MAKEWORD(2, 2), &w);
    if (!strcmp(argv[2], "inherit")) {
        SOCKET c = (SOCKET)_strtoui64(argv[3], NULL, 10);
        int type = 0, size = sizeof type;
        if (getsockopt(c, SOL_SOCKET, SO_TYPE, (char *)&type, &size) || type != SOCK_STREAM) return 2;
        return send(c, "from kid", 8, 0) == 8 ? 0 : 3;
    }
    return 1;
}

int main(int argc, char **argv) {
    setvbuf(stdout, NULL, _IONBF, 0);
    if (argc > 2 && !strcmp(argv[1], "child")) return child(argv);
    // Before WSAStartup nothing works.
    {
        SOCKET early = socket(AF_INET, SOCK_STREAM, 0);
        if (early != INVALID_SOCKET || WSAGetLastError() != WSANOTINITIALISED) { printf("  failed: socket before WSAStartup\n"); failures++; }
    }
    WSADATA w;
    if (WSAStartup(MAKEWORD(2, 2), &w) || w.wVersion != MAKEWORD(2, 2)) { printf("WSAStartup failed\n"); return 1; }
    struct { const char *name; void (*run)(void); } checks[] = {
        {"streams", streams}, {"ipv6", ipv6}, {"nonblocking", nonblocking}, {"datagrams", datagrams},
        {"sharing", sharing}, {"options", options}, {"overlapped", overlapped_port}, {"routines", routines_and_events},
        {"extensions", extensions}, {"files", files}, {"names", names}, {"children", children}, {"news", news},
    };
    for (unsigned i = 0; i < sizeof checks / sizeof *checks; i++) {
        if (argc > 1 ? strcmp(argv[1], checks[i].name) : checks[i].run == news) continue;
        int before = failures;
        checks[i].run();
        printf("%-12s %s\n", checks[i].name, failures == before ? "ok" : "FAILED");
    }
    WSACleanup();
    printf("%d failed\n", failures);
    return failures != 0;
}
