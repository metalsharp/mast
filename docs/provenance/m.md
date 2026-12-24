<sub>[Mast](../../README.md) / [Docs](../../README.md#docs) / [Provenance](../../PROVENANCE.md) / M</sub>

# Provenance: M

[A](a.md) · [B](b.md) · [C](c.md) · [D](d.md) · [E](e.md) · [F](f.md) · [G](g.md) · [H](h.md) · [I](i.md) · [J](j.md) · [K](k.md) · [L](l.md) · [M](m.md) · [N](n.md) · [O](o.md) · [P](p.md) · [Q](q.md) · [R](r.md) · [S](s.md) · [T](t.md) · [U](u.md) · [V](v.md) · [W](w.md) · [X](x.md) · [Y](y.md) · [Z](z.md) · [Other](other.md)

Made by `tools/signatures.py provenance`. [PROVENANCE.md](../../PROVENANCE.md) says what the columns mean.

| Function | DLLs | Status | Code | Written from | Conformance tests | Review | Scan |
| --- | --- | --- | --- | --- | --- | --- | --- |
| `MakeAbsoluteSD` | advapi32.dll | implemented | `runtime/src/security.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/securitybaseapi/nf-securitybaseapi-makeabsolutesd) | – | Waits | Waits |
| `MakeDragList` | comctl32.dll | implemented | `runtime/src/common.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/commctrl/nf-commctrl-makedraglist) | – | Waits | Waits |
| `MakeSelfRelativeSD` | advapi32.dll | implemented | `runtime/src/security.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/securitybaseapi/nf-securitybaseapi-makeselfrelativesd) | – | Waits | Waits |
| `MakeSignature` | secur32.dll | stub | `runtime/src/sspi.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/sspi/nf-sspi-makesignature) | – | Waits | Waits |
| `MakeSureDirectoryPathExists` | dbghelp.dll | implemented | `runtime/src/sys_rest.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/dbghelp/nf-dbghelp-makesuredirectorypathexists) | – | Waits | Waits |
| `malloc` | ucrtbase.dll, msvcrt.dll, msvcr100.dll, msvcr110.dll, msvcr120.dll, msvcr80.dll, msvcr90.dll | implemented | `runtime/src/crt.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/cpp/c-runtime-library/reference/malloc) | 2 fields | Waits | Waits |
| `MapDebugInformation` | dbghelp.dll | stub | `runtime/src/odds.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/dbghelp/nf-dbghelp-mapdebuginformation) | – | Waits | Waits |
| `MapDialogRect` | user32.dll | implemented | `runtime/src/dialog.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-mapdialogrect) | – | Waits | Waits |
| `MapFileAndCheckSumA` | imagehlp.dll | implemented | `runtime/src/images.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/imagehlp/nf-imagehlp-mapfileandchecksuma) | – | Waits | Waits |
| `MapFileAndCheckSumW` | imagehlp.dll | implemented | `runtime/src/images.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/imagehlp/nf-imagehlp-mapfileandchecksumw) | – | Waits | Waits |
| `MapGenericMask` | advapi32.dll | implemented | `runtime/src/security.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/securitybaseapi/nf-securitybaseapi-mapgenericmask) | – | Waits | Waits |
| `MapUserPhysicalPages` | kernelbase.dll, kernel32.dll | stub | `runtime/src/k_spaces.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/memoryapi/nf-memoryapi-mapuserphysicalpages) | – | Waits | Waits |
| `MapUserPhysicalPagesScatter` | kernelbase.dll, kernel32.dll | stub | `runtime/src/k_spaces.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/winbase/nf-winbase-mapuserphysicalpagesscatter) | – | Waits | Waits |
| `MapViewOfFile` | kernelbase.dll, kernel32.dll | implemented | `runtime/src/k_base.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/memoryapi/nf-memoryapi-mapviewoffile) | – | Waits | Waits |
| `MapViewOfFile3` | kernelbase.dll, kernel32.dll | partial | `runtime/src/placeholders.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/memoryapi/nf-memoryapi-mapviewoffile3) | – | Waits | Waits |
| `MapViewOfFile3FromApp` | kernelbase.dll, kernel32.dll | partial | `runtime/src/placeholders.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/memoryapi/nf-memoryapi-mapviewoffile3fromapp) | – | Waits | Waits |
| `MapViewOfFileEx` | kernelbase.dll, kernel32.dll | implemented | `runtime/src/k_base.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/winbase/nf-winbase-mapviewoffileex) | – | Waits | Waits |
| `MapViewOfFileExNuma` | kernelbase.dll, kernel32.dll | implemented | `runtime/src/k_spaces.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/winbase/nf-winbase-mapviewoffileexnuma) | – | Waits | Waits |
| `MapViewOfFileFromApp` | kernelbase.dll, kernel32.dll | implemented | `runtime/src/k_spaces.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/memoryapi/nf-memoryapi-mapviewoffilefromapp) | – | Waits | Waits |
| `MapVirtualKeyA` | user32.dll | implemented | `runtime/src/user.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-mapvirtualkeya) | – | Waits | Waits |
| `MapVirtualKeyExA` | user32.dll | implemented | `runtime/src/user_more.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-mapvirtualkeyexa) | – | Waits | Waits |
| `MapVirtualKeyExW` | user32.dll | implemented | `runtime/src/user.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-mapvirtualkeyexw) | – | Waits | Waits |
| `MapVirtualKeyW` | user32.dll | implemented | `runtime/src/user.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-mapvirtualkeyw) | 3 fields | Waits | Waits |
| `MapWindowPoints` | user32.dll | implemented | `runtime/src/window.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-mapwindowpoints) | – | Waits | Waits |
| `MaskBlt` | gdi32.dll | implemented | `runtime/src/gdi.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/wingdi/nf-wingdi-maskblt) | – | Waits | Waits |
| `MastAcc_accDoDefaultAction` | oleacc.dll | implemented | `runtime/src/oleacc.rt` | no page of its own | – | Waits | Waits |
| `MastAcc_accHitTest` | oleacc.dll | implemented | `runtime/src/oleacc.rt` | no page of its own | – | Waits | Waits |
| `MastAcc_accLocation` | oleacc.dll | partial | `runtime/src/oleacc.rt` | no page of its own | – | Waits | Waits |
| `MastAcc_accNavigate` | oleacc.dll | partial | `runtime/src/oleacc.rt` | no page of its own | – | Waits | Waits |
| `MastAcc_accSelect` | oleacc.dll | implemented | `runtime/src/oleacc.rt` | no page of its own | – | Waits | Waits |
| `MastAcc_Clone` | oleacc.dll | implemented | `runtime/src/oleacc.rt` | no page of its own | – | Waits | Waits |
| `MastAcc_ContextSensitiveHelp` | oleacc.dll | implemented | `runtime/src/oleacc.rt` | no page of its own | – | Waits | Waits |
| `MastAcc_get_accChild` | oleacc.dll | implemented | `runtime/src/oleacc.rt` | no page of its own | – | Waits | Waits |
| `MastAcc_get_accChildCount` | oleacc.dll | implemented | `runtime/src/oleacc.rt` | no page of its own | – | Waits | Waits |
| `MastAcc_get_accDefaultAction` | oleacc.dll | implemented | `runtime/src/oleacc.rt` | no page of its own | – | Waits | Waits |
| `MastAcc_get_accDescription` | oleacc.dll | implemented | `runtime/src/oleacc.rt` | no page of its own | – | Waits | Waits |
| `MastAcc_get_accFocus` | oleacc.dll | implemented | `runtime/src/oleacc.rt` | no page of its own | – | Waits | Waits |
| `MastAcc_get_accHelp` | oleacc.dll | implemented | `runtime/src/oleacc.rt` | no page of its own | – | Waits | Waits |
| `MastAcc_get_accHelpTopic` | oleacc.dll | implemented | `runtime/src/oleacc.rt` | no page of its own | – | Waits | Waits |
| `MastAcc_get_accKeyboardShortcut` | oleacc.dll | implemented | `runtime/src/oleacc.rt` | no page of its own | – | Waits | Waits |
| `MastAcc_get_accName` | oleacc.dll | implemented | `runtime/src/oleacc.rt` | no page of its own | – | Waits | Waits |
| `MastAcc_get_accParent` | oleacc.dll | implemented | `runtime/src/oleacc.rt` | no page of its own | – | Waits | Waits |
| `MastAcc_get_accRole` | oleacc.dll | implemented | `runtime/src/oleacc.rt` | no page of its own | – | Waits | Waits |
| `MastAcc_get_accSelection` | oleacc.dll | implemented | `runtime/src/oleacc.rt` | no page of its own | – | Waits | Waits |
| `MastAcc_get_accState` | oleacc.dll | implemented | `runtime/src/oleacc.rt` | no page of its own | – | Waits | Waits |
| `MastAcc_get_accValue` | oleacc.dll | implemented | `runtime/src/oleacc.rt` | no page of its own | – | Waits | Waits |
| `MastAcc_GetIDsOfNames` | oleacc.dll | implemented | `runtime/src/oleacc.rt` | no page of its own | – | Waits | Waits |
| `MastAcc_GetTypeInfo` | oleacc.dll | implemented | `runtime/src/oleacc.rt` | no page of its own | – | Waits | Waits |
| `MastAcc_GetTypeInfoCount` | oleacc.dll | implemented | `runtime/src/oleacc.rt` | no page of its own | – | Waits | Waits |
| `MastAcc_GetWindow` | oleacc.dll | implemented | `runtime/src/oleacc.rt` | no page of its own | – | Waits | Waits |
| `MastAcc_Invoke` | oleacc.dll | partial | `runtime/src/oleacc.rt` | no page of its own | – | Waits | Waits |
| `MastAcc_Next` | oleacc.dll | implemented | `runtime/src/oleacc.rt` | no page of its own | – | Waits | Waits |
| `MastAcc_put_accName` | oleacc.dll | implemented | `runtime/src/oleacc.rt` | no page of its own | – | Waits | Waits |
| `MastAcc_put_accValue` | oleacc.dll | implemented | `runtime/src/oleacc.rt` | no page of its own | – | Waits | Waits |
| `MastAcc_Reset` | oleacc.dll | implemented | `runtime/src/oleacc.rt` | no page of its own | – | Waits | Waits |
| `MastAcc_Skip` | oleacc.dll | implemented | `runtime/src/oleacc.rt` | no page of its own | – | Waits | Waits |
| `MastAds3` | activeds.dll | stub | `runtime/src/sys_rest.rt` | no page of its own | – | Waits | Waits |
| `MastAdvise_Advise` | ole32.dll | implemented | `runtime/src/oleapi.rt` | no page of its own | – | Waits | Waits |
| `MastAdvise_AdviseData` | ole32.dll | implemented | `runtime/src/oleapi.rt` | no page of its own | – | Waits | Waits |
| `MastAdvise_EnumAdvise` | ole32.dll | implemented | `runtime/src/oleapi.rt` | no page of its own | – | Waits | Waits |
| `MastAdvise_SendOnClose` | ole32.dll | implemented | `runtime/src/oleapi.rt` | no page of its own | – | Waits | Waits |
| `MastAdvise_SendOnDataChange` | ole32.dll | implemented | `runtime/src/oleapi.rt` | no page of its own | – | Waits | Waits |
| `MastAdvise_SendOnRename` | ole32.dll | implemented | `runtime/src/oleapi.rt` | no page of its own | – | Waits | Waits |
| `MastAdvise_SendOnSave` | ole32.dll | implemented | `runtime/src/oleapi.rt` | no page of its own | – | Waits | Waits |
| `MastAdvise_Unadvise` | ole32.dll | implemented | `runtime/src/oleapi.rt` | no page of its own | – | Waits | Waits |
| `MastAgile_Resolve` | ole32.dll | implemented | `runtime/src/marshal.rt` | no page of its own | – | Waits | Waits |
| `MastAnimateProc` | comctl32.dll | implemented | `runtime/src/common.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/commctrl/nf-commctrl-mastanimateproc) | – | Waits | Waits |
| `MastApartmentProc` | ole32.dll | implemented | `runtime/src/apartment.rt` | no page of its own | – | Waits | Waits |
| `MastAsyncSelect` | ws2_32.dll | implemented | `runtime/src/net_more.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/winsock2/nf-winsock2-mastasyncselect) | – | Waits | Waits |
| `MastBindCtx_EnumObjectParam` | ole32.dll | implemented | `runtime/src/moniker.rt` | no page of its own | – | Waits | Waits |
| `MastBindCtx_GetBindOptions` | ole32.dll | implemented | `runtime/src/moniker.rt` | no page of its own | – | Waits | Waits |
| `MastBindCtx_GetObjectParam` | ole32.dll | implemented | `runtime/src/moniker.rt` | no page of its own | – | Waits | Waits |
| `MastBindCtx_GetRunningObjectTable` | ole32.dll | implemented | `runtime/src/moniker.rt` | no page of its own | – | Waits | Waits |
| `MastBindCtx_RegisterObjectBound` | ole32.dll | implemented | `runtime/src/moniker.rt` | no page of its own | – | Waits | Waits |
| `MastBindCtx_RegisterObjectParam` | ole32.dll | implemented | `runtime/src/moniker.rt` | no page of its own | – | Waits | Waits |
| `MastBindCtx_ReleaseBoundObjects` | ole32.dll | implemented | `runtime/src/moniker.rt` | no page of its own | – | Waits | Waits |
| `MastBindCtx_RevokeObjectBound` | ole32.dll | implemented | `runtime/src/moniker.rt` | no page of its own | – | Waits | Waits |
| `MastBindCtx_RevokeObjectParam` | ole32.dll | implemented | `runtime/src/moniker.rt` | no page of its own | – | Waits | Waits |
| `MastBindCtx_SetBindOptions` | ole32.dll | implemented | `runtime/src/moniker.rt` | no page of its own | – | Waits | Waits |
| `MastBlob_GetBufferPointer` | d3dcompiler_47.dll | implemented | `runtime/src/d3dcompiler.rt` | no page of its own | – | Waits | Waits |
| `MastBlob_GetBufferSize` | d3dcompiler_47.dll | implemented | `runtime/src/d3dcompiler.rt` | no page of its own | – | Waits | Waits |
| `MastBrowseProc` | shell32.dll | implemented | `runtime/src/folders.rt` | no page of its own | – | Waits | Waits |
| `MastButtonProc` | user32.dll | implemented | `runtime/src/controls.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-mastbuttonproc) | – | Waits | Waits |
| `MastCallbackReturn` | ntdll.dll | implemented | x86 code | guest code, see `signatures/guest.s` | – | Waits | Waits |
| `MastCallCatch` | ntdll.dll | implemented | `runtime/src/cxx.rt` | no page of its own | – | Waits | Waits |
| `MastClipData_DAdvise` | ole32.dll | implemented | `runtime/src/oleclip.rt` | no page of its own | – | Waits | Waits |
| `MastClipData_DUnadvise` | ole32.dll | implemented | `runtime/src/oleclip.rt` | no page of its own | – | Waits | Waits |
| `MastClipData_EnumDAdvise` | ole32.dll | implemented | `runtime/src/oleclip.rt` | no page of its own | – | Waits | Waits |
| `MastClipData_EnumFormatEtc` | ole32.dll | implemented | `runtime/src/oleclip.rt` | no page of its own | – | Waits | Waits |
| `MastClipData_GetCanonicalFormatEtc` | ole32.dll | implemented | `runtime/src/oleclip.rt` | no page of its own | – | Waits | Waits |
| `MastClipData_GetData` | ole32.dll | implemented | `runtime/src/oleclip.rt` | no page of its own | – | Waits | Waits |
| `MastClipData_GetDataHere` | ole32.dll | implemented | `runtime/src/oleclip.rt` | no page of its own | – | Waits | Waits |
| `MastClipData_QueryGetData` | ole32.dll | implemented | `runtime/src/oleclip.rt` | no page of its own | – | Waits | Waits |
| `MastClipData_SetData` | ole32.dll | implemented | `runtime/src/oleclip.rt` | no page of its own | – | Waits | Waits |
| `MastClr_CreateInstance` | mscoree.dll | implemented | `runtime/src/clr.rt` | no page of its own | – | Waits | Waits |
| `MastClr_LockServer` | mscoree.dll | implemented | `runtime/src/clr.rt` | no page of its own | – | Waits | Waits |
| `MastComboBoxProc` | user32.dll | implemented | `runtime/src/controls.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-mastcomboboxproc) | – | Waits | Waits |
| `MastComboExEditProc` | comctl32.dll | implemented | `runtime/src/comboex.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/commctrl/nf-commctrl-mastcomboexeditproc) | – | Waits | Waits |
| `MastComboExProc` | comctl32.dll | partial | `runtime/src/common.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/commctrl/nf-commctrl-mastcomboexproc) | – | Waits | Waits |
| `MastComboLBoxProc` | user32.dll | implemented | `runtime/src/controls.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-mastcombolboxproc) | – | Waits | Waits |
| `MastConsolidateReturn` | ntdll.dll | implemented | x86 code | guest code, see `signatures/guest.s` | – | Waits | Waits |
| `MastContext_ContextCallback` | ole32.dll | implemented | `runtime/src/apartment.rt` | no page of its own | – | Waits | Waits |
| `MastContext_EnumContextProps` | ole32.dll | implemented | `runtime/src/apartment.rt` | no page of its own | – | Waits | Waits |
| `MastContext_GetCurrentApartmentType` | ole32.dll | implemented | `runtime/src/apartment.rt` | no page of its own | – | Waits | Waits |
| `MastContext_GetCurrentLogicalThreadId` | ole32.dll | implemented | `runtime/src/apartment.rt` | no page of its own | – | Waits | Waits |
| `MastContext_GetCurrentThreadType` | ole32.dll | implemented | `runtime/src/apartment.rt` | no page of its own | – | Waits | Waits |
| `MastContext_GetProperty` | ole32.dll | implemented | `runtime/src/apartment.rt` | no page of its own | – | Waits | Waits |
| `MastContext_RemoveProperty` | ole32.dll | implemented | `runtime/src/apartment.rt` | no page of its own | – | Waits | Waits |
| `MastContext_Reserved` | ole32.dll | implemented | `runtime/src/apartment.rt` | no page of its own | – | Waits | Waits |
| `MastContext_SetCurrentLogicalThreadId` | ole32.dll | implemented | `runtime/src/apartment.rt` | no page of its own | – | Waits | Waits |
| `MastContext_SetProperty` | ole32.dll | implemented | `runtime/src/apartment.rt` | no page of its own | – | Waits | Waits |
| `MastControl_GetCLRManager` | mscoree.dll | partial | `runtime/src/clr.rt` | no page of its own | – | Waits | Waits |
| `MastControl_SetAppDomainManagerType` | mscoree.dll | partial | `runtime/src/clr.rt` | no page of its own | – | Waits | Waits |
| `MastCustomize_AddCheckButton` | shell32.dll | partial | `runtime/src/com.rt` | no page of its own | – | Waits | Waits |
| `MastCustomize_AddComboBox` | shell32.dll | partial | `runtime/src/com.rt` | no page of its own | – | Waits | Waits |
| `MastCustomize_AddControlItem` | shell32.dll | partial | `runtime/src/com.rt` | no page of its own | – | Waits | Waits |
| `MastCustomize_AddEditBox` | shell32.dll | partial | `runtime/src/com.rt` | no page of its own | – | Waits | Waits |
| `MastCustomize_AddMenu` | shell32.dll | partial | `runtime/src/com.rt` | no page of its own | – | Waits | Waits |
| `MastCustomize_AddPushButton` | shell32.dll | partial | `runtime/src/com.rt` | no page of its own | – | Waits | Waits |
| `MastCustomize_AddRadioButtonList` | shell32.dll | partial | `runtime/src/com.rt` | no page of its own | – | Waits | Waits |
| `MastCustomize_AddRef` | shell32.dll | implemented | `runtime/src/com.rt` | no page of its own | – | Waits | Waits |
| `MastCustomize_AddSeparator` | shell32.dll | partial | `runtime/src/com.rt` | no page of its own | – | Waits | Waits |
| `MastCustomize_AddText` | shell32.dll | partial | `runtime/src/com.rt` | no page of its own | – | Waits | Waits |
| `MastCustomize_EnableOpenDropDown` | shell32.dll | partial | `runtime/src/com.rt` | no page of its own | – | Waits | Waits |
| `MastCustomize_EndVisualGroup` | shell32.dll | partial | `runtime/src/com.rt` | no page of its own | – | Waits | Waits |
| `MastCustomize_GetCheckButtonState` | shell32.dll | partial | `runtime/src/com.rt` | no page of its own | – | Waits | Waits |
| `MastCustomize_GetControlItemState` | shell32.dll | partial | `runtime/src/com.rt` | no page of its own | – | Waits | Waits |
| `MastCustomize_GetControlState` | shell32.dll | partial | `runtime/src/com.rt` | no page of its own | – | Waits | Waits |
| `MastCustomize_GetEditBoxText` | shell32.dll | partial | `runtime/src/com.rt` | no page of its own | – | Waits | Waits |
| `MastCustomize_GetSelectedControlItem` | shell32.dll | partial | `runtime/src/com.rt` | no page of its own | – | Waits | Waits |
| `MastCustomize_MakeProminent` | shell32.dll | partial | `runtime/src/com.rt` | no page of its own | – | Waits | Waits |
| `MastCustomize_QueryInterface` | shell32.dll | implemented | `runtime/src/com.rt` | no page of its own | – | Waits | Waits |
| `MastCustomize_Release` | shell32.dll | implemented | `runtime/src/com.rt` | no page of its own | – | Waits | Waits |
| `MastCustomize_RemoveAllControlItems` | shell32.dll | implemented | `runtime/src/com.rt` | no page of its own | – | Waits | Waits |
| `MastCustomize_RemoveControlItem` | shell32.dll | partial | `runtime/src/com.rt` | no page of its own | – | Waits | Waits |
| `MastCustomize_SetCheckButtonState` | shell32.dll | partial | `runtime/src/com.rt` | no page of its own | – | Waits | Waits |
| `MastCustomize_SetControlItemState` | shell32.dll | partial | `runtime/src/com.rt` | no page of its own | – | Waits | Waits |
| `MastCustomize_SetControlItemText` | shell32.dll | partial | `runtime/src/com.rt` | no page of its own | – | Waits | Waits |
| `MastCustomize_SetControlLabel` | shell32.dll | partial | `runtime/src/com.rt` | no page of its own | – | Waits | Waits |
| `MastCustomize_SetControlState` | shell32.dll | partial | `runtime/src/com.rt` | no page of its own | – | Waits | Waits |
| `MastCustomize_SetEditBoxText` | shell32.dll | partial | `runtime/src/com.rt` | no page of its own | – | Waits | Waits |
| `MastCustomize_SetSelectedControlItem` | shell32.dll | partial | `runtime/src/com.rt` | no page of its own | – | Waits | Waits |
| `MastCustomize_StartVisualGroup` | shell32.dll | partial | `runtime/src/com.rt` | no page of its own | – | Waits | Waits |
| `MastCxxDropThrown` | msvcrt.dll, msvcr100.dll, msvcr110.dll, msvcr120.dll, msvcr80.dll, msvcr90.dll, vcruntime140.dll | implemented | `runtime/src/cxxlib.rt` | no page of its own | – | Waits | Waits |
| `MastDataObject_AddRef` | shell32.dll | implemented | `runtime/src/dragdrop.rt` | no page of its own | – | Waits | Waits |
| `MastDataObject_DAdvise` | shell32.dll | implemented | `runtime/src/dragdrop.rt` | no page of its own | – | Waits | Waits |
| `MastDataObject_DUnadvise` | shell32.dll | implemented | `runtime/src/dragdrop.rt` | no page of its own | – | Waits | Waits |
| `MastDataObject_EnumDAdvise` | shell32.dll | implemented | `runtime/src/dragdrop.rt` | no page of its own | – | Waits | Waits |
| `MastDataObject_EnumFormatEtc` | shell32.dll | implemented | `runtime/src/dragdrop.rt` | no page of its own | – | Waits | Waits |
| `MastDataObject_GetCanonicalFormatEtc` | shell32.dll | implemented | `runtime/src/dragdrop.rt` | no page of its own | – | Waits | Waits |
| `MastDataObject_GetData` | shell32.dll | implemented | `runtime/src/dragdrop.rt` | no page of its own | – | Waits | Waits |
| `MastDataObject_GetDataHere` | shell32.dll | implemented | `runtime/src/dragdrop.rt` | no page of its own | – | Waits | Waits |
| `MastDataObject_QueryGetData` | shell32.dll | implemented | `runtime/src/dragdrop.rt` | no page of its own | – | Waits | Waits |
| `MastDataObject_QueryInterface` | shell32.dll | implemented | `runtime/src/dragdrop.rt` | no page of its own | – | Waits | Waits |
| `MastDataObject_Release` | shell32.dll | implemented | `runtime/src/dragdrop.rt` | no page of its own | – | Waits | Waits |
| `MastDataObject_SetData` | shell32.dll | implemented | `runtime/src/dragdrop.rt` | no page of its own | – | Waits | Waits |
| `MastDateCalendarProc` | comctl32.dll | implemented | `runtime/src/datetime.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/commctrl/nf-commctrl-mastdatecalendarproc) | – | Waits | Waits |
| `MastDateTimeProc` | comctl32.dll | implemented | `runtime/src/common.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/commctrl/nf-commctrl-mastdatetimeproc) | – | Waits | Waits |
| `MastDesktopProc` | user32.dll | implemented | `runtime/src/controls.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-mastdesktopproc) | – | Waits | Waits |
| `MastDialogProc` | user32.dll | implemented | `runtime/src/controls.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-mastdialogproc) | – | Waits | Waits |
| `MastDispatch_GetIDsOfNames` | oleaut32.dll | implemented | `runtime/src/dispatch_api.rt` | no page of its own | – | Waits | Waits |
| `MastDispatch_GetTypeInfo` | oleaut32.dll | implemented | `runtime/src/dispatch_api.rt` | no page of its own | – | Waits | Waits |
| `MastDispatch_GetTypeInfoCount` | oleaut32.dll | implemented | `runtime/src/dispatch_api.rt` | no page of its own | – | Waits | Waits |
| `MastDispatch_Invoke` | oleaut32.dll | implemented | `runtime/src/dispatch_api.rt` | no page of its own | – | Waits | Waits |
| `MastDocStream_Clone` | ole32.dll | implemented | `runtime/src/storage.rt` | no page of its own | – | Waits | Waits |
| `MastDocStream_Commit` | ole32.dll | implemented | `runtime/src/storage.rt` | no page of its own | – | Waits | Waits |
| `MastDocStream_CopyTo` | ole32.dll | implemented | `runtime/src/storage.rt` | no page of its own | – | Waits | Waits |
| `MastDocStream_LockRegion` | ole32.dll | implemented | `runtime/src/storage.rt` | no page of its own | – | Waits | Waits |
| `MastDocStream_Read` | ole32.dll | implemented | `runtime/src/storage.rt` | no page of its own | – | Waits | Waits |
| `MastDocStream_Revert` | ole32.dll | implemented | `runtime/src/storage.rt` | no page of its own | – | Waits | Waits |
| `MastDocStream_Seek` | ole32.dll | implemented | `runtime/src/storage.rt` | no page of its own | – | Waits | Waits |
| `MastDocStream_SetSize` | ole32.dll | implemented | `runtime/src/storage.rt` | no page of its own | – | Waits | Waits |
| `MastDocStream_Stat` | ole32.dll | implemented | `runtime/src/storage.rt` | no page of its own | – | Waits | Waits |
| `MastDocStream_UnlockRegion` | ole32.dll | implemented | `runtime/src/storage.rt` | no page of its own | – | Waits | Waits |
| `MastDocStream_Write` | ole32.dll | implemented | `runtime/src/storage.rt` | no page of its own | – | Waits | Waits |
| `MastDropSource_AddRef` | shell32.dll | implemented | `runtime/src/shell_data.rt` | no page of its own | – | Waits | Waits |
| `MastDropSource_GiveFeedback` | shell32.dll | implemented | `runtime/src/shell_data.rt` | no page of its own | – | Waits | Waits |
| `MastDropSource_QueryContinueDrag` | shell32.dll | implemented | `runtime/src/shell_data.rt` | no page of its own | – | Waits | Waits |
| `MastDropSource_QueryInterface` | shell32.dll | implemented | `runtime/src/shell_data.rt` | no page of its own | – | Waits | Waits |
| `MastDropSource_Release` | shell32.dll | implemented | `runtime/src/shell_data.rt` | no page of its own | – | Waits | Waits |
| `MastDxva_CloseDeviceHandle` | dxva2.dll | implemented | `runtime/src/mfdevice.rt` | no page of its own | – | Waits | Waits |
| `MastDxva_GetVideoService` | dxva2.dll | partial | `runtime/src/mfdevice.rt` | no page of its own | – | Waits | Waits |
| `MastDxva_LockDevice` | dxva2.dll | implemented | `runtime/src/mfdevice.rt` | no page of its own | – | Waits | Waits |
| `MastDxva_OpenDeviceHandle` | dxva2.dll | implemented | `runtime/src/mfdevice.rt` | no page of its own | – | Waits | Waits |
| `MastDxva_ResetDevice` | dxva2.dll | implemented | `runtime/src/mfdevice.rt` | no page of its own | – | Waits | Waits |
| `MastDxva_TestDevice` | dxva2.dll | implemented | `runtime/src/mfdevice.rt` | no page of its own | – | Waits | Waits |
| `MastDxva_UnlockDevice` | dxva2.dll | implemented | `runtime/src/mfdevice.rt` | no page of its own | – | Waits | Waits |
| `MastEditProc` | user32.dll | implemented | `runtime/src/controls.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-masteditproc) | – | Waits | Waits |
| `MastEngine_CreateInstance` | inseng.dll | implemented | `runtime/src/inseng.rt` | no page of its own | – | Waits | Waits |
| `MastEngine_DownloadComponents` | inseng.dll | partial | `runtime/src/inseng.rt` | no page of its own | – | Waits | Waits |
| `MastEngine_EnumComponents` | inseng.dll | partial | `runtime/src/inseng.rt` | no page of its own | – | Waits | Waits |
| `MastEngine_GetAction` | inseng.dll | implemented | `runtime/src/inseng.rt` | no page of its own | – | Waits | Waits |
| `MastEngine_GetCifFile` | inseng.dll | implemented | `runtime/src/inseng.rt` | no page of its own | – | Waits | Waits |
| `MastEngine_GetDownloadSize` | inseng.dll | implemented | `runtime/src/inseng.rt` | no page of its own | – | Waits | Waits |
| `MastEngine_GetTimes` | inseng.dll | partial | `runtime/src/inseng.rt` | no page of its own | – | Waits | Waits |
| `MastEngine_IsToDownload` | inseng.dll | partial | `runtime/src/inseng.rt` | no page of its own | – | Waits | Waits |
| `MastEngine_LockServer` | inseng.dll | implemented | `runtime/src/inseng.rt` | no page of its own | – | Waits | Waits |
| `MastEngine_NextComponent` | inseng.dll | implemented | `runtime/src/inseng.rt` | no page of its own | – | Waits | Waits |
| `MastEngine_Prepare` | inseng.dll | partial | `runtime/src/inseng.rt` | no page of its own | – | Waits | Waits |
| `MastEngine_RegisterCallback` | inseng.dll | implemented | `runtime/src/inseng.rt` | no page of its own | – | Waits | Waits |
| `MastEngine_SetAction` | inseng.dll | partial | `runtime/src/inseng.rt` | no page of its own | – | Waits | Waits |
| `MastEngine_SetBaseUrl` | inseng.dll | implemented | `runtime/src/inseng.rt` | no page of its own | – | Waits | Waits |
| `MastEngine_SetDownloadDir` | inseng.dll | implemented | `runtime/src/inseng.rt` | no page of its own | – | Waits | Waits |
| `MastEngine_SetLocalCif` | inseng.dll | implemented | `runtime/src/inseng.rt` | no page of its own | – | Waits | Waits |
| `MastEngine_SetWindow` | inseng.dll | partial | `runtime/src/inseng.rt` | no page of its own | – | Waits | Waits |
| `MastEngine_Unknown` | inseng.dll | partial | `runtime/src/inseng.rt` | no page of its own | – | Waits | Waits |
| `MastEngine_UnregisterCallback` | inseng.dll | implemented | `runtime/src/inseng.rt` | no page of its own | – | Waits | Waits |
| `MastEngine_Work` | inseng.dll | implemented | `runtime/src/inseng.rt` | no page of its own | – | Waits | Waits |
| `MastEnum_Clone` | ole32.dll | implemented | `runtime/src/enumerate.rt` | no page of its own | – | Waits | Waits |
| `MastEnum_Next` | ole32.dll | implemented | `runtime/src/enumerate.rt` | no page of its own | – | Waits | Waits |
| `MastEnum_Reset` | ole32.dll | implemented | `runtime/src/enumerate.rt` | no page of its own | – | Waits | Waits |
| `MastEnum_Skip` | ole32.dll | implemented | `runtime/src/enumerate.rt` | no page of its own | – | Waits | Waits |
| `MastEnumFormats_AddRef` | shell32.dll | implemented | `runtime/src/dragdrop.rt` | no page of its own | – | Waits | Waits |
| `MastEnumFormats_Clone` | shell32.dll | implemented | `runtime/src/dragdrop.rt` | no page of its own | – | Waits | Waits |
| `MastEnumFormats_Next` | shell32.dll | implemented | `runtime/src/dragdrop.rt` | no page of its own | – | Waits | Waits |
| `MastEnumFormats_QueryInterface` | shell32.dll | implemented | `runtime/src/dragdrop.rt` | no page of its own | – | Waits | Waits |
| `MastEnumFormats_Release` | shell32.dll | implemented | `runtime/src/dragdrop.rt` | no page of its own | – | Waits | Waits |
| `MastEnumFormats_Reset` | shell32.dll | implemented | `runtime/src/dragdrop.rt` | no page of its own | – | Waits | Waits |
| `MastEnumFormats_Skip` | shell32.dll | implemented | `runtime/src/dragdrop.rt` | no page of its own | – | Waits | Waits |
| `MastEnumItems_AddRef` | shell32.dll | implemented | `runtime/src/com.rt` | no page of its own | – | Waits | Waits |
| `MastEnumItems_Clone` | shell32.dll | implemented | `runtime/src/com.rt` | no page of its own | – | Waits | Waits |
| `MastEnumItems_Next` | shell32.dll | implemented | `runtime/src/com.rt` | no page of its own | – | Waits | Waits |
| `MastEnumItems_QueryInterface` | shell32.dll | implemented | `runtime/src/com.rt` | no page of its own | – | Waits | Waits |
| `MastEnumItems_Release` | shell32.dll | implemented | `runtime/src/com.rt` | no page of its own | – | Waits | Waits |
| `MastEnumItems_Reset` | shell32.dll | implemented | `runtime/src/com.rt` | no page of its own | – | Waits | Waits |
| `MastEnumItems_Skip` | shell32.dll | implemented | `runtime/src/com.rt` | no page of its own | – | Waits | Waits |
| `MastEnumLists_AddRef` | shell32.dll | implemented | `runtime/src/folders.rt` | no page of its own | – | Waits | Waits |
| `MastEnumLists_Clone` | shell32.dll | implemented | `runtime/src/folders.rt` | no page of its own | – | Waits | Waits |
| `MastEnumLists_Next` | shell32.dll | implemented | `runtime/src/folders.rt` | no page of its own | – | Waits | Waits |
| `MastEnumLists_QueryInterface` | shell32.dll | implemented | `runtime/src/folders.rt` | no page of its own | – | Waits | Waits |
| `MastEnumLists_Release` | shell32.dll | implemented | `runtime/src/folders.rt` | no page of its own | – | Waits | Waits |
| `MastEnumLists_Reset` | shell32.dll | implemented | `runtime/src/folders.rt` | no page of its own | – | Waits | Waits |
| `MastEnumLists_Skip` | shell32.dll | implemented | `runtime/src/folders.rt` | no page of its own | – | Waits | Waits |
| `MastError_GetDescription` | ole32.dll | implemented | `runtime/src/errorinfo.rt` | no page of its own | – | Waits | Waits |
| `MastError_GetErrorDetails` | ole32.dll | implemented | `runtime/src/errorinfo.rt` | no page of its own | – | Waits | Waits |
| `MastError_GetGUID` | ole32.dll | implemented | `runtime/src/errorinfo.rt` | no page of its own | – | Waits | Waits |
| `MastError_GetHelpContext` | ole32.dll | implemented | `runtime/src/errorinfo.rt` | no page of its own | – | Waits | Waits |
| `MastError_GetHelpFile` | ole32.dll | implemented | `runtime/src/errorinfo.rt` | no page of its own | – | Waits | Waits |
| `MastError_GetLanguageException` | ole32.dll | implemented | `runtime/src/errorinfo.rt` | no page of its own | – | Waits | Waits |
| `MastError_GetReference` | ole32.dll | implemented | `runtime/src/errorinfo.rt` | no page of its own | – | Waits | Waits |
| `MastError_GetSource` | ole32.dll | implemented | `runtime/src/errorinfo.rt` | no page of its own | – | Waits | Waits |
| `MastError_SetDescription` | ole32.dll | implemented | `runtime/src/errorinfo.rt` | no page of its own | – | Waits | Waits |
| `MastError_SetGUID` | ole32.dll | implemented | `runtime/src/errorinfo.rt` | no page of its own | – | Waits | Waits |
| `MastError_SetHelpContext` | ole32.dll | implemented | `runtime/src/errorinfo.rt` | no page of its own | – | Waits | Waits |
| `MastError_SetHelpFile` | ole32.dll | implemented | `runtime/src/errorinfo.rt` | no page of its own | – | Waits | Waits |
| `MastError_SetSource` | ole32.dll | implemented | `runtime/src/errorinfo.rt` | no page of its own | – | Waits | Waits |
| `MastFactory_CreateInstance` | ole32.dll | implemented | `runtime/src/classes.rt` | no page of its own | – | Waits | Waits |
| `MastFactory_LockServer` | ole32.dll | implemented | `runtime/src/classes.rt` | no page of its own | – | Waits | Waits |
| `MastFileDialog_AddPlace` | shell32.dll | implemented | `runtime/src/com.rt` | no page of its own | – | Waits | Waits |
| `MastFileDialog_AddRef` | shell32.dll | implemented | `runtime/src/com.rt` | no page of its own | – | Waits | Waits |
| `MastFileDialog_Advise` | shell32.dll | implemented | `runtime/src/com.rt` | no page of its own | – | Waits | Waits |
| `MastFileDialog_ApplyProperties` | shell32.dll | implemented | `runtime/src/com.rt` | no page of its own | – | Waits | Waits |
| `MastFileDialog_ClearClientData` | shell32.dll | implemented | `runtime/src/com.rt` | no page of its own | – | Waits | Waits |
| `MastFileDialog_Close` | shell32.dll | implemented | `runtime/src/com.rt` | no page of its own | – | Waits | Waits |
| `MastFileDialog_GetCurrentSelection` | shell32.dll | implemented | `runtime/src/com.rt` | no page of its own | – | Waits | Waits |
| `MastFileDialog_GetFileName` | shell32.dll | implemented | `runtime/src/com.rt` | no page of its own | – | Waits | Waits |
| `MastFileDialog_GetFileTypeIndex` | shell32.dll | implemented | `runtime/src/com.rt` | no page of its own | – | Waits | Waits |
| `MastFileDialog_GetFolder` | shell32.dll | implemented | `runtime/src/com.rt` | no page of its own | – | Waits | Waits |
| `MastFileDialog_GetOptions` | shell32.dll | implemented | `runtime/src/com.rt` | no page of its own | – | Waits | Waits |
| `MastFileDialog_GetProperties` | shell32.dll | implemented | `runtime/src/com.rt` | no page of its own | – | Waits | Waits |
| `MastFileDialog_GetResult` | shell32.dll | implemented | `runtime/src/com.rt` | no page of its own | – | Waits | Waits |
| `MastFileDialog_GetResults` | shell32.dll | implemented | `runtime/src/com.rt` | no page of its own | – | Waits | Waits |
| `MastFileDialog_GetSelectedItems` | shell32.dll | implemented | `runtime/src/com.rt` | no page of its own | – | Waits | Waits |
| `MastFileDialog_QueryInterface` | shell32.dll | implemented | `runtime/src/com.rt` | no page of its own | – | Waits | Waits |
| `MastFileDialog_Release` | shell32.dll | implemented | `runtime/src/com.rt` | no page of its own | – | Waits | Waits |
| `MastFileDialog_SetClientGuid` | shell32.dll | implemented | `runtime/src/com.rt` | no page of its own | – | Waits | Waits |
| `MastFileDialog_SetCollectedProperties` | shell32.dll | implemented | `runtime/src/com.rt` | no page of its own | – | Waits | Waits |
| `MastFileDialog_SetDefaultExtension` | shell32.dll | implemented | `runtime/src/com.rt` | no page of its own | – | Waits | Waits |
| `MastFileDialog_SetDefaultFolder` | shell32.dll | implemented | `runtime/src/com.rt` | no page of its own | – | Waits | Waits |
| `MastFileDialog_SetFileName` | shell32.dll | implemented | `runtime/src/com.rt` | no page of its own | – | Waits | Waits |
| `MastFileDialog_SetFileNameLabel` | shell32.dll | implemented | `runtime/src/com.rt` | no page of its own | – | Waits | Waits |
| `MastFileDialog_SetFileTypeIndex` | shell32.dll | implemented | `runtime/src/com.rt` | no page of its own | – | Waits | Waits |
| `MastFileDialog_SetFileTypes` | shell32.dll | implemented | `runtime/src/com.rt` | no page of its own | – | Waits | Waits |
| `MastFileDialog_SetFilter` | shell32.dll | implemented | `runtime/src/com.rt` | no page of its own | – | Waits | Waits |
| `MastFileDialog_SetFolder` | shell32.dll | implemented | `runtime/src/com.rt` | no page of its own | – | Waits | Waits |
| `MastFileDialog_SetOkButtonLabel` | shell32.dll | implemented | `runtime/src/com.rt` | no page of its own | – | Waits | Waits |
| `MastFileDialog_SetOptions` | shell32.dll | implemented | `runtime/src/com.rt` | no page of its own | – | Waits | Waits |
| `MastFileDialog_SetProperties` | shell32.dll | implemented | `runtime/src/com.rt` | no page of its own | – | Waits | Waits |
| `MastFileDialog_SetSaveAsItem` | shell32.dll | implemented | `runtime/src/com.rt` | no page of its own | – | Waits | Waits |
| `MastFileDialog_SetTitle` | shell32.dll | implemented | `runtime/src/com.rt` | no page of its own | – | Waits | Waits |
| `MastFileDialog_Show` | shell32.dll | implemented | `runtime/src/com.rt` | no page of its own | – | Waits | Waits |
| `MastFileDialog_Unadvise` | shell32.dll | implemented | `runtime/src/com.rt` | no page of its own | – | Waits | Waits |
| `MastFindReplaceProc` | comdlg32.dll | implemented | `runtime/src/comdlg.rt` | no page of its own | – | Waits | Waits |
| `MastFolder_AddRef` | shell32.dll | implemented | `runtime/src/folders.rt` | no page of its own | – | Waits | Waits |
| `MastFolder_BindToObject` | shell32.dll | implemented | `runtime/src/folders.rt` | no page of its own | – | Waits | Waits |
| `MastFolder_BindToStorage` | shell32.dll | implemented | `runtime/src/folders.rt` | no page of its own | – | Waits | Waits |
| `MastFolder_CompareIDs` | shell32.dll | implemented | `runtime/src/folders.rt` | no page of its own | – | Waits | Waits |
| `MastFolder_CreateViewObject` | shell32.dll | implemented | `runtime/src/folders.rt` | no page of its own | – | Waits | Waits |
| `MastFolder_EnumObjects` | shell32.dll | implemented | `runtime/src/folders.rt` | no page of its own | – | Waits | Waits |
| `MastFolder_EnumSearches` | shell32.dll | implemented | `runtime/src/folders.rt` | no page of its own | – | Waits | Waits |
| `MastFolder_GetAttributesOf` | shell32.dll | implemented | `runtime/src/folders.rt` | no page of its own | – | Waits | Waits |
| `MastFolder_GetDefaultColumn` | shell32.dll | implemented | `runtime/src/folders.rt` | no page of its own | – | Waits | Waits |
| `MastFolder_GetDefaultColumnState` | shell32.dll | implemented | `runtime/src/folders.rt` | no page of its own | – | Waits | Waits |
| `MastFolder_GetDefaultSearchGUID` | shell32.dll | implemented | `runtime/src/folders.rt` | no page of its own | – | Waits | Waits |
| `MastFolder_GetDetailsEx` | shell32.dll | partial | `runtime/src/folders.rt` | no page of its own | – | Waits | Waits |
| `MastFolder_GetDetailsOf` | shell32.dll | implemented | `runtime/src/folders.rt` | no page of its own | – | Waits | Waits |
| `MastFolder_GetDisplayNameOf` | shell32.dll | implemented | `runtime/src/folders.rt` | no page of its own | – | Waits | Waits |
| `MastFolder_GetUIObjectOf` | shell32.dll | partial | `runtime/src/folders.rt` | no page of its own | – | Waits | Waits |
| `MastFolder_MapColumnToSCID` | shell32.dll | implemented | `runtime/src/folders.rt` | no page of its own | – | Waits | Waits |
| `MastFolder_ParseDisplayName` | shell32.dll | implemented | `runtime/src/folders.rt` | no page of its own | – | Waits | Waits |
| `MastFolder_QueryInterface` | shell32.dll | implemented | `runtime/src/folders.rt` | no page of its own | – | Waits | Waits |
| `MastFolder_Release` | shell32.dll | implemented | `runtime/src/folders.rt` | no page of its own | – | Waits | Waits |
| `MastFolder_SetNameOf` | shell32.dll | implemented | `runtime/src/folders.rt` | no page of its own | – | Waits | Waits |
| `MastFolderPersist_AddRef` | shell32.dll | implemented | `runtime/src/folders.rt` | no page of its own | – | Waits | Waits |
| `MastFolderPersist_GetClassID` | shell32.dll | implemented | `runtime/src/folders.rt` | no page of its own | – | Waits | Waits |
| `MastFolderPersist_GetCurFolder` | shell32.dll | implemented | `runtime/src/folders.rt` | no page of its own | – | Waits | Waits |
| `MastFolderPersist_Initialize` | shell32.dll | implemented | `runtime/src/folders.rt` | no page of its own | – | Waits | Waits |
| `MastFolderPersist_QueryInterface` | shell32.dll | implemented | `runtime/src/folders.rt` | no page of its own | – | Waits | Waits |
| `MastFolderPersist_Release` | shell32.dll | implemented | `runtime/src/folders.rt` | no page of its own | – | Waits | Waits |
| `MastFont_AddRefHfont` | oleaut32.dll | implemented | `runtime/src/olefont.rt` | no page of its own | – | Waits | Waits |
| `MastFont_Clone` | oleaut32.dll | implemented | `runtime/src/olefont.rt` | no page of its own | – | Waits | Waits |
| `MastFont_get_Bold` | oleaut32.dll | implemented | `runtime/src/olefont.rt` | no page of its own | – | Waits | Waits |
| `MastFont_get_Charset` | oleaut32.dll | implemented | `runtime/src/olefont.rt` | no page of its own | – | Waits | Waits |
| `MastFont_get_hFont` | oleaut32.dll | implemented | `runtime/src/olefont.rt` | no page of its own | – | Waits | Waits |
| `MastFont_get_Italic` | oleaut32.dll | implemented | `runtime/src/olefont.rt` | no page of its own | – | Waits | Waits |
| `MastFont_get_Name` | oleaut32.dll | implemented | `runtime/src/olefont.rt` | no page of its own | – | Waits | Waits |
| `MastFont_get_Size` | oleaut32.dll | implemented | `runtime/src/olefont.rt` | no page of its own | – | Waits | Waits |
| `MastFont_get_Strikethrough` | oleaut32.dll | implemented | `runtime/src/olefont.rt` | no page of its own | – | Waits | Waits |
| `MastFont_get_Underline` | oleaut32.dll | implemented | `runtime/src/olefont.rt` | no page of its own | – | Waits | Waits |
| `MastFont_get_Weight` | oleaut32.dll | implemented | `runtime/src/olefont.rt` | no page of its own | – | Waits | Waits |
| `MastFont_IsEqual` | oleaut32.dll | implemented | `runtime/src/olefont.rt` | no page of its own | – | Waits | Waits |
| `MastFont_put_Bold` | oleaut32.dll | implemented | `runtime/src/olefont.rt` | no page of its own | – | Waits | Waits |
| `MastFont_put_Charset` | oleaut32.dll | implemented | `runtime/src/olefont.rt` | no page of its own | – | Waits | Waits |
| `MastFont_put_Italic` | oleaut32.dll | implemented | `runtime/src/olefont.rt` | no page of its own | – | Waits | Waits |
| `MastFont_put_Name` | oleaut32.dll | implemented | `runtime/src/olefont.rt` | no page of its own | – | Waits | Waits |
| `MastFont_put_Size` | oleaut32.dll | implemented | `runtime/src/olefont.rt` | no page of its own | – | Waits | Waits |
| `MastFont_put_Strikethrough` | oleaut32.dll | implemented | `runtime/src/olefont.rt` | no page of its own | – | Waits | Waits |
| `MastFont_put_Underline` | oleaut32.dll | implemented | `runtime/src/olefont.rt` | no page of its own | – | Waits | Waits |
| `MastFont_put_Weight` | oleaut32.dll | implemented | `runtime/src/olefont.rt` | no page of its own | – | Waits | Waits |
| `MastFont_QueryTextMetrics` | oleaut32.dll | implemented | `runtime/src/olefont.rt` | no page of its own | – | Waits | Waits |
| `MastFont_ReleaseHfont` | oleaut32.dll | implemented | `runtime/src/olefont.rt` | no page of its own | – | Waits | Waits |
| `MastFont_SetHdc` | oleaut32.dll | implemented | `runtime/src/olefont.rt` | no page of its own | – | Waits | Waits |
| `MastFont_SetRatio` | oleaut32.dll | implemented | `runtime/src/olefont.rt` | no page of its own | – | Waits | Waits |
| `MastFontDisp_GetIDsOfNames` | oleaut32.dll | implemented | `runtime/src/olefont.rt` | no page of its own | – | Waits | Waits |
| `MastFontDisp_GetTypeInfo` | oleaut32.dll | partial | `runtime/src/olefont.rt` | no page of its own | – | Waits | Waits |
| `MastFontDisp_GetTypeInfoCount` | oleaut32.dll | implemented | `runtime/src/olefont.rt` | no page of its own | – | Waits | Waits |
| `MastFontDisp_Invoke` | oleaut32.dll | implemented | `runtime/src/olefont.rt` | no page of its own | – | Waits | Waits |
| `MastFontPoints_EnumConnectionPoints` | oleaut32.dll | partial | `runtime/src/olefont.rt` | no page of its own | – | Waits | Waits |
| `MastFontPoints_FindConnectionPoint` | oleaut32.dll | partial | `runtime/src/olefont.rt` | no page of its own | – | Waits | Waits |
| `MastFontStream_GetClassID` | oleaut32.dll | implemented | `runtime/src/olefont.rt` | no page of its own | – | Waits | Waits |
| `MastFontStream_GetSizeMax` | oleaut32.dll | implemented | `runtime/src/olefont.rt` | no page of its own | – | Waits | Waits |
| `MastFontStream_IsDirty` | oleaut32.dll | implemented | `runtime/src/olefont.rt` | no page of its own | – | Waits | Waits |
| `MastFontStream_Load` | oleaut32.dll | implemented | `runtime/src/olefont.rt` | no page of its own | – | Waits | Waits |
| `MastFontStream_Save` | oleaut32.dll | implemented | `runtime/src/olefont.rt` | no page of its own | – | Waits | Waits |
| `MastFree_DisconnectObject` | ole32.dll | implemented | `runtime/src/marshal.rt` | no page of its own | – | Waits | Waits |
| `MastFree_GetMarshalSizeMax` | ole32.dll | implemented | `runtime/src/marshal.rt` | no page of its own | – | Waits | Waits |
| `MastFree_GetUnmarshalClass` | ole32.dll | implemented | `runtime/src/marshal.rt` | no page of its own | – | Waits | Waits |
| `MastFree_MarshalInterface` | ole32.dll | implemented | `runtime/src/marshal.rt` | no page of its own | – | Waits | Waits |
| `MastFree_ReleaseMarshalData` | ole32.dll | implemented | `runtime/src/marshal.rt` | no page of its own | – | Waits | Waits |
| `MastFree_UnmarshalInterface` | ole32.dll | implemented | `runtime/src/marshal.rt` | no page of its own | – | Waits | Waits |
| `MastFusion_CreateItem` | mscoree.dll | implemented | `runtime/src/fusion.rt` | no page of its own | – | Waits | Waits |
| `MastFusion_CreateScavenger` | mscoree.dll | partial | `runtime/src/fusion.rt` | no page of its own | – | Waits | Waits |
| `MastFusion_Install` | mscoree.dll | partial | `runtime/src/fusion.rt` | no page of its own | – | Waits | Waits |
| `MastFusion_Query` | mscoree.dll | implemented | `runtime/src/fusion.rt` | no page of its own | – | Waits | Waits |
| `MastFusion_Uninstall` | mscoree.dll | partial | `runtime/src/fusion.rt` | no page of its own | – | Waits | Waits |
| `MastFusionEnum_Clone` | mscoree.dll | implemented | `runtime/src/fusion.rt` | no page of its own | – | Waits | Waits |
| `MastFusionEnum_Next` | mscoree.dll | implemented | `runtime/src/fusion.rt` | no page of its own | – | Waits | Waits |
| `MastFusionEnum_Reset` | mscoree.dll | implemented | `runtime/src/fusion.rt` | no page of its own | – | Waits | Waits |
| `MastFusionItem_Abort` | mscoree.dll | implemented | `runtime/src/fusion.rt` | no page of its own | – | Waits | Waits |
| `MastFusionItem_Commit` | mscoree.dll | implemented | `runtime/src/fusion.rt` | no page of its own | – | Waits | Waits |
| `MastFusionItem_CreateStream` | mscoree.dll | implemented | `runtime/src/fusion.rt` | no page of its own | – | Waits | Waits |
| `MastFusionName_Clone` | mscoree.dll | implemented | `runtime/src/fusion.rt` | no page of its own | – | Waits | Waits |
| `MastFusionName_Finalize` | mscoree.dll | implemented | `runtime/src/fusion.rt` | no page of its own | – | Waits | Waits |
| `MastFusionName_GetDisplayName` | mscoree.dll | implemented | `runtime/src/fusion.rt` | no page of its own | – | Waits | Waits |
| `MastFusionName_GetName` | mscoree.dll | implemented | `runtime/src/fusion.rt` | no page of its own | – | Waits | Waits |
| `MastFusionName_GetProperty` | mscoree.dll | implemented | `runtime/src/fusion.rt` | no page of its own | – | Waits | Waits |
| `MastFusionName_GetVersion` | mscoree.dll | implemented | `runtime/src/fusion.rt` | no page of its own | – | Waits | Waits |
| `MastFusionName_IsEqual` | mscoree.dll | implemented | `runtime/src/fusion.rt` | no page of its own | – | Waits | Waits |
| `MastFusionName_Reserved` | mscoree.dll | partial | `runtime/src/fusion.rt` | no page of its own | – | Waits | Waits |
| `MastFusionName_SetProperty` | mscoree.dll | partial | `runtime/src/fusion.rt` | no page of its own | – | Waits | Waits |
| `MastFusionReferences_Next` | mscoree.dll | partial | `runtime/src/fusion.rt` | no page of its own | – | Waits | Waits |
| `MastFw_CreateInstance` | hnetcfg.dll | implemented | `runtime/src/firewall.rt` | no page of its own | – | Waits | Waits |
| `MastFw_GetIDsOfNames` | hnetcfg.dll, msxml3.dll, netprofm.dll | partial | `runtime/src/firewall.rt` | no page of its own | – | Waits | Waits |
| `MastFw_GetTypeInfo` | hnetcfg.dll, msxml3.dll, netprofm.dll | implemented | `runtime/src/firewall.rt` | no page of its own | – | Waits | Waits |
| `MastFw_GetTypeInfoCount` | hnetcfg.dll, msxml3.dll, netprofm.dll | implemented | `runtime/src/firewall.rt` | no page of its own | – | Waits | Waits |
| `MastFw_Invoke` | hnetcfg.dll, msxml3.dll, netprofm.dll | partial | `runtime/src/firewall.rt` | no page of its own | – | Waits | Waits |
| `MastFw_LockServer` | hnetcfg.dll | implemented | `runtime/src/firewall.rt` | no page of its own | – | Waits | Waits |
| `MastFwApp_get_Enabled` | hnetcfg.dll | implemented | `runtime/src/firewall.rt` | no page of its own | – | Waits | Waits |
| `MastFwApp_get_IpVersion` | hnetcfg.dll | implemented | `runtime/src/firewall.rt` | no page of its own | – | Waits | Waits |
| `MastFwApp_get_Name` | hnetcfg.dll | implemented | `runtime/src/firewall.rt` | no page of its own | – | Waits | Waits |
| `MastFwApp_get_ProcessImageFileName` | hnetcfg.dll | implemented | `runtime/src/firewall.rt` | no page of its own | – | Waits | Waits |
| `MastFwApp_get_RemoteAddresses` | hnetcfg.dll | implemented | `runtime/src/firewall.rt` | no page of its own | – | Waits | Waits |
| `MastFwApp_get_Scope` | hnetcfg.dll | implemented | `runtime/src/firewall.rt` | no page of its own | – | Waits | Waits |
| `MastFwApp_put_Enabled` | hnetcfg.dll | implemented | `runtime/src/firewall.rt` | no page of its own | – | Waits | Waits |
| `MastFwApp_put_IpVersion` | hnetcfg.dll | implemented | `runtime/src/firewall.rt` | no page of its own | – | Waits | Waits |
| `MastFwApp_put_Name` | hnetcfg.dll | implemented | `runtime/src/firewall.rt` | no page of its own | – | Waits | Waits |
| `MastFwApp_put_ProcessImageFileName` | hnetcfg.dll | implemented | `runtime/src/firewall.rt` | no page of its own | – | Waits | Waits |
| `MastFwApp_put_RemoteAddresses` | hnetcfg.dll | implemented | `runtime/src/firewall.rt` | no page of its own | – | Waits | Waits |
| `MastFwApp_put_Scope` | hnetcfg.dll | implemented | `runtime/src/firewall.rt` | no page of its own | – | Waits | Waits |
| `MastFwApps_Add` | hnetcfg.dll | implemented | `runtime/src/firewall.rt` | no page of its own | – | Waits | Waits |
| `MastFwApps_get__NewEnum` | hnetcfg.dll | implemented | `runtime/src/firewall.rt` | no page of its own | – | Waits | Waits |
| `MastFwApps_get_Count` | hnetcfg.dll | implemented | `runtime/src/firewall.rt` | no page of its own | – | Waits | Waits |
| `MastFwApps_Item` | hnetcfg.dll | implemented | `runtime/src/firewall.rt` | no page of its own | – | Waits | Waits |
| `MastFwApps_Remove` | hnetcfg.dll | implemented | `runtime/src/firewall.rt` | no page of its own | – | Waits | Waits |
| `MastFwMgr_get_CurrentProfileType` | hnetcfg.dll | implemented | `runtime/src/firewall.rt` | no page of its own | – | Waits | Waits |
| `MastFwMgr_get_LocalPolicy` | hnetcfg.dll | implemented | `runtime/src/firewall.rt` | no page of its own | – | Waits | Waits |
| `MastFwMgr_IsIcmpTypeAllowed` | hnetcfg.dll | implemented | `runtime/src/firewall.rt` | no page of its own | – | Waits | Waits |
| `MastFwMgr_IsPortAllowed` | hnetcfg.dll | implemented | `runtime/src/firewall.rt` | no page of its own | – | Waits | Waits |
| `MastFwMgr_RestoreDefaults` | hnetcfg.dll | implemented | `runtime/src/firewall.rt` | no page of its own | – | Waits | Waits |
| `MastFwPolicy2_EnableRuleGroup` | hnetcfg.dll | implemented | `runtime/src/firewall.rt` | no page of its own | – | Waits | Waits |
| `MastFwPolicy2_get_BlockAllInboundTraffic` | hnetcfg.dll | implemented | `runtime/src/firewall.rt` | no page of its own | – | Waits | Waits |
| `MastFwPolicy2_get_CurrentProfileTypes` | hnetcfg.dll | implemented | `runtime/src/firewall.rt` | no page of its own | – | Waits | Waits |
| `MastFwPolicy2_get_DefaultInboundAction` | hnetcfg.dll | implemented | `runtime/src/firewall.rt` | no page of its own | – | Waits | Waits |
| `MastFwPolicy2_get_DefaultOutboundAction` | hnetcfg.dll | implemented | `runtime/src/firewall.rt` | no page of its own | – | Waits | Waits |
| `MastFwPolicy2_get_ExcludedInterfaces` | hnetcfg.dll | implemented | `runtime/src/firewall.rt` | no page of its own | – | Waits | Waits |
| `MastFwPolicy2_get_FirewallEnabled` | hnetcfg.dll | implemented | `runtime/src/firewall.rt` | no page of its own | – | Waits | Waits |
| `MastFwPolicy2_get_IsRuleGroupCurrentlyEnabled` | hnetcfg.dll | implemented | `runtime/src/firewall.rt` | no page of its own | – | Waits | Waits |
| `MastFwPolicy2_get_LocalPolicyModifyState` | hnetcfg.dll | implemented | `runtime/src/firewall.rt` | no page of its own | – | Waits | Waits |
| `MastFwPolicy2_get_NotificationsDisabled` | hnetcfg.dll | implemented | `runtime/src/firewall.rt` | no page of its own | – | Waits | Waits |
| `MastFwPolicy2_get_Rules` | hnetcfg.dll | implemented | `runtime/src/firewall.rt` | no page of its own | – | Waits | Waits |
| `MastFwPolicy2_get_ServiceRestriction` | hnetcfg.dll | implemented | `runtime/src/firewall.rt` | no page of its own | – | Waits | Waits |
| `MastFwPolicy2_get_UnicastResponsesToMulticastBroadcastDisabled` | hnetcfg.dll | implemented | `runtime/src/firewall.rt` | no page of its own | – | Waits | Waits |
| `MastFwPolicy2_IsRuleGroupEnabled` | hnetcfg.dll | implemented | `runtime/src/firewall.rt` | no page of its own | – | Waits | Waits |
| `MastFwPolicy2_put_BlockAllInboundTraffic` | hnetcfg.dll | implemented | `runtime/src/firewall.rt` | no page of its own | – | Waits | Waits |
| `MastFwPolicy2_put_DefaultInboundAction` | hnetcfg.dll | implemented | `runtime/src/firewall.rt` | no page of its own | – | Waits | Waits |
| `MastFwPolicy2_put_DefaultOutboundAction` | hnetcfg.dll | implemented | `runtime/src/firewall.rt` | no page of its own | – | Waits | Waits |
| `MastFwPolicy2_put_ExcludedInterfaces` | hnetcfg.dll | implemented | `runtime/src/firewall.rt` | no page of its own | – | Waits | Waits |
| `MastFwPolicy2_put_FirewallEnabled` | hnetcfg.dll | implemented | `runtime/src/firewall.rt` | no page of its own | – | Waits | Waits |
| `MastFwPolicy2_put_NotificationsDisabled` | hnetcfg.dll | implemented | `runtime/src/firewall.rt` | no page of its own | – | Waits | Waits |
| `MastFwPolicy2_put_UnicastResponsesToMulticastBroadcastDisabled` | hnetcfg.dll | implemented | `runtime/src/firewall.rt` | no page of its own | – | Waits | Waits |
| `MastFwPolicy2_RestoreLocalFirewallDefaults` | hnetcfg.dll | implemented | `runtime/src/firewall.rt` | no page of its own | – | Waits | Waits |
| `MastFwPolicy_get_CurrentProfile` | hnetcfg.dll | implemented | `runtime/src/firewall.rt` | no page of its own | – | Waits | Waits |
| `MastFwPolicy_GetProfileByType` | hnetcfg.dll | implemented | `runtime/src/firewall.rt` | no page of its own | – | Waits | Waits |
| `MastFwProfile_get_AuthorizedApplications` | hnetcfg.dll | implemented | `runtime/src/firewall.rt` | no page of its own | – | Waits | Waits |
| `MastFwProfile_get_ExceptionsNotAllowed` | hnetcfg.dll | implemented | `runtime/src/firewall.rt` | no page of its own | – | Waits | Waits |
| `MastFwProfile_get_FirewallEnabled` | hnetcfg.dll | implemented | `runtime/src/firewall.rt` | no page of its own | – | Waits | Waits |
| `MastFwProfile_get_GloballyOpenPorts` | hnetcfg.dll | implemented | `runtime/src/firewall.rt` | no page of its own | – | Waits | Waits |
| `MastFwProfile_get_IcmpSettings` | hnetcfg.dll | implemented | `runtime/src/firewall.rt` | no page of its own | – | Waits | Waits |
| `MastFwProfile_get_NotificationsDisabled` | hnetcfg.dll | implemented | `runtime/src/firewall.rt` | no page of its own | – | Waits | Waits |
| `MastFwProfile_get_RemoteAdminSettings` | hnetcfg.dll | implemented | `runtime/src/firewall.rt` | no page of its own | – | Waits | Waits |
| `MastFwProfile_get_Services` | hnetcfg.dll | implemented | `runtime/src/firewall.rt` | no page of its own | – | Waits | Waits |
| `MastFwProfile_get_Type` | hnetcfg.dll | implemented | `runtime/src/firewall.rt` | no page of its own | – | Waits | Waits |
| `MastFwProfile_get_UnicastResponsesToMulticastBroadcastDisabled` | hnetcfg.dll | implemented | `runtime/src/firewall.rt` | no page of its own | – | Waits | Waits |
| `MastFwProfile_put_ExceptionsNotAllowed` | hnetcfg.dll | implemented | `runtime/src/firewall.rt` | no page of its own | – | Waits | Waits |
| `MastFwProfile_put_FirewallEnabled` | hnetcfg.dll | implemented | `runtime/src/firewall.rt` | no page of its own | – | Waits | Waits |
| `MastFwProfile_put_NotificationsDisabled` | hnetcfg.dll | implemented | `runtime/src/firewall.rt` | no page of its own | – | Waits | Waits |
| `MastFwProfile_put_UnicastResponsesToMulticastBroadcastDisabled` | hnetcfg.dll | implemented | `runtime/src/firewall.rt` | no page of its own | – | Waits | Waits |
| `MastFwRule_get_Action` | hnetcfg.dll | implemented | `runtime/src/firewall.rt` | no page of its own | – | Waits | Waits |
| `MastFwRule_get_ApplicationName` | hnetcfg.dll | implemented | `runtime/src/firewall.rt` | no page of its own | – | Waits | Waits |
| `MastFwRule_get_Description` | hnetcfg.dll | implemented | `runtime/src/firewall.rt` | no page of its own | – | Waits | Waits |
| `MastFwRule_get_Direction` | hnetcfg.dll | implemented | `runtime/src/firewall.rt` | no page of its own | – | Waits | Waits |
| `MastFwRule_get_EdgeTraversal` | hnetcfg.dll | implemented | `runtime/src/firewall.rt` | no page of its own | – | Waits | Waits |
| `MastFwRule_get_EdgeTraversalOptions` | hnetcfg.dll | implemented | `runtime/src/firewall.rt` | no page of its own | – | Waits | Waits |
| `MastFwRule_get_Enabled` | hnetcfg.dll | implemented | `runtime/src/firewall.rt` | no page of its own | – | Waits | Waits |
| `MastFwRule_get_Grouping` | hnetcfg.dll | implemented | `runtime/src/firewall.rt` | no page of its own | – | Waits | Waits |
| `MastFwRule_get_IcmpTypesAndCodes` | hnetcfg.dll | implemented | `runtime/src/firewall.rt` | no page of its own | – | Waits | Waits |
| `MastFwRule_get_Interfaces` | hnetcfg.dll | implemented | `runtime/src/firewall.rt` | no page of its own | – | Waits | Waits |
| `MastFwRule_get_InterfaceTypes` | hnetcfg.dll | implemented | `runtime/src/firewall.rt` | no page of its own | – | Waits | Waits |
| `MastFwRule_get_LocalAddresses` | hnetcfg.dll | implemented | `runtime/src/firewall.rt` | no page of its own | – | Waits | Waits |
| `MastFwRule_get_LocalAppPackageId` | hnetcfg.dll | implemented | `runtime/src/firewall.rt` | no page of its own | – | Waits | Waits |
| `MastFwRule_get_LocalPorts` | hnetcfg.dll | implemented | `runtime/src/firewall.rt` | no page of its own | – | Waits | Waits |
| `MastFwRule_get_LocalUserAuthorizedList` | hnetcfg.dll | implemented | `runtime/src/firewall.rt` | no page of its own | – | Waits | Waits |
| `MastFwRule_get_LocalUserOwner` | hnetcfg.dll | implemented | `runtime/src/firewall.rt` | no page of its own | – | Waits | Waits |
| `MastFwRule_get_Name` | hnetcfg.dll | implemented | `runtime/src/firewall.rt` | no page of its own | – | Waits | Waits |
| `MastFwRule_get_Profiles` | hnetcfg.dll | implemented | `runtime/src/firewall.rt` | no page of its own | – | Waits | Waits |
| `MastFwRule_get_Protocol` | hnetcfg.dll | implemented | `runtime/src/firewall.rt` | no page of its own | – | Waits | Waits |
| `MastFwRule_get_RemoteAddresses` | hnetcfg.dll | implemented | `runtime/src/firewall.rt` | no page of its own | – | Waits | Waits |
| `MastFwRule_get_RemoteMachineAuthorizedList` | hnetcfg.dll | implemented | `runtime/src/firewall.rt` | no page of its own | – | Waits | Waits |
| `MastFwRule_get_RemotePorts` | hnetcfg.dll | implemented | `runtime/src/firewall.rt` | no page of its own | – | Waits | Waits |
| `MastFwRule_get_RemoteUserAuthorizedList` | hnetcfg.dll | implemented | `runtime/src/firewall.rt` | no page of its own | – | Waits | Waits |
| `MastFwRule_get_SecureFlags` | hnetcfg.dll | implemented | `runtime/src/firewall.rt` | no page of its own | – | Waits | Waits |
| `MastFwRule_get_ServiceName` | hnetcfg.dll | implemented | `runtime/src/firewall.rt` | no page of its own | – | Waits | Waits |
| `MastFwRule_put_Action` | hnetcfg.dll | implemented | `runtime/src/firewall.rt` | no page of its own | – | Waits | Waits |
| `MastFwRule_put_ApplicationName` | hnetcfg.dll | implemented | `runtime/src/firewall.rt` | no page of its own | – | Waits | Waits |
| `MastFwRule_put_Description` | hnetcfg.dll | implemented | `runtime/src/firewall.rt` | no page of its own | – | Waits | Waits |
| `MastFwRule_put_Direction` | hnetcfg.dll | implemented | `runtime/src/firewall.rt` | no page of its own | – | Waits | Waits |
| `MastFwRule_put_EdgeTraversal` | hnetcfg.dll | implemented | `runtime/src/firewall.rt` | no page of its own | – | Waits | Waits |
| `MastFwRule_put_EdgeTraversalOptions` | hnetcfg.dll | implemented | `runtime/src/firewall.rt` | no page of its own | – | Waits | Waits |
| `MastFwRule_put_Enabled` | hnetcfg.dll | implemented | `runtime/src/firewall.rt` | no page of its own | – | Waits | Waits |
| `MastFwRule_put_Grouping` | hnetcfg.dll | implemented | `runtime/src/firewall.rt` | no page of its own | – | Waits | Waits |
| `MastFwRule_put_IcmpTypesAndCodes` | hnetcfg.dll | implemented | `runtime/src/firewall.rt` | no page of its own | – | Waits | Waits |
| `MastFwRule_put_Interfaces` | hnetcfg.dll | implemented | `runtime/src/firewall.rt` | no page of its own | – | Waits | Waits |
| `MastFwRule_put_InterfaceTypes` | hnetcfg.dll | implemented | `runtime/src/firewall.rt` | no page of its own | – | Waits | Waits |
| `MastFwRule_put_LocalAddresses` | hnetcfg.dll | implemented | `runtime/src/firewall.rt` | no page of its own | – | Waits | Waits |
| `MastFwRule_put_LocalAppPackageId` | hnetcfg.dll | implemented | `runtime/src/firewall.rt` | no page of its own | – | Waits | Waits |
| `MastFwRule_put_LocalPorts` | hnetcfg.dll | implemented | `runtime/src/firewall.rt` | no page of its own | – | Waits | Waits |
| `MastFwRule_put_LocalUserAuthorizedList` | hnetcfg.dll | implemented | `runtime/src/firewall.rt` | no page of its own | – | Waits | Waits |
| `MastFwRule_put_LocalUserOwner` | hnetcfg.dll | implemented | `runtime/src/firewall.rt` | no page of its own | – | Waits | Waits |
| `MastFwRule_put_Name` | hnetcfg.dll | implemented | `runtime/src/firewall.rt` | no page of its own | – | Waits | Waits |
| `MastFwRule_put_Profiles` | hnetcfg.dll | implemented | `runtime/src/firewall.rt` | no page of its own | – | Waits | Waits |
| `MastFwRule_put_Protocol` | hnetcfg.dll | implemented | `runtime/src/firewall.rt` | no page of its own | – | Waits | Waits |
| `MastFwRule_put_RemoteAddresses` | hnetcfg.dll | implemented | `runtime/src/firewall.rt` | no page of its own | – | Waits | Waits |
| `MastFwRule_put_RemoteMachineAuthorizedList` | hnetcfg.dll | implemented | `runtime/src/firewall.rt` | no page of its own | – | Waits | Waits |
| `MastFwRule_put_RemotePorts` | hnetcfg.dll | implemented | `runtime/src/firewall.rt` | no page of its own | – | Waits | Waits |
| `MastFwRule_put_RemoteUserAuthorizedList` | hnetcfg.dll | implemented | `runtime/src/firewall.rt` | no page of its own | – | Waits | Waits |
| `MastFwRule_put_SecureFlags` | hnetcfg.dll | implemented | `runtime/src/firewall.rt` | no page of its own | – | Waits | Waits |
| `MastFwRule_put_ServiceName` | hnetcfg.dll | implemented | `runtime/src/firewall.rt` | no page of its own | – | Waits | Waits |
| `MastFwRules_Add` | hnetcfg.dll | implemented | `runtime/src/firewall.rt` | no page of its own | – | Waits | Waits |
| `MastFwRules_get__NewEnum` | hnetcfg.dll | implemented | `runtime/src/firewall.rt` | no page of its own | – | Waits | Waits |
| `MastFwRules_get_Count` | hnetcfg.dll | implemented | `runtime/src/firewall.rt` | no page of its own | – | Waits | Waits |
| `MastFwRules_Item` | hnetcfg.dll | implemented | `runtime/src/firewall.rt` | no page of its own | – | Waits | Waits |
| `MastFwRules_Remove` | hnetcfg.dll | implemented | `runtime/src/firewall.rt` | no page of its own | – | Waits | Waits |
| `MastGlobals_GetInterfaceFromGlobal` | ole32.dll | implemented | `runtime/src/marshal.rt` | no page of its own | – | Waits | Waits |
| `MastGlobals_RegisterInterfaceInGlobal` | ole32.dll | implemented | `runtime/src/marshal.rt` | no page of its own | – | Waits | Waits |
| `MastGlobals_RevokeInterfaceFromGlobal` | ole32.dll | implemented | `runtime/src/marshal.rt` | no page of its own | – | Waits | Waits |
| `MastHeaderProc` | comctl32.dll | implemented | `runtime/src/common.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/commctrl/nf-commctrl-mastheaderproc) | – | Waits | Waits |
| `MastHost_ExecuteApplication` | mscoree.dll | partial | `runtime/src/clr.rt` | no page of its own | – | Waits | Waits |
| `MastHost_ExecuteInAppDomain` | mscoree.dll | implemented | `runtime/src/clr.rt` | no page of its own | – | Waits | Waits |
| `MastHost_ExecuteInDefaultAppDomain` | mscoree.dll | implemented | `runtime/src/clr.rt` | no page of its own | – | Waits | Waits |
| `MastHost_GetCLRControl` | mscoree.dll | implemented | `runtime/src/clr.rt` | no page of its own | – | Waits | Waits |
| `MastHost_GetCurrentAppDomainId` | mscoree.dll | implemented | `runtime/src/clr.rt` | no page of its own | – | Waits | Waits |
| `MastHost_SetHostControl` | mscoree.dll | partial | `runtime/src/clr.rt` | no page of its own | – | Waits | Waits |
| `MastHost_Start` | mscoree.dll | implemented | `runtime/src/clr.rt` | no page of its own | – | Waits | Waits |
| `MastHost_Stop` | mscoree.dll | implemented | `runtime/src/clr.rt` | no page of its own | – | Waits | Waits |
| `MastHost_UnloadAppDomain` | mscoree.dll | partial | `runtime/src/clr.rt` | no page of its own | – | Waits | Waits |
| `MastHotkeyProc` | comctl32.dll | implemented | `runtime/src/common.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/commctrl/nf-commctrl-masthotkeyproc) | – | Waits | Waits |
| `MastInfoMaker_AddFuncDesc` | oleaut32.dll | implemented | `runtime/src/typelib.rt` | no page of its own | – | Waits | Waits |
| `MastInfoMaker_AddImplType` | oleaut32.dll | implemented | `runtime/src/typelib.rt` | no page of its own | – | Waits | Waits |
| `MastInfoMaker_AddRefTypeInfo` | oleaut32.dll | implemented | `runtime/src/typelib.rt` | no page of its own | – | Waits | Waits |
| `MastInfoMaker_AddVarDesc` | oleaut32.dll | implemented | `runtime/src/typelib.rt` | no page of its own | – | Waits | Waits |
| `MastInfoMaker_DefineFuncAsDllEntry` | oleaut32.dll | implemented | `runtime/src/typelib.rt` | no page of its own | – | Waits | Waits |
| `MastInfoMaker_DeleteFuncDesc` | oleaut32.dll | implemented | `runtime/src/typelib.rt` | no page of its own | – | Waits | Waits |
| `MastInfoMaker_DeleteFuncDescByMemId` | oleaut32.dll | implemented | `runtime/src/typelib.rt` | no page of its own | – | Waits | Waits |
| `MastInfoMaker_DeleteImplType` | oleaut32.dll | implemented | `runtime/src/typelib.rt` | no page of its own | – | Waits | Waits |
| `MastInfoMaker_DeleteVarDesc` | oleaut32.dll | implemented | `runtime/src/typelib.rt` | no page of its own | – | Waits | Waits |
| `MastInfoMaker_DeleteVarDescByMemId` | oleaut32.dll | implemented | `runtime/src/typelib.rt` | no page of its own | – | Waits | Waits |
| `MastInfoMaker_Invalidate` | oleaut32.dll | implemented | `runtime/src/typelib.rt` | no page of its own | – | Waits | Waits |
| `MastInfoMaker_LayOut` | oleaut32.dll | implemented | `runtime/src/typelib.rt` | no page of its own | – | Waits | Waits |
| `MastInfoMaker_SetAlignment` | oleaut32.dll | implemented | `runtime/src/typelib.rt` | no page of its own | – | Waits | Waits |
| `MastInfoMaker_SetCustData` | oleaut32.dll | implemented | `runtime/src/typelib.rt` | no page of its own | – | Waits | Waits |
| `MastInfoMaker_SetDocString` | oleaut32.dll | implemented | `runtime/src/typelib.rt` | no page of its own | – | Waits | Waits |
| `MastInfoMaker_SetFuncAndParamNames` | oleaut32.dll | implemented | `runtime/src/typelib.rt` | no page of its own | – | Waits | Waits |
| `MastInfoMaker_SetFuncCustData` | oleaut32.dll | implemented | `runtime/src/typelib.rt` | no page of its own | – | Waits | Waits |
| `MastInfoMaker_SetFuncDocString` | oleaut32.dll | implemented | `runtime/src/typelib.rt` | no page of its own | – | Waits | Waits |
| `MastInfoMaker_SetFuncHelpContext` | oleaut32.dll | implemented | `runtime/src/typelib.rt` | no page of its own | – | Waits | Waits |
| `MastInfoMaker_SetFuncHelpStringContext` | oleaut32.dll | implemented | `runtime/src/typelib.rt` | no page of its own | – | Waits | Waits |
| `MastInfoMaker_SetGuid` | oleaut32.dll | implemented | `runtime/src/typelib.rt` | no page of its own | – | Waits | Waits |
| `MastInfoMaker_SetHelpContext` | oleaut32.dll | implemented | `runtime/src/typelib.rt` | no page of its own | – | Waits | Waits |
| `MastInfoMaker_SetHelpStringContext` | oleaut32.dll | implemented | `runtime/src/typelib.rt` | no page of its own | – | Waits | Waits |
| `MastInfoMaker_SetImplTypeCustData` | oleaut32.dll | implemented | `runtime/src/typelib.rt` | no page of its own | – | Waits | Waits |
| `MastInfoMaker_SetImplTypeFlags` | oleaut32.dll | implemented | `runtime/src/typelib.rt` | no page of its own | – | Waits | Waits |
| `MastInfoMaker_SetMops` | oleaut32.dll | implemented | `runtime/src/typelib.rt` | no page of its own | – | Waits | Waits |
| `MastInfoMaker_SetName` | oleaut32.dll | implemented | `runtime/src/typelib.rt` | no page of its own | – | Waits | Waits |
| `MastInfoMaker_SetParamCustData` | oleaut32.dll | implemented | `runtime/src/typelib.rt` | no page of its own | – | Waits | Waits |
| `MastInfoMaker_SetSchema` | oleaut32.dll | implemented | `runtime/src/typelib.rt` | no page of its own | – | Waits | Waits |
| `MastInfoMaker_SetTypeDescAlias` | oleaut32.dll | implemented | `runtime/src/typelib.rt` | no page of its own | – | Waits | Waits |
| `MastInfoMaker_SetTypeFlags` | oleaut32.dll | implemented | `runtime/src/typelib.rt` | no page of its own | – | Waits | Waits |
| `MastInfoMaker_SetTypeIdldesc` | oleaut32.dll | implemented | `runtime/src/typelib.rt` | no page of its own | – | Waits | Waits |
| `MastInfoMaker_SetVarCustData` | oleaut32.dll | implemented | `runtime/src/typelib.rt` | no page of its own | – | Waits | Waits |
| `MastInfoMaker_SetVarDocString` | oleaut32.dll | implemented | `runtime/src/typelib.rt` | no page of its own | – | Waits | Waits |
| `MastInfoMaker_SetVarHelpContext` | oleaut32.dll | implemented | `runtime/src/typelib.rt` | no page of its own | – | Waits | Waits |
| `MastInfoMaker_SetVarHelpStringContext` | oleaut32.dll | implemented | `runtime/src/typelib.rt` | no page of its own | – | Waits | Waits |
| `MastInfoMaker_SetVarName` | oleaut32.dll | implemented | `runtime/src/typelib.rt` | no page of its own | – | Waits | Waits |
| `MastInfoMaker_SetVersion` | oleaut32.dll | implemented | `runtime/src/typelib.rt` | no page of its own | – | Waits | Waits |
| `MastIPAddressProc` | comctl32.dll | partial | `runtime/src/common.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/commctrl/nf-commctrl-mastipaddressproc) | – | Waits | Waits |
| `MastIPFieldProc` | comctl32.dll | implemented | `runtime/src/ipaddress.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/commctrl/nf-commctrl-mastipfieldproc) | – | Waits | Waits |
| `MastLdap118` | wldap32.dll | stub | `runtime/src/urls.rt` | no page of its own | – | Waits | Waits |
| `MastLdap127` | wldap32.dll | stub | `runtime/src/urls.rt` | no page of its own | – | Waits | Waits |
| `MastLdap133` | wldap32.dll | stub | `runtime/src/urls.rt` | no page of its own | – | Waits | Waits |
| `MastLdap14` | wldap32.dll | stub | `runtime/src/urls.rt` | no page of its own | – | Waits | Waits |
| `MastLdap142` | wldap32.dll | stub | `runtime/src/urls.rt` | no page of its own | – | Waits | Waits |
| `MastLdap143` | wldap32.dll | stub | `runtime/src/urls.rt` | no page of its own | – | Waits | Waits |
| `MastLdap145` | wldap32.dll | stub | `runtime/src/urls.rt` | no page of its own | – | Waits | Waits |
| `MastLdap147` | wldap32.dll | stub | `runtime/src/urls.rt` | no page of its own | – | Waits | Waits |
| `MastLdap167` | wldap32.dll | stub | `runtime/src/urls.rt` | no page of its own | – | Waits | Waits |
| `MastLdap200` | wldap32.dll | stub | `runtime/src/urls.rt` | no page of its own | – | Waits | Waits |
| `MastLdap208` | wldap32.dll | stub | `runtime/src/urls.rt` | no page of its own | – | Waits | Waits |
| `MastLdap211` | wldap32.dll | stub | `runtime/src/urls.rt` | no page of its own | – | Waits | Waits |
| `MastLdap216` | wldap32.dll | stub | `runtime/src/urls.rt` | no page of its own | – | Waits | Waits |
| `MastLdap217` | wldap32.dll | stub | `runtime/src/urls.rt` | no page of its own | – | Waits | Waits |
| `MastLdap219` | wldap32.dll | stub | `runtime/src/urls.rt` | no page of its own | – | Waits | Waits |
| `MastLdap22` | wldap32.dll | stub | `runtime/src/urls.rt` | no page of its own | – | Waits | Waits |
| `MastLdap26` | wldap32.dll | stub | `runtime/src/urls.rt` | no page of its own | – | Waits | Waits |
| `MastLdap27` | wldap32.dll | stub | `runtime/src/urls.rt` | no page of its own | – | Waits | Waits |
| `MastLdap30` | wldap32.dll | stub | `runtime/src/urls.rt` | no page of its own | – | Waits | Waits |
| `MastLdap301` | wldap32.dll | stub | `runtime/src/urls.rt` | no page of its own | – | Waits | Waits |
| `MastLdap32` | wldap32.dll | stub | `runtime/src/urls.rt` | no page of its own | – | Waits | Waits |
| `MastLdap33` | wldap32.dll | stub | `runtime/src/urls.rt` | no page of its own | – | Waits | Waits |
| `MastLdap35` | wldap32.dll | stub | `runtime/src/urls.rt` | no page of its own | – | Waits | Waits |
| `MastLdap41` | wldap32.dll | stub | `runtime/src/urls.rt` | no page of its own | – | Waits | Waits |
| `MastLdap45` | wldap32.dll | stub | `runtime/src/urls.rt` | no page of its own | – | Waits | Waits |
| `MastLdap46` | wldap32.dll | stub | `runtime/src/urls.rt` | no page of its own | – | Waits | Waits |
| `MastLdap50` | wldap32.dll | stub | `runtime/src/urls.rt` | no page of its own | – | Waits | Waits |
| `MastLdap60` | wldap32.dll | stub | `runtime/src/urls.rt` | no page of its own | – | Waits | Waits |
| `MastLdap79` | wldap32.dll | stub | `runtime/src/urls.rt` | no page of its own | – | Waits | Waits |
| `MastLibMaker_CreateTypeInfo` | oleaut32.dll | implemented | `runtime/src/typelib.rt` | no page of its own | – | Waits | Waits |
| `MastLibMaker_DeleteTypeInfo` | oleaut32.dll | partial | `runtime/src/typelib.rt` | no page of its own | – | Waits | Waits |
| `MastLibMaker_SaveAllChanges` | oleaut32.dll | partial | `runtime/src/typelib.rt` | no page of its own | – | Waits | Waits |
| `MastLibMaker_SetCustData` | oleaut32.dll | implemented | `runtime/src/typelib.rt` | no page of its own | – | Waits | Waits |
| `MastLibMaker_SetDocString` | oleaut32.dll | implemented | `runtime/src/typelib.rt` | no page of its own | – | Waits | Waits |
| `MastLibMaker_SetGuid` | oleaut32.dll | implemented | `runtime/src/typelib.rt` | no page of its own | – | Waits | Waits |
| `MastLibMaker_SetHelpContext` | oleaut32.dll | implemented | `runtime/src/typelib.rt` | no page of its own | – | Waits | Waits |
| `MastLibMaker_SetHelpFileName` | oleaut32.dll | implemented | `runtime/src/typelib.rt` | no page of its own | – | Waits | Waits |
| `MastLibMaker_SetHelpStringContext` | oleaut32.dll | implemented | `runtime/src/typelib.rt` | no page of its own | – | Waits | Waits |
| `MastLibMaker_SetHelpStringDll` | oleaut32.dll | implemented | `runtime/src/typelib.rt` | no page of its own | – | Waits | Waits |
| `MastLibMaker_SetLcid` | oleaut32.dll | implemented | `runtime/src/typelib.rt` | no page of its own | – | Waits | Waits |
| `MastLibMaker_SetLibFlags` | oleaut32.dll | implemented | `runtime/src/typelib.rt` | no page of its own | – | Waits | Waits |
| `MastLibMaker_SetName` | oleaut32.dll | implemented | `runtime/src/typelib.rt` | no page of its own | – | Waits | Waits |
| `MastLibMaker_SetVersion` | oleaut32.dll | implemented | `runtime/src/typelib.rt` | no page of its own | – | Waits | Waits |
| `MastLinkA_AddRef` | shell32.dll | implemented | `runtime/src/shelllink.rt` | no page of its own | – | Waits | Waits |
| `MastLinkA_GetArguments` | shell32.dll | implemented | `runtime/src/shelllink.rt` | no page of its own | – | Waits | Waits |
| `MastLinkA_GetDescription` | shell32.dll | implemented | `runtime/src/shelllink.rt` | no page of its own | – | Waits | Waits |
| `MastLinkA_GetHotkey` | shell32.dll | implemented | `runtime/src/shelllink.rt` | no page of its own | – | Waits | Waits |
| `MastLinkA_GetIconLocation` | shell32.dll | implemented | `runtime/src/shelllink.rt` | no page of its own | – | Waits | Waits |
| `MastLinkA_GetIDList` | shell32.dll | implemented | `runtime/src/shelllink.rt` | no page of its own | – | Waits | Waits |
| `MastLinkA_GetPath` | shell32.dll | implemented | `runtime/src/shelllink.rt` | no page of its own | – | Waits | Waits |
| `MastLinkA_GetShowCmd` | shell32.dll | implemented | `runtime/src/shelllink.rt` | no page of its own | – | Waits | Waits |
| `MastLinkA_GetWorkingDirectory` | shell32.dll | implemented | `runtime/src/shelllink.rt` | no page of its own | – | Waits | Waits |
| `MastLinkA_QueryInterface` | shell32.dll | implemented | `runtime/src/shelllink.rt` | no page of its own | – | Waits | Waits |
| `MastLinkA_Release` | shell32.dll | implemented | `runtime/src/shelllink.rt` | no page of its own | – | Waits | Waits |
| `MastLinkA_Resolve` | shell32.dll | implemented | `runtime/src/shelllink.rt` | no page of its own | – | Waits | Waits |
| `MastLinkA_SetArguments` | shell32.dll | implemented | `runtime/src/shelllink.rt` | no page of its own | – | Waits | Waits |
| `MastLinkA_SetDescription` | shell32.dll | implemented | `runtime/src/shelllink.rt` | no page of its own | – | Waits | Waits |
| `MastLinkA_SetHotkey` | shell32.dll | implemented | `runtime/src/shelllink.rt` | no page of its own | – | Waits | Waits |
| `MastLinkA_SetIconLocation` | shell32.dll | implemented | `runtime/src/shelllink.rt` | no page of its own | – | Waits | Waits |
| `MastLinkA_SetIDList` | shell32.dll | implemented | `runtime/src/shelllink.rt` | no page of its own | – | Waits | Waits |
| `MastLinkA_SetPath` | shell32.dll | implemented | `runtime/src/shelllink.rt` | no page of its own | – | Waits | Waits |
| `MastLinkA_SetRelativePath` | shell32.dll | implemented | `runtime/src/shelllink.rt` | no page of its own | – | Waits | Waits |
| `MastLinkA_SetShowCmd` | shell32.dll | implemented | `runtime/src/shelllink.rt` | no page of its own | – | Waits | Waits |
| `MastLinkA_SetWorkingDirectory` | shell32.dll | implemented | `runtime/src/shelllink.rt` | no page of its own | – | Waits | Waits |
| `MastLinkFile_AddRef` | shell32.dll | implemented | `runtime/src/shelllink.rt` | no page of its own | – | Waits | Waits |
| `MastLinkFile_GetClassID` | shell32.dll | implemented | `runtime/src/shelllink.rt` | no page of its own | – | Waits | Waits |
| `MastLinkFile_GetCurFile` | shell32.dll | implemented | `runtime/src/shelllink.rt` | no page of its own | – | Waits | Waits |
| `MastLinkFile_IsDirty` | shell32.dll | implemented | `runtime/src/shelllink.rt` | no page of its own | – | Waits | Waits |
| `MastLinkFile_Load` | shell32.dll | implemented | `runtime/src/shelllink.rt` | no page of its own | – | Waits | Waits |
| `MastLinkFile_QueryInterface` | shell32.dll | implemented | `runtime/src/shelllink.rt` | no page of its own | – | Waits | Waits |
| `MastLinkFile_Release` | shell32.dll | implemented | `runtime/src/shelllink.rt` | no page of its own | – | Waits | Waits |
| `MastLinkFile_Save` | shell32.dll | implemented | `runtime/src/shelllink.rt` | no page of its own | – | Waits | Waits |
| `MastLinkFile_SaveCompleted` | shell32.dll | implemented | `runtime/src/shelllink.rt` | no page of its own | – | Waits | Waits |
| `MastLinkProc` | comctl32.dll | partial | `runtime/src/common.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/commctrl/nf-commctrl-mastlinkproc) | – | Waits | Waits |
| `MastLinkW_AddRef` | shell32.dll | implemented | `runtime/src/shelllink.rt` | no page of its own | – | Waits | Waits |
| `MastLinkW_GetArguments` | shell32.dll | implemented | `runtime/src/shelllink.rt` | no page of its own | – | Waits | Waits |
| `MastLinkW_GetDescription` | shell32.dll | implemented | `runtime/src/shelllink.rt` | no page of its own | – | Waits | Waits |
| `MastLinkW_GetHotkey` | shell32.dll | implemented | `runtime/src/shelllink.rt` | no page of its own | – | Waits | Waits |
| `MastLinkW_GetIconLocation` | shell32.dll | implemented | `runtime/src/shelllink.rt` | no page of its own | – | Waits | Waits |
| `MastLinkW_GetIDList` | shell32.dll | implemented | `runtime/src/shelllink.rt` | no page of its own | – | Waits | Waits |
| `MastLinkW_GetPath` | shell32.dll | implemented | `runtime/src/shelllink.rt` | no page of its own | – | Waits | Waits |
| `MastLinkW_GetShowCmd` | shell32.dll | implemented | `runtime/src/shelllink.rt` | no page of its own | – | Waits | Waits |
| `MastLinkW_GetWorkingDirectory` | shell32.dll | implemented | `runtime/src/shelllink.rt` | no page of its own | – | Waits | Waits |
| `MastLinkW_QueryInterface` | shell32.dll | implemented | `runtime/src/shelllink.rt` | no page of its own | – | Waits | Waits |
| `MastLinkW_Release` | shell32.dll | implemented | `runtime/src/shelllink.rt` | no page of its own | – | Waits | Waits |
| `MastLinkW_Resolve` | shell32.dll | implemented | `runtime/src/shelllink.rt` | no page of its own | – | Waits | Waits |
| `MastLinkW_SetArguments` | shell32.dll | implemented | `runtime/src/shelllink.rt` | no page of its own | – | Waits | Waits |
| `MastLinkW_SetDescription` | shell32.dll | implemented | `runtime/src/shelllink.rt` | no page of its own | – | Waits | Waits |
| `MastLinkW_SetHotkey` | shell32.dll | implemented | `runtime/src/shelllink.rt` | no page of its own | – | Waits | Waits |
| `MastLinkW_SetIconLocation` | shell32.dll | implemented | `runtime/src/shelllink.rt` | no page of its own | – | Waits | Waits |
| `MastLinkW_SetIDList` | shell32.dll | implemented | `runtime/src/shelllink.rt` | no page of its own | – | Waits | Waits |
| `MastLinkW_SetPath` | shell32.dll | implemented | `runtime/src/shelllink.rt` | no page of its own | – | Waits | Waits |
| `MastLinkW_SetRelativePath` | shell32.dll | implemented | `runtime/src/shelllink.rt` | no page of its own | – | Waits | Waits |
| `MastLinkW_SetShowCmd` | shell32.dll | implemented | `runtime/src/shelllink.rt` | no page of its own | – | Waits | Waits |
| `MastLinkW_SetWorkingDirectory` | shell32.dll | implemented | `runtime/src/shelllink.rt` | no page of its own | – | Waits | Waits |
| `MastListBoxProc` | user32.dll | implemented | `runtime/src/controls.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-mastlistboxproc) | – | Waits | Waits |
| `MastListViewEditProc` | comctl32.dll | implemented | `runtime/src/listview.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/commctrl/nf-commctrl-mastlistvieweditproc) | – | Waits | Waits |
| `MastListViewProc` | comctl32.dll | implemented | `runtime/src/common.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/commctrl/nf-commctrl-mastlistviewproc) | – | Waits | Waits |
| `MastLockBytes_Flush` | ole32.dll | implemented | `runtime/src/stream.rt` | no page of its own | – | Waits | Waits |
| `MastLockBytes_LockRegion` | ole32.dll | implemented | `runtime/src/stream.rt` | no page of its own | – | Waits | Waits |
| `MastLockBytes_ReadAt` | ole32.dll | implemented | `runtime/src/stream.rt` | no page of its own | – | Waits | Waits |
| `MastLockBytes_SetSize` | ole32.dll | implemented | `runtime/src/stream.rt` | no page of its own | – | Waits | Waits |
| `MastLockBytes_Stat` | ole32.dll | implemented | `runtime/src/stream.rt` | no page of its own | – | Waits | Waits |
| `MastLockBytes_UnlockRegion` | ole32.dll | implemented | `runtime/src/stream.rt` | no page of its own | – | Waits | Waits |
| `MastLockBytes_WriteAt` | ole32.dll | implemented | `runtime/src/stream.rt` | no page of its own | – | Waits | Waits |
| `MastMalloc_AddRef` | shell32.dll | implemented | `runtime/src/com.rt` | no page of its own | – | Waits | Waits |
| `MastMalloc_Alloc` | shell32.dll | implemented | `runtime/src/com.rt` | no page of its own | – | Waits | Waits |
| `MastMalloc_DidAlloc` | shell32.dll | implemented | `runtime/src/com.rt` | no page of its own | – | Waits | Waits |
| `MastMalloc_Free` | shell32.dll | implemented | `runtime/src/com.rt` | no page of its own | – | Waits | Waits |
| `MastMalloc_GetSize` | shell32.dll | implemented | `runtime/src/com.rt` | no page of its own | – | Waits | Waits |
| `MastMalloc_HeapMinimize` | shell32.dll | implemented | `runtime/src/com.rt` | no page of its own | – | Waits | Waits |
| `MastMalloc_QueryInterface` | shell32.dll | implemented | `runtime/src/com.rt` | no page of its own | – | Waits | Waits |
| `MastMalloc_Realloc` | shell32.dll | implemented | `runtime/src/com.rt` | no page of its own | – | Waits | Waits |
| `MastMalloc_Release` | shell32.dll | implemented | `runtime/src/com.rt` | no page of its own | – | Waits | Waits |
| `MastMarshal_GetMarshalSizeMax` | ole32.dll | implemented | `runtime/src/marshal.rt` | no page of its own | – | Waits | Waits |
| `MastMarshal_GetUnmarshalClass` | ole32.dll | implemented | `runtime/src/marshal.rt` | no page of its own | – | Waits | Waits |
| `MastMarshal_MarshalInterface` | ole32.dll | implemented | `runtime/src/marshal.rt` | no page of its own | – | Waits | Waits |
| `MastMarshal_ReleaseMarshalData` | ole32.dll | implemented | `runtime/src/marshal.rt` | no page of its own | – | Waits | Waits |
| `MastMarshal_UnmarshalInterface` | ole32.dll | implemented | `runtime/src/marshal.rt` | no page of its own | – | Waits | Waits |
| `MastMdiClientProc` | user32.dll | implemented | `runtime/src/mdi.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-mastmdiclientproc) | – | Waits | Waits |
| `MastMenuProc` | user32.dll | implemented | `runtime/src/controls.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-mastmenuproc) | – | Waits | Waits |
| `MastMessageProc` | user32.dll | implemented | `runtime/src/controls.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-mastmessageproc) | – | Waits | Waits |
| `MastMeta_EnumerateInstalledRuntimes` | mscoree.dll | implemented | `runtime/src/clr.rt` | no page of its own | – | Waits | Waits |
| `MastMeta_EnumerateLoadedRuntimes` | mscoree.dll | implemented | `runtime/src/clr.rt` | no page of its own | – | Waits | Waits |
| `MastMeta_ExitProcess` | mscoree.dll | implemented | `runtime/src/clr.rt` | no page of its own | – | Waits | Waits |
| `MastMeta_GetRuntime` | mscoree.dll | implemented | `runtime/src/clr.rt` | no page of its own | – | Waits | Waits |
| `MastMeta_GetVersionFromFile` | mscoree.dll | implemented | `runtime/src/clr.rt` | no page of its own | – | Waits | Waits |
| `MastMeta_QueryLegacyV2RuntimeBinding` | mscoree.dll | implemented | `runtime/src/clr.rt` | no page of its own | – | Waits | Waits |
| `MastMeta_RequestRuntimeLoadedNotification` | mscoree.dll | partial | `runtime/src/clr.rt` | no page of its own | – | Waits | Waits |
| `MastMf_Compare` | mfplat.dll | implemented | `runtime/src/mfattributes.rt` | no page of its own | – | Waits | Waits |
| `MastMf_CompareItem` | mfplat.dll | implemented | `runtime/src/mfattributes.rt` | no page of its own | – | Waits | Waits |
| `MastMf_CopyAllItems` | mfplat.dll | implemented | `runtime/src/mfattributes.rt` | no page of its own | – | Waits | Waits |
| `MastMf_DeleteAllItems` | mfplat.dll | implemented | `runtime/src/mfattributes.rt` | no page of its own | – | Waits | Waits |
| `MastMf_DeleteItem` | mfplat.dll | implemented | `runtime/src/mfattributes.rt` | no page of its own | – | Waits | Waits |
| `MastMf_Deliver` | mfplat.dll | implemented | `runtime/src/mfobjects.rt` | no page of its own | – | Waits | Waits |
| `MastMf_GetAllocatedBlob` | mfplat.dll | implemented | `runtime/src/mfattributes.rt` | no page of its own | – | Waits | Waits |
| `MastMf_GetAllocatedString` | mfplat.dll | implemented | `runtime/src/mfattributes.rt` | no page of its own | – | Waits | Waits |
| `MastMf_GetBlob` | mfplat.dll | implemented | `runtime/src/mfattributes.rt` | no page of its own | – | Waits | Waits |
| `MastMf_GetBlobSize` | mfplat.dll | implemented | `runtime/src/mfattributes.rt` | no page of its own | – | Waits | Waits |
| `MastMf_GetCount` | mfplat.dll | implemented | `runtime/src/mfattributes.rt` | no page of its own | – | Waits | Waits |
| `MastMf_GetDouble` | mfplat.dll | implemented | `runtime/src/mfattributes.rt` | no page of its own | – | Waits | Waits |
| `MastMf_GetGUID` | mfplat.dll | implemented | `runtime/src/mfattributes.rt` | no page of its own | – | Waits | Waits |
| `MastMf_GetItem` | mfplat.dll | implemented | `runtime/src/mfattributes.rt` | no page of its own | – | Waits | Waits |
| `MastMf_GetItemByIndex` | mfplat.dll | implemented | `runtime/src/mfattributes.rt` | no page of its own | – | Waits | Waits |
| `MastMf_GetItemType` | mfplat.dll | implemented | `runtime/src/mfattributes.rt` | no page of its own | – | Waits | Waits |
| `MastMf_GetString` | mfplat.dll | implemented | `runtime/src/mfattributes.rt` | no page of its own | – | Waits | Waits |
| `MastMf_GetStringLength` | mfplat.dll | implemented | `runtime/src/mfattributes.rt` | no page of its own | – | Waits | Waits |
| `MastMf_GetUINT32` | mfplat.dll | implemented | `runtime/src/mfattributes.rt` | no page of its own | – | Waits | Waits |
| `MastMf_GetUINT64` | mfplat.dll | implemented | `runtime/src/mfattributes.rt` | no page of its own | – | Waits | Waits |
| `MastMf_GetUnknown` | mfplat.dll | implemented | `runtime/src/mfattributes.rt` | no page of its own | – | Waits | Waits |
| `MastMf_LockStore` | mfplat.dll | partial | `runtime/src/mfattributes.rt` | no page of its own | – | Waits | Waits |
| `MastMf_SetBlob` | mfplat.dll | implemented | `runtime/src/mfattributes.rt` | no page of its own | – | Waits | Waits |
| `MastMf_SetDouble` | mfplat.dll | implemented | `runtime/src/mfattributes.rt` | no page of its own | – | Waits | Waits |
| `MastMf_SetGUID` | mfplat.dll | implemented | `runtime/src/mfattributes.rt` | no page of its own | – | Waits | Waits |
| `MastMf_SetItem` | mfplat.dll | implemented | `runtime/src/mfattributes.rt` | no page of its own | – | Waits | Waits |
| `MastMf_SetString` | mfplat.dll | implemented | `runtime/src/mfattributes.rt` | no page of its own | – | Waits | Waits |
| `MastMf_SetUINT32` | mfplat.dll | implemented | `runtime/src/mfattributes.rt` | no page of its own | – | Waits | Waits |
| `MastMf_SetUINT64` | mfplat.dll | implemented | `runtime/src/mfattributes.rt` | no page of its own | – | Waits | Waits |
| `MastMf_SetUnknown` | mfplat.dll | implemented | `runtime/src/mfattributes.rt` | no page of its own | – | Waits | Waits |
| `MastMf_UnlockStore` | mfplat.dll | implemented | `runtime/src/mfattributes.rt` | no page of its own | – | Waits | Waits |
| `MastMfBuffer_GetCurrentLength` | mfplat.dll | implemented | `runtime/src/mfobjects.rt` | no page of its own | – | Waits | Waits |
| `MastMfBuffer_GetMaxLength` | mfplat.dll | implemented | `runtime/src/mfobjects.rt` | no page of its own | – | Waits | Waits |
| `MastMfBuffer_Lock` | mfplat.dll | implemented | `runtime/src/mfobjects.rt` | no page of its own | – | Waits | Waits |
| `MastMfBuffer_SetCurrentLength` | mfplat.dll | implemented | `runtime/src/mfobjects.rt` | no page of its own | – | Waits | Waits |
| `MastMfBuffer_Unlock` | mfplat.dll | implemented | `runtime/src/mfobjects.rt` | no page of its own | – | Waits | Waits |
| `MastMfDevice_CloseDeviceHandle` | mfplat.dll | implemented | `runtime/src/mfdevice.rt` | no page of its own | – | Waits | Waits |
| `MastMfDevice_GetVideoService` | mfplat.dll | implemented | `runtime/src/mfdevice.rt` | no page of its own | – | Waits | Waits |
| `MastMfDevice_LockDevice` | mfplat.dll | implemented | `runtime/src/mfdevice.rt` | no page of its own | – | Waits | Waits |
| `MastMfDevice_OpenDeviceHandle` | mfplat.dll | implemented | `runtime/src/mfdevice.rt` | no page of its own | – | Waits | Waits |
| `MastMfDevice_ResetDevice` | mfplat.dll | implemented | `runtime/src/mfdevice.rt` | no page of its own | – | Waits | Waits |
| `MastMfDevice_TestDevice` | mfplat.dll | implemented | `runtime/src/mfdevice.rt` | no page of its own | – | Waits | Waits |
| `MastMfDevice_UnlockDevice` | mfplat.dll | implemented | `runtime/src/mfdevice.rt` | no page of its own | – | Waits | Waits |
| `MastMfEvent_GetExtendedType` | mfplat.dll | implemented | `runtime/src/mfobjects.rt` | no page of its own | – | Waits | Waits |
| `MastMfEvent_GetStatus` | mfplat.dll | implemented | `runtime/src/mfobjects.rt` | no page of its own | – | Waits | Waits |
| `MastMfEvent_GetType` | mfplat.dll | implemented | `runtime/src/mfobjects.rt` | no page of its own | – | Waits | Waits |
| `MastMfEvent_GetValue` | mfplat.dll | implemented | `runtime/src/mfobjects.rt` | no page of its own | – | Waits | Waits |
| `MastMfPresentation_Clone` | mfplat.dll | implemented | `runtime/src/mfobjects.rt` | no page of its own | – | Waits | Waits |
| `MastMfPresentation_DeselectStream` | mfplat.dll | implemented | `runtime/src/mfobjects.rt` | no page of its own | – | Waits | Waits |
| `MastMfPresentation_GetStreamDescriptorByIndex` | mfplat.dll | implemented | `runtime/src/mfobjects.rt` | no page of its own | – | Waits | Waits |
| `MastMfPresentation_GetStreamDescriptorCount` | mfplat.dll | implemented | `runtime/src/mfobjects.rt` | no page of its own | – | Waits | Waits |
| `MastMfPresentation_SelectStream` | mfplat.dll | implemented | `runtime/src/mfobjects.rt` | no page of its own | – | Waits | Waits |
| `MastMfQueue_BeginGetEvent` | mfplat.dll | implemented | `runtime/src/mfobjects.rt` | no page of its own | – | Waits | Waits |
| `MastMfQueue_EndGetEvent` | mfplat.dll | implemented | `runtime/src/mfobjects.rt` | no page of its own | – | Waits | Waits |
| `MastMfQueue_GetEvent` | mfplat.dll | implemented | `runtime/src/mfobjects.rt` | no page of its own | – | Waits | Waits |
| `MastMfQueue_QueueEvent` | mfplat.dll | implemented | `runtime/src/mfobjects.rt` | no page of its own | – | Waits | Waits |
| `MastMfQueue_QueueEventParamUnk` | mfplat.dll | implemented | `runtime/src/mfobjects.rt` | no page of its own | – | Waits | Waits |
| `MastMfQueue_QueueEventParamVar` | mfplat.dll | implemented | `runtime/src/mfobjects.rt` | no page of its own | – | Waits | Waits |
| `MastMfQueue_Shutdown` | mfplat.dll | implemented | `runtime/src/mfobjects.rt` | no page of its own | – | Waits | Waits |
| `MastMfResult_GetObject` | mfplat.dll | implemented | `runtime/src/mfobjects.rt` | no page of its own | – | Waits | Waits |
| `MastMfResult_GetState` | mfplat.dll | implemented | `runtime/src/mfobjects.rt` | no page of its own | – | Waits | Waits |
| `MastMfResult_GetStateNoAddRef` | mfplat.dll | implemented | `runtime/src/mfobjects.rt` | no page of its own | – | Waits | Waits |
| `MastMfResult_GetStatus` | mfplat.dll | implemented | `runtime/src/mfobjects.rt` | no page of its own | – | Waits | Waits |
| `MastMfResult_SetStatus` | mfplat.dll | implemented | `runtime/src/mfobjects.rt` | no page of its own | – | Waits | Waits |
| `MastMfSample_AddBuffer` | mfplat.dll | implemented | `runtime/src/mfobjects.rt` | no page of its own | – | Waits | Waits |
| `MastMfSample_ConvertToContiguousBuffer` | mfplat.dll | implemented | `runtime/src/mfobjects.rt` | no page of its own | – | Waits | Waits |
| `MastMfSample_CopyToBuffer` | mfplat.dll | implemented | `runtime/src/mfobjects.rt` | no page of its own | – | Waits | Waits |
| `MastMfSample_GetBufferByIndex` | mfplat.dll | implemented | `runtime/src/mfobjects.rt` | no page of its own | – | Waits | Waits |
| `MastMfSample_GetBufferCount` | mfplat.dll | implemented | `runtime/src/mfobjects.rt` | no page of its own | – | Waits | Waits |
| `MastMfSample_GetSampleDuration` | mfplat.dll | implemented | `runtime/src/mfobjects.rt` | no page of its own | – | Waits | Waits |
| `MastMfSample_GetSampleFlags` | mfplat.dll | implemented | `runtime/src/mfobjects.rt` | no page of its own | – | Waits | Waits |
| `MastMfSample_GetSampleTime` | mfplat.dll | implemented | `runtime/src/mfobjects.rt` | no page of its own | – | Waits | Waits |
| `MastMfSample_GetTotalLength` | mfplat.dll | implemented | `runtime/src/mfobjects.rt` | no page of its own | – | Waits | Waits |
| `MastMfSample_RemoveAllBuffers` | mfplat.dll | implemented | `runtime/src/mfobjects.rt` | no page of its own | – | Waits | Waits |
| `MastMfSample_RemoveBufferByIndex` | mfplat.dll | implemented | `runtime/src/mfobjects.rt` | no page of its own | – | Waits | Waits |
| `MastMfSample_SetSampleDuration` | mfplat.dll | implemented | `runtime/src/mfobjects.rt` | no page of its own | – | Waits | Waits |
| `MastMfSample_SetSampleFlags` | mfplat.dll | implemented | `runtime/src/mfobjects.rt` | no page of its own | – | Waits | Waits |
| `MastMfSample_SetSampleTime` | mfplat.dll | implemented | `runtime/src/mfobjects.rt` | no page of its own | – | Waits | Waits |
| `MastMfStream_GetMediaTypeHandler` | mfplat.dll | implemented | `runtime/src/mfobjects.rt` | no page of its own | – | Waits | Waits |
| `MastMfStream_GetStreamIdentifier` | mfplat.dll | implemented | `runtime/src/mfobjects.rt` | no page of its own | – | Waits | Waits |
| `MastMfSurface_ContiguousCopyFrom` | mfplat.dll | partial | `runtime/src/mfdevice.rt` | no page of its own | – | Waits | Waits |
| `MastMfSurface_ContiguousCopyTo` | mfplat.dll | partial | `runtime/src/mfdevice.rt` | no page of its own | – | Waits | Waits |
| `MastMfSurface_Copy2DTo` | mfplat.dll | partial | `runtime/src/mfdevice.rt` | no page of its own | – | Waits | Waits |
| `MastMfSurface_GetContiguousLength` | mfplat.dll | partial | `runtime/src/mfdevice.rt` | no page of its own | – | Waits | Waits |
| `MastMfSurface_GetCurrentLength` | mfplat.dll | implemented | `runtime/src/mfdevice.rt` | no page of its own | – | Waits | Waits |
| `MastMfSurface_GetMaxLength` | mfplat.dll | partial | `runtime/src/mfdevice.rt` | no page of its own | – | Waits | Waits |
| `MastMfSurface_GetResource` | mfplat.dll | implemented | `runtime/src/mfdevice.rt` | no page of its own | – | Waits | Waits |
| `MastMfSurface_GetScanline0AndPitch` | mfplat.dll | partial | `runtime/src/mfdevice.rt` | no page of its own | – | Waits | Waits |
| `MastMfSurface_GetSubresourceIndex` | mfplat.dll | implemented | `runtime/src/mfdevice.rt` | no page of its own | – | Waits | Waits |
| `MastMfSurface_GetUnknown` | mfplat.dll | implemented | `runtime/src/mfdevice.rt` | no page of its own | – | Waits | Waits |
| `MastMfSurface_IsContiguousFormat` | mfplat.dll | implemented | `runtime/src/mfdevice.rt` | no page of its own | – | Waits | Waits |
| `MastMfSurface_Lock` | mfplat.dll | partial | `runtime/src/mfdevice.rt` | no page of its own | – | Waits | Waits |
| `MastMfSurface_Lock2D` | mfplat.dll | partial | `runtime/src/mfdevice.rt` | no page of its own | – | Waits | Waits |
| `MastMfSurface_Lock2DSize` | mfplat.dll | partial | `runtime/src/mfdevice.rt` | no page of its own | – | Waits | Waits |
| `MastMfSurface_SetCurrentLength` | mfplat.dll | implemented | `runtime/src/mfdevice.rt` | no page of its own | – | Waits | Waits |
| `MastMfSurface_SetUnknown` | mfplat.dll | implemented | `runtime/src/mfdevice.rt` | no page of its own | – | Waits | Waits |
| `MastMfSurface_Unlock` | mfplat.dll | partial | `runtime/src/mfdevice.rt` | no page of its own | – | Waits | Waits |
| `MastMfSurface_Unlock2D` | mfplat.dll | partial | `runtime/src/mfdevice.rt` | no page of its own | – | Waits | Waits |
| `MastMfType_FreeRepresentation` | mfplat.dll | implemented | `runtime/src/mfattributes.rt` | no page of its own | – | Waits | Waits |
| `MastMfType_GetMajorType` | mfplat.dll | implemented | `runtime/src/mfattributes.rt` | no page of its own | – | Waits | Waits |
| `MastMfType_GetRepresentation` | mfplat.dll | partial | `runtime/src/mfattributes.rt` | no page of its own | – | Waits | Waits |
| `MastMfType_IsCompressedFormat` | mfplat.dll | implemented | `runtime/src/mfattributes.rt` | no page of its own | – | Waits | Waits |
| `MastMfType_IsEqual` | mfplat.dll | implemented | `runtime/src/mfattributes.rt` | no page of its own | – | Waits | Waits |
| `MastMfTypes_GetCurrentMediaType` | mfplat.dll | implemented | `runtime/src/mfobjects.rt` | no page of its own | – | Waits | Waits |
| `MastMfTypes_GetMajorType` | mfplat.dll | implemented | `runtime/src/mfobjects.rt` | no page of its own | – | Waits | Waits |
| `MastMfTypes_GetMediaTypeByIndex` | mfplat.dll | implemented | `runtime/src/mfobjects.rt` | no page of its own | – | Waits | Waits |
| `MastMfTypes_GetMediaTypeCount` | mfplat.dll | implemented | `runtime/src/mfobjects.rt` | no page of its own | – | Waits | Waits |
| `MastMfTypes_IsMediaTypeSupported` | mfplat.dll | implemented | `runtime/src/mfobjects.rt` | no page of its own | – | Waits | Waits |
| `MastMfTypes_SetCurrentMediaType` | mfplat.dll | implemented | `runtime/src/mfobjects.rt` | no page of its own | – | Waits | Waits |
| `MastMoniker_BindToObject` | ole32.dll | implemented | `runtime/src/moniker.rt` | no page of its own | – | Waits | Waits |
| `MastMoniker_BindToStorage` | ole32.dll | implemented | `runtime/src/moniker.rt` | no page of its own | – | Waits | Waits |
| `MastMoniker_CommonPrefixWith` | ole32.dll | implemented | `runtime/src/moniker.rt` | no page of its own | – | Waits | Waits |
| `MastMoniker_ComposeWith` | ole32.dll | implemented | `runtime/src/moniker.rt` | no page of its own | – | Waits | Waits |
| `MastMoniker_Enum` | ole32.dll | implemented | `runtime/src/moniker.rt` | no page of its own | – | Waits | Waits |
| `MastMoniker_GetClassID` | ole32.dll | implemented | `runtime/src/moniker.rt` | no page of its own | – | Waits | Waits |
| `MastMoniker_GetDisplayName` | ole32.dll | implemented | `runtime/src/moniker.rt` | no page of its own | – | Waits | Waits |
| `MastMoniker_GetSizeMax` | ole32.dll | implemented | `runtime/src/moniker.rt` | no page of its own | – | Waits | Waits |
| `MastMoniker_GetTimeOfLastChange` | ole32.dll | implemented | `runtime/src/moniker.rt` | no page of its own | – | Waits | Waits |
| `MastMoniker_Hash` | ole32.dll | implemented | `runtime/src/moniker.rt` | no page of its own | – | Waits | Waits |
| `MastMoniker_Inverse` | ole32.dll | implemented | `runtime/src/moniker.rt` | no page of its own | – | Waits | Waits |
| `MastMoniker_IsDirty` | ole32.dll | implemented | `runtime/src/moniker.rt` | no page of its own | – | Waits | Waits |
| `MastMoniker_IsEqual` | ole32.dll | implemented | `runtime/src/moniker.rt` | no page of its own | – | Waits | Waits |
| `MastMoniker_IsRunning` | ole32.dll | implemented | `runtime/src/moniker.rt` | no page of its own | – | Waits | Waits |
| `MastMoniker_IsSystemMoniker` | ole32.dll | implemented | `runtime/src/moniker.rt` | no page of its own | – | Waits | Waits |
| `MastMoniker_Load` | ole32.dll | implemented | `runtime/src/moniker.rt` | no page of its own | – | Waits | Waits |
| `MastMoniker_ParseDisplayName` | ole32.dll | implemented | `runtime/src/moniker.rt` | no page of its own | – | Waits | Waits |
| `MastMoniker_Reduce` | ole32.dll | partial | `runtime/src/moniker.rt` | no page of its own | – | Waits | Waits |
| `MastMoniker_RelativePathTo` | ole32.dll | implemented | `runtime/src/moniker.rt` | no page of its own | – | Waits | Waits |
| `MastMoniker_Save` | ole32.dll | implemented | `runtime/src/moniker.rt` | no page of its own | – | Waits | Waits |
| `MastMonikerRot_GetComparisonData` | ole32.dll | implemented | `runtime/src/moniker.rt` | no page of its own | – | Waits | Waits |
| `MastMonthCalProc` | comctl32.dll | implemented | `runtime/src/common.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/commctrl/nf-commctrl-mastmonthcalproc) | – | Waits | Waits |
| `MastMsiDialogProc` | msi.dll | implemented | `runtime/src/msi_ui.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/msi/nf-msi-mastmsidialogproc) | – | Waits | Waits |
| `MastNativeFontProc` | comctl32.dll | implemented | `runtime/src/common.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/commctrl/nf-commctrl-mastnativefontproc) | – | Waits | Waits |
| `MastNet_ClearSimulatedProfileInfo` | netprofm.dll | implemented | `runtime/src/netlist.rt` | no page of its own | – | Waits | Waits |
| `MastNet_CreateInstance` | netprofm.dll | implemented | `runtime/src/netlist.rt` | no page of its own | – | Waits | Waits |
| `MastNet_EnumConnectionPoints` | netprofm.dll | implemented | `runtime/src/netlist.rt` | no page of its own | – | Waits | Waits |
| `MastNet_FindConnectionPoint` | netprofm.dll | implemented | `runtime/src/netlist.rt` | no page of its own | – | Waits | Waits |
| `MastNet_get_IsConnected` | netprofm.dll | implemented | `runtime/src/netlist.rt` | no page of its own | – | Waits | Waits |
| `MastNet_GetAdapterId` | netprofm.dll | implemented | `runtime/src/netlist.rt` | no page of its own | – | Waits | Waits |
| `MastNet_GetCategory` | netprofm.dll | implemented | `runtime/src/netlist.rt` | no page of its own | – | Waits | Waits |
| `MastNet_GetConnectionId` | netprofm.dll | implemented | `runtime/src/netlist.rt` | no page of its own | – | Waits | Waits |
| `MastNet_GetConnectivity` | netprofm.dll | implemented | `runtime/src/netlist.rt` | no page of its own | – | Waits | Waits |
| `MastNet_GetCost` | netprofm.dll | implemented | `runtime/src/netlist.rt` | no page of its own | – | Waits | Waits |
| `MastNet_GetDataPlanStatus` | netprofm.dll | implemented | `runtime/src/netlist.rt` | no page of its own | – | Waits | Waits |
| `MastNet_GetDomainType` | netprofm.dll | implemented | `runtime/src/netlist.rt` | no page of its own | – | Waits | Waits |
| `MastNet_GetName` | netprofm.dll | implemented | `runtime/src/netlist.rt` | no page of its own | – | Waits | Waits |
| `MastNet_GetNetwork` | netprofm.dll | implemented | `runtime/src/netlist.rt` | no page of its own | – | Waits | Waits |
| `MastNet_GetNetworkConnection` | netprofm.dll | implemented | `runtime/src/netlist.rt` | no page of its own | – | Waits | Waits |
| `MastNet_GetNetworkConnections` | netprofm.dll | implemented | `runtime/src/netlist.rt` | no page of its own | – | Waits | Waits |
| `MastNet_GetNetworkId` | netprofm.dll | implemented | `runtime/src/netlist.rt` | no page of its own | – | Waits | Waits |
| `MastNet_GetNetworks` | netprofm.dll | implemented | `runtime/src/netlist.rt` | no page of its own | – | Waits | Waits |
| `MastNet_GetOwnNetwork` | netprofm.dll | implemented | `runtime/src/netlist.rt` | no page of its own | – | Waits | Waits |
| `MastNet_GetTimeCreatedAndConnected` | netprofm.dll | partial | `runtime/src/netlist.rt` | no page of its own | – | Waits | Waits |
| `MastNet_LockServer` | netprofm.dll | implemented | `runtime/src/netlist.rt` | no page of its own | – | Waits | Waits |
| `MastNet_Refuse` | netprofm.dll | partial | `runtime/src/netlist.rt` | no page of its own | – | Waits | Waits |
| `MastNet_SetDestinationAddresses` | netprofm.dll | partial | `runtime/src/netlist.rt` | no page of its own | – | Waits | Waits |
| `MastNet_SetSimulatedProfileInfo` | netprofm.dll | partial | `runtime/src/netlist.rt` | no page of its own | – | Waits | Waits |
| `MastNetLink_GetCost` | netprofm.dll | implemented | `runtime/src/netlist.rt` | no page of its own | – | Waits | Waits |
| `MastNetLink_GetDataPlanStatus` | netprofm.dll | implemented | `runtime/src/netlist.rt` | no page of its own | – | Waits | Waits |
| `MastNetList_Clone` | netprofm.dll | implemented | `runtime/src/netlist.rt` | no page of its own | – | Waits | Waits |
| `MastNetList_get__NewEnum` | netprofm.dll | partial | `runtime/src/netlist.rt` | no page of its own | – | Waits | Waits |
| `MastNetList_Next` | netprofm.dll | implemented | `runtime/src/netlist.rt` | no page of its own | – | Waits | Waits |
| `MastNetList_Reset` | netprofm.dll | implemented | `runtime/src/netlist.rt` | no page of its own | – | Waits | Waits |
| `MastNetList_Skip` | netprofm.dll | implemented | `runtime/src/netlist.rt` | no page of its own | – | Waits | Waits |
| `MastNetPoint_Advise` | netprofm.dll | partial | `runtime/src/netlist.rt` | no page of its own | – | Waits | Waits |
| `MastNetPoint_EnumConnections` | netprofm.dll | implemented | `runtime/src/netlist.rt` | no page of its own | – | Waits | Waits |
| `MastNetPoint_GetConnectionInterface` | netprofm.dll | implemented | `runtime/src/netlist.rt` | no page of its own | – | Waits | Waits |
| `MastNetPoint_GetConnectionPointContainer` | netprofm.dll | implemented | `runtime/src/netlist.rt` | no page of its own | – | Waits | Waits |
| `MastNetPoint_Unadvise` | netprofm.dll | implemented | `runtime/src/netlist.rt` | no page of its own | – | Waits | Waits |
| `MastNotifyNews` | iphlpapi.dll | implemented | `runtime/src/netwatch.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/netioapi/nf-netioapi-mastnotifynews) | – | Waits | Waits |
| `MastNotifyStart` | iphlpapi.dll | implemented | `runtime/src/iphlpapi.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/netioapi/nf-netioapi-mastnotifystart) | – | Waits | Waits |
| `MastObject_AddRef` | ole32.dll, d3dcompiler_47.dll, dxva2.dll, hnetcfg.dll, inseng.dll, mfplat.dll, mscoree.dll, msxml3.dll, netprofm.dll, oleacc.dll, oleaut32.dll, propsys.dll, riched20.dll, rpcrt4.dll, uiautomationcore.dll, wintypes.dll | implemented | `runtime/src/comobj.rt` | no page of its own | – | Waits | Waits |
| `MastObject_QueryInterface` | ole32.dll, d3dcompiler_47.dll, dxva2.dll, hnetcfg.dll, inseng.dll, mfplat.dll, mscoree.dll, msxml3.dll, netprofm.dll, oleacc.dll, oleaut32.dll, propsys.dll, riched20.dll, rpcrt4.dll, uiautomationcore.dll, wintypes.dll | implemented | `runtime/src/comobj.rt` | no page of its own | – | Waits | Waits |
| `MastObject_Release` | ole32.dll, d3dcompiler_47.dll, dxva2.dll, hnetcfg.dll, inseng.dll, mfplat.dll, mscoree.dll, msxml3.dll, netprofm.dll, oleacc.dll, oleaut32.dll, propsys.dll, riched20.dll, rpcrt4.dll, uiautomationcore.dll, wintypes.dll | implemented | `runtime/src/comobj.rt` | no page of its own | – | Waits | Waits |
| `MastOldHost_Close` | mscoree.dll | implemented | `runtime/src/clr.rt` | no page of its own | – | Waits | Waits |
| `MastOldHost_Count` | mscoree.dll | implemented | `runtime/src/clr.rt` | no page of its own | – | Waits | Waits |
| `MastOldHost_CreateDomain` | mscoree.dll | implemented | `runtime/src/clr.rt` | no page of its own | – | Waits | Waits |
| `MastOldHost_CreateDomainEx` | mscoree.dll | partial | `runtime/src/clr.rt` | no page of its own | – | Waits | Waits |
| `MastOldHost_CreateDomainSetup` | mscoree.dll | implemented | `runtime/src/clr.rt` | no page of its own | – | Waits | Waits |
| `MastOldHost_CreateEvidence` | mscoree.dll | implemented | `runtime/src/clr.rt` | no page of its own | – | Waits | Waits |
| `MastOldHost_GetDefaultDomain` | mscoree.dll | implemented | `runtime/src/clr.rt` | no page of its own | – | Waits | Waits |
| `MastOldHost_MapFile` | mscoree.dll | partial | `runtime/src/clr.rt` | no page of its own | – | Waits | Waits |
| `MastOldHost_NextDomain` | mscoree.dll | implemented | `runtime/src/clr.rt` | no page of its own | – | Waits | Waits |
| `MastOldHost_Refuse` | mscoree.dll | partial | `runtime/src/clr.rt` | no page of its own | – | Waits | Waits |
| `MastOldHost_Thread` | mscoree.dll | implemented | `runtime/src/clr.rt` | no page of its own | – | Waits | Waits |
| `MastPagerProc` | comctl32.dll | partial | `runtime/src/common.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/commctrl/nf-commctrl-mastpagerproc) | – | Waits | Waits |
| `MastPicture_get_Attributes` | oleaut32.dll | implemented | `runtime/src/picture.rt` | no page of its own | – | Waits | Waits |
| `MastPicture_get_CurDC` | oleaut32.dll | implemented | `runtime/src/picture.rt` | no page of its own | – | Waits | Waits |
| `MastPicture_get_Handle` | oleaut32.dll | implemented | `runtime/src/picture.rt` | no page of its own | – | Waits | Waits |
| `MastPicture_get_Height` | oleaut32.dll | implemented | `runtime/src/picture.rt` | no page of its own | – | Waits | Waits |
| `MastPicture_get_hPal` | oleaut32.dll | implemented | `runtime/src/picture.rt` | no page of its own | – | Waits | Waits |
| `MastPicture_get_KeepOriginalFormat` | oleaut32.dll | implemented | `runtime/src/picture.rt` | no page of its own | – | Waits | Waits |
| `MastPicture_get_Type` | oleaut32.dll | implemented | `runtime/src/picture.rt` | no page of its own | – | Waits | Waits |
| `MastPicture_get_Width` | oleaut32.dll | implemented | `runtime/src/picture.rt` | no page of its own | – | Waits | Waits |
| `MastPicture_PictureChanged` | oleaut32.dll | implemented | `runtime/src/picture.rt` | no page of its own | – | Waits | Waits |
| `MastPicture_put_KeepOriginalFormat` | oleaut32.dll | implemented | `runtime/src/picture.rt` | no page of its own | – | Waits | Waits |
| `MastPicture_Render` | oleaut32.dll | implemented | `runtime/src/picture.rt` | no page of its own | – | Waits | Waits |
| `MastPicture_SaveAsFile` | oleaut32.dll | partial | `runtime/src/picture.rt` | no page of its own | – | Waits | Waits |
| `MastPicture_SelectPicture` | oleaut32.dll | implemented | `runtime/src/picture.rt` | no page of its own | – | Waits | Waits |
| `MastPicture_set_hPal` | oleaut32.dll | implemented | `runtime/src/picture.rt` | no page of its own | – | Waits | Waits |
| `MastPictureDisp_GetIDsOfNames` | oleaut32.dll | implemented | `runtime/src/picture.rt` | no page of its own | – | Waits | Waits |
| `MastPictureDisp_Invoke` | oleaut32.dll | partial | `runtime/src/picture.rt` | no page of its own | – | Waits | Waits |
| `MastPictureStream_GetClassID` | oleaut32.dll | implemented | `runtime/src/picture.rt` | no page of its own | – | Waits | Waits |
| `MastPictureStream_GetSizeMax` | oleaut32.dll | implemented | `runtime/src/picture.rt` | no page of its own | – | Waits | Waits |
| `MastPictureStream_IsDirty` | oleaut32.dll | implemented | `runtime/src/picture.rt` | no page of its own | – | Waits | Waits |
| `MastPictureStream_Load` | oleaut32.dll | implemented | `runtime/src/picture.rt` | no page of its own | – | Waits | Waits |
| `MastPictureStream_Save` | oleaut32.dll | partial | `runtime/src/picture.rt` | no page of its own | – | Waits | Waits |
| `MastPolicy_GetRequestedRuntime` | mscoree.dll | implemented | `runtime/src/clr.rt` | no page of its own | – | Waits | Waits |
| `MastProgressProc` | comctl32.dll | implemented | `runtime/src/common.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/commctrl/nf-commctrl-mastprogressproc) | – | Waits | Waits |
| `MastPropSheetProc` | comctl32.dll | implemented | `runtime/src/propsheet.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/prsht/nf-prsht-mastpropsheetproc) | – | Waits | Waits |
| `MastPsFactory_CreateProxy` | rpcrt4.dll | implemented | `runtime/src/proxy.rt` | no page of its own | – | Waits | Waits |
| `MastPsFactory_CreateStub` | rpcrt4.dll | implemented | `runtime/src/proxy.rt` | no page of its own | – | Waits | Waits |
| `MastRebarProc` | comctl32.dll | partial | `runtime/src/common.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/commctrl/nf-commctrl-mastrebarproc) | – | Waits | Waits |
| `MastRecord_GetField` | oleaut32.dll | partial | `runtime/src/recordinfo.rt` | no page of its own | – | Waits | Waits |
| `MastRecord_GetFieldNames` | oleaut32.dll | implemented | `runtime/src/recordinfo.rt` | no page of its own | – | Waits | Waits |
| `MastRecord_GetFieldNoCopy` | oleaut32.dll | partial | `runtime/src/recordinfo.rt` | no page of its own | – | Waits | Waits |
| `MastRecord_GetGuid` | oleaut32.dll | implemented | `runtime/src/recordinfo.rt` | no page of its own | – | Waits | Waits |
| `MastRecord_GetName` | oleaut32.dll | implemented | `runtime/src/recordinfo.rt` | no page of its own | – | Waits | Waits |
| `MastRecord_GetSize` | oleaut32.dll | implemented | `runtime/src/recordinfo.rt` | no page of its own | – | Waits | Waits |
| `MastRecord_GetTypeInfo` | oleaut32.dll | implemented | `runtime/src/recordinfo.rt` | no page of its own | – | Waits | Waits |
| `MastRecord_IsMatchingType` | oleaut32.dll | implemented | `runtime/src/recordinfo.rt` | no page of its own | – | Waits | Waits |
| `MastRecord_PutField` | oleaut32.dll | partial | `runtime/src/recordinfo.rt` | no page of its own | – | Waits | Waits |
| `MastRecord_PutFieldNoCopy` | oleaut32.dll | partial | `runtime/src/recordinfo.rt` | no page of its own | – | Waits | Waits |
| `MastRecord_RecordClear` | oleaut32.dll | implemented | `runtime/src/recordinfo.rt` | no page of its own | – | Waits | Waits |
| `MastRecord_RecordCopy` | oleaut32.dll | implemented | `runtime/src/recordinfo.rt` | no page of its own | – | Waits | Waits |
| `MastRecord_RecordCreate` | oleaut32.dll | implemented | `runtime/src/recordinfo.rt` | no page of its own | – | Waits | Waits |
| `MastRecord_RecordCreateCopy` | oleaut32.dll | implemented | `runtime/src/recordinfo.rt` | no page of its own | – | Waits | Waits |
| `MastRecord_RecordDestroy` | oleaut32.dll | implemented | `runtime/src/recordinfo.rt` | no page of its own | – | Waits | Waits |
| `MastRecord_RecordInit` | oleaut32.dll | implemented | `runtime/src/recordinfo.rt` | no page of its own | – | Waits | Waits |
| `MastReflect_GetBitwiseInstructionCount` | d3dcompiler_47.dll | implemented | `runtime/src/d3dreflect.rt` | no page of its own | – | Waits | Waits |
| `MastReflect_GetConstantBufferByIndex` | d3dcompiler_47.dll | implemented | `runtime/src/d3dreflect.rt` | no page of its own | – | Waits | Waits |
| `MastReflect_GetConstantBufferByName` | d3dcompiler_47.dll | implemented | `runtime/src/d3dreflect.rt` | no page of its own | – | Waits | Waits |
| `MastReflect_GetConversionInstructionCount` | d3dcompiler_47.dll | implemented | `runtime/src/d3dreflect.rt` | no page of its own | – | Waits | Waits |
| `MastReflect_GetDesc` | d3dcompiler_47.dll | implemented | `runtime/src/d3dreflect.rt` | no page of its own | – | Waits | Waits |
| `MastReflect_GetGSInputPrimitive` | d3dcompiler_47.dll | implemented | `runtime/src/d3dreflect.rt` | no page of its own | – | Waits | Waits |
| `MastReflect_GetInputParameterDesc` | d3dcompiler_47.dll | implemented | `runtime/src/d3dreflect.rt` | no page of its own | – | Waits | Waits |
| `MastReflect_GetMinFeatureLevel` | d3dcompiler_47.dll | implemented | `runtime/src/d3dreflect.rt` | no page of its own | – | Waits | Waits |
| `MastReflect_GetMovcInstructionCount` | d3dcompiler_47.dll | implemented | `runtime/src/d3dreflect.rt` | no page of its own | – | Waits | Waits |
| `MastReflect_GetMovInstructionCount` | d3dcompiler_47.dll | implemented | `runtime/src/d3dreflect.rt` | no page of its own | – | Waits | Waits |
| `MastReflect_GetNumInterfaceSlots` | d3dcompiler_47.dll | implemented | `runtime/src/d3dreflect.rt` | no page of its own | – | Waits | Waits |
| `MastReflect_GetOutputParameterDesc` | d3dcompiler_47.dll | implemented | `runtime/src/d3dreflect.rt` | no page of its own | – | Waits | Waits |
| `MastReflect_GetPatchConstantParameterDesc` | d3dcompiler_47.dll | implemented | `runtime/src/d3dreflect.rt` | no page of its own | – | Waits | Waits |
| `MastReflect_GetRequiresFlags` | d3dcompiler_47.dll | implemented | `runtime/src/d3dreflect.rt` | no page of its own | – | Waits | Waits |
| `MastReflect_GetResourceBindingDesc` | d3dcompiler_47.dll | implemented | `runtime/src/d3dreflect.rt` | no page of its own | – | Waits | Waits |
| `MastReflect_GetResourceBindingDescByName` | d3dcompiler_47.dll | implemented | `runtime/src/d3dreflect.rt` | no page of its own | – | Waits | Waits |
| `MastReflect_GetThreadGroupSize` | d3dcompiler_47.dll | implemented | `runtime/src/d3dreflect.rt` | no page of its own | – | Waits | Waits |
| `MastReflect_GetVariableByName` | d3dcompiler_47.dll | implemented | `runtime/src/d3dreflect.rt` | no page of its own | – | Waits | Waits |
| `MastReflect_IsSampleFrequencyShader` | d3dcompiler_47.dll | implemented | `runtime/src/d3dreflect.rt` | no page of its own | – | Waits | Waits |
| `MastReflectBuffer_GetDesc` | d3dcompiler_47.dll | implemented | `runtime/src/d3dreflect.rt` | no page of its own | – | Waits | Waits |
| `MastReflectBuffer_GetVariableByIndex` | d3dcompiler_47.dll | implemented | `runtime/src/d3dreflect.rt` | no page of its own | – | Waits | Waits |
| `MastReflectBuffer_GetVariableByName` | d3dcompiler_47.dll | implemented | `runtime/src/d3dreflect.rt` | no page of its own | – | Waits | Waits |
| `MastReflectType_GetBaseClass` | d3dcompiler_47.dll | implemented | `runtime/src/d3dreflect.rt` | no page of its own | – | Waits | Waits |
| `MastReflectType_GetDesc` | d3dcompiler_47.dll | implemented | `runtime/src/d3dreflect.rt` | no page of its own | – | Waits | Waits |
| `MastReflectType_GetInterfaceByIndex` | d3dcompiler_47.dll | implemented | `runtime/src/d3dreflect.rt` | no page of its own | – | Waits | Waits |
| `MastReflectType_GetMemberTypeByIndex` | d3dcompiler_47.dll | implemented | `runtime/src/d3dreflect.rt` | no page of its own | – | Waits | Waits |
| `MastReflectType_GetMemberTypeByName` | d3dcompiler_47.dll | implemented | `runtime/src/d3dreflect.rt` | no page of its own | – | Waits | Waits |
| `MastReflectType_GetMemberTypeName` | d3dcompiler_47.dll | implemented | `runtime/src/d3dreflect.rt` | no page of its own | – | Waits | Waits |
| `MastReflectType_GetNumInterfaces` | d3dcompiler_47.dll | implemented | `runtime/src/d3dreflect.rt` | no page of its own | – | Waits | Waits |
| `MastReflectType_GetSubType` | d3dcompiler_47.dll | implemented | `runtime/src/d3dreflect.rt` | no page of its own | – | Waits | Waits |
| `MastReflectType_ImplementsInterface` | d3dcompiler_47.dll | implemented | `runtime/src/d3dreflect.rt` | no page of its own | – | Waits | Waits |
| `MastReflectType_IsEqual` | d3dcompiler_47.dll | implemented | `runtime/src/d3dreflect.rt` | no page of its own | – | Waits | Waits |
| `MastReflectType_IsOfType` | d3dcompiler_47.dll | implemented | `runtime/src/d3dreflect.rt` | no page of its own | – | Waits | Waits |
| `MastReflectVariable_GetBuffer` | d3dcompiler_47.dll | implemented | `runtime/src/d3dreflect.rt` | no page of its own | – | Waits | Waits |
| `MastReflectVariable_GetDesc` | d3dcompiler_47.dll | implemented | `runtime/src/d3dreflect.rt` | no page of its own | – | Waits | Waits |
| `MastReflectVariable_GetInterfaceSlot` | d3dcompiler_47.dll | implemented | `runtime/src/d3dreflect.rt` | no page of its own | – | Waits | Waits |
| `MastReflectVariable_GetType` | d3dcompiler_47.dll | implemented | `runtime/src/d3dreflect.rt` | no page of its own | – | Waits | Waits |
| `MastRich_Fine1` | riched20.dll | implemented | `runtime/src/richcom.rt` | no page of its own | – | Waits | Waits |
| `MastRich_Fine2` | riched20.dll | implemented | `runtime/src/richcom.rt` | no page of its own | – | Waits | Waits |
| `MastRich_Fine3` | riched20.dll | implemented | `runtime/src/richcom.rt` | no page of its own | – | Waits | Waits |
| `MastRich_GetClientSite` | riched20.dll | implemented | `runtime/src/richcom.rt` | no page of its own | – | Waits | Waits |
| `MastRich_GetContainer` | riched20.dll | implemented | `runtime/src/richcom.rt` | no page of its own | – | Waits | Waits |
| `MastRich_GetLinkCount` | riched20.dll | implemented | `runtime/src/richcom.rt` | no page of its own | – | Waits | Waits |
| `MastRich_GetObject` | riched20.dll | implemented | `runtime/src/richcom.rt` | no page of its own | – | Waits | Waits |
| `MastRich_GetObjectCount` | riched20.dll | implemented | `runtime/src/richcom.rt` | no page of its own | – | Waits | Waits |
| `MastRich_HandsOffStorage` | riched20.dll | implemented | `runtime/src/richcom.rt` | no page of its own | – | Waits | Waits |
| `MastRich_InsertObject` | riched20.dll | partial | `runtime/src/richcom.rt` | no page of its own | – | Waits | Waits |
| `MastRich_None2` | riched20.dll | partial | `runtime/src/richcom.rt` | no page of its own | – | Waits | Waits |
| `MastRich_Not1` | riched20.dll | partial | `runtime/src/richcom.rt` | no page of its own | – | Waits | Waits |
| `MastRich_Not2` | riched20.dll | partial | `runtime/src/richcom.rt` | no page of its own | – | Waits | Waits |
| `MastRich_Not3` | riched20.dll | partial | `runtime/src/richcom.rt` | no page of its own | – | Waits | Waits |
| `MastRich_Not4` | riched20.dll | partial | `runtime/src/richcom.rt` | no page of its own | – | Waits | Waits |
| `MastRich_SaveCompleted` | riched20.dll | implemented | `runtime/src/richcom.rt` | no page of its own | – | Waits | Waits |
| `MastRich_SetDvaspect` | riched20.dll | implemented | `runtime/src/richcom.rt` | no page of its own | – | Waits | Waits |
| `MastRich_SetLinkAvailable` | riched20.dll | implemented | `runtime/src/richcom.rt` | no page of its own | – | Waits | Waits |
| `MastRichEdit10Proc` | riched20.dll | implemented | `runtime/src/rich.rt` | no page of its own | – | Waits | Waits |
| `MastRichEdit20AProc` | riched20.dll | implemented | `runtime/src/rich.rt` | no page of its own | – | Waits | Waits |
| `MastRichEdit20WProc` | riched20.dll | implemented | `runtime/src/rich.rt` | no page of its own | – | Waits | Waits |
| `MastRichEdit50Proc` | msftedit.dll | implemented | `runtime/src/rich.rt` | no page of its own | – | Waits | Waits |
| `MastRpc_Listen` | rpcrt4.dll | implemented | `runtime/src/rpc.rt` | no page of its own | – | Waits | Waits |
| `MastRpc_Serve` | rpcrt4.dll | implemented | `runtime/src/rpc.rt` | no page of its own | – | Waits | Waits |
| `MastRt_10` | wintypes.dll | implemented | `runtime/src/winclasses.rt` | no page of its own | – | Waits | Waits |
| `MastRt_11` | wintypes.dll | implemented | `runtime/src/winclasses.rt` | no page of its own | – | Waits | Waits |
| `MastRt_12` | wintypes.dll | implemented | `runtime/src/winclasses.rt` | no page of its own | – | Waits | Waits |
| `MastRt_13` | wintypes.dll | implemented | `runtime/src/winclasses.rt` | no page of its own | – | Waits | Waits |
| `MastRt_14` | wintypes.dll | implemented | `runtime/src/winclasses.rt` | no page of its own | – | Waits | Waits |
| `MastRt_15` | wintypes.dll | implemented | `runtime/src/winclasses.rt` | no page of its own | – | Waits | Waits |
| `MastRt_16` | wintypes.dll | implemented | `runtime/src/winclasses.rt` | no page of its own | – | Waits | Waits |
| `MastRt_17` | wintypes.dll | implemented | `runtime/src/winclasses.rt` | no page of its own | – | Waits | Waits |
| `MastRt_18` | wintypes.dll | implemented | `runtime/src/winclasses.rt` | no page of its own | – | Waits | Waits |
| `MastRt_19` | wintypes.dll | implemented | `runtime/src/winclasses.rt` | no page of its own | – | Waits | Waits |
| `MastRt_20` | wintypes.dll | implemented | `runtime/src/winclasses.rt` | no page of its own | – | Waits | Waits |
| `MastRt_21` | wintypes.dll | implemented | `runtime/src/winclasses.rt` | no page of its own | – | Waits | Waits |
| `MastRt_22` | wintypes.dll | implemented | `runtime/src/winclasses.rt` | no page of its own | – | Waits | Waits |
| `MastRt_23` | wintypes.dll | implemented | `runtime/src/winclasses.rt` | no page of its own | – | Waits | Waits |
| `MastRt_24` | wintypes.dll | implemented | `runtime/src/winclasses.rt` | no page of its own | – | Waits | Waits |
| `MastRt_25` | wintypes.dll | implemented | `runtime/src/winclasses.rt` | no page of its own | – | Waits | Waits |
| `MastRt_26` | wintypes.dll | implemented | `runtime/src/winclasses.rt` | no page of its own | – | Waits | Waits |
| `MastRt_27` | wintypes.dll | implemented | `runtime/src/winclasses.rt` | no page of its own | – | Waits | Waits |
| `MastRt_28` | wintypes.dll | implemented | `runtime/src/winclasses.rt` | no page of its own | – | Waits | Waits |
| `MastRt_29` | wintypes.dll | implemented | `runtime/src/winclasses.rt` | no page of its own | – | Waits | Waits |
| `MastRt_3` | wintypes.dll | implemented | `runtime/src/winclasses.rt` | no page of its own | – | Waits | Waits |
| `MastRt_30` | wintypes.dll | implemented | `runtime/src/winclasses.rt` | no page of its own | – | Waits | Waits |
| `MastRt_31` | wintypes.dll | implemented | `runtime/src/winclasses.rt` | no page of its own | – | Waits | Waits |
| `MastRt_32` | wintypes.dll | implemented | `runtime/src/winclasses.rt` | no page of its own | – | Waits | Waits |
| `MastRt_33` | wintypes.dll | implemented | `runtime/src/winclasses.rt` | no page of its own | – | Waits | Waits |
| `MastRt_34` | wintypes.dll | implemented | `runtime/src/winclasses.rt` | no page of its own | – | Waits | Waits |
| `MastRt_35` | wintypes.dll | implemented | `runtime/src/winclasses.rt` | no page of its own | – | Waits | Waits |
| `MastRt_36` | wintypes.dll | implemented | `runtime/src/winclasses.rt` | no page of its own | – | Waits | Waits |
| `MastRt_37` | wintypes.dll | implemented | `runtime/src/winclasses.rt` | no page of its own | – | Waits | Waits |
| `MastRt_38` | wintypes.dll | implemented | `runtime/src/winclasses.rt` | no page of its own | – | Waits | Waits |
| `MastRt_39` | wintypes.dll | implemented | `runtime/src/winclasses.rt` | no page of its own | – | Waits | Waits |
| `MastRt_4` | wintypes.dll | implemented | `runtime/src/winclasses.rt` | no page of its own | – | Waits | Waits |
| `MastRt_40` | wintypes.dll | implemented | `runtime/src/winclasses.rt` | no page of its own | – | Waits | Waits |
| `MastRt_41` | wintypes.dll | implemented | `runtime/src/winclasses.rt` | no page of its own | – | Waits | Waits |
| `MastRt_42` | wintypes.dll | implemented | `runtime/src/winclasses.rt` | no page of its own | – | Waits | Waits |
| `MastRt_43` | wintypes.dll | implemented | `runtime/src/winclasses.rt` | no page of its own | – | Waits | Waits |
| `MastRt_44` | wintypes.dll | implemented | `runtime/src/winclasses.rt` | no page of its own | – | Waits | Waits |
| `MastRt_5` | wintypes.dll | implemented | `runtime/src/winclasses.rt` | no page of its own | – | Waits | Waits |
| `MastRt_6` | wintypes.dll | implemented | `runtime/src/winclasses.rt` | no page of its own | – | Waits | Waits |
| `MastRt_7` | wintypes.dll | implemented | `runtime/src/winclasses.rt` | no page of its own | – | Waits | Waits |
| `MastRt_8` | wintypes.dll | implemented | `runtime/src/winclasses.rt` | no page of its own | – | Waits | Waits |
| `MastRt_9` | wintypes.dll | implemented | `runtime/src/winclasses.rt` | no page of its own | – | Waits | Waits |
| `MastRtNetwork` | wintypes.dll | implemented | `runtime/src/winfacts.rt` | no page of its own | – | Waits | Waits |
| `MastRtPads` | wintypes.dll | implemented | `runtime/src/winpads.rt` | no page of its own | – | Waits | Waits |
| `MastRtQueue` | wintypes.dll | implemented | `runtime/src/winqueue.rt` | no page of its own | – | Waits | Waits |
| `MastRtQueueProc` | wintypes.dll | implemented | `runtime/src/winqueue.rt` | no page of its own | – | Waits | Waits |
| `MastRunning_EnumRunning` | ole32.dll | implemented | `runtime/src/moniker.rt` | no page of its own | – | Waits | Waits |
| `MastRunning_GetObject` | ole32.dll | implemented | `runtime/src/moniker.rt` | no page of its own | – | Waits | Waits |
| `MastRunning_GetTimeOfLastChange` | ole32.dll | implemented | `runtime/src/moniker.rt` | no page of its own | – | Waits | Waits |
| `MastRunning_IsRunning` | ole32.dll | implemented | `runtime/src/moniker.rt` | no page of its own | – | Waits | Waits |
| `MastRunning_NoteChangeTime` | ole32.dll | implemented | `runtime/src/moniker.rt` | no page of its own | – | Waits | Waits |
| `MastRunning_Register` | ole32.dll | implemented | `runtime/src/moniker.rt` | no page of its own | – | Waits | Waits |
| `MastRunning_Revoke` | ole32.dll | implemented | `runtime/src/moniker.rt` | no page of its own | – | Waits | Waits |
| `MastRuntime_BindAsLegacyV2Runtime` | mscoree.dll | implemented | `runtime/src/clr.rt` | no page of its own | – | Waits | Waits |
| `MastRuntime_GetDefaultStartupFlags` | mscoree.dll | implemented | `runtime/src/clr.rt` | no page of its own | – | Waits | Waits |
| `MastRuntime_GetInterface` | mscoree.dll | implemented | `runtime/src/clr.rt` | no page of its own | – | Waits | Waits |
| `MastRuntime_GetProcAddress` | mscoree.dll | implemented | `runtime/src/clr.rt` | no page of its own | – | Waits | Waits |
| `MastRuntime_GetRuntimeDirectory` | mscoree.dll | implemented | `runtime/src/clr.rt` | no page of its own | – | Waits | Waits |
| `MastRuntime_GetVersionString` | mscoree.dll | implemented | `runtime/src/clr.rt` | no page of its own | – | Waits | Waits |
| `MastRuntime_IsLoadable` | mscoree.dll | implemented | `runtime/src/clr.rt` | no page of its own | – | Waits | Waits |
| `MastRuntime_IsLoaded` | mscoree.dll | implemented | `runtime/src/clr.rt` | no page of its own | – | Waits | Waits |
| `MastRuntime_IsStarted` | mscoree.dll | implemented | `runtime/src/clr.rt` | no page of its own | – | Waits | Waits |
| `MastRuntime_LoadErrorString` | mscoree.dll | implemented | `runtime/src/clr.rt` | no page of its own | – | Waits | Waits |
| `MastRuntime_LoadLibrary` | mscoree.dll | implemented | `runtime/src/clr.rt` | no page of its own | – | Waits | Waits |
| `MastRuntime_SetDefaultStartupFlags` | mscoree.dll | implemented | `runtime/src/clr.rt` | no page of its own | – | Waits | Waits |
| `MastScrollBarProc` | user32.dll | implemented | `runtime/src/controls.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-mastscrollbarproc) | – | Waits | Waits |
| `MastSet_Commit` | ole32.dll | implemented | `runtime/src/propset.rt` | no page of its own | – | Waits | Waits |
| `MastSet_DeleteMultiple` | ole32.dll | implemented | `runtime/src/propset.rt` | no page of its own | – | Waits | Waits |
| `MastSet_DeletePropertyNames` | ole32.dll | implemented | `runtime/src/propset.rt` | no page of its own | – | Waits | Waits |
| `MastSet_Enum` | ole32.dll | implemented | `runtime/src/propset.rt` | no page of its own | – | Waits | Waits |
| `MastSet_ReadMultiple` | ole32.dll | implemented | `runtime/src/propset.rt` | no page of its own | – | Waits | Waits |
| `MastSet_ReadPropertyNames` | ole32.dll | implemented | `runtime/src/propset.rt` | no page of its own | – | Waits | Waits |
| `MastSet_Revert` | ole32.dll | implemented | `runtime/src/propset.rt` | no page of its own | – | Waits | Waits |
| `MastSet_SetClass` | ole32.dll | implemented | `runtime/src/propset.rt` | no page of its own | – | Waits | Waits |
| `MastSet_SetTimes` | ole32.dll | implemented | `runtime/src/propset.rt` | no page of its own | – | Waits | Waits |
| `MastSet_Stat` | ole32.dll | implemented | `runtime/src/propset.rt` | no page of its own | – | Waits | Waits |
| `MastSet_WriteMultiple` | ole32.dll | implemented | `runtime/src/propset.rt` | no page of its own | – | Waits | Waits |
| `MastSet_WritePropertyNames` | ole32.dll | implemented | `runtime/src/propset.rt` | no page of its own | – | Waits | Waits |
| `MastSets_Create` | ole32.dll | implemented | `runtime/src/propset.rt` | no page of its own | – | Waits | Waits |
| `MastSets_Delete` | ole32.dll | implemented | `runtime/src/propset.rt` | no page of its own | – | Waits | Waits |
| `MastSets_Enum` | ole32.dll | implemented | `runtime/src/propset.rt` | no page of its own | – | Waits | Waits |
| `MastSets_Open` | ole32.dll | implemented | `runtime/src/propset.rt` | no page of its own | – | Waits | Waits |
| `MastShellItem_AddRef` | shell32.dll | implemented | `runtime/src/com.rt` | no page of its own | – | Waits | Waits |
| `MastShellItem_BindToHandler` | shell32.dll | implemented | `runtime/src/com.rt` | no page of its own | – | Waits | Waits |
| `MastShellItem_Compare` | shell32.dll | implemented | `runtime/src/com.rt` | no page of its own | – | Waits | Waits |
| `MastShellItem_GetAttributes` | shell32.dll | implemented | `runtime/src/com.rt` | no page of its own | – | Waits | Waits |
| `MastShellItem_GetDisplayName` | shell32.dll | implemented | `runtime/src/com.rt` | no page of its own | – | Waits | Waits |
| `MastShellItem_GetParent` | shell32.dll | implemented | `runtime/src/com.rt` | no page of its own | – | Waits | Waits |
| `MastShellItem_QueryInterface` | shell32.dll | implemented | `runtime/src/com.rt` | no page of its own | – | Waits | Waits |
| `MastShellItem_Release` | shell32.dll | implemented | `runtime/src/com.rt` | no page of its own | – | Waits | Waits |
| `MastShellItems_AddRef` | shell32.dll | implemented | `runtime/src/com.rt` | no page of its own | – | Waits | Waits |
| `MastShellItems_BindToHandler` | shell32.dll | implemented | `runtime/src/com.rt` | no page of its own | – | Waits | Waits |
| `MastShellItems_EnumItems` | shell32.dll | implemented | `runtime/src/com.rt` | no page of its own | – | Waits | Waits |
| `MastShellItems_GetAttributes` | shell32.dll | implemented | `runtime/src/com.rt` | no page of its own | – | Waits | Waits |
| `MastShellItems_GetCount` | shell32.dll | implemented | `runtime/src/com.rt` | no page of its own | – | Waits | Waits |
| `MastShellItems_GetItemAt` | shell32.dll | implemented | `runtime/src/com.rt` | no page of its own | – | Waits | Waits |
| `MastShellItems_GetPropertyDescriptionList` | shell32.dll | implemented | `runtime/src/com.rt` | no page of its own | – | Waits | Waits |
| `MastShellItems_GetPropertyStore` | shell32.dll | implemented | `runtime/src/com.rt` | no page of its own | – | Waits | Waits |
| `MastShellItems_QueryInterface` | shell32.dll | implemented | `runtime/src/com.rt` | no page of its own | – | Waits | Waits |
| `MastShellItems_Release` | shell32.dll | implemented | `runtime/src/com.rt` | no page of its own | – | Waits | Waits |
| `MastStaticProc` | user32.dll | implemented | `runtime/src/controls.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-maststaticproc) | – | Waits | Waits |
| `MastStatusProc` | comctl32.dll | implemented | `runtime/src/common.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/commctrl/nf-commctrl-maststatusproc) | – | Waits | Waits |
| `MastStorage_Commit` | ole32.dll | implemented | `runtime/src/storage.rt` | no page of its own | – | Waits | Waits |
| `MastStorage_CopyTo` | ole32.dll | implemented | `runtime/src/storage.rt` | no page of its own | – | Waits | Waits |
| `MastStorage_CreateStorage` | ole32.dll | implemented | `runtime/src/storage.rt` | no page of its own | – | Waits | Waits |
| `MastStorage_CreateStream` | ole32.dll | implemented | `runtime/src/storage.rt` | no page of its own | – | Waits | Waits |
| `MastStorage_DestroyElement` | ole32.dll | implemented | `runtime/src/storage.rt` | no page of its own | – | Waits | Waits |
| `MastStorage_EnumElements` | ole32.dll | implemented | `runtime/src/storage.rt` | no page of its own | – | Waits | Waits |
| `MastStorage_MoveElementTo` | ole32.dll | implemented | `runtime/src/storage.rt` | no page of its own | – | Waits | Waits |
| `MastStorage_OpenStorage` | ole32.dll | implemented | `runtime/src/storage.rt` | no page of its own | – | Waits | Waits |
| `MastStorage_OpenStream` | ole32.dll | implemented | `runtime/src/storage.rt` | no page of its own | – | Waits | Waits |
| `MastStorage_RenameElement` | ole32.dll | implemented | `runtime/src/storage.rt` | no page of its own | – | Waits | Waits |
| `MastStorage_Revert` | ole32.dll | implemented | `runtime/src/storage.rt` | no page of its own | – | Waits | Waits |
| `MastStorage_SetClass` | ole32.dll | implemented | `runtime/src/storage.rt` | no page of its own | – | Waits | Waits |
| `MastStorage_SetElementTimes` | ole32.dll | implemented | `runtime/src/storage.rt` | no page of its own | – | Waits | Waits |
| `MastStorage_SetStateBits` | ole32.dll | implemented | `runtime/src/storage.rt` | no page of its own | – | Waits | Waits |
| `MastStorage_Stat` | ole32.dll | implemented | `runtime/src/storage.rt` | no page of its own | – | Waits | Waits |
| `MastStorageRoot_SwitchToFile` | ole32.dll | implemented | `runtime/src/storage.rt` | no page of its own | – | Waits | Waits |
| `MastStore_Commit` | propsys.dll | implemented | `runtime/src/propsys.rt` | no page of its own | – | Waits | Waits |
| `MastStore_GetAt` | propsys.dll | implemented | `runtime/src/propsys.rt` | no page of its own | – | Waits | Waits |
| `MastStore_GetCount` | propsys.dll | implemented | `runtime/src/propsys.rt` | no page of its own | – | Waits | Waits |
| `MastStore_GetNameAt` | propsys.dll | implemented | `runtime/src/propsys.rt` | no page of its own | – | Waits | Waits |
| `MastStore_GetNameCount` | propsys.dll | implemented | `runtime/src/propsys.rt` | no page of its own | – | Waits | Waits |
| `MastStore_GetNamedValue` | propsys.dll | implemented | `runtime/src/propsys.rt` | no page of its own | – | Waits | Waits |
| `MastStore_GetState` | propsys.dll | implemented | `runtime/src/propsys.rt` | no page of its own | – | Waits | Waits |
| `MastStore_GetValue` | propsys.dll | implemented | `runtime/src/propsys.rt` | no page of its own | – | Waits | Waits |
| `MastStore_GetValueAndState` | propsys.dll | implemented | `runtime/src/propsys.rt` | no page of its own | – | Waits | Waits |
| `MastStore_Read` | propsys.dll | implemented | `runtime/src/propsys.rt` | no page of its own | – | Waits | Waits |
| `MastStore_SetNamedValue` | propsys.dll | implemented | `runtime/src/propsys.rt` | no page of its own | – | Waits | Waits |
| `MastStore_SetState` | propsys.dll | implemented | `runtime/src/propsys.rt` | no page of its own | – | Waits | Waits |
| `MastStore_SetValue` | propsys.dll | implemented | `runtime/src/propsys.rt` | no page of its own | – | Waits | Waits |
| `MastStore_SetValueAndState` | propsys.dll | implemented | `runtime/src/propsys.rt` | no page of its own | – | Waits | Waits |
| `MastStore_Write` | propsys.dll | implemented | `runtime/src/propsys.rt` | no page of its own | – | Waits | Waits |
| `MastStream_Clone` | ole32.dll | implemented | `runtime/src/stream.rt` | no page of its own | – | Waits | Waits |
| `MastStream_Commit` | ole32.dll | implemented | `runtime/src/stream.rt` | no page of its own | – | Waits | Waits |
| `MastStream_CopyTo` | ole32.dll | implemented | `runtime/src/stream.rt` | no page of its own | – | Waits | Waits |
| `MastStream_LockRegion` | ole32.dll | implemented | `runtime/src/stream.rt` | no page of its own | – | Waits | Waits |
| `MastStream_Read` | ole32.dll | implemented | `runtime/src/stream.rt` | no page of its own | – | Waits | Waits |
| `MastStream_Revert` | ole32.dll | implemented | `runtime/src/stream.rt` | no page of its own | – | Waits | Waits |
| `MastStream_Seek` | ole32.dll | implemented | `runtime/src/stream.rt` | no page of its own | – | Waits | Waits |
| `MastStream_SetSize` | ole32.dll | implemented | `runtime/src/stream.rt` | no page of its own | – | Waits | Waits |
| `MastStream_Stat` | ole32.dll | implemented | `runtime/src/stream.rt` | no page of its own | – | Waits | Waits |
| `MastStream_UnlockRegion` | ole32.dll | implemented | `runtime/src/stream.rt` | no page of its own | – | Waits | Waits |
| `MastStream_Write` | ole32.dll | implemented | `runtime/src/stream.rt` | no page of its own | – | Waits | Waits |
| `MastSubclassProc` | comctl32.dll | implemented | `runtime/src/common.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/commctrl/nf-commctrl-mastsubclassproc) | – | Waits | Waits |
| `MastTabProc` | comctl32.dll | implemented | `runtime/src/common.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/commctrl/nf-commctrl-masttabproc) | – | Waits | Waits |
| `MastTaskbar_ActivateTab` | shell32.dll | partial | `runtime/src/taskbar.rt` | no page of its own | – | Waits | Waits |
| `MastTaskbar_AddRef` | shell32.dll | implemented | `runtime/src/taskbar.rt` | no page of its own | – | Waits | Waits |
| `MastTaskbar_AddTab` | shell32.dll | partial | `runtime/src/taskbar.rt` | no page of its own | – | Waits | Waits |
| `MastTaskbar_DeleteTab` | shell32.dll | partial | `runtime/src/taskbar.rt` | no page of its own | – | Waits | Waits |
| `MastTaskbar_HrInit` | shell32.dll | implemented | `runtime/src/taskbar.rt` | no page of its own | – | Waits | Waits |
| `MastTaskbar_MarkFullscreenWindow` | shell32.dll | partial | `runtime/src/taskbar.rt` | no page of its own | – | Waits | Waits |
| `MastTaskbar_QueryInterface` | shell32.dll | implemented | `runtime/src/taskbar.rt` | no page of its own | – | Waits | Waits |
| `MastTaskbar_RegisterTab` | shell32.dll | partial | `runtime/src/taskbar.rt` | no page of its own | – | Waits | Waits |
| `MastTaskbar_Release` | shell32.dll | implemented | `runtime/src/taskbar.rt` | no page of its own | – | Waits | Waits |
| `MastTaskbar_SetActiveAlt` | shell32.dll | partial | `runtime/src/taskbar.rt` | no page of its own | – | Waits | Waits |
| `MastTaskbar_SetOverlayIcon` | shell32.dll | implemented | `runtime/src/taskbar.rt` | no page of its own | – | Waits | Waits |
| `MastTaskbar_SetProgressState` | shell32.dll | implemented | `runtime/src/taskbar.rt` | no page of its own | – | Waits | Waits |
| `MastTaskbar_SetProgressValue` | shell32.dll | implemented | `runtime/src/taskbar.rt` | no page of its own | – | Waits | Waits |
| `MastTaskbar_SetTabActive` | shell32.dll | partial | `runtime/src/taskbar.rt` | no page of its own | – | Waits | Waits |
| `MastTaskbar_SetTabOrder` | shell32.dll | partial | `runtime/src/taskbar.rt` | no page of its own | – | Waits | Waits |
| `MastTaskbar_SetTabProperties` | shell32.dll | partial | `runtime/src/taskbar.rt` | no page of its own | – | Waits | Waits |
| `MastTaskbar_SetThumbnailClip` | shell32.dll | partial | `runtime/src/taskbar.rt` | no page of its own | – | Waits | Waits |
| `MastTaskbar_SetThumbnailTooltip` | shell32.dll | partial | `runtime/src/taskbar.rt` | no page of its own | – | Waits | Waits |
| `MastTaskbar_ThumbBarAddButtons` | shell32.dll | partial | `runtime/src/taskbar.rt` | no page of its own | – | Waits | Waits |
| `MastTaskbar_ThumbBarSetImageList` | shell32.dll | partial | `runtime/src/taskbar.rt` | no page of its own | – | Waits | Waits |
| `MastTaskbar_ThumbBarUpdateButtons` | shell32.dll | partial | `runtime/src/taskbar.rt` | no page of its own | – | Waits | Waits |
| `MastTaskbar_UnregisterTab` | shell32.dll | partial | `runtime/src/taskbar.rt` | no page of its own | – | Waits | Waits |
| `MastTaskDialogProc` | comctl32.dll | implemented | `runtime/src/taskdialog.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/commctrl/nf-commctrl-masttaskdialogproc) | – | Waits | Waits |
| `MastText_CanEdit` | riched20.dll | implemented | `runtime/src/richcom.rt` | no page of its own | – | Waits | Waits |
| `MastText_CanPaste` | riched20.dll | implemented | `runtime/src/richcom.rt` | no page of its own | – | Waits | Waits |
| `MastText_ChangeCase` | riched20.dll | partial | `runtime/src/richcom.rt` | no page of its own | – | Waits | Waits |
| `MastText_Collapse` | riched20.dll | implemented | `runtime/src/richcom.rt` | no page of its own | – | Waits | Waits |
| `MastText_Collect` | riched20.dll | partial | `runtime/src/richcom.rt` | no page of its own | – | Waits | Waits |
| `MastText_Copy` | riched20.dll | partial | `runtime/src/richcom.rt` | no page of its own | – | Waits | Waits |
| `MastText_Cut` | riched20.dll | partial | `runtime/src/richcom.rt` | no page of its own | – | Waits | Waits |
| `MastText_Delete` | riched20.dll | implemented | `runtime/src/richcom.rt` | no page of its own | – | Waits | Waits |
| `MastText_EndKey` | riched20.dll | implemented | `runtime/src/richcom.rt` | no page of its own | – | Waits | Waits |
| `MastText_EndOf` | riched20.dll | implemented | `runtime/src/richcom.rt` | no page of its own | – | Waits | Waits |
| `MastText_Expand` | riched20.dll | implemented | `runtime/src/richcom.rt` | no page of its own | – | Waits | Waits |
| `MastText_FindText` | riched20.dll | implemented | `runtime/src/richcom.rt` | no page of its own | – | Waits | Waits |
| `MastText_FindTextEnd` | riched20.dll | implemented | `runtime/src/richcom.rt` | no page of its own | – | Waits | Waits |
| `MastText_FindTextStart` | riched20.dll | implemented | `runtime/src/richcom.rt` | no page of its own | – | Waits | Waits |
| `MastText_Freeze` | riched20.dll | implemented | `runtime/src/richcom.rt` | no page of its own | – | Waits | Waits |
| `MastText_GetChar` | riched20.dll | implemented | `runtime/src/richcom.rt` | no page of its own | – | Waits | Waits |
| `MastText_GetDefaultTabStop` | riched20.dll | implemented | `runtime/src/richcom.rt` | no page of its own | – | Waits | Waits |
| `MastText_GetDuplicate` | riched20.dll | implemented | `runtime/src/richcom.rt` | no page of its own | – | Waits | Waits |
| `MastText_GetEmbeddedObject` | riched20.dll | implemented | `runtime/src/richcom.rt` | no page of its own | – | Waits | Waits |
| `MastText_GetEnd` | riched20.dll | implemented | `runtime/src/richcom.rt` | no page of its own | – | Waits | Waits |
| `MastText_GetFlags` | riched20.dll | implemented | `runtime/src/richcom.rt` | no page of its own | – | Waits | Waits |
| `MastText_GetIDsOfNames` | riched20.dll | partial | `runtime/src/richcom.rt` | no page of its own | – | Waits | Waits |
| `MastText_GetIndex` | riched20.dll | implemented | `runtime/src/richcom.rt` | no page of its own | – | Waits | Waits |
| `MastText_GetName` | riched20.dll | implemented | `runtime/src/richcom.rt` | no page of its own | – | Waits | Waits |
| `MastText_GetPoint` | riched20.dll | implemented | `runtime/src/richcom.rt` | no page of its own | – | Waits | Waits |
| `MastText_GetSaved` | riched20.dll | implemented | `runtime/src/richcom.rt` | no page of its own | – | Waits | Waits |
| `MastText_GetSelection` | riched20.dll | implemented | `runtime/src/richcom.rt` | no page of its own | – | Waits | Waits |
| `MastText_GetStart` | riched20.dll | implemented | `runtime/src/richcom.rt` | no page of its own | – | Waits | Waits |
| `MastText_GetStoryCount` | riched20.dll | implemented | `runtime/src/richcom.rt` | no page of its own | – | Waits | Waits |
| `MastText_GetStoryLength` | riched20.dll | implemented | `runtime/src/richcom.rt` | no page of its own | – | Waits | Waits |
| `MastText_GetStoryType` | riched20.dll | implemented | `runtime/src/richcom.rt` | no page of its own | – | Waits | Waits |
| `MastText_GetText` | riched20.dll | implemented | `runtime/src/richcom.rt` | no page of its own | – | Waits | Waits |
| `MastText_GetType` | riched20.dll | implemented | `runtime/src/richcom.rt` | no page of its own | – | Waits | Waits |
| `MastText_GetTypeInfo` | riched20.dll | partial | `runtime/src/richcom.rt` | no page of its own | – | Waits | Waits |
| `MastText_GetTypeInfoCount` | riched20.dll | implemented | `runtime/src/richcom.rt` | no page of its own | – | Waits | Waits |
| `MastText_HomeKey` | riched20.dll | implemented | `runtime/src/richcom.rt` | no page of its own | – | Waits | Waits |
| `MastText_InRange` | riched20.dll | implemented | `runtime/src/richcom.rt` | no page of its own | – | Waits | Waits |
| `MastText_InStory` | riched20.dll | implemented | `runtime/src/richcom.rt` | no page of its own | – | Waits | Waits |
| `MastText_Invoke` | riched20.dll | partial | `runtime/src/richcom.rt` | no page of its own | – | Waits | Waits |
| `MastText_IsEqual` | riched20.dll | implemented | `runtime/src/richcom.rt` | no page of its own | – | Waits | Waits |
| `MastText_Move` | riched20.dll | implemented | `runtime/src/richcom.rt` | no page of its own | – | Waits | Waits |
| `MastText_MoveDown` | riched20.dll | implemented | `runtime/src/richcom.rt` | no page of its own | – | Waits | Waits |
| `MastText_MoveEnd` | riched20.dll | implemented | `runtime/src/richcom.rt` | no page of its own | – | Waits | Waits |
| `MastText_MoveLeft` | riched20.dll | implemented | `runtime/src/richcom.rt` | no page of its own | – | Waits | Waits |
| `MastText_MoveRight` | riched20.dll | implemented | `runtime/src/richcom.rt` | no page of its own | – | Waits | Waits |
| `MastText_MoveStart` | riched20.dll | implemented | `runtime/src/richcom.rt` | no page of its own | – | Waits | Waits |
| `MastText_MoveUp` | riched20.dll | implemented | `runtime/src/richcom.rt` | no page of its own | – | Waits | Waits |
| `MastText_New` | riched20.dll | implemented | `runtime/src/richcom.rt` | no page of its own | – | Waits | Waits |
| `MastText_Paste` | riched20.dll | partial | `runtime/src/richcom.rt` | no page of its own | – | Waits | Waits |
| `MastText_Range` | riched20.dll | implemented | `runtime/src/richcom.rt` | no page of its own | – | Waits | Waits |
| `MastText_RangeFromPoint` | riched20.dll | implemented | `runtime/src/richcom.rt` | no page of its own | – | Waits | Waits |
| `MastText_Redo` | riched20.dll | implemented | `runtime/src/richcom.rt` | no page of its own | – | Waits | Waits |
| `MastText_ScrollIntoView` | riched20.dll | implemented | `runtime/src/richcom.rt` | no page of its own | – | Waits | Waits |
| `MastText_Select` | riched20.dll | implemented | `runtime/src/richcom.rt` | no page of its own | – | Waits | Waits |
| `MastText_SetChar` | riched20.dll | implemented | `runtime/src/richcom.rt` | no page of its own | – | Waits | Waits |
| `MastText_SetDefaultTabStop` | riched20.dll | implemented | `runtime/src/richcom.rt` | no page of its own | – | Waits | Waits |
| `MastText_SetEnd` | riched20.dll | implemented | `runtime/src/richcom.rt` | no page of its own | – | Waits | Waits |
| `MastText_SetIndex` | riched20.dll | implemented | `runtime/src/richcom.rt` | no page of its own | – | Waits | Waits |
| `MastText_SetPoint` | riched20.dll | implemented | `runtime/src/richcom.rt` | no page of its own | – | Waits | Waits |
| `MastText_SetRange` | riched20.dll | implemented | `runtime/src/richcom.rt` | no page of its own | – | Waits | Waits |
| `MastText_SetSaved` | riched20.dll | implemented | `runtime/src/richcom.rt` | no page of its own | – | Waits | Waits |
| `MastText_SetStart` | riched20.dll | implemented | `runtime/src/richcom.rt` | no page of its own | – | Waits | Waits |
| `MastText_SetText` | riched20.dll | implemented | `runtime/src/richcom.rt` | no page of its own | – | Waits | Waits |
| `MastText_StartOf` | riched20.dll | implemented | `runtime/src/richcom.rt` | no page of its own | – | Waits | Waits |
| `MastText_TypeText` | riched20.dll | implemented | `runtime/src/richcom.rt` | no page of its own | – | Waits | Waits |
| `MastText_Undo` | riched20.dll | implemented | `runtime/src/richcom.rt` | no page of its own | – | Waits | Waits |
| `MastText_Unfreeze` | riched20.dll | implemented | `runtime/src/richcom.rt` | no page of its own | – | Waits | Waits |
| `MastToolbarProc` | comctl32.dll | partial | `runtime/src/common.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/commctrl/nf-commctrl-masttoolbarproc) | – | Waits | Waits |
| `MastTooltipProc` | comctl32.dll | implemented | `runtime/src/common.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/commctrl/nf-commctrl-masttooltipproc) | – | Waits | Waits |
| `MastTooltipToolProc` | comctl32.dll | implemented | `runtime/src/tooltip.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/commctrl/nf-commctrl-masttooltiptoolproc) | – | Waits | Waits |
| `MastTrackbarProc` | comctl32.dll | implemented | `runtime/src/common.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/commctrl/nf-commctrl-masttrackbarproc) | – | Waits | Waits |
| `MastTreeEditProc` | comctl32.dll | implemented | `runtime/src/treeview.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/commctrl/nf-commctrl-masttreeeditproc) | – | Waits | Waits |
| `MastTreeProc` | comctl32.dll | partial | `runtime/src/common.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/commctrl/nf-commctrl-masttreeproc) | – | Waits | Waits |
| `MastTypeComp_Bind` | oleaut32.dll | implemented | `runtime/src/typeinfo.rt` | no page of its own | – | Waits | Waits |
| `MastTypeComp_BindType` | oleaut32.dll | implemented | `runtime/src/typeinfo.rt` | no page of its own | – | Waits | Waits |
| `MastTypeInfo_AddressOfMember` | oleaut32.dll | implemented | `runtime/src/typeinfo.rt` | no page of its own | – | Waits | Waits |
| `MastTypeInfo_CreateInstance` | oleaut32.dll | implemented | `runtime/src/typeinfo.rt` | no page of its own | – | Waits | Waits |
| `MastTypeInfo_GetAllCustData` | oleaut32.dll | implemented | `runtime/src/typeinfo.rt` | no page of its own | – | Waits | Waits |
| `MastTypeInfo_GetAllFuncCustData` | oleaut32.dll | implemented | `runtime/src/typeinfo.rt` | no page of its own | – | Waits | Waits |
| `MastTypeInfo_GetAllImplTypeCustData` | oleaut32.dll | implemented | `runtime/src/typeinfo.rt` | no page of its own | – | Waits | Waits |
| `MastTypeInfo_GetAllParamCustData` | oleaut32.dll | implemented | `runtime/src/typeinfo.rt` | no page of its own | – | Waits | Waits |
| `MastTypeInfo_GetAllVarCustData` | oleaut32.dll | implemented | `runtime/src/typeinfo.rt` | no page of its own | – | Waits | Waits |
| `MastTypeInfo_GetContainingTypeLib` | oleaut32.dll | implemented | `runtime/src/typeinfo.rt` | no page of its own | – | Waits | Waits |
| `MastTypeInfo_GetCustData` | oleaut32.dll | implemented | `runtime/src/typeinfo.rt` | no page of its own | – | Waits | Waits |
| `MastTypeInfo_GetDllEntry` | oleaut32.dll | implemented | `runtime/src/typeinfo.rt` | no page of its own | – | Waits | Waits |
| `MastTypeInfo_GetDocumentation` | oleaut32.dll | implemented | `runtime/src/typeinfo.rt` | no page of its own | – | Waits | Waits |
| `MastTypeInfo_GetDocumentation2` | oleaut32.dll | implemented | `runtime/src/typeinfo.rt` | no page of its own | – | Waits | Waits |
| `MastTypeInfo_GetFuncCustData` | oleaut32.dll | implemented | `runtime/src/typeinfo.rt` | no page of its own | – | Waits | Waits |
| `MastTypeInfo_GetFuncDesc` | oleaut32.dll | implemented | `runtime/src/typeinfo.rt` | no page of its own | – | Waits | Waits |
| `MastTypeInfo_GetFuncIndexOfMemId` | oleaut32.dll | implemented | `runtime/src/typeinfo.rt` | no page of its own | – | Waits | Waits |
| `MastTypeInfo_GetIDsOfNames` | oleaut32.dll | implemented | `runtime/src/typeinfo.rt` | no page of its own | – | Waits | Waits |
| `MastTypeInfo_GetImplTypeCustData` | oleaut32.dll | implemented | `runtime/src/typeinfo.rt` | no page of its own | – | Waits | Waits |
| `MastTypeInfo_GetImplTypeFlags` | oleaut32.dll | implemented | `runtime/src/typeinfo.rt` | no page of its own | – | Waits | Waits |
| `MastTypeInfo_GetMops` | oleaut32.dll | implemented | `runtime/src/typeinfo.rt` | no page of its own | – | Waits | Waits |
| `MastTypeInfo_GetNames` | oleaut32.dll | implemented | `runtime/src/typeinfo.rt` | no page of its own | – | Waits | Waits |
| `MastTypeInfo_GetParamCustData` | oleaut32.dll | implemented | `runtime/src/typeinfo.rt` | no page of its own | – | Waits | Waits |
| `MastTypeInfo_GetRefTypeInfo` | oleaut32.dll | implemented | `runtime/src/typeinfo.rt` | no page of its own | – | Waits | Waits |
| `MastTypeInfo_GetRefTypeOfImplType` | oleaut32.dll | partial | `runtime/src/typeinfo.rt` | no page of its own | – | Waits | Waits |
| `MastTypeInfo_GetTypeAttr` | oleaut32.dll | implemented | `runtime/src/typeinfo.rt` | no page of its own | – | Waits | Waits |
| `MastTypeInfo_GetTypeComp` | oleaut32.dll | implemented | `runtime/src/typeinfo.rt` | no page of its own | – | Waits | Waits |
| `MastTypeInfo_GetTypeFlags` | oleaut32.dll | implemented | `runtime/src/typeinfo.rt` | no page of its own | – | Waits | Waits |
| `MastTypeInfo_GetTypeKind` | oleaut32.dll | implemented | `runtime/src/typeinfo.rt` | no page of its own | – | Waits | Waits |
| `MastTypeInfo_GetVarCustData` | oleaut32.dll | implemented | `runtime/src/typeinfo.rt` | no page of its own | – | Waits | Waits |
| `MastTypeInfo_GetVarDesc` | oleaut32.dll | implemented | `runtime/src/typeinfo.rt` | no page of its own | – | Waits | Waits |
| `MastTypeInfo_GetVarIndexOfMemId` | oleaut32.dll | implemented | `runtime/src/typeinfo.rt` | no page of its own | – | Waits | Waits |
| `MastTypeInfo_Invoke` | oleaut32.dll | partial | `runtime/src/typeinfo.rt` | no page of its own | – | Waits | Waits |
| `MastTypeInfo_ReleaseFuncDesc` | oleaut32.dll | implemented | `runtime/src/typeinfo.rt` | no page of its own | – | Waits | Waits |
| `MastTypeInfo_ReleaseTypeAttr` | oleaut32.dll | implemented | `runtime/src/typeinfo.rt` | no page of its own | – | Waits | Waits |
| `MastTypeInfo_ReleaseVarDesc` | oleaut32.dll | implemented | `runtime/src/typeinfo.rt` | no page of its own | – | Waits | Waits |
| `MastTypeLib_FindName` | oleaut32.dll | implemented | `runtime/src/typelib.rt` | no page of its own | – | Waits | Waits |
| `MastTypeLib_GetAllCustData` | oleaut32.dll | implemented | `runtime/src/typelib.rt` | no page of its own | – | Waits | Waits |
| `MastTypeLib_GetCustData` | oleaut32.dll | implemented | `runtime/src/typelib.rt` | no page of its own | – | Waits | Waits |
| `MastTypeLib_GetDocumentation` | oleaut32.dll | implemented | `runtime/src/typelib.rt` | no page of its own | – | Waits | Waits |
| `MastTypeLib_GetDocumentation2` | oleaut32.dll | implemented | `runtime/src/typelib.rt` | no page of its own | – | Waits | Waits |
| `MastTypeLib_GetLibAttr` | oleaut32.dll | implemented | `runtime/src/typelib.rt` | no page of its own | – | Waits | Waits |
| `MastTypeLib_GetLibStatistics` | oleaut32.dll | implemented | `runtime/src/typelib.rt` | no page of its own | – | Waits | Waits |
| `MastTypeLib_GetTypeComp` | oleaut32.dll | implemented | `runtime/src/typelib.rt` | no page of its own | – | Waits | Waits |
| `MastTypeLib_GetTypeInfo` | oleaut32.dll | implemented | `runtime/src/typelib.rt` | no page of its own | – | Waits | Waits |
| `MastTypeLib_GetTypeInfoCount` | oleaut32.dll | implemented | `runtime/src/typelib.rt` | no page of its own | – | Waits | Waits |
| `MastTypeLib_GetTypeInfoOfGuid` | oleaut32.dll | implemented | `runtime/src/typelib.rt` | no page of its own | – | Waits | Waits |
| `MastTypeLib_GetTypeInfoType` | oleaut32.dll | implemented | `runtime/src/typelib.rt` | no page of its own | – | Waits | Waits |
| `MastTypeLib_IsName` | oleaut32.dll | implemented | `runtime/src/typelib.rt` | no page of its own | – | Waits | Waits |
| `MastTypeLib_ReleaseTLibAttr` | oleaut32.dll | implemented | `runtime/src/typelib.rt` | no page of its own | – | Waits | Waits |
| `MastUia_get_HostRawElementProvider` | uiautomationcore.dll | implemented | `runtime/src/uia.rt` | no page of its own | – | Waits | Waits |
| `MastUia_get_ProviderOptions` | uiautomationcore.dll | implemented | `runtime/src/uia.rt` | no page of its own | – | Waits | Waits |
| `MastUia_GetPatternProvider` | uiautomationcore.dll | implemented | `runtime/src/uia.rt` | no page of its own | – | Waits | Waits |
| `MastUia_GetPropertyValue` | uiautomationcore.dll | implemented | `runtime/src/uia.rt` | no page of its own | – | Waits | Waits |
| `MastUpDownBuddyProc` | comctl32.dll | implemented | `runtime/src/updown.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/commctrl/nf-commctrl-mastupdownbuddyproc) | – | Waits | Waits |
| `MastUpDownProc` | comctl32.dll | implemented | `runtime/src/common.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/commctrl/nf-commctrl-mastupdownproc) | – | Waits | Waits |
| `MastWire_Free` | oleaut32.dll | partial | `runtime/src/proxy.rt` | no page of its own | – | Waits | Waits |
| `MastWire_Refuse` | oleaut32.dll | partial | `runtime/src/proxy.rt` | no page of its own | – | Waits | Waits |
| `MastXml_CreateInstance` | msxml3.dll | implemented | `runtime/src/xmldom.rt` | no page of its own | – | Waits | Waits |
| `MastXml_LockServer` | msxml3.dll | implemented | `runtime/src/xmldom.rt` | no page of its own | – | Waits | Waits |
| `MastXmlDoc_abort` | msxml3.dll | partial | `runtime/src/xmldom.rt` | no page of its own | – | Waits | Waits |
| `MastXmlDoc_createAttribute` | msxml3.dll | implemented | `runtime/src/xmldom.rt` | no page of its own | – | Waits | Waits |
| `MastXmlDoc_createCDATASection` | msxml3.dll | implemented | `runtime/src/xmldom.rt` | no page of its own | – | Waits | Waits |
| `MastXmlDoc_createComment` | msxml3.dll | implemented | `runtime/src/xmldom.rt` | no page of its own | – | Waits | Waits |
| `MastXmlDoc_createDocumentFragment` | msxml3.dll | implemented | `runtime/src/xmldom.rt` | no page of its own | – | Waits | Waits |
| `MastXmlDoc_createElement` | msxml3.dll | implemented | `runtime/src/xmldom.rt` | no page of its own | – | Waits | Waits |
| `MastXmlDoc_createEntityReference` | msxml3.dll | partial | `runtime/src/xmldom.rt` | no page of its own | – | Waits | Waits |
| `MastXmlDoc_createNode` | msxml3.dll | implemented | `runtime/src/xmldom.rt` | no page of its own | – | Waits | Waits |
| `MastXmlDoc_createProcessingInstruction` | msxml3.dll | implemented | `runtime/src/xmldom.rt` | no page of its own | – | Waits | Waits |
| `MastXmlDoc_createTextNode` | msxml3.dll | implemented | `runtime/src/xmldom.rt` | no page of its own | – | Waits | Waits |
| `MastXmlDoc_get_async` | msxml3.dll | implemented | `runtime/src/xmldom.rt` | no page of its own | – | Waits | Waits |
| `MastXmlDoc_get_doctype` | msxml3.dll | implemented | `runtime/src/xmldom.rt` | no page of its own | – | Waits | Waits |
| `MastXmlDoc_get_documentElement` | msxml3.dll | implemented | `runtime/src/xmldom.rt` | no page of its own | – | Waits | Waits |
| `MastXmlDoc_get_implementation` | msxml3.dll | implemented | `runtime/src/xmldom.rt` | no page of its own | – | Waits | Waits |
| `MastXmlDoc_get_namespaces` | msxml3.dll | partial | `runtime/src/xmldom.rt` | no page of its own | – | Waits | Waits |
| `MastXmlDoc_get_parseError` | msxml3.dll | implemented | `runtime/src/xmldom.rt` | no page of its own | – | Waits | Waits |
| `MastXmlDoc_get_preserveWhiteSpace` | msxml3.dll | implemented | `runtime/src/xmldom.rt` | no page of its own | – | Waits | Waits |
| `MastXmlDoc_get_readyState` | msxml3.dll | partial | `runtime/src/xmldom.rt` | no page of its own | – | Waits | Waits |
| `MastXmlDoc_get_resolveExternals` | msxml3.dll | implemented | `runtime/src/xmldom.rt` | no page of its own | – | Waits | Waits |
| `MastXmlDoc_get_schemas` | msxml3.dll | partial | `runtime/src/xmldom.rt` | no page of its own | – | Waits | Waits |
| `MastXmlDoc_get_url` | msxml3.dll | implemented | `runtime/src/xmldom.rt` | no page of its own | – | Waits | Waits |
| `MastXmlDoc_get_validateOnParse` | msxml3.dll | implemented | `runtime/src/xmldom.rt` | no page of its own | – | Waits | Waits |
| `MastXmlDoc_getProperty` | msxml3.dll | partial | `runtime/src/xmldom.rt` | no page of its own | – | Waits | Waits |
| `MastXmlDoc_importNode` | msxml3.dll | implemented | `runtime/src/xmldom.rt` | no page of its own | – | Waits | Waits |
| `MastXmlDoc_load` | msxml3.dll | partial | `runtime/src/xmldom.rt` | no page of its own | – | Waits | Waits |
| `MastXmlDoc_loadXML` | msxml3.dll | implemented | `runtime/src/xmldom.rt` | no page of its own | – | Waits | Waits |
| `MastXmlDoc_nodeFromID` | msxml3.dll | partial | `runtime/src/xmldom.rt` | no page of its own | – | Waits | Waits |
| `MastXmlDoc_put_async` | msxml3.dll | implemented | `runtime/src/xmldom.rt` | no page of its own | – | Waits | Waits |
| `MastXmlDoc_put_ondataavailable` | msxml3.dll | partial | `runtime/src/xmldom.rt` | no page of its own | – | Waits | Waits |
| `MastXmlDoc_put_onreadystatechange` | msxml3.dll | implemented | `runtime/src/xmldom.rt` | no page of its own | – | Waits | Waits |
| `MastXmlDoc_put_ontransformnode` | msxml3.dll | partial | `runtime/src/xmldom.rt` | no page of its own | – | Waits | Waits |
| `MastXmlDoc_put_preserveWhiteSpace` | msxml3.dll | implemented | `runtime/src/xmldom.rt` | no page of its own | – | Waits | Waits |
| `MastXmlDoc_put_resolveExternals` | msxml3.dll | implemented | `runtime/src/xmldom.rt` | no page of its own | – | Waits | Waits |
| `MastXmlDoc_put_validateOnParse` | msxml3.dll | implemented | `runtime/src/xmldom.rt` | no page of its own | – | Waits | Waits |
| `MastXmlDoc_putref_documentElement` | msxml3.dll | implemented | `runtime/src/xmldom.rt` | no page of its own | – | Waits | Waits |
| `MastXmlDoc_putref_schemas` | msxml3.dll | partial | `runtime/src/xmldom.rt` | no page of its own | – | Waits | Waits |
| `MastXmlDoc_save` | msxml3.dll | implemented | `runtime/src/xmldom.rt` | no page of its own | – | Waits | Waits |
| `MastXmlDoc_setProperty` | msxml3.dll | partial | `runtime/src/xmldom.rt` | no page of its own | – | Waits | Waits |
| `MastXmlDoc_validate` | msxml3.dll | partial | `runtime/src/xmldom.rt` | no page of its own | – | Waits | Waits |
| `MastXmlDoc_validateNode` | msxml3.dll | partial | `runtime/src/xmldom.rt` | no page of its own | – | Waits | Waits |
| `MastXmlElement_getAttribute` | msxml3.dll | implemented | `runtime/src/xmldom.rt` | no page of its own | – | Waits | Waits |
| `MastXmlElement_getAttributeNode` | msxml3.dll | implemented | `runtime/src/xmldom.rt` | no page of its own | – | Waits | Waits |
| `MastXmlElement_normalize` | msxml3.dll | implemented | `runtime/src/xmldom.rt` | no page of its own | – | Waits | Waits |
| `MastXmlElement_removeAttribute` | msxml3.dll | implemented | `runtime/src/xmldom.rt` | no page of its own | – | Waits | Waits |
| `MastXmlElement_removeAttributeNode` | msxml3.dll | implemented | `runtime/src/xmldom.rt` | no page of its own | – | Waits | Waits |
| `MastXmlElement_setAttribute` | msxml3.dll | implemented | `runtime/src/xmldom.rt` | no page of its own | – | Waits | Waits |
| `MastXmlElement_setAttributeNode` | msxml3.dll | implemented | `runtime/src/xmldom.rt` | no page of its own | – | Waits | Waits |
| `MastXmlEnum_Clone` | msxml3.dll | implemented | `runtime/src/xmldom.rt` | no page of its own | – | Waits | Waits |
| `MastXmlEnum_Next` | msxml3.dll | implemented | `runtime/src/xmldom.rt` | no page of its own | – | Waits | Waits |
| `MastXmlEnum_Reset` | msxml3.dll | implemented | `runtime/src/xmldom.rt` | no page of its own | – | Waits | Waits |
| `MastXmlEnum_Skip` | msxml3.dll | implemented | `runtime/src/xmldom.rt` | no page of its own | – | Waits | Waits |
| `MastXmlError_get_errorCode` | msxml3.dll | implemented | `runtime/src/xmldom.rt` | no page of its own | – | Waits | Waits |
| `MastXmlError_get_filepos` | msxml3.dll | implemented | `runtime/src/xmldom.rt` | no page of its own | – | Waits | Waits |
| `MastXmlError_get_line` | msxml3.dll | implemented | `runtime/src/xmldom.rt` | no page of its own | – | Waits | Waits |
| `MastXmlError_get_linepos` | msxml3.dll | implemented | `runtime/src/xmldom.rt` | no page of its own | – | Waits | Waits |
| `MastXmlError_get_reason` | msxml3.dll | implemented | `runtime/src/xmldom.rt` | no page of its own | – | Waits | Waits |
| `MastXmlError_get_srcText` | msxml3.dll | implemented | `runtime/src/xmldom.rt` | no page of its own | – | Waits | Waits |
| `MastXmlError_get_url` | msxml3.dll | implemented | `runtime/src/xmldom.rt` | no page of its own | – | Waits | Waits |
| `MastXmlImpl_hasFeature` | msxml3.dll | implemented | `runtime/src/xmldom.rt` | no page of its own | – | Waits | Waits |
| `MastXmlList_get__newEnum` | msxml3.dll | implemented | `runtime/src/xmldom.rt` | no page of its own | – | Waits | Waits |
| `MastXmlList_get_item` | msxml3.dll | implemented | `runtime/src/xmldom.rt` | no page of its own | – | Waits | Waits |
| `MastXmlList_get_length` | msxml3.dll | implemented | `runtime/src/xmldom.rt` | no page of its own | – | Waits | Waits |
| `MastXmlList_nextNode` | msxml3.dll | implemented | `runtime/src/xmldom.rt` | no page of its own | – | Waits | Waits |
| `MastXmlList_reset` | msxml3.dll | implemented | `runtime/src/xmldom.rt` | no page of its own | – | Waits | Waits |
| `MastXmlMap_get__newEnum` | msxml3.dll | implemented | `runtime/src/xmldom.rt` | no page of its own | – | Waits | Waits |
| `MastXmlMap_get_item` | msxml3.dll | implemented | `runtime/src/xmldom.rt` | no page of its own | – | Waits | Waits |
| `MastXmlMap_get_length` | msxml3.dll | implemented | `runtime/src/xmldom.rt` | no page of its own | – | Waits | Waits |
| `MastXmlMap_getNamedItem` | msxml3.dll | implemented | `runtime/src/xmldom.rt` | no page of its own | – | Waits | Waits |
| `MastXmlMap_getQualifiedItem` | msxml3.dll | implemented | `runtime/src/xmldom.rt` | no page of its own | – | Waits | Waits |
| `MastXmlMap_nextNode` | msxml3.dll | implemented | `runtime/src/xmldom.rt` | no page of its own | – | Waits | Waits |
| `MastXmlMap_removeNamedItem` | msxml3.dll | implemented | `runtime/src/xmldom.rt` | no page of its own | – | Waits | Waits |
| `MastXmlMap_removeQualifiedItem` | msxml3.dll | implemented | `runtime/src/xmldom.rt` | no page of its own | – | Waits | Waits |
| `MastXmlMap_reset` | msxml3.dll | implemented | `runtime/src/xmldom.rt` | no page of its own | – | Waits | Waits |
| `MastXmlMap_setNamedItem` | msxml3.dll | implemented | `runtime/src/xmldom.rt` | no page of its own | – | Waits | Waits |
| `MastXmlNode_appendChild` | msxml3.dll | implemented | `runtime/src/xmldom.rt` | no page of its own | – | Waits | Waits |
| `MastXmlNode_cloneNode` | msxml3.dll | implemented | `runtime/src/xmldom.rt` | no page of its own | – | Waits | Waits |
| `MastXmlNode_get_attributes` | msxml3.dll | implemented | `runtime/src/xmldom.rt` | no page of its own | – | Waits | Waits |
| `MastXmlNode_get_baseName` | msxml3.dll | implemented | `runtime/src/xmldom.rt` | no page of its own | – | Waits | Waits |
| `MastXmlNode_get_childNodes` | msxml3.dll | implemented | `runtime/src/xmldom.rt` | no page of its own | – | Waits | Waits |
| `MastXmlNode_get_dataType` | msxml3.dll | partial | `runtime/src/xmldom.rt` | no page of its own | – | Waits | Waits |
| `MastXmlNode_get_definition` | msxml3.dll | partial | `runtime/src/xmldom.rt` | no page of its own | – | Waits | Waits |
| `MastXmlNode_get_firstChild` | msxml3.dll | implemented | `runtime/src/xmldom.rt` | no page of its own | – | Waits | Waits |
| `MastXmlNode_get_lastChild` | msxml3.dll | implemented | `runtime/src/xmldom.rt` | no page of its own | – | Waits | Waits |
| `MastXmlNode_get_namespaceURI` | msxml3.dll | implemented | `runtime/src/xmldom.rt` | no page of its own | – | Waits | Waits |
| `MastXmlNode_get_nextSibling` | msxml3.dll | implemented | `runtime/src/xmldom.rt` | no page of its own | – | Waits | Waits |
| `MastXmlNode_get_nodeName` | msxml3.dll | implemented | `runtime/src/xmldom.rt` | no page of its own | – | Waits | Waits |
| `MastXmlNode_get_nodeType` | msxml3.dll | implemented | `runtime/src/xmldom.rt` | no page of its own | – | Waits | Waits |
| `MastXmlNode_get_nodeTypedValue` | msxml3.dll | partial | `runtime/src/xmldom.rt` | no page of its own | – | Waits | Waits |
| `MastXmlNode_get_nodeTypeString` | msxml3.dll | implemented | `runtime/src/xmldom.rt` | no page of its own | – | Waits | Waits |
| `MastXmlNode_get_nodeValue` | msxml3.dll | implemented | `runtime/src/xmldom.rt` | no page of its own | – | Waits | Waits |
| `MastXmlNode_get_ownerDocument` | msxml3.dll | implemented | `runtime/src/xmldom.rt` | no page of its own | – | Waits | Waits |
| `MastXmlNode_get_parentNode` | msxml3.dll | implemented | `runtime/src/xmldom.rt` | no page of its own | – | Waits | Waits |
| `MastXmlNode_get_parsed` | msxml3.dll | implemented | `runtime/src/xmldom.rt` | no page of its own | – | Waits | Waits |
| `MastXmlNode_get_prefix` | msxml3.dll | implemented | `runtime/src/xmldom.rt` | no page of its own | – | Waits | Waits |
| `MastXmlNode_get_previousSibling` | msxml3.dll | implemented | `runtime/src/xmldom.rt` | no page of its own | – | Waits | Waits |
| `MastXmlNode_get_specified` | msxml3.dll | implemented | `runtime/src/xmldom.rt` | no page of its own | – | Waits | Waits |
| `MastXmlNode_get_text` | msxml3.dll | implemented | `runtime/src/xmldom.rt` | no page of its own | – | Waits | Waits |
| `MastXmlNode_get_xml` | msxml3.dll | implemented | `runtime/src/xmldom.rt` | no page of its own | – | Waits | Waits |
| `MastXmlNode_getElementsByTagName` | msxml3.dll | partial | `runtime/src/xmldom.rt` | no page of its own | – | Waits | Waits |
| `MastXmlNode_hasChildNodes` | msxml3.dll | implemented | `runtime/src/xmldom.rt` | no page of its own | – | Waits | Waits |
| `MastXmlNode_insertBefore` | msxml3.dll | implemented | `runtime/src/xmldom.rt` | no page of its own | – | Waits | Waits |
| `MastXmlNode_put_dataType` | msxml3.dll | partial | `runtime/src/xmldom.rt` | no page of its own | – | Waits | Waits |
| `MastXmlNode_put_nodeTypedValue` | msxml3.dll | partial | `runtime/src/xmldom.rt` | no page of its own | – | Waits | Waits |
| `MastXmlNode_put_nodeValue` | msxml3.dll | implemented | `runtime/src/xmldom.rt` | no page of its own | – | Waits | Waits |
| `MastXmlNode_put_text` | msxml3.dll | implemented | `runtime/src/xmldom.rt` | no page of its own | – | Waits | Waits |
| `MastXmlNode_removeChild` | msxml3.dll | implemented | `runtime/src/xmldom.rt` | no page of its own | – | Waits | Waits |
| `MastXmlNode_replaceChild` | msxml3.dll | implemented | `runtime/src/xmldom.rt` | no page of its own | – | Waits | Waits |
| `MastXmlNode_selectNodes` | msxml3.dll | implemented | `runtime/src/xmldom.rt` | no page of its own | – | Waits | Waits |
| `MastXmlNode_selectSingleNode` | msxml3.dll | implemented | `runtime/src/xmldom.rt` | no page of its own | – | Waits | Waits |
| `MastXmlNode_transformNode` | msxml3.dll | partial | `runtime/src/xmldom.rt` | no page of its own | – | Waits | Waits |
| `MastXmlNode_transformNodeToObject` | msxml3.dll | partial | `runtime/src/xmldom.rt` | no page of its own | – | Waits | Waits |
| `MastXmlText_appendData` | msxml3.dll | implemented | `runtime/src/xmldom.rt` | no page of its own | – | Waits | Waits |
| `MastXmlText_deleteData` | msxml3.dll | implemented | `runtime/src/xmldom.rt` | no page of its own | – | Waits | Waits |
| `MastXmlText_get_data` | msxml3.dll | implemented | `runtime/src/xmldom.rt` | no page of its own | – | Waits | Waits |
| `MastXmlText_get_length` | msxml3.dll | implemented | `runtime/src/xmldom.rt` | no page of its own | – | Waits | Waits |
| `MastXmlText_insertData` | msxml3.dll | implemented | `runtime/src/xmldom.rt` | no page of its own | – | Waits | Waits |
| `MastXmlText_put_data` | msxml3.dll | implemented | `runtime/src/xmldom.rt` | no page of its own | – | Waits | Waits |
| `MastXmlText_replaceData` | msxml3.dll | implemented | `runtime/src/xmldom.rt` | no page of its own | – | Waits | Waits |
| `MastXmlText_splitText` | msxml3.dll | implemented | `runtime/src/xmldom.rt` | no page of its own | – | Waits | Waits |
| `MastXmlText_substringData` | msxml3.dll | implemented | `runtime/src/xmldom.rt` | no page of its own | – | Waits | Waits |
| `mblen` | ucrtbase.dll, msvcrt.dll, msvcr100.dll, msvcr110.dll, msvcr120.dll, msvcr80.dll, msvcr90.dll | implemented | `runtime/src/crt_text.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/cpp/c-runtime-library/reference/mbclen-mblen-mblen-l) | – | Waits | Waits |
| `mbrlen` | ucrtbase.dll, msvcrt.dll, msvcr100.dll, msvcr110.dll, msvcr120.dll, msvcr80.dll, msvcr90.dll | implemented | `runtime/src/crt_text.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/cpp/c-runtime-library/reference/mbrlen) | – | Waits | Waits |
| `mbrtoc16` | ucrtbase.dll, msvcrt.dll, msvcr100.dll, msvcr110.dll, msvcr120.dll, msvcr80.dll, msvcr90.dll | implemented | `runtime/src/crt_text.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/cpp/c-runtime-library/reference/mbrtoc16-mbrtoc323) | 20 fields | Waits | Waits |
| `mbrtoc32` | ucrtbase.dll, msvcrt.dll, msvcr100.dll, msvcr110.dll, msvcr120.dll, msvcr80.dll, msvcr90.dll | implemented | `runtime/src/crt_text.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/cpp/c-runtime-library/reference/mbrtoc16-mbrtoc323) | 4 fields | Waits | Waits |
| `mbrtowc` | ucrtbase.dll, msvcrt.dll, msvcr100.dll, msvcr110.dll, msvcr120.dll, msvcr80.dll, msvcr90.dll | implemented | `runtime/src/crt_text.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/cpp/c-runtime-library/reference/mbrtowc) | 3 fields | Waits | Waits |
| `mbsrtowcs` | ucrtbase.dll, msvcrt.dll, msvcr100.dll, msvcr110.dll, msvcr120.dll, msvcr80.dll, msvcr90.dll | partial | `runtime/src/crt_text.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/cpp/c-runtime-library/reference/mbsrtowcs) | – | Waits | Waits |
| `mbsrtowcs_s` | ucrtbase.dll, msvcrt.dll, msvcr100.dll, msvcr110.dll, msvcr120.dll, msvcr80.dll, msvcr90.dll | partial | `runtime/src/crt_more.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/cpp/c-runtime-library/reference/mbsrtowcs-s) | – | Waits | Waits |
| `mbstowcs` | ucrtbase.dll, msvcrt.dll, msvcr100.dll, msvcr110.dll, msvcr120.dll, msvcr80.dll, msvcr90.dll | implemented | `runtime/src/crt_text.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/cpp/c-runtime-library/reference/mbstowcs-mbstowcs-l) | 5 fields | Waits | Waits |
| `mbstowcs_s` | ucrtbase.dll, msvcrt.dll, msvcr100.dll, msvcr110.dll, msvcr120.dll, msvcr80.dll, msvcr90.dll | implemented | `runtime/src/crt_text.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/cpp/c-runtime-library/reference/mbstowcs-s-mbstowcs-s-l) | 3 fields | Waits | Waits |
| `mbtowc` | ucrtbase.dll, msvcrt.dll, msvcr100.dll, msvcr110.dll, msvcr120.dll, msvcr80.dll, msvcr90.dll | implemented | `runtime/src/crt_text.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/cpp/c-runtime-library/reference/mbtowc-mbtowc-l) | 3 fields | Waits | Waits |
| `MCIWndCreateA` | msvfw32.dll | stub | `runtime/src/small.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/vfw/nf-vfw-mciwndcreatea) | – | Waits | Waits |
| `MCIWndCreateW` | msvfw32.dll | stub | `runtime/src/small.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/vfw/nf-vfw-mciwndcreatew) | – | Waits | Waits |
| `MD4Final` | ntdll.dll | implemented | `runtime/src/odds.rt` | no page of its own | – | Waits | Waits |
| `MD4Update` | ntdll.dll | implemented | `runtime/src/odds.rt` | no page of its own | – | Waits | Waits |
| `MD5Final` | ntdll.dll | implemented | `runtime/src/odds.rt` | no page of its own | – | Waits | Waits |
| `MD5Init` | ntdll.dll | implemented | `runtime/src/odds.rt` | no page of its own | – | Waits | Waits |
| `MD5Update` | ntdll.dll | implemented | `runtime/src/odds.rt` | no page of its own | – | Waits | Waits |
| `memchr` | ucrtbase.dll, msvcrt.dll, msvcr100.dll, msvcr110.dll, msvcr120.dll, msvcr80.dll, msvcr90.dll, vcruntime140.dll | implemented | `runtime/src/crt_text.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/cpp/c-runtime-library/reference/memchr-wmemchr) | 1 fields | Waits | Waits |
| `memcmp` | ucrtbase.dll, msvcrt.dll, msvcr100.dll, msvcr110.dll, msvcr120.dll, msvcr80.dll, msvcr90.dll, vcruntime140.dll | implemented | `runtime/src/crt_text.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/cpp/c-runtime-library/reference/memcmp-wmemcmp) | 1 fields | Waits | Waits |
| `memcpy` | ucrtbase.dll, msvcrt.dll, msvcr100.dll, msvcr110.dll, msvcr120.dll, msvcr80.dll, msvcr90.dll, vcruntime140.dll | implemented | `runtime/src/crt_text.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/cpp/c-runtime-library/reference/memcpy-wmemcpy) | – | Waits | Waits |
| `memcpy_s` | ucrtbase.dll, msvcrt.dll, msvcr100.dll, msvcr110.dll, msvcr120.dll, msvcr80.dll, msvcr90.dll | implemented | `runtime/src/crt_text.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/cpp/c-runtime-library/reference/memcpy-s-wmemcpy-s) | 3 fields | Waits | Waits |
| `memmove` | ucrtbase.dll, msvcrt.dll, msvcr100.dll, msvcr110.dll, msvcr120.dll, msvcr80.dll, msvcr90.dll, vcruntime140.dll | implemented | `runtime/src/crt_text.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/cpp/c-runtime-library/reference/memmove-wmemmove) | 2 fields | Waits | Waits |
| `memmove_s` | ucrtbase.dll, msvcrt.dll, msvcr100.dll, msvcr110.dll, msvcr120.dll, msvcr80.dll, msvcr90.dll | implemented | `runtime/src/crt_text.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/cpp/c-runtime-library/reference/memmove-s-wmemmove-s) | – | Waits | Waits |
| `memset` | ucrtbase.dll, msvcrt.dll, msvcr100.dll, msvcr110.dll, msvcr120.dll, msvcr80.dll, msvcr90.dll, vcruntime140.dll | implemented | `runtime/src/crt_text.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/cpp/c-runtime-library/reference/memset-wmemset) | 1 fields | Waits | Waits |
| `MenuHelp` | comctl32.dll | implemented | `runtime/src/common.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/commctrl/nf-commctrl-menuhelp) | – | Waits | Waits |
| `MenuItemFromPoint` | user32.dll | implemented | `runtime/src/menu.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-menuitemfrompoint) | – | Waits | Waits |
| `MessageBeep` | user32.dll | implemented | `runtime/src/look.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-messagebeep) | – | Waits | Waits |
| `MessageBoxA` | user32.dll | partial | `runtime/src/user.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-messageboxa) | – | Waits | Waits |
| `MessageBoxExA` | user32.dll | partial | `runtime/src/user_rest.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-messageboxexa) | – | Waits | Waits |
| `MessageBoxExW` | user32.dll | partial | `runtime/src/user.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-messageboxexw) | – | Waits | Waits |
| `MessageBoxIndirectA` | user32.dll | partial | `runtime/src/user.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-messageboxindirecta) | – | Waits | Waits |
| `MessageBoxIndirectW` | user32.dll | partial | `runtime/src/user.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-messageboxindirectw) | – | Waits | Waits |
| `MessageBoxTimeoutA` | user32.dll | partial | `runtime/src/odds.rt` | no page of its own | – | Waits | Waits |
| `MessageBoxTimeoutW` | user32.dll | partial | `runtime/src/odds.rt` | no page of its own | – | Waits | Waits |
| `MessageBoxW` | user32.dll | partial | `runtime/src/user.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-messageboxw) | – | Waits | Waits |
| `MFCreateAlignedMemoryBuffer` | mfplat.dll | implemented | `runtime/src/mfobjects.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/mfapi/nf-mfapi-mfcreatealignedmemorybuffer) | – | Waits | Waits |
| `MFCreateAttributes` | mfplat.dll | implemented | `runtime/src/mfattributes.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/mfapi/nf-mfapi-mfcreateattributes) | – | Waits | Waits |
| `MFCreateDXGIDeviceManager` | mfplat.dll | implemented | `runtime/src/mfdevice.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/mfapi/nf-mfapi-mfcreatedxgidevicemanager) | – | Waits | Waits |
| `MFCreateDXGISurfaceBuffer` | mfplat.dll | implemented | `runtime/src/mfdevice.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/mfapi/nf-mfapi-mfcreatedxgisurfacebuffer) | – | Waits | Waits |
| `MFCreateEventQueue` | mfplat.dll | implemented | `runtime/src/mfobjects.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/mfapi/nf-mfapi-mfcreateeventqueue) | – | Waits | Waits |
| `MFCreateMediaBufferWrapper` | mfplat.dll | implemented | `runtime/src/mfobjects.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/mfapi/nf-mfapi-mfcreatemediabufferwrapper) | – | Waits | Waits |
| `MFCreateMediaEvent` | mfplat.dll | implemented | `runtime/src/mfobjects.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/mfapi/nf-mfapi-mfcreatemediaevent) | – | Waits | Waits |
| `MFCreateMediaType` | mfplat.dll | implemented | `runtime/src/mfattributes.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/mfapi/nf-mfapi-mfcreatemediatype) | – | Waits | Waits |
| `MFCreateMemoryBuffer` | mfplat.dll | implemented | `runtime/src/mfobjects.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/mfapi/nf-mfapi-mfcreatememorybuffer) | – | Waits | Waits |
| `MFCreatePresentationDescriptor` | mfplat.dll | implemented | `runtime/src/mfobjects.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/mfidl/nf-mfidl-mfcreatepresentationdescriptor) | – | Waits | Waits |
| `MFCreateSample` | mfplat.dll | implemented | `runtime/src/mfobjects.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/mfapi/nf-mfapi-mfcreatesample) | – | Waits | Waits |
| `MFCreateStreamDescriptor` | mfplat.dll | implemented | `runtime/src/mfobjects.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/mfidl/nf-mfidl-mfcreatestreamdescriptor) | – | Waits | Waits |
| `MFCreateWaveFormatExFromMFMediaType` | mfplat.dll | implemented | `runtime/src/mfattributes.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/mfapi/nf-mfapi-mfcreatewaveformatexfrommfmediatype) | – | Waits | Waits |
| `MFFrameRateToAverageTimePerFrame` | mfplat.dll | implemented | `runtime/src/mfobjects.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/mfapi/nf-mfapi-mfframeratetoaveragetimeperframe) | – | Waits | Waits |
| `MFGetSystemTime` | mfplat.dll | implemented | `runtime/src/mfobjects.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/mfapi/nf-mfapi-mfgetsystemtime) | – | Waits | Waits |
| `MFInitMediaTypeFromWaveFormatEx` | mfplat.dll | implemented | `runtime/src/mfattributes.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/mfapi/nf-mfapi-mfinitmediatypefromwaveformatex) | – | Waits | Waits |
| `MFLockDXGIDeviceManager` | mfplat.dll | implemented | `runtime/src/mfdevice.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/mfapi/nf-mfapi-mflockdxgidevicemanager) | – | Waits | Waits |
| `MFShutdown` | mfplat.dll | implemented | `runtime/src/mfobjects.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/mfapi/nf-mfapi-mfshutdown) | – | Waits | Waits |
| `MFStartup` | mfplat.dll | implemented | `runtime/src/mfobjects.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/mfapi/nf-mfapi-mfstartup) | – | Waits | Waits |
| `MFUnlockDXGIDeviceManager` | mfplat.dll | implemented | `runtime/src/mfdevice.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/mfapi/nf-mfapi-mfunlockdxgidevicemanager) | – | Waits | Waits |
| `MiniDumpReadDumpStream` | dbghelp.dll, dbgcore.dll | stub | `runtime/src/sys_rest.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/minidumpapiset/nf-minidumpapiset-minidumpreaddumpstream) | – | Waits | Waits |
| `MiniDumpWriteDump` | dbghelp.dll, dbgcore.dll | partial | `runtime/src/dbghelp.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/minidumpapiset/nf-minidumpapiset-minidumpwritedump) | – | Waits | Waits |
| `MkParseDisplayName` | ole32.dll | implemented | `runtime/src/moniker.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/objbase/nf-objbase-mkparsedisplayname) | – | Waits | Waits |
| `MoCopyMediaType` | msdmo.dll | implemented | `runtime/src/small.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/dmort/nf-dmort-mocopymediatype) | – | Waits | Waits |
| `MoCreateMediaType` | msdmo.dll | implemented | `runtime/src/small.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/dmort/nf-dmort-mocreatemediatype) | – | Waits | Waits |
| `MoDeleteMediaType` | msdmo.dll | implemented | `runtime/src/small.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/dmort/nf-dmort-modeletemediatype) | – | Waits | Waits |
| `modf` | ucrtbase.dll, msvcrt.dll, msvcr100.dll, msvcr110.dll, msvcr120.dll, msvcr80.dll, msvcr90.dll | implemented | `runtime/src/crt_math.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/cpp/c-runtime-library/reference/modf-modff-modfl) | 3 fields | Waits | Waits |
| `modff` | ucrtbase.dll, msvcrt.dll, msvcr100.dll, msvcr110.dll, msvcr120.dll, msvcr80.dll, msvcr90.dll | implemented | `runtime/src/crt_math.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/cpp/c-runtime-library/reference/modf-modff-modfl) | – | Waits | Waits |
| `ModifyMenuA` | user32.dll | implemented | `runtime/src/menu.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-modifymenua) | – | Waits | Waits |
| `ModifyMenuW` | user32.dll | implemented | `runtime/src/menu.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-modifymenuw) | – | Waits | Waits |
| `ModifyWorldTransform` | gdi32.dll | implemented | `runtime/src/gdi.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/wingdi/nf-wingdi-modifyworldtransform) | – | Waits | Waits |
| `Module32First` | kernelbase.dll, kernel32.dll | implemented | `runtime/src/peers.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/tlhelp32/nf-tlhelp32-module32first) | – | Waits | Waits |
| `Module32FirstW` | kernelbase.dll, kernel32.dll | implemented | `runtime/src/peers.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/tlhelp32/nf-tlhelp32-module32firstw) | – | Waits | Waits |
| `Module32Next` | kernelbase.dll, kernel32.dll | implemented | `runtime/src/peers.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/tlhelp32/nf-tlhelp32-module32next) | – | Waits | Waits |
| `Module32NextW` | kernelbase.dll, kernel32.dll | implemented | `runtime/src/peers.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/tlhelp32/nf-tlhelp32-module32nextw) | – | Waits | Waits |
| `MoDuplicateMediaType` | msdmo.dll | implemented | `runtime/src/small.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/dmort/nf-dmort-moduplicatemediatype) | – | Waits | Waits |
| `MoFreeMediaType` | msdmo.dll | implemented | `runtime/src/small.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/dmort/nf-dmort-mofreemediatype) | – | Waits | Waits |
| `MoInitMediaType` | msdmo.dll | implemented | `runtime/src/small.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/dmort/nf-dmort-moinitmediatype) | – | Waits | Waits |
| `MonikerCommonPrefixWith` | ole32.dll | implemented | `runtime/src/moniker.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/objbase/nf-objbase-monikercommonprefixwith) | – | Waits | Waits |
| `MonikerRelativePathTo` | ole32.dll | implemented | `runtime/src/moniker.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/objbase/nf-objbase-monikerrelativepathto) | – | Waits | Waits |
| `MonitorFromPoint` | user32.dll | implemented | `runtime/src/monitors.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-monitorfrompoint) | – | Waits | Waits |
| `MonitorFromRect` | user32.dll | implemented | `runtime/src/monitors.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-monitorfromrect) | – | Waits | Waits |
| `MonitorFromWindow` | user32.dll | implemented | `runtime/src/monitors.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-monitorfromwindow) | – | Waits | Waits |
| `mouse_event` | user32.dll | implemented | `runtime/src/window.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-mouse_event) | – | Waits | Waits |
| `MoveFileA` | kernelbase.dll, kernel32.dll | implemented | `runtime/src/k_files.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/winbase/nf-winbase-movefilea) | 9 fields | Waits | Waits |
| `MoveFileExA` | kernelbase.dll, kernel32.dll | partial | `runtime/src/k_files.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/winbase/nf-winbase-movefileexa) | 1 fields | Waits | Waits |
| `MoveFileExW` | kernelbase.dll, kernel32.dll | partial | `runtime/src/k_files.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/winbase/nf-winbase-movefileexw) | – | Waits | Waits |
| `MoveFileTransactedA` | kernelbase.dll, kernel32.dll | partial | `runtime/src/k_more_files.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/winbase/nf-winbase-movefiletransacteda) | – | Waits | Waits |
| `MoveFileTransactedW` | kernelbase.dll, kernel32.dll | partial | `runtime/src/k_files.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/winbase/nf-winbase-movefiletransactedw) | – | Waits | Waits |
| `MoveFileW` | kernelbase.dll, kernel32.dll | implemented | `runtime/src/k_files.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/winbase/nf-winbase-movefilew) | – | Waits | Waits |
| `MoveFileWithProgressA` | kernelbase.dll, kernel32.dll | implemented | `runtime/src/k_files.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/winbase/nf-winbase-movefilewithprogressa) | – | Waits | Waits |
| `MoveFileWithProgressW` | kernelbase.dll, kernel32.dll | implemented | `runtime/src/k_files.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/winbase/nf-winbase-movefilewithprogressw) | – | Waits | Waits |
| `MoveToEx` | gdi32.dll | implemented | `runtime/src/gdi.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/wingdi/nf-wingdi-movetoex) | – | Waits | Waits |
| `MoveWindow` | user32.dll | implemented | `runtime/src/window.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-movewindow) | – | Waits | Waits |
| `MSChapSrvChangePassword` | advapi32.dll | stub | `runtime/src/odds.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/devnotes/mschapsrvchangepassword) | – | Waits | Waits |
| `MSChapSrvChangePassword2` | advapi32.dll | stub | `runtime/src/odds.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/devnotes/mschapsrvchangepassword2) | – | Waits | Waits |
| `MsgWaitForMultipleObjects` | user32.dll | implemented | `runtime/src/user.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-msgwaitformultipleobjects) | – | Waits | Waits |
| `MsgWaitForMultipleObjectsEx` | user32.dll | implemented | `runtime/src/user.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-msgwaitformultipleobjectsex) | – | Waits | Waits |
| `MsiApplyMultiplePatchesA` | msi.dll | partial | `runtime/src/msi_main.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/msi/nf-msi-msiapplymultiplepatchesa) | – | Waits | Waits |
| `MsiApplyMultiplePatchesW` | msi.dll | partial | `runtime/src/msi_main.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/msi/nf-msi-msiapplymultiplepatchesw) | – | Waits | Waits |
| `MsiApplyPatchA` | msi.dll | implemented | `runtime/src/msi_main.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/msi/nf-msi-msiapplypatcha) | – | Waits | Waits |
| `MsiApplyPatchW` | msi.dll | implemented | `runtime/src/msi_main.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/msi/nf-msi-msiapplypatchw) | – | Waits | Waits |
| `MsiBeginTransactionA` | msi.dll | partial | `runtime/src/msi_main.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/msi/nf-msi-msibegintransactiona) | – | Waits | Waits |
| `MsiBeginTransactionW` | msi.dll | partial | `runtime/src/msi_main.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/msi/nf-msi-msibegintransactionw) | – | Waits | Waits |
| `MsiCloseAllHandles` | msi.dll | implemented | `runtime/src/msi.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/msiquery/nf-msiquery-msicloseallhandles) | – | Waits | Waits |
| `MsiCloseHandle` | msi.dll | implemented | `runtime/src/msi.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/msiquery/nf-msiquery-msiclosehandle) | – | Waits | Waits |
| `MsiCollectUserInfoA` | msi.dll | partial | `runtime/src/msi_product.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/msi/nf-msi-msicollectuserinfoa) | – | Waits | Waits |
| `MsiCollectUserInfoW` | msi.dll | partial | `runtime/src/msi_product.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/msi/nf-msi-msicollectuserinfow) | – | Waits | Waits |
| `MsiConfigureFeatureA` | msi.dll | implemented | `runtime/src/msi_main.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/msi/nf-msi-msiconfigurefeaturea) | – | Waits | Waits |
| `MsiConfigureFeatureW` | msi.dll | implemented | `runtime/src/msi_main.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/msi/nf-msi-msiconfigurefeaturew) | – | Waits | Waits |
| `MsiConfigureProductA` | msi.dll | implemented | `runtime/src/msi_main.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/msi/nf-msi-msiconfigureproducta) | – | Waits | Waits |
| `MsiConfigureProductExA` | msi.dll | implemented | `runtime/src/msi_main.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/msi/nf-msi-msiconfigureproductexa) | – | Waits | Waits |
| `MsiConfigureProductExW` | msi.dll | implemented | `runtime/src/msi_main.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/msi/nf-msi-msiconfigureproductexw) | – | Waits | Waits |
| `MsiConfigureProductW` | msi.dll | implemented | `runtime/src/msi_main.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/msi/nf-msi-msiconfigureproductw) | – | Waits | Waits |
| `MsiCreateRecord` | msi.dll | implemented | `runtime/src/msi.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/msiquery/nf-msiquery-msicreaterecord) | – | Waits | Waits |
| `MsiDatabaseCommit` | msi.dll | implemented | `runtime/src/msi.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/msiquery/nf-msiquery-msidatabasecommit) | – | Waits | Waits |
| `MsiDatabaseGetPrimaryKeysA` | msi.dll | implemented | `runtime/src/msi.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/msiquery/nf-msiquery-msidatabasegetprimarykeysa) | – | Waits | Waits |
| `MsiDatabaseGetPrimaryKeysW` | msi.dll | implemented | `runtime/src/msi.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/msiquery/nf-msiquery-msidatabasegetprimarykeysw) | – | Waits | Waits |
| `MsiDatabaseIsTablePersistentA` | msi.dll | implemented | `runtime/src/msi.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/msiquery/nf-msiquery-msidatabaseistablepersistenta) | – | Waits | Waits |
| `MsiDatabaseIsTablePersistentW` | msi.dll | implemented | `runtime/src/msi.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/msiquery/nf-msiquery-msidatabaseistablepersistentw) | – | Waits | Waits |
| `MsiDatabaseOpenViewA` | msi.dll | implemented | `runtime/src/msi.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/msiquery/nf-msiquery-msidatabaseopenviewa) | – | Waits | Waits |
| `MsiDatabaseOpenViewW` | msi.dll | implemented | `runtime/src/msi.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/msiquery/nf-msiquery-msidatabaseopenvieww) | – | Waits | Waits |
| `MsiDetermineApplicablePatchesA` | msi.dll | partial | `runtime/src/msi_main.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/msi/nf-msi-msidetermineapplicablepatchesa) | – | Waits | Waits |
| `MsiDetermineApplicablePatchesW` | msi.dll | partial | `runtime/src/msi_main.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/msi/nf-msi-msidetermineapplicablepatchesw) | – | Waits | Waits |
| `MsiDeterminePatchSequenceA` | msi.dll | partial | `runtime/src/msi_main.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/msi/nf-msi-msideterminepatchsequencea) | – | Waits | Waits |
| `MsiDeterminePatchSequenceW` | msi.dll | partial | `runtime/src/msi_main.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/msi/nf-msi-msideterminepatchsequencew) | – | Waits | Waits |
| `MsiDoActionA` | msi.dll | implemented | `runtime/src/msi.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/msiquery/nf-msiquery-msidoactiona) | – | Waits | Waits |
| `MsiDoActionW` | msi.dll | implemented | `runtime/src/msi.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/msiquery/nf-msiquery-msidoactionw) | – | Waits | Waits |
| `MsiEnableLogA` | msi.dll | implemented | `runtime/src/msi_main.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/msi/nf-msi-msienableloga) | – | Waits | Waits |
| `MsiEnableLogW` | msi.dll | implemented | `runtime/src/msi_main.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/msi/nf-msi-msienablelogw) | – | Waits | Waits |
| `MsiEndTransaction` | msi.dll | partial | `runtime/src/msi_main.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/msi/nf-msi-msiendtransaction) | – | Waits | Waits |
| `MsiEnumClientsA` | msi.dll | implemented | `runtime/src/msi_product.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/msi/nf-msi-msienumclientsa) | – | Waits | Waits |
| `MsiEnumClientsW` | msi.dll | implemented | `runtime/src/msi_product.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/msi/nf-msi-msienumclientsw) | – | Waits | Waits |
| `MsiEnumComponentQualifiersA` | msi.dll | partial | `runtime/src/msi_product.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/msi/nf-msi-msienumcomponentqualifiersa) | – | Waits | Waits |
| `MsiEnumComponentQualifiersW` | msi.dll | partial | `runtime/src/msi_product.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/msi/nf-msi-msienumcomponentqualifiersw) | – | Waits | Waits |
| `MsiEnumComponentsA` | msi.dll | implemented | `runtime/src/msi_product.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/msi/nf-msi-msienumcomponentsa) | – | Waits | Waits |
| `MsiEnumComponentsW` | msi.dll | implemented | `runtime/src/msi_product.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/msi/nf-msi-msienumcomponentsw) | – | Waits | Waits |
| `MsiEnumFeaturesA` | msi.dll | implemented | `runtime/src/msi_product.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/msi/nf-msi-msienumfeaturesa) | – | Waits | Waits |
| `MsiEnumFeaturesW` | msi.dll | implemented | `runtime/src/msi_product.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/msi/nf-msi-msienumfeaturesw) | – | Waits | Waits |
| `MsiEnumPatchesA` | msi.dll | partial | `runtime/src/msi_product.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/msi/nf-msi-msienumpatchesa) | – | Waits | Waits |
| `MsiEnumPatchesExA` | msi.dll | partial | `runtime/src/msi_product.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/msi/nf-msi-msienumpatchesexa) | – | Waits | Waits |
| `MsiEnumPatchesExW` | msi.dll | partial | `runtime/src/msi_product.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/msi/nf-msi-msienumpatchesexw) | – | Waits | Waits |
| `MsiEnumPatchesW` | msi.dll | partial | `runtime/src/msi_product.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/msi/nf-msi-msienumpatchesw) | – | Waits | Waits |
| `MsiEnumProductsA` | msi.dll | implemented | `runtime/src/msi_product.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/msi/nf-msi-msienumproductsa) | – | Waits | Waits |
| `MsiEnumProductsExA` | msi.dll | implemented | `runtime/src/msi_product.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/msi/nf-msi-msienumproductsexa) | – | Waits | Waits |
| `MsiEnumProductsExW` | msi.dll | implemented | `runtime/src/msi_product.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/msi/nf-msi-msienumproductsexw) | – | Waits | Waits |
| `MsiEnumProductsW` | msi.dll | implemented | `runtime/src/msi_product.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/msi/nf-msi-msienumproductsw) | – | Waits | Waits |
| `MsiEnumRelatedProductsA` | msi.dll | implemented | `runtime/src/msi_product.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/msi/nf-msi-msienumrelatedproductsa) | – | Waits | Waits |
| `MsiEnumRelatedProductsW` | msi.dll | implemented | `runtime/src/msi_product.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/msi/nf-msi-msienumrelatedproductsw) | – | Waits | Waits |
| `MsiEvaluateConditionA` | msi.dll | implemented | `runtime/src/msi.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/msiquery/nf-msiquery-msievaluateconditiona) | – | Waits | Waits |
| `MsiEvaluateConditionW` | msi.dll | implemented | `runtime/src/msi.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/msiquery/nf-msiquery-msievaluateconditionw) | – | Waits | Waits |
| `MsiExecStart` | msiexec.exe | implemented | `runtime/src/msi_main.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows-server/administration/windows-commands/msiexec) | – | Waits | Waits |
| `MsiExtractPatchXMLDataA` | msi.dll | partial | `runtime/src/msi_main.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/msi/nf-msi-msiextractpatchxmldataa) | – | Waits | Waits |
| `MsiExtractPatchXMLDataW` | msi.dll | partial | `runtime/src/msi_main.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/msi/nf-msi-msiextractpatchxmldataw) | – | Waits | Waits |
| `MsiFormatRecordA` | msi.dll | implemented | `runtime/src/msi.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/msiquery/nf-msiquery-msiformatrecorda) | – | Waits | Waits |
| `MsiFormatRecordW` | msi.dll | implemented | `runtime/src/msi.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/msiquery/nf-msiquery-msiformatrecordw) | – | Waits | Waits |
| `MsiGetActiveDatabase` | msi.dll | implemented | `runtime/src/msi.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/msiquery/nf-msiquery-msigetactivedatabase) | – | Waits | Waits |
| `MsiGetComponentPathA` | msi.dll | implemented | `runtime/src/msi_product.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/msi/nf-msi-msigetcomponentpatha) | – | Waits | Waits |
| `MsiGetComponentPathExA` | msi.dll | implemented | `runtime/src/msi_product.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/msi/nf-msi-msigetcomponentpathexa) | – | Waits | Waits |
| `MsiGetComponentPathExW` | msi.dll | implemented | `runtime/src/msi_product.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/msi/nf-msi-msigetcomponentpathexw) | – | Waits | Waits |
| `MsiGetComponentPathW` | msi.dll | implemented | `runtime/src/msi_product.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/msi/nf-msi-msigetcomponentpathw) | – | Waits | Waits |
| `MsiGetComponentStateA` | msi.dll | implemented | `runtime/src/msi.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/msiquery/nf-msiquery-msigetcomponentstatea) | – | Waits | Waits |
| `MsiGetComponentStateW` | msi.dll | implemented | `runtime/src/msi.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/msiquery/nf-msiquery-msigetcomponentstatew) | – | Waits | Waits |
| `MsiGetDatabaseState` | msi.dll | implemented | `runtime/src/msi.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/msiquery/nf-msiquery-msigetdatabasestate) | – | Waits | Waits |
| `MsiGetFeatureCostA` | msi.dll | implemented | `runtime/src/msi.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/msiquery/nf-msiquery-msigetfeaturecosta) | – | Waits | Waits |
| `MsiGetFeatureCostW` | msi.dll | implemented | `runtime/src/msi.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/msiquery/nf-msiquery-msigetfeaturecostw) | – | Waits | Waits |
| `MsiGetFeatureInfoA` | msi.dll | implemented | `runtime/src/msi.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/msiquery/nf-msiquery-msigetfeatureinfoa) | – | Waits | Waits |
| `MsiGetFeatureInfoW` | msi.dll | implemented | `runtime/src/msi.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/msiquery/nf-msiquery-msigetfeatureinfow) | – | Waits | Waits |
| `MsiGetFeatureStateA` | msi.dll | implemented | `runtime/src/msi.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/msiquery/nf-msiquery-msigetfeaturestatea) | – | Waits | Waits |
| `MsiGetFeatureStateW` | msi.dll | implemented | `runtime/src/msi.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/msiquery/nf-msiquery-msigetfeaturestatew) | – | Waits | Waits |
| `MsiGetFeatureUsageA` | msi.dll | partial | `runtime/src/msi_product.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/msi/nf-msi-msigetfeatureusagea) | – | Waits | Waits |
| `MsiGetFeatureUsageW` | msi.dll | partial | `runtime/src/msi_product.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/msi/nf-msi-msigetfeatureusagew) | – | Waits | Waits |
| `MsiGetFeatureValidStatesA` | msi.dll | implemented | `runtime/src/msi.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/msiquery/nf-msiquery-msigetfeaturevalidstatesa) | – | Waits | Waits |
| `MsiGetFeatureValidStatesW` | msi.dll | implemented | `runtime/src/msi.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/msiquery/nf-msiquery-msigetfeaturevalidstatesw) | – | Waits | Waits |
| `MsiGetFileHashA` | msi.dll | implemented | `runtime/src/msi_product.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/msi/nf-msi-msigetfilehasha) | – | Waits | Waits |
| `MsiGetFileHashW` | msi.dll | implemented | `runtime/src/msi_product.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/msi/nf-msi-msigetfilehashw) | – | Waits | Waits |
| `MsiGetFileVersionA` | msi.dll | implemented | `runtime/src/msi_product.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/msi/nf-msi-msigetfileversiona) | – | Waits | Waits |
| `MsiGetFileVersionW` | msi.dll | implemented | `runtime/src/msi_product.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/msi/nf-msi-msigetfileversionw) | – | Waits | Waits |
| `MsiGetLanguage` | msi.dll | implemented | `runtime/src/msi.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/msiquery/nf-msiquery-msigetlanguage) | – | Waits | Waits |
| `MsiGetLastErrorRecord` | msi.dll | implemented | `runtime/src/msi.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/msiquery/nf-msiquery-msigetlasterrorrecord) | – | Waits | Waits |
| `MsiGetMode` | msi.dll | implemented | `runtime/src/msi.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/msiquery/nf-msiquery-msigetmode) | – | Waits | Waits |
| `MsiGetPatchInfoA` | msi.dll | partial | `runtime/src/msi_product.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/msi/nf-msi-msigetpatchinfoa) | – | Waits | Waits |
| `MsiGetPatchInfoExA` | msi.dll | partial | `runtime/src/msi_product.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/msi/nf-msi-msigetpatchinfoexa) | – | Waits | Waits |
| `MsiGetPatchInfoExW` | msi.dll | partial | `runtime/src/msi_product.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/msi/nf-msi-msigetpatchinfoexw) | – | Waits | Waits |
| `MsiGetPatchInfoW` | msi.dll | partial | `runtime/src/msi_product.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/msi/nf-msi-msigetpatchinfow) | – | Waits | Waits |
| `MsiGetProductCodeA` | msi.dll | implemented | `runtime/src/msi_product.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/msi/nf-msi-msigetproductcodea) | – | Waits | Waits |
| `MsiGetProductCodeW` | msi.dll | implemented | `runtime/src/msi_product.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/msi/nf-msi-msigetproductcodew) | – | Waits | Waits |
| `MsiGetProductInfoA` | msi.dll | implemented | `runtime/src/msi_product.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/msi/nf-msi-msigetproductinfoa) | – | Waits | Waits |
| `MsiGetProductInfoExA` | msi.dll | implemented | `runtime/src/msi_product.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/msi/nf-msi-msigetproductinfoexa) | – | Waits | Waits |
| `MsiGetProductInfoExW` | msi.dll | implemented | `runtime/src/msi_product.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/msi/nf-msi-msigetproductinfoexw) | – | Waits | Waits |
| `MsiGetProductInfoW` | msi.dll | implemented | `runtime/src/msi_product.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/msi/nf-msi-msigetproductinfow) | – | Waits | Waits |
| `MsiGetProductPropertyA` | msi.dll | implemented | `runtime/src/msi.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/msiquery/nf-msiquery-msigetproductpropertya) | – | Waits | Waits |
| `MsiGetProductPropertyW` | msi.dll | implemented | `runtime/src/msi.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/msiquery/nf-msiquery-msigetproductpropertyw) | – | Waits | Waits |
| `MsiGetPropertyA` | msi.dll | implemented | `runtime/src/msi.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/msiquery/nf-msiquery-msigetpropertya) | – | Waits | Waits |
| `MsiGetPropertyW` | msi.dll | implemented | `runtime/src/msi.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/msiquery/nf-msiquery-msigetpropertyw) | – | Waits | Waits |
| `MsiGetShortcutTargetA` | msi.dll | partial | `runtime/src/msi_product.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/msi/nf-msi-msigetshortcuttargeta) | – | Waits | Waits |
| `MsiGetShortcutTargetW` | msi.dll | partial | `runtime/src/msi_product.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/msi/nf-msi-msigetshortcuttargetw) | – | Waits | Waits |
| `MsiGetSourcePathA` | msi.dll | implemented | `runtime/src/msi.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/msiquery/nf-msiquery-msigetsourcepatha) | – | Waits | Waits |
| `MsiGetSourcePathW` | msi.dll | implemented | `runtime/src/msi.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/msiquery/nf-msiquery-msigetsourcepathw) | – | Waits | Waits |
| `MsiGetSummaryInformationA` | msi.dll | implemented | `runtime/src/msi.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/msiquery/nf-msiquery-msigetsummaryinformationa) | – | Waits | Waits |
| `MsiGetSummaryInformationW` | msi.dll | implemented | `runtime/src/msi.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/msiquery/nf-msiquery-msigetsummaryinformationw) | – | Waits | Waits |
| `MsiGetTargetPathA` | msi.dll | implemented | `runtime/src/msi.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/msiquery/nf-msiquery-msigettargetpatha) | – | Waits | Waits |
| `MsiGetTargetPathW` | msi.dll | implemented | `runtime/src/msi.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/msiquery/nf-msiquery-msigettargetpathw) | – | Waits | Waits |
| `MsiGetUserInfoA` | msi.dll | implemented | `runtime/src/msi_product.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/msi/nf-msi-msigetuserinfoa) | – | Waits | Waits |
| `MsiGetUserInfoW` | msi.dll | implemented | `runtime/src/msi_product.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/msi/nf-msi-msigetuserinfow) | – | Waits | Waits |
| `MsiInstallProductA` | msi.dll | implemented | `runtime/src/msi_main.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/msi/nf-msi-msiinstallproducta) | – | Waits | Waits |
| `MsiInstallProductW` | msi.dll | implemented | `runtime/src/msi_main.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/msi/nf-msi-msiinstallproductw) | – | Waits | Waits |
| `MsiIsProductElevatedA` | msi.dll | implemented | `runtime/src/msi_product.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/msi/nf-msi-msiisproductelevateda) | – | Waits | Waits |
| `MsiIsProductElevatedW` | msi.dll | implemented | `runtime/src/msi_product.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/msi/nf-msi-msiisproductelevatedw) | – | Waits | Waits |
| `MsiJoinTransaction` | msi.dll | partial | `runtime/src/msi_main.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/msi/nf-msi-msijointransaction) | – | Waits | Waits |
| `MsiLocateComponentA` | msi.dll | implemented | `runtime/src/msi_product.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/msi/nf-msi-msilocatecomponenta) | – | Waits | Waits |
| `MsiLocateComponentW` | msi.dll | implemented | `runtime/src/msi_product.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/msi/nf-msi-msilocatecomponentw) | – | Waits | Waits |
| `MsiOpenDatabaseA` | msi.dll | implemented | `runtime/src/msi.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/msiquery/nf-msiquery-msiopendatabasea) | – | Waits | Waits |
| `MsiOpenDatabaseW` | msi.dll | implemented | `runtime/src/msi.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/msiquery/nf-msiquery-msiopendatabasew) | – | Waits | Waits |
| `MsiOpenPackageA` | msi.dll | implemented | `runtime/src/msi.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/msiquery/nf-msiquery-msiopenpackagea) | – | Waits | Waits |
| `MsiOpenPackageExA` | msi.dll | partial | `runtime/src/msi.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/msiquery/nf-msiquery-msiopenpackageexa) | – | Waits | Waits |
| `MsiOpenPackageExW` | msi.dll | partial | `runtime/src/msi.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/msiquery/nf-msiquery-msiopenpackageexw) | – | Waits | Waits |
| `MsiOpenPackageW` | msi.dll | implemented | `runtime/src/msi.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/msiquery/nf-msiquery-msiopenpackagew) | – | Waits | Waits |
| `MsiOpenProductA` | msi.dll | implemented | `runtime/src/msi.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/msiquery/nf-msiquery-msiopenproducta) | – | Waits | Waits |
| `MsiOpenProductW` | msi.dll | implemented | `runtime/src/msi.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/msiquery/nf-msiquery-msiopenproductw) | – | Waits | Waits |
| `MsiProcessMessage` | msi.dll | implemented | `runtime/src/msi.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/msiquery/nf-msiquery-msiprocessmessage) | – | Waits | Waits |
| `MsiProvideComponentA` | msi.dll | partial | `runtime/src/msi_product.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/msi/nf-msi-msiprovidecomponenta) | – | Waits | Waits |
| `MsiProvideComponentW` | msi.dll | partial | `runtime/src/msi_product.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/msi/nf-msi-msiprovidecomponentw) | – | Waits | Waits |
| `MsiProvideQualifiedComponentA` | msi.dll | partial | `runtime/src/msi_product.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/msi/nf-msi-msiprovidequalifiedcomponenta) | – | Waits | Waits |
| `MsiProvideQualifiedComponentW` | msi.dll | partial | `runtime/src/msi_product.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/msi/nf-msi-msiprovidequalifiedcomponentw) | – | Waits | Waits |
| `MsiQueryFeatureStateA` | msi.dll | implemented | `runtime/src/msi_product.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/msi/nf-msi-msiqueryfeaturestatea) | – | Waits | Waits |
| `MsiQueryFeatureStateExA` | msi.dll | implemented | `runtime/src/msi_product.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/msi/nf-msi-msiqueryfeaturestateexa) | – | Waits | Waits |
| `MsiQueryFeatureStateExW` | msi.dll | implemented | `runtime/src/msi_product.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/msi/nf-msi-msiqueryfeaturestateexw) | – | Waits | Waits |
| `MsiQueryFeatureStateW` | msi.dll | implemented | `runtime/src/msi_product.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/msi/nf-msi-msiqueryfeaturestatew) | – | Waits | Waits |
| `MsiQueryProductStateA` | msi.dll | implemented | `runtime/src/msi_product.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/msi/nf-msi-msiqueryproductstatea) | – | Waits | Waits |
| `MsiQueryProductStateW` | msi.dll | implemented | `runtime/src/msi_product.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/msi/nf-msi-msiqueryproductstatew) | – | Waits | Waits |
| `MsiRecordClearData` | msi.dll | implemented | `runtime/src/msi.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/msiquery/nf-msiquery-msirecordcleardata) | – | Waits | Waits |
| `MsiRecordDataSize` | msi.dll | implemented | `runtime/src/msi.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/msiquery/nf-msiquery-msirecorddatasize) | – | Waits | Waits |
| `MsiRecordGetFieldCount` | msi.dll | implemented | `runtime/src/msi.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/msiquery/nf-msiquery-msirecordgetfieldcount) | – | Waits | Waits |
| `MsiRecordGetInteger` | msi.dll | implemented | `runtime/src/msi.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/msiquery/nf-msiquery-msirecordgetinteger) | – | Waits | Waits |
| `MsiRecordGetStringA` | msi.dll | implemented | `runtime/src/msi.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/msiquery/nf-msiquery-msirecordgetstringa) | – | Waits | Waits |
| `MsiRecordGetStringW` | msi.dll | implemented | `runtime/src/msi.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/msiquery/nf-msiquery-msirecordgetstringw) | – | Waits | Waits |
| `MsiRecordIsNull` | msi.dll | implemented | `runtime/src/msi.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/msiquery/nf-msiquery-msirecordisnull) | – | Waits | Waits |
| `MsiRecordReadStream` | msi.dll | implemented | `runtime/src/msi.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/msiquery/nf-msiquery-msirecordreadstream) | – | Waits | Waits |
| `MsiRecordSetInteger` | msi.dll | implemented | `runtime/src/msi.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/msiquery/nf-msiquery-msirecordsetinteger) | – | Waits | Waits |
| `MsiRecordSetStreamA` | msi.dll | implemented | `runtime/src/msi.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/msiquery/nf-msiquery-msirecordsetstreama) | – | Waits | Waits |
| `MsiRecordSetStreamW` | msi.dll | implemented | `runtime/src/msi.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/msiquery/nf-msiquery-msirecordsetstreamw) | – | Waits | Waits |
| `MsiRecordSetStringA` | msi.dll | implemented | `runtime/src/msi.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/msiquery/nf-msiquery-msirecordsetstringa) | – | Waits | Waits |
| `MsiRecordSetStringW` | msi.dll | implemented | `runtime/src/msi.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/msiquery/nf-msiquery-msirecordsetstringw) | – | Waits | Waits |
| `MsiReinstallFeatureA` | msi.dll | implemented | `runtime/src/msi_main.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/msi/nf-msi-msireinstallfeaturea) | – | Waits | Waits |
| `MsiReinstallFeatureW` | msi.dll | implemented | `runtime/src/msi_main.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/msi/nf-msi-msireinstallfeaturew) | – | Waits | Waits |
| `MsiReinstallProductA` | msi.dll | implemented | `runtime/src/msi_main.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/msi/nf-msi-msireinstallproducta) | – | Waits | Waits |
| `MsiReinstallProductW` | msi.dll | implemented | `runtime/src/msi_main.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/msi/nf-msi-msireinstallproductw) | – | Waits | Waits |
| `MsiRemovePatchesA` | msi.dll | partial | `runtime/src/msi_main.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/msi/nf-msi-msiremovepatchesa) | – | Waits | Waits |
| `MsiRemovePatchesW` | msi.dll | partial | `runtime/src/msi_main.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/msi/nf-msi-msiremovepatchesw) | – | Waits | Waits |
| `MsiSequenceA` | msi.dll | implemented | `runtime/src/msi.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/msiquery/nf-msiquery-msisequencea) | – | Waits | Waits |
| `MsiSequenceW` | msi.dll | implemented | `runtime/src/msi.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/msiquery/nf-msiquery-msisequencew) | – | Waits | Waits |
| `MsiSetComponentStateA` | msi.dll | implemented | `runtime/src/msi.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/msiquery/nf-msiquery-msisetcomponentstatea) | – | Waits | Waits |
| `MsiSetComponentStateW` | msi.dll | implemented | `runtime/src/msi.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/msiquery/nf-msiquery-msisetcomponentstatew) | – | Waits | Waits |
| `MsiSetExternalUIA` | msi.dll | implemented | `runtime/src/msi_main.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/msi/nf-msi-msisetexternaluia) | – | Waits | Waits |
| `MsiSetExternalUIRecord` | msi.dll | implemented | `runtime/src/msi_main.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/msi/nf-msi-msisetexternaluirecord) | – | Waits | Waits |
| `MsiSetExternalUIW` | msi.dll | implemented | `runtime/src/msi_main.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/msi/nf-msi-msisetexternaluiw) | – | Waits | Waits |
| `MsiSetFeatureStateA` | msi.dll | implemented | `runtime/src/msi.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/msiquery/nf-msiquery-msisetfeaturestatea) | – | Waits | Waits |
| `MsiSetFeatureStateW` | msi.dll | implemented | `runtime/src/msi.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/msiquery/nf-msiquery-msisetfeaturestatew) | – | Waits | Waits |
| `MsiSetInstallLevel` | msi.dll | implemented | `runtime/src/msi.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/msiquery/nf-msiquery-msisetinstalllevel) | – | Waits | Waits |
| `MsiSetInternalUI` | msi.dll | implemented | `runtime/src/msi_main.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/msi/nf-msi-msisetinternalui) | – | Waits | Waits |
| `MsiSetMode` | msi.dll | implemented | `runtime/src/msi.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/msiquery/nf-msiquery-msisetmode) | – | Waits | Waits |
| `MsiSetPropertyA` | msi.dll | implemented | `runtime/src/msi.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/msiquery/nf-msiquery-msisetpropertya) | – | Waits | Waits |
| `MsiSetPropertyW` | msi.dll | implemented | `runtime/src/msi.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/msiquery/nf-msiquery-msisetpropertyw) | – | Waits | Waits |
| `MsiSetTargetPathA` | msi.dll | implemented | `runtime/src/msi.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/msiquery/nf-msiquery-msisettargetpatha) | – | Waits | Waits |
| `MsiSetTargetPathW` | msi.dll | implemented | `runtime/src/msi.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/msiquery/nf-msiquery-msisettargetpathw) | – | Waits | Waits |
| `MsiSourceListAddMediaDiskA` | msi.dll | partial | `runtime/src/msi_product.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/msi/nf-msi-msisourcelistaddmediadiska) | – | Waits | Waits |
| `MsiSourceListAddMediaDiskW` | msi.dll | partial | `runtime/src/msi_product.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/msi/nf-msi-msisourcelistaddmediadiskw) | – | Waits | Waits |
| `MsiSourceListAddSourceA` | msi.dll | partial | `runtime/src/msi_product.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/msi/nf-msi-msisourcelistaddsourcea) | – | Waits | Waits |
| `MsiSourceListAddSourceExA` | msi.dll | partial | `runtime/src/msi_product.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/msi/nf-msi-msisourcelistaddsourceexa) | – | Waits | Waits |
| `MsiSourceListAddSourceExW` | msi.dll | partial | `runtime/src/msi_product.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/msi/nf-msi-msisourcelistaddsourceexw) | – | Waits | Waits |
| `MsiSourceListAddSourceW` | msi.dll | partial | `runtime/src/msi_product.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/msi/nf-msi-msisourcelistaddsourcew) | – | Waits | Waits |
| `MsiSourceListClearAllA` | msi.dll | partial | `runtime/src/msi_product.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/msi/nf-msi-msisourcelistclearalla) | – | Waits | Waits |
| `MsiSourceListClearAllW` | msi.dll | partial | `runtime/src/msi_product.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/msi/nf-msi-msisourcelistclearallw) | – | Waits | Waits |
| `MsiSourceListEnumSourcesA` | msi.dll | partial | `runtime/src/msi_product.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/msi/nf-msi-msisourcelistenumsourcesa) | – | Waits | Waits |
| `MsiSourceListEnumSourcesW` | msi.dll | partial | `runtime/src/msi_product.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/msi/nf-msi-msisourcelistenumsourcesw) | – | Waits | Waits |
| `MsiSourceListForceResolutionA` | msi.dll | partial | `runtime/src/msi_product.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/msi/nf-msi-msisourcelistforceresolutiona) | – | Waits | Waits |
| `MsiSourceListForceResolutionW` | msi.dll | partial | `runtime/src/msi_product.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/msi/nf-msi-msisourcelistforceresolutionw) | – | Waits | Waits |
| `MsiSourceListGetInfoA` | msi.dll | partial | `runtime/src/msi_product.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/msi/nf-msi-msisourcelistgetinfoa) | – | Waits | Waits |
| `MsiSourceListGetInfoW` | msi.dll | partial | `runtime/src/msi_product.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/msi/nf-msi-msisourcelistgetinfow) | – | Waits | Waits |
| `MsiSourceListSetInfoA` | msi.dll | partial | `runtime/src/msi_product.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/msi/nf-msi-msisourcelistsetinfoa) | – | Waits | Waits |
| `MsiSourceListSetInfoW` | msi.dll | partial | `runtime/src/msi_product.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/msi/nf-msi-msisourcelistsetinfow) | – | Waits | Waits |
| `MsiSummaryInfoGetPropertyA` | msi.dll | implemented | `runtime/src/msi.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/msiquery/nf-msiquery-msisummaryinfogetpropertya) | – | Waits | Waits |
| `MsiSummaryInfoGetPropertyCount` | msi.dll | implemented | `runtime/src/msi.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/msiquery/nf-msiquery-msisummaryinfogetpropertycount) | – | Waits | Waits |
| `MsiSummaryInfoGetPropertyW` | msi.dll | implemented | `runtime/src/msi.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/msiquery/nf-msiquery-msisummaryinfogetpropertyw) | – | Waits | Waits |
| `MsiSummaryInfoPersist` | msi.dll | implemented | `runtime/src/msi.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/msiquery/nf-msiquery-msisummaryinfopersist) | – | Waits | Waits |
| `MsiSummaryInfoSetPropertyA` | msi.dll | implemented | `runtime/src/msi.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/msiquery/nf-msiquery-msisummaryinfosetpropertya) | – | Waits | Waits |
| `MsiSummaryInfoSetPropertyW` | msi.dll | implemented | `runtime/src/msi.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/msiquery/nf-msiquery-msisummaryinfosetpropertyw) | – | Waits | Waits |
| `MsiUseFeatureA` | msi.dll | partial | `runtime/src/msi_product.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/msi/nf-msi-msiusefeaturea) | – | Waits | Waits |
| `MsiUseFeatureExA` | msi.dll | partial | `runtime/src/msi_product.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/msi/nf-msi-msiusefeatureexa) | – | Waits | Waits |
| `MsiUseFeatureExW` | msi.dll | partial | `runtime/src/msi_product.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/msi/nf-msi-msiusefeatureexw) | – | Waits | Waits |
| `MsiUseFeatureW` | msi.dll | partial | `runtime/src/msi_product.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/msi/nf-msi-msiusefeaturew) | – | Waits | Waits |
| `MsiVerifyDiskSpace` | msi.dll | partial | `runtime/src/msi.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/msiquery/nf-msiquery-msiverifydiskspace) | – | Waits | Waits |
| `MsiVerifyPackageA` | msi.dll | implemented | `runtime/src/msi_product.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/msi/nf-msi-msiverifypackagea) | – | Waits | Waits |
| `MsiVerifyPackageW` | msi.dll | implemented | `runtime/src/msi_product.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/msi/nf-msi-msiverifypackagew) | – | Waits | Waits |
| `MsiViewClose` | msi.dll | implemented | `runtime/src/msi.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/msiquery/nf-msiquery-msiviewclose) | – | Waits | Waits |
| `MsiViewExecute` | msi.dll | implemented | `runtime/src/msi.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/msiquery/nf-msiquery-msiviewexecute) | – | Waits | Waits |
| `MsiViewFetch` | msi.dll | implemented | `runtime/src/msi.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/msiquery/nf-msiquery-msiviewfetch) | – | Waits | Waits |
| `MsiViewGetColumnInfo` | msi.dll | implemented | `runtime/src/msi.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/msiquery/nf-msiquery-msiviewgetcolumninfo) | – | Waits | Waits |
| `MsiViewGetErrorA` | msi.dll | partial | `runtime/src/msi.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/msiquery/nf-msiquery-msiviewgeterrora) | – | Waits | Waits |
| `MsiViewGetErrorW` | msi.dll | partial | `runtime/src/msi.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/msiquery/nf-msiquery-msiviewgeterrorw) | – | Waits | Waits |
| `MsiViewModify` | msi.dll | partial | `runtime/src/msi.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/msiquery/nf-msiquery-msiviewmodify) | – | Waits | Waits |
| `MulDiv` | kernelbase.dll, kernel32.dll | implemented | `runtime/src/k_base.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/winbase/nf-winbase-muldiv) | 6 fields | Waits | Waits |
| `MultiByteToWideChar` | kernelbase.dll, kernel32.dll | implemented | `runtime/src/k_text.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/stringapiset/nf-stringapiset-multibytetowidechar) | 23 fields | Waits | Waits |
| `MultinetGetConnectionPerformanceA` | mpr.dll | stub | `runtime/src/inet.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/winnetwk/nf-winnetwk-multinetgetconnectionperformancea) | – | Waits | Waits |
| `MultinetGetConnectionPerformanceW` | mpr.dll | stub | `runtime/src/inet.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/winnetwk/nf-winnetwk-multinetgetconnectionperformancew) | – | Waits | Waits |
