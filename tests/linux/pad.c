// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only

// pad FILE [udev|sdl]: controllers as Linux programs find them. FILE takes the place of the Mac's, see bridges/input/pads.mm, and is this program's to
// change. It looks at /dev/input, /sys, the older interface and the motors, with `udev` at what libudev says, and with
// `sdl` at what SDL 3 makes of it.
#include <dirent.h>
#include <dlfcn.h>
#include <errno.h>
#include <fcntl.h>
#include <linux/input.h>
#include <linux/joystick.h>
#include <poll.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/inotify.h>
#include <sys/ioctl.h>
#include <sys/stat.h>
#include <sys/sysmacros.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>
#ifndef input_event_sec
#define input_event_sec time.tv_sec
#endif

static int bad;
static const char *file;
static int check(const char *what, int good) { printf("%s %s\n", good ? "ok " : "BAD", what); fflush(stdout); bad |= !good; return good; }
static void pads(const char *text) {
    char made[300];
    snprintf(made, sizeof made, "%s.new", file);
    FILE *f = fopen(made, "w");
    fputs(text, f);
    fclose(f);
    rename(made, file);
}
static int ready(int f, int ms) { struct pollfd p = {f, POLLIN, 0}; return poll(&p, 1, ms) == 1 ? p.revents : 0; }
static int has(const uint8_t *bits, int n) { return bits[n / 8] >> n % 8 & 1; }
// Whether this change comes, with an end of its report after it.
static int comes(int f, int type, int code, int value) {
    struct input_event e[16];
    int seen = 0;
    while (ready(f, 2000) & POLLIN) {
        ssize_t n = read(f, e, sizeof e);
        for (int i = 0; i < n / (ssize_t)sizeof *e; i++) {
            if (e[i].type == type && e[i].code == code && e[i].value == value) seen = 1;
            if (seen && e[i].type == EV_SYN && !e[i].code) return 1;
        }
        if (n <= 0) return 0;
    }
    return 0;
}
static int text_is(const char *path, const char *text) {
    char t[300] = {0};
    int f = open(path, O_RDONLY);
    if (f < 0 || read(f, t, sizeof t - 1) < 0) return 0;
    close(f);
    t[strcspn(t, "\n")] = 0;
    return !strcmp(t, text);
}
static int motors(const char *want) {
    char path[300], line[100], last[100];
    snprintf(path, sizeof path, "%s.motors", file);
    for (int i = 0; i < 100; i++) {
        FILE *f = fopen(path, "r");
        *last = 0;
        while (f && fgets(line, sizeof line, f)) strcpy(last, line);
        if (f) fclose(f);
        if (!strncmp(last, want, strlen(want))) return 1;
        usleep(20000);
    }
    printf("the motors are at %s", last);
    return 0;
}

static void *u;
static void *from(const char *name) { void *f = dlsym(u, name); if (!f) { puts(dlerror()); exit(1); } return f; }
#define U(name, result, ...) ((result (*)(__VA_ARGS__))from("udev_" name))
static int test_udev(void) {
    if (!(u = dlopen("libudev.so.1", RTLD_NOW))) { puts("left out: no libudev"); return 0; }
    void *udev = U("new", void *, void)();
    void *monitor = U("monitor_new_from_netlink", void *, void *, const char *)(udev, "udev");
    check("a monitor", monitor && U("monitor_filter_add_match_subsystem_devtype", int, void *, const char *, const char *)(monitor, "input", NULL) >= 0 && U("monitor_enable_receiving", int, void *)(monitor) >= 0);
    void *all = U("enumerate_new", void *, void *)(udev);
    U("enumerate_add_match_subsystem", int, void *, const char *)(all, "input");
    U("enumerate_scan_devices", int, void *)(all);
    int found = 0;
    for (void *e = U("enumerate_get_list_entry", void *, void *)(all); e; e = U("list_entry_get_next", void *, void *)(e)) {
        void *d = U("device_new_from_syspath", void *, void *, const char *)(udev, U("list_entry_get_name", const char *, void *)(e));
        const char *node = d ? U("device_get_devnode", const char *, void *)(d) : NULL, *is = d ? U("device_get_property_value", const char *, void *, const char *)(d, "ID_INPUT_JOYSTICK") : NULL;
        void *parent = d ? U("device_get_parent_with_subsystem_devtype", void *, void *, const char *, const char *)(d, "input", NULL) : NULL;
        const char *vendor = parent ? U("device_get_sysattr_value", const char *, void *, const char *)(parent, "id/vendor") : NULL;
        if (node && !strcmp(node, "/dev/input/event0")) found = is && !strcmp(is, "1") && vendor && !strcmp(vendor, "045e") && U("device_get_is_initialized", int, void *)(d) == 1;
    }
    check("udev knows it", found);
    int f = U("monitor_get_fd", int, void *)(monitor);
    int added = 0, removed = 0;
    for (int turn = 0; turn < 2; turn++) {
        pads(turn ? "0 0 0 0 0 0 0 0\n" : "0 0 0 0 0 0 0 0\n1 0 0 0 0 0 0 0\n");
        while (ready(f, 1500)) {
            void *d = U("monitor_receive_device", void *, void *)(monitor);
            const char *node = d ? U("device_get_devnode", const char *, void *)(d) : NULL, *action = d ? U("device_get_action", const char *, void *)(d) : NULL, *is = d ? U("device_get_property_value", const char *, void *, const char *)(d, "ID_INPUT_JOYSTICK") : NULL;
            if (!node || !action || strcmp(node, "/dev/input/event1")) continue;
            added |= !strcmp(action, "add") && is, removed |= !strcmp(action, "remove");
            if (turn ? removed : added) break;
        }
    }
    check("udev tells of a new one", added);
    check("udev tells that it is gone", removed);
    return bad;
}

#define S(name, result, ...) ((result (*)(__VA_ARGS__))from("SDL_" name))
static int until(void *pad, int button, int axis, int value) {
    for (int i = 0; i < 200; i++, usleep(10000)) {
        S("UpdateGamepads", void, void)();
        if (button >= 0 ? S("GetGamepadButton", _Bool, void *, int)(pad, button) == value : S("GetGamepadAxis", int16_t, void *, int)(pad, axis) == value) return 1;
    }
    return 0;
}
static int test_sdl(void) {
    if (!(u = dlopen("libSDL3.so.0", RTLD_NOW))) { puts("left out: no SDL 3"); return 0; }
    S("SetHint", _Bool, const char *, const char *)("SDL_JOYSTICK_ALLOW_BACKGROUND_EVENTS", "1");
    if (!check("SDL begins", S("Init", _Bool, uint32_t)(0x2200))) return 1;     // SDL_INIT_JOYSTICK, SDL_INIT_GAMEPAD
    int n = 0;
    uint32_t *all = S("GetGamepads", uint32_t *, int *)(&n);
    void *pad = n == 1 ? S("OpenGamepad", void *, uint32_t)(all[0]) : NULL;
    if (!check("a gamepad", pad != NULL)) return 1;
    check("whose controls it knows", S("GetGamepadVendor", uint16_t, void *)(pad) == 0x45E && S("GetGamepadProduct", uint16_t, void *)(pad) == 0x28E);
    pads("0 1000 0 0 0 0 0 0\n");
    check("SDL's button A", until(pad, 0, 0, 1));
    pads("0 2 255 0 0 32767 0 0\n");
    check("SDL's cross, down", until(pad, 12, 0, 1));
    check("SDL's stick, up", until(pad, -1, 1, -32768) || until(pad, -1, 1, -32767));
    check("SDL's trigger", until(pad, -1, 4, 32767));
    check("SDL's motors", S("RumbleGamepad", _Bool, void *, uint16_t, uint16_t, uint32_t)(pad, 0xFFFF, 0, 5000) && motors("0 65535 0"));
    pads("0 0 0 0 0 0 0 0\n1 0 0 0 0 0 0 0\n");
    for (int i = 0; i < 200 && n != 2; i++, usleep(10000)) S("UpdateGamepads", void, void)(), S("GetGamepads", uint32_t *, int *)(&n);
    check("a second one comes", n == 2);
    pads("");
    int there = 1;
    for (int i = 0; i < 200 && there; i++, usleep(10000)) S("UpdateGamepads", void, void)(), there = S("GamepadConnected", _Bool, void *)(pad);
    check("it goes", !there);
    return bad;
}

int main(int count, char **a) {
    if (count < 2) return 2;
    file = a[1];
    pads("0 0 0 0 0 0 0 0\n");
    if (count > 2) { usleep(50000); return strcmp(a[2], "sdl") ? test_udev() : test_sdl(); }
    int found = 0;
    DIR *d = opendir("/dev/input");
    for (struct dirent *e; d && (e = readdir(d));) found += !strcmp(e->d_name, "event0") && e->d_type == DT_CHR;
    check("it is in /dev/input", found == 1);
    struct stat s;
    check("a character device", !stat("/dev/input/event0", &s) && S_ISCHR(s.st_mode) && major(s.st_rdev) == 13 && minor(s.st_rdev) == 64);
    check("what /sys has", text_is("/sys/class/input/event0/dev", "13:64") && text_is("/sys/class/input/event0/device/name", "Test Controller") && text_is("/sys/class/input/js0/device/id/product", "028e")
        && text_is("/sys/class/input/input0/capabilities/key", "7cdb000000000000 0 0 0 0"));
    int f = open("/dev/input/event0", O_RDWR | O_NONBLOCK), j = open("/dev/input/js0", O_RDONLY | O_NONBLOCK), news = inotify_init1(IN_NONBLOCK);
    if (!check("they open", f >= 0 && j >= 0)) return 1;
    inotify_add_watch(news, "/dev/input", IN_CREATE | IN_DELETE);
    struct input_id id = {0};
    char name[100] = {0};
    uint8_t keys[96] = {0}, axes[8] = {0}, forces[16] = {0};
    check("who it is", !ioctl(f, EVIOCGID, &id) && id.vendor == 0x45E && id.product == 0x28E && ioctl(f, EVIOCGNAME(100), name) == 16 && !strcmp(name, "Test Controller"));
    check("what it has", ioctl(f, EVIOCGBIT(EV_KEY, 96), keys) == 96 && has(keys, BTN_SOUTH) && has(keys, BTN_MODE) && !has(keys, BTN_C) && ioctl(f, EVIOCGBIT(EV_ABS, 8), axes) == 8 && has(axes, ABS_HAT0Y) && !has(axes, ABS_WHEEL)
        && ioctl(f, EVIOCGBIT(EV_FF, 16), forces) == 16 && has(forces, FF_RUMBLE));
    check("no device but these", open("/dev/input/event1", O_RDONLY) < 0 && errno == ENOENT);
    char none[24];
    check("nothing yet", read(f, none, 24) < 0 && errno == EAGAIN);

    pads("0 1000 0 0 0 0 0 0\n");
    check("a button", comes(f, EV_KEY, BTN_SOUTH, 1));
    memset(keys, 0, sizeof keys);
    check("it is down", ioctl(f, EVIOCGKEY(96), keys) == 96 && has(keys, BTN_SOUTH));
    pads("0 0 255 0 1000 20000 0 0\n");
    check("a stick, up", comes(f, EV_ABS, ABS_Y, -20000));
    struct input_absinfo stick = {0}, trigger = {0};
    check("where it is", !ioctl(f, EVIOCGABS(ABS_X), &stick) && stick.value == 1000 && stick.minimum == -32768 && !ioctl(f, EVIOCGABS(ABS_Z), &trigger) && trigger.value == 255 && trigger.maximum == 255);
    pads("0 1 0 0 0 0 0 0\n");
    check("the cross", comes(f, EV_ABS, ABS_HAT0Y, -1));

    struct js_event e;
    int at_first = 0, up = 0;
    while (ready(j, 200) & POLLIN && read(j, &e, 8) == 8) at_first += (e.type & JS_EVENT_INIT) != 0, up |= e.type == JS_EVENT_AXIS && e.number == 1 && e.value == -20000;
    uint8_t n = 0, map[ABS_CNT] = {0};
    check("the older interface", at_first == 19 && up && !ioctl(j, JSIOCGAXES, &n) && n == 8 && ioctl(j, JSIOCGAXMAP, map) == ABS_CNT && map[7] == ABS_HAT0Y);

    int now = CLOCK_MONOTONIC;
    struct timespec t;
    struct input_event one[8];
    ioctl(f, EVIOCSCLOCKID, &now);
    pads("0 8000 0 0 0 0 0 0\n");
    ready(f, 2000);
    clock_gettime(CLOCK_MONOTONIC, &t);
    check("when", read(f, one, sizeof one) > 0 && labs((long)(t.tv_sec - one[0].input_event_sec)) < 2);

    struct ff_effect shake = {.type = FF_RUMBLE, .id = -1, .replay = {300, 0}, .u.rumble = {0x8000, 0x4000}};
    struct input_event play = {.type = EV_FF, .value = 1};
    check("an effect", !ioctl(f, EVIOCSFF, &shake) && shake.id == 0 && write(f, &play, sizeof play) == sizeof play);
    check("the motors turn", motors("0 32768 16384"));
    check("they stop", motors("0 0 0"));
    shake.replay.length = 0;
    ioctl(f, EVIOCSFF, &shake), write(f, &play, sizeof play);
    motors("0 32768 16384");
    int child = fork();
    if (!child) _exit(comes(f, EV_KEY, BTN_EAST, 1) ? 0 : 1);
    pads("0 2000 0 0 0 0 0 0\n");
    int status = 1;
    wait(&status);
    check("another process has it too", !status);
    pads("");
    int over = 0;
    for (int i = 0; i < 100 && !over; i++) { over = read(f, one, sizeof one) < 0 && errno == ENODEV; usleep(20000); }
    check("it is gone", over && ready(f, 0) & POLLHUP && access("/dev/input/event0", F_OK));
    pads("0 0 0 0 0 0 0 0\n");
    char heard[1000];
    int came = 0, went = 0;
    for (int i = 0; i < 20 && !(came && went) && ready(news, 1000); i++) {
        ssize_t size = read(news, heard, sizeof heard);
        for (ssize_t at = 0; at < size;) {
            struct inotify_event *it = (void *)(heard + at);
            if (it->len && !strcmp(it->name, "event0")) came |= it->mask & IN_CREATE, went |= it->mask & IN_DELETE;
            at += (ssize_t)sizeof *it + it->len;
        }
    }
    check("inotify tells of both", came && went);
    f = open("/dev/input/event0", O_RDWR);
    pads("0 1000 0 0 0 0 0 0\n");
    check("it is back", f >= 0 && comes(f, EV_KEY, BTN_SOUTH, 1));
    return bad;
}
