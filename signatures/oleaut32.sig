# oleaut32.dll: BSTRs and VARIANTs. Programs import its functions by number, so each has the ordinal that Windows
# gives it.
dll oleaut32.dll 0x181E00000

module ole oleauto
SysAllocString ptr(wstr) @2 implemented
SysReAllocString i32(ptr,wstr) @3 implemented
SysAllocStringLen ptr(ptr,u32) @4 implemented
SysReAllocStringLen i32(ptr,ptr,u32) @5 implemented
SysFreeString void(ptr) @6 implemented
SysStringLen u32(ptr) @7 implemented
VariantInit void(ptr) @8 implemented
VariantClear i32(ptr) @9 partial
VariantCopy i32(ptr,ptr) @10 partial
SysStringByteLen u32(ptr) @149 implemented
SysAllocStringByteLen ptr(ptr,u32) @150 implemented
