// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// The devices of hid.hpp, and hid.dll's HidD_ functions from Microsoft's documentation of hidsdi.h.
//
// CreateFile on a device's path opens the pipe `\\.\pipe\hid#...`, see runtime/src/named_pipe.rt, whose other end is
// here: each message is a report. So a program reads and writes with any of the ways that a file has.
//
// MAST_HID=FILE is a device for tests: its first line has the vendor, the product and the version in hexadecimal and a
// name, the second the report descriptor, and the third, which may change, its input report. What is sent to it is
// written to FILE.out. A fourth line makes it a wheel, which gives places to effects: the number of the report that it answers with, and how many it has.
// With 8123 for that number it answers as Logitech's do by HID++.
// Core Foundation's own HRESULT and its like stay out: Windows' are here.
#define __COREFOUNDATION_CFPLUGINCOM__ 1
#define IUNKNOWN_C_GUTS void *unused
#include <IOKit/hid/IOHIDManager.h>
#include <algorithm>
#include <condition_variable>
#include <cstdarg>
#include <deque>
#include <dispatch/dispatch.h>
#include <pthread.h>
#include <set>
#include "hid.hpp"
#include "sdl.hpp"
#include "sources.hpp"
#include "wheel.hpp"

namespace hid {
namespace {

std::mutex lock;
std::vector<std::shared_ptr<Device>> all;
std::map<uint64_t, std::function<void(Device &, const uint8_t *, size_t)>> listeners;
uint64_t last_listener = 0;
dispatch_queue_t queue;
IOHIDManagerRef manager;
std::string lower(std::string s) { for (auto &c : s) c = static_cast<char>(tolower(c)); return s; }
std::string form(const char *f, ...) { char t[256]; va_list a; va_start(a, f); vsnprintf(t, sizeof t, f, a); va_end(a); return t; }
uint64_t kernel(const char *name, const char *types, std::initializer_list<uint64_t> a) { mbi_addr f = program_function("kernel32.dll", name); return f ? host->call_program(f, types, a.begin()) : 0; }

// A joystick or a wheel for DirectInput, from its input reports.
class Stick final : public Source {
    struct Field { const Item *item; uint32_t at; };
    std::vector<Field> fields;
    std::vector<uint8_t> data;
public:
    Stick(const Device &d) : data(d.preparsed) {
        auto *p = check(data.data());
        kind = p->usage == 4 ? stick : other;
        name = d.name; vendor = d.vendor; model = d.model; page = p->page; usage = p->usage; path = d.path;
        product = source_product(vendor, model);
        instance = product;
        uint32_t h = 2166136261;
        for (char c : path) h = (h ^ static_cast<uint8_t>(c)) * 16777619;
        instance.b = static_cast<uint16_t>(h); instance.c = static_cast<uint16_t>(h >> 16);
        bool taken[8] = {};
        WORD hats = 0, buttons = 0;
        for (WORD k = 0; k < p->items; k++) {
            auto &i = p->item()[k];
            if (i.report != INPUT) continue;
            if (i.button) {
                if (i.array || i.page != 9) continue;
                for (WORD b = 0; b < i.count && buttons < 128; b++, buttons++) { controls.push_back({ Control::button, false, 9, static_cast<WORD>(i.usage_min + b), buttons, 0, 1, "Button " + std::to_string(buttons) }); fields.push_back({ &i, i.at + b * i.size }); }
                continue;
            }
            if (i.count != 1 || i.size > 32) continue;
            if (i.page == 1 && i.usage_min == 0x39) { if (hats < 4) { controls.push_back({ Control::pov, false, 1, 0x39, hats++, 0, 31500, "Hat Switch" }); fields.push_back({ &i, i.at }); } continue; }
            bool axis = i.page == 1 && i.usage_min >= 0x30 && i.usage_min <= 0x38, driving = i.page == 2 && i.usage_min >= 0xB0 && i.usage_min <= 0xD0;
            if (!axis && !driving) continue;
            if (i.page == 2 && i.usage_min == 0xC8) kind = wheel;
            // X, Y, Z, Rx, Ry, Rz and two sliders; a wheel's turn is X, its gas Y and its brake Rz.
            int want = axis ? std::min(i.usage_min - 0x30, 6) : i.usage_min == 0xC8 ? 0 : i.usage_min == 0xC4 ? 1 : i.usage_min == 0xC5 ? 5 : 6;
            while (want < 8 && taken[want]) want++;
            if (want == 8) for (want = 0; want < 8 && taken[want]; want++) ;
            if (want == 8) continue;
            taken[want] = true;
            static const char *const names[] = { "X Axis", "Y Axis", "Z Axis", "X Rotation", "Y Rotation", "Z Rotation", "Slider", "Slider" };
            int32_t high = i.high > i.low ? i.high : i.size < 32 ? static_cast<int32_t>((1u << i.size) - 1) : 0x7FFFFFFF;
            controls.push_back({ Control::axis, false, i.page, i.usage_min, static_cast<WORD>(want), i.low, high, names[want] });
            fields.push_back({ &i, i.at });
        }
        state.resize(controls.size());
        for (size_t i = 0; i < controls.size(); i++) state[i] = controls[i].kind == Control::pov ? -1 : controls[i].kind == Control::axis ? static_cast<LONG>((static_cast<int64_t>(controls[i].min) + controls[i].max) / 2) : 0;
    }
    void take(const uint8_t *r, size_t size, uint64_t ticks) {
        std::vector<Change> c;
        for (uint32_t n = 0; n < controls.size(); n++) {
            auto &i = *fields[n].item;
            if (i.id != r[0]) continue;
            uint32_t v = bits(r, size, fields[n].at, i.size);
            int32_t s = i.low < 0 && i.size < 32 && v >> (i.size - 1) & 1 ? static_cast<int32_t>(v | ~0u << i.size) : static_cast<int32_t>(v);
            if (controls[n].kind == Control::pov) s = s < i.low || s > i.high ? -1 : static_cast<int32_t>((static_cast<int64_t>(s) - i.low) * 36000 / (static_cast<int64_t>(i.high) - i.low + 1));
            c.push_back({ n, s });
        }
        set(c, ticks);
    }
};

std::shared_ptr<Source> stick_of(const std::shared_ptr<Device> &d) { auto s = std::make_shared<Stick>(*d); if (logitech::is_wheel(*d)) s->kind = Source::wheel; s->driver(open_wheel(d)); return returned(s); }
// Whether this device is a wheel that has now been told to come back as what it is, see logitech.cpp. Each is told once, so one that
// doesn't obey is taken as it is.
std::atomic<int> waking{0};
dispatch_semaphore_t awake = dispatch_semaphore_create(0);
bool wakes(Device &d) {
    static std::set<std::string> told;
    auto r = logitech::waking(d);
    if (r.empty() || !told.insert(d.path).second || !d.send(OUTPUT, r.data(), r.size())) return false;
    say(MBI_LOG_INFO, "%04x:%04x %s is told to show what it is", d.vendor, d.model, d.name.c_str());
    waking++;
    return true;
}

constexpr uint64_t NO_HANDLE = ~0ull;
constexpr DWORD PENDING = 997, FOREVER = 0xFFFFFFFF;
// Memory that the program's own functions work with while they are away, so it is where a 32-bit program reaches it: two
// OVERLAPPEDs in the program's layout, a number for each, and two reports.
class Shared {
    uint8_t *at = nullptr;
    size_t size;
public:
    explicit Shared(size_t report) : size(report) { void *p = nullptr; if (host->allocate(256 + 2 * size, &p) == MBI_OK) at = static_cast<uint8_t *>(p); }
    ~Shared() { if (at) host->release(at); }
    Shared(const Shared &) = delete;
    explicit operator bool() const { return at != nullptr; }
    uint64_t overlapped(int i) const { return reinterpret_cast<uint64_t>(at + 64 * i); }
    void event(int i, HANDLE h) const {
        // Where OVERLAPPED has hEvent.
        if (host->narrow) { auto v = static_cast<uint32_t>(host->handle_for_program(h)); memcpy(at + 64 * i + 16, &v, 4); }
        else memcpy(at + 64 * i + 24, &h, 8);
    }
    DWORD *number(int i) const { return reinterpret_cast<DWORD *>(at + 128 + 8 * i); }
    uint8_t *report(int i) const { return at + 256 + size * static_cast<size_t>(i); }
};

// One opening of a device by the program: the other end of its pipe.
struct Client {
    std::shared_ptr<Device> device;
    HANDLE pipe = 0;
    HANDLE ready = 0;                   // set when `reports` has something
    Waitable bell;
    std::mutex lock;
    std::deque<std::vector<uint8_t>> reports;       // those that the program hasn't read: 32, as Windows keeps
    uint64_t hears = 0;
};
// On Windows a write to a device ends when the device has the report. Here it ends when the report is in the pipe, and the
// client's thread sends it a moment later. So what else a program does with the device first sends a mark after what it wrote,
// through the same pipe, which is longer than the device's reports, and waits until that thread has come to it.
struct Mark { char magic[16]; uint64_t number; uint8_t more[]; };
constexpr char MARK[16] = { 'M', 'a', 's', 't', ' ', 'h', 'i', 'd', ' ', 'm', 'a', 'r', 'k', 1, 2, 3 };
std::mutex marks_lock;
std::map<uint64_t, dispatch_semaphore_t> marks;
uint64_t last_mark = 0;
// The size of the mark for a device, and of the memory that a report or a mark needs.
size_t mark_size(const Preparsed &p) { return std::max<size_t>(p.length[OUTPUT] + 1u, sizeof(Mark)); }
bool is_mark(const uint8_t *r, size_t n, const Preparsed &p) {
    if (n != mark_size(p) || memcmp(r, MARK, sizeof MARK)) return false;
    uint64_t number;
    memcpy(&number, r + offsetof(Mark, number), 8);
    std::lock_guard g(marks_lock);
    if (auto m = marks.find(number); m != marks.end()) dispatch_semaphore_signal(m->second);
    return true;
}
bool yes(uint64_t r) { return (r & 0xFFFFFFFF) != 0; }
void serve(std::unique_ptr<Client> c) {
    auto *p = c->device->info();
    const size_t room = std::max<size_t>({ mark_size(*p), p->length[INPUT], 64 });
    Shared m(room);
    // 0 is what the program writes and is read here, 1 what it reads.
    HANDLE events[2] = { kernel("CreateEventW", "kpiip", { 0, 1, 0, 0 }), kernel("CreateEventW", "kpiip", { 0, 1, 1, 0 }) };
    bool under_way[2] = {}, on = static_cast<bool>(m);
    for (int i = 0; on && i < 2; i++) m.event(i, events[i]);
    auto done = [&](int i) { under_way[i] = false; return yes(kernel("GetOverlappedResult", "ikppi", { c->pipe, m.overlapped(i), reinterpret_cast<uint64_t>(m.number(i)), 0 })); };
    while (on) {
        if (!under_way[0]) {
            if (!yes(kernel("ReadFile", "ikpIpp", { c->pipe, reinterpret_cast<uint64_t>(m.report(0)), room, 0, m.overlapped(0) })) && host->get_last_error() != PENDING) break;
            under_way[0] = true;
        }
        if (!under_way[1]) {
            std::unique_lock g(c->lock);
            if (!c->reports.empty()) {
                auto r = std::move(c->reports.front());
                c->reports.pop_front();
                g.unlock();
                memcpy(m.report(1), r.data(), std::min(room, r.size()));
                if (!yes(kernel("WriteFile", "ikpIpp", { c->pipe, reinterpret_cast<uint64_t>(m.report(1)), std::min(room, r.size()), 0, m.overlapped(1) })) && host->get_last_error() != PENDING) break;
                under_way[1] = true;
            }
        }
        HANDLE waits[2] = { events[0], under_way[1] ? events[1] : c->ready };
        auto which = static_cast<DWORD>(kernel("WaitForMultipleObjects", "II{in:handle*0}iI", { 2, reinterpret_cast<uint64_t>(waits), 0, c->device->there ? FOREVER : 100 }));
        if (which == 0) {
            if (!done(0)) break;
            if (!is_mark(m.report(0), *m.number(0), *p)) c->device->send(OUTPUT, m.report(0), *m.number(0));
        } else if (which == 1) { if (under_way[1]) on = done(1); }
        else if (which != 0x102 || !c->device->there) on = false;
    }
    unlisten(c->hears);
    // What is still under way ends before its memory goes.
    kernel("CancelIoEx", "ikp", { c->pipe, 0 });
    kernel("DisconnectNamedPipe", "ik", { c->pipe });
    for (int i = 0; m && i < 2; i++) if (under_way[i]) kernel("GetOverlappedResult", "ikppi", { c->pipe, m.overlapped(i), reinterpret_cast<uint64_t>(m.number(i)), 1 });
    for (HANDLE h : { c->pipe, c->ready, events[0], events[1] }) kernel("CloseHandle", "ik", { h });
}
template <class F> void thread(F f) {
    auto *run = new std::function<void()>(std::move(f));
    pthread_attr_t a;
    pthread_attr_init(&a);
    pthread_attr_setdetachstate(&a, PTHREAD_CREATE_DETACHED);
    pthread_t t;
    pthread_create(&t, &a, [](void *p) -> void * {
        std::unique_ptr<std::function<void()>> f(static_cast<std::function<void()> *>(p));
        pthread_setname_np("hid");
        host->thread_attach();
        (*f)();
        host->thread_detach();
        return nullptr;
    }, run);
}
// Waits until the device has what the program wrote to it before with this handle.
void settle(HANDLE h, const Device &d) {
    const size_t n = mark_size(*d.info());
    Shared m(n);
    if (!m) return;
    HANDLE event = kernel("CreateEventW", "kpiip", { 0, 1, 0, 0 });
    // The lowest bit says that a completion port of the program's hears nothing of it.
    m.event(0, event | 1);
    auto done = dispatch_semaphore_create(0);
    uint64_t number;
    { std::lock_guard g(marks_lock); marks[number = ++last_mark] = done; }
    memcpy(m.report(0), MARK, sizeof MARK);
    memcpy(m.report(0) + offsetof(Mark, number), &number, 8);
    // A handle that can't write has written nothing.
    if (yes(kernel("WriteFile", "ikpIpp", { h, reinterpret_cast<uint64_t>(m.report(0)), n, 0, m.overlapped(0) })) || (host->get_last_error() == PENDING
        && yes(kernel("GetOverlappedResult", "ikppi", { h, m.overlapped(0), reinterpret_cast<uint64_t>(m.number(0)), 1 }))))
        dispatch_semaphore_wait(done, dispatch_time(DISPATCH_TIME_NOW, NSEC_PER_SEC));
    { std::lock_guard g(marks_lock); marks.erase(number); }
    dispatch_release(done);
    kernel("CloseHandle", "ik", { event });
}
HANDLE new_pipe(const Device &d) {
    auto name = widen("\\\\.\\pipe\\" + d.path.substr(4));
    auto *p = d.info();
    // Both ways, overlapped; messages; as many as are wanted.
    return kernel("CreateNamedPipeW", "kWIIIIIIp", { reinterpret_cast<uint64_t>(name.c_str()), 3 | 0x40000000, 4, 255, 32u * std::max<WORD>(p->length[INPUT], 1), 4096, 0, 0 });
}
void accept(std::shared_ptr<Device> d, HANDLE pipe) {
    thread([d, first = pipe] {
        HANDLE pipe = first;
        Shared m(0);
        HANDLE event = kernel("CreateEventW", "kpiip", { 0, 1, 0, 0 });
        if (m) m.event(0, event);
        while (m && pipe != NO_HANDLE && d->there) {
            bool on = yes(kernel("ConnectNamedPipe", "ikp", { pipe, m.overlapped(0) }));
            if (!on) {
                uint32_t e = host->get_last_error();
                if (e == PENDING) {
                    // Until the device goes: nobody can open it any more then.
                    while (d->there && (kernel("WaitForSingleObject", "IkI", { event, 100 }) & 0xFFFFFFFF) == 0x102) {}
                    if (!d->there) kernel("CancelIoEx", "ikp", { pipe, 0 });
                    on = yes(kernel("GetOverlappedResult", "ikppi", { pipe, m.overlapped(0), reinterpret_cast<uint64_t>(m.number(0)), 1 })) && d->there;
                } else on = e == 535;     // ERROR_PIPE_CONNECTED: it came first
            }
            if (!on) break;
            HANDLE next = new_pipe(*d);
            auto c = std::make_unique<Client>();
            c->device = d;
            c->pipe = pipe;
            c->ready = kernel("CreateEventW", "kpiip", { 0, 0, 0, 0 });
            c->bell = Waitable(c->ready);
            Client *raw = c.get();
            c->hears = listen([raw, d](Device &from, const uint8_t *r, size_t n) {
                if (&from != d.get()) return;
                { std::lock_guard g(raw->lock); if (raw->reports.size() == 32) raw->reports.pop_front(); raw->reports.emplace_back(r, r + n); }
                raw->bell.set();
            });
            thread([p = std::make_shared<std::unique_ptr<Client>>(std::move(c))] { serve(std::move(*p)); });
            pipe = next;
        }
        if (pipe != NO_HANDLE) kernel("CloseHandle", "ik", { pipe });
        kernel("CloseHandle", "ik", { event });
    });
}

// Tells windows that the devices changed: WM_DEVICECHANGE with DBT_DEVNODES_CHANGED.
void announce() { if (mbi_addr f = program_function("user32.dll", "PostMessageW")) { uint64_t a[] = { 0xFFFF, 0x219, 7, 0 }; host->call_program(f, "ikIZz", a); } }
std::atomic<bool> started{false};

void add(std::shared_ptr<Device> d) {
    auto *p = d->info();
    if (!p) return;
    mbi_input_device i = {};
    i.size = sizeof i;
    i.vendor = d->vendor; i.product = d->model; i.version = d->version;
    i.usage_page = p->page; i.usage = p->usage;
    auto path = spelled(d->path);           // as GetRawInputDeviceInfo gives it
    i.path = path.c_str(); i.preparsed = p; i.preparsed_size = p->size;
    d->raw = host->input_device(&i);
    HANDLE pipe = new_pipe(*d);
    { std::lock_guard g(lock); all.push_back(d); }
    if (pipe != NO_HANDLE) accept(d, pipe); else say(MBI_LOG_WARNING, "no pipe for %s: error %u", d->path.c_str(), host->get_last_error());
    say(MBI_LOG_INFO, "device %04x:%04x %s", d->vendor, d->model, d->name.c_str());
    if (waking && logitech::is_wheel(*d)) { waking--; dispatch_semaphore_signal(awake); }
    if (started) { announce(); device_told(d->path, true); }
}
void remove(const std::shared_ptr<Device> &d) {
    { std::lock_guard g(lock); all.erase(std::remove(all.begin(), all.end(), d), all.end()); }
    d->there = false;
    if (d->source) d->source->gone();
    if (d->raw) host->input_device_gone(d->raw);
    if (started) { announce(); device_told(d->path, false); }
}
// An input report in Windows' form, of the whole length.
void reported(const std::shared_ptr<Device> &d, std::vector<uint8_t> r) {
    r.resize(std::max<size_t>(d->info()->length[INPUT], 1));
    if (d->source) static_cast<Stick &>(*d->source).take(r.data(), r.size(), clock_gettime_nsec_np(CLOCK_MONOTONIC_RAW) / 100);
    if (d->raw) host->input_report(d->raw, r.data(), r.size());
    std::lock_guard g(lock);
    for (auto &[n, l] : listeners) l(*d, r.data(), r.size());
}

// A device of IOKit's. The manager's own object is only looked at: the manager has activated it when it tells of it, and IOKit ends the
// process if anybody registers a callback after that. So this opens the device once more, for itself.
class Real final : public Device {
public:
    IOHIDDeviceRef seen;                // the manager's
    IOHIDDeviceRef ref;                 // its own, or null if the device is gone already
    bool ids = false;                   // whether its reports have numbers
    std::vector<uint8_t> buffer;
    explicit Real(IOHIDDeviceRef r) : seen(r), ref(IOHIDDeviceCreate(kCFAllocatorDefault, IOHIDDeviceGetService(r))) { CFRetain(seen); }
    ~Real() override { if (ref) CFRelease(ref); CFRelease(seen); }
    // The device's own activation comes last. It has to be cancelled before it may go, and the reports' buffer is in use until then: the
    // cancel handler keeps both.
    void listen(const std::shared_ptr<Real> &me, IOHIDReportCallback f) {
        IOHIDDeviceRegisterInputReportCallback(ref, buffer.data(), static_cast<CFIndex>(buffer.size()), f, this);
        IOHIDDeviceSetDispatchQueue(ref, queue);
        const auto kept = me;
        IOHIDDeviceSetCancelHandler(ref, ^{ (void)kept; });
        IOHIDDeviceActivate(ref);
    }
    static constexpr IOHIDReportType types[] = { kIOHIDReportTypeInput, kIOHIDReportTypeOutput, kIOHIDReportTypeFeature };
    bool send(int type, const uint8_t *r, size_t n) override {
        if (!n) return false;
        // IOKit wants the number in the report only if the device uses numbers.
        return IOHIDDeviceSetReport(ref, types[type], r[0], ids ? r : r + 1, static_cast<CFIndex>(ids ? n : n - 1)) == kIOReturnSuccess;
    }
    bool get(int type, uint8_t *r, size_t n) override {
        if (n < 2) return false;
        auto got = static_cast<CFIndex>(ids ? n : n - 1);
        return IOHIDDeviceGetReport(ref, types[type], r[0], ids ? r : r + 1, &got) == kIOReturnSuccess;
    }
};
std::string text(IOHIDDeviceRef r, CFStringRef key) {
    CFTypeRef v = IOHIDDeviceGetProperty(r, key);
    char t[256] = "";
    if (v && CFGetTypeID(v) == CFStringGetTypeID()) CFStringGetCString(static_cast<CFStringRef>(v), t, sizeof t, kCFStringEncodingUTF8);
    return t;
}
uint32_t number(IOHIDDeviceRef r, CFStringRef key) {
    CFTypeRef v = IOHIDDeviceGetProperty(r, key);
    int32_t n = 0;
    if (v && CFGetTypeID(v) == CFNumberGetTypeID()) CFNumberGetValue(static_cast<CFNumberRef>(v), kCFNumberSInt32Type, &n);
    return static_cast<uint32_t>(n);
}
std::string path_of(const Device &d, const std::string &middle, const std::string &where) {
    uint32_t h = 2166136261;
    for (char c : where) h = (h ^ static_cast<uint8_t>(c)) * 16777619;
    return lower(form("\\\\?\\hid#vid_%04x&pid_%04x%s#7&%08x&0&0000#{4d1e55b2-f16f-11cf-88cb-001111000030}", d.vendor, d.model, middle.c_str(), h));
}
void appeared(void *, IOReturn, void *, IOHIDDeviceRef r) {
    // What a program would play with or talk to: no keyboards and mice, which are user32's and need the person's
    // permission, nothing inside of the Mac, and no pads, which are Microsoft's controllers here.
    auto transport = text(r, CFSTR(kIOHIDTransportKey));
    uint32_t page = number(r, CFSTR(kIOHIDPrimaryUsagePageKey)), usage = number(r, CFSTR(kIOHIDPrimaryUsageKey));
    if (transport != "USB" && transport.compare(0, 9, "Bluetooth")) return;
    if (page == 1 && (usage == 1 || usage == 2 || usage == 6 || usage == 7)) return;
    { std::lock_guard g(lock); for (auto &d : all) if (auto *x = dynamic_cast<Real *>(d.get()); x && x->seen == r) return; }
    auto *descriptor = static_cast<CFDataRef>(IOHIDDeviceGetProperty(r, CFSTR(kIOHIDReportDescriptorKey)));
    if (!descriptor || CFGetTypeID(descriptor) != CFDataGetTypeID()) return;
    auto d = std::make_shared<Real>(r);
    if (!d->ref) return;
    d->vendor = static_cast<WORD>(number(r, CFSTR(kIOHIDVendorIDKey)));
    d->model = static_cast<WORD>(number(r, CFSTR(kIOHIDProductIDKey)));
    d->name = text(r, CFSTR(kIOHIDProductKey));
    // The framework may know a wheel, but its controllers have no such forces.
    if (!logitech::is_wheel(*d) && pads::handles(r)) return;
    d->preparsed = parse(CFDataGetBytePtr(descriptor), static_cast<size_t>(CFDataGetLength(descriptor)), 0, 0, &d->sizes);
    if (d->preparsed.empty()) return;
    d->version = static_cast<WORD>(number(r, CFSTR(kIOHIDVersionNumberKey)));
    d->maker = text(r, CFSTR(kIOHIDManufacturerKey));
    d->serial = text(r, CFSTR(kIOHIDSerialNumberKey));
    // The same place and serial number give the same path each time.
    d->path = path_of(*d, "", d->serial + "/" + std::to_string(number(r, CFSTR(kIOHIDLocationIDKey))));
    auto *p = d->info();
    for (WORD k = 0; k < p->items; k++) d->ids |= p->item()[k].id != 0;
    if (IOHIDDeviceOpen(d->ref, kIOHIDOptionsTypeNone) != kIOReturnSuccess) { say(MBI_LOG_WARNING, "the Mac doesn't let %s be opened", d->name.c_str()); return; }
    if (wakes(*d)) return;
    if (p->page == 1 && (p->usage == 4 || p->usage == 5 || p->usage == 8)) d->source = stick_of(d);
    d->buffer.resize(std::max<size_t>(number(r, CFSTR(kIOHIDMaxInputReportSizeKey)), 1) + 1);
    add(d);
    d->listen(d, [](void *context, IOReturn, void *, IOHIDReportType, uint32_t, uint8_t *data, CFIndex n) {
        auto *me = static_cast<Real *>(context);
        std::shared_ptr<Device> d;
        { std::lock_guard g(lock); for (auto &x : all) if (x.get() == me) d = x; }
        if (!d) return;
        std::vector<uint8_t> v;
        if (!me->ids) v.push_back(0);
        v.insert(v.end(), data, data + n);
        if (d->hears) d->hears(v.data(), v.size());
        reported(d, std::move(v));
    });
}
void vanished(void *, IOReturn, void *, IOHIDDeviceRef r) {
    std::shared_ptr<Device> d;
    { std::lock_guard g(lock); for (auto &x : all) if (auto *y = dynamic_cast<Real *>(x.get()); y && y->seen == r) d = x; }
    if (!d) return;
    remove(d);
    IOHIDDeviceCancel(static_cast<Real &>(*d).ref);
}

// A pad as a HID device: what Windows makes of Microsoft's controller, with a descriptor of Mast's own that has the same
// controls: X, Y, Rx and Ry, both triggers as Z, ten buttons and a hat.
constexpr uint8_t PAD_DESCRIPTOR[] = { 0x05, 1, 0x09, 5, 0xA1, 1, 0xA1, 0, 0x09, 0x30, 0x09, 0x31, 0x15, 0, 0x27, 0xFF, 0xFF, 0, 0, 0x35, 0, 0x47, 0xFF, 0xFF, 0, 0, 0x95, 2, 0x75, 16, 0x81, 2, 0xC0,
    0xA1, 0, 0x09, 0x33, 0x09, 0x34, 0x95, 2, 0x81, 2, 0xC0, 0xA1, 0, 0x09, 0x32, 0x95, 1, 0x81, 2, 0xC0, 0x05, 9, 0x19, 1, 0x29, 10, 0x15, 0, 0x25, 1, 0x35, 0, 0x45, 1, 0x95, 10, 0x75, 1, 0x81, 2, 0x95, 6, 0x81, 3,
    0x05, 1, 0x09, 0x39, 0x15, 1, 0x25, 8, 0x35, 0, 0x46, 0x3B, 0x01, 0x66, 0x14, 0, 0x75, 4, 0x95, 1, 0x81, 0x42, 0x75, 4, 0x81, 3, 0xC0 };
std::shared_ptr<Device> pad_devices[pads::MOST];
std::vector<uint8_t> pad_report(const pads::State &s) {
    std::vector<uint8_t> r = { 0 };
    auto w = [&](int v) { r.push_back(static_cast<uint8_t>(v)); r.push_back(static_cast<uint8_t>(v >> 8)); };
    w(s.lx + 32768); w(32767 - s.ly); w(s.rx + 32768); w(32767 - s.ry); w(std::clamp(32767 + (s.left - s.right) * 128, 0, 65535));
    static const uint16_t order[10] = { pads::A, pads::B, pads::X, pads::Y, pads::LEFT_SHOULDER, pads::RIGHT_SHOULDER, pads::BACK, pads::START, pads::LEFT_STICK, pads::RIGHT_STICK };
    int b = 0;
    for (int i = 0; i < 10; i++) if (s.buttons & order[i]) b |= 1 << i;
    w(b);
    static const uint8_t hat[16] = { 0, 1, 5, 0, 7, 8, 6, 7, 3, 2, 4, 3, 0, 1, 5, 0 };
    r.push_back(hat[s.buttons & 15]);
    return r;
}
void pad(uint32_t i, bool there, const pads::State &s) {
    auto &d = pad_devices[i];
    if (!there) { if (d) { auto gone = std::exchange(d, nullptr); remove(gone); } return; }
    if (!d) {
        pads::Info info;
        if (!pads::info(i, info)) return;
        d = std::make_shared<Device>();
        d->vendor = PAD_VENDOR; d->model = PAD_PRODUCT; d->version = PAD_VERSION;
        d->maker = "\xC2\xA9Microsoft Corporation"; d->name = "Controller (XBOX 360 For Windows)";
        d->preparsed = parse(PAD_DESCRIPTOR, sizeof PAD_DESCRIPTOR);
        d->path = lower(form("\\\\?\\hid#vid_%04x&pid_%04x&ig_%02x#7&%08x&0&0000#{4d1e55b2-f16f-11cf-88cb-001111000030}", d->vendor, d->model, i, static_cast<uint32_t>(info.identity ^ info.identity >> 32)));
        add(d);
    }
    reported(d, pad_report(s));
}

// The device of MAST_HID.
class Test final : public Device {
public:
    std::string file, now;
    unsigned answer = 0, room = 0, given = 0;
    bool send(int type, const uint8_t *r, size_t n) override {
        if (FILE *f = fopen((file + ".out").c_str(), "a")) { fprintf(f, "%d", type); for (size_t i = 0; i < n; i++) fprintf(f, " %02x", r[i]); fputc('\n', f); fclose(f); }
        if (answer == 0x8123 && n >= 20 && (r[0] == 0x11 || r[0] == 0x12)) {
            std::vector<uint8_t> a(r, r + 20);
            a[0] = 0x11;
            int method = r[3] >> 4;
            auto give = [&](std::initializer_list<uint8_t> v) { std::copy(v.begin(), v.end(), a.begin() + 4); };
            if (r[2] == 0) give({ 0x0C, 0, 0 });
            else if (method == 0) give({ static_cast<uint8_t>(room), 1 });
            else if (method == 2 && !r[4]) give({ static_cast<uint8_t>(given < room ? ++given : 0) });
            else if (method == 7) give({ 0xC0, 0, 0x12, 0x34 });
            dispatch_async(queue, ^{ if (hears) hears(a.data(), a.size()); });
        }
        return true;
    }
    bool get(int type, uint8_t *r, size_t n) override {
        if (answer && type == FEATURE && r[0] == answer && n > 2) { bool fits = given < room; r[1] = static_cast<uint8_t>(fits ? ++given : 0); r[2] = fits ? 1 : 2; return true; }
        for (size_t i = 1; i < n; i++) r[i] = static_cast<uint8_t>(0xA0 + i);
        return type == FEATURE;
    }
};
std::vector<uint8_t> hex(const char *s) { std::vector<uint8_t> v; unsigned b; int n; while (sscanf(s, " %2x%n", &b, &n) == 1) { v.push_back(static_cast<uint8_t>(b)); s += n; } return v; }
dispatch_source_t poll;
void test_device(const char *path) {
    static std::shared_ptr<Test> d;
    char line[4][4096] = {};
    FILE *f = fopen(path, "r");
    if (f) { for (auto &l : line) if (!fgets(l, sizeof l, f)) break; fclose(f); }
    if (!line[0][0]) { if (d) remove(std::exchange(d, nullptr)); return; }
    if (!d) {
        unsigned v = 0, m = 0, r = 0;
        char name[128] = "";
        sscanf(line[0], "%x %x %x %127[^\n]", &v, &m, &r, name);
        d = std::make_shared<Test>();
        d->file = path;
        sscanf(line[3], "%x %u", &d->answer, &d->room);
        d->vendor = static_cast<WORD>(v); d->model = static_cast<WORD>(m); d->version = static_cast<WORD>(r); d->name = name; d->maker = "Mast"; d->serial = "T1";
        auto bytes = hex(line[1]);
        d->preparsed = parse(bytes.data(), bytes.size(), 0, 0, &d->sizes);
        if (d->preparsed.empty()) { d = nullptr; return; }
        d->path = path_of(*d, "", "test");
        if (wakes(*d)) return;
        d->source = stick_of(d);
        add(d);
    }
    if (line[2][0] && d->now != line[2]) { d->now = line[2]; reported(d, hex(line[2])); }
}

void start() {
    static std::once_flag once;
    std::call_once(once, [] {
        queue = dispatch_queue_create("mast.hid", dispatch_queue_attr_make_with_qos_class(DISPATCH_QUEUE_SERIAL, QOS_CLASS_USER_INTERACTIVE, 0));
        for (uint32_t i = 0; i < pads::MOST; i++) if (pads::State s; pads::state(i, s)) pad(i, true, s);
        // From here on on the queue, so that a pad's reports and its going away stay in order.
        pads::listen([](uint32_t i, bool there, const pads::State &s) {
            // A copy: a block keeps no more than the reference of a reference, and the state is gone when it runs.
            const pads::State now = s;
            dispatch_async(queue, ^{ pad(i, there, now); });
        });
        if (const char *f = getenv("MAST_HID")) {
            test_device(f);
            poll = dispatch_source_create(DISPATCH_SOURCE_TYPE_TIMER, 0, 0, queue);
            dispatch_source_set_timer(poll, DISPATCH_TIME_NOW, 4 * NSEC_PER_MSEC, NSEC_PER_MSEC);
            dispatch_source_set_event_handler(poll, ^{ test_device(f); });
            dispatch_resume(poll);
        }
        if (!getenv("MAST_PADS") && !getenv("MAST_HID")) {
            manager = IOHIDManagerCreate(kCFAllocatorDefault, kIOHIDOptionsTypeNone);
            IOHIDManagerSetDeviceMatching(manager, nullptr);
            if (CFSetRef set = IOHIDManagerCopyDevices(manager)) {
                std::vector<const void *> v(static_cast<size_t>(CFSetGetCount(set)));
                CFSetGetValues(set, v.data());
                for (auto *r : v) appeared(nullptr, 0, nullptr, static_cast<IOHIDDeviceRef>(const_cast<void *>(r)));
                CFRelease(set);
            }
            IOHIDManagerRegisterDeviceMatchingCallback(manager, appeared, nullptr);
            IOHIDManagerRegisterDeviceRemovalCallback(manager, vanished, nullptr);
            IOHIDManagerSetDispatchQueue(manager, queue);
            IOHIDManagerActivate(manager);
            // Most games look for a wheel once, as they start.
            if (waking) dispatch_semaphore_wait(awake, dispatch_time(DISPATCH_TIME_NOW, 4 * NSEC_PER_SEC));
        }
        started = true;
    });
}

} // namespace

std::vector<std::shared_ptr<Device>> devices() { start(); std::lock_guard g(lock); return all; }
std::string spelled(const std::string &path) {
    auto end = path.find("#{");
    auto s = path;
    for (size_t i = 0; i < std::min(end, s.size()); i++) s[i] = static_cast<char>(toupper(static_cast<unsigned char>(s[i])));
    return s;
}
std::shared_ptr<Device> by_path(const std::string &path) {
    auto want = lower(path);
    auto at = want.find("hid#");
    if (at == std::string::npos) return nullptr;
    for (auto &d : devices()) if (!want.compare(at, std::string::npos, d->path, 4, std::string::npos)) return d;
    return nullptr;
}
uint64_t listen(std::function<void(Device &, const uint8_t *, size_t)> l) { std::lock_guard g(lock); listeners[++last_listener] = std::move(l); return last_listener; }
void unlisten(uint64_t n) { std::lock_guard g(lock); listeners.erase(n); }
// A wheel keeps what it was told last, so it mustn't go on pushing when the program ends in the middle of a curve.
void leave() {
    std::vector<std::shared_ptr<Wheel>> held;
    if (std::unique_lock g(lock, std::try_to_lock); g) for (auto &d : all) if (auto w = d->source ? d->source->unasked_driver() : nullptr; w && w->held) held.push_back(w);
    for (auto &w : held) { w->center(true); w->command(Wheel::STOP_ALL); w->command(Wheel::RESET); }
    for (auto &w : held) w->finish();
}

namespace {

// hid.dll. A handle's device is found by the name of its pipe.
std::shared_ptr<Device> of(HANDLE h) {
    struct { DWORD size; WCHAR name[300]; } n = {};
    if (!(kernel("GetFileInformationByHandleEx", "iki{out:u8*3}I", { h, 2, reinterpret_cast<uint64_t>(&n), sizeof n - 2 }) & 0xFFFFFFFF)) return nullptr;
    return by_path(narrow(n.name));
}
struct ATTRIBUTES { DWORD size; WORD vendor, product, version; };
BYTE no(DWORD e) { host->set_last_error(e); return 0; }
void HidD_GetHidGuid(GUID *out) { start(); if (out) *out = mbi::guid_of("4D1E55B2-F16F-11CF-88CB-001111000030"); }
BYTE HidD_GetAttributes(HANDLE h, ATTRIBUTES *out) { auto d = of(h); if (!d || !out) return no(6); *out = { sizeof *out, d->vendor, d->model, d->version }; return 1; }
BYTE HidD_GetPreparsedData(HANDLE h, mbi::out<void *> out) {
    auto d = of(h);
    if (!d || !out) return no(6);
    static const mbi_addr heap = program_function("kernel32.dll", "LocalAlloc");
    uint64_t a[] = { 0, d->preparsed.size() };
    auto *p = reinterpret_cast<void *>(host->call_program(heap, "pIZ", a));
    if (!p) return no(8);
    memcpy(p, d->preparsed.data(), d->preparsed.size());
    *out = p;
    return 1;
}
BYTE HidD_FreePreparsedData(void *p) { if (!check(p)) return no(87); kernel("LocalFree", "pp", { reinterpret_cast<uint64_t>(p) }); return 1; }
BYTE string(HANDLE h, std::string Device::*which, void *out, ULONG size) {
    auto d = of(h);
    if (!d) return no(6);
    auto w = widen((*d).*which);
    if (!out || size < 2 || w.empty()) return no(w.empty() ? 1 : 87);
    size_t n = std::min<size_t>(size / 2 - 1, w.size());
    memcpy(out, w.data(), 2 * n);
    static_cast<WCHAR *>(out)[n] = 0;
    return 1;
}
BYTE HidD_GetManufacturerString(HANDLE h, void *o, ULONG n) { return string(h, &Device::maker, o, n); }
BYTE HidD_GetProductString(HANDLE h, void *o, ULONG n) { return string(h, &Device::name, o, n); }
BYTE HidD_GetSerialNumberString(HANDLE h, void *o, ULONG n) { return string(h, &Device::serial, o, n); }
BYTE HidD_GetIndexedString(HANDLE h, ULONG i, void *o, ULONG n) { return i == 1 ? HidD_GetManufacturerString(h, o, n) : i == 2 ? HidD_GetProductString(h, o, n) : i == 3 ? HidD_GetSerialNumberString(h, o, n) : no(87); }
BYTE HidD_GetPhysicalDescriptor(HANDLE, void *, ULONG) { return no(1); }
BYTE give(HANDLE h, int type, const uint8_t *r, ULONG n) { auto d = of(h); if (d) settle(h, *d); return !d ? no(6) : !r || !n ? no(87) : d->send(type, r, n) ? 1 : no(31); }
BYTE take(HANDLE h, int type, uint8_t *r, ULONG n) { auto d = of(h); if (d) settle(h, *d); return !d ? no(6) : !r || !n ? no(87) : d->get(type, r, n) ? 1 : no(31); }
BYTE HidD_GetFeature(HANDLE h, uint8_t *r, ULONG n) { return take(h, FEATURE, r, n); }
BYTE HidD_SetFeature(HANDLE h, const uint8_t *r, ULONG n) { return give(h, FEATURE, r, n); }
BYTE HidD_GetInputReport(HANDLE h, uint8_t *r, ULONG n) { return take(h, INPUT, r, n); }
BYTE HidD_SetOutputReport(HANDLE h, const uint8_t *r, ULONG n) { return give(h, OUTPUT, r, n); }
BYTE HidD_GetNumInputBuffers(HANDLE h, ULONG *out) { if (!of(h) || !out) return no(6); *out = 32; return 1; }
BYTE HidD_SetNumInputBuffers(HANDLE h, ULONG n) { return !of(h) ? no(6) : n < 2 || n > 512 ? no(87) : 1; }
BYTE HidD_FlushQueue(HANDLE h) {
    if (!of(h)) return no(6);
    char gone[256];
    DWORD left = 0, got = 0;
    // What waits in the pipe is read and forgotten.
    while (kernel("PeekNamedPipe", "ikpIp{out:u32}p", { h, 0, 0, 0, reinterpret_cast<uint64_t>(&left), 0 }) & 0xFFFFFFFF && left) {
        auto d = of(h);
        if (!(kernel("ReadFile", "ik{out:u8*2}I{out:u32}p", { h, reinterpret_cast<uint64_t>(gone), std::min<size_t>(sizeof gone, d->info()->length[INPUT]), reinterpret_cast<uint64_t>(&got), 0 }) & 0xFFFFFFFF) || !got) break;
    }
    return 1;
}

} // namespace
std::shared_ptr<Device> by_handle(HANDLE h) { return of(h); }
} // namespace hid

std::vector<std::shared_ptr<Source>> hid_sources() {
    std::vector<std::shared_ptr<Source>> v;
    for (auto &d : hid::devices()) if (d->source && !d->source->controls.empty() && !sdl::serves(d->vendor, d->model)) v.push_back(d->source);
    return v;
}
#define D(name) MBI_EXPORT(name, hid::name)
std::vector<mbi_module> hid_modules() {
    static const std::vector<mbi_export> exports = [] {
        std::vector<mbi_export> v = { D(HidD_GetHidGuid), D(HidD_GetAttributes), D(HidD_GetPreparsedData), D(HidD_FreePreparsedData), D(HidD_GetManufacturerString), D(HidD_GetProductString), D(HidD_GetSerialNumberString), D(HidD_GetIndexedString),
            D(HidD_GetPhysicalDescriptor), D(HidD_GetFeature), D(HidD_SetFeature), D(HidD_GetInputReport), D(HidD_SetOutputReport), D(HidD_GetNumInputBuffers), D(HidD_SetNumInputBuffers), D(HidD_FlushQueue) };
        auto more = hidp_exports();
        v.insert(v.end(), more.begin(), more.end());
        return v;
    }();
    return { { "hid.dll", exports.data(), exports.size(), "10.0.19041.1" } };
}
