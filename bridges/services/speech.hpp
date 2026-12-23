// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// SAPI 5: its interfaces, from Microsoft's documentation of sapi.h, and what the parts of sapi.dll share.
#pragma once
#include "automation.hpp"
#include <span>

MBI_FORWARD(ISequentialStream) MBI_FORWARD(IStream) MBI_FORWARD(ISpNotifySink) MBI_FORWARD(ISpNotifySource) MBI_FORWARD(ISpEventSource) MBI_FORWARD(ISpEventSink) MBI_FORWARD(ISpStreamFormat) MBI_FORWARD(ISpStream) MBI_FORWARD(ISpAudio)
MBI_FORWARD(ISpMMSysAudio) MBI_FORWARD(ISpDataKey) MBI_FORWARD(ISpRegDataKey) MBI_FORWARD(ISpObjectToken) MBI_FORWARD(ISpObjectTokenCategory) MBI_FORWARD(IEnumSpObjectTokens) MBI_FORWARD(ISpObjectWithToken) MBI_FORWARD(ISpTTSEngineSite) MBI_FORWARD(ISpTTSEngine)
MBI_FORWARD(ISpVoice)

struct STATSTG { WCHAR *pwcsName; DWORD type; uint64_t cbSize, mtime, ctime, atime; DWORD grfMode, grfLocksSupported; GUID clsid; DWORD grfStateBits, reserved; };
MBI_STRUCTURE(STATSTG, "name:ptr type:u32 size:u64 times:u64*3 mode:u32 locks:u32 clsid:u32*4 state:u32 reserved:u32")
struct ISequentialStream : IUnknown {
    virtual HRESULT Read(mbi::out<BYTE, mbi::times(2)> to, ULONG size, mbi::out<ULONG> read) = 0;
    virtual HRESULT Write(mbi::in<BYTE, mbi::times(2)> from, ULONG size, mbi::out<ULONG> written) = 0;
};
struct IStream : ISequentialStream {
    virtual HRESULT Seek(int64_t by, DWORD from, mbi::out<uint64_t> now) = 0;
    virtual HRESULT SetSize(uint64_t size) = 0;
    virtual HRESULT CopyTo(IStream *to, uint64_t size, mbi::out<uint64_t> read, mbi::out<uint64_t> written) = 0;
    virtual HRESULT Commit(DWORD flags) = 0;
    virtual HRESULT Revert() = 0;
    virtual HRESULT LockRegion(uint64_t at, uint64_t size, DWORD type) = 0;
    virtual HRESULT UnlockRegion(uint64_t at, uint64_t size, DWORD type) = 0;
    virtual HRESULT Stat(mbi::out<STATSTG> out, DWORD flags) = 0;
    virtual HRESULT Clone(IStream **out) = 0;
};
MBI_INTERFACE(ISequentialStream, IUnknown, "0C733A30-2A1C-11CE-ADE5-00AA0044773D", Read, Write)
MBI_INTERFACE(IStream, ISequentialStream, "0000000C-0000-0000-C000-000000000046", Seek, SetSize, CopyTo, Commit, Revert, LockRegion, UnlockRegion, Stat, Clone)

// A WAVEFORMATEX of PCM or the like, whose 18 bytes are the same for every program. More than that isn't looked at.
using WaveIn = mbi::in<BYTE, mbi::fixed(18)>;
struct Wave {
    WORD tag = 1, channels = 1;
    DWORD rate = 22050, bytes = 44100;
    WORD align = 2, bits = 16;
    static Wave pcm(DWORD rate, WORD channels, WORD bits) { return { 1, channels, rate, rate * channels * bits / 8, WORD(channels * bits / 8), bits }; }
    static Wave of(const BYTE *from) { Wave w; memcpy(&w, from, 16); return w; }
    void put(BYTE *to) const { memcpy(to, this, 16); to[16] = to[17] = 0; }
    bool operator==(const Wave &) const = default;
};
static_assert(sizeof(Wave) == 16);
struct SPEVENT { WORD eEventId, elParamType; ULONG ulStreamNum; uint64_t ullAudioStreamOffset; uintptr_t wParam; intptr_t lParam; };
MBI_STRUCTURE(SPEVENT, "id:u16 kind:u16 stream:u32 offset:u64 wparam:size lparam:long")
struct SPEVENTSOURCEINFO { uint64_t ullEventInterest, ullQueuedInterest; ULONG ulCount, pad; };
struct SPVOICESTATUS { ULONG ulCurrentStream, ulLastStreamQueued; HRESULT hrLastResult; DWORD dwRunningState; ULONG ulInputWordPos, ulInputWordLen, ulInputSentPos, ulInputSentLen; int32_t lBookmarkId; WCHAR PhonemeId; int32_t VisemeId; DWORD dwReserved1, dwReserved2; };
static_assert(sizeof(SPVOICESTATUS) == 52);
struct SPAUDIOSTATUS { int32_t cbFreeBuffSpace; ULONG cbNonBlockingIO; int32_t State; uint64_t CurSeekPos, CurDevicePos; DWORD dwAudioLevel, dwReserved2; };
struct SPAUDIOBUFFERINFO { ULONG ulMsMinNotification, ulMsBufferSize, ulMsEventBias; };

struct ISpNotifySink : IUnknown { virtual HRESULT Notify() = 0; };
MBI_INTERFACE(ISpNotifySink, IUnknown, "259684DC-37C3-11D2-9603-00C04F8EE628", Notify)
struct ISpNotifySource : IUnknown {
    virtual HRESULT SetNotifySink(ISpNotifySink *sink) = 0;
    virtual HRESULT SetNotifyWindowMessage(HANDLE window, UINT message, uintptr_t w, intptr_t l) = 0;
    // The function and the object without IUnknown are called by hand.
    virtual HRESULT SetNotifyCallbackFunction(HANDLE function, uintptr_t w, intptr_t l) = 0;
    virtual HRESULT SetNotifyCallbackInterface(HANDLE object, uintptr_t w, intptr_t l) = 0;
    virtual HRESULT SetNotifyWin32Event() = 0;
    virtual HRESULT WaitForNotifyEvent(DWORD milliseconds) = 0;
    virtual HANDLE GetNotifyEventHandle() = 0;
};
MBI_INTERFACE(ISpNotifySource, IUnknown, "5EFF4AEF-8487-11D2-961C-00C04F8EE628", SetNotifySink, SetNotifyWindowMessage, SetNotifyCallbackFunction, SetNotifyCallbackInterface, SetNotifyWin32Event, WaitForNotifyEvent, GetNotifyEventHandle)
struct ISpEventSource : ISpNotifySource {
    virtual HRESULT SetInterest(uint64_t events, uint64_t queued) = 0;
    virtual HRESULT GetEvents(ULONG count, mbi::out<SPEVENT, mbi::times(1)> to, ULONG *got) = 0;
    virtual HRESULT GetInfo(SPEVENTSOURCEINFO *out) = 0;
};
MBI_INTERFACE(ISpEventSource, ISpNotifySource, "BE7A9CCE-5F9E-11D2-960F-00C04F8EE628", SetInterest, GetEvents, GetInfo)
struct ISpEventSink : IUnknown {
    virtual HRESULT AddEvents(mbi::in<SPEVENT, mbi::times(2)> events, ULONG count) = 0;
    virtual HRESULT GetEventInterest(uint64_t *out) = 0;
};
MBI_INTERFACE(ISpEventSink, IUnknown, "BE7A9CC9-5F9E-11D2-960F-00C04F8EE628", AddEvents, GetEventInterest)
struct ISpStreamFormat : IStream { virtual HRESULT GetFormat(GUID *id, mbi::out<void *> wave) = 0; };
MBI_INTERFACE(ISpStreamFormat, IStream, "BED530BE-2606-4F4D-A1C0-54C5CDA5566F", GetFormat)
struct ISpStream : ISpStreamFormat {
    virtual HRESULT SetBaseStream(IStream *stream, const GUID *id, WaveIn wave) = 0;
    virtual HRESULT GetBaseStream(IStream **out) = 0;
    virtual HRESULT BindToFile(const WCHAR *name, int32_t mode, const GUID *id, WaveIn wave, uint64_t events) = 0;
    virtual HRESULT Close() = 0;
};
MBI_INTERFACE(ISpStream, ISpStreamFormat, "12E3CCA9-7518-44C5-A5E7-BA5A79CB929E", SetBaseStream, GetBaseStream, BindToFile, Close)
struct ISpAudio : ISpStreamFormat {
    virtual HRESULT SetState(int32_t state, uint64_t reserved) = 0;
    virtual HRESULT SetFormat(const GUID *id, WaveIn wave) = 0;
    virtual HRESULT GetStatus(SPAUDIOSTATUS *out) = 0;
    virtual HRESULT SetBufferInfo(const SPAUDIOBUFFERINFO *info) = 0;
    virtual HRESULT GetBufferInfo(SPAUDIOBUFFERINFO *out) = 0;
    virtual HRESULT GetDefaultFormat(GUID *id, mbi::out<void *> wave) = 0;
    virtual HANDLE EventHandle() = 0;
    virtual HRESULT GetVolumeLevel(ULONG *out) = 0;
    virtual HRESULT SetVolumeLevel(ULONG level) = 0;
    virtual HRESULT GetBufferNotifySize(ULONG *out) = 0;
    virtual HRESULT SetBufferNotifySize(ULONG size) = 0;
};
MBI_INTERFACE(ISpAudio, ISpStreamFormat, "C05C768F-FAE8-4EC2-8E07-338321C12452", SetState, SetFormat, GetStatus, SetBufferInfo, GetBufferInfo, GetDefaultFormat, EventHandle, GetVolumeLevel, SetVolumeLevel, GetBufferNotifySize, SetBufferNotifySize)
struct ISpMMSysAudio : ISpAudio {
    virtual HRESULT GetDeviceId(UINT *out) = 0;
    virtual HRESULT SetDeviceId(UINT id) = 0;
    virtual HRESULT GetMMHandle(mbi::out<HANDLE> out) = 0;
    virtual HRESULT GetLineId(UINT *out) = 0;
    virtual HRESULT SetLineId(UINT id) = 0;
};
MBI_INTERFACE(ISpMMSysAudio, ISpAudio, "15806F6E-1D70-4B48-98E6-3B1A007509AB", GetDeviceId, SetDeviceId, GetMMHandle, GetLineId, SetLineId)
struct ISpDataKey : IUnknown {
    virtual HRESULT SetData(const WCHAR *name, ULONG size, mbi::in<BYTE, mbi::times(2)> data) = 0;
    virtual HRESULT GetData(const WCHAR *name, ULONG *size, mbi::out<BYTE, mbi::at(2)> data) = 0;
    virtual HRESULT SetStringValue(const WCHAR *name, const WCHAR *value) = 0;
    virtual HRESULT GetStringValue(const WCHAR *name, mbi::out<WCHAR *> out) = 0;
    virtual HRESULT SetDWORD(const WCHAR *name, DWORD value) = 0;
    virtual HRESULT GetDWORD(const WCHAR *name, DWORD *out) = 0;
    virtual HRESULT OpenKey(const WCHAR *name, ISpDataKey **out) = 0;
    virtual HRESULT CreateKey(const WCHAR *name, ISpDataKey **out) = 0;
    virtual HRESULT DeleteKey(const WCHAR *name) = 0;
    virtual HRESULT DeleteValue(const WCHAR *name) = 0;
    virtual HRESULT EnumKeys(ULONG index, mbi::out<WCHAR *> out) = 0;
    virtual HRESULT EnumValues(ULONG index, mbi::out<WCHAR *> out) = 0;
};
MBI_INTERFACE(ISpDataKey, IUnknown, "14056581-E16C-11D2-BB90-00C04F8EE6C0", SetData, GetData, SetStringValue, GetStringValue, SetDWORD, GetDWORD, OpenKey, CreateKey, DeleteKey, DeleteValue, EnumKeys, EnumValues)
struct ISpRegDataKey : ISpDataKey { virtual HRESULT SetKey(HANDLE key, BOOL read_only) = 0; };
MBI_INTERFACE(ISpRegDataKey, ISpDataKey, "92A66E2B-C830-4149-83DF-6FC2BA1E7A5B", SetKey)
struct ISpObjectToken : ISpDataKey {
    virtual HRESULT SetId(const WCHAR *category, const WCHAR *id, BOOL create) = 0;
    virtual HRESULT GetId(mbi::out<WCHAR *> out) = 0;
    virtual HRESULT GetCategory(ISpObjectTokenCategory **out) = 0;
    virtual HRESULT CreateInstance(IUnknown *outer, DWORD context, const GUID &iid, mbi::any out) = 0;
    virtual HRESULT GetStorageFileName(const GUID *caller, const WCHAR *value, const WCHAR *format, ULONG folder, mbi::out<WCHAR *> out) = 0;
    virtual HRESULT RemoveStorageFileName(const GUID *caller, const WCHAR *value, BOOL file) = 0;
    virtual HRESULT Remove(const GUID *caller) = 0;
    virtual HRESULT IsUISupported(const WCHAR *type, HANDLE extra, ULONG size, IUnknown *object, BOOL *out) = 0;
    virtual HRESULT DisplayUI(HANDLE window, const WCHAR *title, const WCHAR *type, HANDLE extra, ULONG size, IUnknown *object) = 0;
    virtual HRESULT MatchesAttributes(const WCHAR *attributes, BOOL *out) = 0;
};
MBI_INTERFACE(ISpObjectToken, ISpDataKey, "14056589-E16C-11D2-BB90-00C04F8EE6C0", SetId, GetId, GetCategory, CreateInstance, GetStorageFileName, RemoveStorageFileName, Remove, IsUISupported, DisplayUI, MatchesAttributes)
struct ISpObjectTokenCategory : ISpDataKey {
    virtual HRESULT SetId(const WCHAR *id, BOOL create) = 0;
    virtual HRESULT GetId(mbi::out<WCHAR *> out) = 0;
    virtual HRESULT GetDataKey(int32_t location, ISpDataKey **out) = 0;
    virtual HRESULT EnumTokens(const WCHAR *required, const WCHAR *optional, IEnumSpObjectTokens **out) = 0;
    virtual HRESULT SetDefaultTokenId(const WCHAR *id) = 0;
    virtual HRESULT GetDefaultTokenId(mbi::out<WCHAR *> out) = 0;
};
MBI_INTERFACE(ISpObjectTokenCategory, ISpDataKey, "2D3D3845-39AF-4850-BBF9-40B49780011D", SetId, GetId, GetDataKey, EnumTokens, SetDefaultTokenId, GetDefaultTokenId)
struct IEnumSpObjectTokens : IUnknown {
    virtual HRESULT Next(ULONG count, mbi::out<ISpObjectToken *, mbi::times(1)> to, ULONG *got) = 0;
    virtual HRESULT Skip(ULONG count) = 0;
    virtual HRESULT Reset() = 0;
    virtual HRESULT Clone(IEnumSpObjectTokens **out) = 0;
    virtual HRESULT Item(ULONG index, ISpObjectToken **out) = 0;
    virtual HRESULT GetCount(ULONG *out) = 0;
};
MBI_INTERFACE(IEnumSpObjectTokens, IUnknown, "06B64F9E-7FDA-11D2-B4F2-00C04F797396", Next, Skip, Reset, Clone, Item, GetCount)
struct ISpObjectWithToken : IUnknown { virtual HRESULT SetObjectToken(ISpObjectToken *token) = 0; virtual HRESULT GetObjectToken(ISpObjectToken **out) = 0; };
MBI_INTERFACE(ISpObjectWithToken, IUnknown, "5B559F40-E952-11D2-BB91-00C04F8EE6C0", SetObjectToken, GetObjectToken)
struct ISpTTSEngineSite : ISpEventSink {
    virtual DWORD GetActions() = 0;
    virtual HRESULT Write(mbi::in<BYTE, mbi::times(2)> data, ULONG size, ULONG *written) = 0;
    virtual HRESULT GetRate(int32_t *out) = 0;
    virtual HRESULT GetVolume(WORD *out) = 0;
    virtual HRESULT GetSkipInfo(int32_t *type, int32_t *count) = 0;
    virtual HRESULT CompleteSkip(int32_t skipped) = 0;
};
MBI_INTERFACE(ISpTTSEngineSite, ISpEventSink, "9880499B-CCE9-11D2-B503-00C04F797396", GetActions, Write, GetRate, GetVolume, GetSkipInfo, CompleteSkip)
struct ISpTTSEngine : IUnknown {
    // SPVTEXTFRAG is a list, which is read and made by its places.
    virtual HRESULT Speak(DWORD flags, const GUID *id, WaveIn wave, HANDLE fragments, ISpTTSEngineSite *site) = 0;
    virtual HRESULT GetOutputFormat(const GUID *wanted_id, WaveIn wanted, GUID *id, mbi::out<void *> wave) = 0;
};
MBI_INTERFACE(ISpTTSEngine, IUnknown, "A74D7C8E-4CC5-4F2F-A6EB-804DEE18500E", Speak, GetOutputFormat)
struct ISpVoice : ISpEventSource {
    virtual HRESULT SetOutput(IUnknown *output, BOOL allow_format_changes) = 0;
    virtual HRESULT GetOutputObjectToken(ISpObjectToken **out) = 0;
    virtual HRESULT GetOutputStream(ISpStreamFormat **out) = 0;
    virtual HRESULT Pause() = 0;
    virtual HRESULT Resume() = 0;
    virtual HRESULT SetVoice(ISpObjectToken *token) = 0;
    virtual HRESULT GetVoice(ISpObjectToken **out) = 0;
    virtual HRESULT Speak(const WCHAR *text, DWORD flags, ULONG *number) = 0;
    virtual HRESULT SpeakStream(IStream *stream, DWORD flags, ULONG *number) = 0;
    virtual HRESULT GetStatus(SPVOICESTATUS *out, mbi::out<WCHAR *> bookmark) = 0;
    virtual HRESULT Skip(const WCHAR *type, int32_t count, ULONG *skipped) = 0;
    virtual HRESULT SetPriority(int32_t priority) = 0;
    virtual HRESULT GetPriority(int32_t *out) = 0;
    virtual HRESULT SetAlertBoundary(int32_t boundary) = 0;
    virtual HRESULT GetAlertBoundary(int32_t *out) = 0;
    virtual HRESULT SetRate(int32_t rate) = 0;
    virtual HRESULT GetRate(int32_t *out) = 0;
    virtual HRESULT SetVolume(WORD volume) = 0;
    virtual HRESULT GetVolume(WORD *out) = 0;
    virtual HRESULT WaitUntilDone(ULONG milliseconds) = 0;
    virtual HRESULT SetSyncSpeakTimeout(ULONG milliseconds) = 0;
    virtual HRESULT GetSyncSpeakTimeout(ULONG *out) = 0;
    virtual HANDLE SpeakCompleteEvent() = 0;
    virtual HRESULT IsUISupported(const WCHAR *type, HANDLE extra, ULONG size, BOOL *out) = 0;
    virtual HRESULT DisplayUI(HANDLE window, const WCHAR *title, const WCHAR *type, HANDLE extra, ULONG size) = 0;
};
MBI_INTERFACE(ISpVoice, ISpEventSource, "6C44DF74-72B9-4992-A1EC-EF996E0422D4", SetOutput, GetOutputObjectToken, GetOutputStream, Pause, Resume, SetVoice, GetVoice, Speak, SpeakStream, GetStatus, Skip, SetPriority, GetPriority, SetAlertBoundary,
    GetAlertBoundary, SetRate, GetRate, SetVolume, GetVolume, WaitUntilDone, SetSyncSpeakTimeout, GetSyncSpeakTimeout, SpeakCompleteEvent, IsUISupported, DisplayUI)

// For scripts.

MBI_FORWARD(ISpeechDataKey) MBI_FORWARD(ISpeechObjectToken) MBI_FORWARD(ISpeechObjectTokens) MBI_FORWARD(ISpeechObjectTokenCategory) MBI_FORWARD(ISpeechWaveFormatEx) MBI_FORWARD(ISpeechAudioFormat) MBI_FORWARD(ISpeechBaseStream)
MBI_FORWARD(ISpeechFileStream) MBI_FORWARD(ISpeechMemoryStream) MBI_FORWARD(ISpeechVoiceStatus) MBI_FORWARD(ISpeechVoice)
struct ISpeechDataKey : IDispatch {
    virtual HRESULT SetBinaryValue(const WCHAR *name, VARIANT value) = 0;
    virtual HRESULT GetBinaryValue(const WCHAR *name, mbi::out<VARIANT> out) = 0;
    virtual HRESULT SetStringValue(const WCHAR *name, const WCHAR *value) = 0;
    virtual HRESULT GetStringValue(const WCHAR *name, mbi::out<WCHAR *> out) = 0;
    virtual HRESULT SetLongValue(const WCHAR *name, int32_t value) = 0;
    virtual HRESULT GetLongValue(const WCHAR *name, int32_t *out) = 0;
    virtual HRESULT OpenKey(const WCHAR *name, ISpeechDataKey **out) = 0;
    virtual HRESULT CreateKey(const WCHAR *name, ISpeechDataKey **out) = 0;
    virtual HRESULT DeleteKey(const WCHAR *name) = 0;
    virtual HRESULT DeleteValue(const WCHAR *name) = 0;
    virtual HRESULT EnumKeys(int32_t index, mbi::out<WCHAR *> out) = 0;
    virtual HRESULT EnumValues(int32_t index, mbi::out<WCHAR *> out) = 0;
};
DUAL(ISpeechDataKey, IDispatch, "CE17C09B-4EFA-44D5-A4C9-59D9585AB0CD", SetBinaryValue, GetBinaryValue, SetStringValue, GetStringValue, SetLongValue, GetLongValue, OpenKey, CreateKey, DeleteKey, DeleteValue, EnumKeys, EnumValues)
struct ISpeechObjectToken : IDispatch {
    virtual HRESULT get_Id(mbi::out<WCHAR *> out) = 0;
    virtual HRESULT get_DataKey(ISpeechDataKey **out) = 0;
    virtual HRESULT get_Category(ISpeechObjectTokenCategory **out) = 0;
    virtual HRESULT GetDescription(int32_t locale, mbi::out<WCHAR *> out) = 0;
    virtual HRESULT SetId(const WCHAR *id, const WCHAR *category, VARIANT_BOOL create) = 0;
    virtual HRESULT GetAttribute(const WCHAR *name, mbi::out<WCHAR *> out) = 0;
    virtual HRESULT CreateInstance(IUnknown *outer, int32_t context, IUnknown **out) = 0;
    virtual HRESULT Remove(const WCHAR *caller) = 0;
    virtual HRESULT GetStorageFileName(const WCHAR *caller, const WCHAR *key, const WCHAR *name, int32_t folder, mbi::out<WCHAR *> out) = 0;
    virtual HRESULT RemoveStorageFileName(const WCHAR *caller, const WCHAR *key, VARIANT_BOOL file) = 0;
    virtual HRESULT IsUISupported(const WCHAR *type, mbi::in<VARIANT> extra, IUnknown *object, VARIANT_BOOL *out) = 0;
    virtual HRESULT DisplayUI(int32_t window, const WCHAR *title, const WCHAR *type, mbi::in<VARIANT> extra, IUnknown *object) = 0;
    virtual HRESULT MatchesAttributes(const WCHAR *attributes, VARIANT_BOOL *out) = 0;
};
template <> struct In<IUnknown *> { Ref<IUnknown> v; HRESULT take(const VARIANT &a) { void *p = nullptr; HRESULT r = to_object(a, mbi::iid<IUnknown>, &p); v = Ref<IUnknown>(static_cast<IUnknown *>(p)); return r; } IUnknown *get() { return v.get(); } };
template <> struct In<mbi::in<VARIANT>> { VARIANT v; HRESULT take(const VARIANT &a) { v = a; return S_OK; } mbi::in<VARIANT> get() { return { &v }; } };
DUAL(ISpeechObjectToken, IDispatch, "C74A3ADC-B727-4500-A84A-B526721C8B8C", get_Id, get_DataKey, get_Category, GetDescription, SetId, GetAttribute, CreateInstance, Remove, GetStorageFileName, RemoveStorageFileName, IsUISupported, DisplayUI, MatchesAttributes)
struct ISpeechObjectTokens : IDispatch { virtual HRESULT get_Count(int32_t *out) = 0; virtual HRESULT Item(int32_t index, ISpeechObjectToken **out) = 0; virtual HRESULT get__NewEnum(IUnknown **out) = 0; };
DUAL(ISpeechObjectTokens, IDispatch, "9285B776-2E7B-4BC0-B53E-580EB6FA967F", get_Count, Item, get__NewEnum)
struct ISpeechObjectTokenCategory : IDispatch {
    virtual HRESULT get_Id(mbi::out<WCHAR *> out) = 0;
    virtual HRESULT put_Default(const WCHAR *id) = 0;
    virtual HRESULT get_Default(mbi::out<WCHAR *> out) = 0;
    virtual HRESULT SetId(const WCHAR *id, VARIANT_BOOL create) = 0;
    virtual HRESULT GetDataKey(int32_t location, ISpeechDataKey **out) = 0;
    virtual HRESULT EnumerateTokens(const WCHAR *required, const WCHAR *optional, ISpeechObjectTokens **out) = 0;
};
DUAL(ISpeechObjectTokenCategory, IDispatch, "CA7EAC50-2D01-4145-86D4-5AE7D70F4469", get_Id, put_Default, get_Default, SetId, GetDataKey, EnumerateTokens)
struct ISpeechWaveFormatEx : IDispatch { PROPERTY(int16_t *, int16_t, FormatTag) PROPERTY(int16_t *, int16_t, Channels) NUMBER_PROPERTY(SamplesPerSec) NUMBER_PROPERTY(AvgBytesPerSec) PROPERTY(int16_t *, int16_t, BlockAlign) PROPERTY(int16_t *, int16_t, BitsPerSample) PROPERTY(mbi::out<VARIANT>, VARIANT, ExtraData) };
DUAL(ISpeechWaveFormatEx, IDispatch, "7A1EF0D5-1581-4741-88E4-209A49F11A10", RW(FormatTag), RW(Channels), RW(SamplesPerSec), RW(AvgBytesPerSec), RW(BlockAlign), RW(BitsPerSample), RW(ExtraData))
struct ISpeechAudioFormat : IDispatch { NUMBER_PROPERTY(Type) TEXT_PROPERTY(Guid) virtual HRESULT GetWaveFormatEx(ISpeechWaveFormatEx **out) = 0; virtual HRESULT SetWaveFormatEx(ISpeechWaveFormatEx *wave) = 0; };
DUAL(ISpeechAudioFormat, IDispatch, "E6E9C590-3E18-40E3-8299-061F98BDE7C7", RW(Type), RW(Guid), GetWaveFormatEx, SetWaveFormatEx)
struct ISpeechBaseStream : IDispatch {
    virtual HRESULT get_Format(ISpeechAudioFormat **out) = 0;
    virtual HRESULT putref_Format(ISpeechAudioFormat *format) = 0;
    virtual HRESULT Read(mbi::out<VARIANT> to, int32_t size, int32_t *read) = 0;
    virtual HRESULT Write(VARIANT from, int32_t *written) = 0;
    virtual HRESULT Seek(VARIANT by, int32_t from, mbi::out<VARIANT> now) = 0;
};
template <> struct In<mbi::out<VARIANT>> { VARIANT v; HRESULT take(const VARIANT &) { return DISP_E_TYPEMISMATCH; } mbi::out<VARIANT> get() { return { &v }; } };     // Read has its result in an argument, which late binding doesn't have here
DUAL(ISpeechBaseStream, IDispatch, "6450336F-7D49-4CED-8097-49D6DEE37294", get_Format, putref_Format, Read, Write, Seek)
struct ISpeechFileStream : ISpeechBaseStream { virtual HRESULT Open(const WCHAR *name, int32_t mode, VARIANT_BOOL events) = 0; virtual HRESULT Close() = 0; };
DUAL(ISpeechFileStream, ISpeechBaseStream, "AF67F125-AB39-4E93-B4A2-CC2E66E182A7", Open, Close)
struct ISpeechMemoryStream : ISpeechBaseStream { virtual HRESULT SetData(VARIANT data) = 0; virtual HRESULT GetData(mbi::out<VARIANT> out) = 0; };
DUAL(ISpeechMemoryStream, ISpeechBaseStream, "EEB14B68-808B-4ABE-A5EA-B51DA7588008", SetData, GetData)
struct ISpeechVoiceStatus : IDispatch {
    virtual HRESULT get_CurrentStreamNumber(int32_t *out) = 0;
    virtual HRESULT get_LastStreamNumberQueued(int32_t *out) = 0;
    virtual HRESULT get_LastHResult(int32_t *out) = 0;
    virtual HRESULT get_RunningState(int32_t *out) = 0;
    virtual HRESULT get_InputWordPosition(int32_t *out) = 0;
    virtual HRESULT get_InputWordLength(int32_t *out) = 0;
    virtual HRESULT get_InputSentencePosition(int32_t *out) = 0;
    virtual HRESULT get_InputSentenceLength(int32_t *out) = 0;
    virtual HRESULT get_LastBookmark(mbi::out<WCHAR *> out) = 0;
    virtual HRESULT get_LastBookmarkId(int32_t *out) = 0;
    virtual HRESULT get_PhonemeId(int16_t *out) = 0;
    virtual HRESULT get_VisemeId(int16_t *out) = 0;
};
DUAL(ISpeechVoiceStatus, IDispatch, "8BE47B07-57F6-11D2-9EEE-00C04F797396", get_CurrentStreamNumber, get_LastStreamNumberQueued, get_LastHResult, get_RunningState, get_InputWordPosition, get_InputWordLength, get_InputSentencePosition,
    get_InputSentenceLength, get_LastBookmark, get_LastBookmarkId, get_PhonemeId, get_VisemeId)
struct ISpeechVoice : IDispatch {
    virtual HRESULT get_Status(ISpeechVoiceStatus **out) = 0;
    virtual HRESULT get_Voice(ISpeechObjectToken **out) = 0;
    virtual HRESULT putref_Voice(ISpeechObjectToken *voice) = 0;
    virtual HRESULT get_AudioOutput(ISpeechObjectToken **out) = 0;
    virtual HRESULT putref_AudioOutput(ISpeechObjectToken *output) = 0;
    virtual HRESULT get_AudioOutputStream(ISpeechBaseStream **out) = 0;
    virtual HRESULT putref_AudioOutputStream(ISpeechBaseStream *stream) = 0;
    NUMBER_PROPERTY(Rate) NUMBER_PROPERTY(Volume)
    virtual HRESULT put_AllowAudioOutputFormatChangesOnNextSet(VARIANT_BOOL allow) = 0;
    virtual HRESULT get_AllowAudioOutputFormatChangesOnNextSet(VARIANT_BOOL *out) = 0;
    NUMBER_PROPERTY(EventInterests)
    virtual HRESULT put_Priority(int32_t v) = 0;
    virtual HRESULT get_Priority(int32_t *out) = 0;
    virtual HRESULT put_AlertBoundary(int32_t v) = 0;
    virtual HRESULT get_AlertBoundary(int32_t *out) = 0;
    virtual HRESULT put_SynchronousSpeakTimeout(int32_t v) = 0;
    virtual HRESULT get_SynchronousSpeakTimeout(int32_t *out) = 0;
    virtual HRESULT Speak(const WCHAR *text, int32_t flags, int32_t *number) = 0;
    virtual HRESULT SpeakStream(ISpeechBaseStream *stream, int32_t flags, int32_t *number) = 0;
    virtual HRESULT Pause() = 0;
    virtual HRESULT Resume() = 0;
    virtual HRESULT Skip(const WCHAR *type, int32_t count, int32_t *skipped) = 0;
    virtual HRESULT GetVoices(const WCHAR *required, const WCHAR *optional, ISpeechObjectTokens **out) = 0;
    virtual HRESULT GetAudioOutputs(const WCHAR *required, const WCHAR *optional, ISpeechObjectTokens **out) = 0;
    virtual HRESULT WaitUntilDone(int32_t milliseconds, VARIANT_BOOL *out) = 0;
    virtual HRESULT SpeakCompleteEvent(int32_t *out) = 0;
    virtual HRESULT IsUISupported(const WCHAR *type, mbi::in<VARIANT> extra, VARIANT_BOOL *out) = 0;
    virtual HRESULT DisplayUI(int32_t window, const WCHAR *title, const WCHAR *type, mbi::in<VARIANT> extra) = 0;
};
DUAL(ISpeechVoice, IDispatch, "269316D8-57BD-11D2-9EEE-00C04F797396", get_Status, get_Voice, putref_Voice, get_AudioOutput, putref_AudioOutput, get_AudioOutputStream, putref_AudioOutputStream, RW(Rate), RW(Volume),
    put_AllowAudioOutputFormatChangesOnNextSet, get_AllowAudioOutputFormatChangesOnNextSet, RW(EventInterests), put_Priority, get_Priority, put_AlertBoundary, get_AlertBoundary, put_SynchronousSpeakTimeout, get_SynchronousSpeakTimeout,
    Speak, SpeakStream, Pause, Resume, Skip, GetVoices, GetAudioOutputs, WaitUntilDone, SpeakCompleteEvent, IsUISupported, DisplayUI)

namespace speech {
constexpr HRESULT UNINITIALIZED = hr(0x80045001), ALREADY_INITIALIZED = hr(0x80045002), UNSUPPORTED_FORMAT = hr(0x80045003), INVALID_FLAGS = hr(0x80045004), END_OF_STREAM = 0x00045005, INVALID_WAV_FILE = hr(0x80045025), STREAM_CLOSED = hr(0x80045038),
    NO_MORE_ITEMS = hr(0x80045039), NOT_FOUND = hr(0x8004503A), INVALID_AUDIO_STATE = hr(0x8004503B), INVALID_REGISTRY_KEY = hr(0x80045040), INVALID_TOKEN_ID = hr(0x80045041), XML_BAD_SYNTAX = hr(0x80045042), RECOGNIZER_NOT_FOUND = hr(0x80045077),
    AUDIO_NOT_FOUND = hr(0x80045078);
extern const GUID WAVE_FORMAT, TEXT_FORMAT;                 // SPDFID_WaveFormatEx and SPDFID_Text
constexpr const char16_t *VOICES = u"HKEY_LOCAL_MACHINE\\SOFTWARE\\Microsoft\\Speech\\Voices", *OUTPUTS = u"HKEY_LOCAL_MACHINE\\SOFTWARE\\Microsoft\\Speech\\AudioOutput";
HRESULT give_wave(const Wave &w, mbi::out<void *> out);     // from CoTaskMemAlloc
bool read_wave(ISpStreamFormat *stream, GUID &id, Wave &w);

// The Mac's part.
struct Voice { std::u16string identifier, name, language; int gender; DWORD lcid; std::u16string token; };       // gender 1 male, 2 female
void put_voices();                                          // in the registry, once in each process
std::u16string default_voice();
uint32_t language_number(const std::u16string &name);         // 0 if it has none                             // its token's id
struct Mark { bool sentence; size_t at, length; uint64_t offset; };         // in units of the text; the offset in samples
struct Spoken { std::vector<float> samples; double rate = 22050; std::vector<Mark> marks; };
// `rate` and `pitch` go from -10 to 10, as SAPI's do.
bool synthesize(const std::u16string &text, const std::u16string &voice, int rate, int pitch, Spoken &out);
class Converter {                                           // of sound that comes in parts
    void *converter = nullptr;
    Wave from, to;
public:
    Converter(const Wave &from, const Wave &to);
    ~Converter();
    Converter(const Converter &) = delete;
    bool good() const { return from == to || converter; }
    std::string turn(const void *data, size_t size, bool last);
};

// Tokens.
Ref<ISpObjectToken> open_token(const std::u16string &id);
std::vector<Ref<ISpObjectToken>> find_tokens(const std::u16string &category, const std::u16string &required, const std::u16string &optional, HRESULT &error);
std::u16string token_text(ISpObjectToken *t, const std::u16string &value, const std::u16string &below = u"");
std::u16string token_id(ISpObjectToken *t);
HRESULT speech_tokens(const std::u16string &category, const WCHAR *required, const WCHAR *optional, ISpeechObjectTokens **out);
Ref<ISpeechObjectToken> for_scripts(const Ref<ISpObjectToken> &t);

// Streams.
Ref<ISpMMSysAudio> new_device();
// The device of an object that is one of ours, or nothing.
struct Sound {                                              // what a voice asks of a device beyond ISpAudio
    virtual ~Sound() = default;
    virtual HRESULT open() = 0;
    // Queues it, and waits while too much waits. `during` is called again and again; the end if it says no.
    virtual HRESULT play(const void *data, size_t size, const std::function<bool()> &during) = 0;
    virtual HRESULT finish(const std::function<bool()> &during) = 0;
    virtual void stop() = 0;
    virtual void pause(bool on) = 0;
    virtual uint64_t played() = 0;                          // bytes since it is there
    virtual uint64_t written() = 0;
    virtual void use(const Wave &w) = 0;
};
Sound *sound_of(IUnknown *o);
HRESULT stream_class(const GUID &clsid, const GUID &iid, mbi::any out);
HRESULT token_class(const GUID &clsid, const GUID &iid, mbi::any out);
extern const GUID OWN_ENGINE;
} // namespace speech
HRESULT sapi_class(const GUID &clsid, const GUID &iid, mbi::any out);
std::vector<mbi_interface> speech_interfaces();
std::vector<mbi_structure> speech_structures();
// A function of the program's by its address.
template <class R, class... A> R call_address(uint64_t at, A... a) {
    uint64_t values[] = { as_value(a)..., 0 };
    return static_cast<R>(host->call_program(at, mbi::function<R (*)(A...)>::named_types.at, values));
}
