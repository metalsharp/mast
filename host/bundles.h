// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// host/bundles.h: what makes the Mac's apps for Windows programs, see bundles.m, and who finds the games of launchers, see launchers.m.

#import <Foundation/Foundation.h>

// One of the runtime's entries, see runtime/src/bundles.rt.
typedef struct {
    const char *name, *program;
    const char *const *arguments;
    const uint8_t *pixels;
    uint64_t width, height, flags;
    const char *key;
    const char *const *types;
} entry;

// ~/Applications/Mast, or MAST_BUNDLES, or nil where no apps are made.
NSString *mast_apps_folder(void);
// Makes the apps of one kind in the container at `place`, and gives how many there are. With `all`, those of this kind that aren't
// among the entries go. `more_of` gives what goes into the app's Info.plist, where MastWhich is the program's own mark, see `mast_which`,
// and `icon_of` gives an entry its pixels, if its app has to be made. Either may be nil.
uint64_t mast_apps_set(NSString *place, NSString *kind, entry *entries, uint64_t count, BOOL all, NSDictionary *(^more_of)(uint64_t), void (^icon_of)(uint64_t, entry *));
// The apps in the container's list: their path, their kind, and their Info.plist as info.
NSArray<NSDictionary *> *mast_apps_listed(NSString *place);
NSString *mast_which(NSString *path);
BOOL mast_is_gone(NSString *path);
BOOL mast_pixels(NSData *data, entry *e, BOOL square);
void mast_program_pixels(NSString *program, entry *e);

// Apps for the games that a launcher in the container has installed.
void mast_launchers_update(NSString *place);
// The folders whose changes matter to the container's apps.
NSArray<NSString *> *mast_launchers_folders(NSString *place);
// Has launchd run `mast apps` when one of those folders changes.
void mast_watch_update(void);
