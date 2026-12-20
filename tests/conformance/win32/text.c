// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only

// Code pages, comparing and mapping text, formatting.

#include "../test.h"

static wchar w[300];
static char a[300];

static void conversions(void) {
    i32 used;
    FOR(MultiByteToWideChar); CASE("UTF-8 with its zero"); LAST(MultiByteToWideChar(65001, 0, "h\xC3\xA9\xE2\x82\xAC\xF0\x9F\x98\x80", -1, w, 300), 6, ANY); WIDE("text", w, L"h\xE9\x20AC\xD83D\xDE00");
    CASE("only the size"); LAST(MultiByteToWideChar(65001, 0, "abc", 3, 0, 0), 3, ANY);
    CASE("a count has no zero added"); w[3] = 0x7777; LAST(MultiByteToWideChar(65001, 0, "abc", 3, w, 300), 3, ANY); IS("the unit after", w[3], 0x7777);
    CASE("too small"); LAST(MultiByteToWideChar(65001, 0, "abc", 3, w, 2), 0, ERROR_INSUFFICIENT_BUFFER);
    CASE("size 0"); LAST(MultiByteToWideChar(65001, 0, "abc", 0, w, 2), 0, ERROR_INVALID_PARAMETER);
    CASE("MB_ERR_INVALID_CHARS"); LAST(MultiByteToWideChar(65001, 8, "a\xFF", 2, w, 300), 0, ERROR_NO_UNICODE_TRANSLATION);
    CASE("invalid UTF-8 becomes U+FFFD"); LAST(MultiByteToWideChar(65001, 0, "a\xFF" "b", 4, w, 300), 4, ANY); WIDE("text", w, L"a\xFFFD" L"b");
    CASE("UTF-8 takes no MB_PRECOMPOSED"); LAST(MultiByteToWideChar(65001, 1, "a", 1, w, 300), 0, ERROR_INVALID_FLAGS);
    CASE("code page 1252"); LAST(MultiByteToWideChar(1252, 0, "\x80\xE9", 3, w, 300), 3, ANY); WIDE("text", w, L"\x20AC\xE9");
    CASE("CP_ACP"); MultiByteToWideChar(0, 0, "\x80\xE9", 3, w, 300); WIDE("text", w, L"\x20AC\xE9");
    CASE("CP_OEMCP"); MultiByteToWideChar(1, 0, "\x82", 2, w, 300); WIDE("text", w, L"\xE9");
    CASE("a code page that doesn't exist"); LAST(MultiByteToWideChar(5, 0, "a", 1, w, 300), 0, ERROR_INVALID_PARAMETER);
    CASE("source and destination are the same"); LAST(MultiByteToWideChar(0, 0, (char *)w, 1, w, 300), 0, ERROR_INVALID_PARAMETER);

    FOR(WideCharToMultiByte); CASE("UTF-8"); LAST(WideCharToMultiByte(65001, 0, L"\xE9\x20AC\xD83D\xDE00", -1, a, 300, 0, 0), 10, ANY); TEXT("text", a, "\xC3\xA9\xE2\x82\xAC\xF0\x9F\x98\x80");
    CASE("a lone surrogate becomes U+FFFD"); WideCharToMultiByte(65001, 0, L"\xD800", -1, a, 300, 0, 0); TEXT("text", a, "\xEF\xBF\xBD");
    CASE("WC_ERR_INVALID_CHARS"); LAST(WideCharToMultiByte(65001, 0x80, L"\xD800", -1, a, 300, 0, 0), 0, ERROR_NO_UNICODE_TRANSLATION);
    CASE("UTF-8 takes no default character"); LAST(WideCharToMultiByte(65001, 0, L"a", -1, a, 300, "x", &used), 0, ERROR_INVALID_PARAMETER);
    CASE("1252 with a default character"); used = 0; LAST(WideCharToMultiByte(1252, 0, L"a\x4E2D\xE9", -1, a, 300, "!", &used), 4, ANY); TEXT("text", a, "a!\xE9"); IS("used", used, 1);
    CASE("1252 without one"); used = 7; WideCharToMultiByte(1252, 0, L"a", -1, a, 300, 0, &used); IS("used", used, 0);
    CASE("too small"); LAST(WideCharToMultiByte(65001, 0, L"abc", -1, a, 3, 0, 0), 0, ERROR_INSUFFICIENT_BUFFER);
    CASE("only the size"); LAST(WideCharToMultiByte(65001, 0, L"\x20AC", 1, 0, 0, 0, 0), 3, ANY);

    FOR(GetACP); CASE("English Windows"); IS("result", GetACP(), 1252); FOR(GetOEMCP); CASE("English Windows"); IS("result", GetOEMCP(), 437);
    FOR(IsValidCodePage); CASE("1252"); IS("result", IsValidCodePage(1252), 1); CASE("12345"); IS("result", IsValidCodePage(12345), 0);
    CPINFO c; FOR(GetCPInfo); CASE("1252"); IS("result", GetCPInfo(1252, &c), 1); IS("largest character", c.max, 1); IS("default", c.preset[0], '?'); IS("lead bytes", c.lead[0], 0);
    CASE("UTF-8"); IS("result", GetCPInfo(65001, &c), 1); IS("largest character", c.max, 4); CASE("none"); LAST(GetCPInfo(12345, &c), 0, ERROR_INVALID_PARAMETER);
    FOR(IsDBCSLeadByte); CASE("1252 has none"); IS("result", IsDBCSLeadByte(0x81), 0);
}

static void comparisons(void) {
    FOR(CompareStringOrdinal); CASE("equal"); IS("result", CompareStringOrdinal(L"abc", -1, L"abc", 3, 0), 2); CASE("less"); IS("result", CompareStringOrdinal(L"ab", -1, L"abc", -1, 0), 1);
    CASE("case counts"); IS("result", CompareStringOrdinal(L"a", -1, L"B", -1, 0), 3); CASE("case doesn't"); IS("result", CompareStringOrdinal(L"a", -1, L"B", -1, 1), 1);
    CASE("\xC3\xA9 and \xC3\x89"); IS("result", CompareStringOrdinal(L"\xE9", -1, L"\xC9", -1, 1), 2); CASE("NULL"); LAST(CompareStringOrdinal(0, -1, L"a", -1, 1), 0, ERROR_INVALID_PARAMETER);
    FOR(CompareStringW); CASE("words, by language"); IS("a before B", CompareStringW(0x409, 0, L"a", -1, L"B", -1), 1); IS("a before A", CompareStringW(0x409, 0, L"a", -1, L"A", -1), 1);
    CASE("NORM_IGNORECASE"); IS("result", CompareStringW(0x409, 1, L"HELLO", -1, L"hello", -1), 2); CASE("a count of 0"); IS("result", CompareStringW(0x409, 0, L"x", 0, L"y", 0), 2);
    FOR(lstrcmpW); CASE("equal"); IS("result", lstrcmpW(L"x", L"x"), 0); CASE("less"); TRUE_("sign", (i32)lstrcmpW(L"a", L"b") < 0); FOR(lstrcmpiA); CASE("case"); IS("result", lstrcmpiA("ABC", "abc"), 0);
    FOR(lstrlenW); CASE("a text"); IS("result", lstrlenW(L"four"), 4); CASE("NULL"); IS("result", lstrlenW(0), 0);
    FOR(lstrcpynW); CASE("cut"); lstrcpynW(w, L"abcdef", 4); WIDE("text", w, L"abc"); FOR(lstrcatA); CASE("two"); lstrcpyA(a, "ab"); lstrcatA(a, "cd"); TEXT("text", a, "abcd");

    FOR(LCMapStringW); CASE("LCMAP_UPPERCASE"); IS("result", LCMapStringW(0x409, 0x200, L"a\xE9z", -1, w, 300), 4); WIDE("text", w, L"A\xC9Z");
    CASE("LCMAP_LOWERCASE"); LCMapStringW(0x409, 0x100, L"A\xC9Z", -1, w, 300); WIDE("text", w, L"a\xE9z"); CASE("only the size"); IS("result", LCMapStringW(0x409, 0x200, L"abc", 3, 0, 0), 3);
    CASE("too small"); LAST(LCMapStringW(0x409, 0x200, L"abc", 3, w, 2), 0, ERROR_INSUFFICIENT_BUFFER);
    u16 kinds[4]; FOR(GetStringTypeW); CASE("CT_CTYPE1"); IS("result", GetStringTypeW(1, L"A1 \xE9", 4, kinds), 1);
    IS("A", kinds[0] & 0x1FF, 0x181); IS("1", kinds[1] & 0x1FF, 0x84); IS("space", kinds[2] & 0x1FF, 0x48); IS("\xC3\xA9", kinds[3] & 0x107, 0x102);

    FOR(GetLocaleInfoW); CASE("LOCALE_SDECIMAL"); IS("result", GetLocaleInfoW(0x409, 0xE, w, 300), 2); WIDE("text", w, L"."); CASE("LOCALE_SISO639LANGNAME"); GetLocaleInfoW(0x409, 0x59, w, 300); WIDE("text", w, L"en");
    CASE("LOCALE_SDAYNAME1 is Monday"); GetLocaleInfoW(0x409, 0x2A, w, 300); WIDE("text", w, L"Monday"); CASE("LOCALE_RETURN_NUMBER"); u32 n = 0; IS("result", GetLocaleInfoW(0x409, 0x20001004, (wchar *)&n, 2), 2); IS("ANSI code page", n, 1252);
    FOR(LocaleNameToLCID); CASE("en-US"); IS("result", LocaleNameToLCID(L"en-US", 0), 0x409); FOR(LCIDToLocaleName); CASE("0x409"); IS("result", LCIDToLocaleName(0x409, w, 300, 0), 6); WIDE("text", w, L"en-US");

    SYSTEMTIME t = {2024, 2, 4, 29, 13, 5, 9, 0};
    FOR(GetDateFormatW); CASE("pictures"); IS("result", GetDateFormatW(0x409, 0, &t, L"dddd, d MMMM yyyy 'at' ddd dd MMM MM M yy", w, 300), 49); WIDE("text", w, L"Thursday, 29 February 2024 at Thu 29 Feb 02 2 24");
    CASE("DATE_SHORTDATE"); GetDateFormatW(0x409, 1, &t, 0, w, 300); WIDE("text", w, L"2/29/2024"); CASE("a day that doesn't exist"); t.day = 31; LAST(GetDateFormatW(0x409, 0, &t, L"d", w, 300), 0, ERROR_INVALID_PARAMETER); t.day = 29;
    FOR(GetTimeFormatW); CASE("pictures"); GetTimeFormatW(0x409, 0, &t, L"h:mm:ss tt|HH|H|hh|t", w, 300); WIDE("text", w, L"1:05:09 PM|13|13|01|P"); CASE("the usual format"); GetTimeFormatW(0x409, 0, &t, 0, w, 300); WIDE("text", w, L"1:05:09 PM");
}

static void messages(void) {
    u64 list[3] = {(u64)L"one", 42, (u64)L"three"};
    FOR(FormatMessageW); CASE("FORMAT_MESSAGE_FROM_SYSTEM"); IS("result", FormatMessageW(0x1000 | 0x200, 0, 2, 0, w, 300, 0), 44); WIDE("text", w, L"The system cannot find the file specified.\r\n");
    CASE("no such message"); LAST(FormatMessageW(0x1000 | 0x200, 0, 0x7FFFFFF, 0, w, 300, 0), 0, 317);
    CASE("FORMAT_MESSAGE_FROM_STRING with an argument array"); FormatMessageW(0x400 | 0x2000, L"%1 and %2!5d! and %3!S!%% %0 no more", 0, 0, w, 300, (u64[]){(u64)L"one", 42, (u64)"bytes"}); WIDE("text", w, L"one and    42 and bytes% ");
    CASE("FORMAT_MESSAGE_IGNORE_INSERTS"); FormatMessageW(0x400 | 0x200, L"%1 stays", 0, 0, w, 300, list); WIDE("text", w, L"%1 stays"); CASE("%n and %t"); FormatMessageW(0x400 | 0x2000, L"a%nb%tc", 0, 0, w, 300, list); WIDE("text", w, L"a\r\nb\tc");
    CASE("FORMAT_MESSAGE_ALLOCATE_BUFFER"); wchar *p = 0; IS("result", FormatMessageW(0x100 | 0x400 | 0x200, L"made", 0, 0, (wchar *)&p, 0, 0), 4); WIDE("text", p, L"made"); LocalFree(p);
    CASE("too small"); LAST(FormatMessageW(0x400 | 0x200, L"long text", 0, 0, w, 4, 0), 0, ERROR_INSUFFICIENT_BUFFER);
    FOR(FormatMessageA); CASE("FORMAT_MESSAGE_FROM_SYSTEM"); IS("result", FormatMessageA(0x1000 | 0x200, 0, 5, 0, a, 300, 0), 19); TEXT("text", a, "Access is denied.\r\n");
}

void test(void) { conversions(); comparisons(); messages(); }
