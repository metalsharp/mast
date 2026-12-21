# wintrust.dll: Authenticode. Mast doesn't check Windows signatures yet, so every file is one with none.
dll wintrust.dll 0x184E00000

module crypt32 wintrust
WinVerifyTrust i32(handle,ptr,ptr) partial
WinVerifyTrustEx i32(handle,ptr,ptr) partial
