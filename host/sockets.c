// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// The TCP and UDP sockets that a process of the user's has open, for GetExtendedTcpTable and its kin: what the Mac's libproc
// tells of its descriptors. The runtime asks for the processes of its own container only.

#include <arpa/inet.h>
#include <errno.h>
#include <ifaddrs.h>
#include <libproc.h>
#include <net/if.h>
#include <netinet/in.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <sandbox.h>
#include <sys/proc_info.h>
#include <sys/socket.h>
#include <unistd.h>

/// One socket. Ports are in the order of the network, in the low 16 bits, and the state is one of MIB_TCP_STATE.
typedef struct { uint32_t owner, family, state, local_port, remote_port, scope; uint8_t local[16], remote[16]; } Row;

/// The Mac's states of TCP as those of Windows' tables.
static const uint32_t states[] = {
    [TSI_S_CLOSED] = 1, [TSI_S_LISTEN] = 2, [TSI_S_SYN_SENT] = 3, [TSI_S_SYN_RECEIVED] = 4, [TSI_S_ESTABLISHED] = 5, [TSI_S__CLOSE_WAIT] = 8,
    [TSI_S_FIN_WAIT_1] = 6, [TSI_S_CLOSING] = 9, [TSI_S_LAST_ACK] = 10, [TSI_S_FIN_WAIT_2] = 7, [TSI_S_TIME_WAIT] = 11,
};

/// Writes up to `most` rows for the TCP sockets of a process, or its UDP ones, and says how many.
uint64_t mast_sockets(uint64_t process, uint64_t udp, Row *rows, uint64_t most) {
    int size = proc_pidinfo((int)process, PROC_PIDLISTFDS, 0, NULL, 0);
    if (size <= 0) return 0;
    // Room for a few that open meanwhile.
    size += 32 * PROC_PIDLISTFD_SIZE;
    struct proc_fdinfo *list = malloc(size);
    if (!list) return 0;
    size = proc_pidinfo((int)process, PROC_PIDLISTFDS, 0, list, size);
    uint64_t n = 0;
    for (int i = 0; i < size / (int)PROC_PIDLISTFD_SIZE && n < most; i++) {
        struct socket_fdinfo f;
        if (list[i].proc_fdtype != PROX_FDTYPE_SOCKET) continue;
        if (proc_pidfdinfo((int)process, list[i].proc_fd, PROC_PIDFDSOCKETINFO, &f, sizeof f) < (int)sizeof f) continue;
        const struct socket_info *k = &f.psi;
        if (udp ? k->soi_kind != SOCKINFO_IN || k->soi_protocol != IPPROTO_UDP : k->soi_kind != SOCKINFO_TCP) continue;
        const struct in_sockinfo *a = udp ? &k->soi_proto.pri_in : &k->soi_proto.pri_tcp.tcpsi_ini;
        // A socket without a port is in no table.
        if (!a->insi_lport) continue;
        Row *r = &rows[n++];
        memset(r, 0, sizeof *r);
        r->local_port = (uint16_t)a->insi_lport;
        r->remote_port = (uint16_t)a->insi_fport;
        if (!udp) { int s = k->soi_proto.pri_tcp.tcpsi_state; r->state = s >= 0 && s < (int)(sizeof states / sizeof *states) ? states[s] : 1; }
        if (a->insi_vflag & INI_IPV4) {
            r->family = 2;
            memcpy(r->local, &a->insi_laddr.ina_46.i46a_addr4, 4);
            memcpy(r->remote, &a->insi_faddr.ina_46.i46a_addr4, 4);
        } else {
            r->family = 23;
            memcpy(r->local, &a->insi_laddr.ina_6, 16);
            memcpy(r->remote, &a->insi_faddr.ina_6, 16);
        }
    }
    free(list);
    return n;
}

// A program without a network, MAST_NETWORK=off: the Mac's sandbox lets it and all that it starts reach nothing but this
// Mac itself, and Windows' functions tell it that no cable is in. It is put on before any code of the program's runs, and
// nothing takes it off again.

static const char no_network[] =
    "(version 1)\n(allow default)\n(deny mach-lookup (global-name \"com.apple.dnssd.service\"))\n"
    // Before those of addresses: after them it would hold for this Mac's own too.
    "(deny network-outbound (literal \"/private/var/run/mDNSResponder\"))\n"
    "(deny network-outbound (remote ip))\n(allow network-outbound (remote ip \"localhost:*\"))\n"
    "(deny network-inbound (local ip))\n(allow network-inbound (local ip \"localhost:*\"))\n";
static int offline;

// Whether the Mac refuses a way out: nothing is sent, as connecting a datagram socket only names the other end. 192.0.2.1 is
// an address for examples, RFC 5737.
static int shut(void) {
    int s = socket(AF_INET, SOCK_DGRAM, 0);
    struct sockaddr_in a = { .sin_len = sizeof a, .sin_family = AF_INET, .sin_port = htons(9), .sin_addr.s_addr = htonl(0xC0000201) };
    int r = connect(s, (struct sockaddr *)&a, sizeof a) && errno == EPERM;
    close(s);
    return r;
}
// At the process's start: 0, or -1 if there is to be no network and it can't be kept from the program.
int64_t mast_network(void) {
    const char *wanted = getenv("MAST_NETWORK");
    if (!wanted || strcmp(wanted, "off")) return 0;
    char *why = NULL;
    // A process that another one started has its sandbox already, and can't have a second.
    if (!shut() && sandbox_init(no_network, 0, &why)) { if (why) sandbox_free_error(why); }
    offline = 1;
    return shut() ? 0 : -1;
}
int64_t mast_offline(void) { return offline; }
// getifaddrs. Without a network all but the Mac's own loopback is there and down, without addresses.
int64_t mast_interfaces(struct ifaddrs **list) {
    int r = getifaddrs(list);
    if (r || !offline) return r;
    for (struct ifaddrs *i = *list, *before = NULL; i; i = i->ifa_next) {
        int own = (i->ifa_flags & IFF_LOOPBACK) != 0;
        if (!own) i->ifa_flags &= ~(unsigned)(IFF_UP | IFF_RUNNING);
        // They are one piece of memory, which freeifaddrs frees by the first.
        if (!own && before && i->ifa_addr && i->ifa_addr->sa_family != AF_LINK) before->ifa_next = i->ifa_next; else before = i;
    }
    return 0;
}
