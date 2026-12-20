// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only

// A test calls an export and states each result with what Microsoft's page says it is. Nothing is judged here: the
// fields go to standard output, one a line with tabs between, and `tests/runner` compares them.
//
//     FOR(CreateFileW);                                the export, whose page the signature table has
//     SEE("windows/win32/fileio/naming-a-file");       or another page
//     CASE("CREATE_NEW for a file that exists");
//     LAST(CreateFileW(…), INVALID, ERROR_FILE_EXISTS) the result and the last error

#pragma once
#include "windows.h"

void report_number(int line, const char *field, u64 got, u64 wanted);
void report_text(int line, const char *field, const void *got, const void *wanted, int unit);
extern const char *test_export, *test_page, *test_case;

#define FOR(name) (test_export = #name, test_page = "", test_case = "")
#define SEE(page) (test_page = page)
#define CASE(text) (test_case = text)
#define IS(field, got, wanted) report_number(__LINE__, field, (u64)(got), (u64)(wanted))
#define TRUE_(field, it) IS(field, (it) != 0, 1)
#define TEXT(field, got, wanted) report_text(__LINE__, field, got, wanted, 1)
#define WIDE(field, got, wanted) report_text(__LINE__, field, got, wanted, 2)
#define LAST(call, result, error) do { SetLastError(0xBAD); u64 r_ = (u64)(call); u32 e_ = GetLastError(); IS("result", r_, (u64)(result)); if ((error) != ANY) IS("last error", e_, error); } while (0)
/* For a call that succeeds: the pages don't say what the last error is then. */
#define ANY 0xBAD
#define COUNT(list) (sizeof (list) / sizeof *(list))

void test(void);
int same_bytes(const void *a, const void *b, u64 n);
u64 text_length(const char *s);
