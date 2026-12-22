# cryptui.dll: the dialogs for certificates, which don't open.
dll cryptui.dll 0x188C00000

module small cryptuiapi
CryptUIDlgViewCertificateW bool(ptr,ptr) stub 0 50
CryptUIDlgCertMgr bool(ptr) stub 0 50
CryptUIDlgViewCertificateA bool(ptr,ptr) stub 0 50
CryptUIDlgViewContext bool(u32,ptr,handle,wstr,u32,ptr) stub 0 1223
CryptUIDlgSelectCertificateFromStore ptr(handle,handle,wstr,wstr,u32,u32,ptr) stub 0 1223
CryptUIDlgSelectCertificateA ptr(ptr) stub 0 1223
CryptUIDlgSelectCertificateW ptr(ptr) stub 0 1223
CryptUIDlgViewSignerInfoA bool(ptr) stub 0 1223
CryptUIDlgViewSignerInfoW bool(ptr) stub 0 1223
CryptUIWizExport bool(u32,handle,wstr,ptr,ptr) stub 0 1223
CryptUIWizDigitalSign bool(u32,handle,wstr,ptr,ptr) stub 0 1223
CryptUIWizFreeDigitalSignContext bool(ptr) stub 0 87

module trust_more cryptuiapi
CryptUIWizImport bool(u32,handle,wstr,ptr,handle) partial
