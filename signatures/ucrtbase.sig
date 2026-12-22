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
_wfindfirst64 i64(wstr,ptr) implemented
_wfindfirst64i32 i64(wstr,ptr) implemented
_findnext64 i32(i64,ptr) implemented
_findnext64i32 i32(i64,ptr) implemented
_findnext32 i32(i64,ptr) implemented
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
_fpclass i32(f64) implemented
_fdsign i32(f32) implemented
_chgsign f64(f64) implemented
_chgsignf f32(f32) implemented
__fpe_flt_rounds i32() implemented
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
_heapwalk i32(ptr) stub 0xFFFFFFFFFFFFFFFB -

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
