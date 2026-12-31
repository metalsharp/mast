// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only

// Controllers as Linux programs see them: /dev/input/eventN and the older /dev/input/jsN, by the kernel's documentation of its input devices
// (Documentation/input) and the headers for programs. Which there are and what they do comes from mast-desktop, see pads.h. An opened device is
// a socket to that, so waiting for it, fork and passing it on work as with any other.
#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/socket.h>
#include <sys/uio.h>
#include <sys/un.h>
#include <time.h>
#include <unistd.h>
#include "linux.h"
#include "pads.h"
#include "fd.h"
#include "vfs.h"
#include "net.h"
#include "lkd_internal.h"

static const struct pads_state *state;
static char folder[1024];

static int all_of(int s, void *to, size_t size) {
    for (size_t at = 0; at < size;) {
        ssize_t n = read(s, (char *)to + at, size - at);
        if (n < 0 && errno == EINTR) continue;
        if (n <= 0) return 0;
        at += (size_t)n;
    }
    return 1;
}
// A socket to mast-desktop that has said yes, or -1. `with` goes along, or is -1.
static int ask(struct pads_ask what, int with) {
    struct sockaddr_un a = {.sun_family = AF_UNIX};
    if ((size_t)snprintf(a.sun_path, sizeof a.sun_path, "%s/socket", folder) >= sizeof a.sun_path) return -1;
    int s = socket(AF_UNIX, SOCK_STREAM, 0);
    if (s < 0) return -1;
    fcntl(s, F_SETFD, FD_CLOEXEC);
    setsockopt(s, SOL_SOCKET, SO_NOSIGPIPE, &(int){1}, sizeof(int));
    setsockopt(s, SOL_SOCKET, SO_RCVTIMEO, &(struct timeval){3, 0}, sizeof(struct timeval));
    struct iovec part = {&what, sizeof what};
    char room[CMSG_SPACE(sizeof(int))] = {0};
    struct msghdr m = {.msg_iov = &part, .msg_iovlen = 1};
    if (with >= 0) {
        m.msg_control = room, m.msg_controllen = sizeof room;
        struct cmsghdr *c = CMSG_FIRSTHDR(&m);
        c->cmsg_level = SOL_SOCKET, c->cmsg_type = SCM_RIGHTS, c->cmsg_len = CMSG_LEN(sizeof(int));
        memcpy(CMSG_DATA(c), &with, sizeof with);
    }
    char yes = 0;
    if (connect(s, (struct sockaddr *)&a, sizeof a) || sendmsg(s, &m, 0) != sizeof what || !all_of(s, &yes, 1) || !yes) { close(s); return -1; }
    return s;
}
// A program looks where Linux has controllers. The first time in a session the Mac is asked for them, and a program that looks only once has to
// find them all, so it waits that long.
static void used(void) {
    static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
    static int done;
    if (__atomic_load_n(&done, __ATOMIC_ACQUIRE)) return;
    pthread_mutex_lock(&lock);
    if (!done) {
        int s = ask((struct pads_ask){PADS_LOOK}, -1), f = -1;
        char path[1100];
        snprintf(path, sizeof path, "%s/state", folder);
        if (s >= 0 && (f = open(path, O_RDONLY | O_CLOEXEC)) >= 0) {
            void *at = mmap(NULL, sizeof(struct pads_state), PROT_READ, MAP_SHARED, f, 0);
            if (at != MAP_FAILED) state = at;
            close(f);
        }
        if (s >= 0) close(s);
        __atomic_store_n(&done, 1, __ATOMIC_RELEASE);
    }
    pthread_mutex_unlock(&lock);
}

// == An opened device ==

struct effect { uint16_t strong, weak, length, delay; int used; };
struct opened { int pad, old; uint32_t number; _Atomic int clock; uint16_t gain; struct effect effects[16]; };

static const struct pad *pad_of(const struct opened *p) {
    const struct pad *it = &state->all[p->pad];
    return it->there && it->number == p->number ? it : NULL;
}
static int64_t pad_read(lkd_task *t, lkd_fdobj *o, uint64_t to, uint64_t count, const int64_t *offset) {
    struct opened *p = o->priv;
    size_t size = p->old ? 8 : 24, most = count / size;
    struct pads_event e[64];
    if (!most) return count ? -LX_EINVAL : 0;
    if (most > 64) most = 64;
    ssize_t n;
    while ((n = recv(o->host_fd, e, most * sizeof *e, MSG_DONTWAIT)) < 0) {
        if (errno == EINTR) continue;
        if (errno != EAGAIN) return -LX_ENODEV;
        if (atomic_load(&o->status_flags) & LX_O_NONBLOCK) return -LX_EAGAIN;
        int r = lkd_block_wait_fd(t, o->host_fd, POLLIN, -1);
        if (r < 0) return r;
    }
    if (!n) return -LX_ENODEV;
    n /= (ssize_t)sizeof *e;
    uint8_t out[64 * 24] = {0};
    int64_t more = atomic_load(&p->clock) ? 0 : (int64_t)clock_gettime_nsec_np(CLOCK_REALTIME) - lkd_host_mono_ns();
    for (ssize_t i = 0; i < n; i++) {
        uint64_t time = e[i].time + (uint64_t)more;
        uint8_t *at = out + (size_t)i * size;
        if (p->old) {
            uint32_t ms = (uint32_t)(e[i].time / 1000000);
            int16_t value = (int16_t)e[i].value;
            memcpy(at, &ms, 4), memcpy(at + 4, &value, 2), at[6] = (uint8_t)e[i].type, at[7] = (uint8_t)e[i].code;
        } else {
            uint64_t when[2] = {time / 1000000000, time % 1000000000 / 1000};
            memcpy(at, when, 16), memcpy(at + 16, &e[i].type, 2), memcpy(at + 18, &e[i].code, 2), memcpy(at + 20, &e[i].value, 4);
        }
    }
    return lkd_user_write(to, out, (size_t)n * size) < 0 ? -LX_EFAULT : n * (ssize_t)size;
}
static void tell(lkd_fdobj *o, struct pads_ask what) { (void)!send(o->host_fd, &what, sizeof what, MSG_DONTWAIT); }
static int64_t pad_write(lkd_task *t, lkd_fdobj *o, uint64_t from, uint64_t count, const int64_t *offset) {
    struct opened *p = o->priv;
    if (p->old || count < 24) return -LX_EINVAL;
    if (!pad_of(p)) return -LX_ENODEV;
    uint64_t done = 0;
    for (; done + 24 <= count; done += 24) {
        struct { uint64_t time[2]; uint16_t type, code; int32_t value; } e;
        if (lkd_user_read(from + done, &e, sizeof e) < 0) return done ? (int64_t)done : -LX_EFAULT;
        if (e.type != 0x15) continue;                                                       // EV_FF
        if (e.code == 0x60) { p->gain = e.value < 0 ? 0 : e.value > 0xFFFF ? 0xFFFF : (uint16_t)e.value; continue; }
        if (e.code >= 16 || !p->effects[e.code].used) continue;
        struct effect *f = &p->effects[e.code];
        struct pads_ask play = {PADS_PLAY, e.code, .delay = f->delay};
        // So often in a row.
        if (e.value > 0) play.strong = f->strong * (uint32_t)p->gain / 0xFFFF, play.weak = f->weak * (uint32_t)p->gain / 0xFFFF, play.length = f->length * (uint32_t)(e.value > 1000 ? 1000 : e.value);
        tell(o, play);
    }
    return (int64_t)done;
}
static uint32_t pad_poll(lkd_fdobj *o, uint32_t want) {
    struct pollfd p = {o->host_fd, POLLIN, 0};
    poll(&p, 1, 0);
    uint32_t is = LX_POLLOUT;
    if (p.revents & POLLIN) is |= LX_POLLIN | LX_POLLRDNORM;
    if (p.revents & (POLLHUP | POLLERR) || !pad_of(o->priv)) is |= LX_POLLHUP | LX_POLLERR;
    return is;
}

static void bit(uint8_t *bits, unsigned n) { bits[n / 8] |= (uint8_t)(1u << n % 8); }
// So much of it as the program has room for.
static int64_t give(uint64_t to, const void *from, size_t size, size_t room) {
    if (size > room) size = room;
    return lkd_user_write(to, from, size) < 0 ? -LX_EFAULT : (int64_t)size;
}
static int64_t old_ioctl(const struct pad *it, uint32_t command, uint64_t to) {
    size_t room = command >> 16 & 0x3FFF;
    switch (command & 0xFF) {
    case 0x01: return give(to, &(uint32_t){0x020100}, 4, 4) < 0 ? -LX_EFAULT : 0;           // JSIOCGVERSION
    case 0x11: return give(to, &(uint8_t){PAD_AXES}, 1, 1) < 0 ? -LX_EFAULT : 0;
    case 0x12: return give(to, &(uint8_t){PAD_KEYS}, 1, 1) < 0 ? -LX_EFAULT : 0;
    case 0x13: return give(to, it->name, strlen(it->name) + 1, room);
    case 0x21: return 0;                                                                    // its values are right as they are
    case 0x22: { uint8_t none[36 * PAD_AXES] = {0}; return give(to, none, sizeof none, sizeof none) < 0 ? -LX_EFAULT : 0; }
    case 0x32: { uint8_t map[64] = {0}; for (int i = 0; i < PAD_AXES; i++) map[i] = (uint8_t)pad_axes[i]; return give(to, map, sizeof map, room); }
    case 0x34: { uint16_t map[512] = {0}; for (int i = 0; i < PAD_KEYS; i++) map[i] = pad_keys[i]; return give(to, map, sizeof map, room); }
    }
    return -LX_EINVAL;
}
static int64_t pad_ioctl(lkd_task *t, lkd_fdobj *o, uint32_t command, uint64_t to) {
    struct opened *p = o->priv;
    const struct pad *it = pad_of(p);
    size_t room = command >> 16 & 0x3FFF;
    uint32_t n = command & 0xFF;
    if (!it) return -LX_ENODEV;
    if ((command >> 8 & 0xFF) == 'j' && p->old) return old_ioctl(it, command, to);
    if ((command >> 8 & 0xFF) != 'E' || p->old) return -LX_EINVAL;
    uint8_t bits[96] = {0};
    if (n >= 0x40 && n < 0x80) {                                                            // EVIOCGABS
        for (int i = 0; i < PAD_AXES; i++) if (pad_axes[i] == n - 0x40) {
            int stick = i < 6 && i != 2 && i != 5;
            int32_t about[6] = {it->axes[i], pad_low(i), pad_high(i), stick ? 16 : 0, stick ? 128 : 0, 0};
            return give(to, about, sizeof about, room) < 0 ? -LX_EFAULT : 0;
        }
        return give(to, bits, 24, room) < 0 ? -LX_EFAULT : 0;
    }
    if (n >= 0xC0) return 0;                                                                // EVIOCSABS
    if (n >= 0x20 && n < 0x40) {                                                            // EVIOCGBIT
        size_t size = 8;
        switch (n - 0x20) {
        case 0: bit(bits, 0), bit(bits, 1), bit(bits, 3); if (it->rumbles) bit(bits, 0x15); break;
        case 1: size = 96; for (int i = 0; i < PAD_KEYS; i++) bit(bits, pad_keys[i]); break;
        case 3: for (int i = 0; i < PAD_AXES; i++) bit(bits, pad_axes[i]); break;
        case 0x15: size = 16; if (it->rumbles) for (int i = 0; i < 6; i++) bit(bits, (unsigned[]){0x50, 0x51, 0x58, 0x59, 0x5A, 0x60}[i]); break;
        }
        return give(to, bits, size, room);
    }
    switch (n) {
    case 0x01: return give(to, &(uint32_t){0x010001}, 4, 4) < 0 ? -LX_EFAULT : 0;
    case 0x02: return give(to, (uint16_t[]){PAD_BUS, PAD_VENDOR_ID, PAD_PRODUCT_ID, PAD_VERSION_ID}, 8, 8) < 0 ? -LX_EFAULT : 0;
    case 0x06: return give(to, it->name, strlen(it->name) + 1, room);
    case 0x07: case 0x08: return -LX_ENOENT;                                                // neither a place nor a serial number
    case 0x09: return give(to, bits, 8, room);
    case 0x18: for (int i = 0; i < PAD_KEYS; i++) if (it->keys >> i & 1) bit(bits, pad_keys[i]); return give(to, bits, 96, room);
    case 0x19: case 0x1A: case 0x1B: return give(to, bits, 8, room);
    case 0x80: {                                                                            // EVIOCSFF
        struct { uint16_t type; int16_t id; uint16_t direction, button, interval, length, delay, pad; union { uint16_t rumble[2]; struct { uint16_t wave, period; int16_t magnitude; } periodic; }; } f;
        if (!it->rumbles) return -LX_ENOSYS;
        if (lkd_user_read(to, &f, sizeof f) < 0) return -LX_EFAULT;
        if (f.type != 0x50 && f.type != 0x51) return -LX_EINVAL;
        int id = f.id;
        if (id < 0) for (id = 0; id < 16 && p->effects[id].used; id++) {}
        else if (id >= 16 || !p->effects[id].used) return -LX_EINVAL;
        if (id >= 16) return -LX_ENOSPC;
        // The motors know no waves: a periodic effect turns both as strongly as it is high.
        uint16_t high = f.type == 0x51 ? (uint16_t)(abs(f.periodic.magnitude) > 0x7FFF ? 0xFFFF : abs(f.periodic.magnitude) * 2) : 0;
        p->effects[id] = (struct effect){f.type == 0x50 ? f.rumble[0] : high, f.type == 0x50 ? f.rumble[1] : high, f.length, f.delay, 1};
        return lkd_user_write(to + 2, &(int16_t){(int16_t)id}, 2) < 0 ? -LX_EFAULT : 0;
    }
    case 0x81:                                                                              // EVIOCRMFF
        if (to >= 16 || !p->effects[to].used) return -LX_EINVAL;
        p->effects[to].used = 0;
        tell(o, (struct pads_ask){PADS_PLAY, (uint32_t)to});
        return 0;
    case 0x84: return give(to, &(uint32_t){it->rumbles ? 16 : 0}, 4, 4) < 0 ? -LX_EFAULT : 0;
    case 0x90: tell(o, (struct pads_ask){PADS_GRAB, to != 0}); return 0;
    case 0xA0: {                                                                            // EVIOCSCLOCKID
        int32_t clock;
        if (lkd_user_read(to, &clock, 4) < 0) return -LX_EFAULT;
        if (clock != 0 && clock != 1 && clock != 7) return -LX_EINVAL;
        atomic_store(&p->clock, clock);
        return 0;
    }
    }
    return -LX_EINVAL;
}
static uint64_t number_of(int pad, int old) { return 13 << 8 | (uint64_t)(old ? pad : 64 + pad); }
static int pad_fstat(lkd_task *t, lkd_fdobj *o, struct lx_stat *out) {
    const struct opened *p = o->priv;
    if (!lkd_vfs_stat(t, LX_AT_FDCWD, o->gpath, 0, out)) return 0;
    memset(out, 0, sizeof *out);
    out->st_mode = LX_S_IFCHR | 0666, out->st_nlink = 1, out->st_rdev = number_of(p->pad, p->old);
    return 0;
}
static void pad_release(lkd_fdobj *o) { free(o->priv); o->priv = NULL; }
static const lkd_fd_ops pad_ops = {.name = "input", .read = pad_read, .write = pad_write, .ioctl = pad_ioctl, .poll = pad_poll, .fstat = pad_fstat, .release = pad_release};

// == Its place ==

static int named(const char *name, int *old) {
    *old = !strncmp(name, "js", 2);
    const char *n = name + (*old ? 2 : 5);
    return (*old || !strncmp(name, "event", 5)) && *n >= '0' && *n < '0' + PADS && !n[1] ? *n - '0' : -1;
}
static int is_device(const char *name, uint64_t *device) {
    int old, pad = named(name, &old);
    if (pad >= 0) *device = number_of(pad, old);
    return pad >= 0;
}
static int pad_open(lkd_task *t, const char *name, uint32_t flags, lkd_fdobj **out) {
    int old, pad = named(name, &old);
    if (pad < 0 || !state || !state->all[pad].there) return -LX_ENODEV;
    uint32_t number = state->all[pad].number;
    int s = ask((struct pads_ask){old ? PADS_JOYSTICK : PADS_EVENTS, (uint32_t)pad}, -1);
    if (s < 0) return -LX_ENODEV;
    struct opened *p = calloc(1, sizeof *p);
    if (!p) { close(s); return -LX_ENOMEM; }
    p->pad = pad, p->old = old, p->number = number, p->gain = 0xFFFF;
    lkd_fdobj *o = lkd_fdobj_new(LKD_FD_DEV, &pad_ops, s, (flags & (LX_O_ACCMODE | LX_O_NONBLOCK)) | LX_O_LARGEFILE, p);
    if (!o) { free(p), close(s); return -LX_ENOMEM; }
    char path[40];
    snprintf(path, sizeof path, "/dev/input/%s", name);
    o->gpath = strdup(path);
    *out = o;
    return 0;
}
static void news(int s, uint32_t groups) {
    used();
    int answer = ask((struct pads_ask){PADS_NEWS, groups}, s);
    if (answer >= 0) close(answer);
    close(s);
}

void pads_begin(void) {
    const char *x11 = getenv("MAST_LINUX_DESKTOP"), *end = x11 ? strstr(x11, "/x11/X0") : NULL;
    if (!end || (size_t)snprintf(folder, sizeof folder, "%.*s/pads", (int)(end - x11), x11) >= sizeof folder) return;
    static const struct lkd_bind_hooks devices = {"devtmpfs", 0, used, is_device, pad_open}, files = {"sysfs", 0, used}, run = {"tmpfs", 0, used};
    lkd_vfs_bind_hooks("/dev/input", &devices);
    lkd_vfs_bind_hooks("/sys/class/input", &files);
    lkd_vfs_bind_hooks("/sys/devices/virtual/input", &files);
    lkd_vfs_bind_hooks("/run/udev", &run);
    lkd_net_set_uevents(news);
}
