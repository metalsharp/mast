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
