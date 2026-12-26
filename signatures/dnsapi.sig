# dnsapi.dll: queries of names.
dll dnsapi.dll 0x188600000

module images windns
DnsQuery_W i32(wstr,u16,u32,ptr,ptr,ptr) partial
DnsQuery_A i32(str,u16,u32,ptr,ptr,ptr) partial
DnsQuery_UTF8 i32(ptr,u16,u32,ptr,ptr,ptr) partial
DnsQueryEx i32(ptr,ptr,ptr) partial
DnsCancelQuery i32(ptr) implemented
DnsFree void(ptr,u32) implemented
DnsRecordListFree void(ptr,u32) implemented
DnsFlushResolverCache bool() implemented -
DnsNameCompare_W bool(wstr,wstr) implemented
DnsNameCompare_A bool(str,str) implemented
