# d3dcompiler_47.dll: compiles shaders from HLSL, and reads them.
dll d3dcompiler_47.dll 0x190400000

module d3dcompiler d3dcompiler
D3DAssemble i32(ptr,u64,str,ptr,ptr,u32,ptr,ptr) @1 partial -
DebugSetMute void() @2 implemented -
D3DCompile i32(ptr,u64,str,ptr,ptr,str,str,u32,u32,ptr,ptr) @3 partial https://learn.microsoft.com/en-us/windows/win32/direct3dhlsl/d3dcompile
D3DCompile2 i32(ptr,u64,str,ptr,ptr,str,str,u32,u32,u32,ptr,u64,ptr,ptr) @4 partial https://learn.microsoft.com/en-us/windows/win32/direct3dhlsl/d3dcompile2
D3DCompileFromFile i32(wstr,ptr,ptr,str,str,u32,u32,ptr,ptr) @5 partial https://learn.microsoft.com/en-us/windows/win32/direct3dhlsl/d3dcompilefromfile
D3DCompressShaders i32(u32,ptr,u32,ptr) @6 partial https://learn.microsoft.com/en-us/windows/win32/direct3dhlsl/d3dcompressshaders
D3DCreateBlob i32(u64,ptr) @7 implemented https://learn.microsoft.com/en-us/windows/win32/direct3dhlsl/d3dcreateblob
D3DCreateFunctionLinkingGraph i32(u32,ptr) @8 partial https://learn.microsoft.com/en-us/windows/win32/direct3dhlsl/d3dcreatefunctionlinkinggraph
D3DCreateLinker i32(ptr) @9 partial https://learn.microsoft.com/en-us/windows/win32/direct3dhlsl/d3dcreatelinker
D3DDecompressShaders i32(ptr,u64,u32,u32,ptr,u32,ptr,ptr) @10 partial https://learn.microsoft.com/en-us/windows/win32/direct3dhlsl/d3ddecompressshaders
D3DDisassemble i32(ptr,u64,u32,str,ptr) @11 implemented https://learn.microsoft.com/en-us/windows/win32/direct3dhlsl/d3ddisassemble
D3DDisassemble10Effect i32(ptr,u32,ptr) @12 partial https://learn.microsoft.com/en-us/windows/win32/direct3dhlsl/d3ddisassemble10effect
D3DDisassemble11Trace i32(ptr,u64,ptr,u32,u32,u32,ptr) @13 partial -
D3DDisassembleRegion i32(ptr,u64,u32,str,u64,u64,ptr,ptr) @14 implemented https://learn.microsoft.com/en-us/windows/win32/direct3dhlsl/d3ddisassembleregion
D3DGetBlobPart i32(ptr,u64,u32,u32,ptr) @15 implemented https://learn.microsoft.com/en-us/windows/win32/direct3dhlsl/d3dgetblobpart
D3DGetDebugInfo i32(ptr,u64,ptr) @16 implemented https://learn.microsoft.com/en-us/windows/win32/direct3dhlsl/d3dgetdebuginfo
D3DGetInputAndOutputSignatureBlob i32(ptr,u64,ptr) @17 implemented https://learn.microsoft.com/en-us/windows/win32/direct3dhlsl/d3dgetinputandoutputsignatureblob
D3DGetInputSignatureBlob i32(ptr,u64,ptr) @18 implemented https://learn.microsoft.com/en-us/windows/win32/direct3dhlsl/d3dgetinputsignatureblob
D3DGetOutputSignatureBlob i32(ptr,u64,ptr) @19 implemented https://learn.microsoft.com/en-us/windows/win32/direct3dhlsl/d3dgetoutputsignatureblob
D3DGetTraceInstructionOffsets i32(ptr,u64,u32,u64,u64,ptr,ptr) @20 implemented https://learn.microsoft.com/en-us/windows/win32/direct3dhlsl/d3dgettraceinstructionoffsets
D3DLoadModule i32(ptr,u64,ptr) @21 partial https://learn.microsoft.com/en-us/windows/win32/direct3dhlsl/d3dloadmodule
D3DPreprocess i32(ptr,u64,str,ptr,ptr,ptr,ptr) @22 implemented https://learn.microsoft.com/en-us/windows/win32/direct3dhlsl/d3dpreprocess
D3DReadFileToBlob i32(wstr,ptr) @23 implemented https://learn.microsoft.com/en-us/windows/win32/direct3dhlsl/d3dreadfiletoblob
D3DReflect i32(ptr,u64,ptr,ptr) @24 implemented https://learn.microsoft.com/en-us/windows/win32/direct3dhlsl/d3dreflect
D3DReflectLibrary i32(ptr,u64,ptr,ptr) @25 partial https://learn.microsoft.com/en-us/windows/win32/direct3dhlsl/d3dreflectlibrary
D3DReturnFailure1 i32(u32,u32,u32) @26 implemented -
D3DSetBlobPart i32(ptr,u64,u32,u32,ptr,u64,ptr) @27 implemented https://learn.microsoft.com/en-us/windows/win32/direct3dhlsl/d3dsetblobpart
D3DStripShader i32(ptr,u64,u32,ptr) @28 implemented https://learn.microsoft.com/en-us/windows/win32/direct3dhlsl/d3dstripshader
D3DWriteBlobToFile i32(ptr,wstr,bool) @29 implemented https://learn.microsoft.com/en-us/windows/win32/direct3dhlsl/d3dwriteblobtofile

# The methods of Mast's own objects.
same ole32.dll MastObject_QueryInterface MastObject_AddRef MastObject_Release
MastBlob_GetBufferPointer ptr(ptr) implemented -
MastBlob_GetBufferSize u64(ptr) implemented -

module d3dreflect
MastReflect_GetDesc i32(ptr,ptr) implemented -
MastReflect_GetConstantBufferByIndex ptr(ptr,u32) implemented -
MastReflect_GetConstantBufferByName ptr(ptr,str) implemented -
MastReflect_GetResourceBindingDesc i32(ptr,u32,ptr) implemented -
MastReflect_GetResourceBindingDescByName i32(ptr,str,ptr) implemented -
MastReflect_GetInputParameterDesc i32(ptr,u32,ptr) implemented -
MastReflect_GetOutputParameterDesc i32(ptr,u32,ptr) implemented -
MastReflect_GetPatchConstantParameterDesc i32(ptr,u32,ptr) implemented -
MastReflect_GetVariableByName ptr(ptr,str) implemented -
MastReflect_GetMovInstructionCount u32(ptr) implemented -
MastReflect_GetMovcInstructionCount u32(ptr) implemented -
MastReflect_GetConversionInstructionCount u32(ptr) implemented -
MastReflect_GetBitwiseInstructionCount u32(ptr) implemented -
MastReflect_GetGSInputPrimitive u32(ptr) implemented -
MastReflect_IsSampleFrequencyShader i32(ptr) implemented -
MastReflect_GetNumInterfaceSlots u32(ptr) implemented -
MastReflect_GetMinFeatureLevel i32(ptr,ptr) implemented -
MastReflect_GetThreadGroupSize u32(ptr,ptr,ptr,ptr) implemented -
MastReflect_GetRequiresFlags u64(ptr) implemented -
MastReflectBuffer_GetDesc i32(ptr,ptr) implemented -
MastReflectBuffer_GetVariableByIndex ptr(ptr,u32) implemented -
MastReflectBuffer_GetVariableByName ptr(ptr,str) implemented -
MastReflectVariable_GetDesc i32(ptr,ptr) implemented -
MastReflectVariable_GetType ptr(ptr) implemented -
MastReflectVariable_GetBuffer ptr(ptr) implemented -
MastReflectVariable_GetInterfaceSlot u32(ptr,u32) implemented -
MastReflectType_GetDesc i32(ptr,ptr) implemented -
MastReflectType_GetMemberTypeByIndex ptr(ptr,u32) implemented -
MastReflectType_GetMemberTypeByName ptr(ptr,str) implemented -
MastReflectType_GetMemberTypeName ptr(ptr,u32) implemented -
MastReflectType_IsEqual i32(ptr,ptr) implemented -
MastReflectType_GetSubType ptr(ptr) implemented -
MastReflectType_GetBaseClass ptr(ptr) implemented -
MastReflectType_GetNumInterfaces u32(ptr) implemented -
MastReflectType_GetInterfaceByIndex ptr(ptr,u32) implemented -
MastReflectType_IsOfType i32(ptr,ptr) implemented -
MastReflectType_ImplementsInterface i32(ptr,ptr) implemented -
data MastD3dTables 3072
