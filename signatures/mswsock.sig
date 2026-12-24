# mswsock.dll: the extensions of Microsoft's provider, which ws2_32 holds here; SIO_GET_EXTENSION_FUNCTION_POINTER
# gives the same functions.
dll mswsock.dll 0x182600000

AcceptEx = ws2_32.AcceptEx
GetAcceptExSockaddrs = ws2_32.GetAcceptExSockaddrs
TransmitFile = ws2_32.TransmitFile
