# pdh.dll: performance counters, see runtime/src/pdh.rt.
dll pdh.dll 0x188200000

module pdh pdh
PdhOpenQueryW i32(wstr,u64,ptr) partial
PdhAddCounterW i32(handle,wstr,u64,ptr) partial
PdhAddEnglishCounterW i32(handle,wstr,u64,ptr) partial
PdhRemoveCounter i32(handle) implemented
PdhCloseQuery i32(handle) implemented
PdhCollectQueryData i32(handle) partial
PdhGetFormattedCounterValue i32(handle,u32,ptr,ptr) partial
PdhGetFormattedCounterArrayW i32(handle,u32,ptr,ptr,ptr) partial
PdhOpenQueryA i32(str,u64,ptr) partial
PdhAddCounterA i32(handle,str,u64,ptr) partial
PdhAddEnglishCounterA i32(handle,str,u64,ptr) partial
PdhGetFormattedCounterArrayA i32(handle,u32,ptr,ptr,ptr) partial

module sys_rest pdh
PdhGetDllVersion i32(ptr) implemented
PdhLookupPerfNameByIndexW i32(wstr,u32,ptr,ptr) partial
PdhLookupPerfNameByIndexA i32(str,u32,ptr,ptr) partial
PdhLookupPerfIndexByNameW i32(wstr,wstr,ptr) partial
PdhLookupPerfIndexByNameA i32(str,str,ptr) partial
PdhMakeCounterPathW i32(ptr,ptr,ptr,u32) implemented
PdhMakeCounterPathA i32(ptr,ptr,ptr,u32) implemented
PdhOpenQuery = pdh.PdhOpenQueryA
PdhConnectMachineW i32(wstr) stub 0 -
PdhConnectMachineA i32(str) stub 0 -
PdhIsRealTimeQuery bool(handle) stub 1 -
PdhSetDefaultRealTimeDataSource i32(u32) stub 0 -
PdhSetCounterScaleFactor i32(handle,i32) stub 0xC0000BBD -
PdhEnumMachinesW i32(wstr,ptr,ptr) stub 0xC0000BC0 -
PdhEnumMachinesA i32(str,ptr,ptr) stub 0xC0000BC0 -
PdhEnumObjectsW i32(wstr,wstr,ptr,ptr,u32,bool) stub 0xC0000BB8 -
PdhEnumObjectsA i32(str,str,ptr,ptr,u32,bool) stub 0xC0000BB8 -
PdhEnumObjectItemsW i32(wstr,wstr,wstr,ptr,ptr,ptr,ptr,u32,u32) stub 0xC0000BB8 -
PdhEnumObjectItemsA i32(str,str,str,ptr,ptr,ptr,ptr,u32,u32) stub 0xC0000BB8 -
PdhExpandCounterPathW i32(wstr,ptr,ptr) stub 0xC0000BB8 -
PdhExpandCounterPathA i32(str,ptr,ptr) stub 0xC0000BB8 -
PdhExpandWildCardPathW i32(wstr,wstr,ptr,ptr,u32) stub 0xC0000BB8 -
PdhExpandWildCardPathA i32(str,str,ptr,ptr,u32) stub 0xC0000BB8 -
PdhBrowseCountersW i32(ptr) stub 0x800007D9 -
PdhBrowseCountersA i32(ptr) stub 0x800007D9 -
PdhGetDefaultPerfObjectW i32(wstr,wstr,ptr,ptr) stub 0xC0000BB8 -
PdhGetDefaultPerfObjectA i32(str,str,ptr,ptr) stub 0xC0000BB8 -
PdhGetDefaultPerfCounterW i32(wstr,wstr,wstr,ptr,ptr) stub 0xC0000BB8 -
PdhGetDefaultPerfCounterA i32(str,str,str,ptr,ptr) stub 0xC0000BB8 -
PdhGetCounterInfoW i32(handle,u8,ptr,ptr) stub 0xC0000BBC -
PdhGetCounterInfoA i32(handle,u8,ptr,ptr) stub 0xC0000BBC -
PdhGetCounterTimeBase i32(handle,ptr) stub 0xC0000BBC -
PdhGetRawCounterValue i32(handle,ptr,ptr) stub 0xC0000BBC -
PdhGetRawCounterArrayW i32(handle,ptr,ptr,ptr) stub 0xC0000BBC -
PdhGetRawCounterArrayA i32(handle,ptr,ptr,ptr) stub 0xC0000BBC -
PdhCalculateCounterFromRawValue i32(handle,u32,ptr,ptr,ptr) stub 0xC0000BBC -
PdhFormatFromRawValue i32(u32,u32,ptr,ptr,ptr,ptr) stub 0xC0000BBD -
PdhComputeCounterStatistics i32(handle,u32,u32,u32,ptr,ptr) stub 0xC0000BBC -
PdhCollectQueryDataEx i32(handle,u32,handle) stub 0xC0000BBC -
PdhCollectQueryDataWithTime i32(handle,ptr) stub 0xC0000BBC -
PdhValidatePathW i32(wstr) stub 0xC0000BB9 -
PdhValidatePathA i32(str) stub 0xC0000BB9 -
PdhValidatePathExW i32(handle,wstr) stub 0xC0000BB9 -
PdhValidatePathExA i32(handle,str) stub 0xC0000BB9 -
PdhParseCounterPathW i32(wstr,ptr,ptr,u32) stub 0xC0000BC0 -
PdhParseCounterPathA i32(str,ptr,ptr,u32) stub 0xC0000BC0 -
PdhParseInstanceNameW i32(wstr,ptr,ptr,ptr,ptr,ptr) stub 0xC0000BC5 -
PdhParseInstanceNameA i32(str,ptr,ptr,ptr,ptr,ptr) stub 0xC0000BC5 -
PdhOpenLogW i32(wstr,u32,ptr,handle,u32,wstr,ptr) stub 0xC0000BC9 -
PdhOpenLogA i32(str,u32,ptr,handle,u32,str,ptr) stub 0xC0000BC9 -
PdhUpdateLogW i32(handle,wstr) stub 0xC0000BBC -
PdhUpdateLogA i32(handle,str) stub 0xC0000BBC -
PdhCloseLog i32(handle,u32) stub 0xC0000BBC -
PdhGetLogFileSize i32(handle,ptr) stub 0xC0000BBC -
PdhSelectDataSourceW i32(handle,u32,ptr,ptr) stub 0x800007D9 -
PdhSelectDataSourceA i32(handle,u32,ptr,ptr) stub 0x800007D9 -
PdhGetDataSourceTimeRangeW i32(wstr,ptr,ptr,ptr) stub 0xC0000BC9 -
PdhGetDataSourceTimeRangeA i32(str,ptr,ptr,ptr) stub 0xC0000BC9 -
PdhSetQueryTimeRange i32(handle,ptr) stub 0xC0000BBC -
PdhReadRawLogRecord i32(handle,u64,ptr,ptr) stub 0xC0000BBC -
PdhBindInputDataSourceW i32(ptr,wstr) stub 0xC0000BC9 -
PdhBindInputDataSourceA i32(ptr,str) stub 0xC0000BC9 -

# With a data source as a handle: none can be bound.
module sys_rest pdh
PdhOpenQueryH i32(handle,u64,ptr) stub 0xC0000BBC -
PdhBrowseCountersHW i32(ptr) stub 0x800007D9 -
PdhBrowseCountersHA i32(ptr) stub 0x800007D9 -
PdhEnumMachinesHW i32(handle,ptr,ptr) stub 0xC0000BBC -
PdhEnumMachinesHA i32(handle,ptr,ptr) stub 0xC0000BBC -
PdhEnumObjectsHW i32(handle,wstr,ptr,ptr,u32,bool) stub 0xC0000BBC -
PdhEnumObjectsHA i32(handle,str,ptr,ptr,u32,bool) stub 0xC0000BBC -
PdhEnumObjectItemsHW i32(handle,wstr,wstr,ptr,ptr,ptr,ptr,u32,u32) stub 0xC0000BBC -
PdhEnumObjectItemsHA i32(handle,str,str,ptr,ptr,ptr,ptr,u32,u32) stub 0xC0000BBC -
PdhExpandWildCardPathHW i32(handle,wstr,ptr,ptr,u32) stub 0xC0000BBC -
PdhExpandWildCardPathHA i32(handle,str,ptr,ptr,u32) stub 0xC0000BBC -
PdhGetDefaultPerfCounterHW i32(handle,wstr,wstr,ptr,ptr) stub 0xC0000BBC -
PdhGetDefaultPerfCounterHA i32(handle,str,str,ptr,ptr) stub 0xC0000BBC -
PdhGetDefaultPerfObjectHW i32(handle,wstr,ptr,ptr) stub 0xC0000BBC -
PdhGetDefaultPerfObjectHA i32(handle,str,ptr,ptr) stub 0xC0000BBC -
PdhGetDataSourceTimeRangeH i32(handle,ptr,ptr,ptr) stub 0xC0000BBC -
PdhEnumLogSetNamesW i32(wstr,ptr,ptr) stub 0xC0000BC9 -
PdhEnumLogSetNamesA i32(str,ptr,ptr) stub 0xC0000BC9 -
PdhGetLogSetGUID i32(handle,ptr,ptr) stub 0xC0000BBC -
PdhSetLogSetRunID i32(handle,i32) stub 0xC0000BBC -
PdhCreateSQLTablesW i32(wstr) stub 0xC0000BC9 -
PdhCreateSQLTablesA i32(str) stub 0xC0000BC9 -
PdhVerifySQLDBW i32(wstr) stub 0xC0000BC9 -
PdhVerifySQLDBA i32(str) stub 0xC0000BC9 -
