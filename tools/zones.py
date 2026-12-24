#!/usr/bin/env python3
# Copyright 2026 MetalSharp
# SPDX-License-Identifier: AGPL-3.0-only

"""zones.py: makes `resources/zones.txt`, the registry's Time Zones for `tools/hive.py`, and `runtime/src/zone_names.rt`.

Which Windows zone a zone of the Mac's is comes from Unicode's CLDR, as the Mac's ICU has it. The rules are those of the Mac's
time zone database. What a zone is called in a list is made of its offset and its main city."""

import ctypes
import datetime
import os
import struct
import zoneinfo

ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..")
KEY = "Registry\\Machine\\Software\\Microsoft\\Windows NT\\CurrentVersion\\Time Zones"
YEAR, FIRST, LAST = datetime.date.today().year, 2007, 2030
UTC = datetime.timezone.utc
icu = ctypes.CDLL("/usr/lib/libicucore.dylib")


def units(text):
    return (ctypes.c_uint16 * (len(text) + 1))(*map(ord, text))


def asked(function, *arguments):
    room, error = (ctypes.c_uint16 * 128)(), ctypes.c_int(0)
    n = function(*arguments, room, 128, ctypes.byref(error))
    return "".join(map(chr, room[:n])) if error.value <= 0 else ""


def seconds(it):
    return int(it.total_seconds())


def tzi(zone, year):
    """TZI: the bias, that of the standard time and that of the summer time, and when each of these begins, as SYSTEMTIMEs."""
    at = lambda t: datetime.datetime.fromtimestamp(t, UTC).astimezone(zone)
    begin = int(datetime.datetime(year, 1, 1, tzinfo=UTC).timestamp())
    end = int(datetime.datetime(year + 1, 1, 1, tzinfo=UTC).timestamp())
    changes, here = [], begin
    while here < end:
        there = min(here + 86400, end)
        if at(here).utcoffset() != at(there).utcoffset():
            low, high = here, there
            while high - low > 1:
                middle = (low + high) // 2
                low, high = (middle, high) if at(middle).utcoffset() == at(here).utcoffset() else (low, middle)
            changes.append(high)
        here = there
    if len(changes) != 2:
        return struct.pack("<iii32x", -seconds(at(end - 1).utcoffset()) // 60, 0, 0)
    a, b = (seconds(at(t).utcoffset()) for t in changes)
    # Summer is where the clock is ahead, also where the law calls it otherwise.
    (summer, moved), (winter, plain) = ((changes[0], a), (changes[1], b)) if a > b else ((changes[1], b), (changes[0], a))

    def rule(t, before):
        d = datetime.datetime.fromtimestamp(t + before, UTC)
        following = d + datetime.timedelta(days=7)
        # The last one of a month is 5, also if it is the fourth in this year.
        week = 5 if following.month != d.month else (d.day + 6) // 7
        return struct.pack("<8H", 0, d.month, d.isoweekday() % 7, week, d.hour, d.minute, 0, 0)
    return struct.pack("<iii", -plain // 60, 0, -(moved - plain) // 60) + rule(winter, moved) + rule(summer, plain)


def main():
    names = {}
    for it in sorted(zoneinfo.available_timezones()):
        windows = asked(icu.ucal_getWindowsTimeZoneID, units(it), -1)
        if windows:
            names.setdefault(windows, []).append(it)
    out = ["# Made by tools/zones.py. The names are of Unicode's CLDR, under the Unicode License."]
    for windows in sorted(names):
        first = asked(icu.ucal_getTimeZoneIDForWindowsID, units(windows), -1, None)
        zone = zoneinfo.ZoneInfo(first)
        now = tzi(zone, YEAR)
        ahead = -struct.unpack_from("<i", now)[0]
        offset = "(UTC)" if ahead == 0 else "(UTC%s%02d:%02d)" % ("+" if ahead > 0 else "-", abs(ahead) // 60, abs(ahead) % 60)
        city = "Coordinated Universal Time" + windows[3:] if windows.startswith("UTC") else first.split("/")[-1].replace("_", " ")
        out += [f"[{KEY}\\{windows}]", f'Display = sz "{offset} {city}"', f'Std = sz "{windows}"',
                f'Dlt = sz "{windows.replace("Standard", "Daylight")}"', "TZI = binary " + now.hex(" ")]
        years = {year: tzi(zone, year) for year in range(FIRST, LAST + 1)}
        if len(set(years.values())) > 1:
            out += [f"[{KEY}\\{windows}\\Dynamic DST]", f"FirstEntry = dword {FIRST}", f"LastEntry = dword {LAST}"]
            out += [f"{year} = binary {rules.hex(' ')}" for year, rules in years.items()]
    open(os.path.join(ROOT, "resources/zones.txt"), "w", encoding="utf-8").write("\n".join(out) + "\n")
    table = "".join(f"{windows}={','.join(names[windows])};" for windows in sorted(names))
    open(os.path.join(ROOT, "runtime/src/zone_names.rt"), "w", encoding="utf-8").write(
        "// Copyright 2026 MetalSharp\n// SPDX-License-Identifier: AGPL-3.0-only\n\n"
        "//! Made by tools/zones.py: Windows' names of the time zones, from Unicode's CLDR under the Unicode License, each with the\n"
        "//! Mac's names for it.\n\n" f'pub const ZONES: &[u8] = b"{table}";\n')


main()
