# msvcr120.dll: Visual C++ 2013's C runtime, for programs built to use it as a DLL and for its C++ library,
# msvcp120.dll. It has msvcrt.dll's functions, with the C++ exceptions of `cxx` and the classes of `cxxlib`,
# and its own `_iob`, vftables and C++ types. The names the compiler gives are forwards to its own functions.
dll msvcr120.dll 0x183E00000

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
??0exception@std@@QEAA@XZ = msvcr120.exception_new
??0exception@std@@QEAA@AEBQEBD@Z = msvcr120.exception_from
??0exception@std@@QEAA@AEBQEBDH@Z = msvcr120.exception_kept
??0exception@std@@QEAA@AEBV01@@Z = msvcr120.exception_copy
??1exception@std@@UEAA@XZ = msvcr120.exception_end
??4exception@std@@QEAAAEAV01@AEBV01@@Z = msvcr120.exception_assign
??_Gexception@std@@UEAAPEAXI@Z = msvcr120.exception_delete
??_Eexception@std@@UEAAPEAXI@Z = msvcr120.exception_delete
?what@exception@std@@UEBAPEBDXZ = msvcr120.exception_what
??0bad_cast@std@@QEAA@PEBD@Z = msvcr120.bad_cast_from
??0bad_cast@std@@AEAA@PEBQEBD@Z = msvcr120.bad_cast_from_ref
??0bad_cast@std@@QEAA@AEBQEBD@Z = msvcr120.bad_cast_from_ref
??_Fbad_cast@std@@QEAAXXZ = msvcr120.bad_cast_new
??0bad_cast@std@@QEAA@AEBV01@@Z = msvcr120.bad_cast_copy
??1bad_cast@std@@UEAA@XZ = msvcr120.exception_end
??4bad_cast@std@@QEAAAEAV01@AEBV01@@Z = msvcr120.exception_assign
??_Gbad_cast@std@@UEAAPEAXI@Z = msvcr120.bad_cast_delete
??_Ebad_cast@std@@UEAAPEAXI@Z = msvcr120.bad_cast_delete
??0bad_typeid@std@@QEAA@PEBD@Z = msvcr120.bad_typeid_from
??_Fbad_typeid@std@@QEAAXXZ = msvcr120.bad_typeid_new
??0bad_typeid@std@@QEAA@AEBV01@@Z = msvcr120.bad_typeid_copy
??1bad_typeid@std@@UEAA@XZ = msvcr120.exception_end
??4bad_typeid@std@@QEAAAEAV01@AEBV01@@Z = msvcr120.exception_assign
??_Gbad_typeid@std@@UEAAPEAXI@Z = msvcr120.bad_typeid_delete
??_Ebad_typeid@std@@UEAAPEAXI@Z = msvcr120.bad_typeid_delete
??0__non_rtti_object@std@@QEAA@PEBD@Z = msvcr120.non_rtti_from
??0__non_rtti_object@std@@QEAA@AEBV01@@Z = msvcr120.non_rtti_copy
??1__non_rtti_object@std@@UEAA@XZ = msvcr120.exception_end
??4__non_rtti_object@std@@QEAAAEAV01@AEBV01@@Z = msvcr120.exception_assign
??_G__non_rtti_object@std@@UEAAPEAXI@Z = msvcr120.non_rtti_delete
??_E__non_rtti_object@std@@UEAAPEAXI@Z = msvcr120.non_rtti_delete
??0bad_alloc@std@@QEAA@XZ = msvcr120.bad_alloc_new
??0bad_alloc@std@@QEAA@PEBD@Z = msvcr120.bad_alloc_from
??0bad_alloc@std@@QEAA@AEBV01@@Z = msvcr120.bad_alloc_copy
??1bad_alloc@std@@UEAA@XZ = msvcr120.exception_end
??4bad_alloc@std@@QEAAAEAV01@AEBV01@@Z = msvcr120.exception_assign
??_Gbad_alloc@std@@UEAAPEAXI@Z = msvcr120.bad_alloc_delete
??_Ebad_alloc@std@@UEAAPEAXI@Z = msvcr120.bad_alloc_delete
??_Gtype_info@@UEAAPEAXI@Z = msvcr120.type_info_delete
??_Etype_info@@UEAAPEAXI@Z = msvcr120.type_info_delete
?name@type_info@@QEBAPEBDXZ = msvcr120.type_info_name
?_name_internal_method@type_info@@QEBAPEBDPEAU__type_info_node@@@Z = msvcr120.type_info_name_in
?raw_name@type_info@@QEBAPEBDXZ = msvcr120.type_info_raw_name
??8type_info@@QEBAHAEBV0@@Z = msvcr120.type_info_equal
??8type_info@@QEBA_NAEBV0@@Z = msvcr120.type_info_equal
??9type_info@@QEBAHAEBV0@@Z = msvcr120.type_info_unequal
??9type_info@@QEBA_NAEBV0@@Z = msvcr120.type_info_unequal
?before@type_info@@QEBAHAEBV0@@Z = msvcr120.type_info_before
?before@type_info@@QEBA_NAEBV0@@Z = msvcr120.type_info_before
?_type_info_dtor_internal_method@type_info@@QEAAXXZ = msvcr120.type_info_forget
?_Type_info_dtor@type_info@@CAXPEAV1@@Z = msvcr120.type_info_forget_static
??2@YAPEAX_K@Z = msvcr120.operator_new
??_U@YAPEAX_K@Z = msvcr120.operator_new
??2@YAPEAX_KHPEBDH@Z = msvcr120.operator_new_debug
??_U@YAPEAX_KHPEBDH@Z = msvcr120.operator_new_debug
??3@YAXPEAX@Z = msvcr120.operator_delete
??_V@YAXPEAX@Z = msvcr120.operator_delete
??3@YAXPEAX_K@Z = msvcr120.operator_delete_sized
??_V@YAXPEAX_K@Z = msvcr120.operator_delete_sized

# exception_ptr, for std::exception_ptr in the C++ library and the program.
?__ExceptionPtrCreate@@YAXPEAX@Z = msvcr120.eptr_create
?__ExceptionPtrDestroy@@YAXPEAX@Z = msvcr120.eptr_destroy
?__ExceptionPtrCopy@@YAXPEAXPEBX@Z = msvcr120.eptr_copy
?__ExceptionPtrAssign@@YAXPEAXPEBX@Z = msvcr120.eptr_assign
?__ExceptionPtrCompare@@YA_NPEBX0@Z = msvcr120.eptr_compare
?__ExceptionPtrToBool@@YA_NPEBX@Z = msvcr120.eptr_to_bool
?__ExceptionPtrSwap@@YAXPEAX0@Z = msvcr120.eptr_swap
?__ExceptionPtrCurrentException@@YAXPEAX@Z = msvcr120.eptr_current
?__ExceptionPtrCopyException@@YAXPEAXPEBX1@Z = msvcr120.eptr_copy_exception
?__ExceptionPtrRethrow@@YAXPEBX@Z = msvcr120.eptr_rethrow
# The Concurrency Runtime, which this C runtime holds and its C++ library builds on, see `cxxrt`.
??0critical_section@Concurrency@@QEAA@XZ = msvcr120.cs_new
??1critical_section@Concurrency@@QEAA@XZ = msvcr120.cs_end
?lock@critical_section@Concurrency@@QEAAXXZ = msvcr120.cs_lock
?try_lock@critical_section@Concurrency@@QEAA_NXZ = msvcr120.cs_try_lock
?try_lock_for@critical_section@Concurrency@@QEAA_NI@Z = msvcr120.cs_try_lock_for
?unlock@critical_section@Concurrency@@QEAAXXZ = msvcr120.cs_unlock
??0_NonReentrantPPLLock@details@Concurrency@@QEAA@XZ = msvcr120.cs_new
??0_ReentrantPPLLock@details@Concurrency@@QEAA@XZ = msvcr120.cs_new
??0_Scoped_lock@_NonReentrantPPLLock@details@Concurrency@@QEAA@AEAV123@@Z = msvcr120.scoped_new
??1_Scoped_lock@_NonReentrantPPLLock@details@Concurrency@@QEAA@XZ = msvcr120.scoped_end
??0_Scoped_lock@_ReentrantPPLLock@details@Concurrency@@QEAA@AEAV123@@Z = msvcr120.scoped_new
??1_Scoped_lock@_ReentrantPPLLock@details@Concurrency@@QEAA@XZ = msvcr120.scoped_end
??0_SpinLock@details@Concurrency@@QEAA@AECJ@Z = msvcr120.spin_new
??1_SpinLock@details@Concurrency@@QEAA@XZ = msvcr120.spin_end
?_SpinOnce@?$_SpinWait@$00@details@Concurrency@@QEAA_NXZ = msvcr120.spin_once
?_SpinOnce@?$_SpinWait@$0A@@details@Concurrency@@QEAA_NXZ = msvcr120.spin_once
??0_Condition_variable@details@Concurrency@@QEAA@XZ = msvcr120.cv_new
??1_Condition_variable@details@Concurrency@@QEAA@XZ = msvcr120.cv_end
?wait@_Condition_variable@details@Concurrency@@QEAAXAEAVcritical_section@3@@Z = msvcr120.cv_wait
?wait_for@_Condition_variable@details@Concurrency@@QEAA_NAEAVcritical_section@3@I@Z = msvcr120.cv_wait_for
?notify_one@_Condition_variable@details@Concurrency@@QEAAXXZ = msvcr120.cv_notify_one
?notify_all@_Condition_variable@details@Concurrency@@QEAAXXZ = msvcr120.cv_notify_all
??0event@Concurrency@@QEAA@XZ = msvcr120.event_new
??1event@Concurrency@@QEAA@XZ = msvcr120.event_end
?set@event@Concurrency@@QEAAXXZ = msvcr120.event_set
?reset@event@Concurrency@@QEAAXXZ = msvcr120.event_reset
?wait@event@Concurrency@@QEAA_KI@Z = msvcr120.event_wait
?Alloc@Concurrency@@YAPEAX_K@Z = msvcr120.concrt_alloc
?Free@Concurrency@@YAXPEAX@Z = msvcr120.concrt_free
?GetNumberOfVirtualProcessors@CurrentScheduler@Concurrency@@SAIXZ = msvcr120.virtual_processors
?IsCurrentTaskCollectionCanceling@Context@Concurrency@@SA_NXZ = msvcr120.not_canceling
?Log2@details@Concurrency@@YAK_K@Z = msvcr120.concrt_log2
?ScheduleTask@CurrentScheduler@Concurrency@@SAXP6AXPEAX@Z0@Z = msvcr120.schedule
?_ScheduleTask@_CurrentScheduler@details@Concurrency@@SAXP6AXPEAX@Z0@Z = msvcr120.schedule
?_Trace_agents@Concurrency@@YAXW4Agents_EventType@1@_JZZ = msvcr120.trace_agents
?_UnderlyingYield@details@Concurrency@@YAXXZ = msvcr120.yield_now
?_Yield@_Context@details@Concurrency@@SAXXZ = msvcr120.yield_now
??0bad_target@Concurrency@@QEAA@XZ = msvcr120.exception_new
??0message_not_found@Concurrency@@QEAA@XZ = msvcr120.exception_new
??0operation_timed_out@Concurrency@@QEAA@XZ = msvcr120.exception_new
??0invalid_link_target@Concurrency@@QEAA@PEBD@Z = msvcr120.exception_from_text
??0invalid_operation@Concurrency@@QEAA@PEBD@Z = msvcr120.exception_from_text
?_set_new_handler@@YAP6AH_K@ZP6AH0@Z@Z = msvcr120._set_new_handler
# The runtime's own ways to newer functions of Windows, which it has.
__crtFlsAlloc = kernel32.FlsAlloc
__crtFlsFree = kernel32.FlsFree
__crtFlsGetValue = kernel32.FlsGetValue
__crtFlsSetValue = kernel32.FlsSetValue
__crtInitializeCriticalSectionEx = kernel32.InitializeCriticalSectionEx
__crtSleep = kernel32.Sleep
__crtCreateSymbolicLinkW = kernel32.CreateSymbolicLinkW
__crtGetFileInformationByHandleEx = kernel32.GetFileInformationByHandleEx
__crtSetFileInformationByHandle = kernel32.SetFileInformationByHandle
__crtGetLocaleInfoEx = kernel32.GetLocaleInfoEx
__crtCompareStringEx = kernel32.CompareStringEx
__crtLCMapStringEx = kernel32.LCMapStringEx
__crtCreateEventExW = kernel32.CreateEventExW
__crtCreateSemaphoreExW = kernel32.CreateSemaphoreExW
__crtGetTickCount64 = kernel32.GetTickCount64
__crtGetDateFormatEx = kernel32.GetDateFormatEx
__crtGetTimeFormatEx = kernel32.GetTimeFormatEx
__crtGetUserDefaultLocaleName = kernel32.GetUserDefaultLocaleName
__crtIsValidLocaleName = kernel32.IsValidLocaleName
__crtEnumSystemLocalesEx = kernel32.EnumSystemLocalesEx
__crtSetThreadStackGuarantee = kernel32.SetThreadStackGuarantee
__crtSetUnhandledExceptionFilter = kernel32.SetUnhandledExceptionFilter
__crtCaptureCurrentContext = ntdll.RtlCaptureContext
__crtLCMapStringW = kernel32.LCMapStringW
__crtCompareStringW = kernel32.CompareStringW
__crtLCMapStringA = msvcr120.crt_lcmap_a
__crtCompareStringA = msvcr120.crt_compare_a
__crt_debugger_hook = msvcr120.crt_debugger_hook
__clean_type_info_names_internal = msvcr120.clean_type_names

same msvcrt.dll

# The forms of these for C++, which have the last argument of C's always.
?_open@@YAHPEBDHH@Z = ucrtbase._open
?_wopen@@YAHPEB_WHH@Z = ucrtbase._wopen
?_sopen@@YAHPEBDHHH@Z = ucrtbase._sopen
?_wsopen@@YAHPEB_WHHH@Z = ucrtbase._wsopen
