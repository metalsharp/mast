# iphlpapi.dll: the IP Helper, on the host's interfaces and the Mac's settings of the network. Changes after the first notification aren't told yet.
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
NotifyIpInterfaceChange u32(u16,ptr,ptr,bool,ptr) implemented
NotifyUnicastIpAddressChange u32(u16,ptr,ptr,bool,ptr) implemented
NotifyRouteChange2 u32(u16,ptr,ptr,bool,ptr) implemented
CancelMibChangeNotify2 u32(handle) implemented
MastNotifyStart u32(ptr) implemented

module netwatch netioapi
MastNotifyNews u32(ptr) implemented

module net_more icmpapi
IcmpCreateFile handle() implemented
IcmpCloseHandle bool(handle) implemented
IcmpSendEcho u32(handle,u32,ptr,u16,ptr,ptr,u32,u32) partial
IcmpSendEcho2 u32(handle,handle,ptr,ptr,u32,ptr,u16,ptr,ptr,u32,u32) partial
IcmpParseReplies u32(ptr,u32) implemented

module net_more iphlpapi
NotifyAddrChange u32(ptr,ptr) implemented
NotifyRouteChange u32(ptr,ptr) implemented
CancelIPChangeNotify bool(ptr) implemented
GetInterfaceInfo u32(ptr,ptr) implemented
GetIfEntry u32(ptr) implemented
GetExtendedTcpTable u32(ptr,ptr,bool,u32,i32,u32) partial
GetExtendedUdpTable u32(ptr,ptr,bool,u32,i32,u32) partial
GetTcpTable u32(ptr,ptr,bool) partial
GetUdpTable u32(ptr,ptr,bool) partial
# The leases of addresses are the Mac's to ask for: ERROR_NOT_SUPPORTED.
IpReleaseAddress u32(ptr) stub 50 -
IpRenewAddress u32(ptr) stub 50 -

module net_more netioapi
GetCurrentThreadCompartmentId u32() implemented
SetCurrentThreadCompartmentId u32(u32) implemented

module net_rest iphlpapi
GetIfTable u32(ptr,ptr,bool) implemented
GetIpForwardTable u32(ptr,ptr,bool) partial
GetBestRoute u32(u32,u32,ptr) partial
GetIpNetTable u32(ptr,ptr,bool) partial
GetTcpTable2 u32(ptr,ptr,bool) implemented
GetTcp6Table u32(ptr,ptr,bool) implemented
GetTcp6Table2 u32(ptr,ptr,bool) implemented
GetUdp6Table u32(ptr,ptr,bool) implemented
GetTcpStatistics u32(ptr) partial
GetTcpStatisticsEx u32(ptr,u32) partial
GetTcpStatisticsEx2 u32(ptr,u32) stub 50 -
GetUdpStatistics u32(ptr) partial
GetUdpStatisticsEx u32(ptr,u32) partial
GetUdpStatisticsEx2 u32(ptr,u32) stub 50 -
GetIpStatistics u32(ptr) partial
GetIpStatisticsEx u32(ptr,u32) partial
GetIcmpStatistics u32(ptr) partial
GetIcmpStatisticsEx u32(ptr,u32) partial
GetPerAdapterInfo u32(u32,ptr,ptr) partial
GetAdapterIndex u32(wstr,ptr) implemented
GetFriendlyIfIndex u32(u32) implemented
GetUniDirectionalAdapterInfo u32(ptr,ptr) stub 232 -
SendARP u32(u32,u32,ptr,ptr) partial
GetIpErrorString u32(u32,ptr,ptr) implemented
ParseNetworkString u32(wstr,u32,ptr,ptr,ptr) implemented
GetRTTAndHopCount bool(u32,ptr,u32,ptr) stub 0 -
GetTeredoPort u32(ptr) stub 1168 - netioapi
AddIPAddress u32(u32,u32,u32,ptr,ptr) stub 5 -
DeleteIPAddress u32(u32) stub 5 -
CreateIpForwardEntry u32(ptr) stub 5 -
SetIpForwardEntry u32(ptr) stub 5 -
DeleteIpForwardEntry u32(ptr) stub 5 -
CreateIpNetEntry u32(ptr) stub 5 -
SetIpNetEntry u32(ptr) stub 5 -
DeleteIpNetEntry u32(ptr) stub 5 -
FlushIpNetTable u32(u32) stub 5 -
CreateProxyArpEntry u32(u32,u32,u32) stub 5 -
DeleteProxyArpEntry u32(u32,u32,u32) stub 5 -
SetIfEntry u32(ptr) stub 5 -
SetIpStatistics u32(ptr) stub 5 -
SetIpStatisticsEx u32(ptr,u32) stub 5 -
SetIpTTL u32(u32) stub 5 -
SetTcpEntry u32(ptr) stub 5 -
EnableRouter u32(ptr,ptr) stub 5 -
UnenableRouter u32(ptr,ptr) stub 5 -
DisableMediaSense u32(ptr,ptr) stub 50 -
RestoreMediaSense u32(ptr,ptr) stub 50 -
NotifySecurityHealthChange u32(ptr,ptr,ptr) stub 50 - -
CancelSecurityHealthChangeNotify u32(ptr) stub 50 - -
GetOwnerModuleFromTcpEntry u32(ptr,i32,ptr,ptr) stub 1168 -
GetOwnerModuleFromTcp6Entry u32(ptr,i32,ptr,ptr) stub 1168 -
GetOwnerModuleFromUdpEntry u32(ptr,i32,ptr,ptr) stub 1168 -
GetOwnerModuleFromUdp6Entry u32(ptr,i32,ptr,ptr) stub 1168 -
GetPerTcpConnectionEStats u32(ptr,i32,ptr,u32,u32,ptr,u32,u32,ptr,u32,u32) stub 50 -
GetPerTcp6ConnectionEStats u32(ptr,i32,ptr,u32,u32,ptr,u32,u32,ptr,u32,u32) stub 50 -
SetPerTcpConnectionEStats u32(ptr,i32,ptr,u32,u32,u32) stub 5 -
SetPerTcp6ConnectionEStats u32(ptr,i32,ptr,u32,u32,u32) stub 5 -
CreatePersistentTcpPortReservation u32(u16,u16,ptr) stub 5 -
CreatePersistentUdpPortReservation u32(u16,u16,ptr) stub 5 -
DeletePersistentTcpPortReservation u32(u16,u16) stub 5 -
DeletePersistentUdpPortReservation u32(u16,u16) stub 5 -
LookupPersistentTcpPortReservation u32(u16,u16,ptr) stub 1168 -
LookupPersistentUdpPortReservation u32(u16,u16,ptr) stub 1168 -
PfCreateInterface u32(u32,i32,i32,bool,bool,ptr) stub 50 - fltdefs
PfDeleteInterface u32(handle) stub 50 - fltdefs
PfAddFiltersToInterface u32(handle,u32,ptr,u32,ptr,ptr) stub 50 - fltdefs
PfRemoveFiltersFromInterface u32(handle,u32,ptr,u32,ptr) stub 50 - fltdefs
PfRemoveFilterHandles u32(handle,u32,ptr) stub 50 - fltdefs
PfUnBindInterface u32(handle) stub 50 - fltdefs
PfBindInterfaceToIndex u32(handle,u32,i32,ptr) stub 50 - fltdefs
PfBindInterfaceToIPAddress u32(handle,i32,ptr) stub 50 - fltdefs
PfRebindFilters u32(handle,ptr) stub 50 - fltdefs
PfAddGlobalFilterToInterface u32(handle,i32) stub 50 - fltdefs
PfRemoveGlobalFilterFromInterface u32(handle,i32) stub 50 - fltdefs
PfMakeLog u32(handle) stub 50 - fltdefs
PfSetLogBuffer u32(ptr,u32,u32,u32,ptr,ptr,ptr) stub 50 - fltdefs
PfDeleteLog u32() stub 50 - fltdefs
PfGetInterfaceStatistics u32(handle,ptr,ptr,bool) stub 50 - fltdefs
PfTestPacket u32(handle,handle,u32,ptr,ptr) stub 50 - fltdefs

module net_rest netioapi
GetIpForwardTable2 u32(u16,ptr) partial
GetIpNetTable2 u32(u16,ptr) partial
GetUnicastIpAddressEntry u32(ptr) implemented
InitializeUnicastIpAddressEntry void(ptr) implemented
InitializeIpForwardEntry void(ptr) implemented
ConvertLengthToIpv4Mask u32(u32,ptr) implemented
ConvertIpv4MaskToLength u32(u32,ptr) implemented
GetNetworkConnectivityHint u32(ptr) implemented
GetNetworkConnectivityHintForInterface u32(u32,ptr) implemented
NotifyNetworkConnectivityHintChange u32(ptr,ptr,bool,ptr) stub 50 -
GetIpForwardEntry2 u32(ptr) stub 1168 -
CreateIpForwardEntry2 u32(ptr) stub 5 -
SetIpForwardEntry2 u32(ptr) stub 5 -
DeleteIpForwardEntry2 u32(ptr) stub 5 -
GetIpNetEntry2 u32(ptr) stub 1168 -
CreateIpNetEntry2 u32(ptr) stub 5 -
SetIpNetEntry2 u32(ptr) stub 5 -
DeleteIpNetEntry2 u32(ptr) stub 5 -
ResolveIpNetEntry2 u32(ptr,ptr) stub 67 -
FlushIpNetTable2 u32(u16,u32) stub 5 -
CreateUnicastIpAddressEntry u32(ptr) stub 5 -
SetUnicastIpAddressEntry u32(ptr) stub 5 -
DeleteUnicastIpAddressEntry u32(ptr) stub 5 -
CreateAnycastIpAddressEntry u32(ptr) stub 5 -
DeleteAnycastIpAddressEntry u32(ptr) stub 5 -
GetAnycastIpAddressEntry u32(ptr) stub 1168 -
GetAnycastIpAddressTable u32(u16,ptr) stub 1168 -
GetMulticastIpAddressEntry u32(ptr) stub 1168 -
GetMulticastIpAddressTable u32(u16,ptr) stub 1168 -
SetIpInterfaceEntry u32(ptr) stub 5 -
GetIpInterfaceTable u32(u16,ptr) stub 50 -
GetIfStackTable u32(ptr) stub 1168 -
GetInvertedIfStackTable u32(ptr) stub 1168 -
GetIpPathEntry u32(ptr) stub 1168 -
GetIpPathTable u32(u16,ptr) stub 1168 -
FlushIpPathTable u32(u16) stub 5 -
GetIpNetworkConnectionBandwidthEstimates u32(u32,u16,ptr) stub 1168 -
NotifyStableUnicastIpAddressTable u32(u16,ptr,ptr,ptr,ptr) stub 50 -
NotifyTeredoPortChange u32(ptr,ptr,bool,ptr) stub 50 -
CreateSortedAddressPairs u32(ptr,u32,ptr,u32,u32,ptr,ptr) stub 50 -
GetDefaultCompartmentId u32() stub 1 -
GetSessionCompartmentId u32(u32) stub 1 -
SetSessionCompartmentId u32(u32,u32) stub 5 -
GetJobCompartmentId u32(handle) stub 1 -
SetJobCompartmentId u32(handle,u32) stub 5 -
GetDnsSettings u32(ptr) stub 50 -
SetDnsSettings u32(ptr) stub 5 -
FreeDnsSettings void(ptr) stub 0 -
FreeInterfaceDnsSettings void(ptr) stub 0 -

module net_rest icmpapi
IcmpSendEcho2Ex u32(handle,handle,ptr,ptr,u32,u32,ptr,u16,ptr,ptr,u32,u32) partial
Icmp6CreateFile handle() stub 0xFFFFFFFFFFFFFFFF 50
Icmp6SendEcho2 u32(handle,handle,ptr,ptr,ptr,ptr,ptr,u16,ptr,ptr,u32,u32) stub 0 50
Icmp6ParseReplies u32(ptr,u32) stub 0 -

module net_rest netioapi
ConvertCompartmentGuidToId u32(ptr,ptr) stub 1168 -
ConvertCompartmentIdToGuid u32(u32,ptr) stub 1168 -
# Windows' iphlpapi.dll exports SetAdapterIpAddress without a page that documents it. Metal Gear Online 2's system.dll looks for it
# with GetProcAddress before it lists the adapters, and stops with its error 5-1520-0400 when it isn't there; it wasn't seen to call it.
# The five arguments are as it is commonly declared. It sets nothing: ERROR_NOT_SUPPORTED.
SetAdapterIpAddress u32(str,i32,u32,u32,u32) stub 0x32 -
