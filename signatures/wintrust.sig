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

module trust_more wintrust
WTHelperCertIsSelfSigned bool(u32,ptr) implemented
WTHelperCertCheckValidSignature i32(ptr) implemented
WTHelperGetProvPrivateDataFromChain ptr(ptr,ptr) implemented
WintrustGetRegPolicyFlags void(ptr) implemented
WintrustSetRegPolicyFlags bool(u32) implemented
WintrustAddActionID bool(ptr,u32,ptr) stub 0 50
WintrustRemoveActionID bool(ptr) stub 0 50
WintrustLoadFunctionPointers bool(ptr,ptr) stub 0 50
WintrustAddDefaultForUsage bool(str,ptr) stub 0 50
WintrustGetDefaultForUsage bool(u32,str,ptr) stub 0 50
OpenPersonalTrustDBDialog bool(handle) stub 0 1223
OpenPersonalTrustDBDialogEx bool(handle,u32,ptr) stub 0 1223

module trust_more mscat
CryptCATOpen handle(wstr,u32,handle,u32,u32) partial
CryptCATClose bool(handle) implemented
CryptCATStoreFromHandle ptr(handle) implemented
CryptCATHandleFromStore handle(ptr) implemented
CryptCATEnumerateMember ptr(handle,ptr) implemented
CryptCATGetMemberInfo ptr(handle,wstr) implemented
CryptCATEnumerateAttr ptr(handle,ptr,ptr) implemented
CryptCATEnumerateCatAttr ptr(handle,ptr) implemented
CryptCATGetAttrInfo ptr(handle,ptr,wstr) implemented
CryptCATGetCatAttrInfo ptr(handle,wstr) implemented
IsCatalogFile bool(handle,wstr) implemented
CryptCATPersistStore bool(handle) stub 0 50
CryptCATPutMemberInfo ptr(handle,wstr,wstr,ptr,u32,u32,ptr) stub 0 50
CryptCATPutAttrInfo ptr(handle,ptr,wstr,u32,u32,ptr) stub 0 50
CryptCATPutCatAttrInfo ptr(handle,wstr,u32,u32,ptr) stub 0 50
CryptCATCDFOpen ptr(wstr,ptr) stub 0 50
CryptCATCDFClose bool(ptr) stub 0 87
CryptCATCDFEnumCatAttributes ptr(ptr,ptr,ptr) stub 0 87
CryptCATAdminAddCatalog handle(handle,wstr,wstr,u32) stub 0 5
CryptCATAdminRemoveCatalog bool(handle,wstr,u32) stub 0 5
CryptCATAdminResolveCatalogPath bool(handle,wstr,ptr,u32) stub 0 1168

module trust_more mssip
CryptSIPGetSignedDataMsg bool(ptr,ptr,u32,ptr,ptr) implemented
CryptSIPPutSignedDataMsg bool(ptr,u32,ptr,u32,ptr) partial
CryptSIPRemoveSignedDataMsg bool(ptr,u32) implemented
CryptSIPCreateIndirectData bool(ptr,ptr,ptr) partial
CryptSIPVerifyIndirectData bool(ptr,ptr) partial
CryptSIPGetCaps bool(ptr,ptr) implemented
