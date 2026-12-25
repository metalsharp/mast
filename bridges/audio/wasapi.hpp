// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// WASAPI's interfaces, from Microsoft's documentation of mmdeviceapi.h, audioclient.h, audiopolicy.h, endpointvolume.h
// and propsys.h. The order of the methods is part of what the owner's review looks at.
#pragma once
#include "engine.hpp"

struct PROPERTYKEY { GUID fmtid; DWORD pid; };
struct PROPVARIANT {
    WORD vt, reserved[3];
    union { uint32_t ulVal; int32_t boolVal; void *p; struct { ULONG cbSize; BYTE *pBlobData; } blob; uint64_t both[2]; };
};
struct BLOB { ULONG cbSize; BYTE *pBlobData; };
MBI_STRUCTURE(BLOB, "cbSize:u32 pBlobData:ptr")
// Of the kinds that a device's properties have.
MBI_STRUCTURE(PROPVARIANT, "vt:u16 reserved:u16*3 value:union:ptr@vt=31|BLOB@vt=65|u64")
static_assert(sizeof(PROPVARIANT) == 24 && sizeof(PROPERTYKEY) == 20);
struct AUDIO_VOLUME_NOTIFICATION_DATA { GUID guidEventContext; BOOL bMuted; float fMasterVolume; UINT nChannels; float afChannelVolumes[1]; };
struct AudioClientProperties { UINT cbSize; BOOL bIsOffload; int32_t eCategory; int32_t Options; };

MBI_FORWARD(IPropertyStore) MBI_FORWARD(IMMNotificationClient) MBI_FORWARD(IMMDevice) MBI_FORWARD(IMMDeviceCollection) MBI_FORWARD(IMMEndpoint)
MBI_FORWARD(IMMDeviceEnumerator) MBI_FORWARD(IAudioClient) MBI_FORWARD(IAudioClient2) MBI_FORWARD(IAudioClient3) MBI_FORWARD(IAudioRenderClient)
MBI_FORWARD(IAudioCaptureClient) MBI_FORWARD(IAudioClock) MBI_FORWARD(IAudioClock2) MBI_FORWARD(IAudioClockAdjustment) MBI_FORWARD(ISimpleAudioVolume)
MBI_FORWARD(IAudioStreamVolume) MBI_FORWARD(IChannelAudioVolume) MBI_FORWARD(IAudioSessionEvents) MBI_FORWARD(IAudioSessionControl)
MBI_FORWARD(IAudioSessionControl2) MBI_FORWARD(IAudioSessionManager) MBI_FORWARD(IAudioSessionManager2) MBI_FORWARD(IAudioSessionEnumerator)
MBI_FORWARD(IAudioSessionNotification) MBI_FORWARD(IAudioVolumeDuckNotification) MBI_FORWARD(IAudioEndpointVolumeCallback)
MBI_FORWARD(IAudioEndpointVolume) MBI_FORWARD(IAudioMeterInformation) MBI_FORWARD(IActivateAudioInterfaceCompletionHandler)
MBI_FORWARD(IActivateAudioInterfaceAsyncOperation)

MBI_FORWARD(IAudioFormatEnumerator) MBI_FORWARD(ISpatialAudioClient) MBI_FORWARD(ISpatialAudioObjectRenderStreamBase) MBI_FORWARD(ISpatialAudioObjectRenderStream)
MBI_FORWARD(ISpatialAudioObjectBase) MBI_FORWARD(ISpatialAudioObject)

struct IPropertyStore : IUnknown {
    virtual HRESULT GetCount(DWORD *count) = 0;
    virtual HRESULT GetAt(DWORD index, PROPERTYKEY *key) = 0;
    virtual HRESULT GetValue(const PROPERTYKEY *key, mbi::out<PROPVARIANT> value) = 0;
    virtual HRESULT SetValue(const PROPERTYKEY *key, const PROPVARIANT *value) = 0;
    virtual HRESULT Commit() = 0;
};
struct IMMNotificationClient : IUnknown {
    virtual HRESULT OnDeviceStateChanged(mbi::wide id, DWORD state) = 0;
    virtual HRESULT OnDeviceAdded(mbi::wide id) = 0;
    virtual HRESULT OnDeviceRemoved(mbi::wide id) = 0;
    virtual HRESULT OnDefaultDeviceChanged(int32_t flow, int32_t role, mbi::wide id) = 0;
    virtual HRESULT OnPropertyValueChanged(mbi::wide id, PROPERTYKEY key) = 0;
};
struct IMMDevice : IUnknown {
    virtual HRESULT Activate(const GUID &iid, DWORD context, mbi::in<PROPVARIANT> parameters, mbi::any out) = 0;
    virtual HRESULT OpenPropertyStore(DWORD access, IPropertyStore **out) = 0;
    virtual HRESULT GetId(mbi::out<WCHAR *> id) = 0;
    virtual HRESULT GetState(DWORD *state) = 0;
};
struct IMMEndpoint : IUnknown { virtual HRESULT GetDataFlow(int32_t *flow) = 0; };
struct IMMDeviceCollection : IUnknown {
    virtual HRESULT GetCount(UINT *count) = 0;
    virtual HRESULT Item(UINT index, IMMDevice **out) = 0;
};
struct IMMDeviceEnumerator : IUnknown {
    virtual HRESULT EnumAudioEndpoints(int32_t flow, DWORD states, IMMDeviceCollection **out) = 0;
    virtual HRESULT GetDefaultAudioEndpoint(int32_t flow, int32_t role, IMMDevice **out) = 0;
    virtual HRESULT GetDevice(const WCHAR *id, IMMDevice **out) = 0;
    virtual HRESULT RegisterEndpointNotificationCallback(IMMNotificationClient *client) = 0;
    virtual HRESULT UnregisterEndpointNotificationCallback(IMMNotificationClient *client) = 0;
};
struct IAudioClient : IUnknown {
    virtual HRESULT Initialize(int32_t mode, DWORD flags, REFERENCE_TIME duration, REFERENCE_TIME period, const WAVEFORMATEX *format, const GUID *session) = 0;
    virtual HRESULT GetBufferSize(UINT *frames) = 0;
    virtual HRESULT GetStreamLatency(REFERENCE_TIME *latency) = 0;
    virtual HRESULT GetCurrentPadding(UINT *frames) = 0;
    virtual HRESULT IsFormatSupported(int32_t mode, const WAVEFORMATEX *format, mbi::out<WAVEFORMATEX *> closest) = 0;
    virtual HRESULT GetMixFormat(mbi::out<WAVEFORMATEX *> format) = 0;
    virtual HRESULT GetDevicePeriod(REFERENCE_TIME *usual, REFERENCE_TIME *least) = 0;
    virtual HRESULT Start() = 0;
    virtual HRESULT Stop() = 0;
    virtual HRESULT Reset() = 0;
    virtual HRESULT SetEventHandle(HANDLE event) = 0;
    virtual HRESULT GetService(const GUID &iid, mbi::any out) = 0;
};
struct IAudioClient2 : IAudioClient {
    virtual HRESULT IsOffloadCapable(int32_t category, BOOL *capable) = 0;
    virtual HRESULT SetClientProperties(const AudioClientProperties *properties) = 0;
    virtual HRESULT GetBufferSizeLimits(const WAVEFORMATEX *format, BOOL event_driven, REFERENCE_TIME *least, REFERENCE_TIME *most) = 0;
};
struct IAudioClient3 : IAudioClient2 {
    virtual HRESULT GetSharedModeEnginePeriod(const WAVEFORMATEX *format, UINT *usual, UINT *fundamental, UINT *least, UINT *most) = 0;
    virtual HRESULT GetCurrentSharedModeEnginePeriod(mbi::out<WAVEFORMATEX *> format, UINT *period) = 0;
    virtual HRESULT InitializeSharedAudioStream(DWORD flags, UINT period, const WAVEFORMATEX *format, const GUID *session) = 0;
};
struct IAudioRenderClient : IUnknown {
    virtual HRESULT GetBuffer(UINT frames, mbi::out<BYTE *> data) = 0;
    virtual HRESULT ReleaseBuffer(UINT frames, DWORD flags) = 0;
};
struct IAudioCaptureClient : IUnknown {
    virtual HRESULT GetBuffer(mbi::out<BYTE *> data, UINT *frames, DWORD *flags, uint64_t *position, uint64_t *time) = 0;
    virtual HRESULT ReleaseBuffer(UINT frames) = 0;
    virtual HRESULT GetNextPacketSize(UINT *frames) = 0;
};
struct IAudioClock : IUnknown {
    virtual HRESULT GetFrequency(uint64_t *frequency) = 0;
    virtual HRESULT GetPosition(uint64_t *position, uint64_t *time) = 0;
    virtual HRESULT GetCharacteristics(DWORD *characteristics) = 0;
};
struct IAudioClock2 : IUnknown { virtual HRESULT GetDevicePosition(uint64_t *position, uint64_t *time) = 0; };
struct IAudioClockAdjustment : IUnknown { virtual HRESULT SetSampleRate(float rate) = 0; };
struct ISimpleAudioVolume : IUnknown {
    virtual HRESULT SetMasterVolume(float level, const GUID *context) = 0;
    virtual HRESULT GetMasterVolume(float *level) = 0;
    virtual HRESULT SetMute(BOOL mute, const GUID *context) = 0;
    virtual HRESULT GetMute(BOOL *mute) = 0;
};
struct IAudioStreamVolume : IUnknown {
    virtual HRESULT GetChannelCount(UINT *count) = 0;
    virtual HRESULT SetChannelVolume(UINT channel, float level) = 0;
    virtual HRESULT GetChannelVolume(UINT channel, float *level) = 0;
    virtual HRESULT SetAllVolumes(UINT count, const float *levels) = 0;
    virtual HRESULT GetAllVolumes(UINT count, float *levels) = 0;
};
struct IChannelAudioVolume : IUnknown {
    virtual HRESULT GetChannelCount(UINT *count) = 0;
    virtual HRESULT SetChannelVolume(UINT channel, float level, const GUID *context) = 0;
    virtual HRESULT GetChannelVolume(UINT channel, float *level) = 0;
    virtual HRESULT SetAllVolumes(UINT count, const float *levels, const GUID *context) = 0;
    virtual HRESULT GetAllVolumes(UINT count, float *levels) = 0;
};
struct IAudioSessionEvents : IUnknown {
    virtual HRESULT OnDisplayNameChanged(const WCHAR *name, const GUID *context) = 0;
    virtual HRESULT OnIconPathChanged(const WCHAR *path, const GUID *context) = 0;
    virtual HRESULT OnSimpleVolumeChanged(float level, BOOL mute, const GUID *context) = 0;
    virtual HRESULT OnChannelVolumeChanged(DWORD count, mbi::in<float, mbi::times(1)> levels, DWORD changed, const GUID *context) = 0;
    virtual HRESULT OnGroupingParamChanged(const GUID *grouping, const GUID *context) = 0;
    virtual HRESULT OnStateChanged(int32_t state) = 0;
    virtual HRESULT OnSessionDisconnected(int32_t reason) = 0;
};
struct IAudioSessionControl : IUnknown {
    virtual HRESULT GetState(int32_t *state) = 0;
    virtual HRESULT GetDisplayName(mbi::out<WCHAR *> name) = 0;
    virtual HRESULT SetDisplayName(const WCHAR *name, const GUID *context) = 0;
    virtual HRESULT GetIconPath(mbi::out<WCHAR *> path) = 0;
    virtual HRESULT SetIconPath(const WCHAR *path, const GUID *context) = 0;
    virtual HRESULT GetGroupingParam(GUID *grouping) = 0;
    virtual HRESULT SetGroupingParam(const GUID *grouping, const GUID *context) = 0;
    virtual HRESULT RegisterAudioSessionNotification(IAudioSessionEvents *events) = 0;
    virtual HRESULT UnregisterAudioSessionNotification(IAudioSessionEvents *events) = 0;
};
struct IAudioSessionControl2 : IAudioSessionControl {
    virtual HRESULT GetSessionIdentifier(mbi::out<WCHAR *> id) = 0;
    virtual HRESULT GetSessionInstanceIdentifier(mbi::out<WCHAR *> id) = 0;
    virtual HRESULT GetProcessId(DWORD *id) = 0;
    virtual HRESULT IsSystemSoundsSession() = 0;
    virtual HRESULT SetDuckingPreference(BOOL out) = 0;
};
struct IAudioSessionManager : IUnknown {
    virtual HRESULT GetAudioSessionControl(const GUID *session, DWORD flags, IAudioSessionControl **out) = 0;
    virtual HRESULT GetSimpleAudioVolume(const GUID *session, DWORD flags, ISimpleAudioVolume **out) = 0;
};
struct IAudioSessionManager2 : IAudioSessionManager {
    virtual HRESULT GetSessionEnumerator(IAudioSessionEnumerator **out) = 0;
    virtual HRESULT RegisterSessionNotification(IAudioSessionNotification *n) = 0;
    virtual HRESULT UnregisterSessionNotification(IAudioSessionNotification *n) = 0;
    virtual HRESULT RegisterDuckNotification(const WCHAR *session, IAudioVolumeDuckNotification *n) = 0;
    virtual HRESULT UnregisterDuckNotification(IAudioVolumeDuckNotification *n) = 0;
};
struct IAudioSessionEnumerator : IUnknown {
    virtual HRESULT GetCount(int32_t *count) = 0;
    virtual HRESULT GetSession(int32_t index, IAudioSessionControl **out) = 0;
};
struct IAudioSessionNotification : IUnknown { virtual HRESULT OnSessionCreated(IAudioSessionControl *session) = 0; };
struct IAudioVolumeDuckNotification : IUnknown {
    virtual HRESULT OnVolumeDuckNotification(const WCHAR *session, UINT count) = 0;
    virtual HRESULT OnVolumeUnduckNotification(const WCHAR *session) = 0;
};
struct IAudioEndpointVolumeCallback : IUnknown { virtual HRESULT OnNotify(AUDIO_VOLUME_NOTIFICATION_DATA *data) = 0; };
struct IAudioEndpointVolume : IUnknown {
    virtual HRESULT RegisterControlChangeNotify(IAudioEndpointVolumeCallback *c) = 0;
    virtual HRESULT UnregisterControlChangeNotify(IAudioEndpointVolumeCallback *c) = 0;
    virtual HRESULT GetChannelCount(UINT *count) = 0;
    virtual HRESULT SetMasterVolumeLevel(float db, const GUID *context) = 0;
    virtual HRESULT SetMasterVolumeLevelScalar(float level, const GUID *context) = 0;
    virtual HRESULT GetMasterVolumeLevel(float *db) = 0;
    virtual HRESULT GetMasterVolumeLevelScalar(float *level) = 0;
    virtual HRESULT SetChannelVolumeLevel(UINT channel, float db, const GUID *context) = 0;
    virtual HRESULT SetChannelVolumeLevelScalar(UINT channel, float level, const GUID *context) = 0;
    virtual HRESULT GetChannelVolumeLevel(UINT channel, float *db) = 0;
    virtual HRESULT GetChannelVolumeLevelScalar(UINT channel, float *level) = 0;
    virtual HRESULT SetMute(BOOL mute, const GUID *context) = 0;
    virtual HRESULT GetMute(BOOL *mute) = 0;
    virtual HRESULT GetVolumeStepInfo(UINT *step, UINT *count) = 0;
    virtual HRESULT VolumeStepUp(const GUID *context) = 0;
    virtual HRESULT VolumeStepDown(const GUID *context) = 0;
    virtual HRESULT QueryHardwareSupport(DWORD *mask) = 0;
    virtual HRESULT GetVolumeRange(float *least, float *most, float *step) = 0;
};
struct IAudioMeterInformation : IUnknown {
    virtual HRESULT GetPeakValue(float *peak) = 0;
    virtual HRESULT GetMeteringChannelCount(UINT *count) = 0;
    virtual HRESULT GetChannelsPeakValues(UINT count, float *peaks) = 0;
    virtual HRESULT QueryHardwareSupport(DWORD *mask) = 0;
};
struct IActivateAudioInterfaceAsyncOperation : IUnknown { virtual HRESULT GetActivateResult(HRESULT *result, IUnknown **out) = 0; };
struct IActivateAudioInterfaceCompletionHandler : IUnknown { virtual HRESULT ActivateCompleted(IActivateAudioInterfaceAsyncOperation *operation) = 0; };

// Spatial sound.
struct IAudioFormatEnumerator : IUnknown {
    virtual HRESULT GetCount(UINT *count) = 0;
    virtual HRESULT GetFormat(UINT index, mbi::out<WAVEFORMATEX *> format) = 0;
};
struct ISpatialAudioClient : IUnknown {
    virtual HRESULT GetStaticObjectPosition(int32_t type, float *x, float *y, float *z) = 0;
    virtual HRESULT GetNativeStaticObjectTypeMask(int32_t *mask) = 0;
    virtual HRESULT GetMaxDynamicObjectCount(UINT *count) = 0;
    virtual HRESULT GetSupportedAudioObjectFormatEnumerator(IAudioFormatEnumerator **out) = 0;
    virtual HRESULT GetMaxFrameCount(const WAVEFORMATEX *format, UINT *frames) = 0;
    virtual HRESULT IsAudioObjectFormatSupported(const WAVEFORMATEX *format) = 0;
    virtual HRESULT IsSpatialAudioStreamAvailable(const GUID &stream, const PROPVARIANT *more) = 0;
    virtual HRESULT ActivateSpatialAudioStream(mbi::in<PROPVARIANT> parameters, const GUID &iid, mbi::any out) = 0;
};
struct ISpatialAudioObjectRenderStreamBase : IUnknown {
    virtual HRESULT GetAvailableDynamicObjectCount(UINT *count) = 0;
    virtual HRESULT GetService(const GUID &iid, mbi::any out) = 0;
    virtual HRESULT Start() = 0;
    virtual HRESULT Stop() = 0;
    virtual HRESULT Reset() = 0;
    virtual HRESULT BeginUpdatingAudioObjects(UINT *dynamic, UINT *frames) = 0;
    virtual HRESULT EndUpdatingAudioObjects() = 0;
};
struct ISpatialAudioObjectRenderStream : ISpatialAudioObjectRenderStreamBase { virtual HRESULT ActivateSpatialAudioObject(int32_t type, ISpatialAudioObject **out) = 0; };
struct ISpatialAudioObjectBase : IUnknown {
    virtual HRESULT GetBuffer(mbi::out<BYTE *> buffer, UINT *bytes) = 0;
    virtual HRESULT SetEndOfStream(UINT frames) = 0;
    virtual HRESULT IsActive(BOOL *active) = 0;
    virtual HRESULT GetAudioObjectType(int32_t *type) = 0;
};
struct ISpatialAudioObject : ISpatialAudioObjectBase {
    virtual HRESULT SetPosition(float x, float y, float z) = 0;
    virtual HRESULT SetVolume(float volume) = 0;
};

MBI_INTERFACE(IPropertyStore, IUnknown, "886D8EEB-8CF2-4446-8D02-CDBA1DBDCF99", GetCount, GetAt, GetValue, SetValue, Commit)
MBI_INTERFACE(IMMNotificationClient, IUnknown, "7991EEC9-7E89-4D85-8390-6C703CEC60C0", OnDeviceStateChanged, OnDeviceAdded, OnDeviceRemoved, OnDefaultDeviceChanged, OnPropertyValueChanged)
MBI_INTERFACE(IMMDevice, IUnknown, "D666063F-1587-4E43-81F1-B948E807363F", Activate, OpenPropertyStore, GetId, GetState)
MBI_INTERFACE(IMMEndpoint, IUnknown, "1BE09788-6894-4089-8586-9A2A6C265AC5", GetDataFlow)
MBI_INTERFACE(IMMDeviceCollection, IUnknown, "0BD7A1BE-7A1A-44DB-8397-CC5392387B5E", GetCount, Item)
MBI_INTERFACE(IMMDeviceEnumerator, IUnknown, "A95664D2-9614-4F35-A746-DE8DB63617E6", EnumAudioEndpoints, GetDefaultAudioEndpoint, GetDevice, RegisterEndpointNotificationCallback, UnregisterEndpointNotificationCallback)
MBI_INTERFACE(IAudioClient, IUnknown, "1CB9AD4C-DBFA-4C32-B178-C2F568A703B2", Initialize, GetBufferSize, GetStreamLatency, GetCurrentPadding, IsFormatSupported, GetMixFormat, GetDevicePeriod, Start, Stop, Reset, SetEventHandle, GetService)
MBI_INTERFACE(IAudioClient2, IAudioClient, "726778CD-F60A-4EDA-82DE-E47610CD78AA", IsOffloadCapable, SetClientProperties, GetBufferSizeLimits)
MBI_INTERFACE(IAudioClient3, IAudioClient2, "7ED4EE07-8E67-4CD4-8C1A-2B7A5987AD42", GetSharedModeEnginePeriod, GetCurrentSharedModeEnginePeriod, InitializeSharedAudioStream)
MBI_INTERFACE(IAudioRenderClient, IUnknown, "F294ACFC-3146-4483-A7BF-ADDCA7C260E2", GetBuffer, ReleaseBuffer)
MBI_INTERFACE(IAudioCaptureClient, IUnknown, "C8ADBD64-E71E-48A0-A4DE-185C395CD317", GetBuffer, ReleaseBuffer, GetNextPacketSize)
MBI_INTERFACE(IAudioClock, IUnknown, "CD63314F-3FBA-4A1B-812C-EF96358728E7", GetFrequency, GetPosition, GetCharacteristics)
MBI_INTERFACE(IAudioClock2, IUnknown, "6F49FF73-6727-49AC-A008-D98CF5E70048", GetDevicePosition)
MBI_INTERFACE(IAudioClockAdjustment, IUnknown, "F6E4C0A0-46D9-4FB8-BE21-57A3EF2B626C", SetSampleRate)
MBI_INTERFACE(ISimpleAudioVolume, IUnknown, "87CE5498-68D6-44E5-9215-6DA47EF883D8", SetMasterVolume, GetMasterVolume, SetMute, GetMute)
MBI_INTERFACE(IAudioStreamVolume, IUnknown, "93014887-242D-4068-8A15-CF5E93B90FE3", GetChannelCount, SetChannelVolume, GetChannelVolume, SetAllVolumes, GetAllVolumes)
MBI_INTERFACE(IChannelAudioVolume, IUnknown, "1C158861-B533-4B30-B1CF-E853E51C59B8", GetChannelCount, SetChannelVolume, GetChannelVolume, SetAllVolumes, GetAllVolumes)
MBI_INTERFACE(IAudioSessionEvents, IUnknown, "24918ACC-64B3-37C1-8CA9-74A66E9957A8", OnDisplayNameChanged, OnIconPathChanged, OnSimpleVolumeChanged, OnChannelVolumeChanged, OnGroupingParamChanged, OnStateChanged, OnSessionDisconnected)
MBI_INTERFACE(IAudioSessionControl, IUnknown, "F4B1A599-7266-4319-A8CA-E70ACB11E8CD", GetState, GetDisplayName, SetDisplayName, GetIconPath, SetIconPath, GetGroupingParam, SetGroupingParam, RegisterAudioSessionNotification, UnregisterAudioSessionNotification)
MBI_INTERFACE(IAudioSessionControl2, IAudioSessionControl, "BFB7FF88-7239-4FC9-8FA2-07C950BE9C6D", GetSessionIdentifier, GetSessionInstanceIdentifier, GetProcessId, IsSystemSoundsSession, SetDuckingPreference)
MBI_INTERFACE(IAudioSessionManager, IUnknown, "BFA971F1-4D5E-40BB-935E-967039BFBEE4", GetAudioSessionControl, GetSimpleAudioVolume)
MBI_INTERFACE(IAudioSessionManager2, IAudioSessionManager, "77AA99A0-1BD6-484F-8BC7-2C654C9A9B6F", GetSessionEnumerator, RegisterSessionNotification, UnregisterSessionNotification, RegisterDuckNotification, UnregisterDuckNotification)
MBI_INTERFACE(IAudioSessionEnumerator, IUnknown, "E2F5BB11-0570-40CA-ACDD-3AA01277DEE8", GetCount, GetSession)
MBI_INTERFACE(IAudioSessionNotification, IUnknown, "641DD20B-4D41-49CC-ABA3-174B9477BB08", OnSessionCreated)
MBI_INTERFACE(IAudioVolumeDuckNotification, IUnknown, "C3B284D4-6D39-4359-B3CF-B56DDB3BB39C", OnVolumeDuckNotification, OnVolumeUnduckNotification)
MBI_INTERFACE(IAudioEndpointVolumeCallback, IUnknown, "657804FA-D6AD-4496-8A60-352752AF4F89", OnNotify)
MBI_INTERFACE(IAudioEndpointVolume, IUnknown, "5CDF2C82-841E-4546-9722-0CF74078229A", RegisterControlChangeNotify, UnregisterControlChangeNotify, GetChannelCount, SetMasterVolumeLevel, SetMasterVolumeLevelScalar, GetMasterVolumeLevel, GetMasterVolumeLevelScalar, SetChannelVolumeLevel, SetChannelVolumeLevelScalar, GetChannelVolumeLevel, GetChannelVolumeLevelScalar, SetMute, GetMute, GetVolumeStepInfo, VolumeStepUp, VolumeStepDown, QueryHardwareSupport, GetVolumeRange)
MBI_INTERFACE(IAudioMeterInformation, IUnknown, "C02216F6-8C67-4B5B-9D00-D008E73E0064", GetPeakValue, GetMeteringChannelCount, GetChannelsPeakValues, QueryHardwareSupport)
MBI_INTERFACE(IActivateAudioInterfaceAsyncOperation, IUnknown, "72A22D78-CDE4-431D-B8CC-843A71199B6D", GetActivateResult)
MBI_INTERFACE(IActivateAudioInterfaceCompletionHandler, IUnknown, "41D949AB-9862-444A-80F6-C261334DA5EB", ActivateCompleted)
MBI_INTERFACE(IAudioFormatEnumerator, IUnknown, "DCDAA858-895A-4A22-A5EB-67BDA506096D", GetCount, GetFormat)
MBI_INTERFACE(ISpatialAudioClient, IUnknown, "BBF8E066-AAAA-49BE-9A4D-FD2A858EA27F", GetStaticObjectPosition, GetNativeStaticObjectTypeMask, GetMaxDynamicObjectCount, GetSupportedAudioObjectFormatEnumerator, GetMaxFrameCount, IsAudioObjectFormatSupported, IsSpatialAudioStreamAvailable, ActivateSpatialAudioStream)
MBI_INTERFACE(ISpatialAudioObjectRenderStreamBase, IUnknown, "FEAAF403-C1D8-450D-AA05-E0CCEE7502A8", GetAvailableDynamicObjectCount, GetService, Start, Stop, Reset, BeginUpdatingAudioObjects, EndUpdatingAudioObjects)
MBI_INTERFACE(ISpatialAudioObjectRenderStream, ISpatialAudioObjectRenderStreamBase, "BAB5F473-B423-477B-85F5-B5A332A04153", ActivateSpatialAudioObject)
MBI_INTERFACE(ISpatialAudioObjectBase, IUnknown, "CCE0B8F2-8D4D-4EFB-A8CF-3D6ECF1C30E0", GetBuffer, SetEndOfStream, IsActive, GetAudioObjectType)
MBI_INTERFACE(ISpatialAudioObject, ISpatialAudioObjectBase, "DDE28967-521B-46E5-8F00-BD6F2BC8AB1D", SetPosition, SetVolume)
