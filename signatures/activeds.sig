# activeds.dll: the interfaces of directory services, which no program on Mast can reach: there is no domain, and each function says so with
# HRESULT_FROM_WIN32(ERROR_NO_SUCH_DOMAIN). Installers made with WiX 4 and later have a helper DLL that imports number 3, which no page of
# Microsoft's names, and use it only to add users of a domain.
dll activeds.dll 0x190800000

module sys_rest adshlp
ADsGetObject i32(wstr,ptr,ptr) stub 0x8007054B -
ADsOpenObject i32(wstr,wstr,wstr,u32,ptr,ptr) stub 0x8007054B -
ADsBuildEnumerator i32(ptr,ptr) stub 0x8007054B -
ADsFreeEnumerator i32(ptr) stub 0x8007054B -
ADsEnumerateNext i32(ptr,u32,ptr,ptr) stub 0x8007054B -
ADsBuildVarArrayStr i32(ptr,u32,ptr) stub 0x8007054B -
ADsBuildVarArrayInt i32(ptr,u32,ptr) stub 0x8007054B -
ADsGetLastError i32(ptr,wstr,u32,wstr,u32) stub 0x8007054B -
MastAds3 i32(ptr,ptr,ptr) @3 stub 0x8007054B - -
