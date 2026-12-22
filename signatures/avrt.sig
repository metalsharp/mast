# avrt.dll: the Multimedia Class Scheduler Service.
dll avrt.dll 0x186200000

module avrt avrt
AvSetMmThreadCharacteristicsW handle(wstr,ptr) implemented
AvSetMmThreadCharacteristicsA handle(str,ptr) implemented
AvSetMmMaxThreadCharacteristicsW handle(wstr,wstr,ptr) partial
AvSetMmMaxThreadCharacteristicsA handle(str,str,ptr) partial
AvSetMmThreadPriority bool(handle,i32) implemented
AvRevertMmThreadCharacteristics bool(handle) implemented
AvQuerySystemResponsiveness bool(handle,ptr) implemented
AvRtCreateThreadOrderingGroup bool(ptr,ptr,ptr,ptr) partial
AvRtWaitOnThreadOrderingGroup bool(handle) partial
AvRtLeaveThreadOrderingGroup bool(handle) partial
AvRtDeleteThreadOrderingGroup bool(handle) partial
