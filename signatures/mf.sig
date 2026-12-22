# mf.dll: Media Foundation's sources and services: no cameras are shown.
dll mf.dll 0x18B000000

module mfdevice mfidl
MFEnumDeviceSources i32(ptr,ptr,ptr) partial
MFCreateDeviceSource i32(ptr,ptr) partial
MFGetService i32(ptr,ptr,ptr,ptr) implemented
