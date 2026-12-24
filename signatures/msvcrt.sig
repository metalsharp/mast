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
_filbuf i32(ptr) implemented -
_filwbuf u16(ptr) implemented -
_flsbuf i32(i32,ptr) implemented -
_flswbuf u16(i32,ptr) implemented -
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
# Not forwards to ntdll.dll: those take their argument off a 32-bit stack themselves.
_encode_pointer ptr(ptr) implemented
_decode_pointer ptr(ptr) implemented
wcstok ptr(ptr,wstr) implemented
set_unexpected ptr(ptr) partial
unexpected void() partial
_get_osplatform i32(ptr) implemented -
_get_osver i32(ptr) implemented -
_get_winver i32(ptr) implemented -
_get_winmajor i32(ptr) implemented -
_get_winminor i32(ptr) implemented -
_get_sbh_threshold u64() implemented -
_set_sbh_threshold i32(u64) implemented -
_get_amblksiz i32(ptr) implemented -
_set_amblksiz i32(u64) implemented -
_dosmaperr void(u32) implemented -
__lconv_init i32() implemented -
_cgetws ptr(ptr) implemented
tmpnam ptr(ptr) implemented
_wtmpnam ptr(ptr) implemented
_strcmpi = ucrtbase._stricmp
_wgetdcwd_nolock = ucrtbase._wgetdcwd
_getdcwd_nolock = ucrtbase._getdcwd
?unexpected@@YAXXZ = msvcrt.unexpected
?set_unexpected@@YAP6AXXZP6AXXZ@Z = msvcrt.set_unexpected
_printf_l i32(str,ptr) partial
_vprintf_l i32(str,ptr,ptr) partial
printf_s i32(str) partial
vprintf_s i32(str,ptr) partial
_printf_s_l i32(str,ptr) partial
_vprintf_s_l i32(str,ptr,ptr) partial
_printf_p i32(str) partial
_vprintf_p i32(str,ptr) partial
_printf_p_l i32(str,ptr) partial
_vprintf_p_l i32(str,ptr,ptr) partial
_fprintf_l i32(ptr,str,ptr) partial
_vfprintf_l i32(ptr,str,ptr,ptr) partial
fprintf_s i32(ptr,str) partial
vfprintf_s i32(ptr,str,ptr) partial
_fprintf_s_l i32(ptr,str,ptr) partial
_vfprintf_s_l i32(ptr,str,ptr,ptr) partial
_fprintf_p i32(ptr,str) partial
_vfprintf_p i32(ptr,str,ptr) partial
_fprintf_p_l i32(ptr,str,ptr) partial
_vfprintf_p_l i32(ptr,str,ptr,ptr) partial
_sprintf_l i32(ptr,str,ptr) partial
_vsprintf_l i32(ptr,str,ptr,ptr) partial
_sprintf_s_l i32(ptr,u64,str,ptr) partial
_vsprintf_s_l i32(ptr,u64,str,ptr,ptr) partial
_sprintf_p i32(ptr,u64,str) partial
_vsprintf_p i32(ptr,u64,str,ptr) partial
_sprintf_p_l i32(ptr,u64,str,ptr) partial
_vsprintf_p_l i32(ptr,u64,str,ptr,ptr) partial
_snprintf_l i32(ptr,u64,str,ptr) partial
_vsnprintf_l i32(ptr,u64,str,ptr,ptr) partial
_snprintf_c i32(ptr,u64,str) partial
_vsnprintf_c i32(ptr,u64,str,ptr) partial
_snprintf_c_l i32(ptr,u64,str,ptr) partial
_vsnprintf_c_l i32(ptr,u64,str,ptr,ptr) partial
_vsnprintf_s i32(ptr,u64,u64,str,ptr) partial
_snprintf_s_l i32(ptr,u64,u64,str,ptr) partial
_vsnprintf_s_l i32(ptr,u64,u64,str,ptr,ptr) partial
vsnprintf i32(ptr,u64,str,ptr) partial
vsnprintf_s i32(ptr,u64,u64,str,ptr) partial
_scprintf_l i32(str,ptr) partial
_vscprintf_l i32(str,ptr,ptr) partial
_scprintf_p i32(str) partial
_vscprintf_p i32(str,ptr) partial
_scprintf_p_l i32(str,ptr) partial
_vscprintf_p_l i32(str,ptr,ptr) partial
_cprintf i32(str) partial
_vcprintf i32(str,ptr) partial
_cprintf_l i32(str,ptr) partial
_vcprintf_l i32(str,ptr,ptr) partial
_cprintf_s i32(str) partial
_vcprintf_s i32(str,ptr) partial
_cprintf_s_l i32(str,ptr) partial
_vcprintf_s_l i32(str,ptr,ptr) partial
_cprintf_p i32(str) partial
_vcprintf_p i32(str,ptr) partial
_cprintf_p_l i32(str,ptr) partial
_vcprintf_p_l i32(str,ptr,ptr) partial
_wprintf_l i32(wstr,ptr) partial
_vwprintf_l i32(wstr,ptr,ptr) partial
wprintf_s i32(wstr) partial
vwprintf_s i32(wstr,ptr) partial
_wprintf_s_l i32(wstr,ptr) partial
_vwprintf_s_l i32(wstr,ptr,ptr) partial
_wprintf_p i32(wstr) partial
_vwprintf_p i32(wstr,ptr) partial
_wprintf_p_l i32(wstr,ptr) partial
_vwprintf_p_l i32(wstr,ptr,ptr) partial
_fwprintf_l i32(ptr,wstr,ptr) partial
_vfwprintf_l i32(ptr,wstr,ptr,ptr) partial
fwprintf_s i32(ptr,wstr) partial
vfwprintf_s i32(ptr,wstr,ptr) partial
_fwprintf_s_l i32(ptr,wstr,ptr) partial
_vfwprintf_s_l i32(ptr,wstr,ptr,ptr) partial
_fwprintf_p i32(ptr,wstr) partial
_vfwprintf_p i32(ptr,wstr,ptr) partial
_fwprintf_p_l i32(ptr,wstr,ptr) partial
_vfwprintf_p_l i32(ptr,wstr,ptr,ptr) partial
swprintf i32(ptr,wstr) partial
vswprintf i32(ptr,wstr,ptr) partial
_swprintf i32(ptr,wstr) partial
_vswprintf i32(ptr,wstr,ptr) partial
__swprintf_l i32(ptr,wstr,ptr) partial
__vswprintf_l i32(ptr,wstr,ptr,ptr) partial
_swprintf_c i32(ptr,u64,wstr) partial
_vswprintf_c i32(ptr,u64,wstr,ptr) partial
_swprintf_c_l i32(ptr,u64,wstr,ptr) partial
_vswprintf_c_l i32(ptr,u64,wstr,ptr,ptr) partial
_swprintf_s_l i32(ptr,u64,wstr,ptr) partial
_vswprintf_s_l i32(ptr,u64,wstr,ptr,ptr) partial
_swprintf_p i32(ptr,u64,wstr) partial
_vswprintf_p i32(ptr,u64,wstr,ptr) partial
_swprintf_p_l i32(ptr,u64,wstr,ptr) partial
_vswprintf_p_l i32(ptr,u64,wstr,ptr,ptr) partial
_snwprintf_l i32(ptr,u64,wstr,ptr) partial
_vsnwprintf_l i32(ptr,u64,wstr,ptr,ptr) partial
_snwprintf_c i32(ptr,u64,wstr) partial
_vsnwprintf_c i32(ptr,u64,wstr,ptr) partial
_snwprintf_c_l i32(ptr,u64,wstr,ptr) partial
_vsnwprintf_c_l i32(ptr,u64,wstr,ptr,ptr) partial
_vsnwprintf_s i32(ptr,u64,u64,wstr,ptr) partial
_snwprintf_s_l i32(ptr,u64,u64,wstr,ptr) partial
_vsnwprintf_s_l i32(ptr,u64,u64,wstr,ptr,ptr) partial
_scwprintf_l i32(wstr,ptr) partial
_vscwprintf_l i32(wstr,ptr,ptr) partial
_scwprintf_p i32(wstr) partial
_vscwprintf_p i32(wstr,ptr) partial
_scwprintf_p_l i32(wstr,ptr) partial
_vscwprintf_p_l i32(wstr,ptr,ptr) partial
_cwprintf i32(wstr) partial
_vcwprintf i32(wstr,ptr) partial
_cwprintf_l i32(wstr,ptr) partial
_vcwprintf_l i32(wstr,ptr,ptr) partial
_cwprintf_s i32(wstr) partial
_vcwprintf_s i32(wstr,ptr) partial
_cwprintf_s_l i32(wstr,ptr) partial
_vcwprintf_s_l i32(wstr,ptr,ptr) partial
_cwprintf_p i32(wstr) partial
_vcwprintf_p i32(wstr,ptr) partial
_cwprintf_p_l i32(wstr,ptr) partial
_vcwprintf_p_l i32(wstr,ptr,ptr) partial
scanf i32(str) partial
vscanf i32(str,ptr) partial
_scanf_l i32(str,ptr) partial
vfscanf i32(ptr,str,ptr) partial
_fscanf_l i32(ptr,str,ptr) partial
vsscanf i32(str,str,ptr) partial
_sscanf_l i32(str,str,ptr) partial
_snscanf i32(str,u64,str) partial
_snscanf_l i32(str,u64,str,ptr) partial
scanf_s i32(str) partial
vscanf_s i32(str,ptr) partial
_scanf_s_l i32(str,ptr) partial
fscanf_s i32(ptr,str) partial
vfscanf_s i32(ptr,str,ptr) partial
_fscanf_s_l i32(ptr,str,ptr) partial
vsscanf_s i32(str,str,ptr) partial
_sscanf_s_l i32(str,str,ptr) partial
_snscanf_s i32(str,u64,str) partial
_snscanf_s_l i32(str,u64,str,ptr) partial
wscanf i32(wstr) partial
vwscanf i32(wstr,ptr) partial
_wscanf_l i32(wstr,ptr) partial
fwscanf i32(ptr,wstr) partial
vfwscanf i32(ptr,wstr,ptr) partial
_fwscanf_l i32(ptr,wstr,ptr) partial
vswscanf i32(wstr,wstr,ptr) partial
_swscanf_l i32(wstr,wstr,ptr) partial
_snwscanf i32(wstr,u64,wstr) partial
_snwscanf_l i32(wstr,u64,wstr,ptr) partial
wscanf_s i32(wstr) partial
vwscanf_s i32(wstr,ptr) partial
_wscanf_s_l i32(wstr,ptr) partial
fwscanf_s i32(ptr,wstr) partial
vfwscanf_s i32(ptr,wstr,ptr) partial
_fwscanf_s_l i32(ptr,wstr,ptr) partial
vswscanf_s i32(wstr,wstr,ptr) partial
_swscanf_s_l i32(wstr,wstr,ptr) partial
_snwscanf_s i32(wstr,u64,wstr) partial
_snwscanf_s_l i32(wstr,u64,wstr,ptr) partial
_set_output_format u32(u32) implemented -
_get_output_format u32() implemented -
_crt_debugger_hook void(i32) implemented -
__crtGetShowWindowMode i32() implemented -
__crtTerminateProcess void(u32) implemented -
__crtUnhandledException i32(ptr) implemented -
__crtCapturePreviousContext void(ptr) implemented -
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
__p__iob ptr() implemented -
__p__timezone ptr() implemented -
__p__daylight ptr() implemented -
__p__dstbias ptr() implemented -
__p__tzname ptr() implemented -
__p___mb_cur_max ptr() implemented -
__p__mbctype ptr() implemented -
__p__pctype ptr() implemented -
__p__pwctype ptr() implemented -
__p__amblksiz ptr() implemented -
__p__osver ptr() implemented -
__p__winver ptr() implemented -
__p__winmajor ptr() implemented -
__p__winminor ptr() implemented -
___lc_handle_func ptr() implemented -
time = ucrtbase._time64
ctime = ucrtbase._ctime64
_wctime = ucrtbase._wctime64
# The names without a size, which mean times of 64 bits here and of 32 bits for x86, see narrow-crt.
localtime = ucrtbase._localtime64
gmtime = ucrtbase._gmtime64
mktime = ucrtbase._mktime64
difftime = ucrtbase._difftime64
_ftime = ucrtbase._ftime64
_utime = ucrtbase._utime64
_wutime = ucrtbase._wutime64
_futime = ucrtbase._futime64
_stat = ucrtbase._stat64i32
_wstat = ucrtbase._wstat64i32
_fstat = ucrtbase._fstat64i32
_stati64 = ucrtbase._stat64
_wstati64 = ucrtbase._wstat64
_fstati64 = ucrtbase._fstat64
_findfirst = ucrtbase._findfirst64i32
_findnext = ucrtbase._findnext64i32
_wfindfirst = ucrtbase._wfindfirst64i32
_wfindnext = ucrtbase._wfindnext64i32
_findfirsti64 = ucrtbase._findfirst64
_findnexti64 = ucrtbase._findnext64
_wfindfirsti64 = ucrtbase._wfindfirst64
_wfindnexti64 = ucrtbase._wfindnext64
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
# What programs read of the runtime themselves, see `crt::prepare`.
data __argc 4
data __argv 8
data __wargv 8
data _environ 8
data _wenviron 8
data _pgmptr 8
data _wpgmptr 8
data _osplatform 4
data _osver 4
data _winver 4
data _winmajor 4
data _winminor 4
data _amblksiz 4
data _HUGE 8
data _sys_errlist 352
data _sys_nerr 4
data _timezone 4
data _daylight 4
data _dstbias 4
data _tzname 16
data _pctype 8
data _pwctype 8
data _ctype 514
data _mbctype 257
# Only the 32-bit one has it: whether the processor divides wrongly, as the first Pentiums did. It is 0.
data _adjust_fdiv 4
data __lc_codepage 4
data __lc_collate_cp 4
