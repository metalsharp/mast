# comctl32.dll: the common controls of version 6, Mast's own, drawn in the neutral theme of user32's controls; image
# lists; window subclassing; the dynamic arrays DPA and DSA. Its classes are registered when it is loaded.
dll comctl32.dll 0x183500000

module common commctrl
InitCommonControls void() @17 implemented
InitCommonControlsEx bool(ptr) implemented
DllGetVersion i32(ptr) implemented
InitMUILanguage void(u16) implemented
GetMUILanguage u16() implemented
SetWindowSubclass bool(handle,ptr,u64,u64) @410 implemented
GetWindowSubclass bool(handle,ptr,u64,ptr) @411 implemented
RemoveWindowSubclass bool(handle,ptr,u64) @412 implemented
DefSubclassProc i64(handle,u32,u64,i64) @413 implemented
MastSubclassProc i64(handle,u32,u64,i64) implemented
GetEffectiveClientRect void(handle,ptr,ptr) implemented
ShowHideMenuCtl bool(handle,u64,ptr) implemented
MenuHelp void(u32,u64,i64,handle,handle,handle,ptr) implemented
CreateStatusWindowW handle(i32,wstr,handle,u32) implemented
CreateStatusWindowA handle(i32,str,handle,u32) implemented
DrawStatusTextW void(handle,ptr,wstr,u32) implemented
DrawStatusTextA void(handle,ptr,str,u32) implemented
CreateUpDownControl handle(u32,i32,i32,i32,i32,handle,i32,handle,handle,i32,i32,i32) @16 implemented
CreateToolbarEx handle(handle,u32,u32,i32,handle,u64,ptr,i32,i32,i32,i32,i32,u32) partial
CreateMappedBitmap handle(handle,i64,u32,ptr,i32) implemented
MakeDragList bool(handle) implemented
LBItemFromPt i32(handle,u64,bool) implemented
DrawInsert void(handle,handle,i32) implemented
InitializeFlatSB bool(handle) implemented
UninitializeFlatSB i32(handle) implemented
FlatSB_SetScrollProp bool(handle,u32,i64,bool) partial
FlatSB_GetScrollProp bool(handle,i32,ptr) partial
DrawShadowText i32(handle,ptr,u32,ptr,u32,u32,u32,i32,i32) implemented
MastStatusProc i64(handle,u32,u64,i64) implemented
MastToolbarProc i64(handle,u32,u64,i64) partial
MastTooltipProc i64(handle,u32,u64,i64) implemented
MastTabProc i64(handle,u32,u64,i64) implemented
MastTreeProc i64(handle,u32,u64,i64) partial
MastListViewProc i64(handle,u32,u64,i64) implemented
MastHeaderProc i64(handle,u32,u64,i64) implemented
MastProgressProc i64(handle,u32,u64,i64) implemented
MastTrackbarProc i64(handle,u32,u64,i64) implemented
MastUpDownProc i64(handle,u32,u64,i64) implemented
MastHotkeyProc i64(handle,u32,u64,i64) implemented
MastRebarProc i64(handle,u32,u64,i64) partial
MastComboExProc i64(handle,u32,u64,i64) partial
MastPagerProc i64(handle,u32,u64,i64) partial
MastLinkProc i64(handle,u32,u64,i64) partial
MastDateTimeProc i64(handle,u32,u64,i64) implemented
MastMonthCalProc i64(handle,u32,u64,i64) implemented
MastIPAddressProc i64(handle,u32,u64,i64) partial
MastAnimateProc i64(handle,u32,u64,i64) implemented
MastNativeFontProc i64(handle,u32,u64,i64) implemented
_TrackMouseEvent = user32.TrackMouseEvent

module common dpa_dsa
DPA_Create ptr(i32) @328 implemented
DPA_CreateEx ptr(i32,handle) @340 implemented
DPA_Destroy bool(ptr) @329 implemented
DPA_GetSize u64(ptr) implemented
DPA_Grow bool(ptr,i32) @330 implemented
DPA_Clone ptr(ptr,ptr) @331 implemented
DPA_GetPtr ptr(ptr,i64) @332 implemented
DPA_GetPtrIndex i32(ptr,ptr) @333 implemented
DPA_InsertPtr i32(ptr,i32,ptr) @334 implemented
DPA_SetPtr bool(ptr,i32,ptr) @335 implemented
DPA_DeletePtr ptr(ptr,i32) @336 implemented
DPA_DeleteAllPtrs bool(ptr) @337 implemented
DPA_Sort bool(ptr,ptr,i64) @338 implemented
DPA_Search i32(ptr,ptr,i32,ptr,i64,u32) @339 implemented
DPA_EnumCallback void(ptr,ptr,ptr) @385 implemented
DPA_DestroyCallback void(ptr,ptr,ptr) @386 implemented
DSA_Create ptr(i32,i32) @320 implemented
DSA_Destroy bool(ptr) @321 implemented
DSA_GetItem bool(ptr,i32,ptr) @322 implemented
DSA_GetItemPtr ptr(ptr,i32) @323 implemented
DSA_InsertItem i32(ptr,i32,ptr) @324 implemented
DSA_SetItem bool(ptr,i32,ptr) @325 implemented
DSA_DeleteItem bool(ptr,i32) @326 implemented
DSA_DeleteAllItems bool(ptr) @327 implemented
DSA_GetSize u64(ptr) implemented
DSA_EnumCallback void(ptr,ptr,ptr) @387 implemented
DSA_DestroyCallback void(ptr,ptr,ptr) @388 implemented
Str_SetPtrW bool(ptr,wstr) @236 implemented

module imagelist commctrl
ImageList_Create handle(i32,i32,u32,i32,i32) implemented
ImageList_Destroy bool(handle) implemented
ImageList_GetImageCount i32(handle) implemented
ImageList_SetImageCount bool(handle,u32) implemented
ImageList_GetIconSize bool(handle,ptr,ptr) implemented
ImageList_SetIconSize bool(handle,i32,i32) implemented
ImageList_SetBkColor u32(handle,u32) implemented
ImageList_GetBkColor u32(handle) implemented
ImageList_GetFlags u32(handle) implemented
ImageList_SetFlags bool(handle,u32) implemented
ImageList_Add i32(handle,handle,handle) implemented
ImageList_AddMasked i32(handle,handle,u32) implemented
ImageList_Replace bool(handle,i32,handle,handle) implemented
ImageList_ReplaceIcon i32(handle,i32,handle) implemented
ImageList_Remove bool(handle,i32) implemented
ImageList_Copy bool(handle,i32,handle,i32,u32) implemented
ImageList_Duplicate handle(handle) implemented
ImageList_SetOverlayImage bool(handle,i32,i32) implemented
ImageList_Draw bool(handle,i32,handle,i32,i32,u32) implemented
ImageList_DrawEx bool(handle,i32,handle,i32,i32,i32,i32,u32,u32,u32) implemented
ImageList_DrawIndirect bool(ptr) implemented
ImageList_GetIcon handle(handle,i32,u32) implemented
ImageList_GetImageInfo bool(handle,i32,ptr) implemented
ImageList_LoadImageW handle(handle,ptr,i32,i32,u32,u32,u32) implemented
ImageList_LoadImageA handle(handle,ptr,i32,i32,u32,u32,u32) implemented
ImageList_Merge handle(handle,i32,handle,i32,i32,i32) implemented
ImageList_BeginDrag bool(handle,i32,i32,i32) implemented
ImageList_DragEnter bool(handle,i32,i32) implemented
ImageList_DragMove bool(i32,i32) implemented
ImageList_DragLeave bool(handle) implemented
ImageList_DragShowNolock bool(bool) implemented
ImageList_EndDrag void() implemented
ImageList_SetDragCursorImage bool(handle,i32,i32,i32) implemented
ImageList_GetDragImage handle(ptr,ptr) implemented
ImageList_Read handle(ptr) partial
ImageList_Write bool(handle,ptr) partial
ImageList_ReadEx i32(u32,ptr,ptr,ptr) partial
ImageList_WriteEx i32(handle,u32,ptr) partial
HIMAGELIST_QueryInterface i32(handle,ptr,ptr) partial
ImageList_CoCreateInstance i32(ptr,ptr,ptr,ptr) partial
ImageList_SetColorTable u32(handle,i32,i32,ptr) partial

module updown commctrl
MastUpDownBuddyProc i64(handle,u32,u64,i64,u64,u64) implemented

module tooltip commctrl
MastTooltipToolProc i64(handle,u32,u64,i64,u64,u64) implemented

module listview commctrl
MastListViewEditProc i64(handle,u32,u64,i64,u64,u64) implemented

module treeview commctrl
MastTreeEditProc i64(handle,u32,u64,i64,u64,u64) implemented

module comboex commctrl
MastComboExEditProc i64(handle,u32,u64,i64,u64,u64) implemented

module ipaddress commctrl
MastIPFieldProc i64(handle,u32,u64,i64,u64,u64) implemented

module datetime commctrl
MastDateCalendarProc i64(handle,u32,u64,i64,u64,u64) implemented

module propsheet prsht
PropertySheetW i64(ptr) implemented
PropertySheetA i64(ptr) implemented
CreatePropertySheetPageW ptr(ptr) implemented
CreatePropertySheetPageA ptr(ptr) implemented
DestroyPropertySheetPage bool(ptr) implemented
MastPropSheetProc i64(handle,u32,u64,i64) implemented

module taskdialog commctrl
TaskDialogIndirect i32(ptr,ptr,ptr,ptr) @345 implemented
TaskDialog i32(handle,handle,ptr,ptr,ptr,u32,ptr,ptr) implemented
MastTaskDialogProc i64(handle,u32,u64,i64) implemented

module icons commctrl
LoadIconMetric i32(handle,ptr,i32,ptr) implemented
LoadIconWithScaleDown i32(handle,ptr,i32,i32,ptr) @381 implemented

module common commctrl
CreateStatusWindow = comctl32.CreateStatusWindowA
DrawStatusText = comctl32.DrawStatusTextA
CreatePropertySheetPage = comctl32.CreatePropertySheetPageA
PropertySheet = comctl32.PropertySheetA
ImageList_LoadImage = comctl32.ImageList_LoadImageA
FlatSB_EnableScrollBar = user32.EnableScrollBar
FlatSB_GetScrollInfo = user32.GetScrollInfo
FlatSB_GetScrollPos = user32.GetScrollPos
FlatSB_GetScrollRange = user32.GetScrollRange
FlatSB_SetScrollInfo = user32.SetScrollInfo
FlatSB_SetScrollPos = user32.SetScrollPos
FlatSB_SetScrollRange = user32.SetScrollRange
FlatSB_ShowScrollBar = user32.ShowScrollBar
FlatSB_GetScrollPropPtr bool(handle,i32,ptr) stub 0 - commctrl

module common dpa_dsa
DSA_Clone ptr(ptr) implemented
DSA_Sort bool(ptr,ptr,i64) implemented
DPA_Merge bool(ptr,ptr,u32,ptr,ptr,i64) @11 stub 0 -
DPA_LoadStream i32(ptr,ptr,ptr,ptr) @9 stub 0x80004001 -
DPA_SaveStream i32(ptr,ptr,ptr,ptr) @10 stub 0x80004001 -
CreateMRUListW handle(ptr) @400 stub 0 - https://learn.microsoft.com/en-us/windows/win32/shell/createmrulist
AddMRUStringW i32(handle,wstr) @401 stub 0xFFFFFFFF - https://learn.microsoft.com/en-us/windows/win32/shell/addmrustring
EnumMRUListW i32(handle,i32,ptr,u32) @403 stub 0xFFFFFFFF - https://learn.microsoft.com/en-us/windows/win32/shell/enummrulist
FreeMRUList i32(handle) @152 stub 0 - https://learn.microsoft.com/en-us/windows/win32/shell/freemrulist
