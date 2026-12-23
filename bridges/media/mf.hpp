// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// Media Foundation's interfaces, from Microsoft's documentation of mfobjects.h, mfidl.h, mftransform.h, mfreadwrite.h,
// evr.h, mfmediaengine.h and mfplay.h. The documentation lists methods by name; their order, which it doesn't tell, is
// compared by tests/media/layout.py with what a compiler makes of the headers.
#pragma once
#include "../audio/engine.hpp"

// Pointers to values that the program's own objects fill or read: the bridge calls these methods too.
template <class T> using Out = mbi::out<T>;
template <class T> using In = mbi::in<T>;

struct RECT { LONG left, top, right, bottom; bool operator==(const RECT &) const = default; LONG width() const { return right - left; } LONG height() const { return bottom - top; } };
struct SIZE { LONG cx, cy; };
struct POINT { LONG x, y; };
struct NormalizedRect { float left, top, right, bottom; };
template <> inline constexpr int mbi::reals<NormalizedRect> = 4;

// A PROPVARIANT, by another name than the audio bridge's, which knows fewer kinds.
struct IUnknown;
struct PropValue {
    WORD vt, reserved[3];
    union {
        uint32_t u32; int32_t i32; int64_t i64; uint64_t u64; double f64; float f32; int16_t i16; void *pointer; IUnknown *object;
        struct { ULONG size; ULONG pad; BYTE *data; } blob;
        uint64_t both[2];
    };
};
struct PropBlob { ULONG size; BYTE *data; };
MBI_STRUCTURE(PropBlob, "size:u32 data:ptr")
MBI_STRUCTURE(PropValue, "vt:u16 reserved:u16*3 value:union:object:IUnknown@vt=13|ptr@vt=30,31,72|PropBlob@vt=65,4113|u64")
static_assert(sizeof(PropValue) == 24);
constexpr WORD VT_EMPTY = 0, VT_R4 = 4, VT_R8 = 5, VT_BOOL = 11, VT_UNKNOWN = 13, VT_UI4 = 19, VT_I8 = 20, VT_UI8 = 21, VT_LPWSTR = 31, VT_BLOB = 65, VT_CLSID = 72;

MBI_FORWARD(IMFAttributes) MBI_FORWARD(IMFMediaType) MBI_FORWARD(IMFMediaBuffer) MBI_FORWARD(IMF2DBuffer) MBI_FORWARD(IMF2DBuffer2) MBI_FORWARD(IMFDXGIBuffer) MBI_FORWARD(IMFSample)
MBI_FORWARD(IMFMediaEvent) MBI_FORWARD(IMFMediaEventGenerator) MBI_FORWARD(IMFMediaEventQueue) MBI_FORWARD(IMFAsyncResult) MBI_FORWARD(IMFAsyncCallback)
MBI_FORWARD(IMFByteStream) MBI_FORWARD(IMFCollection) MBI_FORWARD(IMFActivate) MBI_FORWARD(IMFMediaSource) MBI_FORWARD(IMFMediaStream) MBI_FORWARD(IMFStreamDescriptor)
MBI_FORWARD(IMFPresentationDescriptor) MBI_FORWARD(IMFMediaTypeHandler) MBI_FORWARD(IMFSourceResolver) MBI_FORWARD(IMFTopologyNode) MBI_FORWARD(IMFTopology) MBI_FORWARD(IMFTopoLoader)
MBI_FORWARD(IMFMediaSession) MBI_FORWARD(IMFMediaSink) MBI_FORWARD(IMFStreamSink) MBI_FORWARD(IMFClock) MBI_FORWARD(IMFPresentationClock) MBI_FORWARD(IMFPresentationTimeSource)
MBI_FORWARD(IMFClockStateSink) MBI_FORWARD(IMFGetService) MBI_FORWARD(IMFRateControl) MBI_FORWARD(IMFRateSupport) MBI_FORWARD(IMFSimpleAudioVolume) MBI_FORWARD(IMFAudioStreamVolume)
MBI_FORWARD(IMFVideoDisplayControl) MBI_FORWARD(IMFSampleGrabberSinkCallback) MBI_FORWARD(IMFTransform) MBI_FORWARD(IMFSourceReader) MBI_FORWARD(IMFSourceReaderEx)
MBI_FORWARD(IMFSourceReaderCallback) MBI_FORWARD(IMFReadWriteClassFactory) MBI_FORWARD(IMFDXGIDeviceManager)
MBI_FORWARD(IMFShutdown) MBI_FORWARD(ISequentialStream) MBI_FORWARD(IStream) MBI_FORWARD(IMFVideoMediaType) MBI_FORWARD(IMFAudioMediaType)

struct ISequentialStream : IUnknown {
    virtual HRESULT Read(mbi::out<BYTE, mbi::times(2)> to, ULONG size, Out<ULONG> read) = 0;
    virtual HRESULT Write(mbi::in<BYTE, mbi::times(2)> from, ULONG size, Out<ULONG> written) = 0;
};
struct STATSTG { WCHAR *pwcsName; DWORD type; uint64_t cbSize, mtime, ctime, atime; DWORD grfMode, grfLocksSupported; GUID clsid; DWORD grfStateBits, reserved; };
MBI_STRUCTURE(STATSTG, "name:ptr type:u32 size:u64 times:u64*3 mode:u32 locks:u32 clsid:u32*4 state:u32 reserved:u32")
struct IStream : ISequentialStream {
    virtual HRESULT Seek(int64_t by, DWORD from, Out<uint64_t> now) = 0;
    virtual HRESULT SetSize(uint64_t size) = 0;
    virtual HRESULT CopyTo(IStream *to, uint64_t size, Out<uint64_t> read, Out<uint64_t> written) = 0;
    virtual HRESULT Commit(DWORD flags) = 0;
    virtual HRESULT Revert() = 0;
    virtual HRESULT LockRegion(uint64_t at, uint64_t size, DWORD type) = 0;
    virtual HRESULT UnlockRegion(uint64_t at, uint64_t size, DWORD type) = 0;
    virtual HRESULT Stat(Out<STATSTG> out, DWORD flags) = 0;
    virtual HRESULT Clone(IStream **out) = 0;
};
MBI_INTERFACE(ISequentialStream, IUnknown, "0C733A30-2A1C-11CE-ADE5-00AA0044773D", Read, Write)
MBI_INTERFACE(IStream, ISequentialStream, "0000000C-0000-0000-C000-000000000046", Seek, SetSize, CopyTo, Commit, Revert, LockRegion, UnlockRegion, Stat, Clone)

// mfobjects.h

struct IMFAttributes : IUnknown {
    virtual HRESULT GetItem(const GUID &key, Out<PropValue> value) = 0;
    virtual HRESULT GetItemType(const GUID &key, Out<DWORD> type) = 0;
    virtual HRESULT CompareItem(const GUID &key, const PropValue *value, Out<BOOL> result) = 0;
    virtual HRESULT Compare(IMFAttributes *theirs, DWORD type, Out<BOOL> result) = 0;
    virtual HRESULT GetUINT32(const GUID &key, Out<UINT> value) = 0;
    virtual HRESULT GetUINT64(const GUID &key, Out<uint64_t> value) = 0;
    virtual HRESULT GetDouble(const GUID &key, Out<double> value) = 0;
    virtual HRESULT GetGUID(const GUID &key, mbi::out<uint32_t, mbi::fixed(4)> value) = 0;
    virtual HRESULT GetStringLength(const GUID &key, Out<UINT> length) = 0;
    virtual HRESULT GetString(const GUID &key, mbi::out<WCHAR, mbi::times(3)> value, UINT size, Out<UINT> length) = 0;
    virtual HRESULT GetAllocatedString(const GUID &key, Out<WCHAR *> value, Out<UINT> length) = 0;
    virtual HRESULT GetBlobSize(const GUID &key, Out<UINT> size) = 0;
    virtual HRESULT GetBlob(const GUID &key, mbi::out<BYTE, mbi::times(3)> to, UINT room, Out<UINT> size) = 0;
    virtual HRESULT GetAllocatedBlob(const GUID &key, Out<BYTE *> to, Out<UINT> size) = 0;
    virtual HRESULT GetUnknown(const GUID &key, const GUID &iid, mbi::any out) = 0;
    virtual HRESULT SetItem(const GUID &key, const PropValue *value) = 0;
    virtual HRESULT DeleteItem(const GUID &key) = 0;
    virtual HRESULT DeleteAllItems() = 0;
    virtual HRESULT SetUINT32(const GUID &key, UINT value) = 0;
    virtual HRESULT SetUINT64(const GUID &key, uint64_t value) = 0;
    virtual HRESULT SetDouble(const GUID &key, double value) = 0;
    virtual HRESULT SetGUID(const GUID &key, const GUID &value) = 0;
    virtual HRESULT SetString(const GUID &key, mbi::wide value) = 0;
    virtual HRESULT SetBlob(const GUID &key, mbi::in<BYTE, mbi::times(3)> from, UINT size) = 0;
    virtual HRESULT SetUnknown(const GUID &key, IUnknown *value) = 0;
    virtual HRESULT LockStore() = 0;
    virtual HRESULT UnlockStore() = 0;
    virtual HRESULT GetCount(Out<UINT> count) = 0;
    virtual HRESULT GetItemByIndex(UINT index, mbi::out<uint32_t, mbi::fixed(4)> key, Out<PropValue> value) = 0;
    virtual HRESULT CopyAllItems(IMFAttributes *to) = 0;
};
struct IMFMediaType : IMFAttributes {
    virtual HRESULT GetMajorType(mbi::out<uint32_t, mbi::fixed(4)> type) = 0;
    virtual HRESULT IsCompressedFormat(Out<BOOL> compressed) = 0;
    virtual HRESULT IsEqual(IMFMediaType *other, Out<DWORD> flags) = 0;
    virtual HRESULT GetRepresentation(GUID kind, Out<void *> out) = 0;
    virtual HRESULT FreeRepresentation(GUID kind, void *what) = 0;
};
struct IMFVideoMediaType : IMFMediaType {
    virtual const void *GetVideoFormat() = 0;
    virtual HRESULT GetVideoRepresentation(GUID kind, Out<void *> out, LONG stride) = 0;
};
struct IMFAudioMediaType : IMFMediaType { virtual const void *GetAudioFormat() = 0; };
struct IMFMediaBuffer : IUnknown {
    virtual HRESULT Lock(Out<BYTE *> data, Out<DWORD> most, Out<DWORD> length) = 0;
    virtual HRESULT Unlock() = 0;
    virtual HRESULT GetCurrentLength(Out<DWORD> length) = 0;
    virtual HRESULT SetCurrentLength(DWORD length) = 0;
    virtual HRESULT GetMaxLength(Out<DWORD> length) = 0;
};
struct IMF2DBuffer : IUnknown {
    virtual HRESULT Lock2D(Out<BYTE *> line, Out<LONG> pitch) = 0;
    virtual HRESULT Unlock2D() = 0;
    virtual HRESULT GetScanline0AndPitch(Out<BYTE *> line, Out<LONG> pitch) = 0;
    virtual HRESULT IsContiguousFormat(Out<BOOL> is) = 0;
    virtual HRESULT GetContiguousLength(Out<DWORD> length) = 0;
    virtual HRESULT ContiguousCopyTo(mbi::out<BYTE, mbi::times(2)> to, DWORD size) = 0;
    virtual HRESULT ContiguousCopyFrom(mbi::in<BYTE, mbi::times(2)> from, DWORD size) = 0;
};
struct IMF2DBuffer2 : IMF2DBuffer {
    virtual HRESULT Lock2DSize(DWORD flags, Out<BYTE *> line, Out<LONG> pitch, Out<BYTE *> start, Out<DWORD> length) = 0;
    virtual HRESULT Copy2DTo(IMF2DBuffer2 *to) = 0;
};
struct IMFDXGIBuffer : IUnknown {
    virtual HRESULT GetResource(const GUID &iid, mbi::any out) = 0;
    virtual HRESULT GetSubresourceIndex(Out<UINT> index) = 0;
    virtual HRESULT GetUnknown(const GUID &key, const GUID &iid, mbi::any out) = 0;
    virtual HRESULT SetUnknown(const GUID &key, IUnknown *what) = 0;
};
struct IMFSample : IMFAttributes {
    virtual HRESULT GetSampleFlags(Out<DWORD> flags) = 0;
    virtual HRESULT SetSampleFlags(DWORD flags) = 0;
    virtual HRESULT GetSampleTime(Out<int64_t> time) = 0;
    virtual HRESULT SetSampleTime(int64_t time) = 0;
    virtual HRESULT GetSampleDuration(Out<int64_t> duration) = 0;
    virtual HRESULT SetSampleDuration(int64_t duration) = 0;
    virtual HRESULT GetBufferCount(Out<DWORD> count) = 0;
    virtual HRESULT GetBufferByIndex(DWORD index, IMFMediaBuffer **out) = 0;
    virtual HRESULT ConvertToContiguousBuffer(IMFMediaBuffer **out) = 0;
    virtual HRESULT AddBuffer(IMFMediaBuffer *buffer) = 0;
    virtual HRESULT RemoveBufferByIndex(DWORD index) = 0;
    virtual HRESULT RemoveAllBuffers() = 0;
    virtual HRESULT GetTotalLength(Out<DWORD> length) = 0;
    virtual HRESULT CopyToBuffer(IMFMediaBuffer *to) = 0;
};
struct IMFMediaEvent : IMFAttributes {
    virtual HRESULT GetType(Out<DWORD> type) = 0;
    virtual HRESULT GetExtendedType(mbi::out<uint32_t, mbi::fixed(4)> type) = 0;
    virtual HRESULT GetStatus(Out<HRESULT> status) = 0;
    virtual HRESULT GetValue(Out<PropValue> value) = 0;
};
struct IMFMediaEventGenerator : IUnknown {
    virtual HRESULT GetEvent(DWORD flags, IMFMediaEvent **out) = 0;
    virtual HRESULT BeginGetEvent(IMFAsyncCallback *callback, IUnknown *state) = 0;
    virtual HRESULT EndGetEvent(IMFAsyncResult *result, IMFMediaEvent **out) = 0;
    virtual HRESULT QueueEvent(DWORD type, const GUID &extended, HRESULT status, const PropValue *value) = 0;
};
struct IMFMediaEventQueue : IUnknown {
    virtual HRESULT GetEvent(DWORD flags, IMFMediaEvent **out) = 0;
    virtual HRESULT BeginGetEvent(IMFAsyncCallback *callback, IUnknown *state) = 0;
    virtual HRESULT EndGetEvent(IMFAsyncResult *result, IMFMediaEvent **out) = 0;
    virtual HRESULT QueueEvent(IMFMediaEvent *event) = 0;
    virtual HRESULT QueueEventParamVar(DWORD type, const GUID &extended, HRESULT status, const PropValue *value) = 0;
    virtual HRESULT QueueEventParamUnk(DWORD type, const GUID &extended, HRESULT status, IUnknown *value) = 0;
    virtual HRESULT Shutdown() = 0;
};
struct IMFAsyncResult : IUnknown {
    virtual HRESULT GetState(IUnknown **out) = 0;
    virtual HRESULT GetStatus() = 0;
    virtual HRESULT SetStatus(HRESULT status) = 0;
    virtual HRESULT GetObject(IUnknown **out) = 0;
    virtual IUnknown *GetStateNoAddRef() = 0;
};
struct IMFAsyncCallback : IUnknown {
    virtual HRESULT GetParameters(Out<DWORD> flags, Out<DWORD> queue) = 0;
    virtual HRESULT Invoke(IMFAsyncResult *result) = 0;
};
struct IMFByteStream : IUnknown {
    virtual HRESULT GetCapabilities(Out<DWORD> flags) = 0;
    virtual HRESULT GetLength(Out<uint64_t> length) = 0;
    virtual HRESULT SetLength(uint64_t length) = 0;
    virtual HRESULT GetCurrentPosition(Out<uint64_t> at) = 0;
    virtual HRESULT SetCurrentPosition(uint64_t at) = 0;
    virtual HRESULT IsEndOfStream(Out<BOOL> end) = 0;
    virtual HRESULT Read(mbi::out<BYTE, mbi::times(2)> to, ULONG size, Out<ULONG> read) = 0;
    virtual HRESULT BeginRead(BYTE *to, ULONG size, IMFAsyncCallback *callback, IUnknown *state) = 0;
    virtual HRESULT EndRead(IMFAsyncResult *result, Out<ULONG> read) = 0;
    virtual HRESULT Write(mbi::in<BYTE, mbi::times(2)> from, ULONG size, Out<ULONG> written) = 0;
    virtual HRESULT BeginWrite(const BYTE *from, ULONG size, IMFAsyncCallback *callback, IUnknown *state) = 0;
    virtual HRESULT EndWrite(IMFAsyncResult *result, Out<ULONG> written) = 0;
    virtual HRESULT Seek(DWORD from, int64_t by, DWORD flags, Out<uint64_t> at) = 0;
    virtual HRESULT Flush() = 0;
    virtual HRESULT Close() = 0;
};
struct IMFCollection : IUnknown {
    virtual HRESULT GetElementCount(Out<DWORD> count) = 0;
    virtual HRESULT GetElement(DWORD index, IUnknown **out) = 0;
    virtual HRESULT AddElement(IUnknown *what) = 0;
    virtual HRESULT RemoveElement(DWORD index, IUnknown **out) = 0;
    virtual HRESULT InsertElementAt(DWORD index, IUnknown *what) = 0;
    virtual HRESULT RemoveAllElements() = 0;
};
struct IMFActivate : IMFAttributes {
    virtual HRESULT ActivateObject(const GUID &iid, mbi::any out) = 0;
    virtual HRESULT ShutdownObject() = 0;
    virtual HRESULT DetachObject() = 0;
};
struct IMFDXGIDeviceManager : IUnknown {
    virtual HRESULT CloseDeviceHandle(HANDLE device) = 0;
    virtual HRESULT GetVideoService(HANDLE device, const GUID &iid, mbi::any out) = 0;
    virtual HRESULT LockDevice(HANDLE device, const GUID &iid, mbi::any out, BOOL wait) = 0;
    virtual HRESULT OpenDeviceHandle(Out<HANDLE> out) = 0;
    virtual HRESULT ResetDevice(IUnknown *device, UINT token) = 0;
    virtual HRESULT TestDevice(HANDLE device) = 0;
    virtual HRESULT UnlockDevice(HANDLE device, BOOL save) = 0;
};
MBI_INTERFACE(IMFAttributes, IUnknown, "2CD2D921-C447-44A7-A13C-4ADABFC247E3", GetItem, GetItemType, CompareItem, Compare, GetUINT32, GetUINT64, GetDouble, GetGUID, GetStringLength, GetString, GetAllocatedString, GetBlobSize, GetBlob, GetAllocatedBlob, GetUnknown, SetItem, DeleteItem, DeleteAllItems, SetUINT32, SetUINT64, SetDouble, SetGUID, SetString, SetBlob, SetUnknown, LockStore, UnlockStore, GetCount, GetItemByIndex, CopyAllItems)
MBI_INTERFACE(IMFMediaType, IMFAttributes, "44AE0FA8-EA31-4109-8D2E-4CAE4997C555", GetMajorType, IsCompressedFormat, IsEqual, GetRepresentation, FreeRepresentation)
MBI_INTERFACE(IMFVideoMediaType, IMFMediaType, "B99F381F-A8F9-47A2-A5AF-CA3A225A3890", GetVideoFormat, GetVideoRepresentation)
MBI_INTERFACE(IMFAudioMediaType, IMFMediaType, "26A0ADC3-CE26-4672-9304-69552EDD3FAF", GetAudioFormat)
MBI_INTERFACE(IMFMediaBuffer, IUnknown, "045FA593-8799-42B8-BC8D-8968C6453507", Lock, Unlock, GetCurrentLength, SetCurrentLength, GetMaxLength)
MBI_INTERFACE(IMF2DBuffer, IUnknown, "7DC9D5F9-9ED9-44EC-9BBF-0600BB589FBB", Lock2D, Unlock2D, GetScanline0AndPitch, IsContiguousFormat, GetContiguousLength, ContiguousCopyTo, ContiguousCopyFrom)
MBI_INTERFACE(IMF2DBuffer2, IMF2DBuffer, "33AE5EA6-4316-436F-8DDD-D73D22F829EC", Lock2DSize, Copy2DTo)
MBI_INTERFACE(IMFDXGIBuffer, IUnknown, "E7174CFA-1C9E-48B1-8866-626226BFC258", GetResource, GetSubresourceIndex, GetUnknown, SetUnknown)
MBI_INTERFACE(IMFSample, IMFAttributes, "C40A00F2-B93A-4D80-AE8C-5A1C634F58E4", GetSampleFlags, SetSampleFlags, GetSampleTime, SetSampleTime, GetSampleDuration, SetSampleDuration, GetBufferCount, GetBufferByIndex, ConvertToContiguousBuffer, AddBuffer, RemoveBufferByIndex, RemoveAllBuffers, GetTotalLength, CopyToBuffer)
MBI_INTERFACE(IMFMediaEvent, IMFAttributes, "DF598932-F10C-4E39-BBA2-C308F101DAA3", GetType, GetExtendedType, GetStatus, GetValue)
MBI_INTERFACE(IMFMediaEventGenerator, IUnknown, "2CD0BD52-BCD5-4B89-B62C-EADC0C031E7D", GetEvent, BeginGetEvent, EndGetEvent, QueueEvent)
MBI_INTERFACE(IMFMediaEventQueue, IUnknown, "36F846FC-2256-48B6-B58E-E2B638316581", GetEvent, BeginGetEvent, EndGetEvent, QueueEvent, QueueEventParamVar, QueueEventParamUnk, Shutdown)
MBI_INTERFACE(IMFAsyncResult, IUnknown, "AC6B7889-0740-4D51-8619-905994A55CC6", GetState, GetStatus, SetStatus, GetObject, GetStateNoAddRef)
MBI_INTERFACE(IMFAsyncCallback, IUnknown, "A27003CF-2354-4F2A-8D6A-AB7CFF15437E", GetParameters, Invoke)
MBI_INTERFACE(IMFByteStream, IUnknown, "AD4C1B00-4BF7-422F-9175-756693D9130D", GetCapabilities, GetLength, SetLength, GetCurrentPosition, SetCurrentPosition, IsEndOfStream, Read, BeginRead, EndRead, Write, BeginWrite, EndWrite, Seek, Flush, Close)
MBI_INTERFACE(IMFCollection, IUnknown, "5BC8A76B-869A-46A3-9B03-FA218A66AEBE", GetElementCount, GetElement, AddElement, RemoveElement, InsertElementAt, RemoveAllElements)
MBI_INTERFACE(IMFActivate, IMFAttributes, "7FEE9E9A-4A89-47A6-899C-B6A53A70FB67", ActivateObject, ShutdownObject, DetachObject)
MBI_INTERFACE(IMFDXGIDeviceManager, IUnknown, "EB533D5D-2DB6-40F8-97A9-494692014F07", CloseDeviceHandle, GetVideoService, LockDevice, OpenDeviceHandle, ResetDevice, TestDevice, UnlockDevice)

// mfidl.h

struct IMFMediaSource : IMFMediaEventGenerator {
    virtual HRESULT GetCharacteristics(Out<DWORD> flags) = 0;
    virtual HRESULT CreatePresentationDescriptor(IMFPresentationDescriptor **out) = 0;
    virtual HRESULT Start(IMFPresentationDescriptor *what, const GUID *format, const PropValue *position) = 0;
    virtual HRESULT Stop() = 0;
    virtual HRESULT Pause() = 0;
    virtual HRESULT Shutdown() = 0;
};
struct IMFMediaStream : IMFMediaEventGenerator {
    virtual HRESULT GetMediaSource(IMFMediaSource **out) = 0;
    virtual HRESULT GetStreamDescriptor(IMFStreamDescriptor **out) = 0;
    virtual HRESULT RequestSample(IUnknown *token) = 0;
};
struct IMFStreamDescriptor : IMFAttributes {
    virtual HRESULT GetStreamIdentifier(Out<DWORD> id) = 0;
    virtual HRESULT GetMediaTypeHandler(IMFMediaTypeHandler **out) = 0;
};
struct IMFPresentationDescriptor : IMFAttributes {
    virtual HRESULT GetStreamDescriptorCount(Out<DWORD> count) = 0;
    virtual HRESULT GetStreamDescriptorByIndex(DWORD index, Out<BOOL> selected, IMFStreamDescriptor **out) = 0;
    virtual HRESULT SelectStream(DWORD index) = 0;
    virtual HRESULT DeselectStream(DWORD index) = 0;
    virtual HRESULT Clone(IMFPresentationDescriptor **out) = 0;
};
struct IMFMediaTypeHandler : IUnknown {
    virtual HRESULT IsMediaTypeSupported(IMFMediaType *type, IMFMediaType **closest) = 0;
    virtual HRESULT GetMediaTypeCount(Out<DWORD> count) = 0;
    virtual HRESULT GetMediaTypeByIndex(DWORD index, IMFMediaType **out) = 0;
    virtual HRESULT SetCurrentMediaType(IMFMediaType *type) = 0;
    virtual HRESULT GetCurrentMediaType(IMFMediaType **out) = 0;
    virtual HRESULT GetMajorType(mbi::out<uint32_t, mbi::fixed(4)> type) = 0;
};
struct IMFSourceResolver : IUnknown {
    virtual HRESULT CreateObjectFromURL(mbi::wide url, DWORD flags, IUnknown *properties, DWORD *type, IUnknown **out) = 0;
    virtual HRESULT CreateObjectFromByteStream(IMFByteStream *stream, mbi::wide url, DWORD flags, IUnknown *properties, DWORD *type, IUnknown **out) = 0;
    virtual HRESULT BeginCreateObjectFromURL(mbi::wide url, DWORD flags, IUnknown *properties, IUnknown **cancel, IMFAsyncCallback *callback, IUnknown *state) = 0;
    virtual HRESULT EndCreateObjectFromURL(IMFAsyncResult *result, DWORD *type, IUnknown **out) = 0;
    virtual HRESULT BeginCreateObjectFromByteStream(IMFByteStream *stream, mbi::wide url, DWORD flags, IUnknown *properties, IUnknown **cancel, IMFAsyncCallback *callback, IUnknown *state) = 0;
    virtual HRESULT EndCreateObjectFromByteStream(IMFAsyncResult *result, DWORD *type, IUnknown **out) = 0;
    virtual HRESULT CancelObjectCreation(IUnknown *cancel) = 0;
};
struct IMFTopologyNode : IMFAttributes {
    virtual HRESULT SetObject(IUnknown *object) = 0;
    virtual HRESULT GetObject(IUnknown **out) = 0;
    virtual HRESULT GetNodeType(DWORD *type) = 0;
    virtual HRESULT GetTopoNodeID(uint64_t *id) = 0;
    virtual HRESULT SetTopoNodeID(uint64_t id) = 0;
    virtual HRESULT GetInputCount(DWORD *count) = 0;
    virtual HRESULT GetOutputCount(DWORD *count) = 0;
    virtual HRESULT ConnectOutput(DWORD output, IMFTopologyNode *to, DWORD input) = 0;
    virtual HRESULT DisconnectOutput(DWORD output) = 0;
    virtual HRESULT GetInput(DWORD input, IMFTopologyNode **from, DWORD *output) = 0;
    virtual HRESULT GetOutput(DWORD output, IMFTopologyNode **to, DWORD *input) = 0;
    virtual HRESULT SetOutputPrefType(DWORD output, IMFMediaType *type) = 0;
    virtual HRESULT GetOutputPrefType(DWORD output, IMFMediaType **out) = 0;
    virtual HRESULT SetInputPrefType(DWORD input, IMFMediaType *type) = 0;
    virtual HRESULT GetInputPrefType(DWORD input, IMFMediaType **out) = 0;
    virtual HRESULT CloneFrom(IMFTopologyNode *node) = 0;
};
struct IMFTopology : IMFAttributes {
    virtual HRESULT GetTopologyID(uint64_t *id) = 0;
    virtual HRESULT AddNode(IMFTopologyNode *node) = 0;
    virtual HRESULT RemoveNode(IMFTopologyNode *node) = 0;
    virtual HRESULT GetNodeCount(WORD *count) = 0;
    virtual HRESULT GetNode(WORD index, IMFTopologyNode **out) = 0;
    virtual HRESULT Clear() = 0;
    virtual HRESULT CloneFrom(IMFTopology *from) = 0;
    virtual HRESULT GetNodeByID(uint64_t id, IMFTopologyNode **out) = 0;
    virtual HRESULT GetSourceNodeCollection(IMFCollection **out) = 0;
    virtual HRESULT GetOutputNodeCollection(IMFCollection **out) = 0;
};
struct IMFTopoLoader : IUnknown { virtual HRESULT Load(IMFTopology *partial, IMFTopology **full, IMFTopology *current) = 0; };
struct IMFMediaSession : IMFMediaEventGenerator {
    virtual HRESULT SetTopology(DWORD flags, IMFTopology *topology) = 0;
    virtual HRESULT ClearTopologies() = 0;
    virtual HRESULT Start(const GUID *format, const PropValue *position) = 0;
    virtual HRESULT Pause() = 0;
    virtual HRESULT Stop() = 0;
    virtual HRESULT Close() = 0;
    virtual HRESULT Shutdown() = 0;
    virtual HRESULT GetClock(IMFClock **out) = 0;
    virtual HRESULT GetSessionCapabilities(DWORD *flags) = 0;
    virtual HRESULT GetFullTopology(DWORD flags, uint64_t id, IMFTopology **out) = 0;
};
struct IMFMediaSink : IUnknown {
    virtual HRESULT GetCharacteristics(Out<DWORD> flags) = 0;
    virtual HRESULT AddStreamSink(DWORD id, IMFMediaType *type, IMFStreamSink **out) = 0;
    virtual HRESULT RemoveStreamSink(DWORD id) = 0;
    virtual HRESULT GetStreamSinkCount(Out<DWORD> count) = 0;
    virtual HRESULT GetStreamSinkByIndex(DWORD index, IMFStreamSink **out) = 0;
    virtual HRESULT GetStreamSinkById(DWORD id, IMFStreamSink **out) = 0;
    virtual HRESULT SetPresentationClock(IMFPresentationClock *clock) = 0;
    virtual HRESULT GetPresentationClock(IMFPresentationClock **out) = 0;
    virtual HRESULT Shutdown() = 0;
};
struct IMFStreamSink : IMFMediaEventGenerator {
    virtual HRESULT GetMediaSink(IMFMediaSink **out) = 0;
    virtual HRESULT GetIdentifier(Out<DWORD> id) = 0;
    virtual HRESULT GetMediaTypeHandler(IMFMediaTypeHandler **out) = 0;
    virtual HRESULT ProcessSample(IMFSample *sample) = 0;
    virtual HRESULT PlaceMarker(DWORD type, const PropValue *value, const PropValue *context) = 0;
    virtual HRESULT Flush() = 0;
};
struct ClockProperties { uint64_t qwCorrelationRate; GUID guidClockId; DWORD dwClockFlags; uint64_t qwClockFrequency; DWORD dwClockTolerance, dwClockJitter; };
struct IMFClock : IUnknown {
    virtual HRESULT GetClockCharacteristics(Out<DWORD> flags) = 0;
    virtual HRESULT GetCorrelatedTime(DWORD reserved, Out<int64_t> clock, Out<int64_t> system) = 0;
    virtual HRESULT GetContinuityKey(Out<DWORD> key) = 0;
    virtual HRESULT GetState(DWORD reserved, Out<DWORD> state) = 0;
    virtual HRESULT GetProperties(ClockProperties *out) = 0;
};
struct IMFPresentationClock : IMFClock {
    virtual HRESULT SetTimeSource(IMFPresentationTimeSource *source) = 0;
    virtual HRESULT GetTimeSource(IMFPresentationTimeSource **out) = 0;
    virtual HRESULT GetTime(Out<int64_t> time) = 0;
    virtual HRESULT AddClockStateSink(IMFClockStateSink *sink) = 0;
    virtual HRESULT RemoveClockStateSink(IMFClockStateSink *sink) = 0;
    virtual HRESULT Start(int64_t offset) = 0;
    virtual HRESULT Stop() = 0;
    virtual HRESULT Pause() = 0;
};
struct IMFPresentationTimeSource : IMFClock { virtual HRESULT GetUnderlyingClock(IMFClock **out) = 0; };
struct IMFClockStateSink : IUnknown {
    virtual HRESULT OnClockStart(int64_t system, int64_t offset) = 0;
    virtual HRESULT OnClockStop(int64_t system) = 0;
    virtual HRESULT OnClockPause(int64_t system) = 0;
    virtual HRESULT OnClockRestart(int64_t system) = 0;
    virtual HRESULT OnClockSetRate(int64_t system, float rate) = 0;
};
struct IMFGetService : IUnknown { virtual HRESULT GetService(const GUID &service, const GUID &iid, mbi::any out) = 0; };
struct IMFRateControl : IUnknown {
    virtual HRESULT SetRate(BOOL thin, float rate) = 0;
    virtual HRESULT GetRate(BOOL *thin, float *rate) = 0;
};
struct IMFRateSupport : IUnknown {
    virtual HRESULT GetSlowestRate(DWORD direction, BOOL thin, float *rate) = 0;
    virtual HRESULT GetFastestRate(DWORD direction, BOOL thin, float *rate) = 0;
    virtual HRESULT IsRateSupported(BOOL thin, float rate, float *nearest) = 0;
};
struct IMFSimpleAudioVolume : IUnknown {
    virtual HRESULT SetMasterVolume(float level) = 0;
    virtual HRESULT GetMasterVolume(float *level) = 0;
    virtual HRESULT SetMute(BOOL mute) = 0;
    virtual HRESULT GetMute(BOOL *mute) = 0;
};
struct IMFAudioStreamVolume : IUnknown {
    virtual HRESULT GetChannelCount(UINT *count) = 0;
    virtual HRESULT SetChannelVolume(UINT channel, float level) = 0;
    virtual HRESULT GetChannelVolume(UINT channel, float *level) = 0;
    virtual HRESULT SetAllVolumes(UINT count, const float *levels) = 0;
    virtual HRESULT GetAllVolumes(UINT count, float *levels) = 0;
};
struct IMFSampleGrabberSinkCallback : IMFClockStateSink {
    virtual HRESULT OnSetPresentationClock(IMFPresentationClock *clock) = 0;
    virtual HRESULT OnProcessSample(const GUID &major, DWORD flags, int64_t time, int64_t duration, const BYTE *data, DWORD size) = 0;
    virtual HRESULT OnShutdown() = 0;
};
struct IMFShutdown : IUnknown {
    virtual HRESULT Shutdown() = 0;
    virtual HRESULT GetShutdownStatus(Out<DWORD> status) = 0;
};
MBI_INTERFACE(IMFShutdown, IUnknown, "97EC2EA4-0E42-4937-97AC-9D6D328824E1", Shutdown, GetShutdownStatus)
MBI_INTERFACE(IMFMediaSource, IMFMediaEventGenerator, "279A808D-AEC7-40C8-9C6B-A6B492C78A66", GetCharacteristics, CreatePresentationDescriptor, Start, Stop, Pause, Shutdown)
MBI_INTERFACE(IMFMediaStream, IMFMediaEventGenerator, "D182108F-4EC6-443F-AA42-A71106EC825F", GetMediaSource, GetStreamDescriptor, RequestSample)
MBI_INTERFACE(IMFStreamDescriptor, IMFAttributes, "56C03D9C-9DBB-45F5-AB4B-D80F47C05938", GetStreamIdentifier, GetMediaTypeHandler)
MBI_INTERFACE(IMFPresentationDescriptor, IMFAttributes, "03CB2711-24D7-4DB6-A17F-F3A7A479A536", GetStreamDescriptorCount, GetStreamDescriptorByIndex, SelectStream, DeselectStream, Clone)
MBI_INTERFACE(IMFMediaTypeHandler, IUnknown, "E93DCF6C-4B07-4E1E-8123-AA16ED6EADF5", IsMediaTypeSupported, GetMediaTypeCount, GetMediaTypeByIndex, SetCurrentMediaType, GetCurrentMediaType, GetMajorType)
MBI_INTERFACE(IMFSourceResolver, IUnknown, "FBE5A32D-A497-4B61-BB85-97B1A848A6E3", CreateObjectFromURL, CreateObjectFromByteStream, BeginCreateObjectFromURL, EndCreateObjectFromURL, BeginCreateObjectFromByteStream, EndCreateObjectFromByteStream, CancelObjectCreation)
MBI_INTERFACE(IMFTopologyNode, IMFAttributes, "83CF873A-F6DA-4BC8-823F-BACFD55DC430", SetObject, GetObject, GetNodeType, GetTopoNodeID, SetTopoNodeID, GetInputCount, GetOutputCount, ConnectOutput, DisconnectOutput, GetInput, GetOutput, SetOutputPrefType, GetOutputPrefType, SetInputPrefType, GetInputPrefType, CloneFrom)
MBI_INTERFACE(IMFTopology, IMFAttributes, "83CF873A-F6DA-4BC8-823F-BACFD55DC433", GetTopologyID, AddNode, RemoveNode, GetNodeCount, GetNode, Clear, CloneFrom, GetNodeByID, GetSourceNodeCollection, GetOutputNodeCollection)
MBI_INTERFACE(IMFTopoLoader, IUnknown, "DE9A6157-F660-4643-B56A-DF9F7998C7CD", Load)
MBI_INTERFACE(IMFMediaSession, IMFMediaEventGenerator, "90377834-21D0-4DEE-8214-BA2E3E6C1127", SetTopology, ClearTopologies, Start, Pause, Stop, Close, Shutdown, GetClock, GetSessionCapabilities, GetFullTopology)
MBI_INTERFACE(IMFMediaSink, IUnknown, "6EF2A660-47C0-4666-B13D-CBB717F2FA2C", GetCharacteristics, AddStreamSink, RemoveStreamSink, GetStreamSinkCount, GetStreamSinkByIndex, GetStreamSinkById, SetPresentationClock, GetPresentationClock, Shutdown)
MBI_INTERFACE(IMFStreamSink, IMFMediaEventGenerator, "0A97B3CF-8E7C-4A3D-8F8C-0C843DC247FB", GetMediaSink, GetIdentifier, GetMediaTypeHandler, ProcessSample, PlaceMarker, Flush)
MBI_INTERFACE(IMFClock, IUnknown, "2EB1E945-18B8-4139-9B1A-D5D584818530", GetClockCharacteristics, GetCorrelatedTime, GetContinuityKey, GetState, GetProperties)
MBI_INTERFACE(IMFPresentationClock, IMFClock, "868CE85C-8EA9-4F55-AB82-B009A910A805", SetTimeSource, GetTimeSource, GetTime, AddClockStateSink, RemoveClockStateSink, Start, Stop, Pause)
MBI_INTERFACE(IMFPresentationTimeSource, IMFClock, "7FF12CCE-F76F-41C2-863B-1666C8E5E139", GetUnderlyingClock)
MBI_INTERFACE(IMFClockStateSink, IUnknown, "F6696E82-74F7-4F3D-A178-8A5E09C3659F", OnClockStart, OnClockStop, OnClockPause, OnClockRestart, OnClockSetRate)
MBI_INTERFACE(IMFGetService, IUnknown, "FA993888-4383-415A-A930-DD472A8CF6F7", GetService)
MBI_INTERFACE(IMFRateControl, IUnknown, "88DDCD21-03C3-4275-91ED-55EE3929328F", SetRate, GetRate)
MBI_INTERFACE(IMFRateSupport, IUnknown, "0A9CCDBC-D797-4563-9667-94EC5D79292D", GetSlowestRate, GetFastestRate, IsRateSupported)
MBI_INTERFACE(IMFSimpleAudioVolume, IUnknown, "089EDF13-CF71-4338-8D13-9E569DBDC319", SetMasterVolume, GetMasterVolume, SetMute, GetMute)
MBI_INTERFACE(IMFAudioStreamVolume, IUnknown, "76B1BBDB-4EC8-4F36-B106-70A9316DF593", GetChannelCount, SetChannelVolume, GetChannelVolume, SetAllVolumes, GetAllVolumes)
MBI_INTERFACE(IMFSampleGrabberSinkCallback, IMFClockStateSink, "8C7B80BF-EE42-4B59-B1DF-55668E1BDCA8", OnSetPresentationClock, OnProcessSample, OnShutdown)

// evr.h

struct IMFVideoDisplayControl : IUnknown {
    virtual HRESULT GetNativeVideoSize(SIZE *size, SIZE *shape) = 0;
    virtual HRESULT GetIdealVideoSize(SIZE *least, SIZE *most) = 0;
    virtual HRESULT SetVideoPosition(const NormalizedRect *source, const RECT *to) = 0;
    virtual HRESULT GetVideoPosition(NormalizedRect *source, RECT *to) = 0;
    virtual HRESULT SetAspectRatioMode(DWORD mode) = 0;
    virtual HRESULT GetAspectRatioMode(DWORD *mode) = 0;
    virtual HRESULT SetVideoWindow(HWND window) = 0;
    virtual HRESULT GetVideoWindow(Out<HWND> window) = 0;
    virtual HRESULT RepaintVideo() = 0;
    virtual HRESULT GetCurrentImage(void *header, Out<BYTE *> dib, DWORD *size, int64_t *time) = 0;
    virtual HRESULT SetBorderColor(DWORD color) = 0;
    virtual HRESULT GetBorderColor(DWORD *color) = 0;
    virtual HRESULT SetRenderingPrefs(DWORD flags) = 0;
    virtual HRESULT GetRenderingPrefs(DWORD *flags) = 0;
    virtual HRESULT SetFullscreen(BOOL on) = 0;
    virtual HRESULT GetFullscreen(BOOL *on) = 0;
};
MBI_INTERFACE(IMFVideoDisplayControl, IUnknown, "A490B1E4-AB84-4D31-A1B2-181E03B1077A", GetNativeVideoSize, GetIdealVideoSize, SetVideoPosition, GetVideoPosition, SetAspectRatioMode, GetAspectRatioMode, SetVideoWindow, GetVideoWindow, RepaintVideo, GetCurrentImage, SetBorderColor, GetBorderColor, SetRenderingPrefs, GetRenderingPrefs, SetFullscreen, GetFullscreen)

// mftransform.h

struct TransformTypeInfo { GUID major, sub; };                              // MFT_REGISTER_TYPE_INFO
struct TransformInputInfo { int64_t latency; DWORD flags, size, lookahead, alignment; };
struct TransformOutputInfo { DWORD flags, size, alignment; };
struct TransformOutput { DWORD id; IMFSample *sample; DWORD status; IMFCollection *events; };   // MFT_OUTPUT_DATA_BUFFER
MBI_STRUCTURE(TransformOutput, "id:u32 sample:object:IMFSample status:u32 events:object:IMFCollection")
struct IMFTransform : IUnknown {
    virtual HRESULT GetStreamLimits(Out<DWORD> least_in, Out<DWORD> most_in, Out<DWORD> least_out, Out<DWORD> most_out) = 0;
    virtual HRESULT GetStreamCount(Out<DWORD> in, Out<DWORD> out) = 0;
    virtual HRESULT GetStreamIDs(DWORD ins, mbi::out<DWORD, mbi::times(1)> in, DWORD outs, mbi::out<DWORD, mbi::times(3)> out) = 0;
    virtual HRESULT GetInputStreamInfo(DWORD id, mbi::out<uint32_t, mbi::fixed(6)> info) = 0;
    virtual HRESULT GetOutputStreamInfo(DWORD id, mbi::out<uint32_t, mbi::fixed(3)> info) = 0;
    virtual HRESULT GetAttributes(IMFAttributes **out) = 0;
    virtual HRESULT GetInputStreamAttributes(DWORD id, IMFAttributes **out) = 0;
    virtual HRESULT GetOutputStreamAttributes(DWORD id, IMFAttributes **out) = 0;
    virtual HRESULT DeleteInputStream(DWORD id) = 0;
    virtual HRESULT AddInputStreams(DWORD count, const DWORD *ids) = 0;
    virtual HRESULT GetInputAvailableType(DWORD id, DWORD index, IMFMediaType **out) = 0;
    virtual HRESULT GetOutputAvailableType(DWORD id, DWORD index, IMFMediaType **out) = 0;
    virtual HRESULT SetInputType(DWORD id, IMFMediaType *type, DWORD flags) = 0;
    virtual HRESULT SetOutputType(DWORD id, IMFMediaType *type, DWORD flags) = 0;
    virtual HRESULT GetInputCurrentType(DWORD id, IMFMediaType **out) = 0;
    virtual HRESULT GetOutputCurrentType(DWORD id, IMFMediaType **out) = 0;
    virtual HRESULT GetInputStatus(DWORD id, Out<DWORD> flags) = 0;
    virtual HRESULT GetOutputStatus(Out<DWORD> flags) = 0;
    virtual HRESULT SetOutputBounds(int64_t lower, int64_t upper) = 0;
    virtual HRESULT ProcessEvent(DWORD id, IMFMediaEvent *event) = 0;
    virtual HRESULT ProcessMessage(DWORD message, uintptr_t parameter) = 0;
    virtual HRESULT ProcessInput(DWORD id, IMFSample *sample, DWORD flags) = 0;
    virtual HRESULT ProcessOutput(DWORD flags, DWORD count, mbi::io<TransformOutput, mbi::times(2)> out, Out<DWORD> status) = 0;
};
MBI_INTERFACE(IMFTransform, IUnknown, "BF94C121-5B05-4E6F-8000-BA598961414D", GetStreamLimits, GetStreamCount, GetStreamIDs, GetInputStreamInfo, GetOutputStreamInfo, GetAttributes, GetInputStreamAttributes, GetOutputStreamAttributes, DeleteInputStream, AddInputStreams, GetInputAvailableType, GetOutputAvailableType, SetInputType, SetOutputType, GetInputCurrentType, GetOutputCurrentType, GetInputStatus, GetOutputStatus, SetOutputBounds, ProcessEvent, ProcessMessage, ProcessInput, ProcessOutput)

// mfreadwrite.h

struct IMFSourceReader : IUnknown {
    virtual HRESULT GetStreamSelection(DWORD stream, BOOL *selected) = 0;
    virtual HRESULT SetStreamSelection(DWORD stream, BOOL selected) = 0;
    virtual HRESULT GetNativeMediaType(DWORD stream, DWORD index, IMFMediaType **out) = 0;
    virtual HRESULT GetCurrentMediaType(DWORD stream, IMFMediaType **out) = 0;
    virtual HRESULT SetCurrentMediaType(DWORD stream, DWORD *reserved, IMFMediaType *type) = 0;
    virtual HRESULT SetCurrentPosition(const GUID &format, const PropValue *position) = 0;
    virtual HRESULT ReadSample(DWORD stream, DWORD flags, DWORD *actual, DWORD *stream_flags, int64_t *time, IMFSample **sample) = 0;
    virtual HRESULT Flush(DWORD stream) = 0;
    virtual HRESULT GetServiceForStream(DWORD stream, const GUID &service, const GUID &iid, mbi::any out) = 0;
    virtual HRESULT GetPresentationAttribute(DWORD stream, const GUID &key, Out<PropValue> value) = 0;
};
struct IMFSourceReaderEx : IMFSourceReader {
    virtual HRESULT SetNativeMediaType(DWORD stream, IMFMediaType *type, DWORD *flags) = 0;
    virtual HRESULT AddTransformForStream(DWORD stream, IUnknown *transform) = 0;
    virtual HRESULT RemoveAllTransformsForStream(DWORD stream) = 0;
    virtual HRESULT GetTransformForStream(DWORD stream, DWORD index, GUID *category, IMFTransform **out) = 0;
};
struct IMFSourceReaderCallback : IUnknown {
    virtual HRESULT OnReadSample(HRESULT status, DWORD stream, DWORD flags, int64_t time, IMFSample *sample) = 0;
    virtual HRESULT OnFlush(DWORD stream) = 0;
    virtual HRESULT OnEvent(DWORD stream, IMFMediaEvent *event) = 0;
};
struct IMFReadWriteClassFactory : IUnknown {
    virtual HRESULT CreateInstanceFromURL(const GUID &id, mbi::wide url, IMFAttributes *attributes, const GUID &iid, mbi::any out) = 0;
    virtual HRESULT CreateInstanceFromObject(const GUID &id, IUnknown *object, IMFAttributes *attributes, const GUID &iid, mbi::any out) = 0;
};
MBI_INTERFACE(IMFSourceReader, IUnknown, "70AE66F2-C809-4E4F-8915-BDCB406B7993", GetStreamSelection, SetStreamSelection, GetNativeMediaType, GetCurrentMediaType, SetCurrentMediaType, SetCurrentPosition, ReadSample, Flush, GetServiceForStream, GetPresentationAttribute)
MBI_INTERFACE(IMFSourceReaderEx, IMFSourceReader, "7B981CF0-560E-4116-9875-B099895F23D7", SetNativeMediaType, AddTransformForStream, RemoveAllTransformsForStream, GetTransformForStream)
MBI_INTERFACE(IMFSourceReaderCallback, IUnknown, "DEEC8D99-FA1D-4D82-84C2-2C8969944867", OnReadSample, OnFlush, OnEvent)
MBI_INTERFACE(IMFReadWriteClassFactory, IUnknown, "E7FE2E12-661C-40DA-92F9-4F002AB67627", CreateInstanceFromURL, CreateInstanceFromObject)

// wmcodecdsp.h

MBI_FORWARD(IWMResamplerProps)
struct IWMResamplerProps : IUnknown {
    virtual HRESULT SetHalfFilterLength(LONG length) = 0;
    virtual HRESULT SetUserChannelMtx(const float *matrix) = 0;
};
MBI_INTERFACE(IWMResamplerProps, IUnknown, "E7E9984F-F09F-4DA4-903F-6E2E0EFE56B5", SetHalfFilterLength, SetUserChannelMtx)
