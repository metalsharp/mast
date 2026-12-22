# shell32.dll: the shell's folders, item ID lists, opening things, dropped files, files' icons and the shell's
# copying and deleting; see runtime/src/shell.rt and runtime/src/shellapi.rt.
dll shell32.dll 0x182200000

module shellapi shlobj_core
ILCreateFromPathW ptr(wstr) @190 implemented
SHOpenFolderAndSelectItems i32(ptr,u32,ptr,u32) partial
ILCreateFromPathA ptr(str) @189 implemented
ILFree void(ptr) @155 implemented
ILGetSize u32(ptr) @152 implemented
ILClone ptr(ptr) @18 implemented
ILFindLastID ptr(ptr) @16 implemented
ILRemoveLastID bool(ptr) @17 implemented
ILCombine ptr(ptr,ptr) @25 implemented
ILIsEqual bool(ptr,ptr) @21 implemented
SHGetPathFromIDListW bool(ptr,ptr) implemented
SHGetPathFromIDListA bool(ptr,ptr) implemented
SHGetPathFromIDListEx bool(ptr,ptr,u32,u32) implemented
SHGetFolderLocation i32(handle,i32,handle,u32,ptr) implemented
SHGetSpecialFolderLocation i32(handle,i32,ptr) implemented
SHGetDesktopFolder i32(ptr) partial
SHParseDisplayName i32(wstr,ptr,ptr,u32,ptr) implemented
SHBrowseForFolderW ptr(ptr) implemented
SHBrowseForFolderA ptr(ptr) implemented
Shell_GetImageLists bool(ptr,ptr) @71 implemented
SHAddToRecentDocs void(u32,ptr) implemented
SHChangeNotify void(i32,u32,ptr,ptr) implemented
IsUserAnAdmin bool() @680 implemented
module shellapi shellapi
CommandLineToArgvW ptr(wstr,ptr) implemented
ShellExecuteW handle(handle,wstr,wstr,wstr,wstr,i32) implemented
ShellExecuteA handle(handle,str,str,str,str,i32) implemented
ShellExecuteExW bool(ptr) implemented
ShellExecuteExA bool(ptr) implemented
FindExecutableW handle(wstr,wstr,ptr) implemented
FindExecutableA handle(str,str,ptr) implemented
DragAcceptFiles void(handle,bool) implemented
DragQueryFileW u32(handle,u32,ptr,u32) implemented
DragQueryFileA u32(handle,u32,ptr,u32) implemented
DragQueryPoint bool(handle,ptr) implemented
DragFinish void(handle) implemented
SHGetFileInfoW u64(wstr,u32,ptr,u32,u32) partial
SHGetFileInfoA u64(str,u32,ptr,u32,u32) partial
SHFileOperationW i32(ptr) partial
SHFileOperationA i32(ptr) partial
Shell_NotifyIconW bool(u32,ptr) partial
Shell_NotifyIconA bool(u32,ptr) partial
ExtractIconW handle(handle,wstr,u32) partial
ExtractIconA handle(handle,str,u32) partial
ExtractIconExW u32(wstr,i32,ptr,ptr,u32) partial
ExtractIconExA u32(str,i32,ptr,ptr,u32) partial
SHQueryRecycleBinW i32(wstr,ptr) partial
SHEmptyRecycleBinW i32(handle,wstr,u32) partial
module shell shlobj_core
SHGetKnownFolderPath i32(ptr,u32,handle,ptr) implemented
SHGetFolderPathW i32(handle,i32,handle,u32,ptr) implemented
SHGetFolderPathA i32(handle,i32,handle,u32,ptr) implemented
SHGetSpecialFolderPathW bool(handle,ptr,i32,bool) implemented
SHGetSpecialFolderPathA bool(handle,ptr,i32,bool) implemented
SHCreateDirectoryExW i32(handle,wstr,ptr) implemented
SHCreateDirectory i32(handle,wstr) @165 implemented
SHCreateDirectoryExA i32(handle,str,ptr) implemented
module com shobjidl_core
SHCreateItemFromIDList i32(ptr,ptr,ptr) implemented
SHCreateItemFromParsingName i32(wstr,ptr,ptr,ptr) implemented
SHGetIDListFromObject i32(ptr,ptr) implemented
SHCreateShellItemArrayFromShellItem i32(ptr,ptr,ptr) implemented
module com shlobj_core
SHCreateShellItem i32(ptr,ptr,ptr,ptr) implemented
SHGetMalloc i32(ptr) implemented
# The methods of the objects, which their vtables point at, and the vtables.
module com shobjidl_core
MastShellItem_QueryInterface i32(ptr,u64,u64) implemented -
MastShellItem_AddRef u32(ptr) implemented -
MastShellItem_Release u32(ptr) implemented -
MastShellItem_BindToHandler i32(ptr,u64,u64,u64,u64) implemented -
MastShellItem_GetParent i32(ptr,u64) implemented -
MastShellItem_GetDisplayName i32(ptr,u64,u64) implemented -
MastShellItem_GetAttributes i32(ptr,u64,u64) implemented -
MastShellItem_Compare i32(ptr,u64,u64,u64) implemented -
MastShellItems_QueryInterface i32(ptr,u64,u64) implemented -
MastShellItems_AddRef u32(ptr) implemented -
MastShellItems_Release u32(ptr) implemented -
MastShellItems_BindToHandler i32(ptr,u64,u64,u64,u64) implemented -
MastShellItems_GetPropertyStore i32(ptr,u64,u64,u64) implemented -
MastShellItems_GetPropertyDescriptionList i32(ptr,u64,u64,u64) implemented -
MastShellItems_GetAttributes i32(ptr,u64,u64,u64) implemented -
MastShellItems_GetCount i32(ptr,u64) implemented -
MastShellItems_GetItemAt i32(ptr,u64,u64) implemented -
MastShellItems_EnumItems i32(ptr,u64) implemented -
MastMalloc_QueryInterface i32(ptr,u64,u64) implemented -
MastMalloc_AddRef u32(ptr) implemented -
MastMalloc_Release u32(ptr) implemented -
MastMalloc_Alloc ptr(ptr,u64) implemented -
MastMalloc_Realloc ptr(ptr,u64,u64) implemented -
MastMalloc_Free void(ptr,u64) implemented -
MastMalloc_GetSize u64(ptr,u64) implemented -
MastMalloc_DidAlloc i32(ptr,u64) implemented -
MastMalloc_HeapMinimize void(ptr) implemented -
MastFileDialog_QueryInterface i32(ptr,u64,u64) implemented -
MastFileDialog_AddRef u32(ptr) implemented -
MastFileDialog_Release u32(ptr) implemented -
MastFileDialog_Show i32(ptr,u64) implemented -
MastFileDialog_SetFileTypes i32(ptr,u64,u64) implemented -
MastFileDialog_SetFileTypeIndex i32(ptr,u64) implemented -
MastFileDialog_GetFileTypeIndex i32(ptr,u64) implemented -
MastFileDialog_Advise i32(ptr,u64,u64) implemented -
MastFileDialog_Unadvise i32(ptr,u64) implemented -
MastFileDialog_SetOptions i32(ptr,u64) implemented -
MastFileDialog_GetOptions i32(ptr,u64) implemented -
MastFileDialog_SetDefaultFolder i32(ptr,u64) implemented -
MastFileDialog_SetFolder i32(ptr,u64) implemented -
MastFileDialog_GetFolder i32(ptr,u64) implemented -
MastFileDialog_GetCurrentSelection i32(ptr,u64) implemented -
MastFileDialog_SetFileName i32(ptr,u64) implemented -
MastFileDialog_GetFileName i32(ptr,u64) implemented -
MastFileDialog_SetTitle i32(ptr,u64) implemented -
MastFileDialog_SetOkButtonLabel i32(ptr,u64) implemented -
MastFileDialog_SetFileNameLabel i32(ptr,u64) implemented -
MastFileDialog_GetResult i32(ptr,u64) implemented -
MastFileDialog_AddPlace i32(ptr,u64,u64) implemented -
MastFileDialog_SetDefaultExtension i32(ptr,u64) implemented -
MastFileDialog_Close i32(ptr,u64) implemented -
MastFileDialog_SetClientGuid i32(ptr,u64) implemented -
MastFileDialog_ClearClientData i32(ptr) implemented -
MastFileDialog_SetFilter i32(ptr,u64) implemented -
MastFileDialog_GetResults i32(ptr,u64) implemented -
MastCustomize_QueryInterface i32(ptr,u64,u64) implemented -
MastCustomize_AddRef u32(ptr) implemented -
MastCustomize_Release u32(ptr) implemented -
MastCustomize_EnableOpenDropDown i32(ptr,u64) partial -
MastCustomize_AddMenu i32(ptr,u64,u64) partial -
MastCustomize_AddPushButton i32(ptr,u64,u64) partial -
MastCustomize_AddComboBox i32(ptr,u64) partial -
MastCustomize_AddRadioButtonList i32(ptr,u64) partial -
MastCustomize_AddCheckButton i32(ptr,u64,u64,u64) partial -
MastCustomize_AddEditBox i32(ptr,u64,u64) partial -
MastCustomize_AddSeparator i32(ptr,u64) partial -
MastCustomize_AddText i32(ptr,u64,u64) partial -
MastCustomize_SetControlLabel i32(ptr,u64,u64) partial -
MastCustomize_GetControlState i32(ptr,u64,u64) partial -
MastCustomize_SetControlState i32(ptr,u64,u64) partial -
MastCustomize_GetEditBoxText i32(ptr,u64,u64) partial -
MastCustomize_SetEditBoxText i32(ptr,u64,u64) partial -
MastCustomize_GetCheckButtonState i32(ptr,u64,u64) partial -
MastCustomize_SetCheckButtonState i32(ptr,u64,u64) partial -
MastCustomize_AddControlItem i32(ptr,u64,u64,u64) partial -
MastCustomize_RemoveControlItem i32(ptr,u64,u64) partial -
MastCustomize_RemoveAllControlItems i32(ptr,u64) implemented -
MastCustomize_GetControlItemState i32(ptr,u64,u64,u64) partial -
MastCustomize_SetControlItemState i32(ptr,u64,u64,u64) partial -
MastCustomize_GetSelectedControlItem i32(ptr,u64,u64) partial -
MastCustomize_SetSelectedControlItem i32(ptr,u64,u64) partial -
MastCustomize_StartVisualGroup i32(ptr,u64,u64) partial -
MastCustomize_EndVisualGroup i32(ptr) partial -
MastCustomize_MakeProminent i32(ptr,u64) partial -
MastCustomize_SetControlItemText i32(ptr,u64,u64,u64) partial -
MastFileDialog_GetSelectedItems i32(ptr,u64) implemented -
MastFileDialog_SetSaveAsItem i32(ptr,u64) implemented -
MastFileDialog_SetProperties i32(ptr,u64) implemented -
MastFileDialog_SetCollectedProperties i32(ptr,u64,u64) implemented -
MastFileDialog_GetProperties i32(ptr,u64) implemented -
MastFileDialog_ApplyProperties i32(ptr,u64,u64,u64,u64) implemented -
module shelllink shobjidl_core
MastLinkW_QueryInterface i32(ptr,u64,u64) implemented -
MastLinkW_AddRef u32(ptr) implemented -
MastLinkW_Release u32(ptr) implemented -
MastLinkW_GetPath i32(ptr,u64,u64,u64,u64) implemented -
MastLinkW_GetIDList i32(ptr,u64) implemented -
MastLinkW_SetIDList i32(ptr,u64) implemented -
MastLinkW_GetDescription i32(ptr,u64,u64) implemented -
MastLinkW_SetDescription i32(ptr,u64) implemented -
MastLinkW_GetWorkingDirectory i32(ptr,u64,u64) implemented -
MastLinkW_SetWorkingDirectory i32(ptr,u64) implemented -
MastLinkW_GetArguments i32(ptr,u64,u64) implemented -
MastLinkW_SetArguments i32(ptr,u64) implemented -
MastLinkW_GetHotkey i32(ptr,u64) implemented -
MastLinkW_SetHotkey i32(ptr,u64) implemented -
MastLinkW_GetShowCmd i32(ptr,u64) implemented -
MastLinkW_SetShowCmd i32(ptr,u64) implemented -
MastLinkW_GetIconLocation i32(ptr,u64,u64,u64) implemented -
MastLinkW_SetIconLocation i32(ptr,u64,u64) implemented -
MastLinkW_SetRelativePath i32(ptr,u64,u64) implemented -
MastLinkW_Resolve i32(ptr,u64,u64) implemented -
MastLinkW_SetPath i32(ptr,u64) implemented -
MastLinkA_QueryInterface i32(ptr,u64,u64) implemented -
MastLinkA_AddRef u32(ptr) implemented -
MastLinkA_Release u32(ptr) implemented -
MastLinkA_GetPath i32(ptr,u64,u64,u64,u64) implemented -
MastLinkA_GetIDList i32(ptr,u64) implemented -
MastLinkA_SetIDList i32(ptr,u64) implemented -
MastLinkA_GetDescription i32(ptr,u64,u64) implemented -
MastLinkA_SetDescription i32(ptr,u64) implemented -
MastLinkA_GetWorkingDirectory i32(ptr,u64,u64) implemented -
MastLinkA_SetWorkingDirectory i32(ptr,u64) implemented -
MastLinkA_GetArguments i32(ptr,u64,u64) implemented -
MastLinkA_SetArguments i32(ptr,u64) implemented -
MastLinkA_GetHotkey i32(ptr,u64) implemented -
MastLinkA_SetHotkey i32(ptr,u64) implemented -
MastLinkA_GetShowCmd i32(ptr,u64) implemented -
MastLinkA_SetShowCmd i32(ptr,u64) implemented -
MastLinkA_GetIconLocation i32(ptr,u64,u64,u64) implemented -
MastLinkA_SetIconLocation i32(ptr,u64,u64) implemented -
MastLinkA_SetRelativePath i32(ptr,u64,u64) implemented -
MastLinkA_Resolve i32(ptr,u64,u64) implemented -
MastLinkA_SetPath i32(ptr,u64) implemented -
MastLinkFile_QueryInterface i32(ptr,u64,u64) implemented -
MastLinkFile_AddRef u32(ptr) implemented -
MastLinkFile_Release u32(ptr) implemented -
MastLinkFile_GetClassID i32(ptr,u64) implemented -
MastLinkFile_IsDirty i32(ptr) implemented -
MastLinkFile_Load i32(ptr,u64,u64) implemented -
MastLinkFile_Save i32(ptr,u64,u64) implemented -
MastLinkFile_SaveCompleted i32(ptr,u64) implemented -
MastLinkFile_GetCurFile i32(ptr,u64) implemented -
module com shobjidl_core
data MastComTables 3528
# shell32 exports shlwapi's string functions too, and programs link them from either.
StrChrW = shlwapi.StrChrW
StrChrIW = shlwapi.StrChrIW
StrRChrW = shlwapi.StrRChrW
StrRChrIW = shlwapi.StrRChrIW
StrStrW = shlwapi.StrStrW
StrStrIW = shlwapi.StrStrIW
StrCmpNW = shlwapi.StrCmpNW
StrCmpNIW = shlwapi.StrCmpNIW
StrChrA = shlwapi.StrChrA
StrRChrA = shlwapi.StrRChrA
StrStrA = shlwapi.StrStrA
StrStrIA = shlwapi.StrStrIA
StrCmpNA = shlwapi.StrCmpNA
StrCmpNIA = shlwapi.StrCmpNIA
module dragdrop objidl
MastDataObject_QueryInterface i32(ptr,u64,u64) implemented -
MastDataObject_AddRef u32(ptr) implemented -
MastDataObject_Release u32(ptr) implemented -
MastDataObject_GetData i32(ptr,u64,u64) implemented -
MastDataObject_GetDataHere i32(ptr,u64,u64) implemented -
MastDataObject_QueryGetData i32(ptr,u64) implemented -
MastDataObject_GetCanonicalFormatEtc i32(ptr,u64,u64) implemented -
MastDataObject_SetData i32(ptr,u64,u64,u32) implemented -
MastDataObject_EnumFormatEtc i32(ptr,u32,u64) implemented -
MastDataObject_DAdvise i32(ptr,u64,u32,u64,u64) implemented -
MastDataObject_DUnadvise i32(ptr,u32) implemented -
MastDataObject_EnumDAdvise i32(ptr,u64) implemented -
MastEnumFormats_QueryInterface i32(ptr,u64,u64) implemented -
MastEnumFormats_AddRef u32(ptr) implemented -
MastEnumFormats_Release u32(ptr) implemented -
MastEnumFormats_Next i32(ptr,u32,u64,u64) implemented -
MastEnumFormats_Skip i32(ptr,u32) implemented -
MastEnumFormats_Reset i32(ptr) implemented -
MastEnumFormats_Clone i32(ptr,u64) implemented -

module shell_more shellapi
SHAppBarMessage u64(u32,ptr) partial
SHGetStockIconInfo i32(u32,u32,ptr) partial
Shell_NotifyIconGetRect i32(ptr,ptr) stub 0x80004005 -
SHQueryUserNotificationState i32(ptr) implemented

module shell_more shlobj_core
SHChangeNotifyRegister u32(handle,i32,i32,u32,i32,ptr) @2 partial
SHChangeNotifyDeregister bool(u32) @4 partial
SHDefExtractIconW i32(wstr,i32,u32,ptr,ptr,u32) @6 partial
SHDefExtractIconA i32(str,i32,u32,ptr,ptr,u32) partial
SHGetKnownFolderIDList i32(ptr,u32,handle,ptr) implemented
SHOpenWithDialog i32(handle,ptr) partial
SHCreateAssociationRegistration i32(ptr,ptr) stub 0x80040154 - https://learn.microsoft.com/en-us/windows/win32/api/shobjidl/nf-shobjidl-shcreateassociationregistration

module shell_more shellapi
SHGetImageList i32(i32,ptr,ptr) @727 partial

module shell_more shobjidl_core
SetCurrentProcessExplicitAppUserModelID i32(wstr) implemented
GetCurrentProcessExplicitAppUserModelID i32(ptr) implemented

module shell_com shellapi
SHGetPropertyStoreForWindow i32(handle,ptr,ptr) partial
