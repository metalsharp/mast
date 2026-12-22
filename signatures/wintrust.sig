# wintrust.dll: Authenticode, checked with the Mac's trust and Microsoft's own roots.
dll wintrust.dll 0x184E00000

module signed wintrust
WinVerifyTrust i32(handle,ptr,ptr) partial
WinVerifyTrustEx i32(handle,ptr,ptr) partial
WTHelperProvDataFromStateData ptr(handle) implemented
WTHelperGetProvSignerFromChain ptr(ptr,u32,bool,u32) partial
WTHelperGetProvCertFromChain ptr(ptr,u32) implemented

module signed mscat
CryptCATAdminAcquireContext bool(ptr,ptr,u32) implemented
CryptCATAdminAcquireContext2 bool(ptr,ptr,wstr,ptr,u32) partial
CryptCATAdminReleaseContext bool(handle,u32) implemented
CryptCATAdminCalcHashFromFileHandle bool(handle,ptr,ptr,u32) implemented
CryptCATAdminCalcHashFromFileHandle2 bool(handle,handle,ptr,ptr,u32) implemented
CryptCATAdminEnumCatalogFromHash handle(handle,ptr,u32,u32,ptr) stub 0 1168
CryptCATAdminReleaseCatalogContext bool(handle,handle,u32) stub 0 87
CryptCATCatalogInfoFromContext bool(handle,ptr,u32) stub 0 87
