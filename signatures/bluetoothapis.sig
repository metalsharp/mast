# bluetoothapis.dll: Bluetooth without a radio. No device can be opened, so the functions of its attributes get a handle that isn't right.
dll bluetoothapis.dll 0x189C00000

module small bluetoothapis
BluetoothFindFirstRadio handle(ptr,ptr) implemented
BluetoothFindNextRadio bool(handle,ptr) stub 0 6
BluetoothFindRadioClose bool(handle) stub 0 6
BluetoothGetRadioInfo u32(handle,ptr) stub 6 -
BluetoothFindFirstDevice handle(ptr,ptr) stub 0 259
BluetoothFindNextDevice bool(handle,ptr) stub 0 6
BluetoothFindDeviceClose bool(handle) stub 0 6
BluetoothEnableDiscovery bool(handle,bool) stub 0 6
BluetoothEnableIncomingConnections bool(handle,bool) stub 0 6
BluetoothIsConnectable bool(handle) stub 0 6
BluetoothSdpGetAttributeValue u32(ptr,u32,u16,ptr) stub 2 -
BluetoothSdpGetContainerElementData u32(ptr,u32,ptr,ptr) stub 259 -
BluetoothGATTGetServices i32(handle,u16,ptr,ptr,u32) stub 0x80070006 - https://learn.microsoft.com/en-us/windows/win32/api/bluetoothleapis/nf-bluetoothleapis-bluetoothgattgetservices
BluetoothGATTGetCharacteristics i32(handle,ptr,u16,ptr,ptr,u32) stub 0x80070006 - https://learn.microsoft.com/en-us/windows/win32/api/bluetoothleapis/nf-bluetoothleapis-bluetoothgattgetcharacteristics
BluetoothGATTGetDescriptors i32(handle,ptr,u16,ptr,ptr,u32) stub 0x80070006 - https://learn.microsoft.com/en-us/windows/win32/api/bluetoothleapis/nf-bluetoothleapis-bluetoothgattgetdescriptors
BluetoothGATTGetCharacteristicValue i32(handle,ptr,u32,ptr,ptr,u32) stub 0x80070006 - https://learn.microsoft.com/en-us/windows/win32/api/bluetoothleapis/nf-bluetoothleapis-bluetoothgattgetcharacteristicvalue
BluetoothGATTSetCharacteristicValue i32(handle,ptr,ptr,u64,u32) stub 0x80070006 - https://learn.microsoft.com/en-us/windows/win32/api/bluetoothleapis/nf-bluetoothleapis-bluetoothgattsetcharacteristicvalue
BluetoothGATTSetDescriptorValue i32(handle,ptr,ptr,u32) stub 0x80070006 - https://learn.microsoft.com/en-us/windows/win32/api/bluetoothleapis/nf-bluetoothleapis-bluetoothgattsetdescriptorvalue
BluetoothGATTRegisterEvent i32(handle,u32,ptr,ptr,ptr,ptr,u32) stub 0x80070006 - https://learn.microsoft.com/en-us/windows/win32/api/bluetoothleapis/nf-bluetoothleapis-bluetoothgattregisterevent
BluetoothGATTUnregisterEvent i32(u64,u32) stub 0x80070006 - https://learn.microsoft.com/en-us/windows/win32/api/bluetoothleapis/nf-bluetoothleapis-bluetoothgattunregisterevent
