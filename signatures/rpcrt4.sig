# rpcrt4.dll: UUIDs, string bindings, and what statuses mean.
dll rpcrt4.dll 0x186000000

module uuid rpcdce
UuidCreate i32(ptr) implemented
UuidCreateSequential i32(ptr) implemented
I_UuidCreate i32(ptr) implemented
UuidCreateNil i32(ptr) implemented
UuidIsNil i32(ptr,ptr) implemented
UuidEqual i32(ptr,ptr,ptr) implemented
UuidCompare i32(ptr,ptr,ptr) implemented
UuidHash u16(ptr,ptr) implemented
UuidToStringW i32(ptr,ptr) implemented
UuidToStringA i32(ptr,ptr) implemented
UuidFromStringW i32(wstr,ptr) implemented
UuidFromStringA i32(str,ptr) implemented
RpcStringFreeW i32(ptr) implemented
RpcStringFreeA i32(ptr) implemented
RpcStringBindingComposeW i32(ptr,ptr,ptr,ptr,ptr,ptr) implemented
RpcStringBindingComposeA i32(ptr,ptr,ptr,ptr,ptr,ptr) implemented
RpcStringBindingParseW i32(wstr,ptr,ptr,ptr,ptr,ptr) implemented
RpcStringBindingParseA i32(str,ptr,ptr,ptr,ptr,ptr) implemented
RpcNetworkIsProtseqValidW i32(wstr) implemented
RpcNetworkIsProtseqValidA i32(str) implemented
RpcNetworkInqProtseqsW i32(ptr) implemented
RpcNetworkInqProtseqsA i32(ptr) implemented
RpcProtseqVectorFreeW i32(ptr) implemented
RpcProtseqVectorFreeA i32(ptr) implemented
DceErrorInqTextW i32(u32,ptr) implemented
DceErrorInqTextA i32(u32,ptr) implemented

module rpc rpcdce
RpcBindingFromStringBindingW i32(wstr,ptr) implemented
RpcBindingFromStringBindingA i32(str,ptr) implemented
RpcBindingToStringBindingW i32(handle,ptr) implemented
RpcBindingToStringBindingA i32(handle,ptr) implemented
RpcBindingFree i32(ptr) implemented
RpcBindingCopy i32(handle,ptr) implemented
RpcBindingReset i32(handle) implemented
RpcBindingSetObject i32(handle,ptr) implemented
RpcBindingInqObject i32(handle,ptr) implemented
RpcBindingServerFromClient i32(handle,ptr) implemented
RpcBindingVectorFree i32(ptr) implemented
RpcMgmtSetComTimeout i32(handle,u32) partial
RpcMgmtInqComTimeout i32(handle,ptr) implemented
RpcBindingSetOption i32(handle,u32,ptr) partial
RpcBindingInqOption i32(handle,u32,ptr) partial
RpcBindingSetAuthInfoW i32(handle,ptr,u32,u32,ptr,u32) partial
RpcBindingSetAuthInfoA i32(handle,ptr,u32,u32,ptr,u32) partial
RpcBindingSetAuthInfoExW i32(handle,ptr,u32,u32,ptr,u32,ptr) partial
RpcBindingSetAuthInfoExA i32(handle,ptr,u32,u32,ptr,u32,ptr) partial
RpcBindingInqAuthInfoW i32(handle,ptr,ptr,ptr,ptr,ptr) partial
RpcBindingInqAuthInfoA i32(handle,ptr,ptr,ptr,ptr,ptr) partial
RpcBindingInqAuthClientW i32(handle,ptr,ptr,ptr,ptr,ptr) implemented
RpcBindingInqAuthClientA i32(handle,ptr,ptr,ptr,ptr,ptr) implemented
RpcImpersonateClient i32(handle) implemented
RpcRevertToSelf i32() implemented
RpcRevertToSelfEx i32(handle) implemented
I_RpcBindingInqTransportType i32(handle,ptr) implemented
RpcIfInqId i32(ptr,ptr) implemented
RpcRaiseException void(u32) implemented
RpcExceptionFilter i32(u32) implemented
I_RpcExceptionFilter i32(u32) implemented
I_RpcMapWin32Status i32(i32) implemented
RpcServerRegisterIf i32(ptr,ptr,ptr) implemented
RpcServerRegisterIfEx i32(ptr,ptr,ptr,u32,u32,ptr) partial
RpcServerRegisterIf2 i32(ptr,ptr,ptr,u32,u32,u32,ptr) partial
RpcServerRegisterIf3 i32(ptr,ptr,ptr,u32,u32,u32,ptr,ptr) partial
RpcServerUnregisterIf i32(ptr,ptr,u32) partial
RpcServerUnregisterIfEx i32(ptr,ptr,i32) partial
RpcServerUseProtseqEpW i32(wstr,u32,wstr,ptr) partial
RpcServerUseProtseqEpA i32(str,u32,str,ptr) partial
RpcServerUseProtseqEpExW i32(wstr,u32,wstr,ptr,ptr) partial
RpcServerUseProtseqEpExA i32(str,u32,str,ptr,ptr) partial
RpcServerUseProtseqW i32(wstr,u32,ptr) partial
RpcServerUseProtseqA i32(str,u32,ptr) partial
RpcServerUseAllProtseqs i32(u32,ptr) partial
RpcServerUseProtseqIfW i32(wstr,u32,ptr,ptr) implemented
RpcServerUseProtseqIfA i32(str,u32,ptr,ptr) implemented
RpcServerUseAllProtseqsIf i32(u32,ptr,ptr) partial
RpcServerListen i32(u32,u32,u32) implemented
RpcMgmtWaitServerListen i32() implemented
RpcMgmtStopServerListening i32(handle) partial
RpcMgmtIsServerListening i32(handle) implemented
RpcMgmtEnableIdleCleanup i32() implemented
RpcMgmtSetServerStackSize i32(u32) partial
RpcServerInqBindings i32(ptr) implemented
RpcEpRegisterW i32(ptr,ptr,ptr,ptr) partial
RpcEpRegisterA i32(ptr,ptr,ptr,ptr) partial
RpcEpRegisterNoReplaceW i32(ptr,ptr,ptr,ptr) partial
RpcEpRegisterNoReplaceA i32(ptr,ptr,ptr,ptr) partial
RpcEpUnregister i32(ptr,ptr,ptr) partial
RpcEpResolveBinding i32(handle,ptr) implemented
RpcServerRegisterAuthInfoW i32(ptr,u32,ptr,ptr) partial
RpcServerRegisterAuthInfoA i32(ptr,u32,ptr,ptr) partial
RpcServerInqCallAttributesW i32(handle,ptr) partial
RpcServerInqCallAttributesA i32(handle,ptr) partial
RpcCancelThread i32(handle) partial
RpcCancelThreadEx i32(handle,i32) partial
RpcMgmtSetCancelTimeout i32(i32) implemented
RpcTestCancel i32() implemented
RpcServerTestCancel i32(handle) implemented
I_RpcGetBuffer i32(ptr) implemented
I_RpcFreeBuffer i32(ptr) implemented
I_RpcSendReceive i32(ptr) implemented
RpcSsAllocate ptr(u64) partial
RpcSsFree void(ptr) implemented
RpcSmAllocate ptr(u64,ptr) partial
RpcSmFree i32(ptr) implemented
RpcSsEnableAllocate void() implemented
RpcSsDisableAllocate void() implemented
RpcSmEnableAllocate i32() implemented
RpcSmDisableAllocate i32() implemented
RpcSmDestroyClientContext i32(ptr) implemented
RpcSsDestroyClientContext void(ptr) implemented
RpcSsGetContextBinding i32(handle,ptr) implemented
RpcSsDontSerializeContext void() implemented
RpcSsContextLockExclusive i32(handle,handle) implemented
RpcSsContextLockShared i32(handle,handle) implemented
RpcServerYield void() implemented
I_RpcAllocate ptr(u32) implemented
I_RpcFree void(ptr) implemented
I_RpcGetCurrentCallHandle handle() implemented
RpcServerInqBindingHandle i32(ptr) implemented
RpcServerInqDefaultPrincNameW i32(u32,ptr) implemented
RpcServerInqDefaultPrincNameA i32(u32,ptr) implemented
RpcAsyncInitializeHandle i32(ptr,u32) partial
RpcAsyncGetCallStatus i32(ptr) partial
RpcAsyncCompleteCall i32(ptr,ptr) partial
RpcAsyncAbortCall i32(ptr,u32) partial
RpcAsyncCancelCall i32(ptr,bool) partial
RpcErrorStartEnumeration i32(ptr) implemented
RpcErrorGetNextRecord i32(ptr,ptr,ptr) implemented
RpcErrorEndEnumeration i32(ptr) implemented
RpcErrorResetEnumeration i32(ptr) implemented
RpcErrorGetNumberOfRecords i32(ptr,ptr) implemented
RpcErrorClearInformation void() implemented

module ndr rpcndr
NdrClientCall2 i64(ptr,ptr) partial
NdrClientCall3 i64(ptr,u32,ptr) partial
NdrAsyncClientCall i64(ptr,ptr) partial
NdrServerCall2 void(ptr) partial
NdrServerCallAll void(ptr) partial
NdrAsyncServerCall void(ptr) partial
NdrOleAllocate ptr(u64) implemented
NdrOleFree void(ptr) implemented

module proxy rpcndr
NdrDllGetClassObject i32(ptr,ptr,ptr,ptr,ptr,ptr) partial
NdrDllCanUnloadNow i32(ptr) partial
NdrDllRegisterProxy i32(handle,ptr,ptr) partial
NdrDllUnregisterProxy i32(handle,ptr,ptr) partial
IUnknown_QueryInterface_Proxy i32(ptr,ptr,ptr) implemented
IUnknown_AddRef_Proxy u32(ptr) implemented
IUnknown_Release_Proxy u32(ptr) implemented
# No proxy or stub is made, so nothing calls these: a DLL of proxies has them in its tables.
CStdStubBuffer_QueryInterface i32(ptr,ptr,ptr) stub 0x800706E4 - -
CStdStubBuffer_AddRef i32(ptr) stub 0 - -
CStdStubBuffer_Connect i32(ptr,ptr) stub 0x800706E4 - -
CStdStubBuffer_Disconnect void(ptr) stub 0 - -
CStdStubBuffer_Invoke i32(ptr,ptr,ptr) stub 0x800706E4 - -
CStdStubBuffer_IsIIDSupported i32(ptr,ptr) stub 0x800706E4 - -
CStdStubBuffer_CountRefs i32(ptr) stub 0 - -
CStdStubBuffer_DebugServerQueryInterface i32(ptr,ptr) stub 0x800706E4 - -
CStdStubBuffer_DebugServerRelease void(ptr,ptr) stub 0 - -
NdrCStdStubBuffer_Release i32(ptr,ptr) stub 0 - -
NdrCStdStubBuffer2_Release i32(ptr,ptr) stub 0 - -
NdrStubCall2 i32(ptr,ptr,ptr,ptr) stub 0x800706E4 - -
NdrStubForwardingFunction void(ptr,ptr,ptr,ptr) stub 0 - -
ObjectStublessClient3 i32(ptr,ptr,ptr,ptr) stub 0x800706E4 - -
ObjectStublessClient4 i32(ptr,ptr,ptr,ptr) stub 0x800706E4 - -
ObjectStublessClient5 i32(ptr,ptr,ptr,ptr) stub 0x800706E4 - -
ObjectStublessClient6 i32(ptr,ptr,ptr,ptr) stub 0x800706E4 - -
ObjectStublessClient7 i32(ptr,ptr,ptr,ptr) stub 0x800706E4 - -
ObjectStublessClient8 i32(ptr,ptr,ptr,ptr) stub 0x800706E4 - -
ObjectStublessClient9 i32(ptr,ptr,ptr,ptr) stub 0x800706E4 - -
ObjectStublessClient10 i32(ptr,ptr,ptr,ptr) stub 0x800706E4 - -
ObjectStublessClient11 i32(ptr,ptr,ptr,ptr) stub 0x800706E4 - -
ObjectStublessClient12 i32(ptr,ptr,ptr,ptr) stub 0x800706E4 - -
ObjectStublessClient13 i32(ptr,ptr,ptr,ptr) stub 0x800706E4 - -
ObjectStublessClient14 i32(ptr,ptr,ptr,ptr) stub 0x800706E4 - -
ObjectStublessClient15 i32(ptr,ptr,ptr,ptr) stub 0x800706E4 - -
ObjectStublessClient16 i32(ptr,ptr,ptr,ptr) stub 0x800706E4 - -
ObjectStublessClient17 i32(ptr,ptr,ptr,ptr) stub 0x800706E4 - -
ObjectStublessClient18 i32(ptr,ptr,ptr,ptr) stub 0x800706E4 - -
ObjectStublessClient19 i32(ptr,ptr,ptr,ptr) stub 0x800706E4 - -
ObjectStublessClient20 i32(ptr,ptr,ptr,ptr) stub 0x800706E4 - -
ObjectStublessClient21 i32(ptr,ptr,ptr,ptr) stub 0x800706E4 - -
ObjectStublessClient22 i32(ptr,ptr,ptr,ptr) stub 0x800706E4 - -
ObjectStublessClient23 i32(ptr,ptr,ptr,ptr) stub 0x800706E4 - -
ObjectStublessClient24 i32(ptr,ptr,ptr,ptr) stub 0x800706E4 - -
ObjectStublessClient25 i32(ptr,ptr,ptr,ptr) stub 0x800706E4 - -
ObjectStublessClient26 i32(ptr,ptr,ptr,ptr) stub 0x800706E4 - -
ObjectStublessClient27 i32(ptr,ptr,ptr,ptr) stub 0x800706E4 - -
ObjectStublessClient28 i32(ptr,ptr,ptr,ptr) stub 0x800706E4 - -
ObjectStublessClient29 i32(ptr,ptr,ptr,ptr) stub 0x800706E4 - -
ObjectStublessClient30 i32(ptr,ptr,ptr,ptr) stub 0x800706E4 - -
ObjectStublessClient31 i32(ptr,ptr,ptr,ptr) stub 0x800706E4 - -
ObjectStublessClient32 i32(ptr,ptr,ptr,ptr) stub 0x800706E4 - -
NdrProxyForwardingFunction3 i32(ptr,ptr,ptr,ptr) stub 0x800706E4 - -
NdrProxyForwardingFunction4 i32(ptr,ptr,ptr,ptr) stub 0x800706E4 - -
NdrProxyForwardingFunction5 i32(ptr,ptr,ptr,ptr) stub 0x800706E4 - -
NdrProxyForwardingFunction6 i32(ptr,ptr,ptr,ptr) stub 0x800706E4 - -
NdrProxyForwardingFunction7 i32(ptr,ptr,ptr,ptr) stub 0x800706E4 - -
NdrProxyForwardingFunction8 i32(ptr,ptr,ptr,ptr) stub 0x800706E4 - -
NdrProxyForwardingFunction9 i32(ptr,ptr,ptr,ptr) stub 0x800706E4 - -
NdrProxyForwardingFunction10 i32(ptr,ptr,ptr,ptr) stub 0x800706E4 - -
NdrProxyForwardingFunction11 i32(ptr,ptr,ptr,ptr) stub 0x800706E4 - -
NdrProxyForwardingFunction12 i32(ptr,ptr,ptr,ptr) stub 0x800706E4 - -
NdrProxyForwardingFunction13 i32(ptr,ptr,ptr,ptr) stub 0x800706E4 - -
NdrProxyForwardingFunction14 i32(ptr,ptr,ptr,ptr) stub 0x800706E4 - -
NdrProxyForwardingFunction15 i32(ptr,ptr,ptr,ptr) stub 0x800706E4 - -
NdrProxyForwardingFunction16 i32(ptr,ptr,ptr,ptr) stub 0x800706E4 - -
NdrProxyForwardingFunction17 i32(ptr,ptr,ptr,ptr) stub 0x800706E4 - -
NdrProxyForwardingFunction18 i32(ptr,ptr,ptr,ptr) stub 0x800706E4 - -
NdrProxyForwardingFunction19 i32(ptr,ptr,ptr,ptr) stub 0x800706E4 - -
NdrProxyForwardingFunction20 i32(ptr,ptr,ptr,ptr) stub 0x800706E4 - -
NdrProxyForwardingFunction21 i32(ptr,ptr,ptr,ptr) stub 0x800706E4 - -
NdrProxyForwardingFunction22 i32(ptr,ptr,ptr,ptr) stub 0x800706E4 - -
NdrProxyForwardingFunction23 i32(ptr,ptr,ptr,ptr) stub 0x800706E4 - -
NdrProxyForwardingFunction24 i32(ptr,ptr,ptr,ptr) stub 0x800706E4 - -
NdrProxyForwardingFunction25 i32(ptr,ptr,ptr,ptr) stub 0x800706E4 - -
NdrProxyForwardingFunction26 i32(ptr,ptr,ptr,ptr) stub 0x800706E4 - -
NdrProxyForwardingFunction27 i32(ptr,ptr,ptr,ptr) stub 0x800706E4 - -
NdrProxyForwardingFunction28 i32(ptr,ptr,ptr,ptr) stub 0x800706E4 - -
NdrProxyForwardingFunction29 i32(ptr,ptr,ptr,ptr) stub 0x800706E4 - -
NdrProxyForwardingFunction30 i32(ptr,ptr,ptr,ptr) stub 0x800706E4 - -
NdrProxyForwardingFunction31 i32(ptr,ptr,ptr,ptr) stub 0x800706E4 - -
NdrProxyForwardingFunction32 i32(ptr,ptr,ptr,ptr) stub 0x800706E4 - -

# The objects' methods.
same ole32.dll MastObject_QueryInterface MastObject_AddRef MastObject_Release

module rpc
MastRpc_Listen i32(handle) implemented -
MastRpc_Serve i32(handle) implemented -

module proxy
MastPsFactory_CreateProxy i32(ptr,ptr,ptr,ptr,ptr) implemented -
MastPsFactory_CreateStub i32(ptr,ptr,ptr,ptr) implemented -
data MastRpcTables 1536
