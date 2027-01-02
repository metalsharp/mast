# esent.dll: the Extensible Storage Engine without its databases. No table is ever open: JET_errInvalidTableId.
dll esent.dll 0x18B600000

module esent esent
JetCreateInstanceW i32(ptr,wstr) implemented -
JetSetSystemParameterW i32(ptr,u64,u32,u64,wstr) partial -
JetInit i32(ptr) partial -
JetTerm i32(u64) implemented -
JetBeginSessionW i32(u64,ptr,wstr,wstr) implemented -
JetAttachDatabase2W i32(u64,wstr,u32,u32) partial -
JetOpenDatabaseW i32(u64,wstr,wstr,ptr,u32) partial -
JetCloseDatabase i32(u64,u32,u32) implemented -
JetDetachDatabase2W i32(u64,wstr,u32) implemented -
JetEndSession i32(u64,u32) implemented -
JetGetSystemParameterW i32(u64,u64,u32,ptr,ptr,u32) stub 0xFFFFFC15 -
JetOpenTableW i32(u64,u32,wstr,ptr,u32,u32,ptr) stub 0xFFFFFC0E -
JetCloseTable i32(u64,u64) stub 0xFFFFFAE2 -
JetMove i32(u64,u64,i32,u32) stub 0xFFFFFAE2 -
JetRetrieveColumn i32(u64,u64,u32,ptr,u32,ptr,u32,ptr) stub 0xFFFFFAE2 -
JetGetTableColumnInfoW i32(u64,u64,wstr,ptr,u32,u32) stub 0xFFFFFAE2 -
