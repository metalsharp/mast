# user32.dll: windows, messages, menus, dialogs, the built-in controls, the clipboard, icons and cursors, on AppKit.
# Each top-level window is an NSWindow; GDI draws its surface with Core Graphics.
dll user32.dll 0x181C00000

module user winuser
CharUpperW ptr(ptr) implemented
CharLowerW ptr(ptr) implemented
CharNextW ptr(ptr) implemented
CharPrevW ptr(ptr,ptr) implemented
CharPrevExA ptr(u16,ptr,ptr,u32) partial
CharUpperA ptr(ptr) implemented
CharLowerA ptr(ptr) implemented
GetMessageW i32(ptr,handle,u32,u32) implemented
GetMessageA i32(ptr,handle,u32,u32) implemented
PeekMessageW bool(ptr,handle,u32,u32,u32) implemented
PeekMessageA bool(ptr,handle,u32,u32,u32) implemented
PostThreadMessageW bool(u32,u32,u64,u64) implemented
PostThreadMessageA bool(u32,u32,u64,u64) implemented
PostQuitMessage void(i32) implemented
TranslateMessage bool(ptr) implemented
DispatchMessageW i64(ptr) implemented
DispatchMessageA i64(ptr) implemented
GetQueueStatus u32(u32) implemented
GetMessageTime i32() implemented
MsgWaitForMultipleObjectsEx u32(u32,ptr,u32,u32,u32) implemented
MsgWaitForMultipleObjects u32(u32,ptr,bool,u32,u32) implemented
MessageBoxW i32(handle,wstr,wstr,u32) partial
MessageBoxA i32(handle,str,str,u32) partial
MessageBoxExW i32(handle,wstr,wstr,u32,u16) partial
GetSystemMetrics i32(i32) partial
MapVirtualKeyW u32(u32,u32) implemented
MapVirtualKeyA u32(u32,u32) implemented
MapVirtualKeyExW u32(u32,u32,handle) implemented

module window winuser
RegisterClassW u16(ptr) implemented
RegisterClassA u16(ptr) implemented
RegisterClassExW u16(ptr) implemented
RegisterClassExA u16(ptr) implemented
UnregisterClassW bool(ptr,handle) implemented
UnregisterClassA bool(ptr,handle) implemented
GetClassInfoW bool(handle,ptr,ptr) implemented
GetClassInfoA bool(handle,ptr,ptr) implemented
GetClassInfoExW bool(handle,ptr,ptr) implemented
GetClassInfoExA bool(handle,ptr,ptr) implemented
GetClassLongPtrW u64(handle,i32) implemented
GetClassLongPtrA u64(handle,i32) implemented
SetClassLongPtrW u64(handle,i32,i64) implemented
SetClassLongPtrA u64(handle,i32,i64) implemented
GetClassLongW u32(handle,i32) implemented
GetClassLongA u32(handle,i32) implemented
SetClassLongW u32(handle,i32,i32) implemented
SetClassLongA u32(handle,i32,i32) implemented
GetClassWord u16(handle,i32) implemented
GetClassNameW i32(handle,ptr,i32) implemented
GetClassNameA i32(handle,ptr,i32) implemented
RealGetWindowClassW u32(handle,ptr,u32) implemented
RealGetWindowClassA u32(handle,ptr,u32) implemented
SendMessageW i64(handle,u32,u64,i64) implemented
SendMessageA i64(handle,u32,u64,i64) implemented
SendMessageTimeoutW i64(handle,u32,u64,i64,u32,u32,ptr) partial
SendMessageTimeoutA i64(handle,u32,u64,i64,u32,u32,ptr) partial
SendNotifyMessageW bool(handle,u32,u64,i64) implemented
SendNotifyMessageA bool(handle,u32,u64,i64) implemented
InSendMessage bool() partial
InSendMessageEx u32(ptr) partial
ReplyMessage bool(i64) partial
PostMessageW bool(handle,u32,u64,i64) implemented
PostMessageA bool(handle,u32,u64,i64) implemented
CallWindowProcW i64(ptr,handle,u32,u64,i64) implemented
CallWindowProcA i64(ptr,handle,u32,u64,i64) implemented
RegisterWindowMessageW u32(wstr) implemented
RegisterWindowMessageA u32(str) implemented
CreateWindowExW handle(u32,ptr,ptr,u32,i32,i32,i32,i32,handle,handle,handle,i64) implemented
CreateWindowExA handle(u32,ptr,ptr,u32,i32,i32,i32,i32,handle,handle,handle,i64) implemented
DestroyWindow bool(handle) implemented
ShowWindow bool(handle,i32) implemented
ShowWindowAsync bool(handle,i32) implemented
ShowOwnedPopups bool(handle,bool) partial
SetWindowPos bool(handle,handle,i32,i32,i32,i32,u32) implemented
MoveWindow bool(handle,i32,i32,i32,i32,bool) implemented
BringWindowToTop bool(handle) implemented
BeginDeferWindowPos handle(i32) partial
DeferWindowPos handle(handle,handle,handle,i32,i32,i32,i32,u32) implemented
EndDeferWindowPos bool(handle) partial
GetWindowRect bool(handle,ptr) implemented
GetClientRect bool(handle,ptr) implemented
MapWindowPoints i32(handle,handle,ptr,u32) implemented
ClientToScreen bool(handle,ptr) implemented
ScreenToClient bool(handle,ptr) implemented
WindowFromPoint handle(u64) implemented
ChildWindowFromPointEx handle(handle,u64,u32) implemented
ChildWindowFromPoint handle(handle,u64) implemented
RealChildWindowFromPoint handle(handle,u64) implemented
AdjustWindowRectEx bool(ptr,u32,bool,u32) implemented
AdjustWindowRect bool(ptr,u32,bool) implemented
AdjustWindowRectExForDpi bool(ptr,u32,bool,u32,u32) implemented
IsWindow bool(handle) implemented
IsWindowVisible bool(handle) implemented
IsWindowEnabled bool(handle) implemented
IsWindowUnicode bool(handle) implemented
IsIconic bool(handle) implemented
IsZoomed bool(handle) implemented
IsChild bool(handle,handle) implemented
EnableWindow bool(handle,bool) implemented
GetParent handle(handle) implemented
GetAncestor handle(handle,u32) implemented
SetParent handle(handle,handle) implemented
GetWindow handle(handle,u32) implemented
GetTopWindow handle(handle) implemented
GetNextWindow handle(handle,u32) implemented
GetDesktopWindow handle() implemented
GetShellWindow handle() implemented
GetLastActivePopup handle(handle) partial
GetWindowThreadProcessId u32(handle,ptr) implemented
GetDlgItem handle(handle,i32) implemented
GetDlgCtrlID i32(handle) implemented
SetDlgCtrlID i32(handle,i32) implemented
EnumWindows bool(ptr,i64) implemented
EnumThreadWindows bool(u32,ptr,i64) implemented
EnumChildWindows bool(handle,ptr,i64) implemented
EnumDesktopWindows bool(handle,ptr,i64) implemented
FindWindowW handle(wstr,wstr) implemented
FindWindowA handle(str,str) implemented
FindWindowExW handle(handle,handle,wstr,wstr) implemented
FindWindowExA handle(handle,handle,str,str) implemented
SetWindowTextW bool(handle,wstr) implemented
SetWindowTextA bool(handle,str) implemented
GetWindowTextW i32(handle,ptr,i32) implemented
GetWindowTextA i32(handle,ptr,i32) implemented
GetWindowTextLengthW i32(handle) implemented
GetWindowTextLengthA i32(handle) implemented
InternalGetWindowText i32(handle,ptr,i32) implemented
GetWindowLongPtrW i64(handle,i32) implemented
GetWindowLongPtrA i64(handle,i32) implemented
SetWindowLongPtrW i64(handle,i32,i64) implemented
SetWindowLongPtrA i64(handle,i32,i64) implemented
GetWindowLongW i32(handle,i32) implemented
GetWindowLongA i32(handle,i32) implemented
SetWindowLongW i32(handle,i32,i32) implemented
SetWindowLongA i32(handle,i32,i32) implemented
GetWindowWord u16(handle,i32) implemented
SetWindowWord u16(handle,i32,u16) implemented
SetPropW bool(handle,ptr,handle) implemented
SetPropA bool(handle,ptr,handle) implemented
GetPropW handle(handle,ptr) implemented
GetPropA handle(handle,ptr) implemented
RemovePropW handle(handle,ptr) implemented
RemovePropA handle(handle,ptr) implemented
GetWindowPlacement bool(handle,ptr) implemented
SetWindowPlacement bool(handle,ptr) implemented
GetWindowInfo bool(handle,ptr) implemented
SetFocus handle(handle) implemented
GetFocus handle() implemented
SetActiveWindow handle(handle) implemented
GetActiveWindow handle() implemented
GetForegroundWindow handle() implemented
SetForegroundWindow bool(handle) implemented
SwitchToThisWindow void(handle,bool) implemented
AllowSetForegroundWindow bool(u32) partial
LockSetForegroundWindow bool(u32) partial
SetCapture handle(handle) implemented
ReleaseCapture bool() implemented
GetCapture handle() implemented
FlashWindow bool(handle,bool) implemented
FlashWindowEx bool(ptr) implemented
CloseWindow bool(handle) implemented
OpenIcon bool(handle) implemented
GetMessagePos u32() implemented
GetMessageExtraInfo i64() partial
GetInputState bool() implemented
WaitMessage bool() implemented
GetKeyState i16(i32) implemented
GetAsyncKeyState i16(i32) implemented
GetKeyboardState bool(ptr) implemented
SetKeyboardState bool(ptr) implemented
GetCursorPos bool(ptr) implemented
GetPhysicalCursorPos bool(ptr) implemented
SetCursorPos bool(i32,i32) implemented
TrackMouseEvent bool(ptr) implemented
DragDetect bool(handle,u64) implemented
SendInput u32(u32,ptr,i32) implemented
keybd_event void(u8,u8,u32,u64) implemented
mouse_event void(u32,u32,u32,u32,u64) implemented
BlockInput bool(bool) implemented
GetLastInputInfo bool(ptr) implemented
PrintWindow bool(handle,handle,u32) implemented

module paint winuser
BeginPaint handle(handle,ptr) implemented
EndPaint bool(handle,ptr) implemented
GetUpdateRect bool(handle,ptr,bool) implemented
GetUpdateRgn i32(handle,handle,bool) implemented
ExcludeUpdateRgn i32(handle,handle) implemented
InvalidateRect bool(handle,ptr,bool) implemented
InvalidateRgn bool(handle,handle,bool) implemented
ValidateRect bool(handle,ptr) implemented
ValidateRgn bool(handle,handle) implemented
RedrawWindow bool(handle,ptr,handle,u32) implemented
UpdateWindow bool(handle) implemented
LockWindowUpdate bool(handle) implemented
GetDC handle(handle) implemented
GetWindowDC handle(handle) implemented
GetDCEx handle(handle,handle,u32) implemented
ReleaseDC i32(handle,handle) implemented
WindowFromDC handle(handle) implemented
ScrollWindowEx i32(handle,i32,i32,ptr,ptr,handle,ptr,u32) implemented
ScrollWindow bool(handle,i32,i32,ptr,ptr) implemented
ScrollDC bool(handle,i32,i32,ptr,ptr,handle,ptr) implemented
SetWindowRgn i32(handle,handle,bool) implemented
GetWindowRgn i32(handle,handle) implemented
GetWindowRgnBox i32(handle,ptr) implemented
DrawAnimatedRects bool(handle,i32,ptr,ptr) partial

module look winuser
GetSysColor u32(i32) implemented
GetSysColorBrush handle(i32) implemented
SetSysColors bool(i32,ptr,ptr) implemented
SetRect bool(ptr,i32,i32,i32,i32) implemented
SetRectEmpty bool(ptr) implemented
CopyRect bool(ptr,ptr) implemented
InflateRect bool(ptr,i32,i32) implemented
OffsetRect bool(ptr,i32,i32) implemented
IntersectRect bool(ptr,ptr,ptr) implemented
UnionRect bool(ptr,ptr,ptr) implemented
SubtractRect bool(ptr,ptr,ptr) implemented
EqualRect bool(ptr,ptr) implemented
IsRectEmpty bool(ptr) implemented
PtInRect bool(ptr,u64) implemented
FillRect i32(handle,ptr,handle) implemented
FrameRect i32(handle,ptr,handle) implemented
InvertRect bool(handle,ptr) implemented
DrawFocusRect bool(handle,ptr) implemented
DrawEdge bool(handle,ptr,u32,u32) implemented
DrawFrameControl bool(handle,ptr,u32,u32) implemented
DrawTextW i32(handle,ptr,i32,ptr,u32) implemented
DrawTextA i32(handle,ptr,i32,ptr,u32) implemented
DrawTextExW i32(handle,ptr,i32,ptr,u32,ptr) implemented
DrawTextExA i32(handle,ptr,i32,ptr,u32,ptr) implemented
TabbedTextOutW i32(handle,i32,i32,ptr,i32,i32,ptr,i32) implemented
TabbedTextOutA i32(handle,i32,i32,ptr,i32,i32,ptr,i32) implemented
GetTabbedTextExtentW u32(handle,ptr,i32,i32,ptr) implemented
GetTabbedTextExtentA u32(handle,ptr,i32,i32,ptr) implemented
GrayStringW bool(handle,handle,ptr,i64,i32,i32,i32,i32,i32) implemented
GrayStringA bool(handle,handle,ptr,i64,i32,i32,i32,i32,i32) implemented
DrawStateW bool(handle,handle,ptr,i64,u64,i32,i32,i32,i32,u32) implemented
DrawStateA bool(handle,handle,ptr,i64,u64,i32,i32,i32,i32,u32) implemented
SystemParametersInfoW bool(u32,u32,ptr,u32) implemented
SystemParametersInfoA bool(u32,u32,ptr,u32) implemented
SystemParametersInfoForDpi bool(u32,u32,ptr,u32,u32) implemented
GetDoubleClickTime u32() partial
SetDoubleClickTime bool(u32) partial
GetDpiForWindow u32(handle) partial
GetDpiForSystem u32() partial
GetSystemMetricsForDpi i32(i32,u32) implemented
SetProcessDPIAware bool() implemented
SetProcessDpiAwarenessContext bool(handle) implemented
SetThreadDpiAwarenessContext handle(handle) implemented
GetThreadDpiAwarenessContext handle() implemented
GetWindowDpiAwarenessContext handle(handle) implemented
AreDpiAwarenessContextsEqual bool(handle,handle) partial
GetAwarenessFromDpiAwarenessContext i32(handle) implemented
IsValidDpiAwarenessContext bool(handle) implemented
IsProcessDPIAware bool() implemented
EnableNonClientDpiScaling bool(handle) partial
LogicalToPhysicalPoint bool(handle,ptr) partial
PhysicalToLogicalPoint bool(handle,ptr) partial
MessageBeep bool(u32) implemented

module icons winuser
LoadIconW handle(handle,ptr) implemented
LoadIconA handle(handle,ptr) implemented
LoadCursorW handle(handle,ptr) implemented
LoadCursorA handle(handle,ptr) implemented
LoadCursorFromFileW handle(ptr) implemented
LoadImageW handle(handle,ptr,u32,i32,i32,u32) implemented
LoadImageA handle(handle,ptr,u32,i32,i32,u32) implemented
LoadBitmapW handle(handle,ptr) implemented
LoadBitmapA handle(handle,ptr) implemented
CreateIconIndirect handle(ptr) implemented
CreateIcon handle(handle,i32,i32,u8,u8,ptr,ptr) implemented
CreateCursor handle(handle,i32,i32,i32,i32,ptr,ptr) implemented
CreateIconFromResourceEx handle(ptr,u32,bool,u32,i32,i32,u32) implemented
CreateIconFromResource handle(ptr,u32,bool,u32) implemented
LookupIconIdFromDirectoryEx i32(ptr,bool,i32,i32,u32) implemented
LookupIconIdFromDirectory i32(ptr,bool) implemented
GetIconInfo bool(handle,ptr) implemented
GetIconInfoExW bool(handle,ptr) implemented
CopyIcon handle(handle) implemented
CopyImage handle(handle,u32,i32,i32,u32) implemented
DestroyIcon bool(handle) implemented
DestroyCursor bool(handle) implemented
DrawIconEx bool(handle,i32,i32,handle,i32,i32,u32,handle,u32) implemented
DrawIcon bool(handle,i32,i32,handle) implemented
SetCursor handle(handle) implemented
GetCursor handle() implemented
ShowCursor i32(bool) implemented
ClipCursor bool(ptr) implemented
GetClipCursor bool(ptr) implemented
GetCursorInfo bool(ptr) implemented
SetSystemCursor bool(handle,u32) partial
same kernelbase.dll LoadStringW LoadStringA

module menu winuser
CreateMenu handle() implemented
CreatePopupMenu handle() implemented
IsMenu bool(handle) implemented
DestroyMenu bool(handle) implemented
AppendMenuW bool(handle,u32,u64,ptr) implemented
AppendMenuA bool(handle,u32,u64,ptr) implemented
InsertMenuW bool(handle,u32,u32,u64,ptr) implemented
InsertMenuA bool(handle,u32,u32,u64,ptr) implemented
ChangeMenuW bool(handle,u32,wstr,u32,u32) implemented -
ChangeMenuA bool(handle,u32,str,u32,u32) implemented -
ModifyMenuW bool(handle,u32,u32,u64,ptr) implemented
ModifyMenuA bool(handle,u32,u32,u64,ptr) implemented
RemoveMenu bool(handle,u32,u32) implemented
DeleteMenu bool(handle,u32,u32) implemented
GetMenuItemCount i32(handle) implemented
GetMenuItemID u32(handle,i32) implemented
GetSubMenu handle(handle,i32) implemented
GetMenuState u32(handle,u32,u32) implemented
GetMenuStringW i32(handle,u32,ptr,i32,u32) implemented
GetMenuStringA i32(handle,u32,ptr,i32,u32) implemented
GetMenuItemInfoW bool(handle,u32,bool,ptr) implemented
GetMenuItemInfoA bool(handle,u32,bool,ptr) implemented
SetMenuItemInfoW bool(handle,u32,bool,ptr) implemented
SetMenuItemInfoA bool(handle,u32,bool,ptr) implemented
InsertMenuItemW bool(handle,u32,bool,ptr) implemented
InsertMenuItemA bool(handle,u32,bool,ptr) implemented
CheckMenuItem u32(handle,u32,u32) implemented
EnableMenuItem i32(handle,u32,u32) implemented
HiliteMenuItem bool(handle,handle,u32,u32) implemented
CheckMenuRadioItem bool(handle,u32,u32,u32,u32) implemented
SetMenuDefaultItem bool(handle,u32,u32) implemented
GetMenuDefaultItem u32(handle,u32,u32) implemented
SetMenuItemBitmaps bool(handle,u32,u32,handle,handle) implemented
GetMenuCheckMarkDimensions i32() implemented
SetMenuInfo bool(handle,ptr) implemented
GetMenuInfo bool(handle,ptr) implemented
GetMenuContextHelpId u32(handle) implemented
SetMenuContextHelpId bool(handle,u32) implemented
GetMenu handle(handle) implemented
SetMenu bool(handle,handle) implemented
DrawMenuBar bool(handle) implemented
GetSystemMenu handle(handle,bool) implemented
LoadMenuIndirectW handle(ptr) implemented
LoadMenuIndirectA handle(ptr) implemented
LoadMenuW handle(handle,ptr) implemented
LoadMenuA handle(handle,ptr) implemented
EndMenu bool() implemented
TrackPopupMenuEx bool(handle,u32,i32,i32,handle,ptr) implemented
TrackPopupMenu bool(handle,u32,i32,i32,i32,handle,ptr) implemented
GetMenuItemRect bool(handle,handle,u32,ptr) implemented
MenuItemFromPoint i32(handle,handle,u64) implemented
GetMenuBarInfo bool(handle,i32,i32,ptr) implemented
CreateAcceleratorTableW handle(ptr,i32) implemented
CreateAcceleratorTableA handle(ptr,i32) implemented
DestroyAcceleratorTable bool(handle) implemented
CopyAcceleratorTableW i32(handle,ptr,i32) implemented
CopyAcceleratorTableA i32(handle,ptr,i32) implemented
LoadAcceleratorsW handle(handle,ptr) implemented
LoadAcceleratorsA handle(handle,ptr) implemented
TranslateAcceleratorW i32(handle,handle,ptr) implemented
TranslateAcceleratorA i32(handle,handle,ptr) implemented

module button winuser
CheckDlgButton bool(handle,i32,u32) implemented
IsDlgButtonChecked u32(handle,i32) implemented
CheckRadioButton bool(handle,i32,i32,i32) implemented

module scroll winuser
SetScrollInfo i32(handle,i32,ptr,bool) implemented
GetScrollInfo bool(handle,i32,ptr) implemented
SetScrollPos i32(handle,i32,i32,bool) implemented
GetScrollPos i32(handle,i32) implemented
SetScrollRange bool(handle,i32,i32,i32,bool) implemented
GetScrollRange bool(handle,i32,ptr,ptr) implemented
ShowScrollBar bool(handle,i32,bool) implemented
EnableScrollBar bool(handle,u32,u32) implemented
GetScrollBarInfo bool(handle,i32,ptr) implemented

module defproc winuser
DefWindowProcW i64(handle,u32,u64,i64) implemented
DefWindowProcA i64(handle,u32,u64,i64) implemented

module controls winuser
MastDesktopProc i64(handle,u32,u64,i64) implemented
MastMessageProc i64(handle,u32,u64,i64) implemented
MastScrollBarProc i64(handle,u32,u64,i64) implemented
MastMenuProc i64(handle,u32,u64,i64) implemented
MastButtonProc i64(handle,u32,u64,i64) implemented
MastStaticProc i64(handle,u32,u64,i64) implemented
MastEditProc i64(handle,u32,u64,i64) implemented
MastListBoxProc i64(handle,u32,u64,i64) implemented
MastComboBoxProc i64(handle,u32,u64,i64) implemented
MastComboLBoxProc i64(handle,u32,u64,i64) implemented
MastDialogProc i64(handle,u32,u64,i64) implemented

module dialog winuser
CreateDialogIndirectParamW handle(handle,ptr,handle,ptr,i64) implemented
CreateDialogIndirectParamA handle(handle,ptr,handle,ptr,i64) implemented
CreateDialogParamW handle(handle,ptr,handle,ptr,i64) implemented
CreateDialogParamA handle(handle,ptr,handle,ptr,i64) implemented
DialogBoxIndirectParamW i64(handle,ptr,handle,ptr,i64) implemented
DialogBoxIndirectParamA i64(handle,ptr,handle,ptr,i64) implemented
DialogBoxParamW i64(handle,ptr,handle,ptr,i64) implemented
DialogBoxParamA i64(handle,ptr,handle,ptr,i64) implemented
EndDialog bool(handle,i64) implemented
GetNextDlgTabItem handle(handle,handle,bool) implemented
GetNextDlgGroupItem handle(handle,handle,bool) implemented
IsDialogMessageW bool(handle,ptr) implemented
IsDialogMessageA bool(handle,ptr) implemented
DefDlgProcW i64(handle,u32,u64,i64) implemented
DefDlgProcA i64(handle,u32,u64,i64) implemented
SetDlgItemTextW bool(handle,i32,wstr) implemented
SetDlgItemTextA bool(handle,i32,str) implemented
GetDlgItemTextW u32(handle,i32,ptr,i32) implemented
GetDlgItemTextA u32(handle,i32,ptr,i32) implemented
SendDlgItemMessageW i64(handle,i32,u32,u64,i64) implemented
SendDlgItemMessageA i64(handle,i32,u32,u64,i64) implemented
SetDlgItemInt bool(handle,i32,u32,bool) implemented
GetDlgItemInt u32(handle,i32,ptr,bool) implemented
MapDialogRect bool(handle,ptr) implemented
GetDialogBaseUnits i32() implemented

module clipboard winuser
OpenClipboard bool(handle) implemented
CloseClipboard bool() implemented
EmptyClipboard bool() implemented
SetClipboardData handle(u32,handle) implemented
GetClipboardData handle(u32) implemented
IsClipboardFormatAvailable bool(u32) implemented
CountClipboardFormats i32() implemented
EnumClipboardFormats u32(u32) implemented
GetPriorityClipboardFormat i32(ptr,i32) implemented
GetUpdatedClipboardFormats bool(ptr,u32,ptr) implemented
GetClipboardSequenceNumber u32() implemented
GetClipboardOwner handle() implemented
GetOpenClipboardWindow handle() implemented
SetClipboardViewer handle(handle) implemented
GetClipboardViewer handle() implemented
ChangeClipboardChain bool(handle,handle) implemented
AddClipboardFormatListener bool(handle) implemented
RemoveClipboardFormatListener bool(handle) implemented
RegisterClipboardFormatW u32(wstr) implemented
RegisterClipboardFormatA u32(str) implemented
GetClipboardFormatNameW i32(u32,ptr,i32) implemented
GetClipboardFormatNameA i32(u32,ptr,i32) implemented

module caret winuser
CreateCaret bool(handle,handle,i32,i32) implemented
DestroyCaret bool() implemented
ShowCaret bool(handle) implemented
HideCaret bool(handle) implemented
SetCaretPos bool(i32,i32) implemented
GetCaretPos bool(ptr) implemented
SetCaretBlinkTime bool(u32) implemented
GetCaretBlinkTime u32() implemented

module timers winuser
SetTimer u64(handle,u64,u32,ptr) implemented
SetCoalescableTimer u64(handle,u64,u32,ptr,u32) implemented
KillTimer bool(handle,u64) implemented
module shlwapi winuser
wvsprintfW i32(ptr,wstr,ptr) implemented
wvsprintfA i32(ptr,str,ptr) implemented
wsprintfW i32(ptr,wstr) implemented
wsprintfA i32(ptr,str) implemented

module user winuser
ExitWindowsEx bool(u32,u32) partial
GetKeyboardLayout handle(u32) implemented
GetKeyboardLayoutList i32(i32,ptr) implemented
ToUnicodeEx i32(u32,u32,ptr,ptr,i32,u32,handle) partial
ToUnicode i32(u32,u32,ptr,ptr,i32,u32) partial
ToAsciiEx i32(u32,u32,ptr,ptr,u32,handle) partial
ToAscii i32(u32,u32,ptr,ptr,u32) partial
IsCharUpperW bool(u16) implemented
IsCharLowerW bool(u16) implemented
IsCharAlphaW bool(u16) implemented
IsCharAlphaNumericW bool(u16) implemented
IsCharUpperA bool(u8) implemented
IsCharLowerA bool(u8) implemented
IsCharAlphaA bool(u8) implemented
IsCharAlphaNumericA bool(u8) implemented
MessageBoxIndirectW i32(ptr) partial
MessageBoxIndirectA i32(ptr) partial
ChangeWindowMessageFilterEx bool(handle,u32,u32,ptr) implemented
ChangeWindowMessageFilter bool(u32,u32) implemented
GetComboBoxInfo bool(handle,ptr) implemented
module monitors winuser
MonitorFromPoint handle(u64,u32) implemented
MonitorFromRect handle(ptr,u32) implemented
MonitorFromWindow handle(handle,u32) implemented
GetMonitorInfoW bool(handle,ptr) implemented
GetMonitorInfoA bool(handle,ptr) implemented
EnumDisplayMonitors bool(handle,ptr,ptr,u64) implemented
EnumDisplayDevicesW bool(wstr,u32,ptr,u32) partial
EnumDisplayDevicesA bool(str,u32,ptr,u32) partial
module winevents winuser
SetWinEventHook handle(u32,u32,handle,ptr,u32,u32,u32) partial
UnhookWinEvent bool(handle) implemented
NotifyWinEvent void(u32,handle,i32,i32) implemented
IsWinEventHookInstalled bool(u32) implemented
module hooks winuser
SetWindowsHookExW handle(i32,ptr,handle,u32) partial
SetWindowsHookExA handle(i32,ptr,handle,u32) partial
SetWindowsHookW handle(i32,ptr) partial
UnhookWindowsHookEx bool(handle) implemented
CallNextHookEx i64(handle,i32,u64,i64) implemented
module window winuser

module pointer winuser
EnableMouseInPointer bool(bool) partial
IsMouseInPointerEnabled bool() implemented
GetPointerType bool(u32,ptr) implemented
GetPointerCursorId bool(u32,ptr) implemented
GetPointerInfo bool(u32,ptr) implemented
GetPointerInfoHistory bool(u32,ptr,ptr) implemented
GetPointerFrameInfo bool(u32,ptr,ptr) implemented
GetPointerFrameInfoHistory bool(u32,ptr,ptr,ptr) implemented
SkipPointerFrameMessages bool(u32) implemented
GetPointerTouchInfo bool(u32,ptr) implemented
GetPointerPenInfo bool(u32,ptr) implemented
GetPointerTouchInfoHistory bool(u32,ptr,ptr) implemented
GetPointerPenInfoHistory bool(u32,ptr,ptr) implemented
GetPointerFrameTouchInfo bool(u32,ptr,ptr) implemented
GetPointerFramePenInfo bool(u32,ptr,ptr) implemented
GetPointerFrameTouchInfoHistory bool(u32,ptr,ptr,ptr) implemented
GetPointerFramePenInfoHistory bool(u32,ptr,ptr,ptr) implemented
module rawinput winuser
RegisterRawInputDevices bool(ptr,u32,u32) partial
GetRegisteredRawInputDevices u32(ptr,ptr,u32) implemented
GetRawInputData u32(handle,u32,ptr,ptr,u32) implemented
GetRawInputBuffer u32(ptr,ptr,u32) implemented
GetRawInputDeviceList u32(ptr,ptr,u32) implemented
GetRawInputDeviceInfoW u32(handle,u32,ptr,ptr) implemented
GetRawInputDeviceInfoA u32(handle,u32,ptr,ptr) implemented
DefRawInputProc i64(ptr,i32,u32) implemented
module display winuser
EnumDisplaySettingsW bool(wstr,u32,ptr) implemented
EnumDisplaySettingsA bool(str,u32,ptr) implemented
EnumDisplaySettingsExW bool(wstr,u32,ptr,u32) implemented
EnumDisplaySettingsExA bool(str,u32,ptr,u32) implemented
ChangeDisplaySettingsW i32(ptr,u32) partial
ChangeDisplaySettingsA i32(ptr,u32) partial
ChangeDisplaySettingsExW i32(wstr,ptr,handle,u32,ptr) partial
ChangeDisplaySettingsExA i32(str,ptr,handle,u32,ptr) partial
GetDisplayConfigBufferSizes i32(u32,ptr,ptr) implemented
QueryDisplayConfig i32(u32,ptr,ptr,ptr,ptr,ptr) implemented
DisplayConfigGetDeviceInfo i32(ptr) partial
DisplayConfigSetDeviceInfo i32(ptr) partial
SetDisplayConfig i32(u32,ptr,u32,ptr,u32) partial
RegisterDeviceNotificationW handle(handle,ptr,u32) partial
RegisterDeviceNotificationA handle(handle,ptr,u32) partial
UnregisterDeviceNotification bool(handle) implemented
RegisterPowerSettingNotification handle(handle,ptr,u32) partial
UnregisterPowerSettingNotification bool(handle) implemented
RegisterSuspendResumeNotification handle(handle,u32) partial
UnregisterSuspendResumeNotification bool(handle) implemented
RegisterTouchWindow bool(handle,u32) implemented
UnregisterTouchWindow bool(handle) implemented
IsTouchWindow bool(handle,ptr) implemented
GetTouchInputInfo bool(handle,u32,ptr,i32) implemented
CloseTouchInputHandle bool(handle) implemented
RegisterPointerDeviceNotifications bool(handle,bool) implemented
GetPointerDevices bool(ptr,ptr) implemented
GetPointerDevice bool(handle,ptr) implemented
GetPointerDeviceRects bool(handle,ptr,ptr) implemented
GetPointerDeviceProperties bool(handle,ptr,ptr) implemented
GetPointerDeviceCursors bool(handle,ptr,ptr) implemented
GetKeyboardLayoutNameW bool(ptr) implemented
GetKeyboardLayoutNameA bool(ptr) implemented
ActivateKeyboardLayout handle(handle,u32) partial
LoadKeyboardLayoutW handle(wstr,u32) partial
LoadKeyboardLayoutA handle(str,u32) partial
UnloadKeyboardLayout bool(handle) implemented
GetKeyNameTextW i32(i32,ptr,i32) implemented
GetKeyNameTextA i32(i32,ptr,i32) implemented
SetWindowDisplayAffinity bool(handle,u32) partial
GetWindowDisplayAffinity bool(handle,ptr) implemented
IsHungAppWindow bool(handle) implemented
IsWindowArranged bool(handle) implemented
DisableProcessWindowsGhosting void() implemented
WaitForInputIdle u32(handle,u32) partial
LogicalToPhysicalPointForPerMonitorDPI bool(handle,ptr) implemented
PhysicalToLogicalPointForPerMonitorDPI bool(handle,ptr) implemented
SetPhysicalCursorPos bool(i32,i32) implemented
GetGUIThreadInfo bool(u32,ptr) partial
module layered winuser
SetLayeredWindowAttributes bool(handle,u32,u8,u32) implemented
GetLayeredWindowAttributes bool(handle,ptr,ptr,ptr) implemented
UpdateLayeredWindow bool(handle,handle,ptr,ptr,handle,ptr,u32,ptr,u32) partial
UpdateLayeredWindowIndirect bool(handle,ptr) partial

module user_more winuser
CharToOemBuffW bool(wstr,ptr,u32) implemented
CharToOemBuffA bool(str,ptr,u32) implemented
OemToCharBuffW bool(str,ptr,u32) implemented
OemToCharBuffA bool(str,ptr,u32) implemented
CharToOemW bool(wstr,ptr) implemented
CharToOemA bool(str,ptr) implemented
OemToCharW bool(str,ptr) implemented
OemToCharA bool(str,ptr) implemented
CharUpperBuffW u32(ptr,u32) implemented
CharUpperBuffA u32(ptr,u32) implemented
CharLowerBuffW u32(ptr,u32) implemented
CharLowerBuffA u32(ptr,u32) implemented
CharNextExA ptr(u16,ptr,u32) implemented
CharNextA ptr(ptr) implemented
CharPrevA ptr(ptr,ptr) implemented
AttachThreadInput bool(u32,u32,bool) implemented
GetGuiResources u32(handle,u32) partial
AnimateWindow bool(handle,u32,u32) partial
WinHelpW bool(handle,wstr,u32,u64) implemented
WinHelpA bool(handle,str,u32,u64) implemented
CallMsgFilterW bool(ptr,i32) implemented
CallMsgFilterA bool(ptr,i32) implemented
LoadCursorFromFileA handle(ptr) implemented
SetProcessDefaultLayout bool(u32) partial
GetProcessDefaultLayout bool(ptr) implemented
MapVirtualKeyExA u32(u32,u32,handle) implemented
VkKeyScanExW i16(u16,handle) implemented
VkKeyScanW i16(u16) implemented
VkKeyScanExA i16(u8,handle) implemented
VkKeyScanA i16(u8) implemented
ShutdownBlockReasonCreate bool(handle,wstr) partial
ShutdownBlockReasonDestroy bool(handle) implemented
InitializeTouchInjection bool(u32,u32) implemented
InjectTouchInput bool(u32,ptr) implemented

module hotkeys winuser
RegisterHotKey bool(handle,i32,u32,u32) partial
UnregisterHotKey bool(handle,i32) implemented

module mdi winuser
MastMdiClientProc i64(handle,u32,u64,i64) implemented
DefFrameProcW i64(handle,handle,u32,u64,i64) partial
DefFrameProcA i64(handle,handle,u32,u64,i64) partial
DefMDIChildProcW i64(handle,u32,u64,i64) partial
DefMDIChildProcA i64(handle,u32,u64,i64) partial
TranslateMDISysAccel bool(handle,ptr) implemented
CreateMDIWindowW handle(ptr,ptr,u32,i32,i32,i32,i32,handle,handle,i64) implemented
CreateMDIWindowA handle(ptr,ptr,u32,i32,i32,i32,i32,handle,handle,i64) implemented

module dde ddeml
DdeInitializeW u32(ptr,ptr,u32,u32) implemented
DdeInitializeA u32(ptr,ptr,u32,u32) implemented
DdeUninitialize bool(u32) implemented
DdeGetLastError u32(u32) implemented
DdeCreateStringHandleW handle(u32,wstr,i32) implemented
DdeCreateStringHandleA handle(u32,str,i32) implemented
DdeFreeStringHandle bool(u32,handle) implemented
DdeKeepStringHandle bool(u32,handle) implemented
DdeCmpStringHandles i32(handle,handle) implemented
DdeQueryStringW u32(u32,handle,ptr,u32,i32) implemented
DdeQueryStringA u32(u32,handle,ptr,u32,i32) implemented
DdeCreateDataHandle handle(u32,ptr,u32,u32,handle,u32,u32) implemented
DdeAddData handle(handle,ptr,u32,u32) implemented
DdeGetData u32(handle,ptr,u32,u32) implemented
DdeAccessData ptr(handle,ptr) implemented
DdeUnaccessData bool(handle) implemented
DdeFreeDataHandle bool(handle) implemented
DdeNameService handle(u32,handle,handle,u32) partial
DdeConnect handle(u32,handle,handle,ptr) partial
DdeDisconnect bool(handle) implemented
DdeSetUserHandle bool(handle,u32,u64) implemented
DdeClientTransaction handle(ptr,u32,handle,handle,u32,u32,u32,ptr) partial
DdePostAdvise bool(u32,handle,handle) implemented
DdeQueryConvInfo u32(handle,u32,ptr) partial
DdeEnableCallback bool(u32,handle,u32) partial
DdeAbandonTransaction bool(u32,handle,u32) partial
DdeImpersonateClient bool(handle) partial

module dde dde
PackDDElParam u64(u32,u64,u64) implemented
UnpackDDElParam bool(u32,u64,ptr,ptr) implemented
FreeDDElParam bool(u32,u64) implemented
ReuseDDElParam u64(u64,u32,u32,u64,u64) implemented

module desktops winuser
GetProcessWindowStation handle() implemented
GetThreadDesktop handle(u32) implemented
GetUserObjectInformationW bool(handle,i32,ptr,u32,ptr) implemented
GetUserObjectInformationA bool(handle,i32,ptr,u32,ptr) implemented
CloseWindowStation bool(handle) implemented
CloseDesktop bool(handle) implemented
CreateWindowStationW handle(wstr,u32,u32,ptr) partial
CreateWindowStationA handle(str,u32,u32,ptr) partial
OpenWindowStationW handle(wstr,bool,u32) implemented
OpenWindowStationA handle(str,bool,u32) implemented
SetProcessWindowStation bool(handle) implemented
CreateDesktopW handle(wstr,wstr,ptr,u32,u32,ptr) partial
CreateDesktopA handle(str,str,ptr,u32,u32,ptr) partial
OpenDesktopW handle(wstr,u32,bool,u32) implemented
OpenDesktopA handle(str,u32,bool,u32) implemented
OpenInputDesktop handle(u32,bool,u32) implemented
SetThreadDesktop bool(handle) implemented
SwitchDesktop bool(handle) implemented
EnumWindowStationsW bool(ptr,i64) implemented
EnumWindowStationsA bool(ptr,i64) implemented
EnumDesktopsW bool(handle,ptr,i64) implemented
EnumDesktopsA bool(handle,ptr,i64) implemented
SetUserObjectInformationW bool(handle,i32,ptr,u32) partial
SetUserObjectInformationA bool(handle,i32,ptr,u32) partial
GetUserObjectSecurity bool(handle,ptr,ptr,u32,ptr) implemented
SetUserObjectSecurity bool(handle,ptr,ptr) partial

module shellapi winuser
PrivateExtractIconsW u32(wstr,i32,i32,i32,ptr,ptr,u32,u32) partial

module user_rest winuser
EnumPropsW i32(handle,ptr) partial
EnumPropsA i32(handle,ptr) partial
EnumPropsExW i32(handle,ptr,i64) partial
EnumPropsExA i32(handle,ptr,i64) partial
SetWindowContextHelpId bool(handle,u32) implemented
GetWindowContextHelpId u32(handle) implemented
SendMessageCallbackW bool(handle,u32,u64,i64,ptr,u64) partial
SendMessageCallbackA bool(handle,u32,u64,i64,ptr,u64) partial
BroadcastSystemMessageW i32(u32,ptr,u32,u64,i64) partial
BroadcastSystemMessageA i32(u32,ptr,u32,u64,i64) partial
BroadcastSystemMessageExW i32(u32,ptr,u32,u64,i64,ptr) partial
BroadcastSystemMessageExA i32(u32,ptr,u32,u64,i64,ptr) partial
BroadcastSystemMessage = user32.BroadcastSystemMessageA
SetMessageExtraInfo i64(i64) partial
GetCurrentInputMessageSource bool(ptr) implemented
UnhookWindowsHook bool(i32,ptr) implemented
CascadeWindows u16(handle,u32,ptr,u32,ptr) implemented
TileWindows u16(handle,u32,ptr,u32,ptr) implemented
ArrangeIconicWindows u32(handle) implemented
AnyPopup bool() implemented
CalculatePopupWindowPosition bool(ptr,ptr,u32,ptr,ptr) implemented
GetTitleBarInfo bool(handle,ptr) implemented
DrawCaption bool(handle,handle,ptr,u32) partial
PaintDesktop bool(handle) implemented
EndTask bool(handle,bool,bool) partial
GetWindowModuleFileNameW u32(handle,ptr,u32) implemented
GetWindowModuleFileNameA u32(handle,ptr,u32) implemented
GetWindowModuleFileName = user32.GetWindowModuleFileNameA
SetClassWord u16(handle,i32,u16) implemented
DlgDirListA i32(handle,ptr,i32,i32,u32) implemented
DlgDirListW i32(handle,ptr,i32,i32,u32) implemented
DlgDirListComboBoxA i32(handle,ptr,i32,i32,u32) implemented
DlgDirListComboBoxW i32(handle,ptr,i32,i32,u32) implemented
DlgDirSelectExA bool(handle,ptr,i32,i32) implemented
DlgDirSelectExW bool(handle,ptr,i32,i32) implemented
DlgDirSelectComboBoxExA bool(handle,ptr,i32,i32) implemented
DlgDirSelectComboBoxExW bool(handle,ptr,i32,i32) implemented
GetListBoxInfo u32(handle) implemented
GetKeyboardType i32(i32) implemented
OemKeyScan u32(u16) implemented
GetMouseMovePointsEx i32(u32,ptr,ptr,i32,u32) implemented
GetIconInfoExA bool(handle,ptr) partial
GetAutoRotationState bool(ptr) implemented
GetDisplayAutoRotationPreferences bool(ptr) implemented
SetDisplayAutoRotationPreferences bool(u32) stub 1 -
GetGestureConfig bool(handle,u32,u32,ptr,ptr,u32) implemented
SetGestureConfig bool(handle,u32,u32,ptr,u32) implemented
GetGestureInfo bool(ptr,ptr) stub 0 6
GetGestureExtraArgs bool(ptr,u32,ptr) stub 0 6
CloseGestureInfoHandle bool(ptr) stub 0 6
MessageBoxExA i32(handle,str,str,u32,u16) partial
PrivateExtractIconsA u32(str,i32,i32,i32,ptr,ptr,u32,u32) partial
CreateDesktopExW handle(wstr,wstr,ptr,u32,u32,ptr,u32,ptr) implemented
CreateDesktopExA handle(str,str,ptr,u32,u32,ptr,u32,ptr) implemented
SetLastErrorEx void(u32,u32) implemented
GetSystemDpiForProcess u32(handle) implemented
GetDpiAwarenessContextForProcess handle(handle) implemented
GetDpiFromDpiAwarenessContext u32(handle) implemented
GetThreadDpiHostingBehavior i32() implemented
SetThreadDpiHostingBehavior i32(i32) implemented
GetWindowDpiHostingBehavior i32(handle) implemented
GetDialogDpiChangeBehavior i32(handle) stub 0 -
SetDialogDpiChangeBehavior bool(handle,i32,i32) stub 1 -
GetDialogControlDpiChangeBehavior i32(handle) stub 0 -
SetDialogControlDpiChangeBehavior bool(handle,i32,i32) stub 1 -
GetAltTabInfoW bool(handle,i32,ptr,ptr,u32) stub 0 1400
GetAltTabInfoA bool(handle,i32,ptr,ptr,u32) stub 0 1400
GetAltTabInfo = user32.GetAltTabInfoA
IsDialogMessage = user32.IsDialogMessageA
CallMsgFilter = user32.CallMsgFilterA
TranslateAccelerator = user32.TranslateAcceleratorA
RealGetWindowClass = user32.RealGetWindowClassA
GetUnpredictedMessagePos = user32.GetMessagePos
WindowFromPhysicalPoint = user32.WindowFromPoint
IsGUIThread bool(bool) stub 1 -
IsImmersiveProcess bool(handle) stub 0 -
IsWow64Message bool() stub 0 -
IsThreadDesktopComposited bool() stub 1 - -
LockWorkStation bool() stub 0 5
SwapMouseButton bool(bool) stub 0 -
SoundSentry bool() stub 0 -
SetMessageQueue bool(i32) stub 1 - -
SetDebugErrorLevel void(u32) stub 0 -
ShutdownBlockReasonQuery bool(handle,ptr,ptr) stub 0 1168
RegisterShellHookWindow bool(handle) stub 1 -
DeregisterShellHookWindow bool(handle) stub 1 -
RegisterTouchHitTestingWindow bool(handle,u32) stub 1 -
EvaluateProximityToRect bool(ptr,ptr,ptr) stub 0 50
EvaluateProximityToPolygon bool(u32,ptr,ptr,ptr) stub 0 50
PackTouchHitTestingProximityEvaluation i64(ptr,ptr) stub 0 -
SetWindowFeedbackSetting bool(handle,u32,u32,u32,ptr) stub 1 -
GetWindowFeedbackSetting bool(handle,u32,u32,ptr,ptr) stub 0 -
GetPointerInputTransform bool(u32,u32,ptr) stub 0 87
GetRawPointerDeviceData bool(u32,u32,u32,ptr,ptr) stub 0 87
RegisterPointerInputTarget bool(handle,u32) stub 0 5
RegisterPointerInputTargetEx bool(handle,u32,bool) stub 0 5
UnregisterPointerInputTarget bool(handle,u32) stub 0 5
UnregisterPointerInputTargetEx bool(handle,u32) stub 0 5
CreateSyntheticPointerDevice handle(u32,u32,u32) stub 0 50
InjectSyntheticPointerInput bool(handle,ptr,u32) stub 0 87
DestroySyntheticPointerDevice void(handle) stub 0 -
WINNLSEnableIME bool(handle,bool) stub 0 - -
WINNLSGetEnableStatus bool(handle) stub 0 - -
WINNLSGetIMEHotkey u32(handle) stub 0 - -

module user_rest ddeml
DdeConnectList handle(u32,handle,handle,handle,ptr) stub 0 -
DdeDisconnectList bool(handle) stub 0 -
DdeQueryNextServer handle(handle,handle) stub 0 -
DdeReconnect handle(handle) stub 0 -
DdeSetQualityOfService bool(handle,ptr,ptr) stub 0 1400 dde
ImpersonateDdeClientWindow bool(handle,handle) stub 0 1400 dde

module odds -
MessageBoxTimeoutW i32(handle,wstr,wstr,u32,u16,u32) partial
MessageBoxTimeoutA i32(handle,str,str,u32,u16,u32) partial

module odds winuser
GetPointerFrameArrivalTimes bool(u32,u32,ptr) stub 0 87
RegisterForTooltipDismissNotification bool(handle,i32) stub 0 50
SetWindowsHookA = user32.SetWindowsHookW

module theme dwm
SetWindowCompositionAttribute bool(handle,ptr) implemented https://learn.microsoft.com/en-us/windows/win32/dwm/setwindowcompositionattribute
GetWindowCompositionAttribute bool(handle,ptr) partial https://learn.microsoft.com/en-us/windows/win32/dwm/getwindowcompositionattribute
