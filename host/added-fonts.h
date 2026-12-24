// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only

// host/added-fonts.h: the fonts that a program brings along (AddFontResourceEx, AddFontMemResourceEx), for host/draw.c. The
// drawing asks here first, by the names that a font has for Windows: Core Text's own names of families differ from them for
// anything but regular, italic and bold faces. A font of a file that others may see is registered with Core Text too, for
// this process only, which is how DirectWrite's and GDI+'s parts of Mast find it.

#pragma once
#include <CoreText/CoreText.h>
#include <pthread.h>
#include <stdint.h>
#include <stdlib.h>
#include "fonts.h"

static unsigned big16(const UInt8 *p) { return (unsigned)(p[0] << 8 | p[1]); }
static int big16s(const UInt8 *p) { return (int16_t)big16(p); }
// A name that a font has for Windows: 1 its family, 2 the style, 3 the unique one, 4 the whole. English if there are several.
static CFStringRef windows_name(CTFontRef f, unsigned id) {
    CFDataRef d = CTFontCopyTable(f, kCTFontTableName, kCTFontTableOptionNoOptions);
    CFStringRef best = NULL;
    if (d) {
        const UInt8 *p = CFDataGetBytePtr(d);
        size_t size = (size_t)CFDataGetLength(d);
        size_t n = size >= 6 ? big16(p + 2) : 0, texts = size >= 6 ? big16(p + 4) : 0;
        int rank = 0;
        for (size_t i = 0; i < n && 6 + 12 * (i + 1) <= size; i++) {
            const UInt8 *r = p + 6 + 12 * i;
            if (big16(r) != 3 || big16(r + 6) != id) continue;
            unsigned language = big16(r + 4);
            int k = language == 0x409 ? 3 : (language & 0x3FF) == 9 ? 2 : 1;
            size_t length = big16(r + 8), at = texts + big16(r + 10);
            if (k <= rank || !length || at + length > size) continue;
            CFStringRef s = CFStringCreateWithBytes(NULL, p + at, (CFIndex)length, kCFStringEncodingUTF16BE, false);
            if (!s) continue;
            if (best) CFRelease(best);
            best = s;
            rank = k;
        }
        CFRelease(d);
    }
    if (best) return best;
    if (id == 1) return CTFontCopyFamilyName(f);
    if (id == 4) return CTFontCopyFullName(f);
    return id == 2 ? CTFontCopyName(f, kCTFontStyleNameKey) : CTFontCopyPostScriptName(f);
}

typedef struct { CTFontDescriptorRef from; CFStringRef family, full; int weight, italic; } AddedFace;
typedef struct Added { struct Added *next; uint64_t id, flags; CFStringRef key; CFURLRef url; size_t count; AddedFace faces[]; } Added;
static Added *added_fonts;
static uint64_t added_last;
static pthread_mutex_t added_lock = PTHREAD_MUTEX_INITIALIZER;

static void end_added(Added *a) {
    for (size_t i = 0; i < a->count; i++) { CFRelease(a->faces[i].from); CFRelease(a->faces[i].family); CFRelease(a->faces[i].full); }
    if (a->key) CFRelease(a->key);
    if (a->url) CFRelease(a->url);
    free(a);
}
// Adds the fonts of a file's bytes. `path` is the file for Core Text, if it is to have them too, and `key` the name that they
// are taken away by; FR_PRIVATE 0x10 and FR_NOT_ENUM 0x20 are of the flags. Gives a number, or 0 if there is no font in it,
// and how many there are.
static uint64_t add_font(const void *bytes, uint64_t size, uint64_t flags, const char *path, CFStringRef key, uint64_t *count) {
    *count = 0;
    CFDataRef d = CFDataCreate(NULL, bytes, (CFIndex)size);
    CFArrayRef all = d ? CTFontManagerCreateFontDescriptorsFromData(d) : NULL;
    if (d) CFRelease(d);
    CFIndex n = all ? CFArrayGetCount(all) : 0;
    Added *a = n ? calloc(1, sizeof *a + (size_t)n * sizeof(AddedFace)) : NULL;
    for (CFIndex i = 0; a && i < n; i++) {
        CTFontDescriptorRef from = CFArrayGetValueAtIndex(all, i);
        CTFontRef f = CTFontCreateWithFontDescriptor(from, 12, NULL);
        if (!f) continue;
        // A font whose tables are cut off has no glyphs to draw.
        if (CTFontGetGlyphCount(f) > 0 && CTFontGetUnitsPerEm(f) > 0) {
            AddedFace *face = &a->faces[a->count];
            face->from = (CTFontDescriptorRef)CFRetain(from);
            face->family = windows_name(f, 1);
            face->full = windows_name(f, 4);
            CFDataRef os2 = CTFontCopyTable(f, kCTFontTableOS2, kCTFontTableOptionNoOptions);
            CTFontSymbolicTraits traits = CTFontGetSymbolicTraits(f);
            face->weight = os2 && CFDataGetLength(os2) >= 6 ? (int)big16(CFDataGetBytePtr(os2) + 4) : traits & kCTFontBoldTrait ? 700 : 400;
            face->italic = (traits & kCTFontItalicTrait) != 0;
            if (os2) CFRelease(os2);
            if (face->family && face->full) a->count++;
            else { CFRelease(face->from); if (face->family) CFRelease(face->family); if (face->full) CFRelease(face->full); }
        }
        CFRelease(f);
    }
    if (all) CFRelease(all);
    if (!a || !a->count) { free(a); return 0; }
    a->flags = flags;
    if (key) a->key = CFStringCreateCopy(NULL, key);
    if (path && !(flags & 0x20)) {
        a->url = CFURLCreateFromFileSystemRepresentation(NULL, (const UInt8 *)path, (CFIndex)strlen(path), false);
        if (a->url && !CTFontManagerRegisterFontsForURL(a->url, kCTFontManagerScopeProcess, NULL)) { CFRelease(a->url); a->url = NULL; }
    }
    pthread_mutex_lock(&added_lock);
    a->id = ++added_last;
    a->next = added_fonts;
    added_fonts = a;
    uint64_t id = a->id;
    *count = a->count;
    int told = a->url != NULL;
    pthread_mutex_unlock(&added_lock);
    if (told) CFNotificationCenterPostNotification(CFNotificationCenterGetLocalCenter(), MAST_FONTS_CHANGED, NULL, NULL, true);
    return id;
}
// Takes away the fonts of that number, or the last ones added by that name with the same flags. Whether there were any.
static int remove_font(uint64_t id, CFStringRef key, uint64_t flags) {
    pthread_mutex_lock(&added_lock);
    Added **at = &added_fonts;
    while (*at && !(key ? (*at)->key && (*at)->flags == flags && CFStringCompare((*at)->key, key, kCFCompareCaseInsensitive) == kCFCompareEqualTo : !(*at)->key && (*at)->id == id)) at = &(*at)->next;
    Added *a = *at;
    if (a) *at = a->next;
    pthread_mutex_unlock(&added_lock);
    if (!a) return 0;
    if (a->url) {
        CTFontManagerUnregisterFontsForURL(a->url, kCTFontManagerScopeProcess, NULL);
        CFNotificationCenterPostNotification(CFNotificationCenterGetLocalCenter(), MAST_FONTS_CHANGED, NULL, NULL, true);
    }
    end_added(a);
    return 1;
}
// The face among the added ones that a name of a family, or of a font as a whole, means; with `listed` only of those that
// EnumFontFamiliesEx may tell of, which fonts of memory aren't.
static CTFontDescriptorRef added_face(CFStringRef name, int64_t weight, int italic, int listed, int *is_italic) {
    CTFontDescriptorRef found = NULL;
    int64_t best = INT64_MAX;
    if (!weight) weight = 400;
    pthread_mutex_lock(&added_lock);
    for (Added *a = added_fonts; a; a = a->next) for (size_t i = 0; i < a->count; i++) {
        AddedFace *f = &a->faces[i];
        if (listed && (!a->key || a->flags & 0x20)) break;
        int family = CFStringCompare(f->family, name, kCFCompareCaseInsensitive) == kCFCompareEqualTo;
        if (!family && CFStringCompare(f->full, name, kCFCompareCaseInsensitive) != kCFCompareEqualTo) continue;
        int64_t far = llabs(f->weight - weight) + (f->italic != italic ? 2000 : 0) + (family ? 0 : 5000);
        if (far < best) { best = far; found = f->from; *is_italic = f->italic; }
    }
    if (found) CFRetain(found);
    pthread_mutex_unlock(&added_lock);
    return found;
}

// A table of a font, or for 0 a font file made of all its tables, as Core Text doesn't tell of a font's own file for each.
static void put32(UInt8 *p, uint32_t v) { p[0] = (UInt8)(v >> 24); p[1] = (UInt8)(v >> 16); p[2] = (UInt8)(v >> 8); p[3] = (UInt8)v; }
static uint64_t font_data(CTFontRef f, uint32_t name, void **out) {
    *out = NULL;
    if (name) {
        CFDataRef d = CTFontCopyTable(f, __builtin_bswap32(name), kCTFontTableOptionNoOptions);
        size_t size = d ? (size_t)CFDataGetLength(d) : 0;
        if (size && (*out = malloc(size))) memcpy(*out, CFDataGetBytePtr(d), size);
        if (d) CFRelease(d);
        return *out ? size : 0;
    }
    CFArrayRef tags = CTFontCopyAvailableTables(f, kCTFontTableOptionNoOptions);
    size_t n = tags ? (size_t)CFArrayGetCount(tags) : 0, kept = 0, size = 0;
    if (!n || n > 4096) { if (tags) CFRelease(tags); return 0; }
    CFDataRef *all = calloc(n, sizeof *all);
    uint32_t *names = calloc(n, sizeof *names);
    int cff = 0;
    for (size_t i = 0; i < n; i++) {
        uint32_t tag = (uint32_t)(uintptr_t)CFArrayGetValueAtIndex(tags, (CFIndex)i);
        CFDataRef d = CTFontCopyTable(f, tag, kCTFontTableOptionNoOptions);
        if (!d) continue;
        // In the order of their names, as the format has them.
        size_t at = kept++;
        while (at && names[at - 1] > tag) { names[at] = names[at - 1]; all[at] = all[at - 1]; at--; }
        names[at] = tag;
        all[at] = d;
        size += ((size_t)CFDataGetLength(d) + 3) & ~(size_t)3;
        cff |= tag == 'CFF ' || tag == 'CFF2';
    }
    CFRelease(tags);
    size += 12 + 16 * kept;
    UInt8 *p = *out = calloc(1, size);
    if (p) {
        unsigned power = 0;
        while (2u << power <= kept) power++;
        put32(p, cff ? 'OTTO' : 0x10000);
        put32(p + 4, (uint32_t)(kept << 16 | 16u << power));
        put32(p + 8, (uint32_t)(power << 16 | (16 * kept - (16u << power))));
        size_t at = 12 + 16 * kept;
        for (size_t i = 0; i < kept; i++) {
            size_t length = (size_t)CFDataGetLength(all[i]);
            memcpy(p + at, CFDataGetBytePtr(all[i]), length);
            uint32_t sum = 0;
            for (size_t k = 0; k < length; k += 4) sum += (uint32_t)big16(p + at + k) << 16 | big16(p + at + k + 2);
            put32(p + 12 + 16 * i, names[i]); put32(p + 16 + 16 * i, sum); put32(p + 20 + 16 * i, (uint32_t)at); put32(p + 24 + 16 * i, (uint32_t)length);
            at += (length + 3) & ~(size_t)3;
        }
    }
    for (size_t i = 0; i < kept; i++) CFRelease(all[i]);
    free(all);
    free(names);
    return p ? size : 0;
}
