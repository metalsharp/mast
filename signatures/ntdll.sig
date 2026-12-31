# ntdll.dll. See README.md for the format.
dll ntdll.dll 0x180000000

module nt ntifs
NtClose                     status(handle) implemented
NtCreateFile                status(ptr,u32,ptr,ptr,ptr,u32,u32,u32,u32,ptr,u32) implemented
NtOpenFile                  status(ptr,u32,ptr,ptr,u32,u32) implemented
module named_pipe ntifs
NtCreateNamedPipeFile       status(ptr,u32,ptr,ptr,u32,u32,u32,u32,u32,u32,u32,u32,u32,ptr) implemented https://learn.microsoft.com/en-us/windows/win32/devnotes/nt-create-named-pipe-file
module nt ntifs
NtReadFile                  status(handle,handle,ptr,ptr,ptr,ptr,u32,ptr,ptr) implemented
NtWriteFile                 status(handle,handle,ptr,ptr,ptr,ptr,u32,ptr,ptr) implemented
NtQueryInformationFile      status(handle,ptr,ptr,u32,u32) partial
NtSetInformationFile        status(handle,ptr,ptr,u32,u32) partial
NtQueryDirectoryFile        status(handle,handle,ptr,ptr,ptr,ptr,u32,u32,u32,ptr,u32) partial
module changes
NtNotifyChangeDirectoryFile status(handle,handle,ptr,ptr,ptr,ptr,u32,u32,u8) partial
module nt ntifs
NtFlushBuffersFile          status(handle,ptr) implemented
NtCancelIoFileEx            status(handle,ptr,ptr) implemented https://learn.microsoft.com/en-us/windows/win32/devnotes/nt-cancel-io-file-ex
NtQueryVolumeInformationFile status(handle,ptr,ptr,u32,u32) implemented
NtDeviceIoControlFile       status(handle,handle,ptr,ptr,ptr,u32,ptr,u32,ptr,u32) partial
NtFsControlFile             status(handle,handle,ptr,ptr,ptr,u32,ptr,u32,ptr,u32) partial
NtAllocateVirtualMemory     status(handle,ptr,u64,ptr,u32,u32) implemented
NtFreeVirtualMemory         status(handle,ptr,ptr,u32) implemented
module k_memory
NtGetWriteWatch             status(handle,u32,ptr,u64,ptr,ptr,ptr) partial
NtResetWriteWatch           status(handle,ptr,u64) partial
module nt ntifs
NtQueryVirtualMemory        status(handle,ptr,u32,ptr,u64,ptr) partial
NtCreateEvent               status(ptr,u32,ptr,u32,u32) implemented
NtOpenEvent                 status(ptr,u32,ptr) implemented wdm
NtSetEvent                  status(handle,ptr) implemented
NtWaitForSingleObject       status(handle,u32,ptr) implemented
NtCreateKey                 status(ptr,u32,ptr,u32,ptr,u32,ptr) partial wdm
NtOpenKey                   status(ptr,u32,ptr) implemented wdm
NtSetValueKey               status(handle,ptr,u32,u32,ptr,u32) implemented wdm
NtQueryValueKey             status(handle,ptr,u32,ptr,u32,ptr) implemented wdm
NtDeleteKey                 status(handle) implemented wdm
NtDeleteValueKey            status(handle,ptr) implemented wdm
NtEnumerateKey              status(handle,u32,u32,ptr,u32,ptr) implemented wdm
NtEnumerateValueKey         status(handle,u32,u32,ptr,u32,ptr) implemented wdm
NtQueryKey                  status(handle,u32,ptr,u32,ptr) implemented wdm
NtFlushKey                  status(handle) implemented wdm
NtPowerInformation          status(u32,ptr,u32,ptr,u32) partial https://learn.microsoft.com/en-us/windows-hardware/drivers/ddi/ntpoapi/nf-ntpoapi-ntpowerinformation
NtQueryInformationProcess   status(handle,u32,ptr,u32,ptr) partial winternl
NtQueryInformationThread    status(handle,u32,ptr,u32,ptr) partial winternl
NtSetInformationThread      status(handle,u32,ptr,u32) partial ntifs
NtQuerySystemInformation    status(u32,ptr,u32,ptr) partial winternl
NtQuerySystemTime           status(ptr) implemented winternl
NtOpenProcess               status(ptr,u32,ptr,ptr) partial ntddk
NtTerminateProcess          status(handle,u32) implemented ntddk
NtDuplicateObject           status(handle,handle,handle,ptr,u32,u32,u32) partial
# No page of Microsoft's describes these. They follow the functions of kernel32 that rest on them.
NtProtectVirtualMemory      status(handle,ptr,ptr,u32,ptr) implemented -
NtResetEvent                status(handle,ptr) implemented -
NtClearEvent                status(handle) implemented -
NtPulseEvent                status(handle,ptr) implemented -
NtCreateMutant              status(ptr,u32,ptr,u32) implemented -
NtOpenMutant                status(ptr,u32,ptr) implemented -
NtReleaseMutant             status(handle,ptr) implemented -
NtCreateKeyedEvent          status(ptr,u32,ptr,u32) partial -
NtWaitForKeyedEvent         status(handle,ptr,u32,ptr) partial -
NtReleaseKeyedEvent         status(handle,ptr,u32,ptr) partial -
NtCreateSemaphore           status(ptr,u32,ptr,u32,u32) implemented -
NtOpenSemaphore             status(ptr,u32,ptr) implemented -
NtReleaseSemaphore          status(handle,u32,ptr) implemented -
NtWaitForMultipleObjects    status(u32,ptr,u32,u32,ptr) implemented -
NtDelayExecution            status(u32,ptr) implemented -
NtYieldExecution            status() implemented -
NtQueryPerformanceCounter   status(ptr,ptr) implemented -
RtlQueryPerformanceCounter  bool(ptr) implemented -
NtTerminateThread           status(handle,u32) implemented -
NtTestAlert                 status() implemented -
NtContinue                  status(ptr,u32) implemented -
NtRaiseException            status(ptr,ptr,u32) implemented -
NtFlushInstructionCache     status(handle,ptr,u64) implemented -
NtQueryAttributesFile       status(ptr,ptr) implemented -
NtReadVirtualMemory         status(handle,ptr,ptr,u64,ptr) partial -
NtWriteVirtualMemory        status(handle,ptr,ptr,u64,ptr) partial -

module rtl winternl
RtlInitUnicodeString        void(ptr,wstr) implemented
RtlInitAnsiString           void(ptr,str) implemented
RtlInitString               void(ptr,str) implemented
RtlFreeUnicodeString        void(ptr) implemented
RtlFreeAnsiString           void(ptr) implemented
RtlNtStatusToDosError       u32(u32) partial
RtlNtStatusToDosErrorNoTeb  u32(u32) partial -
RtlAnsiStringToUnicodeString status(ptr,ptr,u32) implemented
RtlUnicodeStringToAnsiString status(ptr,ptr,u32) implemented
RtlTimeToSecondsSince1970   u32(ptr,ptr) implemented
RtlUniform                  u32(ptr) implemented
RtlCreateUnicodeString      u32(ptr,wstr) implemented -
RtlCompareUnicodeString     i32(ptr,ptr,u32) implemented wdm
RtlEqualUnicodeString       u32(ptr,ptr,u32) implemented wdm
RtlCopyUnicodeString        void(ptr,ptr) implemented wdm
RtlAppendUnicodeToString    status(ptr,wstr) implemented wdm
RtlAppendUnicodeStringToString status(ptr,ptr) implemented wdm
RtlUpcaseUnicodeChar        u16(u16) implemented ntifs
RtlDowncaseUnicodeChar      u16(u16) implemented ntifs
RtlGetVersion               status(ptr) implemented wdm
RtlVerifyVersionInfo        status(ptr,u32,u64) implemented wdm
RtlQueryElevationFlags      status(ptr) implemented -
RtlGetDeviceFamilyInfoEnum  void(ptr,ptr,ptr) implemented winnt
RtlConvertDeviceFamilyInfoToString u32(ptr,ptr,ptr,ptr) implemented winnt
RtlDllShutdownInProgress    u8() implemented https://learn.microsoft.com/en-us/windows/win32/devnotes/rtldllshutdowninprogress
RtlGetNtVersionNumbers      void(ptr,ptr,ptr) implemented -
RtlGetLastWin32Error        u32() implemented -
RtlSetLastWin32Error        void(u32) implemented -
RtlGetLastNtStatus          u32() implemented -
RtlSetLastWin32ErrorAndNtStatusFromNtStatus void(u32) implemented -
RtlAllocateHeap             ptr(handle,u32,u64) implemented ntifs
RtlFreeHeap                 u32(handle,u32,ptr) implemented ntifs
RtlReAllocateHeap           ptr(handle,u32,ptr,u64) implemented -
RtlSizeHeap                 u64(handle,u32,ptr) implemented -
RtlCreateHeap               ptr(u32,ptr,u64,u64,ptr,ptr) partial ntifs
RtlDestroyHeap              ptr(handle) implemented ntifs
RtlValidateHeap             u32(handle,u32,ptr) implemented -
RtlEnterCriticalSection     status(ptr) implemented -
RtlLeaveCriticalSection     status(ptr) implemented -
RtlTryEnterCriticalSection  u32(ptr) implemented -
RtlInitializeCriticalSection status(ptr) implemented -
RtlInitializeCriticalSectionAndSpinCount status(ptr,u32) implemented -
RtlInitializeCriticalSectionEx status(ptr,u32,u32) implemented -
RtlSetCriticalSectionSpinCount u32(ptr,u32) implemented -
RtlDeleteCriticalSection    status(ptr) implemented -
RtlInitializeSRWLock        void(ptr) implemented -
RtlAcquireSRWLockExclusive  void(ptr) implemented -
RtlAcquireSRWLockShared     void(ptr) implemented -
RtlReleaseSRWLockExclusive  void(ptr) implemented -
RtlReleaseSRWLockShared     void(ptr) implemented -
RtlTryAcquireSRWLockExclusive u8(ptr) implemented -
RtlTryAcquireSRWLockShared  u8(ptr) implemented -
RtlInitializeConditionVariable void(ptr) implemented -
RtlWakeConditionVariable    void(ptr) implemented -
RtlWakeAllConditionVariable void(ptr) implemented -
RtlSleepConditionVariableCS status(ptr,ptr,ptr) implemented -
RtlSleepConditionVariableSRW status(ptr,ptr,ptr,u32) implemented -
RtlWaitOnAddress            status(ptr,ptr,u64,ptr) implemented -
RtlWakeAddressSingle        void(ptr) implemented -
RtlWakeAddressAll           void(ptr) implemented -
RtlRunOnceInitialize        void(ptr) implemented ntddk
RtlInitializeSListHead      void(ptr) implemented -
RtlInterlockedPushEntrySList ptr(ptr,ptr) implemented -
RtlInterlockedPopEntrySList ptr(ptr) implemented -
RtlInterlockedFlushSList    ptr(ptr) implemented -
RtlQueryDepthSList          u16(ptr) implemented -
RtlFirstEntrySList          ptr(ptr) implemented -
RtlCaptureContext           void(ptr) implemented winnt
RtlRestoreContext           void(ptr,ptr) implemented winnt
RtlLookupFunctionEntry      ptr(u64,ptr,ptr) implemented winnt
RtlIsEcCode                 u8(u64) implemented winnt
RtlVirtualUnwind            ptr(u32,u64,u64,ptr,ptr,ptr,ptr,ptr) implemented winnt
RtlUnwind                   void(ptr,ptr,ptr,ptr) implemented winnt
RtlUnwindEx                 void(ptr,ptr,ptr,ptr,ptr,ptr) implemented winnt
RtlRaiseException           void(ptr) implemented winnt
RtlRaiseStatus              void(u32) implemented ntifs
RtlAddFunctionTable         u8(ptr,u32,u64) implemented winnt
RtlDeleteFunctionTable      u8(ptr) implemented winnt
RtlAddGrowableFunctionTable status(ptr,ptr,u32,u32,u64,u64) implemented winnt
RtlGrowFunctionTable        void(ptr,u32) implemented winnt
RtlDeleteGrowableFunctionTable void(ptr) implemented winnt
RtlPcToFileHeader           ptr(ptr,ptr) implemented winnt
RtlCaptureStackBackTrace    u16(u32,u32,ptr,ptr) implemented winnt
RtlAddVectoredExceptionHandler ptr(u32,ptr) implemented -
RtlRemoveVectoredExceptionHandler u32(ptr) implemented -

module k_spaces
RtlAddVectoredContinueHandler ptr(u32,ptr) implemented -
RtlRemoveVectoredContinueHandler u32(ptr) implemented -
LdrFindEntryForAddress status(ptr,ptr) implemented -
NtGetNextThread status(handle,handle,u32,u32,u32,ptr) partial -
module k_base winternl
LdrFindResource_U           status(ptr,ptr,u32,ptr) implemented -
LdrAccessResource           status(ptr,ptr,ptr,ptr) implemented -
module rtl winternl
RtlEncodePointer            ptr(ptr) implemented -
RtlDecodePointer            ptr(ptr) implemented -
RtlExitUserProcess          void(u32) implemented -
RtlMoveMemory               void(ptr,ptr,u64) implemented wdm
RtlCopyMemory               ptr(ptr,ptr,u64) implemented wdm
RtlFillMemory               void(ptr,u64,u32) implemented wdm
RtlZeroMemory               void(ptr,u64) implemented wdm
RtlCompareMemory            u64(ptr,ptr,u64) implemented wdm
RtlRandomEx                 u32(ptr) implemented ntifs
RtlGetFullPathName_U        u32(wstr,u32,ptr,ptr) implemented -
RtlDosPathNameToNtPathName_U u8(wstr,ptr,ptr,ptr) implemented -
RtlDosPathNameToNtPathName_U_WithStatus status(wstr,ptr,ptr,ptr) implemented -
RtlGetCurrentPeb            ptr() implemented -
LdrLoadDll                  status(wstr,ptr,ptr,ptr) implemented -
LdrGetDllHandle             status(wstr,ptr,ptr,ptr) implemented -
LdrGetProcedureAddress      status(ptr,ptr,u32,ptr) implemented -
LdrUnloadDll                status(ptr) implemented -
DbgBreakPoint               guest implemented wdm
DbgUserBreakPoint           guest implemented -
MastCallbackReturn          guest implemented -
MastConsolidateReturn       guest implemented -
__C_specific_handler        u32(ptr,ptr,ptr,ptr) implemented winnt
# The page probe that compilers call. It keeps every register, so it is guest code of its own, in `guest.s`.
__chkstk                    guest implemented https://learn.microsoft.com/en-us/cpp/build/prolog-and-epilog

module cxx -
# Runs a C++ catch block for __CxxFrameHandler3, as the callback of an unwinding that consolidates frames.
MastCallCatch               u64(ptr) implemented -

module timer ntifs
NtCreateTimer               status(ptr,u32,ptr,u32) implemented -
NtOpenTimer                 status(ptr,u32,ptr) implemented -
NtSetTimer                  status(handle,ptr,ptr,ptr,bool,i32,ptr) partial -
NtCancelTimer               status(handle,ptr) implemented -

module port ntifs
NtCreateIoCompletion        status(ptr,u32,ptr,u32) partial -
NtSetIoCompletion           status(handle,u64,u64,status,u64) implemented -
NtRemoveIoCompletion        status(handle,ptr,ptr,ptr,ptr) implemented -
NtRemoveIoCompletionEx      status(handle,ptr,u32,ptr,ptr,bool) implemented -
NtCreateWaitCompletionPacket status(ptr,u32,ptr) partial https://learn.microsoft.com/en-us/windows/win32/devnotes/ntcreatewaitcompletionpacket
NtAssociateWaitCompletionPacket status(handle,handle,handle,u64,u64,status,u64,ptr) partial https://learn.microsoft.com/en-us/windows/win32/devnotes/ntassociatewaitcompletionpacket
NtCancelWaitCompletionPacket status(handle,bool) implemented https://learn.microsoft.com/en-us/windows/win32/devnotes/ntcancelwaitcompletionpacket

module thread_api ntifs
NtGetContextThread          status(handle,ptr) implemented -
NtSetContextThread          status(handle,ptr) implemented -
NtSignalAndWaitForSingleObject status(handle,handle,bool,ptr) implemented -
NtQueueApcThread            status(handle,ptr,ptr,ptr,ptr) implemented -
NtAlertThreadByThreadId     status(u64) implemented -
NtWaitForAlertByThreadId    status(ptr,ptr) implemented -
NtCreateThreadEx            status(ptr,u32,ptr,handle,ptr,ptr,u32,u64,u64,u64,ptr) partial -
NtSuspendThread             status(handle,ptr) implemented -
NtResumeThread              status(handle,ptr) implemented -
NtSuspendProcess            status(handle) partial -
NtResumeProcess             status(handle) implemented -
NtOpenThread                status(ptr,u32,ptr,ptr) partial -
RtlCreateUserThread         status(handle,ptr,bool,u32,u64,u64,ptr,ptr,ptr,ptr) implemented -
RtlExitUserThread           void(u32) implemented -

module fiber winternl
RtlUserFiberStart           void() implemented -

module k_base winnt
VerSetConditionMask u64(u64,u32,u8) implemented

module nt_more ntdef
RtlIsCriticalSectionLockedByThread u8(ptr) implemented -
RtlIsCriticalSectionLocked u8(ptr) implemented -
LdrLockLoaderLock status(u32,ptr,ptr) implemented -
LdrUnlockLoaderLock status(u32,u64) implemented -
RtlGetUnloadEventTraceEx void(ptr,ptr,ptr) implemented https://learn.microsoft.com/en-us/windows/win32/devnotes/rtlgetunloadeventtraceex
NtCreateTransaction status(ptr,u32,ptr,ptr,handle,u32,u32,u32,ptr,ptr) partial https://learn.microsoft.com/en-us/windows-hardware/drivers/ddi/wdm/nf-wdm-ntcreatetransaction
NtCommitTransaction status(handle,bool) partial https://learn.microsoft.com/en-us/windows-hardware/drivers/ddi/wdm/nf-wdm-ntcommittransaction
NtRollbackTransaction status(handle,bool) partial https://learn.microsoft.com/en-us/windows-hardware/drivers/ddi/wdm/nf-wdm-ntrollbacktransaction
NtCreateDebugObject status(ptr,u32,ptr,u32) partial -
NtQueryObject status(handle,u32,ptr,u32,ptr) implemented winternl
NtOpenKeyEx status(ptr,u32,ptr,u32) implemented wdm
RtlFormatCurrentUserKeyPath status(ptr) implemented -
RtlRunOnceExecuteOnce status(ptr,ptr,ptr,ptr) implemented ntddk
RtlGetProcessHeaps u32(u32,ptr) implemented -
RtlUTF8ToUnicodeN status(ptr,u32,ptr,str,u32) implemented ntifs
RtlUnicodeToUTF8N status(ptr,u32,ptr,ptr,u32) implemented ntifs
RtlQueryEnvironmentVariable status(ptr,ptr,u64,ptr,u64,ptr) implemented -
RtlQueryEnvironmentVariable_U status(ptr,ptr,ptr) implemented -
RtlExpandEnvironmentStrings status(ptr,ptr,u64,ptr,u64,ptr) implemented -
RtlExpandEnvironmentStrings_U status(ptr,ptr,ptr,ptr) implemented -
NtCreateSection status(ptr,u32,ptr,ptr,u32,u32,handle) partial ntifs
NtMapViewOfSection status(handle,handle,ptr,u64,u64,ptr,ptr,u32,u32,u32) partial wdm
NtUnmapViewOfSection status(handle,ptr) implemented wdm
NtQuerySection status(handle,u32,ptr,u32,ptr) partial -
NtSetTimerResolution status(u32,u8,ptr) implemented -
NtQueryTimerResolution status(ptr,ptr,ptr) implemented -
# Of these no document says more than the name: they fail as what isn't there does.
RtlQueryWnfStateData status(ptr,ptr,ptr,ptr,ptr) stub 0xC0000002 - -
RtlSubscribeWnfStateChangeNotification status(ptr,ptr,u32,ptr,ptr,ptr,u32,u32) stub 0xC0000002 - -
RtlUnsubscribeWnfNotificationWaitForCompletion status(ptr) stub 0xC0000002 - -

module token ntifs
NtOpenProcessToken status(handle,u32,ptr) partial
NtOpenProcessTokenEx status(handle,u32,u32,ptr) partial
NtOpenThreadToken status(handle,u32,bool,ptr) implemented
NtOpenThreadTokenEx status(handle,u32,bool,u32,ptr) implemented
NtQueryInformationToken status(handle,u32,ptr,u32,ptr) partial
NtSetInformationToken status(handle,u32,ptr,u32) partial
NtAdjustPrivilegesToken status(handle,bool,ptr,u32,ptr,ptr) implemented
RtlAcquirePrivilege status(ptr,u32,u32,ptr) implemented -
RtlReleasePrivilege void(ptr) implemented -
NtImpersonateAnonymousToken status(handle) partial -

module nt ntifs
NtQueryFullAttributesFile status(ptr,ptr) implemented wdm

module nt_more ntifs
NtOpenSection status(ptr,u32,ptr) implemented wdm
NtSetInformationProcess status(handle,u32,ptr,u32) partial -
NtRaiseHardError status(u32,u32,u32,ptr,u32,ptr) partial -

module placeholders ntifs
NtAllocateVirtualMemoryEx status(handle,ptr,ptr,u32,u32,ptr,u32) partial
NtMapViewOfSectionEx status(handle,handle,ptr,ptr,ptr,u32,u32,ptr,u32) partial -
NtUnmapViewOfSectionEx status(handle,ptr,u32) partial -

module loader_lock ntdef
LdrRegisterDllNotification status(u32,ptr,ptr,ptr) partial https://learn.microsoft.com/en-us/windows/win32/devnotes/ldrregisterdllnotification
LdrUnregisterDllNotification status(handle) implemented https://learn.microsoft.com/en-us/windows/win32/devnotes/ldrunregisterdllnotification

# A program can't turn the Mac off: STATUS_PRIVILEGE_NOT_HELD, as for one without SeShutdownPrivilege.
NtShutdownSystem status(u32) stub 0xC0000061 -

# Each Nt function has its second name. This line comes last, since it is about those above it.
module native_start
NtCreateUserProcess status(ptr,ptr,u32,u32,ptr,ptr,u32,u32,ptr,ptr,ptr) partial -

module net_rest ip2string
RtlIpv4StringToAddressW status(wstr,u8,ptr,ptr) implemented
RtlIpv4StringToAddressExW status(wstr,u8,ptr,ptr) implemented
RtlIpv6StringToAddressW status(wstr,ptr,ptr) implemented
RtlIpv6StringToAddressExW status(wstr,ptr,ptr,ptr) implemented
RtlIpv4AddressToStringW ptr(ptr,ptr) implemented
RtlIpv4AddressToStringExW status(ptr,u16,ptr,ptr) implemented
RtlIpv6AddressToStringW ptr(ptr,ptr) implemented
RtlIpv6AddressToStringExW status(ptr,u32,u16,ptr,ptr) implemented
RtlEthernetAddressToStringW ptr(ptr,ptr) implemented
RtlEthernetStringToAddressW status(wstr,ptr,ptr) implemented
RtlIpv4StringToAddressA status(str,u8,ptr,ptr) implemented
RtlIpv4StringToAddressExA status(str,u8,ptr,ptr) implemented
RtlIpv6StringToAddressA status(str,ptr,ptr) implemented
RtlIpv6StringToAddressExA status(str,ptr,ptr,ptr) implemented
RtlIpv4AddressToStringA ptr(ptr,ptr) implemented
RtlIpv4AddressToStringExA status(ptr,u16,ptr,ptr) implemented
RtlIpv6AddressToStringA ptr(ptr,ptr) implemented
RtlIpv6AddressToStringExA status(ptr,u32,u16,ptr,ptr) implemented
RtlEthernetAddressToStringA ptr(ptr,ptr) implemented
RtlEthernetStringToAddressA status(str,ptr,ptr) implemented

module rtl ntifs
RtlInitializeBitMap void(ptr,ptr,u32) implemented
RtlSetBits void(ptr,u32,u32) implemented
RtlClearBits void(ptr,u32,u32) implemented
RtlSetBit void(ptr,u32) implemented
RtlClearBit void(ptr,u32) implemented
RtlSetAllBits void(ptr) implemented
RtlClearAllBits void(ptr) implemented
RtlTestBit u8(ptr,u32) implemented
RtlFindClearBits u32(ptr,u32,u32) implemented
RtlFindSetBits u32(ptr,u32,u32) implemented
RtlFindClearBitsAndSet u32(ptr,u32,u32) implemented
RtlFindSetBitsAndClear u32(ptr,u32,u32) implemented
RtlAreBitsClear u8(ptr,u32,u32) implemented
RtlAreBitsSet u8(ptr,u32,u32) implemented
RtlNumberOfSetBits u32(ptr) implemented
RtlNumberOfClearBits u32(ptr) implemented
module rtl wdm
DbgPrint status(str) implemented
DbgPrintEx status(u32,u32,str) implemented
vDbgPrintEx status(u32,u32,str,ptr) implemented
DbgPrompt u32(str,ptr,u32) implemented
module rtl
DbgUiRemoteBreakin void(ptr) implemented -
RtlUserThreadStart void(ptr,ptr) implemented -
LdrInitializeThunk void(ptr,ptr) partial -
module exception
KiUserExceptionDispatcher void() partial -
data MastExceptionHook 16
module nt
KiUserApcDispatcher void() partial -
KiUserCallbackDispatcher void() partial -
KiRaiseUserExceptionDispatcher status() partial -
NtContinueEx status(ptr,ptr) partial -
NtQueueApcThreadEx status(handle,handle,ptr,ptr,ptr,ptr) partial -
module rtl
RtlFindMessage status(ptr,u32,u32,u32,ptr) implemented -
RtlFindCharInUnicodeString status(u32,ptr,ptr,ptr) partial -
module odds
# The digests, which advapi32 passes on to here.
MD5Init void(ptr) implemented
MD5Update void(ptr,ptr,u32) implemented
MD5Final void(ptr) implemented
MD4Update void(ptr,ptr,u32) implemented
MD4Final void(ptr) implemented
MD4Init = ntdll.MD5Init
RtlInstallFunctionTableCallback = kernelbase.RtlInstallFunctionTableCallback
# The C runtime's functions that need nothing of a program's own runtime.
__isascii = msvcrt.__isascii
__iscsym = msvcrt.__iscsym
__iscsymf = msvcrt.__iscsymf
__toascii = msvcrt.__toascii
_atoi64 = msvcrt._atoi64
_errno = msvcrt._errno
_i64toa = msvcrt._i64toa
_i64toa_s = msvcrt._i64toa_s
_i64tow = msvcrt._i64tow
_i64tow_s = msvcrt._i64tow_s
_itoa = msvcrt._itoa
_itoa_s = msvcrt._itoa_s
_itow = msvcrt._itow
_itow_s = msvcrt._itow_s
_lfind = msvcrt._lfind
_ltoa = msvcrt._ltoa
_ltoa_s = msvcrt._ltoa_s
_ltow = msvcrt._ltow
_ltow_s = msvcrt._ltow_s
_makepath_s = msvcrt._makepath_s
_memccpy = msvcrt._memccpy
_memicmp = msvcrt._memicmp
_setjmp = msvcrt._setjmp
_setjmpex = msvcrt._setjmpex
_snprintf = msvcrt._snprintf
_snprintf_s = msvcrt._snprintf_s
_snscanf_s = msvcrt._snscanf_s
_snwprintf = msvcrt._snwprintf
_snwprintf_s = msvcrt._snwprintf_s
_snwscanf_s = msvcrt._snwscanf_s
_splitpath = msvcrt._splitpath
_splitpath_s = msvcrt._splitpath_s
_strcmpi = msvcrt._strcmpi
_stricmp = msvcrt._stricmp
_strlwr = msvcrt._strlwr
_strlwr_s = msvcrt._strlwr_s
_strnicmp = msvcrt._strnicmp
_strnset_s = msvcrt._strnset_s
_strset_s = msvcrt._strset_s
_strupr = msvcrt._strupr
_strupr_s = msvcrt._strupr_s
_swprintf = msvcrt._swprintf
_ui64toa = msvcrt._ui64toa
_ui64toa_s = msvcrt._ui64toa_s
_ui64tow = msvcrt._ui64tow
_ui64tow_s = msvcrt._ui64tow_s
_ultoa = msvcrt._ultoa
_ultoa_s = msvcrt._ultoa_s
_ultow = msvcrt._ultow
_ultow_s = msvcrt._ultow_s
_vscprintf = msvcrt._vscprintf
_vscwprintf = msvcrt._vscwprintf
_vsnprintf = msvcrt._vsnprintf
_vsnprintf_s = msvcrt._vsnprintf_s
_vsnwprintf = msvcrt._vsnwprintf
_vsnwprintf_s = msvcrt._vsnwprintf_s
_vswprintf = msvcrt._vswprintf
_wcsicmp = msvcrt._wcsicmp
_wcslwr = msvcrt._wcslwr
_wcslwr_s = msvcrt._wcslwr_s
_wcsnicmp = msvcrt._wcsnicmp
_wcsnset_s = msvcrt._wcsnset_s
_wcsset_s = msvcrt._wcsset_s
_wcstoi64 = msvcrt._wcstoi64
_wcstoui64 = msvcrt._wcstoui64
_wcsupr = msvcrt._wcsupr
_wcsupr_s = msvcrt._wcsupr_s
_wmakepath_s = msvcrt._wmakepath_s
_wsplitpath_s = msvcrt._wsplitpath_s
_wtoi = msvcrt._wtoi
_wtoi64 = msvcrt._wtoi64
_wtol = msvcrt._wtol
abs = msvcrt.abs
atan = msvcrt.atan
atan2 = msvcrt.atan2
atoi = msvcrt.atoi
atol = msvcrt.atol
bsearch = msvcrt.bsearch
bsearch_s = msvcrt.bsearch_s
ceil = msvcrt.ceil
cos = msvcrt.cos
fabs = msvcrt.fabs
floor = msvcrt.floor
isalnum = msvcrt.isalnum
isalpha = msvcrt.isalpha
iscntrl = msvcrt.iscntrl
isdigit = msvcrt.isdigit
isgraph = msvcrt.isgraph
islower = msvcrt.islower
isprint = msvcrt.isprint
ispunct = msvcrt.ispunct
isspace = msvcrt.isspace
isupper = msvcrt.isupper
iswalnum = msvcrt.iswalnum
iswalpha = msvcrt.iswalpha
iswascii = msvcrt.iswascii
iswctype = msvcrt.iswctype
iswdigit = msvcrt.iswdigit
iswgraph = msvcrt.iswgraph
iswlower = msvcrt.iswlower
iswprint = msvcrt.iswprint
iswspace = msvcrt.iswspace
iswxdigit = msvcrt.iswxdigit
isxdigit = msvcrt.isxdigit
labs = msvcrt.labs
log = msvcrt.log
longjmp = msvcrt.longjmp
mbstowcs = msvcrt.mbstowcs
memchr = msvcrt.memchr
memcmp = msvcrt.memcmp
memcpy = msvcrt.memcpy
memcpy_s = msvcrt.memcpy_s
memmove = msvcrt.memmove
memmove_s = msvcrt.memmove_s
memset = msvcrt.memset
pow = msvcrt.pow
qsort = msvcrt.qsort
qsort_s = msvcrt.qsort_s
sin = msvcrt.sin
sprintf = msvcrt.sprintf
sprintf_s = msvcrt.sprintf_s
sqrt = msvcrt.sqrt
sscanf = msvcrt.sscanf
sscanf_s = msvcrt.sscanf_s
strcat = msvcrt.strcat
strcat_s = msvcrt.strcat_s
strchr = msvcrt.strchr
strcmp = msvcrt.strcmp
strcpy = msvcrt.strcpy
strcpy_s = msvcrt.strcpy_s
strcspn = msvcrt.strcspn
strlen = msvcrt.strlen
strncat = msvcrt.strncat
strncat_s = msvcrt.strncat_s
strncmp = msvcrt.strncmp
strncpy = msvcrt.strncpy
strncpy_s = msvcrt.strncpy_s
strnlen = msvcrt.strnlen
strpbrk = msvcrt.strpbrk
strrchr = msvcrt.strrchr
strspn = msvcrt.strspn
strstr = msvcrt.strstr
strtok_s = msvcrt.strtok_s
strtol = msvcrt.strtol
strtoul = msvcrt.strtoul
swprintf = msvcrt.swprintf
swprintf_s = msvcrt.swprintf_s
swscanf_s = msvcrt.swscanf_s
tan = msvcrt.tan
tolower = msvcrt.tolower
toupper = msvcrt.toupper
towlower = msvcrt.towlower
towupper = msvcrt.towupper
vsprintf = msvcrt.vsprintf
vsprintf_s = msvcrt.vsprintf_s
vswprintf_s = msvcrt.vswprintf_s
wcscat = msvcrt.wcscat
wcscat_s = msvcrt.wcscat_s
wcschr = msvcrt.wcschr
wcscmp = msvcrt.wcscmp
wcscpy = msvcrt.wcscpy
wcscpy_s = msvcrt.wcscpy_s
wcscspn = msvcrt.wcscspn
wcslen = msvcrt.wcslen
wcsncat = msvcrt.wcsncat
wcsncat_s = msvcrt.wcsncat_s
wcsncmp = msvcrt.wcsncmp
wcsncpy = msvcrt.wcsncpy
wcsncpy_s = msvcrt.wcsncpy_s
wcsnlen = msvcrt.wcsnlen
wcspbrk = msvcrt.wcspbrk
wcsrchr = msvcrt.wcsrchr
wcsspn = msvcrt.wcsspn
wcsstr = msvcrt.wcsstr
wcstok_s = msvcrt.wcstok_s
wcstol = msvcrt.wcstol
wcstombs = msvcrt.wcstombs
wcstoul = msvcrt.wcstoul

module nt_more
RtlSetUnhandledExceptionFilter ptr(ptr) implemented -
RtlHashUnicodeString status(ptr,u8,u32,ptr) implemented wdm
LdrEnumerateLoadedModules status(u32,ptr,ptr) implemented -

# The native way to start a process.
module native_start
RtlCreateEnvironment status(u32,ptr) implemented -
RtlCreateEnvironmentEx status(ptr,ptr,u32) partial -
RtlDestroyEnvironment status(ptr) implemented -
RtlSetEnvironmentVariable status(ptr,ptr,ptr) implemented -
RtlSetEnvironmentVar status(ptr,ptr,u64,ptr,u64) implemented -
RtlCreateProcessParameters status(ptr,ptr,ptr,ptr,ptr,ptr,ptr,ptr,ptr,ptr) implemented -
RtlCreateProcessParametersEx status(ptr,ptr,ptr,ptr,ptr,ptr,ptr,ptr,ptr,ptr,u32) partial -
RtlNormalizeProcessParams ptr(ptr) implemented -
RtlDeNormalizeProcessParams ptr(ptr) implemented -
RtlDestroyProcessParameters status(ptr) implemented -
RtlCreateUserProcess status(ptr,u32,ptr,ptr,ptr,handle,u32,handle,handle,ptr) partial -
# The thread pools. Windows' kernel32.dll forwards its own names to these, so the arguments are the same.
TpReleasePool = kernelbase.CloseThreadpool
TpSetPoolMaxThreads = kernelbase.SetThreadpoolThreadMaximum
TpReleaseCleanupGroup = kernelbase.CloseThreadpoolCleanupGroup
TpReleaseCleanupGroupMembers = kernelbase.CloseThreadpoolCleanupGroupMembers
TpPostWork = kernelbase.SubmitThreadpoolWork
TpWaitForWork = kernelbase.WaitForThreadpoolWorkCallbacks
TpReleaseWork = kernelbase.CloseThreadpoolWork
TpSetTimer = kernelbase.SetThreadpoolTimer
TpSetTimerEx = kernelbase.SetThreadpoolTimerEx
TpIsTimerSet = kernelbase.IsThreadpoolTimerSet
TpWaitForTimer = kernelbase.WaitForThreadpoolTimerCallbacks
TpReleaseTimer = kernelbase.CloseThreadpoolTimer
TpSetWait = kernelbase.SetThreadpoolWait
TpSetWaitEx = kernelbase.SetThreadpoolWaitEx
TpWaitForWait = kernelbase.WaitForThreadpoolWaitCallbacks
TpReleaseWait = kernelbase.CloseThreadpoolWait
TpStartAsyncIoOperation = kernelbase.StartThreadpoolIo
TpCancelAsyncIoOperation = kernelbase.CancelThreadpoolIo
TpWaitForIoCompletion = kernelbase.WaitForThreadpoolIoCallbacks
TpReleaseIoCompletion = kernelbase.CloseThreadpoolIo
TpCallbackSetEventOnCompletion = kernelbase.SetEventWhenCallbackReturns
TpCallbackReleaseSemaphoreOnCompletion = kernelbase.ReleaseSemaphoreWhenCallbackReturns
TpCallbackReleaseMutexOnCompletion = kernelbase.ReleaseMutexWhenCallbackReturns
TpCallbackLeaveCriticalSectionOnCompletion = kernelbase.LeaveCriticalSectionWhenCallbackReturns
TpCallbackUnloadDllOnCompletion = kernelbase.FreeLibraryWhenCallbackReturns
TpDisassociateCallback = kernelbase.DisassociateCurrentThreadFromCallback
# And those that make something: it goes to the first argument, and the result is a status.
module pool
TpAllocPool status(ptr,ptr) implemented -
TpAllocCleanupGroup status(ptr) implemented -
TpAllocWork status(ptr,ptr,ptr,ptr) implemented -
TpAllocTimer status(ptr,ptr,ptr,ptr) implemented -
TpAllocWait status(ptr,ptr,ptr,ptr) implemented -
TpAllocIoCompletion status(ptr,handle,ptr,ptr,ptr) implemented -
TpSimpleTryPost status(ptr,ptr,ptr) implemented -
TpSetPoolMinThreads status(ptr,u32) implemented -
# What the ntdll.dll of a program with a Linux half has beside the others, see docs/windows-on-linux.md: how programs ask whether they are
# on Wine. Any other program's has none of it. Mast is not Wine: the names are facts of what programs ask for, see CLEANROOM.md.
module linux
wine_get_version guest implemented -
wine_get_build_id guest implemented -
wine_get_host_version guest implemented -
__wine_get_unix_env status(str,ptr,u32) implemented -
__wine_set_unix_env status(str,ptr) implemented -
linux wine_get_version wine_get_build_id wine_get_host_version __wine_get_unix_env __wine_set_unix_env
# At the end, as it takes the rows above it.
alias Zw Nt
