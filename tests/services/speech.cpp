// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// SAPI: the voices, speech into streams with its events, the markup, files, the sound device (which is silent here), engines of
// the program's own, and what scripts do.
#include "check.h"
#include <sapi.h>
#include <mmsystem.h>
#include <algorithm>
#include <cmath>
#include <vector>
DEFINE_GUID(id_voice, 0x96749377, 0x3391, 0x11D2, 0x9E, 0xE3, 0x00, 0xC0, 0x4F, 0x79, 0x73, 0x96);
DEFINE_GUID(id_category, 0xA910187F, 0x0C7A, 0x45AC, 0x92, 0xCC, 0x59, 0xED, 0xAF, 0xB7, 0x7B, 0x53);
DEFINE_GUID(id_token, 0xEF411752, 0x3736, 0x4CB4, 0x9C, 0x8C, 0x8E, 0xF4, 0xCC, 0xB5, 0x8E, 0xFE);
DEFINE_GUID(id_stream, 0x715D9C59, 0x4442, 0x11D2, 0x96, 0x05, 0x00, 0xC0, 0x4F, 0x8E, 0xE6, 0x28);
DEFINE_GUID(id_audio, 0xA8C680EB, 0x3D32, 0x11D2, 0x9E, 0xE7, 0x00, 0xC0, 0x4F, 0x79, 0x73, 0x96);
DEFINE_GUID(id_shared, 0x3BEE4890, 0x4FE9, 0x4A37, 0x8C, 0x1E, 0x5E, 0x7E, 0x12, 0x79, 0x1C, 0x1F);
DEFINE_GUID(id_wave, 0xC31ADBAE, 0x527F, 0x4FF5, 0xA2, 0x30, 0xF6, 0x2B, 0xB6, 0x1F, 0xF7, 0x0C);
DEFINE_GUID(id_own, 0x4D535450, 0x7465, 0x7374, 0x80, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x77);
DEFINE_GUID(id_events, 0xA372ACD1, 0x3BEF, 0x4BBD, 0x8F, 0xFB, 0xCB, 0x3E, 0x2B, 0x41, 0x6A, 0xF8);
// The engines' side of SAPI, sapiddk.h, which mingw-w64 doesn't have: from Microsoft's documentation of each structure and interface.
enum { SPVES_CONTINUE = 0, SPVES_ABORT = 1, SPVES_SKIP = 2 };
struct SPVTEXTFRAG_ { SPVTEXTFRAG_ *pNext; SPVSTATE State; LPCWSTR pTextStart; ULONG ulTextLen, ulTextSrcOffset; };
struct ISpTTSEngineSite_ : ISpEventSink {
    virtual DWORD STDMETHODCALLTYPE GetActions() = 0;
    virtual HRESULT STDMETHODCALLTYPE Write(const void *data, ULONG size, ULONG *written) = 0;
    virtual HRESULT STDMETHODCALLTYPE GetRate(long *rate) = 0;
    virtual HRESULT STDMETHODCALLTYPE GetVolume(USHORT *volume) = 0;
    virtual HRESULT STDMETHODCALLTYPE GetSkipInfo(int *type, long *count) = 0;
    virtual HRESULT STDMETHODCALLTYPE CompleteSkip(long skipped) = 0;
};
struct ISpTTSEngine_ : IUnknown {
    virtual HRESULT STDMETHODCALLTYPE Speak(DWORD flags, REFGUID id, const WAVEFORMATEX *wave, const SPVTEXTFRAG_ *fragments, ISpTTSEngineSite_ *site) = 0;
    virtual HRESULT STDMETHODCALLTYPE GetOutputFormat(const GUID *wanted_id, const WAVEFORMATEX *wanted, GUID *id, WAVEFORMATEX **wave) = 0;
};
__CRT_UUID_DECL(ISpTTSEngineSite_, 0x9880499B, 0xCCE9, 0x11D2, 0xB5, 0x03, 0x00, 0xC0, 0x4F, 0x79, 0x73, 0x96)
__CRT_UUID_DECL(ISpTTSEngine_, 0xA74D7C8E, 0x4CC5, 0x4F2F, 0xA6, 0xEB, 0x80, 0x4D, 0xEE, 0x18, 0x50, 0x0E)
template <class T> static T *make(REFCLSID c, const char *what) { T *t = nullptr; ok(CoCreateInstance(c, nullptr, CLSCTX_ALL, __uuidof(T), reinterpret_cast<void **>(&t)), what); return t; }
template <class T> static T *as(IUnknown *o, const char *what) { T *t = nullptr; ok(o->QueryInterface(__uuidof(T), reinterpret_cast<void **>(&t)), what); return t; }
static const wchar_t *VOICES = L"HKEY_LOCAL_MACHINE\\SOFTWARE\\Microsoft\\Speech\\Voices";
static const ULONGLONG CHECKED = 1ull << 30 | 1ull << 33, ALL = CHECKED | 0x3FE;

static WAVEFORMATEX pcm(DWORD rate, WORD channels, WORD bits) { WAVEFORMATEX w = { WAVE_FORMAT_PCM, channels, rate, rate * channels * bits / 8, WORD(channels * bits / 8), bits, 0 }; return w; }
// Speech into memory: 16 bits, mono.
struct Heard { std::vector<short> samples; std::vector<SPEVENT> events; double seconds = 0; int peak = 0; HRESULT r = E_FAIL; };
static Heard hear(ISpVoice *v, const wchar_t *text, DWORD flags = 0, DWORD rate = 16000) {
    Heard h;
    IStream *memory = nullptr;
    CreateStreamOnHGlobal(nullptr, TRUE, &memory);
    ISpStream *s = make<ISpStream>(id_stream, "SpStream");
    if (!s) return h;
    WAVEFORMATEX w = pcm(rate, 1, 16);
    ok(s->SetBaseStream(memory, id_wave, &w), "SetBaseStream");
    ok(v->SetOutput(s, FALSE), "SetOutput");
    v->SetInterest(ALL, ALL);
    SPEVENT e = {};
    ULONG n = 0;
    while (v->GetEvents(1, &e, &n) == S_OK && n) {}
    ULONG number = 0;
    h.r = v->Speak(text, flags, &number);
    if (h.r == S_OK) check(number > 0, "a stream's number");
    while (v->GetEvents(1, &e, &n) == S_OK && n) h.events.push_back(e);
    LARGE_INTEGER zero = {};
    ULARGE_INTEGER size = {};
    memory->Seek(zero, STREAM_SEEK_END, &size); memory->Seek(zero, STREAM_SEEK_SET, nullptr);
    h.samples.resize(size_t(size.QuadPart / 2));
    if (!h.samples.empty()) memory->Read(h.samples.data(), ULONG(h.samples.size() * 2), &n);
    for (short x : h.samples) h.peak = std::max<int>(h.peak, abs(x));
    h.seconds = double(h.samples.size()) / rate;
    v->SetOutput(nullptr, TRUE);
    s->Release(); memory->Release();
    return h;
}
static void drop(Heard &h) { for (auto &e : h.events) if (e.elParamType == 4) CoTaskMemFree(reinterpret_cast<void *>(e.lParam)); else if (e.elParamType == 1 && e.lParam) reinterpret_cast<IUnknown *>(e.lParam)->Release(); }

static void tokens(ISpVoice *v) {
    ISpObjectTokenCategory *c = make<ISpObjectTokenCategory>(id_category, "SpObjectTokenCategory");
    if (!c) return;
    ok(c->SetId(VOICES, FALSE), "SetId of the voices");
    is(c->SetId(VOICES, FALSE), HRESULT(0x80045002), "SetId once more");
    IEnumSpObjectTokens *all = nullptr, *english = nullptr;
    ULONG count = 0;
    if (ok(c->EnumTokens(nullptr, nullptr, &all), "EnumTokens")) {
        ok(all->GetCount(&count), "GetCount"); check(count > 0, "there are voices");
        // As the registry has them.
        HKEY k = nullptr;
        DWORD keys = 0;
        number(RegOpenKeyExW(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Microsoft\\Speech\\Voices\\Tokens", 0, KEY_READ, &k), 0, "the registry's key"); RegQueryInfoKeyW(k, nullptr, nullptr, nullptr, &keys, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr); RegCloseKey(k);
        number(keys, count, "as many in the registry");
        ISpObjectToken *t = nullptr, *mine = nullptr;
        ULONG got = 0;
        is(all->Next(1, &t, &got), S_OK, "Next");
        if (t) {
            LPWSTR id = nullptr, name = nullptr, language = nullptr, best = nullptr, now = nullptr;
            ISpDataKey *a = nullptr;
            ok(t->GetId(&id), "GetId"); check(id && !_wcsnicmp(id, VOICES, wcslen(VOICES)), "an id in the category");
            ok(c->GetDefaultTokenId(&best), "GetDefaultTokenId"); text(id, best, "the default comes first");
            ok(t->GetStringValue(nullptr, &name), "its description"); check(name && *name, "it says something"); CoTaskMemFree(name); name = nullptr;
            if (ok(t->OpenKey(L"Attributes", &a), "Attributes")) { ok(a->GetStringValue(L"Name", &name), "Name"); ok(a->GetStringValue(L"Language", &language), "Language"); check(language && wcstoul(language, nullptr, 16) > 0, "a language's number"); is(a->GetStringValue(L"Nothing", &now), HRESULT(0x8004503A), "no such attribute"); a->Release(); }
            BOOL fits = FALSE;
            std::wstring q = std::wstring(L"Name=") + (name ? name : L"") + L";Vendor";
            ok(t->MatchesAttributes(q.c_str(), &fits), "MatchesAttributes"); check(fits, "its own name"); ok(t->MatchesAttributes(L"Name=Nobody", &fits), "MatchesAttributes"); check(!fits, "another name");
            // The same one by its id.
            ISpObjectToken *again = make<ISpObjectToken>(id_token, "SpObjectToken");
            if (again) { ok(again->SetId(nullptr, id, FALSE), "SetId"); ISpObjectTokenCategory *of = nullptr; if (ok(again->GetCategory(&of), "GetCategory")) { LPWSTR x = nullptr; of->GetId(&x); text(x, VOICES, "its category"); CoTaskMemFree(x); of->Release(); } ok(v->SetVoice(again), "SetVoice"); again->Release(); }
            if (ok(v->GetVoice(&mine), "GetVoice")) { mine->GetId(&now); text(now, id, "the voice that was set"); mine->Release(); }
            for (auto x : { id, name, language, best, now }) CoTaskMemFree(x);
            t->Release();
        }
        is(all->Item(count, &t), HRESULT(0x80045039), "Item past the end");
        all->Release();
    }
    if (ok(c->EnumTokens(L"Language=409", nullptr, &english), "EnumTokens with an attribute")) { ULONG n = 0; english->GetCount(&n); printf("  %lu voices of %lu speak American English\n", n, count); check(n > 0 && n < count, "fewer of them"); english->Release(); }
    c->Release();
}
static void speaking(ISpVoice *v) {
    const wchar_t *said = L"Hello world, this is speech. And another sentence.";
    Heard h = hear(v, said);
    is(h.r, S_OK, "Speak");
    check(h.seconds > 1.5 && h.seconds < 8, "its length"); check(h.peak > 1000, "it is heard");
    printf("  %.2f seconds, peak %d, %d events\n", h.seconds, h.peak, int(h.events.size()));
    std::vector<std::wstring> words, sentences;
    int starts = 0, ends = 0, voices = 0;
    bool ordered = true, inside = true;
    ULONGLONG last = 0;
    for (auto &e : h.events) {
        std::wstring part = e.eEventId == 5 || e.eEventId == 7 ? std::wstring(said).substr(size_t(e.lParam), size_t(e.wParam)) : L"";
        if (e.eEventId == 5) words.push_back(part); else if (e.eEventId == 7) sentences.push_back(part); else if (e.eEventId == 1) starts++; else if (e.eEventId == 2) ends++; else if (e.eEventId == 3) { voices++; check(e.elParamType == 1 && e.lParam, "the voice's token"); }
        ordered &= e.ullAudioStreamOffset >= last; last = e.ullAudioStreamOffset; inside &= last <= h.samples.size() * 2;
    }
    number(starts, 1, "a start"); number(ends, 1, "an end"); number(voices, 1, "a voice"); check(ordered, "in order"); check(inside, "within the sound");
    number(sentences.size(), 2, "two sentences"); number(words.size(), 8, "eight words");
    if (words.size() == 8) { text(words[0].c_str(), L"Hello", "the first word"); text(words[3].c_str(), L"is", "the fourth"); text(words[7].substr(0, 8).c_str(), L"sentence", "the last"); }
    check(!h.events.empty() && h.events.back().eEventId == 2 && h.events.back().ullAudioStreamOffset == h.samples.size() * 2, "the end is where the sound ends");
    drop(h);
    // Faster, slower, silent, and another format.
    v->SetRate(5); Heard fast = hear(v, said); v->SetRate(-5); Heard slow = hear(v, said); v->SetRate(0);
    check(fast.seconds < h.seconds * 0.75 && slow.seconds > h.seconds * 1.2, "the rate"); drop(fast); drop(slow);
    v->SetVolume(0); Heard silent = hear(v, said); v->SetVolume(25); Heard quiet = hear(v, said); v->SetVolume(100);
    number(silent.peak, 0, "volume 0"); check(quiet.peak > 0 && quiet.peak < h.peak / 2, "volume 25"); drop(silent); drop(quiet);
    Heard other = hear(v, said, 0, 48000); check(fabs(other.seconds - h.seconds) < 0.1 && other.peak > 1000, "at 48 kHz"); drop(other);
    is(v->SetRate(11), E_INVALIDARG, "a rate of 11"); is(v->SetVolume(101), E_INVALIDARG, "a volume of 101"); is(v->SetInterest(2, 2), E_INVALIDARG, "events without the flags of SPFEI");
    // The markup.
    Heard plain = hear(v, L"One. Two."), marked = hear(v, L"One. <silence msec=\"1500\"/><bookmark mark=\"17\"/>Two.", SPF_IS_XML);
    is(marked.r, S_OK, "Speak with markup"); check(marked.seconds > plain.seconds + 1.0, "a silence");
    bool mark = false, two = false;
    for (auto &e : marked.events) { if (e.eEventId == 4) { mark = e.wParam == 17 && e.lParam && !wcscmp(reinterpret_cast<wchar_t *>(e.lParam), L"17"); } if (e.eEventId == 5 && e.lParam == 48) two = true; }
    check(mark, "the bookmark, with its name"); check(two, "a word's place in the text with its markup"); drop(plain); drop(marked);
    Heard loud = hear(v, L"One two three."), low = hear(v, L"<volume level='20'>One two three.</volume>"); check(low.peak < loud.peak / 2 && low.peak > 0, "the volume of the markup"); drop(low);
    Heard literal = hear(v, L"<volume level='20'>One two three.</volume>", SPF_IS_NOT_XML); check(literal.seconds > loud.seconds * 1.5, "the markup itself is said"); drop(literal); drop(loud);
    Heard broken = hear(v, L"<volume level='20'>One", SPF_IS_XML); is(broken.r, HRESULT(0x80045042), "markup that isn't");
    Heard ssml = hear(v, L"<?xml version=\"1.0\"?><speak version=\"1.0\" xmlns=\"http://www.w3.org/2001/10/synthesis\" xml:lang=\"en-US\">One <break time=\"2s\"/><mark name=\"here\"/> two</speak>", SPF_IS_XML);
    bool here = false; for (auto &e : ssml.events) here |= e.eEventId == 4 && e.lParam && !wcscmp(reinterpret_cast<wchar_t *>(e.lParam), L"here"); is(ssml.r, S_OK, "SSML"); check(here && ssml.seconds > 2.3, "its break and its mark"); drop(ssml);
    std::wstring book; for (int i = 0; i < 60; i++) book += L"The quick brown fox jumps over the lazy dog. ";
    Heard lengthy = hear(v, book.c_str()); int n = 0; bool right = true; for (auto &e : lengthy.events) if (e.eEventId == 5) { n++; right &= size_t(e.lParam) < book.size() && (!e.lParam || book[size_t(e.lParam) - 1] == ' '); } number(n, 540, "the words of a long text"); check(right, "their places"); drop(lengthy);
}
static LONG told; static WPARAM told_w; static DWORD told_thread;
static void __stdcall tell(WPARAM w, LPARAM) { told++; told_w = w; told_thread = GetCurrentThreadId(); }
static void pump(DWORD milliseconds) { DWORD end = GetTickCount() + milliseconds; MSG m; while (int(end - GetTickCount()) > 0) { while (PeekMessageW(&m, nullptr, 0, 0, PM_REMOVE)) { TranslateMessage(&m); DispatchMessageW(&m); } Sleep(5); } }
static void device(ISpVoice *v) {
    ISpObjectToken *t = nullptr;
    if (ok(v->GetOutputObjectToken(&t), "GetOutputObjectToken")) { ISpAudio *a = nullptr; ok(t->CreateInstance(nullptr, CLSCTX_ALL, __uuidof(ISpAudio), reinterpret_cast<void **>(&a)), "the device of a token"); if (a) a->Release(); t->Release(); }
    ok(v->SetOutput(nullptr, TRUE), "SetOutput of the default");
    v->SetInterest(ALL, ALL);
    ok(v->SetNotifyCallbackFunction(tell, 77, 0), "SetNotifyCallbackFunction");
    HANDLE done = v->SpeakCompleteEvent();
    ULONG n = 0;
    DWORD start = GetTickCount();
    ok(v->Speak(L"This is spoken to the sound device, in real time.", SPF_ASYNC, &n), "Speak without waiting");
    check(GetTickCount() - start < 1000, "it came back at once"); is(v->WaitUntilDone(50), S_FALSE, "it isn't done"); number(WaitForSingleObject(done, 0), WAIT_TIMEOUT, "nor does its event say so");
    pump(1500);
    SPVOICESTATUS s = {};
    ok(v->GetStatus(&s, nullptr), "GetStatus"); number(s.dwRunningState, SPRS_IS_SPEAKING, "it speaks"); number(s.ulCurrentStream, n, "what it speaks"); check(s.ulInputWordPos > 0 && s.ulInputWordLen > 0, "the word that is spoken");
    check(told > 2 && told_w == 77 && told_thread == GetCurrentThreadId(), "the function was called, on this thread");
    is(v->WaitUntilDone(20000), S_OK, "WaitUntilDone"); DWORD took = GetTickCount() - start; check(took > 1700 && took < 12000, "it took as long as it is"); number(WaitForSingleObject(done, 1000), WAIT_OBJECT_0, "SpeakCompleteEvent");
    ok(v->GetStatus(&s, nullptr), "GetStatus"); number(s.dwRunningState, SPRS_DONE, "it is done"); is(s.hrLastResult, S_OK, "with no error");
    // Stopping, and holding.
    ok(v->SetNotifyWin32Event(), "SetNotifyWin32Event");
    std::wstring lengthy; for (int i = 0; i < 20; i++) lengthy += L"This goes on and on. ";
    start = GetTickCount();
    v->Speak(lengthy.c_str(), SPF_ASYNC, nullptr); is(v->WaitForNotifyEvent(10000), S_OK, "WaitForNotifyEvent"); Sleep(700);
    ok(v->Pause(), "Pause"); Sleep(300); v->GetStatus(&s, nullptr); ULONG at = s.ulInputWordPos; Sleep(700); v->GetStatus(&s, nullptr); number(s.ulInputWordPos, at, "nothing goes on"); ok(v->Resume(), "Resume"); Sleep(1200); v->GetStatus(&s, nullptr); check(s.ulInputWordPos > at, "it goes on");
    ULONG skipped = 0; ok(v->Skip(L"SENTENCE", 5, &skipped), "Skip"); number(skipped, 5, "five sentences"); Sleep(700); ULONG before = s.ulInputWordPos; v->GetStatus(&s, nullptr); check(s.ulInputWordPos >= before + 80, "it is further on");
    is(v->Speak(L"Enough.", SPF_ASYNC | SPF_PURGEBEFORESPEAK, nullptr), S_OK, "Speak instead"); is(v->WaitUntilDone(10000), S_OK, "it is done"); check(GetTickCount() - start < 15000, "the long one stopped");
    v->SetNotifySink(nullptr);
    // The device by itself.
    ISpAudio *a = make<ISpAudio>(id_audio, "SpMMAudioOut");
    if (a) {
        WAVEFORMATEX w = pcm(22050, 1, 16), *is_now = nullptr; GUID id; ok(a->SetFormat(id_wave, &w), "SetFormat"); ok(a->GetFormat(&id, &is_now), "GetFormat"); if (is_now) number(is_now->nSamplesPerSec, 22050, "its rate"); CoTaskMemFree(is_now);
        ok(a->SetState(SPAS_RUN, 0), "SetState"); std::vector<short> none(22050 / 2); ULONG wrote = 0; ok(a->Write(none.data(), 22050, &wrote), "Write"); number(wrote, 22050, "all of it"); SPAUDIOSTATUS st = {}; ok(a->GetStatus(&st), "GetStatus of the device"); number(st.State, SPAS_RUN, "it runs"); number(st.CurSeekPos, 22050, "what was written"); ok(a->SetState(SPAS_CLOSED, 0), "closed"); a->Release();
    }
}
// An engine as another maker's would be, and a site as a program that calls engines itself has.
struct Engine final : ISpTTSEngine_, ISpObjectWithToken {
    LONG refs = 1; ISpObjectToken *token = nullptr; std::wstring got; long rate = -99; USHORT volume = 0; int actions = 0; ULONG silence = 0; bool format = false;
    STDMETHODIMP QueryInterface(REFIID i, void **o) override { *o = i == __uuidof(ISpObjectWithToken) ? static_cast<void *>(static_cast<ISpObjectWithToken *>(this)) : i == __uuidof(ISpTTSEngine_) || i == IID_IUnknown ? static_cast<ISpTTSEngine_ *>(this) : nullptr; if (!*o) return E_NOINTERFACE; AddRef(); return S_OK; }
    STDMETHODIMP_(ULONG) AddRef() override { return InterlockedIncrement(&refs); }
    STDMETHODIMP_(ULONG) Release() override { return InterlockedDecrement(&refs); }
    STDMETHODIMP SetObjectToken(ISpObjectToken *t) override { token = t; t->AddRef(); return S_OK; }
    STDMETHODIMP GetObjectToken(ISpObjectToken **t) override { *t = token; token->AddRef(); return S_OK; }
    STDMETHODIMP GetOutputFormat(const GUID *, const WAVEFORMATEX *, GUID *id, WAVEFORMATEX **w) override { *id = id_wave; *w = static_cast<WAVEFORMATEX *>(CoTaskMemAlloc(sizeof **w)); **w = pcm(11025, 1, 16); return S_OK; }
    STDMETHODIMP Speak(DWORD, REFGUID id, const WAVEFORMATEX *w, const SPVTEXTFRAG_ *f, ISpTTSEngineSite_ *site) override {
        format = id == id_wave && w && w->nSamplesPerSec == 11025;
        site->GetRate(&rate); site->GetVolume(&volume);
        ULONGLONG at = 0;
        for (; f; f = f->pNext) {
            actions++;
            if (f->State.eAction == SPVA_Silence) silence = f->State.SilenceMSecs;
            if (f->State.eAction != SPVA_Speak) continue;
            got += std::wstring(f->pTextStart, f->ulTextLen) + L"@" + std::to_wstring(f->ulTextSrcOffset) + L"r" + std::to_wstring(f->State.RateAdj) + L"v" + std::to_wstring(f->State.Volume) + L"|";
            SPEVENT e = {}; e.eEventId = SPEI_WORD_BOUNDARY; e.ullAudioStreamOffset = at; e.wParam = f->ulTextLen; e.lParam = LPARAM(f->ulTextSrcOffset);
            site->AddEvents(&e, 1);
            std::vector<short> tone(11025, 5000); ULONG n = 0;
            if (site->GetActions() & SPVES_ABORT) return S_OK;
            if (FAILED(site->Write(tone.data(), 22050, &n))) return E_FAIL;
            at += n;
        }
        return S_OK;
    }
};
struct Maker final : IClassFactory { Engine *e; explicit Maker(Engine *e) : e(e) {} STDMETHODIMP QueryInterface(REFIID i, void **o) override { if (i == IID_IUnknown || i == IID_IClassFactory) { *o = this; return S_OK; } *o = nullptr; return E_NOINTERFACE; } STDMETHODIMP_(ULONG) AddRef() override { return 2; } STDMETHODIMP_(ULONG) Release() override { return 1; }
    STDMETHODIMP CreateInstance(IUnknown *, REFIID i, void **o) override { return e->QueryInterface(i, o); } STDMETHODIMP LockServer(BOOL) override { return S_OK; } };
struct Site final : ISpTTSEngineSite_ {
    size_t bytes = 0; int words = 0, peak = 0;
    STDMETHODIMP QueryInterface(REFIID i, void **o) override { if (i == IID_IUnknown || i == __uuidof(ISpTTSEngineSite_) || i == __uuidof(ISpEventSink)) { *o = this; return S_OK; } *o = nullptr; return E_NOINTERFACE; }
    STDMETHODIMP_(ULONG) AddRef() override { return 2; } STDMETHODIMP_(ULONG) Release() override { return 1; }
    STDMETHODIMP AddEvents(const SPEVENT *e, ULONG n) override { for (ULONG i = 0; i < n; i++) words += e[i].eEventId == SPEI_WORD_BOUNDARY; return S_OK; }
    STDMETHODIMP GetEventInterest(ULONGLONG *o) override { *o = ALL; return S_OK; }
    STDMETHODIMP_(DWORD) GetActions() override { return 0; }
    STDMETHODIMP Write(const void *p, ULONG n, ULONG *w) override { bytes += n; for (ULONG i = 0; i < n / 2; i++) peak = std::max<int>(peak, abs(static_cast<const short *>(p)[i])); if (w) *w = n; return S_OK; }
    STDMETHODIMP GetRate(long *r) override { *r = 0; return S_OK; } STDMETHODIMP GetVolume(USHORT *v) override { *v = 100; return S_OK; }
    STDMETHODIMP GetSkipInfo(int *, long *) override { return E_FAIL; } STDMETHODIMP CompleteSkip(long) override { return S_OK; }
};
static void engines(ISpVoice *v) {
    Engine e; Maker m(&e); DWORD cookie = 0;
    ok(CoRegisterClassObject(id_own, &m, CLSCTX_INPROC_SERVER, REGCLS_MULTIPLEUSE, &cookie), "CoRegisterClassObject");
    ISpObjectToken *t = make<ISpObjectToken>(id_token, "SpObjectToken"), *was = nullptr;
    v->GetVoice(&was);
    if (ok(t->SetId(nullptr, L"HKEY_CURRENT_USER\\SOFTWARE\\Microsoft\\Speech\\Voices\\Tokens\\Own", TRUE), "a token of its own")) {
        ok(t->SetStringValue(L"CLSID", L"{4D535450-7465-7374-8000-000000000077}"), "SetStringValue"); ok(v->SetVoice(t), "SetVoice"); v->SetRate(3); v->SetVolume(40);
        Heard h = hear(v, L"One <rate speed='-2'>two</rate><silence msec='250'/><volume level='30'>three</volume>", SPF_IS_XML);
        is(h.r, S_OK, "Speak by it"); check(e.format, "the format it asked for"); text(e.got.c_str(), L"One @0r0v100|two@21r-2v100|three@71r0v30|", "what it got"); number(e.actions, 4, "four fragments"); number(e.silence, 250, "the silence"); number(e.rate, 3, "the rate"); number(e.volume, 40, "the volume");
        printf("  by its own engine: %.3f seconds, peak %d\n", h.seconds, h.peak); check(fabs(h.seconds - 3) < 0.02 && h.peak > 4900 && h.peak < 6000, "its sound"); int words = 0; for (auto &x : h.events) words += x.eEventId == 5 && (x.ullAudioStreamOffset + 200) % 32000 < 400; number(words, 3, "its events, where the output has them"); drop(h); v->SetRate(0); v->SetVolume(100); v->SetVoice(was); ok(t->Remove(nullptr), "Remove");
    }
    t->Release(); CoRevokeClassObject(cookie);
    ISpTTSEngine_ *own = nullptr;
    if (was && ok(was->CreateInstance(nullptr, CLSCTX_ALL, __uuidof(ISpTTSEngine_), reinterpret_cast<void **>(&own)), "the engine of a voice")) {
        GUID id; WAVEFORMATEX *w = nullptr; ok(own->GetOutputFormat(nullptr, nullptr, &id, &w), "GetOutputFormat"); Site s; const wchar_t words[] = L"Called by a program"; SPVTEXTFRAG_ f = {}; f.State.eAction = SPVA_Speak; f.State.Volume = 100; f.pTextStart = words; f.ulTextLen = 19;
        if (w) { ok(own->Speak(0, id, w, &f, &s), "its Speak"); check(s.bytes > w->nAvgBytesPerSec / 2 && s.peak > 1000, "sound"); number(s.words, 4, "four words"); }
        CoTaskMemFree(w); own->Release();
    }
    if (was) was->Release();
}
struct Listener final : IDispatch { int calls[12] = {}; long word = -1; STDMETHODIMP QueryInterface(REFIID i, void **o) override { if (i == IID_IUnknown || i == IID_IDispatch || i == id_events) { *o = this; return S_OK; } *o = nullptr; return E_NOINTERFACE; } STDMETHODIMP_(ULONG) AddRef() override { return 2; } STDMETHODIMP_(ULONG) Release() override { return 1; }
    STDMETHODIMP GetTypeInfoCount(UINT *n) override { *n = 0; return S_OK; } STDMETHODIMP GetTypeInfo(UINT, LCID, ITypeInfo **) override { return E_NOTIMPL; } STDMETHODIMP GetIDsOfNames(REFIID, LPOLESTR *, UINT, LCID, DISPID *) override { return E_NOTIMPL; }
    STDMETHODIMP Invoke(DISPID id, REFIID, LCID, WORD, DISPPARAMS *p, VARIANT *, EXCEPINFO *, UINT *) override { if (id > 0 && id < 12) calls[id]++; if (id == 5 && p->cArgs == 4) word = p->rgvarg[1].lVal; return S_OK; } };
static void scripts() {
    CLSID c;
    IDispatch *v = nullptr, *f = nullptr;
    if (!ok(CLSIDFromProgID(L"SAPI.SpVoice", &c), "SAPI.SpVoice") || !ok(CoCreateInstance(c, nullptr, CLSCTX_ALL, IID_IDispatch, reinterpret_cast<void **>(&v)), "its object")) return;
    ok(CLSIDFromProgID(L"SAPI.SpFileStream", &c), "SAPI.SpFileStream"); ok(CoCreateInstance(c, nullptr, CLSCTX_ALL, IID_IDispatch, reinterpret_cast<void **>(&f)), "its object");
    Var voices, count, one, name, zero(0L), format, eighteen(18L), result;
    ok(late(v, L"GetVoices", DISPATCH_METHOD, &voices), "GetVoices"); if (voices.vt == VT_DISPATCH) { ok(late(voices.pdispVal, L"Count", DISPATCH_PROPERTYGET, &count), "Count"); check(count.lVal > 0, "voices"); ok(late(voices.pdispVal, L"Item", DISPATCH_METHOD, &one, &zero, 1), "Item"); ok(late(one.pdispVal, L"GetDescription", DISPATCH_METHOD, &name), "GetDescription"); check(name.vt == VT_BSTR && SysStringLen(name.bstrVal) > 3, "a description"); printf("  %ld voices, the first is %ls\n", count.lVal, name.bstrVal); }
    wchar_t path[MAX_PATH]; GetTempPathW(MAX_PATH, path); wcscat(path, L"speech.wav");
    ok(late(f, L"Format", DISPATCH_PROPERTYGET, &format), "Format"); ok(late(format.pdispVal, L"Type", DISPATCH_PROPERTYPUT, nullptr, &eighteen, 1), "Type");
    VARIANT open[3], put, text_[2]; Var file(path); open[2].vt = VT_BSTR; open[2].bstrVal = file.bstrVal; open[1].vt = VT_I4; open[1].lVal = 3; open[0].vt = VT_BOOL; open[0].boolVal = 0;
    ok(late(f, L"Open", DISPATCH_METHOD, nullptr, open, 3), "Open"); put.vt = VT_DISPATCH; put.pdispVal = f; DISPID id, set = DISPID_PROPERTYPUT; LPOLESTR n = const_cast<LPOLESTR>(L"AudioOutputStream"); ok(v->GetIDsOfNames(no_iid, &n, 1, 0, &id), "AudioOutputStream"); DISPPARAMS p = { &put, &set, 1, 1 }; ok(v->Invoke(id, no_iid, 0, DISPATCH_PROPERTYPUTREF, &p, nullptr, nullptr, nullptr), "Set AudioOutputStream");
    Var said(L"This goes into a file."); text_[1].vt = VT_BSTR; text_[1].bstrVal = said.bstrVal; text_[0].vt = VT_I4; text_[0].lVal = 0; ok(late(v, L"Speak", DISPATCH_METHOD, &result, text_, 2), "Speak"); ok(late(f, L"Close", DISPATCH_METHOD, nullptr), "Close");
    BYTE h[46] = {}; DWORD got = 0; HANDLE file_ = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr); DWORD size = GetFileSize(file_, nullptr); ReadFile(file_, h, 46, &got, nullptr); CloseHandle(file_);
    check(size > 20000 && !memcmp(h, "RIFF", 4) && !memcmp(h + 8, "WAVEfmt ", 8) && !memcmp(h + 38, "data", 4), "a wave file"); number(*reinterpret_cast<DWORD *>(h + 24), 16000, "of 16 kHz"); number(*reinterpret_cast<DWORD *>(h + 42), size - 46, "of its size");
    v->Release(); f->Release();
    ISpVoice *again = make<ISpVoice>(id_voice, "SpVoice");
    if (again) {
        Heard w = hear(again, path, SPF_IS_FILENAME); check(w.r == S_OK && w.samples.size() * 2 + 46 >= size - 4 && w.samples.size() * 2 + 46 <= size + 4 && w.peak > 1000, "the file is played"); drop(w);
        IConnectionPointContainer *cc = as<IConnectionPointContainer>(again, "IConnectionPointContainer"); IConnectionPoint *cp = nullptr; Listener l; DWORD cookie = 0;
        if (cc && ok(cc->FindConnectionPoint(id_events, &cp), "FindConnectionPoint")) { ok(cp->Advise(&l, &cookie), "Advise"); again->SetOutput(nullptr, TRUE); again->Speak(L"Two words", SPF_ASYNC, nullptr); for (int i = 0; i < 80 && !l.calls[2]; i++) pump(100); number(l.calls[1], 1, "StartStream"); number(l.calls[5], 2, "Word"); number(l.word, 4, "the second word's place"); number(l.calls[2], 1, "EndStream"); ok(cp->Unadvise(cookie), "Unadvise"); cp->Release(); }
        if (cc) cc->Release();
        again->Release();
    }
    DeleteFileW(path);
    IUnknown *none = nullptr; is(CoCreateInstance(id_shared, nullptr, CLSCTX_ALL, IID_IUnknown, reinterpret_cast<void **>(&none)), HRESULT(0x80045077), "there is no recognizer");
}
int wmain() {
    // As a program that doesn't use SAPI for it reads them, before sapi.dll is there.
    HKEY k = nullptr;
    wchar_t one[256], shown[256]; DWORD n = sizeof shown;
    check(!GetModuleHandleW(L"sapi.dll"), "sapi.dll isn't there yet");
    number(RegOpenKeyExW(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Microsoft\\Speech\\Voices\\Tokens", 0, KEY_READ, &k), 0, "the voices' key"); number(RegEnumKeyW(k, 0, one, 256), 0, "a voice in it"); number(RegGetValueW(k, one, nullptr, RRF_RT_REG_SZ, nullptr, shown, &n), 0, "what it is"); check(wcslen(shown) > 3, "its description"); RegCloseKey(k);
    CoInitialize(nullptr);
    ISpVoice *v = make<ISpVoice>(id_voice, "SpVoice");
    if (!v) return done("speech");
    tokens(v); speaking(v); device(v); engines(v);
    v->Release();
    scripts();
    CoUninitialize();
    return done("speech");
}
