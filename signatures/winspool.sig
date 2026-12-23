# winspool.drv: the Mac's printers and one that makes a PDF. What changes the printers there are, or their jobs, is refused.
dll winspool.drv 0x186E00000

module printing winspool
EnumPrintersW bool(u32,wstr,u32,ptr,u32,ptr,ptr) implemented
EnumPrintersA bool(u32,str,u32,ptr,u32,ptr,ptr) implemented
OpenPrinterW bool(wstr,ptr,ptr) implemented
OpenPrinterA bool(str,ptr,ptr) implemented
ClosePrinter bool(handle) implemented
GetPrinterW bool(handle,u32,ptr,u32,ptr) implemented
GetPrinterDriverW bool(handle,wstr,u32,ptr,u32,ptr) partial
GetDefaultPrinterW bool(ptr,ptr) @203 implemented
GetDefaultPrinterA bool(ptr,ptr) @201 implemented
DeviceCapabilitiesW i32(wstr,wstr,u16,ptr,ptr) implemented
DeviceCapabilitiesA i32(str,str,u16,ptr,ptr) implemented
DocumentPropertiesW i32(handle,handle,wstr,ptr,ptr,u32) implemented
DocumentPropertiesA i32(handle,handle,str,ptr,ptr,u32) implemented
EnumJobsW bool(handle,u32,u32,u32,ptr,u32,ptr,ptr) partial
EnumJobsA bool(handle,u32,u32,u32,ptr,u32,ptr,ptr) partial
GetPrinterA bool(handle,u32,ptr,u32,ptr) implemented
StartDocPrinterW u32(handle,u32,ptr) implemented
StartDocPrinterA u32(handle,u32,ptr) implemented
GetPrinterDriverA bool(handle,str,u32,ptr,u32,ptr) partial
EnumFormsW bool(handle,u32,ptr,u32,ptr,ptr) implemented
EnumFormsA bool(handle,u32,ptr,u32,ptr,ptr) implemented
GetFormW bool(handle,wstr,u32,ptr,u32,ptr) implemented
GetFormA bool(handle,str,u32,ptr,u32,ptr) implemented
SetDefaultPrinterW bool(wstr) partial
SetDefaultPrinterA bool(str) partial
StartPagePrinter bool(handle) implemented
EndPagePrinter bool(handle) implemented
EndDocPrinter bool(handle) implemented
AbortPrinter bool(handle) implemented
WritePrinter bool(handle,ptr,u32,ptr) implemented

module small winspool
GetJobW bool(handle,u32,u32,ptr,u32,ptr) implemented
FindFirstPrinterChangeNotification handle(handle,u32,u32,ptr) implemented
FindNextPrinterChangeNotification bool(handle,ptr,ptr,ptr) implemented
FindClosePrinterChangeNotification bool(handle) implemented
GetJobA bool(handle,u32,u32,ptr,u32,ptr) stub 0 6
SetJobW bool(handle,u32,u32,ptr,u32) stub 0 6
SetJobA bool(handle,u32,u32,ptr,u32) stub 0 6
AddJobW bool(handle,u32,ptr,u32,ptr) stub 0 6
AddJobA bool(handle,u32,ptr,u32,ptr) stub 0 6
SetPrinterW bool(handle,u32,ptr,u32) stub 0 6
SetPrinterA bool(handle,u32,ptr,u32) stub 0 6
ResetPrinterW bool(handle,ptr) stub 0 6
ResetPrinterA bool(handle,ptr) stub 0 6
GetPrinterDataW u32(handle,wstr,ptr,ptr,u32,ptr) stub 6 -
GetPrinterDataA u32(handle,str,ptr,ptr,u32,ptr) stub 6 -
GetPrinterDataExW u32(handle,wstr,wstr,ptr,ptr,u32,ptr) stub 6 -
GetPrinterDataExA u32(handle,str,str,ptr,ptr,u32,ptr) stub 6 -
SetPrinterDataW u32(handle,wstr,u32,ptr,u32) stub 6 -
SetPrinterDataA u32(handle,str,u32,ptr,u32) stub 6 -
SetPrinterDataExW u32(handle,wstr,wstr,u32,ptr,u32) stub 6 -
SetPrinterDataExA u32(handle,str,str,u32,ptr,u32) stub 6 -
EnumPrinterDataW u32(handle,u32,ptr,u32,ptr,ptr,ptr,u32,ptr) stub 6 -
EnumPrinterDataA u32(handle,u32,ptr,u32,ptr,ptr,ptr,u32,ptr) stub 6 -
DeletePrinterDataW u32(handle,wstr) stub 6 -
DeletePrinterDataA u32(handle,str) stub 6 -
AdvancedDocumentPropertiesW i32(handle,handle,wstr,ptr,ptr) stub 0 6
AdvancedDocumentPropertiesA i32(handle,handle,str,ptr,ptr) stub 0 6
AddFormW bool(handle,u32,ptr) stub 0 6
AddFormA bool(handle,u32,ptr) stub 0 6
DeleteFormW bool(handle,wstr) stub 0 6
DeleteFormA bool(handle,str) stub 0 6
AddMonitorW bool(wstr,u32,ptr) stub 0 5
AddMonitorA bool(str,u32,ptr) stub 0 5
AddPortW bool(wstr,handle,wstr) stub 0 5
AddPortA bool(str,handle,str) stub 0 5
AddPrintProcessorW bool(wstr,wstr,wstr,wstr) stub 0 5
AddPrintProcessorA bool(str,str,str,str) stub 0 5
AddPrintProvidorW bool(wstr,u32,ptr) stub 0 5
AddPrintProvidorA bool(str,u32,ptr) stub 0 5
AddPrinterW handle(wstr,u32,ptr) stub 0 5
AddPrinterA handle(str,u32,ptr) stub 0 5
AddPrinterDriverW bool(wstr,u32,ptr) stub 0 5
AddPrinterDriverA bool(str,u32,ptr) stub 0 5
AddPrinterDriverExW bool(wstr,u32,ptr,u32) stub 0 5
AddPrinterDriverExA bool(str,u32,ptr,u32) stub 0 5
AddPrinterConnectionW bool(wstr) stub 0 5
AddPrinterConnectionA bool(str) stub 0 5
DeletePrinterConnectionW bool(wstr) stub 0 5
DeletePrinterConnectionA bool(str) stub 0 5
ConfigurePortW bool(wstr,handle,wstr) stub 0 5
ConfigurePortA bool(str,handle,str) stub 0 5
DeleteMonitorW bool(wstr,wstr,wstr) stub 0 5
DeleteMonitorA bool(str,str,str) stub 0 5
DeletePortW bool(wstr,handle,wstr) stub 0 5
DeletePortA bool(str,handle,str) stub 0 5
DeletePrintProcessorW bool(wstr,wstr,wstr) stub 0 5
DeletePrintProcessorA bool(str,str,str) stub 0 5
DeletePrintProvidorW bool(wstr,wstr,wstr) stub 0 5
DeletePrintProvidorA bool(str,str,str) stub 0 5
DeletePrinterDriverW bool(wstr,wstr,wstr) stub 0 5
DeletePrinterDriverA bool(str,str,str) stub 0 5
GetPrintProcessorDirectoryW bool(wstr,wstr,u32,ptr,u32,ptr) stub 0 5
GetPrintProcessorDirectoryA bool(str,str,u32,ptr,u32,ptr) stub 0 5
GetPrinterDriverDirectoryW bool(wstr,wstr,u32,ptr,u32,ptr) stub 0 5
GetPrinterDriverDirectoryA bool(str,str,u32,ptr,u32,ptr) stub 0 5
FlushPrinter bool(handle,ptr,u32,ptr,u32) stub 0 6
ReadPrinter bool(handle,ptr,u32,ptr) stub 0 6
ScheduleJob bool(handle,u32) stub 0 6
DeletePrinter bool(handle) stub 0 6
PrinterProperties bool(handle,handle) stub 0 6
WaitForPrinterChange u32(handle,u32) stub 0 6
ConnectToPrinterDlg handle(handle,u32) stub 0 6
EnumMonitorsW bool(wstr,u32,ptr,u32,ptr,ptr) implemented
EnumMonitorsA bool(str,u32,ptr,u32,ptr,ptr) implemented
EnumPortsW bool(wstr,u32,ptr,u32,ptr,ptr) implemented
EnumPortsA bool(str,u32,ptr,u32,ptr,ptr) implemented
EnumPrintProcessorsW bool(wstr,wstr,u32,ptr,u32,ptr,ptr) implemented
EnumPrintProcessorsA bool(str,str,u32,ptr,u32,ptr,ptr) implemented
EnumPrinterDriversW bool(wstr,wstr,u32,ptr,u32,ptr,ptr) implemented
EnumPrintProcessorDatatypesW bool(wstr,wstr,u32,ptr,u32,ptr,ptr) implemented
EnumPrinterDriversA bool(str,str,u32,ptr,u32,ptr,ptr) implemented
EnumPrintProcessorDatatypesA bool(str,str,u32,ptr,u32,ptr,ptr) implemented
