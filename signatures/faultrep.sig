# faultrep.dll: error reports: frrvErrNoDW says that none was made.
dll faultrep.dll 0x189200000

module small errorrep
ReportFault u32(ptr,u32) stub 4 -
