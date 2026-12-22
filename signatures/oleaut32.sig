# oleaut32.dll: BSTRs, VARIANTs and their conversions, safe arrays and error information. Programs import its
# functions by number, so each has the ordinal that Windows gives it, as published lists of them have it.
dll oleaut32.dll 0x181E00000

module ole oleauto
SysAllocString ptr(ptr) @2 implemented
SysAllocStringLen ptr(ptr,u32) @4 implemented
SysAllocStringByteLen ptr(ptr,u32) @150 implemented
SysFreeString void(ptr) @6 implemented
SysStringLen u32(ptr) @7 implemented
SysStringByteLen u32(ptr) @149 implemented
SysReAllocString i32(ptr,ptr) @3 implemented
SysReAllocStringLen i32(ptr,ptr,u32) @5 implemented

module errorinfo oleauto
CreateErrorInfo i32(ptr) @202 implemented
SetErrorInfo i32(u32,ptr) @201 implemented
GetErrorInfo i32(u32,ptr) @200 implemented

module variant oleauto
VariantInit void(ptr) @8 implemented
VariantClear i32(ptr) @9 implemented
VariantCopy i32(ptr,ptr) @10 implemented
VariantCopyInd i32(ptr,ptr) @11 implemented
VariantChangeTypeEx i32(ptr,ptr,u32,u16,u16) @147 implemented
VariantChangeType i32(ptr,ptr,u16,u16) @12 implemented

module varconv oleauto
VarI2FromUI1 i32(u8,ptr) @48 implemented
VarI2FromI4 i32(i32,ptr) @49 implemented
VarI2FromR4 i32(f32,ptr) @50 implemented
VarI2FromR8 i32(f64,ptr) @51 implemented
VarI2FromCy i32(i64,ptr) @52 implemented
VarI2FromDate i32(f64,ptr) @53 implemented
VarI2FromStr i32(wstr,u32,u32,ptr) @54 implemented
VarI2FromDisp i32(ptr,u32,ptr) @55 implemented
VarI2FromBool i32(i16,ptr) @56 implemented
VarI4FromUI1 i32(u8,ptr) @58 implemented
VarI4FromI2 i32(i16,ptr) @59 implemented
VarI4FromR4 i32(f32,ptr) @60 implemented
VarI4FromR8 i32(f64,ptr) @61 implemented
VarI4FromCy i32(i64,ptr) @62 implemented
VarI4FromDate i32(f64,ptr) @63 implemented
VarI4FromStr i32(wstr,u32,u32,ptr) @64 implemented
VarI4FromDisp i32(ptr,u32,ptr) @65 implemented
VarI4FromBool i32(i16,ptr) @66 implemented
VarR4FromUI1 i32(u8,ptr) @68 implemented
VarR4FromI2 i32(i16,ptr) @69 implemented
VarR4FromI4 i32(i32,ptr) @70 implemented
VarR4FromR8 i32(f64,ptr) @71 implemented
VarR4FromCy i32(i64,ptr) @72 implemented
VarR4FromDate i32(f64,ptr) @73 implemented
VarR4FromStr i32(wstr,u32,u32,ptr) @74 implemented
VarR4FromDisp i32(ptr,u32,ptr) @75 implemented
VarR4FromBool i32(i16,ptr) @76 implemented
VarR8FromUI1 i32(u8,ptr) @78 implemented
VarR8FromI2 i32(i16,ptr) @79 implemented
VarR8FromI4 i32(i32,ptr) @80 implemented
VarR8FromR4 i32(f32,ptr) @81 implemented
VarR8FromCy i32(i64,ptr) @82 implemented
VarR8FromDate i32(f64,ptr) @83 implemented
VarR8FromStr i32(wstr,u32,u32,ptr) @84 implemented
VarR8FromDisp i32(ptr,u32,ptr) @85 implemented
VarR8FromBool i32(i16,ptr) @86 implemented
VarDateFromUI1 i32(u8,ptr) @88 implemented
VarDateFromI2 i32(i16,ptr) @89 implemented
VarDateFromI4 i32(i32,ptr) @90 implemented
VarDateFromR4 i32(f32,ptr) @91 implemented
VarDateFromR8 i32(f64,ptr) @92 implemented
VarDateFromCy i32(i64,ptr) @93 implemented
VarDateFromStr i32(wstr,u32,u32,ptr) @94 implemented
VarDateFromDisp i32(ptr,u32,ptr) @95 implemented
VarDateFromBool i32(i16,ptr) @96 implemented
VarCyFromUI1 i32(u8,ptr) @98 implemented
VarCyFromI2 i32(i16,ptr) @99 implemented
VarCyFromI4 i32(i32,ptr) @100 implemented
VarCyFromR4 i32(f32,ptr) @101 implemented
VarCyFromR8 i32(f64,ptr) @102 implemented
VarCyFromDate i32(f64,ptr) @103 implemented
VarCyFromStr i32(wstr,u32,u32,ptr) @104 implemented
VarCyFromDisp i32(ptr,u32,ptr) @105 implemented
VarCyFromBool i32(i16,ptr) @106 implemented
VarBstrFromUI1 i32(u8,u32,u32,ptr) @108 implemented
VarBstrFromI2 i32(i16,u32,u32,ptr) @109 implemented
VarBstrFromI4 i32(i32,u32,u32,ptr) @110 implemented
VarBstrFromR4 i32(f32,u32,u32,ptr) @111 implemented
VarBstrFromR8 i32(f64,u32,u32,ptr) @112 implemented
VarBstrFromCy i32(i64,u32,u32,ptr) @113 implemented
VarBstrFromDate i32(f64,u32,u32,ptr) @114 implemented
VarBstrFromDisp i32(ptr,u32,u32,ptr) @115 implemented
VarBstrFromBool i32(i16,u32,u32,ptr) @116 implemented
VarBoolFromUI1 i32(u8,ptr) @118 implemented
VarBoolFromI2 i32(i16,ptr) @119 implemented
VarBoolFromI4 i32(i32,ptr) @120 implemented
VarBoolFromR4 i32(f32,ptr) @121 implemented
VarBoolFromR8 i32(f64,ptr) @122 implemented
VarBoolFromDate i32(f64,ptr) @123 implemented
VarBoolFromCy i32(i64,ptr) @124 implemented
VarBoolFromStr i32(wstr,u32,u32,ptr) @125 implemented
VarBoolFromDisp i32(ptr,u32,ptr) @126 implemented
VarUI1FromI2 i32(i16,ptr) @130 implemented
VarUI1FromI4 i32(i32,ptr) @131 implemented
VarUI1FromR4 i32(f32,ptr) @132 implemented
VarUI1FromR8 i32(f64,ptr) @133 implemented
VarUI1FromCy i32(i64,ptr) @134 implemented
VarUI1FromDate i32(f64,ptr) @135 implemented
VarUI1FromStr i32(wstr,u32,u32,ptr) @136 implemented
VarUI1FromDisp i32(ptr,u32,ptr) @137 implemented
VarUI1FromBool i32(i16,ptr) @138 implemented
VarDecFromUI1 i32(u8,ptr) @190 implemented
VarDecFromI2 i32(i16,ptr) @191 implemented
VarDecFromI4 i32(i32,ptr) @192 implemented
VarDecFromR4 i32(f32,ptr) @193 implemented
VarDecFromR8 i32(f64,ptr) @194 implemented
VarDecFromDate i32(f64,ptr) @195 implemented
VarDecFromCy i32(i64,ptr) @196 implemented
VarDecFromStr i32(wstr,u32,u32,ptr) @197 implemented
VarDecFromDisp i32(ptr,u32,ptr) @198 implemented
VarDecFromBool i32(i16,ptr) @199 implemented
VarI2FromI1 i32(u8,ptr) @205 implemented
VarI2FromUI2 i32(u16,ptr) @206 implemented
VarI2FromUI4 i32(u32,ptr) @207 implemented
VarI2FromDec i32(ptr,ptr) @208 implemented
VarI4FromI1 i32(u8,ptr) @209 implemented
VarI4FromUI2 i32(u16,ptr) @210 implemented
VarI4FromUI4 i32(u32,ptr) @211 implemented
VarI4FromDec i32(ptr,ptr) @212 implemented
VarR4FromI1 i32(u8,ptr) @213 implemented
VarR4FromUI2 i32(u16,ptr) @214 implemented
VarR4FromUI4 i32(u32,ptr) @215 implemented
VarR4FromDec i32(ptr,ptr) @216 implemented
VarR8FromI1 i32(u8,ptr) @217 implemented
VarR8FromUI2 i32(u16,ptr) @218 implemented
VarR8FromUI4 i32(u32,ptr) @219 implemented
VarR8FromDec i32(ptr,ptr) @220 implemented
VarDateFromI1 i32(u8,ptr) @221 implemented
VarDateFromUI2 i32(u16,ptr) @222 implemented
VarDateFromUI4 i32(u32,ptr) @223 implemented
VarDateFromDec i32(ptr,ptr) @224 implemented
VarCyFromI1 i32(u8,ptr) @225 implemented
VarCyFromUI2 i32(u16,ptr) @226 implemented
VarCyFromUI4 i32(u32,ptr) @227 implemented
VarCyFromDec i32(ptr,ptr) @228 implemented
VarBstrFromI1 i32(u8,u32,u32,ptr) @229 implemented
VarBstrFromUI2 i32(u16,u32,u32,ptr) @230 implemented
VarBstrFromUI4 i32(u32,u32,u32,ptr) @231 implemented
VarBstrFromDec i32(ptr,u32,u32,ptr) @232 implemented
VarBoolFromI1 i32(u8,ptr) @233 implemented
VarBoolFromUI2 i32(u16,ptr) @234 implemented
VarBoolFromUI4 i32(u32,ptr) @235 implemented
VarBoolFromDec i32(ptr,ptr) @236 implemented
VarUI1FromI1 i32(u8,ptr) @237 implemented
VarUI1FromUI2 i32(u16,ptr) @238 implemented
VarUI1FromUI4 i32(u32,ptr) @239 implemented
VarUI1FromDec i32(ptr,ptr) @240 implemented
VarDecFromI1 i32(u8,ptr) @241 implemented
VarDecFromUI2 i32(u16,ptr) @242 implemented
VarDecFromUI4 i32(u32,ptr) @243 implemented
VarI1FromUI1 i32(u8,ptr) @244 implemented
VarI1FromI2 i32(i16,ptr) @245 implemented
VarI1FromI4 i32(i32,ptr) @246 implemented
VarI1FromR4 i32(f32,ptr) @247 implemented
VarI1FromR8 i32(f64,ptr) @248 implemented
VarI1FromDate i32(f64,ptr) @249 implemented
VarI1FromCy i32(i64,ptr) @250 implemented
VarI1FromStr i32(wstr,u32,u32,ptr) @251 implemented
VarI1FromDisp i32(ptr,u32,ptr) @252 implemented
VarI1FromBool i32(i16,ptr) @253 implemented
VarI1FromUI2 i32(u16,ptr) @254 implemented
VarI1FromUI4 i32(u32,ptr) @255 implemented
VarI1FromDec i32(ptr,ptr) @256 implemented
VarUI2FromUI1 i32(u8,ptr) @257 implemented
VarUI2FromI2 i32(i16,ptr) @258 implemented
VarUI2FromI4 i32(i32,ptr) @259 implemented
VarUI2FromR4 i32(f32,ptr) @260 implemented
VarUI2FromR8 i32(f64,ptr) @261 implemented
VarUI2FromDate i32(f64,ptr) @262 implemented
VarUI2FromCy i32(i64,ptr) @263 implemented
VarUI2FromStr i32(wstr,u32,u32,ptr) @264 implemented
VarUI2FromDisp i32(ptr,u32,ptr) @265 implemented
VarUI2FromBool i32(i16,ptr) @266 implemented
VarUI2FromI1 i32(u8,ptr) @267 implemented
VarUI2FromUI4 i32(u32,ptr) @268 implemented
VarUI2FromDec i32(ptr,ptr) @269 implemented
VarUI4FromUI1 i32(u8,ptr) @270 implemented
VarUI4FromI2 i32(i16,ptr) @271 implemented
VarUI4FromI4 i32(i32,ptr) @272 implemented
VarUI4FromR4 i32(f32,ptr) @273 implemented
VarUI4FromR8 i32(f64,ptr) @274 implemented
VarUI4FromDate i32(f64,ptr) @275 implemented
VarUI4FromCy i32(i64,ptr) @276 implemented
VarUI4FromStr i32(wstr,u32,u32,ptr) @277 implemented
VarUI4FromDisp i32(ptr,u32,ptr) @278 implemented
VarUI4FromBool i32(i16,ptr) @279 implemented
VarUI4FromI1 i32(u8,ptr) @280 implemented
VarUI4FromUI2 i32(u16,ptr) @281 implemented
VarUI4FromDec i32(ptr,ptr) @282 implemented
VarI8FromUI1 i32(u8,ptr) @333 implemented
VarI8FromI2 i32(i16,ptr) @334 implemented
VarI8FromR4 i32(f32,ptr) @335 implemented
VarI8FromR8 i32(f64,ptr) @336 implemented
VarI8FromCy i32(i64,ptr) @337 implemented
VarI8FromDate i32(f64,ptr) @338 implemented
VarI8FromStr i32(wstr,u32,u32,ptr) @339 implemented
VarI8FromDisp i32(ptr,u32,ptr) @340 implemented
VarI8FromBool i32(i16,ptr) @341 implemented
VarI8FromI1 i32(u8,ptr) @342 implemented
VarI8FromUI2 i32(u16,ptr) @343 implemented
VarI8FromUI4 i32(u32,ptr) @344 implemented
VarI8FromDec i32(ptr,ptr) @345 implemented
VarI2FromI8 i32(i64,ptr) @346 implemented
VarI2FromUI8 i32(u64,ptr) @347 implemented
VarI4FromI8 i32(i64,ptr) @348 implemented
VarI4FromUI8 i32(u64,ptr) @349 implemented
VarR4FromI8 i32(i64,ptr) @360 implemented
VarR4FromUI8 i32(u64,ptr) @361 implemented
VarR8FromI8 i32(i64,ptr) @362 implemented
VarR8FromUI8 i32(u64,ptr) @363 implemented
VarDateFromI8 i32(i64,ptr) @364 implemented
VarDateFromUI8 i32(u64,ptr) @365 implemented
VarCyFromI8 i32(i64,ptr) @366 implemented
VarCyFromUI8 i32(u64,ptr) @367 implemented
VarBstrFromI8 i32(i64,u32,u32,ptr) @368 implemented
VarBstrFromUI8 i32(u64,u32,u32,ptr) @369 implemented
VarBoolFromI8 i32(i64,ptr) @370 implemented
VarBoolFromUI8 i32(u64,ptr) @371 implemented
VarUI1FromI8 i32(i64,ptr) @372 implemented
VarUI1FromUI8 i32(u64,ptr) @373 implemented
VarDecFromI8 i32(i64,ptr) @374 implemented
VarDecFromUI8 i32(u64,ptr) @375 implemented
VarI1FromI8 i32(i64,ptr) @376 implemented
VarI1FromUI8 i32(u64,ptr) @377 implemented
VarUI2FromI8 i32(i64,ptr) @378 implemented
VarUI2FromUI8 i32(u64,ptr) @379 implemented
VarUI4FromI8 i32(i64,ptr) @425 implemented
VarUI4FromUI8 i32(u64,ptr) @426 implemented
VarI8FromUI8 i32(u64,ptr) @427 implemented
VarUI8FromI8 i32(i64,ptr) @428 implemented
VarUI8FromUI1 i32(u8,ptr) @429 implemented
VarUI8FromI2 i32(i16,ptr) @430 implemented
VarUI8FromR4 i32(f32,ptr) @431 implemented
VarUI8FromR8 i32(f64,ptr) @432 implemented
VarUI8FromCy i32(i64,ptr) @433 implemented
VarUI8FromDate i32(f64,ptr) @434 implemented
VarUI8FromStr i32(wstr,u32,u32,ptr) @435 implemented
VarUI8FromDisp i32(ptr,u32,ptr) @436 implemented
VarUI8FromBool i32(i16,ptr) @437 implemented
VarUI8FromI1 i32(u8,ptr) @438 implemented
VarUI8FromUI2 i32(u16,ptr) @439 implemented
VarUI8FromUI4 i32(u32,ptr) @440 implemented
VarUI8FromDec i32(ptr,ptr) @441 implemented

module varmath oleauto
VarAdd i32(ptr,ptr,ptr) @141 implemented
VarSub i32(ptr,ptr,ptr) @159 implemented
VarMul i32(ptr,ptr,ptr) @156 implemented
VarDiv i32(ptr,ptr,ptr) @143 implemented
VarIdiv i32(ptr,ptr,ptr) @153 implemented
VarMod i32(ptr,ptr,ptr) @155 implemented
VarPow i32(ptr,ptr,ptr) @158 implemented
VarR8Pow i32(f64,f64,ptr) @315 implemented
VarAnd i32(ptr,ptr,ptr) @142 implemented
VarOr i32(ptr,ptr,ptr) @157 implemented
VarXor i32(ptr,ptr,ptr) @167 implemented
VarEqv i32(ptr,ptr,ptr) @152 implemented
VarImp i32(ptr,ptr,ptr) @154 implemented
VarNot i32(ptr,ptr) @174 implemented
VarNeg i32(ptr,ptr) @173 implemented
VarAbs i32(ptr,ptr) @168 implemented
VarFix i32(ptr,ptr) @169 implemented
VarInt i32(ptr,ptr) @172 implemented
VarRound i32(ptr,i32,ptr) @175 implemented
VarR8Round i32(f64,i32,ptr) @317 implemented
VarCat i32(ptr,ptr,ptr) @318 implemented
VarBstrCat i32(ptr,ptr,ptr) @313 implemented
VarBstrCmp i32(ptr,ptr,ptr,u32) @314 implemented
VarCmp i32(ptr,ptr,ptr,u32) @176 implemented
VarR4CmpR8 i32(f32,f64) @316 implemented
VarDecAdd i32(ptr,ptr,ptr) @177 implemented
VarDecSub i32(ptr,ptr,ptr) @181 implemented
VarDecMul i32(ptr,ptr,ptr) @179 implemented
VarDecDiv i32(ptr,ptr,ptr) @178 implemented
VarDecNeg i32(ptr,ptr) @189 implemented
VarDecAbs i32(ptr,ptr) @182 implemented
VarDecFix i32(ptr,ptr) @187 implemented
VarDecInt i32(ptr,ptr) @188 implemented
VarDecRound i32(ptr,i32,ptr) @203 implemented
VarDecCmp i32(ptr,ptr) @204 implemented
VarDecCmpR8 i32(ptr,f64) @298 implemented
VarCyAdd i32(i64,i64,ptr) @299 implemented
VarCySub i32(i64,i64,ptr) @305 implemented
VarCyMul i32(i64,i64,ptr) @303 implemented
VarCyMulI4 i32(i64,i32,ptr) @304 implemented
VarCyMulI8 i32(i64,i64,ptr) @329 implemented
VarCyNeg i32(i64,ptr) @309 implemented
VarCyAbs i32(i64,ptr) @306 implemented
VarCyFix i32(i64,ptr) @307 implemented
VarCyInt i32(i64,ptr) @308 implemented
VarCyRound i32(i64,i32,ptr) @310 implemented
VarCyCmp i32(i64,i64) @311 implemented
VarCyCmpR8 i32(i64,f64) @312 implemented

module vardate oleauto
SystemTimeToVariantTime i32(ptr,ptr) @184 implemented
VariantTimeToSystemTime i32(f64,ptr) @185 implemented
DosDateTimeToVariantTime i32(u16,u16,ptr) @14 implemented
VariantTimeToDosDateTime i32(f64,ptr,ptr) @13 implemented
VarUdateFromDate i32(f64,u32,ptr) @331 implemented
VarDateFromUdateEx i32(ptr,u32,u32,ptr) @319 implemented
VarDateFromUdate i32(ptr,u32,ptr) @330 implemented
GetAltMonthNames i32(u32,ptr) @332 implemented

module varformat oleauto
VarFormat i32(ptr,wstr,ptr,ptr,u32,ptr) @87 implemented
VarTokenizeFormatString i32(wstr,ptr,ptr,ptr,ptr,ptr,ptr) @140 implemented
VarFormatFromTokens i32(ptr,wstr,ptr,u32,ptr,ptr) @139 implemented
VarFormatDateTime i32(ptr,u32,u32,ptr) @97 implemented
VarFormatNumber i32(ptr,ptr,ptr,ptr,ptr,u32,ptr) @107 implemented
VarFormatPercent i32(ptr,ptr,ptr,ptr,ptr,u32,ptr) @117 implemented
VarFormatCurrency i32(ptr,ptr,ptr,ptr,ptr,u32,ptr) @127 implemented
VarWeekdayName i32(ptr,ptr,ptr,u32,ptr) @128 implemented
VarMonthName i32(ptr,ptr,u32,ptr) @129 implemented
VarParseNumFromStr i32(wstr,ptr,u32,ptr,ptr) @46 implemented
VarNumFromParseNum i32(ptr,ptr,ptr,ptr) @47 implemented

module safearray oleauto
SafeArrayAllocDescriptor i32(u32,ptr) @36 implemented
SafeArrayAllocDescriptorEx i32(u16,u32,ptr) @41 implemented
SafeArrayAllocData i32(ptr) @37 implemented
SafeArrayCreate ptr(u16,u32,ptr) @15 implemented
SafeArrayCreateEx ptr(u16,u32,ptr,ptr) @42 implemented
SafeArrayCreateVector ptr(u16,i32,u32) @411 implemented
SafeArrayCreateVectorEx ptr(u16,i32,u32,ptr) @43 implemented
SafeArrayDestroyDescriptor i32(ptr) @38 implemented
SafeArrayDestroyData i32(ptr) @39 implemented
SafeArrayDestroy i32(ptr) @16 implemented
SafeArrayGetDim u32(ptr) @17 implemented
SafeArrayGetElemsize u32(ptr) @18 implemented
SafeArrayGetUBound i32(ptr,u32,ptr) @19 implemented
SafeArrayGetLBound i32(ptr,u32,ptr) @20 implemented
SafeArrayLock i32(ptr) @21 implemented
SafeArrayUnlock i32(ptr) @22 implemented
SafeArrayAccessData i32(ptr,ptr) @23 implemented
SafeArrayUnaccessData i32(ptr) @24 implemented
SafeArrayPtrOfIndex i32(ptr,ptr,ptr) @148 implemented
SafeArrayGetElement i32(ptr,ptr,ptr) @25 implemented
SafeArrayPutElement i32(ptr,ptr,ptr) @26 implemented
SafeArrayCopyData i32(ptr,ptr) @412 implemented
SafeArrayCopy i32(ptr,ptr) @27 implemented
SafeArrayRedim i32(ptr,ptr) @40 implemented
SafeArrayGetVartype i32(ptr,ptr) @77 implemented
SafeArraySetIID i32(ptr,ptr) @57 implemented
SafeArrayGetIID i32(ptr,ptr) @67 implemented
SafeArraySetRecordInfo i32(ptr,ptr) @44 implemented
SafeArrayGetRecordInfo i32(ptr,ptr) @45 implemented
SafeArrayAddRef i32(ptr,ptr) implemented
VectorFromBstr i32(ptr,ptr) @413 implemented
BstrFromVector i32(ptr,ptr) @414 implemented

module recordinfo oleauto
GetRecordInfoFromTypeInfo i32(ptr,ptr) @323 partial
GetRecordInfoFromGuids i32(ptr,u32,u32,u32,ptr,ptr) @322 partial

module dispatch_api oleauto
DispGetParam i32(ptr,u32,u16,ptr,ptr) @28 implemented
DispGetIDsOfNames i32(ptr,ptr,u32,ptr) @29 implemented
DispInvoke i32(ptr,ptr,i32,u16,ptr,ptr,ptr,ptr) @30 implemented
DispCallFunc i32(ptr,u64,u32,u16,u32,ptr,ptr,ptr) @146 partial
CreateDispTypeInfo i32(ptr,u32,ptr) @31 partial
CreateStdDispatch i32(ptr,ptr,ptr,ptr) @32 implemented
RegisterActiveObject i32(ptr,ptr,u32,ptr) @33 partial
RevokeActiveObject i32(u32,ptr) @34 implemented
GetActiveObject i32(ptr,ptr,ptr) @35 partial
LHashValOfNameSys u32(u32,u32,wstr) @165 implemented
LHashValOfNameSysA u32(u32,u32,str) @166 implemented
OaBuildVersion u32() @170 implemented
SetOaNoCache void() @327 implemented
SetVarConversionLocaleSetting i32(u32) @325 implemented
GetVarConversionLocaleSetting i32(ptr) @326 implemented
DllGetClassObject i32(ptr,ptr,ptr) @145 implemented
DllCanUnloadNow i32() @144 implemented
DllRegisterServer i32() @151 implemented
DllUnregisterServer i32() @300 implemented

module typelib oleauto
CreateTypeLib2 i32(u32,wstr,ptr) @180 partial
CreateTypeLib i32(u32,wstr,ptr) @160 partial
ClearCustData void(ptr) @171 implemented
LoadTypeLibEx i32(wstr,u32,ptr) @183 partial
LoadTypeLib i32(wstr,ptr) @161 partial
QueryPathOfRegTypeLib i32(ptr,u16,u16,u32,ptr) @164 implemented
LoadRegTypeLib i32(ptr,u16,u16,u32,ptr) @162 partial
OaEnablePerUserTLibRegistration void() implemented
RegisterTypeLib i32(ptr,wstr,ptr) @163 partial
RegisterTypeLibForUser i32(ptr,wstr,ptr) @442 partial
UnRegisterTypeLib i32(ptr,u16,u16,u32,u32) @186 implemented
UnRegisterTypeLibForUser i32(ptr,u16,u16,u32,u32) @443 implemented

module picture oleauto
OleCreatePictureIndirect i32(ptr,ptr,bool,ptr) @419 implemented
OleLoadPictureEx i32(ptr,i32,bool,ptr,u32,u32,u32,ptr) @401 partial
OleLoadPicture i32(ptr,i32,bool,ptr,ptr) @418 implemented
OleLoadPictureFile i32(ptr,ptr) @422 implemented
OleLoadPictureFileEx i32(ptr,u32,u32,u32,ptr) @402 partial
OleLoadPicturePath i32(wstr,ptr,u32,u32,ptr,ptr) @424 partial
OleSavePictureFile i32(ptr,wstr) @423 implemented
OleIconToCursor handle(handle,handle) @415 implemented
OleTranslateColor i32(u32,handle,ptr) @421 implemented
OleCreatePropertyFrame i32(handle,u32,u32,wstr,u32,ptr,u32,ptr,u32,u32,ptr) @417 partial
OleCreatePropertyFrameIndirect i32(ptr) @416 partial

module olefont oleauto
OleCreateFontIndirect i32(ptr,ptr,ptr) @420 implemented

# The objects' methods.
same ole32.dll MastObject_QueryInterface MastObject_AddRef MastObject_Release

module recordinfo
MastRecord_RecordInit i32(ptr,ptr) implemented -
MastRecord_RecordClear i32(ptr,ptr) implemented -
MastRecord_RecordCopy i32(ptr,ptr,ptr) implemented -
MastRecord_GetGuid i32(ptr,ptr) implemented -
MastRecord_GetName i32(ptr,ptr) implemented -
MastRecord_GetSize i32(ptr,ptr) implemented -
MastRecord_GetTypeInfo i32(ptr,ptr) implemented -
MastRecord_GetField i32(ptr,ptr,ptr,ptr) partial -
MastRecord_GetFieldNoCopy i32(ptr,ptr,ptr,ptr,ptr) partial -
MastRecord_PutField i32(ptr,u32,ptr,ptr,ptr) partial -
MastRecord_PutFieldNoCopy i32(ptr,u32,ptr,ptr,ptr) partial -
MastRecord_GetFieldNames i32(ptr,ptr,ptr) implemented -
MastRecord_IsMatchingType bool(ptr,ptr) implemented -
MastRecord_RecordCreate ptr(ptr) implemented -
MastRecord_RecordCreateCopy i32(ptr,ptr,ptr) implemented -
MastRecord_RecordDestroy i32(ptr,ptr) implemented -

module dispatch_api
MastDispatch_GetTypeInfoCount i32(ptr,ptr) implemented -
MastDispatch_GetTypeInfo i32(ptr,u32,u32,ptr) implemented -
MastDispatch_GetIDsOfNames i32(ptr,ptr,ptr,u32,u32,ptr) implemented -
MastDispatch_Invoke i32(ptr,i32,ptr,u32,u16,ptr,ptr,ptr,ptr) implemented -

module typelib
MastLibMaker_CreateTypeInfo i32(ptr,ptr,u32,ptr) implemented -
MastLibMaker_SetName i32(ptr,ptr) implemented -
MastLibMaker_SetVersion i32(ptr,u16,u16) implemented -
MastLibMaker_SetGuid i32(ptr,ptr) implemented -
MastLibMaker_SetDocString i32(ptr,ptr) implemented -
MastLibMaker_SetHelpFileName i32(ptr,ptr) implemented -
MastLibMaker_SetHelpContext i32(ptr,u32) implemented -
MastLibMaker_SetLcid i32(ptr,u32) implemented -
MastLibMaker_SetLibFlags i32(ptr,u32) implemented -
MastLibMaker_SaveAllChanges i32(ptr) partial -
MastLibMaker_DeleteTypeInfo i32(ptr,ptr) partial -
MastLibMaker_SetCustData i32(ptr,ptr,ptr) implemented -
MastLibMaker_SetHelpStringContext i32(ptr,u32) implemented -
MastLibMaker_SetHelpStringDll i32(ptr,ptr) implemented -
MastTypeLib_GetTypeInfoCount u32(ptr) implemented -
MastTypeLib_GetTypeInfo i32(ptr,u32,ptr) implemented -
MastTypeLib_GetTypeInfoType i32(ptr,u32,ptr) implemented -
MastTypeLib_GetTypeInfoOfGuid i32(ptr,ptr,ptr) implemented -
MastTypeLib_GetLibAttr i32(ptr,ptr) implemented -
MastTypeLib_ReleaseTLibAttr void(ptr,ptr) implemented -
MastTypeLib_GetTypeComp i32(ptr,ptr) implemented -
MastTypeLib_GetDocumentation i32(ptr,i32,ptr,ptr,ptr,ptr) implemented -
MastTypeLib_GetDocumentation2 i32(ptr,i32,u32,ptr,ptr,ptr) implemented -
MastTypeLib_IsName i32(ptr,ptr,u32,ptr) implemented -
MastTypeLib_FindName i32(ptr,ptr,u32,ptr,ptr,ptr) implemented -
MastTypeLib_GetCustData i32(ptr,ptr,ptr) implemented -
MastTypeLib_GetAllCustData i32(ptr,ptr) implemented -
MastTypeLib_GetLibStatistics i32(ptr,ptr,ptr) implemented -
MastInfoMaker_SetGuid i32(ptr,ptr) implemented -
MastInfoMaker_SetTypeFlags i32(ptr,u32) implemented -
MastInfoMaker_SetDocString i32(ptr,ptr) implemented -
MastInfoMaker_SetHelpContext i32(ptr,u32) implemented -
MastInfoMaker_SetVersion i32(ptr,u16,u16) implemented -
MastInfoMaker_AddRefTypeInfo i32(ptr,ptr,ptr) implemented -
MastInfoMaker_AddFuncDesc i32(ptr,u32,ptr) implemented -
MastInfoMaker_AddVarDesc i32(ptr,u32,ptr) implemented -
MastInfoMaker_AddImplType i32(ptr,u32,u32) implemented -
MastInfoMaker_SetImplTypeFlags i32(ptr,u32,i32) implemented -
MastInfoMaker_SetAlignment i32(ptr,u16) implemented -
MastInfoMaker_SetSchema i32(ptr,ptr) implemented -
MastInfoMaker_SetFuncAndParamNames i32(ptr,u32,ptr,u32) implemented -
MastInfoMaker_SetVarName i32(ptr,u32,ptr) implemented -
MastInfoMaker_SetTypeDescAlias i32(ptr,ptr) implemented -
MastInfoMaker_DefineFuncAsDllEntry i32(ptr,u32,ptr,ptr) implemented -
MastInfoMaker_SetFuncDocString i32(ptr,u32,ptr) implemented -
MastInfoMaker_SetVarDocString i32(ptr,u32,ptr) implemented -
MastInfoMaker_SetFuncHelpContext i32(ptr,u32,u32) implemented -
MastInfoMaker_SetVarHelpContext i32(ptr,u32,u32) implemented -
MastInfoMaker_SetMops i32(ptr,u32,ptr) implemented -
MastInfoMaker_SetTypeIdldesc i32(ptr,ptr) implemented -
MastInfoMaker_DeleteFuncDesc i32(ptr,u32) implemented -
MastInfoMaker_DeleteVarDesc i32(ptr,u32) implemented -
MastInfoMaker_DeleteFuncDescByMemId i32(ptr,i32,u32) implemented -
MastInfoMaker_DeleteVarDescByMemId i32(ptr,i32) implemented -
MastInfoMaker_DeleteImplType i32(ptr,u32) implemented -
MastInfoMaker_SetCustData i32(ptr,ptr,ptr) implemented -
MastInfoMaker_SetFuncCustData i32(ptr,u32,ptr,ptr) implemented -
MastInfoMaker_SetParamCustData i32(ptr,u32,u32,ptr,ptr) implemented -
MastInfoMaker_SetVarCustData i32(ptr,u32,ptr,ptr) implemented -
MastInfoMaker_SetImplTypeCustData i32(ptr,u32,ptr,ptr) implemented -
MastInfoMaker_SetHelpStringContext i32(ptr,u32) implemented -
MastInfoMaker_SetFuncHelpStringContext i32(ptr,u32,u32) implemented -
MastInfoMaker_SetVarHelpStringContext i32(ptr,u32,u32) implemented -
MastInfoMaker_Invalidate i32(ptr) implemented -
MastInfoMaker_SetName i32(ptr,ptr) implemented -
MastInfoMaker_LayOut i32(ptr) implemented -

module typeinfo
MastTypeInfo_GetTypeAttr i32(ptr,ptr) implemented -
MastTypeInfo_ReleaseTypeAttr void(ptr,ptr) implemented -
MastTypeInfo_ReleaseFuncDesc void(ptr,ptr) implemented -
MastTypeInfo_ReleaseVarDesc void(ptr,ptr) implemented -
MastTypeInfo_GetFuncDesc i32(ptr,u32,ptr) implemented -
MastTypeInfo_GetVarDesc i32(ptr,u32,ptr) implemented -
MastTypeInfo_GetNames i32(ptr,i32,ptr,u32,ptr) implemented -
MastTypeInfo_GetRefTypeOfImplType i32(ptr,u32,ptr) partial -
MastTypeInfo_GetImplTypeFlags i32(ptr,u32,ptr) implemented -
MastTypeInfo_GetIDsOfNames i32(ptr,ptr,u32,ptr) implemented -
MastTypeInfo_GetDocumentation i32(ptr,i32,ptr,ptr,ptr,ptr) implemented -
MastTypeInfo_GetDllEntry i32(ptr,i32,u32,ptr,ptr,ptr) implemented -
MastTypeInfo_GetRefTypeInfo i32(ptr,u32,ptr) implemented -
MastTypeInfo_AddressOfMember i32(ptr,i32,u32,ptr) implemented -
MastTypeInfo_CreateInstance i32(ptr,ptr,ptr,ptr) implemented -
MastTypeInfo_GetMops i32(ptr,i32,ptr) implemented -
MastTypeInfo_GetContainingTypeLib i32(ptr,ptr,ptr) implemented -
MastTypeInfo_GetTypeKind i32(ptr,ptr) implemented -
MastTypeInfo_GetTypeFlags i32(ptr,ptr) implemented -
MastTypeInfo_GetFuncIndexOfMemId i32(ptr,i32,u32,ptr) implemented -
MastTypeInfo_GetVarIndexOfMemId i32(ptr,i32,ptr) implemented -
MastTypeInfo_GetCustData i32(ptr,ptr,ptr) implemented -
MastTypeInfo_GetFuncCustData i32(ptr,u32,ptr,ptr) implemented -
MastTypeInfo_GetParamCustData i32(ptr,u32,u32,ptr,ptr) implemented -
MastTypeInfo_GetVarCustData i32(ptr,u32,ptr,ptr) implemented -
MastTypeInfo_GetImplTypeCustData i32(ptr,u32,ptr,ptr) implemented -
MastTypeInfo_GetAllCustData i32(ptr,ptr) implemented -
MastTypeInfo_GetAllFuncCustData i32(ptr,u32,ptr) implemented -
MastTypeInfo_GetAllParamCustData i32(ptr,u32,u32,ptr) implemented -
MastTypeInfo_GetAllVarCustData i32(ptr,u32,ptr) implemented -
MastTypeInfo_GetAllImplTypeCustData i32(ptr,u32,ptr) implemented -
MastTypeInfo_GetDocumentation2 i32(ptr,i32,u32,ptr,ptr,ptr) implemented -
MastTypeInfo_GetTypeComp i32(ptr,ptr) implemented -
MastTypeComp_Bind i32(ptr,ptr,u32,u16,ptr,ptr,ptr) implemented -
MastTypeComp_BindType i32(ptr,ptr,u32,ptr,ptr) implemented -
MastTypeInfo_Invoke i32(ptr,ptr,i32,u16,ptr,ptr,ptr,ptr) partial -

module picture
MastPicture_get_Handle i32(ptr,ptr) implemented -
MastPicture_get_hPal i32(ptr,ptr) implemented -
MastPicture_get_Type i32(ptr,ptr) implemented -
MastPicture_get_Width i32(ptr,ptr) implemented -
MastPicture_get_Height i32(ptr,ptr) implemented -
MastPicture_Render i32(ptr,handle,i32,i32,i32,i32,i32,i32,i32,i32,ptr) implemented -
MastPicture_set_hPal i32(ptr,u32) implemented -
MastPicture_get_CurDC i32(ptr,ptr) implemented -
MastPicture_SelectPicture i32(ptr,handle,ptr,ptr) implemented -
MastPicture_get_KeepOriginalFormat i32(ptr,ptr) implemented -
MastPicture_put_KeepOriginalFormat i32(ptr,bool) implemented -
MastPicture_PictureChanged i32(ptr) implemented -
MastPicture_get_Attributes i32(ptr,ptr) implemented -
MastPicture_SaveAsFile i32(ptr,ptr,bool,ptr) partial -
MastPictureDisp_GetIDsOfNames i32(ptr,ptr,ptr,u32,u32,ptr) implemented -
MastPictureDisp_Invoke i32(ptr,i32,ptr,u32,u16,ptr,ptr,ptr,ptr) partial -
MastPictureStream_GetClassID i32(ptr,ptr) implemented -
MastPictureStream_IsDirty i32(ptr) implemented -
MastPictureStream_Load i32(ptr,ptr) implemented -
MastPictureStream_Save i32(ptr,ptr,bool) partial -
MastPictureStream_GetSizeMax i32(ptr,ptr) implemented -

module olefont
MastFont_get_Name i32(ptr,ptr) implemented -
MastFont_put_Name i32(ptr,ptr) implemented -
MastFont_get_Size i32(ptr,ptr) implemented -
MastFont_put_Size i32(ptr,i64) implemented -
MastFont_get_Bold i32(ptr,ptr) implemented -
MastFont_put_Bold i32(ptr,bool) implemented -
MastFont_get_Italic i32(ptr,ptr) implemented -
MastFont_put_Italic i32(ptr,bool) implemented -
MastFont_get_Underline i32(ptr,ptr) implemented -
MastFont_put_Underline i32(ptr,bool) implemented -
MastFont_get_Strikethrough i32(ptr,ptr) implemented -
MastFont_put_Strikethrough i32(ptr,bool) implemented -
MastFont_get_Weight i32(ptr,ptr) implemented -
MastFont_put_Weight i32(ptr,u16) implemented -
MastFont_get_Charset i32(ptr,ptr) implemented -
MastFont_put_Charset i32(ptr,u16) implemented -
MastFont_get_hFont i32(ptr,ptr) implemented -
MastFont_Clone i32(ptr,ptr) implemented -
MastFont_IsEqual i32(ptr,ptr) implemented -
MastFont_SetRatio i32(ptr,i32,i32) implemented -
MastFont_QueryTextMetrics i32(ptr,ptr) implemented -
MastFont_AddRefHfont i32(ptr,handle) implemented -
MastFont_ReleaseHfont i32(ptr,handle) implemented -
MastFont_SetHdc i32(ptr,handle) implemented -
MastFontDisp_GetTypeInfoCount i32(ptr,ptr) implemented -
MastFontDisp_GetTypeInfo i32(ptr,u32,u32,ptr) partial -
MastFontDisp_GetIDsOfNames i32(ptr,ptr,ptr,u32,u32,ptr) implemented -
MastFontDisp_Invoke i32(ptr,i32,ptr,u32,u16,ptr,ptr,ptr,ptr) implemented -
MastFontStream_GetClassID i32(ptr,ptr) implemented -
MastFontStream_IsDirty i32(ptr) implemented -
MastFontStream_Load i32(ptr,ptr) implemented -
MastFontStream_Save i32(ptr,ptr,bool) implemented -
MastFontStream_GetSizeMax i32(ptr,ptr) implemented -
MastFontPoints_EnumConnectionPoints i32(ptr,ptr) partial -
MastFontPoints_FindConnectionPoint i32(ptr,ptr,ptr) partial -
data MastAutoTables 7680

# How automation's types go into RPC's data.
module proxy oleauto
BSTR_UserSize u32(ptr,u32,ptr) implemented
BSTR_UserMarshal ptr(ptr,ptr,ptr) implemented
BSTR_UserUnmarshal ptr(ptr,ptr,ptr) implemented
BSTR_UserFree void(ptr,ptr) implemented

module proxy
MastWire_Refuse i32(ptr,ptr,ptr) partial -
MastWire_Free void(ptr,ptr) partial -

VARIANT_UserSize64 = oleaut32.MastWire_Refuse
VARIANT_UserSize = oleaut32.MastWire_Refuse @287
VARIANT_UserMarshal64 = oleaut32.MastWire_Refuse
VARIANT_UserMarshal = oleaut32.MastWire_Refuse @288
VARIANT_UserUnmarshal64 = oleaut32.MastWire_Refuse
VARIANT_UserUnmarshal = oleaut32.MastWire_Refuse @289
VARIANT_UserFree64 = oleaut32.MastWire_Free
VARIANT_UserFree = oleaut32.MastWire_Free @290
LPSAFEARRAY_UserSize64 = oleaut32.MastWire_Refuse
LPSAFEARRAY_UserSize = oleaut32.MastWire_Refuse @291
LPSAFEARRAY_UserMarshal64 = oleaut32.MastWire_Refuse
LPSAFEARRAY_UserMarshal = oleaut32.MastWire_Refuse @292
LPSAFEARRAY_UserUnmarshal64 = oleaut32.MastWire_Refuse
LPSAFEARRAY_UserUnmarshal = oleaut32.MastWire_Refuse @293
LPSAFEARRAY_UserFree64 = oleaut32.MastWire_Free
LPSAFEARRAY_UserFree = oleaut32.MastWire_Free @294
BSTR_UserSize64 = oleaut32.MastWire_Refuse
BSTR_UserMarshal64 = oleaut32.MastWire_Refuse
BSTR_UserUnmarshal64 = oleaut32.MastWire_Refuse
BSTR_UserFree64 = oleaut32.MastWire_Free
