// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// tests/ole/absent.cpp: what isn't there and says so: esent's databases, parts of fonts, and WinUSB's devices.
#include "check.h"
#define JET_VERSION 0x0A00
#include <esent.h>
#include <fontsub.h>
#include <winusb.h>

static void databases() {
    // The compiler's header has this one's name for the ANSI function.
    using ColumnInfo = JET_ERR(JET_API *)(JET_SESID, JET_TABLEID, const wchar_t *, void *, unsigned long, unsigned long);
    ColumnInfo column_info = (ColumnInfo)(void *)GetProcAddress(GetModuleHandleW(L"esent.dll"), "JetGetTableColumnInfoW"); CHECK(column_info); if (!column_info) return;
    JET_INSTANCE a = 0, b = 0; JET_SESID s = 0; JET_DBID d = 0; JET_TABLEID t = 0; wchar_t self[MAX_PATH]; GetModuleFileNameW(NULL, self, MAX_PATH);
    IS(JetCreateInstanceW(&a, L"one"), JET_errSuccess); IS(JetCreateInstanceW(&b, L"one"), JET_errInstanceNameInUse); IS(JetCreateInstanceW(NULL, L"two"), JET_errInvalidParameter);
    IS(JetSetSystemParameterW(&a, 0, JET_paramRecovery, 0, L"Off"), JET_errSuccess); IS(JetBeginSessionW(a, &s, NULL, NULL), JET_errNotInitialized); IS(JetInit(&a), JET_errSuccess); IS(JetInit(&a), JET_errAlreadyInitialized);
    IS(JetBeginSessionW(a, &s, NULL, NULL), JET_errSuccess); IS(JetAttachDatabase2W(s, L"nothing.edb", 0, JET_bitDbReadOnly), JET_errFileNotFound); IS(JetAttachDatabase2W(s, self, 0, JET_bitDbReadOnly), JET_errFeatureNotAvailable);
    IS(JetAttachDatabase2W(0, self, 0, 0), JET_errInvalidSesid); IS(JetOpenDatabaseW(s, self, NULL, &d, 0), JET_errDatabaseNotFound); IS(JetOpenTableW(s, d, L"t", NULL, 0, 0, &t), JET_errInvalidDatabaseId);
    IS(JetMove(s, t, JET_MoveFirst, 0), JET_errInvalidTableId); IS(JetRetrieveColumn(s, t, 1, NULL, 0, NULL, 0, NULL), JET_errInvalidTableId); IS(column_info(s, t, L"c", NULL, 0, 0), JET_errInvalidTableId); IS(JetCloseTable(s, t), JET_errInvalidTableId);
    IS(JetCloseDatabase(s, d, 0), JET_errInvalidDatabaseId); IS(JetCloseDatabase(0, d, 0), JET_errInvalidSesid); IS(JetDetachDatabase2W(s, self, 0), JET_errDatabaseNotFound); IS(JetDetachDatabase2W(s, NULL, 0), JET_errSuccess);
    IS(JetEndSession(s, 0), JET_errSuccess); IS(JetEndSession(0, 0), JET_errInvalidSesid);
    IS(JetTerm(a), JET_errSuccess); IS(JetTerm(a), JET_errInvalidInstance); IS(JetCreateInstanceW(&b, L"one"), JET_errSuccess); IS(JetTerm(b), JET_errSuccess);
}
static void *__cdecl take(size_t n) { return malloc(n); }
static void *__cdecl again(void *p, size_t n) { return realloc(p, n); }
static void __cdecl give(void *p) { free(p); }
static void fonts() {
    unsigned char font[16] = { 0, 1 }, *out = NULL; unsigned long size = 0, written = 0; unsigned short keep[] = { 1, 2 };
    IS(CreateFontPackage(NULL, 16, &out, &size, &written, TTFCFP_FLAGS_SUBSET, 0, TTFCFP_SUBSET, 0, 0, 0, keep, 2, take, again, give, NULL), 1100);
    IS(CreateFontPackage(font, 16, &out, &size, &written, TTFCFP_FLAGS_SUBSET | TTFCFP_FLAGS_TTC, 0, TTFCFP_SUBSET, 0, 0, 0, keep, 2, take, again, give, NULL), 1014);
    IS(CreateFontPackage(font, 16, &out, &size, &written, TTFCFP_FLAGS_SUBSET | TTFCFP_FLAGS_GLYPHLIST, 0, TTFCFP_SUBSET, 0, 0, 0, keep, 2, take, again, NULL, NULL), 1115);
    IS(CreateFontPackage(font, 16, &out, &size, &written, TTFCFP_FLAGS_SUBSET | TTFCFP_FLAGS_GLYPHLIST, 0, TTFCFP_SUBSET, 0, 0, 0, keep, 2, take, again, give, NULL), 1000);
}
#define FAILS(x, e) do { SetLastError(0); CHECK(!(x)); IS(GetLastError(), e); } while (0)
static void usb() {
    WINUSB_INTERFACE_HANDLE h = NULL; WINUSB_SETUP_PACKET p = {}; ULONG n = 0; OVERLAPPED o = {}; UCHAR b[4]; HANDLE e = CreateEventW(NULL, FALSE, FALSE, NULL);
    FAILS(WinUsb_Initialize(NULL, &h), ERROR_INVALID_HANDLE); FAILS(WinUsb_Initialize(INVALID_HANDLE_VALUE, &h), ERROR_INVALID_HANDLE); FAILS(WinUsb_Initialize(e, &h), ERROR_BAD_DEVICE); CloseHandle(e);
    FAILS(WinUsb_ControlTransfer(h, p, b, 4, &n, NULL), ERROR_INVALID_HANDLE); FAILS(WinUsb_ReadPipe(h, 0x81, b, 4, &n, NULL), ERROR_INVALID_HANDLE); FAILS(WinUsb_WritePipe(h, 1, b, 4, &n, NULL), ERROR_INVALID_HANDLE); FAILS(WinUsb_ResetPipe(h, 1), ERROR_INVALID_HANDLE);
    FAILS(WinUsb_GetAssociatedInterface(h, 0, &h), ERROR_INVALID_HANDLE); FAILS(WinUsb_SetCurrentAlternateSetting(h, 0), ERROR_INVALID_HANDLE); FAILS(WinUsb_GetOverlappedResult(h, &o, &n, FALSE), ERROR_INVALID_HANDLE); FAILS(WinUsb_Free(h), ERROR_INVALID_HANDLE);
}
static const Test tests[] = { { "databases", databases }, { "fonts", fonts }, { "usb", usb } };
MAIN(tests)
