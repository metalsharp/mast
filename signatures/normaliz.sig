# normaliz.dll: normal forms of Unicode, which kernel32.dll has too.
dll normaliz.dll 0x186800000

IdnToAscii = kernelbase.IdnToAscii
IdnToUnicode = kernelbase.IdnToUnicode
IdnToNameprepUnicode = kernelbase.IdnToNameprepUnicode
IsNormalizedString = kernelbase.IsNormalizedString
NormalizeString = kernelbase.NormalizeString
