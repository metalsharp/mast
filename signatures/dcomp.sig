# dcomp.dll: DirectComposition, see runtime/src/dcomp.rt. Without an engine that gives composition swap chains a layer, and by the functions of
# its second version, a program is told E_NOTIMPL, and draws into its windows then.
dll dcomp.dll 0x191000000

module dcomp -
DCompositionCreateDevice i32(ptr,ptr,ptr) partial https://learn.microsoft.com/en-us/windows/win32/api/dcomp/nf-dcomp-dcompositioncreatedevice

module small dcomp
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

# The methods of Mast's own objects. A number's setter is one function for all the objects, by its place among their numbers: MastDc_F with the
# value, MastDc_A with an animation.
same ole32.dll MastObject_QueryInterface MastObject_AddRef MastObject_Release
module dcomp -
MastDc_Commit i32(ptr) implemented https://learn.microsoft.com/en-us/windows/win32/api/dcomp/nf-dcomp-idcompositiondevice-commit
MastDc_WaitForCommitCompletion i32(ptr) implemented https://learn.microsoft.com/en-us/windows/win32/api/dcomp/nf-dcomp-idcompositiondevice-waitforcommitcompletion
MastDc_GetFrameStatistics i32(ptr,ptr) implemented https://learn.microsoft.com/en-us/windows/win32/api/dcomp/nf-dcomp-idcompositiondevice-getframestatistics
MastDc_CheckDeviceState i32(ptr,ptr) implemented https://learn.microsoft.com/en-us/windows/win32/api/dcomp/nf-dcomp-idcompositiondevice-checkdevicestate
MastDc_CreateTargetForHwnd i32(ptr,handle,bool,ptr) implemented https://learn.microsoft.com/en-us/windows/win32/api/dcomp/nf-dcomp-idcompositiondevice-createtargetforhwnd
MastDc_CreateVisual i32(ptr,ptr) implemented https://learn.microsoft.com/en-us/windows/win32/api/dcomp/nf-dcomp-idcompositiondevice-createvisual
MastDc_CreateTranslate i32(ptr,ptr) implemented https://learn.microsoft.com/en-us/windows/win32/api/dcomp/nf-dcomp-idcompositiondevice-createtranslatetransform
MastDc_CreateScale i32(ptr,ptr) implemented https://learn.microsoft.com/en-us/windows/win32/api/dcomp/nf-dcomp-idcompositiondevice-createscaletransform
MastDc_CreateRotate i32(ptr,ptr) implemented https://learn.microsoft.com/en-us/windows/win32/api/dcomp/nf-dcomp-idcompositiondevice-createrotatetransform
MastDc_CreateSkew i32(ptr,ptr) implemented https://learn.microsoft.com/en-us/windows/win32/api/dcomp/nf-dcomp-idcompositiondevice-createskewtransform
MastDc_CreateMatrix i32(ptr,ptr) implemented https://learn.microsoft.com/en-us/windows/win32/api/dcomp/nf-dcomp-idcompositiondevice-creatematrixtransform
MastDc_CreateEffectGroup i32(ptr,ptr) implemented https://learn.microsoft.com/en-us/windows/win32/api/dcomp/nf-dcomp-idcompositiondevice-createeffectgroup
MastDc_CreateClip i32(ptr,ptr) implemented https://learn.microsoft.com/en-us/windows/win32/api/dcomp/nf-dcomp-idcompositiondevice-createrectangleclip
MastDc_CreateAnimation i32(ptr,ptr) partial https://learn.microsoft.com/en-us/windows/win32/api/dcomp/nf-dcomp-idcompositiondevice-createanimation
MastDc_CreateGroup i32(ptr,ptr,u32,ptr) implemented https://learn.microsoft.com/en-us/windows/win32/api/dcomp/nf-dcomp-idcompositiondevice-createtransformgroup
MastDc_CreateSurface i32(ptr,u32,u32,u32,u32,ptr) partial https://learn.microsoft.com/en-us/windows/win32/api/dcomp/nf-dcomp-idcompositiondevice-createsurface
MastDc_No1 i32(ptr,ptr) partial https://learn.microsoft.com/en-us/windows/win32/api/dcomp/nf-dcomp-idcompositiondevice-createtranslatetransform3d
MastDc_NoHandle i32(ptr,handle,ptr) partial https://learn.microsoft.com/en-us/windows/win32/api/dcomp/nf-dcomp-idcompositiondevice-createsurfacefromhandle
MastDc_NoGroup i32(ptr,ptr,u32,ptr) partial https://learn.microsoft.com/en-us/windows/win32/api/dcomp/nf-dcomp-idcompositiondevice-createtransform3dgroup
MastDc_NoSurface i32(ptr,u32,u32,u32,u32,ptr) partial https://learn.microsoft.com/en-us/windows/win32/api/dcomp/nf-dcomp-idcompositiondevice-createvirtualsurface
MastDc_SetRoot i32(ptr,ptr) implemented https://learn.microsoft.com/en-us/windows/win32/api/dcomp/nf-dcomp-idcompositiontarget-setroot
MastDc_AddVisual i32(ptr,ptr,bool,ptr) implemented https://learn.microsoft.com/en-us/windows/win32/api/dcomp/nf-dcomp-idcompositionvisual-addvisual
MastDc_RemoveVisual i32(ptr,ptr) implemented https://learn.microsoft.com/en-us/windows/win32/api/dcomp/nf-dcomp-idcompositionvisual-removevisual
MastDc_RemoveAllVisuals i32(ptr) implemented https://learn.microsoft.com/en-us/windows/win32/api/dcomp/nf-dcomp-idcompositionvisual-removeallvisuals
MastDc_SetTransformObject i32(ptr,ptr) implemented https://learn.microsoft.com/en-us/windows/win32/api/dcomp/nf-dcomp-idcompositionvisual-settransform(idcompositiontransform)
MastDc_SetTransformMatrix i32(ptr,ptr) implemented https://learn.microsoft.com/en-us/windows/win32/api/dcomp/nf-dcomp-idcompositionvisual-settransform(constd2d_matrix_3x2_f_)
MastDc_SetClipObject i32(ptr,ptr) partial https://learn.microsoft.com/en-us/windows/win32/api/dcomp/nf-dcomp-idcompositionvisual-setclip(idcompositionclip)
MastDc_SetClipRectangle i32(ptr,ptr) implemented https://learn.microsoft.com/en-us/windows/win32/api/dcomp/nf-dcomp-idcompositionvisual-setclip(constd2d_rect_f_)
MastDc_SetEffect i32(ptr,ptr) partial https://learn.microsoft.com/en-us/windows/win32/api/dcomp/nf-dcomp-idcompositionvisual-seteffect
MastDc_SetContent i32(ptr,ptr) partial https://learn.microsoft.com/en-us/windows/win32/api/dcomp/nf-dcomp-idcompositionvisual-setcontent
MastDc_SetInterpolation i32(ptr,u32) implemented https://learn.microsoft.com/en-us/windows/win32/api/dcomp/nf-dcomp-idcompositionvisual-setbitmapinterpolationmode
MastDc_SetBorderMode i32(ptr,u32) partial https://learn.microsoft.com/en-us/windows/win32/api/dcomp/nf-dcomp-idcompositionvisual-setbordermode
MastDc_SetCompositeMode i32(ptr,u32) partial https://learn.microsoft.com/en-us/windows/win32/api/dcomp/nf-dcomp-idcompositionvisual-setcompositemode
MastDc_SetOther i32(ptr,ptr) partial https://learn.microsoft.com/en-us/windows/win32/api/dcomp/nf-dcomp-idcompositionvisual-settransformparent
MastDc_F0 i32(ptr,f32) implemented https://learn.microsoft.com/en-us/windows/win32/api/dcomp/nf-dcomp-idcompositionvisual-setoffsetx(float)
MastDc_A0 i32(ptr,ptr) partial https://learn.microsoft.com/en-us/windows/win32/api/dcomp/nf-dcomp-idcompositionvisual-setoffsetx(idcompositionanimation)
MastDc_F1 i32(ptr,f32) implemented https://learn.microsoft.com/en-us/windows/win32/api/dcomp/nf-dcomp-idcompositionvisual-setoffsetx(float)
MastDc_A1 i32(ptr,ptr) partial https://learn.microsoft.com/en-us/windows/win32/api/dcomp/nf-dcomp-idcompositionvisual-setoffsetx(idcompositionanimation)
MastDc_F2 i32(ptr,f32) implemented https://learn.microsoft.com/en-us/windows/win32/api/dcomp/nf-dcomp-idcompositionvisual-setoffsetx(float)
MastDc_A2 i32(ptr,ptr) partial https://learn.microsoft.com/en-us/windows/win32/api/dcomp/nf-dcomp-idcompositionvisual-setoffsetx(idcompositionanimation)
MastDc_F3 i32(ptr,f32) implemented https://learn.microsoft.com/en-us/windows/win32/api/dcomp/nf-dcomp-idcompositionvisual-setoffsetx(float)
MastDc_A3 i32(ptr,ptr) partial https://learn.microsoft.com/en-us/windows/win32/api/dcomp/nf-dcomp-idcompositionvisual-setoffsetx(idcompositionanimation)
MastDc_F4 i32(ptr,f32) implemented https://learn.microsoft.com/en-us/windows/win32/api/dcomp/nf-dcomp-idcompositionvisual-setoffsetx(float)
MastDc_A4 i32(ptr,ptr) partial https://learn.microsoft.com/en-us/windows/win32/api/dcomp/nf-dcomp-idcompositionvisual-setoffsetx(idcompositionanimation)
MastDc_F5 i32(ptr,f32) implemented https://learn.microsoft.com/en-us/windows/win32/api/dcomp/nf-dcomp-idcompositionvisual-setoffsetx(float)
MastDc_A5 i32(ptr,ptr) partial https://learn.microsoft.com/en-us/windows/win32/api/dcomp/nf-dcomp-idcompositionvisual-setoffsetx(idcompositionanimation)
MastDc_F6 i32(ptr,f32) implemented https://learn.microsoft.com/en-us/windows/win32/api/dcomp/nf-dcomp-idcompositionvisual-setoffsetx(float)
MastDc_A6 i32(ptr,ptr) partial https://learn.microsoft.com/en-us/windows/win32/api/dcomp/nf-dcomp-idcompositionvisual-setoffsetx(idcompositionanimation)
MastDc_F7 i32(ptr,f32) implemented https://learn.microsoft.com/en-us/windows/win32/api/dcomp/nf-dcomp-idcompositionvisual-setoffsetx(float)
MastDc_A7 i32(ptr,ptr) partial https://learn.microsoft.com/en-us/windows/win32/api/dcomp/nf-dcomp-idcompositionvisual-setoffsetx(idcompositionanimation)
MastDc_F8 i32(ptr,f32) implemented https://learn.microsoft.com/en-us/windows/win32/api/dcomp/nf-dcomp-idcompositionvisual-setoffsetx(float)
MastDc_A8 i32(ptr,ptr) partial https://learn.microsoft.com/en-us/windows/win32/api/dcomp/nf-dcomp-idcompositionvisual-setoffsetx(idcompositionanimation)
MastDc_F9 i32(ptr,f32) implemented https://learn.microsoft.com/en-us/windows/win32/api/dcomp/nf-dcomp-idcompositionvisual-setoffsetx(float)
MastDc_A9 i32(ptr,ptr) partial https://learn.microsoft.com/en-us/windows/win32/api/dcomp/nf-dcomp-idcompositionvisual-setoffsetx(idcompositionanimation)
MastDc_F10 i32(ptr,f32) implemented https://learn.microsoft.com/en-us/windows/win32/api/dcomp/nf-dcomp-idcompositionvisual-setoffsetx(float)
MastDc_A10 i32(ptr,ptr) partial https://learn.microsoft.com/en-us/windows/win32/api/dcomp/nf-dcomp-idcompositionvisual-setoffsetx(idcompositionanimation)
MastDc_F11 i32(ptr,f32) implemented https://learn.microsoft.com/en-us/windows/win32/api/dcomp/nf-dcomp-idcompositionvisual-setoffsetx(float)
MastDc_A11 i32(ptr,ptr) partial https://learn.microsoft.com/en-us/windows/win32/api/dcomp/nf-dcomp-idcompositionvisual-setoffsetx(idcompositionanimation)
MastDc_SetMatrix i32(ptr,ptr) implemented https://learn.microsoft.com/en-us/windows/win32/api/dcomp/nf-dcomp-idcompositionmatrixtransform-setmatrix
MastDc_SetElement i32(ptr,i32,i32,f32) implemented https://learn.microsoft.com/en-us/windows/win32/api/dcomp/nf-dcomp-idcompositionmatrixtransform-setmatrixelement(int_int_float)
MastDc_AnimateElement i32(ptr,i32,i32,ptr) partial https://learn.microsoft.com/en-us/windows/win32/api/dcomp/nf-dcomp-idcompositionmatrixtransform-setmatrixelement(int_int_idcompositionanimation)
MastDc_Reset i32(ptr) implemented https://learn.microsoft.com/en-us/windows/win32/api/dcomp/nf-dcomp-idcompositionanimation-reset
MastDc_SetBeginTime i32(ptr,i64) partial https://learn.microsoft.com/en-us/windows/win32/api/dcomp/nf-dcomp-idcompositionanimation-setabsolutebegintime
MastDc_AddCubic i32(ptr,f64,f32,f32,f32,f32) partial https://learn.microsoft.com/en-us/windows/win32/api/dcomp/nf-dcomp-idcompositionanimation-addcubic
MastDc_AddSinusoidal i32(ptr,f64,f32,f32,f32,f32) partial https://learn.microsoft.com/en-us/windows/win32/api/dcomp/nf-dcomp-idcompositionanimation-addsinusoidal
MastDc_AddRepeat i32(ptr,f64,f64) partial https://learn.microsoft.com/en-us/windows/win32/api/dcomp/nf-dcomp-idcompositionanimation-addrepeat
MastDc_End i32(ptr,f64,f32) implemented https://learn.microsoft.com/en-us/windows/win32/api/dcomp/nf-dcomp-idcompositionanimation-end
MastDc_BeginDraw i32(ptr,ptr,ptr,ptr,ptr) partial https://learn.microsoft.com/en-us/windows/win32/api/dcomp/nf-dcomp-idcompositionsurface-begindraw
MastDc_EndDraw i32(ptr) partial https://learn.microsoft.com/en-us/windows/win32/api/dcomp/nf-dcomp-idcompositionsurface-enddraw
MastDc_SuspendDraw i32(ptr) implemented https://learn.microsoft.com/en-us/windows/win32/api/dcomp/nf-dcomp-idcompositionsurface-suspenddraw
MastDc_ResumeDraw i32(ptr) implemented https://learn.microsoft.com/en-us/windows/win32/api/dcomp/nf-dcomp-idcompositionsurface-resumedraw
MastDc_Scroll i32(ptr,ptr,ptr,i32,i32) partial https://learn.microsoft.com/en-us/windows/win32/api/dcomp/nf-dcomp-idcompositionsurface-scroll
data MastDcTables 6656
