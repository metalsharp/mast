// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only

// What the C runtime's headers define, as Microsoft's pages describe it.

#pragma once
#include "../test.h"

#define errno (*(int *)_errno())
enum { EPERM = 1, ENOENT = 2, EBADF = 9, EACCES = 13, EEXIST = 17, EINVAL = 22, ERANGE = 34, EILSEQ = 42, STRUNCATE = 80 };
/* Runs a call with errno cleared, and states the result and errno after it. */
#define ERR(call, result, error) do { errno = 0; u64 r_ = (u64)(call); int e_ = errno; IS("result", r_, (u64)(result)); IS("errno", e_, error); } while (0)
typedef __builtin_va_list va_list;
#define stdin_ __acrt_iob_func(0)
#define stdout_ __acrt_iob_func(1)
typedef struct { int sec, min, hour, mday, mon, year, wday, yday, isdst; } tm;

/* The program checks what a parameter that isn't valid gives, so the handler lets it go on. */
static int invalid_calls;
static void on_invalid(const wchar *e, const wchar *f, const wchar *file, u32 line, u64 zero) { invalid_calls++; }
