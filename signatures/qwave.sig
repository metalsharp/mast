# qwave.dll: the quality of a network's service, which can't be asked for: ERROR_SERVICE_DEPENDENCY_FAIL.
dll qwave.dll 0x189600000

module small qos2
QOSCreateHandle bool(ptr,ptr) stub 0 1068
QOSCloseHandle bool(handle) stub 0 6
QOSAddSocketToFlow bool(handle,u64,ptr,u32,u32,ptr) stub 0 6
QOSRemoveSocketFromFlow bool(handle,u64,u32,u32) stub 0 6
