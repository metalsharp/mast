# bcrypt.dll: Cryptography API: Next Generation: random numbers, hashes, ciphers and keys of two parts.
dll bcrypt.dll 0x182800000

module bcrypt bcrypt
BCryptGenRandom status(handle,ptr,u32,u32) implemented
BCryptOpenAlgorithmProvider status(ptr,wstr,wstr,u32) partial
BCryptCloseAlgorithmProvider status(handle,u32) implemented
BCryptGetProperty status(handle,wstr,ptr,u32,ptr,u32) partial
BCryptCreateHash status(handle,ptr,ptr,u32,ptr,u32,u32) implemented
BCryptHashData status(handle,ptr,u32,u32) implemented
BCryptFinishHash status(handle,ptr,u32,u32) implemented
BCryptDestroyHash status(handle) implemented
BCryptDuplicateHash status(handle,ptr,ptr,u32,u32) implemented
BCryptHash status(handle,ptr,u32,ptr,u32,ptr,u32) implemented

module cng bcrypt
BCryptGenerateSymmetricKey status(handle,ptr,ptr,u32,ptr,u32,u32) implemented
BCryptImportKey status(handle,handle,wstr,ptr,ptr,u32,ptr,u32,u32) partial
BCryptDuplicateKey status(handle,ptr,ptr,u32,u32) implemented
BCryptDestroyKey status(handle) implemented
BCryptEncrypt status(handle,ptr,u32,ptr,ptr,u32,ptr,u32,ptr,u32) partial
BCryptDecrypt status(handle,ptr,u32,ptr,ptr,u32,ptr,u32,ptr,u32) partial
BCryptGenerateKeyPair status(handle,ptr,u32,u32) partial
BCryptFinalizeKeyPair status(handle,u32) implemented
BCryptImportKeyPair status(handle,handle,wstr,ptr,ptr,u32,u32) partial
BCryptExportKey status(handle,handle,wstr,ptr,u32,ptr,u32) partial
BCryptSignHash status(handle,ptr,ptr,u32,ptr,u32,ptr,u32) partial
BCryptVerifySignature status(handle,ptr,ptr,u32,ptr,u32,u32) partial
BCryptSecretAgreement status(handle,handle,ptr,u32) partial
BCryptDestroySecret status(handle) implemented
BCryptDeriveKey status(handle,wstr,ptr,ptr,u32,ptr,u32) partial
BCryptDeriveKeyPBKDF2 status(handle,ptr,u32,ptr,u32,u64,ptr,u32,u32) partial
BCryptSetProperty status(handle,wstr,ptr,u32,u32) partial
BCryptEnumAlgorithms status(u32,ptr,ptr,u32) implemented
BCryptFreeBuffer void(ptr) implemented
BCryptGetFipsAlgorithmMode status(ptr) implemented
