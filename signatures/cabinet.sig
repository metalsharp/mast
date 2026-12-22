# cabinet.dll: what is in cabinets, by a program's own functions, see runtime/src/cabinet.rt.

dll cabinet.dll 0x18C800000

module cabinet fdi
FDICreate ptr(ptr,ptr,ptr,ptr,ptr,ptr,ptr,i32,ptr) @20 implemented
FDIIsCabinet bool(ptr,i64,ptr) @21 implemented
FDICopy bool(ptr,str,str,i32,ptr,ptr,ptr) @22 partial
FDIDestroy bool(ptr) @23 implemented
