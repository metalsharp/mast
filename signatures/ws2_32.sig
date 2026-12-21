# ws2_32.dll: Windows Sockets. There is no network yet: starting it fails with WSASYSNOTREADY, and each call fails
# as it does before WSAStartup.
dll ws2_32.dll 0x182400000

module k_base winsock2
WSAStartup i32(u16,ptr) stub 10091 -
WSACleanup i32() stub 0xFFFFFFFF 10093
WSAGetLastError = kernelbase.GetLastError
socket u64(i32,i32,i32) stub 0xFFFFFFFFFFFFFFFF 10093
accept u64(u64,ptr,ptr) stub 0xFFFFFFFFFFFFFFFF 10093
bind i32(u64,ptr,i32) stub 0xFFFFFFFF 10093
connect i32(u64,ptr,i32) stub 0xFFFFFFFF 10093
listen i32(u64,i32) stub 0xFFFFFFFF 10093
closesocket i32(u64) stub 0xFFFFFFFF 10093
WSAPoll i32(ptr,u32,i32) stub 0xFFFFFFFF 10093
