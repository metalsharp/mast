// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only

// The types and numbers of Windows that the tests need, written from Microsoft's public pages. The functions come
// from `build/prototypes.h`, which is made of the signature table.

#pragma once
typedef unsigned char u8;
typedef unsigned short u16, wchar;
typedef short i16;
typedef unsigned int u32;
typedef unsigned long long u64;
typedef int i32;
typedef long long i64;
typedef void *HANDLE;
#define NULL ((void *)0)
#define INVALID ((HANDLE)-1)
#define INVALID_SIZE 0xFFFFFFFF
#define OFFSET(type, field) __builtin_offsetof(type, field)

typedef struct { u32 low, high; } FILETIME;
typedef struct { u16 year, month, weekday, day, hour, minute, second, ms; } SYSTEMTIME;
typedef struct { u32 size; void *descriptor; i32 inherit; } SECURITY_ATTRIBUTES;
typedef struct { u64 internal, internal_high; u32 offset, offset_high; HANDLE event; } OVERLAPPED;
typedef struct { void *base, *allocation; u32 allocation_protect; u16 partition; u64 size; u32 state, protect, type; } MEMORY_BASIC_INFORMATION;
typedef struct { u16 architecture, reserved; u32 page; void *low, *high; u64 mask; u32 count, type, granularity; u16 level, revision; } SYSTEM_INFO;
typedef struct { u32 attributes; FILETIME created, accessed, written; u32 size_high, size_low, reserved0, reserved1; wchar name[260], short_name[14]; } FIND_DATAW;
typedef struct { u32 attributes; FILETIME created, accessed, written; u32 size_high, size_low, reserved0, reserved1; char name[260], short_name[14]; } FIND_DATAA;
typedef struct { u32 attributes; FILETIME created, accessed, written; u32 volume, size_high, size_low, links, index_high, index_low; } FILE_INFORMATION;
typedef struct { u32 size, major, minor, build, platform; wchar service[128]; u16 pack_major, pack_minor, suite; u8 product, reserved; } OSVERSIONINFOEXW;
typedef struct { u32 size; char *reserved, *desktop, *title; u32 x, y, width, height, columns, rows, fill, flags; u16 show, reserved2; u8 *data; HANDLE in, out, err; } STARTUPINFOA;
typedef struct { u32 max; u8 preset[2], lead[12]; } CPINFO;
typedef struct EXCEPTION_RECORD { u32 code, flags; struct EXCEPTION_RECORD *next; void *address; u32 count; u64 information[15]; } EXCEPTION_RECORD;
#ifdef __aarch64__
typedef struct __declspec(align(16)) { u32 flags, cpsr; u64 x[31], sp, pc, v[64]; u32 fpcr, fpsr; u8 rest[0x390 - 0x318]; } CONTEXT;
#define PLACE(c) ((c).pc)
#define STACK(c) ((c).sp)
#define RESULT(c) ((c).x[0])
#define OWN_FRAME __builtin_sponentry()
#define ARCHITECTURE 12
#else
typedef struct __declspec(align(16)) {
    u64 home[6]; u32 flags, mxcsr; u16 cs, ds, es, fs, gs, ss; u32 eflags; u64 debug[6];
    u64 rax, rcx, rdx, rbx, rsp, rbp, rsi, rdi, r8, r9, r10, r11, r12, r13, r14, r15, rip; u8 rest[0x4D0 - 0x100];
} CONTEXT;
#define PLACE(c) ((c).rip)
#define STACK(c) ((c).rsp)
#define RESULT(c) ((c).rax)
#define OWN_FRAME __builtin_frame_address(0)
#define ARCHITECTURE 9
#endif
typedef struct { EXCEPTION_RECORD *record; CONTEXT *context; } EXCEPTION_POINTERS;
typedef struct { void *debug; i32 count, recursion; HANDLE owner, semaphore; u64 spin; } CRITICAL_SECTION_;
typedef struct { u16 length, room; wchar *at; } UNICODE_STRING;
typedef struct { u16 length, room; char *at; } ANSI_STRING;
typedef struct { u32 length; HANDLE root; UNICODE_STRING *name; u32 attributes; void *descriptor, *quality; } OBJECT_ATTRIBUTES;
typedef struct { u64 status, information; } IO_STATUS;

#define HKLM ((HANDLE)(i64)(i32)0x80000002)
#define HKCU ((HANDLE)(i64)(i32)0x80000001)
enum {
    GENERIC_ALL_ = 0x10000000, GENERIC_WRITE_ = 0x40000000, DELETE_ = 0x10000,
    SHARE_NONE = 0, SHARE_READ = 1, SHARE_WRITE = 2, SHARE_DELETE = 4,
    CREATE_NEW = 1, CREATE_ALWAYS, OPEN_EXISTING, OPEN_ALWAYS, TRUNCATE_EXISTING,
    READONLY = 1, HIDDEN = 2, SYSTEM = 4, DIRECTORY = 0x10, ARCHIVE = 0x20, NORMAL = 0x80, TEMPORARY = 0x100,
    BACKUP_SEMANTICS = 0x02000000, DELETE_ON_CLOSE = 0x04000000,
    MEM_COMMIT = 0x1000, MEM_RESERVE = 0x2000, MEM_DECOMMIT = 0x4000, MEM_RELEASE = 0x8000, MEM_FREE = 0x10000, MEM_PRIVATE = 0x20000, MEM_IMAGE = 0x1000000,
    PAGE_NOACCESS = 1, PAGE_READONLY = 2, PAGE_READWRITE = 4, PAGE_EXECUTE_READ = 0x20, PAGE_EXECUTE_READWRITE = 0x40, PAGE_GUARD = 0x100,
    KEY_READ = 0x20019, KEY_WRITE = 0x20006, KEY_ALL = 0xF003F,
    REG_NONE = 0, REG_SZ, REG_EXPAND_SZ, REG_BINARY, REG_DWORD, REG_MULTI_SZ = 7, REG_QWORD = 11,
    WAIT_OBJECT = 0, WAIT_ABANDONED = 0x80, WAIT_TIMEOUT = 0x102,
};
#define GENERIC_READ_ 0x80000000u
#define WAIT_FAILED 0xFFFFFFFFu
enum { // System error codes.
    ERROR_INVALID_FUNCTION = 1, ERROR_FILE_NOT_FOUND = 2, ERROR_PATH_NOT_FOUND = 3, ERROR_ACCESS_DENIED = 5, ERROR_INVALID_HANDLE = 6, ERROR_NOT_ENOUGH_MEMORY = 8,
    ERROR_INVALID_DATA = 13, ERROR_NO_MORE_FILES = 18, ERROR_SHARING_VIOLATION = 32, ERROR_LOCK_VIOLATION = 33, ERROR_HANDLE_EOF = 38, ERROR_FILE_EXISTS = 80,
    ERROR_INVALID_PARAMETER = 87, ERROR_INSUFFICIENT_BUFFER = 122, ERROR_INVALID_NAME = 123, ERROR_MOD_NOT_FOUND = 126, ERROR_PROC_NOT_FOUND = 127,
    ERROR_NEGATIVE_SEEK = 131, ERROR_DIR_NOT_EMPTY = 145, ERROR_ALREADY_EXISTS = 183, ERROR_ENVVAR_NOT_FOUND = 203, ERROR_MORE_DATA = 234, ERROR_NO_MORE_ITEMS = 259,
    ERROR_DIRECTORY = 267, ERROR_NOT_OWNER = 288, ERROR_TOO_MANY_POSTS = 298, ERROR_INVALID_ADDRESS = 487, ERROR_NOACCESS = 998, ERROR_INVALID_FLAGS = 1004,
    ERROR_KEY_DELETED = 1018, ERROR_NO_UNICODE_TRANSLATION = 1113, ERROR_OLD_WIN_VERSION = 1150, ERROR_RESOURCE_TYPE_NOT_FOUND = 1813,
};
#define STATUS_ACCESS_VIOLATION 0xC0000005u
#define STATUS_INTEGER_DIVIDE_BY_ZERO 0xC0000094u
#define STATUS_ILLEGAL_INSTRUCTION 0xC000001Du
#define STATUS_PRIVILEGED_INSTRUCTION 0xC0000096u
#define STATUS_BREAKPOINT 0x80000003u
#define STATUS_GUARD_PAGE 0x80000001u
#define STATUS_FLOAT_DIVIDE_BY_ZERO 0xC000008Eu

typedef u64 size_t;
#pragma clang diagnostic ignored "-Wincompatible-library-redeclaration"
#pragma clang diagnostic ignored "-Wbuiltin-requires-header"
#include "prototypes.h"
