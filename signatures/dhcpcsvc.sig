# dhcpcsvc.dll: the DHCP client. The Mac's doesn't tell its options: ERROR_FILE_NOT_FOUND.
dll dhcpcsvc.dll 0x189A00000

module small dhcpcsdk
DhcpCApiInitialize u32(ptr) implemented
DhcpCApiCleanup void() implemented
DhcpRequestParams u32(u32,ptr,wstr,ptr,ptr,ptr,ptr,ptr,wstr) stub 2 -
