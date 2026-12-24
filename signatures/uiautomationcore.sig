# uiautomationcore.dll: UI Automation's side of the providers. No Windows client runs on Mast: VoiceOver asks, see voice.rt.
dll uiautomationcore.dll 0x18AA00000

module uia uiautomationcoreapi
UiaHostProviderFromHwnd i32(handle,ptr) implemented
UiaReturnRawElementProvider i64(handle,u64,i64,ptr) partial
UiaGetReservedMixedAttributeValue i32(ptr) implemented
UiaGetReservedNotSupportedValue i32(ptr) implemented
UiaClientsAreListening bool() implemented
UiaLookupId i32(i32,ptr) partial
UiaRaiseAutomationEvent i32(ptr,i32) implemented
UiaRaiseAutomationPropertyChangedEvent i32(ptr,i32,ptr,ptr) implemented
UiaRaiseStructureChangedEvent i32(ptr,i32,ptr,i32) implemented
UiaRaiseNotificationEvent i32(ptr,i32,i32,ptr,ptr) implemented
UiaRaiseActiveTextPositionChangedEvent i32(ptr,ptr) implemented
UiaRaiseTextEditTextChangedEvent i32(ptr,i32,ptr) implemented
UiaRaiseAsyncContentLoadedEvent i32(ptr,i32,f64) implemented
UiaRaiseChangesEvent i32(ptr,i32,ptr) implemented
UiaDisconnectProvider i32(ptr) implemented
UiaDisconnectAllProviders i32() implemented

# The methods of Mast's own objects.
same ole32.dll MastObject_QueryInterface MastObject_AddRef MastObject_Release
MastUia_get_ProviderOptions i32(ptr,ptr) implemented -
MastUia_GetPatternProvider i32(ptr,i32,ptr) implemented -
MastUia_GetPropertyValue i32(ptr,i32,ptr) implemented -
MastUia_get_HostRawElementProvider i32(ptr,ptr) implemented -
data MastUiaTables 1024
