# cryptui.dll: the dialogs for certificates, which don't open.
dll cryptui.dll 0x188C00000

module small cryptuiapi
CryptUIDlgViewCertificateW bool(ptr,ptr) stub 0 50
CryptUIDlgCertMgr bool(ptr) stub 0 50
