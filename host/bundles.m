// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// host/bundles.m: the Mac's launchers for a container's programs, see runtime/src/bundles.rt. As a launch ends,
// the runtime gives the shortcuts' programs, and this makes an app for each in ~/Applications/Mast, or in
// MAST_BUNDLES, and takes away the ones it made before whose shortcuts are gone. A container's apps are listed
// in its file .mast.bundles. Containers of MAST_CONTAINERS get apps only with MAST_BUNDLES, so tests never touch
// the user's Applications folder.
//
// An app is a copy of Helpers/mast-stub with an Info.plist that names the program, its arguments, its container
// and the framework, and the program's icon as icon.icns. The copy is signed again, ad hoc, as the app it is in:
// a signature that seals the bundle's Info.plist and resources, and an identity of the app's own for the Mac's
// privacy settings. The framework it loads keeps its own signature.

#import <Foundation/Foundation.h>
#import <CoreServices/CoreServices.h>
#import <ImageIO/ImageIO.h>
#import <UniformTypeIdentifiers/UniformTypeIdentifiers.h>
#include <dlfcn.h>
#import <AppKit/AppKit.h>
#include <spawn.h>
#include <sys/stat.h>
#include <sys/wait.h>

// One of the runtime's entries, see bundles.rt.
typedef struct {
    const char *name, *program;
    const char *const *arguments;
    const uint8_t *pixels;
    uint64_t width, height, flags;
    const char *key;
    const char *const *types;
} entry;

static NSString *folder_for_apps(void) {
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
        @"LSMinimumSystemVersion": @"27.0",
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

// Makes the app, or leaves one that is already right. Its path, or nil.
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

static NSString *make(const entry *e, NSString *folder, NSString *container_id, NSString *framework, NSArray *listed) {
    NSFileManager *files = [NSFileManager defaultManager];
    NSString *name = clean_name(e->name);
    NSString *app = [folder stringByAppendingPathComponent:[name stringByAppendingPathExtension:@"app"]];
    // A name that another container's app has gets the container's id after it.
    if ([files fileExistsAtPath:app] && !ours(app, container_id) && ![listed containsObject:app])
        app = [folder stringByAppendingPathComponent:[NSString stringWithFormat:@"%@ (%@).app", name, [container_id substringToIndex:MIN(6, container_id.length)]]];
    NSString *contents = [app stringByAppendingPathComponent:@"Contents"];
    NSString *icon = [contents stringByAppendingPathComponent:@"Resources/icon.icns"];
    NSString *plist = [contents stringByAppendingPathComponent:@"Info.plist"];
    NSString *stub = [contents stringByAppendingPathComponent:@"MacOS/mast-stub"];
    BOOL has_icon = e->pixels && e->width;
    NSString *source = [framework stringByAppendingPathComponent:@"Helpers/mast-stub"];
    NSMutableDictionary *info = [[info_for(e, name, container_id, framework, has_icon) mutableCopy] autorelease];
    info[@"MastStub"] = stub_version(source);
    NSDictionary *was = [NSDictionary dictionaryWithContentsOfFile:plist];
    if ([was isEqual:info] && [files fileExistsAtPath:stub] && (!has_icon || [files fileExistsAtPath:icon])) return app;
    [files removeItemAtPath:app error:nil];
    if (![files createDirectoryAtPath:[contents stringByAppendingPathComponent:@"MacOS"] withIntermediateDirectories:YES attributes:nil error:nil]) return nil;
    [files createDirectoryAtPath:[contents stringByAppendingPathComponent:@"Resources"] withIntermediateDirectories:YES attributes:nil error:nil];
    if (![files copyItemAtPath:source toPath:stub error:nil]) { [files removeItemAtPath:app error:nil]; return nil; }
    if (has_icon && !write_icon(e, icon)) {
        info = [[info_for(e, name, container_id, framework, NO) mutableCopy] autorelease];
        info[@"MastStub"] = stub_version(source);
    }
    [info writeToFile:plist atomically:YES];
    [@"APPL????" writeToFile:[contents stringByAppendingPathComponent:@"PkgInfo"] atomically:YES encoding:NSASCIIStringEncoding error:nil];
    if (!sign(app, info[@"CFBundleIdentifier"])) { [files removeItemAtPath:app error:nil]; return nil; }
    LSRegisterURL((CFURLRef)[NSURL fileURLWithPath:app], true);
    return app;
}

int64_t mast_bundles_update(const char *container, const entry *entries, uint64_t count) {
    @autoreleasepool {
        NSString *folder = folder_for_apps();
        NSString *framework = framework_folder();
        if (!folder || !framework || !container) return 0;
        NSString *place = [NSString stringWithUTF8String:container];
        NSString *container_id = [place lastPathComponent];
        NSString *manifest = [place stringByAppendingPathComponent:@".mast.bundles"];
        NSString *before = [NSString stringWithContentsOfFile:manifest encoding:NSUTF8StringEncoding error:nil];
        NSMutableArray *listed = [NSMutableArray array];
        NSMutableArray *asked = [NSMutableArray array];
        for (NSString *line in [before componentsSeparatedByString:@"\n"]) {
            if ([line hasPrefix:@"app\t"]) [listed addObject:[line substringFromIndex:4]];
            else if (line.length) [asked addObject:line];
        }
        if (!count && !listed.count) return 0;
        [[NSFileManager defaultManager] createDirectoryAtPath:folder withIntermediateDirectories:YES attributes:nil error:nil];
        NSMutableArray *now = [NSMutableArray array];
        for (uint64_t i = 0; i < count; i++) {
            NSString *app = make(&entries[i], folder, container_id, framework, listed);
            if (app && ![now containsObject:app]) [now addObject:app];
        }
        // An app whose shortcut is gone goes too, as after an uninstaller; one in the Trash stays there.
        for (NSString *app in listed) {
            if ([now containsObject:app] || ![[NSFileManager defaultManager] fileExistsAtPath:app] || !ours(app, container_id)) continue;
            [[NSFileManager defaultManager] removeItemAtPath:app error:nil];
        }
        NSMutableString *after = [NSMutableString string];
        for (NSString *app in now) [after appendFormat:@"app\t%@\n", app];
        for (NSString *line in asked) [after appendFormat:@"%@\n", line];
        [after writeToFile:manifest atomically:YES encoding:NSUTF8StringEncoding error:nil];
        const char *log = getenv("MAST_BUNDLES_LOG");
        if (log && *log) {
            FILE *f = fopen(log, "a");
            if (f) { for (NSString *app in now) fprintf(f, "app %s\n", [app fileSystemRepresentation]); fclose(f); }
        }
        return (int64_t)now.count;
    }
}
