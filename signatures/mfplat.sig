# mfplat.dll: Media Foundation's platform: attributes, media types, samples, buffers, events, and the DXGI device manager.
dll mfplat.dll 0x18AC00000

module mfattributes mfapi
MFCreateAttributes i32(ptr,u32) implemented
MFCreateMediaType i32(ptr) implemented
MFInitMediaTypeFromWaveFormatEx i32(ptr,ptr,u32) implemented
MFCreateWaveFormatExFromMFMediaType i32(ptr,ptr,ptr,u32) implemented

module mfobjects mfapi
MFStartup i32(u32,u32) implemented
MFShutdown i32() implemented
MFGetSystemTime i64() implemented
MFFrameRateToAverageTimePerFrame i32(u32,u32,ptr) implemented
MFCreateMemoryBuffer i32(u32,ptr) implemented
MFCreateAlignedMemoryBuffer i32(u32,u32,ptr) implemented
MFCreateMediaBufferWrapper i32(ptr,u32,u32,ptr) implemented
MFCreateSample i32(ptr) implemented
MFCreateMediaEvent i32(u32,ptr,i32,ptr,ptr) implemented
MFCreateEventQueue i32(ptr) implemented

module mfobjects mfidl
MFCreateStreamDescriptor i32(u32,u32,ptr,ptr) implemented
MFCreatePresentationDescriptor i32(u32,ptr,ptr) implemented

module mfdevice mfapi
MFCreateDXGIDeviceManager i32(ptr,ptr) implemented
MFLockDXGIDeviceManager i32(ptr,ptr) implemented
MFUnlockDXGIDeviceManager i32() implemented
MFCreateDXGISurfaceBuffer i32(ptr,ptr,u32,bool,ptr) implemented

# The methods of Mast's own objects.
# What the media bridge has: byte streams, the source resolver, queues of work, transforms and arithmetic with pictures.
MFAddPeriodicCallback = mfcore.MFAddPeriodicCallback
MFAllocateSerialWorkQueue = mfcore.MFAllocateSerialWorkQueue
MFAllocateWorkQueue = mfcore.MFAllocateWorkQueue
MFAllocateWorkQueueEx = mfcore.MFAllocateWorkQueueEx
MFAverageTimePerFrameToFrameRate = mfcore.MFAverageTimePerFrameToFrameRate
MFBeginRegisterWorkQueueWithMMCSS = mfcore.MFBeginRegisterWorkQueueWithMMCSS
MFBeginUnregisterWorkQueueWithMMCSS = mfcore.MFBeginUnregisterWorkQueueWithMMCSS
MFCalculateImageSize = mfcore.MFCalculateImageSize
MFCancelWorkItem = mfcore.MFCancelWorkItem
MFCopyImage = mfcore.MFCopyImage
MFCreate2DMediaBuffer = mfcore.MFCreate2DMediaBuffer
MFCreateAMMediaTypeFromMFMediaType = mfcore.MFCreateAMMediaTypeFromMFMediaType
MFCreateAsyncResult = mfcore.MFCreateAsyncResult
MFCreateAudioMediaType = mfcore.MFCreateAudioMediaType
MFCreateCollection = mfcore.MFCreateCollection
MFCreateFile = mfcore.MFCreateFile
MFCreateMFByteStreamOnStream = mfcore.MFCreateMFByteStreamOnStream
MFCreateMFByteStreamOnStreamEx = mfcore.MFCreateMFByteStreamOnStreamEx
MFCreateMediaBufferFromMediaType = mfcore.MFCreateMediaBufferFromMediaType
MFCreateSourceResolver = mfcore.MFCreateSourceResolver
MFCreateSystemTimeSource = mfcore.MFCreateSystemTimeSource
MFCreateVideoMediaTypeFromBitMapInfoHeader = mfcore.MFCreateVideoMediaTypeFromBitMapInfoHeader
MFCreateVideoMediaTypeFromBitMapInfoHeaderEx = mfcore.MFCreateVideoMediaTypeFromBitMapInfoHeaderEx
MFCreateVideoMediaTypeFromSubtype = mfcore.MFCreateVideoMediaTypeFromSubtype
MFDeserializeAttributesFromStream = mfcore.MFDeserializeAttributesFromStream
MFEndRegisterWorkQueueWithMMCSS = mfcore.MFEndRegisterWorkQueueWithMMCSS
MFEndUnregisterWorkQueueWithMMCSS = mfcore.MFEndUnregisterWorkQueueWithMMCSS
MFGetPlaneSize = mfcore.MFGetPlaneSize
MFGetStrideForBitmapInfoHeader = mfcore.MFGetStrideForBitmapInfoHeader
MFGetTimerPeriodicity = mfcore.MFGetTimerPeriodicity
MFHeapAlloc = mfcore.MFHeapAlloc
MFHeapFree = mfcore.MFHeapFree
MFInitAMMediaTypeFromMFMediaType = mfcore.MFInitAMMediaTypeFromMFMediaType
MFInitMediaTypeFromVideoInfoHeader = mfcore.MFInitMediaTypeFromVideoInfoHeader
MFInitMediaTypeFromVideoInfoHeader2 = mfcore.MFInitMediaTypeFromVideoInfoHeader2
MFInvokeCallback = mfcore.MFInvokeCallback
MFLockPlatform = mfcore.MFLockPlatform
MFLockSharedWorkQueue = mfcore.MFLockSharedWorkQueue
MFLockWorkQueue = mfcore.MFLockWorkQueue
MFPutWaitingWorkItem = mfcore.MFPutWaitingWorkItem
MFPutWorkItem = mfcore.MFPutWorkItem
MFPutWorkItem2 = mfcore.MFPutWorkItem2
MFPutWorkItemEx = mfcore.MFPutWorkItemEx
MFPutWorkItemEx2 = mfcore.MFPutWorkItemEx2
MFRemovePeriodicCallback = mfcore.MFRemovePeriodicCallback
MFScheduleWorkItem = mfcore.MFScheduleWorkItem
MFScheduleWorkItemEx = mfcore.MFScheduleWorkItemEx
MFSerializeAttributesToStream = mfcore.MFSerializeAttributesToStream
MFTEnum = mfcore.MFTEnum
MFTEnumEx = mfcore.MFTEnumEx
MFTGetInfo = mfcore.MFTGetInfo
MFTRegister = mfcore.MFTRegister
MFTRegisterLocal = mfcore.MFTRegisterLocal
MFTRegisterLocalByCLSID = mfcore.MFTRegisterLocalByCLSID
MFTUnregister = mfcore.MFTUnregister
MFTUnregisterLocal = mfcore.MFTUnregisterLocal
MFTUnregisterLocalByCLSID = mfcore.MFTUnregisterLocalByCLSID
MFUnlockPlatform = mfcore.MFUnlockPlatform
MFUnlockWorkQueue = mfcore.MFUnlockWorkQueue

module mfattributes mfobjects
MastMf_GetItem i32(ptr,ptr,ptr) implemented -
MastMf_GetItemType i32(ptr,ptr,ptr) implemented -
MastMf_CompareItem i32(ptr,ptr,ptr,ptr) implemented -
MastMf_Compare i32(ptr,ptr,u32,ptr) implemented -
MastMf_GetUINT32 i32(ptr,ptr,ptr) implemented -
MastMf_GetUINT64 i32(ptr,ptr,ptr) implemented -
MastMf_GetDouble i32(ptr,ptr,ptr) implemented -
MastMf_GetGUID i32(ptr,ptr,ptr) implemented -
MastMf_GetStringLength i32(ptr,ptr,ptr) implemented -
MastMf_GetString i32(ptr,ptr,ptr,u32,ptr) implemented -
MastMf_GetAllocatedString i32(ptr,ptr,ptr,ptr) implemented -
MastMf_GetAllocatedBlob i32(ptr,ptr,ptr,ptr) implemented -
MastMf_GetBlobSize i32(ptr,ptr,ptr) implemented -
MastMf_GetBlob i32(ptr,ptr,ptr,u32,ptr) implemented -
MastMf_GetUnknown i32(ptr,ptr,ptr,ptr) implemented -
MastMf_SetItem i32(ptr,ptr,ptr) implemented -
MastMf_DeleteItem i32(ptr,ptr) implemented -
MastMf_DeleteAllItems i32(ptr) implemented -
MastMf_SetUINT32 i32(ptr,ptr,u32) implemented -
MastMf_SetUINT64 i32(ptr,ptr,u64) implemented -
MastMf_SetDouble i32(ptr,ptr,f64) implemented -
MastMf_SetGUID i32(ptr,ptr,ptr) implemented -
MastMf_SetString i32(ptr,ptr,ptr) implemented -
MastMf_SetBlob i32(ptr,ptr,ptr,u32) implemented -
MastMf_SetUnknown i32(ptr,ptr,ptr) implemented -
MastMf_LockStore i32(ptr) partial -
MastMf_UnlockStore i32(ptr) implemented -
MastMf_GetCount i32(ptr,ptr) implemented -
MastMf_GetItemByIndex i32(ptr,u32,ptr,ptr) implemented -
MastMf_CopyAllItems i32(ptr,ptr) implemented -
MastMfType_GetMajorType i32(ptr,ptr) implemented -
MastMfType_IsCompressedFormat i32(ptr,ptr) implemented -
MastMfType_IsEqual i32(ptr,ptr,ptr) implemented -
MastMfType_GetRepresentation i32(ptr,ptr,ptr) partial -
MastMfType_FreeRepresentation i32(ptr,ptr,ptr) implemented -

module mfobjects mfobjects
MastMfBuffer_Lock i32(ptr,ptr,ptr,ptr) implemented -
MastMfBuffer_Unlock i32(ptr) implemented -
MastMfBuffer_GetCurrentLength i32(ptr,ptr) implemented -
MastMfBuffer_SetCurrentLength i32(ptr,u32) implemented -
MastMfBuffer_GetMaxLength i32(ptr,ptr) implemented -
MastMfSample_GetSampleFlags i32(ptr,ptr) implemented -
MastMfSample_SetSampleFlags i32(ptr,u32) implemented -
MastMfSample_GetSampleTime i32(ptr,ptr) implemented -
MastMfSample_SetSampleTime i32(ptr,i64) implemented -
MastMfSample_GetSampleDuration i32(ptr,ptr) implemented -
MastMfSample_SetSampleDuration i32(ptr,i64) implemented -
MastMfSample_GetBufferCount i32(ptr,ptr) implemented -
MastMfSample_GetBufferByIndex i32(ptr,u32,ptr) implemented -
MastMfSample_ConvertToContiguousBuffer i32(ptr,ptr) implemented -
MastMfSample_AddBuffer i32(ptr,ptr) implemented -
MastMfSample_RemoveBufferByIndex i32(ptr,u32) implemented -
MastMfSample_RemoveAllBuffers i32(ptr) implemented -
MastMfSample_GetTotalLength i32(ptr,ptr) implemented -
MastMfSample_CopyToBuffer i32(ptr,ptr) implemented -
MastMfEvent_GetType i32(ptr,ptr) implemented -
MastMfEvent_GetExtendedType i32(ptr,ptr) implemented -
MastMfEvent_GetStatus i32(ptr,ptr) implemented -
MastMfEvent_GetValue i32(ptr,ptr) implemented -
MastMfResult_GetState i32(ptr,ptr) implemented -
MastMfResult_GetStatus i32(ptr) implemented -
MastMfResult_SetStatus i32(ptr,i32) implemented -
MastMfResult_GetObject i32(ptr,ptr) implemented -
MastMfResult_GetStateNoAddRef ptr(ptr) implemented -
MastMf_Deliver u32(ptr,ptr) implemented -
MastMfQueue_GetEvent i32(ptr,u32,ptr) implemented -
MastMfQueue_BeginGetEvent i32(ptr,ptr,ptr) implemented -
MastMfQueue_EndGetEvent i32(ptr,ptr,ptr) implemented -
MastMfQueue_QueueEvent i32(ptr,ptr) implemented -
MastMfQueue_QueueEventParamVar i32(ptr,u32,ptr,i32,ptr) implemented -
MastMfQueue_QueueEventParamUnk i32(ptr,u32,ptr,i32,ptr) implemented -
MastMfQueue_Shutdown i32(ptr) implemented -
MastMfTypes_IsMediaTypeSupported i32(ptr,ptr,ptr) implemented -
MastMfTypes_GetMediaTypeCount i32(ptr,ptr) implemented -
MastMfTypes_GetMediaTypeByIndex i32(ptr,u32,ptr) implemented -
MastMfTypes_SetCurrentMediaType i32(ptr,ptr) implemented -
MastMfTypes_GetCurrentMediaType i32(ptr,ptr) implemented -
MastMfTypes_GetMajorType i32(ptr,ptr) implemented -
MastMfStream_GetStreamIdentifier i32(ptr,ptr) implemented -
MastMfStream_GetMediaTypeHandler i32(ptr,ptr) implemented -
MastMfPresentation_GetStreamDescriptorCount i32(ptr,ptr) implemented -
MastMfPresentation_GetStreamDescriptorByIndex i32(ptr,u32,ptr,ptr) implemented -
MastMfPresentation_SelectStream i32(ptr,u32) implemented -
MastMfPresentation_DeselectStream i32(ptr,u32) implemented -
MastMfPresentation_Clone i32(ptr,ptr) implemented -

module mfdevice mfobjects
MastMfDevice_ResetDevice i32(ptr,ptr,u32) implemented -
MastMfDevice_OpenDeviceHandle i32(ptr,ptr) implemented -
MastMfDevice_CloseDeviceHandle i32(ptr,ptr) implemented -
MastMfDevice_TestDevice i32(ptr,ptr) implemented -
MastMfDevice_LockDevice i32(ptr,ptr,ptr,ptr,bool) implemented -
MastMfDevice_UnlockDevice i32(ptr,ptr,bool) implemented -
MastMfDevice_GetVideoService i32(ptr,ptr,ptr,ptr) implemented -
MastMfSurface_Lock i32(ptr,ptr,ptr,ptr) partial -
MastMfSurface_Unlock i32(ptr) partial -
MastMfSurface_GetCurrentLength i32(ptr,ptr) implemented -
MastMfSurface_SetCurrentLength i32(ptr,u32) implemented -
MastMfSurface_GetMaxLength i32(ptr,ptr) partial -
MastMfSurface_Lock2D i32(ptr,ptr,ptr) partial -
MastMfSurface_Unlock2D i32(ptr) partial -
MastMfSurface_GetScanline0AndPitch i32(ptr,ptr,ptr) partial -
MastMfSurface_IsContiguousFormat i32(ptr,ptr) implemented -
MastMfSurface_GetContiguousLength i32(ptr,ptr) partial -
MastMfSurface_ContiguousCopyTo i32(ptr,ptr,u32) partial -
MastMfSurface_ContiguousCopyFrom i32(ptr,ptr,u32) partial -
MastMfSurface_Lock2DSize i32(ptr,u32,ptr,ptr,ptr,ptr) partial -
MastMfSurface_Copy2DTo i32(ptr,ptr) partial -
MastMfSurface_GetResource i32(ptr,ptr,ptr) implemented -
MastMfSurface_GetSubresourceIndex i32(ptr,ptr) implemented -
MastMfSurface_GetUnknown i32(ptr,ptr,ptr,ptr) implemented -
MastMfSurface_SetUnknown i32(ptr,ptr,ptr) implemented -
same ole32.dll MastObject_QueryInterface MastObject_AddRef MastObject_Release
data MastMfTables 7680
