# msvcr100.dll: Visual C++ 2010's C runtime, for programs built to use it as a DLL and for its C++ library,
# msvcp100.dll. It has msvcrt.dll's functions, with the C++ exceptions of `cxx` and the classes of `cxxlib`,
# and its own `_iob`, vftables and C++ types. The names the compiler gives are forwards to its own functions.
dll msvcr100.dll 0x183A00000

data _iob 144
# What programs read of the runtime themselves, see `crt::prepare`.
data __initenv 8
data __winitenv 8
data _acmdln 8
data _wcmdln 8
data _commode 4
data _fmode 4
data __badioinfo 96
data __pioinfo 512
data __mb_cur_max 4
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
data ??_7type_info@@6B@ 8 8
data ??_7exception@std@@6B@ 16 8
data ??_7bad_cast@std@@6B@ 16 8
data ??_7bad_typeid@std@@6B@ 16 8
data ??_7__non_rtti_object@std@@6B@ 16 8
data ??_7bad_alloc@std@@6B@ 16 8
data MastCxxTypes 1664
??0exception@std@@QEAA@XZ = msvcr100.exception_new
??0exception@std@@QEAA@AEBQEBD@Z = msvcr100.exception_from
??0exception@std@@QEAA@AEBQEBDH@Z = msvcr100.exception_kept
??0exception@std@@QEAA@AEBV01@@Z = msvcr100.exception_copy
??1exception@std@@UEAA@XZ = msvcr100.exception_end
??4exception@std@@QEAAAEAV01@AEBV01@@Z = msvcr100.exception_assign
??_Gexception@std@@UEAAPEAXI@Z = msvcr100.exception_delete
??_Eexception@std@@UEAAPEAXI@Z = msvcr100.exception_delete
?what@exception@std@@UEBAPEBDXZ = msvcr100.exception_what
??0bad_cast@std@@QEAA@PEBD@Z = msvcr100.bad_cast_from
??0bad_cast@std@@AEAA@PEBQEBD@Z = msvcr100.bad_cast_from_ref
??0bad_cast@std@@QEAA@AEBQEBD@Z = msvcr100.bad_cast_from_ref
??_Fbad_cast@std@@QEAAXXZ = msvcr100.bad_cast_new
??0bad_cast@std@@QEAA@AEBV01@@Z = msvcr100.bad_cast_copy
??1bad_cast@std@@UEAA@XZ = msvcr100.exception_end
??4bad_cast@std@@QEAAAEAV01@AEBV01@@Z = msvcr100.exception_assign
??_Gbad_cast@std@@UEAAPEAXI@Z = msvcr100.bad_cast_delete
??_Ebad_cast@std@@UEAAPEAXI@Z = msvcr100.bad_cast_delete
??0bad_typeid@std@@QEAA@PEBD@Z = msvcr100.bad_typeid_from
??_Fbad_typeid@std@@QEAAXXZ = msvcr100.bad_typeid_new
??0bad_typeid@std@@QEAA@AEBV01@@Z = msvcr100.bad_typeid_copy
??1bad_typeid@std@@UEAA@XZ = msvcr100.exception_end
??4bad_typeid@std@@QEAAAEAV01@AEBV01@@Z = msvcr100.exception_assign
??_Gbad_typeid@std@@UEAAPEAXI@Z = msvcr100.bad_typeid_delete
??_Ebad_typeid@std@@UEAAPEAXI@Z = msvcr100.bad_typeid_delete
??0__non_rtti_object@std@@QEAA@PEBD@Z = msvcr100.non_rtti_from
??0__non_rtti_object@std@@QEAA@AEBV01@@Z = msvcr100.non_rtti_copy
??1__non_rtti_object@std@@UEAA@XZ = msvcr100.exception_end
??4__non_rtti_object@std@@QEAAAEAV01@AEBV01@@Z = msvcr100.exception_assign
??_G__non_rtti_object@std@@UEAAPEAXI@Z = msvcr100.non_rtti_delete
??_E__non_rtti_object@std@@UEAAPEAXI@Z = msvcr100.non_rtti_delete
??0bad_alloc@std@@QEAA@XZ = msvcr100.bad_alloc_new
??0bad_alloc@std@@QEAA@PEBD@Z = msvcr100.bad_alloc_from
??0bad_alloc@std@@QEAA@AEBV01@@Z = msvcr100.bad_alloc_copy
??1bad_alloc@std@@UEAA@XZ = msvcr100.exception_end
??4bad_alloc@std@@QEAAAEAV01@AEBV01@@Z = msvcr100.exception_assign
??_Gbad_alloc@std@@UEAAPEAXI@Z = msvcr100.bad_alloc_delete
??_Ebad_alloc@std@@UEAAPEAXI@Z = msvcr100.bad_alloc_delete
??_Gtype_info@@UEAAPEAXI@Z = msvcr100.type_info_delete
??_Etype_info@@UEAAPEAXI@Z = msvcr100.type_info_delete
?name@type_info@@QEBAPEBDXZ = msvcr100.type_info_name
?_name_internal_method@type_info@@QEBAPEBDPEAU__type_info_node@@@Z = msvcr100.type_info_name_in
?raw_name@type_info@@QEBAPEBDXZ = msvcr100.type_info_raw_name
??8type_info@@QEBAHAEBV0@@Z = msvcr100.type_info_equal
??8type_info@@QEBA_NAEBV0@@Z = msvcr100.type_info_equal
??9type_info@@QEBAHAEBV0@@Z = msvcr100.type_info_unequal
??9type_info@@QEBA_NAEBV0@@Z = msvcr100.type_info_unequal
?before@type_info@@QEBAHAEBV0@@Z = msvcr100.type_info_before
?before@type_info@@QEBA_NAEBV0@@Z = msvcr100.type_info_before
?_type_info_dtor_internal_method@type_info@@QEAAXXZ = msvcr100.type_info_forget
?_Type_info_dtor@type_info@@CAXPEAV1@@Z = msvcr100.type_info_forget_static
??2@YAPEAX_K@Z = msvcr100.operator_new
??_U@YAPEAX_K@Z = msvcr100.operator_new
??2@YAPEAX_KHPEBDH@Z = msvcr100.operator_new_debug
??_U@YAPEAX_KHPEBDH@Z = msvcr100.operator_new_debug
??3@YAXPEAX@Z = msvcr100.operator_delete
??_V@YAXPEAX@Z = msvcr100.operator_delete
??3@YAXPEAX_K@Z = msvcr100.operator_delete_sized
??_V@YAXPEAX_K@Z = msvcr100.operator_delete_sized

# exception_ptr, for std::exception_ptr in the C++ library and the program.
?__ExceptionPtrCreate@@YAXPEAX@Z = msvcr100.eptr_create
?__ExceptionPtrDestroy@@YAXPEAX@Z = msvcr100.eptr_destroy
?__ExceptionPtrCopy@@YAXPEAXPEBX@Z = msvcr100.eptr_copy
?__ExceptionPtrAssign@@YAXPEAXPEBX@Z = msvcr100.eptr_assign
?__ExceptionPtrCompare@@YA_NPEBX0@Z = msvcr100.eptr_compare
?__ExceptionPtrToBool@@YA_NPEBX@Z = msvcr100.eptr_to_bool
?__ExceptionPtrSwap@@YAXPEAX0@Z = msvcr100.eptr_swap
?__ExceptionPtrCurrentException@@YAXPEAX@Z = msvcr100.eptr_current
?__ExceptionPtrCopyException@@YAXPEAXPEBX1@Z = msvcr100.eptr_copy_exception
?__ExceptionPtrRethrow@@YAXPEBX@Z = msvcr100.eptr_rethrow

same msvcrt.dll
?_set_new_handler@@YAP6AH_K@ZP6AH0@Z@Z = msvcr100._set_new_handler
__crtLCMapStringW = kernel32.LCMapStringW
__crtCompareStringW = kernel32.CompareStringW
__crtLCMapStringA = msvcr120.crt_lcmap_a
__crtCompareStringA = msvcr120.crt_compare_a
__crt_debugger_hook = msvcr120.crt_debugger_hook
__clean_type_info_names_internal = msvcr120.clean_type_names

# The forms of these for C++, which have the last argument of C's always.
?_open@@YAHPEBDHH@Z = ucrtbase._open
?_wopen@@YAHPEB_WHH@Z = ucrtbase._wopen
?_sopen@@YAHPEBDHHH@Z = ucrtbase._sopen
?_wsopen@@YAHPEB_WHHH@Z = ucrtbase._wsopen
