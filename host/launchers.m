// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// host/launchers.m: apps for the games that launchers have installed in a container, see bundles.m. A game's app starts the launcher with
// the words that the launcher's own shortcuts have for it, so the game starts as on Windows, signed in and with its overlay.
//
// - Steam: `steamapps` of each library in libraryfolders.vdf has a file appmanifest_ID.acf for each game, in Valve's KeyValues text. The
//   game is started by `Steam.exe -silent -applaunch ID`, see Valve's page "Command Line Options".
// - Epic Games: ProgramData\Epic\EpicGamesLauncher\Data\Manifests has a JSON file for each. The game is started by a link that its
//   launcher's own shortcuts have.
//
// The other launchers leave shortcuts or entries for uninstalling, which bundles.rt reads.
//
// launchd watches the folders of the libraries and of programs that were opened where they lie, and runs `mast apps` when something in one
// changes: so an app comes as its game is installed and goes as its program is deleted, and nothing runs in between.

#import "host/bundles.h"
#import <AppKit/AppKit.h>
#include <dlfcn.h>
#include <fcntl.h>
#include <spawn.h>
#include <sys/mount.h>
#include <sys/param.h>
#include <sys/stat.h>
#include <unistd.h>
#include "include/mast.h"

// Valve's KeyValues: names and values between quotes, and { } around what belongs to a name. Names in small letters.
static NSMutableDictionary *read_values(NSScanner *s, int depth) {
    NSMutableDictionary *d = [NSMutableDictionary dictionary];
    NSString *name = nil;
    NSCharacterSet *space = [NSCharacterSet whitespaceAndNewlineCharacterSet];
    NSString *text = [s string];
    NSUInteger i = [s scanLocation], n = [text length];
    while (i < n) {
        unichar c = [text characterAtIndex:i];
        if ([space characterIsMember:c]) { i++; continue; }
        if (c == '/' && i + 1 < n && [text characterAtIndex:i + 1] == '/') { while (i < n && [text characterAtIndex:i] != '\n') i++; continue; }
        if (c == '}') { i++; break; }
        if (c == '{') {
            if (depth > 16) break;
            [s setScanLocation:i + 1];
            NSMutableDictionary *in = read_values(s, depth + 1);
            i = [s scanLocation];
            if (name) d[name] = in;
            name = nil;
            continue;
        }
        NSMutableString *word = [NSMutableString string];
        if (c == '"') {
            for (i++; i < n && [text characterAtIndex:i] != '"'; i++) {
                c = [text characterAtIndex:i];
                if (c == '\\' && i + 1 < n) c = [text characterAtIndex:++i];
                [word appendFormat:@"%C", c];
            }
            i++;
        } else for (; i < n && ![space characterIsMember:[text characterAtIndex:i]] && [text characterAtIndex:i] != '{' && [text characterAtIndex:i] != '}'; i++) [word appendFormat:@"%C", [text characterAtIndex:i]];
        if (!name) name = [word lowercaseString]; else { d[name] = word; name = nil; }
    }
    [s setScanLocation:MIN(i, n)];
    return d;
}
static NSDictionary *values_in(NSString *path) {
    NSData *d = [NSData dataWithContentsOfFile:path];
    if (!d.length || d.length > 4 << 20) return nil;
    NSString *text = [[[NSString alloc] initWithData:d encoding:NSUTF8StringEncoding] autorelease] ?: [[[NSString alloc] initWithData:d encoding:NSISOLatin1StringEncoding] autorelease];
    NSScanner *s = [NSScanner scannerWithString:text];
    [s setCharactersToBeSkipped:nil];
    return read_values(s, 0);
}

// Where a path that the container's programs see is on the Mac: on C:, or on a letter that a folder was given, see grants.rt.
static NSString *mac_path(NSString *place, NSString *seen) {
    if (![seen isKindOfClass:[NSString class]] || seen.length < 2 || [seen characterAtIndex:1] != ':') return nil;
    NSString *rest = [[seen substringFromIndex:2] stringByReplacingOccurrencesOfString:@"\\" withString:@"/"], *letter = [[seen substringToIndex:1] uppercaseString], *root = nil;
    if ([rest containsString:@"/../"]) return nil;
    if ([letter isEqual:@"C"]) root = place;
    NSString *grants = [NSString stringWithContentsOfFile:[place stringByAppendingPathComponent:@".mast.grants"] encoding:NSUTF8StringEncoding error:nil];
    if (!root) for (NSString *line in [grants componentsSeparatedByString:@"\n"]) {
        NSArray *parts = [line componentsSeparatedByString:@"\t"];
        if (parts.count < 2 || ![[parts[0] uppercaseString] hasPrefix:letter]) continue;
        root = parts[1];
        // With a second tab the folder is one on its drive too: G:\SteamLibrary is the folder itself.
        if (root.length || parts.count < 3) continue;
        NSString *name = [@"/" stringByAppendingString:[parts[2] lastPathComponent]];
        if (![[rest lowercaseString] hasPrefix:[name lowercaseString]] || (rest.length > name.length && [rest characterAtIndex:name.length] != '/')) return nil;
        root = parts[2];
        rest = [rest substringFromIndex:name.length];
    }
    return [root stringByAppendingPathComponent:rest];
}

static BOOL there(NSString *path) { return path && access([path fileSystemRepresentation], F_OK) == 0; }
static NSString *steam_in(NSString *place) {
    for (NSString *at in @[@"Program Files (x86)/Steam", @"Program Files/Steam", @"Steam"]) {
        NSString *folder = [place stringByAppendingPathComponent:at];
        if (there([folder stringByAppendingPathComponent:@"steam.exe"])) return folder;
    }
    return nil;
}
// The `steamapps` folders of all of Steam's libraries, also of those on disks that aren't there now.
static NSArray<NSString *> *libraries(NSString *place, NSString *steam) {
    NSMutableArray *all = [NSMutableArray arrayWithObject:[steam stringByAppendingPathComponent:@"steamapps"]];
    NSDictionary *d = values_in([all[0] stringByAppendingPathComponent:@"libraryfolders.vdf"])[@"libraryfolders"];
    if (![d isKindOfClass:[NSDictionary class]]) return all;
    for (NSString *k in [[d allKeys] sortedArrayUsingSelector:@selector(compare:)]) {
        NSString *path = [d[k] isKindOfClass:[NSDictionary class]] ? d[k][@"path"] : d[k], *at = mac_path(place, path);
        if (!at) continue;
        at = [at stringByAppendingPathComponent:@"steamapps"];
        struct stat a, b;
        BOOL same = [at caseInsensitiveCompare:all[0]] == NSOrderedSame || (stat([at fileSystemRepresentation], &a) == 0 && stat([all[0] fileSystemRepresentation], &b) == 0 && a.st_ino == b.st_ino && a.st_dev == b.st_dev);
        if (!same && ![all containsObject:at]) [all addObject:at];
    }
    return all;
}

// A game's own program, for its icon: of those in its folder the largest whose name isn't that of a helper, and rather one that has the
// folder's name, the game's, or its first letters, as cs2.exe.
static NSString *program_in(NSString *folder, NSString *name) {
    NSDirectoryEnumerator *e = [[NSFileManager defaultManager] enumeratorAtPath:folder];
    NSString *best = nil, *plain = [[[folder lastPathComponent] lowercaseString] stringByReplacingOccurrencesOfString:@" " withString:@""];
    NSMutableString *letters = [NSMutableString string], *title = [NSMutableString string];
    for (NSString *word in [[name lowercaseString] componentsSeparatedByCharactersInSet:[[NSCharacterSet alphanumericCharacterSet] invertedSet]]) if (word.length) { [letters appendString:[word substringToIndex:1]]; [title appendString:word]; }
    unsigned long long most = 0;
    int seen = 0;
    for (NSString *path in e) {
        if (++seen > 20000) break;
        if (e.level > 5) { [e skipDescendants]; continue; }
        if (![[path pathExtension] isEqualToString:@"exe"] && ![[path pathExtension] isEqualToString:@"EXE"]) continue;
        NSString *own = [[[path lastPathComponent] stringByDeletingPathExtension] lowercaseString];
        BOOL helper = NO;
        for (NSString *w in @[@"crash", @"unins", @"setup", @"install", @"redist", @"report", @"helper", @"server", @"anticheat", @"easyanti", @"battleye", @"dxweb", @"editor", @"tool", @"console"]) if ([own containsString:w]) helper = YES;
        if (helper || [path.lowercaseString containsString:@"redist"]) continue;
        unsigned long long size = [e.fileAttributes fileSize] + 1;
        NSString *bare = [own stringByReplacingOccurrencesOfString:@" " withString:@""];
        if ([bare hasPrefix:plain] || [plain hasPrefix:bare] || [bare isEqual:title] || (letters.length > 1 && [bare isEqual:letters])) size += 1ull << 32;
        if (size > most) { most = size; best = [folder stringByAppendingPathComponent:path]; }
    }
    return best;
}

static void add(NSMutableArray *games, NSString *name, NSString *program, NSArray *arguments, NSString *key, NSString *folder, NSString *picture) {
    [games addObject:@{@"name": name, @"program": program, @"arguments": arguments, @"key": key, @"folder": folder, @"picture": picture ?: @""}];
}

// Steam's redistributables and its tools, which are among the games.
static BOOL is_tool(NSString *identifier, NSString *name) {
    if ([identifier isEqual:@"228980"]) return YES;
    for (NSString *w in @[@"Steamworks", @"Steam Linux Runtime", @"Proton ", @" Dedicated Server", @" SDK"]) if ([name hasPrefix:w] || [name hasSuffix:w]) return YES;
    return NO;
}
static BOOL steam_games(NSString *place, NSMutableArray *games, NSMutableSet *away) {
    NSString *steam = steam_in(place);
    if (!steam) return NO;
    NSFileManager *files = [NSFileManager defaultManager];
    for (NSString *library in libraries(place, steam)) {
        NSArray *names = [files contentsOfDirectoryAtPath:library error:nil];
        if (!names) { [away addObject:library]; continue; }
        for (NSString *file in names) {
            if (![file hasPrefix:@"appmanifest_"] || ![file hasSuffix:@".acf"]) continue;
            NSDictionary *d = values_in([library stringByAppendingPathComponent:file])[@"appstate"];
            if (![d isKindOfClass:[NSDictionary class]]) continue;
            NSString *number = d[@"appid"], *name = d[@"name"], *folder = d[@"installdir"];
            if (![number isKindOfClass:[NSString class]] || ![name isKindOfClass:[NSString class]] || ![folder isKindOfClass:[NSString class]] || !name.length || !folder.length
                || [number longLongValue] <= 0 || [folder containsString:@"/"] || [folder containsString:@"\\"] || [folder hasPrefix:@"."] || is_tool(number, name)) continue;
            NSString *whole = [[library stringByAppendingPathComponent:@"common"] stringByAppendingPathComponent:folder];
            // The state has a bit of 4 when the game is all there. One that is updated is still installed.
            if (!there(whole)) continue;
            BOOL listed = NO;
            NSString *key = [NSString stringWithFormat:@"steam:%lld", [number longLongValue]];
            for (NSDictionary *one in mast_apps_listed(place)) if ([one[@"info"][@"MastShortcut"] isEqual:key]) listed = YES;
            if (!([d[@"stateflags"] longLongValue] & 4) && !listed) continue;
            NSString *cache = [NSString stringWithFormat:@"%@/appcache/librarycache/%lld", steam, [number longLongValue]], *picture = nil;
            for (NSString *at in @[[cache stringByAppendingPathComponent:@"library_600x900.jpg"], [cache stringByAppendingString:@"_library_600x900.jpg"]]) if (!picture && there(at)) picture = at;
            add(games, name, [steam stringByAppendingPathComponent:@"steam.exe"], @[@"-silent", @"-applaunch", [NSString stringWithFormat:@"%lld", [number longLongValue]]], key, whole, picture);
        }
    }
    return YES;
}

static NSString *const EPIC = @"ProgramData/Epic/EpicGamesLauncher/Data/Manifests";
static BOOL epic_games(NSString *place, NSMutableArray *games) {
    NSString *manifests = [place stringByAppendingPathComponent:EPIC], *program = nil;
    for (NSString *at in @[@"Win64", @"Win32"]) {
        NSString *p = [NSString stringWithFormat:@"%@/Program Files (x86)/Epic Games/Launcher/Portal/Binaries/%@/EpicGamesLauncher.exe", place, at];
        if (!program && there(p)) program = p;
    }
    if (!program || !there(manifests)) return NO;
    for (NSString *file in [[NSFileManager defaultManager] contentsOfDirectoryAtPath:manifests error:nil]) {
        if (![file hasSuffix:@".item"]) continue;
        NSData *data = [NSData dataWithContentsOfFile:[manifests stringByAppendingPathComponent:file]];
        NSDictionary *d = data ? [NSJSONSerialization JSONObjectWithData:data options:0 error:nil] : nil;
        if (![d isKindOfClass:[NSDictionary class]]) continue;
        NSMutableArray *parts = [NSMutableArray array];
        for (NSString *k in @[@"CatalogNamespace", @"CatalogItemId", @"AppName"]) if ([d[k] isKindOfClass:[NSString class]] && [d[k] length]) [parts addObject:[d[k] stringByAddingPercentEncodingWithAllowedCharacters:[NSCharacterSet alphanumericCharacterSet]]];
        NSString *name = d[@"DisplayName"], *folder = mac_path(place, d[@"InstallLocation"]);
        if (parts.count != 3 || ![name isKindOfClass:[NSString class]] || !name.length || !there(folder) || [d[@"bIsIncompleteInstall"] boolValue] || ![d[@"LaunchExecutable"] length]) continue;
        NSString *link = [NSString stringWithFormat:@"com.epicgames.launcher://apps/%@?action=launch&silent=true", [parts componentsJoinedByString:@"%3A"]];
        add(games, name, program, @[link], [@"epic:" stringByAppendingString:parts[2]], folder, nil);
    }
    return YES;
}

void mast_launchers_update(NSString *place) {
    if (!mast_apps_folder()) return;
    NSMutableArray<NSDictionary *> *games = [NSMutableArray array];
    NSMutableSet *away = [NSMutableSet set];
    BOOL any = steam_games(place, games, away);
    any = epic_games(place, games) || any;
    NSArray *before = mast_apps_listed(place);
    BOOL had = NO;
    for (NSDictionary *one in before) if ([one[@"kind"] isEqual:@"game"]) had = YES;
    if (!any && !had) return;
    // Those on a disk that isn't there now stay as they are.
    for (NSDictionary *one in before) {
        NSString *folder = one[@"info"][@"MastFolder"], *key = one[@"info"][@"MastShortcut"];
        if (![one[@"kind"] isEqual:@"game"] || !folder || !key || there(folder) || mast_is_gone(folder)) continue;
        BOOL found = NO;
        for (NSDictionary *g in games) if ([g[@"key"] isEqual:key]) found = YES;
        if (!found) add(games, one[@"info"][@"CFBundleName"], one[@"info"][@"MastProgram"], one[@"info"][@"MastArguments"], key, folder, nil);
    }
    uint64_t n = games.count;
    entry *entries = calloc(n + 1, sizeof *entries);
    const char **lists = calloc(n + 1, 4 * sizeof *lists);
    static const char *none[] = {NULL};
    for (uint64_t i = 0; i < n; i++) {
        NSArray *a = games[i][@"arguments"];
        for (NSUInteger k = 0; k < a.count && k < 3; k++) lists[4 * i + k] = [a[k] UTF8String];
        entries[i] = (entry){.name = [games[i][@"name"] UTF8String], .program = [games[i][@"program"] UTF8String], .arguments = lists + 4 * i, .flags = 1, .key = [games[i][@"key"] UTF8String], .types = none};
    }
    mast_apps_set(place, @"game", entries, n, YES, ^(uint64_t i) {
        NSString *folder = games[i][@"folder"], *which = mast_which(folder);
        // Of a folder that isn't there now the app itself knows.
        if (!which.length) for (NSDictionary *one in before) if ([one[@"info"][@"MastShortcut"] isEqual:games[i][@"key"]]) which = one[@"info"][@"MastWhich"] ?: @"";
        return (NSDictionary *)@{@"MastFolder": folder, @"MastWhich": which};
    }, ^(uint64_t i, entry *e) {
        NSString *program = program_in(games[i][@"folder"], games[i][@"name"]), *picture = games[i][@"picture"];
        if (program) mast_program_pixels(program, e);
        // The launcher's picture, if the program's own is a small one.
        if (e->width < 64 && picture.length) {
            entry other = *e;
            NSData *d = [NSData dataWithContentsOfFile:picture];
            if (d && mast_pixels(d, &other, YES)) { free((void *)e->pixels); *e = other; }
        }
    });
    for (uint64_t i = 0; i < n; i++) free((void *)entries[i].pixels);
    free(entries);
    free(lists);
}

NSArray<NSString *> *mast_launchers_folders(NSString *place) {
    NSMutableArray *all = [NSMutableArray array];
    NSString *steam = steam_in(place), *epic = [place stringByAppendingPathComponent:EPIC];
    if (steam) [all addObjectsFromArray:libraries(place, steam)];
    if (there(epic)) [all addObject:epic];
    return all;
}

// `mast apps`: each app with its program, or with the game that it starts.
uint64_t mast_apps_tell(void) {
    @autoreleasepool {
        mast_container **list = NULL;
        size_t count = 0;
        if (mast_container_list(&list, &count) != MAST_OK) return 0;
        for (size_t i = 0; i < count; i++) for (NSDictionary *one in mast_apps_listed([NSString stringWithUTF8String:mast_container_path(list[i])])) {
            NSDictionary *info = one[@"info"];
            printf("%s\t%s\t%s\n", [one[@"kind"] UTF8String], [one[@"path"] UTF8String], [(([one[@"kind"] isEqual:@"game"] ? info[@"MastShortcut"] : info[@"MastProgram"]) ?: @"taken away") UTF8String]);
        }
        fflush(stdout);
        mast_container_list_free(list, count);
        return 0;
    }
}

// launchd's job: a file in ~/Library/LaunchAgents, or in MAST_AGENTS, where no job is started.
static NSString *const JOB = @"framework.mast.apps";
extern char **environ;
static void run(const char *const *argv) {
    posix_spawnattr_t a;
    posix_spawnattr_init(&a);
    // In a session of its own: launchd ends the job's own processes when it takes the old job away.
    posix_spawnattr_setflags(&a, POSIX_SPAWN_SETSID | POSIX_SPAWN_CLOEXEC_DEFAULT);
    posix_spawn_file_actions_t f;
    posix_spawn_file_actions_init(&f);
    for (int i = 0; i < 3; i++) posix_spawn_file_actions_addopen(&f, i, "/dev/null", i ? O_WRONLY : O_RDONLY, 0);
    pid_t pid;
    posix_spawn(&pid, argv[0], &f, &a, (char *const *)argv, environ);
    posix_spawn_file_actions_destroy(&f);
    posix_spawnattr_destroy(&a);
}
void mast_watch_update(void) {
    const char *test = getenv("MAST_AGENTS");
    if (!test && (getenv("MAST_CONTAINERS") || getenv("MAST_BUNDLES"))) return;
    NSString *agents = test ? [NSString stringWithUTF8String:test] : [NSHomeDirectory() stringByAppendingPathComponent:@"Library/LaunchAgents"];
    NSString *file = [agents stringByAppendingPathComponent:[JOB stringByAppendingPathExtension:@"plist"]];
    Dl_info self;
    if (!dladdr((void *)mast_watch_update, &self) || !self.dli_fname) return;
    NSString *framework = [[[NSString stringWithUTF8String:self.dli_fname] stringByDeletingLastPathComponent] stringByDeletingLastPathComponent];
    // A Mast that runs from its disk image, or from the copy that macOS makes of what was downloaded, is gone soon.
    struct statfs disk;
    if (!test && ([framework containsString:@"/AppTranslocation/"] || (statfs([framework fileSystemRepresentation], &disk) == 0 && disk.f_flags & MNT_RDONLY))) return;

    // Mast.app, which has the framework in its Contents/Frameworks, or beside it in a build. macOS asks who may read a disk or the
    // Downloads folder for each program, and that one is the program the user knows. Without it the command does.
    NSArray *command = @[[framework stringByAppendingPathComponent:@"Helpers/mast"], @"apps", @"update"];
    NSString *outer = framework;
    while (outer.length > 1 && ![[outer pathExtension] isEqual:@"framework"]) outer = [outer stringByDeletingLastPathComponent];
    outer = [outer stringByDeletingLastPathComponent];
    for (NSString *at in @[[[outer stringByDeletingLastPathComponent] stringByAppendingPathComponent:@"MacOS/Mast"], [outer stringByAppendingPathComponent:@"Mast.app/Contents/MacOS/Mast"]])
        if (access([at fileSystemRepresentation], X_OK) == 0) { command = @[at, @"--update-apps"]; break; }

    mast_container **list = NULL;
    size_t count = 0;
    if (mast_container_list(&list, &count) != MAST_OK) return;
    NSMutableSet *folders = [NSMutableSet set];
    for (size_t i = 0; i < count; i++) {
        NSString *place = [NSString stringWithUTF8String:mast_container_path(list[i])];
        [folders addObjectsFromArray:mast_launchers_folders(place)];
        for (NSDictionary *one in mast_apps_listed(place)) if ([one[@"kind"] isEqual:@"own"] && one[@"info"][@"MastProgram"]) [folders addObject:[one[@"info"][@"MastProgram"] stringByDeletingLastPathComponent]];
    }
    mast_container_list_free(list, count);
    BOOL had = there(file);
    if (!folders.count && !had) return;
    NSDictionary *job = @{
        @"Label": JOB,
        @"ProgramArguments": command,
        @"AssociatedBundleIdentifiers": @[@"framework.mast.desk", @"framework.mast.app"],
        @"WatchPaths": [[folders allObjects] sortedArrayUsingSelector:@selector(compare:)],
        @"ThrottleInterval": @5,
        @"ProcessType": @"Background",
        @"LowPriorityIO": @YES,
        @"AbandonProcessGroup": @YES,
    };
    if (folders.count && [[NSDictionary dictionaryWithContentsOfFile:file] isEqual:job]) return;
    if (folders.count) {
        [[NSFileManager defaultManager] createDirectoryAtPath:agents withIntermediateDirectories:YES attributes:nil error:nil];
        if (![job writeToFile:file atomically:YES]) return;
    } else unlink([file fileSystemRepresentation]);
    if (test) return;
    // The old job goes first, which may be the one that this runs in, so a shell of its own sees to it.
    const char *argv[] = {"/bin/sh", "-c", "sleep 1; /bin/launchctl bootout \"$1/$2\"; [ ! -f \"$3\" ] || /bin/launchctl bootstrap \"$1\" \"$3\"", "sh",
        [[NSString stringWithFormat:@"gui/%u", getuid()] UTF8String], [JOB UTF8String], [file fileSystemRepresentation], NULL};
    run(argv);
}
