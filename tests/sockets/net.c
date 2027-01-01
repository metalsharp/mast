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
#include <winternl.h>
#include <stdio.h>
#include <stdint.h>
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
// One thread sends 1 MB to the other end of its own pair, and reads it only then, as libzmq's pair of sockets does. Winsock
// copies all of a send that starts within the socket's SO_SNDBUF quota. If the send never comes back, this says so and ends.
static volatile LONG whole_sent;
static DWORD WINAPI whole_watch(void *unused) {
    Sleep(10000);
    if (!whole_sent) { printf("  failed: a blocking send of 1 MB that nothing read yet never came back\n"); ExitProcess(1); }
    return 0;
}
static void whole_send(void) {
    // The pair as libzmq 4.3 makes it: a listener that may reuse its address, a writer without Nagle, and the accepted reader.
    SOCKET l = WSASocketA(AF_INET, SOCK_STREAM, 0, NULL, 0, WSA_FLAG_OVERLAPPED | WSA_FLAG_NO_HANDLE_INHERIT);
    BOOL on = TRUE;
    CHECK(l != INVALID_SOCKET && !setsockopt(l, SOL_SOCKET, SO_REUSEADDR, (char *)&on, sizeof on));
    struct sockaddr_in a = { .sin_family = AF_INET, .sin_addr.s_addr = htonl(INADDR_LOOPBACK) };
    int an = sizeof a;
    CHECK(!bind(l, (struct sockaddr *)&a, an) && !getsockname(l, (struct sockaddr *)&a, &an) && !listen(l, 1));
    SOCKET c = WSASocketA(AF_INET, SOCK_STREAM, 0, NULL, 0, WSA_FLAG_OVERLAPPED | WSA_FLAG_NO_HANDLE_INHERIT);
    CHECK(c != INVALID_SOCKET && !connect(c, (struct sockaddr *)&a, an));
    CHECK(!setsockopt(c, IPPROTO_TCP, TCP_NODELAY, (char *)&on, sizeof on));
    SOCKET s = accept(l, NULL, NULL);
    CHECK(s != INVALID_SOCKET);
    closesocket(l);
    int size = 1 << 20, got = 0, n;
    char *b = calloc(1, size);
    for (int i = 0; i < size; i++) b[i] = (char)(i * 7);
    CloseHandle(CreateThread(NULL, 0, whole_watch, NULL, 0, NULL));
    n = send(c, b, size, 0);
    whole_sent = 1;
    CHECK(n == size);
    char *r = calloc(1, size);
    while (got < size && (n = recv(s, r + got, size - got, 0)) > 0) got += n;
    CHECK(got == size && !memcmp(b, r, size));
    free(b); free(r);
    closesocket(c);
    closesocket(s);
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
    whole_send();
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

static DWORD WINAPI withdraw(void *set) {
    DWORD old;
    Sleep(50);
    return !VirtualProtect(set, sizeof(fd_set), PAGE_NOACCESS, &old);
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
    // The program gave the set back before the wait ended.
    fd_set *set = VirtualAlloc(NULL, sizeof *set, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE);
    CHECK(set);
    FD_ZERO(set); FD_SET(c, set);
    HANDLE worker = CreateThread(NULL, 0, withdraw, set, 0, NULL);
    CHECK(worker);
    struct timeval limit = {0, 500000};
    CHECK(select(0, set, NULL, NULL, &limit) == SOCKET_ERROR && WSAGetLastError() == WSAEFAULT);
    DWORD code;
    CHECK(WaitForSingleObject(worker, 2000) == WAIT_OBJECT_0 && GetExitCodeThread(worker, &code) && !code);
    CloseHandle(worker);
    CHECK(VirtualFree(set, 0, MEM_RELEASE));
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
    // A connection that WSAPoll or SO_ERROR waited for is there for the calls that follow.
    for (int i = 0; i < 2; i++) {
        SOCKET k = socket(AF_INET, SOCK_STREAM, 0);
        ioctlsocket(k, FIONBIO, &on);
        CHECK(connect(k, (struct sockaddr *)&a, n) == 0 || WSAGetLastError() == WSAEWOULDBLOCK);
        SOCKET other = accept(l, NULL, NULL);
        WSAPOLLFD one = {k, POLLWRNORM, 0};
        int problem = -1, room = sizeof problem;
        if (i == 0) CHECK(WSAPoll(&one, 1, 5000) == 1 && one.revents == POLLWRNORM);
        CHECK(!getsockopt(k, SOL_SOCKET, SO_ERROR, (char *)&problem, &room) && problem == 0);
        CHECK(send(k, "x", 1, 0) == 1);
        CHECK(recv(k, b, 1, 0) == SOCKET_ERROR && WSAGetLastError() == WSAEWOULDBLOCK);
        CHECK(recv(other, b, sizeof b, 0) == 1 && b[0] == 'x');
        closesocket(other);
        closesocket(k);
    }
    // A failed connection that didn't wait: select's errors tell it, and nothing else does.
    closesocket(l);
    SOCKET d = socket(AF_INET, SOCK_STREAM, 0);
    ioctlsocket(d, FIONBIO, &on);
    CHECK(connect(d, (struct sockaddr *)&a, n) == SOCKET_ERROR && WSAGetLastError() == WSAEWOULDBLOCK);
    for (int i = 0; i < 2; i++) {
        FD_ZERO(&w); FD_ZERO(&e); FD_ZERO(&rd);
        FD_SET(d, &w); FD_SET(d, &e); FD_SET(d, &rd);
        CHECK(select(0, &rd, &w, &e, &t) == 1 && FD_ISSET(d, &e) && !FD_ISSET(d, &w) && !FD_ISSET(d, &rd));
    }
    WSAPOLLFD refused = {d, POLLWRNORM, 0};
    CHECK(WSAPoll(&refused, 1, 1000) == 1 && (refused.revents & (POLLERR | POLLHUP)) == (POLLERR | POLLHUP));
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
    struct sockaddr_in from, mine = {0};
    int fn = sizeof from, mn = sizeof mine;
    // Sending gave it a port.
    CHECK(!getsockname(a, (struct sockaddr *)&mine, &mn) && mine.sin_port != 0);
    CHECK(recvfrom(b, buf, sizeof buf, 0, (struct sockaddr *)&from, &fn) == 8 && fn == 16 && from.sin_addr.s_addr == inet_addr("127.0.0.1"));
    // Too long for the buffer: the start of it, and WSAEMSGSIZE.
    CHECK(sendto(a, "0123456789", 10, 0, (struct sockaddr *)&at, sizeof at) == 10);
    CHECK(recvfrom(b, buf, 4, 0, NULL, NULL) == SOCKET_ERROR && WSAGetLastError() == WSAEMSGSIZE && !memcmp(buf, "0123", 4));
    // The largest there is, also after the program asked for a small buffer.
    static char large[65507], got[65507];
    memset(large, 'x', sizeof large);
    for (int i = 0; i < 2; i++) {
        large[65506] = '0' + i;
        CHECK(sendto(a, large, sizeof large, 0, (struct sockaddr *)&at, sizeof at) == 65507);
        CHECK(recv(b, got, sizeof got, 0) == 65507 && !memcmp(got, large, sizeof got));
        int small = 8192;
        CHECK(!setsockopt(a, SOL_SOCKET, SO_SNDBUF, (char *)&small, sizeof small));
    }
    int type = 0, size = sizeof type;
    CHECK(!getsockopt(a, SOL_SOCKET, SO_TYPE, (char *)&type, &size) && type == SOCK_DGRAM);
    unsigned int most = 0;
    size = sizeof most;
    CHECK(!getsockopt(a, SOL_SOCKET, SO_MAX_MSG_SIZE, (char *)&most, &size) && most == 65507);
    closesocket(a);
    closesocket(b);
}

// A thread that waits in a call for a socket that another thread closes comes back with an error; one that waits for another
// socket waits on.
static struct waiting { int how; SOCKET s; volatile LONG result, error, done; } waits[7];
static DWORD WINAPI wait_there(void *given) {
    struct waiting *w = given;
    char b[8];
    LONG r = 0;
    fd_set f;
    FD_ZERO(&f);
    FD_SET(w->s, &f);
    WSAPOLLFD p = {w->s, POLLRDNORM, 0};
    WSABUF all = {sizeof b, b};
    DWORD n = 0, flags = 0;
    switch (w->how) {
        case 0: case 6: r = recv(w->s, b, sizeof b, 0); break;
        case 1: r = accept(w->s, NULL, NULL) == INVALID_SOCKET ? -1 : 0; break;
        case 2: r = recvfrom(w->s, b, sizeof b, 0, NULL, NULL); break;
        case 3: r = select(0, &f, NULL, NULL, NULL); break;
        case 4: r = WSAPoll(&p, 1, -1) == 1 && p.revents == POLLNVAL ? -1 : 0; break;
        case 5: r = WSARecv(w->s, &all, 1, &n, &flags, NULL, NULL); break;
    }
    w->error = WSAGetLastError();
    w->result = r;
    w->done = 1;
    return 0;
}
static void closing(void) {
    SOCKET others[7];
    HANDLE threads[7];
    struct sockaddr_in at = {.sin_family = AF_INET};
    int n = sizeof at;
    for (int i = 0; i < 7; i++) {
        struct sockaddr_storage a;
        int an = sizeof a;
        waits[i].how = i;
        others[i] = INVALID_SOCKET;
        if (i == 1) { waits[i].s = listener(AF_INET, &a, &an); memcpy(&at, &a, sizeof at); }
        else if (i == 2) {
            struct sockaddr_in any = {.sin_family = AF_INET, .sin_addr.s_addr = htonl(INADDR_LOOPBACK)};
            waits[i].s = socket(AF_INET, SOCK_DGRAM, 0);
            CHECK(!bind(waits[i].s, (struct sockaddr *)&any, sizeof any));
        } else CHECK(pair(AF_INET, &waits[i].s, &others[i]));
        threads[i] = CreateThread(NULL, 0, wait_there, &waits[i], 0, NULL);
    }
    Sleep(200);
    for (int i = 0; i < 6; i++) CHECK(!waits[i].done);
    for (int i = 0; i < 6; i++) {
        CHECK(!closesocket(waits[i].s));
        CHECK(WaitForSingleObject(threads[i], 3000) == WAIT_OBJECT_0);
        CHECK(waits[i].result == SOCKET_ERROR && (i == 4 || waits[i].error == (i == 3 ? WSAENOTSOCK : WSAEINTR)));
        CHECK(send(waits[i].s, "x", 1, 0) == SOCKET_ERROR && WSAGetLastError() == WSAENOTSOCK);
        CloseHandle(threads[i]);
    }
    // The port of the listener is free again.
    SOCKET again = socket(AF_INET, SOCK_STREAM, 0);
    int yes = 1;
    CHECK(!setsockopt(again, SOL_SOCKET, SO_EXCLUSIVEADDRUSE, (char *)&yes, sizeof yes) && !bind(again, (struct sockaddr *)&at, n));
    closesocket(again);
    // The seventh slept through all that.
    CHECK(!waits[6].done);
    CHECK(send(others[6], "awake", 5, 0) == 5);
    CHECK(WaitForSingleObject(threads[6], 3000) == WAIT_OBJECT_0 && waits[6].result == 5);
    CloseHandle(threads[6]);
    closesocket(waits[6].s);
    for (int i = 0; i < 7; i++) if (others[i] != INVALID_SOCKET) closesocket(others[i]);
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
    // The address here from which another is reached, and the interfaces, as programs that look for others on the same network ask.
    struct sockaddr_in there = {0}, here = {0};
    there.sin_family = AF_INET; there.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    CHECK(!WSAIoctl(c, SIO_ROUTING_INTERFACE_QUERY, &there, sizeof there, &here, sizeof here, &r, NULL, NULL));
    CHECK(r == sizeof here && here.sin_family == AF_INET && here.sin_port == 0 && here.sin_addr.s_addr == htonl(INADDR_LOOPBACK));
    INTERFACE_INFO all[64];
    int loopbacks = 0;
    CHECK(!WSAIoctl(c, SIO_GET_INTERFACE_LIST, NULL, 0, all, sizeof all, &r, NULL, NULL) && r >= sizeof *all && r % sizeof *all == 0);
    for (DWORD i = 0; i < r / sizeof *all; i++)
        if (all[i].iiAddress.AddressIn.sin_addr.s_addr == htonl(INADDR_LOOPBACK))
            loopbacks += all[i].iiFlags & IFF_UP && all[i].iiFlags & IFF_LOOPBACK && !(all[i].iiFlags & IFF_POINTTOPOINT) && all[i].iiNetmask.AddressIn.sin_addr.s_addr == htonl(0xFF000000);
    CHECK(loopbacks == 1);
    CHECK(WSAIoctl(c, SIO_GET_INTERFACE_LIST, NULL, 0, all, 10, &r, NULL, NULL) == SOCKET_ERROR && WSAGetLastError() == WSAEFAULT);
    // .NET sets IPV6_PROTECTION_LEVEL; what can't be kept is refused.
    SOCKET six = socket(AF_INET6, SOCK_DGRAM, 0);
    v = 0; size = sizeof v;
    CHECK(!getsockopt(six, IPPROTO_IPV6, IPV6_PROTECTION_LEVEL, (char *)&v, &size) && v == -1);
    v = PROTECTION_LEVEL_UNRESTRICTED;
    CHECK(!setsockopt(six, IPPROTO_IPV6, IPV6_PROTECTION_LEVEL, (char *)&v, sizeof v));
    v = 0;
    CHECK(!getsockopt(six, IPPROTO_IPV6, IPV6_PROTECTION_LEVEL, (char *)&v, &size) && v == PROTECTION_LEVEL_UNRESTRICTED);
    v = PROTECTION_LEVEL_RESTRICTED;
    CHECK(setsockopt(six, IPPROTO_IPV6, IPV6_PROTECTION_LEVEL, (char *)&v, sizeof v) == SOCKET_ERROR && WSAGetLastError() == WSAENOPROTOOPT);
    v = 1;
    CHECK(!setsockopt(six, IPPROTO_IPV6, IPV6_DONTFRAG, (char *)&v, sizeof v));
    CHECK(!setsockopt(six, IPPROTO_IPV6, 71, (char *)&v, sizeof v)); // IPV6_MTU_DISCOVER
    v = 0;
    CHECK(!getsockopt(six, IPPROTO_IPV6, 71, (char *)&v, &size) && v == 1);
    closesocket(six);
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

// WSARecvMsg: where a datagram came from, and what the socket's options ask to be told of it; WSASendMsg with a message of its own.
static DWORD control_of(WSAMSG *m, int level, int type, void *to, unsigned size) {
    for (WSACMSGHDR *h = WSA_CMSG_FIRSTHDR(m); h; h = WSA_CMSG_NXTHDR(m, h))
        if (h->cmsg_level == level && h->cmsg_type == type) { memcpy(to, WSA_CMSG_DATA(h), size); return (DWORD)(h->cmsg_len - WSA_CMSG_LEN(0)); }
    return 0;
}
static void messages(void) {
    GUID id = WSAID_WSARECVMSG;
    DWORD r, on = 1;
    for (int family = AF_INET; ; family = AF_INET6) {
        int six = family == AF_INET6, level = six ? IPPROTO_IPV6 : IPPROTO_IP;
        SOCKET in = socket(family, SOCK_DGRAM, 0), out = socket(family, SOCK_DGRAM, 0);
        LPFN_WSARECVMSG receive = NULL;
        CHECK(!WSAIoctl(in, SIO_GET_EXTENSION_FUNCTION_POINTER, &id, sizeof id, &receive, sizeof receive, &r, NULL, NULL) && receive);
        if (!receive) return;
        char data[16], control[256];
        struct sockaddr_storage at = {0}, from;
        WSABUF b = {sizeof data, data};
        WSAMSG m = {(struct sockaddr *)&from, sizeof from, &b, 1, {sizeof control, control}, 0};
        CHECK(receive(in, &m, &r, NULL, NULL) == SOCKET_ERROR && WSAGetLastError() == WSAEINVAL); // not bound
        int n = six ? sizeof(struct sockaddr_in6) : sizeof(struct sockaddr_in);
        at.ss_family = family;
        if (six) ((struct sockaddr_in6 *)&at)->sin6_addr = in6addr_loopback; else ((struct sockaddr_in *)&at)->sin_addr.s_addr = htonl(INADDR_LOOPBACK);
        CHECK(!bind(in, (struct sockaddr *)&at, n) && !getsockname(in, (struct sockaddr *)&at, &n));
        CHECK(!setsockopt(in, level, six ? IPV6_PKTINFO : IP_PKTINFO, (char *)&on, sizeof on));
        CHECK(!setsockopt(in, level, 50, (char *)&on, sizeof on)); // IP_RECVECN and IPV6_RECVECN
        DWORD asked = 0;
        int size = sizeof asked;
        CHECK(!getsockopt(in, level, 50, (char *)&asked, &size) && asked == 1);
        // Sent with ECN's bits as 2.
        union { WSACMSGHDR h; char room[64]; } own = {0};
        WSABUF hello = {5, (char *)"hello"};
        WSAMSG w = {(struct sockaddr *)&at, n, &hello, 1, {WSA_CMSG_SPACE(sizeof(INT)), own.room}, 0};
        own.h.cmsg_len = WSA_CMSG_LEN(sizeof(INT)); own.h.cmsg_level = level; own.h.cmsg_type = 50;
        *(INT *)WSA_CMSG_DATA(&own.h) = 2;
        CHECK(!WSASendMsg(out, &w, 0, &r, NULL, NULL) && r == 5);
        m.namelen = sizeof from; m.Control.len = sizeof control; m.dwFlags = 0;
        CHECK(!receive(in, &m, &r, NULL, NULL) && r == 5 && !memcmp(data, "hello", 5));
        CHECK(m.dwFlags == 0 && m.namelen == n && from.ss_family == family);
        struct sockaddr_storage me = {0};
        int mn = sizeof me;
        getsockname(out, (struct sockaddr *)&me, &mn);
        CHECK(((struct sockaddr_in *)&me)->sin_port == ((struct sockaddr_in *)&from)->sin_port);
        INT ecn = 0;
        CHECK(control_of(&m, level, 50, &ecn, sizeof ecn) == sizeof ecn && ecn == 2);
        if (six) {
            struct in6_pktinfo p = {0};
            CHECK(control_of(&m, level, IPV6_PKTINFO, &p, sizeof p) == sizeof p && !memcmp(&p.ipi6_addr, &in6addr_loopback, 16) && p.ipi6_ifindex);
        } else {
            struct in_pktinfo p = {0};
            CHECK(control_of(&m, level, IP_PKTINFO, &p, sizeof p) == sizeof p && p.ipi_addr.s_addr == htonl(INADDR_LOOPBACK) && p.ipi_ifindex);
        }
        // Too little room for the control data, then for the datagram.
        w.Control.len = 0; w.Control.buf = NULL;
        CHECK(!WSASendMsg(out, &w, 0, &r, NULL, NULL));
        m.namelen = sizeof from; m.Control.len = 8; m.dwFlags = 0;
        CHECK(!receive(in, &m, &r, NULL, NULL) && r == 5 && m.dwFlags == MSG_CTRUNC && m.Control.len == 0);
        CHECK(!WSASendMsg(out, &w, 0, &r, NULL, NULL));
        m.namelen = sizeof from; m.Control.len = sizeof control; m.dwFlags = 0; b.len = 3;
        CHECK(receive(in, &m, &r, NULL, NULL) == SOCKET_ERROR && WSAGetLastError() == WSAEMSGSIZE && m.dwFlags & MSG_TRUNC);
        // Overlapped, by a port.
        HANDLE port = CreateIoCompletionPort((HANDLE)in, NULL, 7, 0);
        WSAOVERLAPPED o = {0};
        m.namelen = sizeof from; m.Control.len = sizeof control; m.dwFlags = 0; b.len = sizeof data;
        memset(data, 0, sizeof data);
        CHECK(receive(in, &m, NULL, &o, NULL) == SOCKET_ERROR && WSAGetLastError() == WSA_IO_PENDING);
        CHECK(!WSASendMsg(out, &w, 0, &r, NULL, NULL));
        ULONG_PTR key = 0;
        LPOVERLAPPED done = NULL;
        CHECK(GetQueuedCompletionStatus(port, &r, &key, &done, 5000) && key == 7 && done == &o && r == 5 && !memcmp(data, "hello", 5));
        CHECK(m.namelen == n && m.Control.len > 0 && m.dwFlags == 0);
        // A message that isn't known is refused, not dropped.
        own.h.cmsg_type = 9999; w.Control.len = WSA_CMSG_SPACE(sizeof(INT)); w.Control.buf = own.room;
        CHECK(WSASendMsg(out, &w, 0, &r, NULL, NULL) == SOCKET_ERROR && WSAGetLastError() == WSAEINVAL);
        closesocket(in); closesocket(out); CloseHandle(port);
        if (six) break;
    }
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
    // This computer's own names, which no DNS is asked for: addresses that a socket here can have.
    char own_names[2][64];
    DWORD own_size = sizeof own_names[1];
    CHECK(!gethostname(own_names[0], sizeof own_names[0]) && GetComputerNameA(own_names[1], &own_size));
    for (int k = 0; k < 2; k++) {
        h = gethostbyname(own_names[k]);
        CHECK(h && h->h_addrtype == AF_INET && h->h_addr_list[0] && !strcmp(h->h_name, own_names[k]));
        for (int i = 0; h && h->h_addr_list[i]; i++) {
            SOCKET u = socket(AF_INET, SOCK_DGRAM, 0);
            struct sockaddr_in here_too = {0};
            here_too.sin_family = AF_INET;
            here_too.sin_addr = *(struct in_addr *)h->h_addr_list[i];
            CHECK(!bind(u, (struct sockaddr *)&here_too, sizeof here_too));
            closesocket(u);
        }
        struct addrinfo own_hints = {0};
        own_hints.ai_family = AF_INET; own_hints.ai_socktype = SOCK_STREAM; own_hints.ai_flags = AI_CANONNAME;
        list = NULL;
        CHECK(getaddrinfo(own_names[k], "80", &own_hints, &list) == 0 && list && list->ai_socktype == SOCK_STREAM && ((struct sockaddr_in *)list->ai_addr)->sin_port == htons(80));
        CHECK(list && list->ai_canonname && !strcmp(list->ai_canonname, own_names[k]));
        h = gethostbyname(own_names[k]);
        CHECK(list && h && ((struct sockaddr_in *)list->ai_addr)->sin_addr.s_addr == *(u_long *)h->h_addr_list[0]);
        freeaddrinfo(list);
    }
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
// GetAddrInfoExW beside the program: with a routine, with an event, and cancelled.
// The two are in the library of the compiler, but not in its headers.
INT WSAAPI GetAddrInfoExCancel(LPHANDLE handle);
INT WSAAPI GetAddrInfoExOverlappedResult(LPOVERLAPPED overlapped);
static struct { HANDLE told; DWORD error, thread; void *pointer; LONG times; } asked;
static void CALLBACK on_answer(DWORD error, DWORD bytes, LPWSAOVERLAPPED o) {
    (void)bytes;
    asked.error = error; asked.thread = GetCurrentThreadId(); asked.pointer = ((OVERLAPPED *)o)->Pointer;
    InterlockedIncrement(&asked.times);
    SetEvent(asked.told);
}
static void lookups(void) {
    ADDRINFOEXW *a = NULL, hints = {0};
    OVERLAPPED o = {0};
    HANDLE cancel = NULL;
    WCHAR name[32] = L"127.0.0.1";
    hints.ai_family = AF_INET; hints.ai_socktype = SOCK_STREAM;
    asked.told = CreateEventW(NULL, FALSE, FALSE, NULL);
    CHECK(GetAddrInfoExW(name, L"80", NS_DNS, NULL, &hints, &a, NULL, &o, on_answer, &cancel) == WSA_IO_PENDING && cancel);
    name[0] = 0; // it has its own copy
    CHECK(WaitForSingleObject(asked.told, 5000) == 0 && asked.error == 0 && asked.pointer == &a && asked.thread != GetCurrentThreadId());
    CHECK(a && a->ai_family == AF_INET && ((struct sockaddr_in *)a->ai_addr)->sin_port == htons(80) && !a->ai_next);
    CHECK(GetAddrInfoExOverlappedResult(&o) == 0);
    CHECK(GetAddrInfoExCancel(&cancel) == WSA_INVALID_HANDLE); // it ended
    if (a) FreeAddrInfoExW(a);
    // By an event, and a name that isn't there.
    OVERLAPPED e = {0};
    e.hEvent = CreateEventW(NULL, TRUE, FALSE, NULL);
    hints.ai_flags = AI_NUMERICHOST;
    CHECK(GetAddrInfoExW(L"no number", NULL, NS_DNS, NULL, &hints, &a, NULL, &e, NULL, NULL) == WSA_IO_PENDING);
    CHECK(WaitForSingleObject(e.hEvent, 5000) == 0 && !a && GetAddrInfoExOverlappedResult(&e) == WSAHOST_NOT_FOUND);
    // Cancelled, if that comes first: told once either way.
    for (int i = 0; i < 20; i++) {
        asked.times = 0;
        LONG r = GetAddrInfoExW(L"127.0.0.1", L"80", NS_DNS, NULL, &hints, &a, NULL, &o, on_answer, &cancel);
        CHECK(r == WSA_IO_PENDING);
        r = GetAddrInfoExCancel(&cancel);
        CHECK(WaitForSingleObject(asked.told, 5000) == 0);
        CHECK(r == 0 ? asked.error == WSA_E_CANCELLED && !a : r == WSA_INVALID_HANDLE && asked.error == 0 && a);
        CHECK(GetAddrInfoExOverlappedResult(&o) == (INT)asked.error);
        if (a) FreeAddrInfoExW(a);
        Sleep(2);
        CHECK(asked.times == 1);
    }
    CHECK(GetAddrInfoExOverlappedResult(NULL) == WSAEINVAL);
    CloseHandle(e.hEvent); CloseHandle(asked.told);
}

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

// The Mac's servers of names and its way out, which run.sh takes from the Mac's own tools: `net.exe adapters SERVER GATEWAY`, each
// an IPv4 address or "none".
static int has(const char *list, const char *one) { return !strcmp(list, one); }
static char *text_of(SOCKADDR *a) { static char t[64]; *t = 0; if (a->sa_family == AF_INET) inet_ntop(AF_INET, &((struct sockaddr_in *)a)->sin_addr, t, sizeof t); return t; }
static const char *server_wanted, *gateway_wanted;
static void adapters(void) {
    int servers = !strcmp(server_wanted, "none"), gateways = !strcmp(gateway_wanted, "none"), any = 0, old = gateways, count = 0;
    for (int family = 0; family < 3; family++) for (int k = 0; k < 2; k++) {
        // Without the servers of names, then with the gateways.
        ULONG size = 0, flags = k ? GAA_FLAG_INCLUDE_GATEWAYS : GAA_FLAG_SKIP_DNS_SERVER, f = family == 0 ? AF_UNSPEC : family == 1 ? AF_INET : AF_INET6;
        ULONG r = GetAdaptersAddresses(f, flags, NULL, NULL, &size);
        CHECK(r == ERROR_BUFFER_OVERFLOW);
        char *room = malloc(size + 16);
        memset(room, 0x77, size + 16);
        CHECK(GetAdaptersAddresses(f, flags, NULL, (IP_ADAPTER_ADDRESSES *)room, &size) == 0);
        for (int i = 0; i < 16; i++) CHECK(room[size + i] == 0x77);
        // The one that leads out comes first, and AirDrop's isn't there.
        if (k && f == AF_INET && !has("none", gateway_wanted)) {
            IP_ADAPTER_GATEWAY_ADDRESS *g = ((IP_ADAPTER_ADDRESSES *)room)->FirstGatewayAddress;
            CHECK(g && has(text_of(g->Address.lpSockaddr), gateway_wanted));
        }
        for (IP_ADAPTER_ADDRESSES *a = (IP_ADAPTER_ADDRESSES *)room; a; a = a->Next) CHECK(wcsncmp(a->FriendlyName, L"awdl", 4) && (a->Next == NULL) == (a->IfType == IF_TYPE_SOFTWARE_LOOPBACK));
        for (IP_ADAPTER_ADDRESSES *a = (IP_ADAPTER_ADDRESSES *)room; a; a = a->Next) {
            CHECK(a->DnsSuffix != NULL);
            if (!k) CHECK(!a->FirstDnsServerAddress && !a->FirstGatewayAddress);
            for (IP_ADAPTER_DNS_SERVER_ADDRESS *d = a->FirstDnsServerAddress; d; d = d->Next) {
                CHECK(d->Length == sizeof *d && d->Address.iSockaddrLength == (d->Address.lpSockaddr->sa_family == AF_INET ? 16 : 28));
                CHECK(f == AF_UNSPEC || d->Address.lpSockaddr->sa_family == f);
                if (has(text_of(d->Address.lpSockaddr), server_wanted)) servers = 1;
            }
            for (IP_ADAPTER_GATEWAY_ADDRESS *g = a->FirstGatewayAddress; g; g = g->Next) {
                CHECK(f == AF_UNSPEC || g->Address.lpSockaddr->sa_family == f);
                if (has(text_of(g->Address.lpSockaddr), gateway_wanted)) gateways = 1;
            }
        }
        free(room);
    }
    CHECK(servers);
    CHECK(gateways);
    // The older ways: FIXED_INFO, whose further servers follow it, and IP_ADAPTER_INFO.
    ULONG size = sizeof(FIXED_INFO);
    FIXED_INFO *n = calloc(1, size);
    ULONG r = GetNetworkParams(n, &size);
    if (r == ERROR_BUFFER_OVERFLOW) { CHECK(size > sizeof *n && (size - sizeof *n) % sizeof(IP_ADDR_STRING) == 0); n = realloc(n, size); r = GetNetworkParams(n, &size); }
    CHECK(r == 0 && n->HostName[0]);
    for (IP_ADDR_STRING *d = &n->DnsServerList; d; d = d->Next) { count++; if (has(d->IpAddress.String, server_wanted)) any = 1; }
    CHECK(any || !strcmp(server_wanted, "none"));
    CHECK(size == sizeof *n + (count - 1) * sizeof(IP_ADDR_STRING));
    free(n);
    size = 0;
    r = GetAdaptersInfo(NULL, &size);
    if (r == ERROR_BUFFER_OVERFLOW) {
        IP_ADAPTER_INFO *all = calloc(1, size);
        CHECK(GetAdaptersInfo(all, &size) == 0);
        for (IP_ADAPTER_INFO *a = all; a; a = a->Next) {
            if (has(a->GatewayList.IpAddress.String, gateway_wanted)) old = 1;
            CHECK(a->DhcpEnabled ? strcmp(a->DhcpServer.IpAddress.String, "0.0.0.0") : !a->LeaseObtained);
            CHECK(a->LeaseExpires >= a->LeaseObtained);
        }
        free(all);
    }
    CHECK(old);
    // The route to what is on no network of this Mac's goes by the gateway; TEST-NET-1 is nobody's.
    MIB_IPFORWARDROW row;
    if (strcmp(gateway_wanted, "none")) {
        CHECK(GetBestRoute(inet_addr("192.0.2.1"), 0, &row) == 0 && row.dwForwardDest == 0 && row.dwForwardNextHop == inet_addr(gateway_wanted));
        SOCKADDR_INET far_one = { .Ipv4 = { .sin_family = AF_INET, .sin_addr.s_addr = inet_addr("192.0.2.1") } }, near_one = far_one, mine;
        near_one.Ipv4.sin_addr.s_addr = inet_addr(gateway_wanted);
        MIB_IPFORWARD_ROW2 way;
        CHECK(GetBestRoute2(NULL, 0, NULL, &far_one, 0, &way, &mine) == 0);
        CHECK(way.NextHop.Ipv4.sin_addr.s_addr == inet_addr(gateway_wanted) && way.DestinationPrefix.PrefixLength == 0);
        CHECK(GetBestRoute2(NULL, 0, NULL, &near_one, 0, &way, &mine) == 0);
        CHECK(way.NextHop.Ipv4.sin_addr.s_addr == 0 && way.DestinationPrefix.PrefixLength != 0 && mine.Ipv4.sin_addr.s_addr);
    }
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

// A thread that waits for a socket ends its call when another one closes the socket, and ends itself when it is told to.
enum { IN_RECV, IN_ACCEPT, IN_SELECT, IN_POLL, IN_BOTH, IN_WAYS };
struct stay { SOCKET s, other; int how; volatile LONG begun; int result, error; };
static DWORD WINAPI stays(void *p) {
    struct stay *w = p;
    char b[8];
    fd_set set;
    WSAPOLLFD f = { .fd = w->s, .events = POLLRDNORM };
    FD_ZERO(&set);
    FD_SET(w->s, &set);
    // Together with one that stays open.
    if (w->how == IN_BOTH) FD_SET(w->other, &set);
    w->begun = 1;
    w->result = w->how == IN_RECV ? recv(w->s, b, sizeof b, 0) : w->how == IN_ACCEPT ? (int)accept(w->s, NULL, NULL) : w->how == IN_POLL ? WSAPoll(&f, 1, -1) : select(0, &set, NULL, NULL, NULL);
    w->error = WSAGetLastError();
    return 3;
}
static volatile LONG over;
// Takes the numbers of descriptors that are free again at once.
static DWORD WINAPI opens(void *p) {
    LONG n = 0;
    (void)p;
    while (!over) { SOCKET a = socket(AF_INET, SOCK_DGRAM, 0), b = socket(AF_INET, SOCK_STREAM, 0); if (a == INVALID_SOCKET || b == INVALID_SOCKET || closesocket(b) || closesocket(a)) n++; }
    return n;
}
static int sent_on(SOCKET a, SOCKET b) { char c = 0; return send(a, "x", 1, 0) == 1 && recv(b, &c, 1, 0) == 1 && c == 'x'; }
static void woken(void) {
    over = 0;
    HANDLE busy = CreateThread(NULL, 0, opens, NULL, 0, NULL);
    SOCKET kept, far_kept, a, b;
    DWORD code, was, slowest = 0;
    CHECK(pair(AF_INET, &kept, &far_kept));
    for (int i = 0; i < 40 * IN_WAYS * 2; i++) {
        struct stay w[3];
        HANDLE t[3];
        struct sockaddr_storage where;
        int size = sizeof where, how = i % IN_WAYS, ends = i / IN_WAYS % 2;
        if (how == IN_ACCEPT) { a = listener(AF_INET, &where, &size); b = INVALID_SOCKET; CHECK(a != INVALID_SOCKET); } else CHECK(pair(AF_INET, &a, &b));
        for (int k = 0; k < 3; k++) { w[k] = (struct stay){ .s = a, .other = kept, .how = how }; t[k] = CreateThread(NULL, 0, stays, &w[k], 0, NULL); while (!w[k].begun) SwitchToThread(); }
        if (i % 3 == 0) Sleep(3);
        if (ends) for (int k = 0; k < 3; k++) CHECK(TerminateThread(t[k], 9));
        was = GetTickCount();
        CHECK(closesocket(a) == 0);
        was = GetTickCount() - was;
        if (was > slowest) slowest = was;
        CHECK(WaitForMultipleObjects(3, t, TRUE, 8000) == WAIT_OBJECT_0);
        for (int k = 0; k < 3; k++) { CHECK(GetExitCodeThread(t[k], &code) && (ends || (code == 3 && (w[k].result != 0 || w[k].how != IN_RECV)))); CloseHandle(t[k]); }
        // Its port is free, and the other sockets are what they were.
        if (how == IN_ACCEPT) {
            SOCKET again = socket(AF_INET, SOCK_STREAM, 0);
            int yes = 1;
            setsockopt(again, SOL_SOCKET, SO_EXCLUSIVEADDRUSE, (char *)&yes, sizeof yes);
            CHECK(bind(again, (struct sockaddr *)&where, size) == 0 && listen(again, 1) == 0 && closesocket(again) == 0);
        } else CHECK(closesocket(b) == 0);
        CHECK(sent_on(kept, far_kept) && sent_on(far_kept, kept));
    }
    // One that is ended while it waits leaves the socket to the others.
    CHECK(pair(AF_INET, &a, &b));
    for (int how = 0; how < IN_WAYS; how++) {
        if (how == IN_ACCEPT) continue;
        struct stay w = { .s = a, .other = kept, .how = how };
        HANDLE t = CreateThread(NULL, 0, stays, &w, 0, NULL);
        Sleep(20);
        CHECK(TerminateThread(t, 9) && WaitForSingleObject(t, 8000) == WAIT_OBJECT_0 && GetExitCodeThread(t, &code) && code == 9);
        CloseHandle(t);
        CHECK(sent_on(b, a));
    }
    closesocket(a);
    closesocket(b);
    closesocket(kept);
    closesocket(far_kept);
    over = 1;
    CHECK(WaitForSingleObject(busy, 8000) == WAIT_OBJECT_0 && GetExitCodeThread(busy, &code) && code == 0);
    CloseHandle(busy);
    CHECK(slowest < 2000);
}

// A socket that was refused may connect again, blocking or not, with its options and the port that it was bound to.
static void again(void) {
    for (int slow = 0; slow < 2; slow++) {
        struct sockaddr_storage where, mine;
        int size = sizeof where, n = sizeof mine, yes = 1, value = 0, room = sizeof value;
        u_long now = 1;
        SOCKET l = listener(AF_INET, &where, &size), s = socket(AF_INET, SOCK_STREAM, 0), got;
        closesocket(l);
        struct sockaddr_in any = { .sin_family = AF_INET, .sin_addr.s_addr = htonl(INADDR_LOOPBACK) };
        CHECK(bind(s, (struct sockaddr *)&any, sizeof any) == 0 && getsockname(s, (struct sockaddr *)&mine, &n) == 0);
        CHECK(setsockopt(s, IPPROTO_TCP, TCP_NODELAY, (char *)&yes, sizeof yes) == 0);
        if (slow) ioctlsocket(s, FIONBIO, &now);
        for (int i = 0; i < 3; i++) {
            int r = connect(s, (struct sockaddr *)&where, size), e = WSAGetLastError();
            CHECK(r == SOCKET_ERROR && e == (slow ? WSAEWOULDBLOCK : WSAECONNREFUSED));
            if (slow) {
                fd_set bad;
                struct timeval most = { 5, 0 };
                FD_ZERO(&bad);
                FD_SET(s, &bad);
                CHECK(select(0, NULL, NULL, &bad, &most) == 1);
                CHECK(getsockopt(s, SOL_SOCKET, SO_ERROR, (char *)&value, &room) == 0 && value == WSAECONNREFUSED);
            }
        }
        l = socket(AF_INET, SOCK_STREAM, 0);
        CHECK(bind(l, (struct sockaddr *)&where, size) == 0 && listen(l, 1) == 0);
        int r = connect(s, (struct sockaddr *)&where, size);
        CHECK(slow ? r == SOCKET_ERROR && WSAGetLastError() == WSAEWOULDBLOCK : r == 0);
        struct sockaddr_in from;
        n = sizeof from;
        got = accept(l, (struct sockaddr *)&from, &n);
        CHECK(got != INVALID_SOCKET && from.sin_port == ((struct sockaddr_in *)&mine)->sin_port);
        value = 0;
        CHECK(getsockopt(s, IPPROTO_TCP, TCP_NODELAY, (char *)&value, &room) == 0 && value);
        if (slow) { fd_set good; struct timeval most = { 5, 0 }; FD_ZERO(&good); FD_SET(s, &good); CHECK(select(0, NULL, &good, NULL, &most) == 1); now = 0; ioctlsocket(s, FIONBIO, &now); }
        CHECK(sent_on(s, got) && sent_on(got, s));
        closesocket(s);
        closesocket(got);
        closesocket(l);
    }
}

// More buffers than the Mac takes in one call, and a datagram of nothing.
static void buffers(void) {
    enum { MANY = 3000 };
    static char out[MANY * 3], in[MANY * 3];
    static WSABUF b[MANY];
    SOCKET a, c;
    DWORD n = 0, sum = 0, flags = 0;
    CHECK(pair(AF_INET, &a, &c));
    for (int i = 0; i < MANY * 3; i++) out[i] = (char)(i * 5 + i / 256);
    for (int i = 0; i < MANY; i++) b[i] = (WSABUF){ 3, out + 3 * i };
    CHECK(WSASend(a, b, MANY, &n, 0, NULL, NULL) == 0 && n == sizeof out);
    for (int i = 0; i < MANY; i++) b[i].buf = in + 3 * i;
    CHECK(WSARecv(c, b, MANY, &n, &flags, NULL, NULL) == 0 && n);
    for (sum = n; sum < sizeof in; sum += n) { n = recv(c, in + sum, sizeof in - sum, 0); CHECK((int)n > 0); }
    CHECK(!memcmp(in, out, sizeof in));
    closesocket(a);
    closesocket(c);
    struct sockaddr_in to = { .sin_family = AF_INET, .sin_addr.s_addr = htonl(INADDR_LOOPBACK) };
    int size = sizeof to;
    a = socket(AF_INET, SOCK_DGRAM, 0);
    CHECK(bind(a, (struct sockaddr *)&to, size) == 0 && getsockname(a, (struct sockaddr *)&to, &size) == 0);
    WSABUF none = { 0, NULL };
    CHECK(WSASendTo(a, &none, 1, &n, 0, (struct sockaddr *)&to, size, NULL, NULL) == 0 && n == 0);
    CHECK(recv(a, in, sizeof in, 0) == 0);
    closesocket(a);
}

// Windows' AFD driver polls sockets as wepoll and libuv ask it (libzmq's poller, Node's): a handle of \\Device\\Afd, IOCTL_AFD_POLL on it
// with one socket and the events wanted, and the answer through the handle's completion port. Its layout is as their open source has it.
typedef struct { HANDLE handle; ULONG events; NTSTATUS status; } afd_handle_info;
typedef struct { LARGE_INTEGER timeout; ULONG count; ULONG exclusive; afd_handle_info handles[1]; } afd_poll_info;
enum { AFD_RECEIVE = 1, AFD_SEND = 4, AFD_DISCONNECT = 8, AFD_LOCAL_CLOSE = 0x20, AFD_ACCEPT = 0x80 };
typedef NTSTATUS (NTAPI *create_file_t)(HANDLE *, ACCESS_MASK, OBJECT_ATTRIBUTES *, IO_STATUS_BLOCK *, LARGE_INTEGER *, ULONG, ULONG, ULONG, ULONG, void *, ULONG);
typedef NTSTATUS (NTAPI *control_t)(HANDLE, HANDLE, void *, void *, IO_STATUS_BLOCK *, ULONG, void *, ULONG, void *, ULONG);
typedef NTSTATUS (NTAPI *cancel_t)(HANDLE, IO_STATUS_BLOCK *, IO_STATUS_BLOCK *);
static control_t afd_control;
static NTSTATUS afd_ask(HANDLE afd, SOCKET socket, ULONG events, IO_STATUS_BLOCK *io, afd_poll_info *info) {
    memset(info, 0, sizeof *info);
    info->timeout.QuadPart = INT64_MAX;
    info->count = 1;
    info->handles[0].handle = (HANDLE)socket;
    info->handles[0].events = events;
    io->Status = STATUS_PENDING;
    return afd_control(afd, NULL, NULL, io, io, 0x12024, info, sizeof *info, info, sizeof *info);
}
// The next packet of the port within `ms`: the IO_STATUS_BLOCK that it names, or NULL.
static IO_STATUS_BLOCK *afd_packet(HANDLE port, DWORD ms) {
    DWORD n; ULONG_PTR key; OVERLAPPED *o = NULL;
    if (!GetQueuedCompletionStatus(port, &n, &key, &o, ms) && o == NULL) return NULL;
    return (IO_STATUS_BLOCK *)o;
}
static void afd(void) {
    HMODULE nt = GetModuleHandleA("ntdll.dll");
    create_file_t create = (create_file_t)(void *)GetProcAddress(nt, "NtCreateFile");
    cancel_t cancel = (cancel_t)(void *)GetProcAddress(nt, "NtCancelIoFileEx");
    afd_control = (control_t)(void *)GetProcAddress(nt, "NtDeviceIoControlFile");
    CHECK(create && cancel && afd_control);
    UNICODE_STRING name = { 32, 34, L"\\Device\\Afd\\Mast" };
    OBJECT_ATTRIBUTES attributes = { .Length = sizeof attributes, .ObjectName = &name };
    IO_STATUS_BLOCK opened, io, gone;
    HANDLE h = NULL;
    CHECK(create(&h, SYNCHRONIZE, &attributes, &opened, NULL, 0, FILE_SHARE_READ | FILE_SHARE_WRITE, FILE_OPEN, 0, NULL, 0) == 0 && h);
    HANDLE port = CreateIoCompletionPort(h, NULL, 0, 0);
    CHECK(port && SetFileCompletionNotificationModes(h, FILE_SKIP_SET_EVENT_ON_HANDLE));
    SOCKET c, s;
    CHECK(pair(AF_INET, &c, &s));
    afd_poll_info info;
    // Nothing to read yet: it waits, and ends when something comes.
    CHECK(afd_ask(h, s, AFD_RECEIVE | AFD_LOCAL_CLOSE, &io, &info) == STATUS_PENDING && io.Status == STATUS_PENDING);
    CHECK(afd_packet(port, 100) == NULL);
    CHECK(send(c, "x", 1, 0) == 1);
    CHECK(afd_packet(port, 5000) == &io && io.Status == 0 && info.count == 1 && info.handles[0].handle == (HANDLE)s && (info.handles[0].events & AFD_RECEIVE));
    char b[4];
    CHECK(recv(s, b, sizeof b, 0) == 1);
    // What holds already ends at once, and the port hears of it too.
    CHECK(afd_ask(h, c, AFD_SEND, &io, &info) == 0 && io.Status == 0 && info.count == 1 && info.handles[0].events == AFD_SEND);
    CHECK(afd_packet(port, 5000) == &io);
    // Cancelled by its IO_STATUS_BLOCK.
    CHECK(afd_ask(h, s, AFD_ACCEPT, &io, &info) == STATUS_PENDING);
    CHECK(cancel(h, &io, &gone) == 0);
    CHECK(afd_packet(port, 5000) == &io && io.Status == (NTSTATUS)0xC0000120);
    // The other end shuts: a disconnect.
    CHECK(afd_ask(h, s, AFD_DISCONNECT | AFD_LOCAL_CLOSE, &io, &info) == STATUS_PENDING);
    CHECK(!shutdown(c, SD_SEND));
    CHECK(afd_packet(port, 5000) == &io && io.Status == 0 && info.count == 1 && (info.handles[0].events & AFD_DISCONNECT));
    // The socket that it waits for closes.
    CHECK(afd_ask(h, s, AFD_RECEIVE | AFD_LOCAL_CLOSE, &io, &info) == 0 || io.Status == STATUS_PENDING);
    if (io.Status == 0) CHECK(afd_packet(port, 5000) == &io);
    CHECK(afd_ask(h, c, AFD_RECEIVE | AFD_LOCAL_CLOSE, &io, &info) == STATUS_PENDING);
    closesocket(c);
    CHECK(afd_packet(port, 5000) == &io && io.Status == 0 && info.count == 1 && info.handles[0].events == AFD_LOCAL_CLOSE);
    closesocket(s);
    // The handle of \\Device\\Afd closes: what it waits for is cancelled.
    CHECK(pair(AF_INET, &c, &s));
    CHECK(afd_ask(h, s, AFD_RECEIVE, &io, &info) == STATUS_PENDING);
    CloseHandle(h);
    CHECK(afd_packet(port, 5000) == &io && io.Status == (NTSTATUS)0xC0000120);
    closesocket(c);
    closesocket(s);
    CloseHandle(port);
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
    if (argc > 3 && !strcmp(argv[1], "adapters")) { server_wanted = argv[2]; gateway_wanted = argv[3]; }
    struct { const char *name; void (*run)(void); } checks[] = {
        {"streams", streams}, {"ipv6", ipv6}, {"nonblocking", nonblocking}, {"datagrams", datagrams}, {"closing", closing},
        {"sharing", sharing}, {"options", options}, {"overlapped", overlapped_port}, {"routines", routines_and_events},
        {"extensions", extensions}, {"messages", messages}, {"files", files}, {"names", names}, {"lookups", lookups}, {"children", children}, {"woken", woken}, {"again", again}, {"buffers", buffers}, {"afd", afd}, {"news", news}, {"adapters", adapters},
    };
    for (unsigned i = 0; i < sizeof checks / sizeof *checks; i++) {
        if (argc > 1 ? strcmp(argv[1], checks[i].name) : checks[i].run == news || checks[i].run == adapters) continue;
        int before = failures;
        checks[i].run();
        printf("%-12s %s\n", checks[i].name, failures == before ? "ok" : "FAILED");
    }
    WSACleanup();
    printf("%d failed\n", failures);
    return failures != 0;
}
