# wlanapi.dll: wireless networks: the service for them doesn't run, and no handle is right.
dll wlanapi.dll 0x189800000

module small wlanapi
WlanOpenHandle u32(u32,ptr,ptr,ptr) implemented
WlanFreeMemory void(ptr) implemented
WlanCloseHandle u32(handle,ptr) stub 6 -
WlanEnumInterfaces u32(handle,ptr,ptr) stub 6 -
WlanGetAvailableNetworkList u32(handle,ptr,u32,ptr,ptr) stub 6 -
WlanRegisterNotification u32(handle,u32,bool,ptr,ptr,ptr,ptr) stub 6 -
