# sfc.dll: the system's files, none of which is protected. ERROR_FILE_NOT_FOUND. And srclient.dll, whose restore points
# setups also look for here, DirectX's by the name without a letter.
dll sfc.dll 0x189400000

module small sfc
SfcIsFileProtected bool(handle,wstr) stub 0 2
# ERROR_NO_MORE_FILES.
SfcGetNextProtectedFile bool(handle,ptr) stub 0 18
SRSetRestorePoint bool(ptr,ptr) implemented
SRSetRestorePointA bool(ptr,ptr) implemented
SRSetRestorePointW bool(ptr,ptr) implemented

dll srclient.dll 0x190600000

SRSetRestorePointA = sfc.SRSetRestorePointA
SRSetRestorePointW = sfc.SRSetRestorePointW
