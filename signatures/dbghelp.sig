# dbghelp.dll: symbols from exports, stack walks with the unwind tables, and minidumps.
dll dbghelp.dll 0x182C00000

module dbghelp dbghelp
SymInitialize bool(handle,str,bool) implemented
SymInitializeW bool(handle,wstr,bool) implemented
SymCleanup bool(handle) implemented
SymRefreshModuleList bool(handle) implemented
SymGetOptions u32() implemented
SymSetOptions u32(u32) implemented
SymGetSearchPathW bool(handle,ptr,u32) implemented
SymGetSearchPath bool(handle,ptr,u32) implemented
SymSetSearchPathW bool(handle,wstr) implemented
SymSetSearchPath bool(handle,str) implemented
SymFromAddr bool(handle,u64,ptr,ptr) implemented
SymFromAddrW bool(handle,u64,ptr,ptr) implemented
SymGetSymFromAddr64 bool(handle,u64,ptr,ptr) implemented
SymFromName bool(handle,str,ptr) implemented
SymFromNameW bool(handle,wstr,ptr) implemented
SymGetLineFromAddr64 bool(handle,u64,ptr,ptr) implemented
SymGetLineFromAddrW64 bool(handle,u64,ptr,ptr) implemented
SymGetModuleBase64 u64(handle,u64) implemented
SymFunctionTableAccess64 ptr(handle,u64) implemented
SymLoadModuleExW u64(handle,handle,wstr,wstr,u64,u32,ptr,u32) implemented
SymLoadModuleEx u64(handle,handle,str,str,u64,u32,ptr,u32) implemented
SymLoadModule64 u64(handle,handle,str,str,u64,u32) implemented
SymLoadModule u32(handle,handle,str,str,u32,u32) implemented
SymGetSymFromAddr bool(handle,u32,ptr,ptr) implemented
SymUnloadModule64 bool(handle,u64) implemented
SymGetModuleInfoW64 bool(handle,u64,ptr) implemented
SymGetModuleInfo64 bool(handle,u64,ptr) implemented
EnumerateLoadedModulesW64 bool(handle,ptr,ptr) implemented
ImageNtHeader ptr(ptr) implemented
ImageDirectoryEntryToDataEx ptr(ptr,bool,u16,ptr,ptr) implemented
ImageDirectoryEntryToData ptr(ptr,bool,u16,ptr) implemented
StackWalk64 bool(u32,handle,handle,ptr,ptr,ptr,ptr,ptr,ptr) partial
UnDecorateSymbolName u32(str,ptr,u32,u32) partial
UnDecorateSymbolNameW u32(wstr,ptr,u32,u32) partial

module dbghelp minidumpapiset
MiniDumpWriteDump bool(handle,u32,handle,u32,ptr,ptr,ptr) partial

module symbols dbghelp
SymRegisterFunctionEntryCallback64 bool(handle,ptr,u64) implemented
SymRegisterCallbackW64 bool(handle,ptr,u64) implemented
SymAddrIncludeInlineTrace u32(handle,u64) implemented
SymQueryInlineTrace bool(handle,u64,u32,u64,u64,ptr,ptr) implemented
SymFromInlineContext bool(handle,u64,u32,ptr,ptr) implemented
SymFromInlineContextW bool(handle,u64,u32,ptr,ptr) implemented
SymGetLineFromInlineContext bool(handle,u64,u32,u64,ptr,ptr) implemented
SymGetLineFromInlineContextW bool(handle,u64,u32,u64,ptr,ptr) implemented
SymFindFileInPathW bool(handle,wstr,wstr,ptr,u32,u32,u32,ptr,ptr,ptr) partial
EnumerateLoadedModules64 bool(handle,ptr,ptr) implemented
GetTimestampForLoadedLibrary u32(ptr) implemented
ImageRvaToSection ptr(ptr,ptr,u32) implemented
ImageRvaToVa ptr(ptr,ptr,u32,ptr) implemented
ImagehlpApiVersion ptr() implemented
ImagehlpApiVersionEx ptr(ptr) implemented
SymMatchStringA bool(str,str,bool) implemented
SymMatchStringW bool(wstr,wstr,bool) implemented
SymGetHomeDirectoryW wstr(u32,ptr,u64) implemented
# There are no symbol files: what asks for more than exports fails with ERROR_MOD_NOT_FOUND, or finds nothing.
DbgHelpCreateUserDump bool(str,ptr,ptr) stub 0 50 -
FindExecutableImageExW handle(wstr,wstr,ptr,ptr,ptr) stub 0 2
SymAddSymbol bool(handle,u64,str,u64,u32,u32) stub 0 126
SymAddSymbolW bool(handle,u64,wstr,u64,u32,u32) stub 0 126
SymDeleteSymbolW bool(handle,u64,wstr,u64,u32) stub 0 126
SymEnumLinesW bool(handle,u64,wstr,wstr,ptr,ptr) stub 0 126
SymEnumSourceLinesW bool(handle,u64,wstr,wstr,u32,u32,ptr,ptr) stub 0 126
SymEnumSymbolsForAddrW bool(handle,u64,ptr,ptr) stub 0 126
SymEnumSymbolsW bool(handle,u64,wstr,ptr,ptr) stub 0 126
SymEnumTypesByNameW bool(handle,u64,wstr,ptr,ptr) stub 0 126
SymEnumTypesW bool(handle,u64,ptr,ptr) stub 0 126
SymFromIndexW bool(handle,u64,u32,ptr) stub 0 126
SymFromTokenW bool(handle,u64,u32,ptr) stub 0 126
SymGetFileLineOffsets64 u32(handle,str,str,ptr,u32) stub 0 126
SymGetLineFromNameW64 bool(handle,wstr,wstr,u32,ptr,ptr) stub 0 126
SymGetSourceFileFromTokenW bool(handle,ptr,wstr,ptr,u32) stub 0 126
SymGetSourceFileTokenW bool(handle,u64,wstr,ptr,ptr) stub 0 126
SymGetSourceVarFromTokenW bool(handle,ptr,wstr,wstr,ptr,u32) stub 0 126
SymGetTypeFromNameW bool(handle,u64,wstr,ptr) stub 0 126
SymGetTypeInfo bool(handle,u64,u32,u32,ptr) stub 0 126
SymGetTypeInfoEx bool(handle,u64,ptr) stub 0 126
SymGetUnwindInfo bool(handle,u64,ptr,ptr) stub 0 126
SymMatchFileNameW bool(wstr,wstr,ptr,ptr) stub 0 50
SymNextW bool(handle,ptr) stub 0 126
SymPrevW bool(handle,ptr) stub 0 126
SymSearchW bool(handle,u64,u32,u32,wstr,u64,ptr,ptr,u32) stub 0 126
SymSetHomeDirectory ptr(handle,str) stub 0 50
SymSetScopeFromAddr bool(handle,u64) stub 0 126
SymSetScopeFromIndex bool(handle,u64,u32) stub 0 126
SymSrvStoreFileW ptr(handle,wstr,wstr,u32) stub 0 50
dbghelp i32() stub 0 - -
