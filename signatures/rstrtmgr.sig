# rstrtmgr.dll: the Restart Manager, which tells installers which programs hold their files, see runtime/src/restart.rt.
dll rstrtmgr.dll 0x18BE00000

module restart restartmanager
RmStartSession u32(ptr,u32,ptr) implemented
RmJoinSession u32(ptr,wstr) partial
RmRegisterResources u32(u32,u32,ptr,u32,ptr,u32,ptr) partial
RmGetList u32(u32,ptr,ptr,ptr,ptr) partial
RmShutdown u32(u32,u32,ptr) partial
RmRestart u32(u32,u32,ptr) partial
RmCancelCurrentTask u32(u32) partial
RmEndSession u32(u32) implemented
