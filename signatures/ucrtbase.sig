# ucrtbase.dll: the Universal C Runtime. `crt` takes the page of each function from the list in `crt-pages`.
dll ucrtbase.dll 0x181000000

module crt crt
_errno ptr() implemented
__doserrno ptr() implemented
_get_errno i32(ptr) implemented
_get_doserrno i32(ptr) implemented
_set_errno i32(i32) implemented
_set_doserrno i32(i32) implemented
strerror ptr(i32) partial
_wcserror ptr(i32) partial
strerror_s i32(ptr,u64,i32) partial
perror void(str) partial
__sys_nerr ptr() partial
__sys_errlist ptr() partial
_set_invalid_parameter_handler ptr(ptr) partial
_get_invalid_parameter_handler ptr() implemented
_invalid_parameter_noinfo void() implemented
_invalid_parameter_noinfo_noreturn void() implemented
_invoke_watson void(wstr,wstr,wstr,u32,u64) partial
_set_error_mode i32(i32) partial
_initialize_onexit_table i32(ptr) implemented
_execute_onexit_table i32(ptr) implemented
_register_onexit_function i32(ptr,ptr) implemented
_crt_atexit i32(ptr) implemented
_crt_at_quick_exit i32(ptr) implemented
_register_thread_local_exe_atexit_callback void(ptr) partial
_initterm void(ptr,ptr) implemented
_initterm_e i32(ptr,ptr) implemented
_cexit void() implemented
_c_exit void() implemented
abort void() implemented
terminate void() implemented
_exit void(i32) implemented
exit void(i32) implemented
_Exit void(i32) implemented
quick_exit void(i32) implemented
_set_abort_behavior u32(u32,u32) partial
set_terminate ptr(ptr) implemented
_get_terminate ptr() implemented
_purecall i32() partial
_set_purecall_handler ptr(ptr) implemented
_get_purecall_handler ptr() implemented
_assert void(ptr,ptr,u32) partial
_wassert void(ptr,ptr,u32) partial
_set_thread_local_invalid_parameter_handler ptr(ptr) implemented
_get_thread_local_invalid_parameter_handler ptr() implemented
signal ptr(i32,ptr) partial
raise i32(i32) partial
_seh_filter_exe i32(u32,ptr) partial
_seh_filter_dll i32(u32,ptr) partial
_configure_narrow_argv i32(i32) partial
_configure_wide_argv i32(i32) partial
__p___argc ptr() implemented
__p___argv ptr() implemented
__p___wargv ptr() implemented
__p__acmdln ptr() implemented
__p__wcmdln ptr() implemented
_get_narrow_winmain_command_line ptr() implemented
_get_wide_winmain_command_line ptr() implemented
__p__pgmptr ptr() implemented
__p__wpgmptr ptr() implemented
_get_pgmptr i32(ptr) implemented
_get_wpgmptr i32(ptr) implemented
_initialize_narrow_environment i32() implemented
_initialize_wide_environment i32() implemented
_get_initial_narrow_environment ptr() implemented
_get_initial_wide_environment ptr() implemented
__p__environ ptr() implemented
__p__wenviron ptr() implemented
getenv ptr(str) implemented
_wgetenv ptr(wstr) implemented
getenv_s i32(ptr,ptr,u64,str) implemented
_wgetenv_s i32(ptr,ptr,u64,wstr) implemented
_dupenv_s i32(ptr,ptr,str) implemented
_wdupenv_s i32(ptr,ptr,wstr) implemented
_putenv i32(str) implemented
_wputenv i32(wstr) implemented
_putenv_s i32(str,str) implemented
_wputenv_s i32(wstr,wstr) implemented
_set_app_type void(i32) implemented
_query_app_type i32() implemented
__p__commode ptr() implemented
__p__fmode ptr() implemented
_get_fmode i32(ptr) implemented
_set_fmode i32(i32) implemented
_getpid i32() implemented
_resetstkoflw i32() partial
malloc ptr(u64) implemented
calloc ptr(u64,u64) implemented
realloc ptr(ptr,u64) partial
_expand ptr(ptr,u64) partial
_recalloc ptr(ptr,u64,u64) implemented
free void(ptr) implemented
_msize u64(ptr) implemented
_aligned_malloc ptr(u64,u64) implemented
_aligned_offset_malloc ptr(u64,u64,u64) implemented
_aligned_free void(ptr) implemented
_aligned_msize u64(ptr,u64,u64) partial
_aligned_realloc ptr(ptr,u64,u64) implemented
_aligned_offset_realloc ptr(ptr,u64,u64,u64) implemented
_aligned_recalloc ptr(ptr,u64,u64,u64) partial
_aligned_offset_recalloc ptr(ptr,u64,u64,u64,u64) partial
_callnewh i32(u64) implemented
_set_new_handler ptr(ptr) implemented
_query_new_handler ptr() implemented
_set_new_mode i32(i32) implemented
_query_new_mode i32() implemented
_get_heap_handle ptr() implemented
_heapmin i32() partial
_heapchk i32() partial
setlocale ptr(i32,str) partial
_wsetlocale ptr(i32,wstr) partial
localeconv ptr() partial
_configthreadlocale i32(i32) partial
___lc_codepage_func u32() implemented
___lc_collate_cp_func u32() implemented
___mb_cur_max_func i32() implemented
__pctype_func ptr() implemented
___lc_locale_name_func ptr() implemented
_control87 u32(u32,u32) partial
_controlfp u32(u32,u32) partial
_controlfp_s i32(ptr,u32,u32) partial
_statusfp u32() implemented
_clearfp u32() implemented
_fpreset void() implemented
fegetround i32() implemented
fesetround i32(i32) implemented
fegetenv i32(ptr) partial
fesetenv i32(ptr) partial
feholdexcept i32(ptr) partial
fetestexcept i32(i32) implemented
feclearexcept i32(i32) implemented
fegetexceptflag i32(ptr,i32) implemented
fesetexceptflag i32(ptr,i32) implemented
__setusermatherr void(ptr) partial
# Threads.
_beginthread u64(ptr,u32,ptr) implemented
_beginthreadex u64(ptr,u32,ptr,ptr,u32,ptr) implemented
_endthread void() implemented
_endthreadex void(u32) implemented


module crt_process crt
_spawnv i64(i32,ptr,ptr) implemented
_spawnve i64(i32,ptr,ptr,ptr) implemented
_spawnvp i64(i32,ptr,ptr) implemented
_spawnvpe i64(i32,ptr,ptr,ptr) implemented
_spawnl i64(i32,ptr,ptr,ptr) implemented
_spawnle i64(i32,ptr,ptr,ptr) implemented
_spawnlp i64(i32,ptr,ptr,ptr) implemented
_spawnlpe i64(i32,ptr,ptr,ptr) implemented
_execv i64(ptr,ptr) implemented
_execve i64(ptr,ptr,ptr) implemented
_execvp i64(ptr,ptr) implemented
_execvpe i64(ptr,ptr,ptr) implemented
_execl i64(ptr,ptr,ptr,ptr) implemented
_execle i64(ptr,ptr,ptr,ptr) implemented
_execlp i64(ptr,ptr,ptr,ptr) implemented
_execlpe i64(ptr,ptr,ptr,ptr) implemented
_wspawnv i64(i32,ptr,ptr) implemented
_wspawnve i64(i32,ptr,ptr,ptr) implemented
_wspawnvp i64(i32,ptr,ptr) implemented
_wspawnvpe i64(i32,ptr,ptr,ptr) implemented
_wspawnl i64(i32,ptr,ptr,ptr) implemented
_wspawnle i64(i32,ptr,ptr,ptr) implemented
_wspawnlp i64(i32,ptr,ptr,ptr) implemented
_wspawnlpe i64(i32,ptr,ptr,ptr) implemented
_wexecv i64(ptr,ptr) implemented
_wexecve i64(ptr,ptr,ptr) implemented
_wexecvp i64(ptr,ptr) implemented
_wexecvpe i64(ptr,ptr,ptr) implemented
_wexecl i64(ptr,ptr,ptr,ptr) implemented
_wexecle i64(ptr,ptr,ptr,ptr) implemented
_wexeclp i64(ptr,ptr,ptr,ptr) implemented
_wexeclpe i64(ptr,ptr,ptr,ptr) implemented
_cwait i64(ptr,i64,i32) implemented
system i32(str) implemented
_wsystem i32(wstr) implemented
_pipe i32(ptr,u32,i32) implemented
_popen ptr(str,str) implemented
_wpopen ptr(wstr,wstr) implemented
_pclose i32(ptr) implemented

module crt_text crt
memcpy ptr(ptr,ptr,u64) implemented
memmove ptr(ptr,ptr,u64) implemented
memset ptr(ptr,i32,u64) implemented
memcmp i32(ptr,ptr,u64) implemented
_memicmp i32(ptr,ptr,u64) implemented
memchr ptr(ptr,i32,u64) implemented
memcpy_s i32(ptr,u64,ptr,u64) implemented
memmove_s i32(ptr,u64,ptr,u64) implemented
_memccpy ptr(ptr,ptr,i32,u64) implemented
_swab void(ptr,ptr,i32) implemented
strtok ptr(ptr,str) implemented
wcstok ptr(ptr,wstr,ptr) implemented
strlen u64(str) implemented
wcslen u64(wstr) implemented
strnlen u64(ptr,u64) implemented
wcsnlen u64(ptr,u64) implemented
strcpy ptr(ptr,str) implemented
wcscpy ptr(ptr,wstr) implemented
strcat ptr(ptr,str) implemented
wcscat ptr(ptr,wstr) implemented
strncpy ptr(ptr,ptr,u64) implemented
wcsncpy ptr(ptr,ptr,u64) implemented
strncat ptr(ptr,ptr,u64) implemented
wcsncat ptr(ptr,ptr,u64) implemented
strcmp i32(str,str) implemented
wcscmp i32(wstr,wstr) implemented
_stricmp i32(str,str) implemented
_wcsicmp i32(wstr,wstr) implemented
strcoll i32(str,str) partial
wcscoll i32(wstr,wstr) partial
_stricoll i32(str,str) partial
_wcsicoll i32(wstr,wstr) partial
strncmp i32(ptr,ptr,u64) implemented
wcsncmp i32(ptr,ptr,u64) implemented
_strnicmp i32(ptr,ptr,u64) implemented
_wcsnicmp i32(ptr,ptr,u64) implemented
_strncoll i32(ptr,ptr,u64) partial
_wcsncoll i32(ptr,ptr,u64) partial
_strnicoll i32(ptr,ptr,u64) partial
_wcsnicoll i32(ptr,ptr,u64) partial
strchr ptr(str,i32) implemented
wcschr ptr(wstr,u16) implemented
strrchr ptr(str,i32) implemented
wcsrchr ptr(wstr,u16) implemented
strstr ptr(str,str) implemented
wcsstr ptr(wstr,wstr) implemented
strpbrk ptr(str,str) implemented
wcspbrk ptr(wstr,wstr) implemented
strspn u64(str,str) implemented
wcsspn u64(wstr,wstr) implemented
strcspn u64(str,str) implemented
wcscspn u64(wstr,wstr) implemented
strtok_s ptr(ptr,str,ptr) implemented
wcstok_s ptr(ptr,wstr,ptr) implemented
_strdup ptr(ptr) implemented
_wcsdup ptr(ptr) implemented
_strlwr ptr(ptr) implemented
_wcslwr ptr(ptr) implemented
_strupr ptr(ptr) implemented
_wcsupr ptr(ptr) implemented
_strrev ptr(ptr) implemented
_wcsrev ptr(ptr) implemented
_strlwr_s i32(ptr,u64) implemented
_wcslwr_s i32(ptr,u64) implemented
_strupr_s i32(ptr,u64) implemented
_wcsupr_s i32(ptr,u64) implemented
_strset ptr(ptr,i32) implemented
_wcsset ptr(ptr,u16) implemented
_strnset ptr(ptr,i32,u64) implemented
_wcsnset ptr(ptr,u16,u64) implemented
strcpy_s i32(ptr,u64,str) implemented
wcscpy_s i32(ptr,u64,wstr) implemented
strcat_s i32(ptr,u64,str) implemented
wcscat_s i32(ptr,u64,wstr) implemented
strncpy_s i32(ptr,u64,ptr,u64) implemented
wcsncpy_s i32(ptr,u64,ptr,u64) implemented
strncat_s i32(ptr,u64,ptr,u64) implemented
wcsncat_s i32(ptr,u64,ptr,u64) implemented
strxfrm u64(ptr,str,u64) partial
wcsxfrm u64(ptr,wstr,u64) partial
strtol i32(ptr,ptr,i32) implemented
wcstol i32(ptr,ptr,i32) implemented
strtoul u32(ptr,ptr,i32) implemented
wcstoul u32(ptr,ptr,i32) implemented
strtoll u64(ptr,ptr,i32) implemented
wcstoll u64(ptr,ptr,i32) implemented
strtoull u64(ptr,ptr,i32) implemented
wcstoull u64(ptr,ptr,i32) implemented
_strtoi64 u64(ptr,ptr,i32) implemented
_wcstoi64 u64(ptr,ptr,i32) implemented
_strtoui64 u64(ptr,ptr,i32) implemented
_wcstoui64 u64(ptr,ptr,i32) implemented
strtoimax u64(ptr,ptr,i32) implemented
wcstoimax u64(ptr,ptr,i32) implemented
strtoumax u64(ptr,ptr,i32) implemented
wcstoumax u64(ptr,ptr,i32) implemented
atoi i32(str) implemented
_wtoi i32(wstr) implemented
atol i32(str) implemented
_wtol i32(wstr) implemented
atoll i64(str) implemented
_wtoll i64(wstr) implemented
_atoi64 i64(str) implemented
_wtoi64 i64(wstr) implemented
strtod f64(ptr,ptr) implemented
wcstod f64(ptr,ptr) implemented
strtold f64(ptr,ptr) implemented
wcstold f64(ptr,ptr) implemented
atof f64(str) implemented
_wtof f64(wstr) implemented
strtof f32(ptr,ptr) implemented
wcstof f32(ptr,ptr) implemented
_itoa ptr(i32,ptr,i32) implemented
_itow ptr(i32,ptr,i32) implemented
_ltoa ptr(i32,ptr,i32) implemented
_ltow ptr(i32,ptr,i32) implemented
_ultoa ptr(u32,ptr,i32) implemented
_ultow ptr(u32,ptr,i32) implemented
_i64toa ptr(i64,ptr,i32) implemented
_i64tow ptr(i64,ptr,i32) implemented
_ui64toa ptr(u64,ptr,i32) implemented
_ui64tow ptr(u64,ptr,i32) implemented
_itoa_s i32(i32,ptr,u64,i32) implemented
_itow_s i32(i32,ptr,u64,i32) implemented
_ltoa_s i32(i32,ptr,u64,i32) implemented
_ltow_s i32(i32,ptr,u64,i32) implemented
_ultoa_s i32(u32,ptr,u64,i32) implemented
_ultow_s i32(u32,ptr,u64,i32) implemented
_i64toa_s i32(i64,ptr,u64,i32) implemented
_i64tow_s i32(i64,ptr,u64,i32) implemented
_ui64toa_s i32(u64,ptr,u64,i32) implemented
_ui64tow_s i32(u64,ptr,u64,i32) implemented
isalpha i32(i32) implemented
iswalpha i32(u16) implemented
isupper i32(i32) implemented
iswupper i32(u16) implemented
islower i32(i32) implemented
iswlower i32(u16) implemented
isdigit i32(i32) implemented
iswdigit i32(u16) implemented
isxdigit i32(i32) implemented
iswxdigit i32(u16) implemented
isspace i32(i32) implemented
iswspace i32(u16) implemented
ispunct i32(i32) implemented
iswpunct i32(u16) implemented
isalnum i32(i32) implemented
iswalnum i32(u16) implemented
isgraph i32(i32) implemented
iswgraph i32(u16) implemented
isprint i32(i32) implemented
iswprint i32(u16) implemented
iscntrl i32(i32) implemented
iswcntrl i32(u16) implemented
isblank i32(i32) implemented
iswblank i32(u16) implemented
_isctype i32(i32,i32) implemented
iswctype i32(u16,i32) implemented
__isascii i32(i32) implemented
__toascii i32(i32) implemented
__iscsym i32(i32) implemented
__iscsymf i32(i32) implemented
tolower i32(i32) implemented
toupper i32(i32) implemented
_tolower i32(i32) implemented
_toupper i32(i32) implemented
towlower u16(u16) implemented
towupper u16(u16) implemented
wctype u16(str) implemented
mbrtowc u64(ptr,ptr,u64,ptr) implemented
mbrlen u64(ptr,u64,ptr) implemented
mbtowc i32(ptr,ptr,u64) implemented
mblen i32(ptr,u64) implemented
wcrtomb u64(ptr,u16,ptr) partial
wctomb i32(ptr,u16) implemented
wcrtomb_s i32(ptr,ptr,u64,u16,ptr) partial
wctomb_s i32(ptr,ptr,u64,u16) implemented
btowc u16(i32) implemented
wctob i32(u16) implemented
mbstowcs u64(ptr,ptr,u64) implemented
wcstombs u64(ptr,ptr,u64) implemented
mbsrtowcs u64(ptr,ptr,u64,ptr) partial
wcsrtombs u64(ptr,ptr,u64,ptr) partial
mbstowcs_s i32(ptr,ptr,u64,ptr,u64) implemented
wcstombs_s i32(ptr,ptr,u64,ptr,u64) implemented
qsort void(ptr,u64,u64,ptr) implemented
qsort_s void(ptr,u64,u64,ptr,ptr) implemented
bsearch ptr(ptr,ptr,u64,u64,ptr) implemented
bsearch_s ptr(ptr,ptr,u64,u64,ptr,ptr) implemented
_lfind ptr(ptr,ptr,ptr,u32,ptr) implemented
rand i32() implemented
srand void(u32) implemented
rand_s i32(ptr) implemented
abs i32(i32) implemented
labs i32(i32) implemented
llabs i64(i64) implemented
_abs64 i64(i64) implemented
div u64(i32,i32) implemented
ldiv u64(i32,i32) implemented
lldiv ptr(ptr,i64,i64) implemented
imaxdiv ptr(ptr,i64,i64) implemented
imaxabs i64(i64) implemented
_lfind_s ptr(ptr,ptr,ptr,u64,ptr,ptr) implemented
mbrtoc16 u64(ptr,ptr,u64,ptr) implemented
mbrtoc32 u64(ptr,ptr,u64,ptr) implemented
c16rtomb u64(ptr,u16,ptr) implemented
c32rtomb u64(ptr,u32,ptr) implemented
_byteswap_ushort u16(u16) implemented
_byteswap_ulong u32(u32) implemented
_byteswap_uint64 u64(u64) implemented
_rotl u32(u32,i32) implemented
_rotr u32(u32,i32) implemented
_rotl64 u64(u64,i32) implemented
_rotr64 u64(u64,i32) implemented

module crt_io crt
_open i32(str,i32,i32) partial
_wopen i32(wstr,i32,i32) partial
_sopen i32(str,i32,i32,i32) partial
_wsopen i32(wstr,i32,i32,i32) partial
_sopen_s i32(ptr,str,i32,i32,i32) partial
_wsopen_s i32(ptr,wstr,i32,i32,i32) partial
_creat i32(str,i32) implemented
_close i32(i32) implemented
_eof i32(i32) implemented
_filelength i32(i32) implemented
_commit i32(i32) implemented
_dup i32(i32) implemented
_isatty i32(i32) implemented
_tell i32(i32) implemented
_read i32(i32,ptr,u32) partial
_write i32(i32,ptr,u32) partial
_lseeki64 i64(i32,i64,i32) implemented
_lseek i32(i32,i32,i32) implemented
_telli64 i64(i32) implemented
_filelengthi64 i64(i32) implemented
_chsize i32(i32,i32) implemented
_chsize_s i32(i32,i64) implemented
_dup2 i32(i32,i32) implemented
_setmode i32(i32,i32) implemented
_get_osfhandle i64(i32) implemented
_open_osfhandle i32(i64,i32) implemented
_locking i32(i32,i32,i32) partial
fopen ptr(str,str) partial
_wfopen ptr(wstr,wstr) partial
_fsopen ptr(str,str,i32) partial
_wfsopen ptr(wstr,wstr,i32) partial
fopen_s i32(ptr,str,str) partial
_wfopen_s i32(ptr,wstr,wstr) partial
fclose i32(ptr) implemented
fflush i32(ptr) implemented
_fileno i32(ptr) implemented
feof i32(ptr) implemented
ferror i32(ptr) implemented
clearerr void(ptr) implemented
clearerr_s i32(ptr) implemented
freopen ptr(str,str,ptr) partial
_wfreopen ptr(wstr,wstr,ptr) partial
freopen_s i32(ptr,str,str,ptr) partial
_wfreopen_s i32(ptr,wstr,wstr,ptr) partial
_fdopen ptr(i32,str) partial
_wfdopen ptr(i32,wstr) partial
_flushall i32() implemented
_fcloseall i32() implemented
_getmaxstdio i32() implemented
__acrt_iob_func ptr(u32) implemented
setvbuf i32(ptr,ptr,i32,u64) implemented
setbuf void(ptr,ptr) implemented
_ftelli64 i64(ptr) implemented
ftell i32(ptr) implemented
_fseeki64 i32(ptr,i64,i32) implemented
fseek i32(ptr,i32,i32) implemented
rewind void(ptr) implemented
fgetpos i32(ptr,ptr) implemented
fsetpos i32(ptr,ptr) implemented
fgetc i32(ptr) implemented
getc i32(ptr) implemented
_getw i32(ptr) implemented
getchar i32() implemented
_fgetchar i32() implemented
fgetwc u16(ptr) implemented
getwc u16(ptr) implemented
getwchar u16() implemented
ungetc i32(i32,ptr) implemented
fputc i32(i32,ptr) implemented
putc i32(i32,ptr) implemented
_putw i32(i32,ptr) implemented
ungetwc u16(u16,ptr) implemented
fputwc u16(u16,ptr) implemented
putwc u16(u16,ptr) implemented
putchar i32(i32) implemented
_fputchar i32(i32) implemented
putwchar u16(u16) implemented
fgets ptr(ptr,i32,ptr) implemented
fgetws ptr(ptr,i32,ptr) implemented
gets ptr(ptr) implemented
gets_s ptr(ptr,u64) implemented
_getws_s ptr(ptr,u64) implemented
fputs i32(str,ptr) implemented
fputws i32(wstr,ptr) implemented
puts i32(str) implemented
_putws i32(wstr) implemented
fread u64(ptr,u64,u64,ptr) implemented
fwrite u64(ptr,u64,u64,ptr) implemented
fread_s u64(ptr,u64,u64,u64,ptr) implemented
_lock_file void(ptr) partial
_unlock_file void(ptr) partial
_setmaxstdio i32(i32) partial
__stdio_common_vfprintf i32(u64,ptr,str,ptr,ptr) partial
__stdio_common_vfprintf_s i32(u64,ptr,str,ptr,ptr) partial
__stdio_common_vfwprintf i32(u64,ptr,wstr,ptr,ptr) partial
__stdio_common_vfwprintf_s i32(u64,ptr,wstr,ptr,ptr) partial
__stdio_common_vsprintf i32(u64,ptr,u64,str,ptr,ptr) partial
__stdio_common_vsprintf_s i32(u64,ptr,u64,str,ptr,ptr) partial
__stdio_common_vswprintf i32(u64,ptr,u64,wstr,ptr,ptr) partial
__stdio_common_vswprintf_s i32(u64,ptr,u64,wstr,ptr,ptr) partial
__stdio_common_vsnprintf_s i32(u64,ptr,u64,u64,str,ptr,ptr) partial
__stdio_common_vsnwprintf_s i32(u64,ptr,u64,u64,wstr,ptr,ptr) partial
__stdio_common_vfscanf i32(u64,ptr,str,ptr,ptr) partial
__stdio_common_vfwscanf i32(u64,ptr,wstr,ptr,ptr) partial
__stdio_common_vsscanf i32(u64,ptr,u64,str,ptr,ptr) partial
__stdio_common_vswscanf i32(u64,ptr,u64,wstr,ptr,ptr) partial
remove i32(str) implemented
_wremove i32(wstr) implemented
_unlink i32(str) implemented
_wunlink i32(wstr) implemented
_mkdir i32(str) implemented
_wmkdir i32(wstr) implemented
_rmdir i32(str) implemented
_wrmdir i32(wstr) implemented
_chdir i32(str) implemented
_wchdir i32(wstr) implemented
rename i32(str,str) implemented
_wrename i32(wstr,wstr) implemented
_access i32(str,i32) implemented
_waccess i32(wstr,i32) implemented
_access_s i32(str,i32) implemented
_waccess_s i32(wstr,i32) implemented
_chmod i32(str,i32) implemented
_wchmod i32(wstr,i32) implemented
_umask i32(i32) partial
_umask_s i32(i32,ptr) partial
_getcwd ptr(ptr,i32) implemented
_wgetcwd ptr(ptr,i32) implemented
_getdrive i32() implemented
_fullpath ptr(ptr,str,u64) implemented
_wfullpath ptr(ptr,wstr,u64) implemented
_splitpath void(str,ptr,ptr,ptr,ptr) implemented
_wsplitpath void(wstr,ptr,ptr,ptr,ptr) implemented
_splitpath_s i32(str,ptr,u64,ptr,u64,ptr,u64,ptr,u64) implemented
_wsplitpath_s i32(wstr,ptr,u64,ptr,u64,ptr,u64,ptr,u64) implemented
_makepath void(ptr,str,str,str,str) implemented
_wmakepath void(ptr,wstr,wstr,wstr,wstr) implemented
_makepath_s i32(ptr,u64,str,str,str,str) implemented
_wmakepath_s i32(ptr,u64,wstr,wstr,wstr,wstr) implemented
tmpnam ptr(ptr) implemented
_wtmpnam ptr(ptr) implemented
tmpnam_s i32(ptr,u64) implemented
tmpfile ptr() implemented
tmpfile_s i32(ptr) implemented
_stat64 i32(str,ptr) implemented
_stat64i32 i32(str,ptr) implemented
_stat32 i32(str,ptr) implemented
_wstat64 i32(wstr,ptr) implemented
_wstat64i32 i32(wstr,ptr) implemented
_wstat32 i32(wstr,ptr) implemented
_fstat64 i32(i32,ptr) implemented
_utime64 i32(str,ptr) implemented
_utime32 i32(str,ptr) implemented
_wutime64 i32(wstr,ptr) implemented
_wutime32 i32(wstr,ptr) implemented
_futime64 i32(i32,ptr) implemented
_futime32 i32(i32,ptr) implemented
_cputs i32(str) implemented
_cputws i32(wstr) implemented
_putch i32(i32) implemented
_putwch u16(u16) implemented
_fclose_nolock = ucrtbase.fclose
_fflush_nolock = ucrtbase.fflush
_fgetc_nolock = ucrtbase.fgetc
_fgetwc_nolock = ucrtbase.fgetwc
_fputc_nolock = ucrtbase.fputc
_fputwc_nolock = ucrtbase.fputwc
_fread_nolock = ucrtbase.fread
_fseek_nolock = ucrtbase.fseek
_fseeki64_nolock = ucrtbase._fseeki64
_ftell_nolock = ucrtbase.ftell
_ftelli64_nolock = ucrtbase._ftelli64
_fwrite_nolock = ucrtbase.fwrite
_getc_nolock = ucrtbase.getc
_getwc_nolock = ucrtbase.getwc
_putc_nolock = ucrtbase.putc
_putwc_nolock = ucrtbase.putwc
_ungetc_nolock = ucrtbase.ungetc
_ungetwc_nolock = ucrtbase.ungetwc
_putch_nolock = ucrtbase._putch
_putwch_nolock = ucrtbase._putwch
_fread_nolock_s = ucrtbase.fread_s
_fstat64i32 i32(i32,ptr) implemented
_fstat32 i32(i32,ptr) implemented
_findfirst64 i64(str,ptr) implemented
_findfirst64i32 i64(str,ptr) implemented
_findfirst32 i64(str,ptr) implemented
_findfirst32i64 i64(str,ptr) implemented
_wfindfirst32 i64(wstr,ptr) implemented
_wfindfirst32i64 i64(wstr,ptr) implemented
_wfindfirst64 i64(wstr,ptr) implemented
_wfindfirst64i32 i64(wstr,ptr) implemented
_findnext64 i32(i64,ptr) implemented
_findnext64i32 i32(i64,ptr) implemented
_findnext32 i32(i64,ptr) implemented
_findnext32i64 i32(i64,ptr) implemented
_wfindnext32 i32(i64,ptr) implemented
_wfindnext32i64 i32(i64,ptr) implemented
_wfindnext64 i32(i64,ptr) implemented
_wfindnext64i32 i32(i64,ptr) implemented
_findclose i32(i64) implemented

module crt_math crt
frexp f64(f64,ptr) implemented
modf f64(f64,ptr) implemented
frexpf f32(f32,ptr) implemented
modff f32(f32,ptr) implemented
remquo f64(f64,f64,ptr) implemented
remquof f32(f32,f32,ptr) implemented
nan f64(str) partial
nanf f32(str) partial
_dclass i16(f64) implemented
_ldclass i16(f64) implemented
_fdclass i16(f32) implemented
_dtest i16(ptr) implemented
_fdtest i16(ptr) implemented
_dsign i32(f64) implemented
_ldsign i32(f64) implemented
_finite i32(f64) implemented
_isnan i32(f64) implemented
_finitef i32(f32) implemented
_isnanf i32(f32) implemented
_fpclass i32(f64) implemented
# What the functions of the compiler's own math library end with. Partial: no exception is raised and errno stays.
_except1 f64(u32,i32,f64,f64,u64) partial -
_fdsign i32(f32) implemented
_chgsign f64(f64) implemented
_chgsignf f32(f32) implemented
__fpe_flt_rounds i32() implemented
# What 64-bit programs of newer compilers and .NET's own runtime call for these; 32-bit ones have them in SSE2's registers, see `narrow`.
__libm_sse2_acos f64(f64) host:acos partial https://learn.microsoft.com/en-us/cpp/c-runtime-library/internal-crt-globals-and-functions
__libm_sse2_asin f64(f64) host:asin partial https://learn.microsoft.com/en-us/cpp/c-runtime-library/internal-crt-globals-and-functions
__libm_sse2_atan f64(f64) host:atan partial https://learn.microsoft.com/en-us/cpp/c-runtime-library/internal-crt-globals-and-functions
__libm_sse2_atan2 f64(f64,f64) host:atan2 partial https://learn.microsoft.com/en-us/cpp/c-runtime-library/internal-crt-globals-and-functions
__libm_sse2_cos f64(f64) host:cos partial https://learn.microsoft.com/en-us/cpp/c-runtime-library/internal-crt-globals-and-functions
__libm_sse2_exp f64(f64) host:exp partial https://learn.microsoft.com/en-us/cpp/c-runtime-library/internal-crt-globals-and-functions
__libm_sse2_log f64(f64) host:log partial https://learn.microsoft.com/en-us/cpp/c-runtime-library/internal-crt-globals-and-functions
__libm_sse2_log10 f64(f64) host:log10 partial https://learn.microsoft.com/en-us/cpp/c-runtime-library/internal-crt-globals-and-functions
__libm_sse2_pow f64(f64,f64) host:pow partial https://learn.microsoft.com/en-us/cpp/c-runtime-library/internal-crt-globals-and-functions
__libm_sse2_sin f64(f64) host:sin partial https://learn.microsoft.com/en-us/cpp/c-runtime-library/internal-crt-globals-and-functions
__libm_sse2_tan f64(f64) host:tan partial https://learn.microsoft.com/en-us/cpp/c-runtime-library/internal-crt-globals-and-functions
__libm_sse2_acosf f32(f32) host:acosf partial https://learn.microsoft.com/en-us/cpp/c-runtime-library/internal-crt-globals-and-functions
__libm_sse2_asinf f32(f32) host:asinf partial https://learn.microsoft.com/en-us/cpp/c-runtime-library/internal-crt-globals-and-functions
__libm_sse2_atanf f32(f32) host:atanf partial https://learn.microsoft.com/en-us/cpp/c-runtime-library/internal-crt-globals-and-functions
__libm_sse2_cosf f32(f32) host:cosf partial https://learn.microsoft.com/en-us/cpp/c-runtime-library/internal-crt-globals-and-functions
__libm_sse2_expf f32(f32) host:expf partial https://learn.microsoft.com/en-us/cpp/c-runtime-library/internal-crt-globals-and-functions
__libm_sse2_log10f f32(f32) host:log10f partial https://learn.microsoft.com/en-us/cpp/c-runtime-library/internal-crt-globals-and-functions
__libm_sse2_logf f32(f32) host:logf partial https://learn.microsoft.com/en-us/cpp/c-runtime-library/internal-crt-globals-and-functions
__libm_sse2_powf f32(f32,f32) host:powf partial https://learn.microsoft.com/en-us/cpp/c-runtime-library/internal-crt-globals-and-functions
__libm_sse2_sinf f32(f32) host:sinf partial https://learn.microsoft.com/en-us/cpp/c-runtime-library/internal-crt-globals-and-functions
__libm_sse2_tanf f32(f32) host:tanf partial https://learn.microsoft.com/en-us/cpp/c-runtime-library/internal-crt-globals-and-functions
sin f64(f64) host partial
sinf f32(f32) host partial
cos f64(f64) host partial
cosf f32(f32) host partial
tan f64(f64) host partial
tanf f32(f32) host partial
asin f64(f64) host partial
asinf f32(f32) host partial
acos f64(f64) host partial
acosf f32(f32) host partial
atan f64(f64) host partial
atanf f32(f32) host partial
sinh f64(f64) host partial
sinhf f32(f32) host partial
cosh f64(f64) host partial
coshf f32(f32) host partial
tanh f64(f64) host partial
tanhf f32(f32) host partial
asinh f64(f64) host partial
asinhf f32(f32) host partial
asinhl f64(f64) host:asinh partial
acosh f64(f64) host partial
acoshf f32(f32) host partial
acoshl f64(f64) host:acosh partial
atanh f64(f64) host partial
atanhf f32(f32) host partial
atanhl f64(f64) host:atanh partial
exp f64(f64) host partial
expf f32(f32) host partial
exp2 f64(f64) host partial
exp2f f32(f32) host partial
exp2l f64(f64) host:exp2 partial
expm1 f64(f64) host partial
expm1f f32(f32) host partial
expm1l f64(f64) host:expm1 partial
log f64(f64) host partial
logf f32(f32) host partial
log10 f64(f64) host partial
log10f f32(f32) host partial
log1p f64(f64) host partial
log1pf f32(f32) host partial
log1pl f64(f64) host:log1p partial
log2 f64(f64) host partial
log2f f32(f32) host partial
log2l f64(f64) host:log2 partial
logb f64(f64) host partial
logbf f32(f32) host partial
logbl f64(f64) host:logb partial
sqrt f64(f64) host implemented
sqrtf f32(f32) host implemented
cbrt f64(f64) host partial
cbrtf f32(f32) host partial
cbrtl f64(f64) host:cbrt partial
ceil f64(f64) host implemented
ceilf f32(f32) host implemented
floor f64(f64) host implemented
floorf f32(f32) host implemented
trunc f64(f64) host implemented
truncf f32(f32) host implemented
truncl f64(f64) host:trunc implemented
round f64(f64) host implemented
roundf f32(f32) host implemented
roundl f64(f64) host:round implemented
rint f64(f64) host implemented
rintf f32(f32) host implemented
rintl f64(f64) host:rint implemented
nearbyint f64(f64) host implemented
nearbyintf f32(f32) host implemented
nearbyintl f64(f64) host:nearbyint implemented
fabs f64(f64) host implemented
fabsf f32(f32) host implemented
erf f64(f64) host partial
erff f32(f32) host partial
erfl f64(f64) host:erf partial
erfc f64(f64) host partial
erfcf f32(f32) host partial
erfcl f64(f64) host:erfc partial
tgamma f64(f64) host partial
tgammaf f32(f32) host partial
tgammal f64(f64) host:tgamma partial
lgamma f64(f64) host partial
lgammaf f32(f32) host partial
lgammal f64(f64) host:lgamma partial
pow f64(f64,f64) host partial
powf f32(f32,f32) host partial
atan2 f64(f64,f64) host partial
atan2f f32(f32,f32) host partial
hypot f64(f64,f64) host partial
hypotf f32(f32,f32) host partial
fmod f64(f64,f64) host implemented
fmodf f32(f32,f32) host implemented
remainder f64(f64,f64) host implemented
remainderf f32(f32,f32) host implemented
remainderl f64(f64,f64) host:remainder implemented
copysign f64(f64,f64) host implemented
copysignf f32(f32,f32) host implemented
copysignl f64(f64,f64) host:copysign implemented
nextafter f64(f64,f64) host implemented
nextafterf f32(f32,f32) host implemented
nextafterl f64(f64,f64) host:nextafter implemented
fmax f64(f64,f64) host implemented
fmaxf f32(f32,f32) host implemented
fmaxl f64(f64,f64) host:fmax implemented
fmin f64(f64,f64) host implemented
fminf f32(f32,f32) host implemented
fminl f64(f64,f64) host:fmin implemented
fdim f64(f64,f64) host partial
fdimf f32(f32,f32) host partial
fdiml f64(f64,f64) host:fdim partial
fma f64(f64,f64,f64) host partial
fmaf f32(f32,f32,f32) host partial
fmal f64(f64,f64,f64) host:fma partial
ldexp f64(f64,i32) host:ldexp partial
scalbn f64(f64,i32) host:ldexp partial
scalbnf f32(f32,i32) host:ldexpf partial
ldexpf f32(f32,i32) host partial
scalbln f64(f64,i32) host:ldexp partial
scalblnf f32(f32,i32) host:ldexpf partial
ilogb i32(f64) host partial
ilogbf i32(f32) host partial
lround i32(f64) host partial
lrint i32(f64) host partial
lroundf i32(f32) host partial
lrintf i32(f32) host partial
llround i64(f64) host partial
llrint i64(f64) host partial
llroundf i64(f32) host partial
llrintf i64(f32) host partial
_copysign f64(f64,f64) host:copysign implemented
_copysignf f32(f32,f32) host:copysignf implemented
_hypot f64(f64,f64) host:hypot partial
_hypotf f32(f32,f32) host:hypotf partial
_nextafter f64(f64,f64) host:nextafter implemented
_logb f64(f64) host:logb partial
_scalb f64(f64,i32) host:ldexp partial
_j0 f64(f64) host:j0 partial
_j1 f64(f64) host:j1 partial
_jn f64(i32,f64) host:jn partial
_y0 f64(f64) host:y0 partial
_y1 f64(f64) host:y1 partial
_yn f64(i32,f64) host:yn partial

module crt_time crt
_localtime64 ptr(ptr) implemented
_localtime32 ptr(ptr) implemented
_gmtime64 ptr(ptr) implemented
_gmtime32 ptr(ptr) implemented
_localtime64_s i32(ptr,ptr) implemented
_localtime32_s i32(ptr,ptr) implemented
_gmtime64_s i32(ptr,ptr) implemented
_gmtime32_s i32(ptr,ptr) implemented
_time64 i64(ptr) implemented
_time32 i32(ptr) implemented
clock i32() implemented
_difftime64 f64(i64,i64) implemented
_difftime32 f64(i32,i32) implemented
_mktime64 i64(ptr) implemented
_mkgmtime64 i64(ptr) implemented
_mktime32 i32(ptr) implemented
_mkgmtime32 i32(ptr) implemented
asctime ptr(ptr) implemented
_wasctime ptr(ptr) implemented
_ctime64 ptr(ptr) implemented
_ctime32 ptr(ptr) implemented
_wctime32 ptr(ptr) implemented
_ctime32_s i32(ptr,u64,ptr) implemented
_wctime32_s i32(ptr,u64,ptr) implemented
_wctime64 ptr(ptr) implemented
asctime_s i32(ptr,u64,ptr) implemented
_wasctime_s i32(ptr,u64,ptr) implemented
_ctime64_s i32(ptr,u64,ptr) implemented
_wctime64_s i32(ptr,u64,ptr) implemented
strftime u64(ptr,u64,str,ptr) partial
wcsftime u64(ptr,u64,wstr,ptr) partial
_tzset void() partial
__timezone ptr() partial
__daylight ptr() partial
__dstbias ptr() partial
__tzname ptr() partial
_get_timezone i32(ptr) partial
_get_daylight i32(ptr) partial
_get_dstbias i32(ptr) partial
_get_tzname i32(ptr,ptr,u64,i32) partial
_ftime32 void(ptr) implemented
_ftime32_s i32(ptr) implemented
_ftime64 void(ptr) implemented
_ftime64_s i32(ptr) implemented
_timespec64_get i32(ptr,i32) implemented
_strdate ptr(ptr) implemented
_strtime ptr(ptr) implemented

module cxxrt crt
__AdjustPointer ptr(ptr,ptr) implemented
_Getdays ptr() implemented
_Getmonths ptr() implemented
_W_Getdays ptr() implemented
_W_Getmonths ptr() implemented
_Gettnames ptr() partial
_W_Gettnames ptr() partial
_Strftime u64(ptr,u64,ptr,ptr,ptr) partial
_Wcsftime u64(ptr,u64,ptr,ptr,ptr) partial
_lock_locales void() implemented
_unlock_locales void() implemented
__strncnt u64(ptr,u64) implemented
_get_stream_buffer_pointers i32(ptr,ptr,ptr,ptr) partial
_ismbblead i32(i32) implemented
eptr_create void(ptr) implemented -
eptr_destroy void(ptr) implemented -
eptr_copy void(ptr,ptr) implemented -
eptr_assign void(ptr,ptr) implemented -
eptr_compare bool(ptr,ptr) implemented -
eptr_to_bool bool(ptr) implemented -
eptr_swap void(ptr,ptr) implemented -
eptr_current void(ptr) implemented -
eptr_copy_exception void(ptr,ptr,ptr) implemented -
eptr_rethrow void(ptr) implemented -
cs_new ptr(ptr) implemented -
cs_end void(ptr) implemented -
cs_lock void(ptr) implemented -
cs_try_lock bool(ptr) implemented -
cs_try_lock_for bool(ptr,u32) implemented -
cs_unlock void(ptr) implemented -
scoped_new ptr(ptr,ptr) implemented -
scoped_end void(ptr) implemented -
spin_new ptr(ptr,ptr) implemented -
spin_end void(ptr) implemented -
spin_once bool(ptr) implemented -
yield_now void() implemented -
cv_new ptr(ptr) implemented -
cv_end void(ptr) implemented -
cv_wait void(ptr,ptr) implemented -
cv_wait_for bool(ptr,ptr,u32) implemented -
cv_notify_one void(ptr) implemented -
cv_notify_all void(ptr) implemented -
event_new ptr(ptr) implemented -
event_end void(ptr) implemented -
event_set void(ptr) implemented -
event_reset void(ptr) implemented -
event_wait u64(ptr,u32) implemented -
concrt_alloc ptr(u64) implemented -
concrt_free void(ptr) implemented -
virtual_processors u32() implemented -
not_canceling bool() implemented -
concrt_log2 u32(u64) implemented -
schedule void(ptr,ptr) partial -
trace_agents void() implemented -
nothing void() implemented -
crt_debugger_hook void(i32) implemented -
clean_type_names void(ptr) implemented -
crt_lcmap_a i32(ptr,ptr,u32,ptr,i32,ptr,i32,i32,i32) partial -
crt_compare_a i32(ptr,ptr,u32,ptr,i32,ptr,i32,i32) partial -

module vcrt crt
__intrinsic_setjmp i32(ptr,ptr) implemented
__intrinsic_setjmpex i32(ptr,ptr) implemented
longjmp void(ptr,i32) implemented
_CxxThrowException void(ptr,ptr) implemented
__CxxFrameHandler i32(ptr,ptr,ptr,ptr) implemented
__CxxFrameHandler2 i32(ptr,ptr,ptr,ptr) implemented
__CxxFrameHandler3 i32(ptr,ptr,ptr,ptr) implemented
__DestructExceptionObject void(ptr) implemented
__C_specific_handler_noexcept u32(ptr,ptr,ptr,ptr) implemented -
__std_exception_copy void(ptr,ptr) implemented
__std_exception_destroy void(ptr) implemented
__std_type_info_compare i32(ptr,ptr) implemented
__std_type_info_hash u64(ptr) implemented
__std_type_info_name ptr(ptr,ptr) partial
__std_type_info_destroy_list void(ptr) partial
__std_terminate void() implemented
__current_exception ptr() implemented
__current_exception_context ptr() implemented
__processing_throw ptr() partial
__uncaught_exception bool() implemented
__uncaught_exceptions i32() implemented
_set_se_translator ptr(ptr) implemented
_is_exception_typeof i32(ptr,ptr) partial

# What the API set api-ms-win-crt-private has beside its own.
__C_specific_handler = ntdll.__C_specific_handler

module crt_text crt
_iswalpha_l i32(u16,ptr) partial
_iswcntrl_l i32(u16,ptr) partial
_iswdigit_l i32(u16,ptr) partial
_iswlower_l i32(u16,ptr) partial
_iswprint_l i32(u16,ptr) partial
_iswpunct_l i32(u16,ptr) partial
_iswspace_l i32(u16,ptr) partial
_iswupper_l i32(u16,ptr) partial
_iswxdigit_l i32(u16,ptr) partial
_tolower_l i32(i32,ptr) partial
_toupper_l i32(i32,ptr) partial
_towlower_l u16(u16,ptr) partial
_towupper_l u16(u16,ptr) partial
_mbtowc_l i32(ptr,ptr,u64,ptr) partial
_strcoll_l i32(str,str,ptr) partial
_wcscoll_l i32(wstr,wstr,ptr) partial
_strxfrm_l u64(ptr,str,u64,ptr) partial
_wcsxfrm_l u64(ptr,wstr,u64,ptr) partial
_strtod_l f64(ptr,ptr,ptr) partial
_create_locale ptr(i32,str) partial
_free_locale void(ptr) implemented

module crt_time crt
_strftime_l u64(ptr,u64,str,ptr,ptr) partial

module conio crt
_getch i32() implemented
_getwch u16() implemented
_getche i32() implemented
_getwche u16() implemented
_kbhit i32() implemented
_ungetch i32(i32) implemented
_ungetwch u16(u16) implemented
_cgets_s i32(ptr,u64,ptr) implemented
_cgetws_s i32(ptr,u64,ptr) implemented
_getch_nolock = ucrtbase._getch
_getwch_nolock = ucrtbase._getwch
_getche_nolock = ucrtbase._getche
_getwche_nolock = ucrtbase._getwche
_ungetch_nolock = ucrtbase._ungetch
_ungetwch_nolock = ucrtbase._ungetwch
# The names that the API sets' private forms have: the same functions.
_calloc_base = ucrtbase.calloc
_free_base = ucrtbase.free
_malloc_base = ucrtbase.malloc
_realloc_base = ucrtbase.realloc
_o__Getdays = ucrtbase._Getdays
_o__ctime32 = ucrtbase._ctime32
_o__ctime64 = ucrtbase._ctime64
_o__wctime32 = ucrtbase._wctime32
_o__ctime32_s = ucrtbase._ctime32_s
_o__wctime32_s = ucrtbase._wctime32_s
_o__Getmonths = ucrtbase._Getmonths
_o__Gettnames = ucrtbase._Gettnames
_o__Strftime = ucrtbase._Strftime
_o__W_Getdays = ucrtbase._W_Getdays
_o__W_Getmonths = ucrtbase._W_Getmonths
_o__W_Gettnames = ucrtbase._W_Gettnames
_o__Wcsftime = ucrtbase._Wcsftime
_o____lc_codepage_func = ucrtbase.___lc_codepage_func
_o____lc_collate_cp_func = ucrtbase.___lc_collate_cp_func
_o____lc_locale_name_func = ucrtbase.___lc_locale_name_func
_o____mb_cur_max_func = ucrtbase.___mb_cur_max_func
_o___acrt_iob_func = ucrtbase.__acrt_iob_func
_o___daylight = ucrtbase.__daylight
_o___dstbias = ucrtbase.__dstbias
_o___fpe_flt_rounds = ucrtbase.__fpe_flt_rounds
_o___p___argc = ucrtbase.__p___argc
_o___p___argv = ucrtbase.__p___argv
_o___p___wargv = ucrtbase.__p___wargv
_o___p__acmdln = ucrtbase.__p__acmdln
_o___p__commode = ucrtbase.__p__commode
_o___p__environ = ucrtbase.__p__environ
_o___p__fmode = ucrtbase.__p__fmode
_o___p__pgmptr = ucrtbase.__p__pgmptr
_o___p__wcmdln = ucrtbase.__p__wcmdln
_o___p__wenviron = ucrtbase.__p__wenviron
_o___p__wpgmptr = ucrtbase.__p__wpgmptr
_o___pctype_func = ucrtbase.__pctype_func
_o___std_exception_copy = ucrtbase.__std_exception_copy
_o___std_exception_destroy = ucrtbase.__std_exception_destroy
_o___std_type_info_destroy_list = ucrtbase.__std_type_info_destroy_list
_o___std_type_info_name = ucrtbase.__std_type_info_name
_o___stdio_common_vfprintf = ucrtbase.__stdio_common_vfprintf
_o___stdio_common_vfprintf_s = ucrtbase.__stdio_common_vfprintf_s
_o___stdio_common_vfscanf = ucrtbase.__stdio_common_vfscanf
_o___stdio_common_vfwprintf = ucrtbase.__stdio_common_vfwprintf
_o___stdio_common_vfwprintf_s = ucrtbase.__stdio_common_vfwprintf_s
_o___stdio_common_vfwscanf = ucrtbase.__stdio_common_vfwscanf
_o___stdio_common_vsnprintf_s = ucrtbase.__stdio_common_vsnprintf_s
_o___stdio_common_vsnwprintf_s = ucrtbase.__stdio_common_vsnwprintf_s
_o___stdio_common_vsprintf = ucrtbase.__stdio_common_vsprintf
_o___stdio_common_vsprintf_s = ucrtbase.__stdio_common_vsprintf_s
_o___stdio_common_vsscanf = ucrtbase.__stdio_common_vsscanf
_o___stdio_common_vswprintf = ucrtbase.__stdio_common_vswprintf
_o___stdio_common_vswprintf_s = ucrtbase.__stdio_common_vswprintf_s
_o___stdio_common_vswscanf = ucrtbase.__stdio_common_vswscanf
_o___timezone = ucrtbase.__timezone
_o___tzname = ucrtbase.__tzname
_o__access = ucrtbase._access
_o__access_s = ucrtbase._access_s
_o__aligned_free = ucrtbase._aligned_free
_o__aligned_malloc = ucrtbase._aligned_malloc
_o__aligned_msize = ucrtbase._aligned_msize
_o__aligned_offset_malloc = ucrtbase._aligned_offset_malloc
_o__aligned_offset_realloc = ucrtbase._aligned_offset_realloc
_o__aligned_offset_recalloc = ucrtbase._aligned_offset_recalloc
_o__aligned_realloc = ucrtbase._aligned_realloc
_o__aligned_recalloc = ucrtbase._aligned_recalloc
_o__atoi64 = ucrtbase._atoi64
_o__beginthread = ucrtbase._beginthread
_o__beginthreadex = ucrtbase._beginthreadex
_o__callnewh = ucrtbase._callnewh
_o__calloc_base = ucrtbase.calloc
_o__cexit = ucrtbase._cexit
_o__cgets_s = ucrtbase._cgets_s
_o__cgetws_s = ucrtbase._cgetws_s
_o__chdir = ucrtbase._chdir
_o__chmod = ucrtbase._chmod
_o__chsize = ucrtbase._chsize
_o__chsize_s = ucrtbase._chsize_s
_o__close = ucrtbase._close
_o__commit = ucrtbase._commit
_o__configthreadlocale = ucrtbase._configthreadlocale
_o__configure_narrow_argv = ucrtbase._configure_narrow_argv
_o__configure_wide_argv = ucrtbase._configure_wide_argv
_o__controlfp_s = ucrtbase._controlfp_s
_o__cputs = ucrtbase._cputs
_o__cputws = ucrtbase._cputws
_o__creat = ucrtbase._creat
_o__create_locale = ucrtbase._create_locale
_o__crt_atexit = ucrtbase._crt_atexit
_o__ctime64_s = ucrtbase._ctime64_s
_o__cwait = ucrtbase._cwait
_o__dclass = ucrtbase._dclass
_o__difftime32 = ucrtbase._difftime32
_o__difftime64 = ucrtbase._difftime64
_o__dsign = ucrtbase._dsign
_o__dtest = ucrtbase._dtest
_o__dup = ucrtbase._dup
_o__dup2 = ucrtbase._dup2
_o__dupenv_s = ucrtbase._dupenv_s
_o__endthread = ucrtbase._endthread
_o__endthreadex = ucrtbase._endthreadex
_o__eof = ucrtbase._eof
_o__errno = ucrtbase._errno
_o__execute_onexit_table = ucrtbase._execute_onexit_table
_o__execv = ucrtbase._execv
_o__execve = ucrtbase._execve
_o__execvp = ucrtbase._execvp
_o__execvpe = ucrtbase._execvpe
_o__exit = ucrtbase._exit
_o__expand = ucrtbase._expand
_o__fclose_nolock = ucrtbase._fclose_nolock
_o__fcloseall = ucrtbase._fcloseall
_o__fdclass = ucrtbase._fdclass
_o__fdopen = ucrtbase._fdopen
_o__fdsign = ucrtbase._fdsign
_o__fflush_nolock = ucrtbase._fflush_nolock
_o__fgetc_nolock = ucrtbase._fgetc_nolock
_o__fgetchar = ucrtbase._fgetchar
_o__fgetwc_nolock = ucrtbase._fgetwc_nolock
_o__filelength = ucrtbase._filelength
_o__filelengthi64 = ucrtbase._filelengthi64
_o__fileno = ucrtbase._fileno
_o__findclose = ucrtbase._findclose
_o__findfirst32 = ucrtbase._findfirst32
_o__findfirst64 = ucrtbase._findfirst64
_o__findfirst64i32 = ucrtbase._findfirst64i32
_o__findnext32 = ucrtbase._findnext32
_o__findnext64 = ucrtbase._findnext64
_o__findnext64i32 = ucrtbase._findnext64i32
_o__flushall = ucrtbase._flushall
_o__fpclass = ucrtbase._fpclass
_o__fputc_nolock = ucrtbase._fputc_nolock
_o__fputchar = ucrtbase._fputchar
_o__fputwc_nolock = ucrtbase._fputwc_nolock
_o__fread_nolock = ucrtbase._fread_nolock
_o__fread_nolock_s = ucrtbase._fread_nolock_s
_o__free_base = ucrtbase.free
_o__free_locale = ucrtbase._free_locale
_o__fseek_nolock = ucrtbase._fseek_nolock
_o__fseeki64 = ucrtbase._fseeki64
_o__fseeki64_nolock = ucrtbase._fseeki64_nolock
_o__fsopen = ucrtbase._fsopen
_o__fstat32 = ucrtbase._fstat32
_o__fstat64 = ucrtbase._fstat64
_o__fstat64i32 = ucrtbase._fstat64i32
_o__ftell_nolock = ucrtbase._ftell_nolock
_o__ftelli64 = ucrtbase._ftelli64
_o__ftelli64_nolock = ucrtbase._ftelli64_nolock
_o__ftime64 = ucrtbase._ftime64
_o__ftime64_s = ucrtbase._ftime64_s
_o__fullpath = ucrtbase._fullpath
_o__futime32 = ucrtbase._futime32
_o__futime64 = ucrtbase._futime64
_o__fwrite_nolock = ucrtbase._fwrite_nolock
_o__get_daylight = ucrtbase._get_daylight
_o__get_doserrno = ucrtbase._get_doserrno
_o__get_dstbias = ucrtbase._get_dstbias
_o__get_errno = ucrtbase._get_errno
_o__get_fmode = ucrtbase._get_fmode
_o__get_heap_handle = ucrtbase._get_heap_handle
_o__get_initial_narrow_environment = ucrtbase._get_initial_narrow_environment
_o__get_initial_wide_environment = ucrtbase._get_initial_wide_environment
_o__get_invalid_parameter_handler = ucrtbase._get_invalid_parameter_handler
_o__get_narrow_winmain_command_line = ucrtbase._get_narrow_winmain_command_line
_o__get_osfhandle = ucrtbase._get_osfhandle
_o__get_pgmptr = ucrtbase._get_pgmptr
_o__get_stream_buffer_pointers = ucrtbase._get_stream_buffer_pointers
_o__get_terminate = ucrtbase._get_terminate
_o__get_thread_local_invalid_parameter_handler = ucrtbase._get_thread_local_invalid_parameter_handler
_o__get_timezone = ucrtbase._get_timezone
_o__get_tzname = ucrtbase._get_tzname
_o__get_wide_winmain_command_line = ucrtbase._get_wide_winmain_command_line
_o__get_wpgmptr = ucrtbase._get_wpgmptr
_o__getc_nolock = ucrtbase._getc_nolock
_o__getch = ucrtbase._getch
_o__getch_nolock = ucrtbase._getch_nolock
_o__getche = ucrtbase._getche
_o__getche_nolock = ucrtbase._getche_nolock
_o__getcwd = ucrtbase._getcwd
_o__getdrive = ucrtbase._getdrive
_o__getw = ucrtbase._getw
_o__getwc_nolock = ucrtbase._getwc_nolock
_o__getwch = ucrtbase._getwch
_o__getwch_nolock = ucrtbase._getwch_nolock
_o__getwche = ucrtbase._getwche
_o__getwche_nolock = ucrtbase._getwche_nolock
_o__getws_s = ucrtbase._getws_s
_o__gmtime32 = ucrtbase._gmtime32
_o__gmtime32_s = ucrtbase._gmtime32_s
_o__gmtime64 = ucrtbase._gmtime64
_o__gmtime64_s = ucrtbase._gmtime64_s
_o__heapchk = ucrtbase._heapchk
_o__heapmin = ucrtbase._heapmin
_o__hypot = ucrtbase._hypot
_o__hypotf = ucrtbase._hypotf
_o__i64toa = ucrtbase._i64toa
_o__i64toa_s = ucrtbase._i64toa_s
_o__i64tow = ucrtbase._i64tow
_o__i64tow_s = ucrtbase._i64tow_s
_o__initialize_narrow_environment = ucrtbase._initialize_narrow_environment
_o__initialize_onexit_table = ucrtbase._initialize_onexit_table
_o__initialize_wide_environment = ucrtbase._initialize_wide_environment
_o__invalid_parameter_noinfo = ucrtbase._invalid_parameter_noinfo
_o__invalid_parameter_noinfo_noreturn = ucrtbase._invalid_parameter_noinfo_noreturn
_o__isatty = ucrtbase._isatty
_o__isctype = ucrtbase._isctype
_o__ismbblead = ucrtbase._ismbblead
_o__itoa = ucrtbase._itoa
_o__itoa_s = ucrtbase._itoa_s
_o__itow = ucrtbase._itow
_o__itow_s = ucrtbase._itow_s
_o__j0 = ucrtbase._j0
_o__j1 = ucrtbase._j1
_o__jn = ucrtbase._jn
_o__kbhit = ucrtbase._kbhit
_o__ldclass = ucrtbase._ldclass
_o__ldsign = ucrtbase._ldsign
_o__lfind = ucrtbase._lfind
_o__lfind_s = ucrtbase._lfind_s
_o__localtime32 = ucrtbase._localtime32
_o__localtime32_s = ucrtbase._localtime32_s
_o__localtime64 = ucrtbase._localtime64
_o__localtime64_s = ucrtbase._localtime64_s
_o__lock_file = ucrtbase._lock_file
_o__locking = ucrtbase._locking
_o__logb = ucrtbase._logb
_o__lseek = ucrtbase._lseek
_o__lseeki64 = ucrtbase._lseeki64
_o__ltoa = ucrtbase._ltoa
_o__ltoa_s = ucrtbase._ltoa_s
_o__ltow = ucrtbase._ltow
_o__ltow_s = ucrtbase._ltow_s
_o__makepath = ucrtbase._makepath
_o__makepath_s = ucrtbase._makepath_s
_o__malloc_base = ucrtbase.malloc
_o__mbtowc_l = ucrtbase._mbtowc_l
_o__memicmp = ucrtbase._memicmp
_o__mkdir = ucrtbase._mkdir
_o__mkgmtime32 = ucrtbase._mkgmtime32
_o__mkgmtime64 = ucrtbase._mkgmtime64
_o__mktime32 = ucrtbase._mktime32
_o__mktime64 = ucrtbase._mktime64
_o__msize = ucrtbase._msize
_o__nextafter = ucrtbase._nextafter
_o__open_osfhandle = ucrtbase._open_osfhandle
_o__pclose = ucrtbase._pclose
_o__pipe = ucrtbase._pipe
_o__popen = ucrtbase._popen
_o__purecall = ucrtbase._purecall
_o__putc_nolock = ucrtbase._putc_nolock
_o__putch = ucrtbase._putch
_o__putch_nolock = ucrtbase._putch_nolock
_o__putenv = ucrtbase._putenv
_o__putenv_s = ucrtbase._putenv_s
_o__putw = ucrtbase._putw
_o__putwc_nolock = ucrtbase._putwc_nolock
_o__putwch = ucrtbase._putwch
_o__putwch_nolock = ucrtbase._putwch_nolock
_o__putws = ucrtbase._putws
_o__read = ucrtbase._read
_o__realloc_base = ucrtbase.realloc
_o__recalloc = ucrtbase._recalloc
_o__register_onexit_function = ucrtbase._register_onexit_function
_o__resetstkoflw = ucrtbase._resetstkoflw
_o__rmdir = ucrtbase._rmdir
_o__scalb = ucrtbase._scalb
_o__seh_filter_dll = ucrtbase._seh_filter_dll
_o__seh_filter_exe = ucrtbase._seh_filter_exe
_o__set_abort_behavior = ucrtbase._set_abort_behavior
_o__set_app_type = ucrtbase._set_app_type
_o__set_doserrno = ucrtbase._set_doserrno
_o__set_errno = ucrtbase._set_errno
_o__set_fmode = ucrtbase._set_fmode
_o__set_invalid_parameter_handler = ucrtbase._set_invalid_parameter_handler
_o__set_new_handler = ucrtbase._set_new_handler
_o__set_new_mode = ucrtbase._set_new_mode
_o__set_thread_local_invalid_parameter_handler = ucrtbase._set_thread_local_invalid_parameter_handler
_o__setmode = ucrtbase._setmode
_o__sopen = ucrtbase._sopen
_o__sopen_s = ucrtbase._sopen_s
_o__spawnv = ucrtbase._spawnv
_o__spawnve = ucrtbase._spawnve
_o__spawnvp = ucrtbase._spawnvp
_o__spawnvpe = ucrtbase._spawnvpe
_o__splitpath = ucrtbase._splitpath
_o__splitpath_s = ucrtbase._splitpath_s
_o__stat32 = ucrtbase._stat32
_o__stat64 = ucrtbase._stat64
_o__stat64i32 = ucrtbase._stat64i32
_o__strcoll_l = ucrtbase._strcoll_l
_o__strdate = ucrtbase._strdate
_o__strdup = ucrtbase._strdup
_o__strftime_l = ucrtbase._strftime_l
_o__stricmp = ucrtbase._stricmp
_o__stricoll = ucrtbase._stricoll
_o__strlwr = ucrtbase._strlwr
_o__strlwr_s = ucrtbase._strlwr_s
_o__strncoll = ucrtbase._strncoll
_o__strnicmp = ucrtbase._strnicmp
_o__strnicoll = ucrtbase._strnicoll
_o__strtime = ucrtbase._strtime
_o__strtod_l = ucrtbase._strtod_l
_o__strtoi64 = ucrtbase._strtoi64
_o__strtoui64 = ucrtbase._strtoui64
_o__strupr = ucrtbase._strupr
_o__strupr_s = ucrtbase._strupr_s
_o__strxfrm_l = ucrtbase._strxfrm_l
_o__swab = ucrtbase._swab
_o__tell = ucrtbase._tell
_o__telli64 = ucrtbase._telli64
_o__timespec64_get = ucrtbase._timespec64_get
_o__tolower = ucrtbase._tolower
_o__tolower_l = ucrtbase._tolower_l
_o__toupper = ucrtbase._toupper
_o__toupper_l = ucrtbase._toupper_l
_o__towlower_l = ucrtbase._towlower_l
_o__towupper_l = ucrtbase._towupper_l
_o__tzset = ucrtbase._tzset
_o__ui64toa = ucrtbase._ui64toa
_o__ui64toa_s = ucrtbase._ui64toa_s
_o__ui64tow = ucrtbase._ui64tow
_o__ui64tow_s = ucrtbase._ui64tow_s
_o__ultoa = ucrtbase._ultoa
_o__ultoa_s = ucrtbase._ultoa_s
_o__ultow = ucrtbase._ultow
_o__ultow_s = ucrtbase._ultow_s
_o__umask = ucrtbase._umask
_o__umask_s = ucrtbase._umask_s
_o__ungetc_nolock = ucrtbase._ungetc_nolock
_o__ungetch = ucrtbase._ungetch
_o__ungetch_nolock = ucrtbase._ungetch_nolock
_o__ungetwc_nolock = ucrtbase._ungetwc_nolock
_o__ungetwch = ucrtbase._ungetwch
_o__ungetwch_nolock = ucrtbase._ungetwch_nolock
_o__unlink = ucrtbase._unlink
_o__unlock_file = ucrtbase._unlock_file
_o__utime32 = ucrtbase._utime32
_o__utime64 = ucrtbase._utime64
_o__waccess = ucrtbase._waccess
_o__waccess_s = ucrtbase._waccess_s
_o__wasctime = ucrtbase._wasctime
_o__wasctime_s = ucrtbase._wasctime_s
_o__wchdir = ucrtbase._wchdir
_o__wchmod = ucrtbase._wchmod
_o__wcscoll_l = ucrtbase._wcscoll_l
_o__wcsdup = ucrtbase._wcsdup
_o__wcserror = ucrtbase._wcserror
_o__wcsicmp = ucrtbase._wcsicmp
_o__wcsicoll = ucrtbase._wcsicoll
_o__wcslwr = ucrtbase._wcslwr
_o__wcslwr_s = ucrtbase._wcslwr_s
_o__wcsncoll = ucrtbase._wcsncoll
_o__wcsnicmp = ucrtbase._wcsnicmp
_o__wcsnicoll = ucrtbase._wcsnicoll
_o__wcsnset = ucrtbase._wcsnset
_o__wcsset = ucrtbase._wcsset
_o__wcstoi64 = ucrtbase._wcstoi64
_o__wcstoui64 = ucrtbase._wcstoui64
_o__wcsupr = ucrtbase._wcsupr
_o__wcsupr_s = ucrtbase._wcsupr_s
_o__wcsxfrm_l = ucrtbase._wcsxfrm_l
_o__wctime64 = ucrtbase._wctime64
_o__wctime64_s = ucrtbase._wctime64_s
_o__wdupenv_s = ucrtbase._wdupenv_s
_o__wexecv = ucrtbase._wexecv
_o__wexecve = ucrtbase._wexecve
_o__wexecvp = ucrtbase._wexecvp
_o__wexecvpe = ucrtbase._wexecvpe
_o__wfdopen = ucrtbase._wfdopen
_o__wfindfirst64 = ucrtbase._wfindfirst64
_o__wfindfirst64i32 = ucrtbase._wfindfirst64i32
_o__wfindnext64 = ucrtbase._wfindnext64
_o__wfindnext64i32 = ucrtbase._wfindnext64i32
_o__wfopen = ucrtbase._wfopen
_o__wfopen_s = ucrtbase._wfopen_s
_o__wfreopen = ucrtbase._wfreopen
_o__wfreopen_s = ucrtbase._wfreopen_s
_o__wfsopen = ucrtbase._wfsopen
_o__wfullpath = ucrtbase._wfullpath
_o__wgetcwd = ucrtbase._wgetcwd
_o__wgetenv = ucrtbase._wgetenv
_o__wgetenv_s = ucrtbase._wgetenv_s
_o__wmakepath = ucrtbase._wmakepath
_o__wmakepath_s = ucrtbase._wmakepath_s
_o__wmkdir = ucrtbase._wmkdir
_o__wpopen = ucrtbase._wpopen
_o__wputenv = ucrtbase._wputenv
_o__wputenv_s = ucrtbase._wputenv_s
_o__wremove = ucrtbase._wremove
_o__wrename = ucrtbase._wrename
_o__write = ucrtbase._write
_o__wrmdir = ucrtbase._wrmdir
_o__wsetlocale = ucrtbase._wsetlocale
_o__wsopen_s = ucrtbase._wsopen_s
_o__wspawnv = ucrtbase._wspawnv
_o__wspawnve = ucrtbase._wspawnve
_o__wspawnvp = ucrtbase._wspawnvp
_o__wspawnvpe = ucrtbase._wspawnvpe
_o__wsplitpath = ucrtbase._wsplitpath
_o__wsplitpath_s = ucrtbase._wsplitpath_s
_o__wstat32 = ucrtbase._wstat32
_o__wstat64 = ucrtbase._wstat64
_o__wstat64i32 = ucrtbase._wstat64i32
_o__wsystem = ucrtbase._wsystem
_o__wtof = ucrtbase._wtof
_o__wtoi = ucrtbase._wtoi
_o__wtoi64 = ucrtbase._wtoi64
_o__wtol = ucrtbase._wtol
_o__wtoll = ucrtbase._wtoll
_o__wunlink = ucrtbase._wunlink
_o__wutime32 = ucrtbase._wutime32
_o__wutime64 = ucrtbase._wutime64
_o__y0 = ucrtbase._y0
_o__y1 = ucrtbase._y1
_o__yn = ucrtbase._yn
_o_abort = ucrtbase.abort
_o_acos = ucrtbase.acos
_o_acosf = ucrtbase.acosf
_o_acosh = ucrtbase.acosh
_o_acoshf = ucrtbase.acoshf
_o_asctime = ucrtbase.asctime
_o_asctime_s = ucrtbase.asctime_s
_o_asin = ucrtbase.asin
_o_asinf = ucrtbase.asinf
_o_asinh = ucrtbase.asinh
_o_asinhf = ucrtbase.asinhf
_o_atan = ucrtbase.atan
_o_atan2 = ucrtbase.atan2
_o_atan2f = ucrtbase.atan2f
_o_atanf = ucrtbase.atanf
_o_atanh = ucrtbase.atanh
_o_atanhf = ucrtbase.atanhf
_o_atof = ucrtbase.atof
_o_atoi = ucrtbase.atoi
_o_atol = ucrtbase.atol
_o_atoll = ucrtbase.atoll
_o_bsearch = ucrtbase.bsearch
_o_bsearch_s = ucrtbase.bsearch_s
_o_btowc = ucrtbase.btowc
_o_calloc = ucrtbase.calloc
_o_cbrt = ucrtbase.cbrt
_o_cbrtf = ucrtbase.cbrtf
_o_ceil = ucrtbase.ceil
_o_ceilf = ucrtbase.ceilf
_o_clearerr = ucrtbase.clearerr
_o_clearerr_s = ucrtbase.clearerr_s
_o_cos = ucrtbase.cos
_o_cosf = ucrtbase.cosf
_o_cosh = ucrtbase.cosh
_o_coshf = ucrtbase.coshf
_o_erf = ucrtbase.erf
_o_erfc = ucrtbase.erfc
_o_erfcf = ucrtbase.erfcf
_o_erff = ucrtbase.erff
_o_exit = ucrtbase.exit
_o_exp = ucrtbase.exp
_o_exp2 = ucrtbase.exp2
_o_exp2f = ucrtbase.exp2f
_o_expf = ucrtbase.expf
_o_fabs = ucrtbase.fabs
_o_fclose = ucrtbase.fclose
_o_feof = ucrtbase.feof
_o_ferror = ucrtbase.ferror
_o_fflush = ucrtbase.fflush
_o_fgetc = ucrtbase.fgetc
_o_fgetpos = ucrtbase.fgetpos
_o_fgets = ucrtbase.fgets
_o_fgetwc = ucrtbase.fgetwc
_o_fgetws = ucrtbase.fgetws
_o_floor = ucrtbase.floor
_o_floorf = ucrtbase.floorf
_o_fma = ucrtbase.fma
_o_fmaf = ucrtbase.fmaf
_o_fmod = ucrtbase.fmod
_o_fmodf = ucrtbase.fmodf
_o_fopen = ucrtbase.fopen
_o_fopen_s = ucrtbase.fopen_s
_o_fputc = ucrtbase.fputc
_o_fputs = ucrtbase.fputs
_o_fputwc = ucrtbase.fputwc
_o_fputws = ucrtbase.fputws
_o_fread = ucrtbase.fread
_o_fread_s = ucrtbase.fread_s
_o_free = ucrtbase.free
_o_freopen = ucrtbase.freopen
_o_freopen_s = ucrtbase.freopen_s
_o_frexp = ucrtbase.frexp
_o_fseek = ucrtbase.fseek
_o_fsetpos = ucrtbase.fsetpos
_o_ftell = ucrtbase.ftell
_o_fwrite = ucrtbase.fwrite
_o_getc = ucrtbase.getc
_o_getchar = ucrtbase.getchar
_o_getenv = ucrtbase.getenv
_o_getenv_s = ucrtbase.getenv_s
_o_gets = ucrtbase.gets
_o_gets_s = ucrtbase.gets_s
_o_getwc = ucrtbase.getwc
_o_getwchar = ucrtbase.getwchar
_o_hypot = ucrtbase.hypot
_o_isalnum = ucrtbase.isalnum
_o_isalpha = ucrtbase.isalpha
_o_isblank = ucrtbase.isblank
_o_iscntrl = ucrtbase.iscntrl
_o_isdigit = ucrtbase.isdigit
_o_isgraph = ucrtbase.isgraph
_o_islower = ucrtbase.islower
_o_isprint = ucrtbase.isprint
_o_ispunct = ucrtbase.ispunct
_o_isspace = ucrtbase.isspace
_o_isupper = ucrtbase.isupper
_o_iswalnum = ucrtbase.iswalnum
_o_iswalpha = ucrtbase.iswalpha
_o_iswblank = ucrtbase.iswblank
_o_iswcntrl = ucrtbase.iswcntrl
_o_iswctype = ucrtbase.iswctype
_o_iswdigit = ucrtbase.iswdigit
_o_iswgraph = ucrtbase.iswgraph
_o_iswlower = ucrtbase.iswlower
_o_iswprint = ucrtbase.iswprint
_o_iswpunct = ucrtbase.iswpunct
_o_iswspace = ucrtbase.iswspace
_o_iswupper = ucrtbase.iswupper
_o_iswxdigit = ucrtbase.iswxdigit
_o_isxdigit = ucrtbase.isxdigit
_o_ldexp = ucrtbase.ldexp
_o_lgamma = ucrtbase.lgamma
_o_lgammaf = ucrtbase.lgammaf
_o_llrint = ucrtbase.llrint
_o_llrintf = ucrtbase.llrintf
_o_llround = ucrtbase.llround
_o_llroundf = ucrtbase.llroundf
_o_localeconv = ucrtbase.localeconv
_o_log = ucrtbase.log
_o_log10 = ucrtbase.log10
_o_log10f = ucrtbase.log10f
_o_log1p = ucrtbase.log1p
_o_log1pf = ucrtbase.log1pf
_o_log2 = ucrtbase.log2
_o_log2f = ucrtbase.log2f
_o_logb = ucrtbase.logb
_o_logbf = ucrtbase.logbf
_o_logf = ucrtbase.logf
_o_lrint = ucrtbase.lrint
_o_lrintf = ucrtbase.lrintf
_o_lround = ucrtbase.lround
_o_lroundf = ucrtbase.lroundf
_o_malloc = ucrtbase.malloc
_o_mblen = ucrtbase.mblen
_o_mbrlen = ucrtbase.mbrlen
_o_mbrtoc16 = ucrtbase.mbrtoc16
_o_mbrtoc32 = ucrtbase.mbrtoc32
_o_mbrtowc = ucrtbase.mbrtowc
_o_mbsrtowcs = ucrtbase.mbsrtowcs
_o_mbstowcs = ucrtbase.mbstowcs
_o_mbstowcs_s = ucrtbase.mbstowcs_s
_o_mbtowc = ucrtbase.mbtowc
_o_memcpy_s = ucrtbase.memcpy_s
_o_memset = ucrtbase.memset
_o_modf = ucrtbase.modf
_o_modff = ucrtbase.modff
_o_nan = ucrtbase.nan
_o_nanf = ucrtbase.nanf
_o_nearbyint = ucrtbase.nearbyint
_o_nearbyintf = ucrtbase.nearbyintf
_o_nextafter = ucrtbase.nextafter
_o_nextafterf = ucrtbase.nextafterf
_o_pow = ucrtbase.pow
_o_powf = ucrtbase.powf
_o_putc = ucrtbase.putc
_o_putchar = ucrtbase.putchar
_o_puts = ucrtbase.puts
_o_putwc = ucrtbase.putwc
_o_putwchar = ucrtbase.putwchar
_o_qsort = ucrtbase.qsort
_o_qsort_s = ucrtbase.qsort_s
_o_raise = ucrtbase.raise
_o_rand = ucrtbase.rand
_o_rand_s = ucrtbase.rand_s
_o_realloc = ucrtbase.realloc
_o_remainder = ucrtbase.remainder
_o_remainderf = ucrtbase.remainderf
_o_remove = ucrtbase.remove
_o_remquo = ucrtbase.remquo
_o_remquof = ucrtbase.remquof
_o_rename = ucrtbase.rename
_o_rewind = ucrtbase.rewind
_o_rint = ucrtbase.rint
_o_rintf = ucrtbase.rintf
_o_round = ucrtbase.round
_o_roundf = ucrtbase.roundf
_o_scalbln = ucrtbase.scalbln
_o_scalblnf = ucrtbase.scalblnf
_o_scalbn = ucrtbase.scalbn
_o_scalbnf = ucrtbase.scalbnf
_o_set_terminate = ucrtbase.set_terminate
_o_setbuf = ucrtbase.setbuf
_o_setlocale = ucrtbase.setlocale
_o_setvbuf = ucrtbase.setvbuf
_o_sin = ucrtbase.sin
_o_sinf = ucrtbase.sinf
_o_sinh = ucrtbase.sinh
_o_sinhf = ucrtbase.sinhf
_o_sqrt = ucrtbase.sqrt
_o_sqrtf = ucrtbase.sqrtf
_o_srand = ucrtbase.srand
_o_strcat_s = ucrtbase.strcat_s
_o_strcoll = ucrtbase.strcoll
_o_strcpy_s = ucrtbase.strcpy_s
_o_strerror = ucrtbase.strerror
_o_strerror_s = ucrtbase.strerror_s
_o_strftime = ucrtbase.strftime
_o_strncat_s = ucrtbase.strncat_s
_o_strncpy_s = ucrtbase.strncpy_s
_o_strtod = ucrtbase.strtod
_o_strtof = ucrtbase.strtof
_o_strtok = ucrtbase.strtok
_o_strtok_s = ucrtbase.strtok_s
_o_strtol = ucrtbase.strtol
_o_strtoll = ucrtbase.strtoll
_o_strtoul = ucrtbase.strtoul
_o_strtoull = ucrtbase.strtoull
_o_system = ucrtbase.system
_o_tan = ucrtbase.tan
_o_tanf = ucrtbase.tanf
_o_tanh = ucrtbase.tanh
_o_tanhf = ucrtbase.tanhf
_o_terminate = ucrtbase.terminate
_o_tgamma = ucrtbase.tgamma
_o_tgammaf = ucrtbase.tgammaf
_o_tmpfile_s = ucrtbase.tmpfile_s
_o_tmpnam_s = ucrtbase.tmpnam_s
_o_tolower = ucrtbase.tolower
_o_toupper = ucrtbase.toupper
_o_towlower = ucrtbase.towlower
_o_towupper = ucrtbase.towupper
_o_ungetc = ucrtbase.ungetc
_o_ungetwc = ucrtbase.ungetwc
_o_wcrtomb = ucrtbase.wcrtomb
_o_wcrtomb_s = ucrtbase.wcrtomb_s
_o_wcscat_s = ucrtbase.wcscat_s
_o_wcscoll = ucrtbase.wcscoll
_o_wcscpy = ucrtbase.wcscpy
_o_wcscpy_s = ucrtbase.wcscpy_s
_o_wcsftime = ucrtbase.wcsftime
_o_wcsncat_s = ucrtbase.wcsncat_s
_o_wcsncpy_s = ucrtbase.wcsncpy_s
_o_wcsrtombs = ucrtbase.wcsrtombs
_o_wcstod = ucrtbase.wcstod
_o_wcstof = ucrtbase.wcstof
_o_wcstok = ucrtbase.wcstok
_o_wcstok_s = ucrtbase.wcstok_s
_o_wcstol = ucrtbase.wcstol
_o_wcstoll = ucrtbase.wcstoll
_o_wcstombs = ucrtbase.wcstombs
_o_wcstombs_s = ucrtbase.wcstombs_s
_o_wcstoul = ucrtbase.wcstoul
_o_wcstoull = ucrtbase.wcstoull
_o_wctob = ucrtbase.wctob
_o_wctomb = ucrtbase.wctomb
_o_wctomb_s = ucrtbase.wctomb_s

module crt_more crt
_mbstrlen u64(ptr) implemented
isleadbyte i32(i32) implemented
iswascii i32(u16) implemented
wmemcpy_s i32(ptr,u64,ptr,u64) implemented
wmemmove_s i32(ptr,u64,ptr,u64) implemented
mbsrtowcs_s i32(ptr,ptr,u64,ptr,u64,ptr) partial
wcsrtombs_s i32(ptr,ptr,u64,ptr,u64,ptr) partial
_wcserror_s i32(ptr,u64,i32) implemented
_wtmpnam_s i32(ptr,u64) implemented
_mktemp_s i32(ptr,u64) implemented
_ecvt_s i32(ptr,u64,f64,i32,ptr,ptr) implemented
_fcvt_s i32(ptr,u64,f64,i32,ptr,ptr) implemented
_ecvt ptr(f64,i32,ptr,ptr) implemented
_fcvt ptr(f64,i32,ptr,ptr) implemented
_gcvt ptr(f64,i32,ptr) implemented
_gcvt_s i32(ptr,u64,f64,i32) implemented
_heapwalk i32(ptr) implemented
_ismbbkalnum i32(i32) partial
_ismbbkana i32(i32) partial
_ismbbkprint i32(i32) partial
_ismbbkpunct i32(i32) partial
_ismbbtrail i32(i32) partial
_ismbchira i32(i32) partial
_ismbckata i32(i32) partial
_ismbcl0 i32(i32) partial
_ismbcl1 i32(i32) partial
_ismbcl2 i32(i32) partial
_ismbclegal i32(i32) partial
_ismbcsymbol i32(i32) partial
_ismbslead i32(ptr,ptr) partial
_ismbstrail i32(ptr,ptr) partial
_mbcjistojms u32(u32) partial
_mbcjmstojis u32(u32) partial
_mbctohira u32(u32) partial
_mbctokata u32(u32) partial
_mbbtombc u32(u32) partial
_mbctombb u32(u32) partial
_mbclen u64(ptr) partial
_getmbcp i32() partial
_setmbcp i32(i32) partial
_mbbtype i32(u8,i32) partial
_mbsbtype i32(ptr,u64) partial
_mbccpy void(ptr,ptr) partial
_mbccpy_s i32(ptr,u64,ptr,ptr) partial
_mbsdec ptr(ptr,ptr) partial
_mbsinc ptr(ptr) partial
_mbsnextc u32(ptr) partial
_mbsninc ptr(ptr,u64) partial
_mbsnbcnt u64(ptr,u64) partial
_mbsnccnt u64(ptr,u64) partial
_mbsspnp ptr(ptr,ptr) partial
_strset_s i32(ptr,u64,i32) implemented
_strnset_s i32(ptr,u64,i32,u64) implemented
_wcsset_s i32(ptr,u64,u16) implemented
_wcsnset_s i32(ptr,u64,u16,u64) implemented
_get_current_locale ptr() partial
_wcreate_locale ptr(i32,wstr) partial
_get_printf_count_output i32() partial
_set_printf_count_output i32(i32) partial
_get_unexpected ptr() partial
_sleep void(u32) implemented
_lsearch ptr(ptr,ptr,ptr,u32,ptr) implemented
_lsearch_s ptr(ptr,ptr,ptr,u64,ptr,ptr) implemented
_chdrive i32(i32) implemented
_getdcwd ptr(i32,ptr,i32) implemented
_wgetdcwd ptr(i32,ptr,i32) implemented
_getdrives u32() implemented
_getdiskfree u32(u32,ptr) implemented
_searchenv void(str,str,ptr) implemented
_wsearchenv void(wstr,wstr,ptr) implemented
_searchenv_s i32(str,str,ptr,u64) implemented
_wsearchenv_s i32(wstr,wstr,ptr,u64) implemented
_wmktemp_s i32(ptr,u64) partial
_tempnam ptr(str,str) partial
_mktemp ptr(ptr) implemented
_wmktemp ptr(ptr) partial
_wcreat i32(wstr,i32) implemented
_rmtmp i32() partial
_strerror ptr(str) implemented
_strerror_s i32(ptr,u64,str) implemented
_wperror void(wstr) implemented
_strdate_s i32(ptr,u64) implemented
_wstrdate_s i32(ptr,u64) implemented
_wstrdate ptr(ptr) implemented
_strtime_s i32(ptr,u64) implemented
_wstrtime_s i32(ptr,u64) implemented
_wstrtime ptr(ptr) implemented
_atoflt i32(ptr,str) partial
_atodbl i32(ptr,str) partial
wctrans u16(str) implemented
towctrans u16(u16,u16) implemented
__threadid u32() implemented
__threadhandle ptr() implemented
nexttowardf f32(f32,f64) implemented
_dpcomp i32(f64,f64) implemented
_fdpcomp i32(f32,f32) implemented
__stdio_common_vsprintf_p i32(u64,ptr,u64,str,ptr,ptr) partial
__stdio_common_vswprintf_p i32(u64,ptr,u64,wstr,ptr,ptr) partial
__stdio_common_vfprintf_p i32(u64,ptr,str,ptr,ptr) partial
__stdio_common_vfwprintf_p i32(u64,ptr,wstr,ptr,ptr) partial
_sopen_dispatch i32(str,i32,i32,i32,ptr,i32) implemented
_wsopen_dispatch i32(wstr,i32,i32,i32,ptr,i32) implemented
_stat32i64 i32(str,ptr) implemented
_fstat32i64 i32(i32,ptr) implemented
_wstat32i64 i32(wstr,ptr) implemented
_timespec32_get i32(ptr,i32) implemented
__initialize_lconv_for_unsigned_char i32() implemented
__pxcptinfoptrs ptr() implemented
__unDName ptr(ptr,str,i32,ptr,ptr,u16) partial
__unDNameEx ptr(ptr,str,i32,ptr,ptr,u16,ptr) partial
# Mast's locales take the same way whatever locale a function is given last, which the others don't look at.
_strtof_l = ucrtbase.strtof
_strtol_l = ucrtbase.strtol
_strtoul_l = ucrtbase.strtoul
_strtoi64_l = ucrtbase._strtoi64
_strtoui64_l = ucrtbase._strtoui64
_strtoll_l = ucrtbase.strtoll
_strtoull_l = ucrtbase.strtoull
_wcstod_l = ucrtbase.wcstod
_wcstol_l = ucrtbase.wcstol
_wcstoll_l = ucrtbase.wcstoll
_stricmp_l = ucrtbase._stricmp
_atof_l = ucrtbase.atof
_atoi_l = ucrtbase.atoi
_atol_l = ucrtbase.atol
_atoll_l = ucrtbase.atoll
_atoi64_l = ucrtbase._atoi64
_wtof_l = ucrtbase._wtof
_wtoi_l = ucrtbase._wtoi
_wtol_l = ucrtbase._wtol
_wtoll_l = ucrtbase._wtoll
_wtoi64_l = ucrtbase._wtoi64
_mblen_l = ucrtbase.mblen
_mbstrlen_l = ucrtbase._mbstrlen
_mbstowcs_l = ucrtbase.mbstowcs
_mbstowcs_s_l = ucrtbase.mbstowcs_s
_wcstombs_l = ucrtbase.wcstombs
_wcstombs_s_l = ucrtbase.wcstombs_s
_wctomb_l = ucrtbase.wctomb
_wctomb_s_l = ucrtbase.wctomb_s
_memicmp_l = ucrtbase._memicmp
_strtold_l = ucrtbase.strtold
_wcstold_l = ucrtbase.wcstold
_wcstof_l = ucrtbase.wcstof
_strtoimax_l = ucrtbase._strtoi64
_strtoumax_l = ucrtbase._strtoui64
_wcstoimax_l = ucrtbase._wcstoi64
_wcstoumax_l = ucrtbase._wcstoui64
_wcsftime_l = ucrtbase.wcsftime
_iswctype_l = ucrtbase.iswctype
_isleadbyte_l = ucrtbase.isleadbyte
_wcstoul_l = ucrtbase.wcstoul
_wcstoull_l = ucrtbase.wcstoull
_wcstoi64_l = ucrtbase._wcstoi64
_wcstoui64_l = ucrtbase._wcstoui64
_stricoll_l = ucrtbase._stricoll
_strncoll_l = ucrtbase._strncoll
_strnicoll_l = ucrtbase._strnicoll
_strlwr_l = ucrtbase._strlwr
_strlwr_s_l = ucrtbase._strlwr_s
_strupr_l = ucrtbase._strupr
_strupr_s_l = ucrtbase._strupr_s
_wcsicmp_l = ucrtbase._wcsicmp
_wcsicoll_l = ucrtbase._wcsicoll
_wcsncoll_l = ucrtbase._wcsncoll
_wcsnicoll_l = ucrtbase._wcsnicoll
_wcsnicmp_l = ucrtbase._wcsnicmp
_wcslwr_l = ucrtbase._wcslwr
_wcslwr_s_l = ucrtbase._wcslwr_s
_wcsupr_l = ucrtbase._wcsupr
_wcsupr_s_l = ucrtbase._wcsupr_s
_isalnum_l = ucrtbase.isalnum
_iswalnum_l = ucrtbase.iswalnum
_isalpha_l = ucrtbase.isalpha
_isblank_l = ucrtbase.isblank
_iswblank_l = ucrtbase.iswblank
_iscntrl_l = ucrtbase.iscntrl
_isdigit_l = ucrtbase.isdigit
_isgraph_l = ucrtbase.isgraph
_iswgraph_l = ucrtbase.iswgraph
_islower_l = ucrtbase.islower
_isprint_l = ucrtbase.isprint
_ispunct_l = ucrtbase.ispunct
_isspace_l = ucrtbase.isspace
_isupper_l = ucrtbase.isupper
_isxdigit_l = ucrtbase.isxdigit
_lrotl = ucrtbase._rotl
_lrotr = ucrtbase._rotr
_fgetwchar = ucrtbase.getwchar
_fputwchar = ucrtbase.putwchar
is_wctype = ucrtbase.iswctype
_ismbcalnum = ucrtbase.isalnum
_ismbcalpha = ucrtbase.isalpha
_ismbcgraph = ucrtbase.isgraph
_ismbclower = ucrtbase.islower
_ismbcprint = ucrtbase.isprint
_ismbcpunct = ucrtbase.ispunct
_ismbcspace = ucrtbase.isspace
_ismbcupper = ucrtbase.isupper
_ismbcdigit = ucrtbase.isdigit
_ismbcblank = ucrtbase.isblank
_ismbbalnum = ucrtbase.isalnum
_ismbbalpha = ucrtbase.isalpha
_ismbbgraph = ucrtbase.isgraph
_ismbbprint = ucrtbase.isprint
_ismbbpunct = ucrtbase.ispunct
_ismbbblank = ucrtbase.isblank
_mbctolower = ucrtbase.tolower
_mbctoupper = ucrtbase.toupper
_mbsncat = ucrtbase.strncat
_mbsnbcat = ucrtbase.strncat
_mbsncat_s = ucrtbase.strncat_s
_mbsnbcat_s = ucrtbase.strncat_s
_mbsncpy_s = ucrtbase.strncpy_s
_mbsset = ucrtbase._strset
_mbsnset = ucrtbase._strnset
_mbsnbset = ucrtbase._strnset
_mbsrev = ucrtbase._strrev
_mbscoll = ucrtbase.strcoll
_mbsicoll = ucrtbase._stricoll
_mbsncoll = ucrtbase._strncoll
_mbsnbcoll = ucrtbase._strncoll
_mbsnicoll = ucrtbase._strnicoll
_mbsnbicoll = ucrtbase._strnicoll
_mbslwr_s = ucrtbase._strlwr_s
_mbsupr_s = ucrtbase._strupr_s
_mbsnlen = ucrtbase.strnlen
_mbstrnlen = ucrtbase.strnlen
_mbsset_s = ucrtbase._strset_s
_mbsnset_s = ucrtbase._strnset_s
_mbsnbset_s = ucrtbase._strnset_s
_atoflt_l = ucrtbase._atoflt
_atodbl_l = ucrtbase._atodbl
_strnicmp_l = ucrtbase._strnicmp
_isctype_l = ucrtbase._isctype
# The multibyte functions: every character of the ANSI code page is a byte.
_mbschr = ucrtbase.strchr
_mbsrchr = ucrtbase.strrchr
_mbspbrk = ucrtbase.strpbrk
_mbsstr = ucrtbase.strstr
_mbscmp = ucrtbase.strcmp
_mbsicmp = ucrtbase._stricmp
_mbsnicmp = ucrtbase._strnicmp
_mbsnbicmp = ucrtbase._strnicmp
_mbsncmp = ucrtbase.strncmp
_mbsnbcmp = ucrtbase.strncmp
_mbsncpy = ucrtbase.strncpy
_mbsnbcpy = ucrtbase.strncpy
_mbsnbcpy_s = ucrtbase.strncpy_s
_mbscpy_s = ucrtbase.strcpy_s
_mbscat_s = ucrtbase.strcat_s
_mbslen = ucrtbase.strlen
_mbslwr = ucrtbase._strlwr
_mbsupr = ucrtbase._strupr
_mbsspn = ucrtbase.strspn
_mbscspn = ucrtbase.strcspn
_mbstok = ucrtbase.strtok
_mbstok_s = ucrtbase.strtok_s
_ldtest = ucrtbase._dtest
_ldpcomp = ucrtbase._dpcomp
nexttoward = ucrtbase.nextafter
nexttowardl = ucrtbase.nextafter
llroundl = ucrtbase.llround
_o__mbscmp = ucrtbase.strcmp
_o__mbstrlen = ucrtbase._mbstrlen
_o_wmemcpy_s = ucrtbase.wmemcpy_s
_o__mbschr = ucrtbase.strchr
_o__mbsrchr = ucrtbase.strrchr
_o__mbspbrk = ucrtbase.strpbrk
_o__mbsnbcpy = ucrtbase.strncpy
_o__mbsnbcmp = ucrtbase.strncmp
_o__ecvt_s = ucrtbase._ecvt_s
_o__sopen_dispatch = ucrtbase._sopen_dispatch
_o__wsopen_dispatch = ucrtbase._wsopen_dispatch
