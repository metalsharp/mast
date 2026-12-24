# cryptnet.dll: what certificates point to on the network. wincrypt.h's functions, which are this DLL's own.
dll cryptnet.dll 0x18DA00000

module lockdown wincrypt
CryptRetrieveObjectByUrlW bool(wstr,str,u32,u32,ptr,handle,ptr,ptr,ptr) stub 0 0x80092004
CryptRetrieveObjectByUrlA bool(str,str,u32,u32,ptr,handle,ptr,ptr,ptr) stub 0 0x80092004
CryptGetObjectUrl bool(ptr,ptr,u32,ptr,ptr,ptr,ptr,ptr) stub 0 0x80092004
