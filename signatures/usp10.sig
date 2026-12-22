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

module uniscribe_rest usp10
ScriptCPtoX i32(i32,bool,i32,i32,ptr,ptr,ptr,ptr,ptr) implemented
ScriptXtoCP i32(i32,i32,i32,ptr,ptr,ptr,ptr,ptr,ptr) implemented
ScriptGetLogicalWidths i32(ptr,i32,i32,ptr,ptr,ptr,ptr) implemented
ScriptApplyLogicalWidth i32(ptr,i32,i32,ptr,ptr,ptr,ptr,ptr,ptr) partial
ScriptJustify i32(ptr,ptr,i32,i32,i32,ptr) partial
ScriptLayout i32(i32,ptr,ptr,ptr) implemented
ScriptBreak i32(ptr,i32,ptr,ptr) partial
ScriptGetProperties i32(ptr,ptr) implemented
ScriptRecordDigitSubstitution i32(u32,ptr) implemented
ScriptApplyDigitSubstitution i32(ptr,ptr,ptr) partial
ScriptGetCMap i32(handle,ptr,ptr,i32,u32,ptr) partial
ScriptGetGlyphABCWidth i32(handle,ptr,u16,ptr) implemented
ScriptCacheGetHeight i32(handle,ptr,ptr) implemented
ScriptGetFontProperties i32(handle,ptr,ptr) implemented
ScriptTextOut i32(handle,ptr,i32,i32,u32,ptr,ptr,ptr,i32,ptr,i32,ptr,ptr,ptr) partial
ScriptStringCPtoX i32(ptr,i32,bool,ptr) implemented
ScriptStringXtoCP i32(ptr,i32,ptr,ptr) implemented
ScriptStringGetLogicalWidths i32(ptr,ptr) implemented
ScriptStringGetOrder i32(ptr,ptr) implemented
ScriptStringValidate i32(ptr) implemented
ScriptString_pLogAttr ptr(ptr) implemented
ScriptItemizeOpenType i32(ptr,i32,i32,ptr,ptr,ptr,ptr,ptr) partial
ScriptShapeOpenType i32(handle,ptr,ptr,u32,u32,ptr,ptr,i32,ptr,i32,i32,ptr,ptr,ptr,ptr,ptr) partial
ScriptPlaceOpenType i32(handle,ptr,ptr,u32,u32,ptr,ptr,i32,ptr,ptr,ptr,i32,ptr,ptr,i32,ptr,ptr,ptr) partial
ScriptGetFontScriptTags i32(handle,ptr,ptr,i32,ptr,ptr) partial
ScriptGetFontLanguageTags i32(handle,ptr,ptr,u32,i32,ptr,ptr) partial
ScriptGetFontFeatureTags i32(handle,ptr,ptr,u32,u32,i32,ptr,ptr) partial
ScriptGetFontAlternateGlyphs i32(handle,ptr,ptr,u32,u32,u32,u16,i32,ptr,ptr) stub 0x80004001 -
ScriptSubstituteSingleGlyph i32(handle,ptr,ptr,u32,u32,u32,i32,u16,ptr) stub 0x80004001 -
ScriptPositionSingleGlyph i32(handle,ptr,ptr,u32,u32,u32,i32,u16,i32,u64,ptr,ptr) stub 0x80004001 -
