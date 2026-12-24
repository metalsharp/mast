// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// DirectShow's interfaces, from Microsoft's documentation of strmif.h, control.h, vmr9.h, qedit.h and objidl.h. As in mf.hpp,
// tests/media/layout.py compares the order of the methods, and the GUIDs, with what a compiler has.
#pragma once
#include "guids.hpp"
#include "mf.hpp"

MBI_FORWARD(IPersist) MBI_FORWARD(IMediaFilter) MBI_FORWARD(IBaseFilter) MBI_FORWARD(IPin) MBI_FORWARD(IMemInputPin) MBI_FORWARD(IMemAllocator) MBI_FORWARD(IMediaSample) MBI_FORWARD(IEnumPins)
MBI_FORWARD(IEnumFilters) MBI_FORWARD(IEnumMediaTypes) MBI_FORWARD(IFilterGraph) MBI_FORWARD(IGraphBuilder) MBI_FORWARD(IFilterGraph2) MBI_FORWARD(IFileSourceFilter) MBI_FORWARD(IReferenceClock)
MBI_FORWARD(IDispatch) MBI_FORWARD(IMediaControl) MBI_FORWARD(IMediaEvent) MBI_FORWARD(IMediaEventEx) MBI_FORWARD(IMediaEventSink) MBI_FORWARD(IMediaPosition) MBI_FORWARD(IMediaSeeking) MBI_FORWARD(IBasicAudio)
MBI_FORWARD(IBasicVideo) MBI_FORWARD(IBasicVideo2) MBI_FORWARD(IVideoWindow) MBI_FORWARD(ISampleGrabber) MBI_FORWARD(ISampleGrabberCB) MBI_FORWARD(IVMRWindowlessControl) MBI_FORWARD(IVMRWindowlessControl9)
MBI_FORWARD(IVMRFilterConfig) MBI_FORWARD(IVMRFilterConfig9) MBI_FORWARD(ICreateDevEnum) MBI_FORWARD(IEnumMoniker) MBI_FORWARD(IPersistStream) MBI_FORWARD(IMoniker) MBI_FORWARD(IPropertyBag) MBI_FORWARD(IFilterMapper2) MBI_FORWARD(IAMFilterMiscFlags)

struct MediaType { GUID major, sub; BOOL fixed, temporal; ULONG size; GUID kind; void *unknown; ULONG length; BYTE *format; };      // AM_MEDIA_TYPE
MBI_STRUCTURE(MediaType, "major:u32*4 sub:u32*4 fixed:i32 temporal:i32 size:u32 kind:u32*4 unknown:ptr length:u32 format:ptr")
struct PinInfo { IBaseFilter *filter; int32_t direction; WCHAR name[128]; };
MBI_STRUCTURE(PinInfo, "filter:object:IBaseFilter direction:i32 name:u16*128")
struct FilterInfo { WCHAR name[128]; IFilterGraph *graph; };
MBI_STRUCTURE(FilterInfo, "name:u16*128 graph:object:IFilterGraph")
struct AllocatorProperties { LONG buffers, size, align, prefix; };

struct IPersist : IUnknown { virtual HRESULT GetClassID(mbi::out<uint32_t, mbi::fixed(4)> id) = 0; };
struct IMediaFilter : IPersist {
    virtual HRESULT Stop() = 0;
    virtual HRESULT Pause() = 0;
    virtual HRESULT Run(int64_t start) = 0;
    virtual HRESULT GetState(DWORD ms, Out<DWORD> state) = 0;
    virtual HRESULT SetSyncSource(IReferenceClock *clock) = 0;
    virtual HRESULT GetSyncSource(IReferenceClock **out) = 0;
};
struct IBaseFilter : IMediaFilter {
    virtual HRESULT EnumPins(IEnumPins **out) = 0;
    virtual HRESULT FindPin(mbi::wide id, IPin **out) = 0;
    virtual HRESULT QueryFilterInfo(Out<FilterInfo> info) = 0;
    virtual HRESULT JoinFilterGraph(IFilterGraph *graph, mbi::wide name) = 0;
    virtual HRESULT QueryVendorInfo(Out<WCHAR *> info) = 0;
};
struct IPin : IUnknown {
    virtual HRESULT Connect(IPin *to, const MediaType *type) = 0;
    virtual HRESULT ReceiveConnection(IPin *from, const MediaType *type) = 0;
    virtual HRESULT Disconnect() = 0;
    virtual HRESULT ConnectedTo(IPin **out) = 0;
    virtual HRESULT ConnectionMediaType(Out<MediaType> type) = 0;
    virtual HRESULT QueryPinInfo(Out<PinInfo> info) = 0;
    virtual HRESULT QueryDirection(Out<int32_t> direction) = 0;
    virtual HRESULT QueryId(Out<WCHAR *> id) = 0;
    virtual HRESULT QueryAccept(const MediaType *type) = 0;
    virtual HRESULT EnumMediaTypes(IEnumMediaTypes **out) = 0;
    virtual HRESULT QueryInternalConnections(void *pins, Out<ULONG> count) = 0;
    virtual HRESULT EndOfStream() = 0;
    virtual HRESULT BeginFlush() = 0;
    virtual HRESULT EndFlush() = 0;
    virtual HRESULT NewSegment(int64_t start, int64_t stop, double rate) = 0;
};
struct IMemInputPin : IUnknown {
    virtual HRESULT GetAllocator(IMemAllocator **out) = 0;
    virtual HRESULT NotifyAllocator(IMemAllocator *allocator, BOOL read_only) = 0;
    virtual HRESULT GetAllocatorRequirements(Out<AllocatorProperties> properties) = 0;
    virtual HRESULT Receive(IMediaSample *sample) = 0;
    virtual HRESULT ReceiveMultiple(mbi::in<IMediaSample *, mbi::times(2)> samples, LONG count, Out<LONG> done) = 0;
    virtual HRESULT ReceiveCanBlock() = 0;
};
MBI_STRUCTURE(AllocatorProperties, "buffers:i32 size:i32 align:i32 prefix:i32")
struct IMemAllocator : IUnknown {
    virtual HRESULT SetProperties(In<AllocatorProperties> wanted, Out<AllocatorProperties> actual) = 0;
    virtual HRESULT GetProperties(Out<AllocatorProperties> out) = 0;
    virtual HRESULT Commit() = 0;
    virtual HRESULT Decommit() = 0;
    virtual HRESULT GetBuffer(IMediaSample **out, In<int64_t> start, In<int64_t> stop, DWORD flags) = 0;
    virtual HRESULT ReleaseBuffer(IMediaSample *sample) = 0;
};
struct IMediaSample : IUnknown {
    virtual HRESULT GetPointer(Out<BYTE *> out) = 0;
    virtual LONG GetSize() = 0;
    virtual HRESULT GetTime(Out<int64_t> start, Out<int64_t> stop) = 0;
    virtual HRESULT SetTime(In<int64_t> start, In<int64_t> stop) = 0;
    virtual HRESULT IsSyncPoint() = 0;
    virtual HRESULT SetSyncPoint(BOOL is) = 0;
    virtual HRESULT IsPreroll() = 0;
    virtual HRESULT SetPreroll(BOOL is) = 0;
    virtual LONG GetActualDataLength() = 0;
    virtual HRESULT SetActualDataLength(LONG length) = 0;
    virtual HRESULT GetMediaType(Out<void *> out) = 0;
    virtual HRESULT SetMediaType(const MediaType *type) = 0;
    virtual HRESULT IsDiscontinuity() = 0;
    virtual HRESULT SetDiscontinuity(BOOL is) = 0;
    virtual HRESULT GetMediaTime(Out<int64_t> start, Out<int64_t> stop) = 0;
    virtual HRESULT SetMediaTime(In<int64_t> start, In<int64_t> stop) = 0;
};
struct IEnumPins : IUnknown {
    virtual HRESULT Next(ULONG count, mbi::out<IPin *, mbi::times(1)> out, Out<ULONG> got) = 0;
    virtual HRESULT Skip(ULONG count) = 0;
    virtual HRESULT Reset() = 0;
    virtual HRESULT Clone(IEnumPins **out) = 0;
};
struct IEnumFilters : IUnknown {
    virtual HRESULT Next(ULONG count, mbi::out<IBaseFilter *, mbi::times(1)> out, Out<ULONG> got) = 0;
    virtual HRESULT Skip(ULONG count) = 0;
    virtual HRESULT Reset() = 0;
    virtual HRESULT Clone(IEnumFilters **out) = 0;
};
struct IEnumMediaTypes : IUnknown {
    virtual HRESULT Next(ULONG count, mbi::out<void *, mbi::times(1)> out, Out<ULONG> got) = 0;
    virtual HRESULT Skip(ULONG count) = 0;
    virtual HRESULT Reset() = 0;
    virtual HRESULT Clone(IEnumMediaTypes **out) = 0;
};
struct IFilterGraph : IUnknown {
    virtual HRESULT AddFilter(IBaseFilter *filter, mbi::wide name) = 0;
    virtual HRESULT RemoveFilter(IBaseFilter *filter) = 0;
    virtual HRESULT EnumFilters(IEnumFilters **out) = 0;
    virtual HRESULT FindFilterByName(mbi::wide name, IBaseFilter **out) = 0;
    virtual HRESULT ConnectDirect(IPin *from, IPin *to, const MediaType *type) = 0;
    virtual HRESULT Reconnect(IPin *pin) = 0;
    virtual HRESULT Disconnect(IPin *pin) = 0;
    virtual HRESULT SetDefaultSyncSource() = 0;
};
struct IGraphBuilder : IFilterGraph {
    virtual HRESULT Connect(IPin *from, IPin *to) = 0;
    virtual HRESULT Render(IPin *from) = 0;
    virtual HRESULT RenderFile(mbi::wide file, mbi::wide list) = 0;
    virtual HRESULT AddSourceFilter(mbi::wide file, mbi::wide name, IBaseFilter **out) = 0;
    virtual HRESULT SetLogFile(uintptr_t file) = 0;
    virtual HRESULT Abort() = 0;
    virtual HRESULT ShouldOperationContinue() = 0;
};
struct IFilterGraph2 : IGraphBuilder {
    virtual HRESULT AddSourceFilterForMoniker(IUnknown *moniker, IUnknown *context, mbi::wide name, IBaseFilter **out) = 0;
    virtual HRESULT ReconnectEx(IPin *pin, const MediaType *type) = 0;
    virtual HRESULT RenderEx(IPin *from, DWORD flags, DWORD *context) = 0;
};
struct IFileSourceFilter : IUnknown {
    virtual HRESULT Load(mbi::wide file, const MediaType *type) = 0;
    virtual HRESULT GetCurFile(Out<WCHAR *> file, Out<MediaType> type) = 0;
};
struct IReferenceClock : IUnknown {
    virtual HRESULT GetTime(Out<int64_t> time) = 0;
    virtual HRESULT AdviseTime(int64_t base, int64_t stream, HANDLE event, Out<uintptr_t> cookie) = 0;
    virtual HRESULT AdvisePeriodic(int64_t start, int64_t period, HANDLE semaphore, Out<uintptr_t> cookie) = 0;
    virtual HRESULT Unadvise(uintptr_t cookie) = 0;
};
struct IDispatch : IUnknown {
    virtual HRESULT GetTypeInfoCount(UINT *count) = 0;
    virtual HRESULT GetTypeInfo(UINT i, DWORD locale, Out<void *> out) = 0;
    virtual HRESULT GetIDsOfNames(const GUID &iid, void *names, UINT count, DWORD locale, LONG *ids) = 0;
    virtual HRESULT Invoke(LONG id, const GUID &iid, DWORD locale, WORD flags, void *parameters, void *result, void *exception, UINT *argument) = 0;
};
struct IMediaControl : IDispatch {
    virtual HRESULT Run() = 0;
    virtual HRESULT Pause() = 0;
    virtual HRESULT Stop() = 0;
    virtual HRESULT GetState(LONG ms, LONG *state) = 0;
    virtual HRESULT RenderFile(mbi::wide file) = 0;
    virtual HRESULT AddSourceFilter(mbi::wide file, IDispatch **out) = 0;
    virtual HRESULT get_FilterCollection(IDispatch **out) = 0;
    virtual HRESULT get_RegFilterCollection(IDispatch **out) = 0;
    virtual HRESULT StopWhenReady() = 0;
};
struct IMediaEvent : IDispatch {
    virtual HRESULT GetEventHandle(Out<HANDLE> out) = 0;
    virtual HRESULT GetEvent(LONG *code, Out<intptr_t> a, Out<intptr_t> b, LONG ms) = 0;
    virtual HRESULT WaitForCompletion(LONG ms, LONG *code) = 0;
    virtual HRESULT CancelDefaultHandling(LONG code) = 0;
    virtual HRESULT RestoreDefaultHandling(LONG code) = 0;
    virtual HRESULT FreeEventParams(LONG code, intptr_t a, intptr_t b) = 0;
};
struct IMediaEventEx : IMediaEvent {
    virtual HRESULT SetNotifyWindow(HWND window, LONG message, intptr_t data) = 0;
    virtual HRESULT SetNotifyFlags(LONG flags) = 0;
    virtual HRESULT GetNotifyFlags(LONG *flags) = 0;
};
struct IMediaEventSink : IUnknown { virtual HRESULT Notify(LONG code, intptr_t a, intptr_t b) = 0; };
struct IMediaPosition : IDispatch {
    virtual HRESULT get_Duration(double *v) = 0;
    virtual HRESULT put_CurrentPosition(double v) = 0;
    virtual HRESULT get_CurrentPosition(double *v) = 0;
    virtual HRESULT get_StopTime(double *v) = 0;
    virtual HRESULT put_StopTime(double v) = 0;
    virtual HRESULT get_PrerollTime(double *v) = 0;
    virtual HRESULT put_PrerollTime(double v) = 0;
    virtual HRESULT put_Rate(double v) = 0;
    virtual HRESULT get_Rate(double *v) = 0;
    virtual HRESULT CanSeekForward(LONG *can) = 0;
    virtual HRESULT CanSeekBackward(LONG *can) = 0;
};
struct IMediaSeeking : IUnknown {
    virtual HRESULT GetCapabilities(DWORD *flags) = 0;
    virtual HRESULT CheckCapabilities(DWORD *flags) = 0;
    virtual HRESULT IsFormatSupported(const GUID *format) = 0;
    virtual HRESULT QueryPreferredFormat(GUID *format) = 0;
    virtual HRESULT GetTimeFormat(GUID *format) = 0;
    virtual HRESULT IsUsingTimeFormat(const GUID *format) = 0;
    virtual HRESULT SetTimeFormat(const GUID *format) = 0;
    virtual HRESULT GetDuration(int64_t *t) = 0;
    virtual HRESULT GetStopPosition(int64_t *t) = 0;
    virtual HRESULT GetCurrentPosition(int64_t *t) = 0;
    virtual HRESULT ConvertTimeFormat(int64_t *to, const GUID *to_format, int64_t from, const GUID *from_format) = 0;
    virtual HRESULT SetPositions(int64_t *now, DWORD now_flags, int64_t *stop, DWORD stop_flags) = 0;
    virtual HRESULT GetPositions(int64_t *now, int64_t *stop) = 0;
    virtual HRESULT GetAvailable(int64_t *first, int64_t *last) = 0;
    virtual HRESULT SetRate(double rate) = 0;
    virtual HRESULT GetRate(double *rate) = 0;
    virtual HRESULT GetPreroll(int64_t *t) = 0;
};
struct IBasicAudio : IDispatch {
    virtual HRESULT put_Volume(LONG v) = 0;
    virtual HRESULT get_Volume(LONG *v) = 0;
    virtual HRESULT put_Balance(LONG v) = 0;
    virtual HRESULT get_Balance(LONG *v) = 0;
};
struct IBasicVideo : IDispatch {
    virtual HRESULT get_AvgTimePerFrame(double *v) = 0;
    virtual HRESULT get_BitRate(LONG *v) = 0;
    virtual HRESULT get_BitErrorRate(LONG *v) = 0;
    virtual HRESULT get_VideoWidth(LONG *v) = 0;
    virtual HRESULT get_VideoHeight(LONG *v) = 0;
    virtual HRESULT put_SourceLeft(LONG v) = 0;
    virtual HRESULT get_SourceLeft(LONG *v) = 0;
    virtual HRESULT put_SourceWidth(LONG v) = 0;
    virtual HRESULT get_SourceWidth(LONG *v) = 0;
    virtual HRESULT put_SourceTop(LONG v) = 0;
    virtual HRESULT get_SourceTop(LONG *v) = 0;
    virtual HRESULT put_SourceHeight(LONG v) = 0;
    virtual HRESULT get_SourceHeight(LONG *v) = 0;
    virtual HRESULT put_DestinationLeft(LONG v) = 0;
    virtual HRESULT get_DestinationLeft(LONG *v) = 0;
    virtual HRESULT put_DestinationWidth(LONG v) = 0;
    virtual HRESULT get_DestinationWidth(LONG *v) = 0;
    virtual HRESULT put_DestinationTop(LONG v) = 0;
    virtual HRESULT get_DestinationTop(LONG *v) = 0;
    virtual HRESULT put_DestinationHeight(LONG v) = 0;
    virtual HRESULT get_DestinationHeight(LONG *v) = 0;
    virtual HRESULT SetSourcePosition(LONG x, LONG y, LONG w, LONG h) = 0;
    virtual HRESULT GetSourcePosition(LONG *x, LONG *y, LONG *w, LONG *h) = 0;
    virtual HRESULT SetDefaultSourcePosition() = 0;
    virtual HRESULT SetDestinationPosition(LONG x, LONG y, LONG w, LONG h) = 0;
    virtual HRESULT GetDestinationPosition(LONG *x, LONG *y, LONG *w, LONG *h) = 0;
    virtual HRESULT SetDefaultDestinationPosition() = 0;
    virtual HRESULT GetVideoSize(LONG *w, LONG *h) = 0;
    virtual HRESULT GetVideoPaletteEntries(LONG from, LONG count, LONG *got, LONG *palette) = 0;
    virtual HRESULT GetCurrentImage(LONG *size, LONG *dib) = 0;
    virtual HRESULT IsUsingDefaultSource() = 0;
    virtual HRESULT IsUsingDefaultDestination() = 0;
};
struct IBasicVideo2 : IBasicVideo { virtual HRESULT GetPreferredAspectRatio(LONG *x, LONG *y) = 0; };
struct IVideoWindow : IDispatch {
    virtual HRESULT put_Caption(mbi::wide v) = 0;
    virtual HRESULT get_Caption(Out<WCHAR *> v) = 0;
    virtual HRESULT put_WindowStyle(LONG v) = 0;
    virtual HRESULT get_WindowStyle(LONG *v) = 0;
    virtual HRESULT put_WindowStyleEx(LONG v) = 0;
    virtual HRESULT get_WindowStyleEx(LONG *v) = 0;
    virtual HRESULT put_AutoShow(LONG v) = 0;
    virtual HRESULT get_AutoShow(LONG *v) = 0;
    virtual HRESULT put_WindowState(LONG v) = 0;
    virtual HRESULT get_WindowState(LONG *v) = 0;
    virtual HRESULT put_BackgroundPalette(LONG v) = 0;
    virtual HRESULT get_BackgroundPalette(LONG *v) = 0;
    virtual HRESULT put_Visible(LONG v) = 0;
    virtual HRESULT get_Visible(LONG *v) = 0;
    virtual HRESULT put_Left(LONG v) = 0;
    virtual HRESULT get_Left(LONG *v) = 0;
    virtual HRESULT put_Width(LONG v) = 0;
    virtual HRESULT get_Width(LONG *v) = 0;
    virtual HRESULT put_Top(LONG v) = 0;
    virtual HRESULT get_Top(LONG *v) = 0;
    virtual HRESULT put_Height(LONG v) = 0;
    virtual HRESULT get_Height(LONG *v) = 0;
    virtual HRESULT put_Owner(HWND v) = 0;
    virtual HRESULT get_Owner(Out<HWND> v) = 0;
    virtual HRESULT put_MessageDrain(HWND v) = 0;
    virtual HRESULT get_MessageDrain(Out<HWND> v) = 0;
    virtual HRESULT get_BorderColor(LONG *v) = 0;
    virtual HRESULT put_BorderColor(LONG v) = 0;
    virtual HRESULT get_FullScreenMode(LONG *v) = 0;
    virtual HRESULT put_FullScreenMode(LONG v) = 0;
    virtual HRESULT SetWindowForeground(LONG focus) = 0;
    virtual HRESULT NotifyOwnerMessage(HWND w, LONG message, intptr_t a, intptr_t b) = 0;
    virtual HRESULT SetWindowPosition(LONG x, LONG y, LONG w, LONG h) = 0;
    virtual HRESULT GetWindowPosition(LONG *x, LONG *y, LONG *w, LONG *h) = 0;
    virtual HRESULT GetMinIdealImageSize(LONG *w, LONG *h) = 0;
    virtual HRESULT GetMaxIdealImageSize(LONG *w, LONG *h) = 0;
    virtual HRESULT GetRestorePosition(LONG *x, LONG *y, LONG *w, LONG *h) = 0;
    virtual HRESULT HideCursor(LONG hide) = 0;
    virtual HRESULT IsCursorHidden(LONG *hidden) = 0;
};
struct ISampleGrabberCB : IUnknown {
    virtual HRESULT SampleCB(double time, IMediaSample *sample) = 0;
    virtual HRESULT BufferCB(double time, const BYTE *data, LONG size) = 0;
};
struct ISampleGrabber : IUnknown {
    virtual HRESULT SetOneShot(BOOL on) = 0;
    virtual HRESULT SetMediaType(const MediaType *type) = 0;
    virtual HRESULT GetConnectedMediaType(Out<MediaType> type) = 0;
    virtual HRESULT SetBufferSamples(BOOL on) = 0;
    virtual HRESULT GetCurrentBuffer(LONG *size, LONG *to) = 0;
    virtual HRESULT GetCurrentSample(IMediaSample **out) = 0;
    virtual HRESULT SetCallback(ISampleGrabberCB *callback, LONG which) = 0;
};
struct IVMRWindowlessControl : IUnknown {
    virtual HRESULT GetNativeVideoSize(LONG *w, LONG *h, LONG *x, LONG *y) = 0;
    virtual HRESULT GetMinIdealVideoSize(LONG *w, LONG *h) = 0;
    virtual HRESULT GetMaxIdealVideoSize(LONG *w, LONG *h) = 0;
    virtual HRESULT SetVideoPosition(const RECT *from, const RECT *to) = 0;
    virtual HRESULT GetVideoPosition(RECT *from, RECT *to) = 0;
    virtual HRESULT GetAspectRatioMode(DWORD *mode) = 0;
    virtual HRESULT SetAspectRatioMode(DWORD mode) = 0;
    virtual HRESULT SetVideoClippingWindow(HWND window) = 0;
    virtual HRESULT RepaintVideo(HWND window, HANDLE dc) = 0;
    virtual HRESULT DisplayModeChanged() = 0;
    virtual HRESULT GetCurrentImage(Out<BYTE *> dib) = 0;
    virtual HRESULT SetBorderColor(DWORD color) = 0;
    virtual HRESULT GetBorderColor(DWORD *color) = 0;
    virtual HRESULT SetColorKey(DWORD color) = 0;
    virtual HRESULT GetColorKey(DWORD *color) = 0;
};
struct IVMRWindowlessControl9 : IUnknown {
    virtual HRESULT GetNativeVideoSize(LONG *w, LONG *h, LONG *x, LONG *y) = 0;
    virtual HRESULT GetMinIdealVideoSize(LONG *w, LONG *h) = 0;
    virtual HRESULT GetMaxIdealVideoSize(LONG *w, LONG *h) = 0;
    virtual HRESULT SetVideoPosition(const RECT *from, const RECT *to) = 0;
    virtual HRESULT GetVideoPosition(RECT *from, RECT *to) = 0;
    virtual HRESULT GetAspectRatioMode(DWORD *mode) = 0;
    virtual HRESULT SetAspectRatioMode(DWORD mode) = 0;
    virtual HRESULT SetVideoClippingWindow(HWND window) = 0;
    virtual HRESULT RepaintVideo(HWND window, HANDLE dc) = 0;
    virtual HRESULT DisplayModeChanged() = 0;
    virtual HRESULT GetCurrentImage(Out<BYTE *> dib) = 0;
    virtual HRESULT SetBorderColor(DWORD color) = 0;
    virtual HRESULT GetBorderColor(DWORD *color) = 0;
};
struct IVMRFilterConfig : IUnknown {
    virtual HRESULT SetImageCompositor(IUnknown *compositor) = 0;
    virtual HRESULT SetNumberOfStreams(DWORD count) = 0;
    virtual HRESULT GetNumberOfStreams(DWORD *count) = 0;
    virtual HRESULT SetRenderingPrefs(DWORD flags) = 0;
    virtual HRESULT GetRenderingPrefs(DWORD *flags) = 0;
    virtual HRESULT SetRenderingMode(DWORD mode) = 0;
    virtual HRESULT GetRenderingMode(DWORD *mode) = 0;
};
struct IVMRFilterConfig9 : IUnknown {
    virtual HRESULT SetImageCompositor(IUnknown *compositor) = 0;
    virtual HRESULT SetNumberOfStreams(DWORD count) = 0;
    virtual HRESULT GetNumberOfStreams(DWORD *count) = 0;
    virtual HRESULT SetRenderingPrefs(DWORD flags) = 0;
    virtual HRESULT GetRenderingPrefs(DWORD *flags) = 0;
    virtual HRESULT SetRenderingMode(DWORD mode) = 0;
    virtual HRESULT GetRenderingMode(DWORD *mode) = 0;
};
struct ICreateDevEnum : IUnknown { virtual HRESULT CreateClassEnumerator(const GUID &category, IEnumMoniker **out, DWORD flags) = 0; };
struct IEnumMoniker : IUnknown {
    virtual HRESULT Next(ULONG count, mbi::out<IMoniker *, mbi::times(1)> out, Out<ULONG> got) = 0;
    virtual HRESULT Skip(ULONG count) = 0;
    virtual HRESULT Reset() = 0;
    virtual HRESULT Clone(IEnumMoniker **out) = 0;
};
struct IPersistStream : IPersist {
    virtual HRESULT IsDirty() = 0;
    virtual HRESULT Load(IStream *from) = 0;
    virtual HRESULT Save(IStream *to, BOOL clear) = 0;
    virtual HRESULT GetSizeMax(uint64_t *size) = 0;
};
struct IMoniker : IPersistStream {
    virtual HRESULT BindToObject(IUnknown *context, IMoniker *left, const GUID &iid, mbi::any out) = 0;
    virtual HRESULT BindToStorage(IUnknown *context, IMoniker *left, const GUID &iid, mbi::any out) = 0;
    virtual HRESULT Reduce(IUnknown *context, DWORD how, IMoniker **left, IMoniker **out) = 0;
    virtual HRESULT ComposeWith(IMoniker *right, BOOL only, IMoniker **out) = 0;
    virtual HRESULT Enum(BOOL forward, IEnumMoniker **out) = 0;
    virtual HRESULT IsEqual(IMoniker *other) = 0;
    virtual HRESULT Hash(DWORD *hash) = 0;
    virtual HRESULT IsRunning(IUnknown *context, IMoniker *left, IMoniker *running) = 0;
    virtual HRESULT GetTimeOfLastChange(IUnknown *context, IMoniker *left, uint64_t *time) = 0;
    virtual HRESULT Inverse(IMoniker **out) = 0;
    virtual HRESULT CommonPrefixWith(IMoniker *other, IMoniker **out) = 0;
    virtual HRESULT RelativePathTo(IMoniker *other, IMoniker **out) = 0;
    virtual HRESULT GetDisplayName(IUnknown *context, IMoniker *left, Out<WCHAR *> name) = 0;
    virtual HRESULT ParseDisplayName(IUnknown *context, IMoniker *left, mbi::wide name, ULONG *eaten, IMoniker **out) = 0;
    virtual HRESULT IsSystemMoniker(DWORD *which) = 0;
};
struct IPropertyBag : IUnknown {
    virtual HRESULT Read(mbi::wide name, void *variant, IUnknown *log) = 0;
    virtual HRESULT Write(mbi::wide name, const void *variant) = 0;
};
struct IFilterMapper2 : IUnknown {
    virtual HRESULT CreateCategory(const GUID &category, DWORD merit, mbi::wide description) = 0;
    virtual HRESULT UnregisterFilter(const GUID *category, mbi::wide instance, const GUID &filter) = 0;
    virtual HRESULT RegisterFilter(const GUID &filter, mbi::wide name, IMoniker **moniker, const GUID *category, mbi::wide instance, const void *what) = 0;
    virtual HRESULT EnumMatchingFilters(IEnumMoniker **out, DWORD flags, BOOL exact, DWORD merit, BOOL input, DWORD ins, const void *in_types, const void *in_medium, const void *in_category, BOOL render, BOOL output, DWORD outs, const void *out_types, const void *out_medium, const void *out_category) = 0;
};
struct IAMFilterMiscFlags : IUnknown { virtual ULONG GetMiscFlags() = 0; };
MBI_INTERFACE(IPersist, IUnknown, "0000010C-0000-0000-C000-000000000046", GetClassID)
MBI_INTERFACE(IMediaFilter, IPersist, "56A86899-0AD4-11CE-B03A-0020AF0BA770", Stop, Pause, Run, GetState, SetSyncSource, GetSyncSource)
MBI_INTERFACE(IBaseFilter, IMediaFilter, "56A86895-0AD4-11CE-B03A-0020AF0BA770", EnumPins, FindPin, QueryFilterInfo, JoinFilterGraph, QueryVendorInfo)
MBI_INTERFACE(IPin, IUnknown, "56A86891-0AD4-11CE-B03A-0020AF0BA770", Connect, ReceiveConnection, Disconnect, ConnectedTo, ConnectionMediaType, QueryPinInfo, QueryDirection, QueryId, QueryAccept, EnumMediaTypes, QueryInternalConnections, EndOfStream, BeginFlush, EndFlush, NewSegment)
MBI_INTERFACE(IMemInputPin, IUnknown, "56A8689D-0AD4-11CE-B03A-0020AF0BA770", GetAllocator, NotifyAllocator, GetAllocatorRequirements, Receive, ReceiveMultiple, ReceiveCanBlock)
MBI_INTERFACE(IMemAllocator, IUnknown, "56A8689C-0AD4-11CE-B03A-0020AF0BA770", SetProperties, GetProperties, Commit, Decommit, GetBuffer, ReleaseBuffer)
MBI_INTERFACE(IMediaSample, IUnknown, "56A8689A-0AD4-11CE-B03A-0020AF0BA770", GetPointer, GetSize, GetTime, SetTime, IsSyncPoint, SetSyncPoint, IsPreroll, SetPreroll, GetActualDataLength, SetActualDataLength, GetMediaType, SetMediaType, IsDiscontinuity, SetDiscontinuity, GetMediaTime, SetMediaTime)
MBI_INTERFACE(IEnumPins, IUnknown, "56A86892-0AD4-11CE-B03A-0020AF0BA770", Next, Skip, Reset, Clone)
MBI_INTERFACE(IEnumFilters, IUnknown, "56A86893-0AD4-11CE-B03A-0020AF0BA770", Next, Skip, Reset, Clone)
MBI_INTERFACE(IEnumMediaTypes, IUnknown, "89C31040-846B-11CE-97D3-00AA0055595A", Next, Skip, Reset, Clone)
MBI_INTERFACE(IFilterGraph, IUnknown, "56A8689F-0AD4-11CE-B03A-0020AF0BA770", AddFilter, RemoveFilter, EnumFilters, FindFilterByName, ConnectDirect, Reconnect, Disconnect, SetDefaultSyncSource)
MBI_INTERFACE(IGraphBuilder, IFilterGraph, "56A868A9-0AD4-11CE-B03A-0020AF0BA770", Connect, Render, RenderFile, AddSourceFilter, SetLogFile, Abort, ShouldOperationContinue)
MBI_INTERFACE(IFilterGraph2, IGraphBuilder, "36B73882-C2C8-11CF-8B46-00805F6CEF60", AddSourceFilterForMoniker, ReconnectEx, RenderEx)
MBI_INTERFACE(IFileSourceFilter, IUnknown, "56A868A6-0AD4-11CE-B03A-0020AF0BA770", Load, GetCurFile)
MBI_INTERFACE(IReferenceClock, IUnknown, "56A86897-0AD4-11CE-B03A-0020AF0BA770", GetTime, AdviseTime, AdvisePeriodic, Unadvise)
MBI_INTERFACE(IDispatch, IUnknown, "00020400-0000-0000-C000-000000000046", GetTypeInfoCount, GetTypeInfo, GetIDsOfNames, Invoke)
MBI_INTERFACE(IMediaControl, IDispatch, "56A868B1-0AD4-11CE-B03A-0020AF0BA770", Run, Pause, Stop, GetState, RenderFile, AddSourceFilter, get_FilterCollection, get_RegFilterCollection, StopWhenReady)
MBI_INTERFACE(IMediaEvent, IDispatch, "56A868B6-0AD4-11CE-B03A-0020AF0BA770", GetEventHandle, GetEvent, WaitForCompletion, CancelDefaultHandling, RestoreDefaultHandling, FreeEventParams)
MBI_INTERFACE(IMediaEventEx, IMediaEvent, "56A868C0-0AD4-11CE-B03A-0020AF0BA770", SetNotifyWindow, SetNotifyFlags, GetNotifyFlags)
MBI_INTERFACE(IMediaEventSink, IUnknown, "56A868A2-0AD4-11CE-B03A-0020AF0BA770", Notify)
MBI_INTERFACE(IMediaPosition, IDispatch, "56A868B2-0AD4-11CE-B03A-0020AF0BA770", get_Duration, put_CurrentPosition, get_CurrentPosition, get_StopTime, put_StopTime, get_PrerollTime, put_PrerollTime, put_Rate, get_Rate, CanSeekForward, CanSeekBackward)
MBI_INTERFACE(IMediaSeeking, IUnknown, "36B73880-C2C8-11CF-8B46-00805F6CEF60", GetCapabilities, CheckCapabilities, IsFormatSupported, QueryPreferredFormat, GetTimeFormat, IsUsingTimeFormat, SetTimeFormat, GetDuration, GetStopPosition, GetCurrentPosition, ConvertTimeFormat, SetPositions, GetPositions, GetAvailable, SetRate, GetRate, GetPreroll)
MBI_INTERFACE(IBasicAudio, IDispatch, "56A868B3-0AD4-11CE-B03A-0020AF0BA770", put_Volume, get_Volume, put_Balance, get_Balance)
MBI_INTERFACE(IBasicVideo, IDispatch, "56A868B5-0AD4-11CE-B03A-0020AF0BA770", get_AvgTimePerFrame, get_BitRate, get_BitErrorRate, get_VideoWidth, get_VideoHeight, put_SourceLeft, get_SourceLeft, put_SourceWidth, get_SourceWidth, put_SourceTop, get_SourceTop, put_SourceHeight, get_SourceHeight, put_DestinationLeft, get_DestinationLeft, put_DestinationWidth, get_DestinationWidth, put_DestinationTop, get_DestinationTop, put_DestinationHeight, get_DestinationHeight, SetSourcePosition, GetSourcePosition, SetDefaultSourcePosition, SetDestinationPosition, GetDestinationPosition, SetDefaultDestinationPosition, GetVideoSize, GetVideoPaletteEntries, GetCurrentImage, IsUsingDefaultSource, IsUsingDefaultDestination)
MBI_INTERFACE(IBasicVideo2, IBasicVideo, "329BB360-F6EA-11D1-9038-00A0C9697298", GetPreferredAspectRatio)
MBI_INTERFACE(IVideoWindow, IDispatch, "56A868B4-0AD4-11CE-B03A-0020AF0BA770", put_Caption, get_Caption, put_WindowStyle, get_WindowStyle, put_WindowStyleEx, get_WindowStyleEx, put_AutoShow, get_AutoShow, put_WindowState, get_WindowState, put_BackgroundPalette, get_BackgroundPalette, put_Visible, get_Visible, put_Left, get_Left, put_Width, get_Width, put_Top, get_Top, put_Height, get_Height, put_Owner, get_Owner, put_MessageDrain, get_MessageDrain, get_BorderColor, put_BorderColor, get_FullScreenMode, put_FullScreenMode, SetWindowForeground, NotifyOwnerMessage, SetWindowPosition, GetWindowPosition, GetMinIdealImageSize, GetMaxIdealImageSize, GetRestorePosition, HideCursor, IsCursorHidden)
MBI_INTERFACE(ISampleGrabberCB, IUnknown, "0579154A-2B53-4994-B0D0-E773148EFF85", SampleCB, BufferCB)
MBI_INTERFACE(ISampleGrabber, IUnknown, "6B652FFF-11FE-4FCE-92AD-0266B5D7C78F", SetOneShot, SetMediaType, GetConnectedMediaType, SetBufferSamples, GetCurrentBuffer, GetCurrentSample, SetCallback)
MBI_INTERFACE(IVMRWindowlessControl, IUnknown, "0EB1088C-4DCD-46F0-878F-39DAE86A51B7", GetNativeVideoSize, GetMinIdealVideoSize, GetMaxIdealVideoSize, SetVideoPosition, GetVideoPosition, GetAspectRatioMode, SetAspectRatioMode, SetVideoClippingWindow, RepaintVideo, DisplayModeChanged, GetCurrentImage, SetBorderColor, GetBorderColor, SetColorKey, GetColorKey)
MBI_INTERFACE(IVMRWindowlessControl9, IUnknown, "8F537D09-F85E-4414-B23B-502E54C79927", GetNativeVideoSize, GetMinIdealVideoSize, GetMaxIdealVideoSize, SetVideoPosition, GetVideoPosition, GetAspectRatioMode, SetAspectRatioMode, SetVideoClippingWindow, RepaintVideo, DisplayModeChanged, GetCurrentImage, SetBorderColor, GetBorderColor)
MBI_INTERFACE(IVMRFilterConfig, IUnknown, "9E5530C5-7034-48B4-BB46-0B8A6EFC8E36", SetImageCompositor, SetNumberOfStreams, GetNumberOfStreams, SetRenderingPrefs, GetRenderingPrefs, SetRenderingMode, GetRenderingMode)
MBI_INTERFACE(IVMRFilterConfig9, IUnknown, "5A804648-4F66-4867-9C43-4F5C822CF1B8", SetImageCompositor, SetNumberOfStreams, GetNumberOfStreams, SetRenderingPrefs, GetRenderingPrefs, SetRenderingMode, GetRenderingMode)
MBI_INTERFACE(ICreateDevEnum, IUnknown, "29840822-5B84-11D0-BD3B-00A0C911CE86", CreateClassEnumerator)
MBI_INTERFACE(IEnumMoniker, IUnknown, "00000102-0000-0000-C000-000000000046", Next, Skip, Reset, Clone)
MBI_INTERFACE(IPersistStream, IPersist, "00000109-0000-0000-C000-000000000046", IsDirty, Load, Save, GetSizeMax)
MBI_INTERFACE(IMoniker, IPersistStream, "0000000F-0000-0000-C000-000000000046", BindToObject, BindToStorage, Reduce, ComposeWith, Enum, IsEqual, Hash, IsRunning, GetTimeOfLastChange, Inverse, CommonPrefixWith, RelativePathTo, GetDisplayName, ParseDisplayName, IsSystemMoniker)
MBI_INTERFACE(IPropertyBag, IUnknown, "55272A00-42CB-11CE-8135-00AA004BB851", Read, Write)
MBI_INTERFACE(IFilterMapper2, IUnknown, "B79BB0B0-33C1-11D1-ABE1-00A0C905F375", CreateCategory, UnregisterFilter, RegisterFilter, EnumMatchingFilters)
MBI_INTERFACE(IAMFilterMiscFlags, IUnknown, "2DD74950-A890-11D1-ABE8-00A0C905F375", GetMiscFlags)

NAMED(CLSID_FilterGraph, "E436EBB3-524F-11CE-9F53-0020AF0BA770")
NAMED(CLSID_FilterGraphNoThread, "E436EBB8-524F-11CE-9F53-0020AF0BA770")
NAMED(CLSID_AsyncReader, "E436EBB5-524F-11CE-9F53-0020AF0BA770")
NAMED(CLSID_MemoryAllocator, "1E651CC0-B199-11D0-8212-00C04FC32C45")
NAMED(CLSID_SystemClock, "E436EBB1-524F-11CE-9F53-0020AF0BA770")
NAMED(CLSID_VideoRenderer, "70E102B0-5556-11CE-97C0-00AA0055595A")
NAMED(CLSID_VideoRendererDefault, "6BC1CFFA-8FC1-4261-AC22-CFB4CC38DB50")
NAMED(CLSID_VideoMixingRenderer, "B87BEB7B-8D29-423F-AE4D-6582C10175AC")
NAMED(CLSID_VideoMixingRenderer9, "51B4ABF3-748F-4E3B-A276-C828330E926A")
ALONE(CLSID_EnhancedVideoRenderer, "FA10746C-9B63-4B6C-BC49-FC300EA5F256")
NAMED(CLSID_DSoundRender, "79376820-07D0-11CF-A24D-0020AFD79767")
NAMED(CLSID_AudioRender, "E30629D1-27E5-11CE-875D-00608CB78066")
NAMED(CLSID_SampleGrabber, "C1F400A0-3F08-11D3-9F0B-006008039E37")
ALONE(CLSID_NullRenderer, "C1F400A4-3F08-11D3-9F0B-006008039E37")
NAMED(CLSID_SystemDeviceEnum, "62BE5D10-60EB-11D0-BD3B-00A0C911CE86")
NAMED(CLSID_FilterMapper2, "CDA42200-BD88-11D0-BD4E-00A0C911CE86")
NAMED(CLSID_AudioRendererCategory, "E0F158E1-CB04-11D0-BD4E-00A0C911CE86")
NAMED(MEDIATYPE_Stream, "E436EB83-524F-11CE-9F53-0020AF0BA770")
NAMED(MEDIASUBTYPE_RGB32, "E436EB7E-524F-11CE-9F53-0020AF0BA770")
NAMED(MEDIASUBTYPE_RGB24, "E436EB7D-524F-11CE-9F53-0020AF0BA770")
NAMED(MEDIASUBTYPE_RGB555, "E436EB7C-524F-11CE-9F53-0020AF0BA770")
NAMED(MEDIASUBTYPE_RGB565, "E436EB7B-524F-11CE-9F53-0020AF0BA770")
NAMED(MEDIASUBTYPE_ARGB32, "773C9AC0-3274-11D0-B724-00AA006C1A01")
NAMED(FORMAT_VideoInfo, "05589F80-C356-11CE-BF01-00AA0055595A")
NAMED(FORMAT_VideoInfo2, "F72A76A0-EB0A-11D0-ACE4-0000C0CC16BA")
NAMED(FORMAT_WaveFormatEx, "05589F81-C356-11CE-BF01-00AA0055595A")
NAMED(TIME_FORMAT_MEDIA_TIME, "7B785574-8C82-11CF-BC0C-00AA00AC74F6")
