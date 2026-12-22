# winspool.drv: printers, of which there are none. Others than that a printer's name must be right say ERROR_INVALID_HANDLE.
dll winspool.drv 0x186E00000

module small winspool
EnumPrintersW bool(u32,wstr,u32,ptr,u32,ptr,ptr) implemented
EnumPrintersA bool(u32,str,u32,ptr,u32,ptr,ptr) implemented
OpenPrinterW bool(wstr,ptr,ptr) implemented
OpenPrinterA bool(str,ptr,ptr) implemented
ClosePrinter bool(handle) implemented
GetPrinterW bool(handle,u32,ptr,u32,ptr) implemented
GetJobW bool(handle,u32,u32,ptr,u32,ptr) implemented
FindFirstPrinterChangeNotification handle(handle,u32,u32,ptr) implemented
FindNextPrinterChangeNotification bool(handle,ptr,ptr,ptr) implemented
FindClosePrinterChangeNotification bool(handle) implemented
GetPrinterDriverW bool(handle,wstr,u32,ptr,u32,ptr) implemented
GetDefaultPrinterW bool(ptr,ptr) @203 implemented
GetDefaultPrinterA bool(ptr,ptr) @201 implemented
DeviceCapabilitiesW i32(wstr,wstr,u16,ptr,ptr) stub -1 1801
DeviceCapabilitiesA i32(str,str,u16,ptr,ptr) stub -1 1801
DocumentPropertiesW i32(handle,handle,wstr,ptr,ptr,u32) stub -1 6
DocumentPropertiesA i32(handle,handle,str,ptr,ptr,u32) stub -1 6
