# uxtheme.dll: visual styles, which are off: Mast's controls have their own look, and programs draw their classic
# way. See runtime/src/theme.rt.
dll uxtheme.dll 0x184400000

module theme uxtheme
IsThemeActive i32() implemented
IsAppThemed i32() implemented
IsCompositionActive i32() implemented
OpenThemeData handle(ptr,ptr) implemented
OpenThemeDataEx handle(ptr,ptr,ptr) implemented
OpenThemeDataForDpi handle(ptr,ptr,ptr) implemented
CloseThemeData i32(ptr) implemented
GetWindowTheme handle(ptr) implemented
SetWindowTheme i32(ptr,ptr,ptr) implemented
EnableThemeDialogTexture i32(ptr,ptr) implemented
IsThemeDialogTextureEnabled i32(ptr) implemented
EnableTheming i32(ptr) implemented
SetThemeAppProperties void(ptr) implemented
GetThemeAppProperties u32() implemented
IsThemePartDefined i32(ptr,ptr,ptr) implemented
IsThemeBackgroundPartiallyTransparent i32(ptr,ptr,ptr) implemented
DrawThemeBackground i32(ptr,ptr,ptr,ptr,ptr,ptr) implemented
DrawThemeBackgroundEx i32(ptr,ptr,ptr,ptr,ptr,ptr) @47 implemented
DrawThemeText i32(ptr,ptr,ptr,ptr,ptr,ptr,ptr,ptr,ptr) implemented
DrawThemeTextEx i32(ptr,ptr,ptr,ptr,ptr,ptr,ptr,ptr,ptr) implemented
DrawThemeEdge i32(ptr,ptr,ptr,ptr,ptr,ptr,ptr,ptr) implemented
DrawThemeIcon i32(ptr,ptr,ptr,ptr,ptr,ptr,ptr) implemented
DrawThemeParentBackground i32(ptr,ptr,ptr) implemented
DrawThemeParentBackgroundEx i32(ptr,ptr,ptr,ptr) implemented
GetThemePartSize i32(ptr,ptr,ptr,ptr,ptr,ptr,ptr) implemented
GetThemeBackgroundContentRect i32(ptr,ptr,ptr,ptr,ptr,ptr) implemented
GetThemeBackgroundExtent i32(ptr,ptr,ptr,ptr,ptr,ptr) implemented
GetThemeTextExtent i32(ptr,ptr,ptr,ptr,ptr,ptr,ptr,ptr,ptr) implemented
GetThemeColor i32(ptr,ptr,ptr,ptr,ptr) implemented
GetThemeInt i32(ptr,ptr,ptr,ptr,ptr) implemented
GetThemeMargins i32(ptr,ptr,ptr,ptr,ptr,ptr,ptr) implemented
GetThemeFont i32(ptr,ptr,ptr,ptr,ptr,ptr) implemented
GetThemeSysFont i32(ptr,ptr,ptr) implemented
GetThemeSysColor u32(ptr,ptr) implemented
GetThemeSysColorBrush handle(ptr,ptr) implemented
GetThemeSysSize i32(ptr,ptr) implemented
GetThemeSysBool i32(ptr,ptr) implemented
GetThemeBool i32(ptr,ptr,ptr,ptr,ptr) implemented
GetThemeEnumValue i32(ptr,ptr,ptr,ptr,ptr) implemented
GetThemeMetric i32(ptr,ptr,ptr,ptr,ptr,ptr) implemented
GetThemePosition i32(ptr,ptr,ptr,ptr,ptr) implemented
GetThemeRect i32(ptr,ptr,ptr,ptr,ptr) implemented
GetThemeString i32(ptr,ptr,ptr,ptr,ptr,ptr) implemented
GetThemeTransitionDuration i32(ptr,ptr,ptr,ptr,ptr,ptr) implemented
HitTestThemeBackground i32(ptr,ptr,ptr,ptr,ptr,ptr,ptr,ptr,ptr) implemented
SetWindowThemeAttribute i32(ptr,ptr,ptr,ptr) implemented
BufferedPaintInit i32() implemented
BufferedPaintUnInit i32() implemented
BeginBufferedPaint handle(ptr,ptr,ptr,ptr,ptr) implemented
EndBufferedPaint i32(ptr,ptr) implemented
BufferedPaintSetAlpha i32(ptr,ptr,ptr) implemented
BufferedPaintClear i32(ptr,ptr) implemented
BufferedPaintRenderAnimation i32(ptr,ptr) implemented
BufferedPaintStopAllAnimations i32(ptr) implemented
GetBufferedPaintBits i32(ptr,ptr,ptr) implemented
GetBufferedPaintDC handle(ptr) implemented
GetBufferedPaintTargetDC handle(ptr) implemented
BeginBufferedAnimation handle(handle,handle,ptr,u32,ptr,ptr,ptr,ptr) partial
EndBufferedAnimation i32(handle,bool) partial
# No theme is active, and so no theme's handle is good.

module theme uxtheme
GetCurrentThemeName i32(ptr,i32,ptr,i32,ptr,i32) stub 0x80070490 -
GetThemeBackgroundRegion i32(handle,handle,i32,i32,ptr,ptr) stub 0x80070006 -
GetThemePropertyOrigin i32(handle,i32,i32,i32,ptr) stub 0x80070006 -

module sys_rest uxtheme
GetBufferedPaintTargetRect i32(handle,ptr) stub 0x80070006 -
GetThemeAnimationProperty i32(handle,i32,i32,i32,ptr,u32,ptr) stub 0x80070006 -
GetThemeAnimationTransform i32(handle,i32,i32,u32,ptr,u32,ptr) stub 0x80070006 -
GetThemeTimingFunction i32(handle,i32,ptr,u32,ptr) stub 0x80070006 -
GetThemeBitmap i32(handle,i32,i32,i32,u32,ptr) stub 0x80070006 -
GetThemeDocumentationProperty i32(wstr,wstr,ptr,i32) stub 0x80070002 -
GetThemeFilename i32(handle,i32,i32,i32,ptr,i32) stub 0x80070006 -
GetThemeIntList i32(handle,i32,i32,i32,ptr) stub 0x80070006 -
GetThemeStream i32(handle,i32,i32,i32,ptr,ptr,handle) stub 0x80070006 -
GetThemeSysInt i32(handle,i32,ptr) stub 0x80070006 -
GetThemeSysString i32(handle,i32,ptr,i32) stub 0x80070006 -
GetThemeTextMetrics i32(handle,handle,i32,i32,ptr) stub 0x80070006 -
BeginPanningFeedback bool(handle) stub 0 50
EndPanningFeedback bool(handle,bool) stub 0 50
UpdatePanningFeedback bool(handle,i32,i32,bool) stub 0 50
