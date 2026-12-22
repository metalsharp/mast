# wevtapi.dll: the event logs, of which there are none.
dll wevtapi.dll 0x188800000

module small winevt
EvtQuery handle(handle,wstr,wstr,u32) implemented
EvtNext bool(handle,u32,ptr,u32,u32,ptr) implemented
EvtCreateRenderContext handle(u32,ptr,u32) implemented
EvtRender bool(handle,handle,u32,u32,ptr,ptr,ptr) implemented
EvtClose bool(handle) implemented
