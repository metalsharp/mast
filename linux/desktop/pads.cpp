// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only

// The controllers of a Linux program's session. The Mac's come from ../../bridges/input/pads.mm, as for Windows programs. This has what a kernel
// and udev have of them: the events for those who opened a device, the motors, the files in /sys and /run/udev, and the messages when one
// comes or goes. ../pads.c is the other side, in the program's processes.
#include <fcntl.h>
#include <poll.h>
#include <sys/mman.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <unistd.h>
#include <algorithm>
#include <list>
#include <mutex>
#include <string>
#include <vector>
#include "../../bridges/input/pads.hpp"
#include "../../include/mbi.h"
#include "../pads.h"
extern "C" {
#include "desktop.h"
}

// What the bridge's code has of its host.
void say(mbi_log_level level, const char *format, ...) {
    if (level < MBI_LOG_WARNING) return;
    va_list list;
    va_start(list, format);
    fputs("mast: ", stderr), vfprintf(stderr, format, list), fputc('\n', stderr);
    va_end(list);
}
static mbi_host none() { mbi_host h{}; h.thread_attach = [] { return static_cast<mbi_status>(MBI_OK); }; h.thread_detach = [] {}; return h; }
static const mbi_host nothing = none();
const mbi_host *host = &nothing;
mbi_addr program_function(const char *, const char *) { return 0; }

namespace {

struct Effect { uint32_t number; uint16_t strong, weak; uint64_t from, until; };
struct Client { int socket, pad = -1; bool old = false, grabs = false, lost = false; std::vector<Effect> effects; };
struct Listener { int socket; uint32_t groups; };
std::mutex lock;                // of all here
std::list<Client> clients;
std::vector<Listener> news;
pads_state *shared;
std::string place;              // the session's folder, and /pads
uint32_t arrivals, sequence;

uint64_t now() { return clock_gettime_nsec_np(CLOCK_MONOTONIC_RAW); }

// == Files ==

void write_file(const std::string &path, const std::string &text) {
    // By another name first: who reads it finds all of it.
    std::string made = path + ".new";
    if (FILE *f = fopen(made.c_str(), "w")) { fwrite(text.data(), 1, text.size(), f); fclose(f); chmod(made.c_str(), 0644); rename(made.c_str(), path.c_str()); }
}
// The kernel's way to write bits: words of 64, the highest first, without those that are 0 before it.
std::string bits(std::initializer_list<unsigned> all) {
    std::vector<uint64_t> words(1);
    for (unsigned b : all) { if (words.size() <= b / 64) words.resize(b / 64 + 1); words[b / 64] |= 1ull << b % 64; }
    std::string text;
    for (size_t i = words.size(); i--;) { char one[24]; snprintf(one, sizeof one, "%s%llx", text.empty() ? "" : " ", words[i]); text += one; }
    return text;
}
std::string number(const char *format, auto... values) { char t[300]; snprintf(t, sizeof t, format, values...); return t; }
const char *const kinds[] = {"input", "js", "event"};
int minor_of(int kind, int pad) { return kind == 2 ? 64 + pad : pad; }

// One of its three devices, as udev tells of it.
std::string properties(int pad, int kind, char between) {
    std::string in = number("input%d", pad), own = number("%s%d", kinds[kind], pad), t;
    auto line = [&](const std::string &s) { t += s; t += between; };
    line("DEVPATH=/devices/virtual/input/" + (kind ? in + "/" + own : in));
    line("SUBSYSTEM=input");
    if (kind) line("DEVNAME=/dev/input/" + own), line("MAJOR=13"), line(number("MINOR=%d", minor_of(kind, pad)));
    else line(number("PRODUCT=%x/%x/%x/%x", PAD_BUS, PAD_VENDOR_ID, PAD_PRODUCT_ID, PAD_VERSION_ID)), line(std::string("NAME=\"") + shared->all[pad].name + "\"");
    line("ID_INPUT=1"), line("ID_INPUT_JOYSTICK=1"), line("USEC_INITIALIZED=1");
    return t;
}
void make_files(int pad) {
    const auto &p = shared->all[pad];
    std::string in = number("input%d", pad), dir = place + "/devices/" + in;
    mkdir(dir.c_str(), 0755);
    for (const char *sub : {"/id", "/capabilities"}) mkdir((dir + sub).c_str(), 0755);
    auto put = [&](const char *name, const std::string &text) { write_file(dir + "/" + name, text + "\n"); };
    std::string keys = bits({0x130, 0x131, 0x133, 0x134, 0x136, 0x137, 0x13A, 0x13B, 0x13C, 0x13D, 0x13E}), axes = bits({0, 1, 2, 3, 4, 5, 16, 17});
    std::string has = p.rumbles ? bits({0, 1, 3, 0x15}) : bits({0, 1, 3}), forces = p.rumbles ? bits({0x50, 0x51, 0x58, 0x59, 0x5A, 0x60}) : "0";
    put("name", p.name), put("phys", ""), put("uniq", ""), put("properties", "0");
    put("id/bustype", number("%04x", PAD_BUS)), put("id/vendor", number("%04x", PAD_VENDOR_ID)), put("id/product", number("%04x", PAD_PRODUCT_ID)), put("id/version", number("%04x", PAD_VERSION_ID));
    put("capabilities/ev", has), put("capabilities/key", keys), put("capabilities/abs", axes), put("capabilities/ff", forces);
    for (const char *no : {"rel", "msc", "led", "snd", "sw"}) put((std::string("capabilities/") + no).c_str(), "0");
    put("uevent", number("PRODUCT=%x/%x/%x/%x\nNAME=\"%s\"\nPROP=0\nEV=%s\nKEY=%s\nABS=%s%s%s", PAD_BUS, PAD_VENDOR_ID, PAD_PRODUCT_ID, PAD_VERSION_ID, p.name, has.c_str(), keys.c_str(), axes.c_str(),
        p.rumbles ? "\nFF=" : "", p.rumbles ? forces.c_str() : ""));
    symlink("../../../../class/input", (dir + "/subsystem").c_str());
    symlink(("../../devices/virtual/input/" + in).c_str(), (place + "/class/" + in).c_str());
    for (int kind = 1; kind < 3; kind++) {
        std::string own = number("%s%d", kinds[kind], pad), at = dir + "/" + own, id = number("13:%d", minor_of(kind, pad));
        mkdir(at.c_str(), 0755);
        write_file(at + "/dev", id + "\n");
        write_file(at + "/uevent", number("MAJOR=13\nMINOR=%d\nDEVNAME=input/%s\n", minor_of(kind, pad), own.c_str()));
        symlink("../../../../../class/input", (at + "/subsystem").c_str());
        symlink(("../../" + in).c_str(), (at + "/device").c_str());
        symlink(("../../devices/virtual/input/" + in + "/" + own).c_str(), (place + "/class/" + own).c_str());
        write_file(place + "/udev/data/c" + id, "I:1\nE:ID_INPUT=1\nE:ID_INPUT_JOYSTICK=1\n");
        // Last, since programs look here first.
        std::string device = place + "/input/" + own;
        close(open(device.c_str(), O_CREAT | O_WRONLY, 0666)), chmod(device.c_str(), 0666);
    }
    write_file(place + "/udev/data/+input:" + in, "I:1\nE:ID_INPUT=1\nE:ID_INPUT_JOYSTICK=1\n");
}
void take_files(int pad) {
    std::string in = number("input%d", pad), dir = place + "/devices/" + in;
    for (int kind = 1; kind < 3; kind++) {
        std::string own = number("%s%d", kinds[kind], pad), at = dir + "/" + own;
        for (const auto &f : {place + "/input/" + own, place + "/class/" + own, place + "/udev/data/c" + number("13:%d", minor_of(kind, pad)), at + "/dev", at + "/uevent", at + "/subsystem", at + "/device"}) unlink(f.c_str());
        rmdir(at.c_str());
    }
    unlink((place + "/class/" + in).c_str()), unlink((place + "/udev/data/+input:" + in).c_str());
    for (const char *f : {"name", "phys", "uniq", "properties", "uevent", "subsystem", "id/bustype", "id/vendor", "id/product", "id/version", "capabilities/ev", "capabilities/key", "capabilities/abs",
        "capabilities/ff", "capabilities/rel", "capabilities/msc", "capabilities/led", "capabilities/snd", "capabilities/sw"}) unlink((dir + "/" + f).c_str());
    rmdir((dir + "/id").c_str()), rmdir((dir + "/capabilities").c_str()), rmdir(dir.c_str());
}

// == Messages of the kernel's and of udev's ==

void tell_news(int pad, const char *action) {
    for (int k = 0; k < 3; k++) {
        int kind = *action == 'a' ? k : 2 - k;
        std::string all = std::string("ACTION=") + action + '\0' + properties(pad, kind, '\0') + number("SEQNUM=%u", ++sequence) + '\0';
        // The kernel's begins with what happened where, and udev's with a head: a mark, sizes and places in the order of the machine, and hashes for filters.
        std::string kernel = std::string(action) + "@/devices/virtual/input/" + number(kind ? "input%d/%s%d" : "input%d", pad, kinds[kind], pad) + '\0' + all;
        uint32_t head[8] = {htonl(0xFEEDCAFE), 40, 40, static_cast<uint32_t>(all.size())};
        std::string udev = std::string("libudev\0", 8) + std::string(reinterpret_cast<char *>(head), 32) + all;
        std::erase_if(news, [&](const Listener &l) {
            const std::string &m = l.groups & 2 ? udev : kernel;
            if (send(l.socket, m.data(), m.size(), MSG_DONTWAIT) >= 0 || errno == ENOBUFS || errno == EAGAIN) return false;
            close(l.socket);        // nobody listens any more
            return true;
        });
    }
}

// == Events ==

void send_to(Client &c, const std::vector<pads_event> &all) {
    int unread = 0;
    socklen_t size = sizeof unread;
    getsockopt(c.socket, SOL_SOCKET, SO_NWRITE, &unread, &size);
    // A program that doesn't read loses them, and hears of it.
    if (unread > (c.lost ? 512 : 4096)) { c.lost = true; return; }
    if (c.lost && !c.old) { pads_event drop[2] = {{now(), 0, 3, 0}, {now(), 0, 0, 0}}; send(c.socket, drop, sizeof drop, MSG_DONTWAIT); }
    c.lost = false;
    send(c.socket, all.data(), all.size() * sizeof all[0], MSG_DONTWAIT);
}
// The older interface's values: each axis from -32767 to 32767.
int32_t old_value(int axis, int32_t v) { return axis > 5 ? v * 32767 : axis == 2 || axis == 5 ? v * 65534 / 255 - 32767 : std::max(v, -32767); }
void fill(const pads::State &s, uint32_t &keys, int32_t *axes) {
    static const uint16_t order[PAD_KEYS] = {pads::A, pads::B, pads::X, pads::Y, pads::LEFT_SHOULDER, pads::RIGHT_SHOULDER, pads::BACK, pads::START, pads::GUIDE, pads::LEFT_STICK, pads::RIGHT_STICK};
    keys = 0;
    for (int i = 0; i < PAD_KEYS; i++) if (s.buttons & order[i]) keys |= 1u << i;
    // Down is positive on Linux.
    auto down = [](int v) { return v == -32768 ? 32767 : -v; };
    auto is = [&](uint16_t b) { return (s.buttons & b) != 0; };
    const int32_t all[] = {s.lx, down(s.ly), s.left, s.rx, down(s.ry), s.right, is(pads::RIGHT) - is(pads::LEFT), is(pads::DOWN) - is(pads::UP)};
    std::copy(all, all + PAD_AXES, axes);
}
void changed(uint32_t place_of, bool there, const pads::State &s) {
    std::lock_guard g(lock);
    int pad = static_cast<int>(place_of);
    auto &p = shared->all[pad];
    if (!there) {
        if (!p.there) return;
        __atomic_store_n(&p.there, 0, __ATOMIC_RELEASE);
        // Its device ends for those who have it.
        for (auto &c : clients) if (c.pad == pad) shutdown(c.socket, SHUT_RDWR), c.effects.clear();
        take_files(pad);
        tell_news(pad, "remove");
        return;
    }
    if (!p.there) {
        pads::Info info;
        if (!pads::info(place_of, info)) return;
        memset(p.name, 0, sizeof p.name);
        size_t n = 0;
        for (char c : info.name) if (n < sizeof p.name - 1 && c != '"' && c != '\n') p.name[n++] = c;
        p.rumbles = info.rumbles, p.number = ++arrivals;
        fill(s, p.keys, p.axes);
        __atomic_store_n(&p.there, 1, __ATOMIC_RELEASE);
        make_files(pad);
        tell_news(pad, "add");
        return;
    }
    uint32_t keys;
    int32_t axes[PAD_AXES];
    fill(s, keys, axes);
    std::vector<pads_event> all, old;
    uint64_t time = now();
    for (int i = 0; i < PAD_KEYS; i++) if ((keys ^ p.keys) >> i & 1) all.push_back({time, 1, pad_keys[i], static_cast<int32_t>(keys >> i & 1)}), old.push_back({time, 1, static_cast<uint16_t>(i), static_cast<int32_t>(keys >> i & 1)});
    for (int i = 0; i < PAD_AXES; i++) if (axes[i] != p.axes[i]) all.push_back({time, 3, pad_axes[i], axes[i]}), old.push_back({time, 2, static_cast<uint16_t>(i), old_value(i, axes[i])});
    if (all.empty()) return;
    all.push_back({time, 0, 0, 0});
    p.keys = keys;
    std::copy(axes, axes + PAD_AXES, p.axes);
    bool grabbed = std::ranges::any_of(clients, [&](const Client &c) { return c.pad == pad && c.grabs; });
    for (auto &c : clients) if (c.pad == pad && (!grabbed || c.grabs)) send_to(c, c.old ? old : all);
}

// The motors turn as strongly as all effects together that play now. When that changes next, or 0.
uint64_t motors() {
    uint64_t next = 0, time = now();
    for (int pad = 0; pad < PADS; pad++) {
        uint32_t strong = 0, weak = 0;
        for (auto &c : clients) if (c.pad == pad) {
            std::erase_if(c.effects, [&](const Effect &e) { return e.until && e.until <= time; });
            for (const auto &e : c.effects) {
                uint64_t change = e.from > time ? e.from : e.until;
                if (e.from <= time) strong += e.strong, weak += e.weak;
                if (change && (!next || change < next)) next = change;
            }
        }
        if (shared->all[pad].there) pads::rumble(static_cast<uint32_t>(pad), static_cast<uint16_t>(std::min(strong, 0xFFFFu)), static_cast<uint16_t>(std::min(weak, 0xFFFFu)));
    }
    return next;
}

// == Clients ==

void begin() {
    static bool begun;
    if (begun) return;
    begun = true;
    int f = open((place + "/state").c_str(), O_CREAT | O_RDWR | O_CLOEXEC, 0600);
    ftruncate(f, sizeof(pads_state));
    shared = static_cast<pads_state *>(mmap(nullptr, sizeof(pads_state), PROT_READ | PROT_WRITE, MAP_SHARED, f, 0));
    close(f);
    mkdir((place + "/udev/data").c_str(), 0755);
    write_file(place + "/udev/control", "");        // by this programs know that udev is there
    pads::listen(changed);
    // Those that were there before.
    for (uint32_t i = 0; i < PADS; i++) { pads::State s; if (pads::state(i, s)) changed(i, true, s); }
}
bool ask(Client &c, const pads_ask &a, int with) {
    char yes = 1;
    switch (a.what) {
    case PADS_LOOK: return send(c.socket, &yes, 1, 0) == 1;
    case PADS_EVENTS: case PADS_JOYSTICK: {
        std::lock_guard g(lock);
        if (a.a >= PADS || !shared->all[a.a].there) return false;
        const auto &p = shared->all[a.a];
        c.old = a.what == PADS_JOYSTICK;
        if (send(c.socket, &yes, 1, 0) != 1) return false;
        c.pad = static_cast<int>(a.a);
        if (!c.old) return true;
        // It begins with how everything is.
        std::vector<pads_event> all;
        for (int i = 0; i < PAD_KEYS; i++) all.push_back({now(), 0x81, static_cast<uint16_t>(i), static_cast<int32_t>(p.keys >> i & 1)});
        for (int i = 0; i < PAD_AXES; i++) all.push_back({now(), 0x82, static_cast<uint16_t>(i), old_value(i, p.axes[i])});
        send_to(c, all);
        return true;
    }
    case PADS_NEWS: {
        std::lock_guard g(lock);
        if (with < 0) return false;
        news.push_back({with, a.a});
        return send(c.socket, &yes, 1, 0) == 1;
    }
    case PADS_PLAY: {
        std::lock_guard g(lock);
        std::erase_if(c.effects, [&](const Effect &e) { return e.number == a.a; });
        uint64_t from = now() + a.delay * 1000000ull;
        if (a.strong | a.weak && c.effects.size() < 16) c.effects.push_back({a.a, static_cast<uint16_t>(a.strong), static_cast<uint16_t>(a.weak), from, a.length ? from + a.length * 1000000ull : 0});
        return true;
    }
    case PADS_GRAB: { std::lock_guard g(lock); c.grabs = a.a; return true; }
    }
    return false;
}

} // namespace

void pads_main(int listener, const char *folder) {
    pthread_setname_np("pads");
    place = std::string(folder) + "/pads";
    begin();
    fcntl(listener, F_SETFL, O_NONBLOCK);
    for (;;) {
        std::vector<pollfd> all{{listener, POLLIN, 0}};
        uint64_t next;
        {
            std::lock_guard g(lock);
            next = motors();
            for (auto &c : clients) all.push_back({c.socket, POLLIN, 0});
        }
        uint64_t time = now();
        int wait = !next ? -1 : next <= time ? 0 : static_cast<int>((next - time) / 1000000 + 1);
        if (poll(all.data(), static_cast<nfds_t>(all.size()), wait) <= 0) continue;
        // Only this thread adds to the list and takes from it.
        size_t i = 1;
        for (auto c = clients.begin(); i < all.size(); i++) {
            auto it = c++;
            if (!all[i].revents) continue;
            pads_ask a;
            char room[CMSG_SPACE(sizeof(int))];
            iovec part{&a, sizeof a};
            msghdr m{};
            m.msg_iov = &part, m.msg_iovlen = 1, m.msg_control = room, m.msg_controllen = sizeof room;
            ssize_t n = recvmsg(it->socket, &m, MSG_DONTWAIT);
            if (n < 0 && (errno == EAGAIN || errno == EINTR)) continue;
            int with = -1;
            if (n > 0) for (cmsghdr *h = CMSG_FIRSTHDR(&m); h; h = CMSG_NXTHDR(&m, h)) if (h->cmsg_type == SCM_RIGHTS) memcpy(&with, CMSG_DATA(h), sizeof with);
            if (n == sizeof a && ask(*it, a, with)) continue;
            std::lock_guard g(lock);
            close(it->socket);
            clients.erase(it);
        }
        if (all[0].revents) for (int s; (s = accept(listener, nullptr, nullptr)) >= 0;) {
            fcntl(s, F_SETFD, FD_CLOEXEC), fcntl(s, F_SETFL, 0);
            setsockopt(s, SOL_SOCKET, SO_NOSIGPIPE, &(const int &)1, sizeof(int));
            int room = 65536;
            setsockopt(s, SOL_SOCKET, SO_SNDBUF, &room, sizeof room);
            std::lock_guard g(lock);
            clients.push_back({s});
        }
    }
}
