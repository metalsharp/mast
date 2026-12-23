# wsock32.dll: Windows Sockets 1.1: ws2_32's functions, with the ordinals of its specification: three aren't ws2_32's.
dll wsock32.dll 0x18A000000

module small winsock
getsockopt i32(u64,i32,i32,ptr,ptr) @7 implemented
setsockopt i32(u64,i32,i32,ptr,i32) @21 implemented
WSARecvEx i32(u64,ptr,i32,ptr) partial https://learn.microsoft.com/en-us/windows/win32/api/mswsock/nf-mswsock-wsarecvex
accept = ws2_32.accept @1
bind = ws2_32.bind @2
closesocket = ws2_32.closesocket @3
connect = ws2_32.connect @4
getpeername = ws2_32.getpeername @5
getsockname = ws2_32.getsockname @6
htonl = ws2_32.htonl @8
htons = ws2_32.htons @9
ioctlsocket = ws2_32.ioctlsocket @12
inet_addr = ws2_32.inet_addr @10
inet_ntoa = ws2_32.inet_ntoa @11
listen = ws2_32.listen @13
ntohl = ws2_32.ntohl @14
ntohs = ws2_32.ntohs @15
recv = ws2_32.recv @16
recvfrom = ws2_32.recvfrom @17
select = ws2_32.select @18
send = ws2_32.send @19
sendto = ws2_32.sendto @20
shutdown = ws2_32.shutdown @22
socket = ws2_32.socket @23
gethostbyaddr = ws2_32.gethostbyaddr @51
gethostbyname = ws2_32.gethostbyname @52
getprotobyname = ws2_32.getprotobyname @53
getprotobynumber = ws2_32.getprotobynumber @54
getservbyname = ws2_32.getservbyname @55
getservbyport = ws2_32.getservbyport @56
gethostname = ws2_32.gethostname @57
WSAGetLastError = ws2_32.WSAGetLastError @111
WSASetLastError = ws2_32.WSASetLastError @112
WSAIsBlocking = ws2_32.WSAIsBlocking @114
WSAStartup = ws2_32.WSAStartup @115
WSACleanup = ws2_32.WSACleanup @116
__WSAFDIsSet = ws2_32.__WSAFDIsSet @151
WSAAsyncSelect = ws2_32.WSAAsyncSelect @101
WSAAsyncGetHostByName = ws2_32.WSAAsyncGetHostByName @103
WSACancelAsyncRequest = ws2_32.WSACancelAsyncRequest @108
AcceptEx = ws2_32.AcceptEx @1141
GetAcceptExSockaddrs = ws2_32.GetAcceptExSockaddrs @1142
TransmitFile = ws2_32.TransmitFile @1140
