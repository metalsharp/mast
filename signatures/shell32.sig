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
SHCloneSpecialIDList ptr(handle,i32,i32) @89 implemented
SHParseDisplayName i32(wstr,ptr,ptr,u32,ptr) implemented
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
ExtractIconW handle(handle,wstr,u32) partial
ExtractIconA handle(handle,str,u32) partial
ExtractIconExW u32(wstr,i32,ptr,ptr,u32) partial
ExtractIconExA u32(str,i32,ptr,ptr,u32) partial
SHQueryRecycleBinW i32(wstr,ptr) partial
SHEmptyRecycleBinW i32(handle,wstr,u32) partial
module shell shlobj_core
SHGetKnownFolderPath i32(ptr,u32,handle,ptr) implemented
SHGetFolderPathEx i32(ptr,u32,handle,ptr,u32) implemented
SHGetFolderPathW i32(handle,i32,handle,u32,ptr) implemented
SHGetFolderPathA i32(handle,i32,handle,u32,ptr) implemented
SHGetSpecialFolderPathW bool(handle,ptr,i32,bool) implemented
SHGetSpecialFolderPathA bool(handle,ptr,i32,bool) implemented
SHCreateDirectoryExW i32(handle,wstr,ptr) implemented
SHCreateDirectory i32(handle,wstr) @165 implemented
SHCreateDirectoryExA i32(handle,str,ptr) implemented
module taskbar shobjidl_core
MastTaskbar_QueryInterface i32(ptr,ptr,ptr) implemented -
MastTaskbar_AddRef u32(ptr) implemented -
MastTaskbar_Release u32(ptr) implemented -
MastTaskbar_HrInit i32(ptr) implemented -
MastTaskbar_AddTab i32(ptr,handle) partial -
MastTaskbar_DeleteTab i32(ptr,handle) partial -
MastTaskbar_ActivateTab i32(ptr,handle) partial -
MastTaskbar_SetActiveAlt i32(ptr,handle) partial -
MastTaskbar_MarkFullscreenWindow i32(ptr,handle,bool) partial -
MastTaskbar_SetProgressValue i32(ptr,handle,u64,u64) implemented -
MastTaskbar_SetProgressState i32(ptr,handle,u32) implemented -
MastTaskbar_RegisterTab i32(ptr,handle,handle) partial -
MastTaskbar_UnregisterTab i32(ptr,handle) partial -
MastTaskbar_SetTabOrder i32(ptr,handle,handle) partial -
MastTaskbar_SetTabActive i32(ptr,handle,handle,u32) partial -
MastTaskbar_ThumbBarAddButtons i32(ptr,handle,u32,ptr) partial -
MastTaskbar_ThumbBarUpdateButtons i32(ptr,handle,u32,ptr) partial -
MastTaskbar_ThumbBarSetImageList i32(ptr,handle,handle) partial -
MastTaskbar_SetOverlayIcon i32(ptr,handle,handle,ptr) implemented -
MastTaskbar_SetThumbnailTooltip i32(ptr,handle,ptr) partial -
MastTaskbar_SetThumbnailClip i32(ptr,handle,ptr) partial -
MastTaskbar_SetTabProperties i32(ptr,handle,u32) partial -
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
MastEnumItems_QueryInterface i32(ptr,u64,u64) implemented -
MastEnumItems_AddRef u32(ptr) implemented -
MastEnumItems_Release u32(ptr) implemented -
MastEnumItems_Next i32(ptr,u32,u64,u64) implemented -
MastEnumItems_Skip i32(ptr,u32) implemented -
MastEnumItems_Reset i32(ptr) implemented -
MastEnumItems_Clone i32(ptr,u64) implemented -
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
data MastComTables 6408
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
SHGetPropertyStoreFromParsingName i32(wstr,ptr,u32,ptr,ptr) partial

module shell_rest shlobj_core
ILGetNext ptr(ptr) @153 implemented
ILFindChild ptr(ptr,ptr) @24 implemented
ILIsParent bool(ptr,ptr,bool) @23 implemented
ILCloneFirst ptr(ptr) @19 implemented
ILAppendID ptr(ptr,ptr,bool) @154 implemented
ILSaveToStream i32(ptr,ptr) @27 implemented
ILLoadFromStreamEx i32(ptr,ptr) implemented
ILLoadFromStream = shell32.ILLoadFromStreamEx @26
ILCreateFromPath = shell32.ILCreateFromPathW @157
SHSimpleIDListFromPath = shell32.ILCreateFromPathW @162
SHILCreateFromPath i32(wstr,ptr,ptr) @28 implemented
SHGetRealIDL i32(ptr,ptr,ptr) @98 implemented
SHBindToParent i32(ptr,ptr,ptr,ptr) implemented
SHBindToFolderIDListParent i32(ptr,ptr,ptr,ptr,ptr) partial
SHBindToFolderIDListParentEx i32(ptr,ptr,ptr,ptr,ptr,ptr) partial
SHBindToObject i32(ptr,ptr,ptr,ptr,ptr) partial
SHGetDataFromIDListW i32(ptr,ptr,i32,ptr,i32) partial
SHGetDataFromIDListA i32(ptr,ptr,i32,ptr,i32) partial
SHCoCreateInstance i32(wstr,ptr,ptr,ptr,ptr) @102 implemented
SHGetFolderPathAndSubDirW i32(handle,i32,handle,u32,wstr,ptr) implemented
SHGetFolderPathAndSubDirA i32(handle,i32,handle,u32,str,ptr) implemented
PathIsExe bool(wstr) @43 implemented
PathCleanupSpec i32(wstr,ptr) @171 implemented
PathResolve i32(ptr,ptr,u32) @51 implemented
PathQualify void(ptr) @49 implemented
PathMakeUniqueName bool(ptr,u32,wstr,wstr,wstr) @47 partial
PathYetAnotherMakeUniqueName bool(ptr,wstr,wstr,wstr) @75 implemented
PathProcessCommand i32(wstr,ptr,i32,u32) @653 implemented
PathIsSlowW bool(wstr,u32) @239 stub 0 -
PathIsSlowA bool(str,u32) @240 stub 0 -
RealDriveType i32(i32,bool) @524 implemented
DriveType i32(i32) @64 implemented
IsNetDrive i32(i32) @66 implemented
SHPathPrepareForWriteW i32(handle,ptr,wstr,u32) implemented
SHPathPrepareForWriteA i32(handle,ptr,str,u32) implemented
SHTestTokenMembership bool(handle,u32) @245 implemented
SHGetNewLinkInfoW bool(wstr,wstr,ptr,ptr,u32) @180 partial
SHGetNewLinkInfoA bool(str,str,ptr,ptr,u32) @179 partial
SHGetNewLinkInfo = shell32.SHGetNewLinkInfoA
SHValidateUNC bool(handle,ptr,u32) @173 partial
SHAlloc = ole32.CoTaskMemAlloc @196
SHFree = ole32.CoTaskMemFree @195
SHCLSIDFromString = ole32.CLSIDFromString @147
Win32DeleteFile = kernel32.DeleteFileW @164
SHBrowseForFolder = shell32.SHBrowseForFolderA
SHGetPathFromIDList = shell32.SHGetPathFromIDListA
SHLoadInProc i32(ptr) stub 0x80004005 -
SHFormatDrive u32(handle,u32,u32,u32) stub 0xFFFFFFFF -
SHSetFolderPathW i32(i32,handle,u32,wstr) stub 0x80070005 -
SHSetFolderPathA i32(i32,handle,u32,str) stub 0x80070005 -
SHSetKnownFolderPath i32(ptr,u32,handle,wstr) stub 0x80070005 -
SHRestricted u32(i32) @100 stub 0 -
SHGetIconOverlayIndexW i32(wstr,i32) stub 0xFFFFFFFF -
SHGetIconOverlayIndexA i32(str,i32) stub 0xFFFFFFFF -
Shell_GetCachedImageIndex = shell32.Shell_GetCachedImageIndexW @72
Shell_GetCachedImageIndexW i32(wstr,i32,u32) stub 0xFFFFFFFF -
Shell_GetCachedImageIndexA i32(str,i32,u32) stub 0xFFFFFFFF -
SHMapPIDLToSystemImageListIndex i32(ptr,ptr,ptr) @77 stub 0xFFFFFFFF -
SHObjectProperties bool(handle,u32,wstr,wstr) @178 stub 0 -
SHMultiFileProperties i32(ptr,u32) @716 stub 0x80004005 -
RestartDialog i32(handle,wstr,u32) @59 stub 7 -
RestartDialogEx i32(handle,wstr,u32,u32) @730 stub 7 -
PickIconDlg i32(handle,ptr,u32,ptr) @62 stub 0 -
GetFileNameFromBrowse bool(handle,ptr,u32,wstr,wstr,wstr,wstr) @63 stub 0 -
DAD_AutoScroll bool(handle,ptr,ptr) @129 stub 0 -
DAD_DragEnterEx bool(handle,u64) @131 stub 0 -
DAD_DragEnterEx2 bool(handle,u64,ptr) @22 stub 0 -
DAD_DragLeave bool() @132 stub 0 -
DAD_DragMove bool(u64) @134 stub 0 -
DAD_SetDragImage bool(handle,ptr) @136 stub 0 -
DAD_ShowDragImage bool(bool) @137 stub 0 -
SHShellFolderView_Message i64(handle,u32,i64) @73 stub 0 -
SHCreateShellFolderView i32(ptr,ptr) @256 stub 0x80004001 -
SHCreateShellFolderViewEx i32(ptr,ptr) @174 stub 0x80004001 -
SHCreateDefaultContextMenu i32(ptr,ptr,ptr) stub 0x80004001 -
CDefFolderMenu_Create2 i32(ptr,handle,u32,ptr,ptr,ptr,u32,ptr,ptr) @701 stub 0x80004001 -
SHCreateStdEnumFmtEtc i32(u32,ptr,ptr) @74 stub 0x80004001 -
SHFindFiles bool(ptr,ptr) @90 stub 0 -
SHOpenPropSheetW bool(wstr,ptr,u32,ptr,ptr,ptr,wstr) @80 stub 0 -
SHStartNetConnectionDialogW i32(handle,wstr,u32) stub 1222 -
SHGetSetFolderCustomSettings i32(ptr,wstr,u32) @709 stub 0x80004005 -
SHChangeNotifySuspendResume bool(bool,ptr,bool,u32) @277 stub 0 -
SHChangeNotifyRegisterThread void(i32) stub 0 -
SHChangeNotification_Lock handle(handle,u32,ptr,ptr) @644 stub 0 -
SHChangeNotification_Unlock bool(handle) @645 stub 0 -
SHHandleUpdateImage i32(ptr) @193 stub 0xFFFFFFFF -
SHUpdateImageW void(wstr,i32,u32,i32) stub 0 -
SHUpdateImageA void(str,i32,u32,i32) stub 0 -
SHUpdateRecycleBinIcon void() stub 0 - -
SHFlushSFCache void() @526 stub 0 -
SHGetShellStyleHInstance handle() @749 stub 0 - -
SHCreateFileExtractIconW i32(wstr,u32,ptr,ptr) @743 stub 0x80004001 -
SHLimitInputEdit i32(handle,ptr) @747 stub 0x80004001 -
ReadCabinetState bool(ptr,i32) @654 stub 0 -
WriteCabinetState bool(ptr) @652 stub 0 -
Shell_MergeMenus u32(handle,handle,u32,u32,u32,u32) @67 stub 0 -
SHCreatePropSheetExtArray handle(handle,wstr,u32) @168 stub 0 -
SHDestroyPropSheetExtArray void(handle) @169 stub 0 -
SHAddFromPropSheetExtArray u32(handle,ptr,i64) @167 stub 0 -
SHReplaceFromPropSheetExtArray u32(handle,u32,ptr,i64) @170 stub 0 -
SHPropStgCreate i32(ptr,ptr,ptr,u32,u32,u32,ptr,ptr) @685 stub 0x80004001 -
SHPropStgReadMultiple i32(ptr,u32,u32,ptr,ptr) @688 stub 0x80004001 -
SHPropStgWriteMultiple i32(ptr,ptr,u32,ptr,ptr,u32) @689 stub 0x80004001 -
StgMakeUniqueName i32(ptr,wstr,u32,ptr,ptr) @682 stub 0x80004001 -
SignalFileOpen bool(ptr) @103 stub 0 -
SHRunControlPanel bool(wstr,handle) @161 stub 0 - -

module shell_rest shobjidl_core
SHGetNameFromIDList i32(ptr,i32,ptr) implemented
SHCreateItemWithParent i32(ptr,ptr,ptr,ptr,ptr) implemented
SHCreateItemFromRelativeName i32(ptr,wstr,ptr,ptr,ptr) implemented
SHGetItemFromObject i32(ptr,ptr,ptr) implemented
SHCreateItemInKnownFolder i32(ptr,u32,wstr,ptr,ptr) implemented
SHGetKnownFolderItem i32(ptr,u32,handle,ptr,ptr) implemented
SHCreateShellItemArrayFromIDLists i32(u32,ptr,ptr) implemented
SHGetTemporaryPropertyForItem i32(ptr,ptr,ptr) stub 0x80004005 -
SHSetTemporaryPropertyForItem i32(ptr,ptr,ptr) stub 0x80004005 -
SHAddDefaultPropertiesByExt i32(wstr,ptr) stub 0x80004001 -
SHCreateDefaultPropertiesOp i32(ptr,ptr) stub 0x80004001 -
SHSetDefaultProperties i32(handle,ptr,u32,ptr) stub 0x80004001 -
SHAssocEnumHandlers i32(wstr,i32,ptr) stub 0x80004005 -
SHAssocEnumHandlersForProtocolByApplication i32(wstr,ptr,ptr) stub 0x80004005 -
SHResolveLibrary i32(ptr) stub 0x80004001 -
SHShowManageLibraryUI i32(ptr,handle,wstr,wstr,i32) stub 0x80004001 -
SHGetDriveMedia i32(wstr,ptr) stub 0x80004005 -

module shell_rest shellapi
DllGetVersion i32(ptr) implemented shlwapi
DoEnvironmentSubstW u32(ptr,u32) implemented
DoEnvironmentSubstA u32(ptr,u32) implemented
ExtractAssociatedIconW handle(handle,ptr,ptr) partial
ExtractAssociatedIconA handle(handle,ptr,ptr) partial
ExtractAssociatedIconExW handle(handle,ptr,ptr,ptr) partial
ExtractAssociatedIconExA handle(handle,ptr,ptr,ptr) partial
DuplicateIcon handle(handle,handle) implemented
ShellAboutW i32(handle,wstr,wstr,handle) partial
ShellAboutA i32(handle,str,str,handle) partial
SHQueryRecycleBinA i32(str,ptr) partial
SHEmptyRecycleBinA i32(handle,str,u32) partial
ShellExec_RunDLLW void(handle,handle,wstr,i32) implemented -
ShellExec_RunDLLA void(handle,handle,str,i32) implemented -
ShellExec_RunDLL = shell32.ShellExec_RunDLLA
ExtractIconEx = shell32.ExtractIconExA
ShellExecuteEx = shell32.ShellExecuteExA
SHFileOperation = shell32.SHFileOperationA
SHGetFileInfo = shell32.SHGetFileInfoA
Shell_NotifyIcon = shell32.Shell_NotifyIconA
DragQueryFile = shell32.DragQueryFileA
SHExtractIconsW = user32.PrivateExtractIconsW
SHGetDiskFreeSpaceA = kernel32.GetDiskFreeSpaceExA
SHGetDiskFreeSpaceExA = kernel32.GetDiskFreeSpaceExA
SHGetDiskFreeSpaceExW = kernel32.GetDiskFreeSpaceExW
ShellMessageBoxW = shlwapi.ShellMessageBoxW @182
ShellMessageBoxA = shlwapi.ShellMessageBoxA @183
SHAllocShared = shlwapi.SHAllocShared @520
SHLockShared = shlwapi.SHLockShared @521
SHUnlockShared = shlwapi.SHUnlockShared @522
SHFreeShared = shlwapi.SHFreeShared @523
StrChrIA = shlwapi.StrChrIA
StrRChrIA = shlwapi.StrRChrIA
StrRStrIA = shlwapi.StrRStrIA
StrRStrIW = shlwapi.StrRStrIW
StrNCmpA = shlwapi.StrCmpNA
StrNCmpW = shlwapi.StrCmpNW
StrNCmpIA = shlwapi.StrCmpNIA
StrNCmpIW = shlwapi.StrCmpNIW
StrCpyNW = shlwapi.StrCpyNW
SHFreeNameMappings void(handle) stub 0 -
SHInvokePrinterCommandW bool(handle,u32,wstr,wstr,bool) stub 0 -
SHInvokePrinterCommandA bool(handle,u32,str,str,bool) stub 0 -
SHIsFileAvailableOffline i32(wstr,ptr) stub 0x80004005 -
SHGetLocalizedName i32(wstr,ptr,u32,ptr) stub 0x80004005 -
SHSetLocalizedName i32(wstr,wstr,i32) stub 0x80004005 -
SHRemoveLocalizedName i32(wstr) stub 0x80004005 -
SHEnumerateUnreadMailAccountsW i32(handle,u32,ptr,i32) stub 0x80070490 -
SHGetUnreadMailCountW i32(handle,wstr,ptr,ptr,ptr,i32) stub 0x80070490 -
SHSetUnreadMailCountW i32(wstr,u32,wstr) stub 0x80070005 -
SHLoadNonloadedIconOverlayIdentifiers i32() stub 0 -
SHEvaluateSystemCommandTemplate i32(wstr,ptr,ptr,ptr) stub 0x80070002 -
SHCreateProcessAsUserW bool(ptr) stub 0 5
SHGetInstanceExplorer i32(ptr) stub 0x80004005 - shlobj_core
SHSetInstanceExplorer void(ptr) stub 0 - shlobj_core
SHCreateQueryCancelAutoPlayMoniker i32(ptr) stub 0x80004001 - shlobj_core
AssocCreateForClasses i32(ptr,u32,ptr,ptr) stub 0x80004001 -
AssocGetDetailsOfPropKey i32(ptr,ptr,ptr,ptr,ptr) stub 0x80004001 - shlobj_core

module tray shellapi
Shell_NotifyIconW bool(u32,ptr) implemented
Shell_NotifyIconA bool(u32,ptr) implemented
Shell_NotifyIconGetRect i32(ptr,ptr) implemented

module shell_data shlobj_core
SHGetSetSettings void(ptr,u32,bool) @68 partial
SHGetSettings void(ptr,u32) implemented
SHCreateDataObject i32(ptr,u32,ptr,ptr,ptr,ptr) implemented
CIDLData_CreateFromIDArray i32(ptr,u32,ptr,ptr) @83 implemented
SHDoDragDrop i32(handle,ptr,ptr,u32,ptr) @88 implemented
SHGetAttributesFromDataObject i32(ptr,u32,ptr,ptr) implemented
module shell_data shobjidl_core
SHCreateShellItemArray i32(ptr,ptr,u32,ptr,ptr) implemented
SHCreateShellItemArrayFromDataObject i32(ptr,ptr,ptr) implemented
SHGetItemFromDataObject i32(ptr,u32,ptr,ptr) implemented
SHGetPropertyStoreFromIDList i32(ptr,u32,ptr,ptr) implemented
module shell_data oleidl
MastDropSource_QueryInterface i32(ptr,u64,u64) implemented -
MastDropSource_AddRef u32(ptr) implemented -
MastDropSource_Release u32(ptr) implemented -
MastDropSource_QueryContinueDrag i32(ptr,bool,u32) implemented -
MastDropSource_GiveFeedback i32(ptr,u32) implemented -
module folders shlobj_core
SHGetDesktopFolder i32(ptr) implemented
SHBrowseForFolderW ptr(ptr) partial
SHBrowseForFolderA ptr(ptr) partial
MastBrowseProc i64(handle,u32,u64,i64) implemented -
MastFolder_QueryInterface i32(ptr,u64,u64) implemented -
MastFolder_AddRef u32(ptr) implemented -
MastFolder_Release u32(ptr) implemented -
MastFolder_ParseDisplayName i32(ptr,u64,u64,u64,u64,u64,u64) implemented -
MastFolder_EnumObjects i32(ptr,u64,u32,u64) implemented -
MastFolder_BindToObject i32(ptr,u64,u64,u64,u64) implemented -
MastFolder_BindToStorage i32(ptr,u64,u64,u64,u64) implemented -
MastFolder_CompareIDs i32(ptr,u64,u64,u64) implemented -
MastFolder_CreateViewObject i32(ptr,u64,u64,u64) implemented -
MastFolder_GetAttributesOf i32(ptr,u32,u64,u64) implemented -
MastFolder_GetUIObjectOf i32(ptr,u64,u32,u64,u64,u64,u64) partial -
MastFolder_GetDisplayNameOf i32(ptr,u64,u32,u64) implemented -
MastFolder_SetNameOf i32(ptr,u64,u64,u64,u32,u64) implemented -
MastFolder_GetDefaultSearchGUID i32(ptr,u64) implemented -
MastFolder_EnumSearches i32(ptr,u64) implemented -
MastFolder_GetDefaultColumn i32(ptr,u32,u64,u64) implemented -
MastFolder_GetDefaultColumnState i32(ptr,u32,u64) implemented -
MastFolder_GetDetailsEx i32(ptr,u64,u64,u64) partial -
MastFolder_GetDetailsOf i32(ptr,u64,u32,u64) implemented -
MastFolder_MapColumnToSCID i32(ptr,u32,u64) implemented -
MastFolderPersist_QueryInterface i32(ptr,u64,u64) implemented -
MastFolderPersist_AddRef u32(ptr) implemented -
MastFolderPersist_Release u32(ptr) implemented -
MastFolderPersist_GetClassID i32(ptr,u64) implemented -
MastFolderPersist_Initialize i32(ptr,u64) implemented -
MastFolderPersist_GetCurFolder i32(ptr,u64) implemented -
MastEnumLists_QueryInterface i32(ptr,u64,u64) implemented -
MastEnumLists_AddRef u32(ptr) implemented -
MastEnumLists_Release u32(ptr) implemented -
MastEnumLists_Next i32(ptr,u32,u64,u64) implemented -
MastEnumLists_Skip i32(ptr,u32) implemented -
MastEnumLists_Reset i32(ptr) implemented -
MastEnumLists_Clone i32(ptr,u64) implemented -
