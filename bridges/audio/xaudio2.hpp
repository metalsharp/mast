// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// XAudio2's interfaces and structures, versions 2.0 to 2.9, and XAPO's, from Microsoft's documentation of xaudio2.h,
// xapo.h, xaudio2fx.h and xapofx.h. The structures are packed, as they are there.
#pragma once
#include "engine.hpp"

MBI_FORWARD(IXAudio2) MBI_FORWARD(IXAudio2Extension) MBI_FORWARD(IXAudio27) MBI_FORWARD(IXAudio2EngineCallback) MBI_FORWARD(IXAudio2Voice)
MBI_FORWARD(IXAudio2SourceVoice) MBI_FORWARD(IXAudio2SubmixVoice) MBI_FORWARD(IXAudio2MasteringVoice) MBI_FORWARD(IXAudio2VoiceCallback)
MBI_FORWARD(IXAudio20) MBI_FORWARD(IXAudio21) MBI_FORWARD(IXAudio20Voice) MBI_FORWARD(IXAudio20SourceVoice) MBI_FORWARD(IXAudio20VoiceCallback)
MBI_FORWARD(IXAudio27SourceVoice) MBI_FORWARD(IXAPO) MBI_FORWARD(IXAPOParameters)

#pragma pack(push, 1)
struct XAUDIO2_BUFFER { UINT Flags, AudioBytes; const BYTE *pAudioData; UINT PlayBegin, PlayLength, LoopBegin, LoopLength, LoopCount; void *pContext; };
struct XAUDIO2_BUFFER_WMA { const UINT *pDecodedPacketCumulativeBytes; UINT PacketCount; };
struct XAUDIO2_VOICE_STATE { void *pCurrentBufferContext; UINT BuffersQueued; uint64_t SamplesPlayed; };
struct XAUDIO2_SEND_DESCRIPTOR { UINT Flags; IXAudio2Voice *pOutputVoice; };
struct XAUDIO2_VOICE_SENDS { UINT SendCount; XAUDIO2_SEND_DESCRIPTOR *pSends; };
struct XAUDIO20_VOICE_SENDS { UINT OutputCount; IXAudio20Voice **pOutputVoices; };       // of 2.0 to 2.3
struct XAUDIO2_EFFECT_DESCRIPTOR { IUnknown *pEffect; BOOL InitialState; UINT OutputChannels; };
struct XAUDIO2_EFFECT_CHAIN { UINT EffectCount; XAUDIO2_EFFECT_DESCRIPTOR *pEffectDescriptors; };
struct XAUDIO2_FILTER_PARAMETERS { UINT Type; float Frequency, OneOverQ; };
struct XAUDIO2_VOICE_DETAILS { UINT CreationFlags, ActiveFlags, InputChannels, InputSampleRate; };
struct XAUDIO2_PERFORMANCE_DATA { uint64_t AudioCyclesSinceLastQuery, TotalCyclesSinceLastQuery; UINT MinimumCyclesPerQuantum, MaximumCyclesPerQuantum, MemoryUsageInBytes, CurrentLatencyInSamples, GlitchesSinceEngineStarted, ActiveSourceVoiceCount, TotalSourceVoiceCount, ActiveSubmixVoiceCount, ActiveResamplerCount, ActiveMatrixMixCount, ActiveXmaSourceVoices, ActiveXmaStreams; };
// Of 2.0 to 2.2.
struct XAUDIO20_PERFORMANCE_DATA { uint64_t AudioCyclesSinceLastQuery, TotalCyclesSinceLastQuery; UINT MinimumCyclesPerQuantum, MaximumCyclesPerQuantum, MemoryUsageInBytes, CurrentLatencyInSamples, GlitchesSinceEngineStarted, ActiveSourceVoiceCount, TotalSourceVoiceCount, ActiveSubmixVoiceCount, TotalSubmixVoiceCount, ActiveXmaSourceVoices, ActiveXmaStreams; };
struct XAUDIO2_DEVICE_DETAILS { WCHAR DeviceID[256], DisplayName[256]; UINT Role; WAVEFORMATEXTENSIBLE OutputFormat; };
struct XAPO_REGISTRATION_PROPERTIES { GUID clsid; WCHAR FriendlyName[256], CopyrightInfo[256]; UINT MajorVersion, MinorVersion, Flags, MinInputBufferCount, MaxInputBufferCount, MinOutputBufferCount, MaxOutputBufferCount; };
struct XAPO_LOCKFORPROCESS_PARAMETERS { const WAVEFORMATEX *pFormat; UINT MaxFrameCount; };
struct XAPO_PROCESS_BUFFER_PARAMETERS { void *pBuffer; UINT BufferFlags, ValidFrameCount; };
struct XAUDIO2FX_VOLUMEMETER_LEVELS { float *pPeakLevels, *pRMSLevels; UINT ChannelCount; };
#pragma pack(pop)
MBI_STRUCTURE(XAUDIO2_BUFFER, "pack=1 Flags:u32 AudioBytes:u32 pAudioData:ptr PlayBegin:u32 PlayLength:u32 LoopBegin:u32 LoopLength:u32 LoopCount:u32 pContext:ptr")
MBI_STRUCTURE(XAUDIO2_BUFFER_WMA, "pack=1 pDecodedPacketCumulativeBytes:ptr PacketCount:u32")
MBI_STRUCTURE(XAUDIO2_VOICE_STATE, "pack=1 pCurrentBufferContext:ptr BuffersQueued:u32 SamplesPlayed:u64")
MBI_STRUCTURE(XAUDIO2_SEND_DESCRIPTOR, "pack=1 Flags:u32 pOutputVoice:object:IXAudio2Voice")
MBI_STRUCTURE(XAUDIO2_VOICE_SENDS, "pack=1 SendCount:u32 pSends:ptr>XAUDIO2_SEND_DESCRIPTOR*SendCount")
MBI_STRUCTURE(XAUDIO20_VOICE_SENDS, "pack=1 OutputCount:u32 pOutputVoices:ptr>object:IXAudio20Voice*OutputCount")
MBI_STRUCTURE(XAUDIO2_EFFECT_DESCRIPTOR, "pack=1 pEffect:object:IUnknown InitialState:u32 OutputChannels:u32")
MBI_STRUCTURE(XAUDIO2_EFFECT_CHAIN, "pack=1 EffectCount:u32 pEffectDescriptors:ptr>XAUDIO2_EFFECT_DESCRIPTOR*EffectCount")
MBI_STRUCTURE(XAPO_LOCKFORPROCESS_PARAMETERS, "pack=1 pFormat:ptr MaxFrameCount:u32")
MBI_STRUCTURE(XAPO_PROCESS_BUFFER_PARAMETERS, "pack=1 pBuffer:ptr BufferFlags:u32 ValidFrameCount:u32")
static_assert(sizeof(XAUDIO2_BUFFER) == 44 && sizeof(XAUDIO2_VOICE_STATE) == 20 && sizeof(XAUDIO2_EFFECT_DESCRIPTOR) == 16 && sizeof(XAPO_REGISTRATION_PROPERTIES) == 1068);

struct IXAudio2EngineCallback {
    virtual void OnProcessingPassStart() = 0;
    virtual void OnProcessingPassEnd() = 0;
    virtual void OnCriticalError(HRESULT error) = 0;
};
struct IXAudio2VoiceCallback {
    virtual void OnVoiceProcessingPassStart(UINT bytes) = 0;
    virtual void OnVoiceProcessingPassEnd() = 0;
    virtual void OnStreamEnd() = 0;
    virtual void OnBufferStart(void *context) = 0;
    virtual void OnBufferEnd(void *context) = 0;
    virtual void OnLoopEnd(void *context) = 0;
    virtual void OnVoiceError(void *context, HRESULT error) = 0;
};
struct IXAudio2Voice {
    virtual void GetVoiceDetails(XAUDIO2_VOICE_DETAILS *out) = 0;
    virtual HRESULT SetOutputVoices(const XAUDIO2_VOICE_SENDS *sends) = 0;
    virtual HRESULT SetEffectChain(const XAUDIO2_EFFECT_CHAIN *chain) = 0;
    virtual HRESULT EnableEffect(UINT index, UINT set) = 0;
    virtual HRESULT DisableEffect(UINT index, UINT set) = 0;
    virtual void GetEffectState(UINT index, BOOL *enabled) = 0;
    virtual HRESULT SetEffectParameters(UINT index, const void *parameters, UINT size, UINT set) = 0;
    virtual HRESULT GetEffectParameters(UINT index, void *parameters, UINT size) = 0;
    virtual HRESULT SetFilterParameters(const XAUDIO2_FILTER_PARAMETERS *p, UINT set) = 0;
    virtual void GetFilterParameters(XAUDIO2_FILTER_PARAMETERS *p) = 0;
    virtual HRESULT SetOutputFilterParameters(IXAudio2Voice *to, const XAUDIO2_FILTER_PARAMETERS *p, UINT set) = 0;
    virtual void GetOutputFilterParameters(IXAudio2Voice *to, XAUDIO2_FILTER_PARAMETERS *p) = 0;
    virtual HRESULT SetVolume(float volume, UINT set) = 0;
    virtual void GetVolume(float *volume) = 0;
    virtual HRESULT SetChannelVolumes(UINT channels, const float *volumes, UINT set) = 0;
    virtual void GetChannelVolumes(UINT channels, float *volumes) = 0;
    virtual HRESULT SetOutputMatrix(IXAudio2Voice *to, UINT in, UINT out, const float *levels, UINT set) = 0;
    virtual void GetOutputMatrix(IXAudio2Voice *to, UINT in, UINT out, float *levels) = 0;
    virtual void DestroyVoice() = 0;
};
struct IXAudio2SourceVoice : IXAudio2Voice {
    virtual HRESULT Start(UINT flags, UINT set) = 0;
    virtual HRESULT Stop(UINT flags, UINT set) = 0;
    virtual HRESULT SubmitSourceBuffer(const XAUDIO2_BUFFER *buffer, const XAUDIO2_BUFFER_WMA *wma) = 0;
    virtual HRESULT FlushSourceBuffers() = 0;
    virtual HRESULT Discontinuity() = 0;
    virtual HRESULT ExitLoop(UINT set) = 0;
    virtual void GetState(mbi::out<XAUDIO2_VOICE_STATE> state, UINT flags) = 0;
    virtual HRESULT SetFrequencyRatio(float ratio, UINT set) = 0;
    virtual void GetFrequencyRatio(float *ratio) = 0;
    virtual HRESULT SetSourceSampleRate(UINT rate) = 0;
};
// The same objects for programs of 2.7, whose GetState has no flags.
struct IXAudio27SourceVoice : IXAudio2Voice {
    virtual HRESULT Start(UINT flags, UINT set) = 0;
    virtual HRESULT Stop(UINT flags, UINT set) = 0;
    virtual HRESULT SubmitSourceBuffer(const XAUDIO2_BUFFER *buffer, const XAUDIO2_BUFFER_WMA *wma) = 0;
    virtual HRESULT FlushSourceBuffers() = 0;
    virtual HRESULT Discontinuity() = 0;
    virtual HRESULT ExitLoop(UINT set) = 0;
    virtual void GetState(mbi::out<XAUDIO2_VOICE_STATE> state) = 0;
    virtual HRESULT SetFrequencyRatio(float ratio, UINT set) = 0;
    virtual void GetFrequencyRatio(float *ratio) = 0;
    virtual HRESULT SetSourceSampleRate(UINT rate) = 0;
};
// The voices of 2.0 to 2.3: a send has no filter, and a voice keeps its rate. Their submix and mastering voices have
// IXAudio20Voice's methods only.
struct IXAudio20Voice {
    virtual void GetVoiceDetails(XAUDIO2_VOICE_DETAILS *out) = 0;
    virtual HRESULT SetOutputVoices(const XAUDIO20_VOICE_SENDS *sends) = 0;
    virtual HRESULT SetEffectChain(const XAUDIO2_EFFECT_CHAIN *chain) = 0;
    virtual HRESULT EnableEffect(UINT index, UINT set) = 0;
    virtual HRESULT DisableEffect(UINT index, UINT set) = 0;
    virtual void GetEffectState(UINT index, BOOL *enabled) = 0;
    virtual HRESULT SetEffectParameters(UINT index, const void *parameters, UINT size, UINT set) = 0;
    virtual HRESULT GetEffectParameters(UINT index, void *parameters, UINT size) = 0;
    virtual HRESULT SetFilterParameters(const XAUDIO2_FILTER_PARAMETERS *p, UINT set) = 0;
    virtual void GetFilterParameters(XAUDIO2_FILTER_PARAMETERS *p) = 0;
    virtual HRESULT SetVolume(float volume, UINT set) = 0;
    virtual void GetVolume(float *volume) = 0;
    virtual HRESULT SetChannelVolumes(UINT channels, const float *volumes, UINT set) = 0;
    virtual void GetChannelVolumes(UINT channels, float *volumes) = 0;
    virtual HRESULT SetOutputMatrix(IXAudio20Voice *to, UINT in, UINT out, const float *levels, UINT set) = 0;
    virtual void GetOutputMatrix(IXAudio20Voice *to, UINT in, UINT out, float *levels) = 0;
    virtual void DestroyVoice() = 0;
};
struct IXAudio20SourceVoice : IXAudio20Voice {
    virtual HRESULT Start(UINT flags, UINT set) = 0;
    virtual HRESULT Stop(UINT flags, UINT set) = 0;
    virtual HRESULT SubmitSourceBuffer(const XAUDIO2_BUFFER *buffer, const XAUDIO2_BUFFER_WMA *wma) = 0;
    virtual HRESULT FlushSourceBuffers() = 0;
    virtual HRESULT Discontinuity() = 0;
    virtual HRESULT ExitLoop(UINT set) = 0;
    virtual void GetState(mbi::out<XAUDIO2_VOICE_STATE> state) = 0;
    virtual HRESULT SetFrequencyRatio(float ratio, UINT set) = 0;
    virtual void GetFrequencyRatio(float *ratio) = 0;
};
// 2.0's callbacks: the first isn't told how many bytes are needed.
struct IXAudio20VoiceCallback {
    virtual void OnVoiceProcessingPassStart() = 0;
    virtual void OnVoiceProcessingPassEnd() = 0;
    virtual void OnStreamEnd() = 0;
    virtual void OnBufferStart(void *context) = 0;
    virtual void OnBufferEnd(void *context) = 0;
    virtual void OnLoopEnd(void *context) = 0;
    virtual void OnVoiceError(void *context, HRESULT error) = 0;
};
struct IXAudio2SubmixVoice : IXAudio2Voice {};
struct IXAudio2MasteringVoice : IXAudio2Voice { virtual HRESULT GetChannelMask(DWORD *mask) = 0; };
struct IXAudio2 : IUnknown {
    virtual HRESULT RegisterForCallbacks(IXAudio2EngineCallback *c) = 0;
    virtual void UnregisterForCallbacks(IXAudio2EngineCallback *c) = 0;
    virtual HRESULT CreateSourceVoice(IXAudio2SourceVoice **out, const WAVEFORMATEX *format, UINT flags, float ratio, IXAudio2VoiceCallback *callback, const XAUDIO2_VOICE_SENDS *sends, const XAUDIO2_EFFECT_CHAIN *chain) = 0;
    virtual HRESULT CreateSubmixVoice(IXAudio2SubmixVoice **out, UINT channels, UINT rate, UINT flags, UINT stage, const XAUDIO2_VOICE_SENDS *sends, const XAUDIO2_EFFECT_CHAIN *chain) = 0;
    virtual HRESULT CreateMasteringVoice(IXAudio2MasteringVoice **out, UINT channels, UINT rate, UINT flags, const WCHAR *device, const XAUDIO2_EFFECT_CHAIN *chain, int32_t category) = 0;
    virtual HRESULT StartEngine() = 0;
    virtual void StopEngine() = 0;
    virtual HRESULT CommitChanges(UINT set) = 0;
    virtual void GetPerformanceData(XAUDIO2_PERFORMANCE_DATA *out) = 0;
    virtual void SetDebugConfiguration(const void *configuration, void *reserved) = 0;
};
struct IXAudio2Extension : IUnknown {
    virtual void GetProcessingQuantum(UINT *numerator, UINT *denominator) = 0;
    virtual void GetProcessor(UINT *processor) = 0;
};
// The versions 2.0 to 2.7 have one IID for interfaces whose voices differ, so what the program gets is told with
// `expose_object`, and the methods' types must look the same: `sends` is XAUDIO20_VOICE_SENDS or XAUDIO2_VOICE_SENDS.
struct IXAudio27 : IUnknown {
    virtual HRESULT GetDeviceCount(UINT *count) = 0;
    virtual HRESULT GetDeviceDetails(UINT index, XAUDIO2_DEVICE_DETAILS *out) = 0;
    virtual HRESULT Initialize(UINT flags, UINT processor) = 0;
    virtual HRESULT RegisterForCallbacks(IXAudio2EngineCallback *c) = 0;
    virtual void UnregisterForCallbacks(IXAudio2EngineCallback *c) = 0;
    virtual HRESULT CreateSourceVoice(IXAudio27SourceVoice **out, const WAVEFORMATEX *format, UINT flags, float ratio, IXAudio2VoiceCallback *callback, const void *sends, const XAUDIO2_EFFECT_CHAIN *chain) = 0;
    virtual HRESULT CreateSubmixVoice(IXAudio2SubmixVoice **out, UINT channels, UINT rate, UINT flags, UINT stage, const void *sends, const XAUDIO2_EFFECT_CHAIN *chain) = 0;
    virtual HRESULT CreateMasteringVoice(IXAudio2MasteringVoice **out, UINT channels, UINT rate, UINT flags, UINT device, const XAUDIO2_EFFECT_CHAIN *chain) = 0;
    virtual HRESULT StartEngine() = 0;
    virtual void StopEngine() = 0;
    virtual HRESULT CommitChanges(UINT set) = 0;
    virtual void GetPerformanceData(XAUDIO2_PERFORMANCE_DATA *out) = 0;
    virtual void SetDebugConfiguration(const void *configuration, void *reserved) = 0;
};
struct IXAudio20 : IUnknown {
    virtual HRESULT GetDeviceCount(UINT *count) = 0;
    virtual HRESULT GetDeviceDetails(UINT index, XAUDIO2_DEVICE_DETAILS *out) = 0;
    virtual HRESULT Initialize(UINT flags, UINT processor) = 0;
    virtual HRESULT RegisterForCallbacks(IXAudio2EngineCallback *c) = 0;
    virtual void UnregisterForCallbacks(IXAudio2EngineCallback *c) = 0;
    virtual HRESULT CreateSourceVoice(IXAudio20SourceVoice **out, const WAVEFORMATEX *format, UINT flags, float ratio, IXAudio20VoiceCallback *callback, const void *sends, const XAUDIO2_EFFECT_CHAIN *chain) = 0;
    virtual HRESULT CreateSubmixVoice(IXAudio20Voice **out, UINT channels, UINT rate, UINT flags, UINT stage, const void *sends, const XAUDIO2_EFFECT_CHAIN *chain) = 0;
    virtual HRESULT CreateMasteringVoice(IXAudio20Voice **out, UINT channels, UINT rate, UINT flags, UINT device, const XAUDIO2_EFFECT_CHAIN *chain) = 0;
    virtual HRESULT StartEngine() = 0;
    virtual void StopEngine() = 0;
    virtual HRESULT CommitChanges(UINT set) = 0;
    virtual void GetPerformanceData(XAUDIO2_PERFORMANCE_DATA *out) = 0;
    virtual void SetDebugConfiguration(const void *configuration, void *reserved) = 0;
};
struct IXAudio21 : IUnknown {
    virtual HRESULT GetDeviceCount(UINT *count) = 0;
    virtual HRESULT GetDeviceDetails(UINT index, XAUDIO2_DEVICE_DETAILS *out) = 0;
    virtual HRESULT Initialize(UINT flags, UINT processor) = 0;
    virtual HRESULT RegisterForCallbacks(IXAudio2EngineCallback *c) = 0;
    virtual void UnregisterForCallbacks(IXAudio2EngineCallback *c) = 0;
    virtual HRESULT CreateSourceVoice(IXAudio20SourceVoice **out, const WAVEFORMATEX *format, UINT flags, float ratio, IXAudio2VoiceCallback *callback, const void *sends, const XAUDIO2_EFFECT_CHAIN *chain) = 0;
    virtual HRESULT CreateSubmixVoice(IXAudio20Voice **out, UINT channels, UINT rate, UINT flags, UINT stage, const void *sends, const XAUDIO2_EFFECT_CHAIN *chain) = 0;
    virtual HRESULT CreateMasteringVoice(IXAudio20Voice **out, UINT channels, UINT rate, UINT flags, UINT device, const XAUDIO2_EFFECT_CHAIN *chain) = 0;
    virtual HRESULT StartEngine() = 0;
    virtual void StopEngine() = 0;
    virtual HRESULT CommitChanges(UINT set) = 0;
    virtual void GetPerformanceData(XAUDIO2_PERFORMANCE_DATA *out) = 0;
    virtual void SetDebugConfiguration(const void *configuration, void *reserved) = 0;
};
struct IXAPO : IUnknown {
    virtual HRESULT GetRegistrationProperties(mbi::out<XAPO_REGISTRATION_PROPERTIES *> out) = 0;
    virtual HRESULT IsInputFormatSupported(const WAVEFORMATEX *out, const WAVEFORMATEX *in, mbi::out<WAVEFORMATEX *> near) = 0;
    virtual HRESULT IsOutputFormatSupported(const WAVEFORMATEX *in, const WAVEFORMATEX *out, mbi::out<WAVEFORMATEX *> near) = 0;
    virtual HRESULT Initialize(const void *data, UINT size) = 0;
    virtual void Reset() = 0;
    virtual HRESULT LockForProcess(UINT ins, mbi::in<XAPO_LOCKFORPROCESS_PARAMETERS, mbi::times(1)> in, UINT outs, mbi::in<XAPO_LOCKFORPROCESS_PARAMETERS, mbi::times(3)> out) = 0;
    virtual void UnlockForProcess() = 0;
    virtual void Process(UINT ins, mbi::in<XAPO_PROCESS_BUFFER_PARAMETERS, mbi::times(1)> in, UINT outs, mbi::io<XAPO_PROCESS_BUFFER_PARAMETERS, mbi::times(3)> out, BOOL enabled) = 0;
    virtual UINT CalcInputFrames(UINT out) = 0;
    virtual UINT CalcOutputFrames(UINT in) = 0;
};
struct IXAPOParameters : IUnknown {
    virtual void SetParameters(mbi::in<uint8_t, mbi::times(2)> parameters, UINT size) = 0;
    virtual void GetParameters(void *parameters, UINT size) = 0;
};

// Voices and callbacks aren't COM's objects and have no IID; these are Mast's own names for them.
MBI_INTERFACE(IXAudio2EngineCallback, void, "4D415354-0001-0000-0000-585541444932", OnProcessingPassStart, OnProcessingPassEnd, OnCriticalError)
MBI_INTERFACE(IXAudio2VoiceCallback, void, "4D415354-0002-0000-0000-585541444932", OnVoiceProcessingPassStart, OnVoiceProcessingPassEnd, OnStreamEnd, OnBufferStart, OnBufferEnd, OnLoopEnd, OnVoiceError)
MBI_INTERFACE(IXAudio2Voice, void, "4D415354-0003-0000-0000-585541444932", GetVoiceDetails, SetOutputVoices, SetEffectChain, EnableEffect, DisableEffect, GetEffectState, SetEffectParameters, GetEffectParameters, SetFilterParameters, GetFilterParameters, SetOutputFilterParameters, GetOutputFilterParameters, SetVolume, GetVolume, SetChannelVolumes, GetChannelVolumes, SetOutputMatrix, GetOutputMatrix, DestroyVoice)
MBI_INTERFACE(IXAudio2SourceVoice, IXAudio2Voice, "4D415354-0004-0000-0000-585541444932", Start, Stop, SubmitSourceBuffer, FlushSourceBuffers, Discontinuity, ExitLoop, GetState, SetFrequencyRatio, GetFrequencyRatio, SetSourceSampleRate)
MBI_INTERFACE(IXAudio27SourceVoice, IXAudio2Voice, "4D415354-0007-0000-0000-585541444932", Start, Stop, SubmitSourceBuffer, FlushSourceBuffers, Discontinuity, ExitLoop, GetState, SetFrequencyRatio, GetFrequencyRatio, SetSourceSampleRate)
MBI_INTERFACE(IXAudio20Voice, void, "4D415354-000A-0000-0000-585541444932", GetVoiceDetails, SetOutputVoices, SetEffectChain, EnableEffect, DisableEffect, GetEffectState, SetEffectParameters, GetEffectParameters, SetFilterParameters, GetFilterParameters, SetVolume, GetVolume, SetChannelVolumes, GetChannelVolumes, SetOutputMatrix, GetOutputMatrix, DestroyVoice)
MBI_INTERFACE(IXAudio20SourceVoice, IXAudio20Voice, "4D415354-000B-0000-0000-585541444932", Start, Stop, SubmitSourceBuffer, FlushSourceBuffers, Discontinuity, ExitLoop, GetState, SetFrequencyRatio, GetFrequencyRatio)
MBI_INTERFACE(IXAudio20VoiceCallback, void, "4D415354-000C-0000-0000-585541444932", OnVoiceProcessingPassStart, OnVoiceProcessingPassEnd, OnStreamEnd, OnBufferStart, OnBufferEnd, OnLoopEnd, OnVoiceError)
MBI_INTERFACE(IXAudio2SubmixVoice, IXAudio2Voice, "4D415354-0005-0000-0000-585541444932")
MBI_INTERFACE(IXAudio2MasteringVoice, IXAudio2Voice, "4D415354-0006-0000-0000-585541444932", GetChannelMask)
MBI_INTERFACE(IXAudio2, IUnknown, "2B02E3CF-2E0B-4EC3-BE45-1B2A3FE7210D", RegisterForCallbacks, UnregisterForCallbacks, CreateSourceVoice, CreateSubmixVoice, CreateMasteringVoice, StartEngine, StopEngine, CommitChanges, GetPerformanceData, SetDebugConfiguration)
MBI_INTERFACE(IXAudio2Extension, IUnknown, "84AC29BB-D619-44D2-B197-E4ACF7DF3ED6", GetProcessingQuantum, GetProcessor)
MBI_INTERFACE(IXAudio27, IUnknown, "8BCF1F58-9FE7-4583-8AC6-E2ADC465C8BB", GetDeviceCount, GetDeviceDetails, Initialize, RegisterForCallbacks, UnregisterForCallbacks, CreateSourceVoice, CreateSubmixVoice, CreateMasteringVoice, StartEngine, StopEngine, CommitChanges, GetPerformanceData, SetDebugConfiguration)
MBI_INTERFACE(IXAudio20, IUnknown, "4D415354-0008-0000-0000-585541444932", GetDeviceCount, GetDeviceDetails, Initialize, RegisterForCallbacks, UnregisterForCallbacks, CreateSourceVoice, CreateSubmixVoice, CreateMasteringVoice, StartEngine, StopEngine, CommitChanges, GetPerformanceData, SetDebugConfiguration)
MBI_INTERFACE(IXAudio21, IUnknown, "4D415354-0009-0000-0000-585541444932", GetDeviceCount, GetDeviceDetails, Initialize, RegisterForCallbacks, UnregisterForCallbacks, CreateSourceVoice, CreateSubmixVoice, CreateMasteringVoice, StartEngine, StopEngine, CommitChanges, GetPerformanceData, SetDebugConfiguration)
MBI_INTERFACE(IXAPO, IUnknown, "A410B984-9839-4819-A0BE-2856AE6B3ADB", GetRegistrationProperties, IsInputFormatSupported, IsOutputFormatSupported, Initialize, Reset, LockForProcess, UnlockForProcess, Process, CalcInputFrames, CalcOutputFrames)
MBI_INTERFACE(IXAPOParameters, IUnknown, "26D95C66-80F2-499A-AD54-5AE7F01C6D98", SetParameters, GetParameters)

// The IIDs that IXAPO and IXAPOParameters had until 2.7.
constexpr GUID IID_IXAPO27 = mbi::guid_of("A90BC001-E897-E897-55E4-9E4700000000"), IID_IXAPOParameters27 = mbi::guid_of("A90BC001-E897-E897-55E4-9E4700000001");

// xapo.cpp: Mast's own effects, or NULL for a class that isn't one.
IUnknown *new_effect(const GUID &class_id);
IUnknown *new_reverb(int version);
IUnknown *new_meter();
