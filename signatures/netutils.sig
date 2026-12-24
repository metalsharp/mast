# netutils.dll: the part of netapi32.dll about buffers and texts, which programs also import from here.
dll netutils.dll 0x18DC00000

NetApiBufferFree = netapi32.NetApiBufferFree
NetApiBufferAllocate = netapi32.NetApiBufferAllocate
NetApiBufferSize = netapi32.NetApiBufferSize
NetApiBufferReallocate = netapi32.NetApiBufferReallocate
NetRemoteComputerSupports = netapi32.NetRemoteComputerSupports
