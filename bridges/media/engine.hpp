// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// The interfaces of the media engine and of MFPlay, from Microsoft's documentation of mfmediaengine.h and mfplay.h.
#pragma once
#include "mf.hpp"

MBI_FORWARD(IMFMediaEngine) MBI_FORWARD(IMFMediaEngineEx) MBI_FORWARD(IMFMediaEngineNotify) MBI_FORWARD(IMFMediaEngineClassFactory) MBI_FORWARD(IMFMediaError) MBI_FORWARD(IMFMediaTimeRange)
MBI_FORWARD(IMFMediaEngineSrcElements) MBI_FORWARD(IMFPMediaPlayer) MBI_FORWARD(IMFPMediaItem) MBI_FORWARD(IMFPMediaPlayerCallback)

struct IMFMediaError : IUnknown {
    virtual uint16_t GetErrorCode() = 0;
    virtual HRESULT GetExtendedErrorCode() = 0;
    virtual HRESULT SetErrorCode(DWORD error) = 0;
    virtual HRESULT SetExtendedErrorCode(HRESULT error) = 0;
};
struct IMFMediaTimeRange : IUnknown {
    virtual DWORD GetLength() = 0;
    virtual HRESULT GetStart(DWORD i, double *time) = 0;
    virtual HRESULT GetEnd(DWORD i, double *time) = 0;
    virtual BOOL ContainsTime(double time) = 0;
    virtual HRESULT AddRange(double from, double to) = 0;
    virtual HRESULT Clear() = 0;
};
struct IMFMediaEngineSrcElements : IUnknown {
    virtual DWORD GetLength() = 0;
    virtual HRESULT GetURL(DWORD i, Out<WCHAR *> out) = 0;
    virtual HRESULT GetType(DWORD i, Out<WCHAR *> out) = 0;
    virtual HRESULT GetMedia(DWORD i, Out<WCHAR *> out) = 0;
    virtual HRESULT AddElement(mbi::wide url, mbi::wide type, mbi::wide media) = 0;
    virtual HRESULT RemoveAllElements() = 0;
};
struct IMFMediaEngineNotify : IUnknown { virtual HRESULT EventNotify(DWORD event, uintptr_t first, DWORD second) = 0; };
struct IMFMediaEngine : IUnknown {
    virtual HRESULT GetError(IMFMediaError **out) = 0;
    virtual HRESULT SetErrorCode(DWORD error) = 0;
    virtual HRESULT SetSourceElements(IMFMediaEngineSrcElements *elements) = 0;
    virtual HRESULT SetSource(mbi::wide url) = 0;
    virtual HRESULT GetCurrentSource(Out<WCHAR *> url) = 0;
    virtual uint16_t GetNetworkState() = 0;
    virtual DWORD GetPreload() = 0;
    virtual HRESULT SetPreload(DWORD preload) = 0;
    virtual HRESULT GetBuffered(IMFMediaTimeRange **out) = 0;
    virtual HRESULT Load() = 0;
    virtual HRESULT CanPlayType(mbi::wide type, DWORD *answer) = 0;
    virtual uint16_t GetReadyState() = 0;
    virtual BOOL IsSeeking() = 0;
    virtual double GetCurrentTime() = 0;
    virtual HRESULT SetCurrentTime(double time) = 0;
    virtual double GetStartTime() = 0;
    virtual double GetDuration() = 0;
    virtual BOOL IsPaused() = 0;
    virtual double GetDefaultPlaybackRate() = 0;
    virtual HRESULT SetDefaultPlaybackRate(double rate) = 0;
    virtual double GetPlaybackRate() = 0;
    virtual HRESULT SetPlaybackRate(double rate) = 0;
    virtual HRESULT GetPlayed(IMFMediaTimeRange **out) = 0;
    virtual HRESULT GetSeekable(IMFMediaTimeRange **out) = 0;
    virtual BOOL IsEnded() = 0;
    virtual BOOL GetAutoPlay() = 0;
    virtual HRESULT SetAutoPlay(BOOL on) = 0;
    virtual BOOL GetLoop() = 0;
    virtual HRESULT SetLoop(BOOL on) = 0;
    virtual HRESULT Play() = 0;
    virtual HRESULT Pause() = 0;
    virtual BOOL GetMuted() = 0;
    virtual HRESULT SetMuted(BOOL on) = 0;
    virtual double GetVolume() = 0;
    virtual HRESULT SetVolume(double volume) = 0;
    virtual BOOL HasVideo() = 0;
    virtual BOOL HasAudio() = 0;
    virtual HRESULT GetNativeVideoSize(DWORD *width, DWORD *height) = 0;
    virtual HRESULT GetVideoAspectRatio(DWORD *x, DWORD *y) = 0;
    virtual HRESULT Shutdown() = 0;
    virtual HRESULT TransferVideoFrame(IUnknown *to, const NormalizedRect *from, const RECT *where, const DWORD *border) = 0;
    virtual HRESULT OnVideoStreamTick(int64_t *time) = 0;
};
struct IMFMediaEngineEx : IMFMediaEngine {
    virtual HRESULT SetSourceFromByteStream(IMFByteStream *stream, mbi::wide url) = 0;
    virtual HRESULT GetStatistics(DWORD id, Out<PropValue> value) = 0;
    virtual HRESULT UpdateVideoStream(const NormalizedRect *from, const RECT *where, const DWORD *border) = 0;
    virtual double GetBalance() = 0;
    virtual HRESULT SetBalance(double balance) = 0;
    virtual BOOL IsPlaybackRateSupported(double rate) = 0;
    virtual HRESULT FrameStep(BOOL forward) = 0;
    virtual HRESULT GetResourceCharacteristics(DWORD *flags) = 0;
    virtual HRESULT GetPresentationAttribute(const GUID &key, Out<PropValue> value) = 0;
    virtual HRESULT GetNumberOfStreams(DWORD *count) = 0;
    virtual HRESULT GetStreamAttribute(DWORD stream, const GUID &key, Out<PropValue> value) = 0;
    virtual HRESULT GetStreamSelection(DWORD stream, BOOL *on) = 0;
    virtual HRESULT SetStreamSelection(DWORD stream, BOOL on) = 0;
    virtual HRESULT ApplyStreamSelections() = 0;
    virtual HRESULT IsProtected(BOOL *is) = 0;
    virtual HRESULT InsertVideoEffect(IUnknown *effect, BOOL optional) = 0;
    virtual HRESULT InsertAudioEffect(IUnknown *effect, BOOL optional) = 0;
    virtual HRESULT RemoveAllEffects() = 0;
    virtual HRESULT SetTimelineMarkerTimer(double time) = 0;
    virtual HRESULT GetTimelineMarkerTimer(double *time) = 0;
    virtual HRESULT CancelTimelineMarkerTimer() = 0;
    virtual BOOL IsStereo3D() = 0;
    virtual HRESULT GetStereo3DFramePackingMode(DWORD *mode) = 0;
    virtual HRESULT SetStereo3DFramePackingMode(DWORD mode) = 0;
    virtual HRESULT GetStereo3DRenderMode(DWORD *mode) = 0;
    virtual HRESULT SetStereo3DRenderMode(DWORD mode) = 0;
    virtual HRESULT EnableWindowlessSwapchainMode(BOOL on) = 0;
    virtual HRESULT GetVideoSwapchainHandle(Out<HANDLE> out) = 0;
    virtual HRESULT EnableHorizontalMirrorMode(BOOL on) = 0;
    virtual HRESULT GetAudioStreamCategory(UINT *category) = 0;
    virtual HRESULT SetAudioStreamCategory(UINT category) = 0;
    virtual HRESULT GetAudioEndpointRole(UINT *role) = 0;
    virtual HRESULT SetAudioEndpointRole(UINT role) = 0;
    virtual HRESULT GetRealTimeMode(BOOL *on) = 0;
    virtual HRESULT SetRealTimeMode(BOOL on) = 0;
    virtual HRESULT SetCurrentTimeEx(double time, DWORD mode) = 0;
    virtual HRESULT EnableTimeUpdateTimer(BOOL on) = 0;
};
struct IMFMediaEngineClassFactory : IUnknown {
    virtual HRESULT CreateInstance(DWORD flags, IMFAttributes *attributes, IMFMediaEngine **out) = 0;
    virtual HRESULT CreateTimeRange(IMFMediaTimeRange **out) = 0;
    virtual HRESULT CreateError(IMFMediaError **out) = 0;
};
MBI_INTERFACE(IMFMediaError, IUnknown, "FC0E10D2-AB2A-4501-A951-06BB1075184C", GetErrorCode, GetExtendedErrorCode, SetErrorCode, SetExtendedErrorCode)
MBI_INTERFACE(IMFMediaTimeRange, IUnknown, "DB71A2FC-078A-414E-9DF9-8C2531B0AA6C", GetLength, GetStart, GetEnd, ContainsTime, AddRange, Clear)
MBI_INTERFACE(IMFMediaEngineSrcElements, IUnknown, "7A5E5354-B114-4C72-B991-3131D75032EA", GetLength, GetURL, GetType, GetMedia, AddElement, RemoveAllElements)
MBI_INTERFACE(IMFMediaEngineNotify, IUnknown, "FEE7C112-E776-42B5-9BBF-0048524E2BD5", EventNotify)
MBI_INTERFACE(IMFMediaEngine, IUnknown, "98A1B0BB-03EB-4935-AE7C-93C1FA0E1C93", GetError, SetErrorCode, SetSourceElements, SetSource, GetCurrentSource, GetNetworkState, GetPreload, SetPreload, GetBuffered, Load, CanPlayType, GetReadyState, IsSeeking, GetCurrentTime, SetCurrentTime, GetStartTime, GetDuration, IsPaused, GetDefaultPlaybackRate, SetDefaultPlaybackRate, GetPlaybackRate, SetPlaybackRate, GetPlayed, GetSeekable, IsEnded, GetAutoPlay, SetAutoPlay, GetLoop, SetLoop, Play, Pause, GetMuted, SetMuted, GetVolume, SetVolume, HasVideo, HasAudio, GetNativeVideoSize, GetVideoAspectRatio, Shutdown, TransferVideoFrame, OnVideoStreamTick)
MBI_INTERFACE(IMFMediaEngineEx, IMFMediaEngine, "83015EAD-B1E6-40D0-A98A-37145FFE1AD1", SetSourceFromByteStream, GetStatistics, UpdateVideoStream, GetBalance, SetBalance, IsPlaybackRateSupported, FrameStep, GetResourceCharacteristics, GetPresentationAttribute, GetNumberOfStreams, GetStreamAttribute, GetStreamSelection, SetStreamSelection, ApplyStreamSelections, IsProtected, InsertVideoEffect, InsertAudioEffect, RemoveAllEffects, SetTimelineMarkerTimer, GetTimelineMarkerTimer, CancelTimelineMarkerTimer, IsStereo3D, GetStereo3DFramePackingMode, SetStereo3DFramePackingMode, GetStereo3DRenderMode, SetStereo3DRenderMode, EnableWindowlessSwapchainMode, GetVideoSwapchainHandle, EnableHorizontalMirrorMode, GetAudioStreamCategory, SetAudioStreamCategory, GetAudioEndpointRole, SetAudioEndpointRole, GetRealTimeMode, SetRealTimeMode, SetCurrentTimeEx, EnableTimeUpdateTimer)
MBI_INTERFACE(IMFMediaEngineClassFactory, IUnknown, "4D645ACE-26AA-4688-9BE1-DF3516990B93", CreateInstance, CreateTimeRange, CreateError)

// mfplay.h

// An MFP_EVENT_HEADER and what each kind of event has after it: the item, and then its user data or the rate.
struct PlayEvent { DWORD type; HRESULT status; IMFPMediaPlayer *player; DWORD state; void *store; IMFPMediaItem *item; uintptr_t more; };
MBI_STRUCTURE(PlayEvent, "type:u32 status:i32 player:object:IMFPMediaPlayer state:u32 store:ptr item:object:IMFPMediaItem more:size")
struct IMFPMediaPlayerCallback : IUnknown { virtual void OnMediaPlayerEvent(mbi::io<PlayEvent> event) = 0; };
struct IMFPMediaPlayer : IUnknown {
    virtual HRESULT Play() = 0;
    virtual HRESULT Pause() = 0;
    virtual HRESULT Stop() = 0;
    virtual HRESULT FrameStep() = 0;
    virtual HRESULT SetPosition(const GUID &type, const PropValue *position) = 0;
    virtual HRESULT GetPosition(const GUID &type, Out<PropValue> position) = 0;
    virtual HRESULT GetDuration(const GUID &type, Out<PropValue> duration) = 0;
    virtual HRESULT SetRate(float rate) = 0;
    virtual HRESULT GetRate(float *rate) = 0;
    virtual HRESULT GetSupportedRates(BOOL forward, float *slowest, float *fastest) = 0;
    virtual HRESULT GetState(DWORD *state) = 0;
    virtual HRESULT CreateMediaItemFromURL(mbi::wide url, BOOL sync, uintptr_t user, IMFPMediaItem **out) = 0;
    virtual HRESULT CreateMediaItemFromObject(IUnknown *object, BOOL sync, uintptr_t user, IMFPMediaItem **out) = 0;
    virtual HRESULT SetMediaItem(IMFPMediaItem *item) = 0;
    virtual HRESULT ClearMediaItem() = 0;
    virtual HRESULT GetMediaItem(IMFPMediaItem **out) = 0;
    virtual HRESULT GetVolume(float *volume) = 0;
    virtual HRESULT SetVolume(float volume) = 0;
    virtual HRESULT GetBalance(float *balance) = 0;
    virtual HRESULT SetBalance(float balance) = 0;
    virtual HRESULT GetMute(BOOL *mute) = 0;
    virtual HRESULT SetMute(BOOL mute) = 0;
    virtual HRESULT GetNativeVideoSize(SIZE *size, SIZE *shape) = 0;
    virtual HRESULT GetIdealVideoSize(SIZE *least, SIZE *most) = 0;
    virtual HRESULT SetVideoSourceRect(const NormalizedRect *from) = 0;
    virtual HRESULT GetVideoSourceRect(NormalizedRect *from) = 0;
    virtual HRESULT SetAspectRatioMode(DWORD mode) = 0;
    virtual HRESULT GetAspectRatioMode(DWORD *mode) = 0;
    virtual HRESULT GetVideoWindow(Out<HWND> window) = 0;
    virtual HRESULT UpdateVideo() = 0;
    virtual HRESULT SetBorderColor(DWORD color) = 0;
    virtual HRESULT GetBorderColor(DWORD *color) = 0;
    virtual HRESULT InsertEffect(IUnknown *effect, BOOL optional) = 0;
    virtual HRESULT RemoveEffect(IUnknown *effect) = 0;
    virtual HRESULT RemoveAllEffects() = 0;
    virtual HRESULT Shutdown() = 0;
};
struct IMFPMediaItem : IUnknown {
    virtual HRESULT GetMediaPlayer(IMFPMediaPlayer **out) = 0;
    virtual HRESULT GetURL(Out<WCHAR *> url) = 0;
    virtual HRESULT GetObject(IUnknown **out) = 0;
    virtual HRESULT GetUserData(Out<uintptr_t> user) = 0;
    virtual HRESULT SetUserData(uintptr_t user) = 0;
    virtual HRESULT GetStartStopPosition(GUID *start_type, Out<PropValue> start, GUID *stop_type, Out<PropValue> stop) = 0;
    virtual HRESULT SetStartStopPosition(const GUID *start_type, const PropValue *start, const GUID *stop_type, const PropValue *stop) = 0;
    virtual HRESULT HasVideo(BOOL *has, BOOL *selected) = 0;
    virtual HRESULT HasAudio(BOOL *has, BOOL *selected) = 0;
    virtual HRESULT IsProtected(BOOL *is) = 0;
    virtual HRESULT GetDuration(const GUID &type, Out<PropValue> duration) = 0;
    virtual HRESULT GetNumberOfStreams(DWORD *count) = 0;
    virtual HRESULT GetStreamSelection(DWORD stream, BOOL *on) = 0;
    virtual HRESULT SetStreamSelection(DWORD stream, BOOL on) = 0;
    virtual HRESULT GetStreamAttribute(DWORD stream, const GUID &key, Out<PropValue> value) = 0;
    virtual HRESULT GetPresentationAttribute(const GUID &key, Out<PropValue> value) = 0;
    virtual HRESULT GetCharacteristics(DWORD *flags) = 0;
    virtual HRESULT SetStreamSink(DWORD stream, IUnknown *sink) = 0;
    virtual HRESULT GetMetadata(Out<void *> store) = 0;
};
MBI_INTERFACE(IMFPMediaPlayerCallback, IUnknown, "766C8FFB-5FDB-4FEA-A28D-B912996F51BD", OnMediaPlayerEvent)
MBI_INTERFACE(IMFPMediaPlayer, IUnknown, "A714590A-58AF-430A-85BF-44F5EC838D85", Play, Pause, Stop, FrameStep, SetPosition, GetPosition, GetDuration, SetRate, GetRate, GetSupportedRates, GetState, CreateMediaItemFromURL, CreateMediaItemFromObject, SetMediaItem, ClearMediaItem, GetMediaItem, GetVolume, SetVolume, GetBalance, SetBalance, GetMute, SetMute, GetNativeVideoSize, GetIdealVideoSize, SetVideoSourceRect, GetVideoSourceRect, SetAspectRatioMode, GetAspectRatioMode, GetVideoWindow, UpdateVideo, SetBorderColor, GetBorderColor, InsertEffect, RemoveEffect, RemoveAllEffects, Shutdown)
MBI_INTERFACE(IMFPMediaItem, IUnknown, "90EB3E6B-ECBF-45CC-B1DA-C6FE3EA70D57", GetMediaPlayer, GetURL, GetObject, GetUserData, SetUserData, GetStartStopPosition, SetStartStopPosition, HasVideo, HasAudio, IsProtected, GetDuration, GetNumberOfStreams, GetStreamSelection, SetStreamSelection, GetStreamAttribute, GetPresentationAttribute, GetCharacteristics, SetStreamSink, GetMetadata)
