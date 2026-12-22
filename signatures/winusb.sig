# winusb.dll: there are no devices for it, and so no handle of an interface is a good one. ERROR_INVALID_HANDLE.
dll winusb.dll 0x18B800000

module fontsub winusb
WinUsb_Initialize bool(handle,ptr) partial
WinUsb_Free bool(ptr) stub 0 6
WinUsb_GetAssociatedInterface bool(ptr,u8,ptr) stub 0 6
WinUsb_SetCurrentAlternateSetting bool(ptr,u8) stub 0 6
WinUsb_ControlTransfer bool(ptr,u64,ptr,u32,ptr,ptr) stub 0 6
WinUsb_ReadPipe bool(ptr,u8,ptr,u32,ptr,ptr) stub 0 6
WinUsb_WritePipe bool(ptr,u8,ptr,u32,ptr,ptr) stub 0 6
WinUsb_ResetPipe bool(ptr,u8) stub 0 6
WinUsb_GetOverlappedResult bool(ptr,ptr,ptr,bool) stub 0 6
