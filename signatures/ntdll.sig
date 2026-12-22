# ntdll.dll. See README.md for the format.
dll ntdll.dll 0x180000000

module nt ntifs
NtClose                     status(handle) service:0x0F implemented
NtCreateFile                status(ptr,u32,ptr,ptr,ptr,u32,u32,u32,u32,ptr,u32) service:0x55 implemented
NtOpenFile                  status(ptr,u32,ptr,ptr,u32,u32) service:0x33 implemented
NtReadFile                  status(handle,handle,ptr,ptr,ptr,ptr,u32,ptr,ptr) service:0x06 implemented
NtWriteFile                 status(handle,handle,ptr,ptr,ptr,ptr,u32,ptr,ptr) service:0x08 implemented
NtQueryInformationFile      status(handle,ptr,ptr,u32,u32) service:0x11 partial
NtSetInformationFile        status(handle,ptr,ptr,u32,u32) service:0x27 partial
NtQueryDirectoryFile        status(handle,handle,ptr,ptr,ptr,ptr,u32,u32,u32,ptr,u32) service:0x35 partial
NtFlushBuffersFile          status(handle,ptr) service:0x4B implemented
NtQueryVolumeInformationFile status(handle,ptr,ptr,u32,u32) implemented
NtDeviceIoControlFile       status(handle,handle,ptr,ptr,ptr,u32,ptr,u32,ptr,u32) partial
NtFsControlFile             status(handle,handle,ptr,ptr,ptr,u32,ptr,u32,ptr,u32) partial
NtAllocateVirtualMemory     status(handle,ptr,u64,ptr,u32,u32) service:0x18 implemented
NtFreeVirtualMemory         status(handle,ptr,ptr,u32) service:0x1E implemented
NtQueryVirtualMemory        status(handle,ptr,u32,ptr,u64,ptr) service:0x23 partial
NtCreateEvent               status(ptr,u32,ptr,u32,u32) service:0x48 implemented
NtSetEvent                  status(handle,ptr) service:0x0E implemented
NtWaitForSingleObject       status(handle,u32,ptr) service:0x04 implemented
NtCreateKey                 status(ptr,u32,ptr,u32,ptr,u32,ptr) service:0x1D partial wdm
NtOpenKey                   status(ptr,u32,ptr) service:0x12 implemented wdm
NtSetValueKey               status(handle,ptr,u32,u32,ptr,u32) service:0x60 implemented wdm
NtQueryValueKey             status(handle,ptr,u32,ptr,u32,ptr) service:0x17 implemented wdm
NtDeleteKey                 status(handle) service:0xDC implemented wdm
NtDeleteValueKey            status(handle,ptr) service:0xDF implemented wdm
NtEnumerateKey              status(handle,u32,u32,ptr,u32,ptr) service:0x32 implemented wdm
NtEnumerateValueKey         status(handle,u32,u32,ptr,u32,ptr) service:0x13 implemented wdm
NtQueryKey                  status(handle,u32,ptr,u32,ptr) service:0x16 implemented wdm
NtFlushKey                  status(handle) service:0xF2 implemented wdm
NtQueryInformationProcess   status(handle,u32,ptr,u32,ptr) service:0x19 partial winternl
NtQueryInformationThread    status(handle,u32,ptr,u32,ptr) service:0x25 partial winternl
NtSetInformationThread      status(handle,u32,ptr,u32) service:0x0D partial ntifs
NtQuerySystemInformation    status(u32,ptr,u32,ptr) service:0x36 partial winternl
NtQuerySystemTime           status(ptr) implemented winternl
NtOpenProcess               status(ptr,u32,ptr,ptr) service:0x26 partial ntddk
NtTerminateProcess          status(handle,u32) service:0x2C implemented ntddk
NtDuplicateObject           status(handle,handle,handle,ptr,u32,u32,u32) service:0x3C partial
# No page of Microsoft's describes these. They follow the functions of kernel32 that rest on them.
NtProtectVirtualMemory      status(handle,ptr,ptr,u32,ptr) service:0x50 implemented -
NtResetEvent                status(handle,ptr) service:0x187 implemented -
NtClearEvent                status(handle) service:0x3E implemented -
NtPulseEvent                status(handle,ptr) implemented -
NtCreateMutant              status(ptr,u32,ptr,u32) service:0xBA implemented -
NtReleaseMutant             status(handle,ptr) service:0x20 implemented -
NtCreateSemaphore           status(ptr,u32,ptr,u32,u32) service:0xC7 implemented -
NtReleaseSemaphore          status(handle,u32,ptr) service:0x0A implemented -
NtWaitForMultipleObjects    status(u32,ptr,u32,u32,ptr) service:0x5B implemented -
NtDelayExecution            status(u32,ptr) service:0x34 implemented -
NtYieldExecution            status() service:0x46 implemented -
NtQueryPerformanceCounter   status(ptr,ptr) service:0x31 implemented -
NtTerminateThread           status(handle,u32) service:0x53 implemented -
NtTestAlert                 status() service:0x1D3 implemented -
NtContinue                  status(ptr,u32) service:0x43 implemented -
NtRaiseException            status(ptr,ptr,u32) service:0x174 implemented -
NtFlushInstructionCache     status(handle,ptr,u64) service:0xF1 implemented -
NtQueryAttributesFile       status(ptr,ptr) service:0x3D implemented -
NtReadVirtualMemory         status(handle,ptr,ptr,u64,ptr) service:0x3F partial -
NtWriteVirtualMemory        status(handle,ptr,ptr,u64,ptr) service:0x3A partial -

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

alias Zw Nt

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
NtSignalAndWaitForSingleObject status(handle,handle,bool,ptr) service:0x1CE implemented -
NtQueueApcThread            status(handle,ptr,ptr,ptr,ptr) implemented -
NtAlertThreadByThreadId     status(u64) implemented -
NtWaitForAlertByThreadId    status(ptr,ptr) implemented -
NtCreateThreadEx            status(ptr,u32,ptr,handle,ptr,ptr,u32,u64,u64,u64,ptr) service:0xC9 partial -
NtSuspendThread             status(handle,ptr) implemented -
NtResumeThread              status(handle,ptr) implemented -
NtOpenThread                status(ptr,u32,ptr,ptr) service:0x136 partial -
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
NtQueryObject status(handle,u32,ptr,u32,ptr) service:0x10 implemented winternl
NtOpenKeyEx status(ptr,u32,ptr,u32) implemented wdm
RtlFormatCurrentUserKeyPath status(ptr) implemented -
RtlRunOnceExecuteOnce status(ptr,ptr,ptr,ptr) implemented ntddk
RtlGetProcessHeaps u32(u32,ptr) implemented -
RtlUTF8ToUnicodeN status(ptr,u32,ptr,str,u32) implemented ntifs
RtlUnicodeToUTF8N status(ptr,u32,ptr,ptr,u32) implemented ntifs
RtlQueryEnvironmentVariable status(ptr,ptr,u64,ptr,u64,ptr) implemented -
NtCreateSection status(ptr,u32,ptr,ptr,u32,u32,handle) service:0x4A partial ntifs
NtMapViewOfSection status(handle,handle,ptr,u64,u64,ptr,ptr,u32,u32,u32) service:0x28 partial wdm
NtUnmapViewOfSection status(handle,ptr) service:0x2A implemented wdm
NtQuerySection status(handle,u32,ptr,u32,ptr) service:0x51 partial -
NtSetTimerResolution status(u32,u8,ptr) implemented -
NtQueryTimerResolution status(ptr,ptr,ptr) implemented -
# Of these no document says more than the name: they fail as what isn't there does.
LdrFindEntryForAddress status(ptr,ptr) stub 0xC0000135 - -
RtlQueryWnfStateData status(ptr,ptr,ptr,ptr,ptr) stub 0xC0000002 - -
RtlSubscribeWnfStateChangeNotification status(ptr,ptr,u32,ptr,ptr,ptr,u32,u32) stub 0xC0000002 - -
RtlUnsubscribeWnfNotificationWaitForCompletion status(ptr) stub 0xC0000002 - -

module token ntifs
NtOpenProcessToken status(handle,u32,ptr) service:0x131 partial
NtOpenProcessTokenEx status(handle,u32,u32,ptr) service:0x30 partial
NtOpenThreadToken status(handle,u32,bool,ptr) service:0x24 implemented
NtOpenThreadTokenEx status(handle,u32,bool,u32,ptr) service:0x2F implemented
NtQueryInformationToken status(handle,u32,ptr,u32,ptr) service:0x21 partial
NtSetInformationToken status(handle,u32,ptr,u32) service:0x1A2 partial
NtAdjustPrivilegesToken status(handle,bool,ptr,u32,ptr,ptr) service:0x41 implemented
RtlAcquirePrivilege status(ptr,u32,u32,ptr) implemented -
RtlReleasePrivilege void(ptr) implemented -
NtImpersonateAnonymousToken status(handle) service:0x10B partial -

module nt ntifs
NtQueryFullAttributesFile status(ptr,ptr) service:0x151 implemented wdm

module nt_more ntifs
NtOpenSection status(ptr,u32,ptr) service:0x37 implemented wdm

module loader_lock ntdef
LdrRegisterDllNotification status(u32,ptr,ptr,ptr) partial https://learn.microsoft.com/en-us/windows/win32/devnotes/ldrregisterdllnotification
LdrUnregisterDllNotification status(handle) implemented https://learn.microsoft.com/en-us/windows/win32/devnotes/ldrunregisterdllnotification
