# wer.dll: error reports, which are made and go nowhere.
dll wer.dll 0x187200000

module small werapi
WerReportCreate i32(wstr,u32,ptr,ptr) implemented
WerReportSetParameter i32(handle,u32,wstr,wstr) implemented
WerReportAddDump i32(handle,handle,handle,u32,ptr,ptr,u32) implemented
WerReportAddFile i32(handle,wstr,u32,u32) implemented
WerReportSetUIOption i32(handle,u32,wstr) implemented
WerReportSubmit i32(handle,u32,u32,ptr) implemented
WerReportCloseHandle i32(handle) implemented
