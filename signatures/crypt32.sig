# crypt32.dll: certificate stores over the Mac's trusted roots, certificates decoded from DER, and binary as text.
dll crypt32.dll 0x182A00000

module crypt32 wincrypt
CertOpenStore handle(ptr,u32,u64,u32,ptr) implemented
CertOpenSystemStoreW handle(u64,wstr) implemented
CertOpenSystemStoreA handle(u64,str) implemented
CertDuplicateStore handle(handle) implemented
CertCloseStore bool(handle,u32) implemented
CertEnumCertificatesInStore ptr(handle,ptr) implemented
CertFindCertificateInStore ptr(handle,u32,u32,u32,ptr,ptr) partial
CertDuplicateCertificateContext ptr(ptr) implemented
CertFreeCertificateContext bool(ptr) implemented
CertCreateCertificateContext ptr(u32,ptr,u32) implemented
CertAddEncodedCertificateToStore bool(handle,u32,ptr,u32,u32,ptr) implemented
CertAddCertificateContextToStore bool(handle,ptr,u32,ptr) implemented
CertDeleteCertificateFromStore bool(ptr) implemented
CertGetCertificateContextProperty bool(ptr,u32,ptr,ptr) implemented
CertGetEnhancedKeyUsage bool(ptr,u32,ptr,ptr) implemented
CertVerifyTimeValidity i32(ptr,ptr) implemented
CertCompareCertificateName bool(u32,ptr,ptr) implemented
CertCompareCertificate bool(u32,ptr,ptr) implemented
CertFindExtension ptr(str,u32,ptr) implemented
CertNameToStrW u32(u32,ptr,u32,ptr,u32) implemented
CertNameToStrA u32(u32,ptr,u32,ptr,u32) implemented
CertGetNameStringW u32(ptr,u32,u32,ptr,ptr,u32) partial
CertGetNameStringA u32(ptr,u32,u32,ptr,ptr,u32) partial
CryptBinaryToStringA bool(ptr,u32,u32,ptr,ptr) partial
CryptBinaryToStringW bool(ptr,u32,u32,ptr,ptr) partial
CryptStringToBinaryA bool(str,u32,u32,ptr,ptr,ptr,ptr) partial
CryptStringToBinaryW bool(wstr,u32,u32,ptr,ptr,ptr,ptr) partial
CertEnumCRLsInStore ptr(handle,ptr) implemented
CertFreeCRLContext bool(ptr) implemented

module chains wincrypt
CertGetCertificateChain bool(handle,ptr,ptr,handle,ptr,u32,ptr,ptr) partial
CertDuplicateCertificateChain ptr(ptr) implemented
CertFreeCertificateChain void(ptr) implemented
CertCreateCertificateChainEngine bool(ptr,ptr) partial
CertFreeCertificateChainEngine void(handle) implemented
CertVerifyCertificateChainPolicy bool(ptr,ptr,ptr,ptr) partial
CryptVerifyCertificateSignatureEx bool(handle,u32,u32,ptr,u32,ptr,u32,ptr) implemented
CryptVerifyCertificateSignature bool(handle,u32,ptr,u32,ptr) implemented
CertGetIntendedKeyUsage bool(u32,ptr,ptr,u32) implemented
CertGetPublicKeyLength u32(u32,ptr) implemented
CertSetCertificateContextProperty bool(ptr,u32,u32,ptr) partial
CertAddStoreToCollection bool(handle,handle,u32,u32) partial
CertRemoveStoreFromCollection void(handle,handle) partial
CertControlStore bool(handle,u32,u32,ptr) implemented
CertFindChainInStore ptr(handle,u32,u32,u32,ptr,ptr) partial
CertGetIssuerCertificateFromStore ptr(handle,ptr,ptr,ptr) implemented

module signed wincrypt
CryptQueryObject bool(u32,ptr,u32,u32,u32,ptr,ptr,ptr,ptr,ptr,ptr) partial
CryptMsgGetParam bool(handle,u32,u32,ptr,ptr) partial
CryptMsgClose bool(handle) implemented

module dpapi dpapi
CryptProtectData bool(ptr,wstr,ptr,ptr,ptr,u32,ptr) partial
CryptUnprotectData bool(ptr,ptr,ptr,ptr,ptr,u32,ptr) partial
CryptProtectMemory bool(ptr,u32,u32) implemented
CryptUnprotectMemory bool(ptr,u32,u32) implemented

module asn wincrypt
CryptEncodeObjectEx bool(u32,ptr,ptr,u32,ptr,ptr,ptr) partial
CryptDecodeObjectEx bool(u32,ptr,ptr,u32,u32,ptr,ptr,ptr) partial
CryptEncodeObject bool(u32,ptr,ptr,ptr,ptr) partial
CryptDecodeObject bool(u32,ptr,ptr,u32,u32,ptr,ptr) partial

module pfx wincrypt
CertStrToNameA bool(u32,str,u32,ptr,ptr,ptr,ptr) implemented
CertStrToNameW bool(u32,wstr,u32,ptr,ptr,ptr,ptr) implemented
CryptHashCertificate2 bool(wstr,u32,ptr,ptr,u32,ptr,ptr) implemented
CertCreateSelfSignCertificate ptr(handle,ptr,u32,ptr,ptr,ptr,ptr,ptr) partial
PFXImportCertStore handle(ptr,wstr,u32) partial
CryptAcquireCertificatePrivateKey bool(ptr,u32,ptr,ptr,ptr,ptr) partial

module certs_more wincrypt
CryptMemAlloc ptr(u32) implemented
CryptMemRealloc ptr(ptr,u32) implemented
CryptMemFree void(ptr) implemented
CertCreateContext ptr(u32,u32,ptr,u32,u32,ptr) partial
CertRDNValueToStrW u32(u32,ptr,ptr,u32) implemented
CertRDNValueToStrA u32(u32,ptr,ptr,u32) implemented
CryptFindOIDInfo ptr(u32,ptr,u32) partial
CryptInstallOIDFunctionAddress bool(handle,u32,ptr,u32,ptr,u32) stub 0 120
CryptExportPublicKeyInfo bool(handle,u32,u32,ptr,ptr) partial
CryptExportPublicKeyInfoEx bool(handle,u32,u32,ptr,u32,ptr,ptr,ptr) partial
CryptImportPublicKeyInfo bool(handle,u32,ptr,ptr) partial
CryptImportPublicKeyInfoEx bool(handle,u32,ptr,u32,u32,ptr,ptr) partial
CryptImportPublicKeyInfoEx2 bool(u32,ptr,u32,ptr,ptr) implemented
CryptSignAndEncodeCertificate bool(handle,u32,u32,ptr,ptr,ptr,ptr,ptr,ptr) partial
CryptVerifyMessageSignature bool(ptr,u32,ptr,u32,ptr,ptr,ptr) partial
CertSerializeCertificateStoreElement bool(ptr,u32,ptr,ptr) implemented
CertAddSerializedElementToStore bool(handle,ptr,u32,u32,u32,u32,ptr,ptr) partial
PFXExportCertStore bool(handle,ptr,wstr,u32) partial
PFXExportCertStoreEx bool(handle,ptr,wstr,ptr,u32) partial
