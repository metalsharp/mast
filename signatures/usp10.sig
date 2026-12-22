# usp10.dll: Uniscribe, see runtime/src/uniscribe.rt.
dll usp10.dll 0x188000000

module uniscribe usp10
ScriptItemize i32(ptr,i32,i32,ptr,ptr,ptr,ptr) partial
ScriptShape i32(handle,ptr,ptr,i32,i32,ptr,ptr,ptr,ptr,ptr) partial
ScriptPlace i32(handle,ptr,ptr,i32,ptr,ptr,ptr,ptr,ptr) partial
ScriptFreeCache i32(ptr) implemented
ScriptIsComplex i32(ptr,i32,u32) implemented
ScriptStringAnalyse i32(handle,ptr,i32,i32,i32,u32,i32,ptr,ptr,ptr,ptr,ptr,ptr) partial
ScriptStringFree i32(ptr) implemented
ScriptStringOut i32(ptr,i32,i32,u32,ptr,i32,i32,bool) partial
ScriptString_pSize ptr(ptr) implemented
ScriptString_pcOutChars ptr(ptr) implemented
