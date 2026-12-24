# msacm32.dll: the Audio Compression Manager, without drivers: no conversion is possible.
dll msacm32.dll 0x18FA00000

module small msacm
acmGetVersion u32() stub 0x05000000 -
# ACMERR_NOTPOSSIBLE.
acmFormatSuggest u32(handle,ptr,ptr,u32,u32) stub 512 -
acmStreamOpen u32(ptr,handle,ptr,ptr,ptr,ptr,ptr,u32) stub 512 -
# MMSYSERR_INVALHANDLE.
acmStreamClose u32(handle,u32) stub 5 -
acmStreamConvert u32(handle,ptr,u32) stub 5 -
acmStreamPrepareHeader u32(handle,ptr,u32) stub 5 -
acmStreamReset u32(handle,u32) stub 5 -
acmStreamSize u32(handle,u32,ptr,u32) stub 5 -
acmStreamUnprepareHeader u32(handle,ptr,u32) stub 5 -
acmDriverClose u32(handle,u32) stub 5 -
# MMSYSERR_NODRIVER, and an enumeration of none.
acmDriverOpen u32(ptr,handle,u32) stub 6 -
acmDriverEnum u32(ptr,ptr,u32) stub 0 -
acmMetrics u32(handle,u32,ptr) stub 8 -
