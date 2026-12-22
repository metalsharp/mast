// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// tests/ole/automation.cpp: oleaut32.dll: variants, their conversions and arithmetic, dates, formatting and safe arrays,
// and that its ordinals lead to the functions that they are for.
#include "check.h"
#include <math.h>

struct Var : VARIANT {
    Var() { VariantInit(this); }
    Var(long v) { VariantInit(this); vt = VT_I4; lVal = v; }
    Var(double v) { VariantInit(this); vt = VT_R8; dblVal = v; }
    Var(const wchar_t *t) { VariantInit(this); vt = VT_BSTR; bstrVal = SysAllocString(t); }
    ~Var() { VariantClear(this); }
};
static void variants() {
    Var a(42L), b, c(L"  12.5 "), d(L"abc"), e(L"True");
    IS(VariantChangeType(&b, &a, 0, VT_BSTR), S_OK); TEXT_IS(b.bstrVal, L"42");
    IS(VariantChangeTypeEx(&b, &c, 0x409, 0, VT_R8), S_OK); CHECK(b.dblVal == 12.5);
    IS(VariantChangeType(&b, &d, 0, VT_I4), DISP_E_TYPEMISMATCH);
    IS(VariantChangeType(&b, &e, 0, VT_BOOL), S_OK); IS(b.boolVal, VARIANT_TRUE);
    Var big(70000L); IS(VariantChangeType(&b, &big, 0, VT_I2), DISP_E_OVERFLOW);
    // Rounds to even.
    Var h(2.5), i(3.5); VariantChangeType(&b, &h, 0, VT_I4); IS(b.lVal, 2); VariantChangeType(&b, &i, 0, VT_I4); IS(b.lVal, 4);
    Var k; IS(VariantCopy(&k, &c), S_OK); CHECK(k.bstrVal != c.bstrVal); TEXT_IS(k.bstrVal, L"  12.5 ");
    CY cy; IS(VarCyFromR8(1.23456, &cy), S_OK); IS(cy.int64, 12346);
    DECIMAL dec; IS(VarDecFromStr(L"79228162514264337593543950335", 0x409, 0, &dec), S_OK); IS(dec.Hi32, -1); IS(dec.Lo32, -1);
    BSTR t = NULL; IS(VarBstrFromDec(&dec, 0x409, 0, &t), S_OK); TEXT_IS(t, L"79228162514264337593543950335"); SysFreeString(t);
    BSTR n = SysAllocStringLen(L"abc", 2); IS(SysStringLen(n), 2); IS(SysStringByteLen(n), 4); CHECK(SysReAllocString(&n, L"longer")); TEXT_IS(n, L"longer"); SysFreeString(n);
}
static void arithmetic() {
    Var a(7L), b(2L), r, s(L"5"), n;
    IS(VarAdd(&a, &b, &r), S_OK); IS(r.vt, VT_I4); IS(r.lVal, 9);
    IS(VarDiv(&a, &b, &r), S_OK); IS(r.vt, VT_R8); CHECK(r.dblVal == 3.5);
    IS(VarIdiv(&a, &b, &r), S_OK); IS(r.lVal, 3); IS(VarMod(&a, &b, &r), S_OK); IS(r.lVal, 1);
    IS(VarPow(&a, &b, &r), S_OK); CHECK(fabs(r.dblVal - 49) < 1e-9);
    IS(VarCat(&a, &s, &r), S_OK); TEXT_IS(r.bstrVal, L"75"); VariantClear(&r);
    IS(VarNeg(&a, &r), S_OK); IS(r.lVal, -7); IS(VarNot(&a, &r), S_OK); IS(r.lVal, ~7);
    n.vt = VT_NULL; IS(VarAdd(&a, &n, &r), S_OK); IS(r.vt, VT_NULL); IS(VarCmp(&a, &n, 0x409, 0), VARCMP_NULL);
    IS(VarCmp(&a, &b, 0x409, 0), VARCMP_GT);
    Var x(L"Hello"), y(L"hello"); IS(VarCmp(&x, &y, 0x409, NORM_IGNORECASE), VARCMP_EQ);
    // Functions that take real numbers and currencies by value.
    double d = 0; CY c, e; DECIMAL m;
    IS(VarR8Pow(2.0, 10.0, &d), S_OK); CHECK(d == 1024); IS(VarR8Round(2.345678, 2, &d), S_OK); CHECK(fabs(d - 2.35) < 1e-12);
    IS(VarR4CmpR8(1.5f, 2.5), VARCMP_LT); IS(VarR4CmpR8(2.5f, 2.5), VARCMP_EQ);
    IS(VarDecFromR8(12.5, &m), S_OK); IS(VarDecCmpR8(&m, 12.25), VARCMP_GT); IS(VarR8FromDec(&m, &d), S_OK); CHECK(d == 12.5);
    IS(VarCyFromR8(3.25, &c), S_OK); CHECK(c.int64 == 32500); IS(VarCyCmpR8(c, 3.5), VARCMP_LT); IS(VarCyAdd(c, c, &e), S_OK); CHECK(e.int64 == 65000);
    IS(VarCyMul(c, c, &e), S_OK); CHECK(e.int64 == 105625); IS(VarCyMulI4(c, -3, &e), S_OK); CHECK(e.int64 == -97500); IS(VarCyNeg(c, &e), S_OK); IS(VarCyCmp(c, e), VARCMP_GT);
    IS(VarCyFromI4(-7, &c), S_OK); IS(VarR8FromCy(c, &d), S_OK); CHECK(d == -7); IS(VarI4FromR4(41.6f, &r.lVal), S_OK); IS(r.lVal, 42);
    float f = 0; IS(VarR4FromR8(0.5, &f), S_OK); CHECK(f == 0.5f); IS(VarR8FromI8(-5000000000LL, &d), S_OK); CHECK(d == -5e9);
}
static void dates() {
    SYSTEMTIME t = { 2024, 2, 4, 29, 18, 30, 0, 0 }, u; double d = 0; UDATE q; BSTR b = NULL; WORD date, time;
    CHECK(SystemTimeToVariantTime(&t, &d)); CHECK(fabs(d - 45351.770833333) < 1e-6);
    CHECK(VariantTimeToSystemTime(d, &u)); IS(u.wDay, 29); IS(u.wMonth, 2); IS(u.wHour, 18); IS(u.wMinute, 30); IS(u.wDayOfWeek, 4);
    CHECK(VariantTimeToSystemTime(-1.25, &u)); IS(u.wYear, 1899); IS(u.wDay, 29); IS(u.wHour, 6);
    IS(VarUdateFromDate(d, 0, &q), S_OK); IS(q.wDayOfYear, 60);
    CHECK(VariantTimeToDosDateTime(d, &date, &time)); double e = 0; CHECK(DosDateTimeToVariantTime(date, time, &e)); CHECK(fabs(d - e) < 1e-6);
    IS(VarDateFromStr(L"2/29/2024 6:30 PM", 0x409, 0, &e), S_OK); CHECK(fabs(d - e) < 1e-6);
    IS(VarBstrFromDate(d, 0x409, 0, &b), S_OK); TEXT_IS(b, L"2/29/2024 6:30:00 PM"); SysFreeString(b);
    IS(VarDateFromStr(L"2/30/2024x", 0x409, 0, &e), DISP_E_TYPEMISMATCH);
    b = NULL; IS(VarMonthName(2, FALSE, 0, &b), S_OK); TEXT_IS(b, L"February"); SysFreeString(b);
}
static void formats() {
    Var v(1234567.891), n(-5.0); BSTR b = NULL; wchar_t f[] = L"#,##0.00", g[] = L"0;(0)";
    IS(VarFormat(&v, f, 0, 0, 0, &b), S_OK); TEXT_IS(b, L"1,234,567.89"); SysFreeString(b);
    IS(VarFormat(&n, g, 0, 0, 0, &b), S_OK); TEXT_IS(b, L"(5)"); SysFreeString(b);
    IS(VarFormatPercent(&n, 0, -2, -2, -2, 0, &b), S_OK); TEXT_IS(b, L"-500%"); SysFreeString(b);
    IS(VarFormatNumber(&v, 1, -2, -2, -2, 0, &b), S_OK); TEXT_IS(b, L"1,234,567.9"); SysFreeString(b);
}
static void arrays() {
    SAFEARRAYBOUND b[2] = { { 3, 1 }, { 2, 0 } }; LONG at[2] = { 2, 1 }, x = 77, y = 0;
    SAFEARRAY *a = SafeArrayCreate(VT_I4, 2, b); CHECK(a); if (!a) return;
    IS(SafeArrayGetDim(a), 2); IS(SafeArrayGetElemsize(a), 4); LONG l, u; SafeArrayGetLBound(a, 1, &l); SafeArrayGetUBound(a, 1, &u); IS(l, 1); IS(u, 3);
    IS(SafeArrayPutElement(a, at, &x), S_OK); IS(SafeArrayGetElement(a, at, &y), S_OK); IS(y, 77);
    int *p; IS(SafeArrayAccessData(a, (void **)&p), S_OK); IS(p[1 * 3 + 1], 77); IS(SafeArrayDestroy(a), DISP_E_ARRAYISLOCKED); SafeArrayUnaccessData(a);
    at[0] = 4; IS(SafeArrayGetElement(a, at, &y), DISP_E_BADINDEX);
    VARTYPE t; IS(SafeArrayGetVartype(a, &t), S_OK); IS(t, VT_I4); IS(SafeArrayDestroy(a), S_OK);
    a = SafeArrayCreateVector(VT_BSTR, 0, 2); BSTR s = SysAllocString(L"one"), r = NULL; at[0] = 1; SafeArrayPutElement(a, at, s); SysFreeString(s);
    SafeArrayGetElement(a, at, &r); TEXT_IS(r, L"one"); SysFreeString(r);
    SAFEARRAY *c = NULL; IS(SafeArrayCopy(a, &c), S_OK); IS(SafeArrayDestroy(a), S_OK); SafeArrayGetElement(c, at, &r); TEXT_IS(r, L"one"); SysFreeString(r);
    SAFEARRAYBOUND m = { 5, 0 }; IS(SafeArrayRedim(c, &m), S_OK); IS(c->rgsabound[0].cElements, 5); IS(SafeArrayDestroy(c), S_OK);
}
static void ordinals() {
    HMODULE m = GetModuleHandleA("oleaut32.dll");
    static const struct { WORD n; const char *name; } list[] = {
        { 2, "SysAllocString" }, { 3, "SysReAllocString" }, { 4, "SysAllocStringLen" }, { 5, "SysReAllocStringLen" }, { 6, "SysFreeString" }, { 7, "SysStringLen" },
        { 8, "VariantInit" }, { 9, "VariantClear" }, { 10, "VariantCopy" }, { 11, "VariantCopyInd" }, { 12, "VariantChangeType" }, { 15, "SafeArrayCreate" }, { 16, "SafeArrayDestroy" },
        { 17, "SafeArrayGetDim" }, { 18, "SafeArrayGetElemsize" }, { 19, "SafeArrayGetUBound" }, { 20, "SafeArrayGetLBound" }, { 23, "SafeArrayAccessData" }, { 24, "SafeArrayUnaccessData" },
        { 25, "SafeArrayGetElement" }, { 26, "SafeArrayPutElement" }, { 149, "SysStringByteLen" }, { 150, "SysAllocStringByteLen" }, { 184, "SystemTimeToVariantTime" }, { 185, "VariantTimeToSystemTime" },
        { 200, "GetErrorInfo" }, { 201, "SetErrorInfo" }, { 202, "CreateErrorInfo" }, { 411, "SafeArrayCreateVector" } };
    for (auto &x : list) { FARPROC a = GetProcAddress(m, x.name), b = GetProcAddress(m, (LPCSTR)(ULONG_PTR)x.n); if (!a || a != b) { printf("  #%d isn't %s\n", x.n, x.name); failures++; } }
}
static const Test tests[] = { { "variants", variants }, { "arithmetic", arithmetic }, { "dates", dates }, { "formats", formats }, { "arrays", arrays }, { "ordinals", ordinals } };
MAIN(tests)
