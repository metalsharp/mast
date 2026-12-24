// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// What the parts of the bridge share: calls of the program's DLLs, the objects of mfplat.dll, which the runtime has, media
// types and what they mean to core.hpp, sample buffers, and work queues.
#pragma once
#include <functional>
#include "core.hpp"
#include "guids.hpp"
#include "mf.hpp"

constexpr HRESULT MF_E_PLATFORM_NOT_INITIALIZED = hr(0xC00D36B0), MF_E_BUFFERTOOSMALL = hr(0xC00D36B1), MF_E_INVALIDREQUEST = hr(0xC00D36B2), MF_E_INVALIDSTREAMNUMBER = hr(0xC00D36B3),
    MF_E_INVALIDMEDIATYPE = hr(0xC00D36B4), MF_E_NOTACCEPTING = hr(0xC00D36B5), MF_E_NOT_INITIALIZED = hr(0xC00D36B6), MF_E_NO_MORE_TYPES = hr(0xC00D36B9), MF_E_UNSUPPORTED_SERVICE = hr(0xC00D36BA),
    MF_E_UNEXPECTED = hr(0xC00D36BB), MF_E_INVALIDNAME = hr(0xC00D36BC), MF_E_INVALIDINDEX = hr(0xC00D36BF), MF_E_UNSUPPORTED_SCHEME = hr(0xC00D36C3), MF_E_UNSUPPORTED_BYTESTREAM_TYPE = hr(0xC00D36C4),
    MF_E_UNSUPPORTED_TIME_FORMAT = hr(0xC00D36C5), MF_E_NO_SAMPLE_TIMESTAMP = hr(0xC00D36C8), MF_E_NOT_FOUND = hr(0xC00D36D5), MF_E_NOT_AVAILABLE = hr(0xC00D36D6), MF_E_NO_CLOCK = hr(0xC00D36D7),
    MF_E_OUT_OF_RANGE = hr(0xC00D3702), MF_E_ATTRIBUTENOTFOUND = hr(0xC00D36E6), MF_E_END_OF_STREAM = hr(0xC00D3E84), MF_E_SHUTDOWN = hr(0xC00D3E85), MF_E_MEDIA_SOURCE_WRONGSTATE = hr(0xC00D3E91),
    MF_E_CLOCK_INVALID_CONTINUITY_KEY = hr(0xC00D9C40), MF_E_CLOCK_NO_TIME_SOURCE = hr(0xC00D9C41), MF_E_CLOCK_STATE_ALREADY_SET = hr(0xC00D9C42), MF_E_CLOCK_NOT_SIMPLE = hr(0xC00D9C43),
    MF_E_TOPO_CODEC_NOT_FOUND = hr(0xC00D5212), MF_E_TOPO_UNSUPPORTED = hr(0xC00D5214), MF_E_TRANSFORM_TYPE_NOT_SET = hr(0xC00D6D60), MF_E_TRANSFORM_STREAM_CHANGE = hr(0xC00D6D61),
    MF_E_TRANSFORM_NEED_MORE_INPUT = hr(0xC00D6D72), MF_E_TRANSFORM_CANNOT_CHANGE_MEDIATYPE_WHILE_PROCESSING = hr(0xC00D6D74), MF_E_UNSUPPORTED_RATE = hr(0xC00D9C54);

namespace media {
// Part of a picture in a rectangle of 32 bits a pixel, with its own shape if `shaped`, and `border` where it isn't; the
// colors of that are 0xAARRGGBB. `at` has room for it, or the vector is made to have.
bool paint(const Frame &f, const NormalizedRect &from, int width, int height, bool shaped, uint32_t border, AVPixelFormat format, uint8_t *at);
bool paint(const Frame &f, const NormalizedRect &from, int width, int height, bool shaped, uint32_t border, AVPixelFormat format, std::vector<uint8_t> &out);
}

inline bool failed(HRESULT r) { return r < 0; }

// A function of one of the program's DLLs, found once. `types` are mbi_function's.
uint64_t call_module(const char *module, const char *name, const char *types, const uint64_t *arguments);
template <class T> uint64_t argument(T v) { if constexpr (std::is_null_pointer_v<T>) return 0; else if constexpr (std::is_pointer_v<T>) return reinterpret_cast<uint64_t>(v); else return static_cast<uint64_t>(v); }
template <class... A> uint64_t gdi(const char *name, const char *types, A... a) { uint64_t list[] = { argument(a)..., 0 }; return call_module("gdi32.dll", name, types, list); }
template <class... A> uint64_t user(const char *name, const char *types, A... a) { uint64_t list[] = { argument(a)..., 0 }; return call_module("user32.dll", name, types, list); }
template <class... A> uint64_t kernel(const char *name, const char *types, A... a) { uint64_t list[] = { argument(a)..., 0 }; return call_module("kernel32.dll", name, types, list); }
template <class... A> uint64_t ole(const char *name, const char *types, A... a) { uint64_t list[] = { argument(a)..., 0 }; return call_module("ole32.dll", name, types, list); }
template <class... A> HRESULT mfplat(const char *name, const char *types, A... a) { uint64_t list[] = { argument(a)..., 0 }; return static_cast<HRESULT>(call_module("mfplat.dll", name, types, list)); }
void task_free(void *p);
// A thread that calls the program's code: it isn't waited for as the process ends.
void run(std::function<void()> what);

template <class T> HRESULT hand(T **out, T *object) { if (!out) return E_POINTER; *out = object; return object ? S_OK : E_OUTOFMEMORY; }
template <class T> HRESULT lend(T **out, const Ref<T> &object, HRESULT none = E_POINTER) { if (!out) return E_POINTER; *out = Ref<T>(object).give(); return *out ? S_OK : none; }
template <class T, class U> Ref<T> query(U *of) {
    void *p = nullptr;
    if (!of || failed(of->QueryInterface(mbi::iid<T>, { &p }))) return {};
    return Ref<T>(static_cast<T *>(p));
}
template <class T, class U> Ref<T> query(const Ref<U> &of) { return query<T>(of.get()); }

// Tells the host what an object of the bridge's is, before it goes to an object of the program's or of the runtime's that is
// called without types.
template <class T> T *shown(T *object) { if (object) host->expose_object(object, &mbi::interface<T>); return object; }

// mfplat's objects.
Ref<IMFAttributes> new_attributes();
Ref<IMFMediaType> new_type();
Ref<IMFSample> new_sample();
Ref<IMFMediaBuffer> new_buffer(size_t size);
Ref<IMFMediaEventQueue> new_queue();
Ref<IMFMediaEvent> new_event(DWORD type, const GUID &extended, HRESULT status, const PropValue *value);
Ref<IMFAsyncResult> new_result(IUnknown *object, IMFAsyncCallback *callback, IUnknown *state);
Ref<IMFStreamDescriptor> new_stream_descriptor(DWORD id, const std::vector<Ref<IMFMediaType>> &types);
Ref<IMFPresentationDescriptor> new_presentation(const std::vector<Ref<IMFStreamDescriptor>> &streams);
IMFCollection *new_collection();
// A buffer that has these bytes, and a sample with it.
Ref<IMFMediaBuffer> buffer_of(const void *data, size_t size);
Ref<IMFSample> sample_of(IMFMediaBuffer *buffer, media::Time time, media::Time duration);

template <class A> GUID get_guid(A *a, const GUID &key) { GUID g{}; if (failed(a->GetGUID(key, { reinterpret_cast<uint32_t *>(&g) }))) g = {}; return g; }
template <class A> UINT get_u32(A *a, const GUID &key, UINT other = 0) { UINT v = 0; return failed(a->GetUINT32(key, { &v })) ? other : v; }
template <class A> uint64_t get_u64(A *a, const GUID &key, uint64_t other = 0) { uint64_t v = 0; return failed(a->GetUINT64(key, { &v })) ? other : v; }
template <class A> std::vector<uint8_t> get_blob(A *a, const GUID &key) {
    UINT n = 0;
    if (failed(a->GetBlobSize(key, { &n })) || !n) return {};
    std::vector<uint8_t> v(n);
    if (failed(a->GetBlob(key, { v.data() }, n, { &n }))) v.clear();
    return v;
}
template <class T, class A> Ref<T> get_object(A *a, const GUID &key) { void *p = nullptr; return a && !failed(a->GetUnknown(key, mbi::iid<T>, { &p })) ? Ref<T>(static_cast<T *>(p)) : Ref<T>(); }

// An object with an attribute store, which is one of mfplat's.
template <class First, class... I> class Attributed : public Object<First, I...> {
public:
    Ref<IMFAttributes> store = new_attributes();
    HRESULT GetItem(const GUID &k, Out<PropValue> v) override { return store->GetItem(k, v); }
    HRESULT GetItemType(const GUID &k, Out<DWORD> t) override { return store->GetItemType(k, t); }
    HRESULT CompareItem(const GUID &k, const PropValue *v, Out<BOOL> r) override { return store->CompareItem(k, v, r); }
    HRESULT Compare(IMFAttributes *o, DWORD t, Out<BOOL> r) override { return store->Compare(o, t, r); }
    HRESULT GetUINT32(const GUID &k, Out<UINT> v) override { return store->GetUINT32(k, v); }
    HRESULT GetUINT64(const GUID &k, Out<uint64_t> v) override { return store->GetUINT64(k, v); }
    HRESULT GetDouble(const GUID &k, Out<double> v) override { return store->GetDouble(k, v); }
    HRESULT GetGUID(const GUID &k, mbi::out<uint32_t, mbi::fixed(4)> v) override { return store->GetGUID(k, v); }
    HRESULT GetStringLength(const GUID &k, Out<UINT> n) override { return store->GetStringLength(k, n); }
    HRESULT GetString(const GUID &k, mbi::out<WCHAR, mbi::times(3)> v, UINT size, Out<UINT> n) override { return store->GetString(k, v, size, n); }
    HRESULT GetAllocatedString(const GUID &k, Out<WCHAR *> v, Out<UINT> n) override { return store->GetAllocatedString(k, v, n); }
    HRESULT GetBlobSize(const GUID &k, Out<UINT> n) override { return store->GetBlobSize(k, n); }
    HRESULT GetBlob(const GUID &k, mbi::out<BYTE, mbi::times(3)> v, UINT room, Out<UINT> n) override { return store->GetBlob(k, v, room, n); }
    HRESULT GetAllocatedBlob(const GUID &k, Out<BYTE *> v, Out<UINT> n) override { return store->GetAllocatedBlob(k, v, n); }
    HRESULT GetUnknown(const GUID &k, const GUID &iid, mbi::any out) override { return store->GetUnknown(k, iid, out); }
    HRESULT SetItem(const GUID &k, const PropValue *v) override { return store->SetItem(k, v); }
    HRESULT DeleteItem(const GUID &k) override { return store->DeleteItem(k); }
    HRESULT DeleteAllItems() override { return store->DeleteAllItems(); }
    HRESULT SetUINT32(const GUID &k, UINT v) override { return store->SetUINT32(k, v); }
    HRESULT SetUINT64(const GUID &k, uint64_t v) override { return store->SetUINT64(k, v); }
    HRESULT SetDouble(const GUID &k, double v) override { return store->SetDouble(k, v); }
    HRESULT SetGUID(const GUID &k, const GUID &v) override { return store->SetGUID(k, v); }
    HRESULT SetString(const GUID &k, mbi::wide v) override { return store->SetString(k, v); }
    HRESULT SetBlob(const GUID &k, mbi::in<BYTE, mbi::times(3)> v, UINT n) override { return store->SetBlob(k, v, n); }
    HRESULT SetUnknown(const GUID &k, IUnknown *v) override { return store->SetUnknown(k, v); }
    HRESULT LockStore() override { return store->LockStore(); }
    HRESULT UnlockStore() override { return store->UnlockStore(); }
    HRESULT GetCount(Out<UINT> n) override { return store->GetCount(n); }
    HRESULT GetItemByIndex(UINT i, mbi::out<uint32_t, mbi::fixed(4)> k, Out<PropValue> v) override { return store->GetItemByIndex(i, k, v); }
    HRESULT CopyAllItems(IMFAttributes *to) override { return store->CopyAllItems(to); }
};
// An object with an event queue, which is one of mfplat's.
template <class First, class... I> class Generator : public Object<First, I...> {
public:
    Ref<IMFMediaEventQueue> queue = new_queue();
    HRESULT GetEvent(DWORD flags, IMFMediaEvent **out) override { return queue->GetEvent(flags, out); }
    HRESULT BeginGetEvent(IMFAsyncCallback *c, IUnknown *state) override { return queue->BeginGetEvent(c, state); }
    HRESULT EndGetEvent(IMFAsyncResult *r, IMFMediaEvent **out) override { return queue->EndGetEvent(r, out); }
    HRESULT QueueEvent(DWORD type, const GUID &extended, HRESULT status, const PropValue *v) override { return queue->QueueEventParamVar(type, extended, status, v); }
    void tell(DWORD type, HRESULT status = S_OK, const PropValue *v = nullptr) { queue->QueueEventParamVar(type, GUID_NULL, status, v); }
    template <class T> void tell(DWORD type, T *object) { queue->QueueEventParamUnk(type, GUID_NULL, S_OK, shown(object)); }
};
// Of mfobjects.h's MediaEventType.
enum : DWORD { MEError = 1, MESessionTopologySet = 101, MESessionTopologiesCleared, MESessionStarted, MESessionPaused, MESessionStopped, MESessionClosed, MESessionEnded, MESessionRateChanged, MESessionScrubSampleComplete,
    MESessionCapabilitiesChanged, MESessionTopologyStatus, MESessionNotifyPresentationTime, MENewPresentation, MEEndOfPresentation = 211, MEEndOfPresentationSegment = 218,
    MESourceStarted = 201, MEStreamStarted, MESourceSeeked, MEStreamSeeked, MENewStream, MEUpdatedStream, MESourceStopped, MEStreamStopped, MESourcePaused, MEStreamPaused, MEEndOfStream = 212, MEMediaSample, MEStreamTick,
    MEStreamSinkStarted = 301, MEStreamSinkStopped, MEStreamSinkPaused, MEStreamSinkRateChanged, MEStreamSinkRequestSample, MEStreamSinkMarker, MEStreamSinkPrerolled };

// Media types.

struct PixelKind { GUID subtype; AVPixelFormat format; bool swapped; int bits; bool rgb; };
const PixelKind *pixel_kind(const GUID &subtype);
const PixelKind *pixel_kind(AVPixelFormat format);
constexpr GUID numbered(uint32_t n) { return { n, 0, 0x10, { 0x80, 0, 0, 0xAA, 0, 0x38, 0x9B, 0x71 } }; }
constexpr uint32_t fourcc(const char (&t)[5]) { return uint32_t(uint8_t(t[0])) | uint32_t(uint8_t(t[1])) << 8 | uint32_t(uint8_t(t[2])) << 16 | uint32_t(uint8_t(t[3])) << 24; }
// The subtype of a codec, and the other way.
GUID subtype_of(const AVCodecParameters *p);
AVCodecID codec_of(const GUID &subtype, bool audio);
AVCodecID codec_of_fourcc(uint32_t code);
// A sound format's structure for a codec's parameters, with what follows it, and the other way.
std::vector<uint8_t> wave_of(const AVCodecParameters *p);
media::Parameters parameters_of_wave(const WAVEFORMATEX *format, size_t size);
Ref<IMFMediaType> type_of(const media::Feed::Track &t);
media::Parameters parameters_of(IMFMediaType *type);
Ref<IMFMediaType> picture_type(const PixelKind &kind, int width, int height, uint64_t rate, uint64_t shape);
Ref<IMFMediaType> sound_type(const audio::Format &f);
// What a type says of uncompressed pictures or sound; what it leaves out stays as it is.
bool read_picture(IMFMediaType *type, const PixelKind *&kind, int &width, int &height, int &stride);
bool read_sound(IMFMediaType *type, audio::Format &f);
int least_stride(const PixelKind &kind, int width);
constexpr uint64_t two(uint32_t high, uint32_t low) { return uint64_t(high) << 32 | low; }

// Samples.

// Direct3D 11 for pictures: the device that a manager of the program's has.
struct Gpu;
std::shared_ptr<Gpu> gpu_of(IUnknown *manager);
// A picture's buffer, with room for it; `data` is where it goes.
Ref<IMFMediaBuffer> picture_buffer(const media::Picture &p, uint8_t *&data, const std::shared_ptr<Gpu> &gpu = nullptr);
// A picture into a texture of Direct3D 11's, by its device's own context, so on the thread that asks for it.
HRESULT draw_into(IUnknown *to, const media::Frame &f, const NormalizedRect *from, const RECT *where, const DWORD *border);
// Everything that a sample has, in one piece.
bool read_sample(IMFSample *s, std::vector<uint8_t> &out);
media::Packet packet_of(IMFSample *s);
bool write_buffer(IMFMediaBuffer *b, const void *data, size_t size);

// Queues of work, by the numbers that programs know them by.
constexpr DWORD STANDARD_QUEUE = 1, TIMER_QUEUE = 4, MULTITHREADED_QUEUE = 5;
bool post(DWORD queue, std::function<void()> what);
// One thing after another, on a thread of its own that ends with the last user of this.
class Worker {
public:
    struct State;
    Worker();
    ~Worker();
    Worker(const Worker &) = delete;
    void post(std::function<void()> what);
    void after(double seconds, std::function<void()> what);
private:
    std::shared_ptr<State> state;
};
// Gives a result, which new_result made, to its callback, on a queue of the callback's choice.
HRESULT complete(IMFAsyncResult *result, HRESULT status);

// The bridge's own object behind an interface, if it is one: each class that is asked for has an IID of its own, that
// only the bridge knows, as MINE.
template <class T> Ref<T> mine(IUnknown *p) {
    void *o = nullptr;
    if (!p || failed(p->QueryInterface(T::MINE, { &o }))) return {};
    return Ref<T>(static_cast<T *>(o));
}

// The program's or the bridge's own byte stream as a file.
std::shared_ptr<media::Bytes> bytes_of(IMFByteStream *stream);
std::shared_ptr<media::Bytes> bytes_of(IStream *stream);
// A file that a URL or a path of the program's names, or the error.
HRESULT open_url(const WCHAR *url, std::shared_ptr<media::Bytes> &out);

// A source of the bridge's for a file, and the file of one that is.
Ref<IMFMediaSource> new_source(std::shared_ptr<media::File> file);
std::shared_ptr<media::File> file_of(IUnknown *source);
// What a source gives, also one of the program's own. `errors` says why it is NULL.
std::shared_ptr<media::Feed> feed_of(IMFMediaSource *source, HRESULT &error);
std::string mime_of(const std::string &format, bool video);
