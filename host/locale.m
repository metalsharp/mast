// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only

// host/locale.m: the Mac's region, languages and keyboard layouts, as runtime/src/locale.rt and user.rt ask for them.
//
// A locale's facts come from the Unicode data that macOS has, through Foundation, with pictures of dates and times
// rewritten as Windows writes them. WINDOWS below has those that are known to differ on Windows.
//
// A layout is what the Mac's keyboard types, asked of UCKeyTranslate, and the virtual keys that Windows gives the
// keys of such a keyboard, from tables here. The US layout has no part in it: everything about it is as it was, in
// ui.m and in the runtime.
#import <Carbon/Carbon.h>
#import <Foundation/Foundation.h>
#include <pthread.h>
#include <stdatomic.h>
#include "layout.h"

// The names of runtime/src/locale.rt.
enum { REGION = 1, LANGUAGES = 2, FACT = 3, LAYOUT = 10, LAYOUT_KEY = 11, LAYOUT_SCAN = 12, LAYOUT_TEXT = 13, LAYOUT_LANGUAGE = 14 };
#define MISSING (~0ull)

// Languages and regions.

static uint64_t give(NSString *t, char *to, uint64_t room) {
    const char *u = [t UTF8String];
    size_t n = u ? strlen(u) : 0;
    if (n >= room) return 0;
    if (n) memcpy(to, u, n);
    to[n] = 0;
    return n;
}
/// `en_US@calendar=...` as `en-US`; a script stays.
static NSString *plain(NSString *name) {
    NSRange at = [name rangeOfString:@"@"];
    if (at.location != NSNotFound) name = [name substringToIndex:at.location];
    return [name stringByReplacingOccurrencesOfString:@"_" withString:@"-"];
}
static NSString *region(void) {
    const char *own = getenv("MAST_LOCALE");
    if (own && *own) return plain([NSString stringWithUTF8String:own]);
    return plain([[NSLocale currentLocale] localeIdentifier]);
}
static NSString *languages(void) {
    const char *own = getenv("MAST_LANGUAGE");
    if (own && *own) return [plain([NSString stringWithUTF8String:own]) stringByReplacingOccurrencesOfString:@"," withString:@";"];
    NSMutableArray *all = [NSMutableArray array];
    for (NSString *l in [NSLocale preferredLanguages]) if ([all count] < 8) [all addObject:plain(l)];
    return [all componentsJoinedByString:@";"];
}

// What Windows has otherwise than the Unicode data; from its documentation and from what is commonly known of it.
static const struct { const char *name; uint32_t what; const char *text; } WINDOWS[] = {
    { "ja-JP", 0x20, "yyyy'年'M'月'd'日'" }, { "ja-JP", 0x14, "¥" },
    { "zh-CN", 0x20, "yyyy'年'M'月'd'日'" }, { "zh-SG", 0x20, "yyyy'年'M'月'd'日'" }, { "zh-TW", 0x20, "yyyy'年'M'月'd'日'" },
    { "zh-CN", 0x14, "¥" }, { "ar-SA", 0x14, "ر.س." },
    { "ko-KR", 0x1F, "yyyy-MM-dd" }, { "en-GB", 0x20, "dd MMMM yyyy" }, { "en-AU", 0x1F, "d/MM/yyyy" },
    { "da-DK", 0x1F, "dd-MM-yyyy" }, { "da-DK", 0x20, "d. MMMM yyyy" }, { "da-DK", 0x1003, "HH:mm:ss" }, { "da-DK", 0x79, "HH:mm" },
    { "sv-SE", 0x20, "'den 'd MMMM yyyy" }, { "nl-NL", 0x1F, "d-M-yyyy" }, { "pl-PL", 0x1F, "dd.MM.yyyy" }, { "es-ES", 0x1F, "dd/MM/yyyy" },
    { "ru-RU", 0x20, "d MMMM yyyy 'г.'" }, { "uk-UA", 0x20, "d MMMM yyyy' р.'" }, { "he-IL", 0x1F, "dd/MM/yyyy" }, { "hi-IN", 0x1F, "dd-MM-yyyy" }, { "hi-IN", 0x1003, "HH:mm:ss" }, { "hi-IN", 0x79, "HH:mm" },
    { "vi-VN", 0x1F, "dd/MM/yyyy" }, { "de-CH", 0x0C, ";" }, { "fr-CH", 0x0C, ";" }, { "it-CH", 0x0C, ";" }, { "pt-PT", 0x100C, "0" },
};

/// A picture of Unicode's as Windows writes it. Fields that Windows has none for go, with the space before them.
static NSString *picture(NSString *from, BOOL date) {
    NSMutableString *to = [NSMutableString string];
    NSUInteger n = [from length], i = 0;
    while (i < n) {
        unichar c = [from characterAtIndex:i];
        NSUInteger k = 1;
        if (c == '\'') {
            // Quotes are the same in both.
            while (i + k < n && [from characterAtIndex:i + k] != '\'') k++;
            [to appendString:[from substringWithRange:NSMakeRange(i, k + 1 > n - i ? n - i : k + 1)]];
            i += k + 1;
            continue;
        }
        while (i + k < n && [from characterAtIndex:i + k] == c) k++;
        NSString *as = nil;
        if (date) switch (c) {
            case 'E': case 'e': case 'c': as = k > 3 ? @"dddd" : @"ddd"; break;
            case 'd': as = k > 1 ? @"dd" : @"d"; break;
            case 'M': case 'L': as = [@"MMMM" substringToIndex:k > 4 ? 4 : k]; break;
            case 'y': case 'u': as = @"yyyy"; break;
            case 'G': as = @"gg"; break;
        } else switch (c) {
            case 'h': case 'K': as = k > 1 ? @"hh" : @"h"; break;
            case 'H': case 'k': as = k > 1 ? @"HH" : @"H"; break;
            case 'm': as = k > 1 ? @"mm" : @"m"; break;
            case 's': as = k > 1 ? @"ss" : @"s"; break;
            case 'a': case 'b': case 'B': as = @"tt"; break;
            case 'z': case 'v': case 'Z': as = @""; break;
        }
        if (as) [to appendString:as];
        // Letters and signs of other scripts stand in quotes on Windows; the marks of direction it doesn't write.
        else if (c == 0x200F || c == 0x200E || c == 0x61C) {}
        else if (c == 0x202F || c == 0xA0) [to appendString:@" "];
        else if (c > 0x7F) {
            // Those next to each other in one pair of quotes.
            NSUInteger end = i + k;
            while (end < n && [from characterAtIndex:end] > 0x7F) end++;
            [to appendFormat:@"'%@'", [from substringWithRange:NSMakeRange(i, end - i)]];
            i = end;
            continue;
        } else [to appendString:[from substringWithRange:NSMakeRange(i, k)]];
        i += k;
    }
    return [to stringByTrimmingCharactersInSet:[NSCharacterSet whitespaceCharacterSet]];
}
/// LOCALE_ICURRENCY: 0 `$1`, 1 `1$`, 2 `$ 1`, 3 `1 $`, from a pattern such as `#,##0.00 ¤`.
static int money(NSString *p) {
    NSUInteger at = [p rangeOfString:@"¤"].location, digit = [p rangeOfCharacterFromSet:[NSCharacterSet characterSetWithCharactersInString:@"#0"]].location;
    if (at == NSNotFound || digit == NSNotFound) return 0;
    BOOL apart = [p rangeOfCharacterFromSet:[NSCharacterSet whitespaceCharacterSet]].location != NSNotFound || [p rangeOfString:@"\u00A0"].location != NSNotFound || [p rangeOfString:@"\u202F"].location != NSNotFound;
    return (at < digit ? 0 : 1) + (apart ? 2 : 0);
}
static NSString *joined(int first, int second) { return second ? [NSString stringWithFormat:@"%d;%d;0", first, second] : first ? [NSString stringWithFormat:@"%d;0", first] : @"0;0"; }
static NSString *without_marks(NSString *t) {
    for (NSString *mark in @[@"\u200E", @"\u200F", @"\u061C"]) t = [t stringByReplacingOccurrencesOfString:mark withString:@""];
    return t;
}
static NSString *language_in(NSLocale *in, NSString *name, NSLocale *of) {
    // Windows says Norwegian Bokmål and Chinese (Simplified, China); the language's own name without the script.
    NSString *code = [of objectForKey:NSLocaleLanguageCode];
    (void)name;
    NSString *t = [in displayNameForKey:NSLocaleLanguageCode value:code];
    if (!t) t = [in displayNameForKey:NSLocaleIdentifier value:code];
    return t ? t : code;
}
static NSString *country_in(NSLocale *in, NSString *name) {
    NSString *code = [[name componentsSeparatedByString:@"-"] lastObject];
    // The names that Windows has in English for what macOS calls China mainland and the like.
    if ([[in objectForKey:NSLocaleLanguageCode] isEqualToString:@"en"]) {
        if ([code isEqualToString:@"CN"]) return @"China";
        if ([code isEqualToString:@"HK"]) return @"Hong Kong SAR";
        if ([code isEqualToString:@"MO"]) return @"Macao SAR";
        if ([code isEqualToString:@"TR"]) return @"Turkey";
    }
    if ([[in objectForKey:NSLocaleLanguageCode] isEqualToString:@"zh"] && [code isEqualToString:@"CN"]) return @"中国";
    NSString *t = [in displayNameForKey:NSLocaleCountryCode value:code];
    return t ? t : code;
}
/// `German (Germany)`, or the language alone for a neutral locale.
static NSString *whole_name(NSLocale *in, NSString *name, NSLocale *of, BOOL neutral) {
    NSString *l = language_in(in, name, of);
    if ([l length]) l = [[[l substringToIndex:1] uppercaseStringWithLocale:in] stringByAppendingString:[l substringFromIndex:1]];
    BOOL chinese = [name hasPrefix:@"zh"], simple = [name hasSuffix:@"CN"] || [name hasSuffix:@"SG"];
    NSString *kind = nil;
    if (chinese && [[in objectForKey:NSLocaleLanguageCode] isEqualToString:@"en"]) kind = simple ? @"Simplified" : @"Traditional";
    if ([name rangeOfString:@"-Latn-"].location != NSNotFound || [name rangeOfString:@"-Cyrl-"].location != NSNotFound) {
        NSString *script = [[name componentsSeparatedByString:@"-"] objectAtIndex:1];
        kind = [in displayNameForKey:NSLocaleScriptCode value:script];
    }
    if (neutral) return kind ? [NSString stringWithFormat:@"%@ (%@)", l, kind] : l;
    NSString *c = country_in(in, name);
    return kind ? [NSString stringWithFormat:@"%@ (%@, %@)", l, kind, c] : [NSString stringWithFormat:@"%@ (%@)", l, c];
}
static NSString *bare(NSString *t, BOOL plain) { return plain && [t hasSuffix:@"."] ? [t substringToIndex:[t length] - 1] : t; }
static NSString *fact(NSString *name, uint32_t what, BOOL neutral, NSString *ui) {
    for (size_t i = 0; i < sizeof WINDOWS / sizeof *WINDOWS; i++)
        if (WINDOWS[i].what == what && [name isEqualToString:[NSString stringWithUTF8String:WINDOWS[i].name]]) return [NSString stringWithUTF8String:WINDOWS[i].text];
    // The old order of Spanish sorts otherwise, and is es-ES in the rest. Numbers are in Europe's digits, and dates in
    // the Gregorian calendar, whatever the country's habit is.
    NSString *own = [name isEqualToString:@"es-ES_tradnl"] ? @"es-ES" : name;
    NSLocale *l = [NSLocale localeWithLocaleIdentifier:[[own stringByReplacingOccurrencesOfString:@"-" withString:@"_"] stringByAppendingString:@"@calendar=gregorian;numbers=latn"]];
    BOOL genitive = (what & 0x10000000) != 0;
    what &= 0xFFFFFFF;
    BOOL names = (what >= 0x2A && what <= 0x4F) || (what >= 0x60 && what <= 0x66) || what == 0x28 || what == 0x29 || what == 0xF001;
    if (names) {
        NSDateFormatter *f = [[[NSDateFormatter alloc] init] autorelease];
        [f setLocale:l];
        [f setCalendar:[[[NSCalendar alloc] initWithCalendarIdentifier:NSCalendarIdentifierGregorian] autorelease]];
        // The Mac's weeks begin with Sunday, Windows' with Monday.
        if (what >= 0x2A && what <= 0x30) return [[f standaloneWeekdaySymbols] objectAtIndex:(what - 0x2A + 1) % 7];
        // Windows' short names in Portuguese and Swedish have no dot after them.
        BOOL plain = [own hasPrefix:@"pt"] || [own hasPrefix:@"sv"];
        if (what >= 0x31 && what <= 0x37) return bare([[f shortStandaloneWeekdaySymbols] objectAtIndex:(what - 0x31 + 1) % 7], plain);
        if (what >= 0x38 && what <= 0x43) return [genitive ? [f monthSymbols] : [f standaloneMonthSymbols] objectAtIndex:what - 0x38];
        if (what >= 0x44 && what <= 0x4F) {
            // German has a dot after it beside a day, and Windows none.
            NSString *alone = [[f shortStandaloneMonthSymbols] objectAtIndex:what - 0x44], *beside = [[f shortMonthSymbols] objectAtIndex:what - 0x44];
            return bare(genitive && ![beside isEqualToString:[alone stringByAppendingString:@"."]] ? beside : alone, plain);
        }
        if (what == 0x28) return [f AMSymbol];
        if (what == 0x29) return [f PMSymbol];
        if (what == 0xF001) return [[f eraSymbols] objectAtIndex:1];
        // The shortest names: 1 January 2001 was a Monday, and the zero of the Mac's time.
        [f setTimeZone:[NSTimeZone timeZoneForSecondsFromGMT:0]];
        [f setDateFormat:@"cccccc"];
        return [[f stringFromDate:[NSDate dateWithTimeIntervalSinceReferenceDate:86400.0 * (what - 0x60)]] stringByReplacingOccurrencesOfString:@"." withString:@""];
    }
    if (what == 0x1F || what == 0x20 || what == 0x1003 || what == 0x79 || what == 0xF002) {
        NSDateFormatter *f = [[[NSDateFormatter alloc] init] autorelease];
        [f setLocale:l];
        BOOL date = what == 0x1F || what == 0x20 || what == 0xF002;
        [f setDateStyle:what == 0x1F ? NSDateFormatterShortStyle : what == 0x20 ? NSDateFormatterFullStyle : what == 0xF002 ? NSDateFormatterLongStyle : NSDateFormatterNoStyle];
        [f setTimeStyle:what == 0x1003 ? NSDateFormatterMediumStyle : what == 0x79 ? NSDateFormatterShortStyle : NSDateFormatterNoStyle];
        return picture([f dateFormat], date);
    }
    if (what == 0xF003) {
        // The word for today, as the Mac says it of a date.
        NSDateFormatter *f = [[[NSDateFormatter alloc] init] autorelease];
        [f setLocale:l];
        [f setDateStyle:NSDateFormatterMediumStyle];
        [f setTimeStyle:NSDateFormatterNoStyle];
        [f setDoesRelativeDateFormatting:YES];
        NSString *t = [f stringFromDate:[NSDate date]];
        return [t length] ? [[[t substringToIndex:1] uppercaseStringWithLocale:l] stringByAppendingString:[t substringFromIndex:1]] : t;
    }
    if (what == 0x78 || what == 0x1006) return picture([NSDateFormatter dateFormatFromTemplate:what == 0x78 ? @"MMMMd" : @"yMMMM" options:0 locale:l], YES);
    if (what == 0x100C || what == 0x100D) {
        NSCalendar *c = [[[NSCalendar alloc] initWithCalendarIdentifier:NSCalendarIdentifierGregorian] autorelease];
        [c setLocale:l];
        if (what == 0x100C) return [NSString stringWithFormat:@"%lu", (unsigned long)([c firstWeekday] + 5) % 7];
        NSUInteger days = [c minimumDaysInFirstWeek];
        return days >= 7 ? @"1" : days >= 4 ? @"2" : @"0";
    }
    if (what == 0x13 || what == 0x1014) {
        // Languages that Windows shows digits of their own for.
        static const char *const native[] = { "ar", "fa", "ur", "ps", "hi", "mr", "ne", "sa", "kok", "bn", "as", "pa", "gu", "or", "ta", "te", "kn", "ml", "th", "lo", "km", "bo", "ug", NULL };
        NSString *code = [l objectForKey:NSLocaleLanguageCode];
        BOOL has = NO;
        for (int i = 0; native[i]; i++) if (!strcmp(native[i], [code UTF8String])) has = YES;
        if (what == 0x1014) return [code isEqualToString:@"ar"] || [code isEqualToString:@"fa"] ? @"0" : @"1";
        if (!has) return @"0123456789";
        NSNumberFormatter *f = [[[NSNumberFormatter alloc] init] autorelease];
        [f setLocale:[NSLocale localeWithLocaleIdentifier:[[own stringByReplacingOccurrencesOfString:@"-" withString:@"_"] stringByAppendingString:@"@numbers=native"]]];
        NSMutableString *all = [NSMutableString string];
        for (int i = 0; i < 10; i++) [all appendString:without_marks([f stringFromNumber:@(i)])];
        return all;
    }
    if (what == 0x0C || what == 0x0E || what == 0x0F || what == 0x10 || what == 0x11 || (what >= 0x74 && what <= 0x77) || what == 0x69 || what == 0x6A || what == 0x6B) {
        NSNumberFormatter *f = [[[NSNumberFormatter alloc] init] autorelease];
        [f setLocale:l];
        [f setNumberStyle:what >= 0x74 && what <= 0x77 ? NSNumberFormatterPercentStyle : NSNumberFormatterDecimalStyle];
        switch (what) {
            // Windows' lists have a semicolon where the comma is in numbers.
            case 0x0C: return [[f decimalSeparator] isEqualToString:@","] || [[l objectForKey:NSLocaleLanguageCode] isEqualToString:@"ar"] ? @";" : @",";
            case 0x0E: return [f decimalSeparator];
            case 0x0F: return [f groupingSeparator];
            case 0x10: return joined((int)[f groupingSize], (int)[f secondaryGroupingSize] == (int)[f groupingSize] ? 0 : (int)[f secondaryGroupingSize]);
            case 0x11: return @"2";
            case 0x69: return [f notANumberSymbol];
            case 0x6A: return @"∞";
            case 0x6B: return @"-∞";
            case 0x76: return without_marks([f percentSymbol]);
            case 0x77: return without_marks([f perMillSymbol]);
        }
        NSString *p = without_marks([f positiveFormat]);
        BOOL first = [p hasPrefix:@"%"], apart = [p rangeOfString:@"\u00A0"].location != NSNotFound || [p rangeOfString:@" "].location != NSNotFound || [p rangeOfString:@"\u202F"].location != NSNotFound;
        // LOCALE_IPOSITIVEPERCENT and INEGATIVEPERCENT: 0 `1 %`, 1 `1%`, 2 `%1`, 3 `% 1`; negative `% 1` is 7.
        if (what == 0x75) return first ? (apart ? @"3" : @"2") : (apart ? @"0" : @"1");
        return first ? (apart ? @"7" : @"2") : (apart ? @"0" : @"1");
    }
    if (what == 0x14 || (what >= 0x16 && what <= 0x1C)) {
        NSNumberFormatter *f = [[[NSNumberFormatter alloc] init] autorelease];
        [f setLocale:l];
        [f setNumberStyle:NSNumberFormatterCurrencyStyle];
        switch (what) {
            case 0x14: return without_marks([f currencySymbol]);
            case 0x16: return [f currencyDecimalSeparator];
            case 0x17: return [f currencyGroupingSeparator];
            case 0x18: return joined((int)[f groupingSize], (int)[f secondaryGroupingSize] == (int)[f groupingSize] ? 0 : (int)[f secondaryGroupingSize]);
            case 0x19: case 0x1A: return [NSString stringWithFormat:@"%lu", (unsigned long)[f maximumFractionDigits]];
        }
        int where = money(without_marks([f positiveFormat]));
        if (what == 0x1B) return [NSString stringWithFormat:@"%d", where];
        // The sign stands before all of it, or between the currency and the number.
        NSString *minus = without_marks([f negativeFormat]);
        NSUInteger sign = [minus rangeOfString:@"-"].location, at = [minus rangeOfString:@"¤"].location;
        BOOL inside = sign != NSNotFound && at != NSNotFound && at < sign && !(where & 1);
        static const int before[4] = { 1, 5, 9, 8 };
        return [NSString stringWithFormat:@"%d", inside ? (where ? 12 : 2) : before[where]];
    }
    NSLocale *english = [NSLocale localeWithLocaleIdentifier:@"en_US"], *mine = [NSLocale localeWithLocaleIdentifier:[ui stringByReplacingOccurrencesOfString:@"-" withString:@"_"]];
    NSString *currency = [l objectForKey:NSLocaleCurrencyCode];
    switch (what) {
        case 0x02: return whole_name(mine, own, l, neutral);
        case 0x72: return whole_name(english, own, l, neutral);
        case 0x73: return whole_name(l, own, l, neutral);
        case 0x04: return language_in(l, own, l);
        case 0x6F: return language_in(mine, own, l);
        case 0x1001: return language_in(english, own, l);
        case 0x06: return country_in(mine, own);
        case 0x08: return country_in(l, own);
        case 0x1002: return country_in(english, own);
        case 0x15: return currency;
        case 0x1007: return [english displayNameForKey:NSLocaleCurrencyCode value:currency];
        case 0x1008: return [l displayNameForKey:NSLocaleCurrencyCode value:currency];
        case 0x0D: return [[l objectForKey:NSLocaleUsesMetricSystem] boolValue] ? @"0" : @"1";
        case 0x100A: {
            // DMPAPER_LETTER 1 where the Americas use it, and else DMPAPER_A4 9.
            NSString *code = [[own componentsSeparatedByString:@"-"] lastObject];
            return [@[@"US", @"CA", @"MX", @"PH", @"CL", @"CO", @"CR", @"GT", @"NI", @"PA", @"PR", @"SV", @"VE", @"DO", @"HN", @"BZ"] containsObject:code] ? @"1" : @"9";
        }
        case 0x5D: return @"HH:mm:ss";
        case 0x1013: return @"Default";
        case 0x6C: {
            // LOCALE_SSCRIPTS, in the alphabet's order.
            NSString *code = [l objectForKey:NSLocaleLanguageCode];
            static const struct { const char *language, *scripts; } all[] = {
                { "ja", "Hani;Hira;Jpan;Kana;" }, { "ko", "Hang;Hani;Kore;" }, { "ru", "Cyrl;" }, { "uk", "Cyrl;" }, { "bg", "Cyrl;" }, { "be", "Cyrl;" }, { "mk", "Cyrl;" },
                { "kk", "Cyrl;" }, { "ky", "Cyrl;" }, { "tt", "Cyrl;" }, { "tg", "Cyrl;" }, { "mn", "Cyrl;" }, { "el", "Grek;" }, { "ar", "Arab;" }, { "fa", "Arab;" },
                { "ur", "Arab;" }, { "ps", "Arab;" }, { "ug", "Arab;" }, { "he", "Hebr;" }, { "th", "Thai;" }, { "hi", "Deva;" }, { "mr", "Deva;" }, { "ne", "Deva;" },
                { "sa", "Deva;" }, { "kok", "Deva;" }, { "bn", "Beng;" }, { "as", "Beng;" }, { "pa", "Guru;" }, { "gu", "Gujr;" }, { "or", "Orya;" }, { "ta", "Taml;" },
                { "te", "Telu;" }, { "kn", "Knda;" }, { "ml", "Mlym;" }, { "hy", "Armn;" }, { "ka", "Geor;" }, { "am", "Ethi;" }, { "si", "Sinh;" }, { "km", "Khmr;" },
                { "lo", "Laoo;" }, { "bo", "Tibt;" }, { "dv", "Thaa;" },
            };
            if ([code isEqualToString:@"zh"]) return [own hasSuffix:@"CN"] || [own hasSuffix:@"SG"] ? @"Hani;Hans;" : @"Hani;Hant;";
            if ([own rangeOfString:@"-Cyrl-"].location != NSNotFound) return @"Cyrl;";
            for (size_t i = 0; i < sizeof all / sizeof *all; i++) if (!strcmp(all[i].language, [code UTF8String])) return [NSString stringWithUTF8String:all[i].scripts];
            return @"Latn;";
        }
    }
    return nil;
}
/// The same, kept: a program may ask for each many times.
static NSString *known_fact(NSString *name, uint64_t what, NSString *ui) {
    static NSMutableDictionary *kept;
    static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
    NSString *key = [NSString stringWithFormat:@"%@ %llx %@", name, (unsigned long long)what, ui];
    pthread_mutex_lock(&lock);
    if (!kept) kept = [[NSMutableDictionary alloc] init];
    NSString *t = [[[kept objectForKey:key] retain] autorelease];
    pthread_mutex_unlock(&lock);
    if (t) return t;
    t = fact(name, (uint32_t)what, what >> 32 != 0, ui);
    if (!t) return nil;
    pthread_mutex_lock(&lock);
    if ([kept count] > 4000) [kept removeAllObjects];
    [kept setObject:t forKey:key];
    pthread_mutex_unlock(&lock);
    return t;
}

// Keyboard layouts.

/// Windows' virtual keys of the keys that aren't letters or digits everywhere, by their scan codes, in pairs up to a 0.
/// A layout's letters have the virtual key of the letter; what isn't here has the US keyboard's.
#define END 0
static const uint8_t german[] = { 0x0C, 0xDB, 0x0D, 0xDD, 0x1A, 0xBA, 0x1B, 0xBB, 0x27, 0xC0, 0x28, 0xDE, 0x29, 0xDC, 0x2B, 0xBF, 0x35, 0xBD, END };
static const uint8_t french[] = { 0x0C, 0xDB, 0x0D, 0xBB, 0x1A, 0xDD, 0x1B, 0xBA, 0x28, 0xC0, 0x29, 0xDE, 0x2B, 0xDC, 0x32, 0xBC, 0x33, 0xBE, 0x34, 0xBF, 0x35, 0xDF, END };
static const uint8_t belgian[] = { 0x0C, 0xDB, 0x0D, 0xBD, 0x1A, 0xDD, 0x1B, 0xBA, 0x28, 0xC0, 0x29, 0xDE, 0x2B, 0xDC, 0x32, 0xBC, 0x33, 0xBE, 0x34, 0xBF, 0x35, 0xBB, END };
static const uint8_t spanish[] = { 0x0C, 0xDB, 0x0D, 0xDD, 0x1A, 0xBA, 0x1B, 0xBB, 0x27, 0xC0, 0x28, 0xDE, 0x29, 0xDC, 0x2B, 0xBF, 0x35, 0xBD, END };
static const uint8_t latin_american[] = { 0x0C, 0xDB, 0x0D, 0xDD, 0x1A, 0xBA, 0x1B, 0xBB, 0x27, 0xC0, 0x28, 0xDE, 0x29, 0xDC, 0x2B, 0xBF, 0x35, 0xBD, END };
static const uint8_t swiss[] = { 0x0C, 0xDB, 0x0D, 0xDD, 0x1A, 0xBA, 0x1B, 0xC0, 0x27, 0xDE, 0x28, 0xDC, 0x29, 0xBF, 0x2B, 0xDF, 0x35, 0xBD, END };
static const uint8_t british[] = { 0x28, 0xC0, 0x29, 0xDF, 0x2B, 0xDE, 0x56, 0xDC, END };
static const uint8_t portuguese[] = { 0x0C, 0xDB, 0x0D, 0xDD, 0x1A, 0xBB, 0x1B, 0xBA, 0x27, 0xC0, 0x28, 0xDE, 0x29, 0xDC, 0x2B, 0xBF, 0x35, 0xBD, END };
static const uint8_t brazilian[] = { 0x1A, 0xDB, 0x1B, 0xDD, 0x27, 0xBA, 0x28, 0xDE, 0x29, 0xC0, 0x2B, 0xDC, 0x35, 0xBF, END };
static const uint8_t nordic[] = { 0x0C, 0xBB, 0x0D, 0xDB, 0x1A, 0xDD, 0x1B, 0xBA, 0x27, 0xC0, 0x28, 0xDE, 0x29, 0xDC, 0x2B, 0xBF, 0x35, 0xBD, END };
static const uint8_t czech[] = { 0x0C, 0xBB, 0x0D, 0xBF, 0x1A, 0xDB, 0x1B, 0xDD, 0x27, 0xBA, 0x28, 0xDE, 0x29, 0xC0, 0x2B, 0xDC, 0x35, 0xBD, END };
static const uint8_t hungarian[] = { 0x0B, 0xC0, 0x0C, 0xBF, 0x0D, 0xBB, 0x1A, 0xDB, 0x1B, 0xDD, 0x27, 0xBA, 0x28, 0xDE, 0x29, '0', 0x2B, 0xDC, 0x35, 0xBD, END };
static const uint8_t croatian[] = { 0x0C, 0xBF, 0x0D, 0xBB, 0x1A, 0xDB, 0x1B, 0xDD, 0x27, 0xBA, 0x28, 0xDE, 0x29, 0xC0, 0x2B, 0xDC, 0x35, 0xBD, END };
static const uint8_t turkish[] = { 0x0C, 0xDF, 0x0D, 0xBD, 0x17, 'I', 0x1A, 0xDB, 0x1B, 0xDD, 0x27, 0xBA, 0x28, 0xDE, 0x29, 0xC0, 0x2B, 0xBC, 0x33, 0xBF, 0x34, 0xDC, 0x35, 0xBE, END };
static const uint8_t nothing[] = { END };

/// The Mac's layouts, by the end of their names, that Windows has one for: its KLID, its HKL and its virtual keys.
/// `iso`: the key left of 1 is the Mac's key 10 and the one left of Z its key 50, as on Europe's keyboards; on the others 50
/// is left of 1.
static const struct { const char *name; uint32_t klid, hkl; const uint8_t *keys; int iso; } KNOWN[] = {
    { "German", 0x407, 0x04070407, german, 1 }, { "German-DIN-2137", 0x407, 0x04070407, german, 1 }, { "ABC-QWERTZ", 0x407, 0x04070407, german, 1 },
    { "Austrian", 0x407, 0x04070C07, german, 1 }, { "SwissGerman", 0x807, 0x08070807, swiss, 1 }, { "SwissFrench", 0x100C, 0x100C100C, swiss, 1 },
    { "French", 0x40C, 0x040C040C, french, 1 }, { "French-PC", 0x40C, 0x040C040C, french, 1 }, { "French-numerical", 0x40C, 0x040C040C, french, 1 },
    { "ABC-AZERTY", 0x40C, 0x040C040C, french, 1 }, { "Belgian", 0x80C, 0x080C080C, belgian, 1 },
    { "CanadianFrench-PC", 0x1009, 0x10090C0C, nothing, 1 }, { "Canadian-CSA", 0x11009, 0xF0200C0C, nothing, 1 },
    { "Spanish", 0x40A, 0x040A0C0A, spanish, 1 }, { "Spanish-ISO", 0x40A, 0x040A0C0A, spanish, 1 }, { "LatinAmerican", 0x80A, 0x080A080A, latin_american, 1 },
    { "Italian", 0x410, 0x04100410, spanish, 1 }, { "Italian-Pro", 0x410, 0x04100410, spanish, 1 }, { "Portuguese", 0x816, 0x08160816, portuguese, 1 },
    { "Brazilian", 0x20409, 0xF0010416, nothing, 0 }, { "Brazilian-Pro", 0x20409, 0xF0010416, nothing, 0 }, { "Brazilian-ABNT2", 0x416, 0x04160416, brazilian, 1 },
    { "Dutch", 0x20409, 0xF0010413, nothing, 0 }, { "USInternational-PC", 0x20409, 0xF0010409, nothing, 0 },
    { "British", 0x809, 0x08090809, british, 1 }, { "British-PC", 0x809, 0x08090809, british, 1 }, { "Irish", 0x1809, 0x18091809, british, 1 }, { "IrishExtended", 0x1809, 0x18091809, british, 1 },
    { "Swedish", 0x41D, 0x041D041D, nordic, 1 }, { "Swedish-Pro", 0x41D, 0x041D041D, nordic, 1 }, { "SwedishSami-PC", 0x41D, 0x041D041D, nordic, 1 },
    { "Finnish", 0x40B, 0x040B040B, nordic, 1 }, { "FinnishExtended", 0x40B, 0x040B040B, nordic, 1 }, { "FinnishSami-PC", 0x40B, 0x040B040B, nordic, 1 },
    { "Norwegian", 0x414, 0x04140414, nordic, 1 }, { "NorwegianExtended", 0x414, 0x04140414, nordic, 1 }, { "NorwegianSami-PC", 0x414, 0x04140414, nordic, 1 },
    { "Danish", 0x406, 0x04060406, nordic, 1 }, { "Icelandic", 0x40F, 0x040F040F, nothing, 1 }, { "Faroese", 0x438, 0x04380438, nordic, 1 },
    { "Polish", 0x10415, 0xF0070415, croatian, 1 }, { "PolishPro", 0x415, 0x04150415, nothing, 0 },
    { "Czech", 0x405, 0x04050405, czech, 1 }, { "Czech-QWERTY", 0x10405, 0xF0050405, czech, 1 },
    { "Slovak", 0x41B, 0x041B041B, czech, 1 }, { "Slovak-QWERTY", 0x1041B, 0xF013041B, czech, 1 },
    { "Hungarian", 0x40E, 0x040E040E, hungarian, 1 }, { "Hungarian-QWERTY", 0x1040E, 0xF006040E, hungarian, 1 },
    { "Croatian", 0x41A, 0x041A041A, croatian, 1 }, { "Croatian-PC", 0x41A, 0x041A041A, croatian, 1 }, { "Slovenian", 0x424, 0x04240424, croatian, 1 },
    { "Slovenian-QWERTZ", 0x424, 0x04240424, croatian, 1 }, { "Serbian-Latin", 0x81A, 0x081A081A, croatian, 1 },
    { "Romanian", 0x418, 0x04180418, nothing, 1 }, { "Romanian-Standard", 0x10418, 0xF01C0418, nothing, 0 },
    { "Turkish-QWERTY", 0x41F, 0x041F041F, turkish, 1 }, { "Turkish-QWERTY-PC", 0x41F, 0x041F041F, turkish, 1 }, { "Turkish-Standard", 0x41F, 0x041F041F, turkish, 1 },
    { "Turkish", 0x1041F, 0xF014041F, nothing, 1 },
    { "Dvorak", 0x10409, 0xF0020409, nothing, 0 }, { "DVORAK-QWERTYCMD", 0x10409, 0xF0020409, nothing, 0 }, { "Dvorak-Left", 0x30409, 0xF01A0409, nothing, 0 },
    { "Dvorak-Right", 0x40409, 0xF01B0409, nothing, 0 }, { "Colemak", 0x10409, 0xF0020409, nothing, 0 },
    { "Russian", 0x419, 0x04190419, nothing, 0 }, { "RussianWin", 0x419, 0x04190419, nothing, 0 }, { "Ukrainian", 0x422, 0x04220422, nothing, 0 }, { "Ukrainian-PC", 0x422, 0x04220422, nothing, 0 },
    { "Bulgarian", 0x402, 0x04020402, nothing, 0 }, { "Serbian", 0xC1A, 0x0C1A0C1A, nothing, 0 }, { "Greek", 0x408, 0x04080408, nothing, 0 },
    { "Hebrew", 0x40D, 0x040D040D, nothing, 0 }, { "Hebrew-PC", 0x40D, 0x040D040D, nothing, 0 }, { "Arabic", 0x401, 0x04010401, nothing, 0 }, { "ArabicPC", 0x401, 0x04010401, nothing, 0 },
};

/// The Mac's key code of each scan code of the keys that type, and the US keyboard's virtual key.
static const struct { uint8_t scan, code, vk; } KEYS[] = {
    { 0x02, 18, '1' }, { 0x03, 19, '2' }, { 0x04, 20, '3' }, { 0x05, 21, '4' }, { 0x06, 23, '5' }, { 0x07, 22, '6' }, { 0x08, 26, '7' }, { 0x09, 28, '8' }, { 0x0A, 25, '9' }, { 0x0B, 29, '0' },
    { 0x0C, 27, 0xBD }, { 0x0D, 24, 0xBB }, { 0x10, 12, 'Q' }, { 0x11, 13, 'W' }, { 0x12, 14, 'E' }, { 0x13, 15, 'R' }, { 0x14, 17, 'T' }, { 0x15, 16, 'Y' }, { 0x16, 32, 'U' }, { 0x17, 34, 'I' },
    { 0x18, 31, 'O' }, { 0x19, 35, 'P' }, { 0x1A, 33, 0xDB }, { 0x1B, 30, 0xDD }, { 0x1E, 0, 'A' }, { 0x1F, 1, 'S' }, { 0x20, 2, 'D' }, { 0x21, 3, 'F' }, { 0x22, 5, 'G' }, { 0x23, 4, 'H' },
    { 0x24, 38, 'J' }, { 0x25, 40, 'K' }, { 0x26, 37, 'L' }, { 0x27, 41, 0xBA }, { 0x28, 39, 0xDE }, { 0x29, 50, 0xC0 }, { 0x2B, 42, 0xDC }, { 0x2C, 6, 'Z' }, { 0x2D, 7, 'X' }, { 0x2E, 8, 'C' },
    { 0x2F, 9, 'V' }, { 0x30, 11, 'B' }, { 0x31, 45, 'N' }, { 0x32, 46, 'M' }, { 0x33, 43, 0xBC }, { 0x34, 47, 0xBE }, { 0x35, 44, 0xBF }, { 0x39, 49, 0x20 }, { 0x53, 65, 0x6E }, { 0x56, 10, 0xE2 },
};
#define KEY_COUNT (sizeof KEYS / sizeof *KEYS)

typedef struct { CFDataRef data; char language[24]; uint32_t klid, hkl; int us; uint8_t vk[128], code[128]; } Layout;
typedef struct { int count; Layout all[16]; } Layouts;
/// The first is the one in use. A list that another replaced stays, for a thread that still reads it.
static _Atomic(Layouts *) layouts;

/// Up to four units of a key: whether it is a dead one, of which `state` keeps what it is.
static int typed(const Layout *l, uint64_t scan, uint64_t m, uint32_t *state, UniChar *to, int *dead) {
    *dead = 0;
    if (!l->data || scan >= 128 || l->code[scan] == 0xFF) return 0;
    // UCKeyTranslate's modifiers: shift 2, caps lock 4, option 8. Here 1 shift, 4 AltGr and 16 caps lock.
    UInt32 with = (m & 1 ? 2 : 0) | (m & 16 ? 4 : 0) | (m & 4 ? 8 : 0), kept = *state, none = 0;
    UniCharCount n = 0;
    const UCKeyboardLayout *k = (const UCKeyboardLayout *)CFDataGetBytePtr(l->data);
    if (UCKeyTranslate(k, l->code[scan], kUCKeyActionDown, with, 41, 0, &kept, 4, &n, to) != noErr) return 0;
    *state = kept;
    if (!n && kept) {
        *dead = 1;
        if (UCKeyTranslate(k, l->code[scan], kUCKeyActionDown, with, 41, kUCKeyTranslateNoDeadKeysMask, &none, 4, &n, to) != noErr) n = 0;
    }
    for (UniCharCount i = 0; i < n; i++) {
        // The accents alone are Latin-1's and ASCII's on Windows.
        if (to[i] == 0x2C6) to[i] = '^';
        else if (to[i] == 0x2DC) to[i] = '~';
        else if (to[i] == 0x2CB) to[i] = '`';
        else if (to[i] == 0x2CA) to[i] = 0xB4;
        else if (to[i] < 32) return 0;
    }
    return (int)n;
}
static void fill_layout(Layout *l, TISInputSourceRef source) {
    memset(l, 0, sizeof *l);
    NSString *name = (NSString *)TISGetInputSourceProperty(source, kTISPropertyInputSourceID);
    NSArray *speaks = (NSArray *)TISGetInputSourceProperty(source, kTISPropertyInputSourceLanguages);
    const char *id = name ? [name UTF8String] : "", *short_name = strrchr(id, '.');
    short_name = short_name ? short_name + 1 : id;
    snprintf(l->language, sizeof l->language, "%s", [speaks count] ? [[speaks objectAtIndex:0] UTF8String] : "en");
    l->data = TISGetInputSourceProperty(source, kTISPropertyUnicodeKeyLayoutData);
    if (l->data) CFRetain(l->data);
    size_t known = 0, count = sizeof KNOWN / sizeof *KNOWN;
    while (known < count && strcmp(KNOWN[known].name, short_name)) known++;
    // English ones, and those of languages that are typed by an input method on a US keyboard.
    static const char *const by_us[] = { "en", "ja", "ko", "zh", NULL };
    int as_us = 0;
    for (int i = 0; by_us[i]; i++) if (!strncmp(l->language, by_us[i], 2)) as_us = 1;
    if (!l->data || (known == count && as_us) || !*id) { l->us = 1; l->klid = 0x409; l->hkl = 0x04090409; return; }
    int iso = known < count && KNOWN[known].iso;
    // Without a number of its own the runtime gives it its language's.
    if (known < count) { l->klid = KNOWN[known].klid; l->hkl = KNOWN[known].hkl; }
    memset(l->code, 0xFF, sizeof l->code);
    for (size_t i = 0; i < KEY_COUNT; i++) l->code[KEYS[i].scan] = KEYS[i].code;
    if (iso) { l->code[0x29] = 10; l->code[0x56] = 50; }
    // Letters have their own virtual keys. A layout that isn't Latin has the US keyboard's everywhere.
    uint8_t plain[128] = { 0 };
    int letters = 0, english = !strncmp(l->language, "en", 2);
    for (size_t i = 0; i < KEY_COUNT; i++) {
        uint32_t state = 0;
        UniChar u[4];
        int dead, n = typed(l, KEYS[i].scan, 0, &state, u, &dead);
        if (n == 1 && !dead && u[0] < 128) plain[KEYS[i].scan] = (uint8_t)u[0];
        if (n == 1 && !dead && u[0] >= 'a' && u[0] <= 'z') letters++;
    }
    uint8_t used[256] = { 0 };
    if (letters >= 20) for (size_t i = 0; i < KEY_COUNT; i++) {
        uint8_t c = plain[KEYS[i].scan], vk = 0;
        if (c >= 'a' && c <= 'z') vk = c - 32;
        // Signs too on the other English layouts, such as Dvorak's.
        if (english && !iso) switch (c) { case '-': vk = 0xBD; break; case '=': vk = 0xBB; break; case '[': vk = 0xDB; break; case ']': vk = 0xDD; break; case ';': vk = 0xBA; break;
            case '\'': vk = 0xDE; break; case '`': vk = 0xC0; break; case '\\': vk = 0xDC; break; case ',': vk = 0xBC; break; case '.': vk = 0xBE; break; case '/': vk = 0xBF; break; }
        if (KEYS[i].scan == 0x53) vk = 0;
        if (vk && !used[vk]) { l->vk[KEYS[i].scan] = vk; used[vk] = 1; }
    }
    if (known < count) for (const uint8_t *p = KNOWN[known].keys; *p; p += 2) {
        if (l->vk[p[0]]) used[l->vk[p[0]]] = 0;
        for (int i = 0; i < 128; i++) if (l->vk[i] == p[1]) l->vk[i] = 0;
        l->vk[p[0]] = p[1];
        used[p[1]] = 1;
    }
    // The rest has the US keyboard's, or if a letter took that, one that is free.
    static const uint8_t spare[] = { 0xBA, 0xBB, 0xBC, 0xBD, 0xBE, 0xBF, 0xC0, 0xDB, 0xDC, 0xDD, 0xDE, 0xDF };
    for (int late = 0; late < 2; late++) for (size_t i = 0; i < KEY_COUNT; i++) {
        uint8_t scan = KEYS[i].scan, vk = KEYS[i].vk;
        if (l->vk[scan]) continue;
        if (used[vk] && !late) continue;
        if (used[vk]) { vk = 0; for (size_t k = 0; k < sizeof spare && !vk; k++) if (!used[spare[k]]) vk = spare[k]; }
        if (vk) { l->vk[scan] = vk; used[vk] = 1; }
    }
}
static TISInputSourceRef source_named(NSString *name) {
    CFArrayRef list = TISCreateInputSourceList((CFDictionaryRef)@{ (id)kTISPropertyInputSourceID: name }, true);
    TISInputSourceRef found = list && CFArrayGetCount(list) ? (TISInputSourceRef)CFRetain(CFArrayGetValueAtIndex(list, 0)) : NULL;
    if (list) CFRelease(list);
    return found;
}
int mast_layout_load(void) {
    @autoreleasepool {
        Layouts *new = calloc(1, sizeof *new), *old = atomic_load(&layouts);
        const char *own = getenv("MAST_KEYBOARD"), *script = getenv("MAST_INPUT_SCRIPT");
        if (own && *own) {
            // One layout or several with commas between, of which the first is in use.
            for (NSString *name in [[NSString stringWithUTF8String:own] componentsSeparatedByString:@","]) {
                TISInputSourceRef source = new->count < 16 ? source_named(name) : NULL;
                if (source) { fill_layout(&new->all[new->count++], source); CFRelease(source); }
                else fprintf(stderr, "mast: no keyboard layout %s\n", [name UTF8String]);
            }
        } else if (!(script && *script)) {
            // A script types on a US keyboard, whoever's Mac it is.
            TISInputSourceRef now = TISCopyCurrentKeyboardLayoutInputSource();
            if (now) { fill_layout(&new->all[new->count++], now); CFRelease(now); }
            CFArrayRef list = TISCreateInputSourceList((CFDictionaryRef)@{ (id)kTISPropertyInputSourceType: (id)kTISTypeKeyboardLayout }, false);
            for (CFIndex i = 0; list && i < CFArrayGetCount(list) && new->count && new->count < 16; i++) {
                Layout *l = &new->all[new->count];
                fill_layout(l, (TISInputSourceRef)CFArrayGetValueAtIndex(list, i));
                int there = 0;
                for (int k = 0; k < new->count; k++) if (new->all[k].hkl == l->hkl && (l->hkl || !strcmp(new->all[k].language, l->language))) there = 1;
                if (there) { if (l->data) CFRelease(l->data); } else new->count++;
            }
            if (list) CFRelease(list);
        }
        if (!new->count) { new->count = 1; new->all[0] = (Layout){ .us = 1, .klid = 0x409, .hkl = 0x04090409, .language = "en" }; }
        int other = !old || old->all[0].hkl != new->all[0].hkl || strcmp(old->all[0].language, new->all[0].language);
        atomic_store(&layouts, new);
        return other;
    }
}
/// The layouts, which a process without windows reads at its first question, on the main thread too.
static Layouts *ready(void) {
    Layouts *l = atomic_load(&layouts);
    if (l) return l;
    if (pthread_main_np()) { mast_layout_load(); return atomic_load(&layouts); }
    extern void mast_ui_work(void (^)(void));
    dispatch_semaphore_t done = dispatch_semaphore_create(0);
    dispatch_retain(done);
    mast_ui_work(^{ if (!atomic_load(&layouts)) mast_layout_load(); dispatch_semaphore_signal(done); dispatch_release(done); });
    // A main thread that is someone else's may not serve: then it is the US keyboard.
    dispatch_semaphore_wait(done, dispatch_time(DISPATCH_TIME_NOW, 3 * NSEC_PER_SEC));
    dispatch_release(done);
    l = atomic_load(&layouts);
    static Layouts us = { 1, { { .us = 1, .klid = 0x409, .hkl = 0x04090409, .language = "en" } } };
    if (!l) { atomic_compare_exchange_strong(&layouts, &l, &us); l = atomic_load(&layouts); }
    return l;
}
static void (*tell_change)(void);
static uint32_t waiting;      // the dead key that the next key goes with
static void source_changed(CFNotificationCenterRef c, void *o, CFNotificationName n, const void *object, CFDictionaryRef info) {
    (void)c; (void)o; (void)n; (void)object; (void)info;
    waiting = 0;
    if (mast_layout_load() && tell_change) tell_change();
}
void mast_layout_watch(void (*changed)(void)) {
    const char *own = getenv("MAST_KEYBOARD"), *script = getenv("MAST_INPUT_SCRIPT");
    tell_change = changed;
    if ((own && *own) || (script && *script)) return;
    CFNotificationCenterAddObserver(CFNotificationCenterGetDistributedCenter(), NULL, source_changed, kTISNotifySelectedKeyboardInputSourceChanged, NULL, CFNotificationSuspensionBehaviorDeliverImmediately);
    CFNotificationCenterAddObserver(CFNotificationCenterGetDistributedCenter(), NULL, source_changed, kTISNotifyEnabledKeyboardInputSourcesChanged, NULL, CFNotificationSuspensionBehaviorDeliverImmediately);
}
void mast_layout_next(void) {
    Layouts *new = calloc(1, sizeof *new);
    const Layouts *old = ready();
    new->count = old->count;
    for (int i = 0; i < old->count; i++) new->all[i] = old->all[(i + 1) % old->count];
    atomic_store(&layouts, new);
    waiting = 0;
    if (tell_change) tell_change();
}
uint32_t mast_layout_now(void) { return ready()->all[0].hkl; }
int mast_layout_us(void) { return ready()->all[0].us; }
uint64_t mast_layout_vk(uint64_t scan) { const Layout *l = &ready()->all[0]; return l->us || scan >= 128 ? 0 : l->vk[scan]; }
int mast_layout_key(unsigned code, uint64_t *scan, uint64_t *vk) {
    const Layout *l = &ready()->all[0];
    if (l->us) return 0;
    for (size_t i = 0; i < KEY_COUNT; i++) if (l->code[KEYS[i].scan] == code) { *scan = KEYS[i].scan; *vk = l->vk[KEYS[i].scan]; return 1; }
    return 0;
}
uint64_t mast_layout_typed(uint64_t scan, uint64_t m) {
    const Layout *l = &ready()->all[0];
    UniChar u[4];
    int dead;
    int altgr = (m & 6) == 6;
    // Control alone makes the letters' control characters, which no dead key waits for; Alt alone types what is on the key.
    if ((m & 2) && !altgr) { uint64_t vk = mast_layout_vk(scan); return (vk >= 'A' && vk <= 'Z' ? vk - 0x40 : vk == 0x20 ? 0x20 : 0) | 1ull << 33; }
    uint32_t none = 0, *state = (m & 8) ? &none : &waiting;
    int n = typed(l, scan, (m & 17) | (altgr ? 4 : 0), state, u, &dead);
    if (!n) return 1ull << 33;
    return u[0] | (n > 1 && !dead ? (uint64_t)u[1] << 16 : 0) | (dead ? 1ull << 32 : 0) | 1ull << 33;
}

static const Layout *layout_of(uint64_t number) { Layouts *l = ready(); return &l->all[number < (uint64_t)l->count ? number : 0]; }

// One call for all, by the numbers above.
//   REGION, LANGUAGES: a: where the text goes, UTF-8, b: how much there is. It gives the bytes without the zero.
//   FACT: a: the locale's name, b: the LOCALE_ constant, with bit 32 for a neutral one, c: where the text goes, UTF-16, d:
//     how many units there are, e: the name of the user's language. It gives the units, or MISSING.
//   LAYOUT: the layout number a, of which 0 is in use: its HKL, with the KLID in the upper half; MISSING for none.
//   LAYOUT_LANGUAGE: the same one's language, to b, of c bytes.
//   LAYOUT_KEY, LAYOUT_SCAN: the virtual key of the scan code b in the layout number a, and the other way.
//   LAYOUT_TEXT: what the key of scan code b types in the layout a. b has the modifiers at bit 16: 1 shift, 4 AltGr, 16
//     caps lock. c: the dead key that waits, or 0. d: 12 bytes: the one that waits next, then the units, up to 4. It gives
//     how many units, with 0x100 for a dead key, whose unit is its accent.
uint64_t mast_locale(uint64_t what, uint64_t a, uint64_t b, uint64_t c, uint64_t d, uint64_t e) {
    @autoreleasepool {
        switch (what) {
            case REGION: return give(region(), (char *)a, b);
            case LANGUAGES: return give(languages(), (char *)a, b);
            case FACT: {
                NSString *t = known_fact([NSString stringWithUTF8String:(const char *)a], b, [NSString stringWithUTF8String:(const char *)e]);
                if (!t) return MISSING;
                NSUInteger n = [t length];
                if (n > d) n = d;
                [t getCharacters:(unichar *)c range:NSMakeRange(0, n)];
                return n;
            }
            case LAYOUT: { Layouts *l = ready(); return a < (uint64_t)l->count ? l->all[a].hkl | (uint64_t)l->all[a].klid << 32 : MISSING; }
            case LAYOUT_LANGUAGE: { Layouts *l = ready(); return a < (uint64_t)l->count ? give([NSString stringWithUTF8String:l->all[a].language], (char *)b, c) : 0; }
            case LAYOUT_KEY: { const Layout *l = layout_of(a); return b < 128 ? l->vk[b] : 0; }
            case LAYOUT_SCAN: { const Layout *l = layout_of(a); for (int i = 0; i < 128 && b; i++) if (l->vk[i] == b) return (uint64_t)i; return 0; }
            case LAYOUT_TEXT: {
                uint32_t state = (uint32_t)c;
                UniChar u[4] = { 0 };
                int dead, n = typed(layout_of(a), b & 0xFFFF, b >> 16, &state, u, &dead);
                memcpy((void *)d, &state, 4);
                memcpy((void *)(d + 4), u, 8);
                return (uint64_t)n | (dead ? 0x100 : 0);
            }
        }
    }
    return MISSING;
}
