# comdlg32.dll: the common dialogs. Opening and saving are the Mac's panels, colours and fonts Mac alerts, and Find
# and Replace dialogs of Mast's own; see runtime/src/comdlg.rt. There is no printer yet.
dll comdlg32.dll 0x184000000

module comdlg commdlg
GetOpenFileNameW bool(ptr) implemented
GetOpenFileNameA bool(ptr) implemented
GetSaveFileNameW bool(ptr) implemented
GetSaveFileNameA bool(ptr) implemented
GetFileTitleW i16(wstr,ptr,u16) implemented
GetFileTitleA i16(str,ptr,u16) implemented
CommDlgExtendedError u32() implemented
ChooseColorW bool(ptr) implemented
ChooseColorA bool(ptr) implemented
ChooseFontW bool(ptr) implemented
ChooseFontA bool(ptr) implemented
FindTextW handle(ptr) implemented
FindTextA handle(ptr) implemented
ReplaceTextW handle(ptr) implemented
ReplaceTextA handle(ptr) implemented
module printing commdlg
PrintDlgW bool(ptr) partial
PrintDlgA bool(ptr) partial
PrintDlgExW i32(ptr) partial
PrintDlgExA i32(ptr) partial
PageSetupDlgW bool(ptr) partial
PageSetupDlgA bool(ptr) partial
module comdlg commdlg
MastFindReplaceProc i64(handle,u32,u64,i64) implemented -
