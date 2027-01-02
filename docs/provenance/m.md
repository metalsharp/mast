<sub>[Mast](../../README.md) / [Docs](../../README.md#docs) / [Provenance](../../PROVENANCE.md) / M</sub>

# Provenance: M

[A](a.md) · [B](b.md) · [C](c.md) · [D](d.md) · [E](e.md) · [F](f.md) · [G](g.md) · [H](h.md) · [I](i.md) · [J](j.md) · [K](k.md) · [L](l.md) · [M](m.md) · [N](n.md) · [O](o.md) · [P](p.md) · [Q](q.md) · [R](r.md) · [S](s.md) · [T](t.md) · [U](u.md) · [V](v.md) · [W](w.md) · [X](x.md) · [Y](y.md) · [Z](z.md) · [Other](other.md)

Made by `tools/signatures.py provenance`. [PROVENANCE.md](../../PROVENANCE.md) says what the columns mean.

| Function | DLLs | Status | Code | Written from | Conformance tests | Review | Scan |
| --- | --- | --- | --- | --- | --- | --- | --- |
| `MailToProtocolHandler` | url.dll | implemented | `runtime/src/url.rt` | no page of its own | – | Waits | Waits |
| `MakeAbsoluteSD` | advapi32.dll | implemented | `runtime/src/security.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/securitybaseapi/nf-securitybaseapi-makeabsolutesd) | – | Waits | Waits |
| `MakeDragList` | comctl32.dll | implemented | `runtime/src/common.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/commctrl/nf-commctrl-makedraglist) | – | Waits | Waits |
| `MakeSelfRelativeSD` | advapi32.dll | implemented | `runtime/src/security.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/securitybaseapi/nf-securitybaseapi-makeselfrelativesd) | – | Waits | Waits |
| `MakeSignature` | secur32.dll | stub | `runtime/src/sspi.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/sspi/nf-sspi-makesignature) | – | Waits | Waits |
| `MakeSureDirectoryPathExists` | dbghelp.dll | implemented | `runtime/src/sys_rest.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/dbghelp/nf-dbghelp-makesuredirectorypathexists) | – | Waits | Waits |
| `malloc` | ucrtbase.dll, msvcrt.dll, msvcr100.dll, msvcr110.dll, msvcr120.dll, msvcr80.dll, msvcr90.dll | implemented | `runtime/src/crt.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/cpp/c-runtime-library/reference/malloc) | 2 fields | Waits | Waits |
| `MapAndLoad` | imagehlp.dll | partial | `runtime/src/images.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/imagehlp/nf-imagehlp-mapandload) | – | Waits | Waits |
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
| `MastAddrInfoEx` | ws2_32.dll | implemented | `runtime/src/net_more.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/winsock2/nf-winsock2-mastaddrinfoex) | – | Waits | Waits |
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
| `MastAx_Activated` | atl.dll | implemented | `runtime/src/atl.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/oleidl/nf-oleidl-ioleinplacesite-oninplaceactivate) | – | Waits | Waits |
| `MastAx_ControlKey` | atl.dll | implemented | `runtime/src/atl.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/ocidl/nf-ocidl-iolecontrolsite-translateaccelerator) | – | Waits | Waits |
| `MastAx_Deactivated` | atl.dll | implemented | `runtime/src/atl.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/oleidl/nf-oleidl-ioleinplacesite-oninplacedeactivate) | – | Waits | Waits |
| `MastAx_Fine1` | atl.dll | implemented | `runtime/src/atl.rt` | no page of its own | – | Waits | Waits |
| `MastAx_Fine2` | atl.dll | implemented | `runtime/src/atl.rt` | no page of its own | – | Waits | Waits |
| `MastAx_FrameKey` | atl.dll | implemented | `runtime/src/atl.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/oleidl/nf-oleidl-ioleinplaceframe-translateaccelerator) | – | Waits | Waits |
| `MastAx_GetBorder` | atl.dll | implemented | `runtime/src/atl.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/oleidl/nf-oleidl-ioleinplaceuiwindow-getborder) | – | Waits | Waits |
| `MastAx_GetContainer` | atl.dll | implemented | `runtime/src/atl.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/oleidl/nf-oleidl-ioleclientsite-getcontainer) | – | Waits | Waits |
| `MastAx_GetExtendedControl` | atl.dll | implemented | `runtime/src/atl.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/ocidl/nf-ocidl-iolecontrolsite-getextendedcontrol) | – | Waits | Waits |
| `MastAx_GetIDsOfNames` | atl.dll | implemented | `runtime/src/atl.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/oaidl/nf-oaidl-idispatch-getidsofnames) | – | Waits | Waits |
| `MastAx_GetMoniker` | atl.dll | implemented | `runtime/src/atl.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/oleidl/nf-oleidl-ioleclientsite-getmoniker) | – | Waits | Waits |
| `MastAx_GetTypeInfo` | atl.dll | implemented | `runtime/src/atl.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/oaidl/nf-oaidl-idispatch-gettypeinfo) | – | Waits | Waits |
| `MastAx_GetTypeInfoCount` | atl.dll | implemented | `runtime/src/atl.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/oaidl/nf-oaidl-idispatch-gettypeinfocount) | – | Waits | Waits |
| `MastAx_GetWindow` | atl.dll | implemented | `runtime/src/atl.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/oleidl/nf-oleidl-iolewindow-getwindow) | – | Waits | Waits |
| `MastAx_GetWindowContext` | atl.dll | implemented | `runtime/src/atl.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/oleidl/nf-oleidl-ioleinplacesite-getwindowcontext) | – | Waits | Waits |
| `MastAx_InsertMenus` | atl.dll | implemented | `runtime/src/atl.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/oleidl/nf-oleidl-ioleinplaceframe-insertmenus) | – | Waits | Waits |
| `MastAx_Invoke` | atl.dll | implemented | `runtime/src/atl.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/com/ambient-properties) | – | Waits | Waits |
| `MastAx_None1` | atl.dll | implemented | `runtime/src/atl.rt` | no page of its own | – | Waits | Waits |
| `MastAx_None2` | atl.dll | implemented | `runtime/src/atl.rt` | no page of its own | – | Waits | Waits |
| `MastAx_OnPosRectChange` | atl.dll | implemented | `runtime/src/atl.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/oleidl/nf-oleidl-ioleinplacesite-onposrectchange) | – | Waits | Waits |
| `MastAx_Proc` | atl.dll | implemented | `runtime/src/atl.rt` | no page of its own | – | Waits | Waits |
| `MastAx_RequestBorderSpace` | atl.dll | implemented | `runtime/src/atl.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/oleidl/nf-oleidl-ioleinplaceuiwindow-requestborderspace) | – | Waits | Waits |
| `MastAx_Scroll` | atl.dll | implemented | `runtime/src/atl.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/oleidl/nf-oleidl-ioleinplacesite-scroll) | – | Waits | Waits |
| `MastAx_SetActiveObject` | atl.dll | implemented | `runtime/src/atl.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/oleidl/nf-oleidl-ioleinplaceuiwindow-setactiveobject) | – | Waits | Waits |
| `MastAx_SetBorderSpace` | atl.dll | implemented | `runtime/src/atl.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/oleidl/nf-oleidl-ioleinplaceuiwindow-setborderspace) | – | Waits | Waits |
| `MastAx_SetMenu` | atl.dll | implemented | `runtime/src/atl.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/oleidl/nf-oleidl-ioleinplaceframe-setmenu) | – | Waits | Waits |
| `MastAx_TransformCoords` | atl.dll | implemented | `runtime/src/atl.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/ocidl/nf-ocidl-iolecontrolsite-transformcoords) | – | Waits | Waits |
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
| `MastBlanket_CopyProxy` | ole32.dll | implemented | `runtime/src/remote.rt` | no page of its own | – | Waits | Waits |
| `MastBlanket_QueryBlanket` | ole32.dll | implemented | `runtime/src/remote.rt` | no page of its own | – | Waits | Waits |
| `MastBlanket_SetBlanket` | ole32.dll | implemented | `runtime/src/remote.rt` | no page of its own | – | Waits | Waits |
| `MastBlob_GetBufferPointer` | ole32.dll | implemented | `runtime/src/d3dcompiler.rt` | no page of its own | – | Waits | Waits |
| `MastBlob_GetBufferSize` | ole32.dll | implemented | `runtime/src/d3dcompiler.rt` | no page of its own | – | Waits | Waits |
| `MastBrowseProc` | shell32.dll | implemented | `runtime/src/folders.rt` | no page of its own | – | Waits | Waits |
| `MastButtonProc` | user32.dll | implemented | `runtime/src/controls.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-mastbuttonproc) | – | Waits | Waits |
| `MastCallbackReturn` | ntdll.dll | implemented | x86 code | guest code, see `signatures/guest.s` | – | Waits | Waits |
| `MastCallCatch` | ntdll.dll | implemented | `runtime/src/cxx.rt` | no page of its own | – | Waits | Waits |
| `MastChannel_FreeBuffer` | ole32.dll | implemented | `runtime/src/remote.rt` | no page of its own | – | Waits | Waits |
| `MastChannel_GetBuffer` | ole32.dll | implemented | `runtime/src/remote.rt` | no page of its own | – | Waits | Waits |
| `MastChannel_GetDestCtx` | ole32.dll | implemented | `runtime/src/remote.rt` | no page of its own | – | Waits | Waits |
| `MastChannel_IsConnected` | ole32.dll | implemented | `runtime/src/remote.rt` | no page of its own | – | Waits | Waits |
| `MastChannel_SendReceive` | ole32.dll | implemented | `runtime/src/remote.rt` | no page of its own | – | Waits | Waits |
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
| `MastCollection_AddFromArray` | shell32.dll | implemented | `runtime/src/shellobjects.rt` | no page of its own | – | Waits | Waits |
| `MastCollection_AddObject` | shell32.dll | implemented | `runtime/src/shellobjects.rt` | no page of its own | – | Waits | Waits |
| `MastCollection_Clear` | shell32.dll | implemented | `runtime/src/shellobjects.rt` | no page of its own | – | Waits | Waits |
| `MastCollection_GetAt` | shell32.dll | implemented | `runtime/src/shellobjects.rt` | no page of its own | – | Waits | Waits |
| `MastCollection_GetCount` | shell32.dll | implemented | `runtime/src/shellobjects.rt` | no page of its own | – | Waits | Waits |
| `MastCollection_RemoveObjectAt` | shell32.dll | implemented | `runtime/src/shellobjects.rt` | no page of its own | – | Waits | Waits |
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
| `MastDc_A0` | dcomp.dll | partial | `runtime/src/dcomp.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/dcomp/nf-dcomp-idcompositionvisual-setoffsetx(idcompositionanimation)) | – | Waits | Waits |
| `MastDc_A1` | dcomp.dll | partial | `runtime/src/dcomp.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/dcomp/nf-dcomp-idcompositionvisual-setoffsetx(idcompositionanimation)) | – | Waits | Waits |
| `MastDc_A10` | dcomp.dll | partial | `runtime/src/dcomp.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/dcomp/nf-dcomp-idcompositionvisual-setoffsetx(idcompositionanimation)) | – | Waits | Waits |
| `MastDc_A11` | dcomp.dll | partial | `runtime/src/dcomp.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/dcomp/nf-dcomp-idcompositionvisual-setoffsetx(idcompositionanimation)) | – | Waits | Waits |
| `MastDc_A2` | dcomp.dll | partial | `runtime/src/dcomp.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/dcomp/nf-dcomp-idcompositionvisual-setoffsetx(idcompositionanimation)) | – | Waits | Waits |
| `MastDc_A3` | dcomp.dll | partial | `runtime/src/dcomp.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/dcomp/nf-dcomp-idcompositionvisual-setoffsetx(idcompositionanimation)) | – | Waits | Waits |
| `MastDc_A4` | dcomp.dll | partial | `runtime/src/dcomp.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/dcomp/nf-dcomp-idcompositionvisual-setoffsetx(idcompositionanimation)) | – | Waits | Waits |
| `MastDc_A5` | dcomp.dll | partial | `runtime/src/dcomp.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/dcomp/nf-dcomp-idcompositionvisual-setoffsetx(idcompositionanimation)) | – | Waits | Waits |
| `MastDc_A6` | dcomp.dll | partial | `runtime/src/dcomp.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/dcomp/nf-dcomp-idcompositionvisual-setoffsetx(idcompositionanimation)) | – | Waits | Waits |
| `MastDc_A7` | dcomp.dll | partial | `runtime/src/dcomp.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/dcomp/nf-dcomp-idcompositionvisual-setoffsetx(idcompositionanimation)) | – | Waits | Waits |
| `MastDc_A8` | dcomp.dll | partial | `runtime/src/dcomp.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/dcomp/nf-dcomp-idcompositionvisual-setoffsetx(idcompositionanimation)) | – | Waits | Waits |
| `MastDc_A9` | dcomp.dll | partial | `runtime/src/dcomp.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/dcomp/nf-dcomp-idcompositionvisual-setoffsetx(idcompositionanimation)) | – | Waits | Waits |
| `MastDc_AddCubic` | dcomp.dll | partial | `runtime/src/dcomp.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/dcomp/nf-dcomp-idcompositionanimation-addcubic) | – | Waits | Waits |
| `MastDc_AddRepeat` | dcomp.dll | partial | `runtime/src/dcomp.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/dcomp/nf-dcomp-idcompositionanimation-addrepeat) | – | Waits | Waits |
| `MastDc_AddSinusoidal` | dcomp.dll | partial | `runtime/src/dcomp.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/dcomp/nf-dcomp-idcompositionanimation-addsinusoidal) | – | Waits | Waits |
| `MastDc_AddVisual` | dcomp.dll | implemented | `runtime/src/dcomp.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/dcomp/nf-dcomp-idcompositionvisual-addvisual) | – | Waits | Waits |
| `MastDc_AnimateElement` | dcomp.dll | partial | `runtime/src/dcomp.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/dcomp/nf-dcomp-idcompositionmatrixtransform-setmatrixelement(int_int_idcompositionanimation)) | – | Waits | Waits |
| `MastDc_BeginDraw` | dcomp.dll | partial | `runtime/src/dcomp.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/dcomp/nf-dcomp-idcompositionsurface-begindraw) | – | Waits | Waits |
| `MastDc_CheckDeviceState` | dcomp.dll | implemented | `runtime/src/dcomp.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/dcomp/nf-dcomp-idcompositiondevice-checkdevicestate) | – | Waits | Waits |
| `MastDc_Commit` | dcomp.dll | implemented | `runtime/src/dcomp.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/dcomp/nf-dcomp-idcompositiondevice-commit) | – | Waits | Waits |
| `MastDc_CreateAnimation` | dcomp.dll | partial | `runtime/src/dcomp.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/dcomp/nf-dcomp-idcompositiondevice-createanimation) | – | Waits | Waits |
| `MastDc_CreateClip` | dcomp.dll | implemented | `runtime/src/dcomp.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/dcomp/nf-dcomp-idcompositiondevice-createrectangleclip) | – | Waits | Waits |
| `MastDc_CreateEffectGroup` | dcomp.dll | implemented | `runtime/src/dcomp.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/dcomp/nf-dcomp-idcompositiondevice-createeffectgroup) | – | Waits | Waits |
| `MastDc_CreateGroup` | dcomp.dll | implemented | `runtime/src/dcomp.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/dcomp/nf-dcomp-idcompositiondevice-createtransformgroup) | – | Waits | Waits |
| `MastDc_CreateMatrix` | dcomp.dll | implemented | `runtime/src/dcomp.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/dcomp/nf-dcomp-idcompositiondevice-creatematrixtransform) | – | Waits | Waits |
| `MastDc_CreateRotate` | dcomp.dll | implemented | `runtime/src/dcomp.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/dcomp/nf-dcomp-idcompositiondevice-createrotatetransform) | – | Waits | Waits |
| `MastDc_CreateScale` | dcomp.dll | implemented | `runtime/src/dcomp.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/dcomp/nf-dcomp-idcompositiondevice-createscaletransform) | – | Waits | Waits |
| `MastDc_CreateSkew` | dcomp.dll | implemented | `runtime/src/dcomp.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/dcomp/nf-dcomp-idcompositiondevice-createskewtransform) | – | Waits | Waits |
| `MastDc_CreateSurface` | dcomp.dll | partial | `runtime/src/dcomp.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/dcomp/nf-dcomp-idcompositiondevice-createsurface) | – | Waits | Waits |
| `MastDc_CreateTargetForHwnd` | dcomp.dll | implemented | `runtime/src/dcomp.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/dcomp/nf-dcomp-idcompositiondevice-createtargetforhwnd) | – | Waits | Waits |
| `MastDc_CreateTranslate` | dcomp.dll | implemented | `runtime/src/dcomp.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/dcomp/nf-dcomp-idcompositiondevice-createtranslatetransform) | – | Waits | Waits |
| `MastDc_CreateVisual` | dcomp.dll | implemented | `runtime/src/dcomp.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/dcomp/nf-dcomp-idcompositiondevice-createvisual) | – | Waits | Waits |
| `MastDc_End` | dcomp.dll | implemented | `runtime/src/dcomp.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/dcomp/nf-dcomp-idcompositionanimation-end) | – | Waits | Waits |
| `MastDc_EndDraw` | dcomp.dll | partial | `runtime/src/dcomp.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/dcomp/nf-dcomp-idcompositionsurface-enddraw) | – | Waits | Waits |
| `MastDc_F0` | dcomp.dll | implemented | `runtime/src/dcomp.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/dcomp/nf-dcomp-idcompositionvisual-setoffsetx(float)) | – | Waits | Waits |
| `MastDc_F1` | dcomp.dll | implemented | `runtime/src/dcomp.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/dcomp/nf-dcomp-idcompositionvisual-setoffsetx(float)) | – | Waits | Waits |
| `MastDc_F10` | dcomp.dll | implemented | `runtime/src/dcomp.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/dcomp/nf-dcomp-idcompositionvisual-setoffsetx(float)) | – | Waits | Waits |
| `MastDc_F11` | dcomp.dll | implemented | `runtime/src/dcomp.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/dcomp/nf-dcomp-idcompositionvisual-setoffsetx(float)) | – | Waits | Waits |
| `MastDc_F2` | dcomp.dll | implemented | `runtime/src/dcomp.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/dcomp/nf-dcomp-idcompositionvisual-setoffsetx(float)) | – | Waits | Waits |
| `MastDc_F3` | dcomp.dll | implemented | `runtime/src/dcomp.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/dcomp/nf-dcomp-idcompositionvisual-setoffsetx(float)) | – | Waits | Waits |
| `MastDc_F4` | dcomp.dll | implemented | `runtime/src/dcomp.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/dcomp/nf-dcomp-idcompositionvisual-setoffsetx(float)) | – | Waits | Waits |
| `MastDc_F5` | dcomp.dll | implemented | `runtime/src/dcomp.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/dcomp/nf-dcomp-idcompositionvisual-setoffsetx(float)) | – | Waits | Waits |
| `MastDc_F6` | dcomp.dll | implemented | `runtime/src/dcomp.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/dcomp/nf-dcomp-idcompositionvisual-setoffsetx(float)) | – | Waits | Waits |
| `MastDc_F7` | dcomp.dll | implemented | `runtime/src/dcomp.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/dcomp/nf-dcomp-idcompositionvisual-setoffsetx(float)) | – | Waits | Waits |
| `MastDc_F8` | dcomp.dll | implemented | `runtime/src/dcomp.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/dcomp/nf-dcomp-idcompositionvisual-setoffsetx(float)) | – | Waits | Waits |
| `MastDc_F9` | dcomp.dll | implemented | `runtime/src/dcomp.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/dcomp/nf-dcomp-idcompositionvisual-setoffsetx(float)) | – | Waits | Waits |
| `MastDc_GetFrameStatistics` | dcomp.dll | implemented | `runtime/src/dcomp.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/dcomp/nf-dcomp-idcompositiondevice-getframestatistics) | – | Waits | Waits |
| `MastDc_No1` | dcomp.dll | partial | `runtime/src/dcomp.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/dcomp/nf-dcomp-idcompositiondevice-createtranslatetransform3d) | – | Waits | Waits |
| `MastDc_NoGroup` | dcomp.dll | partial | `runtime/src/dcomp.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/dcomp/nf-dcomp-idcompositiondevice-createtransform3dgroup) | – | Waits | Waits |
| `MastDc_NoHandle` | dcomp.dll | partial | `runtime/src/dcomp.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/dcomp/nf-dcomp-idcompositiondevice-createsurfacefromhandle) | – | Waits | Waits |
| `MastDc_NoSurface` | dcomp.dll | partial | `runtime/src/dcomp.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/dcomp/nf-dcomp-idcompositiondevice-createvirtualsurface) | – | Waits | Waits |
| `MastDc_RemoveAllVisuals` | dcomp.dll | implemented | `runtime/src/dcomp.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/dcomp/nf-dcomp-idcompositionvisual-removeallvisuals) | – | Waits | Waits |
| `MastDc_RemoveVisual` | dcomp.dll | implemented | `runtime/src/dcomp.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/dcomp/nf-dcomp-idcompositionvisual-removevisual) | – | Waits | Waits |
| `MastDc_Reset` | dcomp.dll | implemented | `runtime/src/dcomp.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/dcomp/nf-dcomp-idcompositionanimation-reset) | – | Waits | Waits |
| `MastDc_ResumeDraw` | dcomp.dll | implemented | `runtime/src/dcomp.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/dcomp/nf-dcomp-idcompositionsurface-resumedraw) | – | Waits | Waits |
| `MastDc_Scroll` | dcomp.dll | partial | `runtime/src/dcomp.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/dcomp/nf-dcomp-idcompositionsurface-scroll) | – | Waits | Waits |
| `MastDc_SetBeginTime` | dcomp.dll | partial | `runtime/src/dcomp.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/dcomp/nf-dcomp-idcompositionanimation-setabsolutebegintime) | – | Waits | Waits |
| `MastDc_SetBorderMode` | dcomp.dll | partial | `runtime/src/dcomp.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/dcomp/nf-dcomp-idcompositionvisual-setbordermode) | – | Waits | Waits |
| `MastDc_SetClipObject` | dcomp.dll | partial | `runtime/src/dcomp.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/dcomp/nf-dcomp-idcompositionvisual-setclip(idcompositionclip)) | – | Waits | Waits |
| `MastDc_SetClipRectangle` | dcomp.dll | implemented | `runtime/src/dcomp.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/dcomp/nf-dcomp-idcompositionvisual-setclip(constd2d_rect_f_)) | – | Waits | Waits |
| `MastDc_SetCompositeMode` | dcomp.dll | partial | `runtime/src/dcomp.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/dcomp/nf-dcomp-idcompositionvisual-setcompositemode) | – | Waits | Waits |
| `MastDc_SetContent` | dcomp.dll | partial | `runtime/src/dcomp.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/dcomp/nf-dcomp-idcompositionvisual-setcontent) | – | Waits | Waits |
| `MastDc_SetEffect` | dcomp.dll | partial | `runtime/src/dcomp.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/dcomp/nf-dcomp-idcompositionvisual-seteffect) | – | Waits | Waits |
| `MastDc_SetElement` | dcomp.dll | implemented | `runtime/src/dcomp.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/dcomp/nf-dcomp-idcompositionmatrixtransform-setmatrixelement(int_int_float)) | – | Waits | Waits |
| `MastDc_SetInterpolation` | dcomp.dll | implemented | `runtime/src/dcomp.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/dcomp/nf-dcomp-idcompositionvisual-setbitmapinterpolationmode) | – | Waits | Waits |
| `MastDc_SetMatrix` | dcomp.dll | implemented | `runtime/src/dcomp.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/dcomp/nf-dcomp-idcompositionmatrixtransform-setmatrix) | – | Waits | Waits |
| `MastDc_SetOther` | dcomp.dll | partial | `runtime/src/dcomp.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/dcomp/nf-dcomp-idcompositionvisual-settransformparent) | – | Waits | Waits |
| `MastDc_SetRoot` | dcomp.dll | implemented | `runtime/src/dcomp.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/dcomp/nf-dcomp-idcompositiontarget-setroot) | – | Waits | Waits |
| `MastDc_SetTransformMatrix` | dcomp.dll | implemented | `runtime/src/dcomp.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/dcomp/nf-dcomp-idcompositionvisual-settransform(constd2d_matrix_3x2_f_)) | – | Waits | Waits |
| `MastDc_SetTransformObject` | dcomp.dll | implemented | `runtime/src/dcomp.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/dcomp/nf-dcomp-idcompositionvisual-settransform(idcompositiontransform)) | – | Waits | Waits |
| `MastDc_SuspendDraw` | dcomp.dll | implemented | `runtime/src/dcomp.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/dcomp/nf-dcomp-idcompositionsurface-suspenddraw) | – | Waits | Waits |
| `MastDc_WaitForCommitCompletion` | dcomp.dll | implemented | `runtime/src/dcomp.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/dcomp/nf-dcomp-idcompositiondevice-waitforcommitcompletion) | – | Waits | Waits |
| `MastDefaults_ClearUserAssociations` | shell32.dll | partial | `runtime/src/shellobjects.rt` | no page of its own | – | Waits | Waits |
| `MastDefaults_QueryAppIsDefault` | shell32.dll | partial | `runtime/src/shellobjects.rt` | no page of its own | – | Waits | Waits |
| `MastDefaults_QueryAppIsDefaultAll` | shell32.dll | partial | `runtime/src/shellobjects.rt` | no page of its own | – | Waits | Waits |
| `MastDefaults_QueryCurrentDefault` | shell32.dll | partial | `runtime/src/shellobjects.rt` | no page of its own | – | Waits | Waits |
| `MastDefaults_SetAppAsDefault` | shell32.dll | partial | `runtime/src/shellobjects.rt` | no page of its own | – | Waits | Waits |
| `MastDefaults_SetAppAsDefaultAll` | shell32.dll | partial | `runtime/src/shellobjects.rt` | no page of its own | – | Waits | Waits |
| `MastDesktopProc` | user32.dll | implemented | `runtime/src/controls.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-mastdesktopproc) | – | Waits | Waits |
| `MastDesktops_GetWindowDesktopId` | shell32.dll | partial | `runtime/src/shellobjects.rt` | no page of its own | – | Waits | Waits |
| `MastDesktops_IsWindowOnCurrentVirtualDesktop` | shell32.dll | partial | `runtime/src/shellobjects.rt` | no page of its own | – | Waits | Waits |
| `MastDesktops_MoveWindowToDesktop` | shell32.dll | partial | `runtime/src/shellobjects.rt` | no page of its own | – | Waits | Waits |
| `MastDialogProc` | user32.dll | implemented | `runtime/src/controls.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-mastdialogproc) | – | Waits | Waits |
| `MastDialogWindow_AddRef` | shell32.dll | implemented | `runtime/src/com.rt` | no page of its own | – | Waits | Waits |
| `MastDialogWindow_ContextSensitiveHelp` | shell32.dll | implemented | `runtime/src/com.rt` | no page of its own | – | Waits | Waits |
| `MastDialogWindow_GetWindow` | shell32.dll | implemented | `runtime/src/com.rt` | no page of its own | – | Waits | Waits |
| `MastDialogWindow_QueryInterface` | shell32.dll | implemented | `runtime/src/com.rt` | no page of its own | – | Waits | Waits |
| `MastDialogWindow_Release` | shell32.dll | implemented | `runtime/src/com.rt` | no page of its own | – | Waits | Waits |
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
| `MastDragPicture_InitializeFromBitmap` | shell32.dll | partial | `runtime/src/shellobjects.rt` | no page of its own | – | Waits | Waits |
| `MastDragPicture_InitializeFromWindow` | shell32.dll | partial | `runtime/src/shellobjects.rt` | no page of its own | – | Waits | Waits |
| `MastDragPicture_SetFlags` | shell32.dll | partial | `runtime/src/shellobjects.rt` | no page of its own | – | Waits | Waits |
| `MastDropPicture_DragEnter` | shell32.dll | partial | `runtime/src/shellobjects.rt` | no page of its own | – | Waits | Waits |
| `MastDropPicture_DragLeave` | shell32.dll | partial | `runtime/src/shellobjects.rt` | no page of its own | – | Waits | Waits |
| `MastDropPicture_DragOver` | shell32.dll | partial | `runtime/src/shellobjects.rt` | no page of its own | – | Waits | Waits |
| `MastDropPicture_Drop` | shell32.dll | partial | `runtime/src/shellobjects.rt` | no page of its own | – | Waits | Waits |
| `MastDropPicture_Show` | shell32.dll | partial | `runtime/src/shellobjects.rt` | no page of its own | – | Waits | Waits |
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
| `MastFolders_FindFolderFromIDList` | shell32.dll | implemented | `runtime/src/shellobjects.rt` | no page of its own | – | Waits | Waits |
| `MastFolders_FindFolderFromPath` | shell32.dll | implemented | `runtime/src/shellobjects.rt` | no page of its own | – | Waits | Waits |
| `MastFolders_FolderIdFromCsidl` | shell32.dll | implemented | `runtime/src/shellobjects.rt` | no page of its own | – | Waits | Waits |
| `MastFolders_FolderIdToCsidl` | shell32.dll | implemented | `runtime/src/shellobjects.rt` | no page of its own | – | Waits | Waits |
| `MastFolders_GetFolder` | shell32.dll | implemented | `runtime/src/shellobjects.rt` | no page of its own | – | Waits | Waits |
| `MastFolders_GetFolderByName` | shell32.dll | implemented | `runtime/src/shellobjects.rt` | no page of its own | – | Waits | Waits |
| `MastFolders_GetFolderIds` | shell32.dll | implemented | `runtime/src/shellobjects.rt` | no page of its own | – | Waits | Waits |
| `MastFolders_Redirect` | shell32.dll | partial | `runtime/src/shellobjects.rt` | no page of its own | – | Waits | Waits |
| `MastFolders_RegisterFolder` | shell32.dll | partial | `runtime/src/shellobjects.rt` | no page of its own | – | Waits | Waits |
| `MastFolders_UnregisterFolder` | shell32.dll | partial | `runtime/src/shellobjects.rt` | no page of its own | – | Waits | Waits |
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
| `MastFw_GetIDsOfNames` | hnetcfg.dll, ieframe.dll, msxml3.dll, netprofm.dll | partial | `runtime/src/firewall.rt` | no page of its own | – | Waits | Waits |
| `MastFw_GetTypeInfo` | hnetcfg.dll, ieframe.dll, msxml3.dll, netprofm.dll | implemented | `runtime/src/firewall.rt` | no page of its own | – | Waits | Waits |
| `MastFw_GetTypeInfoCount` | hnetcfg.dll, ieframe.dll, msxml3.dll, netprofm.dll | implemented | `runtime/src/firewall.rt` | no page of its own | – | Waits | Waits |
| `MastFw_Invoke` | hnetcfg.dll, ieframe.dll, msxml3.dll, netprofm.dll | partial | `runtime/src/firewall.rt` | no page of its own | – | Waits | Waits |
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
| `MastItemImage_AddRef` | shell32.dll | implemented | `runtime/src/com.rt` | no page of its own | – | Waits | Waits |
| `MastItemImage_GetImage` | shell32.dll | partial | `runtime/src/com.rt` | no page of its own | – | Waits | Waits |
| `MastItemImage_QueryInterface` | shell32.dll | implemented | `runtime/src/com.rt` | no page of its own | – | Waits | Waits |
| `MastItemImage_Release` | shell32.dll | implemented | `runtime/src/com.rt` | no page of its own | – | Waits | Waits |
| `MastJumps_AbortList` | shell32.dll | partial | `runtime/src/shellobjects.rt` | no page of its own | – | Waits | Waits |
| `MastJumps_AddUserTasks` | shell32.dll | partial | `runtime/src/shellobjects.rt` | no page of its own | – | Waits | Waits |
| `MastJumps_AppendCategory` | shell32.dll | partial | `runtime/src/shellobjects.rt` | no page of its own | – | Waits | Waits |
| `MastJumps_AppendKnownCategory` | shell32.dll | partial | `runtime/src/shellobjects.rt` | no page of its own | – | Waits | Waits |
| `MastJumps_BeginList` | shell32.dll | partial | `runtime/src/shellobjects.rt` | no page of its own | – | Waits | Waits |
| `MastJumps_CommitList` | shell32.dll | partial | `runtime/src/shellobjects.rt` | no page of its own | – | Waits | Waits |
| `MastJumps_DeleteList` | shell32.dll | partial | `runtime/src/shellobjects.rt` | no page of its own | – | Waits | Waits |
| `MastJumps_GetList` | shell32.dll | partial | `runtime/src/shellobjects.rt` | no page of its own | – | Waits | Waits |
| `MastJumps_GetRemovedDestinations` | shell32.dll | partial | `runtime/src/shellobjects.rt` | no page of its own | – | Waits | Waits |
| `MastJumps_RemoveAllDestinations` | shell32.dll | partial | `runtime/src/shellobjects.rt` | no page of its own | – | Waits | Waits |
| `MastJumps_RemoveDestination` | shell32.dll | partial | `runtime/src/shellobjects.rt` | no page of its own | – | Waits | Waits |
| `MastJumps_SetAppID` | shell32.dll | partial | `runtime/src/shellobjects.rt` | no page of its own | – | Waits | Waits |
| `MastKnown_GetCategory` | shell32.dll | implemented | `runtime/src/shellobjects.rt` | no page of its own | – | Waits | Waits |
| `MastKnown_GetFolderDefinition` | shell32.dll | partial | `runtime/src/shellobjects.rt` | no page of its own | – | Waits | Waits |
| `MastKnown_GetFolderType` | shell32.dll | partial | `runtime/src/shellobjects.rt` | no page of its own | – | Waits | Waits |
| `MastKnown_GetId` | shell32.dll | implemented | `runtime/src/shellobjects.rt` | no page of its own | – | Waits | Waits |
| `MastKnown_GetIDList` | shell32.dll | implemented | `runtime/src/shellobjects.rt` | no page of its own | – | Waits | Waits |
| `MastKnown_GetPath` | shell32.dll | implemented | `runtime/src/shellobjects.rt` | no page of its own | – | Waits | Waits |
| `MastKnown_GetRedirectionCapabilities` | shell32.dll | implemented | `runtime/src/shellobjects.rt` | no page of its own | – | Waits | Waits |
| `MastKnown_GetShellItem` | shell32.dll | implemented | `runtime/src/shellobjects.rt` | no page of its own | – | Waits | Waits |
| `MastKnown_SetPath` | shell32.dll | partial | `runtime/src/shellobjects.rt` | no page of its own | – | Waits | Waits |
| `MastLang_BreakLineA` | mlang.dll | implemented | `runtime/src/mlang.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/previous-versions/windows/internet-explorer/ie-developer/platform-apis/aa741035(v=vs.85)) | – | Waits | Waits |
| `MastLang_BreakLineML` | mlang.dll | implemented | `runtime/src/mlang.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/previous-versions/windows/internet-explorer/ie-developer/platform-apis/aa741036(v=vs.85)) | – | Waits | Waits |
| `MastLang_BreakLineW` | mlang.dll | implemented | `runtime/src/mlang.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/previous-versions/windows/internet-explorer/ie-developer/platform-apis/aa741037(v=vs.85)) | – | Waits | Waits |
| `MastLang_CodePagesToCodePage` | mlang.dll | implemented | `runtime/src/mlang.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/previous-versions/windows/internet-explorer/ie-developer/platform-apis/aa741060(v=vs.85)) | – | Waits | Waits |
| `MastLang_CodePageToCodePages` | mlang.dll | implemented | `runtime/src/mlang.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/previous-versions/windows/internet-explorer/ie-developer/platform-apis/aa741061(v=vs.85)) | – | Waits | Waits |
| `MastLang_CodePageToScriptID` | mlang.dll | implemented | `runtime/src/mlang.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/previous-versions/windows/internet-explorer/ie-developer/platform-apis/aa741039(v=vs.85)) | – | Waits | Waits |
| `MastLang_ConvertString` | mlang.dll | partial | `runtime/src/mlang.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/previous-versions/windows/internet-explorer/ie-developer/platform-apis/aa740779(v=vs.85)) | – | Waits | Waits |
| `MastLang_ConvertStringFromUnicode` | mlang.dll | partial | `runtime/src/mlang.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/previous-versions/windows/internet-explorer/ie-developer/platform-apis/aa740781(v=vs.85)) | – | Waits | Waits |
| `MastLang_ConvertStringFromUnicodeEx` | mlang.dll | partial | `runtime/src/mlang.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/previous-versions/windows/internet-explorer/ie-developer/platform-apis/aa740782(v=vs.85)) | – | Waits | Waits |
| `MastLang_ConvertStringInIStream` | mlang.dll | partial | `runtime/src/mlang.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/previous-versions/windows/internet-explorer/ie-developer/platform-apis/aa740783(v=vs.85)) | – | Waits | Waits |
| `MastLang_ConvertStringReset` | mlang.dll | implemented | `runtime/src/mlang.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/previous-versions/windows/internet-explorer/ie-developer/platform-apis/aa740979(v=vs.85)) | – | Waits | Waits |
| `MastLang_ConvertStringToUnicode` | mlang.dll | partial | `runtime/src/mlang.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/previous-versions/windows/internet-explorer/ie-developer/platform-apis/aa740981(v=vs.85)) | – | Waits | Waits |
| `MastLang_ConvertStringToUnicodeEx` | mlang.dll | partial | `runtime/src/mlang.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/previous-versions/windows/internet-explorer/ie-developer/platform-apis/aa740982(v=vs.85)) | – | Waits | Waits |
| `MastLang_CreateConvertCharset` | mlang.dll | implemented | `runtime/src/mlang.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/previous-versions/windows/internet-explorer/ie-developer/platform-apis/aa740984(v=vs.85)) | – | Waits | Waits |
| `MastLang_DetectCodepageInIStream` | mlang.dll | partial | `runtime/src/mlang.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/previous-versions/windows/internet-explorer/ie-developer/platform-apis/aa740985(v=vs.85)) | – | Waits | Waits |
| `MastLang_DetectInputCodepage` | mlang.dll | partial | `runtime/src/mlang.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/previous-versions/windows/internet-explorer/ie-developer/platform-apis/aa740986(v=vs.85)) | – | Waits | Waits |
| `MastLang_DetectOutboundCodePage` | mlang.dll | implemented | `runtime/src/mlang.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/previous-versions/windows/internet-explorer/ie-developer/platform-apis/aa740773(v=vs.85)) | – | Waits | Waits |
| `MastLang_DetectOutboundCodePageInIStream` | mlang.dll | implemented | `runtime/src/mlang.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/previous-versions/windows/internet-explorer/ie-developer/platform-apis/aa740774(v=vs.85)) | – | Waits | Waits |
| `MastLang_EnumCodePages` | mlang.dll | implemented | `runtime/src/mlang.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/previous-versions/windows/internet-explorer/ie-developer/platform-apis/aa740987(v=vs.85)) | – | Waits | Waits |
| `MastLang_EnumCodePagesOld` | mlang.dll | implemented | `runtime/src/mlang.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/previous-versions/windows/internet-explorer/ie-developer/platform-apis/aa741013(v=vs.85)) | – | Waits | Waits |
| `MastLang_EnumRfc1766` | mlang.dll | implemented | `runtime/src/mlang.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/previous-versions/windows/internet-explorer/ie-developer/platform-apis/aa740988(v=vs.85)) | – | Waits | Waits |
| `MastLang_EnumRfc1766Old` | mlang.dll | implemented | `runtime/src/mlang.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/previous-versions/windows/internet-explorer/ie-developer/platform-apis/aa741014(v=vs.85)) | – | Waits | Waits |
| `MastLang_EnumScripts` | mlang.dll | implemented | `runtime/src/mlang.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/previous-versions/windows/internet-explorer/ie-developer/platform-apis/aa740989(v=vs.85)) | – | Waits | Waits |
| `MastLang_GetCharCodePages` | mlang.dll | partial | `runtime/src/mlang.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/previous-versions/windows/internet-explorer/ie-developer/platform-apis/aa741065(v=vs.85)) | – | Waits | Waits |
| `MastLang_GetCharsetInfo` | mlang.dll | implemented | `runtime/src/mlang.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/previous-versions/windows/internet-explorer/ie-developer/platform-apis/aa740990(v=vs.85)) | – | Waits | Waits |
| `MastLang_GetCodePageDescription` | mlang.dll | partial | `runtime/src/mlang.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/previous-versions/windows/internet-explorer/ie-developer/platform-apis/aa740991(v=vs.85)) | – | Waits | Waits |
| `MastLang_GetCodePageInfo` | mlang.dll | implemented | `runtime/src/mlang.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/previous-versions/windows/internet-explorer/ie-developer/platform-apis/aa740992(v=vs.85)) | – | Waits | Waits |
| `MastLang_GetCodePageInfoOld` | mlang.dll | implemented | `runtime/src/mlang.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/previous-versions/windows/internet-explorer/ie-developer/platform-apis/aa741016(v=vs.85)) | – | Waits | Waits |
| `MastLang_GetFamilyCodePage` | mlang.dll | implemented | `runtime/src/mlang.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/previous-versions/windows/internet-explorer/ie-developer/platform-apis/aa740993(v=vs.85)) | – | Waits | Waits |
| `MastLang_GetFontCodePages` | mlang.dll | implemented | `runtime/src/mlang.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/previous-versions/windows/internet-explorer/ie-developer/platform-apis/aa741040(v=vs.85)) | – | Waits | Waits |
| `MastLang_GetFontUnicodeRanges` | mlang.dll | implemented | `runtime/src/mlang.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/previous-versions/windows/internet-explorer/ie-developer/platform-apis/aa741041(v=vs.85)) | – | Waits | Waits |
| `MastLang_GetLcidFromRfc1766` | mlang.dll | implemented | `runtime/src/mlang.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/previous-versions/windows/internet-explorer/ie-developer/platform-apis/aa740994(v=vs.85)) | – | Waits | Waits |
| `MastLang_GetNumberOfCodePageInfo` | mlang.dll | implemented | `runtime/src/mlang.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/previous-versions/windows/internet-explorer/ie-developer/platform-apis/aa740995(v=vs.85)) | – | Waits | Waits |
| `MastLang_GetNumberOfScripts` | mlang.dll | implemented | `runtime/src/mlang.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/previous-versions/windows/internet-explorer/ie-developer/platform-apis/aa740996(v=vs.85)) | – | Waits | Waits |
| `MastLang_GetRfc1766FromLcid` | mlang.dll | implemented | `runtime/src/mlang.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/previous-versions/windows/internet-explorer/ie-developer/platform-apis/aa740997(v=vs.85)) | – | Waits | Waits |
| `MastLang_GetRfc1766Info` | mlang.dll | implemented | `runtime/src/mlang.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/previous-versions/windows/internet-explorer/ie-developer/platform-apis/aa740998(v=vs.85)) | – | Waits | Waits |
| `MastLang_GetRfc1766InfoOld` | mlang.dll | implemented | `runtime/src/mlang.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/previous-versions/windows/internet-explorer/ie-developer/platform-apis/aa741021(v=vs.85)) | – | Waits | Waits |
| `MastLang_GetScriptFontInfo` | mlang.dll | implemented | `runtime/src/mlang.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/previous-versions/windows/internet-explorer/ie-developer/platform-apis/aa741042(v=vs.85)) | – | Waits | Waits |
| `MastLang_GetStrCodePages` | mlang.dll | implemented | `runtime/src/mlang.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/previous-versions/windows/internet-explorer/ie-developer/platform-apis/aa741071(v=vs.85)) | – | Waits | Waits |
| `MastLang_IsCodePageInstallable` | mlang.dll | implemented | `runtime/src/mlang.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/previous-versions/windows/internet-explorer/ie-developer/platform-apis/aa741002(v=vs.85)) | – | Waits | Waits |
| `MastLang_IsConvertible` | mlang.dll | implemented | `runtime/src/mlang.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/previous-versions/windows/internet-explorer/ie-developer/platform-apis/aa741003(v=vs.85)) | – | Waits | Waits |
| `MastLang_MapFont` | mlang.dll | implemented | `runtime/src/mlang.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/previous-versions/windows/internet-explorer/ie-developer/platform-apis/aa741044(v=vs.85)) | – | Waits | Waits |
| `MastLang_MapFontOld` | mlang.dll | implemented | `runtime/src/mlang.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/previous-versions/windows/internet-explorer/ie-developer/platform-apis/aa741049(v=vs.85)) | – | Waits | Waits |
| `MastLang_ReleaseFont` | mlang.dll | implemented | `runtime/src/mlang.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/previous-versions/windows/internet-explorer/ie-developer/platform-apis/aa741045(v=vs.85)) | – | Waits | Waits |
| `MastLang_ResetFontMapping` | mlang.dll | implemented | `runtime/src/mlang.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/previous-versions/windows/internet-explorer/ie-developer/platform-apis/aa741046(v=vs.85)) | – | Waits | Waits |
| `MastLang_SetMimeDBSource` | mlang.dll | implemented | `runtime/src/mlang.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/previous-versions/windows/internet-explorer/ie-developer/platform-apis/aa741004(v=vs.85)) | – | Waits | Waits |
| `MastLang_ValidateCodePage` | mlang.dll | implemented | `runtime/src/mlang.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/previous-versions/windows/internet-explorer/ie-developer/platform-apis/aa741005(v=vs.85)) | – | Waits | Waits |
| `MastLang_ValidateCodePageEx` | mlang.dll | implemented | `runtime/src/mlang.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/previous-versions/windows/internet-explorer/ie-developer/platform-apis/aa741007(v=vs.85)) | – | Waits | Waits |
| `MastLangConvert_DoConversion` | mlang.dll | partial | `runtime/src/mlang.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/previous-versions/windows/internet-explorer/ie-developer/platform-apis/aa741052(v=vs.85)) | – | Waits | Waits |
| `MastLangConvert_DoConversionFromUnicode` | mlang.dll | partial | `runtime/src/mlang.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/previous-versions/windows/internet-explorer/ie-developer/platform-apis/aa741053(v=vs.85)) | – | Waits | Waits |
| `MastLangConvert_DoConversionToUnicode` | mlang.dll | partial | `runtime/src/mlang.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/previous-versions/windows/internet-explorer/ie-developer/platform-apis/aa741054(v=vs.85)) | – | Waits | Waits |
| `MastLangConvert_GetDestinationCodePage` | mlang.dll | implemented | `runtime/src/mlang.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/previous-versions/windows/internet-explorer/ie-developer/platform-apis/aa741055(v=vs.85)) | – | Waits | Waits |
| `MastLangConvert_GetProperty` | mlang.dll | implemented | `runtime/src/mlang.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/previous-versions/windows/internet-explorer/ie-developer/platform-apis/aa741056(v=vs.85)) | – | Waits | Waits |
| `MastLangConvert_GetSourceCodePage` | mlang.dll | implemented | `runtime/src/mlang.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/previous-versions/windows/internet-explorer/ie-developer/platform-apis/aa741057(v=vs.85)) | – | Waits | Waits |
| `MastLangConvert_Initialize` | mlang.dll | implemented | `runtime/src/mlang.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/previous-versions/windows/internet-explorer/ie-developer/platform-apis/aa741059(v=vs.85)) | – | Waits | Waits |
| `MastLangFactory_CreateInstance` | mlang.dll | implemented | `runtime/src/mlang.rt` | no page of its own | – | Waits | Waits |
| `MastLangFactory_LockServer` | mlang.dll | implemented | `runtime/src/mlang.rt` | no page of its own | – | Waits | Waits |
| `MastLdap117` | wldap32.dll | stub | `runtime/src/urls.rt` | no page of its own | – | Waits | Waits |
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
| `MastLinkData_AddDataBlock` | shell32.dll | implemented | `runtime/src/shelllink.rt` | no page of its own | – | Waits | Waits |
| `MastLinkData_AddRef` | shell32.dll | implemented | `runtime/src/shelllink.rt` | no page of its own | – | Waits | Waits |
| `MastLinkData_CopyDataBlock` | shell32.dll | implemented | `runtime/src/shelllink.rt` | no page of its own | – | Waits | Waits |
| `MastLinkData_GetFlags` | shell32.dll | implemented | `runtime/src/shelllink.rt` | no page of its own | – | Waits | Waits |
| `MastLinkData_QueryInterface` | shell32.dll | implemented | `runtime/src/shelllink.rt` | no page of its own | – | Waits | Waits |
| `MastLinkData_Release` | shell32.dll | implemented | `runtime/src/shelllink.rt` | no page of its own | – | Waits | Waits |
| `MastLinkData_RemoveDataBlock` | shell32.dll | implemented | `runtime/src/shelllink.rt` | no page of its own | – | Waits | Waits |
| `MastLinkData_SetFlags` | shell32.dll | implemented | `runtime/src/shelllink.rt` | no page of its own | – | Waits | Waits |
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
| `MastLinkStore_AddRef` | shell32.dll | implemented | `runtime/src/shelllink.rt` | no page of its own | – | Waits | Waits |
| `MastLinkStore_Commit` | shell32.dll | implemented | `runtime/src/shelllink.rt` | no page of its own | – | Waits | Waits |
| `MastLinkStore_GetAt` | shell32.dll | implemented | `runtime/src/shelllink.rt` | no page of its own | – | Waits | Waits |
| `MastLinkStore_GetCount` | shell32.dll | implemented | `runtime/src/shelllink.rt` | no page of its own | – | Waits | Waits |
| `MastLinkStore_GetValue` | shell32.dll | implemented | `runtime/src/shelllink.rt` | no page of its own | – | Waits | Waits |
| `MastLinkStore_QueryInterface` | shell32.dll | implemented | `runtime/src/shelllink.rt` | no page of its own | – | Waits | Waits |
| `MastLinkStore_Release` | shell32.dll | implemented | `runtime/src/shelllink.rt` | no page of its own | – | Waits | Waits |
| `MastLinkStore_SetValue` | shell32.dll | implemented | `runtime/src/shelllink.rt` | no page of its own | – | Waits | Waits |
| `MastLinkStream_AddRef` | shell32.dll | implemented | `runtime/src/shelllink.rt` | no page of its own | – | Waits | Waits |
| `MastLinkStream_GetClassID` | shell32.dll | implemented | `runtime/src/shelllink.rt` | no page of its own | – | Waits | Waits |
| `MastLinkStream_GetSizeMax` | shell32.dll | implemented | `runtime/src/shelllink.rt` | no page of its own | – | Waits | Waits |
| `MastLinkStream_IsDirty` | shell32.dll | implemented | `runtime/src/shelllink.rt` | no page of its own | – | Waits | Waits |
| `MastLinkStream_Load` | shell32.dll | implemented | `runtime/src/shelllink.rt` | no page of its own | – | Waits | Waits |
| `MastLinkStream_QueryInterface` | shell32.dll | implemented | `runtime/src/shelllink.rt` | no page of its own | – | Waits | Waits |
| `MastLinkStream_Release` | shell32.dll | implemented | `runtime/src/shelllink.rt` | no page of its own | – | Waits | Waits |
| `MastLinkStream_Save` | shell32.dll | implemented | `runtime/src/shelllink.rt` | no page of its own | – | Waits | Waits |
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
| `MastNetAddressProc` | shell32.dll | implemented | `runtime/src/netaddress.rt` | no page of its own | – | Waits | Waits |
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
| `MastObject_AddRef` | ole32.dll, wintypes.dll, atl.dll, dcomp.dll, dxva2.dll, hnetcfg.dll, ieframe.dll, inseng.dll, mfplat.dll, mlang.dll, mscoree.dll, msxml3.dll, netprofm.dll, oleacc.dll, oleaut32.dll, propsys.dll, riched20.dll, rpcrt4.dll, shell32.dll, uiautomationcore.dll, xmllite.dll | implemented | `runtime/src/comobj.rt` | no page of its own | – | Waits | Waits |
| `MastObject_QueryInterface` | ole32.dll, wintypes.dll, atl.dll, dcomp.dll, dxva2.dll, hnetcfg.dll, ieframe.dll, inseng.dll, mfplat.dll, mlang.dll, mscoree.dll, msxml3.dll, netprofm.dll, oleacc.dll, oleaut32.dll, propsys.dll, riched20.dll, rpcrt4.dll, shell32.dll, uiautomationcore.dll, xmllite.dll | implemented | `runtime/src/comobj.rt` | no page of its own | – | Waits | Waits |
| `MastObject_Release` | ole32.dll, wintypes.dll, atl.dll, dcomp.dll, dxva2.dll, hnetcfg.dll, ieframe.dll, inseng.dll, mfplat.dll, mlang.dll, mscoree.dll, msxml3.dll, netprofm.dll, oleacc.dll, oleaut32.dll, propsys.dll, riched20.dll, rpcrt4.dll, shell32.dll, uiautomationcore.dll, xmllite.dll | implemented | `runtime/src/comobj.rt` | no page of its own | – | Waits | Waits |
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
| `MastOperation_Advise` | shell32.dll | implemented | `runtime/src/shellobjects.rt` | no page of its own | – | Waits | Waits |
| `MastOperation_ApplyPropertiesToItem` | shell32.dll | partial | `runtime/src/shellobjects.rt` | no page of its own | – | Waits | Waits |
| `MastOperation_ApplyPropertiesToItems` | shell32.dll | partial | `runtime/src/shellobjects.rt` | no page of its own | – | Waits | Waits |
| `MastOperation_CopyItem` | shell32.dll | implemented | `runtime/src/shellobjects.rt` | no page of its own | – | Waits | Waits |
| `MastOperation_CopyItems` | shell32.dll | implemented | `runtime/src/shellobjects.rt` | no page of its own | – | Waits | Waits |
| `MastOperation_DeleteItem` | shell32.dll | implemented | `runtime/src/shellobjects.rt` | no page of its own | – | Waits | Waits |
| `MastOperation_DeleteItems` | shell32.dll | implemented | `runtime/src/shellobjects.rt` | no page of its own | – | Waits | Waits |
| `MastOperation_GetAnyOperationsAborted` | shell32.dll | implemented | `runtime/src/shellobjects.rt` | no page of its own | – | Waits | Waits |
| `MastOperation_MoveItem` | shell32.dll | implemented | `runtime/src/shellobjects.rt` | no page of its own | – | Waits | Waits |
| `MastOperation_MoveItems` | shell32.dll | implemented | `runtime/src/shellobjects.rt` | no page of its own | – | Waits | Waits |
| `MastOperation_NewItem` | shell32.dll | implemented | `runtime/src/shellobjects.rt` | no page of its own | – | Waits | Waits |
| `MastOperation_PerformOperations` | shell32.dll | partial | `runtime/src/shellobjects.rt` | no page of its own | – | Waits | Waits |
| `MastOperation_RenameItem` | shell32.dll | implemented | `runtime/src/shellobjects.rt` | no page of its own | – | Waits | Waits |
| `MastOperation_RenameItems` | shell32.dll | implemented | `runtime/src/shellobjects.rt` | no page of its own | – | Waits | Waits |
| `MastOperation_SetOperationFlags` | shell32.dll | implemented | `runtime/src/shellobjects.rt` | no page of its own | – | Waits | Waits |
| `MastOperation_SetOwnerWindow` | shell32.dll | partial | `runtime/src/shellobjects.rt` | no page of its own | – | Waits | Waits |
| `MastOperation_SetProgressDialog` | shell32.dll | partial | `runtime/src/shellobjects.rt` | no page of its own | – | Waits | Waits |
| `MastOperation_SetProgressMessage` | shell32.dll | partial | `runtime/src/shellobjects.rt` | no page of its own | – | Waits | Waits |
| `MastOperation_SetProperties` | shell32.dll | partial | `runtime/src/shellobjects.rt` | no page of its own | – | Waits | Waits |
| `MastOperation_Unadvise` | shell32.dll | implemented | `runtime/src/shellobjects.rt` | no page of its own | – | Waits | Waits |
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
| `MastProgress_HasUserCancelled` | shell32.dll | partial | `runtime/src/shellobjects.rt` | no page of its own | – | Waits | Waits |
| `MastProgress_SetAnimation` | shell32.dll | partial | `runtime/src/shellobjects.rt` | no page of its own | – | Waits | Waits |
| `MastProgress_SetCancelMsg` | shell32.dll | partial | `runtime/src/shellobjects.rt` | no page of its own | – | Waits | Waits |
| `MastProgress_SetLine` | shell32.dll | partial | `runtime/src/shellobjects.rt` | no page of its own | – | Waits | Waits |
| `MastProgress_SetProgress` | shell32.dll | partial | `runtime/src/shellobjects.rt` | no page of its own | – | Waits | Waits |
| `MastProgress_SetProgress64` | shell32.dll | partial | `runtime/src/shellobjects.rt` | no page of its own | – | Waits | Waits |
| `MastProgress_SetTitle` | shell32.dll | partial | `runtime/src/shellobjects.rt` | no page of its own | – | Waits | Waits |
| `MastProgress_StartProgressDialog` | shell32.dll | partial | `runtime/src/shellobjects.rt` | no page of its own | – | Waits | Waits |
| `MastProgress_StopProgressDialog` | shell32.dll | partial | `runtime/src/shellobjects.rt` | no page of its own | – | Waits | Waits |
| `MastProgress_Timer` | shell32.dll | partial | `runtime/src/shellobjects.rt` | no page of its own | – | Waits | Waits |
| `MastProgressProc` | comctl32.dll | implemented | `runtime/src/common.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/commctrl/nf-commctrl-mastprogressproc) | – | Waits | Waits |
| `MastPropSheetProc` | comctl32.dll | implemented | `runtime/src/propsheet.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/prsht/nf-prsht-mastpropsheetproc) | – | Waits | Waits |
| `MastProxy_Bases` | rpcrt4.dll | implemented | x86 code | guest code, see `signatures/guest.s` | – | Waits | Waits |
| `MastProxy_Call` | rpcrt4.dll | implemented | `runtime/src/proxy.rt` | no page of its own | – | Waits | Waits |
| `MastProxy_Connect` | rpcrt4.dll | implemented | `runtime/src/proxy.rt` | no page of its own | – | Waits | Waits |
| `MastProxy_Disconnect` | rpcrt4.dll | implemented | `runtime/src/proxy.rt` | no page of its own | – | Waits | Waits |
| `MastProxy_Methods` | rpcrt4.dll | implemented | x86 code | guest code, see `signatures/guest.s` | – | Waits | Waits |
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
| `MastReflect10_GetBitwiseInstructionCount` | ole32.dll | implemented | `runtime/src/d3dreflect.rt` | no page of its own | – | Waits | Waits |
| `MastReflect10_GetConversionInstructionCount` | ole32.dll | implemented | `runtime/src/d3dreflect.rt` | no page of its own | – | Waits | Waits |
| `MastReflect10_GetGSInputPrimitive` | ole32.dll | implemented | `runtime/src/d3dreflect.rt` | no page of its own | – | Waits | Waits |
| `MastReflect10_GetMovcInstructionCount` | ole32.dll | implemented | `runtime/src/d3dreflect.rt` | no page of its own | – | Waits | Waits |
| `MastReflect10_GetMovInstructionCount` | ole32.dll | implemented | `runtime/src/d3dreflect.rt` | no page of its own | – | Waits | Waits |
| `MastReflect10_IsLevel9Shader` | ole32.dll | implemented | `runtime/src/d3dreflect.rt` | no page of its own | – | Waits | Waits |
| `MastReflect10_IsSampleFrequencyShader` | ole32.dll | implemented | `runtime/src/d3dreflect.rt` | no page of its own | – | Waits | Waits |
| `MastReflect_GetBitwiseInstructionCount` | ole32.dll | implemented | `runtime/src/d3dreflect.rt` | no page of its own | – | Waits | Waits |
| `MastReflect_GetConstantBufferByIndex` | ole32.dll | implemented | `runtime/src/d3dreflect.rt` | no page of its own | – | Waits | Waits |
| `MastReflect_GetConstantBufferByName` | ole32.dll | implemented | `runtime/src/d3dreflect.rt` | no page of its own | – | Waits | Waits |
| `MastReflect_GetConversionInstructionCount` | ole32.dll | implemented | `runtime/src/d3dreflect.rt` | no page of its own | – | Waits | Waits |
| `MastReflect_GetDesc` | ole32.dll | implemented | `runtime/src/d3dreflect.rt` | no page of its own | – | Waits | Waits |
| `MastReflect_GetGSInputPrimitive` | ole32.dll | implemented | `runtime/src/d3dreflect.rt` | no page of its own | – | Waits | Waits |
| `MastReflect_GetInputParameterDesc` | ole32.dll | implemented | `runtime/src/d3dreflect.rt` | no page of its own | – | Waits | Waits |
| `MastReflect_GetMinFeatureLevel` | ole32.dll | implemented | `runtime/src/d3dreflect.rt` | no page of its own | – | Waits | Waits |
| `MastReflect_GetMovcInstructionCount` | ole32.dll | implemented | `runtime/src/d3dreflect.rt` | no page of its own | – | Waits | Waits |
| `MastReflect_GetMovInstructionCount` | ole32.dll | implemented | `runtime/src/d3dreflect.rt` | no page of its own | – | Waits | Waits |
| `MastReflect_GetNumInterfaceSlots` | ole32.dll | implemented | `runtime/src/d3dreflect.rt` | no page of its own | – | Waits | Waits |
| `MastReflect_GetOutputParameterDesc` | ole32.dll | implemented | `runtime/src/d3dreflect.rt` | no page of its own | – | Waits | Waits |
| `MastReflect_GetPatchConstantParameterDesc` | ole32.dll | implemented | `runtime/src/d3dreflect.rt` | no page of its own | – | Waits | Waits |
| `MastReflect_GetRequiresFlags` | ole32.dll | implemented | `runtime/src/d3dreflect.rt` | no page of its own | – | Waits | Waits |
| `MastReflect_GetResourceBindingDesc` | ole32.dll | implemented | `runtime/src/d3dreflect.rt` | no page of its own | – | Waits | Waits |
| `MastReflect_GetResourceBindingDescByName` | ole32.dll | implemented | `runtime/src/d3dreflect.rt` | no page of its own | – | Waits | Waits |
| `MastReflect_GetThreadGroupSize` | ole32.dll | implemented | `runtime/src/d3dreflect.rt` | no page of its own | – | Waits | Waits |
| `MastReflect_GetVariableByName` | ole32.dll | implemented | `runtime/src/d3dreflect.rt` | no page of its own | – | Waits | Waits |
| `MastReflect_IsSampleFrequencyShader` | ole32.dll | implemented | `runtime/src/d3dreflect.rt` | no page of its own | – | Waits | Waits |
| `MastReflectBuffer_GetDesc` | ole32.dll | implemented | `runtime/src/d3dreflect.rt` | no page of its own | – | Waits | Waits |
| `MastReflectBuffer_GetVariableByIndex` | ole32.dll | implemented | `runtime/src/d3dreflect.rt` | no page of its own | – | Waits | Waits |
| `MastReflectBuffer_GetVariableByName` | ole32.dll | implemented | `runtime/src/d3dreflect.rt` | no page of its own | – | Waits | Waits |
| `MastReflectType_GetBaseClass` | ole32.dll | implemented | `runtime/src/d3dreflect.rt` | no page of its own | – | Waits | Waits |
| `MastReflectType_GetDesc` | ole32.dll | implemented | `runtime/src/d3dreflect.rt` | no page of its own | – | Waits | Waits |
| `MastReflectType_GetInterfaceByIndex` | ole32.dll | implemented | `runtime/src/d3dreflect.rt` | no page of its own | – | Waits | Waits |
| `MastReflectType_GetMemberTypeByIndex` | ole32.dll | implemented | `runtime/src/d3dreflect.rt` | no page of its own | – | Waits | Waits |
| `MastReflectType_GetMemberTypeByName` | ole32.dll | implemented | `runtime/src/d3dreflect.rt` | no page of its own | – | Waits | Waits |
| `MastReflectType_GetMemberTypeName` | ole32.dll | implemented | `runtime/src/d3dreflect.rt` | no page of its own | – | Waits | Waits |
| `MastReflectType_GetNumInterfaces` | ole32.dll | implemented | `runtime/src/d3dreflect.rt` | no page of its own | – | Waits | Waits |
| `MastReflectType_GetSubType` | ole32.dll | implemented | `runtime/src/d3dreflect.rt` | no page of its own | – | Waits | Waits |
| `MastReflectType_ImplementsInterface` | ole32.dll | implemented | `runtime/src/d3dreflect.rt` | no page of its own | – | Waits | Waits |
| `MastReflectType_IsEqual` | ole32.dll | implemented | `runtime/src/d3dreflect.rt` | no page of its own | – | Waits | Waits |
| `MastReflectType_IsOfType` | ole32.dll | implemented | `runtime/src/d3dreflect.rt` | no page of its own | – | Waits | Waits |
| `MastReflectVariable_GetBuffer` | ole32.dll | implemented | `runtime/src/d3dreflect.rt` | no page of its own | – | Waits | Waits |
| `MastReflectVariable_GetDesc` | ole32.dll | implemented | `runtime/src/d3dreflect.rt` | no page of its own | – | Waits | Waits |
| `MastReflectVariable_GetInterfaceSlot` | ole32.dll | implemented | `runtime/src/d3dreflect.rt` | no page of its own | – | Waits | Waits |
| `MastReflectVariable_GetType` | ole32.dll | implemented | `runtime/src/d3dreflect.rt` | no page of its own | – | Waits | Waits |
| `MastRemote_Enter` | ole32.dll | implemented | `runtime/src/remote.rt` | no page of its own | – | Waits | Waits |
| `MastRemote_Listen` | ole32.dll | implemented | `runtime/src/remote.rt` | no page of its own | – | Waits | Waits |
| `MastRemote_Serve` | ole32.dll | implemented | `runtime/src/remote.rt` | no page of its own | – | Waits | Waits |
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
| `MastRtToast` | wintypes.dll | implemented | `runtime/src/wintoast.rt` | no page of its own | – | Waits | Waits |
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
| `MastServed_ImpersonateClient` | ole32.dll | implemented | `runtime/src/remote.rt` | no page of its own | – | Waits | Waits |
| `MastServed_IsImpersonating` | ole32.dll | implemented | `runtime/src/remote.rt` | no page of its own | – | Waits | Waits |
| `MastServed_QueryBlanket` | ole32.dll | implemented | `runtime/src/remote.rt` | no page of its own | – | Waits | Waits |
| `MastServed_RevertToSelf` | ole32.dll | implemented | `runtime/src/remote.rt` | no page of its own | – | Waits | Waits |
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
| `MastShellItem_GetBool` | shell32.dll | partial | `runtime/src/com.rt` | no page of its own | – | Waits | Waits |
| `MastShellItem_GetCLSID` | shell32.dll | partial | `runtime/src/com.rt` | no page of its own | – | Waits | Waits |
| `MastShellItem_GetDisplayName` | shell32.dll | implemented | `runtime/src/com.rt` | no page of its own | – | Waits | Waits |
| `MastShellItem_GetFileTime` | shell32.dll | implemented | `runtime/src/com.rt` | no page of its own | – | Waits | Waits |
| `MastShellItem_GetInt32` | shell32.dll | implemented | `runtime/src/com.rt` | no page of its own | – | Waits | Waits |
| `MastShellItem_GetParent` | shell32.dll | implemented | `runtime/src/com.rt` | no page of its own | – | Waits | Waits |
| `MastShellItem_GetProperty` | shell32.dll | partial | `runtime/src/com.rt` | no page of its own | – | Waits | Waits |
| `MastShellItem_GetPropertyDescriptionList` | shell32.dll | partial | `runtime/src/com.rt` | no page of its own | – | Waits | Waits |
| `MastShellItem_GetPropertyStore` | shell32.dll | partial | `runtime/src/com.rt` | no page of its own | – | Waits | Waits |
| `MastShellItem_GetPropertyStoreForKeys` | shell32.dll | partial | `runtime/src/com.rt` | no page of its own | – | Waits | Waits |
| `MastShellItem_GetPropertyStoreWithCreateObject` | shell32.dll | partial | `runtime/src/com.rt` | no page of its own | – | Waits | Waits |
| `MastShellItem_GetString` | shell32.dll | implemented | `runtime/src/com.rt` | no page of its own | – | Waits | Waits |
| `MastShellItem_GetUInt32` | shell32.dll | implemented | `runtime/src/com.rt` | no page of its own | – | Waits | Waits |
| `MastShellItem_GetUInt64` | shell32.dll | implemented | `runtime/src/com.rt` | no page of its own | – | Waits | Waits |
| `MastShellItem_QueryInterface` | shell32.dll | implemented | `runtime/src/com.rt` | no page of its own | – | Waits | Waits |
| `MastShellItem_Release` | shell32.dll | implemented | `runtime/src/com.rt` | no page of its own | – | Waits | Waits |
| `MastShellItem_Update` | shell32.dll | implemented | `runtime/src/com.rt` | no page of its own | – | Waits | Waits |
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
| `MastTf_Activate` | ole32.dll | partial | `runtime/src/tsf.rt` | no page of its own | – | Waits | Waits |
| `MastTf_ActivateEx` | ole32.dll | partial | `runtime/src/tsf.rt` | no page of its own | – | Waits | Waits |
| `MastTf_ActivateLanguageProfile` | ole32.dll | stub | `runtime/src/tsf.rt` | no page of its own | – | Waits | Waits |
| `MastTf_AddLanguageProfile` | ole32.dll | stub | `runtime/src/tsf.rt` | no page of its own | – | Waits | Waits |
| `MastTf_AdviseSink` | ole32.dll | partial | `runtime/src/tsf.rt` | no page of its own | – | Waits | Waits |
| `MastTf_AssociateFocus` | ole32.dll | stub | `runtime/src/tsf.rt` | no page of its own | – | Waits | Waits |
| `MastTf_BeginUIElement` | ole32.dll | stub | `runtime/src/tsf.rt` | no page of its own | – | Waits | Waits |
| `MastTf_ChangeCurrentLanguage` | ole32.dll | stub | `runtime/src/tsf.rt` | no page of its own | – | Waits | Waits |
| `MastTf_CreateContext` | ole32.dll | stub | `runtime/src/tsf.rt` | no page of its own | – | Waits | Waits |
| `MastTf_CreateDocumentMgr` | ole32.dll | implemented | `runtime/src/tsf.rt` | no page of its own | – | Waits | Waits |
| `MastTf_Deactivate` | ole32.dll | partial | `runtime/src/tsf.rt` | no page of its own | – | Waits | Waits |
| `MastTf_EnableLanguageProfile` | ole32.dll | stub | `runtime/src/tsf.rt` | no page of its own | – | Waits | Waits |
| `MastTf_EnableLanguageProfileByDefault` | ole32.dll | stub | `runtime/src/tsf.rt` | no page of its own | – | Waits | Waits |
| `MastTf_EndUIElement` | ole32.dll | partial | `runtime/src/tsf.rt` | no page of its own | – | Waits | Waits |
| `MastTf_EnumContexts` | ole32.dll | stub | `runtime/src/tsf.rt` | no page of its own | – | Waits | Waits |
| `MastTf_EnumDocumentMgrs` | ole32.dll | stub | `runtime/src/tsf.rt` | no page of its own | – | Waits | Waits |
| `MastTf_EnumFunctionProviders` | ole32.dll | stub | `runtime/src/tsf.rt` | no page of its own | – | Waits | Waits |
| `MastTf_EnumInputProcessorInfo` | ole32.dll | partial | `runtime/src/tsf.rt` | no page of its own | – | Waits | Waits |
| `MastTf_EnumLanguageProfiles` | ole32.dll | partial | `runtime/src/tsf.rt` | no page of its own | – | Waits | Waits |
| `MastTf_EnumUIElements` | ole32.dll | partial | `runtime/src/tsf.rt` | no page of its own | – | Waits | Waits |
| `MastTf_GetActiveFlags` | ole32.dll | implemented | `runtime/src/tsf.rt` | no page of its own | – | Waits | Waits |
| `MastTf_GetActiveLanguageProfile` | ole32.dll | partial | `runtime/src/tsf.rt` | no page of its own | – | Waits | Waits |
| `MastTf_GetBase` | ole32.dll | stub | `runtime/src/tsf.rt` | no page of its own | – | Waits | Waits |
| `MastTf_GetCurrentLanguage` | ole32.dll | implemented | `runtime/src/tsf.rt` | no page of its own | – | Waits | Waits |
| `MastTf_GetDefaultLanguageProfile` | ole32.dll | partial | `runtime/src/tsf.rt` | no page of its own | – | Waits | Waits |
| `MastTf_GetFocus` | ole32.dll | implemented | `runtime/src/tsf.rt` | no page of its own | – | Waits | Waits |
| `MastTf_GetFunctionProvider` | ole32.dll | stub | `runtime/src/tsf.rt` | no page of its own | – | Waits | Waits |
| `MastTf_GetGlobalCompartment` | ole32.dll | stub | `runtime/src/tsf.rt` | no page of its own | – | Waits | Waits |
| `MastTf_GetLanguageList` | ole32.dll | partial | `runtime/src/tsf.rt` | no page of its own | – | Waits | Waits |
| `MastTf_GetLanguageProfileDescription` | ole32.dll | stub | `runtime/src/tsf.rt` | no page of its own | – | Waits | Waits |
| `MastTf_GetTop` | ole32.dll | stub | `runtime/src/tsf.rt` | no page of its own | – | Waits | Waits |
| `MastTf_GetUIElement` | ole32.dll | partial | `runtime/src/tsf.rt` | no page of its own | – | Waits | Waits |
| `MastTf_IsEnabledLanguageProfile` | ole32.dll | stub | `runtime/src/tsf.rt` | no page of its own | – | Waits | Waits |
| `MastTf_IsThreadFocus` | ole32.dll | partial | `runtime/src/tsf.rt` | no page of its own | – | Waits | Waits |
| `MastTf_Pop` | ole32.dll | stub | `runtime/src/tsf.rt` | no page of its own | – | Waits | Waits |
| `MastTf_Push` | ole32.dll | stub | `runtime/src/tsf.rt` | no page of its own | – | Waits | Waits |
| `MastTf_Register` | ole32.dll | stub | `runtime/src/tsf.rt` | no page of its own | – | Waits | Waits |
| `MastTf_RemoveLanguageProfile` | ole32.dll | stub | `runtime/src/tsf.rt` | no page of its own | – | Waits | Waits |
| `MastTf_SetDefaultLanguageProfile` | ole32.dll | stub | `runtime/src/tsf.rt` | no page of its own | – | Waits | Waits |
| `MastTf_SetFocus` | ole32.dll | partial | `runtime/src/tsf.rt` | no page of its own | – | Waits | Waits |
| `MastTf_SubstituteKeyboardLayout` | ole32.dll | stub | `runtime/src/tsf.rt` | no page of its own | – | Waits | Waits |
| `MastTf_UnadviseSink` | ole32.dll | implemented | `runtime/src/tsf.rt` | no page of its own | – | Waits | Waits |
| `MastTf_Unregister` | ole32.dll | stub | `runtime/src/tsf.rt` | no page of its own | – | Waits | Waits |
| `MastTf_UpdateUIElement` | ole32.dll | partial | `runtime/src/tsf.rt` | no page of its own | – | Waits | Waits |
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
| `MastWeb_Advise` | ieframe.dll | implemented | `runtime/src/webview.rt` | no page of its own | – | Waits | Waits |
| `MastWeb_Changed` | ieframe.dll | implemented | `runtime/src/webview.rt` | no page of its own | – | Waits | Waits |
| `MastWeb_ClientToWindow` | ieframe.dll | implemented | `runtime/src/webview.rt` | no page of its own | – | Waits | Waits |
| `MastWeb_Close` | ieframe.dll | implemented | `runtime/src/webview.rt` | no page of its own | – | Waits | Waits |
| `MastWeb_Connect` | ieframe.dll | implemented | `runtime/src/webview.rt` | no page of its own | – | Waits | Waits |
| `MastWeb_ContextSensitiveHelp` | ieframe.dll | partial | `runtime/src/webview.rt` | no page of its own | – | Waits | Waits |
| `MastWeb_CreateInstance` | ieframe.dll | implemented | `runtime/src/webview.rt` | no page of its own | – | Waits | Waits |
| `MastWeb_Disconnect` | ieframe.dll | implemented | `runtime/src/webview.rt` | no page of its own | – | Waits | Waits |
| `MastWeb_DoVerb` | ieframe.dll | implemented | `runtime/src/webview.rt` | no page of its own | – | Waits | Waits |
| `MastWeb_Draw` | ieframe.dll | partial | `runtime/src/webview.rt` | no page of its own | – | Waits | Waits |
| `MastWeb_EnumAdvise` | ieframe.dll | partial | `runtime/src/webview.rt` | no page of its own | – | Waits | Waits |
| `MastWeb_EnumConnectionPoints` | ieframe.dll | partial | `runtime/src/webview.rt` | no page of its own | – | Waits | Waits |
| `MastWeb_EnumConnections` | ieframe.dll | partial | `runtime/src/webview.rt` | no page of its own | – | Waits | Waits |
| `MastWeb_EnumVerbs` | ieframe.dll | partial | `runtime/src/webview.rt` | no page of its own | – | Waits | Waits |
| `MastWeb_Exec` | ieframe.dll | implemented | `runtime/src/webview.rt` | no page of its own | – | Waits | Waits |
| `MastWeb_ExecWB` | ieframe.dll | implemented | `runtime/src/webview.rt` | no page of its own | – | Waits | Waits |
| `MastWeb_FindConnectionPoint` | ieframe.dll | implemented | `runtime/src/webview.rt` | no page of its own | – | Waits | Waits |
| `MastWeb_Fine` | ieframe.dll | implemented | `runtime/src/webview.rt` | no page of its own | – | Waits | Waits |
| `MastWeb_Freeze` | ieframe.dll | partial | `runtime/src/webview.rt` | no page of its own | – | Waits | Waits |
| `MastWeb_get_AddressBar` | ieframe.dll | implemented | `runtime/src/webview.rt` | no page of its own | – | Waits | Waits |
| `MastWeb_get_Application` | ieframe.dll | implemented | `runtime/src/webview.rt` | no page of its own | – | Waits | Waits |
| `MastWeb_get_Busy` | ieframe.dll | implemented | `runtime/src/webview.rt` | no page of its own | – | Waits | Waits |
| `MastWeb_get_Container` | ieframe.dll | implemented | `runtime/src/webview.rt` | no page of its own | – | Waits | Waits |
| `MastWeb_get_Document` | ieframe.dll | implemented | `runtime/src/webview.rt` | no page of its own | – | Waits | Waits |
| `MastWeb_get_FullScreen` | ieframe.dll | implemented | `runtime/src/webview.rt` | no page of its own | – | Waits | Waits |
| `MastWeb_get_Height` | ieframe.dll | implemented | `runtime/src/webview.rt` | no page of its own | – | Waits | Waits |
| `MastWeb_get_Left` | ieframe.dll | implemented | `runtime/src/webview.rt` | no page of its own | – | Waits | Waits |
| `MastWeb_get_LocationName` | ieframe.dll | implemented | `runtime/src/webview.rt` | no page of its own | – | Waits | Waits |
| `MastWeb_get_LocationURL` | ieframe.dll | implemented | `runtime/src/webview.rt` | no page of its own | – | Waits | Waits |
| `MastWeb_get_MenuBar` | ieframe.dll | implemented | `runtime/src/webview.rt` | no page of its own | – | Waits | Waits |
| `MastWeb_get_Name` | ieframe.dll | implemented | `runtime/src/webview.rt` | no page of its own | – | Waits | Waits |
| `MastWeb_get_Offline` | ieframe.dll | implemented | `runtime/src/webview.rt` | no page of its own | – | Waits | Waits |
| `MastWeb_get_Parent` | ieframe.dll | implemented | `runtime/src/webview.rt` | no page of its own | – | Waits | Waits |
| `MastWeb_get_ReadyState` | ieframe.dll | implemented | `runtime/src/webview.rt` | no page of its own | – | Waits | Waits |
| `MastWeb_get_RegisterAsBrowser` | ieframe.dll | implemented | `runtime/src/webview.rt` | no page of its own | – | Waits | Waits |
| `MastWeb_get_RegisterAsDropTarget` | ieframe.dll | implemented | `runtime/src/webview.rt` | no page of its own | – | Waits | Waits |
| `MastWeb_get_Resizable` | ieframe.dll | implemented | `runtime/src/webview.rt` | no page of its own | – | Waits | Waits |
| `MastWeb_get_Silent` | ieframe.dll | implemented | `runtime/src/webview.rt` | no page of its own | – | Waits | Waits |
| `MastWeb_get_StatusBar` | ieframe.dll | implemented | `runtime/src/webview.rt` | no page of its own | – | Waits | Waits |
| `MastWeb_get_StatusText` | ieframe.dll | implemented | `runtime/src/webview.rt` | no page of its own | – | Waits | Waits |
| `MastWeb_get_TheaterMode` | ieframe.dll | implemented | `runtime/src/webview.rt` | no page of its own | – | Waits | Waits |
| `MastWeb_get_ToolBar` | ieframe.dll | implemented | `runtime/src/webview.rt` | no page of its own | – | Waits | Waits |
| `MastWeb_get_Top` | ieframe.dll | implemented | `runtime/src/webview.rt` | no page of its own | – | Waits | Waits |
| `MastWeb_get_TopLevelContainer` | ieframe.dll | implemented | `runtime/src/webview.rt` | no page of its own | – | Waits | Waits |
| `MastWeb_get_Type` | ieframe.dll | implemented | `runtime/src/webview.rt` | no page of its own | – | Waits | Waits |
| `MastWeb_get_Visible` | ieframe.dll | implemented | `runtime/src/webview.rt` | no page of its own | – | Waits | Waits |
| `MastWeb_get_Width` | ieframe.dll | implemented | `runtime/src/webview.rt` | no page of its own | – | Waits | Waits |
| `MastWeb_GetAdvise` | ieframe.dll | implemented | `runtime/src/webview.rt` | no page of its own | – | Waits | Waits |
| `MastWeb_GetClientSite` | ieframe.dll | implemented | `runtime/src/webview.rt` | no page of its own | – | Waits | Waits |
| `MastWeb_GetClipboardData` | ieframe.dll | partial | `runtime/src/webview.rt` | no page of its own | – | Waits | Waits |
| `MastWeb_GetColorSet` | ieframe.dll | partial | `runtime/src/webview.rt` | no page of its own | – | Waits | Waits |
| `MastWeb_GetConnectionInterface` | ieframe.dll | implemented | `runtime/src/webview.rt` | no page of its own | – | Waits | Waits |
| `MastWeb_GetConnectionPointContainer` | ieframe.dll | implemented | `runtime/src/webview.rt` | no page of its own | – | Waits | Waits |
| `MastWeb_GetExtent` | ieframe.dll | implemented | `runtime/src/webview.rt` | no page of its own | – | Waits | Waits |
| `MastWeb_GetMiscStatus` | ieframe.dll | implemented | `runtime/src/webview.rt` | no page of its own | – | Waits | Waits |
| `MastWeb_GetMoniker` | ieframe.dll | partial | `runtime/src/webview.rt` | no page of its own | – | Waits | Waits |
| `MastWeb_GetSite` | ieframe.dll | implemented | `runtime/src/webview.rt` | no page of its own | – | Waits | Waits |
| `MastWeb_GetUserClassID` | ieframe.dll | implemented | `runtime/src/webview.rt` | no page of its own | – | Waits | Waits |
| `MastWeb_GetUserType` | ieframe.dll | implemented | `runtime/src/webview.rt` | no page of its own | – | Waits | Waits |
| `MastWeb_GetWindow` | ieframe.dll | implemented | `runtime/src/webview.rt` | no page of its own | – | Waits | Waits |
| `MastWeb_GoBack` | ieframe.dll | implemented | `runtime/src/webview.rt` | no page of its own | – | Waits | Waits |
| `MastWeb_GoForward` | ieframe.dll | implemented | `runtime/src/webview.rt` | no page of its own | – | Waits | Waits |
| `MastWeb_InitFromData` | ieframe.dll | partial | `runtime/src/webview.rt` | no page of its own | – | Waits | Waits |
| `MastWeb_InPlaceDeactivate` | ieframe.dll | implemented | `runtime/src/webview.rt` | no page of its own | – | Waits | Waits |
| `MastWeb_IsDirty` | ieframe.dll | implemented | `runtime/src/webview.rt` | no page of its own | – | Waits | Waits |
| `MastWeb_LockServer` | ieframe.dll | implemented | `runtime/src/webview.rt` | no page of its own | – | Waits | Waits |
| `MastWeb_Navigate` | ieframe.dll | implemented | `runtime/src/webview.rt` | no page of its own | – | Waits | Waits |
| `MastWeb_Navigate2` | ieframe.dll | implemented | `runtime/src/webview.rt` | no page of its own | – | Waits | Waits |
| `MastWeb_No1` | ieframe.dll | partial | `runtime/src/webview.rt` | no page of its own | – | Waits | Waits |
| `MastWeb_No2` | ieframe.dll | partial | `runtime/src/webview.rt` | no page of its own | – | Waits | Waits |
| `MastWeb_No3` | ieframe.dll | partial | `runtime/src/webview.rt` | no page of its own | – | Waits | Waits |
| `MastWeb_No4` | ieframe.dll | partial | `runtime/src/webview.rt` | no page of its own | – | Waits | Waits |
| `MastWeb_NoCommand` | ieframe.dll | partial | `runtime/src/webview.rt` | no page of its own | – | Waits | Waits |
| `MastWeb_NoGet` | ieframe.dll | partial | `runtime/src/webview.rt` | no page of its own | – | Waits | Waits |
| `MastWeb_NoNamed` | ieframe.dll | partial | `runtime/src/webview.rt` | no page of its own | – | Waits | Waits |
| `MastWeb_NoValue` | ieframe.dll | partial | `runtime/src/webview.rt` | no page of its own | – | Waits | Waits |
| `MastWeb_Proc` | ieframe.dll | implemented | `runtime/src/webview.rt` | no page of its own | – | Waits | Waits |
| `MastWeb_put_AddressBar` | ieframe.dll | implemented | `runtime/src/webview.rt` | no page of its own | – | Waits | Waits |
| `MastWeb_put_FullScreen` | ieframe.dll | implemented | `runtime/src/webview.rt` | no page of its own | – | Waits | Waits |
| `MastWeb_put_Height` | ieframe.dll | implemented | `runtime/src/webview.rt` | no page of its own | – | Waits | Waits |
| `MastWeb_put_Left` | ieframe.dll | implemented | `runtime/src/webview.rt` | no page of its own | – | Waits | Waits |
| `MastWeb_put_MenuBar` | ieframe.dll | implemented | `runtime/src/webview.rt` | no page of its own | – | Waits | Waits |
| `MastWeb_put_Offline` | ieframe.dll | implemented | `runtime/src/webview.rt` | no page of its own | – | Waits | Waits |
| `MastWeb_put_RegisterAsBrowser` | ieframe.dll | implemented | `runtime/src/webview.rt` | no page of its own | – | Waits | Waits |
| `MastWeb_put_RegisterAsDropTarget` | ieframe.dll | implemented | `runtime/src/webview.rt` | no page of its own | – | Waits | Waits |
| `MastWeb_put_Resizable` | ieframe.dll | implemented | `runtime/src/webview.rt` | no page of its own | – | Waits | Waits |
| `MastWeb_put_Silent` | ieframe.dll | implemented | `runtime/src/webview.rt` | no page of its own | – | Waits | Waits |
| `MastWeb_put_StatusBar` | ieframe.dll | implemented | `runtime/src/webview.rt` | no page of its own | – | Waits | Waits |
| `MastWeb_put_StatusText` | ieframe.dll | implemented | `runtime/src/webview.rt` | no page of its own | – | Waits | Waits |
| `MastWeb_put_TheaterMode` | ieframe.dll | implemented | `runtime/src/webview.rt` | no page of its own | – | Waits | Waits |
| `MastWeb_put_ToolBar` | ieframe.dll | implemented | `runtime/src/webview.rt` | no page of its own | – | Waits | Waits |
| `MastWeb_put_Top` | ieframe.dll | implemented | `runtime/src/webview.rt` | no page of its own | – | Waits | Waits |
| `MastWeb_put_Visible` | ieframe.dll | implemented | `runtime/src/webview.rt` | no page of its own | – | Waits | Waits |
| `MastWeb_put_Width` | ieframe.dll | implemented | `runtime/src/webview.rt` | no page of its own | – | Waits | Waits |
| `MastWeb_QueryStatus` | ieframe.dll | implemented | `runtime/src/webview.rt` | no page of its own | – | Waits | Waits |
| `MastWeb_QueryStatusWB` | ieframe.dll | implemented | `runtime/src/webview.rt` | no page of its own | – | Waits | Waits |
| `MastWeb_Refresh` | ieframe.dll | implemented | `runtime/src/webview.rt` | no page of its own | – | Waits | Waits |
| `MastWeb_Refresh2` | ieframe.dll | implemented | `runtime/src/webview.rt` | no page of its own | – | Waits | Waits |
| `MastWeb_ResizeBorder` | ieframe.dll | implemented | `runtime/src/webview.rt` | no page of its own | – | Waits | Waits |
| `MastWeb_Save` | ieframe.dll | partial | `runtime/src/webview.rt` | no page of its own | – | Waits | Waits |
| `MastWeb_SetAdvise` | ieframe.dll | implemented | `runtime/src/webview.rt` | no page of its own | – | Waits | Waits |
| `MastWeb_SetClientSite` | ieframe.dll | implemented | `runtime/src/webview.rt` | no page of its own | – | Waits | Waits |
| `MastWeb_SetExtent` | ieframe.dll | implemented | `runtime/src/webview.rt` | no page of its own | – | Waits | Waits |
| `MastWeb_SetHostNames` | ieframe.dll | implemented | `runtime/src/webview.rt` | no page of its own | – | Waits | Waits |
| `MastWeb_SetMoniker` | ieframe.dll | partial | `runtime/src/webview.rt` | no page of its own | – | Waits | Waits |
| `MastWeb_SetObjectRects` | ieframe.dll | implemented | `runtime/src/webview.rt` | no page of its own | – | Waits | Waits |
| `MastWeb_SetSite` | ieframe.dll | implemented | `runtime/src/webview.rt` | no page of its own | – | Waits | Waits |
| `MastWeb_SetUIHandler` | ieframe.dll | implemented | `runtime/src/webview.rt` | no page of its own | – | Waits | Waits |
| `MastWeb_Stop` | ieframe.dll | implemented | `runtime/src/webview.rt` | no page of its own | – | Waits | Waits |
| `MastWeb_TranslateAccelerator` | ieframe.dll | implemented | `runtime/src/webview.rt` | no page of its own | – | Waits | Waits |
| `MastWeb_Unadvise` | ieframe.dll | implemented | `runtime/src/webview.rt` | no page of its own | – | Waits | Waits |
| `MastWeb_ViewExtent` | ieframe.dll | implemented | `runtime/src/webview.rt` | no page of its own | – | Waits | Waits |
| `MastWebDoc_clear` | ieframe.dll | implemented | `runtime/src/webview.rt` | no page of its own | – | Waits | Waits |
| `MastWebDoc_close` | ieframe.dll | implemented | `runtime/src/webview.rt` | no page of its own | – | Waits | Waits |
| `MastWebDoc_get_readyState` | ieframe.dll | implemented | `runtime/src/webview.rt` | no page of its own | – | Waits | Waits |
| `MastWebDoc_get_title` | ieframe.dll | implemented | `runtime/src/webview.rt` | no page of its own | – | Waits | Waits |
| `MastWebDoc_get_URL` | ieframe.dll | implemented | `runtime/src/webview.rt` | no page of its own | – | Waits | Waits |
| `MastWebDoc_GetClassID` | ieframe.dll | implemented | `runtime/src/webview.rt` | no page of its own | – | Waits | Waits |
| `MastWebDoc_InitNew` | ieframe.dll | implemented | `runtime/src/webview.rt` | no page of its own | – | Waits | Waits |
| `MastWebDoc_Load` | ieframe.dll | implemented | `runtime/src/webview.rt` | no page of its own | – | Waits | Waits |
| `MastWebDoc_open` | ieframe.dll | implemented | `runtime/src/webview.rt` | no page of its own | – | Waits | Waits |
| `MastWebDoc_write` | ieframe.dll | implemented | `runtime/src/webview.rt` | no page of its own | – | Waits | Waits |
| `MastWebDoc_writeln` | ieframe.dll | implemented | `runtime/src/webview.rt` | no page of its own | – | Waits | Waits |
| `MastWire_Free` | oleaut32.dll | partial | `runtime/src/proxy.rt` | no page of its own | – | Waits | Waits |
| `MastWire_Refuse` | oleaut32.dll | partial | `runtime/src/proxy.rt` | no page of its own | – | Waits | Waits |
| `MastXml_CreateInstance` | msxml3.dll | implemented | `runtime/src/xmldom.rt` | no page of its own | – | Waits | Waits |
| `MastXml_GetIDsOfNames` | msxml3.dll | implemented | `runtime/src/xmlnames.rt` | no page of its own | – | Waits | Waits |
| `MastXml_Invoke` | msxml3.dll | partial | `runtime/src/xmlnames.rt` | no page of its own | – | Waits | Waits |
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
| `MastXmlFast_WriteAttributeString` | xmllite.dll | implemented | `runtime/src/xmlwriter.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/previous-versions/windows/desktop/mt143569(v=vs.85)) | – | Waits | Waits |
| `MastXmlFast_WriteElementString` | xmllite.dll | implemented | `runtime/src/xmlwriter.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/previous-versions/windows/desktop/mt143569(v=vs.85)) | – | Waits | Waits |
| `MastXmlFast_WriteEndElement` | xmllite.dll | implemented | `runtime/src/xmlwriter.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/previous-versions/windows/desktop/mt143569(v=vs.85)) | – | Waits | Waits |
| `MastXmlFast_WriteFullEndElement` | xmllite.dll | implemented | `runtime/src/xmlwriter.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/previous-versions/windows/desktop/mt143569(v=vs.85)) | – | Waits | Waits |
| `MastXmlFast_WriteStartElement` | xmllite.dll | implemented | `runtime/src/xmlwriter.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/previous-versions/windows/desktop/mt143569(v=vs.85)) | – | Waits | Waits |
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
| `MastXmlReader_GetAttributeCount` | xmllite.dll | implemented | `runtime/src/xmllite.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/previous-versions/windows/desktop/ms752904(v=vs.85)) | – | Waits | Waits |
| `MastXmlReader_GetBaseUri` | xmllite.dll | implemented | `runtime/src/xmllite.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/previous-versions/windows/desktop/ms752906(v=vs.85)) | – | Waits | Waits |
| `MastXmlReader_GetDepth` | xmllite.dll | implemented | `runtime/src/xmllite.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/previous-versions/windows/desktop/ms752815(v=vs.85)) | – | Waits | Waits |
| `MastXmlReader_GetLineNumber` | xmllite.dll | implemented | `runtime/src/xmllite.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/previous-versions/windows/desktop/ms752834(v=vs.85)) | – | Waits | Waits |
| `MastXmlReader_GetLinePosition` | xmllite.dll | implemented | `runtime/src/xmllite.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/previous-versions/windows/desktop/ms753119(v=vs.85)) | – | Waits | Waits |
| `MastXmlReader_GetLocalName` | xmllite.dll | implemented | `runtime/src/xmllite.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/previous-versions/windows/desktop/ms753155(v=vs.85)) | – | Waits | Waits |
| `MastXmlReader_GetNamespaceUri` | xmllite.dll | implemented | `runtime/src/xmllite.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/previous-versions/windows/desktop/ms752903(v=vs.85)) | – | Waits | Waits |
| `MastXmlReader_GetNodeType` | xmllite.dll | implemented | `runtime/src/xmllite.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/previous-versions/windows/desktop/ms752869(v=vs.85)) | – | Waits | Waits |
| `MastXmlReader_GetPrefix` | xmllite.dll | implemented | `runtime/src/xmllite.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/previous-versions/windows/desktop/ms753150(v=vs.85)) | – | Waits | Waits |
| `MastXmlReader_GetProperty` | xmllite.dll | implemented | `runtime/src/xmllite.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/previous-versions/windows/desktop/ms752842(v=vs.85)) | – | Waits | Waits |
| `MastXmlReader_GetQualifiedName` | xmllite.dll | implemented | `runtime/src/xmllite.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/previous-versions/windows/desktop/ms752910(v=vs.85)) | – | Waits | Waits |
| `MastXmlReader_GetValue` | xmllite.dll | implemented | `runtime/src/xmllite.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/previous-versions/windows/desktop/ms752870(v=vs.85)) | – | Waits | Waits |
| `MastXmlReader_IsDefault` | xmllite.dll | implemented | `runtime/src/xmllite.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/previous-versions/windows/desktop/ms752874(v=vs.85)) | – | Waits | Waits |
| `MastXmlReader_IsEmptyElement` | xmllite.dll | implemented | `runtime/src/xmllite.rt` | no page of its own | – | Waits | Waits |
| `MastXmlReader_IsEOF` | xmllite.dll | implemented | `runtime/src/xmllite.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/previous-versions/windows/desktop/ms752868(v=vs.85)) | – | Waits | Waits |
| `MastXmlReader_MoveToAttributeByName` | xmllite.dll | implemented | `runtime/src/xmllite.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/previous-versions/windows/desktop/ms752880(v=vs.85)) | – | Waits | Waits |
| `MastXmlReader_MoveToElement` | xmllite.dll | implemented | `runtime/src/xmllite.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/previous-versions/windows/desktop/ms752884(v=vs.85)) | – | Waits | Waits |
| `MastXmlReader_MoveToFirstAttribute` | xmllite.dll | implemented | `runtime/src/xmllite.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/previous-versions/windows/desktop/ms753122(v=vs.85)) | – | Waits | Waits |
| `MastXmlReader_MoveToNextAttribute` | xmllite.dll | implemented | `runtime/src/xmllite.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/previous-versions/windows/desktop/ms752820(v=vs.85)) | – | Waits | Waits |
| `MastXmlReader_Read` | xmllite.dll | implemented | `runtime/src/xmllite.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/previous-versions/windows/desktop/ms752878(v=vs.85)) | – | Waits | Waits |
| `MastXmlReader_ReadValueChunk` | xmllite.dll | implemented | `runtime/src/xmllite.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/previous-versions/windows/desktop/ms753142(v=vs.85)) | – | Waits | Waits |
| `MastXmlReader_SetInput` | xmllite.dll | implemented | `runtime/src/xmllite.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/previous-versions/windows/desktop/ms752891(v=vs.85)) | – | Waits | Waits |
| `MastXmlReader_SetProperty` | xmllite.dll | implemented | `runtime/src/xmllite.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/previous-versions/windows/desktop/ms752865(v=vs.85)) | – | Waits | Waits |
| `MastXmlText_appendData` | msxml3.dll | implemented | `runtime/src/xmldom.rt` | no page of its own | – | Waits | Waits |
| `MastXmlText_deleteData` | msxml3.dll | implemented | `runtime/src/xmldom.rt` | no page of its own | – | Waits | Waits |
| `MastXmlText_get_data` | msxml3.dll | implemented | `runtime/src/xmldom.rt` | no page of its own | – | Waits | Waits |
| `MastXmlText_get_length` | msxml3.dll | implemented | `runtime/src/xmldom.rt` | no page of its own | – | Waits | Waits |
| `MastXmlText_insertData` | msxml3.dll | implemented | `runtime/src/xmldom.rt` | no page of its own | – | Waits | Waits |
| `MastXmlText_put_data` | msxml3.dll | implemented | `runtime/src/xmldom.rt` | no page of its own | – | Waits | Waits |
| `MastXmlText_replaceData` | msxml3.dll | implemented | `runtime/src/xmldom.rt` | no page of its own | – | Waits | Waits |
| `MastXmlText_splitText` | msxml3.dll | implemented | `runtime/src/xmldom.rt` | no page of its own | – | Waits | Waits |
| `MastXmlText_substringData` | msxml3.dll | implemented | `runtime/src/xmldom.rt` | no page of its own | – | Waits | Waits |
| `MastXmlWriter_Flush` | xmllite.dll | implemented | `runtime/src/xmlwriter.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/previous-versions/windows/desktop/ms753130(v=vs.85)) | – | Waits | Waits |
| `MastXmlWriter_GetProperty` | xmllite.dll | implemented | `runtime/src/xmlwriter.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/previous-versions/windows/desktop/ms752897(v=vs.85)) | – | Waits | Waits |
| `MastXmlWriter_SetOutput` | xmllite.dll | implemented | `runtime/src/xmlwriter.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/previous-versions/windows/desktop/ms752873(v=vs.85)) | – | Waits | Waits |
| `MastXmlWriter_SetProperty` | xmllite.dll | implemented | `runtime/src/xmlwriter.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/previous-versions/windows/desktop/ms752821(v=vs.85)) | – | Waits | Waits |
| `MastXmlWriter_WriteAttributes` | xmllite.dll | implemented | `runtime/src/xmlwriter.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/previous-versions/windows/desktop/ms752866(v=vs.85)) | – | Waits | Waits |
| `MastXmlWriter_WriteAttributeString` | xmllite.dll | implemented | `runtime/src/xmlwriter.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/previous-versions/windows/desktop/ms752840(v=vs.85)) | – | Waits | Waits |
| `MastXmlWriter_WriteCData` | xmllite.dll | implemented | `runtime/src/xmlwriter.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/previous-versions/windows/desktop/ms752835(v=vs.85)) | – | Waits | Waits |
| `MastXmlWriter_WriteCharEntity` | xmllite.dll | implemented | `runtime/src/xmlwriter.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/previous-versions/windows/desktop/ms752836(v=vs.85)) | – | Waits | Waits |
| `MastXmlWriter_WriteChars` | xmllite.dll | implemented | `runtime/src/xmlwriter.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/previous-versions/windows/desktop/ms753112(v=vs.85)) | – | Waits | Waits |
| `MastXmlWriter_WriteComment` | xmllite.dll | implemented | `runtime/src/xmlwriter.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/previous-versions/windows/desktop/ms752857(v=vs.85)) | – | Waits | Waits |
| `MastXmlWriter_WriteDocType` | xmllite.dll | implemented | `runtime/src/xmlwriter.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/previous-versions/windows/desktop/ms752831(v=vs.85)) | – | Waits | Waits |
| `MastXmlWriter_WriteElementString` | xmllite.dll | implemented | `runtime/src/xmlwriter.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/previous-versions/windows/desktop/ms752846(v=vs.85)) | – | Waits | Waits |
| `MastXmlWriter_WriteEndDocument` | xmllite.dll | implemented | `runtime/src/xmlwriter.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/previous-versions/windows/desktop/ms752862(v=vs.85)) | – | Waits | Waits |
| `MastXmlWriter_WriteEndElement` | xmllite.dll | implemented | `runtime/src/xmlwriter.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/previous-versions/windows/desktop/ms752883(v=vs.85)) | – | Waits | Waits |
| `MastXmlWriter_WriteEntityRef` | xmllite.dll | implemented | `runtime/src/xmlwriter.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/previous-versions/windows/desktop/ms752886(v=vs.85)) | – | Waits | Waits |
| `MastXmlWriter_WriteFullEndElement` | xmllite.dll | implemented | `runtime/src/xmlwriter.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/previous-versions/windows/desktop/ms753124(v=vs.85)) | – | Waits | Waits |
| `MastXmlWriter_WriteName` | xmllite.dll | implemented | `runtime/src/xmlwriter.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/previous-versions/windows/desktop/ms752900(v=vs.85)) | – | Waits | Waits |
| `MastXmlWriter_WriteNmToken` | xmllite.dll | implemented | `runtime/src/xmlwriter.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/previous-versions/windows/desktop/ms753131(v=vs.85)) | – | Waits | Waits |
| `MastXmlWriter_WriteNode` | xmllite.dll | implemented | `runtime/src/xmlwriter.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/previous-versions/windows/desktop/ms752879(v=vs.85)) | – | Waits | Waits |
| `MastXmlWriter_WriteNodeShallow` | xmllite.dll | implemented | `runtime/src/xmlwriter.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/previous-versions/windows/desktop/ms753121(v=vs.85)) | – | Waits | Waits |
| `MastXmlWriter_WriteProcessingInstruction` | xmllite.dll | implemented | `runtime/src/xmlwriter.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/previous-versions/windows/desktop/ms753147(v=vs.85)) | – | Waits | Waits |
| `MastXmlWriter_WriteQualifiedName` | xmllite.dll | implemented | `runtime/src/xmlwriter.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/previous-versions/windows/desktop/ms752839(v=vs.85)) | – | Waits | Waits |
| `MastXmlWriter_WriteRaw` | xmllite.dll | implemented | `runtime/src/xmlwriter.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/previous-versions/windows/desktop/ms752902(v=vs.85)) | – | Waits | Waits |
| `MastXmlWriter_WriteRawChars` | xmllite.dll | implemented | `runtime/src/xmlwriter.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/previous-versions/windows/desktop/ms753126(v=vs.85)) | – | Waits | Waits |
| `MastXmlWriter_WriteStartDocument` | xmllite.dll | implemented | `runtime/src/xmlwriter.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/previous-versions/windows/desktop/ms752824(v=vs.85)) | – | Waits | Waits |
| `MastXmlWriter_WriteStartElement` | xmllite.dll | implemented | `runtime/src/xmlwriter.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/previous-versions/windows/desktop/ms752856(v=vs.85)) | – | Waits | Waits |
| `MastXmlWriter_WriteString` | xmllite.dll | implemented | `runtime/src/xmlwriter.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/previous-versions/windows/desktop/ms753138(v=vs.85)) | – | Waits | Waits |
| `MastXmlWriter_WriteSurrogateCharEntity` | xmllite.dll | implemented | `runtime/src/xmlwriter.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/previous-versions/windows/desktop/ms753128(v=vs.85)) | – | Waits | Waits |
| `MastXmlWriter_WriteWhitespace` | xmllite.dll | implemented | `runtime/src/xmlwriter.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/previous-versions/windows/desktop/ms752858(v=vs.85)) | – | Waits | Waits |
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
| `MergeVirtualDisk` | virtdisk.dll | stub | `runtime/src/everyday.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/virtdisk/nf-virtdisk-mergevirtualdisk) | – | Waits | Waits |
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
| `MFCreateSensorGroup` | mfsensorgroup.dll | stub | `runtime/src/everyday.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/mfidl/nf-mfidl-mfcreatesensorgroup) | – | Waits | Waits |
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
| `MirrorVirtualDisk` | virtdisk.dll | stub | `runtime/src/everyday.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/virtdisk/nf-virtdisk-mirrorvirtualdisk) | – | Waits | Waits |
| `MkParseDisplayName` | ole32.dll | implemented | `runtime/src/moniker.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/objbase/nf-objbase-mkparsedisplayname) | – | Waits | Waits |
| `MoCopyMediaType` | msdmo.dll | implemented | `runtime/src/small.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/dmort/nf-dmort-mocopymediatype) | – | Waits | Waits |
| `MoCreateMediaType` | msdmo.dll | implemented | `runtime/src/small.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/dmort/nf-dmort-mocreatemediatype) | – | Waits | Waits |
| `MoDeleteMediaType` | msdmo.dll | implemented | `runtime/src/small.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/dmort/nf-dmort-modeletemediatype) | – | Waits | Waits |
| `modf` | ucrtbase.dll, msvcrt.dll, msvcr100.dll, msvcr110.dll, msvcr120.dll, msvcr80.dll, msvcr90.dll | implemented | `runtime/src/crt_math.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/cpp/c-runtime-library/reference/modf-modff-modfl) | 3 fields | Waits | Waits |
| `modff` | ucrtbase.dll, msvcrt.dll, msvcr100.dll, msvcr110.dll, msvcr120.dll, msvcr80.dll, msvcr90.dll | implemented | `runtime/src/crt_math.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/cpp/c-runtime-library/reference/modf-modff-modfl) | – | Waits | Waits |
| `ModifyMenuA` | user32.dll | implemented | `runtime/src/menu.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-modifymenua) | – | Waits | Waits |
| `ModifyMenuW` | user32.dll | implemented | `runtime/src/menu.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-modifymenuw) | – | Waits | Waits |
| `ModifyVhdSet` | virtdisk.dll | stub | `runtime/src/everyday.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/virtdisk/nf-virtdisk-modifyvhdset) | – | Waits | Waits |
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
| `MprSetupProtocolEnum` | rtutils.dll | implemented | `runtime/src/everyday.rt` | no page of its own | – | Waits | Waits |
| `MprSetupProtocolFree` | rtutils.dll | implemented | `runtime/src/everyday.rt` | no page of its own | – | Waits | Waits |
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
| `MsiEnumComponentCostsA` | msi.dll | implemented | `runtime/src/msi.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/msiquery/nf-msiquery-msienumcomponentcostsa) | – | Waits | Waits |
| `MsiEnumComponentCostsW` | msi.dll | implemented | `runtime/src/msi.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/msiquery/nf-msiquery-msienumcomponentcostsw) | – | Waits | Waits |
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
| `MsiInstallMissingComponentA` | msi.dll | partial | `runtime/src/msi_product.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/msi/nf-msi-msiinstallmissingcomponenta) | – | Waits | Waits |
| `MsiInstallMissingComponentW` | msi.dll | partial | `runtime/src/msi_product.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/msi/nf-msi-msiinstallmissingcomponentw) | – | Waits | Waits |
| `MsiInstallMissingFileA` | msi.dll | partial | `runtime/src/msi_product.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/msi/nf-msi-msiinstallmissingfilea) | – | Waits | Waits |
| `MsiInstallMissingFileW` | msi.dll | partial | `runtime/src/msi_product.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/msi/nf-msi-msiinstallmissingfilew) | – | Waits | Waits |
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
| `MsiSetFeatureAttributesA` | msi.dll | implemented | `runtime/src/msi.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/msiquery/nf-msiquery-msisetfeatureattributesa) | – | Waits | Waits |
| `MsiSetFeatureAttributesW` | msi.dll | implemented | `runtime/src/msi.rt` | [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/msiquery/nf-msiquery-msisetfeatureattributesw) | – | Waits | Waits |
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
