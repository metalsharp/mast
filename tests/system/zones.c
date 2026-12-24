// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// zones.c: the time zones that the registry has, their rules by year, and times in a zone that isn't the Mac's. The first argument is the
// zone that the Mac is said to be in.
#include <stdio.h>
#include <time.h>
#include <windows.h>

static int failed;
#define IS(what, got, wanted) do { long long g = (long long)(got), w = (long long)(wanted); if (g != w) { printf("FAIL %s: %lld, not %lld\n", what, g, w); failed = 1; } } while (0)
#define PLACE L"SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion\\Time Zones"

static SYSTEMTIME at(int year, int month, int day, int hour, int minute) { SYSTEMTIME t = { year, month, 0, day, hour, minute, 0, 0 }; return t; }
static int stamp(const SYSTEMTIME *t) { return ((t->wMonth * 100 + t->wDay) * 100 + t->wHour) * 100 + t->wMinute; }

int wmain(int count, wchar_t **words) {
    HKEY all, one;
    IS("open", RegOpenKeyExW(HKEY_LOCAL_MACHINE, PLACE, 0, KEY_READ, &all), 0);
    DWORD keys = 0;
    RegQueryInfoKeyW(all, 0, 0, 0, &keys, 0, 0, 0, 0, 0, 0, 0);
    IS("enough zones", keys > 130, 1);
    // Straight to one of them, and what each has.
    IS("a zone", RegOpenKeyExW(HKEY_LOCAL_MACHINE, PLACE L"\\W. Europe Standard Time", 0, KEY_READ, &one), 0);
    wchar_t text[128];
    DWORD size = sizeof text, kind;
    IS("Std", RegQueryValueExW(one, L"Std", 0, &kind, (BYTE *)text, &size), 0);
    IS("its text", wcscmp(text, L"W. Europe Standard Time"), 0);
    struct { LONG bias, plain, summer; SYSTEMTIME winter, spring; } tzi;
    size = sizeof tzi;
    IS("TZI", RegQueryValueExW(one, L"TZI", 0, &kind, (BYTE *)&tzi, &size), 0);
    IS("bias", tzi.bias, -60); IS("summer", tzi.summer, -60); IS("October", tzi.winter.wMonth, 10); IS("the last", tzi.winter.wDay, 5); IS("at three", tzi.winter.wHour, 3); IS("March", tzi.spring.wMonth, 3);

    DYNAMIC_TIME_ZONE_INFORMATION d, pacific = { 0 }, brazil = { 0 };
    DWORD i = 0, found = 0;
    for (; EnumDynamicTimeZoneInformation(i, &d) == 0; i++) {
        if (!wcscmp(d.TimeZoneKeyName, L"Pacific Standard Time")) { pacific = d; found++; }
        if (!wcscmp(d.TimeZoneKeyName, L"E. South America Standard Time")) { brazil = d; found++; }
    }
    IS("as many", i, keys); IS("both", found, 2); IS("Los Angeles", pacific.Bias, 480);
    IS("summer's name", wcscmp(pacific.DaylightName, L"Pacific Daylight Time"), 0);

    // The second Sunday of March and the first of November, at two.
    SYSTEMTIME t, back;
    struct { SYSTEMTIME utc; int local; } times[] = {
        { at(2026, 1, 15, 12, 0), 1150400 }, { at(2026, 7, 15, 12, 0), 7150500 }, { at(2026, 3, 8, 9, 59), 3080159 }, { at(2026, 3, 8, 10, 0), 3080300 },
        { at(2026, 11, 1, 8, 59), 11010159 }, { at(2026, 11, 1, 9, 0), 11010100 }, { at(2026, 1, 1, 3, 0), 12311900 },
    };
    for (int k = 0; k < 7; k++) {
        IS("to local", SystemTimeToTzSpecificLocalTime((TIME_ZONE_INFORMATION *)&pacific, &times[k].utc, &t), 1);
        IS("local", stamp(&t), times[k].local);
        // The hour that comes twice is the first or the second.
        if (k == 5 || k == 4) continue;
        IS("to UTC", TzSpecificLocalTimeToSystemTime((TIME_ZONE_INFORMATION *)&pacific, &t, &back), 1);
        IS("UTC", stamp(&back), stamp(&times[k].utc));
    }
    // Where it is summer over the turn of the year: Brazil, up to 2019.
    TIME_ZONE_INFORMATION old, now;
    IS("2015", GetTimeZoneInformationForYear(2015, &brazil, &old), 1); IS("had summer time", old.DaylightDate.wMonth, 10); IS("to February", old.StandardDate.wMonth, 2);
    IS("2024", GetTimeZoneInformationForYear(2024, &brazil, &now), 1); IS("has none", now.DaylightDate.wMonth, 0);
    SYSTEMTIME new_year = at(2015, 1, 1, 12, 0);
    SystemTimeToTzSpecificLocalTime(&old, &new_year, &t); IS("in its summer", stamp(&t), 1011000);
    SystemTimeToTzSpecificLocalTime(&now, &new_year, &t); IS("without it", stamp(&t), 1010900);

    // The Mac's own.
    GetDynamicTimeZoneInformation(&d);
    IS("the key's name", wcscmp(d.TimeZoneKeyName, words[1]), 0); IS("the name", wcscmp(d.StandardName, words[1]), 0);
    if (failed) printf("the zone is %ls, %ls\n", d.TimeZoneKeyName, d.StandardName);
    char called[64]; WideCharToMultiByte(CP_ACP, 0, words[1], -1, called, 64, 0, 0);
    IS("C's name", strcmp(_tzname[0], called), 0);
    puts(failed ? "zones: failed" : "zones: passed");
    return failed;
}
