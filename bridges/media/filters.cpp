// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// The pieces of DirectShow's filters: types, pins, samples and their allocator, the clock, and the filters that read files.
// From Microsoft's documentation of "Writing DirectShow Filters", "How Filters Connect" and of each method.
#include "filters.hpp"
#include <algorithm>
#include <cmath>

using media::Frame, media::SECOND, media::Time;
Time clock_now() { return static_cast<Time>(clock_gettime_nsec_np(CLOCK_UPTIME_RAW) / 100); }

// Types.

struct BitmapInfo { DWORD size; LONG width, height; WORD planes, bits; DWORD compression, image; LONG x, y; DWORD used, important; };
struct VideoInfo { RECT source, target; DWORD rate, errors; int64_t each; BitmapInfo is; };
static_assert(sizeof(VideoInfo) == 88);

Type Type::of(const MediaType *p) {
    Type t;
    t.major = p->major; t.sub = p->sub; t.kind = p->kind; t.fixed = p->fixed; t.temporal = p->temporal; t.size = p->size;
    if (p->format && p->length) t.format.assign(p->format, p->format + p->length);
    return t;
}
// The first 60 bytes are the same for programs of both widths; the pointers after them aren't.
Type Type::at(const void *program) {
    auto *b = static_cast<const uint8_t *>(program);
    Type t;
    memcpy(&t.major, b, 16); memcpy(&t.sub, b + 16, 16); memcpy(&t.fixed, b + 32, 4); memcpy(&t.temporal, b + 36, 4); memcpy(&t.size, b + 40, 4); memcpy(&t.kind, b + 44, 16);
    uint64_t format = 0;
    uint32_t length;
    if (host->narrow) { memcpy(&length, b + 64, 4); memcpy(&format, b + 68, 4); } else { memcpy(&length, b + 72, 4); memcpy(&format, b + 80, 8); }
    if (format && length) t.format.assign(reinterpret_cast<const uint8_t *>(format), reinterpret_cast<const uint8_t *>(format) + length);
    return t;
}
void *Type::made() const {
    auto *b = static_cast<uint8_t *>(task_memory(host->narrow ? 72 : 88));
    if (!b) return nullptr;
    memset(b, 0, host->narrow ? 72 : 88);
    memcpy(b, &major, 16); memcpy(b + 16, &sub, 16); memcpy(b + 32, &fixed, 4); memcpy(b + 36, &temporal, 4); memcpy(b + 40, &size, 4); memcpy(b + 44, &kind, 16);
    uint32_t length = static_cast<uint32_t>(format.size());
    uint64_t f = 0;
    if (length) { void *p = task_memory(length); memcpy(p, format.data(), length); f = reinterpret_cast<uint64_t>(p); }
    if (host->narrow) { memcpy(b + 64, &length, 4); memcpy(b + 68, &f, 4); } else { memcpy(b + 72, &length, 4); memcpy(b + 80, &f, 8); }
    return b;
}
void free_type(void *program) {
    if (!program) return;
    uint64_t f = 0;
    if (host->narrow) memcpy(&f, static_cast<uint8_t *>(program) + 68, 4); else memcpy(&f, static_cast<uint8_t *>(program) + 80, 8);
    task_free(reinterpret_cast<void *>(f));
    task_free(program);
}
HRESULT Type::give(Out<MediaType> o) const {
    if (!o) return E_POINTER;
    *o = { major, sub, fixed, temporal, size, kind, nullptr, static_cast<ULONG>(format.size()), nullptr };
    if (!format.empty()) { o->format = static_cast<BYTE *>(task_memory(format.size())); if (!o->format) return E_OUTOFMEMORY; memcpy(o->format, format.data(), format.size()); }
    return S_OK;
}
bool Type::fits(const Type &p) const {
    if (!(p.major == GUID_NULL) && !(p.major == major)) return false;
    if (!(p.sub == GUID_NULL) && !(p.sub == sub)) return false;
    return p.kind == GUID_NULL || (p.kind == kind && (p.format.empty() || p.format == format));
}
TypeView::TypeView(const Type &t) : format(t.format.size()), type{ t.major, t.sub, t.fixed, t.temporal, t.size, t.kind, nullptr, static_cast<ULONG>(t.format.size()), nullptr } {
    if (t.format.empty()) return;
    memcpy(format.data(), t.format.data(), t.format.size());
    type.format = format.data();
}
struct Subtype { GUID id; AVPixelFormat format; };
static const Subtype rgb[] = { { MEDIASUBTYPE_RGB32, AV_PIX_FMT_BGR0 }, { MEDIASUBTYPE_ARGB32, AV_PIX_FMT_BGRA }, { MEDIASUBTYPE_RGB24, AV_PIX_FMT_BGR24 }, { MEDIASUBTYPE_RGB565, AV_PIX_FMT_RGB565LE }, { MEDIASUBTYPE_RGB555, AV_PIX_FMT_RGB555LE } };
bool read(const Type &t, Pixels &p) {
    if (!(t.major == MFMediaType_Video)) return false;
    size_t at = t.kind == FORMAT_VideoInfo ? 48 : t.kind == FORMAT_VideoInfo2 ? 72 : 0;
    if (!at || t.format.size() < at + sizeof(BitmapInfo)) return false;
    p.kind = nullptr;
    for (auto &s : rgb) if (s.id == t.sub) p.kind = pixel_kind(s.format);
    if (!p.kind) p.kind = pixel_kind(t.sub);
    if (!p.kind) return false;
    BitmapInfo b;
    memcpy(&b, t.format.data() + at, sizeof b);
    if (b.width <= 0 || !b.height) return false;
    p.width = b.width;
    p.height = std::abs(b.height);
    p.stride = least_stride(*p.kind, b.width);
    if (p.kind->rgb && b.height > 0) p.stride = -p.stride;      // the last line first
    return true;
}
bool read(const Type &t, audio::Format &f) {
    if (!(t.major == MFMediaType_Audio) || !(t.kind == FORMAT_WaveFormatEx) || t.format.size() < 16) return false;
    auto *w = t.format.data();
    WORD tag, channels, bits;
    DWORD rate;
    memcpy(&tag, w, 2); memcpy(&channels, w + 2, 2); memcpy(&rate, w + 4, 4); memcpy(&bits, w + 14, 2);
    if (t.sub == MFAudioFormat_PCM) { if (bits != 8 && bits != 16 && bits != 24 && bits != 32) return false; } else if (!(t.sub == MFAudioFormat_Float) || bits != 32) return false;
    if (!channels || channels > 8 || !rate) return false;
    f = { t.sub == MFAudioFormat_Float ? audio::Sample::f32 : bits == 8 ? audio::Sample::u8 : bits == 16 ? audio::Sample::s16 : bits == 24 ? audio::Sample::s24 : audio::Sample::s32, channels, rate, 0 };
    return true;
}
Type picture_of(const PixelKind &k, int width, int height, Time each) {
    Type t;
    t.major = MFMediaType_Video;
    t.sub = k.subtype;
    for (auto &s : rgb) if (s.format == k.format) t.sub = s.id;
    t.kind = FORMAT_VideoInfo;
    int stride = least_stride(k, width);
    media::Picture p = { k.format, k.swapped, width, height, stride };
    t.size = static_cast<ULONG>(p.size());
    VideoInfo v{};
    v.each = each;
    v.is = { sizeof(BitmapInfo), width, height, 1, static_cast<WORD>(k.bits), k.rgb ? 0 : t.sub.a, t.size, 0, 0, 0, 0 };
    if (each > 0) v.rate = static_cast<DWORD>(std::min<int64_t>(int64_t(t.size) * 8 * SECOND / each, UINT32_MAX));
    auto *b = reinterpret_cast<uint8_t *>(&v);
    t.format.assign(b, b + sizeof v);
    if (k.format == AV_PIX_FMT_RGB565LE) {
        const DWORD masks[3] = { 0xF800, 0x7E0, 0x1F }, fields = 3;
        memcpy(t.format.data() + 48 + 16, &fields, 4);
        t.format.insert(t.format.end(), reinterpret_cast<const uint8_t *>(masks), reinterpret_cast<const uint8_t *>(masks) + 12);
    }
    return t;
}
Type sound_of(const audio::Format &f) {
    Type t;
    t.major = MFMediaType_Audio;
    t.sub = f.sample == audio::Sample::f32 ? MFAudioFormat_Float : MFAudioFormat_PCM;
    t.kind = FORMAT_WaveFormatEx;
    t.size = static_cast<ULONG>(f.frame());
    struct __attribute__((packed)) { WORD tag, channels; DWORD rate, bytes; WORD align, bits, extra; } w = { static_cast<WORD>(f.sample == audio::Sample::f32 ? 3 : 1), static_cast<WORD>(f.channels), f.rate, static_cast<DWORD>(f.rate * f.frame()), static_cast<WORD>(f.frame()), static_cast<WORD>(f.bytes() * 8), 0 };
    auto *b = reinterpret_cast<uint8_t *>(&w);
    t.format.assign(b, b + sizeof w);
    return t;
}

// Samples and their allocator.

class Allocator;
class Sample final : public Object<IMediaSample> {
public:
    Allocator *of;
    Reachable memory;
    LONG size, length;
    bool timed = false, ends = false, sync = false, preroll = false, breaks = false, has_media = false;
    Time start = 0, stop = 0, media_start = 0, media_stop = 0;
    std::unique_ptr<Type> type;
    Sample(Allocator *a, LONG size) : of(a), memory(static_cast<size_t>(size) + 16), size(size), length(size) { references = 0; }
    ULONG Release() override;
    HRESULT GetPointer(Out<BYTE *> out) override { if (!out) return E_POINTER; *out = memory.data(); return S_OK; }
    LONG GetSize() override { return size; }
    HRESULT GetTime(Out<int64_t> a, Out<int64_t> b) override { if (!a || !b) return E_POINTER; if (!timed) return VFW_E_SAMPLE_TIME_NOT_SET; *a = start; *b = ends ? stop : start + 1; return ends ? S_OK : 0x00040260; }      // VFW_S_NO_STOP_TIME
    HRESULT SetTime(In<int64_t> a, In<int64_t> b) override { timed = a; ends = b; if (a) start = *a; if (b) stop = *b; return S_OK; }
    HRESULT IsSyncPoint() override { return sync ? S_OK : S_FALSE; }
    HRESULT SetSyncPoint(BOOL is) override { sync = is; return S_OK; }
    HRESULT IsPreroll() override { return preroll ? S_OK : S_FALSE; }
    HRESULT SetPreroll(BOOL is) override { preroll = is; return S_OK; }
    LONG GetActualDataLength() override { return length; }
    HRESULT SetActualDataLength(LONG n) override { if (n < 0 || n > size) return VFW_E_BUFFER_NOTSET; length = n; return S_OK; }
    HRESULT GetMediaType(Out<void *> out) override { if (!out) return E_POINTER; *out = type ? type->made() : nullptr; return type ? S_OK : S_FALSE; }
    HRESULT SetMediaType(const MediaType *t) override { type = t ? std::make_unique<Type>(Type::of(t)) : nullptr; return S_OK; }
    HRESULT IsDiscontinuity() override { return breaks ? S_OK : S_FALSE; }
    HRESULT SetDiscontinuity(BOOL is) override { breaks = is; return S_OK; }
    HRESULT GetMediaTime(Out<int64_t> a, Out<int64_t> b) override { if (!a || !b) return E_POINTER; if (!has_media) return VFW_E_MEDIA_TIME_NOT_SET; *a = media_start; *b = media_stop; return S_OK; }
    HRESULT SetMediaTime(In<int64_t> a, In<int64_t> b) override { has_media = a && b; if (has_media) { media_start = *a; media_stop = *b; } return S_OK; }
    void clean() { timed = ends = sync = preroll = breaks = has_media = false; length = size; type = nullptr; }
};
class Allocator final : public Object<IMemAllocator> {
    std::mutex lock;
    std::condition_variable changed;
    AllocatorProperties is{ 0, 0, 1, 0 };
    std::vector<std::unique_ptr<Sample>> all;
    std::vector<Sample *> free;
    bool on = false;
public:
    HRESULT SetProperties(In<AllocatorProperties> want, Out<AllocatorProperties> got) override {
        if (!want || !got) return E_POINTER;
        std::lock_guard hold(lock);
        if (want->buffers <= 0 || want->size <= 0 || want->align < 0) return E_INVALIDARG;
        if (want->align > 16 || want->prefix > 0) return hr(0x8004020E);        // VFW_E_BADALIGN
        if (on) return hr(0x8004020F);                                          // VFW_E_ALREADY_COMMITTED
        if (free.size() != all.size()) return hr(0x80040210);                   // VFW_E_BUFFERS_OUTSTANDING
        is = { want->buffers, want->size, std::max(want->align, 1), 0 };
        all.clear();
        free.clear();
        *got = is;
        return S_OK;
    }
    HRESULT GetProperties(Out<AllocatorProperties> out) override { if (!out) return E_POINTER; std::lock_guard hold(lock); *out = is; return S_OK; }
    HRESULT Commit() override {
        std::lock_guard hold(lock);
        if (on) return S_OK;
        if (is.buffers <= 0 || is.size <= 0) return hr(0x8004020B);             // VFW_E_SIZENOTSET
        if (all.empty()) for (LONG i = 0; i < is.buffers; i++) { all.push_back(std::make_unique<Sample>(this, is.size)); if (!all.back()->memory.data()) return E_OUTOFMEMORY; free.push_back(all.back().get()); shown(static_cast<IMediaSample *>(free.back())); }
        on = true;
        return S_OK;
    }
    HRESULT Decommit() override { std::lock_guard hold(lock); on = false; changed.notify_all(); return S_OK; }
    HRESULT GetBuffer(IMediaSample **out, In<int64_t>, In<int64_t>, DWORD flags) override {
        if (!out) return E_POINTER;
        *out = nullptr;
        std::unique_lock hold(lock);
        if (on && free.empty() && flags & 4) return VFW_E_TIMEOUT;              // AM_GBF_NOWAIT
        changed.wait(hold, [&] { return !on || !free.empty(); });
        if (!on) return VFW_E_NOT_COMMITTED;
        Sample *s = free.back();
        free.pop_back();
        s->clean();
        s->AddRef();
        AddRef();                                       // a sample that is out keeps its allocator
        *out = s;
        return S_OK;
    }
    HRESULT ReleaseBuffer(IMediaSample *) override { return S_OK; }
    void back(Sample *s) { { std::lock_guard hold(lock); free.push_back(s); changed.notify_one(); } Release(); }
};
ULONG Sample::Release() { ULONG left = references.fetch_sub(1) - 1; if (!left) of->back(this); return left; }
IMemAllocator *new_allocator() { return shown(static_cast<IMemAllocator *>(new Allocator)); }

// The clock.

class GraphClock final : public Object<IReferenceClock> {
    std::mutex lock;
    Time off = 0, last = 0;
    uintptr_t next = 1;
    struct Advice { std::shared_ptr<Waitable> what; HANDLE handle = 0; Time at = 0, each = 0; };
    std::map<uintptr_t, Advice> all;
    Worker worker;
    void wait(uintptr_t id, Time until) {
        double s = static_cast<double>(until - now()) / SECOND;
        AddRef();
        worker.after(std::max(s, 0.0), [this, id, held = std::make_shared<Ref<GraphClock>>(this)] {
            Advice a;
            {
                std::lock_guard hold(lock);
                auto i = all.find(id);
                if (i == all.end()) return;
                a = i->second;
                if (a.each) i->second.at += a.each; else all.erase(i);
            }
            if (!a.each) { a.what->set(); return; }
            kernel("ReleaseSemaphore", "ikip", a.handle.value, 1, nullptr);
            wait(id, a.at + a.each);
        });
    }
    HRESULT advise(Time at, Time each, HANDLE h, Out<uintptr_t> cookie) {
        if (!cookie) return E_POINTER;
        if (!h || at < 0) return E_INVALIDARG;
        uintptr_t id;
        { std::lock_guard hold(lock); id = next++; all[id] = { std::make_shared<Waitable>(h), h, at, each }; }
        *cookie = id;
        wait(id, at);
        return S_OK;
    }
public:
    static constexpr GUID MINE = mbi::guid_of("5B0C9B0E-1B0D-4B2E-9C55-0F2C1D9C6A22");
    void *other(const GUID &iid) override { return iid == MINE ? this : nullptr; }
    Time now() { std::lock_guard hold(lock); return last = std::max(last, clock_now() + off); }
    void move(Time by) { std::lock_guard hold(lock); off += by; }
    HRESULT GetTime(Out<int64_t> t) override { if (!t) return E_POINTER; *t = now(); return S_OK; }
    HRESULT AdviseTime(int64_t base, int64_t stream, HANDLE event, Out<uintptr_t> cookie) override { return advise(base + stream, 0, event, cookie); }
    HRESULT AdvisePeriodic(int64_t start, int64_t period, HANDLE semaphore, Out<uintptr_t> cookie) override { return period <= 0 ? E_INVALIDARG : advise(start, period, semaphore, cookie); }
    HRESULT Unadvise(uintptr_t cookie) override { std::lock_guard hold(lock); return all.erase(cookie) ? S_OK : S_FALSE; }
};
Ref<IReferenceClock> new_clock() { return Ref<IReferenceClock>(shown(static_cast<IReferenceClock *>(new GraphClock))); }
void steer(IReferenceClock *c, Time by) { if (auto m = mine<GraphClock>(c)) m->move(by); }

// Pins.

void Core::notify(LONG code, intptr_t a, intptr_t b) {
    // With the lock, so that the graph stays until this is over; a reference could be its last one, and the graph would then
    // end on a thread that it waits for.
    std::lock_guard hold(lock);
    if (sink) sink->Notify(code, a, b);
}
HRESULT Pin::QueryInterface(const GUID &iid, mbi::any p) {
    if (p && out && iid == mbi::iid<IMemInputPin>) { *p = nullptr; return E_NOINTERFACE; }
    return Object::QueryInterface(iid, p);
}
HRESULT Pin::Connect(IPin *peer, const MediaType *wanted) {
    if (!peer) return E_POINTER;
    if (!out) return VFW_E_INVALID_DIRECTION;
    if (to) return VFW_E_ALREADY_CONNECTED;
    { std::lock_guard hold(of.lock); if (of.state != STOPPED) return VFW_E_NOT_STOPPED; }
    std::vector<Type> all = types();
    if (wanted) { Type w = Type::of(wanted); std::erase_if(all, [&](auto &t) { return !t.fits(w); }); if (all.empty() && !w.format.empty() && accepts(w)) all.push_back(w); }
    else {
        // What the other pin would like comes last, for what isn't in the list.
        IEnumMediaTypes *e = nullptr;
        if (!failed(peer->EnumMediaTypes(&e)) && e) {
            Ref<IEnumMediaTypes> held(e);
            void *t = nullptr;
            ULONG got = 0;
            for (int i = 0; i < 50 && e->Next(1, { &t }, { &got }) == S_OK && t; i++) { Type k = Type::at(t); free_type(t); t = nullptr; if (accepts(k)) all.push_back(k); }
        }
    }
    HRESULT last = VFW_E_NO_ACCEPTABLE_TYPES;
    shown(static_cast<IPin *>(this));
    for (auto &t : all) {
        TypeView v(t);
        if (failed(peer->ReceiveConnection(this, &v.type))) continue;
        type = t;
        auto p = mine<Pin>(peer);
        direct = gives_frames() && p && p->takes_frames() ? p.get() : nullptr;
        HRESULT r = direct ? S_OK : link(peer);
        if (failed(r)) { last = r; direct = nullptr; allocator = {}; memory = {}; peer->Disconnect(); continue; }
        to = Ref<IPin>::share(peer);
        joined();
        return S_OK;
    }
    return last;
}
HRESULT Pin::link(IPin *peer) {
    memory = query<IMemInputPin>(peer);
    if (!memory) return E_NOINTERFACE;
    AllocatorProperties want{}, got{};
    if (failed(memory->GetAllocatorRequirements({ &want }))) want = {};
    want.buffers = std::max(want.buffers, 4);
    want.size = std::max(want.size, static_cast<LONG>(needs()));
    want.align = std::max(want.align, 1);
    IMemAllocator *a = nullptr;
    if (!failed(memory->GetAllocator(&a)) && a) {
        Ref<IMemAllocator> theirs(a);
        if (!failed(a->SetProperties({ &want }, { &got })) && got.size >= static_cast<LONG>(needs()) && !failed(memory->NotifyAllocator(a, 0))) { allocator = theirs; return S_OK; }
    }
    Ref<IMemAllocator> own(new_allocator());
    want.prefix = 0;
    want.align = std::min(want.align, 16);
    HRESULT r = own->SetProperties({ &want }, { &got });
    if (!failed(r)) r = memory->NotifyAllocator(own.get(), 0);
    if (!failed(r)) allocator = own;
    return r;
}
HRESULT Pin::ReceiveConnection(IPin *from, const MediaType *t) {
    if (!from || !t) return E_POINTER;
    if (out) return VFW_E_INVALID_DIRECTION;
    if (to) return VFW_E_ALREADY_CONNECTED;
    { std::lock_guard hold(of.lock); if (of.state != STOPPED) return VFW_E_NOT_STOPPED; }
    Type k = Type::of(t);
    if (!accepts(k)) return VFW_E_TYPE_NOT_ACCEPTED;
    type = k;
    to = Ref<IPin>::share(from);
    joined();
    return S_OK;
}
HRESULT Pin::Disconnect() {
    { std::lock_guard hold(of.lock); if (of.state != STOPPED) return VFW_E_NOT_STOPPED; }
    if (!to) return S_FALSE;
    AddRef();                                           // the other pin may be what holds this one
    to = {};
    memory = {};
    allocator = {};
    direct = nullptr;
    joined();
    Release();
    return S_OK;
}
HRESULT Pin::QueryPinInfo(Out<PinInfo> i) {
    if (!i) return E_POINTER;
    *i = {};
    i->filter = shown(of.self);
    i->filter->AddRef();
    i->direction = out;
    std::copy_n(name.begin(), std::min<size_t>(name.size(), 127), i->name);
    return S_OK;
}
HRESULT Pin::EnumMediaTypes(IEnumMediaTypes **p) { if (!p) return E_POINTER; *p = new Enumerator<IEnumMediaTypes, Type>(types()); return S_OK; }
HRESULT Pin::GetAllocator(IMemAllocator **p) { if (!p) return E_POINTER; *p = nullptr; if (out) return E_UNEXPECTED; *p = allocator ? Ref<IMemAllocator>(allocator).give() : new Allocator; return S_OK; }

// The file, and what decodes it.

static Type stream_type() { Type t; t.major = MEDIATYPE_Stream; t.size = 1; return t; }
class FileFilter final : public Filter<IFileSourceFilter> {
    struct Out final : Pin {
        explicit Out(Core &c) : Pin(c, true, u"Output") {}
        std::vector<Type> types() override { return { stream_type() }; }
        bool accepts(const Type &t) override { return t.major == MEDIATYPE_Stream; }
        HRESULT link(IPin *peer) override { return mine<Pin>(peer) ? S_OK : VFW_E_CANNOT_CONNECT; }        // only the bridge's own reads from it
    };
    std::u16string file;
public:
    static constexpr GUID MINE = mbi::guid_of("5B0C9B0E-1B0D-4B2E-9C55-0F2C1D9C6A23");
    std::shared_ptr<media::Feed> feed;
    FileFilter() : Filter(CLSID_AsyncReader) {}
    void *other(const GUID &iid) override { return iid == MINE ? this : nullptr; }
    HRESULT entered(DWORD, DWORD) override { return S_OK; }
    HRESULT Load(mbi::wide name_, const MediaType *) override {
        if (!name_) return E_POINTER;
        if (feed) return E_UNEXPECTED;
        std::shared_ptr<media::Bytes> bytes;
        HRESULT r = open_url(name_, bytes);
        if (r == MF_E_UNSUPPORTED_SCHEME) return hr(0x80040241);                // VFW_E_CANNOT_LOAD_SOURCE_FILTER
        if (failed(r)) return r;
        feed = media::File::open(bytes, narrow(name_));
        if (!feed) return hr(0x80040240);                                       // VFW_E_UNKNOWN_FILE_TYPE
        file = name_.at;
        pins.push_back(std::make_unique<Out>(*this));
        return S_OK;
    }
    HRESULT GetCurFile(::Out<WCHAR *> out, ::Out<MediaType> t) override { if (!out) return E_POINTER; *out = file.empty() ? nullptr : task_text(file); if (t) stream_type().give(t); return S_OK; }
};
IBaseFilter *new_file_filter() { return new FileFilter; }
std::shared_ptr<media::Feed> feed_behind(IPin *p) {
    auto pin = mine<Pin>(p);
    auto f = pin ? mine<FileFilter>(pin->of.self) : Ref<FileFilter>();
    return f ? f->feed : nullptr;
}

class DecodeFilter final : public Filter<> {
    struct In final : Pin {
        explicit In(Core &c) : Pin(c, false, u"Input") {}
        bool accepts(const Type &t) override { return t.major == MEDIATYPE_Stream; }
    };
    struct Out final : Pin {
        DecodeFilter &f;
        int track;
        bool video;
        std::unique_ptr<media::Decoder> decoder;
        std::mutex turn;
        std::condition_variable over;
        bool quit = false, working = false;
        Out(DecodeFilter &f, int track, bool video, std::u16string name) : Pin(f, true, std::move(name)), f(f), track(track), video(video) {}
        const media::Feed::Track &is() const { return f.feed->tracks[static_cast<size_t>(track)]; }
        Time each() const { return is().rate.num > 0 ? SECOND * is().rate.den / is().rate.num : 0; }
        audio::Format sound() const { return { audio::Sample::s16, static_cast<uint32_t>(is().is->ch_layout.nb_channels), static_cast<uint32_t>(is().is->sample_rate), 0 }; }
        std::vector<Type> types() override {
            if (!video) return { sound_of(sound()) };
            std::vector<Type> all;
            for (AVPixelFormat p : { AV_PIX_FMT_NV12, AV_PIX_FMT_YUYV422, AV_PIX_FMT_UYVY422, AV_PIX_FMT_BGR0, AV_PIX_FMT_BGRA, AV_PIX_FMT_BGR24, AV_PIX_FMT_RGB565LE, AV_PIX_FMT_RGB555LE }) if (auto k = pixel_kind(p)) all.push_back(picture_of(*k, is().is->width, is().is->height, each()));
            if (auto k = pixel_kind(numbered(fourcc("YV12")))) all.insert(all.begin() + 1, picture_of(*k, is().is->width, is().is->height, each()));
            return all;
        }
        // Any size of pictures, and any kind of sound that can be made from it.
        bool accepts(const Type &t) override { Pixels p; audio::Format a; return video ? read(t, p) : read(t, a); }
        size_t needs() override {
            Pixels p;
            audio::Format a;
            if (video) return read(type, p) ? p.picture().size() : 0;
            return read(type, a) ? a.rate / 5 * a.frame() : 0;
        }
        void joined() override { f.feed->want(track, !!to); }
        bool gives_frames() override { return true; }
        bool stopped() { std::lock_guard hold(turn); return quit; }
        HRESULT give(const std::function<size_t(uint8_t *, size_t)> &fill, Time start, Time stop, bool first) {
            IMediaSample *s = nullptr;
            HRESULT r = allocator->GetBuffer(&s, { nullptr }, { nullptr }, 0);
            if (failed(r) || !s) return failed(r) ? r : E_FAIL;
            Ref<IMediaSample> held(s);
            BYTE *p = nullptr;
            if (failed(r = s->GetPointer({ &p }))) return r;
            size_t n = fill(p, static_cast<size_t>(s->GetSize()));
            s->SetActualDataLength(static_cast<LONG>(n));
            s->SetTime({ &start }, { &stop });
            s->SetSyncPoint(1);
            s->SetDiscontinuity(first);
            return memory->Receive(s);
        }
        void work() {
            Time from, until;
            double rate;
            { std::lock_guard hold(f.lock); from = f.from; until = f.until; rate = f.rate; }
            // The time in the stream, which begins with the segment.
            auto stream = [&](Time t) { return static_cast<Time>(static_cast<double>(t - from) / rate); };
            Pixels p;
            audio::Format a;
            media::Scaler scaler;
            std::unique_ptr<media::Resampler> resampler;
            if (video) read(type, p); else if (read(type, a)) resampler = std::make_unique<media::Resampler>(a, rate);
            bool first = true;
            HRESULT r = S_OK;
            Time sounded = 0;
            for (bool end = false; !end && r == S_OK && !stopped();) {
                int t = track;
                auto packet = f.feed->read(t);
                end = !packet;
                decoder->send(packet.get());
                while (Frame frame = r == S_OK && !stopped() ? decoder->receive() : nullptr) {
                    Time last = frame->pts + std::max<Time>(frame->duration, 1);
                    if (last <= from) continue;
                    if (until && frame->pts >= until) { end = true; break; }
                    if (direct) { r = direct->frame(frame, stream(frame->pts), stream(last)); first = false; continue; }
                    if (video) {
                        r = give([&](uint8_t *to_, size_t room) -> size_t { auto k = p.picture(); if (room < k.size()) return 0; scaler.convert(frame.get(), k, to_, p.stride); return k.size(); }, stream(frame->pts), stream(last), first);
                        first = false;
                        continue;
                    }
                    std::vector<uint8_t> bytes;
                    resampler->convert(frame.get(), bytes);
                    if (first) sounded = stream(frame->pts);
                    size_t skip = 0;
                    if (sounded < 0) { skip = std::min(bytes.size(), static_cast<size_t>(-sounded * a.rate / SECOND) * a.frame()); sounded = 0; }
                    for (size_t at = skip; at < bytes.size() && r == S_OK;) {
                        size_t n = std::min(bytes.size() - at, needs());
                        Time next = sounded + static_cast<Time>(n / a.frame()) * SECOND / a.rate;
                        r = give([&](uint8_t *to_, size_t room) { n = std::min(n, room / a.frame() * a.frame()); memcpy(to_, bytes.data() + at, n); return n; }, sounded, next, first);
                        first = false;
                        sounded = next;
                        if (!n) break;
                        at += n;
                    }
                }
            }
            if (r == S_OK && !stopped()) to->EndOfStream();
            else if (failed(r) && !stopped() && r != VFW_E_WRONG_STATE && r != VFW_E_NOT_COMMITTED) f.notify(EC_ERRORABORT, r, 0);
        }
        void begin() {
            if (!to) return;
            if (!decoder) decoder = media::Decoder::make(is().is.get());
            else decoder->flush();
            if (!decoder) return;
            if (allocator) allocator->Commit();
            { std::lock_guard hold(turn); quit = false; working = true; }
            run([this] { work(); std::lock_guard hold(turn); working = false; over.notify_all(); });
        }
        void halt() {                                   // what blocks it has been let go of before
            { std::lock_guard hold(turn); quit = true; }
            if (allocator) allocator->Decommit();
            std::unique_lock hold(turn);
            over.wait(hold, [&] { return !working; });
        }
    };
public:
    static constexpr GUID MINE = mbi::guid_of("5B0C9B0E-1B0D-4B2E-9C55-0F2C1D9C6A24");
    std::shared_ptr<media::Feed> feed;
    Time from = 0, until = 0;                           // of the segment, under the lock
    double rate = 1;
    explicit DecodeFilter(std::shared_ptr<media::Feed> of) : Filter(GUID_NULL), feed(std::move(of)) {
        pins.push_back(std::make_unique<In>(*this));
        HRESULT r = S_OK;
        for (bool video : { true, false }) if (int t = first_track(*feed, video, r); t >= 0) pins.push_back(std::make_unique<Out>(*this, t, video, video ? u"Video" : u"Audio"));
        for (size_t i = 0; i < feed->tracks.size(); i++) feed->want(static_cast<int>(i), false);
    }
    ~DecodeFilter() override { each([](Out &o) { o.halt(); }); }
    void *other(const GUID &iid) override { return iid == MINE ? this : nullptr; }
    template <class F> void each(F f) { for (auto &p : pins) if (p->out) f(static_cast<Out &>(*p)); }
    HRESULT entered(DWORD was, DWORD now) override {
        if (now == STOPPED) each([](Out &o) { o.halt(); });
        if (was == STOPPED && now != STOPPED) { feed->seek(from); each([this](Out &o) { if (o.to) o.to->NewSegment(from, until ? until : feed->duration, rate); o.begin(); }); }
        return S_OK;
    }
    void seek(Time to_, Time stop, double speed) {
        std::lock_guard changing(state_lock);
        bool flows;
        { std::lock_guard hold(lock); flows = state != STOPPED; from = to_; until = stop; rate = speed; }
        if (!flows) return;
        each([](Out &o) { { std::lock_guard hold(o.turn); o.quit = true; } if (o.to) o.to->BeginFlush(); });
        each([](Out &o) { o.halt(); });
        each([](Out &o) { if (o.to) o.to->EndFlush(); });
        entered(STOPPED, PAUSED);
    }
};
IBaseFilter *new_decode_filter(std::shared_ptr<media::Feed> f) { return new DecodeFilter(std::move(f)); }
std::shared_ptr<media::Feed> feed_of_filter(IBaseFilter *p) { auto f = mine<DecodeFilter>(p); return f ? f->feed : nullptr; }
bool seek_filter(IBaseFilter *p, Time to, Time stop, double rate) { auto f = mine<DecodeFilter>(p); if (f) f->seek(to, stop, rate); return !!f; }
