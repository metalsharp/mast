# dnsapi.dll: queries of names.
dll dnsapi.dll 0x188600000

module images windns
DnsQuery_W i32(wstr,u16,u32,ptr,ptr,ptr) partial
DnsFree void(ptr,u32) implemented
