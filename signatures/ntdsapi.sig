# ntdsapi.dll: the directory of a domain, which there is none of, and the names of services, which are only text.
dll ntdsapi.dll 0x18BC00000

module directory ntdsapi
DsMakeSpnW u32(wstr,wstr,wstr,u16,wstr,ptr,ptr) implemented
DsMakeSpnA u32(str,str,str,u16,str,ptr,ptr) implemented
DsGetSpnW u32(u32,wstr,wstr,u16,u16,ptr,ptr,ptr,ptr) implemented
DsGetSpnA u32(u32,str,str,u16,u16,ptr,ptr,ptr,ptr) implemented
DsFreeSpnArrayW void(u32,ptr) implemented
DsFreeSpnArrayA void(u32,ptr) implemented
DsBindW u32(wstr,wstr,ptr) implemented
DsBindA u32(str,str,ptr) implemented
DsUnBindW u32(ptr) implemented
DsUnBindA u32(ptr) implemented
DsServerRegisterSpnW u32(u32,wstr,wstr) implemented
DsServerRegisterSpnA u32(u32,str,str) implemented
