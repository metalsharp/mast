// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// dinput8.dll and dinput.dll, from Microsoft's documentation of DirectInput: the keyboard, the mouse, and controllers by
// the sources of sources.hpp.
//
// Force feedback is in force.cpp, for controllers with motors and for wheels, and action maps are by actions.cpp.
//
// Partial: effects from files and to them, whose format isn't documented, and ConfigureDevices, a dialog to change an
// action map, which isn't kept from one run to the next either.
#include <atomic>
#include <cmath>
#include <cstddef>
#include "actions.hpp"
#include "force.hpp"
#include "sources.hpp"

struct DIOBJECTDATAFORMAT { const GUID *pguid; DWORD dwOfs, dwType, dwFlags; };
struct DIDATAFORMAT { DWORD dwSize, dwObjSize, dwFlags, dwDataSize, dwNumObjs; DIOBJECTDATAFORMAT *rgodf; };
struct DIDEVCAPS { DWORD dwSize, dwFlags, dwDevType, dwAxes, dwButtons, dwPOVs, dwFFSamplePeriod, dwFFMinTimeResolution, dwFirmwareRevision, dwHardwareRevision, dwFFDriverVersion; };
struct DIPROPHEADER { DWORD dwSize, dwHeaderSize, dwObj, dwHow; };
struct DIDEVICEOBJECTDATA { DWORD dwOfs, dwData, dwTimeStamp, dwSequence; uint64_t uAppData; };
template <class T> struct DIDEVICEINSTANCE { DWORD dwSize; GUID guidInstance, guidProduct; DWORD dwDevType; T tszInstanceName[260], tszProductName[260]; GUID guidFFDriver; WORD wUsagePage, wUsage; };
template <class T> struct DIDEVICEOBJECTINSTANCE { DWORD dwSize; GUID guidType; DWORD dwOfs, dwType, dwFlags; T tszName[260]; DWORD dwFFMaxForce, dwFFForceResolution; WORD wCollectionNumber, wDesignatorIndex, wUsagePage, wUsage; DWORD dwDimension; WORD wExponent, wReportId; };
static_assert(sizeof(DIOBJECTDATAFORMAT) == 24 && sizeof(DIDATAFORMAT) == 32 && sizeof(DIDEVCAPS) == 44 && sizeof(DIDEVICEOBJECTDATA) == 24);
static_assert(sizeof(DIDEVICEINSTANCE<char>) == 580 && sizeof(DIDEVICEINSTANCE<WCHAR>) == 1100 && sizeof(DIDEVICEOBJECTINSTANCE<char>) == 316 && sizeof(DIDEVICEOBJECTINSTANCE<WCHAR>) == 576);
MBI_STRUCTURE(DIOBJECTDATAFORMAT, "pguid:ptr ofs:u32 type:u32 flags:u32")
MBI_STRUCTURE(DIDATAFORMAT, "size:self object_size:u32 flags:u32 data_size:u32 count:u32 objects:ptr>DIOBJECTDATAFORMAT*count")
// These are the same in both kinds of programs. They have names so that a callback gets a copy of the right size.
#define SAME_IN_BOTH(type, name, rest) \
    template <> inline constexpr const char *mbi::structure_name<type> = name; \
    template <> constinit const mbi_structure mbi::structure<type> = { name, "size:u32 rest:bytes*" #rest, sizeof(type), 0 };
template <class T> struct DIEFFECTINFO { DWORD dwSize; GUID guid; DWORD dwEffType, dwStaticParams, dwDynamicParams; T tszName[260]; };
static_assert(sizeof(DIEFFECTINFO<char>) == 292 && sizeof(DIEFFECTINFO<WCHAR>) == 552);
SAME_IN_BOTH(DIEFFECTINFO<char>, "DIEFFECTINFOA", 288)
SAME_IN_BOTH(DIEFFECTINFO<WCHAR>, "DIEFFECTINFOW", 548)
SAME_IN_BOTH(DIDEVICEINSTANCE<char>, "DIDEVICEINSTANCEA", 576)
SAME_IN_BOTH(DIDEVICEINSTANCE<WCHAR>, "DIDEVICEINSTANCEW", 1096)
SAME_IN_BOTH(DIDEVICEOBJECTINSTANCE<char>, "DIDEVICEOBJECTINSTANCEA", 312)
SAME_IN_BOTH(DIDEVICEOBJECTINSTANCE<WCHAR>, "DIDEVICEOBJECTINSTANCEW", 572)
template <class T> using EnumDevicesCallback = BOOL (*)(const DIDEVICEINSTANCE<T> *, void *);
template <class T> using EnumObjectsCallback = BOOL (*)(const DIDEVICEOBJECTINSTANCE<T> *, void *);
template <class T> using EnumEffectsCallback = BOOL (*)(const DIEFFECTINFO<T> *, void *);
using EnumCreatedCallback = BOOL (*)(IDirectInputEffect *, void *);

// The A and the W interfaces have the same methods, each version those of the one before it first. Version 8 of
// IDirectInput has what 2 has and then its own.
#define FORWARD_BOTH(name) MBI_FORWARD(name##A) MBI_FORWARD(name##W)
FORWARD_BOTH(IDirectInputDevice) FORWARD_BOTH(IDirectInputDevice2) FORWARD_BOTH(IDirectInputDevice7) FORWARD_BOTH(IDirectInputDevice8)
FORWARD_BOTH(IDirectInput) FORWARD_BOTH(IDirectInput2) FORWARD_BOTH(IDirectInput7) FORWARD_BOTH(IDirectInput8)

#define INTERFACES(S, T, device1, device2, device7, device8, input1, input2, input7, input8) \
struct IDirectInputDevice##S : IUnknown { \
    virtual HRESULT GetCapabilities(DIDEVCAPS *caps) = 0; \
    virtual HRESULT EnumObjects(EnumObjectsCallback<T> callback, void *context, DWORD flags) = 0; \
    virtual HRESULT GetProperty(uintptr_t property, DIPROPHEADER *header) = 0; \
    virtual HRESULT SetProperty(uintptr_t property, const DIPROPHEADER *header) = 0; \
    virtual HRESULT Acquire() = 0; \
    virtual HRESULT Unacquire() = 0; \
    virtual HRESULT GetDeviceState(DWORD size, void *data) = 0; \
    virtual HRESULT GetDeviceData(DWORD size, DIDEVICEOBJECTDATA *data, DWORD *count, DWORD flags) = 0; \
    virtual HRESULT SetDataFormat(const DIDATAFORMAT *format) = 0; \
    virtual HRESULT SetEventNotification(HANDLE event) = 0; \
    virtual HRESULT SetCooperativeLevel(HWND window, DWORD flags) = 0; \
    virtual HRESULT GetObjectInfo(mbi::io<DIDEVICEOBJECTINSTANCE<T>> out, DWORD object, DWORD how) = 0; \
    virtual HRESULT GetDeviceInfo(mbi::io<DIDEVICEINSTANCE<T>> out) = 0; \
    virtual HRESULT RunControlPanel(HWND owner, DWORD flags) = 0; \
    virtual HRESULT Initialize(HANDLE module, DWORD version, const GUID &device) = 0; \
}; \
MBI_INTERFACE(IDirectInputDevice##S, IUnknown, device1, GetCapabilities, EnumObjects, GetProperty, SetProperty, Acquire, Unacquire, GetDeviceState, GetDeviceData, SetDataFormat, SetEventNotification, SetCooperativeLevel, GetObjectInfo, GetDeviceInfo, RunControlPanel, Initialize) \
struct IDirectInputDevice2##S : IDirectInputDevice##S { \
    virtual HRESULT CreateEffect(const GUID &kind, const void *effect, IDirectInputEffect **out, IUnknown *outer) = 0; \
    virtual HRESULT EnumEffects(EnumEffectsCallback<T> callback, void *context, DWORD kind) = 0; \
    virtual HRESULT GetEffectInfo(mbi::io<DIEFFECTINFO<T>> out, const GUID &kind) = 0; \
    virtual HRESULT GetForceFeedbackState(DWORD *out) = 0; \
    virtual HRESULT SendForceFeedbackCommand(DWORD command) = 0; \
    virtual HRESULT EnumCreatedEffectObjects(EnumCreatedCallback callback, void *context, DWORD flags) = 0; \
    virtual HRESULT Escape(void *what) = 0; \
    virtual HRESULT Poll() = 0; \
    virtual HRESULT SendDeviceData(DWORD size, const DIDEVICEOBJECTDATA *data, DWORD *count, DWORD flags) = 0; \
}; \
MBI_INTERFACE(IDirectInputDevice2##S, IDirectInputDevice##S, device2, CreateEffect, EnumEffects, GetEffectInfo, GetForceFeedbackState, SendForceFeedbackCommand, EnumCreatedEffectObjects, Escape, Poll, SendDeviceData) \
struct IDirectInputDevice7##S : IDirectInputDevice2##S { \
    virtual HRESULT EnumEffectsInFile(const T *file, void *callback, void *context, DWORD flags) = 0; \
    virtual HRESULT WriteEffectToFile(const T *file, DWORD count, void *effects, DWORD flags) = 0; \
}; \
MBI_INTERFACE(IDirectInputDevice7##S, IDirectInputDevice2##S, device7, EnumEffectsInFile, WriteEffectToFile) \
struct IDirectInputDevice8##S : IDirectInputDevice7##S { \
    virtual HRESULT BuildActionMap(void *format, const T *user, DWORD flags) = 0; \
    virtual HRESULT SetActionMap(void *format, const T *user, DWORD flags) = 0; \
    virtual HRESULT GetImageInfo(void *out) = 0; \
}; \
MBI_INTERFACE(IDirectInputDevice8##S, IDirectInputDevice7##S, device8, BuildActionMap, SetActionMap, GetImageInfo) \
struct IDirectInput##S : IUnknown { \
    virtual HRESULT CreateDevice(const GUID &device, IDirectInputDevice8##S **out, IUnknown *outer) = 0; \
    virtual HRESULT EnumDevices(DWORD kind, EnumDevicesCallback<T> callback, void *context, DWORD flags) = 0; \
    virtual HRESULT GetDeviceStatus(const GUID &device) = 0; \
    virtual HRESULT RunControlPanel(HWND owner, DWORD flags) = 0; \
    virtual HRESULT Initialize(HANDLE module, DWORD version) = 0; \
}; \
MBI_INTERFACE(IDirectInput##S, IUnknown, input1, CreateDevice, EnumDevices, GetDeviceStatus, RunControlPanel, Initialize) \
struct IDirectInput2##S : IDirectInput##S { virtual HRESULT FindDevice(const GUID &kind, const T *name, GUID *instance) = 0; }; \
MBI_INTERFACE(IDirectInput2##S, IDirectInput##S, input2, FindDevice) \
struct IDirectInput7##S : IDirectInput2##S { virtual HRESULT CreateDeviceEx(const GUID &device, const GUID &iid, mbi::any out, IUnknown *outer) = 0; }; \
MBI_INTERFACE(IDirectInput7##S, IDirectInput2##S, input7, CreateDeviceEx) \
struct IDirectInput8##S : IDirectInput2##S { \
    virtual HRESULT EnumDevicesBySemantics(const T *user, void *format, BOOL (*callback)(const DIDEVICEINSTANCE<T> *, IDirectInputDevice8##S *, DWORD, DWORD, void *), void *context, DWORD flags) = 0; \
    virtual HRESULT ConfigureDevices(void *callback, void *params, DWORD flags, void *context) = 0; \
}; \
MBI_INTERFACE(IDirectInput8##S, IDirectInput2##S, input8, EnumDevicesBySemantics, ConfigureDevices)

INTERFACES(A, char, "5944E680-C92E-11CF-BFC7-444553540000", "5944E682-C92E-11CF-BFC7-444553540000", "57D7C6BC-2356-11D3-8E9D-00C04F6844AE", "54D41080-DC15-4833-A41B-748F73A38179",
    "89521360-AA8A-11CF-BFC7-444553540000", "5944E662-C92E-11CF-BFC7-444553540000", "9A4CB684-236D-11D3-8E9D-00C04F6844AE", "BF798030-483A-4DA2-AA99-5D64ED369700")
INTERFACES(W, WCHAR, "5944E681-C92E-11CF-BFC7-444553540000", "5944E683-C92E-11CF-BFC7-444553540000", "57D7C6BD-2356-11D3-8E9D-00C04F6844AE", "54D41081-DC15-4833-A41B-748F73A38179",
    "89521361-AA8A-11CF-BFC7-444553540000", "5944E663-C92E-11CF-BFC7-444553540000", "9A4CB685-236D-11D3-8E9D-00C04F6844AE", "BF798031-483A-4DA2-AA99-5D64ED369700")

namespace {

constexpr HRESULT DI_NOEFFECT = 1, DI_BUFFEROVERFLOW = 1, DIERR_DEVICENOTREG = hr(0x80040154), DIERR_OBJECTNOTFOUND = hr(0x80070002), DIERR_INPUTLOST = hr(0x8007001E),
    DIERR_ACQUIRED = hr(0x800700AA), DIERR_NOTACQUIRED = hr(0x8007000C), DIERR_NOTBUFFERED = hr(0x80040207), DIERR_OLDVERSION = hr(0x8007047E), DIERR_BETAVERSION = hr(0x80070481),
    DIERR_UNPLUGGED = hr(0x80040209);
constexpr DWORD RELAXIS = 1, ABSAXIS = 2, PSHBUTTON = 4, POV = 0x10, ANYINSTANCE = 0xFFFF00, ALIAS_FF = 0x03000000, OPTIONAL = 0x80000000;
constexpr DWORD EXCLUSIVE = 1, NONEXCLUSIVE = 2, FOREGROUND = 4, BACKGROUND = 8;
constexpr DWORD BY_DEVICE = 0, BY_OFFSET = 1, BY_ID = 2, BY_USAGE = 3;
constexpr DWORD AUTO = 0xFFFFFFFF, INFINITE_RANGE = 0x80000000;
constexpr GUID axis_guid(uint32_t a) { GUID g = mbi::guid_of("A36D02E0-C9F3-11CF-BFC7-444553540000"); g.a = a; return g; }
constexpr GUID X_AXIS = axis_guid(0xA36D02E0), Y_AXIS = axis_guid(0xA36D02E1), Z_AXIS = axis_guid(0xA36D02E2), RZ_AXIS = axis_guid(0xA36D02E3), SLIDER = axis_guid(0xA36D02E4), BUTTON = axis_guid(0xA36D02F0), POV_HAT = axis_guid(0xA36D02F2),
    RX_AXIS = axis_guid(0xA36D02F4), RY_AXIS = axis_guid(0xA36D02F5), KEY = mbi::guid_of("55728220-D33C-11CF-BFC7-444553540000");

constexpr DWORD FF_ACTUATOR = 0x01000000, FF_TRIGGER = 0x02000000;
DWORD type_of(const Control &c) { return (c.kind == Control::axis ? (c.relative ? RELAXIS : ABSAXIS) : c.kind == Control::pov ? POV : PSHBUTTON) | static_cast<DWORD>(c.instance) << 8; }
// What takes part in force feedback, as DIDFT_FFACTUATOR and DIDFT_FFEFFECTTRIGGER.
DWORD force_of(Source &s, uint32_t i) { return s.takes_force(i) ? FF_ACTUATOR : s.has_forces() && s.controls[i].kind == Control::button ? FF_TRIGGER : 0; }
GUID guid_of(const Source &s, const Control &c) {
    if (c.kind == Control::button) return s.kind == Source::keyboard ? KEY : BUTTON;
    if (c.kind == Control::pov) return POV_HAT;
    if (c.page == 2) return c.usage == 0xC8 ? X_AXIS : c.usage == 0xC4 ? Y_AXIS : c.usage == 0xC5 ? RZ_AXIS : SLIDER;   // of a wheel: the turn, the gas and the brake
    switch (c.usage) { case 0x30: return X_AXIS; case 0x31: return Y_AXIS; case 0x32: return Z_AXIS; case 0x33: return RX_AXIS; case 0x34: return RY_AXIS; case 0x35: return RZ_AXIS; case 0x38: return s.kind == Source::mouse ? Z_AXIS : SLIDER; }
    return SLIDER;
}
// Where a control is in the device's own format: as in DIMOUSESTATE2, the keyboard's 256 bytes and DIJOYSTATE2.
DWORD offset_of(const Source &s, size_t index) {
    auto &c = s.controls[index];
    if (s.kind == Source::keyboard) return c.instance;
    if (s.kind == Source::mouse) return c.kind == Control::axis ? 4u * c.instance : 12u + c.instance - 3;
    return c.kind == Control::axis ? 4u * c.instance : c.kind == Control::pov ? 32u + 4 * c.instance : 48u + c.instance;
}
// The kind of device for version 8, or for the earlier ones.
DWORD device_type(const Source &s, bool old) {
    switch (s.kind) {
    case Source::mouse: return old ? 0x202 : 0x212;
    case Source::keyboard: return old ? 0x403 : 0x413;
    case Source::pad: return old ? 0x10404 : 0x10215;
    case Source::stick: return old ? 0x10204 : 0x10214;
    case Source::wheel: return old ? 0x10604 : 0x10316;
    default: return old ? 0x10001 : 0x10111;
    }
}
template <class T> void text(T *to, size_t room, const std::string &s) {
    if constexpr (sizeof(T) == 1) { size_t n = std::min(room - 1, s.size()); memcpy(to, s.data(), n); to[n] = 0; }
    else { auto w = widen(s); size_t n = std::min(room - 1, w.size()); memcpy(to, w.data(), 2 * n); to[n] = 0; }
}
template <class T> bool instance_info(Source &s, bool old, DIDEVICEINSTANCE<T> *out) {
    // The structure of version 3 ends before guidFFDriver.
    constexpr DWORD whole = sizeof(DIDEVICEINSTANCE<T>), small = offsetof(DIDEVICEINSTANCE<T>, guidFFDriver);
    if (!out || (out->dwSize != whole && out->dwSize != small)) return false;
    DWORD size = out->dwSize;
    memset(out, 0, size);
    out->dwSize = size;
    out->guidInstance = s.instance;
    out->guidProduct = s.product;
    out->dwDevType = device_type(s, old);
    text(out->tszInstanceName, 260, s.name);
    text(out->tszProductName, 260, s.name);
    if (size == whole && s.kind != Source::mouse && s.kind != Source::keyboard) { out->wUsagePage = s.page; out->wUsage = s.usage; }
    if (size == whole && s.has_forces()) out->guidFFDriver = mbi::guid_of("4D617374-666F-7263-8000-000000000001");      // there is one; nothing loads it
    return true;
}
std::shared_ptr<Source> find(const GUID &g) {
    std::shared_ptr<Source> by_product;
    for (auto &s : sources()) {
        if (s->instance == g || (s->kind == Source::keyboard && g == mbi::guid_of("6F1D2B82-D5A0-11CF-BFC7-444553540000")) || (s->kind == Source::mouse && g == mbi::guid_of("6F1D2B80-D5A0-11CF-BFC7-444553540000"))) return s;
        if (!by_product && s->product == g) by_product = s;
    }
    return by_product;
}
uint64_t program(const char *name, const char *types, std::initializer_list<uint64_t> a) {
    mbi_addr f = program_function("user32.dll", name);
    return f ? host->call_program(f, types, a.begin()) : 0;
}

class Device final : public Object<IDirectInputDevice8A, IDirectInputDevice8W> {
    struct Slot { DWORD offset; uint32_t control; bool absolute_zero; };        // what the program wants, and which control that is, or ~0
    struct Range { LONG min = 0, max = 0xFFFF; DWORD dead = 0, full = 10000; uint64_t data = 0; };
    std::shared_ptr<Source> source;
    bool old;
    uint64_t hears = 0;
    std::mutex lock;
    std::vector<Slot> slots;
    std::vector<int> slot_of;           // of each control, or -1
    std::vector<Range> ranges;          // of each control
    DWORD size = 0;                     // of the program's structure; 0 before SetDataFormat
    bool relative;                      // whether the axes give how far they went
    bool acquired = false, lost = false, taken = false;
    std::vector<LONG> now, moved;       // of each control: its value, and what a relative one went since it was last asked
    std::vector<DIDEVICEOBJECTDATA> ring;
    size_t first = 0, count = 0, room = 0;
    bool overflow = false;
    Waitable event;
    HWND window = 0;
    DWORD level = 0;
    std::shared_ptr<Forces> forces;     // of a source with motors
    LONG centered = 0;
    std::string user;                   // whom an action map was set for
    static std::atomic<DWORD> sequence;

    LONG scaled(uint32_t c, LONG v) const {
        auto &k = source->controls[c];
        auto &r = ranges[c];
        if (k.kind != Control::axis || k.relative) return v;
        double low = k.min, high = k.max;
        if (high <= low) return v;
        if (r.dead || r.full != 10000) {
            double middle = (low + high) / 2, half = (high - low) / 2, t = (v - middle) / half, dead = r.dead / 10000.0, full = std::max(r.full / 10000.0, dead + 1e-6), a = std::fabs(t);
            t = a <= dead ? 0 : a >= full ? std::copysign(1, t) : std::copysign((a - dead) / (full - dead), t);
            return static_cast<LONG>(std::lround((static_cast<double>(r.min) + r.max) / 2 + t * (static_cast<double>(r.max) - r.min) / 2));
        }
        return static_cast<LONG>(r.min + (static_cast<int64_t>(v) - k.min) * (static_cast<int64_t>(r.max) - r.min) / (static_cast<int64_t>(k.max) - k.min));
    }
    DWORD shown(uint32_t c, LONG v) const { return source->controls[c].kind == Control::button ? (v ? 0x80 : 0) : static_cast<DWORD>(scaled(c, v)); }
    // A source's change, on its thread.
    void changed(const std::vector<Source::Change> &changes, DWORD time) {
        std::lock_guard g(lock);
        if (!acquired) return;
        DWORD number = ++sequence;
        bool any = false;
        for (auto &c : changes) {
            auto &k = source->controls[c.control];
            LONG before = now[c.control];
            if (k.relative) { moved[c.control] += c.value; now[c.control] += c.value; } else { moved[c.control] += scaled(c.control, c.value) - scaled(c.control, before); now[c.control] = c.value; }
            int s = slot_of[c.control];
            if (s < 0) continue;
            any = true;
            if (!room) continue;
            if (count == room) { overflow = true; first = (first + 1) % room; count--; }        // the oldest goes
            LONG v = k.kind != Control::axis ? c.value : k.relative ? (relative ? c.value : now[c.control]) : relative ? scaled(c.control, c.value) - scaled(c.control, before) : c.value;
            DWORD data = k.kind != Control::axis || (!k.relative && !relative) ? shown(c.control, v) : static_cast<DWORD>(v);
            ring[(first + count++) % room] = { slots[static_cast<size_t>(s)].offset, data, time, number, ranges[c.control].data };
        }
        if (any) event.set();
    }
    // The control that a property's header means, or ~0; `all` for the whole device.
    uint32_t which(const DIPROPHEADER *h, bool &all) const {
        all = h->dwHow == BY_DEVICE;
        if (all) return ~0u;
        return object(h->dwObj, h->dwHow);
    }
    uint32_t object(DWORD what, DWORD how) const {
        auto &c = source->controls;
        for (uint32_t i = 0; i < c.size(); i++) {
            if (how == BY_ID && (type_of(c[i]) & 0xFFFFFF) == (what & 0xFFFFFF)) return i;
            if (how == BY_USAGE && (static_cast<DWORD>(c[i].usage) << 16 | c[i].page) == what) return i;
            if (how == BY_OFFSET && (size ? slot_of[i] >= 0 && slots[static_cast<size_t>(slot_of[i])].offset == what : offset_of(*source, i) == what)) return i;
        }
        return ~0u;
    }
    bool in_front() const {
        if (!window || level & BACKGROUND) return true;
        mbi_window w = {};
        w.size = sizeof w;
        return host->window_info(window, &w) == MBI_OK && w.active;
    }
    static void window_event(void *context, mbi_hwnd, mbi_window_event e) {
        auto *d = static_cast<Device *>(context);
        if (e != MBI_WINDOW_DEACTIVATED && e != MBI_WINDOW_DESTROYED) return;
        std::lock_guard g(d->lock);
        if (d->acquired && d->level & FOREGROUND) { d->acquired = false; d->lost = true; d->event.set(); if (d->forces) d->forces->hold(false); }
        if (d->level & EXCLUSIVE && host->size > offsetof(mbi_host, input_exclusive)) host->input_exclusive(0);
        // Its letting go isn't heard by a program that isn't in front.
        release_keys();
    }
    void forget_window() { if (window) host->window_events_end(window, window_event, this); window = 0; }
    // With the mouse for itself alone, a program doesn't see the pointer, which stays where it is.
    void hold_mouse(bool on) {
        if (level & EXCLUSIVE && host->size > offsetof(mbi_host, input_exclusive)) {
            static std::atomic<uint32_t> held;
            uint32_t mine = source->kind == Source::mouse ? 1 : source->kind == Source::keyboard ? 2 : 0;
            if (mine) host->input_exclusive(on ? held |= mine : held &= ~mine);
        }
        if (source->kind != Source::mouse || on == taken || (on && !(level & EXCLUSIVE))) return;
        taken = on;
        int32_t r[4] = {};
        if (on) program("GetWindowRect", "ik{out:i32*=4}", { window, reinterpret_cast<uint64_t>(r) });
        program("ShowCursor", "ii", { on ? 0ull : 1ull });
        program("ClipCursor", "i{in:i32*=4}", { on && r[2] > r[0] ? reinterpret_cast<uint64_t>(r) : 0 });
    }

public:
    Device(std::shared_ptr<Source> s, bool old) : source(std::move(s)), old(old), relative(source->kind == Source::mouse) {
        size_t n = source->controls.size();
        slot_of.assign(n, -1);
        ranges.resize(n);
        now.resize(n);
        moved.resize(n);
        hears = source->listen([this](const std::vector<Source::Change> &c, DWORD t) { changed(c, t); });
        if (!source->has_forces()) return;
        forces = std::make_shared<Forces>(source);
        forces->control = [this](DWORD what, DWORD how) { return object(what, how); };
        forces->name = [this](uint32_t c, DWORD how) { return how == BY_ID ? type_of(source->controls[c]) | force_of(*source, c) : size && slot_of[c] >= 0 ? slots[static_cast<size_t>(slot_of[c])].offset : offset_of(*source, c); };
    }
    ~Device() override { if (forces) forces->close(); source->unlisten(hears); hold_mouse(false); forget_window(); }

    HRESULT GetCapabilities(DIDEVCAPS *out) override {
        if (!out || (out->dwSize != sizeof *out && out->dwSize != 24)) return E_INVALIDARG;
        DWORD n = out->dwSize;
        memset(out, 0, n);
        out->dwSize = n;
        out->dwFlags = source->there() ? 1 : 0;     // DIDC_ATTACHED
        out->dwDevType = device_type(*source, old);
        for (auto &c : source->controls) (c.kind == Control::axis ? out->dwAxes : c.kind == Control::pov ? out->dwPOVs : out->dwButtons)++;
        if (forces) { out->dwFlags |= 0x100 | forces->features(); if (n == sizeof *out) { out->dwFFSamplePeriod = out->dwFFMinTimeResolution = 8000; out->dwFFDriverVersion = 1; } }      // DIDC_FORCEFEEDBACK
        return S_OK;
    }
    template <class T> bool object_info(uint32_t i, DIDEVICEOBJECTINSTANCE<T> *out) {
        constexpr DWORD whole = sizeof(DIDEVICEOBJECTINSTANCE<T>), small = offsetof(DIDEVICEOBJECTINSTANCE<T>, dwFFMaxForce);
        if (!out || (out->dwSize != whole && out->dwSize != small)) return false;
        DWORD n = out->dwSize;
        auto &c = source->controls[i];
        memset(out, 0, n);
        out->dwSize = n;
        out->guidType = guid_of(*source, c);
        out->dwOfs = size && slot_of[i] >= 0 ? slots[static_cast<size_t>(slot_of[i])].offset : offset_of(*source, i);
        DWORD f = force_of(*source, i);
        out->dwType = type_of(c) | f;
        out->dwFlags = (c.kind == Control::axis ? 0x100 : 0) | f >> 24;     // DIDOI_ASPECTPOSITION, FFACTUATOR and FFEFFECTTRIGGER
        text(out->tszName, 260, c.name);
        if (n == whole) { out->wUsagePage = c.page; out->wUsage = c.usage; }
        return true;
    }
    template <class T> HRESULT objects(EnumObjectsCallback<T> callback, void *context, DWORD flags) {
        if (!callback) return E_INVALIDARG;
        for (uint32_t i = 0; i < source->controls.size(); i++) {
            DWORD t = type_of(source->controls[i]);
            if (flags & 0xFF && !(flags & t & 0xFF)) continue;
            if (flags & ALIAS_FF & ~force_of(*source, i)) continue;
            if ((flags & ANYINSTANCE) != 0 && (flags & ANYINSTANCE) != ANYINSTANCE && (flags & ANYINSTANCE) != (t & ANYINSTANCE)) continue;
            DIDEVICEOBJECTINSTANCE<T> o = {};
            o.dwSize = sizeof o;
            object_info(i, &o);
            if (!callback(&o, context)) break;
        }
        return S_OK;
    }
    HRESULT EnumObjects(EnumObjectsCallback<char> c, void *x, DWORD f) override { return objects<char>(c, x, f); }
    HRESULT EnumObjects(EnumObjectsCallback<WCHAR> c, void *x, DWORD f) override { return objects<WCHAR>(c, x, f); }

    // The properties, by number, as MAKEDIPROP makes them.
    HRESULT GetProperty(uintptr_t property, DIPROPHEADER *h) override {
        if (!h || h->dwHeaderSize != sizeof *h || h->dwSize < 20) return E_INVALIDARG;
        std::lock_guard g(lock);
        bool all;
        uint32_t c = which(h, all);
        auto *d = reinterpret_cast<LONG *>(h + 1);
        bool one = !all && c != ~0u;
        const size_t word = host->narrow ? 4 : 8;        // of uAppData, a UINT_PTR
        auto wide = [&](const std::string &s) { if (h->dwSize < 16 + 520) return E_INVALIDARG; text(reinterpret_cast<WCHAR *>(d), 260, s); return S_OK; };
        switch (property) {
        case 1: if (!all) return E_INVALIDARG; *d = static_cast<LONG>(room); return S_OK;
        case 2: if (!all) return E_INVALIDARG; *d = relative; return S_OK;
        case 3: if (!one) return all ? E_NOTIMPL : DIERR_OBJECTNOTFOUND; *d = source->kind == Source::mouse && c == 2 ? 120 : 1; return S_OK;
        case 4: case 18: case 19:
            if (!one) return all ? E_NOTIMPL : DIERR_OBJECTNOTFOUND;
            if (h->dwSize < 24) return E_INVALIDARG;
            if (source->controls[c].relative) { d[0] = static_cast<LONG>(INFINITE_RANGE); d[1] = 0x7FFFFFFF; }
            else if (property == 4 && source->controls[c].kind == Control::axis) { d[0] = ranges[c].min; d[1] = ranges[c].max; }
            else { d[0] = source->controls[c].min; d[1] = source->controls[c].max; }
            return S_OK;
        case 5: if (!one) return DIERR_OBJECTNOTFOUND; *d = static_cast<LONG>(ranges[c].dead); return S_OK;
        case 6: if (!one) return DIERR_OBJECTNOTFOUND; *d = static_cast<LONG>(ranges[c].full); return S_OK;
        case 7: if (!all) return E_INVALIDARG; *d = forces ? static_cast<LONG>(forces->gain()) : 10000; return S_OK;
        case 8: if (!forces) return E_NOTIMPL; if (!all) return E_INVALIDARG; if (!acquired || !(level & EXCLUSIVE)) return DIERR_NOTEXCLUSIVEACQUIRED; *d = 0; return S_OK;     // how full it is
        case 9: if (!forces) return E_NOTIMPL; if (!all) return E_INVALIDARG; *d = centered; return S_OK;
        case 12: {
            if (h->dwSize < 16 + 16 + 520) return E_INVALIDARG;
            if (source->path.empty() && source->kind != Source::pad) return E_NOTIMPL;
            auto kind = mbi::guid_of("4D1E55B2-F16F-11CF-88CB-001111000030");       // GUID_DEVINTERFACE_HID
            memcpy(d, &kind, 16);
            char made[128];
            // A program tells XInput's pads by the IG_ in this path, and leaves them to XInput.
            snprintf(made, sizeof made, "\\\\?\\hid#vid_%04x&pid_%04x&ig_%02x#7&%08x&0&0000#{4d1e55b2-f16f-11cf-88cb-001111000030}", PAD_VENDOR, PAD_PRODUCT, source->number, source->instance.a);
            text(reinterpret_cast<WCHAR *>(d + 4), 260, source->path.empty() ? made : source->path);
            return S_OK;
        }
        case 13: case 14: return wide(source->name);
        case 15: if (source->number < 0) return E_NOTIMPL; *d = source->number; return S_OK;
        case 20: return one ? wide(source->controls[c].name) : DIERR_OBJECTNOTFOUND;
        case 22: { if (!one) return DIERR_OBJECTNOTFOUND; if (h->dwSize < 16 + word) return E_INVALIDARG; memcpy(d, &ranges[c].data, word); return S_OK; }
        case 23: if (!one || source->kind != Source::keyboard) return E_NOTIMPL; *d = source->controls[c].instance & 0x80 ? 0xE000 | (source->controls[c].instance & 0x7F) : source->controls[c].instance; return S_OK;
        case 25: if (!all) return E_INVALIDARG; if (user.empty()) return S_FALSE; return wide(user);
        case 24: if (!source->vendor) return E_NOTIMPL; *d = static_cast<LONG>(static_cast<DWORD>(source->model) << 16 | source->vendor); return S_OK;
        }
        return E_NOTIMPL;
    }
    HRESULT SetProperty(uintptr_t property, const DIPROPHEADER *h) override {
        if (!h || h->dwHeaderSize != sizeof *h || h->dwSize < 20) return E_INVALIDARG;
        std::lock_guard g(lock);
        bool all;
        uint32_t c = which(h, all);
        auto *d = reinterpret_cast<const LONG *>(h + 1);
        if (!all && c == ~0u) return DIERR_OBJECTNOTFOUND;
        const size_t word = host->narrow ? 4 : 8;
        auto each = [&](auto what) { for (uint32_t i = 0; i < ranges.size(); i++) if ((all || i == c) && source->controls[i].kind == Control::axis && !source->controls[i].relative) what(ranges[i]); return S_OK; };
        switch (property) {
        case 1:
            if (!all) return E_INVALIDARG;
            if (acquired) return DIERR_ACQUIRED;
            // As much as Windows keeps: 1024 of them.
            room = static_cast<DWORD>(*d) == AUTO ? 1024 : std::min<DWORD>(static_cast<DWORD>(*d), 1024);
            ring.assign(room, {});
            first = count = 0;
            return S_OK;
        case 2: if (!all || (*d != 0 && *d != 1)) return E_INVALIDARG; if (acquired) return DIERR_ACQUIRED; relative = *d == 1; return S_OK;
        case 4: if (h->dwSize < 24 || d[0] > d[1]) return E_INVALIDARG; if (!all && source->controls[c].relative) return E_NOTIMPL; return each([&](Range &r) { r.min = d[0]; r.max = d[1]; });
        case 5: if (static_cast<DWORD>(*d) > 10000) return E_INVALIDARG; return each([&](Range &r) { r.dead = static_cast<DWORD>(*d); });
        case 6: if (static_cast<DWORD>(*d) > 10000) return E_INVALIDARG; return each([&](Range &r) { r.full = static_cast<DWORD>(*d); });
        case 7: if (!all || static_cast<DWORD>(*d) > 10000) return E_INVALIDARG; if (!forces) return DI_NOEFFECT; forces->gain(static_cast<DWORD>(*d)); return S_OK;
        case 9: if (!forces) return E_NOTIMPL; if (!all || (*d != 0 && *d != 1)) return E_INVALIDARG; if (acquired) return DIERR_ACQUIRED; centered = *d; return S_OK;      // for a wheel; no motor turns a pad's sticks
        case 10: case 11: case 21: return S_OK;     // calibration: these controls come calibrated
        case 13: case 14: return S_OK;
        case 22: { if (h->dwSize < 16 + word) return E_INVALIDARG; uint64_t v = 0; memcpy(&v, d, word); for (uint32_t i = 0; i < ranges.size(); i++) if (all || i == c) ranges[i].data = v; return S_OK; }
        }
        return E_NOTIMPL;
    }

    HRESULT Acquire() override {
        if (!source->there()) return DIERR_UNPLUGGED;
        if (!in_front()) return E_ACCESSDENIED;
        auto values = source->values();
        {
            std::lock_guard g(lock);
            if (!size) return E_INVALIDARG;
            if (acquired) return S_FALSE;
            now = values;
            moved.assign(now.size(), 0);
            first = count = 0;
            overflow = false;
            acquired = true;
            lost = false;
            if (forces && level & EXCLUSIVE) { forces->center(centered); forces->hold(true); }
        }
        hold_mouse(true);
        return S_OK;
    }
    HRESULT Unacquire() override {
        { std::lock_guard g(lock); lost = false; if (!acquired) return DI_NOEFFECT; acquired = false; if (forces) forces->hold(false); }
        hold_mouse(false);
        return S_OK;
    }
    // Why the device can't be read now: the lock is held. Input is lost once, and then the device isn't acquired.
    HRESULT readable() {
        if (acquired && !source->there()) { acquired = false; lost = true; if (forces) forces->hold(false); }
        if (acquired) return S_OK;
        bool was = std::exchange(lost, false);
        return was ? DIERR_INPUTLOST : DIERR_NOTACQUIRED;
    }
    HRESULT GetDeviceState(DWORD n, void *out) override {
        if (!out) return E_INVALIDARG;
        HRESULT r;
        {
            std::lock_guard g(lock);
            r = readable();
            if (r == S_OK) {
                if (n != size) return E_INVALIDARG;
                auto *to = static_cast<uint8_t *>(out);
                memset(to, 0, n);
                for (auto &s : slots) {
                    if (s.control == ~0u) { if (s.absolute_zero) { DWORD none = AUTO; memcpy(to + s.offset, &none, 4); } continue; }        // a hat that isn't there points nowhere
                    auto &c = source->controls[s.control];
                    if (c.kind == Control::button) { to[s.offset] = now[s.control] ? 0x80 : 0; continue; }
                    LONG v = c.kind == Control::axis && relative ? moved[s.control] : static_cast<LONG>(shown(s.control, now[s.control]));
                    memcpy(to + s.offset, &v, 4);
                }
                for (auto &m : moved) m = 0;
            }
        }
        if (r != S_OK) hold_mouse(false);
        return r;
    }
    HRESULT GetDeviceData(DWORD n, DIDEVICEOBJECTDATA *out, DWORD *many, DWORD flags) override {
        // The structure of version 3 has no uAppData, and in a 32-bit program that has 4 bytes, the low ones here.
        if (!many || (n != (host->narrow ? 20 : sizeof(DIDEVICEOBJECTDATA)) && n != 16)) return E_INVALIDARG;
        std::lock_guard g(lock);
        if (!room) return DIERR_NOTBUFFERED;
        if (HRESULT r = readable()) return r;
        DWORD take = static_cast<DWORD>(std::min<size_t>(*many, count));
        if (out) for (DWORD i = 0; i < take; i++) memcpy(reinterpret_cast<uint8_t *>(out) + static_cast<size_t>(i) * n, &ring[(first + i) % room], n);
        *many = take;
        HRESULT r = overflow ? DI_BUFFEROVERFLOW : S_OK;
        if (!(flags & 1)) { first = (first + take) % room; count -= take; overflow = false; }
        return r;
    }
    HRESULT SetDataFormat(const DIDATAFORMAT *f) override {
        if (!f || f->dwSize != sizeof *f || f->dwObjSize != (host->narrow ? 16 : sizeof(DIOBJECTDATAFORMAT)) || f->dwDataSize & 3 || !f->dwDataSize || (f->dwNumObjs && !f->rgodf)) return E_INVALIDARG;
        std::lock_guard g(lock);
        if (acquired) return DIERR_ACQUIRED;
        auto &c = source->controls;
        std::vector<Slot> s;
        std::vector<int> of(c.size(), -1);
        for (DWORD i = 0; i < f->dwNumObjs; i++) {
            auto &w = f->rgodf[i];
            bool wide = (w.dwType & 0xF) != 0 && !(w.dwType & 3);      // a button is a byte
            if (w.dwOfs + (wide ? 1 : 4) > f->dwDataSize && !(w.dwType & OPTIONAL)) return E_INVALIDARG;
            uint32_t found = ~0u;
            for (uint32_t k = 0; k < c.size() && found == ~0u; k++) {
                DWORD t = type_of(c[k]);
                if (of[k] >= 0 || !(w.dwType & t & 0xFF)) continue;
                if ((w.dwType & ANYINSTANCE) != ANYINSTANCE && (w.dwType & ANYINSTANCE) != (t & ANYINSTANCE)) continue;
                if (w.dwType & ALIAS_FF & ~force_of(*source, k)) continue;
                if (w.pguid && *w.pguid != guid_of(*source, c[k])) continue;
                found = k;
            }
            if (found == ~0u && !(w.dwType & OPTIONAL)) return E_INVALIDARG;
            if (found != ~0u) of[found] = static_cast<int>(s.size());
            s.push_back({ w.dwOfs, found, (w.dwType & POV) != 0 && w.dwOfs + 4 <= f->dwDataSize });
        }
        slots = std::move(s);
        slot_of = std::move(of);
        size = f->dwDataSize;
        if (f->dwFlags & 3) relative = (f->dwFlags & 2) != 0;
        return S_OK;
    }
    HRESULT SetEventNotification(HANDLE h) override {
        std::lock_guard g(lock);
        if (acquired) return DIERR_ACQUIRED;
        event = Waitable(h);
        return h && !event ? E_INVALIDARG : S_OK;
    }
    HRESULT SetCooperativeLevel(HWND w, DWORD f) override {
        if (!(f & EXCLUSIVE) == !(f & NONEXCLUSIVE) || !(f & FOREGROUND) == !(f & BACKGROUND)) return E_INVALIDARG;
        if (f & EXCLUSIVE && f & BACKGROUND && (source->kind == Source::mouse || source->kind == Source::keyboard)) return E_NOTIMPL;
        if (!w && !(f & BACKGROUND && f & NONEXCLUSIVE)) return hr(0x80070006);         // E_HANDLE
        // Only the top-level window is made active.
        HWND top = w ? program("GetAncestor", "kkI", { w, 2 }) : 0;
        if (w && !top) return hr(0x80070006);
        { std::lock_guard g(lock); if (acquired) return DIERR_ACQUIRED; level = f; }
        if (top != window) {
            forget_window();
            if (top && host->window_events(top, window_event, this) == MBI_OK) window = top;
        }
        return S_OK;
    }
    template <class T> HRESULT object_of(DIDEVICEOBJECTINSTANCE<T> *out, DWORD what, DWORD how) {
        std::lock_guard g(lock);
        uint32_t i = object(what, how);
        if (i == ~0u) return DIERR_OBJECTNOTFOUND;
        return object_info(i, out) ? S_OK : E_INVALIDARG;
    }
    HRESULT GetObjectInfo(mbi::io<DIDEVICEOBJECTINSTANCE<char>> out, DWORD what, DWORD how) override { return object_of(out.to, what, how); }
    HRESULT GetObjectInfo(mbi::io<DIDEVICEOBJECTINSTANCE<WCHAR>> out, DWORD what, DWORD how) override { return object_of(out.to, what, how); }
    HRESULT GetDeviceInfo(mbi::io<DIDEVICEINSTANCE<char>> out) override { return instance_info(*source, old, out.to) ? S_OK : E_INVALIDARG; }
    HRESULT GetDeviceInfo(mbi::io<DIDEVICEINSTANCE<WCHAR>> out) override { return instance_info(*source, old, out.to) ? S_OK : E_INVALIDARG; }
    HRESULT RunControlPanel(HWND, DWORD) override { return S_OK; }
    HRESULT Initialize(HANDLE, DWORD, const GUID &) override { return S_OK; }

    HRESULT CreateEffect(const GUID &kind, const void *effect, IDirectInputEffect **out, IUnknown *outer) override {
        if (!out) return E_POINTER;
        *out = nullptr;
        if (outer) return CLASS_E_NOAGGREGATION;
        return forces ? forces->create(kind, effect, out) : E_NOTIMPL;
    }
    template <class T> bool effect_info(const EffectKind &k, DIEFFECTINFO<T> *out) {
        if (!out || out->dwSize != sizeof *out) return false;
        *out = { sizeof *out, k.id, k.type | forces->features(k), 0x3FF, 0x3FF, {} };       // every parameter can be set, and changed as it plays
        text(out->tszName, 260, k.name);
        return true;
    }
    template <class T> HRESULT effects(EnumEffectsCallback<T> callback, void *context, DWORD kind) {
        if (!callback) return E_INVALIDARG;
        for (size_t i = 0; forces && i < effect_kind_count; i++) {
            if (!forces->plays(effect_kinds[i])) continue;
            DIEFFECTINFO<T> e = {};
            e.dwSize = sizeof e;
            effect_info(effect_kinds[i], &e);
            if ((!(kind & 0xFF) || (kind & 0xFF) == effect_kinds[i].type) && !(kind & 0xFF00 & ~e.dwEffType) && !callback(&e, context)) break;
        }
        return S_OK;
    }
    HRESULT EnumEffects(EnumEffectsCallback<char> c, void *x, DWORD k) override { return effects<char>(c, x, k); }
    HRESULT EnumEffects(EnumEffectsCallback<WCHAR> c, void *x, DWORD k) override { return effects<WCHAR>(c, x, k); }
    template <class T> HRESULT info_of(DIEFFECTINFO<T> *out, const GUID &kind) {
        for (size_t i = 0; forces && i < effect_kind_count; i++) if (effect_kinds[i].id == kind && forces->plays(effect_kinds[i])) return effect_info(effect_kinds[i], out) ? S_OK : E_INVALIDARG;
        return DIERR_DEVICENOTREG;
    }
    HRESULT GetEffectInfo(mbi::io<DIEFFECTINFO<char>> out, const GUID &kind) override { return info_of(out.to, kind); }
    HRESULT GetEffectInfo(mbi::io<DIEFFECTINFO<WCHAR>> out, const GUID &kind) override { return info_of(out.to, kind); }
    HRESULT GetForceFeedbackState(DWORD *out) override { if (!out) return E_INVALIDARG; *out = 0; return forces ? forces->state(*out) : E_NOTIMPL; }
    HRESULT SendForceFeedbackCommand(DWORD what) override { return forces ? forces->command(what) : E_NOTIMPL; }
    HRESULT EnumCreatedEffectObjects(EnumCreatedCallback callback, void *context, DWORD flags) override {
        if (!callback || flags) return E_INVALIDARG;
        if (!forces) return S_OK;
        bool on = true;
        for (auto *e : forces->list()) { if (on) on = callback(e, context) != 0; e->Release(); }
        return S_OK;
    }
    HRESULT Escape(void *) override { return E_NOTIMPL; }
    HRESULT Poll() override {
        std::lock_guard g(lock);
        if (acquired && source->there()) return DI_NOEFFECT;
        if (acquired) { acquired = lost = false; if (forces) forces->hold(false); return DIERR_INPUTLOST; }
        return std::exchange(lost, false) ? DIERR_INPUTLOST : DIERR_NOTACQUIRED;
    }
    HRESULT SendDeviceData(DWORD, const DIDEVICEOBJECTDATA *, DWORD *, DWORD) override { return E_NOTIMPL; }
    HRESULT EnumEffectsInFile(const char *, void *, void *, DWORD) override { return E_NOTIMPL; }
    HRESULT EnumEffectsInFile(const WCHAR *, void *, void *, DWORD) override { return E_NOTIMPL; }
    HRESULT WriteEffectToFile(const char *, DWORD, void *, DWORD) override { return E_NOTIMPL; }
    HRESULT WriteEffectToFile(const WCHAR *, DWORD, void *, DWORD) override { return E_NOTIMPL; }
    // Writes into each action which control of this device it is for.
    HRESULT build(ActionFormat f, DWORD flags) {
        if (!f.good() || flags & ~7u) return E_INVALIDARG;
        auto of = map_actions(*source, f);
        bool any = false;
        for (DWORD i = 0; i < f.count(); i++) {
            auto a = f.action(i);
            if (a.flags() & ACTION_APP_MAPPED) { if (a.device() == source->instance) { a.how() = HOW_APP_REQUESTED; any = true; } continue; }
            // DIDBAM_PRESERVE leaves what is mapped, and DIDBAM_INITIALIZE only takes away.
            if (flags & 1 && a.how() != HOW_UNMAPPED) continue;
            bool mapped = !(flags & 2) && of[i] != ~0u;
            a.device() = mapped ? source->instance : GUID_NULL;
            a.object() = mapped ? type_of(source->controls[of[i]]) : 0;
            a.how() = mapped ? HOW_DEFAULT : HOW_UNMAPPED;
            any |= mapped;
        }
        return any || flags & 2 ? S_OK : DI_NOEFFECT;
    }
    HRESULT BuildActionMap(void *f, const char *, DWORD flags) override { return build({ static_cast<uint8_t *>(f), false }, flags); }
    HRESULT BuildActionMap(void *f, const WCHAR *, DWORD flags) override { return build({ static_cast<uint8_t *>(f), true }, flags); }
    // From now on the device gives a number for each action, in the actions' order.
    HRESULT use(ActionFormat f, const std::string &who, DWORD flags) {
        if (!f.good() || flags & ~3u) return E_INVALIDARG;
        std::lock_guard g(lock);
        if (acquired) return DIERR_ACQUIRED;
        if (flags & 1) { user.clear(); return S_OK; }       // DIDSAM_NOUSER
        std::vector<Slot> s;
        std::vector<int> of(source->controls.size(), -1);
        auto r = ranges;
        for (DWORD i = 0; i < f.count(); i++) {
            auto a = f.action(i);
            if (a.how() == HOW_UNMAPPED || !(a.device() == source->instance)) continue;
            uint32_t c = object(a.object(), BY_ID);
            if (c == ~0u || of[c] >= 0) continue;
            of[c] = static_cast<int>(s.size());
            s.push_back({ i * 4, c, source->controls[c].kind == Control::pov });
            r[c].data = a.data();
            if (source->controls[c].kind == Control::axis && !(a.flags() & ACTION_NO_RANGE) && f.least() < f.most()) { r[c].min = f.least(); r[c].max = f.most(); }
        }
        if (s.empty()) return DI_NOEFFECT;
        slots = std::move(s);
        slot_of = std::move(of);
        ranges = std::move(r);
        size = f.count() * 4;
        user = who;
        room = std::min<DWORD>(f.buffer(), 1024);
        ring.assign(room, {});
        first = count = 0;
        return flags & 2 ? HRESULT(0xB) : S_OK;     // DIDSAM_FORCESAVE: DI_SETTINGSNOTSAVED
    }
    HRESULT SetActionMap(void *f, const char *who, DWORD flags) override { return use({ static_cast<uint8_t *>(f), false }, who ? who : "User", flags); }
    HRESULT SetActionMap(void *f, const WCHAR *who, DWORD flags) override { return use({ static_cast<uint8_t *>(f), true }, who ? narrow(who) : "User", flags); }
    HRESULT GetImageInfo(void *) override { return E_NOTIMPL; }
};
std::atomic<DWORD> Device::sequence{0};

HRESULT make_device(const GUID &g, bool old, Device *&out) {
    auto s = find(g);
    if (!s) return DIERR_DEVICENOTREG;
    out = new Device(std::move(s), old);
    return S_OK;
}
// Whether a device is of what EnumDevices was asked for: a class or a type, by version 8's numbers or the older ones.
bool wanted(const Source &s, DWORD kind, bool old) {
    if (!kind) return true;
    if (old) return kind == (s.kind == Source::mouse ? 2u : s.kind == Source::keyboard ? 3u : s.kind == Source::other ? 1u : 4u);
    if (kind > 4) return kind == (device_type(s, false) & 0xFF);
    return kind == (s.kind == Source::mouse ? 2u : s.kind == Source::keyboard ? 3u : s.kind == Source::other ? 1u : 4u);
}
template <class T> HRESULT list_devices(DWORD kind, EnumDevicesCallback<T> callback, void *context, DWORD flags, bool old) {
    if (!callback) return E_INVALIDARG;
    for (auto &s : sources()) {
        if (flags & 0x100 && !s->has_forces()) continue;     // DIEDFL_FORCEFEEDBACK
        if (!wanted(*s, kind, old)) continue;
        DIDEVICEINSTANCE<T> i = {};
        i.dwSize = sizeof i;
        instance_info(*s, old, &i);
        if (!callback(&i, context)) break;
    }
    return S_OK;
}

// Version 8's object and the earlier ones' differ in the methods after FindDevice, so they are two classes.
#define SHARED(OLD) \
    HRESULT CreateDevice(const GUID &g, IDirectInputDevice8A **out, IUnknown *outer) override { return device(g, out, outer); } \
    HRESULT CreateDevice(const GUID &g, IDirectInputDevice8W **out, IUnknown *outer) override { return device(g, out, outer); } \
    template <class I> HRESULT device(const GUID &g, I **out, IUnknown *outer) { \
        if (!out) return E_POINTER; \
        *out = nullptr; \
        if (outer) return CLASS_E_NOAGGREGATION; \
        Device *d = nullptr; \
        if (HRESULT r = make_device(g, OLD, d)) return r; \
        *out = d; \
        return S_OK; \
    } \
    HRESULT EnumDevices(DWORD k, EnumDevicesCallback<char> c, void *x, DWORD f) override { return list_devices<char>(k, c, x, f, OLD); } \
    HRESULT EnumDevices(DWORD k, EnumDevicesCallback<WCHAR> c, void *x, DWORD f) override { return list_devices<WCHAR>(k, c, x, f, OLD); } \
    HRESULT GetDeviceStatus(const GUID &g) override { return find(g) ? S_OK : DI_NOEFFECT; } \
    HRESULT RunControlPanel(HWND, DWORD) override { return S_OK; } \
    HRESULT Initialize(HANDLE, DWORD) override { return S_OK; } \
    HRESULT FindDevice(const GUID &, const char *n, GUID *out) override { return named(n ? n : "", out); } \
    HRESULT FindDevice(const GUID &, const WCHAR *n, GUID *out) override { return named(n ? narrow(n) : "", out); } \
    static HRESULT named(const std::string &n, GUID *out) { \
        if (!out) return E_INVALIDARG; \
        for (auto &s : sources()) if (s->name == n) { *out = s->instance; return S_OK; } \
        return DIERR_DEVICENOTREG; \
    }

class Input8 final : public Object<IDirectInput8A, IDirectInput8W> {
public:
    SHARED(false)
    // The devices that some of the actions can be mapped to: controllers first, then the mouse and the keyboard.
    template <class T, class I> static HRESULT semantics(ActionFormat f, BOOL (*callback)(const DIDEVICEINSTANCE<T> *, I *, DWORD, DWORD, void *), void *context, DWORD flags) {
        if (!f.good() || !callback) return E_INVALIDARG;
        struct Found { std::shared_ptr<Source> source; DWORD how; };
        std::vector<Found> found;
        auto all = sources();
        std::stable_partition(all.begin(), all.end(), [](auto &s) { return s->kind != Source::mouse && s->kind != Source::keyboard; });
        for (auto &s : all) {
            if (flags & 0x100 && !s->has_forces()) continue;             // DIEDBSFL_FORCEFEEDBACK
            if (flags & 0x4000 && s->kind != Source::other) continue;       // DIEDBSFL_NONGAMINGDEVICES
            DWORD how = 0;
            auto of = map_actions(*s, f);
            // DIEDBS_MAPPEDPRI1 and 2: a genre's semantics have bits for the controls that its games need, and for others.
            for (DWORD i = 0; i < f.count(); i++) if (of[i] != ~0u) how |= f.action(i).semantic() & 0x1000 ? 2 : 1;
            if (how) found.push_back({ s, how });
        }
        for (size_t i = 0; i < found.size(); i++) {
            DIDEVICEINSTANCE<T> d = {};
            d.dwSize = sizeof d;
            instance_info(*found[i].source, false, &d);
            auto *device = new Device(found[i].source, false);
            BOOL on = callback(&d, device, found[i].how, static_cast<DWORD>(found.size() - 1 - i), context);
            device->Release();
            if (!on) break;
        }
        return S_OK;
    }
    HRESULT EnumDevicesBySemantics(const char *, void *f, BOOL (*c)(const DIDEVICEINSTANCE<char> *, IDirectInputDevice8A *, DWORD, DWORD, void *), void *x, DWORD flags) override { return semantics({ static_cast<uint8_t *>(f), false }, c, x, flags); }
    HRESULT EnumDevicesBySemantics(const WCHAR *, void *f, BOOL (*c)(const DIDEVICEINSTANCE<WCHAR> *, IDirectInputDevice8W *, DWORD, DWORD, void *), void *x, DWORD flags) override { return semantics({ static_cast<uint8_t *>(f), true }, c, x, flags); }
    HRESULT ConfigureDevices(void *, void *, DWORD, void *) override { return E_NOTIMPL; }
};
class Input7 final : public Object<IDirectInput7A, IDirectInput7W> {
public:
    SHARED(true)
    HRESULT CreateDeviceEx(const GUID &g, const GUID &iid, mbi::any out, IUnknown *outer) override {
        if (!out) return E_POINTER;
        *out = nullptr;
        if (outer) return CLASS_E_NOAGGREGATION;
        Device *d = nullptr;
        if (HRESULT r = make_device(g, true, d)) return r;
        return answer(d, iid, out);
    }
};

HRESULT DirectInput8Create(HANDLE module, DWORD version, const GUID &iid, mbi::any out, IUnknown *outer) {
    if (!out) return E_POINTER;
    *out = nullptr;
    if (!module) return E_INVALIDARG;
    if (outer) return CLASS_E_NOAGGREGATION;
    if (version != 0x800) return version < 0x800 ? DIERR_OLDVERSION : DIERR_BETAVERSION;
    return answer(new Input8, iid, out);
}
template <class I> HRESULT create_old(HANDLE module, DWORD version, I **out, IUnknown *outer) {
    if (!out) return E_POINTER;
    *out = nullptr;
    if (!module) return E_INVALIDARG;
    if (outer) return CLASS_E_NOAGGREGATION;
    if (version > 0x700) return DIERR_OLDVERSION;
    *out = new Input7;
    return S_OK;
}
HRESULT DirectInputCreateA(HANDLE m, DWORD v, IDirectInput7A **out, IUnknown *outer) { return create_old(m, v, out, outer); }
HRESULT DirectInputCreateW(HANDLE m, DWORD v, IDirectInput7W **out, IUnknown *outer) { return create_old(m, v, out, outer); }
HRESULT DirectInputCreateEx(HANDLE module, DWORD version, const GUID &iid, mbi::any out, IUnknown *outer) {
    if (!out) return E_POINTER;
    *out = nullptr;
    if (!module) return E_INVALIDARG;
    if (outer) return CLASS_E_NOAGGREGATION;
    if (version > 0x700) return DIERR_OLDVERSION;
    return answer(new Input7, iid, out);
}
HRESULT CanUnload() { return S_FALSE; }
HRESULT GetClass(const GUID &id, const GUID &iid, mbi::any out) {
    if (!out) return E_POINTER;
    *out = nullptr;
    if (id == mbi::guid_of("25E609E4-B259-11CF-BFC7-444553540000")) return answer(new Factory([](const GUID &i, mbi::any o) { return answer(new Input8, i, o); }), iid, out);
    if (id == mbi::guid_of("25E609E0-B259-11CF-BFC7-444553540000")) return answer(new Factory([](const GUID &i, mbi::any o) { return answer(new Input7, i, o); }), iid, out);
    return CLASS_E_CLASSNOTAVAILABLE;
}
constexpr mbi_export at(uint32_t ordinal, mbi_export e) { e.ordinal = ordinal; return e; }
const mbi_export v8[] = { at(1, MBI_EXPORT(DirectInput8Create, DirectInput8Create)), at(2, MBI_EXPORT(DllCanUnloadNow, CanUnload)), at(3, MBI_EXPORT(DllGetClassObject, GetClass)) };
const mbi_export v7[] = { at(1, MBI_EXPORT(DirectInputCreateA, DirectInputCreateA)), at(2, MBI_EXPORT(DirectInputCreateEx, DirectInputCreateEx)), at(3, MBI_EXPORT(DirectInputCreateW, DirectInputCreateW)),
    at(4, MBI_EXPORT(DllCanUnloadNow, CanUnload)), at(5, MBI_EXPORT(DllGetClassObject, GetClass)) };

} // namespace

std::vector<mbi_module> dinput_modules() { return { { "dinput8.dll", v8, std::size(v8), "10.0.19041.1" }, { "dinput.dll", v7, std::size(v7), "10.0.19041.1" } }; }
#define BOTH(name) mbi::interface<name##A>, mbi::interface<name##W>
std::vector<mbi_structure> dinput_structures() {
    return { mbi::structure<DIOBJECTDATAFORMAT>, mbi::structure<DIDATAFORMAT>, mbi::structure<DIDEVICEINSTANCE<char>>, mbi::structure<DIDEVICEINSTANCE<WCHAR>>, mbi::structure<DIDEVICEOBJECTINSTANCE<char>>,
        mbi::structure<DIDEVICEOBJECTINSTANCE<WCHAR>>, mbi::structure<DIEFFECTINFO<char>>, mbi::structure<DIEFFECTINFO<WCHAR>> };
}
std::vector<mbi_interface> dinput_interfaces() {
    return { mbi::interface<IDirectInputEffect>, BOTH(IDirectInputDevice), BOTH(IDirectInputDevice2), BOTH(IDirectInputDevice7), BOTH(IDirectInputDevice8), BOTH(IDirectInput), BOTH(IDirectInput2), BOTH(IDirectInput7), BOTH(IDirectInput8) };
}
