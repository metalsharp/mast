# netprofm.dll: the Network List Manager, which tells programs whether there is a connection to the internet.
dll netprofm.dll 0x18D200000

module netlist netlistmgr
DllGetClassObject i32(ptr,ptr,ptr) implemented https://learn.microsoft.com/en-us/windows/win32/api/combaseapi/nf-combaseapi-dllgetclassobject
DllCanUnloadNow i32() implemented https://learn.microsoft.com/en-us/windows/win32/api/combaseapi/nf-combaseapi-dllcanunloadnow

# The methods of Mast's own objects.
same ole32.dll MastObject_QueryInterface MastObject_AddRef MastObject_Release
same hnetcfg.dll MastFw_GetTypeInfoCount MastFw_GetTypeInfo MastFw_GetIDsOfNames MastFw_Invoke
MastNet_CreateInstance i32(ptr,ptr,ptr,ptr) implemented -
MastNet_LockServer i32(ptr,bool) implemented -
MastNet_get_IsConnected i32(ptr,ptr) implemented -
MastNet_GetConnectivity i32(ptr,ptr) implemented -
MastNet_GetDomainType i32(ptr,ptr) implemented -
MastNet_GetNetworks i32(ptr,i32,ptr) implemented -
MastNet_GetNetwork i32(ptr,ptr,ptr) implemented -
MastNet_GetNetworkConnections i32(ptr,ptr) implemented -
MastNet_GetNetworkConnection i32(ptr,ptr,ptr) implemented -
MastNet_SetSimulatedProfileInfo i32(ptr,ptr) partial -
MastNet_ClearSimulatedProfileInfo i32(ptr) implemented -
MastNet_GetName i32(ptr,ptr) implemented -
MastNet_Refuse i32(ptr,ptr) partial -
MastNet_GetNetworkId i32(ptr,ptr) implemented -
MastNet_GetTimeCreatedAndConnected i32(ptr,ptr,ptr,ptr,ptr) partial -
MastNet_GetCategory i32(ptr,ptr) implemented -
MastNet_GetOwnNetwork i32(ptr,ptr) implemented -
MastNet_GetConnectionId i32(ptr,ptr) implemented -
MastNet_GetAdapterId i32(ptr,ptr) implemented -
MastNetList_get__NewEnum i32(ptr,ptr) partial -
MastNetList_Next i32(ptr,u32,ptr,ptr) implemented -
MastNetList_Skip i32(ptr,u32) implemented -
MastNetList_Reset i32(ptr) implemented -
MastNetList_Clone i32(ptr,ptr) implemented -
MastNet_GetCost i32(ptr,ptr,ptr) implemented -
MastNet_GetDataPlanStatus i32(ptr,ptr,ptr) implemented -
MastNetLink_GetCost i32(ptr,ptr) implemented -
MastNetLink_GetDataPlanStatus i32(ptr,ptr) implemented -
MastNet_SetDestinationAddresses i32(ptr,u32,ptr,i16) partial -
MastNet_EnumConnectionPoints i32(ptr,ptr) implemented -
MastNet_FindConnectionPoint i32(ptr,ptr,ptr) implemented -
MastNetPoint_GetConnectionInterface i32(ptr,ptr) implemented -
MastNetPoint_GetConnectionPointContainer i32(ptr,ptr) implemented -
MastNetPoint_Advise i32(ptr,ptr,ptr) partial -
MastNetPoint_Unadvise i32(ptr,u32) implemented -
MastNetPoint_EnumConnections i32(ptr,ptr) implemented -
data MastNetTables 5120
