# propsys.dll: helpers for PROPVARIANTs and VARIANTs, property keys, and the property store in memory.
dll propsys.dll 0x186100000

module propsys propvarutil
PropVariantToString i32(ptr,ptr,u32) implemented
VariantToString i32(ptr,ptr,u32) implemented
PropVariantToStringAlloc i32(ptr,ptr) implemented
VariantToStringAlloc i32(ptr,ptr) implemented
PropVariantToBSTR i32(ptr,ptr) implemented
PropVariantToStringWithDefault ptr(ptr,ptr) implemented
VariantToStringWithDefault ptr(ptr,ptr) implemented
PropVariantToStrRet i32(ptr,ptr) implemented
VariantToStrRet i32(ptr,ptr) implemented
PropVariantGetStringElem i32(ptr,u32,ptr) implemented
VariantGetStringElem i32(ptr,u32,ptr) implemented
PropVariantToStringVector i32(ptr,ptr,u32,ptr) implemented
VariantToStringArray i32(ptr,ptr,u32,ptr) implemented
PropVariantToStringVectorAlloc i32(ptr,ptr,ptr) implemented
VariantToStringArrayAlloc i32(ptr,ptr,ptr) implemented
PropVariantGetElementCount u32(ptr) implemented
VariantGetElementCount u32(ptr) implemented
PropVariantToGUID i32(ptr,ptr) implemented
VariantToGUID i32(ptr,ptr) implemented
PropVariantToFileTime i32(ptr,u32,ptr) implemented
VariantToFileTime i32(ptr,u32,ptr) implemented
VariantToDosDateTime i32(ptr,ptr,ptr) implemented
PropVariantGetFileTimeElem i32(ptr,u32,ptr) implemented
PropVariantToFileTimeVector i32(ptr,ptr,u32,ptr) implemented
PropVariantToFileTimeVectorAlloc i32(ptr,ptr,ptr) implemented
PropVariantToBuffer i32(ptr,ptr,u32) implemented
VariantToBuffer i32(ptr,ptr,u32) implemented
InitPropVariantFromBooleanVector i32(ptr,u32,ptr) implemented
InitVariantFromBooleanArray i32(ptr,u32,ptr) implemented
InitPropVariantFromBuffer i32(ptr,u32,ptr) implemented
InitVariantFromBuffer i32(ptr,u32,ptr) implemented
InitPropVariantFromFileTimeVector i32(ptr,u32,ptr) implemented
InitVariantFromFileTimeArray i32(ptr,u32,ptr) implemented
InitPropVariantFromFileTime i32(ptr,ptr) implemented
InitVariantFromFileTime i32(ptr,ptr) implemented
InitPropVariantFromCLSID i32(ptr,ptr) implemented
InitPropVariantFromGUIDAsString i32(ptr,ptr) implemented
InitVariantFromGUIDAsString i32(ptr,ptr) implemented
InitPropVariantFromResource i32(handle,u32,ptr) implemented
InitVariantFromResource i32(handle,u32,ptr) implemented
InitPropVariantFromStrRet i32(ptr,ptr,ptr) implemented
InitVariantFromStrRet i32(ptr,ptr,ptr) implemented
InitPropVariantFromStringVector i32(ptr,u32,ptr) implemented
InitVariantFromStringArray i32(ptr,u32,ptr) implemented
InitPropVariantFromStringAsVector i32(wstr,ptr) implemented
InitPropVariantFromPropVariantVectorElem i32(ptr,u32,ptr) implemented
InitVariantFromVariantArrayElem i32(ptr,u32,ptr) implemented
InitPropVariantVectorFromPropVariant i32(ptr,ptr) implemented
ClearPropVariantArray void(ptr,u32) implemented
ClearVariantArray void(ptr,u32) implemented
PropVariantToVariant i32(ptr,ptr) implemented
VariantToPropVariant i32(ptr,ptr) implemented
PropVariantChangeType i32(ptr,ptr,u32,u16) implemented
PropVariantCompareEx i32(ptr,ptr,u32,u32) implemented
VariantCompare i32(ptr,ptr) implemented
PropVariantToBoolean i32(ptr,ptr) implemented
PropVariantToBooleanWithDefault bool(ptr,bool) implemented
PropVariantToBooleanVector i32(ptr,ptr,u32,ptr) implemented
PropVariantToBooleanVectorAlloc i32(ptr,ptr,ptr) implemented
PropVariantGetBooleanElem i32(ptr,u32,ptr) implemented
VariantToBoolean i32(ptr,ptr) implemented
VariantToBooleanWithDefault bool(ptr,bool) implemented
VariantToBooleanArray i32(ptr,ptr,u32,ptr) implemented
VariantToBooleanArrayAlloc i32(ptr,ptr,ptr) implemented
VariantGetBooleanElem i32(ptr,u32,ptr) implemented
PropVariantToInt16 i32(ptr,ptr) implemented
PropVariantToInt16WithDefault i16(ptr,i16) implemented
PropVariantToInt16Vector i32(ptr,ptr,u32,ptr) implemented
PropVariantToInt16VectorAlloc i32(ptr,ptr,ptr) implemented
PropVariantGetInt16Elem i32(ptr,u32,ptr) implemented
InitPropVariantFromInt16Vector i32(ptr,u32,ptr) implemented
VariantToInt16 i32(ptr,ptr) implemented
VariantToInt16WithDefault i16(ptr,i16) implemented
VariantToInt16Array i32(ptr,ptr,u32,ptr) implemented
VariantToInt16ArrayAlloc i32(ptr,ptr,ptr) implemented
VariantGetInt16Elem i32(ptr,u32,ptr) implemented
InitVariantFromInt16Array i32(ptr,u32,ptr) implemented
PropVariantToUInt16 i32(ptr,ptr) implemented
PropVariantToUInt16WithDefault u16(ptr,u16) implemented
PropVariantToUInt16Vector i32(ptr,ptr,u32,ptr) implemented
PropVariantToUInt16VectorAlloc i32(ptr,ptr,ptr) implemented
PropVariantGetUInt16Elem i32(ptr,u32,ptr) implemented
InitPropVariantFromUInt16Vector i32(ptr,u32,ptr) implemented
VariantToUInt16 i32(ptr,ptr) implemented
VariantToUInt16WithDefault u16(ptr,u16) implemented
VariantToUInt16Array i32(ptr,ptr,u32,ptr) implemented
VariantToUInt16ArrayAlloc i32(ptr,ptr,ptr) implemented
VariantGetUInt16Elem i32(ptr,u32,ptr) implemented
InitVariantFromUInt16Array i32(ptr,u32,ptr) implemented
PropVariantToInt32 i32(ptr,ptr) implemented
PropVariantToInt32WithDefault i32(ptr,i32) implemented
PropVariantToInt32Vector i32(ptr,ptr,u32,ptr) implemented
PropVariantToInt32VectorAlloc i32(ptr,ptr,ptr) implemented
PropVariantGetInt32Elem i32(ptr,u32,ptr) implemented
InitPropVariantFromInt32Vector i32(ptr,u32,ptr) implemented
VariantToInt32 i32(ptr,ptr) implemented
VariantToInt32WithDefault i32(ptr,i32) implemented
VariantToInt32Array i32(ptr,ptr,u32,ptr) implemented
VariantToInt32ArrayAlloc i32(ptr,ptr,ptr) implemented
VariantGetInt32Elem i32(ptr,u32,ptr) implemented
InitVariantFromInt32Array i32(ptr,u32,ptr) implemented
PropVariantToUInt32 i32(ptr,ptr) implemented
PropVariantToUInt32WithDefault u32(ptr,u32) implemented
PropVariantToUInt32Vector i32(ptr,ptr,u32,ptr) implemented
PropVariantToUInt32VectorAlloc i32(ptr,ptr,ptr) implemented
PropVariantGetUInt32Elem i32(ptr,u32,ptr) implemented
InitPropVariantFromUInt32Vector i32(ptr,u32,ptr) implemented
VariantToUInt32 i32(ptr,ptr) implemented
VariantToUInt32WithDefault u32(ptr,u32) implemented
VariantToUInt32Array i32(ptr,ptr,u32,ptr) implemented
VariantToUInt32ArrayAlloc i32(ptr,ptr,ptr) implemented
VariantGetUInt32Elem i32(ptr,u32,ptr) implemented
InitVariantFromUInt32Array i32(ptr,u32,ptr) implemented
PropVariantToInt64 i32(ptr,ptr) implemented
PropVariantToInt64WithDefault i64(ptr,i64) implemented
PropVariantToInt64Vector i32(ptr,ptr,u32,ptr) implemented
PropVariantToInt64VectorAlloc i32(ptr,ptr,ptr) implemented
PropVariantGetInt64Elem i32(ptr,u32,ptr) implemented
InitPropVariantFromInt64Vector i32(ptr,u32,ptr) implemented
VariantToInt64 i32(ptr,ptr) implemented
VariantToInt64WithDefault i64(ptr,i64) implemented
VariantToInt64Array i32(ptr,ptr,u32,ptr) implemented
VariantToInt64ArrayAlloc i32(ptr,ptr,ptr) implemented
VariantGetInt64Elem i32(ptr,u32,ptr) implemented
InitVariantFromInt64Array i32(ptr,u32,ptr) implemented
PropVariantToUInt64 i32(ptr,ptr) implemented
PropVariantToUInt64WithDefault u64(ptr,u64) implemented
PropVariantToUInt64Vector i32(ptr,ptr,u32,ptr) implemented
PropVariantToUInt64VectorAlloc i32(ptr,ptr,ptr) implemented
PropVariantGetUInt64Elem i32(ptr,u32,ptr) implemented
InitPropVariantFromUInt64Vector i32(ptr,u32,ptr) implemented
VariantToUInt64 i32(ptr,ptr) implemented
VariantToUInt64WithDefault u64(ptr,u64) implemented
VariantToUInt64Array i32(ptr,ptr,u32,ptr) implemented
VariantToUInt64ArrayAlloc i32(ptr,ptr,ptr) implemented
VariantGetUInt64Elem i32(ptr,u32,ptr) implemented
InitVariantFromUInt64Array i32(ptr,u32,ptr) implemented
PropVariantToDouble i32(ptr,ptr) implemented
PropVariantToDoubleWithDefault f64(ptr,f64) implemented
PropVariantToDoubleVector i32(ptr,ptr,u32,ptr) implemented
PropVariantToDoubleVectorAlloc i32(ptr,ptr,ptr) implemented
PropVariantGetDoubleElem i32(ptr,u32,ptr) implemented
InitPropVariantFromDoubleVector i32(ptr,u32,ptr) implemented
VariantToDouble i32(ptr,ptr) implemented
VariantToDoubleWithDefault f64(ptr,f64) implemented
VariantToDoubleArray i32(ptr,ptr,u32,ptr) implemented
VariantToDoubleArrayAlloc i32(ptr,ptr,ptr) implemented
VariantGetDoubleElem i32(ptr,u32,ptr) implemented
InitVariantFromDoubleArray i32(ptr,u32,ptr) implemented
StgSerializePropVariant i32(ptr,ptr,ptr) implemented
StgDeserializePropVariant i32(ptr,u32,ptr) implemented

module propsys propsys
PSStringFromPropertyKey i32(ptr,ptr,u32) implemented
PSPropertyKeyFromString i32(wstr,ptr) implemented
PSGetPropertyKeyFromName i32(wstr,ptr) implemented
PSGetNameFromPropertyKey i32(ptr,ptr) implemented
PSGetPropertyDescription i32(ptr,ptr,ptr) partial
PSGetPropertyDescriptionByName i32(wstr,ptr,ptr) partial
PSGetPropertyDescriptionListFromString i32(ptr,ptr,ptr) partial
PSEnumeratePropertyDescriptions i32(u32,ptr,ptr) partial
PSGetPropertySystem i32(ptr,ptr) partial
PSGetItemPropertyHandler i32(ptr,u32,ptr,ptr) partial
PSLookupPropertyHandlerCLSID i32(wstr,ptr) implemented
PSRegisterPropertySchema i32(wstr) partial
PSUnregisterPropertySchema i32(wstr) partial
PSRefreshPropertySchema i32() implemented
PSCoerceToCanonicalValue i32(ptr,ptr) partial
PSFormatForDisplay i32(ptr,ptr,u32,ptr,u32) implemented
PSFormatForDisplayAlloc i32(ptr,ptr,u32,ptr) implemented
PSCreateMemoryPropertyStore i32(ptr,ptr) implemented
PSCreatePropertyStoreFromObject i32(ptr,u32,ptr,ptr) partial
PSGetPropertyValue i32(ptr,ptr,ptr) partial
PSSetPropertyValue i32(ptr,ptr,ptr) partial
PSGetPropertyFromPropertyStorage i32(ptr,u32,ptr,ptr) partial
PSGetNamedPropertyFromPropertyStorage i32(ptr,u32,wstr,ptr) partial
PSPropertyBag_ReadType i32(ptr,wstr,ptr,u16) implemented
PSPropertyBag_ReadStr i32(ptr,wstr,ptr,u32) implemented
PSPropertyBag_ReadStrAlloc i32(ptr,wstr,ptr) implemented
PSPropertyBag_ReadBSTR i32(ptr,wstr,ptr) implemented
PSPropertyBag_WriteStr i32(ptr,wstr,wstr) implemented
PSPropertyBag_WriteBSTR i32(ptr,wstr,ptr) implemented
PSPropertyBag_ReadGUID i32(ptr,wstr,ptr) implemented
PSPropertyBag_WriteGUID i32(ptr,wstr,ptr) implemented
PSPropertyBag_ReadPropertyKey i32(ptr,wstr,ptr) implemented
PSPropertyBag_WritePropertyKey i32(ptr,wstr,ptr) implemented
PSPropertyBag_ReadPOINTL i32(ptr,wstr,ptr) implemented
PSPropertyBag_WritePOINTL i32(ptr,wstr,ptr) implemented
PSPropertyBag_ReadPOINTS i32(ptr,wstr,ptr) implemented
PSPropertyBag_WritePOINTS i32(ptr,wstr,ptr) implemented
PSPropertyBag_ReadRECTL i32(ptr,wstr,ptr) implemented
PSPropertyBag_WriteRECTL i32(ptr,wstr,ptr) implemented
PSPropertyBag_ReadUnknown i32(ptr,wstr,ptr,ptr) implemented
PSPropertyBag_WriteUnknown i32(ptr,wstr,ptr) implemented
PSPropertyBag_ReadStream i32(ptr,wstr,ptr) implemented
PSPropertyBag_WriteStream i32(ptr,wstr,ptr) implemented
PSPropertyBag_Delete i32(ptr,wstr) implemented
PSPropertyBag_ReadBOOL i32(ptr,wstr,ptr) implemented
PSPropertyBag_WriteBOOL i32(ptr,wstr,bool) implemented
PSPropertyBag_ReadSHORT i32(ptr,wstr,ptr) implemented
PSPropertyBag_WriteSHORT i32(ptr,wstr,i16) implemented
PSPropertyBag_ReadInt i32(ptr,wstr,ptr) implemented
PSPropertyBag_WriteInt i32(ptr,wstr,i32) implemented
PSPropertyBag_ReadLONG i32(ptr,wstr,ptr) implemented
PSPropertyBag_WriteLONG i32(ptr,wstr,i32) implemented
PSPropertyBag_ReadDWORD i32(ptr,wstr,ptr) implemented
PSPropertyBag_WriteDWORD i32(ptr,wstr,u32) implemented
PSPropertyBag_ReadULONGLONG i32(ptr,wstr,ptr) implemented
PSPropertyBag_WriteULONGLONG i32(ptr,wstr,u64) implemented

# The objects' methods.
same ole32.dll MastObject_QueryInterface MastObject_AddRef MastObject_Release

module propsys
MastStore_GetCount i32(ptr,ptr) implemented -
MastStore_GetAt i32(ptr,u32,ptr) implemented -
MastStore_GetValue i32(ptr,ptr,ptr) implemented -
MastStore_SetValue i32(ptr,ptr,ptr) implemented -
MastStore_Commit i32(ptr) implemented -
MastStore_GetState i32(ptr,ptr,ptr) implemented -
MastStore_GetValueAndState i32(ptr,ptr,ptr,ptr) implemented -
MastStore_SetState i32(ptr,ptr,u32) implemented -
MastStore_SetValueAndState i32(ptr,ptr,ptr,u32) implemented -
MastStore_GetNamedValue i32(ptr,ptr,ptr) implemented -
MastStore_SetNamedValue i32(ptr,ptr,ptr) implemented -
MastStore_GetNameCount i32(ptr,ptr) implemented -
MastStore_GetNameAt i32(ptr,u32,ptr) implemented -
MastStore_Read i32(ptr,ptr,ptr,ptr) implemented -
MastStore_Write i32(ptr,ptr,ptr) implemented -
data MastPropTables 1536
