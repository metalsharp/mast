# lz32.dll: files as COMPRESS.EXE made them. kernel32 has the functions.
dll lz32.dll 0x18CA00000

LZInit = kernelbase.LZInit
LZStart = kernelbase.LZStart
LZDone = kernelbase.LZDone
LZOpenFileA = kernelbase.LZOpenFileA
LZOpenFileW = kernelbase.LZOpenFileW
LZRead = kernelbase.LZRead
LZSeek = kernelbase.LZSeek
LZClose = kernelbase.LZClose
LZCopy = kernelbase.LZCopy
GetExpandedNameA = kernelbase.GetExpandedNameA
GetExpandedNameW = kernelbase.GetExpandedNameW
CopyLZFile = kernelbase.LZCopy
