# wininet.dll: of Windows' internet client so far only what needs no connection: taking URLs apart.
dll wininet.dll 0x184C00000

module inet wininet
InternetCrackUrlW bool(wstr,u32,u32,ptr) partial
InternetCrackUrlA bool(str,u32,u32,ptr) partial
