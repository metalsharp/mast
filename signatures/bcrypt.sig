# bcrypt.dll: Cryptography API: Next Generation: random numbers and hashes; ciphers come with Tier 3.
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
