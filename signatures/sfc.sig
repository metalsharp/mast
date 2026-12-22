# sfc.dll: the system's files, none of which is protected. ERROR_FILE_NOT_FOUND.
dll sfc.dll 0x189400000

module small sfc
SfcIsFileProtected bool(handle,wstr) stub 0 2
