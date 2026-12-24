# winusb.dll: there are no devices for it, and so no handle of an interface is a good one. ERROR_INVALID_HANDLE.
dll winusb.dll 0x18B800000

module fontsub winusb
WinUsb_Initialize bool(handle,ptr) partial
WinUsb_Free bool(ptr) stub 0 6
WinUsb_GetAssociatedInterface bool(ptr,u8,ptr) stub 0 6
WinUsb_SetCurrentAlternateSetting bool(ptr,u8) stub 0 6
WinUsb_ControlTransfer bool(ptr,u64,ptr,u32,ptr,ptr) stub 0 6
WinUsb_ReadPipe bool(ptr,u8,ptr,u32,ptr,ptr) stub 0 6
# USBD_ISO_PACKET_DESCRIPTORs, and a buffer that was registered.
WinUsb_RegisterIsochBuffer bool(ptr,u8,ptr,u32,ptr) stub 0 6
WinUsb_UnregisterIsochBuffer bool(ptr) stub 0 6
WinUsb_ReadIsochPipe bool(ptr,u32,u32,ptr,u32,ptr,ptr) stub 0 6
WinUsb_ReadIsochPipeAsap bool(ptr,u32,u32,bool,u32,ptr,ptr) stub 0 6
WinUsb_WriteIsochPipe bool(ptr,u32,u32,ptr,ptr) stub 0 6
WinUsb_WriteIsochPipeAsap bool(ptr,u32,u32,bool,ptr) stub 0 6
WinUsb_WritePipe bool(ptr,u8,ptr,u32,ptr,ptr) stub 0 6
WinUsb_ResetPipe bool(ptr,u8) stub 0 6
WinUsb_GetOverlappedResult bool(ptr,ptr,ptr,bool) stub 0 6
WinUsb_AbortPipe bool(ptr,u8) stub 0 6
WinUsb_FlushPipe bool(ptr,u8) stub 0 6
WinUsb_SetPipePolicy bool(ptr,u8,u32,u32,ptr) stub 0 6
WinUsb_GetPipePolicy bool(ptr,u8,u32,ptr,ptr) stub 0 6
WinUsb_SetPowerPolicy bool(ptr,u32,u32,ptr) stub 0 6
WinUsb_GetPowerPolicy bool(ptr,u32,ptr,ptr) stub 0 6
WinUsb_QueryPipe bool(ptr,u8,u8,ptr) stub 0 6
WinUsb_QueryInterfaceSettings bool(ptr,u8,ptr) stub 0 6
WinUsb_QueryDeviceInformation bool(ptr,u32,ptr,ptr) stub 0 6
WinUsb_GetDescriptor bool(ptr,u8,u8,u16,ptr,u32,ptr) stub 0 6
WinUsb_GetCurrentAlternateSetting bool(ptr,ptr) stub 0 6
