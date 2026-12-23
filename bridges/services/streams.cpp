// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// SAPI's streams: in memory, in a file, around another stream, and to the sound device by the program's winmm, which has the
// engine of the container's sound behind it. From Microsoft's documentation of each interface.
#include "speech.hpp"
#include <algorithm>
#include <deque>
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>

// A stream has methods of the same names for programs and for scripts.
#pragma clang diagnostic ignored "-Woverloaded-virtual"

namespace speech {

const GUID WAVE_FORMAT = mbi::guid_of("C31ADBAE-527F-4FF5-A230-F62BB61FF70C"), TEXT_FORMAT = mbi::guid_of("7CEEF9F9-3D13-11D2-9EE7-00C04F797396");
HRESULT give_wave(const Wave &w, mbi::out<void *> out) {
    if (!out) return E_POINTER;
    *out = task_memory(20);
    if (!*out) return E_OUTOFMEMORY;
    memset(*out, 0, 20);
    w.put(static_cast<BYTE *>(*out));
    return S_OK;
}
bool read_wave(ISpStreamFormat *s, GUID &id, Wave &w) {
    void *p = nullptr;
    id = {};
    if (!s || s->GetFormat(&id, { &p }) < 0) return false;
    if (p) { w = Wave::of(static_cast<BYTE *>(p)); program<void>("ole32.dll", "CoTaskMemFree", p); }
    return p || id != WAVE_FORMAT;
}

// SpeechAudioFormatType: eight sampling rates with 8 and 16 bits, mono and stereo, from 4 on.
static constexpr DWORD RATES[] = { 8000, 11025, 12000, 16000, 22050, 24000, 32000, 44100, 48000 };
static bool wave_of_type(int32_t type, Wave &w) {
    if (type >= 4 && type < 40) { int i = type - 4; w = Wave::pcm(RATES[i / 4], WORD(i & 1 ? 2 : 1), WORD(i & 2 ? 16 : 8)); return true; }
    if (type >= 41 && type <= 56) { static constexpr DWORD some[] = { 8000, 11025, 22050, 44100 }; int i = type - 41; WORD c = WORD(i & 1 ? 2 : 1); DWORD r = some[i % 8 / 2]; w = { WORD(i < 8 ? 6 : 7), c, r, r * c, c, 8 }; return true; }
    return false;
}
static int32_t type_of_wave(const Wave &w) { for (int32_t t = 4; t <= 56; t++) if (Wave o; wave_of_type(t, o) && o == w) return t; return 2; }      // SAFTNonStandardFormat

class WaveFormat final : public Automation<ISpeechWaveFormatEx> {
public:
    Wave w;
    WaveFormat() = default;
    explicit WaveFormat(const Wave &w) : w(w) {}
#define PART(type, name, field) HRESULT get_##name(type *out) override { if (!out) return E_POINTER; *out = type(w.field); return S_OK; } HRESULT put_##name(type v) override { w.field = decltype(w.field)(v); return S_OK; }
    PART(int16_t, FormatTag, tag) PART(int16_t, Channels, channels) PART(int32_t, SamplesPerSec, rate) PART(int32_t, AvgBytesPerSec, bytes) PART(int16_t, BlockAlign, align) PART(int16_t, BitsPerSample, bits)
#undef PART
    HRESULT get_ExtraData(mbi::out<VARIANT> out) override { if (!out) return E_POINTER; *out = VARIANT(); return S_OK; }
    HRESULT put_ExtraData(VARIANT) override { return S_OK; }
};
static bool wave_from(ISpeechWaveFormatEx *f, Wave &w) {
    int16_t tag = 0, channels = 0, align = 0, bits = 0;
    int32_t rate = 0, bytes = 0;
    if (!f || f->get_FormatTag(&tag) < 0 || f->get_Channels(&channels) < 0 || f->get_SamplesPerSec(&rate) < 0 || f->get_AvgBytesPerSec(&bytes) < 0 || f->get_BlockAlign(&align) < 0 || f->get_BitsPerSample(&bits) < 0) return false;
    w = { WORD(tag), WORD(channels), DWORD(rate), DWORD(bytes), WORD(align), WORD(bits) };
    return true;
}
// What a stream is of. A stream's Format is itself: what is changed there is the stream's.
struct Kind { GUID id = WAVE_FORMAT; Wave wave; };
class AudioFormat final : public Automation<ISpeechAudioFormat> {
    std::shared_ptr<Kind> k;
public:
    explicit AudioFormat(std::shared_ptr<Kind> k = std::make_shared<Kind>()) : k(std::move(k)) {}
    HRESULT get_Type(int32_t *out) override { if (!out) return E_POINTER; *out = k->id == WAVE_FORMAT ? type_of_wave(k->wave) : k->id == TEXT_FORMAT ? 1 : 0; return S_OK; }
    HRESULT put_Type(int32_t t) override { if (t == 1) { k->id = TEXT_FORMAT; return S_OK; } if (t == -1) t = 22; Wave w; if (!wave_of_type(t, w)) return E_INVALIDARG; *k = { WAVE_FORMAT, w }; return S_OK; }
    HRESULT get_Guid(mbi::out<WCHAR *> out) override { return give(out, guid_text(k->id)); }
    HRESULT put_Guid(const WCHAR *v) override { return read_guid(text_of(v), k->id) ? S_OK : E_INVALIDARG; }
    HRESULT GetWaveFormatEx(ISpeechWaveFormatEx **out) override { if (!out) return E_POINTER; *out = new WaveFormat(k->wave); return S_OK; }
    HRESULT SetWaveFormatEx(ISpeechWaveFormatEx *w) override { Wave v; if (!wave_from(w, v)) return E_INVALIDARG; *k = { WAVE_FORMAT, v }; return S_OK; }
};

// Where a stream's bytes are.
struct Store {
    virtual ~Store() = default;
    virtual HRESULT read(void *to, ULONG size, ULONG &got) = 0;
    virtual HRESULT write(const void *from, ULONG size, ULONG &put) = 0;
    virtual HRESULT seek(int64_t by, DWORD from, uint64_t &now) = 0;
    virtual uint64_t size() = 0;
    virtual HRESULT resize(uint64_t) { return E_NOTIMPL; }
    virtual void close(const Wave &) {}
};
struct InMemory final : Store {
    std::string data;
    size_t at = 0;
    HRESULT read(void *to, ULONG n, ULONG &got) override { got = ULONG(std::min<size_t>(n, data.size() - std::min(at, data.size()))); memcpy(to, data.data() + at, got); at += got; return S_OK; }
    HRESULT write(const void *from, ULONG n, ULONG &put) override { if (data.size() < at + n) data.resize(at + n); memcpy(data.data() + at, from, n); at += n; put = n; return S_OK; }
    HRESULT seek(int64_t by, DWORD from, uint64_t &now) override { int64_t to = by + int64_t(from == 0 ? 0 : from == 1 ? at : data.size()); if (to < 0 || from > 2) return E_INVALIDARG; at = size_t(to); now = at; return S_OK; }
    uint64_t size() override { return data.size(); }
    HRESULT resize(uint64_t n) override { data.resize(n); return S_OK; }
};
// A wave file: its sound is from `start` on, and nothing else of it can be reached.
struct InFile final : Store {
    int f;
    uint64_t start, end;
    bool writes;
    InFile(int f, uint64_t start, uint64_t end, bool writes) : f(f), start(start), end(end), writes(writes) { lseek(f, off_t(start), SEEK_SET); }
    ~InFile() override { if (f >= 0) ::close(f); }
    uint64_t here() { return uint64_t(lseek(f, 0, SEEK_CUR)); }
    HRESULT read(void *to, ULONG n, ULONG &got) override { uint64_t h = here(); ssize_t r = h < end ? ::read(f, to, size_t(std::min<uint64_t>(n, end - h))) : 0; got = ULONG(std::max<ssize_t>(r, 0)); return r < 0 ? E_FAIL : S_OK; }
    HRESULT write(const void *from, ULONG n, ULONG &put) override { put = 0; if (!writes) return E_ACCESSDENIED; ssize_t r = ::write(f, from, n); if (r < 0) return hr(0x80070070); put = ULONG(r); end = std::max(end, here()); return S_OK; }
    HRESULT seek(int64_t by, DWORD from, uint64_t &now) override { int64_t to = by + int64_t(from == 0 ? start : from == 1 ? here() : end); if (to < int64_t(start) || from > 2) return E_INVALIDARG; lseek(f, off_t(to), SEEK_SET); now = uint64_t(to) - start; return S_OK; }
    uint64_t size() override { return end - start; }
    void close(const Wave &w) override {
        if (f < 0) return;
        if (writes) {
            uint8_t h[46] = "RIFF\0\0\0\0WAVEfmt \x12\0\0\0";
            uint32_t data = uint32_t(end - start), whole = data + 38;
            memcpy(h + 4, &whole, 4); w.put(h + 20); memcpy(h + 38, "data", 4); memcpy(h + 42, &data, 4);
            pwrite(f, h, 46, 0);
            if (data & 1) pwrite(f, "", 1, off_t(end));
        }
        ::close(f);
        f = -1;
    }
};
struct Around final : Store {
    Ref<IStream> s;
    explicit Around(Ref<IStream> s) : s(std::move(s)) {}
    HRESULT read(void *to, ULONG n, ULONG &got) override { got = 0; return s->Read({ static_cast<BYTE *>(to) }, n, { &got }); }
    HRESULT write(const void *from, ULONG n, ULONG &put) override { put = 0; return s->Write({ static_cast<const BYTE *>(from) }, n, { &put }); }
    HRESULT seek(int64_t by, DWORD from, uint64_t &now) override { now = 0; return s->Seek(by, from, { &now }); }
    uint64_t size() override { STATSTG st{}; return s->Stat({ &st }, 1) >= 0 ? st.cbSize : 0; }
    HRESULT resize(uint64_t n) override { return s->SetSize(n); }
};
// SPFILEMODE and SpeechStreamFileMode: 0 to read, 1 to read and write, 2 to make it if it isn't there, 3 to make it anew.
static HRESULT open_file(const std::u16string &name, int32_t mode, Kind &k, std::unique_ptr<Store> &out) {
    if (mode < 0 || mode > 3) return E_INVALIDARG;
    if (mode == 3) {
        DWORD e = 0;
        std::string path = writable(name, &e);
        if (path.empty()) return hr(0x80070000 | (e ? e : 5));
        int f = ::open(path.c_str(), O_RDWR | O_CREAT | O_TRUNC | O_CLOEXEC, 0644);
        if (f < 0) return E_ACCESSDENIED;
        auto s = std::make_unique<InFile>(f, 46, 46, true);
        char none[46] = {};
        pwrite(f, none, 46, 0);
        out = std::move(s);
        return S_OK;
    }
    if (mode) return E_NOTIMPL;                             // the documentation says that these two aren't supported
    int f = ::open(mac_path(name).c_str(), O_RDONLY | O_CLOEXEC);
    if (f < 0) return hr(0x80070002);
    uint8_t h[12];
    struct stat st;
    fstat(f, &st);
    uint64_t at = 12, size = uint64_t(st.st_size);
    bool known = false;
    if (pread(f, h, 12, 0) == 12 && !memcmp(h, "RIFF", 4) && !memcmp(h + 8, "WAVE", 4)) while (at + 8 <= size) {
        uint8_t c[24] = {};
        uint32_t n;
        pread(f, c, 24, off_t(at));
        memcpy(&n, c + 4, 4);
        if (!memcmp(c, "fmt ", 4) && n >= 16) { k = { WAVE_FORMAT, Wave::of(c + 8) }; known = true; }
        if (!memcmp(c, "data", 4) && known) { out = std::make_unique<InFile>(f, at + 8, std::min<uint64_t>(size, at + 8 + n), false); return S_OK; }
        at += 8 + uint64_t(n) + (n & 1);
    }
    ::close(f);
    return INVALID_WAV_FILE;
}

template <class Base> class StreamOf : public Base {
protected:
    std::shared_ptr<Kind> kind = std::make_shared<Kind>();
    std::unique_ptr<Store> store;
    std::recursive_mutex lock;
    HRESULT ready() { return store ? S_OK : STREAM_CLOSED; }
public:
    ~StreamOf() override { if (store) store->close(kind->wave); }
    HRESULT Read(mbi::out<BYTE, mbi::times(2)> to, ULONG size, mbi::out<ULONG> read) override {
        std::lock_guard g(lock);
        if (read) *read = 0;
        if (HRESULT r = ready(); r < 0) return r;
        if (!to && size) return E_POINTER;
        ULONG n = 0;
        HRESULT r = size ? store->read(&to[0], size, n) : S_OK;
        if (read) *read = n;
        return r;
    }
    HRESULT Write(mbi::in<BYTE, mbi::times(2)> from, ULONG size, mbi::out<ULONG> written) override {
        std::lock_guard g(lock);
        if (written) *written = 0;
        if (HRESULT r = ready(); r < 0) return r;
        if (!from && size) return E_POINTER;
        ULONG n = 0;
        HRESULT r = size ? store->write(&from[0], size, n) : S_OK;
        if (written) *written = n;
        return r;
    }
    HRESULT Seek(int64_t by, DWORD from, mbi::out<uint64_t> now) override { std::lock_guard g(lock); if (HRESULT r = ready(); r < 0) return r; uint64_t n = 0; HRESULT r = store->seek(by, from, n); if (now) *now = n; return r; }
    HRESULT SetSize(uint64_t n) override { std::lock_guard g(lock); if (HRESULT r = ready(); r < 0) return r; return store->resize(n); }
    HRESULT CopyTo(IStream *to, uint64_t size, mbi::out<uint64_t> read, mbi::out<uint64_t> written) override {
        std::lock_guard g(lock);
        if (HRESULT r = ready(); r < 0) return r;
        if (!to) return E_POINTER;
        uint64_t all = 0;
        std::vector<BYTE> room(65536);
        while (all < size) {
            ULONG n = 0, put = 0;
            HRESULT r = store->read(room.data(), ULONG(std::min<uint64_t>(room.size(), size - all)), n);
            if (r >= 0 && n) r = to->Write({ room.data() }, n, { &put });
            if (r < 0) return r;
            if (!n) break;
            all += n;
        }
        if (read) *read = all;
        if (written) *written = all;
        return S_OK;
    }
    HRESULT Commit(DWORD) override { return S_OK; }
    HRESULT Revert() override { return E_NOTIMPL; }
    HRESULT LockRegion(uint64_t, uint64_t, DWORD) override { return E_NOTIMPL; }
    HRESULT UnlockRegion(uint64_t, uint64_t, DWORD) override { return E_NOTIMPL; }
    HRESULT Stat(mbi::out<STATSTG> out, DWORD) override { std::lock_guard g(lock); if (!out) return E_POINTER; if (HRESULT r = ready(); r < 0) return r; *out = STATSTG{}; out->type = 2; out->cbSize = store->size(); return S_OK; }       // STGTY_STREAM
    HRESULT Clone(IStream **out) override { if (out) *out = nullptr; return E_NOTIMPL; }
    HRESULT GetFormat(GUID *id, mbi::out<void *> wave) override {
        if (!id) return E_POINTER;
        if (HRESULT r = ready(); r < 0) return UNINITIALIZED;
        *id = kind->id;
        if (wave) *wave = nullptr;
        return kind->id == WAVE_FORMAT && wave ? give_wave(kind->wave, wave) : S_OK;
    }
    HRESULT SetBaseStream(IStream *s, const GUID *id, WaveIn wave) override {
        std::lock_guard g(lock);
        if (!s || !id) return E_POINTER;
        if (store) return ALREADY_INITIALIZED;
        if (*id == WAVE_FORMAT && !wave) return E_INVALIDARG;
        *kind = { *id, wave ? Wave::of(&wave[0]) : Wave() };
        store = std::make_unique<Around>(Ref<IStream>::share(s));
        return S_OK;
    }
    HRESULT GetBaseStream(IStream **out) override { std::lock_guard g(lock); if (!out) return E_POINTER; *out = nullptr; if (HRESULT r = ready(); r < 0) return r; if (auto *a = dynamic_cast<Around *>(store.get())) *out = Ref<IStream>(a->s).give(); return *out ? S_OK : S_FALSE; }
    HRESULT BindToFile(const WCHAR *name, int32_t mode, const GUID *id, WaveIn wave, uint64_t) override {
        std::lock_guard g(lock);
        if (!name) return E_POINTER;
        if (store) return ALREADY_INITIALIZED;
        if (mode && wave) *kind = { id ? *id : WAVE_FORMAT, Wave::of(&wave[0]) };
        return open_file(name, mode, *kind, store);
    }
    HRESULT Close() override { std::lock_guard g(lock); if (HRESULT r = ready(); r < 0) return r; store->close(kind->wave); store = nullptr; return S_OK; }
};
class Stream final : public StreamOf<Object<ISpStream>> {};
// The same for scripts, whose reading and writing is by VARIANTs.
template <class D> class ScriptStream : public StreamOf<Automation<D, ISpStream>> {
    using Base = StreamOf<Automation<D, ISpStream>>;
public:
    using Base::Read; using Base::Write; using Base::Seek; using Base::Close;
    HRESULT get_Format(ISpeechAudioFormat **out) override { if (!out) return E_POINTER; *out = new AudioFormat(this->kind); return S_OK; }
    HRESULT putref_Format(ISpeechAudioFormat *f) override {
        if (!f) return E_POINTER;
        WCHAR *t = nullptr;
        ISpeechWaveFormatEx *w = nullptr;
        Kind k;
        HRESULT r = f->get_Guid({ &t });
        if (r < 0) return r;
        read_guid(text_of(t), k.id);
        free_bstr(t);
        if ((r = f->GetWaveFormatEx(&w)) < 0) return r;
        Ref<ISpeechWaveFormatEx> hold(w);
        if (!wave_from(w, k.wave)) return E_INVALIDARG;
        *this->kind = k;
        return S_OK;
    }
    HRESULT Read(mbi::out<VARIANT> to, int32_t size, int32_t *read) override {
        if (!to || size < 0) return E_INVALIDARG;
        std::vector<BYTE> room(size_t(size) + 1);
        ULONG n = 0;
        HRESULT r = Base::Read({ room.data() }, ULONG(size), { &n });
        if (r >= 0) *to = bytes_array(room.data(), n);
        if (read) *read = int32_t(n);
        return r;
    }
    HRESULT Write(VARIANT from, int32_t *written) override {
        std::string d;
        if (!bytes_of(from, d)) return DISP_E_TYPEMISMATCH;
        ULONG n = 0;
        HRESULT r = Base::Write({ reinterpret_cast<const BYTE *>(d.data()) }, ULONG(d.size()), { &n });
        if (written) *written = int32_t(n);
        return r;
    }
    HRESULT Seek(VARIANT by, int32_t from, mbi::out<VARIANT> now) override {
        double d = 0;
        if (HRESULT r = to_real(by, d); r < 0) return r;
        uint64_t n = 0;
        HRESULT r = Base::Seek(int64_t(d), DWORD(from), { &n });
        if (now) { VARIANT v; v.vt = VT_R8; v.dblVal = double(n); *now = v; }
        return r;
    }
};
class FileStream final : public ScriptStream<ISpeechFileStream> {
public:
    HRESULT Open(const WCHAR *name, int32_t mode, VARIANT_BOOL) override { std::lock_guard g(lock); if (!name) return E_POINTER; if (store) return ALREADY_INITIALIZED; return open_file(name, mode, *kind, store); }
    HRESULT Close() override { return ScriptStream::Close(); }
};
class MemoryStream final : public ScriptStream<ISpeechMemoryStream> {
public:
    MemoryStream() { store = std::make_unique<InMemory>(); }
    HRESULT SetData(VARIANT v) override { std::string d; if (!bytes_of(v, d)) return DISP_E_TYPEMISMATCH; std::lock_guard g(lock); auto m = std::make_unique<InMemory>(); m->data = std::move(d); store = std::move(m); return S_OK; }
    HRESULT GetData(mbi::out<VARIANT> out) override { std::lock_guard g(lock); if (!out) return E_POINTER; auto *m = dynamic_cast<InMemory *>(store.get()); if (!m) return STREAM_CLOSED; *out = bytes_array(m->data.data(), m->data.size()); return S_OK; }
};

// SpMMAudioOut. A block of sound is a WAVEHDR and its data, which both sides have for as long as it is queued.
class AudioDevice final : public Object<ISpMMSysAudio, ISpObjectWithToken>, public Sound {
    static constexpr DWORD DONE = 1;                        // WHDR_DONE
    struct Block { Reachable memory; size_t size; };
    std::recursive_mutex lock;
    HANDLE wave{0}, event{0};
    Wave format;
    UINT device = ~0u;                                      // WAVE_MAPPER
    std::deque<Block> blocks;
    uint64_t done = 0, all = 0, base = 0;
    int32_t state = 0;                                      // SPAS_CLOSED, STOP, PAUSE, RUN
    bool paused = false;
    Ref<ISpObjectToken> token;
    SPAUDIOBUFFERINFO buffer{ 50, 500, 0 };
    ULONG notify = 0;
    static size_t header() { return host->narrow ? 32 : 48; }
    static size_t flags_at() { return host->narrow ? 16 : 24; }
    static DWORD flags(const Block &b) { return __atomic_load_n(reinterpret_cast<DWORD *>(b.memory.data() + flags_at()), __ATOMIC_ACQUIRE); }
    void collect() {
        while (!blocks.empty() && flags(blocks.front()) & DONE) {
            program<DWORD>("winmm.dll", "waveOutUnprepareHeader", wave, static_cast<void *>(blocks.front().memory.data()), DWORD(header()));
            done += blocks.front().size;
            blocks.pop_front();
        }
    }
    uint64_t waiting() { std::lock_guard g(lock); collect(); return all - done; }
    void shut() {
        std::lock_guard g(lock);
        if (!wave.value) return;
        program<DWORD>("winmm.dll", "waveOutReset", wave);
        collect();
        program<DWORD>("winmm.dll", "waveOutClose", wave);
        wave = HANDLE(0);
        blocks.clear();
        done = all;
    }
    HRESULT wait(uint64_t least, const std::function<bool()> &during) {
        // Whoever waits lets other calls come in between.
        for (int still = 0; waiting() > least;) {
            if (during && !during()) return S_FALSE;
            usleep(5000);
            if (++still > 20000 && !paused) return E_FAIL;
        }
        return S_OK;
    }
public:
    ~AudioDevice() override { if (!leaving) shut(); if (event.value && !leaving) program<BOOL>("kernel32.dll", "CloseHandle", event); }
    HRESULT open() override {
        std::lock_guard g(lock);
        if (wave.value) return S_OK;
        BYTE w[20] = {};
        format.put(w);
        DWORD e = program<DWORD>("winmm.dll", "waveOutOpen", mbi::out<HANDLE>{ &wave }, device, WaveIn{ w }, static_cast<void *>(nullptr), static_cast<void *>(nullptr), DWORD(0));
        if (e) { wave = HANDLE(0); return e == 32 ? UNSUPPORTED_FORMAT : e == 4 ? hr(0x80045006) : AUDIO_NOT_FOUND; }        // WAVERR_BADFORMAT; MMSYSERR_ALLOCATED, SPERR_DEVICE_BUSY
        base = all;
        if (paused) program<DWORD>("winmm.dll", "waveOutPause", wave);
        return S_OK;
    }
    HRESULT play(const void *data, size_t size, const std::function<bool()> &during) override {
        if (HRESULT r = open(); r < 0) return r;
        // A quarter of a second waits at most, in parts of a twentieth, so that a stop or another volume is soon heard.
        size_t part = std::max<size_t>(format.align, format.bytes / 20 / format.align * format.align);
        for (size_t at = 0; at < size; at += part) {
            size_t n = std::min(part, size - at);
            if (HRESULT r = wait(format.bytes / 4, during); r != S_OK) return r;
            std::lock_guard g(lock);
            if (!wave.value) return S_FALSE;
            Block b{ Reachable(header() + n), n };
            uint8_t *h = b.memory.data();
            if (!h) return E_OUTOFMEMORY;
            memcpy(h + header(), static_cast<const char *>(data) + at, n);
            uint64_t p = reinterpret_cast<uint64_t>(h + header());
            memcpy(h, &p, host->narrow ? 4 : 8);
            DWORD length = DWORD(n);
            memcpy(h + (host->narrow ? 4 : 8), &length, 4);
            if (program<DWORD>("winmm.dll", "waveOutPrepareHeader", wave, static_cast<void *>(h), DWORD(header())) || program<DWORD>("winmm.dll", "waveOutWrite", wave, static_cast<void *>(h), DWORD(header()))) return E_FAIL;
            all += n;
            blocks.push_back(std::move(b));
        }
        return S_OK;
    }
    HRESULT finish(const std::function<bool()> &during) override { return wait(0, during); }
    void stop() override { std::lock_guard g(lock); if (wave.value) { program<DWORD>("winmm.dll", "waveOutReset", wave); collect(); base = done = all; blocks.clear(); if (paused) program<DWORD>("winmm.dll", "waveOutPause", wave); } }
    void pause(bool on) override { std::lock_guard g(lock); if (paused == on) return; paused = on; if (wave.value) program<DWORD>("winmm.dll", on ? "waveOutPause" : "waveOutRestart", wave); }
    // Of the block that plays as much as the device's position says, which counts from its opening or its last stop.
    uint64_t played() override {
        std::lock_guard g(lock);
        collect();
        if (!wave.value || blocks.empty()) return done;
        DWORD t[3] = { 4, 0, 0 };                           // an MMTIME, TIME_BYTES
        if (program<DWORD>("winmm.dll", "waveOutGetPosition", wave, mbi::io<DWORD, mbi::fixed(3)>{ t }, DWORD(12)) || t[0] != 4) return done;
        return std::clamp<uint64_t>(base + t[1], done, all);
    }
    uint64_t written() override { std::lock_guard g(lock); return all; }
    void use(const Wave &w) override { std::lock_guard g(lock); if (w == format) return; shut(); format = w; }

    HRESULT Read(mbi::out<BYTE, mbi::times(2)>, ULONG, mbi::out<ULONG> read) override { if (read) *read = 0; return E_NOTIMPL; }
    HRESULT Write(mbi::in<BYTE, mbi::times(2)> from, ULONG size, mbi::out<ULONG> written) override {
        if (written) *written = 0;
        if (!from && size) return E_POINTER;
        if (state != 3 && state != 2) return hr(0x8004500F);        // SPERR_AUDIO_STOPPED
        HRESULT r = size ? play(&from[0], size, {}) : S_OK;
        if (r >= 0 && written) *written = size;
        return r;
    }
    HRESULT Seek(int64_t by, DWORD from, mbi::out<uint64_t> now) override { if (by || from == 0) return E_NOTIMPL; if (now) *now = written(); return S_OK; }
    HRESULT SetSize(uint64_t) override { return E_NOTIMPL; }
    HRESULT CopyTo(IStream *, uint64_t, mbi::out<uint64_t>, mbi::out<uint64_t>) override { return E_NOTIMPL; }
    HRESULT Commit(DWORD) override { return S_OK; }
    HRESULT Revert() override { return E_NOTIMPL; }
    HRESULT LockRegion(uint64_t, uint64_t, DWORD) override { return E_NOTIMPL; }
    HRESULT UnlockRegion(uint64_t, uint64_t, DWORD) override { return E_NOTIMPL; }
    HRESULT Stat(mbi::out<STATSTG> out, DWORD) override { if (!out) return E_POINTER; *out = STATSTG{}; out->type = 2; return S_OK; }
    HRESULT Clone(IStream **out) override { if (out) *out = nullptr; return E_NOTIMPL; }
    HRESULT GetFormat(GUID *id, mbi::out<void *> out) override { if (!id) return E_POINTER; *id = WAVE_FORMAT; return out ? give_wave(format, out) : S_OK; }
    HRESULT SetState(int32_t s, uint64_t) override {
        if (s < 0 || s > 3) return E_INVALIDARG;
        if (s == 3 || s == 2) { if (HRESULT r = open(); r < 0) return r; pause(s == 2); }
        else { pause(false); if (s == 0) shut(); else stop(); }
        state = s;
        return S_OK;
    }
    HRESULT SetFormat(const GUID *id, WaveIn w) override {
        if (!id || *id != WAVE_FORMAT || !w) return E_INVALIDARG;
        Wave v = Wave::of(&w[0]);
        if (v == format) return S_OK;
        if (state) return hr(0x80045006);
        use(v);
        return S_OK;
    }
    HRESULT GetStatus(SPAUDIOSTATUS *out) override {
        if (!out) return E_POINTER;
        *out = {};
        out->State = state; out->CurDevicePos = played(); out->CurSeekPos = written(); out->cbNonBlockingIO = ULONG(std::max<int64_t>(0, int64_t(format.bytes / 4) - int64_t(waiting()))); out->cbFreeBuffSpace = int32_t(out->cbNonBlockingIO);
        return S_OK;
    }
    HRESULT SetBufferInfo(const SPAUDIOBUFFERINFO *i) override { if (!i) return E_POINTER; buffer = *i; return S_OK; }
    HRESULT GetBufferInfo(SPAUDIOBUFFERINFO *out) override { if (!out) return E_POINTER; *out = buffer; return S_OK; }
    HRESULT GetDefaultFormat(GUID *id, mbi::out<void *> out) override { if (!id) return E_POINTER; *id = WAVE_FORMAT; return give_wave(Wave::pcm(22050, 1, 16), out); }
    HANDLE EventHandle() override { std::lock_guard g(lock); if (!event.value) event = program<HANDLE>("kernel32.dll", "CreateEventW", static_cast<void *>(nullptr), BOOL(0), BOOL(0), mbi::wide{ nullptr }); return event; }
    HRESULT GetVolumeLevel(ULONG *out) override { if (!out) return E_POINTER; if (HRESULT r = open(); r < 0) return r; DWORD v = 0; program<DWORD>("winmm.dll", "waveOutGetVolume", wave, mbi::out<DWORD>{ &v }); *out = ((v & 0xFFFF) * 10000 + 32767) / 65535; return S_OK; }
    HRESULT SetVolumeLevel(ULONG v) override { if (v > 10000) return E_INVALIDARG; if (HRESULT r = open(); r < 0) return r; DWORD l = v * 65535 / 10000; return program<DWORD>("winmm.dll", "waveOutSetVolume", wave, l << 16 | l) ? E_FAIL : S_OK; }
    HRESULT GetBufferNotifySize(ULONG *out) override { if (!out) return E_POINTER; *out = notify; return S_OK; }
    HRESULT SetBufferNotifySize(ULONG n) override { notify = n; return S_OK; }
    HRESULT GetDeviceId(UINT *out) override { if (!out) return E_POINTER; *out = device; return S_OK; }
    HRESULT SetDeviceId(UINT id) override { if (state) return hr(0x80045006); if (id != ~0u && id >= program<DWORD>("winmm.dll", "waveOutGetNumDevs")) return hr(0x80070057); shut(); device = id; return S_OK; }
    HRESULT GetMMHandle(mbi::out<HANDLE> out) override { if (!out) return E_POINTER; *out = wave; return wave.value ? S_OK : UNINITIALIZED; }
    HRESULT GetLineId(UINT *out) override { if (!out) return E_POINTER; *out = 0; return E_NOTIMPL; }
    HRESULT SetLineId(UINT) override { return E_NOTIMPL; }
    HRESULT SetObjectToken(ISpObjectToken *t) override {
        if (!t) return E_INVALIDARG;
        if (token) return ALREADY_INITIALIZED;
        token = Ref<ISpObjectToken>::share(t);
        DWORD id = 0;
        if (t->GetDWORD(u"DeviceId", &id) >= 0) return SetDeviceId(id);
        return S_OK;
    }
    HRESULT GetObjectToken(ISpObjectToken **out) override { if (!out) return E_POINTER; *out = Ref<ISpObjectToken>(token).give(); return *out ? S_OK : S_FALSE; }
};
Ref<ISpMMSysAudio> new_device() { return Ref<ISpMMSysAudio>(new AudioDevice); }
Sound *sound_of(IUnknown *o) {
    void *p = nullptr;
    if (!o || o->QueryInterface(mbi::iid<ISpMMSysAudio>, { &p }) < 0) return nullptr;
    Ref<ISpMMSysAudio> hold(static_cast<ISpMMSysAudio *>(p));
    return dynamic_cast<AudioDevice *>(hold.get());
}

HRESULT stream_class(const GUID &clsid, const GUID &iid, mbi::any out) {
    using Make = HRESULT (*)(const GUID &, mbi::any);
    static const std::pair<GUID, Make> known[] = {
        { mbi::guid_of("715D9C59-4442-11D2-9605-00C04F8EE628"), [](const GUID &i, mbi::any o) { return answer(new Stream, i, o); } },
        { mbi::guid_of("947812B3-2AE1-4644-BA86-9E90DED7EC91"), [](const GUID &i, mbi::any o) { return answer(new FileStream, i, o); } },
        { mbi::guid_of("5FB7EF7D-DFF4-468A-B6B7-2FCBD188F994"), [](const GUID &i, mbi::any o) { return answer(new MemoryStream, i, o); } },
        { mbi::guid_of("9EF96870-E160-4792-820D-48CF0649E4EC"), [](const GUID &i, mbi::any o) { return answer(new AudioFormat, i, o); } },
        { mbi::guid_of("C79A574C-63BE-44B9-801F-283F87F898BE"), [](const GUID &i, mbi::any o) { return answer(new WaveFormat, i, o); } },
        { mbi::guid_of("A8C680EB-3D32-11D2-9EE7-00C04F797396"), [](const GUID &i, mbi::any o) { return answer(new AudioDevice, i, o); } },
    };
    for (auto &k : known) if (k.first == clsid) return answer(new Factory(k.second), iid, out);
    return CLASS_E_CLASSNOTAVAILABLE;
}

} // namespace speech
