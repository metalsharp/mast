# secur32.dll: so far only the names of the user; SSPI belongs to a later milestone.
dll secur32.dll 0x18A200000

module small secext
GetUserNameExW u8(u32,ptr,ptr) partial
GetUserNameExA u8(u32,ptr,ptr) partial
