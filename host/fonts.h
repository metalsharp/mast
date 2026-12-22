// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// The fonts in Resources/Fonts of the framework, which stand in for Windows' that the Mac lacks: Core Text knows them in
// this process once this has run, and no other program sees them. Whoever asks Core Text for a font by its name calls it
// first; a second time costs nothing. The code that includes this is in the framework's Libraries or in one of its Bridges.
#ifndef MAST_FONTS_H
#define MAST_FONTS_H
#include <CoreText/CoreText.h>
#include <dirent.h>
#include <dispatch/dispatch.h>
#include <dlfcn.h>
#include <limits.h>
#include <stdio.h>
#include <string.h>

static void mast_register_fonts(void *unused) {
    (void)unused;
    Dl_info own;
    char folder[PATH_MAX], path[2 * PATH_MAX];
    if (!dladdr((const void *)&mast_register_fonts, &own) || !own.dli_fname || strlen(own.dli_fname) >= sizeof folder) return;
    strcpy(folder, own.dli_fname);
    DIR *d = NULL;
    for (int i = 0; i < 4 && !d; i++) {
        char *end = strrchr(folder, '/');
        if (!end) return;
        *end = 0;
        snprintf(path, sizeof path, "%s/Resources/Fonts", folder);
        d = opendir(path);
    }
    if (!d) return;
    size_t n = strlen(path);
    CFMutableArrayRef urls = CFArrayCreateMutable(NULL, 0, &kCFTypeArrayCallBacks);
    for (struct dirent *e; (e = readdir(d));) {
        if (e->d_name[0] == '.' || !strstr(e->d_name, ".ttf")) continue;
        snprintf(path + n, sizeof path - n, "/%s", e->d_name);
        CFURLRef url = CFURLCreateFromFileSystemRepresentation(NULL, (const UInt8 *)path, (CFIndex)strlen(path), false);
        if (url) { CFArrayAppendValue(urls, url); CFRelease(url); }
    }
    closedir(d);
    dispatch_semaphore_t done = dispatch_semaphore_create(0);
    // A font that another part has registered is an error in the list, and no harm.
    CTFontManagerRegisterFontURLs(urls, kCTFontManagerScopeProcess, true, ^bool(CFArrayRef errors, bool last) { (void)errors; if (last) dispatch_semaphore_signal(done); return true; });
    dispatch_semaphore_wait(done, dispatch_time(DISPATCH_TIME_NOW, 5 * (int64_t)NSEC_PER_SEC));
    CFRelease(urls);
}
static inline void mast_fonts(void) {
    static dispatch_once_t once;
    dispatch_once_f(&once, NULL, mast_register_fonts);
}
#endif
