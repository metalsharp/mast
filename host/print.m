// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// The Mac's printers for runtime/src/printing.rt: which there are, a document as a PDF that a page at a time is added to, and
// what the person chose in the Mac's own print panel. Pages are pictures at the printer's resolution, as GDI drew them.
//
// For tests, MAST_PRINT names a folder: one made-up printer is there then, what is printed lands in that folder, and the Mac's
// printers are left alone. MAST_PRINT_ANSWER is what the print panel gives in a test, as `copies=2;from=1;to=3;paper=9;landscape=1`,
// or empty for Cancel.

#import <AppKit/AppKit.h>
#include <cups/cups.h>
#include <fcntl.h>
#include <unistd.h>
#include "print.h"

extern void mast_ui_on_main(void (^work)(void));
extern void mast_ui_start(void);
extern void mast_ui_dock(void);
extern void mast_ui_docked(void);
extern void mast_runtime_lock(void);
extern void mast_runtime_unlock(void);

typedef struct { NSString *name, *shown, *place; int is_default, color, duplex, state; } Printer;
static Printer *printers;
static uint64_t printer_count;
static CFAbsoluteTime listed;
// Where the person has the next PDF go, from the print panel until a document starts.
static NSString *chosen_path;
static int chosen_opens;

static const char *test_folder(void) { const char *t = getenv("MAST_PRINT"); return t && *t ? t : NULL; }
static NSString *text(const void *at, uint64_t count) { return count ? [NSString stringWithCharacters:at length:count] : @""; }

static void list(void) {
    if (listed && CFAbsoluteTimeGetCurrent() - listed < 5) return;
    for (uint64_t i = 0; i < printer_count; i++) { [printers[i].name release]; [printers[i].shown release]; [printers[i].place release]; }
    free(printers);
    printer_count = 0;
    if (test_folder()) {
        printers = calloc(1, sizeof(Printer));
        printers[0] = (Printer){[@"Mast_Test_Printer" retain], [@"Mast Test Printer" retain], [@"Here" retain], 1, 1, 1, 3};
        printer_count = 1;
    } else {
        cups_dest_t *all = NULL;
        // It may ask printers of the network, so without the runtime's lock.
        mast_runtime_unlock();
        int n = cupsGetDests(&all);
        mast_runtime_lock();
        printers = calloc((size_t)(n > 0 ? n : 1), sizeof(Printer));
        for (int i = 0; i < n; i++) {
            cups_dest_t *d = &all[i];
            if (d->instance) continue;
            const char *shown = cupsGetOption("printer-info", d->num_options, d->options), *type = cupsGetOption("printer-type", d->num_options, d->options);
            const char *state = cupsGetOption("printer-state", d->num_options, d->options), *place = cupsGetOption("printer-location", d->num_options, d->options);
            unsigned long kind = type ? strtoul(type, NULL, 10) : 0;
            Printer *p = &printers[printer_count++];
            p->name = [[NSString stringWithUTF8String:d->name] retain];
            NSString *s = shown && *shown ? [NSString stringWithUTF8String:shown] : nil;
            p->shown = [(s ? s : p->name) retain];
            s = place ? [NSString stringWithUTF8String:place] : nil;
            p->place = [(s ? s : @"") retain];
            p->is_default = d->is_default;
            p->color = (kind & CUPS_PRINTER_COLOR) != 0;
            p->duplex = (kind & CUPS_PRINTER_DUPLEX) != 0;
            p->state = state ? atoi(state) : 3;
        }
        cupsFreeDests(n, all);
    }
    listed = CFAbsoluteTimeGetCurrent();
}

typedef struct { CGContextRef pdf; NSString *path, *title; uint64_t pages; } Job;

static NSString *fresh(NSString *end) {
    static int number;
    return [NSTemporaryDirectory() stringByAppendingPathComponent:[NSString stringWithFormat:@"mast-print-%d-%d.%@", getpid(), ++number, end]];
}
static void finish(Job *j) {
    if (j->pdf) { CGPDFContextClose(j->pdf); CGContextRelease(j->pdf); }
    unlink([j->path fileSystemRepresentation]);
    [j->path release];
    [j->title release];
    free(j);
}
static void free_copy(void *info, const void *data, size_t size) { (void)info; (void)size; free((void *)data); }

static int copy_to(NSString *from, const char *to) {
    // Over what is there, whose place and rights stay.
    int in = open([from fileSystemRepresentation], O_RDONLY | O_CLOEXEC), out = open(to, O_WRONLY | O_CREAT | O_TRUNC | O_CLOEXEC, 0644), good = in >= 0 && out >= 0;
    char part[65536];
    for (ssize_t n; good && (n = read(in, part, sizeof(part))) != 0;) good = n > 0 && write(out, part, (size_t)n) == n;
    if (in >= 0) close(in);
    if (out >= 0 && close(out)) good = 0;
    return good;
}
static uint64_t next_test_job(NSString *path, NSString *end, NSString *line) {
    static uint64_t number;
    NSString *folder = [NSString stringWithUTF8String:test_folder()];
    if (!copy_to(path, [[folder stringByAppendingPathComponent:[NSString stringWithFormat:@"job-%llu.%@", ++number, end]] fileSystemRepresentation])) return 0;
    FILE *f = fopen([[folder stringByAppendingPathComponent:@"log"] fileSystemRepresentation], "a");
    if (f) { fprintf(f, "%s\n", [line UTF8String]); fclose(f); }
    return number;
}

static uint64_t hand_over(Job *j, uint64_t index, PrintOptions *o) {
    const char *media = o->paper == 1 ? "na_letter_8.5x11in" : o->paper == 5 ? "na_legal_8.5x14in" : o->paper == 8 ? "iso_a3_297x420mm" : o->paper == 9 ? "iso_a4_210x297mm" : NULL;
    char custom[64], copies[16];
    if (!media) { snprintf(custom, sizeof(custom), "Custom.%lldx%lldmm", (long long)(o->width + 5) / 10, (long long)(o->height + 5) / 10); media = custom; }
    snprintf(copies, sizeof(copies), "%llu", (unsigned long long)(o->copies ? o->copies : 1));
    const char *sides = o->duplex == 2 ? "two-sided-long-edge" : o->duplex == 3 ? "two-sided-short-edge" : "one-sided";
    if (test_folder())
        return next_test_job(j->path, @"pdf", [NSString stringWithFormat:@"%@: %@, %llu pages, %s copies, %s, %s, %s, %s", printers[index].name, j->title, j->pages, copies, media, sides,
                             o->color ? "color" : "monochrome", o->collate ? "collated" : "not collated"]);
    cups_option_t *options = NULL;
    int n = cupsAddOption("copies", copies, 0, &options);
    n = cupsAddOption("media", media, n, &options);
    n = cupsAddOption("sides", sides, n, &options);
    n = cupsAddOption("multiple-document-handling", o->collate ? "separate-documents-collated-copies" : "separate-documents-uncollated-copies", n, &options);
    if (!o->color) n = cupsAddOption("print-color-mode", "monochrome", n, &options);
    NSString *name = [printers[index].name retain];
    mast_runtime_unlock();
    int id = cupsPrintFile([name UTF8String], [j->path fileSystemRepresentation], [j->title UTF8String], n, options);
    mast_runtime_lock();
    [name release];
    cupsFreeOptions(n, options);
    return (uint64_t)(id > 0 ? id : 0);
}

static int scripted(PrintAsk *a) {
    const char *t = getenv("MAST_PRINT_ANSWER");
    if (!t && !test_folder()) return 0;
    a->answer = 0;
    if (!t || !*t) return 1;
    a->answer = 1;
    for (NSString *part in [[NSString stringWithUTF8String:t] componentsSeparatedByString:@";"]) {
        NSArray *two = [part componentsSeparatedByString:@"="];
        if ([two count] != 2) continue;
        NSString *k = [two objectAtIndex:0];
        uint64_t v = (uint64_t)[[two objectAtIndex:1] longLongValue];
        if ([k isEqual:@"copies"]) a->copies = v;
        if ([k isEqual:@"from"]) a->from = v, a->ranged = 1;
        if ([k isEqual:@"to"]) a->to = v, a->ranged = 1;
        if ([k isEqual:@"paper"]) a->paper = v, a->width = a->height = 0;
        if ([k isEqual:@"landscape"]) a->landscape = v;
        if ([k isEqual:@"printer"]) a->printer = v;
        if ([k isEqual:@"left"]) a->margins[0] = (int64_t)v;
    }
    return 1;
}
// The Mac's panel, for printing or for a page's setup. Its answer is written over what it is asked with.
static void ask(PrintAsk *a) {
    if (scripted(a)) return;
    mast_ui_start();
    dispatch_semaphore_t done = dispatch_semaphore_create(0);
    NSString *name = a->printer < printer_count ? [printers[a->printer].shown retain] : nil;
    __block NSString *picked = nil;
    mast_ui_on_main(^{
        @autoreleasepool {
            mast_ui_dock();
            NSPrintInfo *info = [[[NSPrintInfo sharedPrintInfo] copy] autorelease];
            NSPrinter *p = name ? [NSPrinter printerWithName:name] : nil;
            if (p) [info setPrinter:p];
            [info setOrientation:a->landscape ? NSPaperOrientationLandscape : NSPaperOrientationPortrait];
            double w = a->width * 72 / 254.0, h = a->height * 72 / 254.0;
            if (w > 0 && h > 0) [info setPaperSize:a->landscape ? NSMakeSize(h, w) : NSMakeSize(w, h)];
            NSMutableDictionary *d = [info dictionary];
            [d setObject:@(a->copies ? a->copies : 1) forKey:NSPrintCopies];
            [d setObject:@(a->ranged ? NO : YES) forKey:NSPrintAllPages];
            if (a->from) [d setObject:@(a->from) forKey:NSPrintFirstPage];
            if (a->to) [d setObject:@(a->to) forKey:NSPrintLastPage];
            NSModalResponse r;
            if (a->setup) {
                [info setLeftMargin:a->margins[0] * 72 / 254.0];
                [info setTopMargin:a->margins[1] * 72 / 254.0];
                [info setRightMargin:a->margins[2] * 72 / 254.0];
                [info setBottomMargin:a->margins[3] * 72 / 254.0];
                r = [[NSPageLayout pageLayout] runModalWithPrintInfo:info];
            } else {
                NSPrintPanel *panel = [NSPrintPanel printPanel];
                [panel setOptions:NSPrintPanelShowsCopies | NSPrintPanelShowsPaperSize | NSPrintPanelShowsOrientation | (a->pages ? NSPrintPanelShowsPageRange : 0)];
                r = [panel runModalWithPrintInfo:info];
            }
            a->answer = r == NSModalResponseOK;
            if (a->answer) {
                d = [info dictionary];
                NSSize size = [info paperSize];
                a->landscape = [info orientation] == NSPaperOrientationLandscape;
                if (a->landscape) size = NSMakeSize(size.height, size.width);
                a->paper = 0;
                a->width = (uint64_t)(size.width * 254 / 72 + 0.5);
                a->height = (uint64_t)(size.height * 254 / 72 + 0.5);
                a->copies = [[d objectForKey:NSPrintCopies] unsignedLongLongValue];
                a->ranged = ![[d objectForKey:NSPrintAllPages] boolValue];
                a->from = [[d objectForKey:NSPrintFirstPage] unsignedLongLongValue];
                a->to = [[d objectForKey:NSPrintLastPage] unsignedLongLongValue];
                a->collate = [[d objectForKey:NSPrintMustCollate] boolValue];
                picked = [[[info printer] name] retain];
                [chosen_path release];
                chosen_path = nil;
                chosen_opens = 0;
                NSString *how = [info jobDisposition];
                NSURL *to = [d objectForKey:NSPrintJobSavingURL];
                if ([how isEqual:NSPrintSaveJob] && to) chosen_path = [[to path] retain];
                else if ([how isEqual:NSPrintPreviewJob] || [how isEqual:NSPrintSaveJob]) chosen_path = [fresh(@"pdf") retain], chosen_opens = 1;
                a->to_file = chosen_path != nil;
            }
        }
        mast_ui_docked();
        dispatch_semaphore_signal(done);
    });
    mast_runtime_unlock();
    dispatch_semaphore_wait(done, DISPATCH_TIME_FOREVER);
    mast_runtime_lock();
    dispatch_release(done);
    [name release];
    if (a->answer) {
        a->printer = printer_count;
        for (uint64_t i = 0; i < printer_count && !a->to_file; i++) if ([printers[i].shown isEqual:picked] || [printers[i].name isEqual:picked]) a->printer = i;
    }
    [picked release];
}

uint64_t mast_print(uint64_t what, uint64_t a, uint64_t b, uint64_t c, uint64_t d) {
    @autoreleasepool {
        switch (what) {
        case PRINT_COUNT: list(); return printer_count;
        case PRINT_ABOUT: {
            // a: which; b: room for c units, where its name goes and its place after a zero; d: seven numbers.
            if (a >= printer_count) return 0;
            Printer *p = &printers[a];
            uint64_t *to = (uint64_t *)d, n = [p->shown length], m = [p->place length];
            if (n > 200) n = 200;
            if (n + m + 2 > c) m = 0;
            [p->shown getCharacters:(unichar *)b range:NSMakeRange(0, n)];
            [p->place getCharacters:(unichar *)b + n + 1 range:NSMakeRange(0, m)];
            to[0] = n; to[1] = m; to[2] = (uint64_t)p->is_default; to[3] = (uint64_t)p->color; to[4] = (uint64_t)p->duplex; to[5] = (uint64_t)p->state;
            return 1;
        }
        // Whether the person's place measures as the USA do, for the paper.
        case PRINT_LETTER: return [[[NSLocale currentLocale] objectForKey:NSLocaleMeasurementSystem] isEqual:@"U.S."] ? 1 : 0;
        case PRINT_BEGIN: {
            Job *j = calloc(1, sizeof(Job));
            j->path = [fresh(@"pdf") retain];
            j->title = [text((void *)a, b) retain];
            NSDictionary *about = @{(id)kCGPDFContextTitle: j->title, (id)kCGPDFContextCreator: @"Mast"};
            j->pdf = CGPDFContextCreateWithURL((CFURLRef)[NSURL fileURLWithPath:j->path], NULL, (CFDictionaryRef)about);
            if (!j->pdf) { finish(j); return 0; }
            return (uint64_t)j;
        }
        case PRINT_PAGE: {
            Job *j = (Job *)a;
            PrintPage *p = (PrintPage *)b;
            size_t size = p->stride * p->height;
            void *own = malloc(size);
            if (!own) return 0;
            memcpy(own, (void *)p->pixels, size);
            CGDataProviderRef from = CGDataProviderCreateWithData(NULL, own, size, free_copy);
            CGColorSpaceRef space = CGColorSpaceCreateWithName(kCGColorSpaceSRGB);
            CGImageRef i = CGImageCreate(p->width, p->height, 8, 32, p->stride, space, (CGBitmapInfo)kCGImageAlphaNoneSkipFirst | kCGBitmapByteOrder32Little, from, NULL, false, kCGRenderingIntentDefault);
            double k = 72.0 / p->dots;
            CGRect paper = CGRectMake(0, 0, p->paper_width * k, p->paper_height * k);
            CGContextBeginPage(j->pdf, &paper);
            CGContextDrawImage(j->pdf, CGRectMake(p->x * k, paper.size.height - (p->y + p->height) * k, p->width * k, p->height * k), i);
            CGContextEndPage(j->pdf);
            CGImageRelease(i);
            CGColorSpaceRelease(space);
            CGDataProviderRelease(from);
            j->pages++;
            return 1;
        }
        case PRINT_END: {
            // a: the job; b: its printer, or one more than there are for a file; c: the options; d: the file's path, or 0 for the chosen one.
            Job *j = (Job *)a;
            CGPDFContextClose(j->pdf);
            CGContextRelease(j->pdf);
            j->pdf = NULL;
            uint64_t good = 0;
            if (d) good = (uint64_t)copy_to(j->path, (const char *)d);
            else if (b < printer_count) good = hand_over(j, b, (PrintOptions *)c);
            else if (chosen_path) {
                good = (uint64_t)copy_to(j->path, [chosen_path fileSystemRepresentation]);
                if (good && chosen_opens) { NSString *p = [chosen_path retain]; mast_ui_on_main(^{ [[NSWorkspace sharedWorkspace] openURL:[NSURL fileURLWithPath:p]]; [p release]; }); }
                [chosen_path release];
                chosen_path = nil;
            }
            finish(j);
            return good;
        }
        case PRINT_ABORT: finish((Job *)a); return 1;
        case PRINT_CHOSEN: return chosen_path != nil;
        case PRINT_RAW: {
            // a: a path of a file with the printer's own language; b: the printer; c, d: the title.
            NSString *path = [NSString stringWithUTF8String:(const char *)a], *title = text((void *)c, d);
            if (b >= printer_count) return 0;
            if (test_folder()) { uint64_t n = next_test_job(path, @"raw", [NSString stringWithFormat:@"%@: %@, raw", printers[b].name, title]); unlink((const char *)a); return n; }
            cups_option_t *options = NULL;
            int n = cupsAddOption("raw", "true", 0, &options);
            NSString *name = [printers[b].name retain];
            mast_runtime_unlock();
            int id = cupsPrintFile([name UTF8String], (const char *)a, [title UTF8String], n, options);
            mast_runtime_lock();
            [name release];
            cupsFreeOptions(n, options);
            unlink((const char *)a);
            return (uint64_t)(id > 0 ? id : 0);
        }
        case PRINT_RAW_NEW: {
            // A file for a raw document: its path in a's b bytes, and its descriptor, one more than it is.
            NSString *path = fresh(@"raw");
            if (strlen([path fileSystemRepresentation]) + 1 > b) return 0;
            strlcpy((char *)a, [path fileSystemRepresentation], b);
            return (uint64_t)(open((char *)a, O_WRONLY | O_CREAT | O_EXCL | O_CLOEXEC, 0600) + 1);
        }
        case PRINT_RAW_WRITE: return write((int)a, (void *)b, c) == (ssize_t)c;
        case PRINT_RAW_CLOSE: close((int)a); if (b) unlink((const char *)b); return 1;
        case PRINT_ASK: list(); ask((PrintAsk *)a); return ((PrintAsk *)a)->answer;
        }
        return 0;
    }
}
