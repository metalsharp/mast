// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// What mfplat.dll has beside the objects that the runtime makes: async results and queues of work, byte streams, and
// arithmetic with pictures. The runtime's mfplat.dll forwards these to mfcore.dll, where Windows has them too.
#include "../common/exact.hpp"
#include "filters.hpp"
#include "media.hpp"
#include <algorithm>
#include <cmath>
#include <deque>
#include <fcntl.h>
#include <map>
#include <thread>

// Work.

struct Worker::State {
    using Clock = std::chrono::steady_clock;
    std::mutex lock;
    Change changed;
    std::multimap<Clock::time_point, std::function<void()>> waiting;    // those of one time in their order
    bool ending = false;
    int threads = 0, idle = 0, most = 1;
    void work(const std::shared_ptr<State> &self) {
        std::unique_lock hold(lock);
        for (;;) {
            auto now = Clock::now();
            if (!waiting.empty() && waiting.begin()->first <= now) {
                auto what = std::move(waiting.begin()->second);
                waiting.erase(waiting.begin());
                hold.unlock();
                what();
                what = nullptr;
                hold.lock();
                continue;
            }
            if (ending && waiting.empty()) return;
            idle++;
            if (waiting.empty()) changed.wait(hold); else { auto until = waiting.begin()->first; changed.wait_until(hold, until); }
            idle--;
        }
    }
    static void add(const std::shared_ptr<State> &s, double seconds, std::function<void()> what) {
        std::lock_guard hold(s->lock);
        s->waiting.emplace(Clock::now() + std::chrono::duration_cast<Clock::duration>(std::chrono::duration<double>(seconds)), std::move(what));
        if (!s->idle && s->threads < s->most) { s->threads++; run([s] { s->work(s); }); }
        s->changed.notify_one();
    }
};
Worker::Worker() : state(std::make_shared<State>()) {}
Worker::~Worker() { std::lock_guard hold(state->lock); state->ending = true; state->changed.notify_all(); }
void Worker::post(std::function<void()> what) { State::add(state, 0, std::move(what)); }
void Worker::after(double seconds, std::function<void()> what) { State::add(state, seconds, std::move(what)); }

struct Queues {
    std::mutex lock;
    std::map<DWORD, std::shared_ptr<Worker::State>> all;
    std::map<DWORD, int> users;
    DWORD next = 0x10000;               // the program's own have numbers of their own
    std::shared_ptr<Worker::State> find(DWORD n) {
        std::lock_guard hold(lock);
        if (auto i = all.find(n); i != all.end()) return i->second;
        if (n > MULTITHREADED_QUEUE) return nullptr;
        auto s = std::make_shared<Worker::State>();
        if (n == MULTITHREADED_QUEUE) s->most = 4;
        return all[n] = s;
    }
    DWORD make(int most) {
        std::lock_guard hold(lock);
        auto s = std::make_shared<Worker::State>();
        s->most = most;
        all[next] = s;
        users[next] = 1;
        return next++;
    }
    bool drop(DWORD n) {
        std::lock_guard hold(lock);
        auto i = users.find(n);
        if (i == users.end()) return n <= MULTITHREADED_QUEUE;
        if (--i->second) return true;
        auto s = all[n];
        all.erase(n);
        users.erase(i);
        std::lock_guard inside(s->lock);
        s->ending = true;
        s->changed.notify_all();
        return true;
    }
    bool use(DWORD n) { std::lock_guard hold(lock); auto i = users.find(n); if (i == users.end()) return n <= MULTITHREADED_QUEUE; i->second++; return true; }
};
static Queues &queues() { static auto &q = *new Queues; return q; }
static bool post_after(DWORD queue, double seconds, std::function<void()> what) {
    auto s = queues().find(queue);
    if (s) Worker::State::add(s, seconds, std::move(what));
    return s != nullptr;
}
bool post(DWORD queue, std::function<void()> what) { return post_after(queue, 0, std::move(what)); }

class AsyncResult final : public Object<IMFAsyncResult> {
    Ref<IUnknown> object, state;
    std::atomic<HRESULT> status{S_OK};
public:
    static constexpr GUID MINE = mbi::guid_of("9C1E5B0A-6D3F-4E0C-9B4F-3A5D1C6E7F01");
    Ref<IMFAsyncCallback> callback;
    AsyncResult(IUnknown *o, IMFAsyncCallback *c, IUnknown *s) : object(Ref<IUnknown>::share(o)), state(Ref<IUnknown>::share(s)), callback(Ref<IMFAsyncCallback>::share(c)) {}
    void *other(const GUID &iid) override { return iid == MINE ? this : nullptr; }
    HRESULT GetState(IUnknown **out) override { return lend(out, state); }
    HRESULT GetStatus() override { return status; }
    HRESULT SetStatus(HRESULT s) override { status = s; return S_OK; }
    HRESULT GetObject(IUnknown **out) override { return lend(out, object); }
    IUnknown *GetStateNoAddRef() override { return state.get(); }
};
Ref<IMFAsyncResult> new_result(IUnknown *object, IMFAsyncCallback *callback, IUnknown *state) { return Ref<IMFAsyncResult>(shown(static_cast<IMFAsyncResult *>(new AsyncResult(object, callback, state)))); }

static HRESULT MFCreateAsyncResult_(IUnknown *object, IMFAsyncCallback *callback, IUnknown *state, IMFAsyncResult **out) { return hand(out, static_cast<IMFAsyncResult *>(new AsyncResult(object, callback, state))); }
// The callback of a result, and the queue that it wants.
static Ref<IMFAsyncCallback> callback_of(IMFAsyncResult *result) { auto own = mine<AsyncResult>(result); return own ? own->callback : Ref<IMFAsyncCallback>(); }
static HRESULT invoke_on(DWORD queue, double after, IMFAsyncResult *result) {
    auto callback = callback_of(result);
    if (!callback) return E_INVALIDARG;
    auto r = Ref<IMFAsyncResult>::share(result);
    return post_after(queue, after, [callback, r] { callback->Invoke(r.get()); }) ? S_OK : MF_E_INVALID_WORKQUEUE;
}
static HRESULT MFInvokeCallback(IMFAsyncResult *result) {
    if (!result) return E_POINTER;
    auto callback = callback_of(result);
    if (!callback) return E_INVALIDARG;
    DWORD flags = 0, queue = 0;
    if (failed(callback->GetParameters({ &flags }, { &queue })) || !queue) queue = STANDARD_QUEUE;
    return invoke_on(queue, 0, result);
}
HRESULT complete(IMFAsyncResult *result, HRESULT status) { result->SetStatus(status); return MFInvokeCallback(result); }
static HRESULT MFPutWorkItem(DWORD queue, IMFAsyncCallback *callback, IUnknown *state) {
    if (!callback) return E_INVALIDARG;
    return invoke_on(queue, 0, new_result(nullptr, callback, state).get());
}
static HRESULT MFPutWorkItem2(DWORD queue, LONG, IMFAsyncCallback *callback, IUnknown *state) { return MFPutWorkItem(queue, callback, state); }
static HRESULT MFPutWorkItemEx(DWORD queue, IMFAsyncResult *result) { return result ? invoke_on(queue, 0, result) : E_POINTER; }
static HRESULT MFPutWorkItemEx2(DWORD queue, LONG, IMFAsyncResult *result) { return MFPutWorkItemEx(queue, result); }

// What waits for a time or for an object, by its key. What is taken away in time isn't called.
struct Waits {
    std::mutex lock;
    std::map<uint64_t, Ref<IMFAsyncResult>> all;
    std::map<DWORD, std::shared_ptr<std::atomic<bool>>> periodic;
    uint64_t next = 1;
    uint64_t add(IMFAsyncResult *r) { std::lock_guard hold(lock); all[next] = Ref<IMFAsyncResult>::share(r); return next++; }
    Ref<IMFAsyncResult> take(uint64_t key) { std::lock_guard hold(lock); auto i = all.find(key); if (i == all.end()) return {}; auto r = i->second; all.erase(i); return r; }
};
static Waits &waits() { static auto &w = *new Waits; return w; }
static HRESULT MFScheduleWorkItemEx(IMFAsyncResult *result, int64_t timeout, uint64_t *key) {
    if (!result) return E_POINTER;
    if (!callback_of(result)) return E_INVALIDARG;
    uint64_t k = waits().add(result);
    if (key) *key = k;
    // Milliseconds, below 0 for from now on; what isn't below 0 is due.
    post_after(TIMER_QUEUE, timeout < 0 ? static_cast<double>(-timeout) / 1000 : 0, [k] { if (auto r = waits().take(k)) MFInvokeCallback(r.get()); });
    return S_OK;
}
static HRESULT MFScheduleWorkItem(IMFAsyncCallback *callback, IUnknown *state, int64_t timeout, uint64_t *key) { return callback ? MFScheduleWorkItemEx(new_result(nullptr, callback, state).get(), timeout, key) : E_INVALIDARG; }
static HRESULT MFPutWaitingWorkItem(HANDLE event, LONG, IMFAsyncResult *result, uint64_t *key) {
    if (!result) return E_POINTER;
    if (!callback_of(result)) return E_INVALIDARG;
    mbi_object *o = nullptr;
    if (host->object_open(event, &o) != MBI_OK) return hr(0x80070006);
    uint64_t k = waits().add(result);
    if (key) *key = k;
    run([o, k] {
        for (;;) {
            mbi_status s = host->object_wait(o, 200);
            if (s != MBI_TIMEOUT) break;
            std::lock_guard hold(waits().lock);
            if (!waits().all.count(k)) break;
        }
        host->object_close(o);
        if (auto r = waits().take(k)) MFInvokeCallback(r.get());
    });
    return S_OK;
}
static HRESULT MFCancelWorkItem(uint64_t key) {
    return waits().take(key) ? S_OK : MF_E_NOT_FOUND;
}
constexpr DWORD PERIOD_MS = 10;
static HRESULT MFAddPeriodicCallback(void (*callback)(IUnknown *), IUnknown *context, DWORD *key) {
    if (!callback) return E_POINTER;
    auto on = std::make_shared<std::atomic<bool>>(true);
    auto held = Ref<IUnknown>::share(context);
    DWORD k;
    { std::lock_guard hold(waits().lock); k = static_cast<DWORD>(waits().next++); waits().periodic[k] = on; }
    if (key) *key = k;
    run([=] { while (*on) { callback(held.get()); nap(std::chrono::milliseconds(PERIOD_MS)); } });
    return S_OK;
}
static HRESULT MFRemovePeriodicCallback(DWORD key) {
    std::lock_guard hold(waits().lock);
    auto i = waits().periodic.find(key);
    if (i == waits().periodic.end()) return E_INVALIDARG;
    *i->second = false;
    waits().periodic.erase(i);
    return S_OK;
}
static HRESULT MFGetTimerPeriodicity(DWORD *out) { if (!out) return E_POINTER; *out = PERIOD_MS; return S_OK; }
static HRESULT MFAllocateWorkQueue(DWORD *out) { if (!out) return E_POINTER; *out = queues().make(1); return S_OK; }
static HRESULT MFAllocateWorkQueueEx(DWORD kind, DWORD *out) { if (!out) return E_POINTER; if (kind > 2) return E_INVALIDARG; *out = queues().make(kind == 2 ? 4 : 1); return S_OK; }
static HRESULT MFAllocateSerialWorkQueue(DWORD of, DWORD *out) { if (!out) return E_POINTER; if (!queues().find(of)) return MF_E_INVALID_WORKQUEUE; *out = queues().make(1); return S_OK; }
static HRESULT MFLockWorkQueue(DWORD n) { return queues().use(n) ? S_OK : MF_E_INVALID_WORKQUEUE; }
static HRESULT MFUnlockWorkQueue(DWORD n) { return queues().drop(n) ? S_OK : MF_E_INVALID_WORKQUEUE; }
// The classes of the multimedia scheduler are all the same here.
static HRESULT MFLockSharedWorkQueue(mbi::wide, LONG, DWORD *task, DWORD *out) { if (!out) return E_POINTER; if (task && !*task) *task = 1; *out = MULTITHREADED_QUEUE; return S_OK; }
static HRESULT MFLockPlatform() { return S_OK; }
static HRESULT MFUnlockPlatform() { return S_OK; }
static HRESULT MFBeginRegisterWorkQueueWithMMCSS(DWORD, mbi::wide, DWORD, IMFAsyncCallback *callback, IUnknown *state) { return callback ? complete(new_result(nullptr, callback, state).get(), S_OK) : E_POINTER; }
static HRESULT MFEndRegisterWorkQueueWithMMCSS(IMFAsyncResult *r, DWORD *task) { if (!r || !task) return E_POINTER; *task = 1; return r->GetStatus(); }
static HRESULT MFBeginUnregisterWorkQueueWithMMCSS(DWORD, IMFAsyncCallback *callback, IUnknown *state) { return callback ? complete(new_result(nullptr, callback, state).get(), S_OK) : E_POINTER; }
static HRESULT MFEndUnregisterWorkQueueWithMMCSS(IMFAsyncResult *r) { return r ? r->GetStatus() : E_POINTER; }

// Memory, for what programs take with it and give back with it.
static void *MFHeapAlloc(size_t size, DWORD flags, mbi::string, int32_t, DWORD) {
    void *p = task_memory(size);
    if (p && flags & 8) memset(p, 0, size);
    return p;
}
static void MFHeapFree(void *p) { task_free(p); }
static HRESULT MFCreateCollection(IMFCollection **out) { return hand(out, new_collection()); }

// Byte streams.

constexpr DWORD READABLE = 1, WRITABLE = 2, SEEKABLE = 4;
class ByteStream final : public Attributed<IMFByteStream, IMFAttributes> {
    std::mutex lock;
    int64_t at = 0;
    DWORD flags;
    std::atomic<bool> closed{false};
    struct Count final : Object<IUnknown> { ULONG n; explicit Count(ULONG n) : n(n) {} };
    HRESULT finish(IMFAsyncResult *result, Out<ULONG> count) {
        if (!result || !count) return E_POINTER;
        IUnknown *o = nullptr;
        *count = 0;
        if (failed(result->GetObject(&o)) || !o) return E_INVALIDARG;
        Ref<IUnknown> held(o);
        *count = static_cast<Count *>(o)->n;
        return result->GetStatus();
    }
    // The object of a result is this bridge's Count, made before the work is.
    HRESULT later(IMFAsyncCallback *callback, IUnknown *state, std::function<HRESULT(ULONG &)> what) {
        if (!callback) return E_POINTER;
        auto me = Ref<ByteStream>::share(this);
        auto count = Ref<Count>(new Count(0));
        auto result = new_result(count.get(), callback, state);
        post(STANDARD_QUEUE, [=] { HRESULT r = what(count->n); (void)me; complete(result.get(), r); });
        return S_OK;
    }
public:
    static constexpr GUID MINE = mbi::guid_of("9C1E5B0A-6D3F-4E0C-9B4F-3A5D1C6E7F02");
    std::shared_ptr<media::Bytes> bytes;
    ByteStream(std::shared_ptr<media::Bytes> b, DWORD flags) : flags(flags), bytes(std::move(b)) {}
    void *other(const GUID &iid) override { return iid == MINE ? this : nullptr; }
    void to_end() { at = std::max<int64_t>(bytes->size(), 0); }
    HRESULT GetCapabilities(Out<DWORD> out) override { if (!out) return E_POINTER; *out = flags; return S_OK; }
    HRESULT GetLength(Out<uint64_t> out) override { if (!out) return E_POINTER; *out = static_cast<uint64_t>(bytes->size()); return S_OK; }
    HRESULT SetLength(uint64_t n) override { return flags & WRITABLE && bytes->resize(static_cast<int64_t>(n)) ? S_OK : E_ACCESSDENIED; }
    HRESULT GetCurrentPosition(Out<uint64_t> out) override { if (!out) return E_POINTER; std::lock_guard hold(lock); *out = static_cast<uint64_t>(at); return S_OK; }
    HRESULT SetCurrentPosition(uint64_t n) override { std::lock_guard hold(lock); at = static_cast<int64_t>(n); return S_OK; }
    HRESULT IsEndOfStream(Out<BOOL> out) override { if (!out) return E_POINTER; std::lock_guard hold(lock); *out = bytes->size() >= 0 && at >= bytes->size(); return S_OK; }
    HRESULT Read(mbi::out<BYTE, mbi::times(2)> to, ULONG size, Out<ULONG> count) override {
        if (!to) return E_POINTER;
        if (closed) return MF_E_SHUTDOWN;
        std::lock_guard hold(lock);
        ULONG done = 0;
        while (done < size) {
            int n = bytes->read(at, to + done, static_cast<int>(std::min<ULONG>(size - done, 1 << 24)));
            if (n < 0 && !done) return E_FAIL;
            if (n <= 0) break;
            at += n;
            done += static_cast<ULONG>(n);
        }
        if (count) *count = done;
        return S_OK;
    }
    HRESULT BeginRead(BYTE *to, ULONG size, IMFAsyncCallback *callback, IUnknown *state) override { return later(callback, state, [=, this](ULONG &n) { return Read({ to }, size, { &n }); }); }
    HRESULT EndRead(IMFAsyncResult *result, Out<ULONG> count) override { return finish(result, count); }
    HRESULT Write(mbi::in<BYTE, mbi::times(2)> from, ULONG size, Out<ULONG> count) override {
        if (!from) return E_POINTER;
        if (closed) return MF_E_SHUTDOWN;
        if (!(flags & WRITABLE)) return E_ACCESSDENIED;
        std::lock_guard hold(lock);
        ULONG done = 0;
        while (done < size) {
            int n = bytes->write(at, from + done, static_cast<int>(std::min<ULONG>(size - done, 1 << 24)));
            if (n <= 0) return E_FAIL;
            at += n;
            done += static_cast<ULONG>(n);
        }
        if (count) *count = done;
        return S_OK;
    }
    HRESULT BeginWrite(const BYTE *from, ULONG size, IMFAsyncCallback *callback, IUnknown *state) override { return later(callback, state, [=, this](ULONG &n) { return Write({ from }, size, { &n }); }); }
    HRESULT EndWrite(IMFAsyncResult *result, Out<ULONG> count) override { return finish(result, count); }
    HRESULT Seek(DWORD from, int64_t by, DWORD, Out<uint64_t> now) override {
        std::lock_guard hold(lock);
        int64_t to = from ? at + by : by;
        if (from > 1 || to < 0) return E_INVALIDARG;
        at = to;
        if (now) *now = static_cast<uint64_t>(to);
        return S_OK;
    }
    HRESULT Flush() override { return S_OK; }
    HRESULT Close() override { closed = true; return S_OK; }
};

// Of what a 32-bit program writes to memory that it is only to write to, the host brings back what isn't 0.
static void fresh(uint8_t *to, int size) { if (host->narrow && size > 0) memset(to, 0, static_cast<size_t>(size)); }

// A stream of the program's as bytes.
class StreamBytes final : public media::Bytes {
    Ref<IStream> stream;
    std::mutex lock;
    int64_t length = -1;
public:
    explicit StreamBytes(IStream *s) : stream(Ref<IStream>::share(s)) {
        uint64_t end = 0;
        if (!failed(s->Seek(0, 2, { &end }))) length = static_cast<int64_t>(end);
        s->Seek(0, 0, { nullptr });
    }
    int64_t size() override { return length; }
    int read(int64_t at, uint8_t *to, int size) override {
        std::lock_guard hold(lock);
        ULONG n = 0;
        if (length >= 0 && at >= length) return 0;
        if (failed(stream->Seek(at, 0, { nullptr }))) return -1;
        fresh(to, size);
        return failed(stream->Read({ to }, static_cast<ULONG>(size), { &n })) ? -1 : static_cast<int>(n);
    }
    int write(int64_t at, const uint8_t *from, int size) override {
        std::lock_guard hold(lock);
        ULONG n = 0;
        if (failed(stream->Seek(at, 0, { nullptr })) || failed(stream->Write({ from }, static_cast<ULONG>(size), { &n }))) return -1;
        length = std::max(length, at + n);
        return static_cast<int>(n);
    }
    bool resize(int64_t n) override { std::lock_guard hold(lock); if (failed(stream->SetSize(static_cast<uint64_t>(n)))) return false; length = n; return true; }
};
class ByteStreamBytes final : public media::Bytes {
    Ref<IMFByteStream> stream;
    std::mutex lock;
    int64_t length = -1;
public:
    explicit ByteStreamBytes(IMFByteStream *s) : stream(Ref<IMFByteStream>::share(s)) { uint64_t n = 0; if (!failed(s->GetLength({ &n })) && n != UINT64_MAX) length = static_cast<int64_t>(n); }
    int64_t size() override { return length; }
    int read(int64_t at, uint8_t *to, int size) override {
        std::lock_guard hold(lock);
        ULONG n = 0;
        if (length >= 0 && at >= length) return 0;
        if (failed(stream->SetCurrentPosition(static_cast<uint64_t>(at)))) return -1;
        fresh(to, size);
        return failed(stream->Read({ to }, static_cast<ULONG>(size), { &n })) ? -1 : static_cast<int>(n);
    }
    int write(int64_t at, const uint8_t *from, int size) override {
        std::lock_guard hold(lock);
        ULONG n = 0;
        if (failed(stream->SetCurrentPosition(static_cast<uint64_t>(at))) || failed(stream->Write({ from }, static_cast<ULONG>(size), { &n }))) return -1;
        if (length >= 0) length = std::max(length, at + n);
        return static_cast<int>(n);
    }
};
std::shared_ptr<media::Bytes> bytes_of(IStream *s) { return std::make_shared<StreamBytes>(s); }
std::shared_ptr<media::Bytes> bytes_of(IMFByteStream *s) {
    if (auto own = mine<ByteStream>(s)) return own->bytes;
    return std::make_shared<ByteStreamBytes>(s);
}
IMFByteStream *new_byte_stream(std::shared_ptr<media::Bytes> b) { return new ByteStream(std::move(b), READABLE | SEEKABLE); }

std::u16string path_of(const WCHAR *url) {
    std::u16string t = url;
    auto starts = [&](const char16_t *with) { for (size_t i = 0; with[i]; i++) if (i >= t.size() || (t[i] < 128 && t[i] >= 'A' && t[i] <= 'Z' ? t[i] + 32 : t[i]) != with[i]) return false; return true; };
    if (!starts(u"file:")) return t.find(u"://") == std::u16string::npos ? t : std::u16string();
    size_t from = 5;
    while (from < t.size() && (t[from] == '/' || t[from] == '\\')) from++;
    bool server = from == 7 && !(t.size() > from + 1 && t[from + 1] == ':');    // file://server/share
    std::string bytes = narrow(t.c_str() + from), plain;
    for (size_t i = 0; i < bytes.size(); i++) {
        if (bytes[i] == '%' && i + 2 < bytes.size() && isxdigit(static_cast<uint8_t>(bytes[i + 1])) && isxdigit(static_cast<uint8_t>(bytes[i + 2]))) { plain += static_cast<char>(strtol(bytes.substr(i + 1, 2).c_str(), nullptr, 16)); i += 2; }
        else plain += bytes[i] == '/' ? '\\' : bytes[i];
    }
    return (server ? u"\\\\" : u"") + widen(plain);
}
std::string mac_path_of(const std::u16string &path) {
    std::string to(4096, 0);
    size_t n = host->mac_path(reinterpret_cast<const uint16_t *>(path.c_str()), to.data(), to.size());
    if (!n || n > to.size()) return {};
    to.resize(strlen(to.c_str()));
    return to;
}
HRESULT open_url(const WCHAR *url, std::shared_ptr<media::Bytes> &out) {
    if (!url || !*url) return E_INVALIDARG;
    std::u16string path = path_of(url);
    if (path.empty()) return MF_E_UNSUPPORTED_SCHEME;
    out = media::file_bytes(mac_path_of(path));
    return out ? S_OK : hr(0x80070002);
}
static HRESULT MFCreateFile(DWORD access, DWORD mode, DWORD, mbi::wide url, IMFByteStream **out) {
    if (!out || !url) return E_POINTER;
    *out = nullptr;
    std::u16string path = path_of(url);
    if (path.empty()) return E_INVALIDARG;
    std::string at = mac_path_of(path);
    bool there = !::access(at.c_str(), F_OK), write = access & 2;
    int flags = write ? O_RDWR : O_RDONLY;
    switch (mode) {
        case 0: if (!there) return hr(0x80070002); break;           // it must be there
        case 1: if (there) return hr(0x80070050); flags |= O_CREAT; break;
        case 2: flags |= O_CREAT | (write ? O_TRUNC : 0); break;
        case 3: flags |= O_CREAT; break;                            // it goes on at the end
        case 4: flags |= O_CREAT | (write ? O_TRUNC : 0); break;
        default: return E_INVALIDARG;
    }
    auto bytes = media::file_bytes(at, flags);
    if (!bytes) return E_ACCESSDENIED;
    auto *s = new ByteStream(std::move(bytes), (access & 1 ? READABLE : 0) | (write ? WRITABLE : 0) | SEEKABLE);
    if (mode == 3) s->to_end();
    s->store->SetString(MF_BYTESTREAM_ORIGIN_NAME, url);
    *out = s;
    return S_OK;
}
static HRESULT MFCreateMFByteStreamOnStream(IStream *stream, IMFByteStream **out) {
    if (!stream || !out) return E_POINTER;
    return hand(out, static_cast<IMFByteStream *>(new ByteStream(bytes_of(stream), READABLE | WRITABLE | SEEKABLE)));
}
// Partial: a stream of WinRT's has to be an IStream too.
static HRESULT MFCreateMFByteStreamOnStreamEx(IUnknown *stream, IMFByteStream **out) {
    if (!stream || !out) return E_POINTER;
    *out = nullptr;
    if (auto s = query<IStream>(stream)) return MFCreateMFByteStreamOnStream(s.get(), out);
    if (auto b = query<IMFByteStream>(stream)) { *out = b.give(); return S_OK; }
    return E_NOINTERFACE;
}

// Pictures.

static const PixelKind *kind_of(const GUID &g) { return pixel_kind(g); }
static HRESULT MFCalculateImageSize(const GUID &sub, UINT width, UINT height, UINT *out) {
    if (!out) return E_POINTER;
    *out = 0;
    auto *k = kind_of(sub);
    if (!k) return E_INVALIDARG;
    int w = static_cast<int>(width), h = static_cast<int>(height);
    media::Picture p = { k->format, k->swapped, w, h, least_stride(*k, w) };
    *out = static_cast<UINT>(p.size());
    return S_OK;
}
static const PixelKind *kind_of(DWORD format) { return pixel_kind(numbered(format)); }
static HRESULT MFGetStrideForBitmapInfoHeader(DWORD format, DWORD width, LONG *out) {
    if (!out) return E_POINTER;
    auto *k = kind_of(format ? format : 22);
    if (!k) return MF_E_INVALIDMEDIATYPE;
    // A DIB's last line comes first.
    *out = k->rgb ? -least_stride(*k, static_cast<int>(width)) : least_stride(*k, static_cast<int>(width));
    return S_OK;
}
static HRESULT MFGetPlaneSize(DWORD format, DWORD width, DWORD height, DWORD *out) {
    if (!out) return E_POINTER;
    auto *k = kind_of(format);
    if (!k) return MF_E_INVALIDMEDIATYPE;
    UINT size = 0;
    HRESULT r = MFCalculateImageSize(k->subtype, width, height, &size);
    *out = size;
    return r;
}
static HRESULT MFCopyImage(BYTE *to, LONG to_stride, const BYTE *from, LONG from_stride, DWORD width, DWORD lines) {
    if (!to || !from) return E_POINTER;
    for (DWORD y = 0; y < lines; y++) memcpy(to + static_cast<ptrdiff_t>(y) * to_stride, from + static_cast<ptrdiff_t>(y) * from_stride, width);
    return S_OK;
}
static HRESULT MFAverageTimePerFrameToFrameRate(uint64_t time, UINT *over, UINT *under) {
    if (!over || !under) return E_POINTER;
    *over = *under = 0;
    if (!time) return S_OK;
    constexpr UINT usual[][2] = { { 60000, 1001 }, { 30000, 1001 }, { 24000, 1001 }, { 60, 1 }, { 30, 1 }, { 50, 1 }, { 25, 1 }, { 24, 1 } };
    for (auto &u : usual) if (std::llabs(static_cast<long long>(time) - llround(1e7 * u[1] / u[0])) <= 20) { *over = u[0]; *under = u[1]; return S_OK; }
    uint64_t a = 10000000, b = time;
    while (b) { uint64_t c = a % b; a = b; b = c; }
    *over = static_cast<UINT>(10000000 / a);
    *under = static_cast<UINT>(time / a);
    return S_OK;
}
// The media types of before Windows 7, which have their format as a structure too.
template <class I> class OldType : public Attributed<I> {
protected:
    Ref<IMFMediaType> type;
public:
    explicit OldType(Ref<IMFMediaType> t) : type(t) { this->store = query<IMFAttributes>(t); }
    HRESULT GetMajorType(mbi::out<uint32_t, mbi::fixed(4)> g) override { return type->GetMajorType(g); }
    HRESULT IsCompressedFormat(Out<BOOL> is) override { return type->IsCompressedFormat(is); }
    HRESULT IsEqual(IMFMediaType *other, Out<DWORD> flags) override { return type->IsEqual(other, flags); }
    HRESULT GetRepresentation(GUID kind, Out<void *> out) override { return type->GetRepresentation(kind, out); }
    HRESULT FreeRepresentation(GUID kind, void *what) override { return type->FreeRepresentation(kind, what); }
};
class VideoType final : public OldType<IMFVideoMediaType> {
public:
    using OldType::OldType;
    // Partial: there is no MFVIDEOFORMAT; the attributes say it all.
    const void *GetVideoFormat() override { return nullptr; }
    HRESULT GetVideoRepresentation(GUID kind, Out<void *> out, LONG) override { return type->GetRepresentation(kind, out); }
};
class AudioType final : public OldType<IMFAudioMediaType> {
    Reachable format;
public:
    AudioType(Ref<IMFMediaType> t, const WAVEFORMATEX *w, size_t size) : OldType(t), format(std::max(size, sizeof *w)) { memcpy(format.data(), w, size); }
    const void *GetAudioFormat() override { return format.data(); }
};
struct BitmapInfoHeader { DWORD size; LONG width, height; WORD planes, bits; DWORD compression, image, x, y, used, important; };
static HRESULT video(IMFVideoMediaType **out, Ref<IMFMediaType> t) { return hand(out, t ? static_cast<IMFVideoMediaType *>(new VideoType(t)) : nullptr); }
static HRESULT MFCreateVideoMediaTypeFromSubtype(const GUID &sub, IMFVideoMediaType **out) {
    auto t = new_type();
    if (t) { t->SetGUID(MF_MT_MAJOR_TYPE, MFMediaType_Video); t->SetGUID(MF_MT_SUBTYPE, sub); }
    return video(out, t);
}
static HRESULT from_bitmap_header(const BitmapInfoHeader *h, uint64_t rate, uint64_t shape, DWORD interlace, Ref<IMFMediaType> &out) {
    GUID sub = h->compression == 0 ? numbered(h->bits == 32 ? 22 : h->bits == 24 ? 20 : h->bits == 16 ? 24 : 41) : h->compression == 3 ? numbered(h->bits == 32 ? 22 : 23) : numbered(h->compression);
    auto t = new_type();
    if (!t) return E_OUTOFMEMORY;
    t->SetGUID(MF_MT_MAJOR_TYPE, MFMediaType_Video);
    t->SetGUID(MF_MT_SUBTYPE, sub);
    t->SetUINT64(MF_MT_FRAME_SIZE, two(static_cast<uint32_t>(h->width), static_cast<uint32_t>(std::abs(h->height))));
    if (auto *k = pixel_kind(sub)) {
        int s = least_stride(*k, h->width);
        t->SetUINT32(MF_MT_DEFAULT_STRIDE, static_cast<UINT>(k->rgb && h->height > 0 ? -s : s));
        t->SetUINT32(MF_MT_ALL_SAMPLES_INDEPENDENT, 1);
        t->SetUINT32(MF_MT_FIXED_SIZE_SAMPLES, 1);
    }
    if (h->image) t->SetUINT32(MF_MT_SAMPLE_SIZE, h->image);
    if (rate) t->SetUINT64(MF_MT_FRAME_RATE, rate);
    t->SetUINT64(MF_MT_PIXEL_ASPECT_RATIO, shape ? shape : two(1, 1));
    t->SetUINT32(MF_MT_INTERLACE_MODE, interlace ? interlace : 2);
    out = t;
    return S_OK;
}
static HRESULT video(const BitmapInfoHeader *h, uint64_t rate, uint64_t shape, DWORD interlace, IMFVideoMediaType **out) {
    if (!h || !out) return E_POINTER;
    *out = nullptr;
    Ref<IMFMediaType> t;
    HRESULT r = from_bitmap_header(h, rate, shape, interlace, t);
    return failed(r) ? r : video(out, t);
}
static HRESULT MFCreateVideoMediaTypeFromBitMapInfoHeaderEx(const BitmapInfoHeader *h, UINT, DWORD x, DWORD y, DWORD interlace, uint64_t, DWORD over, DWORD under, DWORD, IMFVideoMediaType **out) { return video(h, two(over, under), two(x, y), interlace, out); }
static HRESULT MFCreateVideoMediaTypeFromBitMapInfoHeader(const BitmapInfoHeader *h, DWORD x, DWORD y, DWORD interlace, uint64_t, uint64_t over, uint64_t under, DWORD, IMFVideoMediaType **out) { return video(h, two(static_cast<uint32_t>(over), static_cast<uint32_t>(under)), two(x, y), interlace, out); }
// VIDEOINFOHEADER and VIDEOINFOHEADER2 have no pointers.
struct VideoInfoHeader { RECT source, target; DWORD rate, errors; int64_t frame; BitmapInfoHeader picture; };
struct VideoInfoHeader2 { RECT source, target; DWORD rate, errors; int64_t frame; DWORD interlace, protection, x, y, control, reserved; BitmapInfoHeader picture; };
static HRESULT finish_header(IMFMediaType *t, const GUID *sub, const uint8_t *more, size_t size, int64_t frame) {
    if (sub) t->SetGUID(MF_MT_SUBTYPE, *sub);
    UINT over = 0, under = 0;
    if (frame > 0 && !failed(MFAverageTimePerFrameToFrameRate(static_cast<uint64_t>(frame), &over, &under))) t->SetUINT64(MF_MT_FRAME_RATE, two(over, under));
    if (size) t->SetBlob(MF_MT_USER_DATA, { more }, static_cast<UINT>(size));
    return S_OK;
}
template <class H> static HRESULT init_from_header(IMFMediaType *t, const H *h, UINT size, const GUID *sub, uint64_t shape) {
    if (!t || !h) return E_POINTER;
    if (size < sizeof(H)) return E_INVALIDARG;
    Ref<IMFMediaType> own;
    HRESULT r = from_bitmap_header(&h->picture, 0, shape, 0, own);
    if (failed(r)) return r;
    own->CopyAllItems(t);
    return finish_header(t, sub, reinterpret_cast<const uint8_t *>(h + 1), size - sizeof(H), h->frame);
}
static HRESULT MFInitMediaTypeFromVideoInfoHeader(IMFMediaType *t, const VideoInfoHeader *h, UINT size, const GUID *sub) { return init_from_header(t, h, size, sub, two(1, 1)); }
static HRESULT MFInitMediaTypeFromVideoInfoHeader2(IMFMediaType *t, const VideoInfoHeader2 *h, UINT size, const GUID *sub) { return init_from_header(t, h, size, sub, two(1, 1)); }
// The pieces of what MFCreate2DMediaBuffer and MFCreateMediaBufferFromMediaType make.
static HRESULT MFCreate2DMediaBuffer(DWORD width, DWORD height, DWORD format, BOOL, IMFMediaBuffer **out) {
    if (!out) return E_POINTER;
    *out = nullptr;
    auto *k = kind_of(format);
    if (!k) return MF_E_INVALIDMEDIATYPE;
    uint8_t *data;
    int w = static_cast<int>(width);
    return hand(out, picture_buffer({ k->format, k->swapped, w, static_cast<int>(height), least_stride(*k, w) }, data).give());
}
static HRESULT MFCreateMediaBufferFromMediaType(IMFMediaType *type, int64_t duration, DWORD least, DWORD, IMFMediaBuffer **out) {
    if (!type || !out) return E_POINTER;
    *out = nullptr;
    const PixelKind *k = nullptr;
    int w = 0, h = 0, stride = 0;
    if (read_picture(type, k, w, h, stride) && w && h) return MFCreate2DMediaBuffer(static_cast<DWORD>(w), static_cast<DWORD>(h), k->subtype.a, 0, out);
    audio::Format f;
    if (!read_sound(type, f)) return MF_E_INVALIDMEDIATYPE;
    auto size = static_cast<size_t>(duration * f.rate / media::SECOND) * f.frame();
    return hand(out, new_buffer(std::max<size_t>(size, std::max(least, f.frame()))).give());
}
static HRESULT MFCreateAudioMediaType(const WAVEFORMATEX *w, IMFAudioMediaType **out) {
    if (!w || !out) return E_POINTER;
    *out = nullptr;
    auto t = new_type();
    if (!t) return E_OUTOFMEMORY;
    size_t size = w->wFormatTag == WAVE_FORMAT_PCM ? 16 : sizeof *w + w->cbSize;
    HRESULT r = mfplat("MFInitMediaTypeFromWaveFormatEx", "i{by:IMFMediaType}pI", t.get(), w, std::max(size, sizeof *w));
    return failed(r) ? r : hand(out, static_cast<IMFAudioMediaType *>(new AudioType(t, w, size)));
}

// A media type as DirectShow has it. Microsoft's page: a format of GUID_NULL is one that follows from the major type and the subtype.
// It doesn't say which: here a wave format for sound, and for pictures the longer header only if the shorter can't say it.
static uint64_t long_of(IMFAttributes *a, const GUID &key) { uint64_t v = 0; return failed(a->GetUINT64(key, { &v })) ? 0 : v; }
static UINT short_of(IMFAttributes *a, const GUID &key) { UINT v = 0; return failed(a->GetUINT32(key, { &v })) ? 0 : v; }
static GUID guid_at(IMFAttributes *a, const GUID &key) { GUID g{}; if (failed(a->GetGUID(key, { reinterpret_cast<uint32_t *>(&g) }))) g = GUID{}; return g; }
static std::vector<uint8_t> blob_of(IMFAttributes *a, const GUID &key) {
    UINT n = 0;
    std::vector<uint8_t> b;
    if (failed(a->GetBlobSize(key, { &n })) || !n) return b;
    b.resize(n);
    if (failed(a->GetBlob(key, { b.data() }, n, { nullptr }))) b.clear();
    return b;
}
static HRESULT directshow_type(IMFMediaType *t, GUID kind, Type &out) {
    out.major = guid_at(t, MF_MT_MAJOR_TYPE);
    out.sub = guid_at(t, MF_MT_SUBTYPE);
    out.temporal = !short_of(t, MF_MT_ALL_SAMPLES_INDEPENDENT);
    out.fixed = short_of(t, MF_MT_FIXED_SIZE_SAMPLES) != 0;
    out.size = short_of(t, MF_MT_SAMPLE_SIZE);
    if (out.major == MFMediaType_Audio) {
        if (!(kind == GUID_NULL) && !(kind == FORMAT_WaveFormatEx)) return MF_E_INVALIDMEDIATYPE;
        void *wave = nullptr;
        HRESULT r = mfplat("MFCreateWaveFormatExFromMFMediaType", "i{by:IMFMediaType}{out:ptr}pI", t, &wave, nullptr, 0);
        if (failed(r)) return r;
        auto *w = static_cast<const WAVEFORMATEX *>(wave);
        out.format.assign(static_cast<uint8_t *>(wave), static_cast<uint8_t *>(wave) + sizeof *w + w->cbSize);
        if (!out.size) out.size = w->nBlockAlign;
        task_free(wave);
        out.kind = FORMAT_WaveFormatEx;
        return S_OK;
    }
    if (!(out.major == MFMediaType_Video)) return MF_E_INVALIDMEDIATYPE;
    uint64_t frame = long_of(t, MF_MT_FRAME_SIZE), rate = long_of(t, MF_MT_FRAME_RATE), shape = long_of(t, MF_MT_PIXEL_ASPECT_RATIO);
    auto w = static_cast<UINT>(frame >> 32), h = static_cast<UINT>(frame), over = static_cast<UINT>(shape >> 32), under = static_cast<UINT>(shape);
    UINT interlace = short_of(t, MF_MT_INTERLACE_MODE);
    bool square = !over || !under || over == under, whole = interlace == 0 || interlace == 2;
    if (kind == GUID_NULL) kind = square && whole ? FORMAT_VideoInfo : FORMAT_VideoInfo2;
    if (!(kind == FORMAT_VideoInfo) && !(kind == FORMAT_VideoInfo2)) return MF_E_INVALIDMEDIATYPE;
    if (!w || !h) return MF_E_INVALIDMEDIATYPE;
    out.kind = kind;
    BitmapInfoHeader b = { sizeof b, static_cast<LONG>(w), static_cast<LONG>(h), 1, 0, out.sub.a, out.size, 0, 0, 0, 0 };
    if (auto *k = pixel_kind(out.sub)) {
        UINT all = 0;
        MFCalculateImageSize(out.sub, w, h, &all);
        if (!b.image) b.image = all;
        b.bits = static_cast<WORD>(uint64_t(all) * 8 / (uint64_t(w) * h));
        if (k->rgb) {
            b.compression = 0;
            // A height below zero says that the first line comes first.
            if (static_cast<int32_t>(short_of(t, MF_MT_DEFAULT_STRIDE)) > 0) b.height = -b.height;
            if (out.sub == MFVideoFormat_RGB32) out.sub = MEDIASUBTYPE_RGB32;
            else if (out.sub == MFVideoFormat_RGB24) out.sub = MEDIASUBTYPE_RGB24;
        }
        if (!out.size) out.size = b.image;
    }
    int64_t each = rate >> 32 && static_cast<UINT>(rate) ? llround(1e7 * static_cast<UINT>(rate) / static_cast<UINT>(rate >> 32)) : 0;
    DWORD bits = short_of(t, MF_MT_AVG_BITRATE);
    RECT area = { 0, 0, static_cast<LONG>(w), static_cast<LONG>(h) };
    auto put = [&](const auto &header) { auto *p = reinterpret_cast<const uint8_t *>(&header); out.format.assign(p, p + sizeof header); };
    if (kind == FORMAT_VideoInfo) put(VideoInfoHeader{ area, area, bits, 0, each, b });
    else {
        // The shape of the picture, not of a pixel. AMINTERLACE_IsInterlaced, and Field1First unless the lower one is first.
        uint64_t x = uint64_t(w) * (square ? 1 : over), y = uint64_t(h) * (square ? 1 : under);
        for (uint64_t p = x, q = y; ; ) { if (!q) { x /= p; y /= p; break; } uint64_t c = p % q; p = q; q = c; }
        put(VideoInfoHeader2{ area, area, bits, 0, each, whole ? 0u : interlace == 4 ? 1u : 5u, 0, static_cast<DWORD>(x), static_cast<DWORD>(y), 0, 0, b });
    }
    auto more = blob_of(t, MF_MT_USER_DATA);
    out.format.insert(out.format.end(), more.begin(), more.end());
    return S_OK;
}
static HRESULT MFInitAMMediaTypeFromMFMediaType(IMFMediaType *t, GUID kind, Out<MediaType> out) {
    if (!t || !out) return E_POINTER;
    Type made;
    HRESULT r = directshow_type(t, kind, made);
    return failed(r) ? r : made.give(out);
}
static HRESULT MFCreateAMMediaTypeFromMFMediaType(IMFMediaType *t, GUID kind, mbi::out<void *> out) {
    if (!t || !out) return E_POINTER;
    *out = nullptr;
    Type made;
    HRESULT r = directshow_type(t, kind, made);
    if (failed(r)) return r;
    *out = made.made();
    return *out ? S_OK : E_OUTOFMEMORY;
}

// A store of attributes in a stream. The pages say nothing of how it lies there, as only the other of the two reads it: a mark, how many
// there are, and of each its key, its type, its size and what it is. Partial: objects can't go along.
constexpr UINT STORE_MARK = 0x3154414D;
static HRESULT MFSerializeAttributesToStream(IMFAttributes *a, DWORD options, IStream *to) {
    if (!a || !to) return E_POINTER;
    std::vector<uint8_t> all(8);
    auto add = [&](const void *p, size_t n) { auto *b = static_cast<const uint8_t *>(p); all.insert(all.end(), b, b + n); };
    UINT count = 0, kept = 0;
    a->LockStore();
    HRESULT r = a->GetCount({ &count });
    for (UINT i = 0; i < count && !failed(r); i++) {
        GUID key;
        DWORD type = 0;
        r = a->GetItemByIndex(i, { reinterpret_cast<uint32_t *>(&key) }, { nullptr });
        if (!failed(r)) r = a->GetItemType(key, { &type });
        if (failed(r)) break;
        std::vector<uint8_t> v;
        if (type == VT_UNKNOWN) { if (options & 1) r = E_NOTIMPL; continue; }
        if (type == VT_UI4) { UINT x = short_of(a, key); v.resize(4); memcpy(v.data(), &x, 4); }
        else if (type == VT_UI8) { uint64_t x = long_of(a, key); v.resize(8); memcpy(v.data(), &x, 8); }
        else if (type == VT_R8) { double x = 0; a->GetDouble(key, { &x }); v.resize(8); memcpy(v.data(), &x, 8); }
        else if (type == VT_CLSID) { GUID x = guid_at(a, key); v.resize(16); memcpy(v.data(), &x, 16); }
        else if (type == VT_LPWSTR) { UINT n = 0; a->GetStringLength(key, { &n }); v.resize(2 * (size_t(n) + 1)); r = a->GetString(key, { reinterpret_cast<WCHAR *>(v.data()) }, n + 1, { nullptr }); }
        else v = blob_of(a, key);
        auto size = static_cast<UINT>(v.size());
        add(&key, 16); add(&type, 4); add(&size, 4); add(v.data(), size);
        kept++;
    }
    a->UnlockStore();
    if (failed(r)) return r;
    memcpy(all.data(), &STORE_MARK, 4);
    memcpy(all.data() + 4, &kept, 4);
    return to->Write({ all.data() }, static_cast<ULONG>(all.size()), { nullptr });
}
static HRESULT read_all(IStream *from, void *to, UINT size) {
    ULONG got = 0;
    HRESULT r = size ? from->Read({ static_cast<BYTE *>(to) }, size, { &got }) : S_OK;
    return failed(r) ? r : got == size ? S_OK : E_FAIL;
}
static HRESULT MFDeserializeAttributesFromStream(IMFAttributes *a, DWORD, IStream *from) {
    if (!a || !from) return E_POINTER;
    UINT head[2] = {};
    HRESULT r = read_all(from, head, sizeof head);
    if (failed(r)) return r;
    if (head[0] != STORE_MARK) return E_INVALIDARG;
    r = a->DeleteAllItems();
    for (UINT i = 0; i < head[1] && !failed(r); i++) {
        struct { GUID key; DWORD type; UINT size; } of;
        r = read_all(from, &of, sizeof of);
        if (failed(r)) break;
        if (of.size > 1u << 28) return E_INVALIDARG;
        std::vector<uint8_t> v(size_t(of.size) + 2);
        r = read_all(from, v.data(), of.size);
        if (failed(r)) break;
        auto as = [&]<class T>(T x) { if (of.size == sizeof x) memcpy(&x, v.data(), sizeof x); return x; };
        if (of.type == VT_UI4) r = a->SetUINT32(of.key, as(UINT{}));
        else if (of.type == VT_UI8) r = a->SetUINT64(of.key, as(uint64_t{}));
        else if (of.type == VT_R8) r = a->SetDouble(of.key, as(double{}));
        else if (of.type == VT_CLSID) r = a->SetGUID(of.key, as(GUID{}));
        else if (of.type == VT_LPWSTR) r = a->SetString(of.key, { reinterpret_cast<const WCHAR *>(v.data()) });
        else r = a->SetBlob(of.key, { v.data() }, of.size);
    }
    return r;
}

extern const std::vector<mbi_export> platform_exports = {
    { "MFCreateAsyncResult", reinterpret_cast<void *>(MFCreateAsyncResult_), mbi::function<decltype(&MFCreateAsyncResult_)>::types.at, mbi::function<decltype(&MFCreateAsyncResult_)>::refs.data(), 0 },
    MBI_EXPORT(MFInvokeCallback, MFInvokeCallback), MBI_EXPORT(MFPutWorkItem, MFPutWorkItem), MBI_EXPORT(MFPutWorkItem2, MFPutWorkItem2), MBI_EXPORT(MFPutWorkItemEx, MFPutWorkItemEx), MBI_EXPORT(MFPutWorkItemEx2, MFPutWorkItemEx2),
    MBI_EXPORT(MFScheduleWorkItem, MFScheduleWorkItem), MBI_EXPORT(MFScheduleWorkItemEx, MFScheduleWorkItemEx), MBI_EXPORT(MFPutWaitingWorkItem, MFPutWaitingWorkItem), MBI_EXPORT(MFCancelWorkItem, MFCancelWorkItem),
    MBI_EXPORT(MFAddPeriodicCallback, MFAddPeriodicCallback), MBI_EXPORT(MFRemovePeriodicCallback, MFRemovePeriodicCallback), MBI_EXPORT(MFGetTimerPeriodicity, MFGetTimerPeriodicity),
    MBI_EXPORT(MFAllocateWorkQueue, MFAllocateWorkQueue), MBI_EXPORT(MFAllocateWorkQueueEx, MFAllocateWorkQueueEx), MBI_EXPORT(MFAllocateSerialWorkQueue, MFAllocateSerialWorkQueue), MBI_EXPORT(MFLockWorkQueue, MFLockWorkQueue), MBI_EXPORT(MFUnlockWorkQueue, MFUnlockWorkQueue),
    MBI_EXPORT(MFLockSharedWorkQueue, MFLockSharedWorkQueue), MBI_EXPORT(MFLockPlatform, MFLockPlatform), MBI_EXPORT(MFUnlockPlatform, MFUnlockPlatform),
    MBI_EXPORT(MFBeginRegisterWorkQueueWithMMCSS, MFBeginRegisterWorkQueueWithMMCSS), MBI_EXPORT(MFEndRegisterWorkQueueWithMMCSS, MFEndRegisterWorkQueueWithMMCSS),
    MBI_EXPORT(MFBeginUnregisterWorkQueueWithMMCSS, MFBeginUnregisterWorkQueueWithMMCSS), MBI_EXPORT(MFEndUnregisterWorkQueueWithMMCSS, MFEndUnregisterWorkQueueWithMMCSS),
    MBI_EXPORT(MFHeapAlloc, MFHeapAlloc), MBI_EXPORT(MFHeapFree, MFHeapFree), MBI_EXPORT(MFCreateCollection, MFCreateCollection),
    MBI_EXPORT(MFCreateFile, MFCreateFile), MBI_EXPORT(MFCreateMFByteStreamOnStream, MFCreateMFByteStreamOnStream), MBI_EXPORT(MFCreateMFByteStreamOnStreamEx, MFCreateMFByteStreamOnStreamEx),
    MBI_EXPORT(MFCalculateImageSize, MFCalculateImageSize), MBI_EXPORT(MFGetStrideForBitmapInfoHeader, MFGetStrideForBitmapInfoHeader), MBI_EXPORT(MFGetPlaneSize, MFGetPlaneSize), MBI_EXPORT(MFCopyImage, MFCopyImage),
    MBI_EXPORT(MFAverageTimePerFrameToFrameRate, MFAverageTimePerFrameToFrameRate), MBI_EXPORT(MFCreateVideoMediaTypeFromSubtype, MFCreateVideoMediaTypeFromSubtype),
    MBI_EXPORT(MFCreateVideoMediaTypeFromBitMapInfoHeader, MFCreateVideoMediaTypeFromBitMapInfoHeader), MBI_EXPORT(MFCreateVideoMediaTypeFromBitMapInfoHeaderEx, MFCreateVideoMediaTypeFromBitMapInfoHeaderEx),
    MBI_EXPORT(MFInitMediaTypeFromVideoInfoHeader, MFInitMediaTypeFromVideoInfoHeader), MBI_EXPORT(MFInitMediaTypeFromVideoInfoHeader2, MFInitMediaTypeFromVideoInfoHeader2),
    MBI_EXPORT(MFCreate2DMediaBuffer, MFCreate2DMediaBuffer), MBI_EXPORT(MFCreateMediaBufferFromMediaType, MFCreateMediaBufferFromMediaType),
    MBI_EXPORT(MFCreateAudioMediaType, MFCreateAudioMediaType),
    MBI_EXPORT(MFInitAMMediaTypeFromMFMediaType, MFInitAMMediaTypeFromMFMediaType), MBI_EXPORT(MFCreateAMMediaTypeFromMFMediaType, MFCreateAMMediaTypeFromMFMediaType),
    MBI_EXPORT(MFSerializeAttributesToStream, MFSerializeAttributesToStream), MBI_EXPORT(MFDeserializeAttributesFromStream, MFDeserializeAttributesFromStream),
};
