# vcruntime140.dll: the part of the C runtime that belongs to the compiler.
dll vcruntime140.dll 0x181400000
same ucrtbase.dll memcpy memmove memset memcmp memchr strchr strrchr strstr wcschr wcsrchr wcsstr _purecall _set_se_translator longjmp __intrinsic_setjmp __intrinsic_setjmpex _CxxThrowException __CxxFrameHandler3 __CxxFrameHandler2 __CxxFrameHandler __std_exception_copy __std_exception_destroy __std_type_info_compare __std_type_info_hash __std_type_info_name __std_type_info_destroy_list __std_terminate __current_exception __current_exception_context __processing_throw __uncaught_exception __uncaught_exceptions __C_specific_handler __C_specific_handler_noexcept __DestructExceptionObject __AdjustPointer

# C++ types: type_info, run-time type information, and the classes that a failed dynamic_cast or typeid throws.
data ??_7type_info@@6B@ 8 8
data ??_7exception@std@@6B@ 16 8
data ??_7bad_cast@std@@6B@ 16 8
data ??_7bad_typeid@std@@6B@ 16 8
data ??_7__non_rtti_object@std@@6B@ 16 8
data ??_7bad_alloc@std@@6B@ 16 8
data MastCxxTypes 1664
??0exception@std@@QEAA@XZ = vcruntime140.exception_new
??0exception@std@@QEAA@AEBQEBD@Z = vcruntime140.exception_from
??0exception@std@@QEAA@AEBQEBDH@Z = vcruntime140.exception_kept
??0exception@std@@QEAA@AEBV01@@Z = vcruntime140.exception_copy
??1exception@std@@UEAA@XZ = vcruntime140.exception_end
??4exception@std@@QEAAAEAV01@AEBV01@@Z = vcruntime140.exception_assign
??_Gexception@std@@UEAAPEAXI@Z = vcruntime140.exception_delete
??_Eexception@std@@UEAAPEAXI@Z = vcruntime140.exception_delete
?what@exception@std@@UEBAPEBDXZ = vcruntime140.exception_what
??0bad_cast@std@@QEAA@PEBD@Z = vcruntime140.bad_cast_from
??0bad_cast@std@@AEAA@PEBQEBD@Z = vcruntime140.bad_cast_from_ref
??0bad_cast@std@@QEAA@AEBQEBD@Z = vcruntime140.bad_cast_from_ref
??_Fbad_cast@std@@QEAAXXZ = vcruntime140.bad_cast_new
??0bad_cast@std@@QEAA@AEBV01@@Z = vcruntime140.bad_cast_copy
??1bad_cast@std@@UEAA@XZ = vcruntime140.exception_end
??4bad_cast@std@@QEAAAEAV01@AEBV01@@Z = vcruntime140.exception_assign
??_Gbad_cast@std@@UEAAPEAXI@Z = vcruntime140.bad_cast_delete
??_Ebad_cast@std@@UEAAPEAXI@Z = vcruntime140.bad_cast_delete
??0bad_typeid@std@@QEAA@PEBD@Z = vcruntime140.bad_typeid_from
??_Fbad_typeid@std@@QEAAXXZ = vcruntime140.bad_typeid_new
??0bad_typeid@std@@QEAA@AEBV01@@Z = vcruntime140.bad_typeid_copy
??1bad_typeid@std@@UEAA@XZ = vcruntime140.exception_end
??4bad_typeid@std@@QEAAAEAV01@AEBV01@@Z = vcruntime140.exception_assign
??_Gbad_typeid@std@@UEAAPEAXI@Z = vcruntime140.bad_typeid_delete
??_Ebad_typeid@std@@UEAAPEAXI@Z = vcruntime140.bad_typeid_delete
??0__non_rtti_object@std@@QEAA@PEBD@Z = vcruntime140.non_rtti_from
??0__non_rtti_object@std@@QEAA@AEBV01@@Z = vcruntime140.non_rtti_copy
??1__non_rtti_object@std@@UEAA@XZ = vcruntime140.exception_end
??4__non_rtti_object@std@@QEAAAEAV01@AEBV01@@Z = vcruntime140.exception_assign
??_G__non_rtti_object@std@@UEAAPEAXI@Z = vcruntime140.non_rtti_delete
??_E__non_rtti_object@std@@UEAAPEAXI@Z = vcruntime140.non_rtti_delete
??0bad_alloc@std@@QEAA@XZ = vcruntime140.bad_alloc_new
??0bad_alloc@std@@QEAA@PEBD@Z = vcruntime140.bad_alloc_from
??0bad_alloc@std@@QEAA@AEBV01@@Z = vcruntime140.bad_alloc_copy
??1bad_alloc@std@@UEAA@XZ = vcruntime140.exception_end
??4bad_alloc@std@@QEAAAEAV01@AEBV01@@Z = vcruntime140.exception_assign
??_Gbad_alloc@std@@UEAAPEAXI@Z = vcruntime140.bad_alloc_delete
??_Ebad_alloc@std@@UEAAPEAXI@Z = vcruntime140.bad_alloc_delete
??_Gtype_info@@UEAAPEAXI@Z = vcruntime140.type_info_delete
??_Etype_info@@UEAAPEAXI@Z = vcruntime140.type_info_delete
?name@type_info@@QEBAPEBDXZ = vcruntime140.type_info_name
?_name_internal_method@type_info@@QEBAPEBDPEAU__type_info_node@@@Z = vcruntime140.type_info_name_in
?raw_name@type_info@@QEBAPEBDXZ = vcruntime140.type_info_raw_name
??8type_info@@QEBAHAEBV0@@Z = vcruntime140.type_info_equal
??8type_info@@QEBA_NAEBV0@@Z = vcruntime140.type_info_equal
??9type_info@@QEBAHAEBV0@@Z = vcruntime140.type_info_unequal
??9type_info@@QEBA_NAEBV0@@Z = vcruntime140.type_info_unequal
?before@type_info@@QEBAHAEBV0@@Z = vcruntime140.type_info_before
?before@type_info@@QEBA_NAEBV0@@Z = vcruntime140.type_info_before
?_type_info_dtor_internal_method@type_info@@QEAAXXZ = vcruntime140.type_info_forget
?_Type_info_dtor@type_info@@CAXPEAV1@@Z = vcruntime140.type_info_forget_static
same msvcrt.dll MastCxxDropThrown exception_new exception_from exception_kept exception_copy exception_end exception_assign exception_delete exception_what bad_cast_from bad_cast_from_ref bad_cast_new bad_cast_copy bad_cast_delete bad_typeid_from bad_typeid_new bad_typeid_copy bad_typeid_delete non_rtti_from non_rtti_copy non_rtti_delete bad_alloc_new bad_alloc_from bad_alloc_copy bad_alloc_delete type_info_delete type_info_name type_info_name_in type_info_raw_name type_info_equal type_info_unequal type_info_before type_info_forget type_info_forget_static __RTDynamicCast __RTtypeid __RTCastToVoid

module crt_more -
__vcrt_InitializeCriticalSectionEx bool(ptr,u32,u32) implemented
__vcrt_GetModuleFileNameW u32(handle,ptr,u32) implemented
__vcrt_LoadLibraryExW handle(wstr,handle,u32) implemented
__telemetry_main_invoke_trigger void(ptr) implemented
__telemetry_main_return_trigger void(ptr) implemented
_SetWinRTOutOfMemoryExceptionCallback ptr(ptr) partial
set_unexpected ptr(ptr) partial
unexpected void() partial
_set_purecall_handler = ucrtbase._set_purecall_handler
_get_purecall_handler = ucrtbase._get_purecall_handler
__unDName = ucrtbase.__unDName
__unDNameEx = ucrtbase.__unDNameEx
