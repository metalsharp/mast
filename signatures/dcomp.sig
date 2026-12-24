# dcomp.dll: DirectComposition. Mast has no composition tree, and says so with E_NOTIMPL: programs draw into their windows then. The
# DLL is there for those that name it among their imports.
dll dcomp.dll 0x191000000

module small dcomp
DCompositionCreateDevice i32(ptr,ptr,ptr) stub 0x80004001 -
DCompositionCreateDevice2 i32(ptr,ptr,ptr) stub 0x80004001 -
DCompositionCreateDevice3 i32(ptr,ptr,ptr) stub 0x80004001 -
DCompositionCreateSurfaceHandle i32(u32,ptr,ptr) stub 0x80004001 -
DCompositionAttachMouseWheelToHwnd i32(ptr,handle,bool) stub 0x80004001 -
DCompositionAttachMouseDragToHwnd i32(ptr,handle,bool) stub 0x80004001 -
DCompositionGetFrameId i32(i32,ptr) stub 0x80004001 -
DCompositionGetStatistics i32(ptr,ptr,u32,ptr,ptr) stub 0x80004001 -
DCompositionGetTargetStatistics i32(ptr,ptr,ptr) stub 0x80004001 -
DCompositionBoostCompositorClock i32(bool) stub 0x80004001 -
DCompositionWaitForCompositorClock u32(u32,ptr,u32) stub 0xFFFFFFFF 50
