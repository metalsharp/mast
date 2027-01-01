# mscms.dll: the color management of the Windows Color System, see runtime/src/mscms.rt. Every profile is taken for sRGB, so a
# transform changes no color and moves a bitmap's pixels from one layout to another.
dll mscms.dll 0x197600000

module mscms icm
OpenColorProfileW handle(ptr,u32,u32,u32) partial https://learn.microsoft.com/en-us/windows/win32/api/icm/nf-icm-opencolorprofilew
OpenColorProfileA handle(ptr,u32,u32,u32) partial https://learn.microsoft.com/en-us/windows/win32/api/icm/nf-icm-opencolorprofilea
CloseColorProfile bool(handle) implemented https://learn.microsoft.com/en-us/windows/win32/api/icm/nf-icm-closecolorprofile
IsColorProfileValid bool(handle,ptr) partial https://learn.microsoft.com/en-us/windows/win32/api/icm/nf-icm-iscolorprofilevalid
CreateColorTransformW handle(ptr,handle,handle,u32) partial https://learn.microsoft.com/en-us/windows/win32/api/icm/nf-icm-createcolortransformw
CreateColorTransformA handle(ptr,handle,handle,u32) partial https://learn.microsoft.com/en-us/windows/win32/api/icm/nf-icm-createcolortransforma
CreateMultiProfileTransform handle(ptr,u32,ptr,u32,u32,u32) partial https://learn.microsoft.com/en-us/windows/win32/api/icm/nf-icm-createmultiprofiletransform
DeleteColorTransform bool(handle) implemented https://learn.microsoft.com/en-us/windows/win32/api/icm/nf-icm-deletecolortransform
TranslateBitmapBits bool(handle,ptr,u32,u32,u32,u32,ptr,u32,u32,ptr,ptr) partial https://learn.microsoft.com/en-us/windows/win32/api/icm/nf-icm-translatebitmapbits
