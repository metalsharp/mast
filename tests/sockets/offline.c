// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// tests/sockets/offline.c: what a program sees that is kept from the network, itself and one that it starts: this Mac's own
// address works, nothing else does, and Windows says that no cable is in. Nothing is sent to anyone: the address outside is
// one for examples, and without the switch the program isn't run.

#define _WIN32_WINNT 0x0A00
#include <winsock2.h>
#include <ws2tcpip.h>
#include <iphlpapi.h>
#include <windows.h>
#include <wininet.h>
#include <sensapi.h>
#include <stdio.h>
#include <string.h>

static int checks, failed;
#define CHECK(c, ...) do { checks++; if (!(c)) { failed++; printf("FAIL line %d (error %lu): ", __LINE__, GetLastError()); printf(__VA_ARGS__); printf("\n"); } } while (0)

static SOCKET listener; static struct sockaddr_in own;
static DWORD WINAPI server(void *p) { (void)p; SOCKET s = accept(listener, NULL, NULL); send(s, "hello", 5, 0); closesocket(s); return 0; }

int main(int argc, char **argv) {
    WSADATA d; WSAStartup(0x202, &d);
    struct sockaddr_in far_away = { .sin_family = AF_INET, .sin_port = htons(80) }; far_away.sin_addr.s_addr = htonl(0xC0000201);
    SOCKET s = socket(AF_INET, SOCK_STREAM, 0);
    CHECK(connect(s, (void *)&far_away, sizeof far_away) == SOCKET_ERROR && WSAGetLastError() == WSAENETUNREACH, "connect: %d", WSAGetLastError());
    closesocket(s);
    s = socket(AF_INET, SOCK_STREAM, 0);
    u_long on = 1; ioctlsocket(s, FIONBIO, &on);
    CHECK(connect(s, (void *)&far_away, sizeof far_away) == SOCKET_ERROR && WSAGetLastError() == WSAENETUNREACH, "connect without waiting: %d", WSAGetLastError());
    closesocket(s);
    s = socket(AF_INET, SOCK_DGRAM, 0);
    CHECK(sendto(s, "x", 1, 0, (void *)&far_away, sizeof far_away) == SOCKET_ERROR && WSAGetLastError() == WSAENETUNREACH, "send: %d", WSAGetLastError());
    closesocket(s);
    struct addrinfo *a = NULL, hints = { .ai_family = AF_INET };
    int r = getaddrinfo("example.com", "80", &hints, &a);
    CHECK(r == WSAHOST_NOT_FOUND || r == WSATRY_AGAIN || r == WSANO_DATA, "a name: %d", r);
    CHECK(getaddrinfo("localhost", "80", &hints, &a) == 0 && ((struct sockaddr_in *)a->ai_addr)->sin_addr.s_addr == htonl(INADDR_LOOPBACK), "localhost");
    // This Mac's own address.
    listener = socket(AF_INET, SOCK_STREAM, 0); own.sin_family = AF_INET; own.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    int size = sizeof own;
    CHECK(!bind(listener, (void *)&own, size) && !listen(listener, 1) && !getsockname(listener, (void *)&own, &size), "listen: %d", WSAGetLastError());
    HANDLE t = CreateThread(NULL, 0, server, NULL, 0, NULL);
    char text[8] = ""; s = socket(AF_INET, SOCK_STREAM, 0);
    CHECK(!connect(s, (void *)&own, sizeof own) && recv(s, text, 5, MSG_WAITALL) == 5 && !strcmp(text, "hello"), "to itself: %d", WSAGetLastError());
    WaitForSingleObject(t, 5000);
    // What Windows says.
    ULONG room = 65536; IP_ADAPTER_ADDRESSES *list = malloc(room), *i; int up = 0, others = 0;
    CHECK(GetAdaptersAddresses(AF_UNSPEC, 0, NULL, list, &room) == 0, "adapters");
    for (i = list; i; i = i->Next) if (i->IfType != IF_TYPE_SOFTWARE_LOOPBACK) { others++; if (i->OperStatus == IfOperStatusUp || i->FirstUnicastAddress) up++; }
    CHECK(up == 0, "%d of %d adapters are up", up, others);
    DWORD flags = 0;
    CHECK(!InternetGetConnectedState(&flags, 0), "wininet: %lx", flags);
    CHECK(!IsNetworkAlive(&flags), "sensapi");
    HINTERNET h = InternetOpenA("offline", INTERNET_OPEN_TYPE_DIRECT, NULL, NULL, 0);
    CHECK(!InternetOpenUrlA(h, "http://192.0.2.1/", NULL, 0, 0, 0) && (GetLastError() == ERROR_INTERNET_CANNOT_CONNECT || GetLastError() == ERROR_INTERNET_DISCONNECTED), "a page");
    if (argc < 2) {
        char line[MAX_PATH + 16], path[MAX_PATH]; GetModuleFileNameA(NULL, path, sizeof path); sprintf(line, "\"%s\" child", path);
        STARTUPINFOA si = { sizeof si }; PROCESS_INFORMATION pi; DWORD code = 99; fflush(stdout);
        CHECK(CreateProcessA(NULL, line, NULL, NULL, FALSE, 0, NULL, NULL, &si, &pi), "a child");
        WaitForSingleObject(pi.hProcess, 20000); GetExitCodeProcess(pi.hProcess, &code);
        CHECK(code == 0, "the child: %lu", code);
    }
    printf("offline%s: %d checks, %d failed\n", argc < 2 ? "" : ", a child", checks, failed);
    (void)argv;
    return failed != 0;
}
