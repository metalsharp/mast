# sensapi.dll: whether the computer has a network, which programs ask before they look for updates.
dll sensapi.dll 0x184A00000

module inet sensapi
IsNetworkAlive bool(ptr) partial
IsDestinationReachableW bool(wstr,ptr) partial
IsDestinationReachableA bool(str,ptr) partial
