// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// The program of tests/media/run.sh: `program PART`, in the folder with the clips. This file has Media Foundation's
// reader, streams, sources and transforms.
#include <initguid.h>
#include "program.hpp"
#include <wmcodecdsp.h>

int failures;
void fail(const char *what, long line, long r) { printf("  line %ld: %s: 0x%08lx\n", line, what, (unsigned long)r); fflush(stdout); failures++; }
bool is_color(Color c, int r, int g, int b, int by) { return abs(c.r - r) <= by && abs(c.g - g) <= by && abs(c.b - b) <= by; }
Color rgb_at(const BYTE *p, int stride, int x, int y) { const BYTE *q = p + (ptrdiff_t)y * stride + 4 * x; return { q[2], q[1], q[0] }; }
static int clamped(double v) { return v < 0 ? 0 : v > 255 ? 255 : (int)lrint(v); }
static Color from_yuv(int Y, int U, int V) { double y = 255.0 / 219 * (Y - 16), u = 255.0 / 224 * (U - 128), v = 255.0 / 224 * (V - 128); return { clamped(y + 1.402 * v), clamped(y - 0.344136 * u - 0.714136 * v), clamped(y + 1.772 * u) }; }
Color nv12_at(const BYTE *p, int stride, int height, int x, int y) { const BYTE *c = p + (ptrdiff_t)stride * height + (y / 2) * stride + (x & ~1); return from_yuv(p[y * stride + x], c[0], c[1]); }
double strength(const float *s, size_t frames, int channels, int channel, double rate, double hz) {
    double a = 0, b = 0, w = 2 * 3.14159265358979 * hz / rate;
    size_t n = (size_t)(floor(frames * hz / rate) * rate / hz);
    for (size_t i = 0; i < n; i++) { double v = s[i * channels + channel]; a += v * sin(w * i); b += v * cos(w * i); }
    return n ? 2 * hypot(a, b) / n : 0;
}
IMFMediaType *type_of(REFGUID major, REFGUID sub) { IMFMediaType *t = NULL; TRY(MFCreateMediaType(&t)); t->SetGUID(MF_MT_MAJOR_TYPE, major); t->SetGUID(MF_MT_SUBTYPE, sub); return t; }
static const DWORD VIDEO = MF_SOURCE_READER_FIRST_VIDEO_STREAM, SOUND = MF_SOURCE_READER_FIRST_AUDIO_STREAM, ANY = MF_SOURCE_READER_ANY_STREAM, SOURCE = MF_SOURCE_READER_MEDIASOURCE;

struct Held { IMFMediaBuffer *b = NULL; BYTE *p = NULL; DWORD n = 0; Held(IMFSample *s) { TRY(s->ConvertToContiguousBuffer(&b)); TRY(b->Lock(&p, NULL, &n)); } ~Held() { b->Unlock(); b->Release(); } };
static IMFSourceReader *open(const wchar_t *name) { IMFSourceReader *r = NULL; TRY(MFCreateSourceReaderFromURL(name, NULL, &r)); if (!r) exit(1); return r; }
static HRESULT set(IMFSourceReader *r, DWORD stream, REFGUID sub, UINT w = 0, UINT h = 0) {
    IMFMediaType *t = type_of(stream == VIDEO ? MFMediaType_Video : MFMediaType_Audio, sub);
    if (w) MFSetAttributeSize(t, MF_MT_FRAME_SIZE, w, h);
    HRESULT e = r->SetCurrentMediaType(stream, NULL, t); t->Release(); return e;
}

static void pictures_of(const wchar_t *name, REFGUID native) {
    IMFSourceReader *r = open(name); IMFMediaType *t = NULL; GUID g; UINT32 w = 0, h = 0, a = 0, b = 0; BOOL on = 0;
    OK(r->GetNativeMediaType(VIDEO, 0, &t)); OK(t->GetGUID(MF_MT_SUBTYPE, &g)); CHECK(g == native); OK(MFGetAttributeSize(t, MF_MT_FRAME_SIZE, &w, &h)); CHECK(w == 320 && h == 240); OK(MFGetAttributeRatio(t, MF_MT_FRAME_RATE, &a, &b)); NEAR((double)a / b, 30, 0.01); t->Release();
    IS(r->GetNativeMediaType(VIDEO, 1, &t), MF_E_NO_MORE_TYPES); IS(r->GetNativeMediaType(5, 0, &t), MF_E_INVALIDSTREAMNUMBER); IS(r->SetStreamSelection(9, TRUE), MF_E_INVALIDSTREAMNUMBER);
    OK(r->GetStreamSelection(VIDEO, &on)); CHECK(on); OK(r->SetStreamSelection(SOUND, FALSE)); OK(r->GetStreamSelection(SOUND, &on)); CHECK(!on);
    PROPVARIANT v; PropVariantInit(&v); OK(r->GetPresentationAttribute(SOURCE, MF_PD_DURATION, &v)); CHECK(v.vt == VT_UI8); NEAR((double)v.uhVal.QuadPart, 3.0 * SECOND, 0.05 * SECOND);
    OK(r->GetPresentationAttribute(SOURCE, MF_SOURCE_READER_MEDIASOURCE_CHARACTERISTICS, &v)); CHECK(v.vt == VT_UI4 && v.ulVal & MFMEDIASOURCE_CAN_SEEK);
    DWORD stream, flags; LONGLONG at; IMFSample *s = NULL;
    // All of them, as NV12: which picture each is and its time.
    IS(set(r, VIDEO, MFVideoFormat_WMV3), MF_E_INVALIDMEDIATYPE); OK(set(r, VIDEO, MFVideoFormat_NV12)); OK(r->GetCurrentMediaType(VIDEO, &t)); OK(MFGetAttributeSize(t, MF_MT_FRAME_SIZE, &w, &h)); CHECK(w == 320 && h == 240); UINT32 stride = 0; OK(t->GetUINT32(MF_MT_DEFAULT_STRIDE, &stride)); t->Release();
    // The track's decoder puts out the reader's type, and has the settings that Unity reads and writes before it plays a video.
    IMFTransform *d = NULL; IMFAttributes *set_of = NULL; OK(r->GetServiceForStream(VIDEO, GUID_NULL, IID_IMFTransform, (void **)&d));
    OK(d->GetOutputCurrentType(0, &t)); OK(t->GetGUID(MF_MT_SUBTYPE, &g)); CHECK(g == MFVideoFormat_NV12); OK(MFGetAttributeSize(t, MF_MT_FRAME_SIZE, &w, &h)); CHECK(w == 320 && h == 240); t->Release();
    OK(d->GetInputCurrentType(0, &t)); OK(t->GetGUID(MF_MT_SUBTYPE, &g)); CHECK(g == native); t->Release();
    OK(d->GetAttributes(&set_of)); UINT32 least = 0; OK(set_of->GetUINT32(MF_SA_MINIMUM_OUTPUT_SAMPLE_COUNT, &least)); CHECK(least > 0); set_of->Release();
    OK(d->GetOutputStreamAttributes(0, &set_of)); OK(set_of->SetUINT32(MF_SA_D3D11_BINDFLAGS, 8)); set_of->Release(); d->Release();
    IS(r->GetServiceForStream(9, GUID_NULL, IID_IMFTransform, (void **)&d), MF_E_INVALIDSTREAMNUMBER); CHECK(!d);
    int n = 0;
    for (;; n++) {
        OK(r->ReadSample(VIDEO, 0, &stream, &flags, &at, &s)); if (flags & MF_SOURCE_READERF_ENDOFSTREAM) { CHECK(!s); break; }
        if (!s) { fail("no picture", __LINE__, flags); break; }
        LONGLONG own = -1, length = 0; OK(s->GetSampleTime(&own)); CHECK(own == at); OK(s->GetSampleDuration(&length)); NEAR((double)length, SECOND / 30.0, 200);
        NEAR((double)at, n * SECOND / 30.0, 200); { Held b(s); CHECK(b.n == 320 * 240 * 3 / 2); CHECK(clip_picture(n, [&](int x, int y) { return nv12_at(b.p, stride, 240, x, y); })); } s->Release(); s = NULL; if (failures > 8) return;
    }
    IS(n, 90); OK(r->ReadSample(VIDEO, 0, NULL, &flags, NULL, &s)); CHECK(flags & MF_SOURCE_READERF_ENDOFSTREAM && !s);
    // To 1.7 s: from the key frame at 1.5 s or before on, and every later one.
    PropVariantInit(&v); v.vt = VT_I8; v.hVal.QuadPart = 17 * SECOND / 10; OK(r->SetCurrentPosition(GUID_NULL, v)); OK(r->ReadSample(VIDEO, 0, NULL, &flags, &at, &s)); CHECK(s && at <= 17 * SECOND / 10 && at >= SECOND);
    if (s) { n = (int)lrint(at * 30.0 / SECOND); Held b(s); CHECK(clip_picture(n, [&](int x, int y) { return nv12_at(b.p, stride, 240, x, y); })); } if (s) s->Release();
    v.vt = VT_UI4; IS(r->SetCurrentPosition(GUID_NULL, v), MF_E_INVALIDREQUEST);
    // As RGB32 with the first line first, half as large.
    OK(set(r, VIDEO, MFVideoFormat_RGB32, 160, 120)); v.vt = VT_I8; v.hVal.QuadPart = SECOND; OK(r->SetCurrentPosition(GUID_NULL, v)); OK(r->GetCurrentMediaType(VIDEO, &t)); OK(t->GetUINT32(MF_MT_DEFAULT_STRIDE, &stride)); IS(stride, 640); t->Release();
    OK(r->ReadSample(VIDEO, 0, NULL, &flags, &at, &s)); n = (int)lrint(at * 30.0 / SECOND); if (s) { { Held b(s); CHECK(b.n == 160 * 120 * 4); CHECK(clip_picture(n, [&](int x, int y) { return rgb_at(b.p, stride, x, y); }, 160, 120)); } s->Release(); }
    OK(set(r, VIDEO, MFVideoFormat_YUY2)); OK(r->ReadSample(VIDEO, 0, NULL, &flags, &at, &s)); n = (int)lrint(at * 30.0 / SECOND);
    if (s) { { Held b(s); CHECK(b.n == 320 * 240 * 2); CHECK(clip_picture(n, [&](int x, int y) { const BYTE *q = b.p + y * 640 + (x & ~1) * 2; return from_yuv(q[0], q[1], q[3]); })); } s->Release(); }
    // And as they are in the file: with start codes, the first one a key frame.
    OK(set(r, VIDEO, native)); v.hVal.QuadPart = 0; OK(r->SetCurrentPosition(GUID_NULL, v)); OK(r->ReadSample(VIDEO, 0, NULL, &flags, &at, &s)); if (s) { UINT32 clean = 0; s->GetUINT32(MFSampleExtension_CleanPoint, &clean); IS(clean, 1); { Held b(s); CHECK(b.n > 4 && !memcmp(b.p, "\0\0\0\1", 4)); } s->Release(); }
    IS(r->Release(), 0);
}
static void reader() { pictures_of(L"clip.mp4", MFVideoFormat_H264); }
static void hevc() { pictures_of(L"hevc.mp4", MFVideoFormat_HEVC); }

// All of a file's sound as float, with the rate it was asked for.
static std::vector<float> sound_of(IMFSourceReader *r, UINT rate, UINT channels, double *begins = NULL) {
    std::vector<float> all; IMFMediaType *t = type_of(MFMediaType_Audio, MFAudioFormat_Float);
    if (rate) t->SetUINT32(MF_MT_AUDIO_SAMPLES_PER_SECOND, rate); if (channels) t->SetUINT32(MF_MT_AUDIO_NUM_CHANNELS, channels);
    TRY(r->SetStreamSelection(ANY, FALSE)); TRY(r->SetStreamSelection(SOUND, TRUE)); TRY(r->SetCurrentMediaType(SOUND, NULL, t)); t->Release();
    TRY(r->GetCurrentMediaType(SOUND, &t)); UINT32 bits = 0, got = 0; t->GetUINT32(MF_MT_AUDIO_BITS_PER_SAMPLE, &bits); IS(bits, 32); t->GetUINT32(MF_MT_AUDIO_SAMPLES_PER_SECOND, &got); if (rate) IS(got, rate); UINT32 c = 0; t->GetUINT32(MF_MT_AUDIO_NUM_CHANNELS, &c); t->Release();
    for (;;) {
        DWORD flags = 0; LONGLONG at = 0; IMFSample *s = NULL; HRESULT e = r->ReadSample(SOUND, 0, NULL, &flags, &at, &s); if (FAILED(e)) { fail("ReadSample", __LINE__, e); break; }
        if (flags & MF_SOURCE_READERF_ENDOFSTREAM || !s) break;
        if (all.empty() && begins) *begins = (double)at / SECOND;
        NEAR((double)at / SECOND, (begins ? *begins : 0) + (double)all.size() / c / got, 0.03);
        { Held b(s); all.insert(all.end(), (float *)b.p, (float *)(b.p + b.n)); } s->Release(); if (failures > 8) break;
    }
    return all;
}
static void check_tones(const std::vector<float> &s, int rate, double seconds, double by) {
    size_t n = s.size() / 2; NEAR((double)n / rate, seconds, by); if (n < (size_t)rate) return;
    const float *mid = s.data() + 2 * (rate / 2);
    NEAR(strength(mid, rate / 2, 2, 0, rate, 440), 0.25, 0.01); NEAR(strength(mid, rate / 2, 2, 1, rate, 1000), 0.25, 0.01); NEAR(strength(mid, rate / 2, 2, 0, rate, 1000), 0, 0.01);
}
static double around_1000(const float *s) { double most = 0; for (int hz = 960; hz <= 1060; hz += 2) most = std::max(most, strength(s, 20000, 1, 0, 44100, hz)); return most; }
static void sound() {
    double from = 0; IMFSourceReader *r = open(L"clip.mp4"); auto s = sound_of(r, 0, 0, &from); NEAR(from, 0, 0.03); check_tones(s, 48000, 3, 0.05);
    PROPVARIANT v; v.vt = VT_I8; v.hVal.QuadPart = 2 * SECOND; OK(r->SetCurrentPosition(GUID_NULL, v)); s = sound_of(r, 44100, 0, &from); NEAR(from, 2, 0.05); NEAR(s.size() / 2 / 44100.0, 3 - from, 0.05); r->Release();
    r = open(L"tone.wav"); IMFMediaType *t; GUID g; OK(r->GetNativeMediaType(SOUND, 0, &t)); OK(t->GetGUID(MF_MT_SUBTYPE, &g)); CHECK(g == MFAudioFormat_PCM); WAVEFORMATEX *w; UINT32 n; OK(MFCreateWaveFormatExFromMFMediaType(t, &w, &n, 0)); CHECK(w->nSamplesPerSec == 44100 && w->nChannels == 2 && w->wBitsPerSample == 16); CoTaskMemFree(w); t->Release();
    check_tones(sound_of(r, 48000, 0), 48000, 2, 0.01); r->Release(); r = open(L"tone.aac"); check_tones(sound_of(r, 0, 2), 44100, 2.05, 0.1); r->Release();
    r = open(L"tone.mp3"); OK(r->GetNativeMediaType(SOUND, 0, &t)); OK(t->GetGUID(MF_MT_SUBTYPE, &g)); CHECK(g == MFAudioFormat_MP3); t->Release(); s = sound_of(r, 0, 0); NEAR(s.size() / 44100.0, 2.01, 0.03); double tone = around_1000(s.data() + 20000); CHECK(tone > 0.01 && tone > 20 * strength(s.data() + 20000, 20000, 1, 0, 44100, 3000)); r->Release();
}
static void files() {
    // Uncompressed pictures, whose last line comes first in the file, and what can't be played.
    IMFSourceReader *r = open(L"raw.avi"); OK(set(r, VIDEO, MFVideoFormat_RGB32)); DWORD flags; LONGLONG at; IMFSample *s = NULL; int n = 0;
    for (;; n++) { OK(r->ReadSample(VIDEO, 0, NULL, &flags, &at, &s)); if (!s) break; NEAR((double)at, n * SECOND / 10.0, 10); { Held b(s); CHECK(is_color(rgb_at(b.p, 256, 30, 5), 255, 0, 0)); CHECK(is_color(rgb_at(b.p, 256, 30, 40), 0, 0, 255)); } s->Release(); s = NULL; }
    IS(n, 10); r->Release(); r = NULL;
    IS(MFCreateSourceReaderFromURL(L"not.wmv", NULL, &r), MF_E_UNSUPPORTED_BYTESTREAM_TYPE); CHECK(!r); IS(MFCreateSourceReaderFromURL(L"nothing.mp4", NULL, &r), HRESULT_FROM_WIN32(ERROR_FILE_NOT_FOUND)); IS(MFCreateSourceReaderFromURL(L"gopher://x/y", NULL, &r), MF_E_UNSUPPORTED_SCHEME);
    wchar_t path[MAX_PATH], url[MAX_PATH + 20]; GetFullPathNameW(L"clip.mp4", MAX_PATH, path, NULL); wcscpy(url, L"file:///"); wcscat(url, path); for (wchar_t *p = url; *p; p++) if (*p == '\\') *p = '/'; TRY(MFCreateSourceReaderFromURL(url, NULL, &r)); if (r) r->Release();
    // Any stream: both kinds come, each in its order, and an end of each.
    r = open(L"clip.mp4"); OK(set(r, VIDEO, MFVideoFormat_NV12)); OK(set(r, SOUND, MFAudioFormat_PCM)); LONGLONG last[2] = { -1, -1 }; int count[2] = {}, ends = 0;
    for (int i = 0; i < 2000 && ends < 2; i++) { DWORD k = 9; OK(r->ReadSample(ANY, 0, &k, &flags, &at, &s)); if (k > 1) { fail("stream", __LINE__, k); return; } if (flags & MF_SOURCE_READERF_ENDOFSTREAM) ends++; else { CHECK(at > last[k]); last[k] = at; count[k]++; CHECK(llabs(last[0] - last[1]) < SECOND); s->Release(); } }
    IS(ends, 2); CHECK(count[0] == 90 || count[1] == 90); IS(r->Release(), 0);
}

struct Reads : Own<IMFSourceReaderCallback, &IID_IMFSourceReaderCallback> {
    HANDLE got = CreateEventW(NULL, FALSE, FALSE, NULL), flushed = CreateEventW(NULL, FALSE, FALSE, NULL); IMFSourceReader *reader = NULL; int pictures = 0, wrong = 0; bool again = true; LONGLONG last = -1; DWORD flags = 0, thread = 0;
    STDMETHODIMP OnReadSample(HRESULT r, DWORD, DWORD f, LONGLONG at, IMFSample *s) override {
        thread = GetCurrentThreadId(); if (FAILED(r)) wrong++; flags = f; last = at; if (s) pictures++;
        if (again && s) reader->ReadSample(VIDEO, 0, NULL, NULL, NULL, NULL); else SetEvent(got);
        return S_OK;
    }
    STDMETHODIMP OnFlush(DWORD) override { SetEvent(flushed); return S_OK; }
    STDMETHODIMP OnEvent(DWORD, IMFMediaEvent *) override { return S_OK; }
};
static void async() {
    Reads c; IMFAttributes *a; OK(MFCreateAttributes(&a, 1)); OK(a->SetUnknown(MF_SOURCE_READER_ASYNC_CALLBACK, &c)); IMFSourceReader *r = NULL; OK(MFCreateSourceReaderFromURL(L"clip.mp4", a, &r)); a->Release(); c.reader = r; OK(set(r, VIDEO, MFVideoFormat_NV12));
    DWORD flags; IMFSample *s; IS(r->ReadSample(VIDEO, 0, NULL, &flags, NULL, &s), E_INVALIDARG);
    OK(r->ReadSample(VIDEO, 0, NULL, NULL, NULL, NULL)); IS(WaitForSingleObject(c.got, 20000), 0); IS(c.pictures, 90); IS(c.wrong, 0); CHECK(c.flags & MF_SOURCE_READERF_ENDOFSTREAM); CHECK(c.thread != GetCurrentThreadId());
    c.again = false; PROPVARIANT v; v.vt = VT_I8; v.hVal.QuadPart = SECOND; OK(r->SetCurrentPosition(GUID_NULL, v)); OK(r->ReadSample(VIDEO, 0, NULL, NULL, NULL, NULL)); IS(WaitForSingleObject(c.got, 5000), 0); CHECK(c.last <= SECOND && c.last >= SECOND / 2);
    for (int i = 0; i < 20; i++) OK(r->ReadSample(VIDEO, 0, NULL, NULL, NULL, NULL)); OK(r->Flush(VIDEO)); IS(WaitForSingleObject(c.flushed, 5000), 0); int now = c.pictures; Sleep(200); IS(c.pictures, now);
    r->Release(); Sleep(200); IS(c.count, 1);
}

// A stream of the program's own.
struct Memory : Own<IStream, &IID_IStream> {
    std::vector<BYTE> data; size_t at = 0;
    Memory(const char *name) { FILE *f = fopen(name, "rb"); if (!f) exit(1); BYTE b[4096]; size_t n; while ((n = fread(b, 1, sizeof b, f))) data.insert(data.end(), b, b + n); fclose(f); }
    STDMETHODIMP Read(void *to, ULONG n, ULONG *got) override { n = (ULONG)std::min((size_t)n, data.size() - std::min(at, data.size())); memcpy(to, data.data() + at, n); at += n; if (got) *got = n; return S_OK; }
    STDMETHODIMP Write(const void *, ULONG, ULONG *) override { return E_FAIL; }
    STDMETHODIMP Seek(LARGE_INTEGER by, DWORD from, ULARGE_INTEGER *now) override { at = (size_t)((from == 0 ? 0 : from == 1 ? at : data.size()) + by.QuadPart); if (now) now->QuadPart = at; return S_OK; }
    STDMETHODIMP SetSize(ULARGE_INTEGER) override { return E_NOTIMPL; } STDMETHODIMP CopyTo(IStream *, ULARGE_INTEGER, ULARGE_INTEGER *, ULARGE_INTEGER *) override { return E_NOTIMPL; } STDMETHODIMP Commit(DWORD) override { return S_OK; } STDMETHODIMP Revert() override { return S_OK; }
    STDMETHODIMP LockRegion(ULARGE_INTEGER, ULARGE_INTEGER, DWORD) override { return E_NOTIMPL; } STDMETHODIMP UnlockRegion(ULARGE_INTEGER, ULARGE_INTEGER, DWORD) override { return E_NOTIMPL; } STDMETHODIMP Stat(STATSTG *s, DWORD) override { memset(s, 0, sizeof *s); s->cbSize.QuadPart = data.size(); return S_OK; } STDMETHODIMP Clone(IStream **) override { return E_NOTIMPL; }
};
struct Done : Own<IMFAsyncCallback, &IID_IMFAsyncCallback> {
    HANDLE done = CreateEventW(NULL, FALSE, FALSE, NULL); IMFAsyncResult *result = NULL; DWORD thread = 0, queue = 0; LONG calls = 0; LONGLONG when = 0;
    STDMETHODIMP GetParameters(DWORD *f, DWORD *q) override { if (!queue) return E_NOTIMPL; *f = 0; *q = queue; return S_OK; }
    STDMETHODIMP Invoke(IMFAsyncResult *r) override { if (result) result->Release(); result = r; r->AddRef(); thread = GetCurrentThreadId(); when = MFGetSystemTime(); InterlockedIncrement(&calls); SetEvent(done); return S_OK; }
    bool wait() { return WaitForSingleObject(done, 10000) == 0; }
    ~Done() { if (result) result->Release(); CloseHandle(done); }
};
static void streams() {
    IMFByteStream *b = NULL; Memory m("clip.mp4"); QWORD n = 0; DWORD f = 0; BYTE t[16]; ULONG got = 0; BOOL end = 0;
    { OK(MFCreateMFByteStreamOnStream(&m, &b)); OK(b->GetLength(&n)); CHECK(n == m.data.size()); OK(b->GetCapabilities(&f)); CHECK(f & MFBYTESTREAM_IS_READABLE && f & MFBYTESTREAM_IS_SEEKABLE); OK(b->Read(t, 16, &got)); IS(got, 16); CHECK(!memcmp(t + 4, "ftyp", 4)); }
    IMFSourceReader *r = NULL; OK(MFCreateSourceReaderFromByteStream(b, NULL, &r)); OK(set(r, VIDEO, MFVideoFormat_RGB32)); IMFSample *s = NULL; OK(r->ReadSample(VIDEO, 0, NULL, &f, NULL, &s)); if (s) { { Held h(s); CHECK(clip_picture(0, [&](int x, int y) { return rgb_at(h.p, 1280, x, y); })); } s->Release(); } r->Release(); IS(b->Release(), 0); IS(m.count, 1);
    // A file that is written, read by halves, and by a callback.
    DeleteFileW(L"new.bin"); IS(MFCreateFile(MF_ACCESSMODE_READ, MF_OPENMODE_FAIL_IF_NOT_EXIST, MF_FILEFLAGS_NONE, L"new.bin", &b), HRESULT_FROM_WIN32(ERROR_FILE_NOT_FOUND)); OK(MFCreateFile(MF_ACCESSMODE_READWRITE, MF_OPENMODE_FAIL_IF_EXIST, MF_FILEFLAGS_NONE, L"new.bin", &b));
    OK(b->Write((const BYTE *)"0123456789", 10, &got)); IS(got, 10); OK(b->Seek(msoBegin, 4, 0, &n)); CHECK(n == 4); OK(b->Read(t, 16, &got)); IS(got, 6); CHECK(!memcmp(t, "456789", 6)); OK(b->IsEndOfStream(&end)); CHECK(end);
    Done d; Counted c; OK(b->SetCurrentPosition(2)); memset(t, 0, 16); OK(b->BeginRead(t, 3, &d, &c)); CHECK(d.wait()); OK(b->EndRead(d.result, &got)); IS(got, 3); CHECK(!memcmp(t, "234", 3)); CHECK(d.result && d.result->GetStateNoAddRef() == &c); d.result->Release(); d.result = NULL; OK(b->Close()); b->Release(); IS(c.count, 1);
    OK(MFCreateFile(MF_ACCESSMODE_READ, MF_OPENMODE_FAIL_IF_NOT_EXIST, MF_FILEFLAGS_NONE, L"new.bin", &b)); OK(b->GetLength(&n)); CHECK(n == 10); CHECK(FAILED(b->Write(t, 1, &got))); b->Release(); DeleteFileW(L"new.bin");
}
// The headers leave its calling convention out.
static LONG ticks; static void CALLBACK tick(IUnknown *) { InterlockedIncrement(&ticks); }
static void platform() {
    { Done d; Counted o, c; IMFAsyncResult *r = NULL; OK(MFCreateAsyncResult(&o, &d, &c, &r)); OK(r->SetStatus(E_FAIL)); OK(MFInvokeCallback(r)); CHECK(d.wait()); CHECK(d.result == r); IS(r->GetStatus(), E_FAIL); CHECK(d.thread != GetCurrentThreadId()); IUnknown *u = NULL; OK(r->GetObject(&u)); CHECK(u == &o); u->Release(); OK(r->GetState(&u)); CHECK(u == &c); u->Release(); r->Release(); d.result->Release(); d.result = NULL; Sleep(50); IS(o.count, 1); IS(c.count, 1); IS(d.count, 1); }
    { Done d; DWORD q = 0; OK(MFAllocateWorkQueue(&q)); CHECK(q); DWORD first = 0; for (int i = 0; i < 20; i++) { OK(MFPutWorkItem(q, &d, NULL)); CHECK(d.wait()); if (!i) first = d.thread; IS(d.thread, first); } OK(MFUnlockWorkQueue(q)); CHECK(FAILED(MFPutWorkItem(q, &d, NULL))); OK(MFPutWorkItem(MFASYNC_CALLBACK_QUEUE_STANDARD, &d, NULL)); CHECK(d.wait()); IS(d.calls, 21); }
    { Done d; MFWORKITEM_KEY k = 0; LONGLONG from = MFGetSystemTime(); OK(MFScheduleWorkItem(&d, NULL, -150, &k)); CHECK(k); CHECK(d.wait()); NEAR((double)(d.when - from) / 10000, 160, 40); OK(MFScheduleWorkItem(&d, NULL, -200, &k)); OK(MFCancelWorkItem(k)); Sleep(350); IS(d.calls, 1); IS(MFCancelWorkItem(k), MF_E_NOT_FOUND);
      HANDLE e = CreateEventW(NULL, FALSE, FALSE, NULL); IMFAsyncResult *r; OK(MFCreateAsyncResult(NULL, &d, NULL, &r)); OK(MFPutWaitingWorkItem(e, 0, r, &k)); Sleep(100); IS(d.calls, 1); SetEvent(e); CHECK(d.wait()); r->Release(); CloseHandle(e); }
    { DWORD k = 0; OK(MFAddPeriodicCallback((MFPERIODICCALLBACK)tick, NULL, &k)); Sleep(300); OK(MFRemovePeriodicCallback(k)); Sleep(50); LONG n = ticks; CHECK(n > 10); Sleep(100); IS(ticks, n); }
    UINT32 size = 0; LONG stride = 0; OK(MFCalculateImageSize(MFVideoFormat_NV12, 640, 480, &size)); IS(size, 460800); OK(MFCalculateImageSize(MFVideoFormat_RGB24, 5, 3, &size)); IS(size, 48); OK(MFCalculateImageSize(MFVideoFormat_YUY2, 4, 3, &size)); IS(size, 24);
    OK(MFGetStrideForBitmapInfoHeader(MFVideoFormat_RGB32.Data1, 100, &stride)); IS(stride, -400); OK(MFGetStrideForBitmapInfoHeader(MFVideoFormat_NV12.Data1, 100, &stride)); IS(stride, 100); CHECK(FAILED(MFGetStrideForBitmapInfoHeader(1234567, 100, &stride))); DWORD plane = 0; OK(MFGetPlaneSize(MFVideoFormat_YV12.Data1, 640, 480, &plane)); IS(plane, 460800);
    BYTE a[12], b[8] = { 1, 2, 3, 4, 5, 6, 7, 8 }; memset(a, 0, 12); OK(MFCopyImage(a, 6, b, 4, 3, 2)); CHECK(!memcmp(a, "\1\2\3\0\0\0\5\6\7\0\0\0", 12)); UINT32 over, under; OK(MFAverageTimePerFrameToFrameRate(333667, &over, &under)); CHECK(over == 30000 && under == 1001);
    IMFVideoMediaType *v = NULL; GUID g; OK(MFCreateVideoMediaTypeFromSubtype(&MFVideoFormat_NV12, &v)); OK(v->GetGUID(MF_MT_SUBTYPE, &g)); CHECK(g == MFVideoFormat_NV12); OK(v->GetMajorType(&g)); CHECK(g == MFMediaType_Video); v->Release();
    VIDEOINFOHEADER h = {}; h.bmiHeader.biSize = sizeof h.bmiHeader; h.bmiHeader.biWidth = 320; h.bmiHeader.biHeight = 240; h.bmiHeader.biPlanes = 1; h.bmiHeader.biBitCount = 32; h.AvgTimePerFrame = 400000; IMFMediaType *t; OK(MFCreateMediaType(&t)); OK(MFInitMediaTypeFromVideoInfoHeader(t, &h, sizeof h, NULL)); OK(t->GetGUID(MF_MT_SUBTYPE, &g)); CHECK(g == MFVideoFormat_RGB32); OK(MFGetAttributeRatio(t, MF_MT_FRAME_RATE, &over, &under)); CHECK(over == 25 * under); t->Release();
    {   // To DirectShow's structures and back, and through a stream.
        IMFMediaType *a; OK(MFCreateMediaType(&a)); a->SetGUID(MF_MT_MAJOR_TYPE, MFMediaType_Video); a->SetGUID(MF_MT_SUBTYPE, MFVideoFormat_NV12); MFSetAttributeSize(a, MF_MT_FRAME_SIZE, 640, 480); MFSetAttributeRatio(a, MF_MT_FRAME_RATE, 25, 1); a->SetString(MF_MT_AM_FORMAT_TYPE, L"text"); a->SetBlob(MF_MT_USER_DATA, (const UINT8 *)"abc", 3);
        AM_MEDIA_TYPE m = {}; OK(MFInitAMMediaTypeFromMFMediaType(a, GUID_NULL, &m)); CHECK(m.formattype == FORMAT_VideoInfo && m.cbFormat == sizeof(VIDEOINFOHEADER) + 3 && m.pbFormat && !m.pUnk);
        if (m.pbFormat) { VIDEOINFOHEADER *v = (VIDEOINFOHEADER *)m.pbFormat; IS(v->bmiHeader.biWidth, 640); IS(v->bmiHeader.biHeight, 480); IS(v->bmiHeader.biBitCount, 12); IS(v->bmiHeader.biSizeImage, 460800); IS((LONG)v->AvgTimePerFrame, 400000); CHECK(!memcmp(v + 1, "abc", 3)); CoTaskMemFree(m.pbFormat); }
        AM_MEDIA_TYPE *p = NULL; OK(MFCreateAMMediaTypeFromMFMediaType(a, FORMAT_VideoInfo2, &p)); if (p) { VIDEOINFOHEADER2 *v = (VIDEOINFOHEADER2 *)p->pbFormat; IS(v->dwPictAspectRatioX, 4); IS(v->dwPictAspectRatioY, 3); CoTaskMemFree(p->pbFormat); CoTaskMemFree(p); }
        IS(MFInitAMMediaTypeFromMFMediaType(a, FORMAT_WaveFormatEx, &m), MF_E_INVALIDMEDIATYPE);
        IStream *s; OK(CreateStreamOnHGlobal(NULL, TRUE, &s)); OK(MFSerializeAttributesToStream(a, 0, s)); LARGE_INTEGER start = {}; OK(s->Seek(start, STREAM_SEEK_SET, NULL)); IMFMediaType *b; OK(MFCreateMediaType(&b)); OK(MFDeserializeAttributesFromStream(b, 0, s)); BOOL same = FALSE; OK(a->Compare(b, MF_ATTRIBUTES_MATCH_ALL_ITEMS, &same)); CHECK(same); s->Release(); b->Release(); a->Release();
        WAVEFORMATEX w = { WAVE_FORMAT_PCM, 2, 48000, 192000, 4, 16, 0 }; OK(MFCreateMediaType(&a)); OK(MFInitMediaTypeFromWaveFormatEx(a, &w, sizeof w)); memset(&m, 0, sizeof m); OK(MFInitAMMediaTypeFromMFMediaType(a, GUID_NULL, &m)); CHECK(m.formattype == FORMAT_WaveFormatEx && m.cbFormat == sizeof w && m.pbFormat && !memcmp(m.pbFormat, &w, sizeof w)); CoTaskMemFree(m.pbFormat); a->Release();
    }
}

struct Event { MediaEventType type; HRESULT status; IUnknown *object; };
static Event next(IMFMediaEventGenerator *g) { IMFMediaEvent *e = NULL; Event v = { MEUnknown, E_FAIL, NULL }; if (FAILED(g->GetEvent(0, &e))) return v; e->GetType(&v.type); e->GetStatus(&v.status); PROPVARIANT p; PropVariantInit(&p); e->GetValue(&p); if (p.vt == VT_UNKNOWN && p.punkVal) { v.object = p.punkVal; v.object->AddRef(); } PropVariantClear(&p); e->Release(); return v; }
static void sources() {
    // The source as the resolver gives it, used without asking for its interface first, as Unity does: it is the same object. This comes
    // before anything that asks.
    { IMFSourceResolver *x; OK(MFCreateSourceResolver(&x)); MF_OBJECT_TYPE k = MF_OBJECT_INVALID; IUnknown *u = NULL; OK(x->CreateObjectFromURL(L"clip.mp4", MF_RESOLUTION_MEDIASOURCE, NULL, &k, &u)); x->Release();
      IMFMediaSource *m = (IMFMediaSource *)u; DWORD is = 0; OK(m->GetCharacteristics(&is)); CHECK(is & MFMEDIASOURCE_CAN_SEEK); OK(m->Shutdown()); IS(m->GetCharacteristics(&is), MF_E_SHUTDOWN); m->Release(); }
    IMFSourceResolver *x; OK(MFCreateSourceResolver(&x)); MF_OBJECT_TYPE k = MF_OBJECT_INVALID; IUnknown *u = NULL; OK(x->CreateObjectFromURL(L"clip.mp4", MF_RESOLUTION_MEDIASOURCE, NULL, &k, &u)); IS(k, MF_OBJECT_MEDIASOURCE); IMFMediaSource *m = NULL; OK(u->QueryInterface(IID_PPV_ARGS(&m))); u->Release();
    Done d; OK(x->BeginCreateObjectFromURL(L"tone.wav", MF_RESOLUTION_MEDIASOURCE, NULL, NULL, &d, NULL)); CHECK(d.wait()); OK(x->EndCreateObjectFromURL(d.result, &k, &u)); IS(k, MF_OBJECT_MEDIASOURCE); IMFMediaSource *w = NULL; OK(u->QueryInterface(IID_PPV_ARGS(&w))); u->Release(); OK(w->Shutdown()); w->Release();
    IS(x->CreateObjectFromURL(L"not.wmv", MF_RESOLUTION_MEDIASOURCE, NULL, &k, &u), MF_E_UNSUPPORTED_BYTESTREAM_TYPE); x->Release();
    IMFPresentationDescriptor *p; OK(m->CreatePresentationDescriptor(&p)); DWORD n = 0; OK(p->GetStreamDescriptorCount(&n)); IS(n, 2); UINT64 length = 0; OK(p->GetUINT64(MF_PD_DURATION, &length)); NEAR((double)length / SECOND, 3, 0.05);
    for (DWORD i = 0; i < n; i++) { BOOL on; IMFStreamDescriptor *s; IMFMediaTypeHandler *h; GUID g; OK(p->GetStreamDescriptorByIndex(i, &on, &s)); OK(s->GetMediaTypeHandler(&h)); OK(h->GetMajorType(&g)); if (g == MFMediaType_Audio) p->DeselectStream(i); h->Release(); s->Release(); }
    PROPVARIANT v; PropVariantInit(&v); OK(m->Start(p, NULL, &v)); Event e = next(m); IS(e.type, MENewStream); IMFMediaStream *s = NULL; if (e.object) { OK(e.object->QueryInterface(IID_PPV_ARGS(&s))); e.object->Release(); } e = next(m); IS(e.type, MESourceStarted); if (!s) return; e = next(s); IS(e.type, MEStreamStarted);
    Counted token; int samples = 0; for (;;) { HRESULT r = s->RequestSample(&token); if (FAILED(r)) { fail("RequestSample", __LINE__, r); break; } e = next(s); if (e.type != MEMediaSample) break; IMFSample *q = NULL; e.object->QueryInterface(IID_PPV_ARGS(&q)); IUnknown *t = NULL; OK(q->GetUnknown(MFSampleExtension_Token, IID_IUnknown, (void **)&t)); CHECK(t == &token); t->Release(); q->Release(); e.object->Release(); samples++; }
    IS(e.type, MEEndOfStream); IS(samples, 90); e = next(m); IS(e.type, MEEndOfPresentation); IS(s->RequestSample(NULL), MF_E_END_OF_STREAM); v.vt = VT_I8; v.hVal.QuadPart = SECOND; OK(m->Start(p, NULL, &v)); e = next(m); IS(e.type, MEUpdatedStream); if (e.object) e.object->Release(); e = next(m); IS(e.type, MESourceSeeked); e = next(s); IS(e.type, MEStreamSeeked);
    OK(m->Pause()); e = next(m); IS(e.type, MESourcePaused); OK(m->Stop()); e = next(m); IS(e.type, MESourceStopped); OK(m->Shutdown()); IS(m->CreatePresentationDescriptor(&p), MF_E_SHUTDOWN); s->Release(); m->Release(); IS(token.count, 1);
}

// A decoder fed with the file's own packets, by the documented order of calls.
static int decode(IMFTransform *m, const wchar_t *file, DWORD stream, REFGUID out, std::vector<BYTE> *all, bool check) {
    IMFSourceReader *r = open(file); IMFMediaType *t; int n = 0, changes = 0; TRY(r->GetNativeMediaType(stream, 0, &t)); TRY(r->SetStreamSelection(ANY, FALSE)); TRY(r->SetStreamSelection(stream, TRUE));
    IMFMediaType *o = NULL; IS(m->GetOutputAvailableType(0, 0, &o), MF_E_TRANSFORM_TYPE_NOT_SET); IS(m->SetInputType(0, t, MFT_SET_TYPE_TEST_ONLY), S_OK); TRY(m->SetInputType(0, t, 0)); t->Release();
    auto choose = [&] { GUID g; for (DWORD i = 0; SUCCEEDED(m->GetOutputAvailableType(0, i, &o)); i++) { o->GetGUID(MF_MT_SUBTYPE, &g); if (g == out) { TRY(m->SetOutputType(0, o, 0)); o->Release(); return; } o->Release(); } fail("no such output", __LINE__, 0); };
    choose(); TRY(m->ProcessMessage(MFT_MESSAGE_NOTIFY_BEGIN_STREAMING, 0));
    auto take = [&] {
        for (;;) {
            MFT_OUTPUT_STREAM_INFO i = {}; TRY(m->GetOutputStreamInfo(0, &i)); CHECK(i.cbSize); IMFSample *s; IMFMediaBuffer *b; MFCreateSample(&s); MFCreateMemoryBuffer(i.cbSize, &b); s->AddBuffer(b); b->Release();
            MFT_OUTPUT_DATA_BUFFER d = { 0, s, 0, NULL }; DWORD status; HRESULT e = m->ProcessOutput(0, 1, &d, &status);
            if (e == MF_E_TRANSFORM_STREAM_CHANGE) { s->Release(); if (changes++) { fail("changes again", __LINE__, 0); return; } choose(); continue; }
            if (e != S_OK) { IS(e, MF_E_TRANSFORM_NEED_MORE_INPUT); s->Release(); return; }
            { Held h(s); LONGLONG at = -1; TRY(s->GetSampleTime(&at)); if (check) { NEAR((double)at, n * SECOND / 30.0, 200); CHECK(clip_picture(n, [&](int x, int y) { return nv12_at(h.p, 320, 240, x, y); })); } if (all) all->insert(all->end(), h.p, h.p + h.n); } n++; s->Release(); if (failures > 8) return;
        }
    };
    for (;;) { DWORD f; IMFSample *s = NULL; TRY(r->ReadSample(stream, 0, NULL, &f, NULL, &s)); if (!s) break; HRESULT e = m->ProcessInput(0, s, 0); if (e == MF_E_NOTACCEPTING) { take(); e = m->ProcessInput(0, s, 0); } if (FAILED(e)) fail("ProcessInput", __LINE__, e); s->Release(); take(); if (failures > 8) break; }
    TRY(m->ProcessMessage(MFT_MESSAGE_COMMAND_DRAIN, 0)); take(); r->Release(); return n;
}
static IMFTransform *transform(REFCLSID id) { IMFTransform *m = NULL; TRY(CoCreateInstance(id, NULL, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&m))); if (!m) exit(1); return m; }
static IMFTransform *found(REFGUID category, REFGUID major, REFGUID sub) {
    MFT_REGISTER_TYPE_INFO in = { major, sub }; IMFActivate **a = NULL; UINT32 n = 0; IMFTransform *m = NULL; TRY(MFTEnumEx(category, MFT_ENUM_FLAG_SYNCMFT | MFT_ENUM_FLAG_SORTANDFILTER, &in, NULL, &a, &n)); CHECK(n >= 1); if (!n) exit(1);
    wchar_t *name = NULL; UINT32 l; TRY(a[0]->GetAllocatedString(MFT_FRIENDLY_NAME_Attribute, &name, &l)); printf("  %ls\n", name); CoTaskMemFree(name); TRY(a[0]->ActivateObject(IID_PPV_ARGS(&m))); for (UINT32 i = 0; i < n; i++) a[i]->Release(); CoTaskMemFree(a); return m;
}
static void decoders() {
    IMFTransform *m = transform(CLSID_MSH264DecoderMFT); IS(decode(m, L"clip.mp4", VIDEO, MFVideoFormat_NV12, NULL, true), 90); IS(m->Release(), 0);
    m = found(MFT_CATEGORY_VIDEO_DECODER, MFMediaType_Video, MFVideoFormat_HEVC); IS(decode(m, L"hevc.mp4", VIDEO, MFVideoFormat_NV12, NULL, true), 90); m->Release();
    std::vector<BYTE> s; auto floats = [&] { return std::vector<float>((float *)s.data(), (float *)(s.data() + s.size())); };
    m = transform(CLSID_MSAACDecMFT); decode(m, L"clip.mp4", SOUND, MFAudioFormat_Float, &s, false); check_tones(floats(), 48000, 3, 0.07); m->Release(); s.clear();
    m = found(MFT_CATEGORY_AUDIO_DECODER, MFMediaType_Audio, MFAudioFormat_MP3); decode(m, L"tone.mp3", SOUND, MFAudioFormat_Float, &s, false); auto f = floats(); NEAR(f.size() / 44100.0, 2.01, 0.06); if (f.size() > 40000) CHECK(around_1000(f.data() + 20000) > 0.01); m->Release();
    MFT_REGISTER_TYPE_INFO in = { MFMediaType_Video, MFVideoFormat_WMV3 }; IMFActivate **a; UINT32 n = 9; IS(MFTEnumEx(MFT_CATEGORY_VIDEO_DECODER, MFT_ENUM_FLAG_ALL, &in, NULL, &a, &n), S_OK); IS(n, 0); CLSID *ids = NULL; in.guidSubtype = MFVideoFormat_H264; OK(MFTEnum(MFT_CATEGORY_VIDEO_DECODER, 0, &in, NULL, NULL, &ids, &n)); CHECK(n == 1 && ids && ids[0] == CLSID_MSH264DecoderMFT); CoTaskMemFree(ids);
}
static HRESULT through(IMFTransform *m, const void *data, DWORD size, std::vector<BYTE> &out, LONGLONG at) {
    IMFSample *s; IMFMediaBuffer *b; BYTE *p; MFCreateSample(&s); MFCreateMemoryBuffer(size, &b); b->Lock(&p, NULL, NULL); memcpy(p, data, size); b->Unlock(); b->SetCurrentLength(size); s->AddBuffer(b); b->Release(); s->SetSampleTime(at); HRESULT e = m->ProcessInput(0, s, 0); s->Release(); if (FAILED(e)) return e;
    MFT_OUTPUT_STREAM_INFO i; m->GetOutputStreamInfo(0, &i); DWORD room = std::max<DWORD>(i.cbSize, 65536);
    for (;;) { MFCreateSample(&s); MFCreateMemoryBuffer(room, &b); s->AddBuffer(b); b->Release(); MFT_OUTPUT_DATA_BUFFER d = { 0, s, 0, NULL }; DWORD status; e = m->ProcessOutput(0, 1, &d, &status); if (e != S_OK) { s->Release(); return e == MF_E_TRANSFORM_NEED_MORE_INPUT ? S_OK : e; } { Held h(s); out.insert(out.end(), h.p, h.p + h.n); } s->Release(); }
}
static void converters() {
    // RGB32 with the last line first, as a DIB, to NV12, and back to twice the size.
    std::vector<BYTE> rgb(64 * 32 * 4), out; for (int y = 0; y < 32; y++) for (int x = 0; x < 64; x++) { BYTE *p = &rgb[(31 - y) * 256 + x * 4]; bool top = y < 16; p[0] = top ? 0 : 255; p[1] = 0; p[2] = top ? 255 : 0; p[3] = 255; }
    auto sized = [](REFGUID sub, int w, int h) { IMFMediaType *t = type_of(MFMediaType_Video, sub); MFSetAttributeSize(t, MF_MT_FRAME_SIZE, w, h); return t; };
    IMFTransform *m = transform(CLSID_CColorConvertDMO); IMFMediaType *a = sized(MFVideoFormat_RGB32, 64, 32), *b = sized(MFVideoFormat_NV12, 64, 32), *c = sized(MFVideoFormat_NV12, 32, 32); OK(m->SetInputType(0, a, 0)); IS(m->SetOutputType(0, c, 0), MF_E_INVALIDMEDIATYPE); OK(m->SetOutputType(0, b, 0));
    OK(through(m, rgb.data(), (DWORD)rgb.size(), out, 77)); IS(out.size(), 64 * 32 * 3 / 2); if (out.size() == 3072) { CHECK(is_color(nv12_at(out.data(), 64, 32, 10, 5), 255, 0, 0)); CHECK(is_color(nv12_at(out.data(), 64, 32, 10, 25), 0, 0, 255)); } m->Release();
    m = transform(CLSID_VideoProcessorMFT); IMFMediaType *d = sized(MFVideoFormat_RGB32, 128, 64); d->SetUINT32(MF_MT_DEFAULT_STRIDE, 512); std::vector<BYTE> big; OK(m->SetInputType(0, b, 0)); OK(m->SetOutputType(0, d, 0)); OK(through(m, out.data(), (DWORD)out.size(), big, 0)); IS(big.size(), 128 * 64 * 4); if (big.size() == 32768) { CHECK(is_color(rgb_at(big.data(), 512, 30, 10), 255, 0, 0)); CHECK(is_color(rgb_at(big.data(), 512, 30, 55), 0, 0, 255)); } m->Release(); for (auto *t : { a, b, c, d }) t->Release();
    // A second of 1000 Hz at 44100 as 16 bits, to 48000 as float.
    std::vector<short> pcm(88200); for (int i = 0; i < 44100; i++) pcm[2 * i] = pcm[2 * i + 1] = (short)lrint(32767 * 0.5 * sin(2 * 3.14159265358979 * 1000 * i / 44100)); m = transform(CLSID_AudioResamplerMediaObject);
    auto wave = [](REFGUID sub, UINT rate, UINT bits) { IMFMediaType *t = type_of(MFMediaType_Audio, sub); t->SetUINT32(MF_MT_AUDIO_NUM_CHANNELS, 2); t->SetUINT32(MF_MT_AUDIO_SAMPLES_PER_SECOND, rate); t->SetUINT32(MF_MT_AUDIO_BITS_PER_SAMPLE, bits); t->SetUINT32(MF_MT_AUDIO_BLOCK_ALIGNMENT, bits / 4); t->SetUINT32(MF_MT_AUDIO_AVG_BYTES_PER_SECOND, rate * bits / 4); return t; };
    a = wave(MFAudioFormat_PCM, 44100, 16); b = wave(MFAudioFormat_Float, 48000, 32); OK(m->SetInputType(0, a, 0)); OK(m->SetOutputType(0, b, 0)); IWMResamplerProps_ *q = NULL; const GUID props = { 0xE7E9984F, 0xF09F, 0x4DA4, { 0x90, 0x3F, 0x6E, 0x2E, 0x0E, 0xFE, 0x56, 0xB5 } }; OK(m->QueryInterface(props, (void **)&q)); OK(q->SetHalfFilterLength(60)); q->Release(); out.clear(); OK(through(m, pcm.data(), 176400, out, 0)); NEAR(out.size() / 8.0, 48000, 50); if (out.size() > 200000) NEAR(strength((float *)out.data(), 24000, 2, 1, 48000, 1000), 0.5, 0.01); a->Release(); b->Release(); m->Release();
}
static void registered() {
    // One of the program's own, which only it sees.
    struct Maker : Own<IClassFactory, &IID_IClassFactory> { int made = 0; STDMETHODIMP CreateInstance(IUnknown *, REFIID, void **to) override { made++; *to = NULL; return E_OUTOFMEMORY; } STDMETHODIMP LockServer(BOOL) override { return S_OK; } } f;
    MFT_REGISTER_TYPE_INFO in = { MFMediaType_Video, MFVideoFormat_WMV3 }, out = { MFMediaType_Video, MFVideoFormat_NV12 }; OK(MFTRegisterLocal(&f, MFT_CATEGORY_VIDEO_DECODER, L"Mine", 0, 1, &in, 1, &out)); IMFActivate **a = NULL; UINT32 n = 0; OK(MFTEnumEx(MFT_CATEGORY_VIDEO_DECODER, MFT_ENUM_FLAG_ALL, &in, NULL, &a, &n)); IS(n, 1);
    if (n) { wchar_t t[20]; OK(a[0]->GetString(MFT_FRIENDLY_NAME_Attribute, t, 20, NULL)); CHECK(!wcscmp(t, L"Mine")); void *p; IS(a[0]->ActivateObject(IID_IMFTransform, &p), E_OUTOFMEMORY); IS(f.made, 1); a[0]->Release(); CoTaskMemFree(a); } 
    // For one adapter only those of the hardware can be asked for.
    typedef HRESULT (WINAPI *Enum2)(GUID, UINT32, const MFT_REGISTER_TYPE_INFO *, const MFT_REGISTER_TYPE_INFO *, IMFAttributes *, IMFActivate ***, UINT32 *); Enum2 enum2 = (Enum2)GetProcAddress(GetModuleHandleW(L"mfplat.dll"), "MFTEnum2"); CHECK(enum2); if (!enum2) return;
    static const GUID adapter = { 0x1D39518C, 0xE220, 0x4DA8, { 0xA0, 0x7F, 0xBA, 0x17, 0x25, 0x52, 0xD6, 0xB1 } }; LUID luid = { 1, 0 }; IMFAttributes *w; OK(MFCreateAttributes(&w, 1)); n = 9; OK(enum2(MFT_CATEGORY_VIDEO_DECODER, MFT_ENUM_FLAG_ALL, &in, NULL, w, &a, &n)); IS(n, 1); if (n) { a[0]->Release(); CoTaskMemFree(a); }
    OK(w->SetBlob(adapter, (BYTE *)&luid, sizeof luid)); IS(enum2(MFT_CATEGORY_VIDEO_DECODER, MFT_ENUM_FLAG_SYNCMFT, &in, NULL, w, &a, &n), E_INVALIDARG); OK(enum2(MFT_CATEGORY_VIDEO_DECODER, MFT_ENUM_FLAG_HARDWARE, &in, NULL, w, &a, &n)); IS(n, 0); w->Release();
    OK(MFTUnregisterLocal(&f)); OK(MFTEnumEx(MFT_CATEGORY_VIDEO_DECODER, MFT_ENUM_FLAG_ALL, &in, NULL, &a, &n)); IS(n, 0); IS(f.count, 1);
}

int main(int count, char **args) {
    const struct { const char *name; void (*what)(); } parts[] = { { "reader", reader }, { "hevc", hevc }, { "sound", sound }, { "files", files }, { "async", async }, { "streams", streams }, { "platform", platform }, { "sources", sources }, { "decoders", decoders }, { "converters", converters }, { "registered", registered }, { "write", write_part },
        { "session", session_part }, { "grab", grab_part }, { "sink", sink_part }, { "engine", engine_part }, { "texture", texture_part }, { "play", play_part },
        { "graph", graph_part }, { "windowless", windowless_part }, { "grabber", grabber_part }, { "capture", capture_part }, { "dxcore", dxcore_part }, { "custom", custom_part }, { "devices", devices_part }, { "show-sound", show_sound_part }, { "moved-sound", moved_sound_part }, { "play-sound", play_sound_part },
    };
    CoInitializeEx(NULL, COINIT_MULTITHREADED); IS(MFStartup(MF_VERSION, MFSTARTUP_FULL), S_OK);
    for (auto &p : parts) if (count > 1 && !strcmp(args[1], p.name)) { p.what(); printf("%s: done, %d failed\n", p.name, failures); fflush(stdout); return failures != 0; }
    printf("no such part\n"); return 2;
}
