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

module sys_rest dbghelp
SearchTreeForFile bool(str,str,ptr) implemented
SearchTreeForFileW bool(wstr,wstr,ptr) implemented
EnumDirTree bool(handle,str,str,ptr,ptr,ptr) implemented
EnumDirTreeW bool(handle,wstr,wstr,ptr,ptr,ptr) implemented
MakeSureDirectoryPathExists bool(str) implemented
SymEnumerateModules64 bool(handle,ptr,ptr) implemented
SymEnumerateModulesW64 bool(handle,ptr,ptr) implemented
SymEnumerateModules bool(handle,ptr,ptr) implemented
EnumerateLoadedModules bool(handle,ptr,ptr) implemented
EnumerateLoadedModulesEx = dbghelp.EnumerateLoadedModules64
EnumerateLoadedModulesExW = dbghelp.EnumerateLoadedModulesW64
SymGetModuleBase u32(handle,u32) implemented
SymUnloadModule bool(handle,u32) implemented
SymMatchString = dbghelp.SymMatchStringA
FindExecutableImage handle(str,str,ptr) stub 0 2
FindExecutableImageEx handle(str,str,ptr,ptr,ptr) stub 0 2
FindDebugInfoFile handle(str,str,ptr) stub 0 2
FindDebugInfoFileEx handle(str,str,ptr,ptr,ptr) stub 0 2
FindDebugInfoFileExW handle(wstr,wstr,ptr,ptr,ptr) stub 0 2
MiniDumpReadDumpStream bool(ptr,u32,ptr,ptr,ptr) stub 0 1168 minidumpapiset
SymFindDebugInfoFile handle(handle,str,ptr,ptr,ptr) stub 0 2
SymFindDebugInfoFileW handle(handle,wstr,ptr,ptr,ptr) stub 0 2
SymFindExecutableImage handle(handle,str,ptr,ptr,ptr) stub 0 2
SymFindExecutableImageW handle(handle,wstr,ptr,ptr,ptr) stub 0 2
SymFindFileInPath bool(handle,str,str,ptr,u32,u32,u32,ptr,ptr,ptr) stub 0 2
SymAddSourceStream bool(handle,u64,str,ptr,u64) stub 0 50 -
SymDeleteSymbol bool(handle,u64,str,u64,u32) stub 0 126
SymEnumLines bool(handle,u64,str,str,ptr,ptr) stub 0 126
SymEnumProcesses bool(ptr,ptr) stub 0 50
SymEnumSourceFiles bool(handle,u64,str,ptr,ptr) stub 0 126
SymEnumSourceFilesW bool(handle,u64,wstr,ptr,ptr) stub 0 126
SymEnumSourceFileTokens bool(handle,u64,ptr) stub 0 126
SymEnumSourceLines bool(handle,u64,str,str,u32,u32,ptr,ptr) stub 0 126
SymEnumSymbols bool(handle,u64,str,ptr,ptr) stub 0 126
SymEnumSymbolsEx bool(handle,u64,str,ptr,ptr,u32) stub 0 126
SymEnumSymbolsExW bool(handle,u64,wstr,ptr,ptr,u32) stub 0 126
SymEnumSymbolsForAddr bool(handle,u64,ptr,ptr) stub 0 126
SymEnumTypes bool(handle,u64,ptr,ptr) stub 0 126
SymEnumTypesByName bool(handle,u64,str,ptr,ptr) stub 0 126
SymEnumerateSymbols64 bool(handle,u64,ptr,ptr) stub 0 126
SymEnumerateSymbolsW64 bool(handle,u64,ptr,ptr) stub 0 126
SymFromIndex bool(handle,u64,u32,ptr) stub 0 126
SymFromToken bool(handle,u64,u32,ptr) stub 0 126
SymGetHomeDirectory ptr(u32,ptr,ptr) stub 0 50
SymGetLineFromName64 bool(handle,str,str,u32,ptr,ptr) stub 0 126
SymGetLineNext64 bool(handle,ptr) stub 0 126
SymGetLineNextW64 bool(handle,ptr) stub 0 126
SymGetLinePrev64 bool(handle,ptr) stub 0 126
SymGetLinePrevW64 bool(handle,ptr) stub 0 126
SymGetOmaps bool(handle,u64,ptr,ptr,ptr,ptr) stub 0 126
SymGetScope bool(handle,u64,u32,ptr) stub 0 126
SymGetScopeW bool(handle,u64,u32,ptr) stub 0 126
SymGetSourceFile bool(handle,u64,str,str,ptr,u32) stub 0 126
SymGetSourceFileW bool(handle,u64,wstr,wstr,ptr,u32) stub 0 126
SymGetSourceFileFromToken bool(handle,ptr,str,ptr,u32) stub 0 126
SymGetSourceFileToken bool(handle,u64,str,ptr,ptr) stub 0 126
SymGetSourceVarFromToken bool(handle,ptr,str,str,ptr,u32) stub 0 126
SymGetSymFromName64 bool(handle,str,ptr) stub 0 126
SymGetSymNext64 bool(handle,ptr) stub 0 126
SymGetSymPrev64 bool(handle,ptr) stub 0 126
SymGetSymbolFile bool(handle,str,str,u32,ptr,ptr,ptr,ptr) stub 0 2
SymGetSymbolFileW bool(handle,wstr,wstr,u32,ptr,ptr,ptr,ptr) stub 0 2
SymGetTypeFromName bool(handle,u64,str,ptr) stub 0 126
SymMatchFileName bool(str,str,ptr,ptr) stub 0 50
SymNext bool(handle,ptr) stub 0 126
SymPrev bool(handle,ptr) stub 0 126
SymRegisterCallback64 bool(handle,ptr,u64) stub 1 -
SymSearch bool(handle,u64,u32,u32,str,u64,ptr,ptr,u32) stub 0 126
SymSetContext bool(handle,ptr,ptr) stub 0 126
SymSetHomeDirectoryW ptr(handle,wstr) stub 0 50
SymSetParentWindow bool(handle) stub 1 -
SymSetScopeFromInlineContext bool(handle,u64,u32) stub 0 126
SymUnDName64 bool(ptr,ptr,u32) stub 0 50
SymSrvGetFileIndexes bool(str,ptr,ptr,ptr,u32) stub 0 50
SymSrvGetFileIndexesW bool(wstr,ptr,ptr,ptr,u32) stub 0 50
SymSrvGetFileIndexInfo bool(str,ptr,u32) stub 0 50
SymSrvGetFileIndexInfoW bool(wstr,ptr,u32) stub 0 50
SymSrvGetFileIndexString bool(handle,str,str,ptr,ptr,u32) stub 0 50
SymSrvGetFileIndexStringW bool(handle,wstr,wstr,ptr,ptr,u32) stub 0 50
SymSrvGetSupplement ptr(handle,str,str,str) stub 0 50
SymSrvGetSupplementW ptr(handle,wstr,wstr,wstr) stub 0 50
SymSrvIsStore bool(handle,str) stub 0 -
SymSrvIsStoreW bool(handle,wstr) stub 0 -
SymSrvStoreFile ptr(handle,str,str,u32) stub 0 50
SymSrvStoreSupplement ptr(handle,str,str,str,u32) stub 0 50
SymSrvStoreSupplementW ptr(handle,wstr,wstr,wstr,u32) stub 0 50
SymSrvDeltaName ptr(handle,str,str,str,str) stub 0 50
SymSrvDeltaNameW ptr(handle,wstr,wstr,wstr,wstr) stub 0 50

# The forms from before Windows 2000, whose addresses have 32 bits. Their structures aren't filled.
module odds dbghelp
StackWalk bool(u32,handle,handle,ptr,ptr,ptr,ptr,ptr,ptr) stub 0 50
StackWalkEx bool(u32,handle,handle,ptr,ptr,ptr,ptr,ptr,ptr,u32) stub 0 50
SymFunctionTableAccess ptr(handle,u32) stub 0 126
SymGetModuleInfo bool(handle,u32,ptr) stub 0 126
SymGetModuleInfoW bool(handle,u32,ptr) stub 0 126
SymGetLineFromAddr bool(handle,u32,ptr,ptr) stub 0 487
SymGetLineFromName bool(handle,str,str,u32,ptr,ptr) stub 0 126
SymGetLineNext bool(handle,ptr) stub 0 126
SymGetLinePrev bool(handle,ptr) stub 0 126
SymGetSymFromName bool(handle,str,ptr) stub 0 126
SymGetSymNext bool(handle,ptr) stub 0 126
SymGetSymPrev bool(handle,ptr) stub 0 126
SymEnumerateSymbols bool(handle,u32,ptr,ptr) stub 0 126
SymEnumerateSymbolsW bool(handle,u32,ptr,ptr) stub 0 126
SymEnumSym bool(handle,u64,ptr,ptr) stub 0 126
SymRegisterCallback bool(handle,ptr,ptr) stub 1 -
SymRegisterFunctionEntryCallback bool(handle,ptr,ptr) stub 1 -
SymUnDName bool(ptr,ptr,u32) stub 0 50
SymCompareInlineTrace u32(handle,u64,u32,u64,u64,u32) stub 0 126
FindFileInPath bool(handle,str,str,ptr,u32,u32,u32,ptr) stub 0 2 -
FindFileInSearchPath bool(handle,str,str,u32,u32,u32,ptr) stub 0 2 -
MapDebugInformation ptr(handle,str,str,u32) stub 0 50
UnmapDebugInformation bool(ptr) stub 0 87
