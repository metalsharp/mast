# ntdll.dll. See README.md for the format.
dll ntdll.dll 0x180000000

module nt ntifs
NtClose                     status(handle) implemented
NtCreateFile                status(ptr,u32,ptr,ptr,ptr,u32,u32,u32,u32,ptr,u32) implemented
NtOpenFile                  status(ptr,u32,ptr,ptr,u32,u32) implemented
NtReadFile                  status(handle,handle,ptr,ptr,ptr,ptr,u32,ptr,ptr) implemented
NtWriteFile                 status(handle,handle,ptr,ptr,ptr,ptr,u32,ptr,ptr) implemented
NtQueryInformationFile      status(handle,ptr,ptr,u32,u32) partial
NtSetInformationFile        status(handle,ptr,ptr,u32,u32) partial
NtQueryDirectoryFile        status(handle,handle,ptr,ptr,ptr,ptr,u32,u32,u32,ptr,u32) partial
NtFlushBuffersFile          status(handle,ptr) implemented
NtQueryVolumeInformationFile status(handle,ptr,ptr,u32,u32) implemented
NtDeviceIoControlFile       status(handle,handle,ptr,ptr,ptr,u32,ptr,u32,ptr,u32) partial
NtFsControlFile             status(handle,handle,ptr,ptr,ptr,u32,ptr,u32,ptr,u32) partial
NtAllocateVirtualMemory     status(handle,ptr,u64,ptr,u32,u32) implemented
NtFreeVirtualMemory         status(handle,ptr,ptr,u32) implemented
NtQueryVirtualMemory        status(handle,ptr,u32,ptr,u64,ptr) partial
NtCreateEvent               status(ptr,u32,ptr,u32,u32) implemented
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
NtReleaseMutant             status(handle,ptr) implemented -
NtCreateSemaphore           status(ptr,u32,ptr,u32,u32) implemented -
NtReleaseSemaphore          status(handle,u32,ptr) implemented -
NtWaitForMultipleObjects    status(u32,ptr,u32,u32,ptr) implemented -
NtDelayExecution            status(u32,ptr) implemented -
NtYieldExecution            status() implemented -
NtQueryPerformanceCounter   status(ptr,ptr) implemented -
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
RtlQueryElevationFlags      status(ptr) implemented -
RtlGetDeviceFamilyInfoEnum  void(ptr,ptr,ptr) implemented winnt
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
RtlGetCurrentPeb            ptr() implemented -
LdrLoadDll                  status(wstr,ptr,ptr,ptr) implemented -
LdrGetDllHandle             status(wstr,ptr,ptr,ptr) implemented -
LdrGetProcedureAddress      status(ptr,ptr,u32,ptr) implemented -
LdrUnloadDll                status(ptr) implemented -
DbgBreakPoint               guest implemented wdm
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
alias Zw Nt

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
