# msvcrt.dll: the C runtime of Windows before the Universal one, which mingw-w64 builds for by default and which
# older Microsoft compilers link to. It has the Universal runtime's functions, from `same` at the end, and these of
# its own: how a program started, its three FILEs, and the printf family, which it exports where the Universal
# runtime has them inline.
dll msvcrt.dll 0x181800000

module crt crt
__getmainargs i32(ptr,ptr,ptr,i32,ptr) partial -
__wgetmainargs i32(ptr,ptr,ptr,i32,ptr) partial -
__p___initenv ptr() implemented -
__p___winitenv ptr() implemented -
_onexit ptr(ptr) implemented -
__dllonexit ptr(ptr,ptr,ptr) partial -
_lock void(i32) partial -
_unlock void(i32) partial -
_XcptFilter i32(u32,ptr) partial -
_amsg_exit void(i32) implemented -
__set_app_type = ucrtbase._set_app_type
atexit = ucrtbase._crt_atexit
data __initenv 8
data __winitenv 8
data _acmdln 8
data _wcmdln 8
data _commode 4
data _fmode 4
data _iob 144
?terminate@@YAXXZ = ucrtbase.terminate
??1type_info@@UEAA@XZ guest partial

module conio crt
_cgets ptr(ptr) implemented

module crt_io crt
__iob_func ptr() implemented -
vfprintf i32(ptr,str,ptr) partial
vprintf i32(str,ptr) partial
vfwprintf i32(ptr,wstr,ptr) partial
vwprintf i32(wstr,ptr) partial
vsprintf i32(ptr,str,ptr) partial
_vsnprintf i32(ptr,u64,str,ptr) partial
_vsnwprintf i32(ptr,u64,wstr,ptr) partial
fprintf i32(ptr,str) partial
printf i32(str) partial
fwprintf i32(ptr,wstr) partial
wprintf i32(wstr) partial
sprintf i32(ptr,str) partial
_snprintf i32(ptr,u64,str) partial
_snwprintf i32(ptr,u64,wstr) partial
sprintf_s i32(ptr,u64,str) partial
vsprintf_s i32(ptr,u64,str,ptr) partial
swprintf_s i32(ptr,u64,wstr) partial
vswprintf_s i32(ptr,u64,wstr,ptr) partial

module oldcrt crt
_encoded_null ptr() implemented
_crt_debugger_hook void(i32) implemented -
__crtGetShowWindowMode i32() implemented -
__crtTerminateProcess void(u32) implemented -
__crtUnhandledException i32(ptr) implemented -
__crtCapturePreviousContext void(ptr) implemented -
_encode_pointer = ntdll.RtlEncodePointer
_decode_pointer = ntdll.RtlDecodePointer
_malloc_crt = ucrtbase.malloc
_calloc_crt = ucrtbase.calloc
_realloc_crt = ucrtbase.realloc
__crtSetUnhandledExceptionFilter = kernelbase.SetUnhandledExceptionFilter
__CppXcptFilter = msvcrt._XcptFilter

# C++: the classes that the runtime exports, run-time type information and operators new and delete. The
# names the compiler gives are forwards to the DLL's own functions, which `cxxlib` has.
module cxxlib -
MastCxxDropThrown ptr(ptr) implemented -
exception_new ptr(ptr) implemented -
exception_from ptr(ptr,ptr) implemented -
exception_from_text ptr(ptr,ptr) implemented -
exception_kept ptr(ptr,ptr,i32) implemented -
exception_copy ptr(ptr,ptr) implemented -
exception_end void(ptr) implemented -
exception_assign ptr(ptr,ptr) implemented -
exception_delete ptr(ptr,u32) implemented -
exception_what ptr(ptr) implemented -
bad_cast_from ptr(ptr,ptr) implemented -
bad_cast_from_ref ptr(ptr,ptr) implemented -
bad_cast_new ptr(ptr) implemented -
bad_cast_copy ptr(ptr,ptr) implemented -
bad_cast_delete ptr(ptr,u32) implemented -
bad_typeid_from ptr(ptr,ptr) implemented -
bad_typeid_new ptr(ptr) implemented -
bad_typeid_copy ptr(ptr,ptr) implemented -
bad_typeid_delete ptr(ptr,u32) implemented -
non_rtti_from ptr(ptr,ptr) implemented -
non_rtti_copy ptr(ptr,ptr) implemented -
non_rtti_delete ptr(ptr,u32) implemented -
bad_alloc_new ptr(ptr) implemented -
bad_alloc_from ptr(ptr,ptr) implemented -
bad_alloc_copy ptr(ptr,ptr) implemented -
bad_alloc_delete ptr(ptr,u32) implemented -
type_info_delete ptr(ptr,u32) implemented -
type_info_name ptr(ptr) implemented -
type_info_name_in ptr(ptr,ptr) implemented -
type_info_raw_name ptr(ptr) implemented -
type_info_equal i32(ptr,ptr) implemented -
type_info_unequal i32(ptr,ptr) implemented -
type_info_before i32(ptr,ptr) implemented -
type_info_forget void(ptr) implemented -
type_info_forget_static void(ptr) implemented -
operator_new ptr(u64) implemented -
operator_new_debug ptr(u64,i32,ptr,i32) implemented -
operator_delete void(ptr) implemented -
operator_delete_sized void(ptr,u64) implemented -
__RTDynamicCast ptr(ptr,i32,ptr,ptr,i32) implemented
__RTtypeid ptr(ptr) implemented
__RTCastToVoid ptr(ptr) implemented
?set_terminate@@YAP6AXXZP6AXXZ@Z = ucrtbase.set_terminate
?_set_new_handler@@YAP6AH_K@ZP6AH_K@Z@Z = ucrtbase._set_new_handler
?_query_new_handler@@YAP6AH_K@ZXZ = ucrtbase._query_new_handler
?_set_new_mode@@YAHH@Z = ucrtbase._set_new_mode
?_query_new_mode@@YAHXZ = ucrtbase._query_new_mode
?_set_se_translator@@YAP6AXIPEAU_EXCEPTION_POINTERS@@@ZP6AXI0@Z@Z = ucrtbase._set_se_translator
data ??_7type_info@@6B@ 8 8
data ??_7exception@std@@6B@ 16 8
data ??_7bad_cast@std@@6B@ 16 8
data ??_7bad_typeid@std@@6B@ 16 8
data ??_7__non_rtti_object@std@@6B@ 16 8
data ??_7bad_alloc@std@@6B@ 16 8
data MastCxxTypes 1664
??0exception@std@@QEAA@XZ = msvcrt.exception_new
??0exception@std@@QEAA@AEBQEBD@Z = msvcrt.exception_from
??0exception@std@@QEAA@AEBQEBDH@Z = msvcrt.exception_kept
??0exception@std@@QEAA@AEBV01@@Z = msvcrt.exception_copy
??1exception@std@@UEAA@XZ = msvcrt.exception_end
??4exception@std@@QEAAAEAV01@AEBV01@@Z = msvcrt.exception_assign
??_Gexception@std@@UEAAPEAXI@Z = msvcrt.exception_delete
??_Eexception@std@@UEAAPEAXI@Z = msvcrt.exception_delete
?what@exception@std@@UEBAPEBDXZ = msvcrt.exception_what
??0bad_cast@std@@QEAA@PEBD@Z = msvcrt.bad_cast_from
??0bad_cast@std@@AEAA@PEBQEBD@Z = msvcrt.bad_cast_from_ref
??0bad_cast@std@@QEAA@AEBQEBD@Z = msvcrt.bad_cast_from_ref
??_Fbad_cast@std@@QEAAXXZ = msvcrt.bad_cast_new
??0bad_cast@std@@QEAA@AEBV01@@Z = msvcrt.bad_cast_copy
??1bad_cast@std@@UEAA@XZ = msvcrt.exception_end
??4bad_cast@std@@QEAAAEAV01@AEBV01@@Z = msvcrt.exception_assign
??_Gbad_cast@std@@UEAAPEAXI@Z = msvcrt.bad_cast_delete
??_Ebad_cast@std@@UEAAPEAXI@Z = msvcrt.bad_cast_delete
??0bad_typeid@std@@QEAA@PEBD@Z = msvcrt.bad_typeid_from
??_Fbad_typeid@std@@QEAAXXZ = msvcrt.bad_typeid_new
??0bad_typeid@std@@QEAA@AEBV01@@Z = msvcrt.bad_typeid_copy
??1bad_typeid@std@@UEAA@XZ = msvcrt.exception_end
??4bad_typeid@std@@QEAAAEAV01@AEBV01@@Z = msvcrt.exception_assign
??_Gbad_typeid@std@@UEAAPEAXI@Z = msvcrt.bad_typeid_delete
??_Ebad_typeid@std@@UEAAPEAXI@Z = msvcrt.bad_typeid_delete
??0__non_rtti_object@std@@QEAA@PEBD@Z = msvcrt.non_rtti_from
??0__non_rtti_object@std@@QEAA@AEBV01@@Z = msvcrt.non_rtti_copy
??1__non_rtti_object@std@@UEAA@XZ = msvcrt.exception_end
??4__non_rtti_object@std@@QEAAAEAV01@AEBV01@@Z = msvcrt.exception_assign
??_G__non_rtti_object@std@@UEAAPEAXI@Z = msvcrt.non_rtti_delete
??_E__non_rtti_object@std@@UEAAPEAXI@Z = msvcrt.non_rtti_delete
??0bad_alloc@std@@QEAA@XZ = msvcrt.bad_alloc_new
??0bad_alloc@std@@QEAA@PEBD@Z = msvcrt.bad_alloc_from
??0bad_alloc@std@@QEAA@AEBV01@@Z = msvcrt.bad_alloc_copy
??1bad_alloc@std@@UEAA@XZ = msvcrt.exception_end
??4bad_alloc@std@@QEAAAEAV01@AEBV01@@Z = msvcrt.exception_assign
??_Gbad_alloc@std@@UEAAPEAXI@Z = msvcrt.bad_alloc_delete
??_Ebad_alloc@std@@UEAAPEAXI@Z = msvcrt.bad_alloc_delete
??_Gtype_info@@UEAAPEAXI@Z = msvcrt.type_info_delete
??_Etype_info@@UEAAPEAXI@Z = msvcrt.type_info_delete
?name@type_info@@QEBAPEBDXZ = msvcrt.type_info_name
?_name_internal_method@type_info@@QEBAPEBDPEAU__type_info_node@@@Z = msvcrt.type_info_name_in
?raw_name@type_info@@QEBAPEBDXZ = msvcrt.type_info_raw_name
??8type_info@@QEBAHAEBV0@@Z = msvcrt.type_info_equal
??8type_info@@QEBA_NAEBV0@@Z = msvcrt.type_info_equal
??9type_info@@QEBAHAEBV0@@Z = msvcrt.type_info_unequal
??9type_info@@QEBA_NAEBV0@@Z = msvcrt.type_info_unequal
?before@type_info@@QEBAHAEBV0@@Z = msvcrt.type_info_before
?before@type_info@@QEBA_NAEBV0@@Z = msvcrt.type_info_before
?_type_info_dtor_internal_method@type_info@@QEAAXXZ = msvcrt.type_info_forget
?_Type_info_dtor@type_info@@CAXPEAV1@@Z = msvcrt.type_info_forget_static
??2@YAPEAX_K@Z = msvcrt.operator_new
??_U@YAPEAX_K@Z = msvcrt.operator_new
??2@YAPEAX_KHPEBDH@Z = msvcrt.operator_new_debug
??_U@YAPEAX_KHPEBDH@Z = msvcrt.operator_new_debug
??3@YAXPEAX@Z = msvcrt.operator_delete
??_V@YAXPEAX@Z = msvcrt.operator_delete
??3@YAXPEAX_K@Z = msvcrt.operator_delete_sized
??_V@YAXPEAX_K@Z = msvcrt.operator_delete_sized

same ucrtbase.dll

module crt_more crt
sscanf i32(str,str) partial
sscanf_s i32(str,str) partial
swscanf i32(wstr,wstr) partial
swscanf_s i32(wstr,wstr) partial
fscanf i32(ptr,str) partial
_vscprintf i32(str,ptr) partial
_vscwprintf i32(wstr,ptr) partial
_scprintf i32(str) partial
_scwprintf i32(wstr) partial
_snwprintf_s i32(ptr,u64,u64,wstr) partial
_snprintf_s i32(ptr,u64,u64,str) partial
_tempnam ptr(str,str) partial
___lc_handle_func ptr() implemented -
time = ucrtbase._time64
ctime = ucrtbase._ctime64
_wctime = ucrtbase._wctime64
_setjmp = ucrtbase.__intrinsic_setjmp
_setjmpex = ucrtbase.__intrinsic_setjmpex
___mb_cur_max_l_func = ucrtbase.___mb_cur_max_func
??0exception@@QEAA@XZ = msvcrt.exception_new
??0exception@@QEAA@AEBQEBDH@Z = msvcrt.exception_kept
??0exception@@QEAA@AEBQEBD@Z = msvcrt.exception_from
??0exception@@QEAA@AEBV0@@Z = msvcrt.exception_copy
??1exception@@UEAA@XZ = msvcrt.exception_end
?what@exception@@UEBAPEBDXZ = msvcrt.exception_what
data __badioinfo 96
data __pioinfo 512
data __mb_cur_max 4
