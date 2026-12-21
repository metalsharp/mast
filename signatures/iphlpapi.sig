# iphlpapi.dll: the IP Helper, on the host's interfaces. No servers of names or gateways, which the host doesn't
# tell by interface; changes after the first notification aren't told yet.
dll iphlpapi.dll 0x182E00000

module iphlpapi iphlpapi
GetAdaptersAddresses u32(u32,u32,ptr,ptr,ptr) partial
GetAdaptersInfo u32(ptr,ptr) partial
GetNumberOfInterfaces u32(ptr) implemented
GetIpAddrTable u32(ptr,ptr,bool) implemented
GetNetworkParams u32(ptr,ptr) partial
GetBestInterface u32(u32,ptr) implemented
GetBestInterfaceEx u32(ptr,ptr) implemented
if_nametoindex u32(str) implemented netioapi
if_indextoname ptr(u32,ptr) implemented netioapi
module iphlpapi netioapi
GetIfTable2 u32(ptr) implemented
GetIfTable2Ex u32(u32,ptr) implemented
GetIfEntry2 u32(ptr) implemented
GetIfEntry2Ex u32(u32,ptr) implemented
FreeMibTable void(ptr) implemented
GetUnicastIpAddressTable u32(u16,ptr) implemented
GetIpInterfaceEntry u32(ptr) partial
InitializeIpInterfaceEntry void(ptr) implemented
ConvertInterfaceIndexToLuid u32(u32,ptr) implemented
ConvertInterfaceLuidToIndex u32(ptr,ptr) implemented
ConvertInterfaceLuidToNameW u32(ptr,ptr,u64) implemented
ConvertInterfaceLuidToNameA u32(ptr,ptr,u64) implemented
ConvertInterfaceNameToLuidW u32(wstr,ptr) implemented
ConvertInterfaceNameToLuidA u32(str,ptr) implemented
ConvertInterfaceLuidToAlias u32(ptr,ptr,u64) implemented
ConvertInterfaceAliasToLuid u32(wstr,ptr) implemented
ConvertInterfaceLuidToGuid u32(ptr,ptr) implemented
ConvertInterfaceGuidToLuid u32(ptr,ptr) implemented
GetBestRoute2 u32(ptr,u32,ptr,ptr,u32,ptr,ptr) partial
NotifyIpInterfaceChange u32(u16,ptr,ptr,bool,ptr) partial
NotifyUnicastIpAddressChange u32(u16,ptr,ptr,bool,ptr) partial
NotifyRouteChange2 u32(u16,ptr,ptr,bool,ptr) partial
CancelMibChangeNotify2 u32(handle) implemented
MastNotifyStart u32(ptr) implemented
