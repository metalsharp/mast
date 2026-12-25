// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// Mast.app and mast-stub: what Finder opens Windows programs with. Neither holds runtime code: each loads
// mast.framework and starts programs with mast_launch, and quits when the last of them has ended.
//
// - Mast.app (built without MAST_APP_STUB) opens .exe files that it is given, each in its own container, and asks for
//   one if it is opened on its own. Its framework is in its Contents/Frameworks, or beside it in a build. Before a program that was
//   downloaded runs for the first time it asks, and says who signed it. A program that has started gets an app in ~/Applications/Mast.
// - mast-stub is the program of each app in ~/Applications/Mast, see host/bundles.m: its Info.plist names the
//   program (MastProgram), its arguments, its container and the framework. Documents dropped on the app become
//   grants of the container, and the program gets them as the paths it sees. The stub stays in the background,
//   so that the Dock shows the program itself; macOS's privacy prompts name the app, which started it.
//
// Both ask once, for an app of ~/Applications/Mast that is now in the Trash, whether to delete its container too.
//
// MAST_APP_LOG, for tests, names a file that gets a line for each program started, each that ended and each
// failure, and turns the alerts off; MAST_TRASH_ANSWER answers the question about the Trash, and MAST_OPEN_ANSWER the one about a
// downloaded program.

#import <AppKit/AppKit.h>
#import <UniformTypeIdentifiers/UniformTypeIdentifiers.h>
#include <dlfcn.h>
#include <sys/sysctl.h>
#include <sys/xattr.h>
#include <mast.h>

static struct {
    mast_status (*launch)(const char *, const char *const[], const mast_options *, mast_process **);
    mast_status (*wait_async)(mast_process *, dispatch_queue_t, void (^)(int));
    void (*release)(mast_process *);
    const char *(*strerror)(mast_status);
    mast_status (*container_open)(const char *, mast_container **);
    mast_status (*container_delete)(mast_container *);
    void (*container_free)(mast_container *);
    mast_status (*container_grant)(mast_container *, const char *, mast_access, char *, size_t);
    const char *(*container_path)(mast_container *);
    mast_status (*container_for)(const char *, mast_container **);
    int (*signer)(const char *, char *, size_t);
    mast_status (*app_add)(const char *, mast_container *);
    int (*is_addon)(const char *);
    mast_status (*apps_update)(void);
} mast;

static void note(const char *what, const char *path, int code) {
    const char *log = getenv("MAST_APP_LOG");
    if (!log || !*log) return;
    FILE *f = fopen(log, "a");
    if (!f) return;
    fprintf(f, "%s %d %s\n", what, code, path);
    fclose(f);
}
static BOOL quiet(void) { return getenv("MAST_APP_LOG") != NULL; }

// Loads the framework from where it is: the stub's Info.plist says; Mast.app has it inside or beside it.
static BOOL load_framework(void) {
    NSBundle *me = [NSBundle mainBundle];
    NSMutableArray *places = [NSMutableArray array];
    NSString *named = [me objectForInfoDictionaryKey:@"MastFramework"];
    if (named) [places addObject:[named stringByAppendingPathComponent:@"mast"]];
    [places addObject:[[me privateFrameworksPath] stringByAppendingPathComponent:@"mast.framework/mast"]];
    [places addObject:[[[me bundlePath] stringByDeletingLastPathComponent] stringByAppendingPathComponent:@"mast.framework/mast"]];
    [places addObject:@"/Library/Frameworks/mast.framework/mast"];
    void *h = NULL;
    for (NSString *p in places) if ((h = dlopen([p fileSystemRepresentation], RTLD_NOW | RTLD_LOCAL))) break;
    if (!h) return NO;
    mast.launch = dlsym(h, "mast_launch");
    mast.wait_async = dlsym(h, "mast_wait_async");
    mast.release = dlsym(h, "mast_release");
    mast.strerror = dlsym(h, "mast_strerror");
    mast.container_open = dlsym(h, "mast_container_open");
    mast.container_delete = dlsym(h, "mast_container_delete");
    mast.container_free = dlsym(h, "mast_container_free");
    mast.container_grant = dlsym(h, "mast_container_grant");
    mast.container_path = dlsym(h, "mast_container_path");
    mast.container_for = dlsym(h, "mast_container_for");
    mast.signer = dlsym(h, "mast_signer");
    mast.is_addon = dlsym(h, "mast_is_addon");
    mast.app_add = dlsym(h, "mast_app_add");
    mast.apps_update = dlsym(h, "mast_apps_update");
    return mast.launch && mast.wait_async && mast.release && mast.strerror && mast.container_open && mast.container_delete
        && mast.container_free && mast.container_grant && mast.container_path && mast.container_for && mast.signer && mast.is_addon && mast.app_add && mast.apps_update;
}

#ifdef MAST_APP_STUB
// A command's arguments as a list, which spaces are between but for those in quotes, with the link for %1.
static NSArray *arguments_of(NSString *command, NSString *link) {
    NSMutableArray *all = [NSMutableArray array];
    NSMutableString *one = [NSMutableString string];
    BOOL quoted = NO, some = NO;
    for (NSUInteger i = 0; i <= [command length]; i++) {
        unichar c = i < [command length] ? [command characterAtIndex:i] : ' ';
        if (c == '"') { quoted = !quoted; some = YES; }
        else if (c == ' ' && (!quoted || i == [command length])) {
            if (some || [one length]) {
                for (NSString *place in @[@"%1", @"%l", @"%L"]) [one replaceOccurrencesOfString:place withString:link options:0 range:NSMakeRange(0, [one length])];
                if (![one isEqualToString:@"%*"]) [all addObject:[[one copy] autorelease]];
            }
            [one setString:@""];
            some = NO;
        } else [one appendFormat:@"%C", c];
    }
    return all;
}
#endif

@interface MastAppDelegate : NSObject <NSApplicationDelegate> {
    NSUInteger running;
    BOOL opened_something;
}
@end

@implementation MastAppDelegate

- (void)complain:(NSString *)title about:(NSString *)path because:(NSString *)why {
    note("failed", [path fileSystemRepresentation], 0);
    if (quiet()) return;
    NSAlert *alert = [[NSAlert alloc] init];
    [alert setMessageText:title];
    [alert setInformativeText:[NSString stringWithFormat:@"%@\n\n%@", [path lastPathComponent], why]];
    [NSApp activateIgnoringOtherApps:YES];
    [alert runModal];
    [alert release];
}

- (void)quitIfIdle { if (running == 0) [NSApp terminate:nil]; }

#ifndef MAST_APP_STUB
// What is where add-ons for every program put theirs, but for the folder where DirectX's setup has its own parts from its start on.
- (NSSet *)addedFiles:(mast_container *)container {
    NSMutableSet *all = [NSMutableSet set];
    NSString *place = [NSString stringWithUTF8String:mast.container_path(container)];
    for (NSString *folder in @[@"Windows/System32", @"Windows/SysWOW64", @"Windows/WinSxS", @"Windows/Installer", @"Program Files", @"Program Files (x86)"]) {
        NSString *whole = [place stringByAppendingPathComponent:folder];
        for (NSString *name in [[NSFileManager defaultManager] contentsOfDirectoryAtPath:whole error:nil]) if (![name hasPrefix:@"."] && [name caseInsensitiveCompare:@"directx"]) [all addObject:[whole stringByAppendingPathComponent:name]];
    }
    return all;
}
#endif

// Starts a program with arguments, in a container if one is given.
- (void)start:(NSString *)path arguments:(NSArray *)arguments container:(mast_container *)container {
    opened_something = YES;
    const char **argv = calloc(arguments.count + 1, sizeof *argv);
    for (NSUInteger i = 0; i < arguments.count; i++) argv[i] = [arguments[i] UTF8String];
    mast_options o = {sizeof o, .container = container};
    mast_process *process = NULL;
    mast_status status = mast.launch([path fileSystemRepresentation], argv, &o, &process);
    free(argv);
    if (status != MAST_OK) {
#ifdef MAST_APP_STUB
        // Its program may have been deleted, and then this app goes too.
        if (status == MAST_NOT_FOUND) {
            [self complain:@"The program isn't there any more." about:path because:@"If it was deleted, this app goes too. If it is on a disk that isn't connected, connect it and try again."];
            mast.apps_update();
            [self quitIfIdle];
            return;
        }
#endif
        [self complain:@"The program can't be opened." about:path because:[NSString stringWithUTF8String:mast.strerror(status)]];
        [self quitIfIdle];
        return;
    }
    running++;
    note("started", [path fileSystemRepresentation], 0);
#ifndef MAST_APP_STUB
    // What it is for every program has no app. Its app is made beside it else, which the program needn't wait for.
    if (container) note("shared", [path fileSystemRepresentation], 0);
    NSSet *before = container ? [[self addedFiles:container] copy] : nil;
    mast_container *shared = NULL;
    if (container) mast.container_open("shared", &shared);
    if (!container) running++;
    NSString *program = [path copy];
    if (!container) dispatch_async(dispatch_get_global_queue(QOS_CLASS_UTILITY, 0), ^{
        mast_container *own = NULL;
        mast_status made = mast.container_for([program fileSystemRepresentation], &own);
        if (made == MAST_OK) { made = mast.app_add([program fileSystemRepresentation], own); mast.container_free(own); }
        dispatch_async(dispatch_get_main_queue(), ^{
            if (made == MAST_OK) note("app", [program fileSystemRepresentation], 0);
            [program release];
            self->running--;
            [self quitIfIdle];
        });
    });
#endif
    for (NSString *a in arguments) note("argument", [a UTF8String], 0);
    NSString *kept = [path copy];
    mast.wait_async(process, dispatch_get_main_queue(), ^(int code) {
        note("ended", [kept fileSystemRepresentation], code);
#ifndef MAST_APP_STUB
        if (shared) {
            // ERROR_SUCCESS_REBOOT_REQUIRED and ERROR_SUCCESS_REBOOT_INITIATED are successes too.
            BOOL more = (code == 0 || code == 3010 || code == 1641) && ![[self addedFiles:shared] isSubsetOfSet:before];
            mast.container_free(shared);
            if (more) [self tellInstalled:kept];
        }
        [before release];
#endif
        [kept release];
        mast.release(process);
        self->running--;
        [self quitIfIdle];
    });
}

#ifdef MAST_APP_STUB
// The app's program, with the documents given to it as grants of its container.
- (void)startWithDocuments:(NSArray<NSURL *> *)documents {
    NSDictionary *info = [[NSBundle mainBundle] infoDictionary];
    NSString *program = info[@"MastProgram"];
    mast_container *container = NULL;
    if (!program || mast.container_open([info[@"MastContainer"] UTF8String], &container) != MAST_OK) {
        opened_something = YES;
        [self complain:@"The program's files are gone." about:program ?: @"" because:@"Its container was deleted. Install the program again to use it."];
        [self quitIfIdle];
        return;
    }
    NSMutableArray *arguments = [NSMutableArray arrayWithArray:info[@"MastArguments"] ?: @[]];
    for (NSURL *u in documents) {
        // A link: with the arguments that the program registered for its scheme, instead of the shortcut's.
        NSString *command = [u isFileURL] ? nil : info[@"MastLinks"][[[u scheme] lowercaseString]];
        if (command) { [arguments setArray:arguments_of(command, [u absoluteString])]; break; }
        if (![u isFileURL]) { [arguments addObject:[u absoluteString]]; continue; }
        char seen[4096];
        if (mast.container_grant(container, [[u path] fileSystemRepresentation], MAST_ACCESS_READ_WRITE, seen, sizeof seen) == MAST_OK)
            [arguments addObject:[NSString stringWithUTF8String:seen]];
    }
    [self start:program arguments:arguments container:container];
    mast.container_free(container);
}
- (void)application:(NSApplication *)app openURLs:(NSArray<NSURL *> *)urls { [self startWithDocuments:urls]; }
- (void)chooseOrStart { if (!opened_something) [self startWithDocuments:@[]]; }

// Clicking the app while its program runs brings the program's windows forward.
- (BOOL)applicationShouldHandleReopen:(NSApplication *)app hasVisibleWindows:(BOOL)visible {
    pid_t me = getpid();
    for (NSRunningApplication *r in [[NSWorkspace sharedWorkspace] runningApplications]) {
        struct kinfo_proc k; size_t size = sizeof k;
        int name[4] = {CTL_KERN, KERN_PROC, KERN_PROC_PID, r.processIdentifier};
        if (sysctl(name, 4, &k, &size, NULL, 0) == 0 && size && k.kp_eproc.e_ppid == me)
            [r activateWithOptions:NSApplicationActivateAllWindows];
    }
    return NO;
}
#else
// Whether a downloaded program may run: asked once, before it runs for the first time. macOS asks that for its own programs only. The
// answer is kept with the file, so one that is downloaded again is asked about again.
- (BOOL)mayOpen:(NSString *)path {
    static const char *const kept = "framework.mast.opened";
    const char *file = [path fileSystemRepresentation];
    char mark[1024];
    ssize_t n = getxattr(file, "com.apple.quarantine", mark, sizeof mark - 1, 0, 0);
    if (n <= 0 || getxattr(file, kept, NULL, 0, 0, 0) >= 0) return YES;
    mark[n] = 0;
    // Flags, the time, the program that downloaded it, and an identifier.
    NSArray *parts = [[NSString stringWithUTF8String:mark] componentsSeparatedByString:@";"];
    NSString *by = parts.count > 2 && [parts[2] length] ? parts[2] : nil;
    char name[256];
    int is = mast.signer(file, name, sizeof name);
    note(is == 1 ? "signer" : is ? "badsigner" : "unsigned", is == 1 ? name : file, 0);
    BOOL yes = NO;
    const char *given = getenv("MAST_OPEN_ANSWER");
    if (given) yes = !strcmp(given, "open");
    else if (quiet()) yes = YES;
    else {
        NSAlert *alert = [[NSAlert alloc] init];
        [alert setMessageText:[NSString stringWithFormat:@"Open “%@”?", [path lastPathComponent]]];
        NSString *who = is == 1 ? [NSString stringWithFormat:@"It is signed by %s.", name]
            : is ? @"Its signature isn't valid: it was changed after it was signed, or its signer can't be verified. Open it only if you trust where it comes from."
            : @"It isn't signed, so nobody can say who made it. Open it only if you trust where it comes from.";
        [alert setInformativeText:[NSString stringWithFormat:@"%@\n\n%@ Windows programs can use your files in the folders that they are given.", by ? [NSString stringWithFormat:@"%@ downloaded this Windows program from the internet.", by] : @"This Windows program was downloaded from the internet.", who]];
        if (is < 0) [alert setAlertStyle:NSAlertStyleCritical];
        [alert addButtonWithTitle:@"Open"];
        [[alert addButtonWithTitle:@"Cancel"] setKeyEquivalent:@"\e"];
        [NSApp activateIgnoringOtherApps:YES];
        yes = [alert runModal] == NSAlertFirstButtonReturn;
        [alert release];
    }
    if (yes) setxattr(file, kept, "1", 1, 0, 0);
    else note("refused", file, 0);
    return yes;
}
- (void)tellInstalled:(NSString *)path {
    note("installed", [path fileSystemRepresentation], 0);
    if (quiet()) return;
    NSAlert *alert = [[NSAlert alloc] init];
    [alert setMessageText:@"Installed for all your Windows programs"];
    [alert setInformativeText:[NSString stringWithFormat:@"Every program finds what “%@” installed, from the next time it starts.", [path lastPathComponent]]];
    [NSApp activateIgnoringOtherApps:YES];
    [alert runModal];
    [alert release];
}
// Whether an installer whose signature can't be checked may change what every program uses. -1 is not to open it at all.
- (int)mayShare:(NSString *)path {
    const char *given = getenv("MAST_SHARE_ANSWER");
    if (given) return !strcmp(given, "all") ? 1 : !strcmp(given, "itself") ? 0 : -1;
    if (quiet()) return 0;
    NSAlert *alert = [[NSAlert alloc] init];
    [alert setMessageText:[NSString stringWithFormat:@"Install “%@” for all your Windows programs?", [path lastPathComponent]]];
    [alert setInformativeText:@"It says that it is an add-on that many programs share, but Mast can't verify who made it, as happens with old installers. What it installs would be loaded by every Windows program. Choose this only if you trust where it comes from.\n\nInstalled only for itself, it helps no other program."];
    [alert addButtonWithTitle:@"Only for Itself"];
    [alert addButtonWithTitle:@"For All Programs"];
    [[alert addButtonWithTitle:@"Cancel"] setKeyEquivalent:@"\e"];
    [NSApp activateIgnoringOtherApps:YES];
    NSModalResponse r = [alert runModal];
    [alert release];
    return r == NSAlertSecondButtonReturn ? 1 : r == NSAlertFirstButtonReturn ? 0 : -1;
}
- (void)open:(NSString *)path {
    opened_something = YES;
    if (![self mayOpen:path]) { [self quitIfIdle]; return; }
    int addon = mast.is_addon([path fileSystemRepresentation]);
    if (addon == 2) addon = [self mayShare:path];
    if (addon < 0) { [self quitIfIdle]; return; }
    mast_container *shared = NULL;
    if (addon == 1 && mast.container_open("shared", &shared) != MAST_OK) shared = NULL;
    [self start:path arguments:@[] container:shared];
    if (shared) mast.container_free(shared);
}
- (void)application:(NSApplication *)app openURLs:(NSArray<NSURL *> *)urls {
    for (NSURL *u in urls) if ([u isFileURL]) [self open:[u path]];
}
- (void)choose {
    [NSApp activateIgnoringOtherApps:YES];
    NSOpenPanel *panel = [NSOpenPanel openPanel];
    [panel setMessage:@"Choose a Windows program to open."];
    [panel setAllowedContentTypes:@[[UTType typeWithIdentifier:@"com.microsoft.windows-executable"]]];
    if ([panel runModal] == NSModalResponseOK) { for (NSURL *u in [panel URLs]) [self open:[u path]]; }
    else [self quitIfIdle];
}
- (void)chooseOrStart { if (!opened_something) [self choose]; }
- (BOOL)applicationShouldHandleReopen:(NSApplication *)app hasVisibleWindows:(BOOL)visible { [self choose]; return NO; }
#endif

// Apps of ~/Applications/Mast in the Trash: asked once each whether their container goes too, unless another of
// the container's apps is still in place.
- (void)askAboutTrash {
    NSFileManager *files = [NSFileManager defaultManager];
    const char *trash_given = getenv("MAST_TRASH");
    NSString *trash = trash_given ? [NSString stringWithUTF8String:trash_given] : [NSHomeDirectory() stringByAppendingPathComponent:@".Trash"];
    for (NSString *name in [files contentsOfDirectoryAtPath:trash error:nil]) {
        if (![name hasSuffix:@".app"]) continue;
        NSString *app = [trash stringByAppendingPathComponent:name];
        NSDictionary *info = [NSDictionary dictionaryWithContentsOfFile:[app stringByAppendingPathComponent:@"Contents/Info.plist"]];
        NSString *id = info[@"MastContainer"];
        // A launcher's game has its files with the launcher, which has its own app.
        if (!id || !info[@"MastProgram"] || [info[@"MastKind"] isEqual:@"game"]) continue;
        mast_container *c = NULL;
        if (mast.container_open([id UTF8String], &c) != MAST_OK) continue;
        NSString *manifest = [[NSString stringWithUTF8String:mast.container_path(c)] stringByAppendingPathComponent:@".mast.bundles"];
        NSString *list = [NSString stringWithContentsOfFile:manifest encoding:NSUTF8StringEncoding error:nil] ?: @"";
        NSString *mark = [NSString stringWithFormat:@"asked\t%@", info[@"CFBundleIdentifier"]];
        if ([list containsString:mark]) { mast.container_free(c); continue; }
        BOOL others = NO;
        for (NSString *line in [list componentsSeparatedByString:@"\n"])
            if ([line hasPrefix:@"app\t"] && [files fileExistsAtPath:[line componentsSeparatedByString:@"\t"][1]]) others = YES;
        [[NSString stringWithFormat:@"%@%@\n", list, mark] writeToFile:manifest atomically:YES encoding:NSUTF8StringEncoding error:nil];
        if (others) { note("kept", [id UTF8String], 1); mast.container_free(c); continue; }
        NSInteger answer = NSAlertSecondButtonReturn;
        const char *given = getenv("MAST_TRASH_ANSWER");
        if (given) answer = !strcmp(given, "delete") ? NSAlertFirstButtonReturn : NSAlertSecondButtonReturn;
        else {
            NSAlert *alert = [[NSAlert alloc] init];
            [alert setMessageText:[NSString stringWithFormat:@"Delete the files of “%@” too?", info[@"CFBundleName"]]];
            [alert setInformativeText:@"Its app is in the Trash. Its Windows files and settings, and documents saved inside them, are still on this Mac. Deleting them can't be undone."];
            [alert addButtonWithTitle:@"Delete"];
            [alert addButtonWithTitle:@"Keep"];
            [NSApp activateIgnoringOtherApps:YES];
            answer = [alert runModal];
            [alert release];
        }
        if (answer == NSAlertFirstButtonReturn) note(mast.container_delete(c) == MAST_OK ? "deleted" : "kept", [id UTF8String], 0);
        else note("kept", [id UTF8String], 0);
        mast.container_free(c);
    }
}

// Before macOS hands over the documents that the app was opened with, which comes ahead of applicationDidFinishLaunching.
- (void)applicationWillFinishLaunching:(NSNotification *)n {
    if (load_framework()) return;
    [self complain:@"Mast isn't installed." about:[[NSBundle mainBundle] bundlePath] because:@"mast.framework can't be found."];
    exit(1);
}
- (void)applicationDidFinishLaunching:(NSNotification *)n {
    [self askAboutTrash];
    // Documents given at the launch arrive before this goes on; with none, the program starts, or Mast asks for one.
    const char *given = getenv("MAST_APP_OPEN");
#ifdef MAST_APP_STUB
    if (given && *given) {
        NSString *what = [NSString stringWithUTF8String:given];
        [self startWithDocuments:@[[what hasPrefix:@"/"] ? [NSURL fileURLWithPath:what] : [NSURL URLWithString:what]]];
        return;
    }
#else
    if (given && *given) { [self open:[NSString stringWithUTF8String:given]]; return; }
#endif
    dispatch_async(dispatch_get_main_queue(), ^{ [self chooseOrStart]; });
}

- (BOOL)applicationShouldTerminateAfterLastWindowClosed:(NSApplication *)app { return NO; }

@end

int main(int count, char **arguments) {
    @autoreleasepool {
#ifndef MAST_APP_STUB
        // From launchd, see mast_watch_update: without a window or an icon in the Dock. It is this app that does it, not the command, so
        // what the user allowed Mast to read holds for it too.
        if (count == 2 && !strcmp(arguments[1], "--update-apps")) return load_framework() ? (int)mast.apps_update() : 1;
#endif
        NSApplication *app = [NSApplication sharedApplication];
        MastAppDelegate *delegate = [[MastAppDelegate alloc] init];
        [app setDelegate:delegate];
        [app setActivationPolicy:NSApplicationActivationPolicyAccessory];
        [app run];
    }
    return 0;
}
