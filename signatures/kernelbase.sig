# kernelbase.dll, which has most of what kernel32.dll exports.
dll kernelbase.dll 0x180800000

module k_base errhandlingapi
GetLastError u32() implemented
SetLastError void(u32) implemented
GetErrorMode u32() implemented
SetErrorMode u32(u32) implemented
SetThreadErrorMode bool(u32,ptr) implemented
RaiseException void(u32,u32,u32,ptr) implemented
SetUnhandledExceptionFilter ptr(ptr) implemented
UnhandledExceptionFilter i32(ptr) partial

module k_base debugapi
IsDebuggerPresent bool() implemented
CheckRemoteDebuggerPresent bool(handle,ptr) implemented
OutputDebugStringW void(wstr) implemented
OutputDebugStringA void(str) implemented

module k_base winbase
FormatMessageW u32(u32,ptr,u32,u32,ptr,u32,ptr) partial
FormatMessageA u32(u32,ptr,u32,u32,ptr,u32,ptr) partial
SetThreadAffinityMask u64(handle,u64) partial
GetProcessAffinityMask bool(handle,ptr,ptr) implemented
SetProcessAffinityMask bool(handle,u64) partial
GetComputerNameA bool(ptr,ptr) implemented
GetComputerNameW bool(ptr,ptr) implemented
LocalAlloc ptr(u32,u64) implemented
LocalFree ptr(ptr) implemented
LocalSize u64(ptr) implemented
LocalReAlloc ptr(ptr,u64,u32) implemented
LocalLock ptr(ptr) implemented
LocalUnlock bool(ptr) implemented
LocalFlags u32(ptr) partial
GetActiveProcessorCount u32(u16) implemented
VerifyVersionInfoW bool(ptr,u32,u64) implemented
CreateSemaphoreA handle(ptr,i32,i32,str) implemented

module k_base processthreadsapi
GetCurrentProcess handle() implemented
GetCurrentThread handle() implemented
GetCurrentProcessId u32() implemented
GetCurrentThreadId u32() implemented
GetProcessId u32(handle) implemented
GetThreadId u32(handle) implemented
OpenProcess handle(u32,bool,u32) partial
ExitProcess void(u32) implemented
ExitThread void(u32) implemented
TerminateProcess bool(handle,u32) implemented
GetExitCodeProcess bool(handle,ptr) implemented
GetExitCodeThread bool(handle,ptr) implemented
GetStartupInfoW void(ptr) implemented
GetStartupInfoA void(ptr) partial winbase
GetCurrentProcessorNumber u32() partial
GetCurrentProcessorNumberEx void(ptr) partial
GetPriorityClass u32(handle) implemented
SetPriorityClass bool(handle,u32) partial
GetThreadPriority i32(handle) implemented
SetThreadPriority bool(handle,i32) partial
GetProcessTimes bool(handle,ptr,ptr,ptr,ptr) partial
IsProcessorFeaturePresent bool(u32) implemented
FlushInstructionCache bool(handle,ptr,u64) implemented
FlushProcessWriteBuffers void() implemented
SwitchToThread bool() implemented
TlsAlloc u32() implemented
TlsFree bool(u32) implemented
TlsGetValue ptr(u32) implemented
TlsSetValue bool(u32,ptr) implemented
CreateThread handle(ptr,u64,ptr,ptr,u32,ptr) partial
CreateRemoteThread handle(handle,ptr,u64,ptr,ptr,u32,ptr) partial
ResumeThread u32(handle) implemented
SuspendThread u32(handle) implemented
TerminateThread bool(handle,u32) implemented
OpenThread handle(u32,bool,u32) partial
QueueUserAPC u32(ptr,handle,u64) implemented

module k_base processenv
GetCommandLineW ptr() implemented
GetCommandLineA ptr() implemented
GetEnvironmentStringsW ptr() implemented
GetEnvironmentStringsA ptr() implemented -
FreeEnvironmentStringsW bool(ptr) implemented
FreeEnvironmentStringsA bool(ptr) implemented
GetEnvironmentVariableW u32(wstr,ptr,u32) implemented
GetEnvironmentVariableA u32(str,ptr,u32) implemented winbase
SetEnvironmentVariableW bool(wstr,wstr) implemented
SetEnvironmentVariableA bool(str,str) implemented winbase
ExpandEnvironmentStringsW u32(wstr,ptr,u32) implemented
ExpandEnvironmentStringsA u32(str,ptr,u32) implemented

module k_base sysinfoapi
GetSystemInfo void(ptr) implemented
GetNativeSystemInfo void(ptr) implemented
GetVersion u32() implemented
GetVersionExW bool(ptr) implemented
GetVersionExA bool(ptr) implemented
GlobalMemoryStatusEx bool(ptr) partial
GetSystemDirectoryW u32(ptr,u32) implemented
GetSystemDirectoryA u32(ptr,u32) implemented
GetWindowsDirectoryW u32(ptr,u32) implemented
GetWindowsDirectoryA u32(ptr,u32) implemented
GetComputerNameExW bool(u32,ptr,ptr) partial
GetNumaHighestNodeNumber bool(ptr) implemented
VerSetConditionMask = ntdll.VerSetConditionMask

module k_base wow64apiset
IsWow64Process bool(handle,ptr) implemented

module k_base synchapi
Sleep void(u32) implemented
SleepEx u32(u32,bool) implemented
CreateEventW handle(ptr,bool,bool,wstr) partial
CreateEventA handle(ptr,bool,bool,str) partial
CreateEventExW handle(ptr,wstr,u32,u32) partial
OpenEventW handle(u32,bool,wstr) partial
OpenEventA handle(u32,bool,str) partial
CreateEventExA handle(ptr,str,u32,u32) partial
PulseEvent bool(handle) implemented
SetEvent bool(handle) implemented
ResetEvent bool(handle) implemented
CreateMutexW handle(ptr,bool,wstr) partial
CreateMutexA handle(ptr,bool,str) partial
CreateMutexExW handle(ptr,wstr,u32,u32) partial
OpenMutexW handle(u32,bool,wstr) partial
OpenMutexA handle(u32,bool,str) partial
CreateMutexExA handle(ptr,str,u32,u32) partial
ReleaseMutex bool(handle) implemented
CreateSemaphoreW handle(ptr,i32,i32,wstr) partial
CreateSemaphoreExW handle(ptr,i32,i32,wstr,u32,u32) partial
ReleaseSemaphore bool(handle,i32,ptr) implemented
WaitForSingleObject u32(handle,u32) implemented
WaitForSingleObjectEx u32(handle,u32,bool) implemented
WaitForMultipleObjects u32(u32,ptr,bool,u32) implemented
WaitForMultipleObjectsEx u32(u32,ptr,bool,u32,bool) implemented
InitializeCriticalSection void(ptr) implemented
InitializeCriticalSectionAndSpinCount bool(ptr,u32) implemented
InitializeCriticalSectionEx bool(ptr,u32,u32) implemented
SleepConditionVariableCS bool(ptr,ptr,u32) implemented
SleepConditionVariableSRW bool(ptr,ptr,u32,u32) implemented
WaitOnAddress bool(ptr,ptr,u64,u32) implemented
WakeByAddressSingle void(ptr) implemented
WakeByAddressAll void(ptr) implemented
InitOnceBeginInitialize bool(ptr,u32,ptr,ptr) implemented
InitOnceComplete bool(ptr,u32,ptr) implemented
InitOnceExecuteOnce bool(ptr,ptr,ptr,ptr) implemented

module k_base fibersapi
FlsAlloc u32(ptr) partial
FlsFree bool(u32) implemented
FlsGetValue ptr(u32) implemented
FlsSetValue bool(u32,ptr) implemented

module k_base libloaderapi
GetModuleHandleW handle(wstr) implemented
GetModuleHandleA handle(str) implemented
GetModuleHandleExW bool(u32,ptr,ptr) implemented
GetModuleHandleExA bool(u32,ptr,ptr) implemented
GetModuleFileNameW u32(handle,ptr,u32) implemented
GetModuleFileNameA u32(handle,ptr,u32) implemented
GetProcAddress ptr(handle,ptr) implemented
LoadLibraryW handle(wstr) implemented
LoadLibraryA handle(str) implemented
LoadLibraryExW handle(wstr,handle,u32) partial
LoadLibraryExA handle(str,handle,u32) partial
FreeLibrary bool(handle) implemented
DisableThreadLibraryCalls bool(handle) implemented
FindResourceExW ptr(handle,ptr,ptr,u16) implemented
FindResourceW ptr(handle,ptr,ptr) implemented winbase
LoadResource ptr(handle,ptr) implemented
LockResource ptr(ptr) implemented
FreeResource bool(ptr) implemented
SizeofResource u32(handle,ptr) implemented

module k_base memoryapi
VirtualAlloc ptr(ptr,u64,u32,u32) implemented
VirtualAllocEx ptr(handle,ptr,u64,u32,u32) partial
VirtualFree bool(ptr,u64,u32) implemented
VirtualFreeEx bool(handle,ptr,u64,u32) partial
VirtualProtect bool(ptr,u64,u32,ptr) implemented
VirtualProtectEx bool(handle,ptr,u64,u32,ptr) partial
VirtualQuery u64(ptr,ptr,u64) implemented
VirtualQueryEx u64(handle,ptr,ptr,u64) partial
VirtualLock bool(ptr,u64) partial
VirtualUnlock bool(ptr,u64) partial
ReadProcessMemory bool(handle,ptr,ptr,u64,ptr) partial
WriteProcessMemory bool(handle,ptr,ptr,u64,ptr) partial
CreateFileMappingW handle(handle,ptr,u32,u32,u32,wstr) partial
CreateFileMappingA handle(handle,ptr,u32,u32,u32,str) partial winbase
OpenFileMappingW handle(u32,bool,wstr) implemented
OpenFileMappingA handle(u32,bool,str) implemented winbase
MapViewOfFile ptr(handle,u32,u32,u32,u64) implemented
MapViewOfFileEx ptr(handle,u32,u32,u32,u64,ptr) implemented winbase
UnmapViewOfFile bool(ptr) implemented
FlushViewOfFile bool(ptr,u64) implemented

module k_base heapapi
GetProcessHeap handle() implemented
GetProcessHeaps u32(u32,ptr) implemented
HeapCreate handle(u32,u64,u64) implemented
HeapDestroy bool(handle) implemented
HeapValidate bool(handle,u32,ptr) implemented
HeapSetInformation bool(handle,u32,ptr,u64) partial
HeapQueryInformation bool(handle,u32,ptr,u64,ptr) partial
HeapCompact u64(handle,u32) partial
HeapLock bool(handle) implemented
HeapUnlock bool(handle) implemented
HeapWalk bool(handle,ptr) partial

module k_files fileapi
CreateFileW handle(wstr,u32,u32,ptr,u32,u32,handle) implemented
CreateFileA handle(str,u32,u32,ptr,u32,u32,handle) implemented
CreateFile2 handle(wstr,u32,u32,u32,ptr) implemented
ReadFile bool(handle,ptr,u32,ptr,ptr) implemented
WriteFile bool(handle,ptr,u32,ptr,ptr) implemented
ReadFileEx bool(handle,ptr,u32,ptr,ptr) implemented
WriteFileEx bool(handle,ptr,u32,ptr,ptr) implemented
FlushFileBuffers bool(handle) implemented
SetFilePointerEx bool(handle,u64,ptr,u32) implemented
SetFilePointer u32(handle,u32,ptr,u32) implemented
GetFileSizeEx bool(handle,ptr) implemented
GetFileSize u32(handle,ptr) implemented
SetEndOfFile bool(handle) implemented
GetFileType u32(handle) implemented
LockFile bool(handle,u32,u32,u32,u32) partial
UnlockFile bool(handle,u32,u32,u32,u32) partial
LockFileEx bool(handle,u32,u32,u32,u32,ptr) partial
UnlockFileEx bool(handle,u32,u32,u32,ptr) partial
GetFileTime bool(handle,ptr,ptr,ptr) implemented
SetFileTime bool(handle,ptr,ptr,ptr) partial
GetFileAttributesW u32(wstr) implemented
GetFileAttributesA u32(str) implemented
GetFileAttributesExW bool(wstr,u32,ptr) implemented
GetCompressedFileSizeW u32(wstr,ptr) implemented
GetCompressedFileSizeA u32(str,ptr) implemented
GetFileAttributesExA bool(str,u32,ptr) implemented
SetFileAttributesW bool(wstr,u32) partial
SetFileAttributesA bool(str,u32) partial
DeleteFileW bool(wstr) implemented
DeleteFileA bool(str) implemented
RemoveDirectoryW bool(wstr) implemented
RemoveDirectoryA bool(str) implemented
CreateDirectoryW bool(wstr,ptr) implemented
CreateDirectoryA bool(str,ptr) implemented
FindFirstFileW handle(wstr,ptr) implemented
FindFirstFileA handle(str,ptr) implemented
FindFirstFileExW handle(wstr,u32,ptr,u32,ptr,u32) partial
FindFirstFileExA handle(str,u32,ptr,u32,ptr,u32) partial
FindNextFileW bool(handle,ptr) implemented
FindNextFileA bool(handle,ptr) implemented
FindClose bool(handle) implemented
GetFileInformationByHandle bool(handle,ptr) implemented
SetFileInformationByHandle bool(handle,u32,ptr,u32) partial
GetFinalPathNameByHandleW u32(handle,ptr,u32,u32) partial
GetFullPathNameW u32(wstr,u32,ptr,ptr) implemented
GetFullPathNameA u32(str,u32,ptr,ptr) implemented
GetLongPathNameW u32(wstr,ptr,u32) partial
GetLongPathNameA u32(str,ptr,u32) partial
GetShortPathNameW u32(wstr,ptr,u32) partial
GetTempPathW u32(u32,ptr) implemented
GetTempPathA u32(u32,ptr) implemented
GetTempPath2W u32(u32,ptr) implemented
GetTempPath2A u32(u32,ptr) implemented
GetTempFileNameW u32(wstr,wstr,u32,ptr) implemented
GetTempFileNameA u32(str,str,u32,ptr) implemented
GetDriveTypeW u32(wstr) implemented
GetDriveTypeA u32(str) implemented
GetLogicalDrives u32() implemented
GetDiskFreeSpaceExW bool(wstr,ptr,ptr,ptr) implemented
GetDiskFreeSpaceExA bool(str,ptr,ptr,ptr) implemented
GetDiskFreeSpaceW bool(wstr,ptr,ptr,ptr,ptr) implemented
GetVolumeInformationW bool(wstr,ptr,u32,ptr,ptr,ptr,ptr,u32) partial
GetVolumeInformationA bool(str,ptr,u32,ptr,ptr,ptr,ptr,u32) partial
GetDiskFreeSpaceA bool(str,ptr,ptr,ptr,ptr) implemented

module k_files handleapi
CloseHandle bool(handle) implemented
DuplicateHandle bool(handle,handle,handle,ptr,u32,bool,u32) partial
CompareObjectHandles bool(handle,handle) implemented

module k_files ioapiset
GetOverlappedResult bool(handle,ptr,ptr,bool) partial
GetOverlappedResultEx bool(handle,ptr,ptr,u32,bool) partial
CancelIo bool(handle) implemented
CancelIoEx bool(handle,ptr) implemented

module k_files winbase
GetShortPathNameA u32(str,ptr,u32) partial
CopyFileW bool(wstr,wstr,bool) implemented
CopyFileA bool(str,str,bool) implemented
CreateHardLinkW bool(wstr,wstr,ptr) implemented
CreateHardLinkA bool(str,str,ptr) implemented
MoveFileExW bool(wstr,wstr,u32) partial
MoveFileExA bool(str,str,u32) partial
MoveFileW bool(wstr,wstr) implemented
MoveFileA bool(str,str) implemented
GetFileInformationByHandleEx bool(handle,u32,ptr,u32) partial
GetCurrentDirectoryW u32(u32,ptr) implemented
GetCurrentDirectoryA u32(u32,ptr) implemented
SetCurrentDirectoryW bool(wstr) implemented
SetCurrentDirectoryA bool(str) implemented

module k_files processenv
GetStdHandle handle(u32) implemented
SetStdHandle bool(u32,handle) implemented
SearchPathW u32(wstr,wstr,wstr,u32,ptr,ptr) implemented
SearchPathA u32(str,str,str,u32,ptr,ptr) implemented

module k_files https://learn.microsoft.com/en-us/windows/console/console-functions
GetConsoleMode bool(handle,ptr) implemented
SetConsoleMode bool(handle,u32) partial
WriteConsoleW bool(handle,ptr,u32,ptr,ptr) implemented
WriteConsoleA bool(handle,ptr,u32,ptr,ptr) implemented
ReadConsoleW bool(handle,ptr,u32,ptr,ptr) partial
ReadConsoleA bool(handle,ptr,u32,ptr,ptr) partial
GetConsoleCP u32() implemented
GetConsoleOutputCP u32() implemented
SetConsoleCP bool(u32) partial
SetConsoleOutputCP bool(u32) partial
GetConsoleWindow handle() partial
AllocConsole bool() partial
FreeConsole bool() partial
GetConsoleScreenBufferInfo bool(handle,ptr) partial
SetConsoleTextAttribute bool(handle,u16) partial
SetConsoleCursorPosition bool(handle,u32) partial
SetConsoleTitleW bool(wstr) partial
SetConsoleTitleA bool(str) partial
GetConsoleTitleW u32(ptr,u32) partial
FlushConsoleInputBuffer bool(handle) implemented

module k_text stringapiset
MultiByteToWideChar i32(u32,u32,ptr,i32,ptr,i32) implemented
WideCharToMultiByte i32(u32,u32,ptr,i32,ptr,i32,ptr,ptr) implemented
GetStringTypeW bool(u32,ptr,i32,ptr) partial
GetStringTypeExW bool(u32,u32,ptr,i32,ptr) partial
CompareStringW i32(u32,u32,ptr,i32,ptr,i32) partial
CompareStringEx i32(wstr,u32,ptr,i32,ptr,i32,ptr,ptr,u64) partial
CompareStringOrdinal i32(ptr,i32,ptr,i32,bool) implemented

module k_text winnls
CompareStringA i32(u32,u32,ptr,i32,ptr,i32) partial
GetACP u32() implemented
GetOEMCP u32() implemented
IsValidCodePage bool(u32) implemented
IsDBCSLeadByte bool(u8) implemented
IsDBCSLeadByteEx bool(u32,u8) implemented
GetCPInfo bool(u32,ptr) implemented
GetCPInfoExW bool(u32,u32,ptr) implemented
FindNLSStringEx i32(wstr,u32,ptr,i32,ptr,i32,ptr,ptr,ptr,u64) partial
LCMapStringW i32(u32,u32,ptr,i32,ptr,i32) partial
LCMapStringEx i32(wstr,u32,ptr,i32,ptr,i32,ptr,ptr,u64) partial
GetLocaleInfoW i32(u32,u32,ptr,i32) partial
GetLocaleInfoA i32(u32,u32,ptr,i32) partial
GetLocaleInfoEx i32(wstr,u32,ptr,i32) partial
GetUserDefaultLCID u32() implemented
GetSystemDefaultLCID u32() implemented
GetThreadLocale u32() implemented
SetThreadLocale bool(u32) partial
GetUserDefaultLangID u16() implemented
GetSystemDefaultLangID u16() implemented
GetUserDefaultUILanguage u16() implemented
GetSystemDefaultUILanguage u16() implemented
IsValidLocale bool(u32,u32) partial
IsValidLocaleName bool(wstr) partial
GetUserDefaultLocaleName i32(ptr,i32) implemented
GetSystemDefaultLocaleName i32(ptr,i32) implemented
LCIDToLocaleName i32(u32,ptr,i32,u32) partial
LocaleNameToLCID u32(wstr,u32) partial

module k_text winbase
lstrlenW i32(wstr) implemented
lstrlenA i32(str) implemented
lstrcpyW ptr(ptr,wstr) implemented
lstrcpyA ptr(ptr,str) implemented
lstrcpynW ptr(ptr,wstr,i32) implemented
lstrcpynA ptr(ptr,str,i32) implemented
lstrcatW ptr(ptr,wstr) implemented
lstrcatA ptr(ptr,str) implemented
lstrcmpW i32(wstr,wstr) implemented
lstrcmpA i32(str,str) implemented
lstrcmpiW i32(wstr,wstr) implemented
lstrcmpiA i32(str,str) implemented

module k_text datetimeapi
GetDateFormatW i32(u32,u32,ptr,wstr,ptr,i32) partial
GetDateFormatA i32(u32,u32,ptr,str,ptr,i32) partial
GetDateFormatEx i32(wstr,u32,ptr,wstr,ptr,i32,wstr) partial
GetTimeFormatW i32(u32,u32,ptr,wstr,ptr,i32) partial
GetTimeFormatA i32(u32,u32,ptr,str,ptr,i32) partial
GetTimeFormatEx i32(wstr,u32,ptr,wstr,ptr,i32) partial

module k_text sysinfoapi
GetSystemTime void(ptr) implemented
GetLocalTime void(ptr) implemented
SetSystemTime bool(ptr) implemented
SetLocalTime bool(ptr) implemented
GetSystemTimeAsFileTime void(ptr) implemented
GetSystemTimePreciseAsFileTime void(ptr) implemented
GetTickCount u32() implemented
GetTickCount64 u64() implemented
GetSystemTimeAdjustment bool(ptr,ptr,ptr) implemented

module k_text timezoneapi
SystemTimeToFileTime bool(ptr,ptr) implemented
FileTimeToSystemTime bool(ptr,ptr) implemented
GetTimeZoneInformation u32(ptr) partial
GetDynamicTimeZoneInformation u32(ptr) partial
SystemTimeToTzSpecificLocalTime bool(ptr,ptr,ptr) partial
TzSpecificLocalTimeToSystemTime bool(ptr,ptr,ptr) partial

module k_text fileapi
FileTimeToLocalFileTime bool(ptr,ptr) implemented
LocalFileTimeToFileTime bool(ptr,ptr) implemented
CompareFileTime i32(ptr,ptr) implemented

module k_text profileapi
QueryPerformanceCounter bool(ptr) implemented
QueryPerformanceFrequency bool(ptr) implemented

module k_text realtimeapiset
QueryInterruptTime void(ptr) implemented
QueryUnbiasedInterruptTime bool(ptr) implemented

module k_reg winreg
RegOpenKeyExW i32(handle,wstr,u32,u32,ptr) implemented
RegOpenKeyExA i32(handle,str,u32,u32,ptr) implemented
RegOpenCurrentUser i32(u32,ptr) implemented
RegCreateKeyExW i32(handle,wstr,u32,wstr,u32,u32,ptr,ptr,ptr) partial
RegCreateKeyExA i32(handle,str,u32,str,u32,u32,ptr,ptr,ptr) partial
RegCloseKey i32(handle) implemented
RegFlushKey i32(handle) implemented
RegSetValueExW i32(handle,wstr,u32,u32,ptr,u32) implemented
RegSetValueExA i32(handle,str,u32,u32,ptr,u32) implemented
RegSetKeyValueW i32(handle,wstr,wstr,u32,ptr,u32) implemented
RegQueryValueExW i32(handle,wstr,ptr,ptr,ptr,ptr) implemented
RegQueryValueExA i32(handle,str,ptr,ptr,ptr,ptr) implemented
RegGetValueW i32(handle,wstr,wstr,u32,ptr,ptr,ptr) implemented
RegGetValueA i32(handle,str,str,u32,ptr,ptr,ptr) implemented
RegDeleteValueW i32(handle,wstr) implemented
RegDeleteValueA i32(handle,str) implemented
RegDeleteKeyExW i32(handle,wstr,u32,u32) implemented
RegDeleteKeyExA i32(handle,str,u32,u32) implemented
RegDeleteTreeW i32(handle,wstr) implemented
RegDeleteTreeA i32(handle,str) implemented
RegEnumKeyExW i32(handle,u32,ptr,ptr,ptr,ptr,ptr,ptr) implemented
RegEnumKeyExA i32(handle,u32,ptr,ptr,ptr,ptr,ptr,ptr) implemented
RegEnumValueW i32(handle,u32,ptr,ptr,ptr,ptr,ptr,ptr) implemented
RegEnumValueA i32(handle,u32,ptr,ptr,ptr,ptr,ptr,ptr) implemented
RegQueryInfoKeyW i32(handle,ptr,ptr,ptr,ptr,ptr,ptr,ptr,ptr,ptr,ptr,ptr) partial
RegQueryInfoKeyA i32(handle,ptr,ptr,ptr,ptr,ptr,ptr,ptr,ptr,ptr,ptr,ptr) partial

module k_reg winver
GetFileVersionInfoSizeW u32(wstr,ptr) implemented
GetFileVersionInfoSizeA u32(str,ptr) implemented
GetFileVersionInfoSizeExW u32(u32,wstr,ptr) partial
GetFileVersionInfoW bool(wstr,u32,u32,ptr) implemented
GetFileVersionInfoA bool(str,u32,u32,ptr) implemented
GetFileVersionInfoExW bool(u32,wstr,u32,u32,ptr) partial
VerQueryValueW bool(ptr,wstr,ptr,ptr) implemented
VerQueryValueA bool(ptr,str,ptr,ptr) partial

# What kernelbase leads on to ntdll.
HeapAlloc = ntdll.RtlAllocateHeap
HeapFree = ntdll.RtlFreeHeap
HeapReAlloc = ntdll.RtlReAllocateHeap
HeapSize = ntdll.RtlSizeHeap
EnterCriticalSection = ntdll.RtlEnterCriticalSection
LeaveCriticalSection = ntdll.RtlLeaveCriticalSection
TryEnterCriticalSection = ntdll.RtlTryEnterCriticalSection
DeleteCriticalSection = ntdll.RtlDeleteCriticalSection
SetCriticalSectionSpinCount = ntdll.RtlSetCriticalSectionSpinCount
InitializeSRWLock = ntdll.RtlInitializeSRWLock
AcquireSRWLockExclusive = ntdll.RtlAcquireSRWLockExclusive
AcquireSRWLockShared = ntdll.RtlAcquireSRWLockShared
ReleaseSRWLockExclusive = ntdll.RtlReleaseSRWLockExclusive
ReleaseSRWLockShared = ntdll.RtlReleaseSRWLockShared
TryAcquireSRWLockExclusive = ntdll.RtlTryAcquireSRWLockExclusive
TryAcquireSRWLockShared = ntdll.RtlTryAcquireSRWLockShared
InitializeConditionVariable = ntdll.RtlInitializeConditionVariable
WakeConditionVariable = ntdll.RtlWakeConditionVariable
WakeAllConditionVariable = ntdll.RtlWakeAllConditionVariable
InitOnceInitialize = ntdll.RtlRunOnceInitialize
InitializeSListHead = ntdll.RtlInitializeSListHead
InterlockedPushEntrySList = ntdll.RtlInterlockedPushEntrySList
InterlockedPopEntrySList = ntdll.RtlInterlockedPopEntrySList
InterlockedFlushSList = ntdll.RtlInterlockedFlushSList
QueryDepthSList = ntdll.RtlQueryDepthSList
EncodePointer = ntdll.RtlEncodePointer
DecodePointer = ntdll.RtlDecodePointer
EncodeSystemPointer = ntdll.RtlEncodePointer
DecodeSystemPointer = ntdll.RtlDecodePointer
AddVectoredExceptionHandler = ntdll.RtlAddVectoredExceptionHandler
RemoveVectoredExceptionHandler = ntdll.RtlRemoveVectoredExceptionHandler
RtlCaptureContext = ntdll.RtlCaptureContext
RtlLookupFunctionEntry = ntdll.RtlLookupFunctionEntry
RtlVirtualUnwind = ntdll.RtlVirtualUnwind
RtlUnwindEx = ntdll.RtlUnwindEx
RtlUnwind = ntdll.RtlUnwind
RtlPcToFileHeader = ntdll.RtlPcToFileHeader
RtlRaiseException = ntdll.RtlRaiseException
RtlRestoreContext = ntdll.RtlRestoreContext
RtlCaptureStackBackTrace = ntdll.RtlCaptureStackBackTrace
CaptureStackBackTrace = ntdll.RtlCaptureStackBackTrace
RtlAddFunctionTable = ntdll.RtlAddFunctionTable
RtlDeleteFunctionTable = ntdll.RtlDeleteFunctionTable
RtlCompareMemory = ntdll.RtlCompareMemory
DebugBreak = ntdll.DbgBreakPoint

module k_base securitybaseapi
GetLargePageMinimum u64() implemented memoryapi

module k_files fileapi
GetLogicalDriveStringsW u32(u32,ptr) implemented
GetLogicalDriveStringsA u32(u32,ptr) implemented
SetFileApisToOEM void() partial
SetFileApisToANSI void() implemented
AreFileApisANSI bool() partial
MoveFileWithProgressW bool(wstr,wstr,ptr,ptr,u32) partial winbase
MoveFileTransactedW bool(wstr,wstr,ptr,ptr,u32,handle) partial winbase
DeleteFileTransactedW bool(wstr,handle) partial winbase
FindFirstStreamW handle(wstr,u32,ptr,u32) implemented
FindNextStreamW bool(handle,ptr) implemented

module k_files ioapiset
DeviceIoControl bool(handle,u32,ptr,u32,ptr,u32,ptr,ptr) partial

module k_text winbase
FileTimeToDosDateTime bool(ptr,ptr,ptr) implemented
DosDateTimeToFileTime bool(u16,u16,ptr) implemented

module k_base synchapi
OpenSemaphoreW handle(u32,bool,wstr) implemented
OpenSemaphoreA handle(u32,bool,str) implemented winbase

# What programs ask for that Mast doesn't do yet, each failing as Windows does when it can't.
module k_base jobapi2
module k_base appmodel
GetCurrentPackageId i32(ptr,ptr) implemented
module k_base processtopologyapi
module k_base sysinfoapi
module peers tlhelp32
CreateToolhelp32Snapshot handle(u32,u32) implemented
Process32FirstW bool(handle,ptr) implemented
Process32NextW bool(handle,ptr) implemented
Process32First bool(handle,ptr) implemented
Process32Next bool(handle,ptr) implemented
Thread32First bool(handle,ptr) implemented
Thread32Next bool(handle,ptr) implemented
Module32FirstW bool(handle,ptr) implemented
Module32NextW bool(handle,ptr) implemented
Module32First bool(handle,ptr) implemented
Module32Next bool(handle,ptr) implemented
module peers psapi
K32EnumProcesses bool(ptr,u32,ptr) implemented
module peers winbase
QueryFullProcessImageNameW bool(handle,u32,ptr,ptr) implemented
QueryFullProcessImageNameA bool(handle,u32,ptr,ptr) implemented
module k_base psapi
module k_files winbase
CreateSymbolicLinkW u8(wstr,wstr,u32) stub 0 1314
module k_files fileapi

module thread_api processthreadsapi
GetThreadContext bool(handle,ptr) implemented
SetThreadContext bool(handle,ptr) implemented
SetThreadDescription i32(handle,wstr) implemented
GetThreadDescription i32(handle,ptr) implemented
GetThreadTimes bool(handle,ptr,ptr,ptr,ptr) implemented
GetCurrentThreadStackLimits void(ptr,ptr) implemented
SetThreadStackGuarantee bool(ptr) implemented
SetThreadIdealProcessor u32(handle,u32) implemented
SetThreadPriorityBoost bool(handle,bool) implemented
GetThreadPriorityBoost bool(handle,ptr) implemented
GetThreadIOPendingFlag bool(handle,ptr) implemented
GetProcessIdOfThread u32(handle) implemented

module thread_api synchapi
SignalObjectAndWait u32(handle,handle,u32,bool) implemented

module timer synchapi
CreateWaitableTimerW handle(ptr,bool,wstr) partial
CreateWaitableTimerA handle(ptr,bool,str) partial
CreateWaitableTimerExW handle(ptr,wstr,u32,u32) partial
CreateWaitableTimerExA handle(ptr,str,u32,u32) partial
OpenWaitableTimerW handle(u32,bool,wstr) implemented
OpenWaitableTimerA handle(u32,bool,str) implemented
SetWaitableTimer bool(handle,ptr,i32,ptr,ptr,bool) partial
SetWaitableTimerEx bool(handle,ptr,i32,ptr,ptr,ptr,u32) implemented
CancelWaitableTimer bool(handle) implemented

module port ioapiset
CreateIoCompletionPort handle(handle,handle,u64,u32) partial
GetQueuedCompletionStatus bool(handle,ptr,ptr,ptr,u32) implemented
GetQueuedCompletionStatusEx bool(handle,ptr,u32,ptr,u32,bool) implemented
PostQueuedCompletionStatus bool(handle,u32,u64,ptr) implemented

module port winbase
SetFileCompletionNotificationModes bool(handle,u8) implemented

module pool threadpoolapiset
CreateThreadpool ptr(ptr) implemented
CloseThreadpool void(ptr) implemented
SetThreadpoolThreadMaximum void(ptr,u32) implemented
SetThreadpoolThreadMinimum bool(ptr,u32) implemented
CreateThreadpoolWork ptr(ptr,ptr,ptr) implemented
SubmitThreadpoolWork void(ptr) implemented
WaitForThreadpoolWorkCallbacks void(ptr,bool) implemented
CloseThreadpoolWork void(ptr) implemented
TrySubmitThreadpoolCallback bool(ptr,ptr,ptr) implemented
CreateThreadpoolTimer ptr(ptr,ptr,ptr) implemented
SetThreadpoolTimer void(ptr,ptr,u32,u32) partial
SetThreadpoolTimerEx bool(ptr,ptr,u32,u32) partial
IsThreadpoolTimerSet bool(ptr) implemented
WaitForThreadpoolTimerCallbacks void(ptr,bool) implemented
CloseThreadpoolTimer void(ptr) implemented
CreateThreadpoolWait ptr(ptr,ptr,ptr) implemented
SetThreadpoolWait void(ptr,handle,ptr) implemented
SetThreadpoolWaitEx bool(ptr,handle,ptr,ptr) implemented
WaitForThreadpoolWaitCallbacks void(ptr,bool) implemented
CloseThreadpoolWait void(ptr) implemented
CreateThreadpoolCleanupGroup ptr() implemented
CloseThreadpoolCleanupGroupMembers void(ptr,bool,ptr) implemented
CloseThreadpoolCleanupGroup void(ptr) implemented
SetEventWhenCallbackReturns void(ptr,handle) implemented
ReleaseSemaphoreWhenCallbackReturns void(ptr,handle,u32) implemented
ReleaseMutexWhenCallbackReturns void(ptr,handle) implemented
LeaveCriticalSectionWhenCallbackReturns void(ptr,ptr) implemented
FreeLibraryWhenCallbackReturns void(ptr,ptr) implemented
CallbackMayRunLong bool(ptr) implemented
DisassociateCurrentThreadFromCallback void(ptr) implemented

module pool threadpoollegacyapiset
QueueUserWorkItem bool(ptr,ptr,u32) implemented
CreateTimerQueue handle() implemented
CreateTimerQueueTimer bool(ptr,handle,ptr,ptr,u32,u32,u32) implemented
ChangeTimerQueueTimer bool(handle,handle,u32,u32) implemented
DeleteTimerQueueTimer bool(handle,handle,handle) implemented
DeleteTimerQueueEx bool(handle,handle) partial

module pool winbase
RegisterWaitForSingleObject bool(ptr,handle,ptr,ptr,u32,u32) implemented
UnregisterWait bool(ptr) implemented
UnregisterWaitEx bool(ptr,handle) implemented
DeleteTimerQueue bool(handle) implemented

module fiber winbase
ConvertThreadToFiber ptr(ptr) implemented
ConvertThreadToFiberEx ptr(ptr,u32) implemented
ConvertFiberToThread bool() implemented
CreateFiber ptr(u64,ptr,ptr) implemented
CreateFiberEx ptr(u64,u64,u32,ptr,ptr) implemented
SwitchToFiber void(ptr) implemented
DeleteFiber void(ptr) implemented

module fiber fibersapi
IsThreadAFiber bool() implemented

module child processthreadsapi
CreateProcessW bool(wstr,wstr,ptr,ptr,bool,u32,ptr,wstr,ptr,ptr) partial
CreateProcessA bool(str,str,ptr,ptr,bool,u32,ptr,str,ptr,ptr) partial
CreateProcessAsUserW bool(handle,wstr,wstr,ptr,ptr,bool,u32,ptr,wstr,ptr,ptr) partial
InitializeProcThreadAttributeList bool(ptr,u32,u32,ptr) implemented
UpdateProcThreadAttribute bool(ptr,u32,u64,ptr,u64,ptr,ptr) partial
DeleteProcThreadAttributeList void(ptr) implemented

module child handleapi
GetHandleInformation bool(handle,ptr) implemented
SetHandleInformation bool(handle,u32,u32) implemented

module child namedpipeapi
CreatePipe bool(ptr,ptr,ptr,u32) implemented

module named_pipe namedpipeapi
PeekNamedPipe bool(handle,ptr,u32,ptr,ptr,ptr) implemented
CreateNamedPipeW handle(ptr,u32,u32,u32,u32,u32,u32,ptr) implemented
ConnectNamedPipe bool(handle,ptr) implemented
DisconnectNamedPipe bool(handle) implemented
WaitNamedPipeW bool(ptr,u32) implemented
GetNamedPipeInfo bool(handle,ptr,ptr,ptr,ptr) implemented
GetNamedPipeHandleStateW bool(handle,ptr,ptr,ptr,ptr,ptr,u32) implemented
SetNamedPipeHandleState bool(handle,ptr,ptr,ptr) implemented
TransactNamedPipe bool(handle,ptr,u32,ptr,u32,ptr,ptr) implemented
CallNamedPipeW bool(ptr,ptr,u32,ptr,u32,ptr,u32) implemented
ImpersonateNamedPipeClient bool(handle) implemented
GetNamedPipeClientProcessId bool(handle,ptr) implemented winbase
GetNamedPipeServerProcessId bool(handle,ptr) implemented winbase
GetNamedPipeClientSessionId bool(handle,ptr) implemented winbase
GetNamedPipeServerSessionId bool(handle,ptr) implemented winbase

module named_pipe winbase
CreateNamedPipeA handle(ptr,u32,u32,u32,u32,u32,u32,ptr) implemented
WaitNamedPipeA bool(ptr,u32) implemented
GetNamedPipeHandleStateA bool(handle,ptr,ptr,ptr,ptr,ptr,u32) implemented
CallNamedPipeA bool(ptr,ptr,u32,ptr,u32,ptr,u32) implemented

module system sysinfoapi
GetLogicalProcessorInformation bool(ptr,ptr) implemented
GetLogicalProcessorInformationEx bool(u32,ptr,ptr) implemented
module system winbase
GetProcessIoCounters bool(handle,ptr) implemented
module system processthreadsapi
GetProcessGroupAffinity bool(handle,ptr,ptr) implemented
GetThreadGroupAffinity bool(handle,ptr) implemented
SetThreadGroupAffinity bool(handle,ptr,ptr) partial
QueryThreadCycleTime bool(handle,ptr) implemented realtimeapiset
GetThreadIdealProcessorEx bool(handle,ptr) implemented
SetThreadIdealProcessorEx bool(handle,ptr,ptr) partial
CreateRemoteThreadEx handle(handle,ptr,u64,ptr,ptr,u32,ptr,ptr) partial
module system winbase
GetActiveProcessorGroupCount u16() implemented
GetMaximumProcessorGroupCount u16() implemented
GetMaximumProcessorCount u32(u16) implemented
GetNumaNodeProcessorMask bool(u8,ptr) implemented
GetNumaProcessorNode bool(u8,ptr) implemented
module system winbase
CreateUmsCompletionList bool(ptr) implemented
CreateUmsThreadContext bool(ptr) implemented
DeleteUmsCompletionList bool(ptr) implemented
DeleteUmsThreadContext bool(ptr) implemented
DequeueUmsCompletionListItems bool(ptr,u32,ptr) implemented
EnterUmsSchedulingMode bool(ptr) implemented
ExecuteUmsThread bool(ptr) implemented
GetCurrentUmsThread ptr() implemented
GetNextUmsListItem ptr(ptr) implemented
GetUmsCompletionListEvent bool(ptr,ptr) implemented
QueryUmsThreadInformation bool(ptr,u32,ptr,u32,ptr) implemented
SetUmsThreadInformation bool(ptr,u32,ptr,u32) implemented
UmsThreadYield bool(ptr) implemented
GetUmsSystemThreadInformation bool(handle,ptr) implemented
module system systemtopologyapi
GetNumaNodeProcessorMaskEx bool(u16,ptr) implemented
GetNumaProcessorNodeEx bool(ptr,ptr) implemented
module system psapi
K32GetProcessMemoryInfo bool(handle,ptr,u32) implemented
K32EnumProcessModules bool(handle,ptr,u32,ptr) implemented
K32EnumProcessModulesEx bool(handle,ptr,u32,ptr,u32) implemented
K32GetModuleBaseNameW u32(handle,handle,ptr,u32) implemented
K32GetModuleBaseNameA u32(handle,handle,ptr,u32) implemented
K32GetModuleFileNameExW u32(handle,handle,ptr,u32) implemented
K32GetModuleFileNameExA u32(handle,handle,ptr,u32) implemented
K32GetModuleInformation bool(handle,handle,ptr,u32) implemented
module system libloaderapi
AddDllDirectory ptr(wstr) implemented
RemoveDllDirectory bool(ptr) implemented
SetDefaultDllDirectories bool(u32) partial
FreeLibraryAndExitThread void(handle,u32) implemented
FindResourceA ptr(handle,str,str) implemented winbase
module system winbase
SetDllDirectoryW bool(wstr) implemented
SetDllDirectoryA bool(str) implemented
GetDllDirectoryW u32(u32,ptr) implemented
NeedCurrentDirectoryForExePathW bool(wstr) implemented processenv
NeedCurrentDirectoryForExePathA bool(str) implemented processenv
module system fileapi
ReOpenFile handle(handle,u32,u32,u32) partial winbase
FindFirstVolumeW handle(ptr,u32) implemented
FindNextVolumeW bool(handle,ptr,u32) implemented
FindVolumeClose bool(handle) implemented
GetVolumePathNamesForVolumeNameW bool(wstr,ptr,u32,ptr) implemented
GetVolumeNameForVolumeMountPointW bool(wstr,ptr,u32) implemented
GetVolumePathNameW bool(wstr,ptr,u32) implemented
module system ioapiset
CancelSynchronousIo bool(handle) partial
module system winnls
GetNumberFormatEx i32(wstr,u32,wstr,ptr,ptr,i32) implemented
GetNumberFormatW i32(u32,u32,wstr,ptr,ptr,i32) implemented
GetCurrencyFormatEx i32(wstr,u32,wstr,ptr,ptr,i32) implemented
GetCurrencyFormatW i32(u32,u32,wstr,ptr,ptr,i32) implemented
EnumSystemLocalesW bool(ptr,u32) implemented
EnumSystemLocalesEx bool(ptr,u32,u64,ptr) implemented
ResolveLocaleName i32(wstr,ptr,i32) implemented
GetUserGeoID u32(u32) implemented
GetGeoInfoW i32(u32,u32,ptr,i32,u16) implemented
module system consoleapi
GetConsoleCursorInfo bool(handle,ptr) implemented
SetConsoleCursorInfo bool(handle,ptr) implemented
ReadConsoleInputW bool(handle,ptr,u32,ptr) implemented
ReadConsoleInputA bool(handle,ptr,u32,ptr) implemented
PeekConsoleInputW bool(handle,ptr,u32,ptr) implemented
PeekConsoleInputA bool(handle,ptr,u32,ptr) implemented
GetNumberOfConsoleInputEvents bool(handle,ptr) implemented
WriteConsoleInputW bool(handle,ptr,u32,ptr) implemented
WriteConsoleInputA bool(handle,ptr,u32,ptr) implemented
SetConsoleCtrlHandler bool(ptr,bool) implemented
GenerateConsoleCtrlEvent bool(u32,u32) implemented
CtrlRoutine u32(ptr) implemented
FillConsoleOutputCharacterW bool(handle,u16,u32,u32,ptr) implemented
FillConsoleOutputCharacterA bool(handle,u8,u32,u32,ptr) implemented
FillConsoleOutputAttribute bool(handle,u16,u32,u32,ptr) partial
module job jobapi2
CreateJobObjectW handle(ptr,wstr) implemented
CreateJobObjectA handle(ptr,str) implemented winbase
OpenJobObjectW handle(u32,bool,wstr) implemented
OpenJobObjectA handle(u32,bool,str) implemented winbase
AssignProcessToJobObject bool(handle,handle) implemented
TerminateJobObject bool(handle,u32) implemented
SetInformationJobObject bool(handle,u32,ptr,u32) partial
QueryInformationJobObject bool(handle,u32,ptr,u32,ptr) partial
IsProcessInJob bool(handle,handle,ptr) implemented jobapi

module security securitybaseapi
GetFileSecurityW bool(wstr,u32,ptr,u32,ptr) implemented
SetFileSecurityW bool(wstr,u32,ptr) partial

module k_files winbase
# Containers have no serial ports, so every handle is refused as one that isn't of a communications device.
GetCommState bool(handle,ptr) implemented
SetCommState bool(handle,ptr) implemented
GetCommTimeouts bool(handle,ptr) implemented
SetCommTimeouts bool(handle,ptr) implemented
SetupComm bool(handle,u32,u32) implemented
PurgeComm bool(handle,u32) implemented
ClearCommError bool(handle,ptr,ptr) implemented
EscapeCommFunction bool(handle,u32) implemented
GetCommModemStatus bool(handle,ptr) implemented
SetCommMask bool(handle,u32) implemented
WaitCommEvent bool(handle,ptr,ptr) implemented
BuildCommDCBW bool(wstr,ptr) partial
BuildCommDCBA bool(str,ptr) partial

module k_base winbase
MulDiv i32(i32,i32,i32) implemented

module profile winbase
GetPrivateProfileStringW u32(wstr,wstr,wstr,ptr,u32,wstr) implemented
GetPrivateProfileStringA u32(str,str,str,ptr,u32,str) implemented
GetProfileStringW u32(wstr,wstr,wstr,ptr,u32) implemented
GetProfileStringA u32(str,str,str,ptr,u32) implemented
GetPrivateProfileIntW u32(wstr,wstr,i32,wstr) implemented
GetPrivateProfileIntA u32(str,str,i32,str) implemented
GetProfileIntW u32(wstr,wstr,i32) implemented
GetProfileIntA u32(str,str,i32) implemented
WritePrivateProfileStringW bool(wstr,wstr,wstr,wstr) implemented
WritePrivateProfileStringA bool(str,str,str,str) implemented
WriteProfileStringW bool(wstr,wstr,wstr) implemented
WriteProfileStringA bool(str,str,str) implemented
GetPrivateProfileSectionW u32(wstr,ptr,u32,wstr) implemented
GetPrivateProfileSectionA u32(str,ptr,u32,str) implemented
GetProfileSectionW u32(wstr,ptr,u32) implemented
WritePrivateProfileSectionW bool(wstr,ptr,wstr) implemented
WritePrivateProfileSectionA bool(str,ptr,str) implemented
GetPrivateProfileSectionNamesW u32(ptr,u32,wstr) implemented
GetPrivateProfileSectionNamesA u32(ptr,u32,str) implemented
GetPrivateProfileStructW bool(wstr,wstr,ptr,u32,wstr) implemented
WritePrivateProfileStructW bool(wstr,wstr,ptr,u32,wstr) implemented

module k_base sysinfoapi
GetProductInfo bool(u32,u32,u32,u32,ptr) implemented
module k_base winbase
RegisterApplicationRestart i32(wstr,u32) partial
UnregisterApplicationRestart i32() partial
GetApplicationRestartSettings i32(handle,ptr,ptr,ptr) partial
GlobalMemoryStatus void(ptr) implemented
Beep bool(u32,u32) partial
module k_files winbase
CopyFileExW bool(wstr,wstr,ptr,ptr,ptr,u32) partial
CopyFileExA bool(str,str,ptr,ptr,ptr,u32) partial
ReplaceFileW bool(wstr,wstr,wstr,u32,ptr,ptr) partial
ReplaceFileA bool(str,str,str,u32,ptr,ptr) partial
SetCommBreak bool(handle) implemented
ClearCommBreak bool(handle) implemented
module k_text winnls
LCMapStringA i32(u32,u32,ptr,i32,ptr,i32) partial
GetStringTypeExA bool(u32,u32,ptr,i32,ptr) partial
GetStringTypeA bool(u32,u32,ptr,i32,ptr) partial

module k_power winbase
GetSystemPowerStatus bool(ptr) partial
SetThreadExecutionState u32(u32) implemented
PowerCreateRequest handle(ptr) partial
PowerSetRequest bool(handle,u32) implemented
PowerClearRequest bool(handle,u32) implemented
SetSystemPowerState bool(bool,bool) partial
GetSystemTimes bool(ptr,ptr,ptr) implemented processthreadsapi
K32GetPerformanceInfo bool(ptr,u32) partial https://learn.microsoft.com/en-us/windows/win32/api/psapi/nf-psapi-getperformanceinfo
GetProcessHandleCount bool(handle,ptr) implemented processthreadsapi
GetPhysicallyInstalledSystemMemory bool(ptr) implemented sysinfoapi
CreateMemoryResourceNotification handle(u32) partial memoryapi
QueryMemoryResourceNotification bool(handle,ptr) implemented memoryapi

module k_memory memoryapi
IsBadReadPtr bool(ptr,u64) implemented winbase
IsBadWritePtr bool(ptr,u64) implemented winbase
IsBadCodePtr bool(ptr) implemented winbase
IsBadStringPtrA bool(ptr,u64) implemented winbase
IsBadStringPtrW bool(ptr,u64) implemented winbase
GetProcessWorkingSetSizeEx bool(handle,ptr,ptr,ptr) implemented
SetProcessWorkingSetSizeEx bool(handle,u64,u64,u32) partial
GetProcessWorkingSetSize bool(handle,ptr,ptr) implemented winbase
SetProcessWorkingSetSize bool(handle,u64,u64) partial winbase
K32EmptyWorkingSet bool(handle) partial https://learn.microsoft.com/en-us/windows/win32/api/psapi/nf-psapi-emptyworkingset
K32QueryWorkingSet bool(handle,ptr,u32) partial https://learn.microsoft.com/en-us/windows/win32/api/psapi/nf-psapi-queryworkingset
K32QueryWorkingSetEx bool(handle,ptr,u32) partial https://learn.microsoft.com/en-us/windows/win32/api/psapi/nf-psapi-queryworkingsetex
K32GetMappedFileNameW u32(handle,ptr,ptr,u32) implemented https://learn.microsoft.com/en-us/windows/win32/api/psapi/nf-psapi-getmappedfilenamew
K32GetMappedFileNameA u32(handle,ptr,ptr,u32) implemented https://learn.microsoft.com/en-us/windows/win32/api/psapi/nf-psapi-getmappedfilenamea
K32EnumPageFilesW bool(ptr,ptr) partial https://learn.microsoft.com/en-us/windows/win32/api/psapi/nf-psapi-enumpagefilesw
K32EnumPageFilesA bool(ptr,ptr) partial https://learn.microsoft.com/en-us/windows/win32/api/psapi/nf-psapi-enumpagefilesa
GetWriteWatch u32(u32,ptr,u64,ptr,ptr,ptr) partial
ResetWriteWatch u32(ptr,u64) implemented
DiscardVirtualMemory u32(ptr,u64) implemented
OfferVirtualMemory u32(ptr,u64,u32) partial
ReclaimVirtualMemory u32(ptr,u64) partial
PrefetchVirtualMemory bool(handle,u64,ptr,u32) partial
VirtualAllocExNuma ptr(handle,ptr,u64,u32,u32,u32) implemented
GlobalHandle ptr(ptr) implemented winbase
LocalHandle ptr(ptr) implemented winbase
ReadFileScatter bool(handle,ptr,u32,ptr,ptr) implemented fileapi
WriteFileGather bool(handle,ptr,u32,ptr,ptr) implemented fileapi

module k_volumes fileapi
QueryDosDeviceW u32(wstr,ptr,u32) implemented
QueryDosDeviceA u32(str,ptr,u32) implemented
DefineDosDeviceW bool(u32,wstr,wstr) partial
DefineDosDeviceA bool(u32,str,str) partial
DeleteVolumeMountPointW bool(wstr) partial
DeleteVolumeMountPointA bool(str) partial winbase
SetVolumeMountPointW bool(wstr,wstr) partial winbase
SetVolumeLabelW bool(wstr,wstr) partial winbase
SetVolumeLabelA bool(str,str) partial winbase
GetVolumeNameForVolumeMountPointA bool(str,ptr,u32) implemented winbase
GetVolumePathNameA bool(str,ptr,u32) implemented fileapi
GetVolumeInformationByHandleW bool(handle,ptr,u32,ptr,ptr,ptr,ptr,u32) implemented
GetFinalPathNameByHandleA u32(handle,ptr,u32,u32) implemented
GetSystemWindowsDirectoryW u32(ptr,u32) implemented sysinfoapi
GetSystemWindowsDirectoryA u32(ptr,u32) implemented sysinfoapi
GetComputerNameExA bool(u32,ptr,ptr) implemented sysinfoapi
GetBinaryTypeW bool(wstr,ptr) implemented winbase
GetBinaryTypeA bool(str,ptr) implemented winbase
CreateDirectoryExW bool(wstr,wstr,ptr) partial winbase
CopyFile2 u32(wstr,wstr,ptr) partial winbase
OpenFile i32(str,ptr,u32) partial winbase
OpenFileById handle(handle,ptr,u32,u32,ptr,u32) partial winbase
GetCommMask bool(handle,ptr) partial winbase
K32GetProcessImageFileNameW u32(handle,ptr,u32) implemented https://learn.microsoft.com/en-us/windows/win32/api/psapi/nf-psapi-getprocessimagefilenamew
K32GetProcessImageFileNameA u32(handle,ptr,u32) implemented https://learn.microsoft.com/en-us/windows/win32/api/psapi/nf-psapi-getprocessimagefilenamea

module k_atoms winbase
AddAtomW u16(wstr) implemented
AddAtomA u16(str) implemented
FindAtomW u16(wstr) implemented
FindAtomA u16(str) implemented
DeleteAtom u16(u16) implemented
InitAtomTable bool(u32) implemented
GetAtomNameW u32(u16,ptr,i32) implemented
GetAtomNameA u32(u16,ptr,i32) implemented
GlobalAddAtomW u16(wstr) implemented
GlobalAddAtomA u16(str) implemented
GlobalAddAtomExW u16(wstr,u32) implemented
GlobalAddAtomExA u16(str,u32) implemented
GlobalFindAtomW u16(wstr) implemented
GlobalFindAtomA u16(str) implemented
GlobalDeleteAtom u16(u16) implemented
GlobalGetAtomNameW u32(u16,ptr,i32) implemented
GlobalGetAtomNameA u32(u16,ptr,i32) implemented

module k_process processthreadsapi
ProcessIdToSessionId bool(u32,ptr) implemented
WTSGetActiveConsoleSessionId u32() implemented winbase
SetHandleCount u32(u32) implemented winbase
SetProcessShutdownParameters bool(u32,u32) partial
GetProcessShutdownParameters bool(ptr,ptr) implemented
GetThreadErrorMode u32() implemented errhandlingapi
SetProcessPriorityBoost bool(handle,bool) partial
GetProcessPriorityBoost bool(handle,ptr) implemented
QueryProcessCycleTime bool(handle,ptr) partial realtimeapiset
IsWow64Process2 bool(handle,ptr,ptr) implemented wow64apiset
IsWow64GuestMachineSupported u32(u16,ptr) implemented wow64apiset
Wow64DisableWow64FsRedirection bool(ptr) implemented wow64apiset
Wow64RevertWow64FsRedirection bool(ptr) implemented wow64apiset
Wow64EnableWow64FsRedirection u8(u8) implemented winbase
GetSystemWow64DirectoryW u32(ptr,u32) implemented wow64apiset
GetSystemWow64DirectoryA u32(ptr,u32) implemented wow64apiset
Wow64GetThreadContext bool(handle,ptr) partial wow64apiset
Wow64SetThreadContext bool(handle,ptr) partial wow64apiset
Wow64SuspendThread u32(handle) implemented wow64apiset
GetThreadSelectorEntry bool(handle,u32,ptr) partial winbase
Wow64GetThreadSelectorEntry bool(handle,u32,ptr) partial winbase
SetProcessInformation bool(handle,u32,ptr,u32) partial
GetProcessInformation bool(handle,u32,ptr,u32) partial
SetThreadInformation bool(handle,u32,ptr,u32) partial
GetThreadInformation bool(handle,u32,ptr,u32) partial
GetProcessMitigationPolicy bool(handle,u32,ptr,u64) implemented
SetProcessMitigationPolicy bool(u32,ptr,u64) partial
GetSystemCpuSetInformation bool(ptr,u32,ptr,handle,u32) implemented
SetProcessDefaultCpuSets bool(handle,ptr,u32) partial
GetProcessDefaultCpuSets bool(handle,ptr,u32,ptr) implemented
SetThreadSelectedCpuSets bool(handle,ptr,u32) partial
GetThreadSelectedCpuSets bool(handle,ptr,u32,ptr) implemented
GetUserPreferredUILanguages bool(u32,ptr,ptr,ptr) implemented winnls
GetSystemPreferredUILanguages bool(u32,ptr,ptr,ptr) implemented winnls
GetProcessPreferredUILanguages bool(u32,ptr,ptr,ptr) partial winnls
SetProcessPreferredUILanguages bool(u32,ptr,ptr) partial winnls
GetThreadPreferredUILanguages bool(u32,ptr,ptr,ptr) partial winnls
SetThreadPreferredUILanguages bool(u32,ptr,ptr) partial winnls
GetThreadUILanguage u16() implemented winnls
SetThreadUILanguage u16(u16) partial winnls
VerLanguageNameW u32(u32,ptr,u32) partial https://learn.microsoft.com/en-us/windows/win32/api/winver/nf-winver-verlanguagenamew
VerLanguageNameA u32(u32,ptr,u32) partial https://learn.microsoft.com/en-us/windows/win32/api/winver/nf-winver-verlanguagenamea
VerifyVersionInfoA bool(ptr,u32,u64) implemented winbase
GetTimeZoneInformationForYear bool(u16,ptr,ptr) implemented timezoneapi
GetCurrentPackageFullName i32(ptr,ptr) implemented appmodel
GetCurrentPackageFamilyName i32(ptr,ptr) implemented appmodel
GetCurrentPackagePath i32(ptr,ptr) implemented appmodel
GetCurrentPackageInfo i32(u32,ptr,ptr,ptr) implemented appmodel
GetPackageFullName i32(handle,ptr,ptr) implemented appmodel
GetPackageFamilyName i32(handle,ptr,ptr) implemented appmodel
GetApplicationUserModelId i32(handle,ptr,ptr) implemented appmodel
GetCurrentApplicationUserModelId i32(ptr,ptr) implemented appmodel
GetPackagePathByFullName i32(wstr,ptr,ptr) implemented appmodel
GetPackagesByPackageFamily i32(wstr,ptr,ptr,ptr,ptr) implemented appmodel
WerRegisterRuntimeExceptionModule u32(wstr,ptr) partial werapi
WerUnregisterRuntimeExceptionModule u32(wstr,ptr) partial werapi
WerRegisterFile u32(wstr,u32,u32) partial werapi
WerUnregisterFile u32(wstr) partial werapi
WerRegisterMemoryBlock u32(ptr,u32) partial werapi
WerUnregisterMemoryBlock u32(ptr) partial werapi
WerRegisterCustomMetadata u32(wstr,wstr) partial werapi
WerUnregisterCustomMetadata u32(wstr) partial werapi
WerRegisterAppLocalDump u32(wstr) partial werapi
WerUnregisterAppLocalDump u32() partial werapi
WerSetFlags u32(u32) partial werapi
WerGetFlags u32(handle,ptr) implemented werapi
WaitForDebugEvent bool(ptr,u32) partial debugapi
WaitForDebugEventEx bool(ptr,u32) partial debugapi
ContinueDebugEvent bool(u32,u32,u32) partial debugapi
DebugActiveProcess bool(u32) partial debugapi
DebugActiveProcessStop bool(u32) partial debugapi
DebugSetProcessKillOnExit bool(bool) partial winbase
DebugBreakProcess bool(handle) partial winbase
FatalExit void(i32) implemented winbase
FatalAppExitW void(u32,wstr) implemented errhandlingapi
FatalAppExitA void(u32,str) implemented errhandlingapi
RaiseFailFastException void(ptr,ptr,u32) implemented errhandlingapi
DelayLoadFailureHook ptr(str,str) partial https://learn.microsoft.com/en-us/windows/win32/devnotes/delayloadfailurehook
WinExec u32(str,u32) implemented winbase
GetFirmwareType bool(ptr) implemented winbase
GetSystemFirmwareTable u32(u32,u32,ptr,u32) partial sysinfoapi
EnumSystemFirmwareTables u32(u32,ptr,u32) partial sysinfoapi
GetFirmwareEnvironmentVariableW u32(wstr,wstr,ptr,u32) partial winbase
GetFirmwareEnvironmentVariableA u32(str,str,ptr,u32) partial winbase
EnumSystemLocalesA bool(ptr,u32) implemented winnls
GetGeoInfoA i32(i32,u32,ptr,i32,u16) partial winnls
GetCPInfoExA bool(u32,u32,ptr) implemented winnls
CreateSemaphoreExA handle(ptr,i32,i32,str,u32,u32) implemented winbase
GetEnabledXStateFeatures u64() implemented winbase
InitializeContext bool(ptr,u32,ptr,ptr) implemented winbase
InitializeContext2 bool(ptr,u32,ptr,ptr,u64) implemented winbase
LocateXStateFeature ptr(ptr,u32,ptr) implemented winbase
SetXStateFeaturesMask bool(ptr,u64) implemented winbase
GetXStateFeaturesMask bool(ptr,ptr) implemented winbase
CopyContext bool(ptr,u32,ptr) implemented winbase
QuirkIsEnabled bool(ptr) partial -
QueryUnbiasedInterruptTimePrecise void(ptr) implemented realtimeapiset
QueryInterruptTimePrecise void(ptr) implemented realtimeapiset
IsApiSetImplemented bool(str) implemented apiquery2

module k_normal winnls
NormalizeString i32(u32,ptr,i32,ptr,i32) implemented
IsNormalizedString bool(u32,ptr,i32) implemented
FoldStringW i32(u32,ptr,i32,ptr,i32) partial
IdnToAscii i32(u32,ptr,i32,ptr,i32) partial
IdnToUnicode i32(u32,ptr,i32,ptr,i32) partial
IdnToNameprepUnicode i32(u32,ptr,i32,ptr,i32) partial

module k_resources libloaderapi
EnumResourceTypesW bool(handle,ptr,ptr) implemented winbase
EnumResourceTypesA bool(handle,ptr,ptr) implemented winbase
EnumResourceTypesExW bool(handle,ptr,ptr,u32,u16) implemented
EnumResourceNamesW bool(handle,ptr,ptr,ptr) implemented
EnumResourceNamesA bool(handle,ptr,ptr,ptr) implemented winbase
EnumResourceNamesExW bool(handle,ptr,ptr,ptr,u32,u16) implemented
EnumResourceNamesExA bool(handle,ptr,ptr,ptr,u32,u16) implemented
EnumResourceLanguagesW bool(handle,ptr,ptr,ptr,ptr) implemented winbase
EnumResourceLanguagesA bool(handle,ptr,ptr,ptr,ptr) implemented winbase
EnumResourceLanguagesExW bool(handle,ptr,ptr,ptr,ptr,u32,u16) implemented
BeginUpdateResourceW handle(wstr,bool) implemented winbase
BeginUpdateResourceA handle(str,bool) implemented winbase
UpdateResourceW bool(handle,ptr,ptr,u16,ptr,u32) implemented winbase
UpdateResourceA bool(handle,ptr,ptr,u16,ptr,u32) implemented winbase
EndUpdateResourceW bool(handle,bool) implemented winbase
EndUpdateResourceA bool(handle,bool) implemented winbase

module k_actctx winbase
CreateActCtxW handle(ptr) partial
CreateActCtxA handle(ptr) partial
AddRefActCtx void(handle) implemented
ReleaseActCtx void(handle) implemented
ZombifyActCtx bool(handle) implemented
GetCurrentActCtx bool(ptr) implemented
ActivateActCtx bool(handle,ptr) implemented
DeactivateActCtx bool(u32,u64) implemented
FindActCtxSectionStringW bool(u32,ptr,u32,wstr,ptr) partial
FindActCtxSectionStringA bool(u32,ptr,u32,str,ptr) partial
FindActCtxSectionGuid bool(u32,ptr,u32,ptr,ptr) partial
QueryActCtxW bool(u32,handle,ptr,u32,ptr,u64,ptr) partial
QueryActCtxSettingsW bool(u32,handle,wstr,wstr,ptr,u64,ptr) partial

module k_screen https://learn.microsoft.com/en-us/windows/console/console-functions
AttachConsole bool(u32) partial
SetConsoleScreenBufferSize bool(handle,u32) partial
SetConsoleWindowInfo bool(handle,bool,ptr) partial
GetConsoleScreenBufferInfoEx bool(handle,ptr) partial
SetConsoleScreenBufferInfoEx bool(handle,ptr) partial
GetConsoleDisplayMode bool(ptr) implemented
SetConsoleDisplayMode bool(handle,u32,ptr) partial
GetLargestConsoleWindowSize u32(handle) partial
GetConsoleProcessList u32(ptr,u32) partial
WriteConsoleOutputCharacterW bool(handle,ptr,u32,u32,ptr) implemented
WriteConsoleOutputCharacterA bool(handle,ptr,u32,u32,ptr) implemented
ReadConsoleOutputCharacterW bool(handle,ptr,u32,u32,ptr) partial
ReadConsoleOutputCharacterA bool(handle,ptr,u32,u32,ptr) partial
ReadConsoleOutputAttribute bool(handle,ptr,u32,u32,ptr) partial
WriteConsoleOutputW bool(handle,ptr,u32,u32,ptr) partial
WriteConsoleOutputA bool(handle,ptr,u32,u32,ptr) partial
GetCurrentConsoleFontEx bool(handle,bool,ptr) partial
SetCurrentConsoleFontEx bool(handle,bool,ptr) partial
GetConsoleFontSize u32(handle,u32) partial

module pool threadpoolapiset
CreateThreadpoolIo ptr(handle,ptr,ptr,ptr) implemented
StartThreadpoolIo void(ptr) implemented
CancelThreadpoolIo void(ptr) implemented
WaitForThreadpoolIoCallbacks void(ptr,bool) implemented
CloseThreadpoolIo void(ptr) implemented

module k_path pathcch
PathCchCanonicalize u32(ptr,u64,wstr) implemented
PathCchCanonicalizeEx u32(ptr,u64,wstr,u32) implemented
PathCchCombine u32(ptr,u64,wstr,wstr) implemented
PathCchCombineEx u32(ptr,u64,wstr,wstr,u32) implemented
PathCchAppend u32(ptr,u64,wstr) implemented
PathCchAppendEx u32(ptr,u64,wstr,u32) implemented
PathAllocCanonicalize u32(wstr,u32,ptr) implemented
PathAllocCombine u32(wstr,wstr,u32,ptr) implemented
PathCchAddBackslash u32(ptr,u64) implemented
PathCchAddBackslashEx u32(ptr,u64,ptr,ptr) implemented
PathCchRemoveBackslash u32(ptr,u64) implemented
PathCchRemoveBackslashEx u32(ptr,u64,ptr,ptr) implemented
PathCchRemoveFileSpec u32(ptr,u64) implemented
PathCchStripToRoot u32(ptr,u64) implemented
PathCchStripPrefix u32(ptr,u64) implemented
PathCchSkipRoot u32(wstr,ptr) implemented
PathCchIsRoot bool(wstr) implemented
PathIsUNCEx bool(wstr,ptr) implemented
PathCchFindExtension u32(wstr,u64,ptr) implemented
PathCchRemoveExtension u32(ptr,u64) implemented
PathCchAddExtension u32(ptr,u64,wstr) implemented
PathCchRenameExtension u32(ptr,u64,wstr) implemented

module k_misc winbase
GetEnvironmentStrings ptr() implemented processenv
RtlInstallFunctionTableCallback u8(u64,u64,u32,ptr,ptr,wstr) partial https://learn.microsoft.com/en-us/windows/win32/api/winnt/nf-winnt-rtlinstallfunctiontablecallback

module k_misc winbase
RegNotifyChangeKeyValue = advapi32.RegNotifyChangeKeyValue
RegCreateKeyTransactedW = advapi32.RegCreateKeyTransactedW
OpenThreadToken = advapi32.OpenThreadToken

module k_misc synchapi
InitializeSynchronizationBarrier bool(ptr,i32,i32) implemented
EnterSynchronizationBarrier bool(ptr,u32) implemented
DeleteSynchronizationBarrier bool(ptr) implemented

module k_volumes winbase
FindFirstVolumeA handle(ptr,u32) implemented
FindNextVolumeA bool(handle,ptr,u32) implemented
GetVolumePathNamesForVolumeNameA bool(str,ptr,u32,ptr) implemented

module changes fileapi
FindFirstChangeNotificationW handle(wstr,bool,u32) implemented
FindFirstChangeNotificationA handle(str,bool,u32) implemented
FindNextChangeNotification bool(handle) implemented
FindCloseChangeNotification bool(handle) implemented
ReadDirectoryChangesW bool(handle,ptr,u32,bool,u32,ptr,ptr,ptr) partial

module k_misc appmodel
AppPolicyGetProcessTerminationMethod i32(handle,ptr) implemented
AppPolicyGetThreadInitializationType i32(handle,ptr) implemented

module token securitybaseapi
OpenProcessToken bool(handle,u32,ptr) partial processthreadsapi
AdjustTokenPrivileges bool(handle,bool,ptr,u32,ptr,ptr) implemented
LookupPrivilegeValueW bool(wstr,wstr,ptr) implemented winbase
LookupPrivilegeValueA bool(str,str,ptr) implemented winbase
