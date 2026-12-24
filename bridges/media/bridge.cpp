// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// The media bridge's table, see include/mbi.h.
#include "dshow.hpp"
#include "engine.hpp"
#include "media.hpp"

static mbi_status attach(const mbi_host *h) {
    if (h->abi_version != MBI_ABI_VERSION || h->size < sizeof(mbi_host)) return MBI_FAILED;
    host = h;
    return MBI_OK;
}

static HRESULT GetClass(const GUID &id, const GUID &iid, mbi::any out) {
    if (!out) return E_POINTER;
    *out = nullptr;
    static const auto &all = *new std::vector<Class>([] {
        std::vector<Class> v = transform_classes();
        v.push_back({ CLSID_MFReadWriteClassFactory, make_read_write });
        v.push_back({ CLSID_MFMediaEngineClassFactory, make_engine_factory });
        for (auto &c : show_classes()) v.push_back(c);
        for (auto &c : device_classes()) v.push_back(c);
        return v;
    }());
    for (auto &c : all) if (c.id == id) return answer(static_cast<IClassFactory *>(new Factory(c.make)), iid, out);
    return CLASS_E_CLASSNOTAVAILABLE;
}
static HRESULT CanUnload() { return S_FALSE; }

template <class T> static std::vector<T> joined(std::initializer_list<std::vector<T>> parts) {
    std::vector<T> all;
    for (auto &p : parts) all.insert(all.end(), p.begin(), p.end());
    return all;
}
template <class... I> static std::vector<mbi_interface> interfaces_of() { return { mbi::interface<I>... }; }

extern "C" __attribute__((visibility("default"))) const mbi_bridge *mbi_bridge_entry() {
    static const std::vector<mbi_export> server = { MBI_EXPORT(DllGetClassObject, GetClass), MBI_EXPORT(DllCanUnloadNow, CanUnload) };
    static const std::vector<mbi_export> core = joined<mbi_export>({ server, platform_exports, source_exports, transform_exports, session_exports });
    static const std::vector<mbi_export> readwrite = joined<mbi_export>({ server, reader_exports });
    static const std::vector<mbi_export> play = joined<mbi_export>({ server, play_exports });
    static const std::vector<mbi_export> quartz = joined<mbi_export>({ server, show_exports });
    static const std::vector<mbi_module> modules = [] {
        std::vector<mbi_module> v;
        auto add = [&](const char *name, const std::vector<mbi_export> &e) { v.push_back({ name, e.data(), e.size(), "10.0.19041.1" }); };
        add("mfcore.dll", core);
        add("mf.dll", core);
        add("mfreadwrite.dll", readwrite);
        add("mfplay.dll", play);
        add("mfmediaengine.dll", server);
        add("quartz.dll", quartz);
        // The decoders' own DLLs and some of DirectShow's, which have nothing but their classes.
        for (auto name : { "msmpeg2vdec.dll", "msauddecmft.dll", "mp3dmod.dll", "colorcnv.dll", "resampledmo.dll", "msvproc.dll", "hevcdecoder.dll", "mp4sdecd.dll", "mfmjpegdec.dll", "msvp9dec.dll", "qedit.dll", "devenum.dll", "evr.dll" }) add(name, server);
        return v;
    }();
    static const std::vector<mbi_interface> interfaces = interfaces_of<IUnknown, IClassFactory, ISequentialStream, IStream, IMFAttributes, IMFMediaType, IMFVideoMediaType, IMFAudioMediaType, IMFMediaBuffer, IMF2DBuffer, IMF2DBuffer2, IMFDXGIBuffer, IMFSample,
        IMFMediaEvent, IMFMediaEventGenerator, IMFMediaEventQueue, IMFAsyncResult, IMFAsyncCallback, IMFByteStream, IMFCollection, IMFActivate, IMFDXGIDeviceManager, IMFMediaSource, IMFMediaStream, IMFStreamDescriptor, IMFPresentationDescriptor,
        IMFMediaTypeHandler, IMFSourceResolver, IMFTopologyNode, IMFTopology, IMFTopoLoader, IMFMediaSession, IMFMediaSink, IMFStreamSink, IMFClock, IMFPresentationClock, IMFPresentationTimeSource, IMFClockStateSink, IMFGetService, IMFRateControl,
        IMFRateSupport, IMFSimpleAudioVolume, IMFAudioStreamVolume, IMFSampleGrabberSinkCallback, IMFVideoDisplayControl, IMFShutdown, IMFTransform, IMFSourceReader, IMFSourceReaderEx, IMFSourceReaderCallback, IMFReadWriteClassFactory, IWMResamplerProps, IMFMediaEngine, IMFMediaEngineEx, IMFMediaEngineNotify, IMFMediaEngineClassFactory, IMFMediaError, IMFMediaTimeRange, IMFMediaEngineSrcElements,
        IMFPMediaPlayer, IMFPMediaItem, IMFPMediaPlayerCallback,
        IPersist, IMediaFilter, IBaseFilter, IPin, IMemInputPin, IMemAllocator, IMediaSample, IEnumPins, IEnumFilters, IEnumMediaTypes, IFilterGraph, IGraphBuilder, IFilterGraph2, IFileSourceFilter, IReferenceClock, IDispatch, IMediaControl, IMediaEvent,
        IMediaEventEx, IMediaEventSink, IMediaPosition, IMediaSeeking, IBasicAudio, IBasicVideo, IBasicVideo2, IVideoWindow, ISampleGrabber, ISampleGrabberCB, IVMRWindowlessControl, IVMRWindowlessControl9, IVMRFilterConfig, IVMRFilterConfig9, IAMFilterMiscFlags,
        ICreateDevEnum, IEnumMoniker, IPersistStream, IMoniker, IPropertyBag, IFilterMapper2>();
    static const std::vector<mbi_structure> structures = { mbi::structure<PropBlob>, mbi::structure<PropValue>, mbi::structure<STATSTG>, mbi::structure<TransformOutput>, mbi::structure<PlayEvent>, mbi::structure<MediaType>, mbi::structure<PinInfo>, mbi::structure<FilterInfo>, mbi::structure<AllocatorProperties> };
    static const mbi_bridge bridge = { MBI_ABI_VERSION, sizeof(mbi_bridge), "media", "1.0", "AGPL-3.0-only", modules.data(), modules.size(), interfaces.data(), interfaces.size(), attach, nullptr, structures.data(), structures.size() };
    return &bridge;
}
