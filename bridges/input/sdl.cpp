// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// SDL 3's controllers, see sdl.hpp, by its public API. One thread does all that has to do with SDL.
//
// MAST_SDL_PADS=FILE takes the place of the controllers, for tests: a line for each that is there, with its vendor and
// product, SDL's buttons as bits, all in hexadecimal, and SDL's six axes. They are SDL's virtual joysticks, so what comes
// after its drivers is as with real ones. The motors' values are written to FILE.motors. Microsoft's are there for one program at a
// time, as real ones with a cable are, see turn.hpp: programs whose files are in the same folder share them, and the one with a file
// FILE.front is in front.
#define __COREFOUNDATION_CFPLUGINCOM__ 1
#define IUNKNOWN_C_GUTS void *unused
#include <IOKit/hid/IOHIDManager.h>
#include <SDL3/SDL.h>
#include <dispatch/dispatch.h>
#include <dlfcn.h>
#include <pthread.h>
#include <algorithm>
#include <map>
#include <mutex>
#include <set>
#include <string>
#include <vector>
#include "../common/windows.hpp"
#include "sdl.hpp"
#include "turn.hpp"

namespace sdl {
namespace {

// The functions that are used, from the library when it is open.
#define FUNCTIONS(X) \
    X(SDL_SetHint) X(SDL_Init) X(SDL_QuitSubSystem) X(SDL_GetError) X(SDL_SetEventFilter) X(SDL_UpdateGamepads) X(SDL_GetGamepads) X(SDL_free) \
    X(SDL_GetGamepadVendorForID) X(SDL_GetGamepadProductForID) X(SDL_OpenGamepad) X(SDL_CloseGamepad) X(SDL_GamepadConnected) X(SDL_GetGamepadName) \
    X(SDL_GetGamepadSerial) X(SDL_GetGamepadType) X(SDL_GetGamepadButton) X(SDL_GetGamepadAxis) X(SDL_RumbleGamepad) X(SDL_GetGamepadPowerInfo) \
    X(SDL_GetGamepadConnectionState) X(SDL_GetGamepadProperties) X(SDL_GetBooleanProperty) X(SDL_SetGamepadPlayerIndex) \
    X(SDL_AttachVirtualJoystick) X(SDL_DetachVirtualJoystick) X(SDL_IsJoystickVirtual) X(SDL_GetGamepadJoystick) X(SDL_SetJoystickVirtualButton) X(SDL_SetJoystickVirtualAxis)
struct Library {
#define X(name) decltype(&::name) name;
    FUNCTIONS(X)
#undef X
} the;

struct Pad {
    SDL_Gamepad *gamepad = nullptr;
    uint16_t vendor = 0, product = 0;
    pads::State state;
    uint16_t now[2] = {};
    uint64_t since = 0;                 // when the motors were last set, in milliseconds
};
struct Wanted { uint16_t low = 0, high = 0; };
std::mutex lock;
std::map<uint32_t, Wanted> wanted;                      // what the program wants of the motors
std::set<std::pair<uint16_t, uint16_t>> served;
Events tell;
std::map<uint32_t, Pad> open;                           // the thread's own
std::set<uint32_t> passed;                              // those that the framework has, or that can't be opened
std::string fake;
std::atomic<bool> running{false};
dispatch_semaphore_t ready, over;

bool load() {
    Dl_info me;
    if (!dladdr(reinterpret_cast<void *>(&load), &me)) return false;
    // In the framework's Libraries/Bundled: this is in Bridges/input/libmast-input.dylib, or in mast-desktop, see linux/desktop/pads.cpp.
    std::string at = me.dli_fname;
    for (int i = 0; i < 6; i++) {
        at.resize(std::min(at.size(), at.rfind('/')));
        if (!access((at + "/Libraries/Bundled/libSDL3.0.dylib").c_str(), R_OK)) break;
    }
    at += "/Libraries/Bundled/libSDL3.0.dylib";
    void *library = dlopen(at.c_str(), RTLD_NOW | RTLD_LOCAL);
    if (!library) { say(MBI_LOG_WARNING, "SDL can't be opened: %s", dlerror()); return false; }
#define X(name) if (!(the.name = reinterpret_cast<decltype(the.name)>(dlsym(library, #name)))) { say(MBI_LOG_WARNING, "SDL has no " #name); return false; }
    FUNCTIONS(X)
#undef X
    return true;
}
// Whether the program is Steam's own client, which works with a Steam Controller itself, by HID.
bool is_steam() {
    if (!host->program_export) return false;        // a Linux program
    char16_t path[1024] = {};
    mbi_addr f = program_function("kernel32.dll", "GetModuleFileNameW");
    uint64_t a[] = { 0, reinterpret_cast<uint64_t>(path), 1024 };
    if (!f || !static_cast<uint32_t>(host->call_program(f, "Ik{out:u16*2}I", a))) return false;
    std::string name;
    for (char16_t *c = path; *c; c++) { if (*c == '\\') name.clear(); else name += static_cast<char>(*c < 128 ? tolower(*c) : '?'); }
    return name == "steam.exe";
}
// Whether the GameController framework takes care of such a device.
bool has_framework(uint16_t vendor, uint16_t product) {
    IOHIDManagerRef m = IOHIDManagerCreate(kCFAllocatorDefault, 0);
    int v = vendor, p = product;
    CFNumberRef numbers[] = { CFNumberCreate(nullptr, kCFNumberIntType, &v), CFNumberCreate(nullptr, kCFNumberIntType, &p) };
    CFStringRef names[] = { CFSTR(kIOHIDVendorIDKey), CFSTR(kIOHIDProductIDKey) };
    CFDictionaryRef such = CFDictionaryCreate(nullptr, reinterpret_cast<const void **>(names), reinterpret_cast<const void **>(numbers), 2, &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
    IOHIDManagerSetDeviceMatching(m, such);
    bool has = false;
    if (CFSetRef all = IOHIDManagerCopyDevices(m)) {
        std::vector<const void *> d(static_cast<size_t>(CFSetGetCount(all)));
        CFSetGetValues(all, d.data());
        for (auto *one : d) has = has || pads::handles(const_cast<void *>(one));
        CFRelease(all);
    }
    CFRelease(such); CFRelease(numbers[0]); CFRelease(numbers[1]); CFRelease(m);
    return has;
}

pads::State read(SDL_Gamepad *g) {
    pads::State s;
    // By their places, as an Xbox controller has them, whatever is printed on them.
    static const struct { SDL_GamepadButton button; uint16_t bit; } buttons[] = {
        { SDL_GAMEPAD_BUTTON_SOUTH, pads::A }, { SDL_GAMEPAD_BUTTON_EAST, pads::B }, { SDL_GAMEPAD_BUTTON_WEST, pads::X }, { SDL_GAMEPAD_BUTTON_NORTH, pads::Y },
        { SDL_GAMEPAD_BUTTON_BACK, pads::BACK }, { SDL_GAMEPAD_BUTTON_GUIDE, pads::GUIDE }, { SDL_GAMEPAD_BUTTON_START, pads::START },
        { SDL_GAMEPAD_BUTTON_LEFT_STICK, pads::LEFT_STICK }, { SDL_GAMEPAD_BUTTON_RIGHT_STICK, pads::RIGHT_STICK },
        { SDL_GAMEPAD_BUTTON_LEFT_SHOULDER, pads::LEFT_SHOULDER }, { SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER, pads::RIGHT_SHOULDER },
        { SDL_GAMEPAD_BUTTON_DPAD_UP, pads::UP }, { SDL_GAMEPAD_BUTTON_DPAD_DOWN, pads::DOWN }, { SDL_GAMEPAD_BUTTON_DPAD_LEFT, pads::LEFT }, { SDL_GAMEPAD_BUTTON_DPAD_RIGHT, pads::RIGHT } };
    for (auto &b : buttons) if (the.SDL_GetGamepadButton(g, b.button)) s.buttons |= b.bit;
    auto axis = [&](SDL_GamepadAxis a) { return the.SDL_GetGamepadAxis(g, a); };
    auto trigger = [&](SDL_GamepadAxis a) { return static_cast<uint8_t>(std::max<int>(axis(a), 0) >> 7); };
    s.left = trigger(SDL_GAMEPAD_AXIS_LEFT_TRIGGER); s.right = trigger(SDL_GAMEPAD_AXIS_RIGHT_TRIGGER);
    // SDL's sticks give more downwards.
    s.lx = axis(SDL_GAMEPAD_AXIS_LEFTX); s.ly = static_cast<int16_t>(~axis(SDL_GAMEPAD_AXIS_LEFTY));
    s.rx = axis(SDL_GAMEPAD_AXIS_RIGHTX); s.ry = static_cast<int16_t>(~axis(SDL_GAMEPAD_AXIS_RIGHTY));
    if (s.ly == -1) s.ly = 0;
    if (s.ry == -1) s.ry = 0;
    return s;
}
uint64_t hash(const std::string &s) { uint64_t h = 0xCBF29CE484222325; for (char c : s) h = (h ^ static_cast<uint8_t>(c)) * 0x100000001B3; return h; }
uint64_t milliseconds() { return clock_gettime_nsec_np(CLOCK_MONOTONIC_RAW) / 1000000; }

void drop(std::map<uint32_t, Pad>::iterator i) {
    the.SDL_CloseGamepad(i->second.gamepad);
    { std::lock_guard g(lock); wanted.erase(i->first); served.erase({ i->second.vendor, i->second.product }); for (auto &[id, p] : open) if (id != i->first) served.insert({ p.vendor, p.product }); }
    tell.left(i->first);
    open.erase(i);
}
// Those that came and went.
void look() {
    int count = 0;
    SDL_JoystickID *ids = the.SDL_GetGamepads(&count);
    std::set<uint32_t> here(ids, ids + (ids ? count : 0));
    the.SDL_free(ids);
    for (auto i = open.begin(); i != open.end();) { auto next = std::next(i); if (!here.count(i->first) || !the.SDL_GamepadConnected(i->second.gamepad)) drop(i); i = next; }
    std::erase_if(passed, [&](uint32_t id) { return !here.count(id); });
    for (uint32_t id : here) {
        if (open.count(id) || passed.count(id)) continue;
        uint16_t vendor = the.SDL_GetGamepadVendorForID(id), product = the.SDL_GetGamepadProductForID(id);
        SDL_Gamepad *g = nullptr;
        if (fake.empty() ? has_framework(vendor, product) : !the.SDL_IsJoystickVirtual(id)) { passed.insert(id); continue; }
        if (!(g = the.SDL_OpenGamepad(id))) { say(MBI_LOG_WARNING, "controller %04x:%04x can't be opened: %s", vendor, product, the.SDL_GetError()); passed.insert(id); continue; }
        pads::Info info;
        const char *name = the.SDL_GetGamepadName(g), *serial = the.SDL_GetGamepadSerial(g);
        info.name = name ? name : "Controller";
        auto type = the.SDL_GetGamepadType(g);
        info.kind = type == SDL_GAMEPAD_TYPE_XBOX360 || type == SDL_GAMEPAD_TYPE_XBOXONE ? pads::Kind::xbox : type >= SDL_GAMEPAD_TYPE_PS3 && type <= SDL_GAMEPAD_TYPE_PS5 ? pads::Kind::playstation : pads::Kind::other;
        info.identity = hash(info.name + "/" + (serial ? serial : "")) ^ static_cast<uint64_t>(vendor) << 16 ^ product;
        info.wireless = the.SDL_GetGamepadConnectionState(g) == SDL_JOYSTICK_CONNECTION_WIRELESS;
        info.rumbles = the.SDL_GetBooleanProperty(the.SDL_GetGamepadProperties(g), SDL_PROP_GAMEPAD_CAP_RUMBLE_BOOLEAN, false);
        the.SDL_GetGamepadPowerInfo(g, &info.battery);
        say(MBI_LOG_INFO, "controller %04x:%04x %s, by SDL", vendor, product, info.name.c_str());
        auto &p = open[id];
        p.gamepad = g; p.vendor = vendor; p.product = product;
        { std::lock_guard l(lock); served.insert({ vendor, product }); wanted[id] = {}; }
        tell.arrived(id, info);
    }
}
void motors(uint32_t id, Pad &p) {
    Wanted w;
    { std::lock_guard g(lock); w = wanted[id]; }
    // SDL stops them after the time that it is given, so they are set again while they run.
    bool same = p.now[0] == w.low && p.now[1] == w.high;
    if (same && (!(w.low | w.high) || milliseconds() - p.since < 2000)) return;
    the.SDL_RumbleGamepad(p.gamepad, w.low, w.high, w.low | w.high ? 5000 : 0);
    if (!fake.empty() && !same) if (FILE *f = fopen((fake + ".motors").c_str(), "a")) { fprintf(f, "%04x:%04x %u %u\n", p.vendor, p.product, w.low, w.high); fclose(f); }
    p.now[0] = w.low; p.now[1] = w.high;
    p.since = milliseconds();
}

// The drivers whose devices SDL opens through libusb, which has each for one process alone. SDL closes them when their hint says 0, and
// looks for them again when it says 1.
bool turned;
void turn_to(bool on) {
    turned = on;
    for (const char *hint : { SDL_HINT_JOYSTICK_HIDAPI_XBOX, SDL_HINT_JOYSTICK_HIDAPI_GAMECUBE, SDL_HINT_JOYSTICK_HIDAPI_SWITCH2 }) the.SDL_SetHint(hint, on ? "1" : "0");
}
bool in_front() { return fake.empty() ? pads::in_front() : !access((fake + ".front").c_str(), F_OK); }
// One file for all of the user's programs, in the folder that the sandbox leaves open too.
std::string shared_file() {
    if (!fake.empty()) return fake.substr(0, fake.rfind('/') + 1) + "controllers.turn";
    char folder[PATH_MAX];
    return confstr(_CS_DARWIN_USER_CACHE_DIR, folder, sizeof folder) ? std::string(folder) + "framework.mast.controllers" : "";
}

// The virtual joysticks of the file.
std::map<std::pair<unsigned, unsigned>, SDL_JoystickID> virtuals;
void read_file() {
    std::set<std::pair<unsigned, unsigned>> seen;
    if (FILE *f = fopen(fake.c_str(), "r")) {
        unsigned v, p, b; int a[6];
        while (fscanf(f, "%x %x %x %d %d %d %d %d %d", &v, &p, &b, a, a + 1, a + 2, a + 3, a + 4, a + 5) == 9) {
            if (v == 0x045E && !turned) continue;
            seen.insert({ v, p });
            auto &id = virtuals[{ v, p }];
            if (!id) {
                SDL_VirtualJoystickDesc d;
                SDL_INIT_INTERFACE(&d);
                d.type = SDL_JOYSTICK_TYPE_GAMEPAD;
                d.vendor_id = static_cast<Uint16>(v); d.product_id = static_cast<Uint16>(p);
                d.naxes = SDL_GAMEPAD_AXIS_COUNT; d.nbuttons = SDL_GAMEPAD_BUTTON_DPAD_RIGHT + 1;
                d.name = "Test Controller";
                d.Rumble = [](void *, Uint16, Uint16) { return true; };
                id = the.SDL_AttachVirtualJoystick(&d);
            }
            auto i = open.find(id);
            if (i == open.end()) continue;
            SDL_Joystick *j = the.SDL_GetGamepadJoystick(i->second.gamepad);
            for (int n = 0; n <= SDL_GAMEPAD_BUTTON_DPAD_RIGHT; n++) the.SDL_SetJoystickVirtualButton(j, n, b >> n & 1);
            // A trigger's axis rests at its lowest, and in the file at 0.
            for (int n = 0; n < 6; n++) the.SDL_SetJoystickVirtualAxis(j, n, static_cast<Sint16>(n < 4 ? a[n] : 2 * a[n] - 32768));
        }
        fclose(f);
    }
    for (auto i = virtuals.begin(); i != virtuals.end();) if (!seen.count(i->first)) { the.SDL_DetachVirtualJoystick(i->second); i = virtuals.erase(i); } else ++i;
}

void run() {
    if (!load()) { dispatch_semaphore_signal(ready); dispatch_semaphore_signal(over); return; }
    // Sony's and Nintendo's are the framework's, so SDL's drivers for them don't open them. The one for Steam Controllers is off
    // by SDL's default.
    const std::pair<const char *, const char *> hints[] = {
        { SDL_HINT_NO_SIGNAL_HANDLERS, "1" }, { SDL_HINT_JOYSTICK_ALLOW_BACKGROUND_EVENTS, "1" }, { SDL_HINT_JOYSTICK_MFI, "0" }, { SDL_HINT_JOYSTICK_HIDAPI, "1" },
        { SDL_HINT_JOYSTICK_HIDAPI_STEAM, is_steam() ? "0" : "1" }, { SDL_HINT_JOYSTICK_HIDAPI_STEAMDECK, is_steam() ? "0" : "1" },
        { SDL_HINT_JOYSTICK_HIDAPI_PS4, "0" }, { SDL_HINT_JOYSTICK_HIDAPI_PS5, "0" }, { SDL_HINT_JOYSTICK_HIDAPI_SWITCH, "0" }, { SDL_HINT_JOYSTICK_HIDAPI_JOY_CONS, "0" } };
    for (auto &[name, value] : hints) the.SDL_SetHint(name, value);
    turn::start(shared_file(), in_front);
    turn_to(turn::ours());
    if (!the.SDL_Init(SDL_INIT_GAMEPAD)) { say(MBI_LOG_WARNING, "SDL doesn't start: %s", the.SDL_GetError()); dispatch_semaphore_signal(ready); dispatch_semaphore_signal(over); return; }
    // Its queue of events isn't used.
    the.SDL_SetEventFilter([](void *, SDL_Event *) { return false; }, nullptr);
    uint64_t looked = 0;
    bool told = false;
    for (int round = 0; running; round++) {
        bool now = turn::ours(), other = now != turned;
        if (other) turn_to(now);
        if (!fake.empty()) read_file();
        the.SDL_UpdateGamepads();
        if (other && !now) { look(); turn::over(); say(MBI_LOG_INFO, "controllers with a cable: another program's turn"); }
        // Its drivers look for controllers four times in a second or so; the first ones take two rounds.
        if (round < 3 || other || milliseconds() - looked >= 250) { look(); looked = milliseconds(); }
        for (auto &[id, p] : open) {
            auto s = read(p.gamepad);
            if (!(s == p.state)) { p.state = s; tell.changed(id, s); }
            motors(id, p);
        }
        if (!told && round >= 2 && turn::settled()) { told = true; dispatch_semaphore_signal(ready); }
        turn::wait(round < 3 || !told ? 5 : !open.empty() ? 1 : fake.empty() ? 250 : 4);
    }
    for (auto &[id, p] : open) { the.SDL_RumbleGamepad(p.gamepad, 0, 0, 0); the.SDL_CloseGamepad(p.gamepad); }
    the.SDL_QuitSubSystem(SDL_INIT_GAMEPAD);
    turn::over();
    dispatch_semaphore_signal(over);
}

} // namespace

void start(const Events &events) {
    tell = events;
    if (const char *f = getenv("MAST_SDL_PADS")) fake = f;
    ready = dispatch_semaphore_create(0);
    over = dispatch_semaphore_create(0);
    running = true;
    pthread_attr_t a;
    pthread_attr_init(&a);
    pthread_attr_setdetachstate(&a, PTHREAD_CREATE_DETACHED);
    pthread_attr_set_qos_class_np(&a, QOS_CLASS_USER_INTERACTIVE, 0);
    pthread_t t;
    if (pthread_create(&t, &a, [](void *) -> void * { pthread_setname_np("controllers"); host->thread_attach(); run(); host->thread_detach(); return nullptr; }, nullptr)) { running = false; return; }
    dispatch_semaphore_wait(ready, dispatch_time(DISPATCH_TIME_NOW, 400 * NSEC_PER_MSEC));
}
void rumble(uint32_t id, uint16_t low, uint16_t high) { std::lock_guard g(lock); if (auto i = wanted.find(id); i != wanted.end()) i->second = { low, high }; }
bool serves(uint16_t vendor, uint16_t product) { std::lock_guard g(lock); return served.count({ vendor, product }) != 0; }
void leave() {
    if (!running.exchange(false)) return;
    dispatch_semaphore_wait(over, dispatch_time(DISPATCH_TIME_NOW, 600 * NSEC_PER_MSEC));
}

} // namespace sdl
