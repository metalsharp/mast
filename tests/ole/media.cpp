// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// tests/ole/media.cpp: Media Foundation's attributes, types, samples, buffers, queues and descriptors, and the device
// managers with objects of the program's in the place of devices.
#include "check.h"
#include <d3d9.h>
#include <d3d11.h>
#include <dxva2api.h>
#include <mfapi.h>
#include <mfidl.h>
#include <mfobjects.h>
#include <mfreadwrite.h>
#include <mferror.h>
#include <mmreg.h>

static const GUID KEY1 = { 1, 2, 3, { 4 } }, KEY2 = { 2, 2, 3, { 4 } }, KEY3 = { 3, 2, 3, { 4 } }, KEY4 = { 4 }, KEY5 = { 5 }, KEY6 = { 6 }, KEY7 = { 7 };

static void attributes() {
    IMFAttributes *a = NULL, *b = NULL; OK(MFCreateAttributes(&a, 2)); OK(MFCreateAttributes(&b, 0));
    if (!a || !b) { CHECK(a && b); return; }
    Counted c; UINT32 n = 0; UINT64 q = 0; double d = 0; GUID g; BOOL is = 7; wchar_t text[8], *p = NULL; BYTE bytes[4] = {}, *blob = NULL;
    IS(a->GetCount(&n), S_OK); IS(n, 0);
    OK(a->SetUINT32(KEY1, 0xFFFFFFFE)); OK(a->SetUINT64(KEY2, 0x123456789ABCDEFull)); OK(a->SetDouble(KEY3, 1.5));
    OK(a->SetGUID(KEY4, KEY1)); OK(a->SetString(KEY5, L"Hello")); OK(a->SetBlob(KEY6, (const BYTE *)"\1\2\3", 3)); OK(a->SetUnknown(KEY7, &c)); IS(c.count, 2);
    OK(a->GetCount(&n)); IS(n, 7);
    OK(a->GetUINT32(KEY1, &n)); IS(n, 0xFFFFFFFE); OK(a->GetUINT64(KEY2, &q)); CHECK(q == 0x123456789ABCDEFull);
    OK(a->GetDouble(KEY3, &d)); CHECK(d == 1.5); OK(a->GetGUID(KEY4, &g)); CHECK(g == KEY1);
    OK(a->GetStringLength(KEY5, &n)); IS(n, 5); OK(a->GetString(KEY5, text, 8, &n)); TEXT_IS(text, L"Hello"); IS(n, 5);
    IS(a->GetString(KEY5, text, 5, NULL), HRESULT_FROM_WIN32(ERROR_INSUFFICIENT_BUFFER)); IS(a->GetString(KEY5, text, 6, NULL), S_OK);
    OK(a->GetAllocatedString(KEY5, &p, &n)); TEXT_IS(p, L"Hello"); CoTaskMemFree(p);
    OK(a->GetBlobSize(KEY6, &n)); IS(n, 3); OK(a->GetBlob(KEY6, bytes, 4, &n)); IS(n, 3); CHECK(!memcmp(bytes, "\1\2\3", 3));
    IS(a->GetBlob(KEY6, bytes, 2, NULL), HRESULT_FROM_WIN32(ERROR_INSUFFICIENT_BUFFER));
    OK(a->GetAllocatedBlob(KEY6, &blob, &n)); IS(n, 3); CHECK(blob && !memcmp(blob, "\1\2\3", 3)); CoTaskMemFree(blob);
    IUnknown *u = NULL; OK(a->GetUnknown(KEY7, IID_IUnknown, (void **)&u)); CHECK(u == &c); IS(c.count, 3); u->Release();
    IS(a->GetUINT32(KEY2, &n), MF_E_INVALIDTYPE); IS(a->GetUINT32(MF_MT_SUBTYPE, &n), MF_E_ATTRIBUTENOTFOUND);
    MF_ATTRIBUTE_TYPE t; OK(a->GetItemType(KEY6, &t)); IS(t, MF_ATTRIBUTE_BLOB);
    PROPVARIANT v; const GUID keys[] = { KEY1, KEY2, KEY3, KEY4, KEY5, KEY6, KEY7 };
    for (UINT32 i = 0; i < 7; i++) {
        GUID key; OK(a->GetItemByIndex(i, &key, &v)); CHECK(key == keys[i]);
        OK(a->CompareItem(key, v, &is)); IS(is, TRUE); OK(b->SetItem(key, v)); PropVariantClear(&v);
    }
    IS(a->GetItemByIndex(7, &g, NULL), E_INVALIDARG); IS(c.count, 3);
    for (int m = MF_ATTRIBUTES_MATCH_OUR_ITEMS; m <= MF_ATTRIBUTES_MATCH_SMALLER; m++) { OK(a->Compare(b, (MF_ATTRIBUTES_MATCH_TYPE)m, &is)); IS(is, TRUE); }
    OK(b->DeleteItem(KEY7)); IS(c.count, 2); IS(b->DeleteItem(KEY7), S_OK);
    OK(a->Compare(b, MF_ATTRIBUTES_MATCH_OUR_ITEMS, &is)); IS(is, FALSE); OK(a->Compare(b, MF_ATTRIBUTES_MATCH_THEIR_ITEMS, &is)); IS(is, TRUE);
    OK(a->Compare(b, MF_ATTRIBUTES_MATCH_ALL_ITEMS, &is)); IS(is, FALSE); OK(a->Compare(b, MF_ATTRIBUTES_MATCH_SMALLER, &is)); IS(is, TRUE);
    OK(b->SetUINT32(KEY1, 3)); OK(a->Compare(b, MF_ATTRIBUTES_MATCH_INTERSECTION, &is)); IS(is, FALSE);
    PropVariantInit(&v); v.vt = VT_I2; IS(b->SetItem(KEY1, v), MF_E_INVALIDTYPE);
    OK(a->CopyAllItems(b)); OK(b->GetCount(&n)); IS(n, 7); IS(c.count, 3); OK(a->Compare(b, MF_ATTRIBUTES_MATCH_ALL_ITEMS, &is)); IS(is, TRUE);
    OK(a->LockStore()); OK(a->UnlockStore());
    OK(b->DeleteAllItems()); IS(c.count, 2); IS(b->Release(), 0); IS(a->Release(), 0); IS(c.count, 1);
}
static void types() {
    IMFMediaType *a = NULL, *b = NULL; OK(MFCreateMediaType(&a)); OK(MFCreateMediaType(&b)); GUID g; BOOL is; DWORD f = 0;
    IS(a->GetMajorType(&g), MF_E_ATTRIBUTENOTFOUND); IS(a->IsEqual(b, &f), E_INVALIDARG);
    for (IMFMediaType *t : { a, b }) { OK(t->SetGUID(MF_MT_MAJOR_TYPE, MFMediaType_Video)); OK(t->SetGUID(MF_MT_SUBTYPE, MFVideoFormat_NV12)); OK(MFSetAttributeSize(t, MF_MT_FRAME_SIZE, 640, 480)); }
    OK(a->GetMajorType(&g)); CHECK(g == MFMediaType_Video); OK(a->IsCompressedFormat(&is)); IS(is, TRUE);
    OK(a->SetUINT32(MF_MT_ALL_SAMPLES_INDEPENDENT, TRUE)); OK(a->IsCompressedFormat(&is)); IS(is, FALSE);
    IS(a->IsEqual(b, &f), S_OK); IS(f, MF_MEDIATYPE_EQUAL_MAJOR_TYPES | MF_MEDIATYPE_EQUAL_FORMAT_TYPES | MF_MEDIATYPE_EQUAL_FORMAT_DATA | MF_MEDIATYPE_EQUAL_FORMAT_USER_DATA);
    OK(MFSetAttributeSize(b, MF_MT_FRAME_SIZE, 640, 360)); IS(a->IsEqual(b, &f), S_FALSE); IS(f, 11);
    void *r = NULL; IS(a->GetRepresentation(KEY1, &r), MF_E_UNSUPPORTED_REPRESENTATION);
    IMFAttributes *q = NULL; OK(a->QueryInterface(IID_IMFAttributes, (void **)&q)); CHECK(q == a); q->Release(); IS(a->QueryInterface(IID_IMFSample, (void **)&q), E_NOINTERFACE);
    WAVEFORMATEXTENSIBLE w = {}, *x; w.Format.wFormatTag = WAVE_FORMAT_PCM; w.Format.nChannels = 2; w.Format.nSamplesPerSec = 48000; w.Format.wBitsPerSample = 16;
    w.Format.nBlockAlign = 4; w.Format.nAvgBytesPerSec = 192000; UINT32 n;
    OK(MFInitMediaTypeFromWaveFormatEx(a, &w.Format, sizeof(WAVEFORMATEX))); OK(a->GetGUID(MF_MT_SUBTYPE, &g)); CHECK(g == MFAudioFormat_PCM); OK(a->GetUINT32(MF_MT_AUDIO_SAMPLES_PER_SECOND, &n)); IS(n, 48000);
    IS(a->GetUINT32(MF_MT_FRAME_SIZE, &n), MF_E_ATTRIBUTENOTFOUND);
    OK(MFCreateWaveFormatExFromMFMediaType(a, (WAVEFORMATEX **)&x, &n, 0)); IS(n, sizeof(WAVEFORMATEX)); CHECK(!memcmp(x, &w, n)); CoTaskMemFree(x);
    OK(MFCreateWaveFormatExFromMFMediaType(a, (WAVEFORMATEX **)&x, &n, MFWaveFormatExConvertFlag_ForceExtensible)); IS(n, sizeof w); IS(x->Format.wFormatTag, WAVE_FORMAT_EXTENSIBLE); CHECK(x->SubFormat == MFAudioFormat_PCM); CoTaskMemFree(x);
    w.Format.wFormatTag = WAVE_FORMAT_EXTENSIBLE; w.Format.cbSize = 22; w.Format.wBitsPerSample = 32; w.Samples.wValidBitsPerSample = 24; w.dwChannelMask = 3; w.SubFormat = MFAudioFormat_Float; w.Format.nBlockAlign = 8; w.Format.nAvgBytesPerSec = 384000;
    OK(MFInitMediaTypeFromWaveFormatEx(a, &w.Format, sizeof w)); OK(MFCreateWaveFormatExFromMFMediaType(a, (WAVEFORMATEX **)&x, &n, 0)); IS(n, sizeof w); CHECK(!memcmp(x, &w, n)); CoTaskMemFree(x);
    BYTE aac[20] = {}; *(WAVEFORMATEX *)aac = w.Format; ((WAVEFORMATEX *)aac)->wFormatTag = 0x1610; ((WAVEFORMATEX *)aac)->cbSize = 2; aac[18] = 0x11; aac[19] = 0x90;
    OK(MFInitMediaTypeFromWaveFormatEx(a, (WAVEFORMATEX *)aac, 20)); OK(a->GetBlobSize(MF_MT_USER_DATA, &n)); IS(n, 2); OK(MFCreateWaveFormatExFromMFMediaType(a, (WAVEFORMATEX **)&x, &n, 0)); IS(n, 20); CHECK(!memcmp(x, aac, n)); CoTaskMemFree(x);
    IS(MFInitMediaTypeFromWaveFormatEx(a, (WAVEFORMATEX *)aac, 19), E_INVALIDARG); IS(MFCreateWaveFormatExFromMFMediaType(b, (WAVEFORMATEX **)&x, &n, 0), MF_E_INVALIDMEDIATYPE);
    a->Release(); b->Release();
}
static void samples() {
    IMFSample *s = NULL; IMFMediaBuffer *a = NULL, *b = NULL, *w = NULL, *c = NULL; BYTE *p; DWORD n, m; LONGLONG t;
    OK(MFCreateSample(&s)); IS(s->GetSampleTime(&t), MF_E_NO_SAMPLE_TIMESTAMP); IS(s->GetSampleDuration(&t), MF_E_NO_SAMPLE_DURATION);
    OK(s->SetSampleTime(-5000000000ll)); OK(s->GetSampleTime(&t)); CHECK(t == -5000000000ll); OK(s->SetSampleDuration(333333)); OK(s->GetSampleDuration(&t)); IS(t, 333333);
    OK(s->SetUINT32(MFSampleExtension_CleanPoint, 1)); OK(s->SetSampleFlags(3)); OK(s->GetSampleFlags(&n)); IS(n, 3); IS(s->ConvertToContiguousBuffer(&c), E_UNEXPECTED);
    OK(MFCreateMemoryBuffer(10, &a)); OK(MFCreateAlignedMemoryBuffer(100, MF_512_BYTE_ALIGNMENT, &b));
    OK(a->Lock(&p, &m, &n)); IS(m, 10); IS(n, 0); memcpy(p, "0123456789", 10); OK(a->Unlock()); OK(a->SetCurrentLength(6)); IS(a->SetCurrentLength(11), E_INVALIDARG);
    OK(b->Lock(&p, NULL, NULL)); IS((ULONG_PTR)p & 511, 0); memcpy(p, "abc", 3); OK(b->Unlock()); OK(b->SetCurrentLength(3)); OK(b->GetMaxLength(&m)); IS(m, 100);
    IS(MFCreateMediaBufferWrapper(a, 4, 3, &w), E_INVALIDARG); OK(MFCreateMediaBufferWrapper(a, 2, 3, &w)); OK(w->Lock(&p, &m, &n)); IS(m, 3); CHECK(!memcmp(p, "234", 3)); OK(w->Unlock());
    OK(s->AddBuffer(a)); OK(s->AddBuffer(b)); OK(s->AddBuffer(w)); OK(s->GetBufferCount(&n)); IS(n, 3); OK(s->GetTotalLength(&n)); IS(n, 12);
    IS(s->CopyToBuffer(a), MF_E_BUFFERTOOSMALL); OK(s->ConvertToContiguousBuffer(&c)); OK(s->GetBufferCount(&n)); IS(n, 1); OK(c->Lock(&p, NULL, &n)); IS(n, 12); CHECK(!memcmp(p, "012345abc234", 12)); OK(c->Unlock());
    IMFMediaBuffer *d = NULL; OK(s->GetBufferByIndex(0, &d)); CHECK(d == c); d->Release(); IS(s->GetBufferByIndex(1, &d), E_INVALIDARG);
    IS(w->Release(), 0); IS(a->Release(), 0); IS(b->Release(), 0); OK(s->RemoveAllBuffers()); IS(c->Release(), 0); IS(s->Release(), 0);
}
struct Callback : IMFAsyncCallback {
    IMFMediaEventQueue *queue; HANDLE done = CreateEventW(NULL, FALSE, FALSE, NULL); LONG count = 1; HRESULT got = 1; MediaEventType type = 0; DWORD thread = 0; IUnknown *state = NULL;
    STDMETHODIMP QueryInterface(REFIID iid, void **to) override { *to = NULL; if (iid != IID_IUnknown && iid != IID_IMFAsyncCallback) return E_NOINTERFACE; *to = this; AddRef(); return S_OK; }
    STDMETHODIMP_(ULONG) AddRef() override { return InterlockedIncrement(&count); }
    STDMETHODIMP_(ULONG) Release() override { return InterlockedDecrement(&count); }
    STDMETHODIMP GetParameters(DWORD *, DWORD *) override { return E_NOTIMPL; }
    STDMETHODIMP Invoke(IMFAsyncResult *r) override {
        IMFMediaEvent *e = NULL; state = r->GetStateNoAddRef(); got = queue->EndGetEvent(r, &e); thread = GetCurrentThreadId();
        if (e) { e->GetType(&type); e->Release(); }
        SetEvent(done); return S_OK;
    }
};
static DWORD WINAPI later(void *q) { Sleep(100); ((IMFMediaEventQueue *)q)->QueueEventParamVar(MESourceStarted, GUID_NULL, S_OK, NULL); return 0; }
static void queues() {
    IMFMediaEventQueue *q = NULL; IMFMediaEvent *e = NULL; Counted c, d; OK(MFCreateEventQueue(&q)); if (!q) return;
    IS(q->GetEvent(MF_EVENT_FLAG_NO_WAIT, &e), MF_E_NO_EVENTS_AVAILABLE);
    PROPVARIANT v, x; PropVariantInit(&v); v.vt = VT_LPWSTR; v.pwszVal = (LPWSTR)L"value"; MediaEventType t; HRESULT r; GUID g;
    OK(q->QueueEventParamVar(MEError, KEY1, E_FAIL, &v)); OK(q->QueueEventParamUnk(MENewStream, GUID_NULL, S_OK, &c)); IS(c.count, 2);
    OK(q->GetEvent(0, &e)); OK(e->GetType(&t)); IS(t, MEError); OK(e->GetStatus(&r)); IS(r, E_FAIL); OK(e->GetExtendedType(&g)); CHECK(g == KEY1); OK(e->GetValue(&x)); TEXT_IS(x.pwszVal, L"value"); PropVariantClear(&x); IS(e->Release(), 0);
    OK(q->GetEvent(0, &e)); OK(e->GetValue(&x)); IS(x.vt, VT_UNKNOWN); CHECK(x.punkVal == &c); PropVariantClear(&x); e->Release(); IS(c.count, 1);
    HANDLE h = CreateThread(NULL, 0, later, q, 0, NULL); OK(q->GetEvent(0, &e)); OK(e->GetType(&t)); IS(t, MESourceStarted); e->Release(); WaitForSingleObject(h, INFINITE); CloseHandle(h);
    Callback a, b; a.queue = b.queue = q;
    IS(q->BeginGetEvent(NULL, NULL), E_INVALIDARG); IS(q->BeginGetEvent(&a, &c), S_OK); IS(q->BeginGetEvent(&a, &c), MF_S_MULTIPLE_BEGIN); IS(q->BeginGetEvent(&a, &d), MF_E_MULTIPLE_BEGIN); IS(q->BeginGetEvent(&b, &c), MF_E_MULTIPLE_SUBSCRIBERS);
    IS(q->GetEvent(0, &e), MF_E_MULTIPLE_SUBSCRIBERS); OK(MFCreateMediaEvent(MEEndOfStream, GUID_NULL, S_OK, NULL, &e)); OK(q->QueueEvent(e)); e->Release();
    IS(WaitForSingleObject(a.done, 5000), 0); IS(a.got, S_OK); IS(a.type, MEEndOfStream); CHECK(a.state == &c); CHECK(a.thread != GetCurrentThreadId());
    IS(q->BeginGetEvent(&b, NULL), S_OK); OK(q->Shutdown()); IS(WaitForSingleObject(b.done, 5000), 0); IS(b.got, MF_E_SHUTDOWN); IS(q->GetEvent(0, &e), MF_E_SHUTDOWN); IS(q->BeginGetEvent(&b, NULL), MF_E_SHUTDOWN); IS(q->QueueEventParamVar(1, GUID_NULL, 0, NULL), MF_E_SHUTDOWN);
    Sleep(100); IS(q->Release(), 0); IS(a.count, 1); IS(b.count, 1); IS(c.count, 1);
    IMFAsyncResult *z = NULL; IUnknown *u = NULL; OK(MFCreateAsyncResult(&c, &a, &d, &z)); IS(z->GetStatus(), S_OK); OK(z->SetStatus(E_FAIL)); IS(z->GetStatus(), E_FAIL); OK(z->GetObject(&u)); CHECK(u == &c); u->Release(); OK(z->GetState(&u)); CHECK(u == &d); u->Release(); IS(z->Release(), 0); IS(a.count, 1); IS(c.count, 1); IS(d.count, 1);
}
static void descriptors() {
    IMFMediaType *t[2]; IMFStreamDescriptor *s[2] = {}; IMFPresentationDescriptor *p = NULL, *q = NULL; IMFMediaTypeHandler *h = NULL; DWORD n; BOOL is; GUID g; IMFMediaType *c = NULL;
    for (int i = 0; i < 2; i++) { OK(MFCreateMediaType(&t[i])); OK(t[i]->SetGUID(MF_MT_MAJOR_TYPE, MFMediaType_Video)); OK(t[i]->SetGUID(MF_MT_SUBTYPE, i ? MFVideoFormat_H264 : MFVideoFormat_NV12)); }
    OK(MFCreateStreamDescriptor(7, 1, t, &s[0])); OK(MFCreateStreamDescriptor(8, 2, t, &s[1])); if (!s[1]) return;
    OK(s[1]->GetStreamIdentifier(&n)); IS(n, 8); OK(s[0]->GetMediaTypeHandler(&h)); OK(h->GetMediaTypeCount(&n)); IS(n, 1); IS(h->GetCurrentMediaType(&c), MF_E_NOT_INITIALIZED); IS(h->GetMediaTypeByIndex(1, &c), MF_E_NO_MORE_TYPES);
    IS(h->IsMediaTypeSupported(t[0], NULL), S_OK); IS(h->IsMediaTypeSupported(t[1], NULL), MF_E_INVALIDMEDIATYPE); OK(h->SetCurrentMediaType(t[0])); OK(h->GetCurrentMediaType(&c)); CHECK(c == t[0]); c->Release(); OK(h->GetMajorType(&g)); CHECK(g == MFMediaType_Video); h->Release();
    OK(MFCreatePresentationDescriptor(2, s, &p)); OK(p->SetUINT64(MF_PD_DURATION, 77)); OK(p->GetStreamDescriptorCount(&n)); IS(n, 2); IMFStreamDescriptor *d = NULL;
    OK(p->GetStreamDescriptorByIndex(1, &is, &d)); IS(is, FALSE); CHECK(d == s[1]); d->Release(); OK(p->SelectStream(1)); CHECK(FAILED(p->SelectStream(2))); OK(p->Clone(&q)); OK(p->DeselectStream(1));
    OK(q->GetStreamDescriptorByIndex(1, &is, &d)); IS(is, TRUE); d->Release(); UINT64 v = 0; OK(q->GetUINT64(MF_PD_DURATION, &v)); IS(v, 77); IS(p->Release(), 0); IS(q->Release(), 0); IS(s[0]->Release(), 0); IS(s[1]->Release(), 0); IS(t[0]->Release(), 0); IS(t[1]->Release(), 0);
}
static HANDLE locked_by; static IMFDXGIDeviceManager *shared; static LONG entered;
static DWORD WINAPI locker(void *) { IUnknown *u = NULL; HRESULT r = shared->LockDevice(locked_by, IID_IUnknown, (void **)&u, TRUE); if (r == S_OK) { InterlockedIncrement(&entered); u->Release(); shared->UnlockDevice(locked_by, FALSE); } return r; }
static void managers() {
    IMFDXGIDeviceManager *m = NULL, *k = NULL; UINT token = 0, other; HANDLE a = NULL, b = NULL; Counted c, d; IUnknown *u = NULL;
    OK(MFCreateDXGIDeviceManager(&token, &m)); if (!m) return;
    IS(m->OpenDeviceHandle(&a), MF_E_DXGI_DEVICE_NOT_INITIALIZED); IS(m->ResetDevice(&c, token + 1), E_INVALIDARG); OK(m->ResetDevice(&c, token)); IS(c.count, 2);
    OK(m->OpenDeviceHandle(&a)); OK(m->OpenDeviceHandle(&b)); CHECK(a && b && a != b); IS(m->TestDevice(a), S_OK); IS(m->TestDevice((HANDLE)99), E_HANDLE);
    OK(m->LockDevice(a, IID_IUnknown, (void **)&u, FALSE)); CHECK(u == &c); IS(m->LockDevice(b, IID_IUnknown, (void **)&u, FALSE), MF_E_DXGI_VIDEO_DEVICE_LOCKED);
    shared = m; locked_by = b; HANDLE t = CreateThread(NULL, 0, locker, NULL, 0, NULL); Sleep(100); IS(entered, 0); OK(m->UnlockDevice(a, FALSE)); c.Release(); WaitForSingleObject(t, 5000); IS(entered, 1); DWORD r; GetExitCodeThread(t, &r); IS(r, S_OK);
    OK(m->GetVideoService(a, IID_IUnknown, (void **)&u)); u->Release(); IS(m->GetVideoService(a, IID_ID3D11Device, (void **)&u), E_NOINTERFACE);
    OK(m->ResetDevice(&d, token)); IS(c.count, 1); IS(m->TestDevice(a), MF_E_DXGI_NEW_VIDEO_DEVICE); OK(m->CloseDeviceHandle(a)); IS(m->CloseDeviceHandle(a), E_HANDLE); OK(m->OpenDeviceHandle(&a)); IS(m->TestDevice(a), S_OK); IS(m->Release(), 0); IS(d.count, 1);
    OK(MFLockDXGIDeviceManager(&token, &m)); OK(MFLockDXGIDeviceManager(&other, &k)); CHECK(m == k); IS(token, other); m->Release(); k->Release(); OK(MFUnlockDXGIDeviceManager()); OK(MFUnlockDXGIDeviceManager()); CHECK(FAILED(MFUnlockDXGIDeviceManager()));
    IDirect3DDeviceManager9 *n = NULL; IDirect3DDevice9 *e = NULL; OK(DXVA2CreateDirect3DDeviceManager9(&token, &n)); if (!n) return;
    IS(n->OpenDeviceHandle(&a), DXVA2_E_NOT_INITIALIZED); OK(n->ResetDevice((IDirect3DDevice9 *)&c, token)); OK(n->OpenDeviceHandle(&a)); OK(n->TestDevice(a)); OK(n->LockDevice(a, &e, FALSE)); CHECK((void *)e == (void *)&c); c.Release(); IS(n->LockDevice(a, &e, FALSE), DXVA2_E_VIDEO_DEVICE_LOCKED); OK(n->UnlockDevice(a, FALSE));
    void *s = &c; CHECK(FAILED(n->GetVideoService(a, KEY1, &s))); CHECK(!s); OK(n->CloseDeviceHandle(a)); void *i = NULL; OK(n->QueryInterface(__uuidof(IDirect3DDeviceManager9), &i)); n->Release(); IS(n->Release(), 0); IS(c.count, 1);
    CHECK(FAILED(DXVA2CreateVideoService((IDirect3DDevice9 *)&c, KEY1, &s)));
}
// A texture of the program's, of which only GetDesc is asked.
struct Texture : ID3D11Texture2D {
    LONG count = 1;
    STDMETHODIMP QueryInterface(REFIID iid, void **to) override { *to = NULL; if (iid != IID_IUnknown && iid != IID_ID3D11Texture2D) return E_NOINTERFACE; *to = this; AddRef(); return S_OK; }
    STDMETHODIMP_(ULONG) AddRef() override { return ++count; }
    STDMETHODIMP_(ULONG) Release() override { return --count; }
    STDMETHODIMP_(void) GetDevice(ID3D11Device **d) override { *d = NULL; }
    STDMETHODIMP GetPrivateData(REFGUID, UINT *, void *) override { return E_FAIL; }
    STDMETHODIMP SetPrivateData(REFGUID, UINT, const void *) override { return E_FAIL; }
    STDMETHODIMP SetPrivateDataInterface(REFGUID, const IUnknown *) override { return E_FAIL; }
    STDMETHODIMP_(void) GetType(D3D11_RESOURCE_DIMENSION *) override {}
    STDMETHODIMP_(void) SetEvictionPriority(UINT) override {}
    STDMETHODIMP_(UINT) GetEvictionPriority() override { return 0; }
    STDMETHODIMP_(void) GetDesc(D3D11_TEXTURE2D_DESC *d) override { memset(d, 0, sizeof *d); d->Width = 640; d->Height = 480; d->Format = DXGI_FORMAT_NV12; }
};
static void surfaces() {
    Texture t; Counted c; IMFMediaBuffer *b = NULL; IMFDXGIBuffer *x = NULL; IMF2DBuffer *y = NULL; ID3D11Texture2D *z = NULL; UINT i = 0; DWORD n = 0; IUnknown *u = NULL;
    IS(MFCreateDXGISurfaceBuffer(IID_IUnknown, &t, 0, FALSE, &b), E_INVALIDARG); OK(MFCreateDXGISurfaceBuffer(IID_ID3D11Texture2D, &t, 5, FALSE, &b)); if (!b) return;
    OK(b->GetMaxLength(&n)); IS(n, 640 * 480 * 3 / 2); OK(b->SetCurrentLength(n)); OK(b->GetCurrentLength(&n)); IS(n, 460800);
    OK(b->QueryInterface(IID_IMFDXGIBuffer, (void **)&x)); OK(x->GetResource(IID_ID3D11Texture2D, (void **)&z)); CHECK(z == &t); z->Release(); OK(x->GetSubresourceIndex(&i)); IS(i, 5);
    IS(x->GetUnknown(KEY1, IID_IUnknown, (void **)&u), MF_E_NOT_FOUND); OK(x->SetUnknown(KEY1, &c)); IS(x->SetUnknown(KEY1, &c), HRESULT_FROM_WIN32(ERROR_OBJECT_ALREADY_EXISTS)); OK(x->GetUnknown(KEY1, IID_IUnknown, (void **)&u)); CHECK(u == &c); u->Release();
    OK(x->QueryInterface(IID_IMF2DBuffer, (void **)&y)); OK(y->GetContiguousLength(&n)); IS(n, 460800); y->Release(); x->Release(); IS(b->Release(), 0); IS(t.count, 1); IS(c.count, 1);
}
static void platform() {
    IS(MFStartup(MF_VERSION, MFSTARTUP_FULL), S_OK); IS(MFStartup(0x00090070, 0), MF_E_BAD_STARTUP_VERSION);
    LONGLONG a = MFGetSystemTime(); Sleep(50); LONGLONG b = MFGetSystemTime(); CHECK(b - a >= 400000 && b - a < 50000000);
    const UINT32 rates[][3] = { { 60000, 1001, 166833 }, { 30000, 1001, 333667 }, { 24000, 1001, 417188 }, { 60, 1, 166667 }, { 30, 1, 333333 }, { 50, 1, 200000 }, { 25, 1, 400000 }, { 24, 1, 416667 }, { 10, 1, 1000000 } };
    for (auto &r : rates) { UINT64 t = 0; OK(MFFrameRateToAverageTimePerFrame(r[0], r[1], &t)); IS(t, r[2]); }
    IMFActivate **l = (IMFActivate **)1; UINT32 n = 9; MFT_REGISTER_TYPE_INFO in = { MFMediaType_Video, MFVideoFormat_H264 }; IS(MFTEnumEx(MFT_CATEGORY_VIDEO_DECODER, MFT_ENUM_FLAG_ALL, &in, NULL, &l, &n), S_OK); IS(n, 1); if (n) l[0]->Release(); CoTaskMemFree(l);
    in.guidSubtype = MFVideoFormat_WMV3; IS(MFTEnumEx(MFT_CATEGORY_VIDEO_DECODER, MFT_ENUM_FLAG_ALL, &in, NULL, &l, &n), S_OK); IS(n, 0); CHECK(!l);
    IMFAttributes *q = NULL; IMFMediaSource *s = NULL; OK(MFCreateAttributes(&q, 1)); IS(MFEnumDeviceSources(q, &l, &n), MF_E_ATTRIBUTENOTFOUND); OK(q->SetGUID(MF_DEVSOURCE_ATTRIBUTE_SOURCE_TYPE, MF_DEVSOURCE_ATTRIBUTE_SOURCE_TYPE_VIDCAP_GUID)); n = 9; IS(MFEnumDeviceSources(q, &l, &n), S_OK); IS(n, 0); CHECK(FAILED(MFCreateDeviceSource(q, &s))); CHECK(!s);
    Counted c; void *v = &c; IS(MFGetService(&c, KEY1, IID_IUnknown, &v), MF_E_UNSUPPORTED_SERVICE); IMFSourceReader *r = NULL; CHECK(FAILED(MFCreateSourceReaderFromMediaSource((IMFMediaSource *)&c, NULL, &r))); q->Release(); IS(MFShutdown(), S_OK);
}
static const Test tests[] = { { "attributes", attributes }, { "types", types }, { "samples", samples }, { "queues", queues }, { "descriptors", descriptors }, { "managers", managers }, { "surfaces", surfaces }, { "platform", platform } };
MAIN(tests)
