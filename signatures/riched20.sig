# riched20.dll: the rich edit controls of versions 2 to 4, and version 1's class, which riched32.dll brings, see
# runtime/src/rich.rt; and the methods of a control's COM objects, see runtime/src/richcom.rt.
dll riched20.dll 0x18C000000

module rich richedit
MastRichEdit10Proc i64(handle,u32,u64,i64) implemented -
MastRichEdit20AProc i64(handle,u32,u64,i64) implemented -
MastRichEdit20WProc i64(handle,u32,u64,i64) implemented -
RichEdit10ANSIWndProc i64(handle,u32,u64,i64) implemented https://learn.microsoft.com/en-us/windows/win32/controls/about-rich-edit-controls
RichEditANSIWndProc i64(handle,u32,u64,i64) implemented https://learn.microsoft.com/en-us/windows/win32/controls/about-rich-edit-controls
REExtendedRegisterClass i32() partial https://learn.microsoft.com/en-us/windows/win32/controls/about-rich-edit-controls
CreateTextServices i32(ptr,ptr,ptr) stub 0x80004001 - https://learn.microsoft.com/en-us/windows/win32/api/textserv/nf-textserv-createtextservices

# The methods of Mast's own objects.
module richcom
same ole32.dll MastObject_QueryInterface MastObject_AddRef MastObject_Release
MastRich_Not1 i32(ptr) partial -
MastRich_Not2 i32(ptr,ptr) partial -
MastRich_Not3 i32(ptr,ptr,ptr) partial -
MastRich_Not4 i32(ptr,ptr,ptr,ptr) partial -
MastRich_Fine1 i32(ptr) implemented -
MastRich_Fine2 i32(ptr,ptr) implemented -
MastRich_Fine3 i32(ptr,ptr,ptr) implemented -
MastRich_None2 i32(ptr,ptr) partial -
MastRich_GetContainer i32(ptr,ptr) implemented -
MastRich_GetClientSite i32(ptr,ptr) implemented -
MastRich_GetObjectCount i32(ptr) implemented -
MastRich_GetLinkCount i32(ptr) implemented -
MastRich_GetObject i32(ptr,i32,ptr,u32) implemented -
MastRich_InsertObject i32(ptr,ptr) partial -
MastRich_SetLinkAvailable i32(ptr,i32,i32) implemented -
MastRich_SetDvaspect i32(ptr,i32,i32) implemented -
MastRich_HandsOffStorage i32(ptr,i32) implemented -
MastRich_SaveCompleted i32(ptr,i32,ptr) implemented -
MastText_GetTypeInfoCount i32(ptr,ptr) implemented -
MastText_GetTypeInfo i32(ptr,u32,u32,ptr) partial -
MastText_GetIDsOfNames i32(ptr,ptr,ptr,u32,u32,ptr) partial -
MastText_Invoke i32(ptr,i32,ptr,u32,u16,ptr,ptr,ptr,ptr) partial -
MastText_GetName i32(ptr,ptr) implemented -
MastText_GetSelection i32(ptr,ptr) implemented -
MastText_GetStoryCount i32(ptr,ptr) implemented -
MastText_GetSaved i32(ptr,ptr) implemented -
MastText_SetSaved i32(ptr,i32) implemented -
MastText_GetDefaultTabStop i32(ptr,ptr) implemented -
MastText_SetDefaultTabStop i32(ptr,f32) implemented -
MastText_New i32(ptr) implemented -
MastText_Freeze i32(ptr,ptr) implemented -
MastText_Unfreeze i32(ptr,ptr) implemented -
MastText_Collect i32(ptr) partial -
MastText_Undo i32(ptr,i32,ptr) implemented -
MastText_Redo i32(ptr,i32,ptr) implemented -
MastText_Range i32(ptr,i32,i32,ptr) implemented -
MastText_RangeFromPoint i32(ptr,i32,i32,ptr) implemented -
MastText_GetText i32(ptr,ptr) implemented -
MastText_SetText i32(ptr,ptr) implemented -
MastText_GetChar i32(ptr,ptr) implemented -
MastText_SetChar i32(ptr,i32) implemented -
MastText_GetDuplicate i32(ptr,ptr) implemented -
MastText_GetStart i32(ptr,ptr) implemented -
MastText_GetEnd i32(ptr,ptr) implemented -
MastText_SetStart i32(ptr,i32) implemented -
MastText_SetEnd i32(ptr,i32) implemented -
MastText_GetStoryLength i32(ptr,ptr) implemented -
MastText_GetStoryType i32(ptr,ptr) implemented -
MastText_Collapse i32(ptr,i32) implemented -
MastText_Expand i32(ptr,i32,ptr) implemented -
MastText_GetIndex i32(ptr,i32,ptr) implemented -
MastText_SetIndex i32(ptr,i32,i32,i32) implemented -
MastText_SetRange i32(ptr,i32,i32) implemented -
MastText_InRange i32(ptr,ptr,ptr) implemented -
MastText_InStory i32(ptr,ptr,ptr) implemented -
MastText_IsEqual i32(ptr,ptr,ptr) implemented -
MastText_Select i32(ptr) implemented -
MastText_StartOf i32(ptr,i32,i32,ptr) implemented -
MastText_EndOf i32(ptr,i32,i32,ptr) implemented -
MastText_Move i32(ptr,i32,i32,ptr) implemented -
MastText_MoveStart i32(ptr,i32,i32,ptr) implemented -
MastText_MoveEnd i32(ptr,i32,i32,ptr) implemented -
MastText_FindText i32(ptr,ptr,i32,i32,ptr) implemented -
MastText_FindTextStart i32(ptr,ptr,i32,i32,ptr) implemented -
MastText_FindTextEnd i32(ptr,ptr,i32,i32,ptr) implemented -
MastText_Delete i32(ptr,i32,i32,ptr) implemented -
MastText_Cut i32(ptr,ptr) partial -
MastText_Copy i32(ptr,ptr) partial -
MastText_Paste i32(ptr,ptr,i32) partial -
MastText_CanPaste i32(ptr,ptr,i32,ptr) implemented -
MastText_CanEdit i32(ptr,ptr) implemented -
MastText_ChangeCase i32(ptr,i32) partial -
MastText_GetPoint i32(ptr,i32,ptr,ptr) implemented -
MastText_SetPoint i32(ptr,i32,i32,i32,i32) implemented -
MastText_ScrollIntoView i32(ptr,i32) implemented -
MastText_GetEmbeddedObject i32(ptr,ptr) implemented -
MastText_GetFlags i32(ptr,ptr) implemented -
MastText_GetType i32(ptr,ptr) implemented -
MastText_MoveLeft i32(ptr,i32,i32,i32,ptr) implemented -
MastText_MoveRight i32(ptr,i32,i32,i32,ptr) implemented -
MastText_MoveUp i32(ptr,i32,i32,i32,ptr) implemented -
MastText_MoveDown i32(ptr,i32,i32,i32,ptr) implemented -
MastText_HomeKey i32(ptr,i32,i32,ptr) implemented -
MastText_EndKey i32(ptr,i32,i32,ptr) implemented -
MastText_TypeText i32(ptr,ptr) implemented -
data MastRichTables 3072
data IID_IRichEditOle 16
data IID_IRichEditOleCallback 16
