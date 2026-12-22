// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only

// Addresses as texts and the network's tables, in both widths.
#define _WIN32_WINNT 0x0A00
#include <winsock2.h>
#include <ws2tcpip.h>
#include <mstcpip.h>
#include <iphlpapi.h>
#include <windns.h>
#include <netlistmgr.h>

void *memset(void *p, int c, size_t n) { for (size_t i = 0; i < n; i++) ((volatile char *)p)[i] = (char)c; return p; }
void *memcpy(void *p, const void *q, size_t n) { for (size_t i = 0; i < n; i++) ((volatile char *)p)[i] = ((const char *)q)[i]; return p; }
int memcmp(const void *p, const void *q, size_t n) { for (size_t i = 0; i < n; i++) if (((const char *)p)[i] != ((const char *)q)[i]) return 1; return 0; }

static void say(const char *format, ...) {
    char text[1100];
    DWORD did;
    va_list list;
    va_start(list, format);
    int n = wvsprintfA(text, format, list);
    va_end(list);
    WriteFile(GetStdHandle(STD_OUTPUT_HANDLE), text, n, &did, NULL);
}

static void six(const char *t) {
    typedef LONG(NTAPI * TO)(const char *, const char **, void *);
    typedef char *(NTAPI * BACK)(const void *, char *);
    HMODULE n = GetModuleHandleA("ntdll");
    TO to = (TO)(void *)GetProcAddress(n, "RtlIpv6StringToAddressA");
    BACK back = (BACK)(void *)GetProcAddress(n, "RtlIpv6AddressToStringA");
    unsigned char a[16] = {0};
    const char *end = t;
    char out[64] = "";
    LONG r = to(t, &end, a);
    if (r == 0) back(a, out);
    say("%s: %lx, %d read, %s\n", t, (unsigned long)r, (int)(end - t), out);
}
static void four(const char *t, BOOLEAN strict) {
    typedef LONG(NTAPI * TO)(const char *, BOOLEAN, const char **, void *);
    typedef char *(NTAPI * BACK)(const void *, char *);
    HMODULE n = GetModuleHandleA("ntdll");
    TO to = (TO)(void *)GetProcAddress(n, "RtlIpv4StringToAddressA");
    BACK back = (BACK)(void *)GetProcAddress(n, "RtlIpv4AddressToStringA");
    unsigned char a[4] = {0};
    const char *end = t;
    char out[32] = "";
    LONG r = to(t, strict, &end, a);
    if (r == 0) back(a, out);
    say("%s, %d: %lx, %d read, %s\n", t, strict, (unsigned long)r, (int)(end - t), out);
}
void start(void) {
    WSADATA w;
    WSAStartup(0x202, &w);
    six("::"); six("::1"); six("2001:DB8:0:0:8:800:200C:417A"); six("ff02::1:ff00:42"); six("1:0:0:2:0:0:0:3"); six("::ffff:192.0.2.33");
    six("fe80::1%5"); six("1:2:3:4:5:6:7"); six("1::2::3"); six("12345::");
    four("192.0.2.1", TRUE); four("192.0.2.1:80", TRUE); four("10.1", FALSE); four("10.1", TRUE); four("0x7f.1", FALSE); four("017.0.0.1", FALSE); four("256.1.1.1", TRUE);

    typedef LONG(NTAPI * EX)(const char *, BOOLEAN, void *, USHORT *);
    EX ex = (EX)(void *)GetProcAddress(GetModuleHandleA("ntdll"), "RtlIpv4StringToAddressExA");
    unsigned char a[4]; USHORT port = 0;
    say("with a port: %lx", (unsigned long)ex("192.0.2.7:443", TRUE, a, &port));
    say(" %d.%d.%d.%d %d\n", a[0], a[1], a[2], a[3], ntohs(port));

    typedef DWORD(WINAPI * TOMASK)(ULONG, ULONG *);
    typedef DWORD(WINAPI * TOLENGTH)(ULONG, UINT8 *);
    HMODULE ip = LoadLibraryA("iphlpapi");
    TOMASK mask = (TOMASK)(void *)GetProcAddress(ip, "ConvertLengthToIpv4Mask");
    TOLENGTH length = (TOLENGTH)(void *)GetProcAddress(ip, "ConvertIpv4MaskToLength");
    ULONG m = 1; UINT8 l = 99;
    DWORD e = mask(20, &m);
    say("mask 20: %lu %08lx\n", e, ntohl(m));
    e = length(m, &l); say("back: %lu %d\n", e, l);
    e = mask(33, &m); say("mask 33: %lu\n", e);
    e = length(htonl(0xFF00FF00), &l); say("holes: %lu\n", e);

    DWORD size = 0;
    e = GetIfTable(0, &size, TRUE);
    say("GetIfTable without room: %lu, %d\n", e, size > 4);
    MIB_IFTABLE *t = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, size + 4096); size += 4096;
    e = GetIfTable(t, &size, TRUE);
    int loop = 0;
    for (DWORD i = 0; i < t->dwNumEntries; i++) loop += t->table[i].dwType == IF_TYPE_SOFTWARE_LOOPBACK;
    say("GetIfTable: %lu, loopbacks %d\n", e, loop);
    size = 0;
    e = GetIpForwardTable(0, &size, TRUE);
    say("GetIpForwardTable without room: %lu\n", e);
    MIB_TCPSTATS ts; MIB_UDPSTATS us; MIB_IPSTATS is; MIB_ICMP ic;
    e = GetTcpStatistics(&ts); say("statistics: %lu", e);
    e = GetUdpStatistics(&us); say(" %lu", e);
    e = GetIpStatistics(&is); say(" %lu", e);
    e = GetIcmpStatistics(&ic); say(" %lu\n", e);

    // A listening socket is in the table of TCP.
    SOCKET s = socket(AF_INET, SOCK_STREAM, 0);
    struct sockaddr_in in = {.sin_family = AF_INET};
    in.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    int n = sizeof in;
    bind(s, (void *)&in, n); listen(s, 5); getsockname(s, (void *)&in, &n);
    size = 0; GetTcpTable2(0, &size, TRUE); size += 4096;
    MIB_TCPTABLE2 *tt = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, size);
    e = GetTcpTable2(tt, &size, TRUE);
    int found = 0;
    for (DWORD i = 0; i < tt->dwNumEntries; i++) found += (USHORT)tt->table[i].dwLocalPort == in.sin_port && tt->table[i].dwState == MIB_TCP_STATE_LISTEN && tt->table[i].dwOwningPid == GetCurrentProcessId();
    say("GetTcpTable2: %lu, ours %d\n", e, found);

    // A connection by a list and by a name.
    typedef BOOL(WINAPI * BYLIST)(SOCKET, void *, DWORD *, void *, DWORD *, void *, void *, void *);
    typedef BOOL(WINAPI * BYNAME)(SOCKET, const char *, const char *, DWORD *, void *, DWORD *, void *, void *, void *);
    BYLIST by_list = (BYLIST)(void *)GetProcAddress(GetModuleHandleA("ws2_32"), "WSAConnectByList");
    BYNAME by_name = (BYNAME)(void *)GetProcAddress(GetModuleHandleA("ws2_32"), "WSAConnectByNameA");
    struct { INT count; SOCKET_ADDRESS a[1]; } list = {1, {{(void *)&in, sizeof in}}};
    struct sockaddr_storage there; DWORD tn = sizeof there;
    SOCKET c = socket(AF_INET, SOCK_STREAM, 0);
    BOOL r = by_list(c, &list, 0, 0, &tn, &there, 0, 0);
    say("by list: %d, same port %d\n", r, ((struct sockaddr_in *)&there)->sin_port == in.sin_port);
    closesocket(c);
    c = socket(AF_INET, SOCK_STREAM, 0);
    char service[8]; wsprintfA(service, "%d", ntohs(in.sin_port));
    tn = sizeof there;
    r = by_name(c, "127.0.0.1", service, 0, 0, &tn, &there, 0, 0);
    say("by name: %d, same port %d\n", r, ((struct sockaddr_in *)&there)->sin_port == in.sin_port);
    closesocket(c); closesocket(s);
    ExitProcess(0);
}
