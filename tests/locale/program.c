// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only

// tests/locale/program.c PART: the user's locale, its languages and the keyboard's layout, which run.sh says by
// MAST_LOCALE, MAST_LANGUAGE and MAST_KEYBOARD. What is expected is what Windows has, from its documentation or as is
// commonly known; where the Mac's Unicode data differs from it, nothing is asked here and docs/specification.md says so.
#define _WIN32_WINNT 0x0A00
#include <windows.h>
#include <commctrl.h>
#include <stdio.h>
#include <wchar.h>

static int failed, checked;
static void utf8(const WCHAR *w, char *to, int room) { WideCharToMultiByte(CP_UTF8, 0, w, -1, to, room, NULL, NULL); }
#define CHECK(c, ...) do { checked++; if (!(c)) { failed++; printf("line %d: ", __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)
static void same(int line, const char *what, const WCHAR *is, const WCHAR *wanted) {
    checked++;
    if (!wcscmp(is, wanted)) return;
    char a[600], b[600];
    utf8(is, a, 600); utf8(wanted, b, 600);
    failed++;
    printf("line %d: %s is \"%s\", not \"%s\"\n", line, what, a, b);
}
#define SAME(what, is, wanted) same(__LINE__, what, is, wanted)

static const WCHAR *info(LCID l, LCTYPE t) { static WCHAR w[300]; w[0] = 0; if (!GetLocaleInfoW(l, t, w, 300)) wcscpy(w, L"(fails)"); return w; }
static DWORD number(LCID l, LCTYPE t) { DWORD n = 0xFFFF; GetLocaleInfoW(l, t | LOCALE_RETURN_NUMBER, (WCHAR *)&n, 2); return n; }
#define FACT(l, t, wanted) same(__LINE__, #t, info(l, t), wanted)
#define NUMBER(l, t, wanted) do { DWORD n = number(l, t); CHECK(n == (wanted), "%s is %lu, not %d", #t, n, (int)(wanted)); } while (0)
static const SYSTEMTIME day = { 2026, 12, 2, 22, 15, 4, 5, 0 }, may = { 2026, 5, 0, 3, 9, 7, 0, 0 };
static const WCHAR *date(LCID l, DWORD flags, const SYSTEMTIME *t, const WCHAR *picture) { static WCHAR w[300]; w[0] = 0; GetDateFormatW(l, flags, t, picture, w, 300); return w; }
static const WCHAR *hour(LCID l, DWORD flags, const SYSTEMTIME *t) { static WCHAR w[300]; w[0] = 0; GetTimeFormatW(l, flags, t, NULL, w, 300); return w; }
static const WCHAR *amount(LCID l, const WCHAR *n) { static WCHAR w[300]; w[0] = 0; GetNumberFormatW(l, 0, n, NULL, w, 300); return w; }
static const WCHAR *money(LCID l, const WCHAR *n) { static WCHAR w[300]; w[0] = 0; GetCurrencyFormatW(l, 0, n, NULL, w, 300); return w; }

// The locale of a program's own choice, whoever's the user's is.
static void every(void) {
    LCID us = 0x409, de = 0x407, fr = 0x40C, ja = 0x411, tr = 0x41F, ar = 0x401, br = 0x416, hi = 0x439;
    FACT(us, LOCALE_SSHORTDATE, L"M/d/yyyy"); FACT(us, LOCALE_SLONGDATE, L"dddd, MMMM d, yyyy"); FACT(us, LOCALE_STIMEFORMAT, L"h:mm:ss tt");
    FACT(us, LOCALE_SDECIMAL, L"."); FACT(us, LOCALE_STHOUSAND, L","); FACT(us, LOCALE_SCURRENCY, L"$"); FACT(us, LOCALE_SNAME, L"en-US"); FACT(us, LOCALE_SPARENT, L"en"); FACT(us, LOCALE_SDURATION, L"h:mm:ss");
    FACT(us, LOCALE_SENGLISHDISPLAYNAME, L"English (United States)"); NUMBER(us, LOCALE_IFIRSTDAYOFWEEK, 6); NUMBER(us, LOCALE_IMEASURE, 1);
    SAME("long date", date(us, DATE_LONGDATE, &day, NULL), L"Tuesday, December 22, 2026"); SAME("time", hour(us, 0, &day), L"3:04:05 PM");
    SAME("number", amount(us, L"-1234567.891"), L"-1,234,567.89"); SAME("money", money(us, L"-1234.5"), L"($1,234.50)");

    FACT(de, LOCALE_SSHORTDATE, L"dd.MM.yyyy"); FACT(de, LOCALE_SLONGDATE, L"dddd, d. MMMM yyyy"); FACT(de, LOCALE_STIMEFORMAT, L"HH:mm:ss"); FACT(de, LOCALE_SSHORTTIME, L"HH:mm");
    FACT(de, LOCALE_SDECIMAL, L","); FACT(de, LOCALE_STHOUSAND, L"."); FACT(de, LOCALE_SLIST, L";"); FACT(de, LOCALE_SCURRENCY, L"\u20AC"); FACT(de, LOCALE_SINTLSYMBOL, L"EUR");
    FACT(de, LOCALE_SABBREVLANGNAME, L"DEU"); FACT(de, LOCALE_SISO639LANGNAME, L"de"); FACT(de, LOCALE_SISO3166CTRYNAME, L"DE"); FACT(de, LOCALE_SISO3166CTRYNAME2, L"DEU");
    FACT(de, LOCALE_SENGLISHDISPLAYNAME, L"German (Germany)"); FACT(de, LOCALE_SNATIVEDISPLAYNAME, L"Deutsch (Deutschland)"); FACT(de, LOCALE_SENGLANGUAGE, L"German"); FACT(de, LOCALE_SENGCOUNTRY, L"Germany");
    FACT(de, LOCALE_SDAYNAME1, L"Montag"); FACT(de, LOCALE_SDAYNAME7, L"Sonntag"); FACT(de, LOCALE_SABBREVDAYNAME1, L"Mo"); FACT(de, LOCALE_SMONTHNAME3, L"M\u00E4rz"); FACT(de, LOCALE_SABBREVMONTHNAME12, L"Dez");
    NUMBER(de, LOCALE_ILANGUAGE, 0x407); NUMBER(de, LOCALE_IDEFAULTANSICODEPAGE, 1252); NUMBER(de, LOCALE_IDEFAULTCODEPAGE, 850); NUMBER(de, LOCALE_ICOUNTRY, 49); NUMBER(de, LOCALE_IGEOID, 94);
    NUMBER(de, LOCALE_IFIRSTDAYOFWEEK, 0); NUMBER(de, LOCALE_IFIRSTWEEKOFYEAR, 2); NUMBER(de, LOCALE_IMEASURE, 0); NUMBER(de, LOCALE_ICURRENCY, 3); NUMBER(de, LOCALE_INEGCURR, 8); NUMBER(de, LOCALE_IDATE, 1);
    NUMBER(de, LOCALE_ITIME, 1); NUMBER(de, LOCALE_IPAPERSIZE, 9); NUMBER(de, LOCALE_INEUTRAL, 0); FACT(de, LOCALE_SPARENT, L"de"); FACT(de, LOCALE_SDATE, L"."); FACT(de, LOCALE_STIME, L":");
    SAME("long date", date(de, DATE_LONGDATE, &day, NULL), L"Dienstag, 22. Dezember 2026"); SAME("short date", date(de, 0, &may, NULL), L"03.05.2026"); SAME("time", hour(de, 0, &day), L"15:04:05");
    SAME("no seconds", hour(de, TIME_NOSECONDS, &may), L"09:07"); SAME("picture", date(de, 0, &day, L"ddd, d. MMM yy"), L"Di, 22. Dez 26");
    SAME("number", amount(de, L"-1234567.891"), L"-1.234.567,89"); SAME("money", money(de, L"-1234.5"), L"-1.234,50 \u20AC");

    FACT(fr, LOCALE_SSHORTDATE, L"dd/MM/yyyy"); FACT(fr, LOCALE_SDECIMAL, L","); FACT(fr, LOCALE_SDAYNAME1, L"lundi"); FACT(fr, LOCALE_SMONTHNAME8, L"ao\u00FBt"); FACT(fr, LOCALE_SABBREVLANGNAME, L"FRA"); FACT(fr, LOCALE_SLIST, L";");
    SAME("long date", date(fr, DATE_LONGDATE, &day, NULL), L"mardi 22 d\u00E9cembre 2026"); FACT(fr, LOCALE_SENGLISHDISPLAYNAME, L"French (France)"); NUMBER(fr, LOCALE_IGEOID, 84);
    const WCHAR *gap = info(fr, LOCALE_STHOUSAND);
    CHECK(gap[0] == 0x202F || gap[0] == 0xA0, "the French separator: %x", gap[0]);

    FACT(ja, LOCALE_SSHORTDATE, L"yyyy/MM/dd"); FACT(ja, LOCALE_SLONGDATE, L"yyyy'\u5E74'M'\u6708'd'\u65E5'"); FACT(ja, LOCALE_STIMEFORMAT, L"H:mm:ss"); FACT(ja, LOCALE_SCURRENCY, L"\u00A5"); FACT(ja, LOCALE_S1159, L"\u5348\u524D");
    FACT(ja, LOCALE_SDAYNAME1, L"\u6708\u66DC\u65E5"); NUMBER(ja, LOCALE_IDEFAULTANSICODEPAGE, 932); NUMBER(ja, LOCALE_ICURRDIGITS, 0); NUMBER(ja, LOCALE_IDATE, 2); NUMBER(ja, LOCALE_INEGCURR, 1);
    SAME("long date", date(ja, DATE_LONGDATE, &day, NULL), L"2026\u5E7412\u670822\u65E5"); SAME("money", money(ja, L"1234567"), L"\u00A51,234,567"); FACT(ja, LOCALE_SABBREVLANGNAME, L"JPN");

    FACT(tr, LOCALE_SSHORTDATE, L"d.MM.yyyy"); FACT(tr, LOCALE_SLONGDATE, L"d MMMM yyyy dddd"); FACT(tr, LOCALE_SCURRENCY, L"\u20BA"); NUMBER(tr, LOCALE_IDEFAULTANSICODEPAGE, 1254); NUMBER(tr, LOCALE_IDEFAULTCODEPAGE, 857);
    SAME("long date", date(tr, DATE_LONGDATE, &day, NULL), L"22 Aral\u0131k 2026 Sal\u0131"); FACT(tr, LOCALE_SABBREVLANGNAME, L"TRK");
    FACT(ar, LOCALE_SDAYNAME7, L"\u0627\u0644\u0623\u062D\u062F"); FACT(ar, LOCALE_SMONTHNAME1, L"\u064A\u0646\u0627\u064A\u0631"); NUMBER(ar, LOCALE_IREADINGLAYOUT, 1); NUMBER(ar, LOCALE_IDATE, 1); NUMBER(ar, LOCALE_IDEFAULTANSICODEPAGE, 1256); NUMBER(ar, LOCALE_IFIRSTDAYOFWEEK, 6);
    FACT(ar, LOCALE_SNATIVEDIGITS, L"\u0660\u0661\u0662\u0663\u0664\u0665\u0666\u0667\u0668\u0669"); FACT(ar, LOCALE_SENGLISHDISPLAYNAME, L"Arabic (Saudi Arabia)");
    FACT(br, LOCALE_SSHORTDATE, L"dd/MM/yyyy"); FACT(br, LOCALE_SLONGDATE, L"dddd, d 'de' MMMM 'de' yyyy"); FACT(br, LOCALE_SCURRENCY, L"R$"); FACT(br, LOCALE_SABBREVMONTHNAME1, L"jan"); FACT(br, LOCALE_SABBREVDAYNAME1, L"seg"); FACT(br, LOCALE_SABBREVLANGNAME, L"PTB"); NUMBER(br, LOCALE_ICURRENCY, 2); NUMBER(br, LOCALE_INEGCURR, 9);
    SAME("long date", date(br, DATE_LONGDATE, &day, NULL), L"ter\u00E7a-feira, 22 de dezembro de 2026"); SAME("money", money(br, L"1234.5"), L"R$ 1.234,50");
    // Groups of three and then of two.
    FACT(hi, LOCALE_SGROUPING, L"3;2;0"); SAME("number", amount(hi, L"12345678.9"), L"1,23,45,678.90");
    NUMBERFMTW f = { 0, 1, 32, L".", L",", 1 };
    WCHAR w[300];
    GetNumberFormatW(us, 0, L"12345678", &f, w, 300); SAME("grouping 32", w, L"1,23,45,678");
    f.Grouping = 30; GetNumberFormatW(us, 0, L"12345678", &f, w, 300); SAME("grouping 30", w, L"12345,678");
    // Polish months have a form for the day before them.
    SAME("genitive", date(0x415, 0, &may, L"d MMMM"), L"3 maja"); SAME("nominative", date(0x415, 0, &may, L"MMMM"), L"maj");
    FACT(0x415, LOCALE_SMONTHNAME5, L"maj"); FACT(0x415, LOCALE_SMONTHNAME5 | LOCALE_RETURN_GENITIVE_NAMES, L"maja");

    CHECK(LocaleNameToLCID(L"de-DE", 0) == 0x407 && LocaleNameToLCID(L"DE-de", 0) == 0x407, "LocaleNameToLCID");
    CHECK(LocaleNameToLCID(L"de", 0) == 0x407 && LocaleNameToLCID(L"de", LOCALE_ALLOW_NEUTRAL_NAMES) == 7, "a neutral name");
    CHECK(LocaleNameToLCID(L"es-ES", 0) == 0xC0A && LocaleNameToLCID(L"sr-Latn-RS", 0) == 0x241A && LocaleNameToLCID(L"zh-Hans", LOCALE_ALLOW_NEUTRAL_NAMES) == 4, "numbers that don't follow the rule");
    CHECK(!LocaleNameToLCID(L"xx-YY", 0) && GetLastError() == ERROR_INVALID_PARAMETER, "an unknown name");
    CHECK(LCIDToLocaleName(0x416, w, 300, 0) == 6, "LCIDToLocaleName"); SAME("LCIDToLocaleName", w, L"pt-BR");
    CHECK(LCIDToLocaleName(0x07, w, 300, LOCALE_ALLOW_NEUTRAL_NAMES) == 3, "of a neutral one"); SAME("a neutral name", w, L"de");
    CHECK(LCIDToLocaleName(0x07, w, 300, 0) == 6, "without the flag"); SAME("its main one", w, L"de-DE");
    CHECK(IsValidLocale(0x40C, LCID_INSTALLED) && !IsValidLocale(0x3FF, LCID_INSTALLED) && IsValidLocaleName(L"nl-BE") && !IsValidLocaleName(L"qq"), "IsValidLocale");
    CHECK(ResolveLocaleName(L"de", w, 300) == 6, "ResolveLocaleName"); SAME("ResolveLocaleName", w, L"de-DE");
    ResolveLocaleName(L"en-FJ", w, 300); SAME("a country without one", w, L"en-US");
    CHECK(ConvertDefaultLocale(0x0C) == 0x40C && ConvertDefaultLocale(0x410) == 0x410 && ConvertDefaultLocale(LOCALE_SYSTEM_DEFAULT) == 0x409, "ConvertDefaultLocale");
    VerLanguageNameW(0x413, w, 300); SAME("VerLanguageName", w, L"Dutch (Netherlands)");
    // Turkish has an i with a dot and one without, which only LCMAP_LINGUISTIC_CASING asks for.
    LCMapStringW(tr, LCMAP_UPPERCASE | LCMAP_LINGUISTIC_CASING, L"i\u0131", -1, w, 300); SAME("Turkish capitals", w, L"\u0130I");
    LCMapStringW(tr, LCMAP_LOWERCASE | LCMAP_LINGUISTIC_CASING, L"I\u0130", -1, w, 300); SAME("Turkish small letters", w, L"\u0131i");
    LCMapStringW(tr, LCMAP_UPPERCASE, L"i", -1, w, 300); SAME("without the flag", w, L"I");
    LCMapStringW(de, LCMAP_UPPERCASE | LCMAP_LINGUISTIC_CASING, L"i", -1, w, 300); SAME("in German", w, L"I");
    GetGeoInfoW(94, GEO_ISO3, w, 300, 0); SAME("GEO_ISO3", w, L"DEU"); GetGeoInfoW(122, GEO_ISO2, w, 300, 0); SAME("GEO_ISO2", w, L"JP"); GetGeoInfoW(244, GEO_ISO2, w, 300, 0); SAME("GEO_ISO2", w, L"US");
    char a[100];
    CHECK(GetLocaleInfoA(de, LOCALE_SMONTHNAME3, a, 100) == 5 && !strcmp(a, "M\xE4rz"), "GetLocaleInfoA");
}

static int found_de, found_all;
static BOOL CALLBACK a_locale(WCHAR *w) { found_all++; if (!wcsicmp(w, L"00000407")) found_de++; return TRUE; }
static BOOL CALLBACK a_name(WCHAR *w, DWORD flags, LPARAM data) { if (!wcscmp(w, L"de-DE") && (flags & LOCALE_SPECIFICDATA)) ++*(int *)data; if (!wcscmp(w, L"de") && (flags & LOCALE_NEUTRALDATA)) *(int *)data += 10; return TRUE; }
static BOOL CALLBACK a_picture(WCHAR *w) { static int n; if (!n++) SAME("the first picture", w, L"dd.MM.yyyy"); return TRUE; }
static WCHAR ui[200];
static BOOL CALLBACK a_language(WCHAR *w, LONG_PTR data) { (void)data; wcscat(ui, w); wcscat(ui, L" "); return TRUE; }

// Started with a German region and language.
static void german(void) {
    WCHAR w[300];
    CHECK(GetUserDefaultLCID() == 0x407 && GetUserDefaultLangID() == 0x407 && GetThreadLocale() == 0x407, "the user's locale: %lx %x %lx", GetUserDefaultLCID(), GetUserDefaultLangID(), GetThreadLocale());
    CHECK(GetSystemDefaultLCID() == 0x409 && GetACP() == 1252 && GetOEMCP() == 437, "the system's stay");
    CHECK(GetUserDefaultUILanguage() == 0x407 && GetSystemDefaultUILanguage() == 0x409 && GetThreadUILanguage() == 0x407, "the languages");
    CHECK(GetUserDefaultLocaleName(w, 300) == 6, "GetUserDefaultLocaleName"); SAME("its name", w, L"de-DE");
    CHECK(GetUserGeoID(GEOCLASS_NATION) == 94, "GetUserGeoID: %ld", GetUserGeoID(GEOCLASS_NATION));
    SAME("the user's date", date(LOCALE_USER_DEFAULT, 0, &day, NULL), L"22.12.2026"); SAME("the thread's", date(GetThreadLocale(), 0, &day, NULL), L"22.12.2026"); SAME("the system's", date(LOCALE_SYSTEM_DEFAULT, 0, &day, NULL), L"12/22/2026");
    SAME("money", money(LOCALE_USER_DEFAULT, L"1234.5"), L"1.234,50 \u20AC");
    FACT(LOCALE_USER_DEFAULT, LOCALE_SLOCALIZEDDISPLAYNAME, L"Deutsch (Deutschland)");
    CHECK(EnumSystemLocalesW(a_locale, LCID_INSTALLED) && found_de == 1 && found_all > 130, "EnumSystemLocales: %d of %d", found_de, found_all);
    int names = 0;
    CHECK(EnumSystemLocalesEx(a_name, LOCALE_ALL, (LPARAM)&names, NULL) && names == 11, "EnumSystemLocalesEx: %d", names);
    EnumDateFormatsW(a_picture, LOCALE_USER_DEFAULT, DATE_SHORTDATE);
    EnumUILanguagesW(a_language, MUI_LANGUAGE_NAME, 0); SAME("EnumUILanguages", ui, L"en-US de-DE ");
    CHECK(IsValidLocale(0x407, LCID_SUPPORTED), "IsValidLocale");
    ULONG n = 0, size = 300;
    CHECK(GetUserPreferredUILanguages(MUI_LANGUAGE_NAME, &n, w, &size) && n == 1 && size == 7 && !wcscmp(w, L"de-DE"), "GetUserPreferredUILanguages: %lu", n);
    size = 300;
    CHECK(GetUserPreferredUILanguages(MUI_LANGUAGE_ID, &n, w, &size) && !wcscmp(w, L"0407"), "by number");
    size = 300;
    CHECK(GetSystemPreferredUILanguages(MUI_LANGUAGE_NAME, &n, w, &size) && !wcscmp(w, L"en-US"), "the system's");
    // Resources: the user's language, then another the thread asks for, then English for what is in no other.
    HINSTANCE self = GetModuleHandleW(NULL);
    LoadStringW(self, 1, w, 300); SAME("a text", w, L"Deutsch");
    LoadStringW(self, 33, w, 300); SAME("one that is only English", w, L"Only English");
    CHECK(SetThreadUILanguage(0x40C) == 0x40C && GetThreadUILanguage() == 0x40C, "SetThreadUILanguage");
    LoadStringW(self, 1, w, 300); SAME("in the neutral French", w, L"Fran\u00E7ais");
    CHECK(SetThreadPreferredUILanguages(MUI_LANGUAGE_NAME, L"en-US\0", &n) && n == 1, "SetThreadPreferredUILanguages");
    LoadStringW(self, 1, w, 300); SAME("in English", w, L"English");
    CHECK(SetThreadPreferredUILanguages(0, NULL, &n), "none"); LoadStringW(self, 1, w, 300); SAME("the user's again", w, L"Deutsch");
    CHECK(SetThreadLocale(0x411) && GetThreadLocale() == 0x411 && !SetThreadLocale(0x3FF), "SetThreadLocale");
    // The registry has it in this process.
    HKEY k; DWORD bytes = sizeof w;
    CHECK(!RegOpenKeyExW(HKEY_CURRENT_USER, L"Control Panel\\International", 0, KEY_READ, &k), "the key");
    CHECK(!RegQueryValueExW(k, L"sShortDate", NULL, NULL, (BYTE *)w, &bytes), "sShortDate"); SAME("sShortDate", w, L"dd.MM.yyyy"); bytes = sizeof w;
    RegQueryValueExW(k, L"Locale", NULL, NULL, (BYTE *)w, &bytes); SAME("Locale", w, L"00000407"); bytes = sizeof w;
    RegQueryValueExW(k, L"sDecimal", NULL, NULL, (BYTE *)w, &bytes); SAME("sDecimal", w, L","); RegCloseKey(k);
    // What a program sets is its own and stays.
    CHECK(!RegSetKeyValueW(HKEY_CURRENT_USER, L"Control Panel\\International", L"sList", REG_SZ, L"|", 4), "setting one");
    SAME("a day's name", date(LOCALE_USER_DEFAULT, 0, &day, L"dddd"), L"Dienstag");
    // The date controls.
    INITCOMMONCONTROLSEX all = { sizeof all, ICC_DATE_CLASSES };
    InitCommonControlsEx(&all);
    HWND c = CreateWindowW(MONTHCAL_CLASSW, L"", WS_POPUP, 0, 0, 200, 200, NULL, NULL, self, NULL);
    CHECK(LOWORD(SendMessageW(c, MCM_GETFIRSTDAYOFWEEK, 0, 0)) == 0, "the week begins with Monday");
    DestroyWindow(c);
    c = CreateWindowW(DATETIMEPICK_CLASSW, L"", WS_POPUP | DTS_SHORTDATEFORMAT, 0, 0, 200, 30, NULL, NULL, self, NULL);
    SendMessageW(c, DTM_SETSYSTEMTIME, GDT_VALID, (LPARAM)&day); GetWindowTextW(c, w, 300); SAME("the picker", w, L"22.12.2026"); DestroyWindow(c);
    c = CreateWindowW(DATETIMEPICK_CLASSW, L"", WS_POPUP | DTS_LONGDATEFORMAT, 0, 0, 200, 30, NULL, NULL, self, NULL);
    SendMessageW(c, DTM_SETSYSTEMTIME, GDT_VALID, (LPARAM)&day); GetWindowTextW(c, w, 300); SAME("the long picker", w, L"Dienstag, 22. Dezember 2026"); DestroyWindow(c);
}
// Started with a locale whose language is another's: a Swiss region, French and then German.
static void mixed(void) {
    CHECK(GetUserDefaultLCID() == 0x807 && GetUserDefaultUILanguage() == 0x40C, "the locale and the language apart: %lx %x", GetUserDefaultLCID(), GetUserDefaultUILanguage());
    WCHAR w[300]; ULONG n = 0, size = 300;
    CHECK(GetUserPreferredUILanguages(MUI_LANGUAGE_NAME, &n, w, &size) && n == 2 && !wcscmp(w, L"fr-FR") && !wcscmp(w + 6, L"de-DE"), "both languages: %lu", n);
    LoadStringW(GetModuleHandleW(NULL), 1, w, 300); SAME("a text", w, L"Fran\u00E7ais");
}
static void american(void) {
    WCHAR w[300]; DWORD bytes = sizeof w;
    // After `german` in the same container: only what that program set is there.
    const WCHAR *key = L"Control Panel\\International";
    CHECK(!RegGetValueW(HKEY_CURRENT_USER, key, L"sList", RRF_RT_REG_SZ, NULL, w, &bytes), "what the last program set"); SAME("sList", w, L"|"); bytes = sizeof w;
    CHECK(!RegGetValueW(HKEY_CURRENT_USER, key, L"LocaleName", RRF_RT_REG_SZ, NULL, w, &bytes), "LocaleName"); SAME("LocaleName", w, L"en-US"); bytes = sizeof w;
    CHECK(RegGetValueW(HKEY_CURRENT_USER, key, L"sShortDate", RRF_RT_REG_SZ, NULL, w, &bytes) == ERROR_FILE_NOT_FOUND, "the German one isn't written");
    CHECK(GetUserDefaultLCID() == 0x409 && GetUserDefaultUILanguage() == 0x409 && GetUserGeoID(GEOCLASS_NATION) == 244 && GetThreadLocale() == 0x409, "the user's");
    LoadStringW(GetModuleHandleW(NULL), 1, w, 300); SAME("a text", w, L"English");
    CHECK((ULONG)(ULONG_PTR)GetKeyboardLayout(0) == 0x04090409, "GetKeyboardLayout");
    HWND c = CreateWindowW(MONTHCAL_CLASSW, L"", WS_POPUP, 0, 0, 200, 200, NULL, NULL, NULL, NULL);
    CHECK(LOWORD(SendMessageW(c, MCM_GETFIRSTDAYOFWEEK, 0, 0)) == 6, "the week begins with Sunday");
}

// The keyboard. The virtual keys are those of Windows' layouts, from Microsoft's pictures of them; what is behind AltGr is
// the Mac's.
static BYTE state[256];
static int typed(UINT vk, const char *with, WCHAR *w) {
    memset(state, 0, sizeof state);
    for (; *with; with++) { if (*with == 's') state[VK_SHIFT] = 0x80; if (*with == 'c' || *with == 'g') state[VK_CONTROL] = 0x80; if (*with == 'g') state[VK_MENU] = 0x80; if (*with == 'l') state[VK_CAPITAL] = 1; }
    w[0] = w[1] = 0;
    return ToUnicode(vk, MapVirtualKeyW(vk, MAPVK_VK_TO_VSC), state, w, 8, 0);
}
#define TYPES(vk, with, wanted) do { WCHAR w[10]; int n = typed(vk, with, w); CHECK(n == 1 && w[0] == (wanted), "%x with \"%s\": %d, %x and not %x", (int)(vk), with, n, w[0], (int)(wanted)); } while (0)
#define DEAD(vk, with, accent) do { WCHAR w[10]; int n = typed(vk, with, w); CHECK(n == -1 && w[0] == (accent), "the dead %x: %d, %x", (int)(vk), n, w[0]); } while (0)
#define KEY(scan, vk) do { UINT k = MapVirtualKeyW(scan, MAPVK_VSC_TO_VK); CHECK(k == (UINT)(vk), "scan code %x is %x, not %x", scan, k, (int)(vk)); k = MapVirtualKeyW(vk, MAPVK_VK_TO_VSC); CHECK(k == (scan), "%x is at %x, not %x", (int)(vk), k, scan); } while (0)
#define FOR(c, wanted) do { SHORT k = VkKeyScanW(c); CHECK(k == (SHORT)(wanted), "VkKeyScan of %x: %x, not %x", (int)(c), (USHORT)k, (int)(wanted)); } while (0)
static void layout(ULONG hkl, const WCHAR *name) {
    WCHAR w[20];
    CHECK((ULONG)(ULONG_PTR)GetKeyboardLayout(0) == hkl, "GetKeyboardLayout: %lx", (ULONG)(ULONG_PTR)GetKeyboardLayout(0));
    CHECK(GetKeyboardLayoutNameW(w), "GetKeyboardLayoutName"); CHECK(!wcsicmp(w, name), "GetKeyboardLayoutName");
    HKL all[8];
    CHECK(GetKeyboardLayoutList(0, NULL) >= 1 && GetKeyboardLayoutList(8, all) >= 1 && all[0] == GetKeyboardLayout(0), "GetKeyboardLayoutList");
    // What no layout moves.
    KEY(0x1C, VK_RETURN); KEY(0x39, VK_SPACE); KEY(0x01, VK_ESCAPE); KEY(0x3B, VK_F1); TYPES(VK_SPACE, "", ' '); TYPES(VK_RETURN, "", 13); TYPES(VK_NUMPAD7, "", '7'); FOR(' ', VK_SPACE);
    CHECK(MapVirtualKeyW(VK_RCONTROL, MAPVK_VK_TO_VSC_EX) == 0xE01D && MapVirtualKeyW(0x36, MAPVK_VSC_TO_VK_EX) == VK_RSHIFT && MapVirtualKeyW(VK_DELETE, MAPVK_VK_TO_VSC) == 0x53 && MapVirtualKeyW(VK_DIVIDE, MAPVK_VK_TO_VSC) == 0x35, "the other keys");
    TYPES('C', "c", 3);
}
static void name_is(UINT scan, const WCHAR *wanted) { WCHAR w[40] = L""; GetKeyNameTextW(scan << 16, w, 40); SAME("GetKeyNameText", w, wanted); }
static void two(UINT vk, UINT next, WCHAR a, WCHAR b) {
    WCHAR w[10];
    typed(vk, "", w);
    int n = typed(next, "", w);
    CHECK(b ? n == 2 && w[0] == a && w[1] == b : n == 1 && w[0] == a, "%x and then %x: %d, %x %x", vk, next, n, w[0], w[1]);
}
static void keys(const char *which) {
    WCHAR w[10];
    if (!strcmp(which, "us")) {
        layout(0x04090409, L"00000409");
        KEY(0x10, 'Q'); KEY(0x15, 'Y'); KEY(0x1A, VK_OEM_4); KEY(0x27, VK_OEM_1); KEY(0x29, VK_OEM_3); TYPES('2', "s", '@'); TYPES('A', "l", 'A'); FOR('@', '2' | 1 << 8); FOR('?', VK_OEM_2 | 1 << 8); FOR(0xE9, 0xFFFF); name_is(0x1E, L"A");
        CHECK(typed('Q', "g", w) == 0, "no AltGr"); name_is(0x1C, L"Enter");
    } else if (!strcmp(which, "de")) {
        layout(0x04070407, L"00000407");
        KEY(0x15, 'Z'); KEY(0x2C, 'Y'); KEY(0x10, 'Q'); KEY(0x1A, VK_OEM_1); KEY(0x1B, VK_OEM_PLUS); KEY(0x27, VK_OEM_3); KEY(0x28, VK_OEM_7); KEY(0x0C, VK_OEM_4); KEY(0x0D, VK_OEM_6); KEY(0x29, VK_OEM_5); KEY(0x2B, VK_OEM_2); KEY(0x35, VK_OEM_MINUS); KEY(0x56, VK_OEM_102);
        TYPES(VK_OEM_1, "", 0xFC); TYPES(VK_OEM_1, "s", 0xDC); TYPES(VK_OEM_4, "", 0xDF); TYPES('Z', "", 'z'); TYPES('7', "s", '/'); TYPES(VK_OEM_102, "", '<'); TYPES('Z', "l", 'Z'); TYPES(VK_DECIMAL, "", ',');
        FOR(0xFC, VK_OEM_1); FOR('Z', 'Z' | 1 << 8); FOR('/', '7' | 1 << 8); FOR('-', VK_OEM_MINUS); name_is(0x1A, L"\u00DC"); name_is(0x15, L"Z");
        // Behind AltGr, as the Mac's own layout has it: @ on L, the brackets on 5 and 6.
        TYPES('L', "g", '@'); TYPES('5', "g", '['); FOR('@', 'L' | 6 << 8);
        DEAD(VK_OEM_6, "", 0xB4); TYPES('E', "", 0xE9); two(VK_OEM_6, 'X', 0xB4, 'x'); two(VK_OEM_6, VK_SPACE, 0xB4, 0); DEAD(VK_OEM_5, "", '^'); TYPES('A', "s", 0xC2);
        CHECK(MapVirtualKeyW(VK_OEM_6, MAPVK_VK_TO_CHAR) == (0x80000000u | 0xB4), "MAPVK_VK_TO_CHAR of a dead key: %x", MapVirtualKeyW(VK_OEM_6, MAPVK_VK_TO_CHAR));
        // Asked with 4, a dead key doesn't wait.
        memset(state, 0, sizeof state); CHECK(ToUnicode(VK_OEM_6, 0x0D, state, w, 8, 4) == -1, "without keeping it"); TYPES('E', "", 'e');
        WORD c = 0; memset(state, 0, sizeof state); CHECK(ToAscii(VK_OEM_3, 0x27, state, &c, 0) == 1 && c == 0xF6, "ToAscii: %x", c);
        CHECK(LOWORD((ULONG_PTR)LoadKeyboardLayoutW(L"00000407", 0)) == 0x407, "LoadKeyboardLayout");
    } else if (!strcmp(which, "fr")) {
        layout(0x040C040C, L"0000040C");
        KEY(0x10, 'A'); KEY(0x11, 'Z'); KEY(0x1E, 'Q'); KEY(0x2C, 'W'); KEY(0x27, 'M'); KEY(0x32, VK_OEM_COMMA); KEY(0x33, VK_OEM_PERIOD); KEY(0x34, VK_OEM_2); KEY(0x35, VK_OEM_8); KEY(0x28, VK_OEM_3); KEY(0x1A, VK_OEM_6); KEY(0x1B, VK_OEM_1); KEY(0x02, '1');
        TYPES('A', "", 'a'); TYPES('1', "", '&'); TYPES('1', "s", '1'); TYPES('2', "", 0xE9); TYPES('0', "", 0xE0); TYPES(VK_OEM_3, "", 0xF9); TYPES(VK_OEM_PERIOD, "", ';'); FOR('1', '1' | 1 << 8); FOR(0xE9, '2'); FOR('a', 'A'); name_is(0x10, L"A");
        DEAD(VK_OEM_6, "", '^'); TYPES('E', "", 0xEA); DEAD(VK_OEM_6, "s", 0xA8); TYPES('I', "", 0xEF); two(VK_OEM_6, 'Z', '^', 'z');
    } else if (!strcmp(which, "es")) {
        layout(0x040A0C0A, L"0000040A");
        KEY(0x27, VK_OEM_3); KEY(0x28, VK_OEM_7); KEY(0x1A, VK_OEM_1); KEY(0x0D, VK_OEM_6); KEY(0x0C, VK_OEM_4); KEY(0x2B, VK_OEM_2); KEY(0x29, VK_OEM_5);
        TYPES(VK_OEM_3, "", 0xF1); TYPES(VK_OEM_3, "s", 0xD1); TYPES(VK_OEM_6, "", 0xA1); TYPES(VK_OEM_6, "s", 0xBF); TYPES(VK_OEM_2, "", 0xE7); TYPES('3', "s", 0xB7); FOR(0xF1, VK_OEM_3); name_is(0x27, L"\u00D1");
        DEAD(VK_OEM_7, "", 0xB4); TYPES('A', "", 0xE1); DEAD(VK_OEM_1, "", '`'); TYPES('E', "", 0xE8); DEAD(VK_OEM_7, "s", 0xA8); TYPES('U', "", 0xFC); two(VK_OEM_7, 'T', 0xB4, 't');
        TYPES('2', "g", '@'); TYPES('3', "g", '#');
    } else if (!strcmp(which, "ch")) {
        layout(0x08070807, L"00000807");
        KEY(0x15, 'Z'); KEY(0x1A, VK_OEM_1); KEY(0x1B, VK_OEM_3); KEY(0x27, VK_OEM_7); KEY(0x28, VK_OEM_5); KEY(0x29, VK_OEM_2); KEY(0x2B, VK_OEM_8); KEY(0x0D, VK_OEM_6);
        TYPES(VK_OEM_1, "", 0xFC); TYPES(VK_OEM_1, "s", 0xE8); TYPES(VK_OEM_8, "", '$'); TYPES('4', "s", 0xE7); TYPES('3', "s", '*'); TYPES(VK_DECIMAL, "", '.'); FOR(0xE9, VK_OEM_7 | 1 << 8);
        DEAD(VK_OEM_6, "", '^'); TYPES('O', "", 0xF4); DEAD(VK_OEM_3, "", 0xA8); TYPES('A', "", 0xE4);
    } else if (!strcmp(which, "gb")) {
        layout(0x08090809, L"00000809");
        KEY(0x28, VK_OEM_3); KEY(0x29, VK_OEM_8); KEY(0x2B, VK_OEM_7); KEY(0x56, VK_OEM_5); KEY(0x35, VK_OEM_2); KEY(0x15, 'Y');
        TYPES('3', "s", 0xA3); TYPES('2', "s", '"'); TYPES(VK_OEM_3, "", '\''); TYPES(VK_OEM_3, "s", '@'); TYPES(VK_OEM_7, "", '#'); TYPES(VK_OEM_5, "", '\\'); TYPES(VK_OEM_8, "", '`'); FOR('@', VK_OEM_3 | 1 << 8); FOR('#', VK_OEM_7); FOR(0xA3, '3' | 1 << 8);
    } else if (!strcmp(which, "ru")) {
        layout(0x04190419, L"00000419");
        KEY(0x10, 'Q'); KEY(0x15, 'Y'); TYPES('Q', "", 0x439); TYPES('F', "s", 0x410); FOR(0x439, 'Q');
    } else if (!strcmp(which, "two")) {
        // The French layout in use, and the German one among the Mac's own.
        HKL all[8];
        CHECK(GetKeyboardLayoutList(8, all) == 2 && LOWORD((ULONG_PTR)all[0]) == 0x40C && LOWORD((ULONG_PTR)all[1]) == 0x407, "both");
        CHECK(LoadKeyboardLayoutW(L"00000407", 0) == all[1] && MapVirtualKeyExW(0x15, MAPVK_VSC_TO_VK, all[1]) == 'Z' && MapVirtualKeyExW(0x15, MAPVK_VSC_TO_VK, all[0]) == 'Y', "each by its handle");
        CHECK(VkKeyScanExW(0xFC, all[1]) == VK_OEM_1 && VkKeyScanExW('a', all[0]) == 'A', "VkKeyScanEx");
    }
}

// What a window gets when keys are pressed: run.sh's script presses them, by their places on the US keyboard.
static char heard[2000];
static LRESULT CALLBACK window_proc(HWND h, UINT m, WPARAM w, LPARAM l) {
    const char *name = m == WM_KEYDOWN ? "down" : m == WM_SYSKEYDOWN ? "sysdown" : m == WM_CHAR ? "char" : m == WM_DEADCHAR ? "dead" : m == WM_SYSCHAR ? "syschar" : NULL;
    if (name && (strstr(name, "down") ? w != VK_SHIFT && w != VK_CONTROL && w != VK_MENU : 1)) sprintf(heard + strlen(heard), "%s %x\n", name, (unsigned)w);
    if (m == WM_INPUTLANGCHANGE) sprintf(heard + strlen(heard), "layout %x %x\n", (unsigned)w, (unsigned)l);
    if (m == WM_KEYDOWN && w == VK_ESCAPE) { PostQuitMessage(0); return 0; }
    if (m == WM_SYSCHAR || m == WM_SYSKEYDOWN) return 0;
    return DefWindowProcW(h, m, w, l);
}
static void window(const char *wanted_name) {
    WNDCLASSW c = { .lpfnWndProc = window_proc, .hInstance = GetModuleHandleW(NULL), .lpszClassName = L"Keys" };
    RegisterClassW(&c);
    HWND h = CreateWindowW(L"Keys", L"Keys", WS_OVERLAPPEDWINDOW | WS_VISIBLE, 100, 100, 300, 200, NULL, NULL, c.hInstance, NULL);
    SetFocus(h);
    SetTimer(h, 1, 30000, NULL);
    MSG m;
    while (GetMessageW(&m, NULL, 0, 0) > 0) { if (m.message == WM_TIMER) { CHECK(0, "no Escape came"); break; } TranslateMessage(&m); DispatchMessageW(&m); }
    // A scan code that a program sends itself: the place of the US keyboard's Q.
    INPUT i = { .type = INPUT_KEYBOARD, .ki = { .wScan = 0x10, .dwFlags = KEYEVENTF_SCANCODE } };
    strcat(heard, "sent\n");
    SendInput(1, &i, sizeof i);
    i.ki.dwFlags |= KEYEVENTF_KEYUP;
    SendInput(1, &i, sizeof i);
    while (PeekMessageW(&m, NULL, 0, 0, PM_REMOVE)) if (m.message != WM_QUIT) { TranslateMessage(&m); DispatchMessageW(&m); }
    // The layout changes from the French one to the German one while a dead key waits; 0 is ANSI_CHARSET.
    const char *wanted = !strcmp(wanted_name, "next")
        ? "down 59\nchar 79\ndown dd\ndead 5e\nlayout 0 4070407\ndown 5a\nchar 7a\ndown 45\nchar 65\ndown 1b\nchar 1b\nsent\ndown 51\nchar 71\n"
        : !strcmp(wanted_name, "fr")
        // q is the key A; [ is the dead ^, with e and with x; ctrl+q is Control+A; altgr+5 is {; alt+f.
        ? "down 41\nchar 61\ndown dd\ndead 5e\ndown 45\nchar ea\ndown dd\ndead 5e\ndown 58\nchar 5e\nchar 78\ndown 41\nchar 1\ndown 35\nchar 7b\nsysdown 46\nsyschar 66\ndown 1b\nchar 1b\nsent\ndown 41\nchar 61\n"
        : "down 51\nchar 71\ndown db\nchar 5b\ndown 45\nchar 65\ndown db\nchar 5b\ndown 58\nchar 78\ndown 51\nchar 11\nsysdown 35\nsyschar 35\nsysdown 46\nsyschar 66\ndown 1b\nchar 1b\nsent\ndown 51\nchar 71\n";
    CHECK(!strcmp(heard, wanted), "the window heard\n%s-- and not\n%s", heard, wanted);
}

int main(int count, char **given) {
    const char *part = count > 1 ? given[1] : "every", *more = count > 2 ? given[2] : "";
    if (!strcmp(part, "every")) every();
    if (!strcmp(part, "american")) american();
    if (!strcmp(part, "german")) german();
    if (!strcmp(part, "mixed")) mixed();
    if (!strcmp(part, "keys")) keys(more);
    if (!strcmp(part, "window")) window(more);
    printf("done, %d checked, %d failed\n", checked, failed);
    return failed != 0;
}
