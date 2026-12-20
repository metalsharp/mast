# msvcrt.dll: the C runtime of Windows before the Universal one, which mingw-w64 builds for by default and which
# older Microsoft compilers link to. It has the Universal runtime's functions, from `same` at the end, and these of
# its own: how a program started, its three FILEs, and the printf family, which it exports where the Universal
# runtime has them inline.
dll msvcrt.dll 0x181800000

module crt crt
__getmainargs i32(ptr,ptr,ptr,i32,ptr) partial -
__wgetmainargs i32(ptr,ptr,ptr,i32,ptr) partial -
__p___initenv ptr() implemented -
__p___winitenv ptr() implemented -
_onexit ptr(ptr) implemented -
__dllonexit ptr(ptr,ptr,ptr) partial -
_lock void(i32) partial -
_unlock void(i32) partial -
_XcptFilter i32(u32,ptr) partial -
_amsg_exit void(i32) implemented -
__set_app_type = ucrtbase._set_app_type
atexit = ucrtbase._crt_atexit
data __initenv 8
data __winitenv 8
data _commode 4
data _fmode 4
data _iob 144
?terminate@@YAXXZ = ucrtbase.terminate
??1type_info@@UEAA@XZ guest partial

module crt_io crt
__iob_func ptr() implemented -
vfprintf i32(ptr,str,ptr) partial
vprintf i32(str,ptr) partial
vfwprintf i32(ptr,wstr,ptr) partial
vwprintf i32(wstr,ptr) partial
vsprintf i32(ptr,str,ptr) partial
_vsnprintf i32(ptr,u64,str,ptr) partial
_vsnwprintf i32(ptr,u64,wstr,ptr) partial
fprintf i32(ptr,str) partial
printf i32(str) partial
fwprintf i32(ptr,wstr) partial
wprintf i32(wstr) partial
sprintf i32(ptr,str) partial
_snprintf i32(ptr,u64,str) partial
_snwprintf i32(ptr,u64,wstr) partial

same ucrtbase.dll
