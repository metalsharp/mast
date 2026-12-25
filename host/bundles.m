// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// host/bundles.m: the Mac's launchers for Windows programs: an app for each in ~/Applications/Mast, or in MAST_BUNDLES. There are three
// kinds of them:
//
// - `shortcut`: what installers leave. As a launch ends, the runtime gives the shortcuts' programs, see runtime/src/bundles.rt.
// - `own`: a program that was opened where it lies, such as a game in the Downloads folder, see `mast_app_add`.
// - `game`: what a launcher in a container has installed. Its app has the launcher start it, see host/launchers.m.
//
// An app goes when its program does. One that a person took away isn't made again, until its program is a new one: a file that was
// downloaded again, or a folder that was installed again. A container's file .mast.bundles has a line for each app, `app`, its path, its
// identifier, which program it was made for, and the kind; and for each that was taken away, `gone`, its identifier and which program.
// Containers of MAST_CONTAINERS get apps only with MAST_BUNDLES, so tests never touch the user's Applications folder.
//
// An app is a copy of Helpers/mast-stub with an Info.plist that names the program, its arguments, its container
// and the framework, and the program's icon as icon.icns. The copy is signed again, ad hoc, as the app it is in:
// a signature that seals the bundle's Info.plist and resources, and an identity of the app's own for the Mac's
// privacy settings. The framework it loads keeps its own signature.

#import <Foundation/Foundation.h>
#import <CoreServices/CoreServices.h>
#import <ImageIO/ImageIO.h>
#import <UniformTypeIdentifiers/UniformTypeIdentifiers.h>
#import <AppKit/AppKit.h>
#include <dlfcn.h>
#include <fcntl.h>
#include <spawn.h>
#include <sys/mount.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>
#include "host/bundles.h"
#include "include/mast.h"


NSString *mast_apps_folder(void) {
    const char *chosen = getenv("MAST_BUNDLES");
    if (chosen && *chosen) return [NSString stringWithUTF8String:chosen];
    if (getenv("MAST_CONTAINERS")) return nil;
    return [NSHomeDirectory() stringByAppendingPathComponent:@"Applications/Mast"];
}

// The framework's folder Versions/A, from where this library is.
static NSString *framework_folder(void) {
    Dl_info info;
    if (!dladdr((void *)framework_folder, &info) || !info.dli_fname) return nil;
    return [[[NSString stringWithUTF8String:info.dli_fname] stringByDeletingLastPathComponent] stringByDeletingLastPathComponent];
}

static uint64_t fnv(const char *text) {
    uint64_t h = 0xcbf29ce484222325ull;
    for (; *text; text++) { h ^= (uint8_t)*text; h *= 0x100000001b3ull; }
    return h;
}

static CGImageRef image_of(const entry *e) {
    if (!e->pixels || !e->width || !e->height) return NULL;
    CFDataRef data = CFDataCreate(NULL, e->pixels, 4 * e->width * e->height);
    CGDataProviderRef p = CGDataProviderCreateWithCFData(data);
    CGColorSpaceRef space = CGColorSpaceCreateWithName(kCGColorSpaceSRGB);
    CGImageRef image = CGImageCreate(e->width, e->height, 8, 32, 4 * e->width, space,
        kCGBitmapByteOrder32Little | kCGImageAlphaPremultipliedFirst, p, NULL, false, kCGRenderingIntentDefault);
    CGColorSpaceRelease(space); CGDataProviderRelease(p); CFRelease(data);
    return image;
}
static CGImageRef scaled(CGImageRef image, size_t size) {
    CGColorSpaceRef space = CGColorSpaceCreateWithName(kCGColorSpaceSRGB);
    CGContextRef c = CGBitmapContextCreate(NULL, size, size, 8, 4 * size, space, kCGBitmapByteOrder32Little | kCGImageAlphaPremultipliedFirst);
    CGColorSpaceRelease(space);
    if (!c) return NULL;
    CGContextSetInterpolationQuality(c, kCGInterpolationHigh);
    CGContextDrawImage(c, CGRectMake(0, 0, size, size), image);
    CGImageRef r = CGBitmapContextCreateImage(c);
    CGContextRelease(c);
    return r;
}
// The icon in the sizes that icns has, up to 512, from whatever size the program has.
static BOOL write_icon(const entry *e, NSString *path) {
    CGImageRef image = image_of(e);
    if (!image) return NO;
    static const size_t sizes[] = {16, 32, 64, 128, 256, 512};
    CGImageDestinationRef d = CGImageDestinationCreateWithURL((CFURLRef)[NSURL fileURLWithPath:path], CFSTR("com.apple.icns"), 6, NULL);
    if (!d) { CGImageRelease(image); return NO; }
    for (int i = 0; i < 6; i++) {
        CGImageRef one = scaled(image, sizes[i]);
        if (one) { CGImageDestinationAddImage(d, one, NULL); CGImageRelease(one); }
    }
    BOOL ok = CGImageDestinationFinalize(d);
    CFRelease(d);
    CGImageRelease(image);
    return ok;
}

static NSDictionary *info_for(const entry *e, NSString *name, NSString *container_id, NSString *framework, BOOL icon) {
    NSMutableArray *arguments = [NSMutableArray array];
    for (const char *const *a = e->arguments; a && *a; a++) [arguments addObject:[NSString stringWithUTF8String:*a]];
    NSMutableDictionary *d = [NSMutableDictionary dictionaryWithDictionary:@{
        @"CFBundleExecutable": @"mast-stub",
        @"CFBundleIdentifier": [NSString stringWithFormat:@"framework.mast.program.%@.%016llx", container_id, fnv(e->key)],
        @"CFBundleName": name,
        @"CFBundleDisplayName": name,
        @"CFBundlePackageType": @"APPL",
        @"CFBundleInfoDictionaryVersion": @"6.0",
        @"CFBundleShortVersionString": @"1.0",
        @"CFBundleVersion": @"1",
        #if defined(__x86_64__)
        @"LSMinimumSystemVersion": @"15.0",
#else
        @"LSMinimumSystemVersion": @"27.0",
#endif
        @"LSUIElement": @YES,
        @"NSHighResolutionCapable": @YES,
        // The program's own words for the privacy prompts, whose app name is this app's.
        @"NSMicrophoneUsageDescription": [NSString stringWithFormat:@"%@ uses the microphone.", name],
        @"NSCameraUsageDescription": [NSString stringWithFormat:@"%@ uses the camera.", name],
        @"NSLocalNetworkUsageDescription": [NSString stringWithFormat:@"%@ uses the local network.", name],
        @"NSBluetoothAlwaysUsageDescription": [NSString stringWithFormat:@"%@ uses Bluetooth devices.", name],
        @"MastProgram": [NSString stringWithUTF8String:e->program],
        @"MastArguments": arguments,
        @"MastContainer": container_id,
        @"MastFramework": framework,
        @"MastShortcut": [NSString stringWithUTF8String:e->key],
    }];
    if (icon) d[@"CFBundleIconFile"] = @"icon";
    // The extensions the registry opens with the program: Finder offers the app for those files, below their
    // usual apps, and the files reach the program as grants, see host/app.m.
    NSMutableArray *types = [NSMutableArray array];
    NSMutableDictionary *links = [NSMutableDictionary dictionary];
    for (const char *const *x = e->types; x && *x; x++) {
        NSString *extension = [[NSString stringWithUTF8String:*x] lowercaseString];
        NSRange colon = [extension rangeOfString:@":"];
        if (colon.location != NSNotFound) {
            // The scheme of a link and its command's arguments. A scheme that a program of the Mac's has stays that one's.
            NSString *scheme = [extension substringToIndex:colon.location];
            NSURL *example = [NSURL URLWithString:[scheme stringByAppendingString:@":x"]];
            NSURL *other = example ? [[NSWorkspace sharedWorkspace] URLForApplicationToOpenURL:example] : nil;
            NSString *its = other ? [[NSBundle bundleWithURL:other] bundleIdentifier] : nil;
            if (!example || links[scheme] || (other && ![its hasPrefix:@"framework.mast.program."])) continue;
            links[scheme] = [[NSString stringWithUTF8String:*x] substringFromIndex:colon.location + 1];
            continue;
        }
        UTType *type = [UTType typeWithFilenameExtension:extension];
        NSMutableDictionary *t = [NSMutableDictionary dictionaryWithDictionary:@{
            @"CFBundleTypeName": [NSString stringWithFormat:@"%@ document (.%@)", name, extension],
            @"CFBundleTypeRole": @"Editor",
            @"LSHandlerRank": @"Alternate",
            @"CFBundleTypeExtensions": @[extension],
        }];
        if (type) t[@"LSItemContentTypes"] = @[type.identifier];
        [types addObject:t];
    }
    if (types.count) d[@"CFBundleDocumentTypes"] = types;
    if (links.count) {
        NSArray *schemes = [[links allKeys] sortedArrayUsingSelector:@selector(compare:)];
        d[@"CFBundleURLTypes"] = @[@{@"CFBundleURLName": name, @"CFBundleTypeRole": @"Viewer", @"CFBundleURLSchemes": schemes}];
        d[@"MastLinks"] = links;
    }
    if (e->flags & 1) {
        d[@"LSApplicationCategoryType"] = @"public.app-category.games";
        d[@"LSSupportsGameMode"] = @YES;
        d[@"MastGame"] = @YES;
    }
    return d;
}

static NSString *clean_name(const char *name) {
    NSString *n = [NSString stringWithUTF8String:name];
    n = [[n stringByReplacingOccurrencesOfString:@"/" withString:@"-"] stringByReplacingOccurrencesOfString:@":" withString:@"-"];
    n = [n stringByTrimmingCharactersInSet:[NSCharacterSet whitespaceCharacterSet]];
    if (!n.length || [n hasPrefix:@"."]) n = [@"Program " stringByAppendingString:n];
    return n;
}

static BOOL ours(NSString *app, NSString *container_id) {
    NSDictionary *d = [NSDictionary dictionaryWithContentsOfFile:[app stringByAppendingPathComponent:@"Contents/Info.plist"]];
    return [d[@"MastContainer"] isEqual:container_id];
}
static NSString *identifier_in(NSString *app) {
    return [NSDictionary dictionaryWithContentsOfFile:[app stringByAppendingPathComponent:@"Contents/Info.plist"]][@"CFBundleIdentifier"];
}
static NSString *identifier_of(const entry *e, NSString *container_id) {
    return [NSString stringWithFormat:@"framework.mast.program.%@.%016llx", container_id, fnv(e->key)];
}

extern char **environ;

// Signs the app ad hoc with its bundle identifier.
static BOOL sign(NSString *app, NSString *identifier) {
    const char *argv[] = {"/usr/bin/codesign", "--force", "--sign", "-", "--identifier", [identifier UTF8String], [app fileSystemRepresentation], NULL};
    posix_spawn_file_actions_t quiet;
    posix_spawn_file_actions_init(&quiet);
    posix_spawn_file_actions_addopen(&quiet, 1, "/dev/null", O_WRONLY, 0);
    posix_spawn_file_actions_addopen(&quiet, 2, "/dev/null", O_WRONLY, 0);
    pid_t pid;
    int status = -1;
    BOOL spawned = posix_spawn(&pid, argv[0], &quiet, NULL, (char *const *)argv, environ) == 0;
    posix_spawn_file_actions_destroy(&quiet);
    if (!spawned) return NO;
    while (waitpid(pid, &status, 0) < 0 && errno == EINTR) {}
    return WIFEXITED(status) && WEXITSTATUS(status) == 0;
}

// What the stub that an app was made from was: an app made from another stub is made again.
static NSString *stub_version(NSString *source) {
    struct stat st;
    if (stat([source fileSystemRepresentation], &st)) return @"";
    return [NSString stringWithFormat:@"%lld.%ld.%lld", (long long)st.st_mtimespec.tv_sec, st.st_mtimespec.tv_nsec, (long long)st.st_size];
}

// Makes the app, or leaves one that is already right. Its path, or nil. `more` goes into its Info.plist, and `icon_of`, which may be nil,
// gives the entry its pixels if the app has to be made.
static NSString *make(entry *e, NSString *folder, NSString *container_id, NSString *framework, NSSet *listed, NSDictionary *more, void (^icon_of)(entry *)) {
    NSFileManager *files = [NSFileManager defaultManager];
    NSString *name = clean_name(e->name);
    NSString *app = [folder stringByAppendingPathComponent:[name stringByAppendingPathExtension:@"app"]];
    NSString *identifier = identifier_of(e, container_id);
    // A name that another app has gets the container's id after it, or this one's own number.
    if ([files fileExistsAtPath:app] && !(ours(app, container_id) && ([identifier_in(app) isEqual:identifier] || [listed containsObject:app])))
        app = [folder stringByAppendingPathComponent:[NSString stringWithFormat:@"%@ (%@).app", name, [container_id substringToIndex:MIN(6, container_id.length)]]];
    if ([files fileExistsAtPath:app] && ![identifier_in(app) isEqual:identifier] && ![listed containsObject:app])
        app = [folder stringByAppendingPathComponent:[NSString stringWithFormat:@"%@ (%@).app", name, [identifier substringFromIndex:identifier.length - 6]]];
    NSString *contents = [app stringByAppendingPathComponent:@"Contents"];
    NSString *icon = [contents stringByAppendingPathComponent:@"Resources/icon.icns"];
    NSString *plist = [contents stringByAppendingPathComponent:@"Info.plist"];
    NSString *stub = [contents stringByAppendingPathComponent:@"MacOS/mast-stub"];
    NSString *source = [framework stringByAppendingPathComponent:@"Helpers/mast-stub"];
    NSMutableDictionary *info = [[info_for(e, name, container_id, framework, YES) mutableCopy] autorelease];
    if (more) [info addEntriesFromDictionary:more];
    info[@"MastStub"] = stub_version(source);
    NSMutableDictionary *was = [NSMutableDictionary dictionaryWithContentsOfFile:plist];
    if (was && [files fileExistsAtPath:stub] && (!was[@"CFBundleIconFile"] || [files fileExistsAtPath:icon])) {
        // One without an icon is as right as it was, if there is none now either.
        if (!was[@"CFBundleIconFile"] && (icon_of || !e->pixels)) was[@"CFBundleIconFile"] = @"icon";
        if ([was isEqual:info]) return app;
    }
    if (!e->pixels && icon_of) icon_of(e);
    BOOL has_icon = e->pixels && e->width;
    [files removeItemAtPath:app error:nil];
    if (![files createDirectoryAtPath:[contents stringByAppendingPathComponent:@"MacOS"] withIntermediateDirectories:YES attributes:nil error:nil]) return nil;
    [files createDirectoryAtPath:[contents stringByAppendingPathComponent:@"Resources"] withIntermediateDirectories:YES attributes:nil error:nil];
    if (![files copyItemAtPath:source toPath:stub error:nil]) { [files removeItemAtPath:app error:nil]; return nil; }
    if (!has_icon || !write_icon(e, icon)) [info removeObjectForKey:@"CFBundleIconFile"];
    [info writeToFile:plist atomically:YES];
    [@"APPL????" writeToFile:[contents stringByAppendingPathComponent:@"PkgInfo"] atomically:YES encoding:NSASCIIStringEncoding error:nil];
    if (!sign(app, info[@"CFBundleIdentifier"])) { [files removeItemAtPath:app error:nil]; return nil; }
    LSRegisterURL((CFURLRef)[NSURL fileURLWithPath:app], true);
    return app;
}

// Which file or folder is at a path: another one that comes in its place is told from it, and so is one that is downloaded again.
NSString *mast_which(NSString *path) {
    struct stat st;
    if (stat([path fileSystemRepresentation], &st)) return @"";
    return [NSString stringWithFormat:@"%llu.%lld", (unsigned long long)st.st_ino, (long long)st.st_birthtimespec.tv_sec];
}
// Whether a file is gone, rather than on a disk that isn't there now.
BOOL mast_is_gone(NSString *path) {
    struct stat st;
    if (stat([path fileSystemRepresentation], &st) == 0 || (errno != ENOENT && errno != ENOTDIR)) return NO;
    NSArray *parts = [path pathComponents];
    if (parts.count < 3 || ![parts[1] isEqual:@"Volumes"]) return YES;
    NSString *volume = [@"/Volumes" stringByAppendingPathComponent:parts[2]];
    struct statfs fs;
    return statfs([volume fileSystemRepresentation], &fs) == 0 && !strcmp(fs.f_mntonname, [volume fileSystemRepresentation]);
}

// A container's list, one process at a time.
static int lock_list(NSString *place) {
    int f = -1;
    for (int i = 0; f < 0 && i < 8; i++) f = open([[place stringByAppendingPathComponent:@".mast.bundles.lock"] fileSystemRepresentation], O_RDWR | O_CREAT | O_CLOEXEC, 0600); // see `opened` in tape.c
    if (f >= 0) flock(f, LOCK_EX);
    return f;
}
static NSMutableArray<NSArray *> *read_list(NSString *place) {
    NSMutableArray *lines = [NSMutableArray array];
    NSString *text = [NSString stringWithContentsOfFile:[place stringByAppendingPathComponent:@".mast.bundles"] encoding:NSUTF8StringEncoding error:nil];
    for (NSString *line in [text componentsSeparatedByString:@"\n"]) if (line.length) [lines addObject:[line componentsSeparatedByString:@"\t"]];
    return lines;
}
static void write_list(NSString *place, NSArray<NSArray *> *lines) {
    NSMutableString *text = [NSMutableString string];
    for (NSArray *line in lines) [text appendFormat:@"%@\n", [line componentsJoinedByString:@"\t"]];
    [text writeToFile:[place stringByAppendingPathComponent:@".mast.bundles"] atomically:YES encoding:NSUTF8StringEncoding error:nil];
}
static BOOL is_app(NSArray *line) { return line.count >= 2 && [line[0] isEqual:@"app"]; }
static NSString *kind_of(NSArray *line) { return line.count >= 5 ? line[4] : @"shortcut"; }

NSArray<NSDictionary *> *mast_apps_listed(NSString *place) {
    NSMutableArray *all = [NSMutableArray array];
    for (NSArray *line in read_list(place)) if (is_app(line))
        [all addObject:@{@"path": line[1], @"kind": kind_of(line), @"info": [NSDictionary dictionaryWithContentsOfFile:[line[1] stringByAppendingPathComponent:@"Contents/Info.plist"]] ?: @{}}];
    return all;
}

static void log_app(NSString *what, NSString *app) {
    const char *log = getenv("MAST_BUNDLES_LOG");
    FILE *f = log && *log ? fopen(log, "a") : NULL;
    if (f) { fprintf(f, "%s %s\n", [what UTF8String], [app fileSystemRepresentation]); fclose(f); }
}

// Whether apps are made by themselves: a line `apps off` at the head of the person's choices, see app/CORE.md, says no. Those that are there stay.
static BOOL by_itself(void) {
    const char *given = getenv("MAST_CHOICES");
    if (given && !strcmp(given, "none")) return YES;
    NSString *file = given && *given ? [NSString stringWithUTF8String:given] : [NSHomeDirectory() stringByAppendingPathComponent:@"Library/Application Support/Mast/choices.conf"];
    for (NSString *line in [[NSString stringWithContentsOfFile:file encoding:NSUTF8StringEncoding error:nil] componentsSeparatedByString:@"\n"]) {
        if ([line isEqual:@"game"] || [line hasPrefix:@"game "]) break;
        if ([line isEqual:@"apps off"]) return NO;
    }
    return YES;
}
// The game or program that a person wants an app for now, whatever was before, by its key.
static NSString *wanted;

uint64_t mast_apps_set(NSString *place, NSString *kind, entry *entries, uint64_t count, BOOL all, NSDictionary *(^more_of)(uint64_t), void (^icon_of)(uint64_t, entry *)) {
    NSString *folder = mast_apps_folder(), *framework = framework_folder(), *container_id = [place lastPathComponent];
    if (!folder || !framework) return 0;
    NSFileManager *files = [NSFileManager defaultManager];
    int lock = lock_list(place);
    NSMutableArray<NSArray *> *lines = read_list(place), *after = [NSMutableArray array];
    NSMutableSet *listed = [NSMutableSet set], *now = [NSMutableSet set];
    for (NSArray *line in lines) if (is_app(line)) [listed addObject:line[1]];
    if (count) [files createDirectoryAtPath:folder withIntermediateDirectories:YES attributes:nil error:nil];
    uint64_t made = 0;
    BOOL all_get_one = by_itself();
    for (uint64_t i = 0; i < count; i++) {
        entry *e = &entries[i];
        if (wanted && e->key && [wanted isEqual:[NSString stringWithUTF8String:e->key]]) {
            NSString *own = identifier_of(e, container_id);
            for (NSArray *line in [[lines copy] autorelease]) if (line.count >= 3 && ([line[0] isEqual:@"gone"] ? [line[1] isEqual:own] : is_app(line) && [line[2] isEqual:own] && ![files fileExistsAtPath:line[1]])) [lines removeObject:line];
        } else if (!all_get_one) {
            // Without a mark that it was taken away: they all come once the person wants them again.
            NSString *own = identifier_of(e, container_id);
            BOOL has = NO;
            for (NSArray *line in [[lines copy] autorelease]) {
                if (!is_app(line) || line.count < 5 || ![line[2] isEqual:own]) continue;
                if ([files fileExistsAtPath:line[1]]) has = YES; else [lines removeObject:line];
            }
            if (!has) continue;
        }
        NSMutableDictionary *more = [NSMutableDictionary dictionaryWithDictionary:more_of ? more_of(i) : @{}];
        more[@"MastKind"] = kind;
        NSString *identifier = identifier_of(e, container_id);
        NSString *program = [NSString stringWithUTF8String:e->program];
        NSString *which = more[@"MastWhich"] ?: mast_which([program stringByDeletingLastPathComponent]);
        // Taken away before, and still the same program?
        BOOL gone = NO;
        for (NSArray *line in [[lines copy] autorelease]) {
            if (line.count < 3 || ![line[0] isEqual:@"gone"] || ![line[1] isEqual:identifier]) continue;
            if ([line[2] isEqual:which]) gone = YES; else [lines removeObject:line];
        }
        // Taken away since it was made? A list from before kept the paths alone.
        NSString *usual = [folder stringByAppendingPathComponent:[clean_name(e->name) stringByAppendingPathExtension:@"app"]];
        for (NSArray *line in lines) {
            if (!is_app(line) || !(line.count >= 5 ? [line[2] isEqual:identifier] : [line[1] isEqual:usual]) || [files fileExistsAtPath:line[1]]) continue;
            if (line.count >= 5 && ![line[3] isEqual:which]) continue;
            gone = YES;
            [after addObject:@[@"gone", identifier, which]];
            log_app(@"gone", line[1]);
        }
        if (gone) continue;
        NSString *app = make(e, folder, container_id, framework, listed, more, icon_of ? ^(entry *x) { icon_of(i, x); } : nil);
        if (!app || [now containsObject:app]) continue;
        [now addObject:app];
        [after addObject:@[@"app", app, identifier, which, kind]];
        log_app(@"app", app);
        made++;
    }
    for (NSArray *line in lines) {
        if (!is_app(line)) { [after addObject:line]; continue; }
        if ([now containsObject:line[1]]) continue;
        BOOL there = [files fileExistsAtPath:line[1]];
        if (![kind_of(line) isEqual:kind] || !all) {
            // One that this call is about is in `after` already.
            BOOL same = NO;
            for (NSArray *a in after) if (a.count >= 3 && line.count >= 3 && [a[0] isEqual:@"gone"] && [a[1] isEqual:line[2]]) same = YES;
            if (!same) [after addObject:line];
            continue;
        }
        // An app whose program is gone goes too, as after an uninstaller; one in the Trash stays there.
        if (there && ours(line[1], container_id)) { [files removeItemAtPath:line[1] error:nil]; log_app(@"removed", line[1]); }
    }
    if (after.count || lines.count) write_list(place, after);
    if (lock >= 0) close(lock);
    return made;
}

// The shortcuts' programs, as a launch ends.
int64_t mast_bundles_update(const char *container, entry *entries, uint64_t count) {
    @autoreleasepool {
        if (!mast_apps_folder() || !container) return 0;
        NSString *place = [NSString stringWithUTF8String:container];
        uint64_t n = mast_apps_set(place, @"shortcut", entries, count, YES, nil, nil);
        mast_launchers_update(place);
        mast_watch_update();
        return (int64_t)n;
    }
}

// Pixels of the largest image of a file in memory, such as an icon's, as an entry has them. The caller frees them.
BOOL mast_pixels(NSData *data, entry *e, BOOL square) {
    CGImageSourceRef from = CGImageSourceCreateWithData((CFDataRef)data, NULL);
    CGImageRef best = NULL;
    for (size_t i = 0; from && i < CGImageSourceGetCount(from); i++) {
        CGImageRef one = CGImageSourceCreateImageAtIndex(from, i, NULL);
        if (one && (!best || CGImageGetWidth(one) > CGImageGetWidth(best))) { if (best) CGImageRelease(best); best = one; } else if (one) CGImageRelease(one);
    }
    if (from) CFRelease(from);
    if (!best) return NO;
    size_t w = CGImageGetWidth(best), h = CGImageGetHeight(best);
    if (square && w != h) {
        size_t side = MIN(w, h);
        CGImageRef part = CGImageCreateWithImageInRect(best, CGRectMake((w - side) / 2, (h - side) / 2, side, side));
        CGImageRelease(best);
        best = part, w = h = side;
    }
    BOOL ok = NO;
    if (w && h && w <= 4096 && h <= 4096) {
        void *pixels = calloc(w * h, 4);
        CGColorSpaceRef space = CGColorSpaceCreateWithName(kCGColorSpaceSRGB);
        CGContextRef c = CGBitmapContextCreate(pixels, w, h, 8, 4 * w, space, kCGBitmapByteOrder32Little | kCGImageAlphaPremultipliedFirst);
        CGColorSpaceRelease(space);
        if (c) { CGContextDrawImage(c, CGRectMake(0, 0, w, h), best); CGContextRelease(c); e->pixels = pixels; e->width = w; e->height = h; ok = YES; } else free(pixels);
    }
    CGImageRelease(best);
    return ok;
}
void mast_program_pixels(NSString *program, entry *e) {
    void *icon = NULL;
    size_t size = 0;
    if (mast_program_icon([program fileSystemRepresentation], &icon, &size) != MAST_OK) return;
    mast_pixels([NSData dataWithBytes:icon length:size], e, NO);
    free(icon);
}

// Whether a program is one that installs others: what those install gets apps, and they don't. The words are those that Windows'
// installer detection looks for, by Microsoft's "User Account Control: Detect application installations".
static BOOL installs(NSString *program, const mast_image_info *info) {
    NSString *words = [[NSString stringWithFormat:@"%@ %s %s", [program lastPathComponent], info->product, info->description] lowercaseString];
    for (NSString *w in @[@"install", @"setup", @"update", @"redist", @"uninst"]) if ([words containsString:w]) return YES;
    return NO;
}

// The app of a launcher's game, by its key as `mast apps` tells it: `steam:620`.
static mast_status add_game(NSString *key) {
    mast_container **list = NULL;
    size_t count = 0;
    mast_status status = mast_container_list(&list, &count);
    if (status != MAST_OK) return status;
    status = MAST_NOT_FOUND;
    wanted = key;
    for (size_t i = 0; i < count; i++) @autoreleasepool {
        NSString *place = [NSString stringWithUTF8String:mast_container_path(list[i])];
        mast_launchers_update(place);
        for (NSDictionary *one in mast_apps_listed(place)) if ([one[@"info"][@"MastShortcut"] isEqual:key]) status = MAST_OK;
    }
    wanted = nil;
    mast_container_list_free(list, count);
    return status;
}

mast_status mast_app_add(const char *exe_path, mast_container *container) {
    if (!exe_path) return MAST_INVALID_ARGUMENT;
    if (!container) @autoreleasepool { return mast_apps_folder() ? add_game([NSString stringWithUTF8String:exe_path]) : MAST_UNSUPPORTED; }
    @autoreleasepool {
        char real[4096];
        if (!realpath(exe_path, real)) return MAST_NOT_FOUND;
        NSString *program = [NSString stringWithUTF8String:real], *place = [NSString stringWithUTF8String:mast_container_path(container)];
        // An add-on for every program is no app.
        if (!mast_apps_folder() || [[place lastPathComponent] isEqual:@"shared"]) return MAST_UNSUPPORTED;
        mast_image_info info = {sizeof info};
        mast_status status = mast_inspect(real, &info);
        if (status != MAST_OK) return status;
        char seen[4096];
        NSString *inside = realpath([[place stringByDeletingLastPathComponent] fileSystemRepresentation], seen) ? [NSString stringWithFormat:@"%s/", seen] : @"/";
        // What is installed in a container or by a launcher has its app from there, and what an installer unpacks is gone soon.
        if (info.is_library || installs(program, &info) || [program hasPrefix:inside] || [program containsString:@"/steamapps/common/"]
            || (!getenv("MAST_BUNDLES") && [program hasPrefix:@"/private/var/folders/"])) return MAST_UNSUPPORTED;
        NSString *name = info.product[0] ? [NSString stringWithUTF8String:info.product] : [[program lastPathComponent] stringByDeletingPathExtension];
        const char *none[] = {NULL};
        entry e = {.name = [name UTF8String], .program = real, .arguments = none, .key = real, .types = none, .flags = info.is_game ? 1 : 0};
        NSMutableDictionary *more = [NSMutableDictionary dictionaryWithObject:mast_which(program) forKey:@"MastWhich"];
        // Where it is found again when it is moved.
        NSData *mark = [[NSURL fileURLWithPath:program] bookmarkDataWithOptions:NSURLBookmarkCreationMinimalBookmark includingResourceValuesForKeys:nil relativeToURL:nil error:nil];
        if (mark) more[@"MastBookmark"] = mark;
        uint64_t n = mast_apps_set(place, @"own", &e, 1, NO, ^(uint64_t i) { return (NSDictionary *)more; }, ^(uint64_t i, entry *x) { mast_program_pixels(program, x); });
        free((void *)e.pixels);
        mast_watch_update();
        return n ? MAST_OK : MAST_UNSUPPORTED;
    }
}

// The apps of one container whose programs are gone, or somewhere else now.
static void sweep(NSString *place) {
    NSString *container_id = [place lastPathComponent];
    for (NSDictionary *one in mast_apps_listed(place)) {
        NSString *program = one[@"info"][@"MastProgram"], *kind = one[@"kind"];
        if (!program || [kind isEqual:@"game"] || !mast_is_gone(program)) continue;
        NSString *moved = nil;
        if ([kind isEqual:@"own"] && one[@"info"][@"MastBookmark"]) {
            NSURL *u = [NSURL URLByResolvingBookmarkData:one[@"info"][@"MastBookmark"] options:NSURLBookmarkResolutionWithoutUI | NSURLBookmarkResolutionWithoutMounting relativeToURL:nil bookmarkDataIsStale:NULL error:nil];
            NSString *at = [u path];
            if (at && access([at fileSystemRepresentation], F_OK) == 0 && ![at containsString:@"/.Trash/"] && ![at containsString:@"/.Trashes/"]) moved = at;
        }
        int lock = lock_list(place);
        NSMutableArray *after = [NSMutableArray array];
        for (NSArray *line in read_list(place)) if (!(is_app(line) && [line[1] isEqual:one[@"path"]])) [after addObject:line];
        write_list(place, after);
        if (lock >= 0) close(lock);
        BOOL there = [[NSFileManager defaultManager] fileExistsAtPath:one[@"path"]];
        if (there && ours(one[@"path"], container_id)) { [[NSFileManager defaultManager] removeItemAtPath:one[@"path"] error:nil]; log_app(@"removed", one[@"path"]); }
        // It had an app where it was, so it gets one where it is.
        mast_container *c = NULL;
        if (moved && there && mast_container_open([container_id UTF8String], &c) == MAST_OK) { mast_app_add([moved fileSystemRepresentation], c); mast_container_free(c); }
    }
}

mast_status mast_apps_update(void) {
    @autoreleasepool {
        if (!mast_apps_folder()) return MAST_UNSUPPORTED;
        mast_container **list = NULL;
        size_t count = 0;
        mast_status status = mast_container_list(&list, &count);
        if (status != MAST_OK) return status;
        for (size_t i = 0; i < count; i++) @autoreleasepool {
            NSString *place = [NSString stringWithUTF8String:mast_container_path(list[i])];
            sweep(place);
            mast_launchers_update(place);
        }
        mast_container_list_free(list, count);
        mast_watch_update();
        return MAST_OK;
    }
}
