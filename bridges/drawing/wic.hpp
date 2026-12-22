// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// The Windows Imaging Component's interfaces and structures, from Microsoft's documentation of wincodec.h, and what
// the files of windowscodecs.dll have for each other.
#pragma once
#include "drawing.hpp"

struct WICRect { int32_t X, Y, Width, Height; };
struct WICBitmapPattern { uint64_t Position; ULONG Length; BYTE *Pattern, *Mask; BOOL EndOfStream; };
MBI_STRUCTURE(WICBitmapPattern, "position:u64 length:u32 pattern:ptr mask:ptr end:i32")
struct WICImageParameters { UINT PixelFormat[2]; float DpiX, DpiY, Top, Left; UINT PixelWidth, PixelHeight; };
struct PropertyList { uint32_t count; void *at; };
MBI_STRUCTURE(PropertyList, "count:u32 at:ptr")
struct PROPVARIANT {
    uint16_t vt, reserved[3];
    union {
        uint8_t bVal; int8_t cVal; uint16_t uiVal; int16_t iVal; uint32_t ulVal; int32_t lVal; uint64_t uhVal; int64_t hVal; float fltVal; double dblVal; int16_t boolVal;
        char *pszVal; WCHAR *pwszVal; IUnknown *punkVal; void *pointer;
        PropertyList list;
    };
};
// Text, an object, counted bytes or numbers, and else a value of up to 8 bytes.
MBI_STRUCTURE(PROPVARIANT, "vt:u16 reserved:u16*3 value:union:ptr@vt=8,30,31|object:IUnknown@vt=13|PropertyList@vt=65,4098,4099,4100,4101,4102,4103,4104,4106,4107,4112,4113,4114,4115,4116,4117,4126,4127,4160,4168|u64")
struct PROPBAG2 { DWORD dwType; uint16_t vt; uint16_t cfType; DWORD dwHint; WCHAR *pstrName; GUID clsid; };
MBI_STRUCTURE(PROPBAG2, "type:u32 vt:u16 format:u16 hint:u32 name:ptr clsid:u32*4")
static_assert(sizeof(PROPVARIANT) == 24 && sizeof(PROPBAG2) == 40 && sizeof(WICBitmapPattern) == 40);
enum : uint16_t { VT_EMPTY = 0, VT_NULL = 1, VT_I2 = 2, VT_I4 = 3, VT_R4 = 4, VT_R8 = 5, VT_BSTR = 8, VT_BOOL = 11, VT_UNKNOWN = 13, VT_I1 = 16, VT_UI1 = 17, VT_UI2 = 18, VT_UI4 = 19, VT_I8 = 20, VT_UI8 = 21, VT_LPSTR = 30, VT_LPWSTR = 31, VT_BLOB = 65, VT_VECTOR = 0x1000, VT_ARRAY = 0x2000 };

constexpr HRESULT WINCODEC_ERR_WRONGSTATE = hr(0x88982F04), WINCODEC_ERR_VALUEOUTOFRANGE = hr(0x88982F05), WINCODEC_ERR_UNKNOWNIMAGEFORMAT = hr(0x88982F07), WINCODEC_ERR_NOTINITIALIZED = hr(0x88982F0C),
    WINCODEC_ERR_ALREADYLOCKED = hr(0x88982F0D), WINCODEC_ERR_PROPERTYNOTFOUND = hr(0x88982F40), WINCODEC_ERR_PROPERTYNOTSUPPORTED = hr(0x88982F41), WINCODEC_ERR_PROPERTYSIZE = hr(0x88982F42),
    WINCODEC_ERR_CODECNOTHUMBNAIL = hr(0x88982F44), WINCODEC_ERR_PALETTEUNAVAILABLE = hr(0x88982F45), WINCODEC_ERR_CODECTOOMANYSCANLINES = hr(0x88982F46), WINCODEC_ERR_INTERNALERROR = hr(0x88982F48),
    WINCODEC_ERR_SOURCERECTDOESNOTMATCHDIMENSIONS = hr(0x88982F49), WINCODEC_ERR_COMPONENTNOTFOUND = hr(0x88982F50), WINCODEC_ERR_IMAGESIZEOUTOFRANGE = hr(0x88982F51), WINCODEC_ERR_BADIMAGE = hr(0x88982F60),
    WINCODEC_ERR_BADHEADER = hr(0x88982F61), WINCODEC_ERR_FRAMEMISSING = hr(0x88982F62), WINCODEC_ERR_BADSTREAMDATA = hr(0x88982F70), WINCODEC_ERR_STREAMWRITE = hr(0x88982F71),
    WINCODEC_ERR_UNSUPPORTEDPIXELFORMAT = hr(0x88982F80), WINCODEC_ERR_UNSUPPORTEDOPERATION = hr(0x88982F81), WINCODEC_ERR_INSUFFICIENTBUFFER = hr(0x88982F8C), WINCODEC_ERR_PROPERTYUNEXPECTEDTYPE = hr(0x88982F8E),
    WINCODEC_ERR_INVALIDQUERYREQUEST = hr(0x88982F90), INTSAFE_E_ARITHMETIC_OVERFLOW = hr(0x80070216), DISP_E_TYPEMISMATCH = hr(0x80020005);

// GDI's BITMAP and ICONINFO.
struct GdiBitmap { int32_t type, width, height, stride; uint16_t planes, bits; void *at; };
MBI_STRUCTURE(GdiBitmap, "type:i32 width:i32 height:i32 stride:i32 planes:u16 bits:u16 at:ptr")
struct GdiIcon { int32_t icon; uint32_t x, y; HANDLE mask, color; };
MBI_STRUCTURE(GdiIcon, "icon:i32 x:u32 y:u32 mask:handle color:handle")

MBI_FORWARD(IPropertyBag2) MBI_FORWARD(IEnumUnknown) MBI_FORWARD(IEnumString)
MBI_FORWARD(IWICPalette) MBI_FORWARD(IWICBitmapSource) MBI_FORWARD(IWICFormatConverter) MBI_FORWARD(IWICBitmapScaler) MBI_FORWARD(IWICBitmapClipper) MBI_FORWARD(IWICBitmapFlipRotator)
MBI_FORWARD(IWICBitmapLock) MBI_FORWARD(IWICBitmap) MBI_FORWARD(IWICColorContext) MBI_FORWARD(IWICColorTransform) MBI_FORWARD(IWICFastMetadataEncoder) MBI_FORWARD(IWICStream)
MBI_FORWARD(IWICMetadataQueryReader) MBI_FORWARD(IWICMetadataQueryWriter) MBI_FORWARD(IWICBitmapEncoder) MBI_FORWARD(IWICBitmapFrameEncode) MBI_FORWARD(IWICBitmapDecoder)
MBI_FORWARD(IWICBitmapSourceTransform) MBI_FORWARD(IWICBitmapFrameDecode) MBI_FORWARD(IWICComponentInfo) MBI_FORWARD(IWICFormatConverterInfo) MBI_FORWARD(IWICBitmapCodecInfo)
MBI_FORWARD(IWICBitmapEncoderInfo) MBI_FORWARD(IWICBitmapDecoderInfo) MBI_FORWARD(IWICPixelFormatInfo) MBI_FORWARD(IWICPixelFormatInfo2) MBI_FORWARD(IWICImagingFactory) MBI_FORWARD(IWICImagingFactory2)
MBI_FORWARD(IWICImageEncoder)

struct IPropertyBag2 : IUnknown {
    virtual HRESULT Read(ULONG count, mbi::in<PROPBAG2, mbi::times(1)> which, void *errors, mbi::out<PROPVARIANT, mbi::times(1)> values, HRESULT *results) = 0;
    virtual HRESULT Write(ULONG count, mbi::in<PROPBAG2, mbi::times(1)> which, mbi::in<PROPVARIANT, mbi::times(1)> values) = 0;
    virtual HRESULT CountProperties(ULONG *count) = 0;
    virtual HRESULT GetPropertyInfo(ULONG first, ULONG count, mbi::out<PROPBAG2, mbi::times(2)> out, ULONG *actual) = 0;
    virtual HRESULT LoadObject(const WCHAR *name, DWORD hint, IUnknown *object, void *errors) = 0;
};
struct IEnumUnknown : IUnknown {
    virtual HRESULT Next(ULONG count, mbi::out<IUnknown *, mbi::times(1)> out, ULONG *fetched) = 0;
    virtual HRESULT Skip(ULONG count) = 0;
    virtual HRESULT Reset() = 0;
    virtual HRESULT Clone(IEnumUnknown **out) = 0;
};
struct IEnumString : IUnknown {
    virtual HRESULT Next(ULONG count, mbi::out<WCHAR *, mbi::times(1)> out, ULONG *fetched) = 0;
    virtual HRESULT Skip(ULONG count) = 0;
    virtual HRESULT Reset() = 0;
    virtual HRESULT Clone(IEnumString **out) = 0;
};
MBI_INTERFACE(IPropertyBag2, IUnknown, "22F55882-280B-11D0-A8A9-00A0C90C2004", Read, Write, CountProperties, GetPropertyInfo, LoadObject)
MBI_INTERFACE(IEnumUnknown, IUnknown, "00000100-0000-0000-C000-000000000046", Next, Skip, Reset, Clone)
MBI_INTERFACE(IEnumString, IUnknown, "00000101-0000-0000-C000-000000000046", Next, Skip, Reset, Clone)

struct IWICPalette : IUnknown {
    virtual HRESULT InitializePredefined(UINT type, BOOL transparent) = 0;
    virtual HRESULT InitializeCustom(const UINT *colors, UINT count) = 0;
    virtual HRESULT InitializeFromBitmap(IWICBitmapSource *source, UINT count, BOOL transparent) = 0;
    virtual HRESULT InitializeFromPalette(IWICPalette *other) = 0;
    virtual HRESULT GetType(UINT *type) = 0;
    virtual HRESULT GetColorCount(UINT *count) = 0;
    virtual HRESULT GetColors(UINT room, UINT *colors, UINT *actual) = 0;
    virtual HRESULT IsBlackWhite(BOOL *is) = 0;
    virtual HRESULT IsGrayscale(BOOL *is) = 0;
    virtual HRESULT HasAlpha(BOOL *has) = 0;
};
struct IWICBitmapSource : IUnknown {
    virtual HRESULT GetSize(UINT *width, UINT *height) = 0;
    virtual HRESULT GetPixelFormat(GUID *format) = 0;
    virtual HRESULT GetResolution(double *x, double *y) = 0;
    virtual HRESULT CopyPalette(IWICPalette *palette) = 0;
    virtual HRESULT CopyPixels(const WICRect *part, UINT stride, UINT size, mbi::out<BYTE, mbi::times(3)> to) = 0;
};
struct IWICFormatConverter : IWICBitmapSource {
    virtual HRESULT Initialize(IWICBitmapSource *source, const GUID &format, UINT dither, IWICPalette *palette, double threshold, UINT translate) = 0;
    virtual HRESULT CanConvert(const GUID &from, const GUID &to, BOOL *can) = 0;
};
struct IWICBitmapScaler : IWICBitmapSource { virtual HRESULT Initialize(IWICBitmapSource *source, UINT width, UINT height, UINT mode) = 0; };
struct IWICBitmapClipper : IWICBitmapSource { virtual HRESULT Initialize(IWICBitmapSource *source, const WICRect *part) = 0; };
struct IWICBitmapFlipRotator : IWICBitmapSource { virtual HRESULT Initialize(IWICBitmapSource *source, UINT options) = 0; };
struct IWICBitmapLock : IUnknown {
    virtual HRESULT GetSize(UINT *width, UINT *height) = 0;
    virtual HRESULT GetStride(UINT *stride) = 0;
    virtual HRESULT GetDataPointer(UINT *size, mbi::out<BYTE *> at) = 0;
    virtual HRESULT GetPixelFormat(GUID *format) = 0;
};
struct IWICBitmap : IWICBitmapSource {
    virtual HRESULT Lock(const WICRect *part, DWORD how, IWICBitmapLock **out) = 0;
    virtual HRESULT SetPalette(IWICPalette *palette) = 0;
    virtual HRESULT SetResolution(double x, double y) = 0;
};
struct IWICColorContext : IUnknown {
    virtual HRESULT InitializeFromFilename(const WCHAR *path) = 0;
    virtual HRESULT InitializeFromMemory(const BYTE *at, UINT size) = 0;
    virtual HRESULT InitializeFromExifColorSpace(UINT value) = 0;
    virtual HRESULT GetType(UINT *type) = 0;
    virtual HRESULT GetProfileBytes(UINT room, BYTE *to, UINT *actual) = 0;
    virtual HRESULT GetExifColorSpace(UINT *value) = 0;
};
struct IWICColorTransform : IWICBitmapSource { virtual HRESULT Initialize(IWICBitmapSource *source, IWICColorContext *from, IWICColorContext *to, const GUID &format) = 0; };
struct IWICFastMetadataEncoder : IUnknown {
    virtual HRESULT Commit() = 0;
    virtual HRESULT GetMetadataQueryWriter(IWICMetadataQueryWriter **out) = 0;
};
struct IWICStream : IStream {
    virtual HRESULT InitializeFromIStream(IStream *stream) = 0;
    virtual HRESULT InitializeFromFilename(const WCHAR *path, DWORD access) = 0;
    virtual HRESULT InitializeFromMemory(BYTE *at, DWORD size) = 0;
    virtual HRESULT InitializeFromIStreamRegion(IStream *stream, uint64_t at, uint64_t size) = 0;
};
struct IWICMetadataQueryReader : IUnknown {
    virtual HRESULT GetContainerFormat(GUID *format) = 0;
    virtual HRESULT GetLocation(UINT room, WCHAR *to, UINT *actual) = 0;
    virtual HRESULT GetMetadataByName(const WCHAR *name, mbi::io<PROPVARIANT> value) = 0;
    virtual HRESULT GetEnumerator(IEnumString **out) = 0;
};
struct IWICMetadataQueryWriter : IWICMetadataQueryReader {
    virtual HRESULT SetMetadataByName(const WCHAR *name, const PROPVARIANT *value) = 0;
    virtual HRESULT RemoveMetadataByName(const WCHAR *name) = 0;
};
struct IWICBitmapEncoder : IUnknown {
    virtual HRESULT Initialize(IStream *stream, UINT cache) = 0;
    virtual HRESULT GetContainerFormat(GUID *format) = 0;
    virtual HRESULT GetEncoderInfo(IWICBitmapEncoderInfo **out) = 0;
    virtual HRESULT SetColorContexts(UINT count, mbi::in<IWICColorContext *, mbi::times(1)> contexts) = 0;
    virtual HRESULT SetPalette(IWICPalette *palette) = 0;
    virtual HRESULT SetThumbnail(IWICBitmapSource *source) = 0;
    virtual HRESULT SetPreview(IWICBitmapSource *source) = 0;
    virtual HRESULT CreateNewFrame(IWICBitmapFrameEncode **out, IPropertyBag2 **options) = 0;
    virtual HRESULT Commit() = 0;
    virtual HRESULT GetMetadataQueryWriter(IWICMetadataQueryWriter **out) = 0;
};
struct IWICBitmapFrameEncode : IUnknown {
    virtual HRESULT Initialize(IPropertyBag2 *options) = 0;
    virtual HRESULT SetSize(UINT width, UINT height) = 0;
    virtual HRESULT SetResolution(double x, double y) = 0;
    virtual HRESULT SetPixelFormat(GUID *format) = 0;
    virtual HRESULT SetColorContexts(UINT count, mbi::in<IWICColorContext *, mbi::times(1)> contexts) = 0;
    virtual HRESULT SetPalette(IWICPalette *palette) = 0;
    virtual HRESULT SetThumbnail(IWICBitmapSource *source) = 0;
    virtual HRESULT WritePixels(UINT lines, UINT stride, UINT size, const BYTE *from) = 0;
    virtual HRESULT WriteSource(IWICBitmapSource *source, const WICRect *part) = 0;
    virtual HRESULT Commit() = 0;
    virtual HRESULT GetMetadataQueryWriter(IWICMetadataQueryWriter **out) = 0;
};
struct IWICBitmapDecoder : IUnknown {
    virtual HRESULT QueryCapability(IStream *stream, DWORD *what) = 0;
    virtual HRESULT Initialize(IStream *stream, UINT cache) = 0;
    virtual HRESULT GetContainerFormat(GUID *format) = 0;
    virtual HRESULT GetDecoderInfo(IWICBitmapDecoderInfo **out) = 0;
    virtual HRESULT CopyPalette(IWICPalette *palette) = 0;
    virtual HRESULT GetMetadataQueryReader(IWICMetadataQueryReader **out) = 0;
    virtual HRESULT GetPreview(IWICBitmapSource **out) = 0;
    virtual HRESULT GetColorContexts(UINT count, mbi::in<IWICColorContext *, mbi::times(1)> contexts, UINT *actual) = 0;
    virtual HRESULT GetThumbnail(IWICBitmapSource **out) = 0;
    virtual HRESULT GetFrameCount(UINT *count) = 0;
    virtual HRESULT GetFrame(UINT index, IWICBitmapFrameDecode **out) = 0;
};
struct IWICBitmapSourceTransform : IUnknown {
    virtual HRESULT CopyPixels(const WICRect *part, UINT width, UINT height, const GUID *format, UINT transform, UINT stride, UINT size, mbi::out<BYTE, mbi::times(7)> to) = 0;
    virtual HRESULT GetClosestSize(UINT *width, UINT *height) = 0;
    virtual HRESULT GetClosestPixelFormat(GUID *format) = 0;
    virtual HRESULT DoesSupportTransform(UINT transform, BOOL *does) = 0;
};
struct IWICBitmapFrameDecode : IWICBitmapSource {
    virtual HRESULT GetMetadataQueryReader(IWICMetadataQueryReader **out) = 0;
    virtual HRESULT GetColorContexts(UINT count, mbi::in<IWICColorContext *, mbi::times(1)> contexts, UINT *actual) = 0;
    virtual HRESULT GetThumbnail(IWICBitmapSource **out) = 0;
};
struct IWICComponentInfo : IUnknown {
    virtual HRESULT GetComponentType(UINT *type) = 0;
    virtual HRESULT GetCLSID(GUID *id) = 0;
    virtual HRESULT GetSigningStatus(DWORD *status) = 0;
    virtual HRESULT GetAuthor(UINT room, WCHAR *to, UINT *actual) = 0;
    virtual HRESULT GetVendorGUID(GUID *id) = 0;
    virtual HRESULT GetVersion(UINT room, WCHAR *to, UINT *actual) = 0;
    virtual HRESULT GetSpecVersion(UINT room, WCHAR *to, UINT *actual) = 0;
    virtual HRESULT GetFriendlyName(UINT room, WCHAR *to, UINT *actual) = 0;
};
struct IWICFormatConverterInfo : IWICComponentInfo {
    virtual HRESULT GetPixelFormats(UINT room, GUID *to, UINT *actual) = 0;
    virtual HRESULT CreateInstance(IWICFormatConverter **out) = 0;
};
struct IWICBitmapCodecInfo : IWICComponentInfo {
    virtual HRESULT GetContainerFormat(GUID *format) = 0;
    virtual HRESULT GetPixelFormats(UINT room, GUID *to, UINT *actual) = 0;
    virtual HRESULT GetColorManagementVersion(UINT room, WCHAR *to, UINT *actual) = 0;
    virtual HRESULT GetDeviceManufacturer(UINT room, WCHAR *to, UINT *actual) = 0;
    virtual HRESULT GetDeviceModels(UINT room, WCHAR *to, UINT *actual) = 0;
    virtual HRESULT GetMimeTypes(UINT room, WCHAR *to, UINT *actual) = 0;
    virtual HRESULT GetFileExtensions(UINT room, WCHAR *to, UINT *actual) = 0;
    virtual HRESULT DoesSupportAnimation(BOOL *does) = 0;
    virtual HRESULT DoesSupportChromakey(BOOL *does) = 0;
    virtual HRESULT DoesSupportLossless(BOOL *does) = 0;
    virtual HRESULT DoesSupportMultiframe(BOOL *does) = 0;
    virtual HRESULT MatchesMimeType(const WCHAR *type, BOOL *matches) = 0;
};
struct IWICBitmapEncoderInfo : IWICBitmapCodecInfo { virtual HRESULT CreateInstance(IWICBitmapEncoder **out) = 0; };
struct IWICBitmapDecoderInfo : IWICBitmapCodecInfo {
    virtual HRESULT GetPatterns(UINT size, void *to, UINT *count, UINT *actual) = 0;
    virtual HRESULT MatchesPattern(IStream *stream, BOOL *matches) = 0;
    virtual HRESULT CreateInstance(IWICBitmapDecoder **out) = 0;
};
struct IWICPixelFormatInfo : IWICComponentInfo {
    virtual HRESULT GetFormatGUID(GUID *format) = 0;
    virtual HRESULT GetColorContext(IWICColorContext **out) = 0;
    virtual HRESULT GetBitsPerPixel(UINT *bits) = 0;
    virtual HRESULT GetChannelCount(UINT *count) = 0;
    virtual HRESULT GetChannelMask(UINT channel, UINT room, BYTE *mask, UINT *actual) = 0;
};
struct IWICPixelFormatInfo2 : IWICPixelFormatInfo {
    virtual HRESULT SupportsTransparency(BOOL *does) = 0;
    virtual HRESULT GetNumericRepresentation(UINT *kind) = 0;
};
struct IWICImagingFactory : IUnknown {
    virtual HRESULT CreateDecoderFromFilename(const WCHAR *path, const GUID *vendor, DWORD access, UINT cache, IWICBitmapDecoder **out) = 0;
    virtual HRESULT CreateDecoderFromStream(IStream *stream, const GUID *vendor, UINT cache, IWICBitmapDecoder **out) = 0;
    virtual HRESULT CreateDecoderFromFileHandle(HANDLE file, const GUID *vendor, UINT cache, IWICBitmapDecoder **out) = 0;
    virtual HRESULT CreateComponentInfo(const GUID &id, IWICComponentInfo **out) = 0;
    virtual HRESULT CreateDecoder(const GUID &container, const GUID *vendor, IWICBitmapDecoder **out) = 0;
    virtual HRESULT CreateEncoder(const GUID &container, const GUID *vendor, IWICBitmapEncoder **out) = 0;
    virtual HRESULT CreatePalette(IWICPalette **out) = 0;
    virtual HRESULT CreateFormatConverter(IWICFormatConverter **out) = 0;
    virtual HRESULT CreateBitmapScaler(IWICBitmapScaler **out) = 0;
    virtual HRESULT CreateBitmapClipper(IWICBitmapClipper **out) = 0;
    virtual HRESULT CreateBitmapFlipRotator(IWICBitmapFlipRotator **out) = 0;
    virtual HRESULT CreateStream(IWICStream **out) = 0;
    virtual HRESULT CreateColorContext(IWICColorContext **out) = 0;
    virtual HRESULT CreateColorTransformer(IWICColorTransform **out) = 0;
    virtual HRESULT CreateBitmap(UINT width, UINT height, const GUID &format, UINT option, IWICBitmap **out) = 0;
    virtual HRESULT CreateBitmapFromSource(IWICBitmapSource *source, UINT option, IWICBitmap **out) = 0;
    virtual HRESULT CreateBitmapFromSourceRect(IWICBitmapSource *source, UINT x, UINT y, UINT width, UINT height, IWICBitmap **out) = 0;
    virtual HRESULT CreateBitmapFromMemory(UINT width, UINT height, const GUID &format, UINT stride, UINT size, const BYTE *from, IWICBitmap **out) = 0;
    virtual HRESULT CreateBitmapFromHBITMAP(HANDLE bitmap, HANDLE palette, UINT alpha, IWICBitmap **out) = 0;
    virtual HRESULT CreateBitmapFromHICON(HANDLE icon, IWICBitmap **out) = 0;
    virtual HRESULT CreateComponentEnumerator(DWORD types, DWORD options, IEnumUnknown **out) = 0;
    virtual HRESULT CreateFastMetadataEncoderFromDecoder(IWICBitmapDecoder *decoder, IWICFastMetadataEncoder **out) = 0;
    virtual HRESULT CreateFastMetadataEncoderFromFrameDecode(IWICBitmapFrameDecode *frame, IWICFastMetadataEncoder **out) = 0;
    virtual HRESULT CreateQueryWriter(const GUID &format, const GUID *vendor, IWICMetadataQueryWriter **out) = 0;
    virtual HRESULT CreateQueryWriterFromReader(IWICMetadataQueryReader *reader, const GUID *vendor, IWICMetadataQueryWriter **out) = 0;
};
// Direct2D's device and images, as WIC takes them.
struct IWICImagingFactory2 : IWICImagingFactory { virtual HRESULT CreateImageEncoder(IUnknown *device, IWICImageEncoder **out) = 0; };
struct IWICImageEncoder : IUnknown {
    virtual HRESULT WriteFrame(IUnknown *image, IWICBitmapFrameEncode *frame, const WICImageParameters *how) = 0;
    virtual HRESULT WriteFrameThumbnail(IUnknown *image, IWICBitmapFrameEncode *frame, const WICImageParameters *how) = 0;
    virtual HRESULT WriteThumbnail(IUnknown *image, IWICBitmapEncoder *encoder, const WICImageParameters *how) = 0;
};

MBI_INTERFACE(IWICPalette, IUnknown, "00000040-A8F2-4877-BA0A-FD2B6645FB94", InitializePredefined, InitializeCustom, InitializeFromBitmap, InitializeFromPalette, GetType, GetColorCount, GetColors, IsBlackWhite, IsGrayscale, HasAlpha)
MBI_INTERFACE(IWICBitmapSource, IUnknown, "00000120-A8F2-4877-BA0A-FD2B6645FB94", GetSize, GetPixelFormat, GetResolution, CopyPalette, CopyPixels)
MBI_INTERFACE(IWICFormatConverter, IWICBitmapSource, "00000301-A8F2-4877-BA0A-FD2B6645FB94", Initialize, CanConvert)
MBI_INTERFACE(IWICBitmapScaler, IWICBitmapSource, "00000302-A8F2-4877-BA0A-FD2B6645FB94", Initialize)
MBI_INTERFACE(IWICBitmapClipper, IWICBitmapSource, "E4FBCF03-223D-4E81-9333-D635556DD1B5", Initialize)
MBI_INTERFACE(IWICBitmapFlipRotator, IWICBitmapSource, "5009834F-2D6A-41CE-9E1B-17C5AFF7A782", Initialize)
MBI_INTERFACE(IWICBitmapLock, IUnknown, "00000123-A8F2-4877-BA0A-FD2B6645FB94", GetSize, GetStride, GetDataPointer, GetPixelFormat)
MBI_INTERFACE(IWICBitmap, IWICBitmapSource, "00000121-A8F2-4877-BA0A-FD2B6645FB94", Lock, SetPalette, SetResolution)
MBI_INTERFACE(IWICColorContext, IUnknown, "3C613A02-34B2-44EA-9A7C-45AEA9C6FD6D", InitializeFromFilename, InitializeFromMemory, InitializeFromExifColorSpace, GetType, GetProfileBytes, GetExifColorSpace)
MBI_INTERFACE(IWICColorTransform, IWICBitmapSource, "B66F034F-D0E2-40AB-B436-6DE39E321A94", Initialize)
MBI_INTERFACE(IWICFastMetadataEncoder, IUnknown, "B84E2C09-78C9-4AC4-8BD3-524AE1663A2F", Commit, GetMetadataQueryWriter)
MBI_INTERFACE(IWICStream, IStream, "135FF860-22B7-4DDF-B0F6-218F4F299A43", InitializeFromIStream, InitializeFromFilename, InitializeFromMemory, InitializeFromIStreamRegion)
MBI_INTERFACE(IWICMetadataQueryReader, IUnknown, "30989668-E1C9-4597-B395-458EEDB808DF", GetContainerFormat, GetLocation, GetMetadataByName, GetEnumerator)
MBI_INTERFACE(IWICMetadataQueryWriter, IWICMetadataQueryReader, "A721791A-0DEF-4D06-BD91-2118BF1DB10B", SetMetadataByName, RemoveMetadataByName)
MBI_INTERFACE(IWICBitmapEncoder, IUnknown, "00000103-A8F2-4877-BA0A-FD2B6645FB94", Initialize, GetContainerFormat, GetEncoderInfo, SetColorContexts, SetPalette, SetThumbnail, SetPreview, CreateNewFrame, Commit, GetMetadataQueryWriter)
MBI_INTERFACE(IWICBitmapFrameEncode, IUnknown, "00000105-A8F2-4877-BA0A-FD2B6645FB94", Initialize, SetSize, SetResolution, SetPixelFormat, SetColorContexts, SetPalette, SetThumbnail, WritePixels, WriteSource, Commit, GetMetadataQueryWriter)
MBI_INTERFACE(IWICBitmapDecoder, IUnknown, "9EDDE9E7-8DEE-47EA-99DF-E6FAF2ED44BF", QueryCapability, Initialize, GetContainerFormat, GetDecoderInfo, CopyPalette, GetMetadataQueryReader, GetPreview, GetColorContexts, GetThumbnail, GetFrameCount, GetFrame)
MBI_INTERFACE(IWICBitmapSourceTransform, IUnknown, "3B16811B-6A43-4EC9-B713-3D5A0C13B940", CopyPixels, GetClosestSize, GetClosestPixelFormat, DoesSupportTransform)
MBI_INTERFACE(IWICBitmapFrameDecode, IWICBitmapSource, "3B16811B-6A43-4EC9-A813-3D930C13B940", GetMetadataQueryReader, GetColorContexts, GetThumbnail)
MBI_INTERFACE(IWICComponentInfo, IUnknown, "23BC3F0A-698B-4357-886B-F24D50671334", GetComponentType, GetCLSID, GetSigningStatus, GetAuthor, GetVendorGUID, GetVersion, GetSpecVersion, GetFriendlyName)
MBI_INTERFACE(IWICFormatConverterInfo, IWICComponentInfo, "9F34FB65-13F4-4F15-BC57-3726B5E53D9F", GetPixelFormats, CreateInstance)
MBI_INTERFACE(IWICBitmapCodecInfo, IWICComponentInfo, "E87A44C4-B76E-4C47-8B09-298EB12A2714", GetContainerFormat, GetPixelFormats, GetColorManagementVersion, GetDeviceManufacturer, GetDeviceModels, GetMimeTypes, GetFileExtensions, DoesSupportAnimation, DoesSupportChromakey, DoesSupportLossless, DoesSupportMultiframe, MatchesMimeType)
MBI_INTERFACE(IWICBitmapEncoderInfo, IWICBitmapCodecInfo, "94C9B4EE-A09F-4F92-8A1E-4A9BCE7E76FB", CreateInstance)
MBI_INTERFACE(IWICBitmapDecoderInfo, IWICBitmapCodecInfo, "D8CD007F-D08F-4191-9BFC-236EA7F0E4B5", GetPatterns, MatchesPattern, CreateInstance)
MBI_INTERFACE(IWICPixelFormatInfo, IWICComponentInfo, "E8EDA601-3D48-431A-AB44-69059BE88BBE", GetFormatGUID, GetColorContext, GetBitsPerPixel, GetChannelCount, GetChannelMask)
MBI_INTERFACE(IWICPixelFormatInfo2, IWICPixelFormatInfo, "A9DB33A2-AF5F-43C7-B679-74F5984B5AA4", SupportsTransparency, GetNumericRepresentation)
MBI_INTERFACE(IWICImagingFactory, IUnknown, "EC5EC8A9-C395-4314-9C77-54D7A935FF70", CreateDecoderFromFilename, CreateDecoderFromStream, CreateDecoderFromFileHandle, CreateComponentInfo, CreateDecoder, CreateEncoder, CreatePalette, CreateFormatConverter, CreateBitmapScaler, CreateBitmapClipper, CreateBitmapFlipRotator, CreateStream, CreateColorContext, CreateColorTransformer, CreateBitmap, CreateBitmapFromSource, CreateBitmapFromSourceRect, CreateBitmapFromMemory, CreateBitmapFromHBITMAP, CreateBitmapFromHICON, CreateComponentEnumerator, CreateFastMetadataEncoderFromDecoder, CreateFastMetadataEncoderFromFrameDecode, CreateQueryWriter, CreateQueryWriterFromReader)
MBI_INTERFACE(IWICImagingFactory2, IWICImagingFactory, "7B816B45-1996-4476-B132-DE9E247C8AF0", CreateImageEncoder)
MBI_INTERFACE(IWICImageEncoder, IUnknown, "04C75BF8-3CE1-473B-ACC5-3CC4F5E94999", WriteFrame, WriteFrameThumbnail, WriteThumbnail)

namespace wic {

// A pixel format: how its bits are, and what they mean. wicformats.cpp has the table and all conversions.
enum Kind : uint8_t { Unknown, Indexed, Gray, Color, Cmyk, Alpha };
enum Number : uint8_t { None, Integer, Fixed, Half, Float, Exponent };
struct Format {
    GUID id;
    const char *name;
    uint8_t bits, channels;
    Kind kind;
    Number number;
    uint8_t depth;              // of a channel, 0 if they differ
    const char *order;          // the channels from the lowest bits: "bgra", with x for one that means nothing
    bool premultiplied;
    bool alpha() const { return kind == Indexed || kind == Alpha || (order && strchr(order, 'a')); }
    bool linear() const { return number >= Fixed; }     // scRGB rather than sRGB
};
extern const Format formats[];
extern const size_t format_count;
const Format *format_of(const GUID &id);
const Format *format_of(const char *name);
inline size_t stride_of(const Format &f, size_t width) { return (width * f.bits + 7) / 8; }

// Turns rows of one format into another. The colors are ARGB, for what is indexed.
struct Conversion {
    const Format *from, *to;
    const std::vector<uint32_t> *from_colors = nullptr, *to_colors = nullptr;
    int dither = 0;
    double threshold = 50;
};
bool can_convert(const Format &from, const Format &to);
void convert(const Conversion &c, const uint8_t *in, size_t in_stride, uint8_t *out, size_t out_stride, size_t width, size_t height, size_t first_row = 0);
// Pixels as four floats, sRGB or linear as the format is, not premultiplied; and back.
void unpack(const Format &f, const uint8_t *row, size_t width, float *rgba, const std::vector<uint32_t> *colors);
void pack(const Format &f, const float *rgba, size_t width, uint8_t *row);
float to_linear(float v);
float to_srgb(float v);

std::vector<uint32_t> colors_of(IWICPalette *p);
std::vector<uint32_t> predefined(UINT type, bool transparent);
class Palette;
IWICPalette *new_palette(const std::vector<uint32_t> &colors);

// Four floats for each pixel, their colors times their alpha, in another size.
enum Filter { NearestNeighbor = 0, Linear = 1, Cubic = 2, Fant = 3, HighQualityCubic = 4 };
std::vector<float> resampled(const std::vector<float> &in, size_t width, size_t height, size_t to_width, size_t to_height, Filter filter);

// The part that a program asked for with CopyPixels, or why it can't have it.
HRESULT checked(const WICRect *part, UINT width, UINT height, const Format &f, UINT stride, UINT size, const BYTE *to, WICRect &out);

IWICStream *new_stream();
// A stream of its own over bytes that stay.
IStream *memory_stream(std::shared_ptr<Bytes> bytes);
HRESULT file_stream(const WCHAR *path, DWORD access, IWICStream **out);
IWICBitmap *new_bitmap(UINT width, UINT height, const Format &f, double dpi_x = 0, double dpi_y = 0);
IWICFormatConverter *new_converter();
IWICBitmapScaler *new_scaler();
IWICBitmapClipper *new_clipper();
IWICBitmapFlipRotator *new_rotator();
IWICColorContext *new_color_context();
IWICColorTransform *new_color_transform();
// Whichever source, in another format: itself if it has that already.
HRESULT converted(IWICBitmapSource *source, const GUID &format, IWICBitmapSource **out);
HRESULT all_pixels(IWICBitmapSource *source, const WICRect *part, Bytes &out, UINT &stride, UINT &width, UINT &height);

// Codecs, see wiccodecs.cpp and wicwriters.cpp.
struct Codec {
    GUID container, decoder, encoder;       // a zero one isn't there
    const char *name, *type;                // Windows' name, and the Mac's type for ImageIO
    const char *mimes, *extensions;
    bool animation, lossless, frames;
    struct Pattern { uint8_t size; const char *bytes, *mask; uint8_t at; } patterns[4];
    std::vector<const char *> formats;
};
extern const std::vector<Codec> codecs;
const Codec *codec_of(const GUID &container);
const Codec *codec_for(const uint8_t *head, size_t size);
IWICBitmapDecoder *new_decoder(const Codec &c);
IWICBitmapEncoder *new_encoder(const Codec &c);
HRESULT component(const GUID &id, IWICComponentInfo **out);

// Names and values that a file has beside its pixels, by the queries that programs ask with.
struct Value {
    uint16_t type = VT_EMPTY;
    uint64_t number = 0;                    // the bits of one of the plain types
    Bytes bytes;                            // of a vector, a blob or text, without its end
    std::vector<std::pair<std::u16string, Value>> below;    // of a block: type VT_UNKNOWN
    static Value of(uint16_t type, uint64_t n) { Value v; v.type = type; v.number = n; return v; }
    static Value text(const std::string &t, bool wide = false);
    static Value list(uint16_t each, Bytes &&b) { Value v; v.type = each | VT_VECTOR; v.bytes = std::move(b); return v; }
};
using Values = std::vector<std::pair<std::u16string, Value>>;
struct Metadata { Values values; GUID container{}; };
IWICMetadataQueryReader *new_query_reader(std::shared_ptr<Metadata> m, const std::u16string &at);
IWICMetadataQueryWriter *new_query_writer(std::shared_ptr<Metadata> m);
std::shared_ptr<Metadata> metadata_of(IWICMetadataQueryReader *reader);
const Value *find(const Values &v, const std::u16string &path);
HRESULT give(const Value &v, PROPVARIANT *out, const std::shared_ptr<Metadata> &m, const std::u16string &at);
HRESULT take(const PROPVARIANT &p, Value &out);

// The reader's side of GIF, whose frames ImageIO would put together, and its writer's.
struct GifFrame { uint16_t left, top, width, height, delay = 0; uint8_t disposal = 0, flags = 0, transparent = 0; bool interlaced = false, transparency = false, control = false, input = false; std::vector<uint32_t> colors; bool own_colors = false; uint8_t sorted = 0, bits = 0; Bytes pixels; };
struct Gif { uint16_t width = 0, height = 0; uint8_t background = 0, aspect = 0, flags = 0; std::string version; std::vector<uint32_t> colors; std::vector<GifFrame> frames; Bytes application, application_data; std::string comment; };
bool read_gif(const Bytes &in, Gif &out);
Bytes write_gif(const Gif &g);
IWICImageEncoder *new_image_encoder(IUnknown *device);

} // namespace wic
