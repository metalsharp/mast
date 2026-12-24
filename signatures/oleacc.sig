# oleacc.dll: Microsoft Active Accessibility.
dll oleacc.dll 0x18A800000

module oleacc oleacc
LresultFromObject i64(ptr,u64,ptr) implemented
ObjectFromLresult i32(u64,ptr,u64,ptr) implemented
CreateStdAccessibleObject i32(handle,i32,ptr,ptr) implemented
CreateStdAccessibleProxyW i32(handle,ptr,i32,ptr,ptr) partial
CreateStdAccessibleProxyA i32(handle,ptr,i32,ptr,ptr) partial
AccessibleObjectFromWindow i32(handle,u32,ptr,ptr) implemented
AccessibleObjectFromPoint i32(u64,ptr,ptr) implemented
AccessibleObjectFromEvent i32(handle,u32,u32,ptr,ptr) implemented
AccessibleChildren i32(ptr,i32,i32,ptr,ptr) implemented
WindowFromAccessibleObject i32(ptr,ptr) implemented
GetRoleTextW u32(u32,ptr,u32) implemented
GetRoleTextA u32(u32,ptr,u32) implemented
GetStateTextW u32(u32,ptr,u32) implemented
GetStateTextA u32(u32,ptr,u32) implemented
GetOleaccVersionInfo void(ptr,ptr) implemented

# The methods of Mast's own objects.
same ole32.dll MastObject_QueryInterface MastObject_AddRef MastObject_Release
MastAcc_GetTypeInfoCount i32(ptr,ptr) implemented -
MastAcc_GetTypeInfo i32(ptr,u32,u32,ptr) implemented -
MastAcc_GetIDsOfNames i32(ptr,ptr,ptr,u32,u32,ptr) implemented -
MastAcc_Invoke i32(ptr,i32,ptr,u32,u16,ptr,ptr,ptr,ptr) partial -
MastAcc_get_accParent i32(ptr,ptr) implemented -
MastAcc_get_accChildCount i32(ptr,ptr) implemented -
MastAcc_get_accChild i32(ptr,ptr,ptr) implemented -
MastAcc_get_accName i32(ptr,ptr,ptr) implemented -
MastAcc_get_accValue i32(ptr,ptr,ptr) implemented -
MastAcc_get_accDescription i32(ptr,ptr,ptr) implemented -
MastAcc_get_accRole i32(ptr,ptr,ptr) implemented -
MastAcc_get_accState i32(ptr,ptr,ptr) implemented -
MastAcc_get_accHelp i32(ptr,ptr,ptr) implemented -
MastAcc_get_accHelpTopic i32(ptr,ptr,ptr,ptr) implemented -
MastAcc_get_accKeyboardShortcut i32(ptr,ptr,ptr) implemented -
MastAcc_get_accFocus i32(ptr,ptr) implemented -
MastAcc_get_accSelection i32(ptr,ptr) implemented -
MastAcc_get_accDefaultAction i32(ptr,ptr,ptr) implemented -
MastAcc_accSelect i32(ptr,i32,ptr) implemented -
MastAcc_accLocation i32(ptr,ptr,ptr,ptr,ptr,ptr) partial -
MastAcc_accNavigate i32(ptr,i32,ptr,ptr) partial -
MastAcc_accHitTest i32(ptr,i32,i32,ptr) implemented -
MastAcc_accDoDefaultAction i32(ptr,ptr) implemented -
MastAcc_put_accName i32(ptr,ptr,ptr) implemented -
MastAcc_put_accValue i32(ptr,ptr,ptr) implemented -
MastAcc_Next i32(ptr,u32,ptr,ptr) implemented -
MastAcc_Skip i32(ptr,u32) implemented -
MastAcc_Reset i32(ptr) implemented -
MastAcc_Clone i32(ptr,ptr) implemented -
MastAcc_GetWindow i32(ptr,ptr) implemented -
MastAcc_ContextSensitiveHelp i32(ptr,bool) implemented -
data MastAccTables 1536

module oleacc
GetProcessHandleFromHwnd handle(handle) implemented https://learn.microsoft.com/en-us/windows/win32/winauto/getprocesshandlefromhwnd
