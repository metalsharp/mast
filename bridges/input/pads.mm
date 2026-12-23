// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// The pads, see pads.hpp, on the GameController framework, and on Core Haptics for their motors. Those that the framework
// leaves out come from SDL, see sdl.hpp.
//
// MAST_PADS=FILE takes the place of the controllers, for tests: a line for each pad that is there, with its number, the
// buttons in hexadecimal, both triggers and the four axes. The motors' values are written to FILE.motors.
#import <CoreHaptics/CoreHaptics.h>
#import <GameController/GameController.h>
#import <IOKit/hid/IOHIDDevice.h>
#import <Metal/Metal.h>
#include <algorithm>
#include <map>
#include <memory>
#include <mutex>
#include <vector>
#include "../../include/mbi.h"
#include "pads.hpp"
#include "sdl.hpp"

// Of ../common/windows.hpp, whose BOOL isn't Objective-C's.
void say(mbi_log_level level, const char *format, ...) __attribute__((format(printf, 2, 3)));

// One motor of a controller: a haptic pattern without an end, whose strength is changed as it plays.
@interface MastMotor : NSObject {
    CHHapticEngine *_engine;
    id<CHHapticAdvancedPatternPlayer> _player;
    GCDeviceHaptics *_haptics;
    GCHapticsLocality _place;
    float _strength, _sharpness;
    BOOL _playing;
    CFAbsoluteTime _rests;          // no try before then: the engine raised an exception
}
- (instancetype)initWith:(GCDeviceHaptics *)haptics at:(GCHapticsLocality)place sharpness:(float)sharpness;
- (void)strength:(float)strength;
@end

@implementation MastMotor
- (instancetype)initWith:(GCDeviceHaptics *)haptics at:(GCHapticsLocality)place sharpness:(float)sharpness {
    if (!(self = [super init])) return nil;
    _sharpness = sharpness;
    _haptics = haptics;
    _place = place;
    return [self make] ? self : nil;
}
- (BOOL)make {
    _engine = [_haptics createEngineWithLocality:_place];
    if (!_engine) return NO;
    _engine.playsHapticsOnly = YES;
    __weak MastMotor *weak = self;
    _engine.resetHandler = ^{ [weak again]; };
    _engine.stoppedHandler = ^(CHHapticEngineStoppedReason) { [weak stopped]; };
    return YES;
}
- (void)stopped { @synchronized(self) { _player = nil; _playing = NO; } }
- (void)again { float s; @synchronized(self) { s = _strength; _strength = 0; _player = nil; _playing = NO; } [self strength:s]; }
- (BOOL)begin {
    if (_player) return YES;
    if (!_engine && (CFAbsoluteTimeGetCurrent() < _rests || ![self make])) return NO;
    if (![_engine startAndReturnError:nil]) return NO;
    NSArray *how = @[ [[CHHapticEventParameter alloc] initWithParameterID:CHHapticEventParameterIDHapticIntensity value:1],
                      [[CHHapticEventParameter alloc] initWithParameterID:CHHapticEventParameterIDHapticSharpness value:_sharpness] ];
    CHHapticEvent *e = [[CHHapticEvent alloc] initWithEventType:CHHapticEventTypeHapticContinuous parameters:how relativeTime:0 duration:10];
    CHHapticPattern *p = [[CHHapticPattern alloc] initWithEvents:@[ e ] parameters:@[] error:nil];
    _player = p ? [_engine createAdvancedPlayerWithPattern:p error:nil] : nil;
    _player.loopEnabled = YES;
    return _player != nil;
}
// Core Haptics doesn't only give errors: an engine that has lost the controller or its server raises an exception when it is
// used. A motor that doesn't turn is no reason to end the program, so such an engine goes, and a new one is made later.
- (void)strength:(float)strength {
    @try { [self turn:strength]; }
    @catch (NSException *e) {
        @synchronized(self) { _engine = nil; _player = nil; _playing = NO; _strength = 0; _rests = CFAbsoluteTimeGetCurrent() + 5; }
    }
}
- (void)turn:(float)strength {
    @synchronized(self) {
        if (strength == _strength) return;
        _strength = strength;
        if (strength <= 0) { if (_playing) [_player stopAtTime:0 error:nil]; _playing = NO; return; }
        if (![self begin]) return;
        CHHapticDynamicParameter *v = [[CHHapticDynamicParameter alloc] initWithParameterID:CHHapticDynamicParameterIDHapticIntensityControl value:strength relativeTime:0];
        if (!_playing) _playing = [_player startAtTime:0 error:nil];
        [_player sendParameters:@[ v ] atTime:0 error:nil];
    }
}
@end

namespace pads {
namespace {

struct Pad {
    bool there = false;
    State state;
    uint32_t packet = 0;
    Info info;
    GCController *controller = nil;
    uint32_t sdl = 0;               // the number of one of SDL's
    MastMotor *low = nil, *high = nil;
    uint16_t motors[2] = {};
};
std::mutex lock;
Pad all[MOST];
std::map<uint64_t, Listener> listeners;
uint64_t next_listener = 1;
dispatch_queue_t queue;         // where the controllers' changes and the motors are handled, in order
dispatch_source_t poll;
std::string fake;
id arrivals, departures;

void tell(uint32_t i, bool there, const State &s) {
    std::vector<Listener> to;
    { std::lock_guard g(lock); for (auto &[n, l] : listeners) to.push_back(l); }
    for (auto &l : to) l(i, there, s);
}
void set(uint32_t i, const State &s) {
    {
        std::lock_guard g(lock);
        if (!all[i].there || all[i].state == s) return;
        all[i].state = s;
        all[i].packet++;
    }
    tell(i, true, s);
}
void add(uint32_t i, Info info) {
    { std::lock_guard g(lock); all[i].there = true; all[i].state = {}; all[i].packet++; all[i].info = std::move(info); }
    tell(i, true, {});
}
void remove(uint32_t i) {
    {
        std::lock_guard g(lock);
        if (!all[i].there) return;
        all[i].there = false;
        all[i].controller = nil;
        all[i].sdl = 0;
        all[i].low = all[i].high = nil;
        all[i].motors[0] = all[i].motors[1] = 0;
    }
    tell(i, false, {});
}

int16_t axis(float v) { return static_cast<int16_t>(std::clamp(std::lround(v < 0 ? v * 32768 : v * 32767), -32768L, 32767L)); }
uint8_t trigger(float v) { return static_cast<uint8_t>(std::clamp(std::lround(v * 255), 0L, 255L)); }
State read(GCExtendedGamepad *g) {
    State s;
    auto b = [&](GCControllerButtonInput *i, uint16_t bit) { if (i.pressed) s.buttons |= bit; };
    b(g.dpad.up, UP); b(g.dpad.down, DOWN); b(g.dpad.left, LEFT); b(g.dpad.right, RIGHT);
    b(g.buttonMenu, START); b(g.buttonOptions, BACK); b(g.buttonHome, GUIDE);
    b(g.leftThumbstickButton, LEFT_STICK); b(g.rightThumbstickButton, RIGHT_STICK);
    b(g.leftShoulder, LEFT_SHOULDER); b(g.rightShoulder, RIGHT_SHOULDER);
    // The framework names the four by their places, as an Xbox controller has them.
    b(g.buttonA, A); b(g.buttonB, B); b(g.buttonX, X); b(g.buttonY, Y);
    s.left = trigger(g.leftTrigger.value); s.right = trigger(g.rightTrigger.value);
    s.lx = axis(g.leftThumbstick.xAxis.value); s.ly = axis(g.leftThumbstick.yAxis.value);
    s.rx = axis(g.rightThumbstick.xAxis.value); s.ry = axis(g.rightThumbstick.yAxis.value);
    return s;
}
uint64_t hash(const std::string &s) { uint64_t h = 0xCBF29CE484222325; for (char c : s) h = (h ^ static_cast<uint8_t>(c)) * 0x100000001B3; return h; }

void arrived(GCController *c) {
    GCExtendedGamepad *g = c.extendedGamepad;
    if (!g) return;
    uint32_t place = MOST;
    {
        std::lock_guard g(lock);
        for (auto &p : all) if (p.controller == c) return;
        for (uint32_t i = 0; i < MOST && place == MOST; i++) if (!all[i].there) place = i;
    }
    if (place == MOST) return;
    Info info;
    info.name = c.vendorName.UTF8String ?: "Controller";
    info.kind = [g isKindOfClass:GCXboxGamepad.class] ? Kind::xbox : [g isKindOfClass:GCDualShockGamepad.class] || [g isKindOfClass:GCDualSenseGamepad.class] ? Kind::playstation : Kind::other;
    info.identity = hash(info.name + "/" + (c.productCategory.UTF8String ?: "")) + place;
    info.battery = c.battery ? static_cast<int>(c.battery.batteryLevel * 100) : -1;
    info.wireless = c.battery && c.battery.batteryState == GCDeviceBatteryStateDischarging;
    info.rumbles = c.haptics != nil;
    c.handlerQueue = queue;
    c.playerIndex = static_cast<GCControllerPlayerIndex>(place);
    // The Mac's own meaning of these buttons isn't wanted while a game uses them.
    g.buttonHome.preferredSystemGestureState = GCSystemGestureStateDisabled;
    g.buttonOptions.preferredSystemGestureState = GCSystemGestureStateDisabled;
    g.buttonMenu.preferredSystemGestureState = GCSystemGestureStateDisabled;
    { std::lock_guard g(lock); all[place].controller = c; }
    say(MBI_LOG_INFO, "pad %u: %s", place, info.name.c_str());
    add(place, info);
    g.valueChangedHandler = ^(GCExtendedGamepad *pad, GCControllerElement *) { set(place, read(pad)); };
    set(place, read(g));
}
void left(GCController *c) {
    for (uint32_t i = 0; i < MOST; i++) {
        bool it;
        { std::lock_guard g(lock); it = all[i].controller == c; }
        if (it) remove(i);
    }
}

// SDL's controllers, on the same queue as the framework's.
void sdl_arrived(uint32_t id, const Info &info) {
    auto *i = new Info(info);
    dispatch_async(queue, ^{
        std::unique_ptr<Info> info(i);
        uint32_t place = MOST;
        {
            std::lock_guard g(lock);
            for (uint32_t n = 0; n < MOST && place == MOST; n++) if (!all[n].there) place = n;
            if (place == MOST) return;
            all[place].sdl = id;
        }
        info->identity += place;
        say(MBI_LOG_INFO, "pad %u: %s", place, info->name.c_str());
        add(place, std::move(*info));
    });
}
void of_sdl(uint32_t id, void (^then)(uint32_t place)) {
    dispatch_async(queue, ^{
        uint32_t place = MOST;
        { std::lock_guard g(lock); for (uint32_t n = 0; n < MOST; n++) if (all[n].there && all[n].sdl == id) place = n; }
        if (place != MOST) then(place);
    });
}
void sdl_changed(uint32_t id, const State &s) { State now = s; of_sdl(id, ^(uint32_t place) { set(place, now); }); }
void sdl_left(uint32_t id) { of_sdl(id, ^(uint32_t place) { remove(place); }); }
void start_sdl() { sdl::start({ sdl_arrived, sdl_changed, sdl_left }); dispatch_sync(queue, ^{}); }

void read_file() {
    bool seen[MOST] = {};
    if (FILE *f = fopen(fake.c_str(), "r")) {
        unsigned i, b, l, r; int x, y, z, w;
        while (fscanf(f, "%u %x %u %u %d %d %d %d", &i, &b, &l, &r, &x, &y, &z, &w) == 8) {
            if (i >= MOST) continue;
            seen[i] = true;
            State s;
            s.buttons = static_cast<uint16_t>(b); s.left = static_cast<uint8_t>(l); s.right = static_cast<uint8_t>(r);
            s.lx = static_cast<int16_t>(x); s.ly = static_cast<int16_t>(y); s.rx = static_cast<int16_t>(z); s.ry = static_cast<int16_t>(w);
            bool there;
            { std::lock_guard g(lock); there = all[i].there; }
            if (!there) { Info info; info.name = "Test Controller"; info.identity = 0x7E57 + i; info.battery = 80; info.wireless = info.rumbles = true; add(i, info); }
            set(i, s);
        }
        fclose(f);
    }
    for (uint32_t i = 0; i < MOST; i++) if (!seen[i]) remove(i);
}

} // namespace

void start() {
    static std::once_flag once;
    std::call_once(once, [] {
        queue = dispatch_queue_create("mast.pads", dispatch_queue_attr_make_with_qos_class(DISPATCH_QUEUE_SERIAL, QOS_CLASS_USER_INTERACTIVE, 0));
        if (const char *f = getenv("MAST_PADS")) {
            fake = f;
            dispatch_sync(queue, ^{ read_file(); });
            poll = dispatch_source_create(DISPATCH_SOURCE_TYPE_TIMER, 0, 0, queue);
            dispatch_source_set_timer(poll, DISPATCH_TIME_NOW, 4 * NSEC_PER_MSEC, NSEC_PER_MSEC);
            dispatch_source_set_event_handler(poll, ^{ read_file(); });
            dispatch_resume(poll);
            return;
        }
        if (getenv("MAST_SDL_PADS")) { start_sdl(); return; }
        GCController.shouldMonitorBackgroundEvents = YES;   // as XInput does
        auto center = NSNotificationCenter.defaultCenter;
        dispatch_semaphore_t first = dispatch_semaphore_create(0);
        arrivals = [center addObserverForName:GCControllerDidConnectNotification object:nil queue:nil usingBlock:^(NSNotification *n) {
            GCController *c = n.object;
            dispatch_async(queue, ^{ arrived(c); dispatch_semaphore_signal(first); });
        }];
        departures = [center addObserverForName:GCControllerDidDisconnectNotification object:nil queue:nil usingBlock:^(NSNotification *n) {
            GCController *c = n.object;
            dispatch_async(queue, ^{ left(c); });
        }];
        __block bool some = false;
        dispatch_sync(queue, ^{ for (GCController *c in GCController.controllers) { arrived(c); some = true; } });
        dispatch_time_t until = dispatch_time(DISPATCH_TIME_NOW, 200 * NSEC_PER_MSEC);
        start_sdl();
        if (!some) dispatch_semaphore_wait(first, until);
    });
}
bool state(uint32_t pad, State &out, uint32_t *packet) {
    if (pad >= MOST) return false;
    start();
    std::lock_guard g(lock);
    if (!all[pad].there) return false;
    out = all[pad].state;
    if (packet) *packet = all[pad].packet;
    return true;
}
bool info(uint32_t pad, Info &out) {
    if (pad >= MOST) return false;
    start();
    std::lock_guard g(lock);
    if (!all[pad].there) return false;
    out = all[pad].info;
    if (auto b = all[pad].controller.battery) out.battery = static_cast<int>(b.batteryLevel * 100);
    return true;
}
void rumble(uint32_t pad, uint16_t low, uint16_t high) {
    if (pad >= MOST) return;
    start();
    {
        std::lock_guard g(lock);
        auto &p = all[pad];
        if (!p.there || (p.motors[0] == low && p.motors[1] == high)) return;
        p.motors[0] = low;
        p.motors[1] = high;
    }
    dispatch_async(queue, ^{
        if (!fake.empty()) {
            if (FILE *f = fopen((fake + ".motors").c_str(), "a")) { fprintf(f, "%u %u %u\n", pad, low, high); fclose(f); }
            return;
        }
        MastMotor *l, *h;
        GCController *c;
        uint32_t other;
        { std::lock_guard g(lock); l = all[pad].low; h = all[pad].high; c = all[pad].controller; other = all[pad].sdl; }
        if (other) { sdl::rumble(other, low, high); return; }
        if (!c.haptics) return;
        if (!l) {
            NSSet *places = c.haptics.supportedLocalities;
            bool two = [places containsObject:GCHapticsLocalityLeftHandle] && [places containsObject:GCHapticsLocalityRightHandle];
            l = [[MastMotor alloc] initWith:c.haptics at:two ? GCHapticsLocalityLeftHandle : GCHapticsLocalityDefault sharpness:0.2f];
            h = two ? [[MastMotor alloc] initWith:c.haptics at:GCHapticsLocalityRightHandle sharpness:0.8f] : nil;
            std::lock_guard g(lock);
            all[pad].low = l;
            all[pad].high = h;
        }
        float a = static_cast<float>(low) / 0xFFFF, b = static_cast<float>(high) / 0xFFFF;
        if (h) { [l strength:a]; [h strength:b]; } else [l strength:std::max(a, b)];
    });
}
uint64_t listen(Listener listener) { start(); std::lock_guard g(lock); listeners[next_listener] = std::move(listener); return next_listener++; }
void unlisten(uint64_t number) { std::lock_guard g(lock); listeners.erase(number); }
bool handles(void *device) { return [GCController supportsHIDDevice:static_cast<IOHIDDeviceRef>(device)]; }
std::string gpu() { id<MTLDevice> d = MTLCreateSystemDefaultDevice(); return d ? d.name.UTF8String : "Apple GPU"; }
void leave() { for (uint32_t i = 0; i < MOST; i++) rumble(i, 0, 0); if (queue) dispatch_sync(queue, ^{}); sdl::leave(); }

} // namespace pads
