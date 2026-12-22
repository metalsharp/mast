# netapi32.dll: a computer in a workgroup, which shares nothing.
dll netapi32.dll 0x187000000

module small lmapibuf
NetApiBufferFree u32(ptr) implemented
NetGetJoinInformation u32(wstr,ptr,ptr) implemented https://learn.microsoft.com/en-us/windows/win32/api/lmjoin/nf-lmjoin-netgetjoininformation
NetGetAadJoinInformation i32(wstr,ptr) implemented https://learn.microsoft.com/en-us/windows/win32/api/lmjoin/nf-lmjoin-netgetaadjoininformation
NetFreeAadJoinInformation void(ptr) implemented https://learn.microsoft.com/en-us/windows/win32/api/lmjoin/nf-lmjoin-netfreeaadjoininformation
NetShareEnum u32(wstr,u32,ptr,u32,ptr,ptr,ptr) implemented https://learn.microsoft.com/en-us/windows/win32/api/lmshare/nf-lmshare-netshareenum
NetShareGetInfo u32(wstr,wstr,u32,ptr) implemented https://learn.microsoft.com/en-us/windows/win32/api/lmshare/nf-lmshare-netsharegetinfo
NetUserGetInfo u32(wstr,wstr,u32,ptr) partial https://learn.microsoft.com/en-us/windows/win32/api/lmaccess/nf-lmaccess-netusergetinfo
DsRoleGetPrimaryDomainInformation u32(wstr,u32,ptr) implemented https://learn.microsoft.com/en-us/windows/win32/api/dsrole/nf-dsrole-dsrolegetprimarydomaininformation
DsRoleFreeMemory void(ptr) implemented https://learn.microsoft.com/en-us/windows/win32/api/dsrole/nf-dsrole-dsrolefreememory
Netbios u8(ptr) implemented https://learn.microsoft.com/en-us/windows/win32/api/nb30/nf-nb30-netbios
