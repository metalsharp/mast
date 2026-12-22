# ws2_32.dll: Windows Sockets 2, on the Mac's BSD sockets. See runtime/src/winsock.rt. The exports of Winsock 1.1
# keep the ordinals that its public specification gives them, as programs import them by number.
dll ws2_32.dll 0x182400000

module winsock winsock
accept u64(u64,ptr,ptr) @1 implemented
bind i32(u64,ptr,i32) @2 implemented
closesocket i32(u64) @3 implemented
connect i32(u64,ptr,i32) @4 implemented
getpeername i32(u64,ptr,ptr) @5 implemented
getsockname i32(u64,ptr,ptr) @6 implemented
getsockopt i32(u64,i32,i32,ptr,ptr) @7 implemented
htonl u32(u32) @8 conformant
htons u16(u16) @9 conformant
ioctlsocket i32(u64,i32,ptr) @10 implemented
inet_addr u32(str) @11 conformant
inet_ntoa ptr(u32) @12 conformant
listen i32(u64,i32) @13 implemented
ntohl u32(u32) @14 conformant
ntohs u16(u16) @15 conformant
recv i32(u64,ptr,i32,i32) @16 implemented
recvfrom i32(u64,ptr,i32,i32,ptr,ptr) @17 implemented
select i32(i32,ptr,ptr,ptr,ptr) @18 implemented
send i32(u64,ptr,i32,i32) @19 implemented
sendto i32(u64,ptr,i32,i32,ptr,i32) @20 implemented
setsockopt i32(u64,i32,i32,ptr,i32) @21 implemented
shutdown i32(u64,i32) @22 implemented
socket u64(i32,i32,i32) @23 implemented
gethostbyaddr ptr(ptr,i32,i32) @51 implemented
gethostbyname ptr(str) @52 implemented
getprotobyname ptr(str) @53 implemented
getprotobynumber ptr(i32) @54 implemented
getservbyname ptr(str,str) @55 implemented
getservbyport ptr(i32,str) @56 implemented
gethostname i32(ptr,i32) @57 implemented
WSAGetLastError i32() @111 conformant
WSASetLastError void(i32) @112 conformant
WSAIsBlocking bool() @114 conformant
WSAStartup i32(u16,ptr) @115 implemented
WSACleanup i32() @116 implemented
__WSAFDIsSet i32(u64,ptr) @151 conformant
WSAAccept u64(u64,ptr,ptr,ptr,u64) partial
WSAConnect i32(u64,ptr,i32,ptr,ptr,ptr,ptr) partial
WSASocketW u64(i32,i32,i32,ptr,u32,u32) implemented
WSASocketA u64(i32,i32,i32,ptr,u32,u32) implemented
WSARecv i32(u64,ptr,u32,ptr,ptr,ptr,ptr) implemented
WSARecvFrom i32(u64,ptr,u32,ptr,ptr,ptr,ptr,ptr,ptr) implemented
WSASend i32(u64,ptr,u32,ptr,u32,ptr,ptr) implemented
WSASendTo i32(u64,ptr,u32,ptr,u32,ptr,i32,ptr,ptr) implemented
WSAGetOverlappedResult bool(u64,ptr,ptr,bool,ptr) implemented
WSAIoctl i32(u64,u32,ptr,u32,ptr,u32,ptr,ptr,ptr) implemented
WSAPoll i32(ptr,u32,i32) implemented
WSAEventSelect i32(u64,handle,i32) implemented
WSAEnumNetworkEvents i32(u64,handle,ptr) implemented
WSACreateEvent handle() implemented
WSACloseEvent = kernelbase.CloseHandle
WSASetEvent = kernelbase.SetEvent
WSAResetEvent = kernelbase.ResetEvent
WSAWaitForMultipleEvents = kernelbase.WaitForMultipleObjectsEx
WSADuplicateSocketW i32(u64,u32,ptr) implemented
WSADuplicateSocketA i32(u64,u32,ptr) implemented
WSAHtonl i32(u64,u32,ptr) conformant
WSANtohl i32(u64,u32,ptr) conformant
WSAHtons i32(u64,u16,ptr) conformant
WSANtohs i32(u64,u16,ptr) conformant
WSAAddressToStringW i32(ptr,u32,ptr,ptr,ptr) implemented
WSAAddressToStringA i32(ptr,u32,ptr,ptr,ptr) implemented
WSAStringToAddressW i32(wstr,i32,ptr,ptr,ptr) implemented
WSAStringToAddressA i32(str,i32,ptr,ptr,ptr) implemented

module winsock ws2tcpip
getaddrinfo i32(str,str,ptr,ptr) implemented
GetAddrInfoW i32(wstr,wstr,ptr,ptr) implemented
freeaddrinfo void(ptr) implemented
FreeAddrInfoW void(ptr) implemented
getnameinfo i32(ptr,i32,ptr,u32,ptr,u32,i32) implemented
GetNameInfoW i32(ptr,i32,ptr,u32,ptr,u32,i32) implemented
inet_pton i32(i32,str,ptr) implemented
InetPtonW i32(i32,wstr,ptr) implemented
inet_ntop ptr(i32,ptr,ptr,u64) implemented
InetNtopW ptr(i32,ptr,ptr,u64) implemented
GetHostNameW i32(ptr,i32) implemented

module winsock mswsock
AcceptEx bool(u64,u64,ptr,u32,u32,u32,ptr,ptr) implemented
GetAcceptExSockaddrs void(ptr,u32,u32,u32,ptr,ptr,ptr,ptr) implemented
ConnectEx bool(u64,ptr,i32,ptr,u32,ptr,ptr) implemented
DisconnectEx bool(u64,ptr,u32,u32) implemented

module net_more winsock2
WSAAsyncSelect i32(u64,handle,u32,i32) @101 implemented winsock
WSAAsyncGetHostByName handle(handle,u32,str,ptr,i32) @103 partial winsock
WSACancelAsyncRequest i32(handle) @108 implemented winsock
WSASendDisconnect i32(u64,ptr) implemented
WSASendMsg i32(u64,ptr,u32,ptr,ptr,ptr) partial
WSALookupServiceBeginW i32(ptr,u32,ptr) partial
WSALookupServiceNextW i32(handle,u32,ptr,ptr) partial
WSALookupServiceEnd i32(handle) implemented
WSASetServiceW i32(ptr,i32,u32) partial
WSAEnumNameSpaceProvidersW i32(ptr,ptr) implemented
WSAEnumProtocolsW i32(ptr,ptr,ptr) implemented
WSAEnumProtocolsA i32(ptr,ptr,ptr) implemented
MastAsyncSelect u32(ptr) implemented

module net_more ws2spi
WSCEnumProtocols i32(ptr,ptr,ptr,ptr) implemented
WSCGetProviderPath i32(ptr,ptr,ptr,ptr) implemented

module net_more ws2tcpip
GetAddrInfoExW i32(wstr,wstr,u32,ptr,ptr,ptr,ptr,ptr,ptr,ptr) partial
FreeAddrInfoExW void(ptr) implemented
GetAddrInfoExCancel i32(ptr) implemented
GetAddrInfoExOverlappedResult i32(ptr) implemented
