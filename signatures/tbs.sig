# tbs.dll: the TPM, which there is none of.
dll tbs.dll 0x188E00000

module small tbs
Tbsi_Context_Create u32(ptr,ptr) implemented
Tbsi_GetDeviceInfo u32(u32,ptr) stub 0x8028400F -
Tbsip_Submit_Command u32(handle,u32,u32,ptr,u32,ptr,ptr) stub 0x80284004 -
Tbsip_Context_Close u32(handle) stub 0x80284004 -
Tbsip_Cancel_Commands u32(handle) stub 0x80284004 -
Tbsi_Get_TCG_Log u32(handle,ptr,ptr) stub 0x80284004 -
Tbsi_Get_TCG_Log_Ex u32(u32,ptr,ptr) stub 0x8028400F -
Tbsi_Get_OwnerAuth u32(handle,u32,ptr,ptr) stub 0x80284004 -
