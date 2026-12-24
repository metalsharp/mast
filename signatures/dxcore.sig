# dxcore.dll: the list of adapters for programs that compute without DXGI. There is none; DXGI has the adapter.
dll dxcore.dll 0x18F400000

module small dxcore
DXCoreCreateAdapterFactory i32(ptr,ptr) stub 0x80004002 -
