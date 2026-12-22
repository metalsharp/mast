# ole32.dll: COM's apartments, memory, classes, marshaling, streams and clipboard, and OLE's helpers. MastOleTables
# has the vtables of its objects, 512 bytes for each class of comobj.rt, whose methods are the functions with Mast's
# name.
dll ole32.dll 0x182000000

module ole combaseapi
CoTaskMemAlloc ptr(u64) implemented
CoTaskMemFree void(ptr) implemented
CoTaskMemRealloc ptr(ptr,u64) implemented

module apartment combaseapi
CoInitializeEx i32(ptr,u32) implemented
CoInitialize i32(ptr) implemented
CoUninitialize void() implemented
OleInitialize i32(ptr) implemented
OleUninitialize void() implemented
CoRegisterInitializeSpy i32(ptr,ptr) implemented
CoRevokeInitializeSpy i32(u64) implemented
CoIncrementMTAUsage i32(ptr) implemented
CoDecrementMTAUsage i32(ptr) implemented
CoGetApartmentType i32(ptr,ptr) implemented
CoGetContextToken i32(ptr) implemented
CoGetObjectContext i32(ptr,ptr) implemented
CoGetDefaultContext i32(u32,ptr,ptr) partial
CoCreateObjectInContext i32(ptr,ptr,ptr,ptr) implemented
CoGetCurrentLogicalThreadId i32(ptr) implemented
CoWaitForMultipleHandles i32(u32,u32,u32,ptr,ptr) implemented
CoWaitForMultipleObjects i32(u32,u32,u32,ptr,ptr) implemented
CoRegisterMessageFilter i32(ptr,ptr) implemented
CoInitializeSecurity i32(ptr,i32,ptr,ptr,u32,u32,ptr,u32,ptr) implemented
CoSetProxyBlanket i32(ptr,u32,u32,ptr,u32,u32,ptr,ptr) implemented
CoQueryProxyBlanket i32(ptr,ptr,ptr,ptr,ptr,ptr,ptr,ptr) implemented
CoCopyProxy i32(ptr,ptr) implemented
CoQueryClientBlanket i32(ptr,ptr,ptr,ptr,ptr,ptr,ptr) implemented
CoImpersonateClient i32() implemented
CoRevertToSelf i32() implemented
CoQueryAuthenticationServices i32(ptr,ptr) implemented
CoGetSystemSecurityPermissions i32(u32,ptr) implemented
CoGetCallContext i32(ptr,ptr) implemented
CoSwitchCallContext i32(ptr,ptr) implemented
CoAllowSetForegroundWindow i32(ptr,ptr) implemented
CoEnableCallCancellation i32(ptr) implemented
CoDisableCallCancellation i32(ptr) implemented
CoGetCancelObject i32(u32,ptr,ptr) implemented
CoSetCancelObject i32(ptr) implemented
CoCancelCall i32(u32,u32) implemented
CoTestCancel i32() implemented
CoGetCurrentProcess u32() implemented
CoGetProcessIdentifier i32(ptr) implemented
CoGetCallerTID i32(ptr) implemented

module classes combaseapi
CoCreateInstance i32(ptr,ptr,u32,ptr,ptr) partial
CoCreateInstanceEx i32(ptr,ptr,u32,ptr,u32,ptr) partial
CoGetClassObject i32(ptr,u32,ptr,ptr,ptr) partial
CoRegisterClassObject i32(ptr,ptr,u32,u32,ptr) partial
CoRevokeClassObject i32(u32) implemented
CoResumeClassObjects i32() implemented
CoSuspendClassObjects i32() implemented
CoAddRefServerProcess u32() implemented
CoReleaseServerProcess u32() implemented
CoCreateInstanceFromApp i32(ptr,ptr,u32,ptr,u32,ptr) implemented
CoFreeUnusedLibraries void() partial
CoFreeUnusedLibrariesEx void(u32,u32) implemented
PropVariantClear i32(ptr) implemented
PropVariantCopy i32(ptr,ptr) implemented
FreePropVariantArray i32(u32,ptr) implemented

module com combaseapi
CoGetMalloc i32(u32,ptr) implemented

module dragdrop ole2
RegisterDragDrop i32(handle,ptr) implemented
RevokeDragDrop i32(handle) implemented
DoDragDrop i32(ptr,ptr,u32,ptr) partial
ReleaseStgMedium void(ptr) partial
module dragdrop combaseapi
StringFromGUID2 i32(ptr,ptr,i32) implemented
StringFromCLSID i32(ptr,ptr) implemented
StringFromIID i32(ptr,ptr) implemented
CLSIDFromString i32(wstr,ptr) implemented
IIDFromString i32(wstr,ptr) implemented
CLSIDFromProgID i32(wstr,ptr) implemented
CoCreateGuid i32(ptr) implemented

module stream combaseapi
CreateStreamOnHGlobal i32(ptr,bool,ptr) implemented
CreateILockBytesOnHGlobal i32(ptr,bool,ptr) implemented
GetHGlobalFromStream i32(ptr,ptr) implemented
GetHGlobalFromILockBytes i32(ptr,ptr) implemented

module marshal combaseapi
CoMarshalInterface i32(ptr,ptr,ptr,u32,ptr,u32) implemented
CoUnmarshalInterface i32(ptr,ptr,ptr) implemented
CoReleaseMarshalData i32(ptr) implemented
CoGetMarshalSizeMax i32(ptr,ptr,ptr,u32,ptr,u32) implemented
CoMarshalInterThreadInterfaceInStream i32(ptr,ptr,ptr) implemented
CoGetInterfaceAndReleaseStream i32(ptr,ptr,ptr) implemented
CoMarshalHresult i32(ptr,i32) implemented
CoUnmarshalHresult i32(ptr,ptr) implemented
CoGetStandardMarshal i32(ptr,ptr,u32,ptr,u32,ptr) implemented
CoGetStdMarshalEx i32(ptr,u32,ptr) partial
CoCreateFreeThreadedMarshaler i32(ptr,ptr) implemented
CoLockObjectExternal i32(ptr,bool,bool) implemented
CoDisconnectObject i32(ptr,u32) implemented
CoDisconnectContext i32(u32) implemented
CoIsHandlerConnected bool(ptr) implemented

module oleclip ole2
OleSetClipboard i32(ptr) implemented
OleDuplicateData ptr(handle,u16,u32) partial
OleFlushClipboard i32() implemented
OleIsCurrentClipboard i32(ptr) implemented
OleGetClipboard i32(ptr) implemented
OleGetClipboardWithEnterpriseInfo i32(ptr,ptr,ptr,ptr,ptr) implemented
OleQueryCreateFromData i32(ptr) implemented
OleQueryLinkFromData i32(ptr) implemented

module oleapi ole2
ProgIDFromCLSID i32(ptr,ptr) implemented
CLSIDFromProgIDEx i32(wstr,ptr) implemented
OleRegGetUserType i32(ptr,u32,ptr) implemented
OleRegGetMiscStatus i32(ptr,u32,ptr) implemented
OleRegEnumVerbs i32(ptr,ptr) implemented
OleRegEnumFormatEtc i32(ptr,u32,ptr) implemented
CoGetTreatAsClass i32(ptr,ptr) implemented
CoTreatAsClass i32(ptr,ptr) implemented
OleGetAutoConvert i32(ptr,ptr) implemented
OleSetAutoConvert i32(ptr,ptr) implemented
OleDoAutoConvert i32(ptr,ptr) implemented
CoRegisterPSClsid i32(ptr,ptr) implemented
CoGetPSClsid i32(ptr,ptr) implemented
GetClassFile i32(wstr,ptr) implemented
ReadClassStm i32(ptr,ptr) implemented
WriteClassStm i32(ptr,ptr) implemented
WriteClassStg i32(ptr,ptr) implemented
ReadClassStg i32(ptr,ptr) implemented
WriteFmtUserTypeStg i32(ptr,u16,ptr) implemented
ReadFmtUserTypeStg i32(ptr,ptr,ptr) implemented
GetConvertStg i32(ptr) implemented
SetConvertStg i32(ptr,bool) implemented
OleSaveToStream i32(ptr,ptr) implemented
OleLoadFromStream i32(ptr,ptr,ptr) implemented
OleSave i32(ptr,ptr,bool) implemented
OleLoad i32(ptr,ptr,ptr,ptr) implemented
OleCreate i32(ptr,ptr,u32,ptr,ptr,ptr,ptr) partial
OleCreateEx i32(ptr,ptr,u32,u32,u32,ptr,ptr,ptr,ptr,ptr,ptr,ptr) partial
OleCreateDefaultHandler i32(ptr,ptr,ptr,ptr) partial
OleCreateEmbeddingHelper i32(ptr,ptr,u32,ptr,ptr,ptr) partial
CreateDataCache i32(ptr,ptr,ptr,ptr) partial
OleCreateFromData i32(ptr,ptr,u32,ptr,ptr,ptr,ptr) partial
OleCreateLinkFromData i32(ptr,ptr,u32,ptr,ptr,ptr,ptr) partial
OleCreateStaticFromData i32(ptr,ptr,u32,ptr,ptr,ptr,ptr) partial
OleCreateLink i32(ptr,ptr,u32,ptr,ptr,ptr,ptr) partial
OleCreateLinkToFile i32(wstr,ptr,u32,ptr,ptr,ptr,ptr) partial
OleCreateFromFile i32(ptr,wstr,ptr,u32,ptr,ptr,ptr,ptr) partial
OleRun i32(ptr) implemented
OleIsRunning bool(ptr) implemented
OleLockRunning i32(ptr,bool,bool) implemented
OleSetContainedObject i32(ptr,bool) implemented
OleNoteObjectVisible i32(ptr,bool) implemented
OleDraw i32(ptr,u32,handle,ptr) implemented
CreateOleAdviseHolder i32(ptr) implemented
CreateDataAdviseHolder i32(ptr) implemented
OleCreateMenuDescriptor ptr(handle,ptr) implemented
OleDestroyMenuDescriptor i32(handle) implemented
OleSetMenuDescriptor i32(handle,handle,handle,ptr,ptr) partial
IsAccelerator bool(handle,i32,ptr,ptr) implemented
OleTranslateAccelerator i32(handle,ptr,ptr) implemented
OleGetIconOfClass ptr(ptr,ptr,bool) partial
OleGetIconOfFile ptr(wstr,bool) partial
OleMetafilePictFromIconAndLabel ptr(handle,ptr,u32,u32) partial
CoBuildVersion u32() implemented
OleBuildVersion u32() implemented
CoFileTimeNow i32(ptr) implemented
CoFileTimeToDosDateTime i32(ptr,ptr,ptr) implemented
CoDosDateTimeToFileTime i32(u16,u16,ptr) implemented
CoLoadLibrary ptr(wstr,bool) implemented
CoFreeLibrary void(handle) implemented
CoFreeAllLibraries void() implemented
CoIsOle1Class bool(ptr) implemented
CoInstall i32(ptr,u32,ptr,ptr,ptr) partial
IsEqualGUID bool(ptr,ptr) implemented
CoRegisterMallocSpy i32(ptr) partial
CoRevokeMallocSpy i32() implemented
CoRegisterChannelHook i32(ptr,ptr) partial
CoRegisterSurrogate i32(ptr) partial
CoRegisterActivationFilter i32(ptr) implemented
OleConvertIStorageToOLESTREAM i32(ptr,ptr) partial
OleConvertOLESTREAMToIStorage i32(ptr,ptr,ptr) partial

module moniker objbase
CreateBindCtx i32(u32,ptr) implemented
GetRunningObjectTable i32(u32,ptr) implemented
CreateFileMoniker i32(wstr,ptr) implemented
CreateItemMoniker i32(ptr,ptr,ptr) implemented
CreateAntiMoniker i32(ptr) implemented
CreatePointerMoniker i32(ptr,ptr) implemented
CreateObjrefMoniker i32(ptr,ptr) partial
CreateClassMoniker i32(ptr,ptr) implemented
CreateGenericComposite i32(ptr,ptr,ptr) implemented
MonikerCommonPrefixWith i32(ptr,ptr,ptr) implemented
MonikerRelativePathTo i32(ptr,ptr,ptr,u32) implemented
MkParseDisplayName i32(ptr,wstr,ptr,ptr) implemented
BindMoniker i32(ptr,u32,ptr,ptr) implemented
CoGetObject i32(ptr,ptr,ptr,ptr) implemented
CoGetInstanceFromFile i32(ptr,ptr,ptr,u32,u32,ptr,u32,ptr) implemented
CoGetInstanceFromIStorage i32(ptr,ptr,ptr,u32,ptr,u32,ptr) implemented

module storage objbase
StgCreateDocfile i32(wstr,u32,u32,ptr) implemented
StgOpenStorage i32(wstr,ptr,u32,ptr,u32,ptr) partial
StgIsStorageFile i32(wstr) implemented
StgIsStorageILockBytes i32(ptr) implemented
StgCreateDocfileOnILockBytes i32(ptr,u32,u32,ptr) implemented
StgOpenStorageOnILockBytes i32(ptr,ptr,u32,ptr,u32,ptr) partial
StgCreateStorageEx i32(wstr,u32,u32,u32,ptr,ptr,ptr,ptr) partial
StgOpenStorageEx i32(wstr,u32,u32,u32,ptr,ptr,ptr,ptr) partial
StgSetTimes i32(wstr,ptr,ptr,ptr) implemented

module propset objbase
FmtIdToPropStgName i32(ptr,ptr) implemented
PropStgNameToFmtId i32(wstr,ptr) implemented
StgCreatePropSetStg i32(ptr,u32,ptr) implemented
StgCreatePropStg i32(ptr,ptr,ptr,u32,u32,ptr) implemented
StgOpenPropStg i32(ptr,ptr,u32,u32,ptr) implemented

# The objects' methods.
module comobj
MastObject_QueryInterface i32(ptr,ptr,ptr) implemented -
MastObject_AddRef u32(ptr) implemented -
MastObject_Release u32(ptr) implemented -

module enumerate
MastEnum_Next i32(ptr,u32,ptr,ptr) implemented -
MastEnum_Skip i32(ptr,u32) implemented -
MastEnum_Reset i32(ptr) implemented -
MastEnum_Clone i32(ptr,ptr) implemented -

module stream
MastStream_Read i32(ptr,ptr,u32,ptr) implemented -
MastStream_Write i32(ptr,ptr,u32,ptr) implemented -
MastStream_Seek i32(ptr,i64,u32,ptr) implemented -
MastStream_SetSize i32(ptr,u64) implemented -
MastStream_CopyTo i32(ptr,ptr,u64,ptr,ptr) implemented -
MastStream_Commit i32(ptr,u32) implemented -
MastStream_Revert i32(ptr) implemented -
MastStream_LockRegion i32(ptr,u64,u64,u32) implemented -
MastStream_UnlockRegion i32(ptr,u64,u64,u32) implemented -
MastStream_Stat i32(ptr,ptr,u32) implemented -
MastStream_Clone i32(ptr,ptr) implemented -
MastLockBytes_ReadAt i32(ptr,u64,ptr,u32,ptr) implemented -
MastLockBytes_WriteAt i32(ptr,u64,ptr,u32,ptr) implemented -
MastLockBytes_Flush i32(ptr) implemented -
MastLockBytes_SetSize i32(ptr,u64) implemented -
MastLockBytes_LockRegion i32(ptr,u64,u64,u32) implemented -
MastLockBytes_UnlockRegion i32(ptr,u64,u64,u32) implemented -
MastLockBytes_Stat i32(ptr,ptr,u32) implemented -

module apartment
MastApartmentProc i64(handle,u32,u64,i64) implemented -
MastContext_SetProperty i32(ptr,u32,u32,ptr) implemented -
MastContext_RemoveProperty i32(ptr,u32) implemented -
MastContext_GetProperty i32(ptr,u32,ptr,ptr) implemented -
MastContext_EnumContextProps i32(ptr,ptr) implemented -
MastContext_Reserved void(ptr) implemented -
MastContext_GetCurrentApartmentType i32(ptr,ptr) implemented -
MastContext_GetCurrentThreadType i32(ptr,ptr) implemented -
MastContext_GetCurrentLogicalThreadId i32(ptr,ptr) implemented -
MastContext_SetCurrentLogicalThreadId i32(ptr,ptr) implemented -
MastContext_ContextCallback i32(ptr,ptr,ptr,ptr,i32,ptr) implemented -

module classes
MastFactory_CreateInstance i32(ptr,ptr,ptr,ptr) implemented -
MastFactory_LockServer i32(ptr,bool) implemented -

module marshal
MastMarshal_GetUnmarshalClass i32(ptr,ptr,ptr,u32,ptr,u32,ptr) implemented -
MastMarshal_GetMarshalSizeMax i32(ptr,ptr,ptr,u32,ptr,u32,ptr) implemented -
MastMarshal_MarshalInterface i32(ptr,ptr,ptr,ptr,u32,ptr,u32) implemented -
MastMarshal_UnmarshalInterface i32(ptr,ptr,ptr,ptr) implemented -
MastMarshal_ReleaseMarshalData i32(ptr,ptr) implemented -
MastFree_GetUnmarshalClass i32(ptr,ptr,ptr,u32,ptr,u32,ptr) implemented -
MastFree_GetMarshalSizeMax i32(ptr,ptr,ptr,u32,ptr,u32,ptr) implemented -
MastFree_MarshalInterface i32(ptr,ptr,ptr,ptr,u32,ptr,u32) implemented -
MastFree_UnmarshalInterface i32(ptr,ptr,ptr,ptr) implemented -
MastFree_ReleaseMarshalData i32(ptr,ptr) implemented -
MastFree_DisconnectObject i32(ptr,u32) implemented -
MastGlobals_RegisterInterfaceInGlobal i32(ptr,ptr,ptr,ptr) implemented -
MastGlobals_RevokeInterfaceFromGlobal i32(ptr,u32) implemented -
MastGlobals_GetInterfaceFromGlobal i32(ptr,u32,ptr,ptr) implemented -
MastAgile_Resolve i32(ptr,ptr,ptr) implemented -

module oleclip
MastClipData_GetData i32(ptr,ptr,ptr) implemented -
MastClipData_GetDataHere i32(ptr,ptr,ptr) implemented -
MastClipData_QueryGetData i32(ptr,ptr) implemented -
MastClipData_GetCanonicalFormatEtc i32(ptr,ptr,ptr) implemented -
MastClipData_SetData i32(ptr,ptr,ptr,bool) implemented -
MastClipData_EnumFormatEtc i32(ptr,u32,ptr) implemented -
MastClipData_DAdvise i32(ptr,ptr,u32,ptr,ptr) implemented -
MastClipData_DUnadvise i32(ptr,u32) implemented -
MastClipData_EnumDAdvise i32(ptr,ptr) implemented -

module oleapi
MastAdvise_Advise i32(ptr,ptr,ptr) implemented -
MastAdvise_AdviseData i32(ptr,ptr,ptr,u32,ptr,ptr) implemented -
MastAdvise_Unadvise i32(ptr,u32) implemented -
MastAdvise_EnumAdvise i32(ptr,ptr) implemented -
MastAdvise_SendOnRename i32(ptr,ptr) implemented -
MastAdvise_SendOnSave i32(ptr) implemented -
MastAdvise_SendOnClose i32(ptr) implemented -
MastAdvise_SendOnDataChange i32(ptr,ptr,u32,u32) implemented -

module errorinfo
MastError_GetGUID i32(ptr,ptr) implemented -
MastError_GetSource i32(ptr,ptr) implemented -
MastError_GetDescription i32(ptr,ptr) implemented -
MastError_GetHelpFile i32(ptr,ptr) implemented -
MastError_GetHelpContext i32(ptr,ptr) implemented -
MastError_SetGUID i32(ptr,ptr) implemented -
MastError_SetSource i32(ptr,ptr) implemented -
MastError_SetDescription i32(ptr,ptr) implemented -
MastError_SetHelpFile i32(ptr,ptr) implemented -
MastError_SetHelpContext i32(ptr,u32) implemented -
MastError_GetErrorDetails i32(ptr,ptr,ptr,ptr,ptr) implemented -
MastError_GetReference i32(ptr,ptr) implemented -
MastError_GetLanguageException i32(ptr,ptr) implemented -

module moniker
MastBindCtx_RegisterObjectBound i32(ptr,ptr) implemented -
MastBindCtx_RevokeObjectBound i32(ptr,ptr) implemented -
MastBindCtx_ReleaseBoundObjects i32(ptr) implemented -
MastBindCtx_SetBindOptions i32(ptr,ptr) implemented -
MastBindCtx_GetBindOptions i32(ptr,ptr) implemented -
MastBindCtx_GetRunningObjectTable i32(ptr,ptr) implemented -
MastBindCtx_RegisterObjectParam i32(ptr,ptr,ptr) implemented -
MastBindCtx_GetObjectParam i32(ptr,ptr,ptr) implemented -
MastBindCtx_EnumObjectParam i32(ptr,ptr) implemented -
MastBindCtx_RevokeObjectParam i32(ptr,ptr) implemented -
MastRunning_Register i32(ptr,u32,ptr,ptr,ptr) implemented -
MastRunning_Revoke i32(ptr,u32) implemented -
MastRunning_IsRunning i32(ptr,ptr) implemented -
MastRunning_GetObject i32(ptr,ptr,ptr) implemented -
MastRunning_NoteChangeTime i32(ptr,u32,ptr) implemented -
MastRunning_GetTimeOfLastChange i32(ptr,ptr,ptr) implemented -
MastRunning_EnumRunning i32(ptr,ptr) implemented -
MastMoniker_ComposeWith i32(ptr,ptr,bool,ptr) implemented -
MastMoniker_IsEqual i32(ptr,ptr) implemented -
MastMoniker_Hash i32(ptr,ptr) implemented -
MastMonikerRot_GetComparisonData i32(ptr,ptr,u32,ptr) implemented -
MastMoniker_IsSystemMoniker i32(ptr,ptr) implemented -
MastMoniker_GetClassID i32(ptr,ptr) implemented -
MastMoniker_IsDirty i32(ptr) implemented -
MastMoniker_Save i32(ptr,ptr,bool) implemented -
MastMoniker_GetSizeMax i32(ptr,ptr) implemented -
MastMoniker_Load i32(ptr,ptr) implemented -
MastMoniker_GetDisplayName i32(ptr,ptr,ptr,ptr) implemented -
MastMoniker_Enum i32(ptr,bool,ptr) implemented -
MastMoniker_Reduce i32(ptr,ptr,u32,ptr,ptr) partial -
MastMoniker_Inverse i32(ptr,ptr) implemented -
MastMoniker_CommonPrefixWith i32(ptr,ptr,ptr) implemented -
MastMoniker_RelativePathTo i32(ptr,ptr,ptr) implemented -
MastMoniker_BindToObject i32(ptr,ptr,ptr,ptr,ptr) implemented -
MastMoniker_BindToStorage i32(ptr,ptr,ptr,ptr,ptr) implemented -
MastMoniker_IsRunning i32(ptr,ptr,ptr,ptr) implemented -
MastMoniker_GetTimeOfLastChange i32(ptr,ptr,ptr,ptr) implemented -
MastMoniker_ParseDisplayName i32(ptr,ptr,ptr,ptr,ptr,ptr) implemented -

module storage
MastStorage_CreateStream i32(ptr,ptr,u32,u32,u32,ptr) implemented -
MastStorage_CreateStorage i32(ptr,ptr,u32,u32,u32,ptr) implemented -
MastStorage_OpenStream i32(ptr,ptr,ptr,u32,u32,ptr) implemented -
MastStorage_OpenStorage i32(ptr,ptr,ptr,u32,ptr,u32,ptr) implemented -
MastStorage_CopyTo i32(ptr,u32,ptr,ptr,ptr) implemented -
MastStorage_MoveElementTo i32(ptr,ptr,ptr,ptr,u32) implemented -
MastStorage_Commit i32(ptr,u32) implemented -
MastStorage_Revert i32(ptr) implemented -
MastStorage_EnumElements i32(ptr,u32,ptr,u32,ptr) implemented -
MastStorage_DestroyElement i32(ptr,ptr) implemented -
MastStorage_RenameElement i32(ptr,ptr,ptr) implemented -
MastStorage_SetElementTimes i32(ptr,ptr,ptr,ptr,ptr) implemented -
MastStorage_SetClass i32(ptr,ptr) implemented -
MastStorage_SetStateBits i32(ptr,u32,u32) implemented -
MastStorage_Stat i32(ptr,ptr,u32) implemented -
MastStorageRoot_SwitchToFile i32(ptr,ptr) implemented -
MastDocStream_Read i32(ptr,ptr,u32,ptr) implemented -
MastDocStream_Write i32(ptr,ptr,u32,ptr) implemented -
MastDocStream_Seek i32(ptr,i64,u32,ptr) implemented -
MastDocStream_SetSize i32(ptr,u64) implemented -
MastDocStream_CopyTo i32(ptr,ptr,u64,ptr,ptr) implemented -
MastDocStream_Commit i32(ptr,u32) implemented -
MastDocStream_Revert i32(ptr) implemented -
MastDocStream_LockRegion i32(ptr,u64,u64,u32) implemented -
MastDocStream_UnlockRegion i32(ptr,u64,u64,u32) implemented -
MastDocStream_Stat i32(ptr,ptr,u32) implemented -
MastDocStream_Clone i32(ptr,ptr) implemented -

module propset
MastSets_Create i32(ptr,ptr,ptr,u32,u32,ptr) implemented -
MastSets_Open i32(ptr,ptr,u32,ptr) implemented -
MastSets_Delete i32(ptr,ptr) implemented -
MastSets_Enum i32(ptr,ptr) implemented -
MastSet_ReadMultiple i32(ptr,u32,ptr,ptr) implemented -
MastSet_WriteMultiple i32(ptr,u32,ptr,ptr,u32) implemented -
MastSet_DeleteMultiple i32(ptr,u32,ptr) implemented -
MastSet_ReadPropertyNames i32(ptr,u32,ptr,ptr) implemented -
MastSet_WritePropertyNames i32(ptr,u32,ptr,ptr) implemented -
MastSet_DeletePropertyNames i32(ptr,u32,ptr) implemented -
MastSet_Commit i32(ptr,u32) implemented -
MastSet_Revert i32(ptr) implemented -
MastSet_Enum i32(ptr,ptr) implemented -
MastSet_SetTimes i32(ptr,ptr,ptr,ptr) implemented -
MastSet_SetClass i32(ptr,ptr) implemented -
MastSet_Stat i32(ptr,ptr) implemented -

# Those that ole32 has from other DLLs.
CreateErrorInfo = oleaut32.CreateErrorInfo
GetErrorInfo = oleaut32.GetErrorInfo
SetErrorInfo = oleaut32.SetErrorInfo
RoGetAgileReference = combase.RoGetAgileReference
PropVariantChangeType = propsys.PropVariantChangeType
DllGetClassObject = oleaut32.DllGetClassObject
ObjectStublessClient3 = rpcrt4.ObjectStublessClient3
ObjectStublessClient4 = rpcrt4.ObjectStublessClient4
ObjectStublessClient5 = rpcrt4.ObjectStublessClient5
ObjectStublessClient6 = rpcrt4.ObjectStublessClient6
ObjectStublessClient7 = rpcrt4.ObjectStublessClient7
ObjectStublessClient8 = rpcrt4.ObjectStublessClient8
ObjectStublessClient9 = rpcrt4.ObjectStublessClient9
ObjectStublessClient10 = rpcrt4.ObjectStublessClient10
ObjectStublessClient11 = rpcrt4.ObjectStublessClient11
ObjectStublessClient12 = rpcrt4.ObjectStublessClient12
ObjectStublessClient13 = rpcrt4.ObjectStublessClient13
ObjectStublessClient14 = rpcrt4.ObjectStublessClient14
ObjectStublessClient15 = rpcrt4.ObjectStublessClient15
ObjectStublessClient16 = rpcrt4.ObjectStublessClient16
ObjectStublessClient17 = rpcrt4.ObjectStublessClient17
ObjectStublessClient18 = rpcrt4.ObjectStublessClient18
ObjectStublessClient19 = rpcrt4.ObjectStublessClient19
ObjectStublessClient20 = rpcrt4.ObjectStublessClient20
ObjectStublessClient21 = rpcrt4.ObjectStublessClient21
ObjectStublessClient22 = rpcrt4.ObjectStublessClient22
ObjectStublessClient23 = rpcrt4.ObjectStublessClient23
ObjectStublessClient24 = rpcrt4.ObjectStublessClient24
ObjectStublessClient25 = rpcrt4.ObjectStublessClient25
ObjectStublessClient26 = rpcrt4.ObjectStublessClient26
ObjectStublessClient27 = rpcrt4.ObjectStublessClient27
ObjectStublessClient28 = rpcrt4.ObjectStublessClient28
ObjectStublessClient29 = rpcrt4.ObjectStublessClient29
ObjectStublessClient30 = rpcrt4.ObjectStublessClient30
ObjectStublessClient31 = rpcrt4.ObjectStublessClient31
ObjectStublessClient32 = rpcrt4.ObjectStublessClient32
CLIPFORMAT_UserSize = oleaut32.MastWire_Refuse
CLIPFORMAT_UserSize64 = oleaut32.MastWire_Refuse
CLIPFORMAT_UserMarshal = oleaut32.MastWire_Refuse
CLIPFORMAT_UserMarshal64 = oleaut32.MastWire_Refuse
CLIPFORMAT_UserUnmarshal = oleaut32.MastWire_Refuse
CLIPFORMAT_UserUnmarshal64 = oleaut32.MastWire_Refuse
CLIPFORMAT_UserFree = oleaut32.MastWire_Free
CLIPFORMAT_UserFree64 = oleaut32.MastWire_Free
HACCEL_UserSize = oleaut32.MastWire_Refuse
HACCEL_UserSize64 = oleaut32.MastWire_Refuse
HACCEL_UserMarshal = oleaut32.MastWire_Refuse
HACCEL_UserMarshal64 = oleaut32.MastWire_Refuse
HACCEL_UserUnmarshal = oleaut32.MastWire_Refuse
HACCEL_UserUnmarshal64 = oleaut32.MastWire_Refuse
HACCEL_UserFree = oleaut32.MastWire_Free
HACCEL_UserFree64 = oleaut32.MastWire_Free
HBITMAP_UserSize = oleaut32.MastWire_Refuse
HBITMAP_UserSize64 = oleaut32.MastWire_Refuse
HBITMAP_UserMarshal = oleaut32.MastWire_Refuse
HBITMAP_UserMarshal64 = oleaut32.MastWire_Refuse
HBITMAP_UserUnmarshal = oleaut32.MastWire_Refuse
HBITMAP_UserUnmarshal64 = oleaut32.MastWire_Refuse
HBITMAP_UserFree = oleaut32.MastWire_Free
HBITMAP_UserFree64 = oleaut32.MastWire_Free
HBRUSH_UserSize = oleaut32.MastWire_Refuse
HBRUSH_UserSize64 = oleaut32.MastWire_Refuse
HBRUSH_UserMarshal = oleaut32.MastWire_Refuse
HBRUSH_UserMarshal64 = oleaut32.MastWire_Refuse
HBRUSH_UserUnmarshal = oleaut32.MastWire_Refuse
HBRUSH_UserUnmarshal64 = oleaut32.MastWire_Refuse
HBRUSH_UserFree = oleaut32.MastWire_Free
HBRUSH_UserFree64 = oleaut32.MastWire_Free
HDC_UserSize = oleaut32.MastWire_Refuse
HDC_UserSize64 = oleaut32.MastWire_Refuse
HDC_UserMarshal = oleaut32.MastWire_Refuse
HDC_UserMarshal64 = oleaut32.MastWire_Refuse
HDC_UserUnmarshal = oleaut32.MastWire_Refuse
HDC_UserUnmarshal64 = oleaut32.MastWire_Refuse
HDC_UserFree = oleaut32.MastWire_Free
HDC_UserFree64 = oleaut32.MastWire_Free
HENHMETAFILE_UserSize = oleaut32.MastWire_Refuse
HENHMETAFILE_UserSize64 = oleaut32.MastWire_Refuse
HENHMETAFILE_UserMarshal = oleaut32.MastWire_Refuse
HENHMETAFILE_UserMarshal64 = oleaut32.MastWire_Refuse
HENHMETAFILE_UserUnmarshal = oleaut32.MastWire_Refuse
HENHMETAFILE_UserUnmarshal64 = oleaut32.MastWire_Refuse
HENHMETAFILE_UserFree = oleaut32.MastWire_Free
HENHMETAFILE_UserFree64 = oleaut32.MastWire_Free
HGLOBAL_UserSize = oleaut32.MastWire_Refuse
HGLOBAL_UserSize64 = oleaut32.MastWire_Refuse
HGLOBAL_UserMarshal = oleaut32.MastWire_Refuse
HGLOBAL_UserMarshal64 = oleaut32.MastWire_Refuse
HGLOBAL_UserUnmarshal = oleaut32.MastWire_Refuse
HGLOBAL_UserUnmarshal64 = oleaut32.MastWire_Refuse
HGLOBAL_UserFree = oleaut32.MastWire_Free
HGLOBAL_UserFree64 = oleaut32.MastWire_Free
HICON_UserSize = oleaut32.MastWire_Refuse
HICON_UserSize64 = oleaut32.MastWire_Refuse
HICON_UserMarshal = oleaut32.MastWire_Refuse
HICON_UserMarshal64 = oleaut32.MastWire_Refuse
HICON_UserUnmarshal = oleaut32.MastWire_Refuse
HICON_UserUnmarshal64 = oleaut32.MastWire_Refuse
HICON_UserFree = oleaut32.MastWire_Free
HICON_UserFree64 = oleaut32.MastWire_Free
HMENU_UserSize = oleaut32.MastWire_Refuse
HMENU_UserSize64 = oleaut32.MastWire_Refuse
HMENU_UserMarshal = oleaut32.MastWire_Refuse
HMENU_UserMarshal64 = oleaut32.MastWire_Refuse
HMENU_UserUnmarshal = oleaut32.MastWire_Refuse
HMENU_UserUnmarshal64 = oleaut32.MastWire_Refuse
HMENU_UserFree = oleaut32.MastWire_Free
HMENU_UserFree64 = oleaut32.MastWire_Free
HMETAFILE_UserSize = oleaut32.MastWire_Refuse
HMETAFILE_UserSize64 = oleaut32.MastWire_Refuse
HMETAFILE_UserMarshal = oleaut32.MastWire_Refuse
HMETAFILE_UserMarshal64 = oleaut32.MastWire_Refuse
HMETAFILE_UserUnmarshal = oleaut32.MastWire_Refuse
HMETAFILE_UserUnmarshal64 = oleaut32.MastWire_Refuse
HMETAFILE_UserFree = oleaut32.MastWire_Free
HMETAFILE_UserFree64 = oleaut32.MastWire_Free
HMETAFILEPICT_UserSize = oleaut32.MastWire_Refuse
HMETAFILEPICT_UserSize64 = oleaut32.MastWire_Refuse
HMETAFILEPICT_UserMarshal = oleaut32.MastWire_Refuse
HMETAFILEPICT_UserMarshal64 = oleaut32.MastWire_Refuse
HMETAFILEPICT_UserUnmarshal = oleaut32.MastWire_Refuse
HMETAFILEPICT_UserUnmarshal64 = oleaut32.MastWire_Refuse
HMETAFILEPICT_UserFree = oleaut32.MastWire_Free
HMETAFILEPICT_UserFree64 = oleaut32.MastWire_Free
HMONITOR_UserSize = oleaut32.MastWire_Refuse
HMONITOR_UserSize64 = oleaut32.MastWire_Refuse
HMONITOR_UserMarshal = oleaut32.MastWire_Refuse
HMONITOR_UserMarshal64 = oleaut32.MastWire_Refuse
HMONITOR_UserUnmarshal = oleaut32.MastWire_Refuse
HMONITOR_UserUnmarshal64 = oleaut32.MastWire_Refuse
HMONITOR_UserFree = oleaut32.MastWire_Free
HMONITOR_UserFree64 = oleaut32.MastWire_Free
HPALETTE_UserSize = oleaut32.MastWire_Refuse
HPALETTE_UserSize64 = oleaut32.MastWire_Refuse
HPALETTE_UserMarshal = oleaut32.MastWire_Refuse
HPALETTE_UserMarshal64 = oleaut32.MastWire_Refuse
HPALETTE_UserUnmarshal = oleaut32.MastWire_Refuse
HPALETTE_UserUnmarshal64 = oleaut32.MastWire_Refuse
HPALETTE_UserFree = oleaut32.MastWire_Free
HPALETTE_UserFree64 = oleaut32.MastWire_Free
HWND_UserSize = oleaut32.MastWire_Refuse
HWND_UserSize64 = oleaut32.MastWire_Refuse
HWND_UserMarshal = oleaut32.MastWire_Refuse
HWND_UserMarshal64 = oleaut32.MastWire_Refuse
HWND_UserUnmarshal = oleaut32.MastWire_Refuse
HWND_UserUnmarshal64 = oleaut32.MastWire_Refuse
HWND_UserFree = oleaut32.MastWire_Free
HWND_UserFree64 = oleaut32.MastWire_Free
SNB_UserSize = oleaut32.MastWire_Refuse
SNB_UserSize64 = oleaut32.MastWire_Refuse
SNB_UserMarshal = oleaut32.MastWire_Refuse
SNB_UserMarshal64 = oleaut32.MastWire_Refuse
SNB_UserUnmarshal = oleaut32.MastWire_Refuse
SNB_UserUnmarshal64 = oleaut32.MastWire_Refuse
SNB_UserFree = oleaut32.MastWire_Free
SNB_UserFree64 = oleaut32.MastWire_Free
STGMEDIUM_UserSize = oleaut32.MastWire_Refuse
STGMEDIUM_UserSize64 = oleaut32.MastWire_Refuse
STGMEDIUM_UserMarshal = oleaut32.MastWire_Refuse
STGMEDIUM_UserMarshal64 = oleaut32.MastWire_Refuse
STGMEDIUM_UserUnmarshal = oleaut32.MastWire_Refuse
STGMEDIUM_UserUnmarshal64 = oleaut32.MastWire_Refuse
STGMEDIUM_UserFree = oleaut32.MastWire_Free
STGMEDIUM_UserFree64 = oleaut32.MastWire_Free
data MastOleTables 15360

module odds combaseapi
CoAllowUnmarshalerCLSID i32(ptr) stub 0 -
CoDecodeProxy i32(u32,u64,ptr) stub 0x80004001 -
CoInvalidateRemoteMachineBindings i32(wstr) stub 0 -

module odds
CoGetInterceptor i32(ptr,ptr,ptr,ptr) stub 0x80004001 - callobj
CoGetInterceptorFromTypeInfo i32(ptr,ptr,ptr,ptr,ptr) stub 0x80004001 - callobj
CoGetSystemWow64DirectoryW u32(ptr,u32) stub 0 120 -
CoSetMessageDispatcher i32(ptr) stub 0x80004001 - https://learn.microsoft.com/en-us/windows/win32/api/messagedispatcherapi/nf-messagedispatcherapi-cosetmessagedispatcher
CoHandlePriorityEventsFromMessagePump void() stub 0 - https://learn.microsoft.com/en-us/windows/win32/api/messagedispatcherapi/nf-messagedispatcherapi-cohandlepriorityeventsfrommessagepump
CreateStdProgressIndicator i32(handle,wstr,ptr,ptr) stub 0x80004001 - urlmon
StgOpenStorageOnHandle i32(handle,u32,ptr,ptr,ptr,ptr) stub 0x80004001 - -
StgGetIFillLockBytesOnFile i32(wstr,ptr) stub 0x80004001 - coml2api
StgGetIFillLockBytesOnILockBytes i32(ptr,ptr) stub 0x80004001 - coml2api
StgOpenAsyncDocfileOnIFillLockBytes i32(ptr,u32,u32,ptr) stub 0x80004001 - coml2api
StgConvertVariantToProperty ptr(ptr,u16,ptr,ptr,u32,u8,ptr) stub 0 - propidl
StgPropertyLengthAsVariant u32(ptr,u32,u16,u8) stub 0 - propidl
OleConvertIStorageToOLESTREAMEx i32(ptr,u16,i32,i32,u32,ptr,ptr) stub 0x80040180 - ole2
OleConvertOLESTREAMToIStorageEx i32(ptr,ptr,ptr,ptr,ptr,ptr,ptr) stub 0x80040180 - ole2
OleCreateFromDataEx i32(ptr,ptr,u32,u32,u32,ptr,ptr,ptr,ptr,ptr,ptr,ptr) stub 0x80004001 - ole2
OleCreateFromFileEx i32(ptr,wstr,ptr,u32,u32,u32,ptr,ptr,ptr,ptr,ptr,ptr,ptr) stub 0x80004001 - ole2
OleCreateLinkEx i32(ptr,ptr,u32,u32,u32,ptr,ptr,ptr,ptr,ptr,ptr,ptr) stub 0x80004001 - ole2
OleCreateLinkFromDataEx i32(ptr,ptr,u32,u32,u32,ptr,ptr,ptr,ptr,ptr,ptr,ptr) stub 0x80004001 - ole2
OleCreateLinkToFileEx i32(wstr,ptr,u32,u32,u32,ptr,ptr,ptr,ptr,ptr,ptr,ptr) stub 0x80004001 - ole2
