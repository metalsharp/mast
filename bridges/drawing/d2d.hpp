// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// Direct2D's interfaces and structures, from Microsoft's documentation of d2d1.h and its successors to d2d1_3.h, as
// far as ID2D1DeviceContext4.
//
// A method that gives a structure is called with the place for it as its first argument and gives that back, as
// Microsoft's compiler does it for every method. Several methods of one name have a number at their ends, see dwrite.hpp.
#pragma once
#include "dwrite.hpp"
#include "wic.hpp"

struct D2D_SIZE_F { float width, height; };
struct D2D_SIZE_U { UINT width, height; };
struct D2D_POINT_U { UINT x, y; };
struct D2D_POINT_L { int32_t x, y; };
struct D2D_RECT { float left, top, right, bottom; };
struct D2D_RECT_U { UINT left, top, right, bottom; };
struct D2D_RECT_L { int32_t left, top, right, bottom; };
using D2D_COLOR = DWRITE_COLOR;
using D2D_MATRIX = DWRITE_MATRIX;
struct D2D_MATRIX4 { float m[4][4]; };
struct D2D_PIXEL_FORMAT { UINT format, alphaMode; };
struct D2D_BITMAP_PROPERTIES { D2D_PIXEL_FORMAT pixelFormat; float dpiX, dpiY; };
struct D2D_BITMAP_PROPERTIES1 { D2D_PIXEL_FORMAT pixelFormat; float dpiX, dpiY; UINT bitmapOptions; struct ID2D1ColorContext *colorContext; };
MBI_STRUCTURE(D2D_BITMAP_PROPERTIES1, "format:u32*2 dpi:f32*2 options:u32 context:object:ID2D1ColorContext")
struct D2D_GRADIENT_STOP { float position; D2D_COLOR color; };
struct D2D_BRUSH_PROPERTIES { float opacity; D2D_MATRIX transform; };
struct D2D_BITMAP_BRUSH_PROPERTIES { UINT extendModeX, extendModeY, interpolationMode; };
struct D2D_IMAGE_BRUSH_PROPERTIES { D2D_RECT sourceRectangle; UINT extendModeX, extendModeY, interpolationMode; };
struct D2D_LINEAR_GRADIENT { D2D_POINT startPoint, endPoint; };
struct D2D_RADIAL_GRADIENT { D2D_POINT center, gradientOriginOffset; float radiusX, radiusY; };
struct D2D_TRIANGLE { D2D_POINT a, b, c; };
struct D2D_QUADRATIC { D2D_POINT a, b; };
struct D2D_ARC { D2D_POINT point; D2D_SIZE_F size; float rotationAngle; UINT sweepDirection, arcSize; };
struct D2D_ELLIPSE { D2D_POINT point; float radiusX, radiusY; };
struct D2D_ROUNDED_RECT { D2D_RECT rect; float radiusX, radiusY; };
struct D2D_STROKE_STYLE_PROPERTIES { UINT startCap, endCap, dashCap, lineJoin; float miterLimit; UINT dashStyle; float dashOffset; };
struct D2D_STROKE_STYLE_PROPERTIES1 : D2D_STROKE_STYLE_PROPERTIES { UINT transformType; };
struct D2D_LAYER_PARAMETERS { D2D_RECT contentBounds; struct ID2D1Geometry *geometricMask; UINT maskAntialiasMode; D2D_MATRIX maskTransform; float opacity; struct ID2D1Brush *opacityBrush; UINT layerOptions; };
MBI_STRUCTURE(D2D_LAYER_PARAMETERS, "bounds:f32*4 mask:object:ID2D1Geometry antialias:u32 transform:f32*6 opacity:f32 brush:object:ID2D1Brush options:u32")
struct D2D_RENDER_TARGET_PROPERTIES { UINT type; D2D_PIXEL_FORMAT pixelFormat; float dpiX, dpiY; UINT usage, minLevel; };
struct D2D_HWND_PROPERTIES { HWND hwnd; D2D_SIZE_U pixelSize; UINT presentOptions; };
MBI_STRUCTURE(D2D_HWND_PROPERTIES, "window:handle size:u32*2 options:u32")
struct D2D_DRAWING_STATE { UINT antialiasMode, textAntialiasMode; uint64_t tag1, tag2; D2D_MATRIX transform; };
struct D2D_DRAWING_STATE1 : D2D_DRAWING_STATE { UINT primitiveBlend, unitMode; };
struct D2D_FACTORY_OPTIONS { UINT debugLevel; };
struct D2D_MAPPED_RECT { UINT pitch; BYTE *bits; };
MBI_STRUCTURE(D2D_MAPPED_RECT, "pitch:u32 bits:ptr")
struct D2D_POINT_DESCRIPTION { D2D_POINT point, unitTangentVector; UINT endSegment, endFigure; float lengthToEndSegment; };
struct D2D_RENDERING_CONTROLS { UINT bufferPrecision; D2D_SIZE_U tileSize; };
struct D2D_EFFECT_INPUT { struct ID2D1Effect *effect; UINT inputIndex; D2D_RECT inputRectangle; };
MBI_STRUCTURE(D2D_EFFECT_INPUT, "effect:object:ID2D1Effect index:u32 rectangle:f32*4")
struct D2D_CREATION_PROPERTIES { UINT threadingMode, debugLevel, options; };
static_assert(sizeof(D2D_LAYER_PARAMETERS) == 72 && sizeof(D2D_BITMAP_PROPERTIES1) == 32 && sizeof(D2D_DRAWING_STATE1) == 56 && sizeof(D2D_HWND_PROPERTIES) == 24 && sizeof(D2D_RENDER_TARGET_PROPERTIES) == 28 && sizeof(D2D_EFFECT_INPUT) == 32);
template <> inline constexpr int mbi::reals<D2D_SIZE_F> = 2;

constexpr HRESULT D2DERR_WRONG_STATE = hr(0x88990001), D2DERR_NOT_INITIALIZED = hr(0x88990002), D2DERR_UNSUPPORTED_OPERATION = hr(0x88990003), D2DERR_ZERO_VECTOR = hr(0x88990007), D2DERR_INTERNAL_ERROR = hr(0x88990008),
    D2DERR_INVALID_CALL = hr(0x8899000A), D2DERR_RECREATE_TARGET = hr(0x8899000C), D2DERR_MAX_TEXTURE_SIZE_EXCEEDED = hr(0x8899000F), D2DERR_BAD_NUMBER = hr(0x88990011), D2DERR_WRONG_FACTORY = hr(0x88990012),
    D2DERR_LAYER_ALREADY_IN_USE = hr(0x88990013), D2DERR_POP_CALL_DID_NOT_MATCH_PUSH = hr(0x88990014), D2DERR_WRONG_RESOURCE_DOMAIN = hr(0x88990015), D2DERR_PUSH_POP_UNBALANCED = hr(0x88990016),
    D2DERR_RENDER_TARGET_HAS_LAYER_OR_CLIPRECT = hr(0x88990017), D2DERR_INCOMPATIBLE_BRUSH_TYPES = hr(0x88990018), D2DERR_WIN32_ERROR = hr(0x88990019), D2DERR_TARGET_NOT_GDI_COMPATIBLE = hr(0x8899001A),
    D2DERR_TEXT_EFFECT_IS_WRONG_TYPE = hr(0x8899001B), D2DERR_EXCEEDS_MAX_BITMAP_SIZE = hr(0x8899001D), D2DERR_CYCLIC_GRAPH = hr(0x88990020), D2DERR_BITMAP_CANNOT_DRAW = hr(0x88990021), D2DERR_INVALID_TARGET = hr(0x88990024),
    D2DERR_BITMAP_BOUND_AS_TARGET = hr(0x88990025), D2DERR_EFFECT_IS_NOT_REGISTERED = hr(0x88990028), D2DERR_INVALID_PROPERTY = hr(0x88990029), D2DERR_NO_SUBPROPERTIES = hr(0x8899002A),
    D2DERR_UNSUPPORTED_PIXEL_FORMAT = hr(0x88982F80), D2DERR_INSUFFICIENT_BUFFER = hr(0x8007007A);

MBI_FORWARD(ID2D1Resource) MBI_FORWARD(ID2D1Image) MBI_FORWARD(ID2D1Bitmap) MBI_FORWARD(ID2D1Bitmap1) MBI_FORWARD(ID2D1GradientStopCollection) MBI_FORWARD(ID2D1GradientStopCollection1) MBI_FORWARD(ID2D1Brush)
MBI_FORWARD(ID2D1BitmapBrush) MBI_FORWARD(ID2D1BitmapBrush1) MBI_FORWARD(ID2D1ImageBrush) MBI_FORWARD(ID2D1SolidColorBrush) MBI_FORWARD(ID2D1LinearGradientBrush) MBI_FORWARD(ID2D1RadialGradientBrush)
MBI_FORWARD(ID2D1StrokeStyle) MBI_FORWARD(ID2D1StrokeStyle1) MBI_FORWARD(ID2D1Geometry) MBI_FORWARD(ID2D1RectangleGeometry) MBI_FORWARD(ID2D1RoundedRectangleGeometry) MBI_FORWARD(ID2D1EllipseGeometry)
MBI_FORWARD(ID2D1GeometryGroup) MBI_FORWARD(ID2D1TransformedGeometry) MBI_FORWARD(ID2D1GeometrySink) MBI_FORWARD(ID2D1TessellationSink) MBI_FORWARD(ID2D1PathGeometry) MBI_FORWARD(ID2D1PathGeometry1) MBI_FORWARD(ID2D1Mesh)
MBI_FORWARD(ID2D1Layer) MBI_FORWARD(ID2D1DrawingStateBlock) MBI_FORWARD(ID2D1DrawingStateBlock1) MBI_FORWARD(ID2D1RenderTarget) MBI_FORWARD(ID2D1BitmapRenderTarget) MBI_FORWARD(ID2D1HwndRenderTarget)
MBI_FORWARD(ID2D1GdiInteropRenderTarget) MBI_FORWARD(ID2D1DCRenderTarget) MBI_FORWARD(ID2D1Factory) MBI_FORWARD(ID2D1Factory1) MBI_FORWARD(ID2D1Factory2) MBI_FORWARD(ID2D1Factory3) MBI_FORWARD(ID2D1Factory4) MBI_FORWARD(ID2D1Factory5)
MBI_FORWARD(ID2D1Device) MBI_FORWARD(ID2D1Device1) MBI_FORWARD(ID2D1Device2) MBI_FORWARD(ID2D1Device3) MBI_FORWARD(ID2D1Device4) MBI_FORWARD(ID2D1DeviceContext) MBI_FORWARD(ID2D1DeviceContext1) MBI_FORWARD(ID2D1DeviceContext2)
MBI_FORWARD(ID2D1DeviceContext3) MBI_FORWARD(ID2D1DeviceContext4) MBI_FORWARD(ID2D1Properties) MBI_FORWARD(ID2D1Effect) MBI_FORWARD(ID2D1ColorContext) MBI_FORWARD(ID2D1CommandList) MBI_FORWARD(ID2D1CommandSink)
MBI_FORWARD(ID2D1CommandSink1) MBI_FORWARD(ID2D1GdiMetafile) MBI_FORWARD(ID2D1GdiMetafileSink) MBI_FORWARD(ID2D1PrintControl) MBI_FORWARD(ID2D1Multithread) MBI_FORWARD(ID2D1GeometryRealization) MBI_FORWARD(ID2D1Ink)
MBI_FORWARD(ID2D1InkStyle) MBI_FORWARD(ID2D1GradientMesh) MBI_FORWARD(ID2D1ImageSource) MBI_FORWARD(ID2D1ImageSourceFromWic) MBI_FORWARD(ID2D1TransformedImageSource) MBI_FORWARD(ID2D1LookupTable3D) MBI_FORWARD(ID2D1SpriteBatch)
MBI_FORWARD(ID2D1SvgGlyphStyle)
MBI_FORWARD(IDXGIObject) MBI_FORWARD(IDXGIDeviceSubObject) MBI_FORWARD(IDXGISurface) MBI_FORWARD(IDXGIDevice)

// Of DXGI, what Direct2D takes from its own bridge or another's.
struct DXGI_SURFACE_DESC { UINT Width, Height, Format, SampleCount, SampleQuality; };
struct DXGI_MAPPED_RECT { int32_t Pitch; BYTE *pBits; };
MBI_STRUCTURE(DXGI_MAPPED_RECT, "pitch:i32 bits:ptr")
struct IDXGIObject : IUnknown {
    virtual HRESULT SetPrivateData(const GUID &name, UINT size, const void *data) = 0;
    virtual HRESULT SetPrivateDataInterface(const GUID &name, IUnknown *object) = 0;
    virtual HRESULT GetPrivateData(const GUID &name, UINT *size, void *data) = 0;
    virtual HRESULT GetParent(const GUID &iid, mbi::any out) = 0;
};
struct IDXGIDeviceSubObject : IDXGIObject { virtual HRESULT GetDevice(const GUID &iid, mbi::any out) = 0; };
struct IDXGISurface : IDXGIDeviceSubObject {
    virtual HRESULT GetDesc(DXGI_SURFACE_DESC *out) = 0;
    virtual HRESULT Map(mbi::out<DXGI_MAPPED_RECT> out, UINT flags) = 0;
    virtual HRESULT Unmap() = 0;
};
struct IDXGIDevice : IDXGIObject {
    virtual HRESULT GetAdapter(mbi::out<void *> out) = 0;
    virtual HRESULT CreateSurface(const void *desc, UINT count, UINT usage, const void *shared, IDXGISurface **out) = 0;
    virtual HRESULT QueryResourceResidency(mbi::in<IUnknown *, mbi::times(3)> resources, UINT *residency, UINT count) = 0;
    virtual HRESULT SetGPUThreadPriority(int32_t priority) = 0;
    virtual HRESULT GetGPUThreadPriority(int32_t *priority) = 0;
};
MBI_INTERFACE(IDXGIObject, IUnknown, "AEC22FB8-76F3-4639-9BE0-28EB43A67A2E", SetPrivateData, SetPrivateDataInterface, GetPrivateData, GetParent)
MBI_INTERFACE(IDXGIDeviceSubObject, IDXGIObject, "3D3E0379-F9DE-4D58-BB6C-18D62992F1A6", GetDevice)
MBI_INTERFACE(IDXGISurface, IDXGIDeviceSubObject, "CAFCB56C-6AC3-4889-BF47-9E23BBD260EC", GetDesc, Map, Unmap)
MBI_INTERFACE(IDXGIDevice, IDXGIObject, "54EC77FA-1377-44E6-8C32-88FD5F44C84C", GetAdapter, CreateSurface, QueryResourceResidency, SetGPUThreadPriority, GetGPUThreadPriority)

struct ID2D1Resource : IUnknown { virtual void GetFactory(ID2D1Factory **out) = 0; };
struct ID2D1Image : ID2D1Resource {};
struct ID2D1Bitmap : ID2D1Image {
    virtual D2D_SIZE_F *GetSize(D2D_SIZE_F *out) = 0;
    virtual D2D_SIZE_U *GetPixelSize(D2D_SIZE_U *out) = 0;
    virtual D2D_PIXEL_FORMAT *GetPixelFormat(D2D_PIXEL_FORMAT *out) = 0;
    virtual void GetDpi(float *x, float *y) = 0;
    virtual HRESULT CopyFromBitmap(const D2D_POINT_U *to, ID2D1Bitmap *from, const D2D_RECT_U *part) = 0;
    virtual HRESULT CopyFromRenderTarget(const D2D_POINT_U *to, ID2D1RenderTarget *from, const D2D_RECT_U *part) = 0;
    virtual HRESULT CopyFromMemory(const D2D_RECT_U *to, const void *from, UINT pitch) = 0;
};
struct ID2D1Bitmap1 : ID2D1Bitmap {
    virtual void GetColorContext(ID2D1ColorContext **out) = 0;
    virtual UINT GetOptions() = 0;
    virtual HRESULT GetSurface(mbi::out<IUnknown *> out) = 0;             // an IDXGISurface that the program gave, whose own bridge tells its type
    virtual HRESULT Map(UINT options, mbi::out<D2D_MAPPED_RECT> out) = 0;
    virtual HRESULT Unmap() = 0;
};
struct ID2D1GradientStopCollection : ID2D1Resource {
    virtual UINT GetGradientStopCount() = 0;
    virtual void GetGradientStops(D2D_GRADIENT_STOP *to, UINT count) = 0;
    virtual UINT GetColorInterpolationGamma() = 0;
    virtual UINT GetExtendMode() = 0;
};
struct ID2D1GradientStopCollection1 : ID2D1GradientStopCollection {
    virtual void GetGradientStops1(D2D_GRADIENT_STOP *to, UINT count) = 0;
    virtual UINT GetPreInterpolationSpace() = 0;
    virtual UINT GetPostInterpolationSpace() = 0;
    virtual UINT GetBufferPrecision() = 0;
    virtual UINT GetColorInterpolationMode() = 0;
};
struct ID2D1Brush : ID2D1Resource {
    virtual void SetOpacity(float v) = 0;
    virtual void SetTransform(const D2D_MATRIX *m) = 0;
    virtual float GetOpacity() = 0;
    virtual void GetTransform(D2D_MATRIX *out) = 0;
};
struct ID2D1BitmapBrush : ID2D1Brush {
    virtual void SetExtendModeX(UINT v) = 0;
    virtual void SetExtendModeY(UINT v) = 0;
    virtual void SetInterpolationMode(UINT v) = 0;
    virtual void SetBitmap(ID2D1Bitmap *b) = 0;
    virtual UINT GetExtendModeX() = 0;
    virtual UINT GetExtendModeY() = 0;
    virtual UINT GetInterpolationMode() = 0;
    virtual void GetBitmap(ID2D1Bitmap **out) = 0;
};
struct ID2D1BitmapBrush1 : ID2D1BitmapBrush {
    virtual void SetInterpolationMode1(UINT v) = 0;
    virtual UINT GetInterpolationMode1() = 0;
};
struct ID2D1ImageBrush : ID2D1Brush {
    virtual void SetImage(ID2D1Image *i) = 0;
    virtual void SetExtendModeX(UINT v) = 0;
    virtual void SetExtendModeY(UINT v) = 0;
    virtual void SetInterpolationMode(UINT v) = 0;
    virtual void SetSourceRectangle(const D2D_RECT *r) = 0;
    virtual void GetImage(ID2D1Image **out) = 0;
    virtual UINT GetExtendModeX() = 0;
    virtual UINT GetExtendModeY() = 0;
    virtual UINT GetInterpolationMode() = 0;
    virtual void GetSourceRectangle(D2D_RECT *out) = 0;
};
struct ID2D1SolidColorBrush : ID2D1Brush {
    virtual void SetColor(const D2D_COLOR *c) = 0;
    virtual D2D_COLOR *GetColor(D2D_COLOR *out) = 0;
};
struct ID2D1LinearGradientBrush : ID2D1Brush {
    virtual void SetStartPoint(D2D_POINT p) = 0;
    virtual void SetEndPoint(D2D_POINT p) = 0;
    virtual D2D_POINT *GetStartPoint(D2D_POINT *out) = 0;
    virtual D2D_POINT *GetEndPoint(D2D_POINT *out) = 0;
    virtual void GetGradientStopCollection(ID2D1GradientStopCollection **out) = 0;
};
struct ID2D1RadialGradientBrush : ID2D1Brush {
    virtual void SetCenter(D2D_POINT p) = 0;
    virtual void SetGradientOriginOffset(D2D_POINT p) = 0;
    virtual void SetRadiusX(float v) = 0;
    virtual void SetRadiusY(float v) = 0;
    virtual D2D_POINT *GetCenter(D2D_POINT *out) = 0;
    virtual D2D_POINT *GetGradientOriginOffset(D2D_POINT *out) = 0;
    virtual float GetRadiusX() = 0;
    virtual float GetRadiusY() = 0;
    virtual void GetGradientStopCollection(ID2D1GradientStopCollection **out) = 0;
};
struct ID2D1StrokeStyle : ID2D1Resource {
    virtual UINT GetStartCap() = 0;
    virtual UINT GetEndCap() = 0;
    virtual UINT GetDashCap() = 0;
    virtual float GetMiterLimit() = 0;
    virtual UINT GetLineJoin() = 0;
    virtual float GetDashOffset() = 0;
    virtual UINT GetDashStyle() = 0;
    virtual UINT GetDashesCount() = 0;
    virtual void GetDashes(float *to, UINT count) = 0;
};
struct ID2D1StrokeStyle1 : ID2D1StrokeStyle { virtual UINT GetStrokeTransformType() = 0; };
struct ID2D1Geometry : ID2D1Resource {
    virtual HRESULT GetBounds(const D2D_MATRIX *by, D2D_RECT *out) = 0;
    virtual HRESULT GetWidenedBounds(float width, ID2D1StrokeStyle *style, const D2D_MATRIX *by, float tolerance, D2D_RECT *out) = 0;
    virtual HRESULT StrokeContainsPoint(D2D_POINT p, float width, ID2D1StrokeStyle *style, const D2D_MATRIX *by, float tolerance, BOOL *does) = 0;
    virtual HRESULT FillContainsPoint(D2D_POINT p, const D2D_MATRIX *by, float tolerance, BOOL *does) = 0;
    virtual HRESULT CompareWithGeometry(ID2D1Geometry *other, const D2D_MATRIX *by, float tolerance, UINT *relation) = 0;
    virtual HRESULT Simplify(UINT option, const D2D_MATRIX *by, float tolerance, ID2D1SimplifiedGeometrySink *sink) = 0;
    virtual HRESULT Tessellate(const D2D_MATRIX *by, float tolerance, ID2D1TessellationSink *sink) = 0;
    virtual HRESULT CombineWithGeometry(ID2D1Geometry *other, UINT mode, const D2D_MATRIX *by, float tolerance, ID2D1SimplifiedGeometrySink *sink) = 0;
    virtual HRESULT Outline(const D2D_MATRIX *by, float tolerance, ID2D1SimplifiedGeometrySink *sink) = 0;
    virtual HRESULT ComputeArea(const D2D_MATRIX *by, float tolerance, float *out) = 0;
    virtual HRESULT ComputeLength(const D2D_MATRIX *by, float tolerance, float *out) = 0;
    virtual HRESULT ComputePointAtLength(float length, const D2D_MATRIX *by, float tolerance, D2D_POINT *point, D2D_POINT *tangent) = 0;
    virtual HRESULT Widen(float width, ID2D1StrokeStyle *style, const D2D_MATRIX *by, float tolerance, ID2D1SimplifiedGeometrySink *sink) = 0;
};
struct ID2D1RectangleGeometry : ID2D1Geometry { virtual void GetRect(D2D_RECT *out) = 0; };
struct ID2D1RoundedRectangleGeometry : ID2D1Geometry { virtual void GetRoundedRect(D2D_ROUNDED_RECT *out) = 0; };
struct ID2D1EllipseGeometry : ID2D1Geometry { virtual void GetEllipse(D2D_ELLIPSE *out) = 0; };
struct ID2D1GeometryGroup : ID2D1Geometry {
    virtual UINT GetFillMode() = 0;
    virtual UINT GetSourceGeometryCount() = 0;
    virtual void GetSourceGeometries(mbi::out<ID2D1Geometry *, mbi::times(2)> out, UINT count) = 0;
};
struct ID2D1TransformedGeometry : ID2D1Geometry {
    virtual void GetSourceGeometry(ID2D1Geometry **out) = 0;
    virtual void GetTransform(D2D_MATRIX *out) = 0;
};
struct ID2D1GeometrySink : ID2D1SimplifiedGeometrySink {
    virtual void AddLine(D2D_POINT p) = 0;
    virtual void AddBezier(const D2D_BEZIER *b) = 0;
    virtual void AddQuadraticBezier(const D2D_QUADRATIC *q) = 0;
    virtual void AddQuadraticBeziers(const D2D_QUADRATIC *q, UINT count) = 0;
    virtual void AddArc(const D2D_ARC *a) = 0;
};
struct ID2D1TessellationSink : IUnknown {
    virtual void AddTriangles(const D2D_TRIANGLE *t, UINT count) = 0;
    virtual HRESULT Close() = 0;
};
struct ID2D1PathGeometry : ID2D1Geometry {
    virtual HRESULT Open(ID2D1GeometrySink **out) = 0;
    virtual HRESULT Stream(ID2D1GeometrySink *sink) = 0;
    virtual HRESULT GetSegmentCount(UINT *out) = 0;
    virtual HRESULT GetFigureCount(UINT *out) = 0;
};
struct ID2D1PathGeometry1 : ID2D1PathGeometry { virtual HRESULT ComputePointAndSegmentAtLength(float length, UINT first, const D2D_MATRIX *by, float tolerance, D2D_POINT_DESCRIPTION *out) = 0; };
struct ID2D1Mesh : ID2D1Resource { virtual HRESULT Open(ID2D1TessellationSink **out) = 0; };
struct ID2D1Layer : ID2D1Resource { virtual D2D_SIZE_F *GetSize(D2D_SIZE_F *out) = 0; };
struct ID2D1DrawingStateBlock : ID2D1Resource {
    virtual void GetDescription(D2D_DRAWING_STATE *out) = 0;
    virtual void SetDescription(const D2D_DRAWING_STATE *d) = 0;
    virtual void SetTextRenderingParams(IDWriteRenderingParams *p) = 0;
    virtual void GetTextRenderingParams(IDWriteRenderingParams **out) = 0;
};
struct ID2D1DrawingStateBlock1 : ID2D1DrawingStateBlock {
    virtual void GetDescription_1(D2D_DRAWING_STATE1 *out) = 0;
    virtual void SetDescription_1(const D2D_DRAWING_STATE1 *d) = 0;
};
struct ID2D1RenderTarget : ID2D1Resource {
    virtual HRESULT CreateBitmap(D2D_SIZE_U size, const void *from, UINT pitch, const D2D_BITMAP_PROPERTIES *how, ID2D1Bitmap **out) = 0;
    virtual HRESULT CreateBitmapFromWicBitmap(IWICBitmapSource *source, const D2D_BITMAP_PROPERTIES *how, ID2D1Bitmap **out) = 0;
    virtual HRESULT CreateSharedBitmap(const GUID &iid, IUnknown *data, const D2D_BITMAP_PROPERTIES *how, ID2D1Bitmap **out) = 0;
    virtual HRESULT CreateBitmapBrush(ID2D1Bitmap *bitmap, const D2D_BITMAP_BRUSH_PROPERTIES *how, const D2D_BRUSH_PROPERTIES *brush, ID2D1BitmapBrush **out) = 0;
    virtual HRESULT CreateSolidColorBrush(const D2D_COLOR *color, const D2D_BRUSH_PROPERTIES *brush, ID2D1SolidColorBrush **out) = 0;
    virtual HRESULT CreateGradientStopCollection(const D2D_GRADIENT_STOP *stops, UINT count, UINT gamma, UINT extend, ID2D1GradientStopCollection **out) = 0;
    virtual HRESULT CreateLinearGradientBrush(const D2D_LINEAR_GRADIENT *how, const D2D_BRUSH_PROPERTIES *brush, ID2D1GradientStopCollection *stops, ID2D1LinearGradientBrush **out) = 0;
    virtual HRESULT CreateRadialGradientBrush(const D2D_RADIAL_GRADIENT *how, const D2D_BRUSH_PROPERTIES *brush, ID2D1GradientStopCollection *stops, ID2D1RadialGradientBrush **out) = 0;
    virtual HRESULT CreateCompatibleRenderTarget(const D2D_SIZE_F *size, const D2D_SIZE_U *pixels, const D2D_PIXEL_FORMAT *format, UINT options, ID2D1BitmapRenderTarget **out) = 0;
    virtual HRESULT CreateLayer(const D2D_SIZE_F *size, ID2D1Layer **out) = 0;
    virtual HRESULT CreateMesh(ID2D1Mesh **out) = 0;
    virtual void DrawLine(D2D_POINT a, D2D_POINT b, ID2D1Brush *brush, float width, ID2D1StrokeStyle *style) = 0;
    virtual void DrawRectangle(const D2D_RECT *r, ID2D1Brush *brush, float width, ID2D1StrokeStyle *style) = 0;
    virtual void FillRectangle(const D2D_RECT *r, ID2D1Brush *brush) = 0;
    virtual void DrawRoundedRectangle(const D2D_ROUNDED_RECT *r, ID2D1Brush *brush, float width, ID2D1StrokeStyle *style) = 0;
    virtual void FillRoundedRectangle(const D2D_ROUNDED_RECT *r, ID2D1Brush *brush) = 0;
    virtual void DrawEllipse(const D2D_ELLIPSE *e, ID2D1Brush *brush, float width, ID2D1StrokeStyle *style) = 0;
    virtual void FillEllipse(const D2D_ELLIPSE *e, ID2D1Brush *brush) = 0;
    virtual void DrawGeometry(ID2D1Geometry *g, ID2D1Brush *brush, float width, ID2D1StrokeStyle *style) = 0;
    virtual void FillGeometry(ID2D1Geometry *g, ID2D1Brush *brush, ID2D1Brush *opacity) = 0;
    virtual void FillMesh(ID2D1Mesh *m, ID2D1Brush *brush) = 0;
    virtual void FillOpacityMask(ID2D1Bitmap *mask, ID2D1Brush *brush, UINT content, const D2D_RECT *to, const D2D_RECT *from) = 0;
    virtual void DrawBitmap(ID2D1Bitmap *b, const D2D_RECT *to, float opacity, UINT interpolation, const D2D_RECT *from) = 0;
    virtual void DrawText(const WCHAR *text, UINT count, IDWriteTextFormat *format, const D2D_RECT *box, ID2D1Brush *brush, UINT options, UINT measuring) = 0;
    virtual void DrawTextLayout(D2D_POINT origin, IDWriteTextLayout *layout, ID2D1Brush *brush, UINT options) = 0;
    virtual void DrawGlyphRun(D2D_POINT origin, const DWRITE_GLYPH_RUN *run, ID2D1Brush *brush, UINT measuring) = 0;
    virtual void SetTransform(const D2D_MATRIX *m) = 0;
    virtual void GetTransform(D2D_MATRIX *out) = 0;
    virtual void SetAntialiasMode(UINT v) = 0;
    virtual UINT GetAntialiasMode() = 0;
    virtual void SetTextAntialiasMode(UINT v) = 0;
    virtual UINT GetTextAntialiasMode() = 0;
    virtual void SetTextRenderingParams(IDWriteRenderingParams *p) = 0;
    virtual void GetTextRenderingParams(IDWriteRenderingParams **out) = 0;
    virtual void SetTags(uint64_t a, uint64_t b) = 0;
    virtual void GetTags(uint64_t *a, uint64_t *b) = 0;
    virtual void PushLayer(const D2D_LAYER_PARAMETERS *how, ID2D1Layer *layer) = 0;
    virtual void PopLayer() = 0;
    virtual HRESULT Flush(uint64_t *a, uint64_t *b) = 0;
    virtual void SaveDrawingState(ID2D1DrawingStateBlock *to) = 0;
    virtual void RestoreDrawingState(ID2D1DrawingStateBlock *from) = 0;
    virtual void PushAxisAlignedClip(const D2D_RECT *r, UINT antialias) = 0;
    virtual void PopAxisAlignedClip() = 0;
    virtual void Clear(const D2D_COLOR *c) = 0;
    virtual void BeginDraw() = 0;
    virtual HRESULT EndDraw(uint64_t *a, uint64_t *b) = 0;
    virtual D2D_PIXEL_FORMAT *GetPixelFormat(D2D_PIXEL_FORMAT *out) = 0;
    virtual void SetDpi(float x, float y) = 0;
    virtual void GetDpi(float *x, float *y) = 0;
    virtual D2D_SIZE_F *GetSize(D2D_SIZE_F *out) = 0;
    virtual D2D_SIZE_U *GetPixelSize(D2D_SIZE_U *out) = 0;
    virtual UINT GetMaximumBitmapSize() = 0;
    virtual BOOL IsSupported(const D2D_RENDER_TARGET_PROPERTIES *how) = 0;
};
struct ID2D1BitmapRenderTarget : ID2D1RenderTarget { virtual HRESULT GetBitmap(ID2D1Bitmap **out) = 0; };
struct ID2D1HwndRenderTarget : ID2D1RenderTarget {
    virtual UINT CheckWindowState() = 0;
    virtual HRESULT Resize(const D2D_SIZE_U *size) = 0;
    virtual HWND GetHwnd() = 0;
};
struct ID2D1GdiInteropRenderTarget : IUnknown {
    virtual HRESULT GetDC(UINT mode, mbi::out<HANDLE> out) = 0;
    virtual HRESULT ReleaseDC(const RECT *changed) = 0;
};
struct ID2D1DCRenderTarget : ID2D1RenderTarget { virtual HRESULT BindDC(HANDLE dc, const RECT *box) = 0; };
struct ID2D1DeviceContext : ID2D1RenderTarget {
    virtual HRESULT CreateBitmap_1(D2D_SIZE_U size, const void *from, UINT pitch, const D2D_BITMAP_PROPERTIES1 *how, ID2D1Bitmap1 **out) = 0;
    virtual HRESULT CreateBitmapFromWicBitmap_1(IWICBitmapSource *source, const D2D_BITMAP_PROPERTIES1 *how, ID2D1Bitmap1 **out) = 0;
    virtual HRESULT CreateColorContext(UINT space, const BYTE *profile, UINT size, ID2D1ColorContext **out) = 0;
    virtual HRESULT CreateColorContextFromFilename(const WCHAR *path, ID2D1ColorContext **out) = 0;
    virtual HRESULT CreateColorContextFromWicColorContext(IWICColorContext *from, ID2D1ColorContext **out) = 0;
    virtual HRESULT CreateBitmapFromDxgiSurface(IDXGISurface *surface, const D2D_BITMAP_PROPERTIES1 *how, ID2D1Bitmap1 **out) = 0;
    virtual HRESULT CreateEffect(const GUID &id, ID2D1Effect **out) = 0;
    virtual HRESULT CreateGradientStopCollection_1(const D2D_GRADIENT_STOP *stops, UINT count, UINT before, UINT after, UINT precision, UINT extend, UINT interpolation, ID2D1GradientStopCollection1 **out) = 0;
    virtual HRESULT CreateImageBrush(ID2D1Image *image, const D2D_IMAGE_BRUSH_PROPERTIES *how, const D2D_BRUSH_PROPERTIES *brush, ID2D1ImageBrush **out) = 0;
    virtual HRESULT CreateBitmapBrush_1(ID2D1Bitmap *bitmap, const D2D_BITMAP_BRUSH_PROPERTIES *how, const D2D_BRUSH_PROPERTIES *brush, ID2D1BitmapBrush1 **out) = 0;
    virtual HRESULT CreateCommandList(ID2D1CommandList **out) = 0;
    virtual BOOL IsDxgiFormatSupported(UINT format) = 0;
    virtual BOOL IsBufferPrecisionSupported(UINT precision) = 0;
    virtual HRESULT GetImageLocalBounds(ID2D1Image *image, D2D_RECT *out) = 0;
    virtual HRESULT GetImageWorldBounds(ID2D1Image *image, D2D_RECT *out) = 0;
    virtual HRESULT GetGlyphRunWorldBounds(D2D_POINT origin, const DWRITE_GLYPH_RUN *run, UINT measuring, D2D_RECT *out) = 0;
    virtual void GetDevice(ID2D1Device **out) = 0;
    virtual void SetTarget(ID2D1Image *image) = 0;
    virtual void GetTarget(ID2D1Image **out) = 0;
    virtual void SetRenderingControls(const D2D_RENDERING_CONTROLS *c) = 0;
    virtual void GetRenderingControls(D2D_RENDERING_CONTROLS *out) = 0;
    virtual void SetPrimitiveBlend(UINT v) = 0;
    virtual UINT GetPrimitiveBlend() = 0;
    virtual void SetUnitMode(UINT v) = 0;
    virtual UINT GetUnitMode() = 0;
    virtual void DrawGlyphRun_1(D2D_POINT origin, const DWRITE_GLYPH_RUN *run, const DWRITE_GLYPH_RUN_DESCRIPTION *about, ID2D1Brush *brush, UINT measuring) = 0;
    virtual void DrawImage(ID2D1Image *image, const D2D_POINT *to, const D2D_RECT *part, UINT interpolation, UINT composite) = 0;
    virtual void DrawGdiMetafile(ID2D1GdiMetafile *file, const D2D_POINT *to) = 0;
    virtual void DrawBitmap_1(ID2D1Bitmap *b, const D2D_RECT *to, float opacity, UINT interpolation, const D2D_RECT *from, const D2D_MATRIX4 *perspective) = 0;
    virtual void PushLayer_1(const D2D_LAYER_PARAMETERS *how, ID2D1Layer *layer) = 0;
    virtual HRESULT InvalidateEffectInputRectangle(ID2D1Effect *effect, UINT input, const D2D_RECT *r) = 0;
    virtual HRESULT GetEffectInvalidRectangleCount(ID2D1Effect *effect, UINT *count) = 0;
    virtual HRESULT GetEffectInvalidRectangles(ID2D1Effect *effect, D2D_RECT *out, UINT count) = 0;
    virtual HRESULT GetEffectRequiredInputRectangles(ID2D1Effect *effect, const D2D_RECT *of, mbi::in<D2D_EFFECT_INPUT, mbi::times(5)> inputs, D2D_RECT *out, UINT count) = 0;
    virtual void FillOpacityMask_1(ID2D1Bitmap *mask, ID2D1Brush *brush, const D2D_RECT *to, const D2D_RECT *from) = 0;
};
struct ID2D1GeometryRealization : ID2D1Resource {};
struct ID2D1DeviceContext1 : ID2D1DeviceContext {
    virtual HRESULT CreateFilledGeometryRealization(ID2D1Geometry *g, float tolerance, ID2D1GeometryRealization **out) = 0;
    virtual HRESULT CreateStrokedGeometryRealization(ID2D1Geometry *g, float tolerance, float width, ID2D1StrokeStyle *style, ID2D1GeometryRealization **out) = 0;
    virtual void DrawGeometryRealization(ID2D1GeometryRealization *r, ID2D1Brush *brush) = 0;
};
struct D2D_INK_POINT { float x, y, radius; };
struct D2D_INK_SEGMENT { D2D_INK_POINT a, b, c; };
struct D2D_INK_STYLE { UINT nibShape; D2D_MATRIX nibTransform; };
struct D2D_TRANSFORMED_IMAGE_SOURCE { UINT orientation; float scaleX, scaleY; UINT interpolationMode, options; };
struct ID2D1InkStyle : ID2D1Resource {
    virtual void SetNibTransform(const D2D_MATRIX *m) = 0;
    virtual void GetNibTransform(D2D_MATRIX *out) = 0;
    virtual void SetNibShape(UINT v) = 0;
    virtual UINT GetNibShape() = 0;
};
struct ID2D1Ink : ID2D1Resource {
    virtual void SetStartPoint(const D2D_INK_POINT *p) = 0;
    virtual D2D_INK_POINT *GetStartPoint(D2D_INK_POINT *out) = 0;
    virtual HRESULT AddSegments(const D2D_INK_SEGMENT *s, UINT count) = 0;
    virtual HRESULT RemoveSegmentsAtEnd(UINT count) = 0;
    virtual HRESULT SetSegments(UINT from, const D2D_INK_SEGMENT *s, UINT count) = 0;
    virtual HRESULT SetSegmentAtEnd(const D2D_INK_SEGMENT *s) = 0;
    virtual UINT GetSegmentCount() = 0;
    virtual HRESULT GetSegments(UINT from, D2D_INK_SEGMENT *to, UINT count) = 0;
    virtual HRESULT StreamAsGeometry(ID2D1InkStyle *style, const D2D_MATRIX *by, float tolerance, ID2D1SimplifiedGeometrySink *sink) = 0;
    virtual HRESULT GetBounds(ID2D1InkStyle *style, const D2D_MATRIX *by, D2D_RECT *out) = 0;
};
struct ID2D1GradientMesh : ID2D1Resource {
    virtual UINT GetPatchCount() = 0;
    virtual HRESULT GetPatches(UINT from, void *to, UINT count) = 0;
};
struct ID2D1ImageSource : ID2D1Image {
    virtual HRESULT OfferResources() = 0;
    virtual HRESULT TryReclaimResources(BOOL *discarded) = 0;
};
struct ID2D1ImageSourceFromWic : ID2D1ImageSource {
    virtual HRESULT EnsureCached(const D2D_RECT_U *r) = 0;
    virtual HRESULT TrimCache(const D2D_RECT_U *r) = 0;
    virtual void GetSource(IWICBitmapSource **out) = 0;
};
struct ID2D1TransformedImageSource : ID2D1Image {
    virtual void GetSource(ID2D1ImageSource **out) = 0;
    virtual void GetProperties(D2D_TRANSFORMED_IMAGE_SOURCE *out) = 0;
};
struct ID2D1LookupTable3D : ID2D1Resource {};
struct ID2D1DeviceContext2 : ID2D1DeviceContext1 {
    virtual HRESULT CreateInk(const D2D_INK_POINT *start, ID2D1Ink **out) = 0;
    virtual HRESULT CreateInkStyle(const D2D_INK_STYLE *how, ID2D1InkStyle **out) = 0;
    virtual HRESULT CreateGradientMesh(const void *patches, UINT count, ID2D1GradientMesh **out) = 0;
    virtual HRESULT CreateImageSourceFromWic(IWICBitmapSource *source, UINT options, UINT alpha, ID2D1ImageSourceFromWic **out) = 0;
    virtual HRESULT CreateLookupTable3D(UINT precision, const UINT *extents, const BYTE *data, UINT size, const UINT *strides, ID2D1LookupTable3D **out) = 0;
    virtual HRESULT CreateImageSourceFromDxgi(mbi::in<IUnknown *, mbi::times(2)> surfaces, UINT count, UINT space, UINT options, ID2D1ImageSource **out) = 0;
    virtual HRESULT GetGradientMeshWorldBounds(ID2D1GradientMesh *mesh, D2D_RECT *out) = 0;
    virtual void DrawInk(ID2D1Ink *ink, ID2D1Brush *brush, ID2D1InkStyle *style) = 0;
    virtual void DrawGradientMesh(ID2D1GradientMesh *mesh) = 0;
    virtual void DrawGdiMetafile_1(ID2D1GdiMetafile *file, const D2D_RECT *to, const D2D_RECT *from) = 0;
    virtual HRESULT CreateTransformedImageSource(ID2D1ImageSource *source, const D2D_TRANSFORMED_IMAGE_SOURCE *how, ID2D1TransformedImageSource **out) = 0;
};
struct ID2D1SpriteBatch : ID2D1Resource {
    virtual HRESULT AddSprites(UINT count, const D2D_RECT *to, const D2D_RECT_U *from, const D2D_COLOR *colors, const D2D_MATRIX *by, UINT to_stride, UINT from_stride, UINT color_stride, UINT by_stride) = 0;
    virtual HRESULT SetSprites(UINT first, UINT count, const D2D_RECT *to, const D2D_RECT_U *from, const D2D_COLOR *colors, const D2D_MATRIX *by, UINT to_stride, UINT from_stride, UINT color_stride, UINT by_stride) = 0;
    virtual HRESULT GetSprites(UINT first, UINT count, D2D_RECT *to, D2D_RECT_U *from, D2D_COLOR *colors, D2D_MATRIX *by) = 0;
    virtual UINT GetSpriteCount() = 0;
    virtual void Clear() = 0;
};
struct ID2D1DeviceContext3 : ID2D1DeviceContext2 {
    virtual HRESULT CreateSpriteBatch(ID2D1SpriteBatch **out) = 0;
    virtual void DrawSpriteBatch(ID2D1SpriteBatch *batch, UINT first, UINT count, ID2D1Bitmap *bitmap, UINT interpolation, UINT options) = 0;
};
struct ID2D1SvgGlyphStyle : ID2D1Resource {
    virtual HRESULT SetFill(ID2D1Brush *brush) = 0;
    virtual void GetFill(ID2D1Brush **out) = 0;
    virtual HRESULT SetStroke(ID2D1Brush *brush, float width, const float *dashes, UINT count, float offset) = 0;
    virtual UINT GetStrokeDashesCount() = 0;
    virtual void GetStroke(ID2D1Brush **out, float *width, float *dashes, UINT count, float *offset) = 0;
};
struct ID2D1DeviceContext4 : ID2D1DeviceContext3 {
    virtual HRESULT CreateSvgGlyphStyle(ID2D1SvgGlyphStyle **out) = 0;
    virtual void DrawText_1(const WCHAR *text, UINT count, IDWriteTextFormat *format, const D2D_RECT *box, ID2D1Brush *brush, ID2D1SvgGlyphStyle *style, UINT palette, UINT options, UINT measuring) = 0;
    virtual void DrawTextLayout_1(D2D_POINT origin, IDWriteTextLayout *layout, ID2D1Brush *brush, ID2D1SvgGlyphStyle *style, UINT palette, UINT options) = 0;
    virtual void DrawColorBitmapGlyphRun(UINT format, D2D_POINT origin, const DWRITE_GLYPH_RUN *run, UINT measuring, UINT snap) = 0;
    virtual void DrawSvgGlyphRun(D2D_POINT origin, const DWRITE_GLYPH_RUN *run, ID2D1Brush *brush, ID2D1SvgGlyphStyle *style, UINT palette, UINT measuring) = 0;
    virtual HRESULT GetColorBitmapGlyphImage(UINT format, D2D_POINT origin, IDWriteFontFace *face, float em, uint16_t glyph, BOOL sideways, const D2D_MATRIX *world, float dpi_x, float dpi_y, D2D_MATRIX *by, ID2D1Image **out) = 0;
    virtual HRESULT GetSvgGlyphImage(D2D_POINT origin, IDWriteFontFace *face, float em, uint16_t glyph, BOOL sideways, const D2D_MATRIX *world, ID2D1Brush *brush, ID2D1SvgGlyphStyle *style, UINT palette, D2D_MATRIX *by, ID2D1CommandList **out) = 0;
};
struct ID2D1ColorContext : ID2D1Resource {
    virtual UINT GetColorSpace() = 0;
    virtual UINT GetProfileSize() = 0;
    virtual HRESULT GetProfile(BYTE *to, UINT size) = 0;
};
struct ID2D1Properties : IUnknown {
    virtual UINT GetPropertyCount() = 0;
    virtual HRESULT GetPropertyName(UINT index, WCHAR *to, UINT room) = 0;
    virtual UINT GetPropertyNameLength(UINT index) = 0;
    virtual UINT GetType(UINT index) = 0;
    virtual UINT GetPropertyIndex(const WCHAR *name) = 0;
    virtual HRESULT SetValueByName(const WCHAR *name, UINT type, const BYTE *data, UINT size) = 0;
    virtual HRESULT SetValue(UINT index, UINT type, const BYTE *data, UINT size) = 0;
    virtual HRESULT GetValueByName(const WCHAR *name, UINT type, BYTE *data, UINT size) = 0;
    virtual HRESULT GetValue(UINT index, UINT type, BYTE *data, UINT size) = 0;
    virtual UINT GetValueSize(UINT index) = 0;
    virtual HRESULT GetSubProperties(UINT index, ID2D1Properties **out) = 0;
};
struct ID2D1Effect : ID2D1Properties {
    virtual void SetInput(UINT index, ID2D1Image *image, BOOL invalidate) = 0;
    virtual HRESULT SetInputCount(UINT count) = 0;
    virtual void GetInput(UINT index, ID2D1Image **out) = 0;
    virtual UINT GetInputCount() = 0;
    virtual void GetOutput(ID2D1Image **out) = 0;
};
struct ID2D1CommandSink : IUnknown {
    virtual HRESULT BeginDraw() = 0;
    virtual HRESULT EndDraw() = 0;
    virtual HRESULT SetAntialiasMode(UINT v) = 0;
    virtual HRESULT SetTags(uint64_t a, uint64_t b) = 0;
    virtual HRESULT SetTextAntialiasMode(UINT v) = 0;
    virtual HRESULT SetTextRenderingParams(IDWriteRenderingParams *p) = 0;
    virtual HRESULT SetTransform(const D2D_MATRIX *m) = 0;
    virtual HRESULT SetPrimitiveBlend(UINT v) = 0;
    virtual HRESULT SetUnitMode(UINT v) = 0;
    virtual HRESULT Clear(const D2D_COLOR *c) = 0;
    virtual HRESULT DrawGlyphRun(D2D_POINT origin, const DWRITE_GLYPH_RUN *run, const DWRITE_GLYPH_RUN_DESCRIPTION *about, ID2D1Brush *brush, UINT measuring) = 0;
    virtual HRESULT DrawLine(D2D_POINT a, D2D_POINT b, ID2D1Brush *brush, float width, ID2D1StrokeStyle *style) = 0;
    virtual HRESULT DrawGeometry(ID2D1Geometry *g, ID2D1Brush *brush, float width, ID2D1StrokeStyle *style) = 0;
    virtual HRESULT DrawRectangle(const D2D_RECT *r, ID2D1Brush *brush, float width, ID2D1StrokeStyle *style) = 0;
    virtual HRESULT DrawBitmap(ID2D1Bitmap *b, const D2D_RECT *to, float opacity, UINT interpolation, const D2D_RECT *from, const D2D_MATRIX4 *perspective) = 0;
    virtual HRESULT DrawImage(ID2D1Image *image, const D2D_POINT *to, const D2D_RECT *part, UINT interpolation, UINT composite) = 0;
    virtual HRESULT DrawGdiMetafile(ID2D1GdiMetafile *file, const D2D_POINT *to) = 0;
    virtual HRESULT FillMesh(ID2D1Mesh *m, ID2D1Brush *brush) = 0;
    virtual HRESULT FillOpacityMask(ID2D1Bitmap *mask, ID2D1Brush *brush, const D2D_RECT *to, const D2D_RECT *from) = 0;
    virtual HRESULT FillGeometry(ID2D1Geometry *g, ID2D1Brush *brush, ID2D1Brush *opacity) = 0;
    virtual HRESULT FillRectangle(const D2D_RECT *r, ID2D1Brush *brush) = 0;
    virtual HRESULT PushAxisAlignedClip(const D2D_RECT *r, UINT antialias) = 0;
    virtual HRESULT PushLayer(const D2D_LAYER_PARAMETERS *how, ID2D1Layer *layer) = 0;
    virtual HRESULT PopAxisAlignedClip() = 0;
    virtual HRESULT PopLayer() = 0;
};
struct ID2D1CommandSink1 : ID2D1CommandSink { virtual HRESULT SetPrimitiveBlend1(UINT v) = 0; };
struct ID2D1CommandList : ID2D1Image {
    virtual HRESULT Stream(ID2D1CommandSink *sink) = 0;
    virtual HRESULT Close() = 0;
};
struct ID2D1GdiMetafileSink : IUnknown { virtual HRESULT ProcessRecord(DWORD kind, const void *data, DWORD size) = 0; };
struct ID2D1GdiMetafile : ID2D1Resource {
    virtual HRESULT Stream(ID2D1GdiMetafileSink *sink) = 0;
    virtual HRESULT GetBounds(D2D_RECT *out) = 0;
};
struct ID2D1PrintControl : IUnknown {
    virtual HRESULT AddPage(ID2D1CommandList *list, D2D_SIZE_F size, IStream *ticket, uint64_t *a, uint64_t *b) = 0;
    virtual HRESULT Close() = 0;
};
struct ID2D1Multithread : IUnknown {
    virtual BOOL GetMultithreadProtected() = 0;
    virtual void Enter() = 0;
    virtual void Leave() = 0;
};
struct ID2D1Device : ID2D1Resource {
    virtual HRESULT CreateDeviceContext(UINT options, ID2D1DeviceContext **out) = 0;
    virtual HRESULT CreatePrintControl(IWICImagingFactory *wic, IUnknown *target, const void *how, ID2D1PrintControl **out) = 0;
    virtual void SetMaximumTextureMemory(uint64_t v) = 0;
    virtual uint64_t GetMaximumTextureMemory() = 0;
    virtual void ClearResources(UINT milliseconds) = 0;
};
struct ID2D1Device1 : ID2D1Device {
    virtual UINT GetRenderingPriority() = 0;
    virtual void SetRenderingPriority(UINT v) = 0;
    virtual HRESULT CreateDeviceContext_1(UINT options, ID2D1DeviceContext1 **out) = 0;
};
struct ID2D1Device2 : ID2D1Device1 {
    virtual HRESULT CreateDeviceContext_2(UINT options, ID2D1DeviceContext2 **out) = 0;
    virtual void FlushDeviceContexts(ID2D1Bitmap *b) = 0;
    virtual HRESULT GetDxgiDevice(mbi::out<IUnknown *> out) = 0;          // an IDXGIDevice, as above
};
struct ID2D1Device3 : ID2D1Device2 { virtual HRESULT CreateDeviceContext_3(UINT options, ID2D1DeviceContext3 **out) = 0; };
struct ID2D1Device4 : ID2D1Device3 {
    virtual HRESULT CreateDeviceContext_4(UINT options, ID2D1DeviceContext4 **out) = 0;
    virtual void SetMaximumColorGlyphCacheMemory(uint64_t v) = 0;
    virtual uint64_t GetMaximumColorGlyphCacheMemory() = 0;
};
struct ID2D1Factory : IUnknown {
    virtual HRESULT ReloadSystemMetrics() = 0;
    virtual void GetDesktopDpi(float *x, float *y) = 0;
    virtual HRESULT CreateRectangleGeometry(const D2D_RECT *r, ID2D1RectangleGeometry **out) = 0;
    virtual HRESULT CreateRoundedRectangleGeometry(const D2D_ROUNDED_RECT *r, ID2D1RoundedRectangleGeometry **out) = 0;
    virtual HRESULT CreateEllipseGeometry(const D2D_ELLIPSE *e, ID2D1EllipseGeometry **out) = 0;
    virtual HRESULT CreateGeometryGroup(UINT mode, mbi::in<ID2D1Geometry *, mbi::times(3)> list, UINT count, ID2D1GeometryGroup **out) = 0;
    virtual HRESULT CreateTransformedGeometry(ID2D1Geometry *g, const D2D_MATRIX *by, ID2D1TransformedGeometry **out) = 0;
    virtual HRESULT CreatePathGeometry(ID2D1PathGeometry **out) = 0;
    virtual HRESULT CreateStrokeStyle(const D2D_STROKE_STYLE_PROPERTIES *how, const float *dashes, UINT count, ID2D1StrokeStyle **out) = 0;
    virtual HRESULT CreateDrawingStateBlock(const D2D_DRAWING_STATE *d, IDWriteRenderingParams *p, ID2D1DrawingStateBlock **out) = 0;
    virtual HRESULT CreateWicBitmapRenderTarget(IWICBitmap *b, const D2D_RENDER_TARGET_PROPERTIES *how, ID2D1RenderTarget **out) = 0;
    virtual HRESULT CreateHwndRenderTarget(const D2D_RENDER_TARGET_PROPERTIES *how, const D2D_HWND_PROPERTIES *window, ID2D1HwndRenderTarget **out) = 0;
    virtual HRESULT CreateDxgiSurfaceRenderTarget(IDXGISurface *surface, const D2D_RENDER_TARGET_PROPERTIES *how, ID2D1RenderTarget **out) = 0;
    virtual HRESULT CreateDCRenderTarget(const D2D_RENDER_TARGET_PROPERTIES *how, ID2D1DCRenderTarget **out) = 0;
};
struct ID2D1Factory1 : ID2D1Factory {
    virtual HRESULT CreateDevice(IDXGIDevice *d, ID2D1Device **out) = 0;
    virtual HRESULT CreateStrokeStyle_1(const D2D_STROKE_STYLE_PROPERTIES1 *how, const float *dashes, UINT count, ID2D1StrokeStyle1 **out) = 0;
    virtual HRESULT CreatePathGeometry_1(ID2D1PathGeometry1 **out) = 0;
    virtual HRESULT CreateDrawingStateBlock_1(const D2D_DRAWING_STATE1 *d, IDWriteRenderingParams *p, ID2D1DrawingStateBlock1 **out) = 0;
    virtual HRESULT CreateGdiMetafile(IStream *s, ID2D1GdiMetafile **out) = 0;
    virtual HRESULT RegisterEffectFromStream(const GUID &id, IStream *xml, const void *bindings, UINT count, const void *make) = 0;
    virtual HRESULT RegisterEffectFromString(const GUID &id, const WCHAR *xml, const void *bindings, UINT count, const void *make) = 0;
    virtual HRESULT UnregisterEffect(const GUID &id) = 0;
    virtual HRESULT GetRegisteredEffects(GUID *to, UINT room, UINT *given, UINT *there) = 0;
    virtual HRESULT GetEffectProperties(const GUID &id, ID2D1Properties **out) = 0;
};
struct ID2D1Factory2 : ID2D1Factory1 { virtual HRESULT CreateDevice_1(IDXGIDevice *d, ID2D1Device1 **out) = 0; };
struct ID2D1Factory3 : ID2D1Factory2 { virtual HRESULT CreateDevice_2(IDXGIDevice *d, ID2D1Device2 **out) = 0; };
struct ID2D1Factory4 : ID2D1Factory3 { virtual HRESULT CreateDevice_3(IDXGIDevice *d, ID2D1Device3 **out) = 0; };
struct ID2D1Factory5 : ID2D1Factory4 { virtual HRESULT CreateDevice_4(IDXGIDevice *d, ID2D1Device4 **out) = 0; };

MBI_INTERFACE(ID2D1Resource, IUnknown, "2CD90691-12E2-11DC-9FED-001143A055F9", GetFactory)
MBI_INTERFACE(ID2D1Image, ID2D1Resource, "65019F75-8DA2-497C-B32C-DFA34E48EDE6")
MBI_INTERFACE(ID2D1Bitmap, ID2D1Image, "A2296057-EA42-4099-983B-539FB6505426", GetSize, GetPixelSize, GetPixelFormat, GetDpi, CopyFromBitmap, CopyFromRenderTarget, CopyFromMemory)
MBI_INTERFACE(ID2D1Bitmap1, ID2D1Bitmap, "A898A84C-3873-4588-B08B-EBBF978DF041", GetColorContext, GetOptions, GetSurface, Map, Unmap)
MBI_INTERFACE(ID2D1GradientStopCollection, ID2D1Resource, "2CD906A7-12E2-11DC-9FED-001143A055F9", GetGradientStopCount, GetGradientStops, GetColorInterpolationGamma, GetExtendMode)
MBI_INTERFACE(ID2D1GradientStopCollection1, ID2D1GradientStopCollection, "AE1572F4-5DD0-4777-998B-9279472AE63B", GetGradientStops1, GetPreInterpolationSpace, GetPostInterpolationSpace, GetBufferPrecision, GetColorInterpolationMode)
MBI_INTERFACE(ID2D1Brush, ID2D1Resource, "2CD906A8-12E2-11DC-9FED-001143A055F9", SetOpacity, SetTransform, GetOpacity, GetTransform)
MBI_INTERFACE(ID2D1BitmapBrush, ID2D1Brush, "2CD906AA-12E2-11DC-9FED-001143A055F9", SetExtendModeX, SetExtendModeY, SetInterpolationMode, SetBitmap, GetExtendModeX, GetExtendModeY, GetInterpolationMode, GetBitmap)
MBI_INTERFACE(ID2D1BitmapBrush1, ID2D1BitmapBrush, "41343A53-E41A-49A2-91CD-21793BBB62E5", SetInterpolationMode1, GetInterpolationMode1)
MBI_INTERFACE(ID2D1ImageBrush, ID2D1Brush, "FE9E984D-3F95-407C-B5DB-CB94D4E8F87C", SetImage, SetExtendModeX, SetExtendModeY, SetInterpolationMode, SetSourceRectangle, GetImage, GetExtendModeX, GetExtendModeY, GetInterpolationMode, GetSourceRectangle)
MBI_INTERFACE(ID2D1SolidColorBrush, ID2D1Brush, "2CD906A9-12E2-11DC-9FED-001143A055F9", SetColor, GetColor)
MBI_INTERFACE(ID2D1LinearGradientBrush, ID2D1Brush, "2CD906AB-12E2-11DC-9FED-001143A055F9", SetStartPoint, SetEndPoint, GetStartPoint, GetEndPoint, GetGradientStopCollection)
MBI_INTERFACE(ID2D1RadialGradientBrush, ID2D1Brush, "2CD906AC-12E2-11DC-9FED-001143A055F9", SetCenter, SetGradientOriginOffset, SetRadiusX, SetRadiusY, GetCenter, GetGradientOriginOffset, GetRadiusX, GetRadiusY, GetGradientStopCollection)
MBI_INTERFACE(ID2D1StrokeStyle, ID2D1Resource, "2CD9069D-12E2-11DC-9FED-001143A055F9", GetStartCap, GetEndCap, GetDashCap, GetMiterLimit, GetLineJoin, GetDashOffset, GetDashStyle, GetDashesCount, GetDashes)
MBI_INTERFACE(ID2D1StrokeStyle1, ID2D1StrokeStyle, "10A72A66-E91C-43F4-993F-DDF4B82B0B4A", GetStrokeTransformType)
MBI_INTERFACE(ID2D1Geometry, ID2D1Resource, "2CD906A1-12E2-11DC-9FED-001143A055F9", GetBounds, GetWidenedBounds, StrokeContainsPoint, FillContainsPoint, CompareWithGeometry, Simplify, Tessellate, CombineWithGeometry, Outline, ComputeArea, ComputeLength, ComputePointAtLength, Widen)
MBI_INTERFACE(ID2D1RectangleGeometry, ID2D1Geometry, "2CD906A2-12E2-11DC-9FED-001143A055F9", GetRect)
MBI_INTERFACE(ID2D1RoundedRectangleGeometry, ID2D1Geometry, "2CD906A3-12E2-11DC-9FED-001143A055F9", GetRoundedRect)
MBI_INTERFACE(ID2D1EllipseGeometry, ID2D1Geometry, "2CD906A4-12E2-11DC-9FED-001143A055F9", GetEllipse)
MBI_INTERFACE(ID2D1GeometryGroup, ID2D1Geometry, "2CD906A6-12E2-11DC-9FED-001143A055F9", GetFillMode, GetSourceGeometryCount, GetSourceGeometries)
MBI_INTERFACE(ID2D1TransformedGeometry, ID2D1Geometry, "2CD906BB-12E2-11DC-9FED-001143A055F9", GetSourceGeometry, GetTransform)
MBI_INTERFACE(ID2D1GeometrySink, ID2D1SimplifiedGeometrySink, "2CD9069F-12E2-11DC-9FED-001143A055F9", AddLine, AddBezier, AddQuadraticBezier, AddQuadraticBeziers, AddArc)
MBI_INTERFACE(ID2D1TessellationSink, IUnknown, "2CD906C1-12E2-11DC-9FED-001143A055F9", AddTriangles, Close)
MBI_INTERFACE(ID2D1PathGeometry, ID2D1Geometry, "2CD906A5-12E2-11DC-9FED-001143A055F9", Open, Stream, GetSegmentCount, GetFigureCount)
MBI_INTERFACE(ID2D1PathGeometry1, ID2D1PathGeometry, "62BAA2D2-AB54-41B7-B872-787E0106A421", ComputePointAndSegmentAtLength)
MBI_INTERFACE(ID2D1Mesh, ID2D1Resource, "2CD906C2-12E2-11DC-9FED-001143A055F9", Open)
MBI_INTERFACE(ID2D1Layer, ID2D1Resource, "2CD9069B-12E2-11DC-9FED-001143A055F9", GetSize)
MBI_INTERFACE(ID2D1DrawingStateBlock, ID2D1Resource, "28506E39-EBF6-46A1-BB47-FD85565AB957", GetDescription, SetDescription, SetTextRenderingParams, GetTextRenderingParams)
MBI_INTERFACE(ID2D1DrawingStateBlock1, ID2D1DrawingStateBlock, "689F1F85-C72E-4E33-8F19-85754EFD5ACE", GetDescription_1, SetDescription_1)
MBI_INTERFACE(ID2D1RenderTarget, ID2D1Resource, "2CD90694-12E2-11DC-9FED-001143A055F9", CreateBitmap, CreateBitmapFromWicBitmap, CreateSharedBitmap, CreateBitmapBrush, CreateSolidColorBrush, CreateGradientStopCollection, CreateLinearGradientBrush, CreateRadialGradientBrush, CreateCompatibleRenderTarget, CreateLayer, CreateMesh, DrawLine, DrawRectangle, FillRectangle, DrawRoundedRectangle, FillRoundedRectangle, DrawEllipse, FillEllipse, DrawGeometry, FillGeometry, FillMesh, FillOpacityMask, DrawBitmap, DrawText, DrawTextLayout, DrawGlyphRun, SetTransform, GetTransform, SetAntialiasMode, GetAntialiasMode, SetTextAntialiasMode, GetTextAntialiasMode, SetTextRenderingParams, GetTextRenderingParams, SetTags, GetTags, PushLayer, PopLayer, Flush, SaveDrawingState, RestoreDrawingState, PushAxisAlignedClip, PopAxisAlignedClip, Clear, BeginDraw, EndDraw, GetPixelFormat, SetDpi, GetDpi, GetSize, GetPixelSize, GetMaximumBitmapSize, IsSupported)
MBI_INTERFACE(ID2D1BitmapRenderTarget, ID2D1RenderTarget, "2CD90695-12E2-11DC-9FED-001143A055F9", GetBitmap)
MBI_INTERFACE(ID2D1HwndRenderTarget, ID2D1RenderTarget, "2CD90698-12E2-11DC-9FED-001143A055F9", CheckWindowState, Resize, GetHwnd)
MBI_INTERFACE(ID2D1GdiInteropRenderTarget, IUnknown, "E0DB51C3-6F77-4BAE-B3D5-E47509B35838", GetDC, ReleaseDC)
MBI_INTERFACE(ID2D1DCRenderTarget, ID2D1RenderTarget, "1C51BC64-DE61-46FD-9899-63A5D8F03950", BindDC)
MBI_INTERFACE(ID2D1DeviceContext, ID2D1RenderTarget, "E8F7FE7A-191C-466D-AD95-975678BDA998", CreateBitmap_1, CreateBitmapFromWicBitmap_1, CreateColorContext, CreateColorContextFromFilename, CreateColorContextFromWicColorContext, CreateBitmapFromDxgiSurface, CreateEffect, CreateGradientStopCollection_1, CreateImageBrush, CreateBitmapBrush_1, CreateCommandList, IsDxgiFormatSupported, IsBufferPrecisionSupported, GetImageLocalBounds, GetImageWorldBounds, GetGlyphRunWorldBounds, GetDevice, SetTarget, GetTarget, SetRenderingControls, GetRenderingControls, SetPrimitiveBlend, GetPrimitiveBlend, SetUnitMode, GetUnitMode, DrawGlyphRun_1, DrawImage, DrawGdiMetafile, DrawBitmap_1, PushLayer_1, InvalidateEffectInputRectangle, GetEffectInvalidRectangleCount, GetEffectInvalidRectangles, GetEffectRequiredInputRectangles, FillOpacityMask_1)
MBI_INTERFACE(ID2D1GeometryRealization, ID2D1Resource, "A16907D7-BC02-4801-99E8-8CF7F485F774")
MBI_INTERFACE(ID2D1DeviceContext1, ID2D1DeviceContext, "D37F57E4-6908-459F-A199-E72F24F79987", CreateFilledGeometryRealization, CreateStrokedGeometryRealization, DrawGeometryRealization)
MBI_INTERFACE(ID2D1InkStyle, ID2D1Resource, "BAE8B344-23FC-4071-8CB5-D05D6F073848", SetNibTransform, GetNibTransform, SetNibShape, GetNibShape)
MBI_INTERFACE(ID2D1Ink, ID2D1Resource, "B499923B-7029-478F-A8B3-432C7C5F5312", SetStartPoint, GetStartPoint, AddSegments, RemoveSegmentsAtEnd, SetSegments, SetSegmentAtEnd, GetSegmentCount, GetSegments, StreamAsGeometry, GetBounds)
MBI_INTERFACE(ID2D1GradientMesh, ID2D1Resource, "F292E401-C050-4CDE-83D7-04962D3B23C2", GetPatchCount, GetPatches)
MBI_INTERFACE(ID2D1ImageSource, ID2D1Image, "C9B664E5-74A1-4378-9AC2-EEFC37A3F4D8", OfferResources, TryReclaimResources)
MBI_INTERFACE(ID2D1ImageSourceFromWic, ID2D1ImageSource, "77395441-1C8F-4555-8683-F50DAB0FE792", EnsureCached, TrimCache, GetSource)
MBI_INTERFACE(ID2D1TransformedImageSource, ID2D1Image, "7F1F79E5-2796-416C-8F55-700F911445E5", GetSource, GetProperties)
MBI_INTERFACE(ID2D1LookupTable3D, ID2D1Resource, "53DD9855-A3B0-4D5B-82E1-26E25C5E5797")
MBI_INTERFACE(ID2D1DeviceContext2, ID2D1DeviceContext1, "394EA6A3-0C34-4321-950B-6CA20F0BE6C7", CreateInk, CreateInkStyle, CreateGradientMesh, CreateImageSourceFromWic, CreateLookupTable3D, CreateImageSourceFromDxgi, GetGradientMeshWorldBounds, DrawInk, DrawGradientMesh, DrawGdiMetafile_1, CreateTransformedImageSource)
MBI_INTERFACE(ID2D1SpriteBatch, ID2D1Resource, "4DC583BF-3A10-438A-8722-E9765224F1F1", AddSprites, SetSprites, GetSprites, GetSpriteCount, Clear)
MBI_INTERFACE(ID2D1DeviceContext3, ID2D1DeviceContext2, "235A7496-8351-414C-BCD4-6672AB2D8E00", CreateSpriteBatch, DrawSpriteBatch)
MBI_INTERFACE(ID2D1SvgGlyphStyle, ID2D1Resource, "AF671749-D241-4DB8-8E41-DCC2E5C1A438", SetFill, GetFill, SetStroke, GetStrokeDashesCount, GetStroke)
MBI_INTERFACE(ID2D1DeviceContext4, ID2D1DeviceContext3, "8C427831-3D90-4476-B647-C4FAE349E4DB", CreateSvgGlyphStyle, DrawText_1, DrawTextLayout_1, DrawColorBitmapGlyphRun, DrawSvgGlyphRun, GetColorBitmapGlyphImage, GetSvgGlyphImage)
MBI_INTERFACE(ID2D1ColorContext, ID2D1Resource, "1C4820BB-5771-4518-A581-2FE4DD0EC657", GetColorSpace, GetProfileSize, GetProfile)
MBI_INTERFACE(ID2D1Properties, IUnknown, "483473D7-CD46-4F9D-9D3A-3112AA80159D", GetPropertyCount, GetPropertyName, GetPropertyNameLength, GetType, GetPropertyIndex, SetValueByName, SetValue, GetValueByName, GetValue, GetValueSize, GetSubProperties)
MBI_INTERFACE(ID2D1Effect, ID2D1Properties, "28211A43-7D89-476F-8181-2D6159B220AD", SetInput, SetInputCount, GetInput, GetInputCount, GetOutput)
MBI_INTERFACE(ID2D1CommandSink, IUnknown, "54D7898A-A061-40A7-BEC7-E465BCBA2C4F", BeginDraw, EndDraw, SetAntialiasMode, SetTags, SetTextAntialiasMode, SetTextRenderingParams, SetTransform, SetPrimitiveBlend, SetUnitMode, Clear, DrawGlyphRun, DrawLine, DrawGeometry, DrawRectangle, DrawBitmap, DrawImage, DrawGdiMetafile, FillMesh, FillOpacityMask, FillGeometry, FillRectangle, PushAxisAlignedClip, PushLayer, PopAxisAlignedClip, PopLayer)
MBI_INTERFACE(ID2D1CommandSink1, ID2D1CommandSink, "9EB767FD-4269-4467-B8C2-EB30CB305743", SetPrimitiveBlend1)
MBI_INTERFACE(ID2D1CommandList, ID2D1Image, "B4F34A19-2383-4D76-94F6-EC343657C3DC", Stream, Close)
MBI_INTERFACE(ID2D1GdiMetafileSink, IUnknown, "82237326-8111-4F7C-BCF4-B5C1175564FE", ProcessRecord)
MBI_INTERFACE(ID2D1GdiMetafile, ID2D1Resource, "2F543DC3-CFC1-4211-864F-CFD91C6F3395", Stream, GetBounds)
MBI_INTERFACE(ID2D1PrintControl, IUnknown, "2C1D867D-C290-41C8-AE7E-34A98702E9A5", AddPage, Close)
MBI_INTERFACE(ID2D1Multithread, IUnknown, "31E6E7BC-E0FF-4D46-8C64-A0A8C41C15D3", GetMultithreadProtected, Enter, Leave)
MBI_INTERFACE(ID2D1Device, ID2D1Resource, "47DD575D-AC05-4CDD-8049-9B02CD16F44C", CreateDeviceContext, CreatePrintControl, SetMaximumTextureMemory, GetMaximumTextureMemory, ClearResources)
MBI_INTERFACE(ID2D1Device1, ID2D1Device, "D21768E1-23A4-4823-A14B-7C3EBA85D658", GetRenderingPriority, SetRenderingPriority, CreateDeviceContext_1)
MBI_INTERFACE(ID2D1Device2, ID2D1Device1, "A44472E1-8DFB-4E60-8492-6E2861C9CA8B", CreateDeviceContext_2, FlushDeviceContexts, GetDxgiDevice)
MBI_INTERFACE(ID2D1Device3, ID2D1Device2, "852F2087-802C-4037-AB60-FF2E7EE6FC01", CreateDeviceContext_3)
MBI_INTERFACE(ID2D1Device4, ID2D1Device3, "D7BDB159-5683-4A46-BC9C-72DC720B858B", CreateDeviceContext_4, SetMaximumColorGlyphCacheMemory, GetMaximumColorGlyphCacheMemory)
MBI_INTERFACE(ID2D1Factory, IUnknown, "06152247-6F50-465A-9245-118BFD3B6007", ReloadSystemMetrics, GetDesktopDpi, CreateRectangleGeometry, CreateRoundedRectangleGeometry, CreateEllipseGeometry, CreateGeometryGroup, CreateTransformedGeometry, CreatePathGeometry, CreateStrokeStyle, CreateDrawingStateBlock, CreateWicBitmapRenderTarget, CreateHwndRenderTarget, CreateDxgiSurfaceRenderTarget, CreateDCRenderTarget)
MBI_INTERFACE(ID2D1Factory1, ID2D1Factory, "BB12D362-DAEE-4B9A-AA1D-14BA401CFA1F", CreateDevice, CreateStrokeStyle_1, CreatePathGeometry_1, CreateDrawingStateBlock_1, CreateGdiMetafile, RegisterEffectFromStream, RegisterEffectFromString, UnregisterEffect, GetRegisteredEffects, GetEffectProperties)
MBI_INTERFACE(ID2D1Factory2, ID2D1Factory1, "94F81A73-9212-4376-9C58-B16A3A0D3992", CreateDevice_1)
MBI_INTERFACE(ID2D1Factory3, ID2D1Factory2, "0869759F-4F00-413F-B03E-2BDA45404D0F", CreateDevice_2)
MBI_INTERFACE(ID2D1Factory4, ID2D1Factory3, "BD4EC2D2-0662-4BEE-BA8E-6F29F032E096", CreateDevice_3)
MBI_INTERFACE(ID2D1Factory5, ID2D1Factory4, "C4349994-838E-4B0F-8CAB-44997D9EEACC", CreateDevice_4)
