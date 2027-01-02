// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// host/addons.m: what a program needs of the add-ons that Microsoft and others give out apart from Windows, and how it gets them. A game
// that comes from no launcher often has their installers in a folder beside it, such as `_Redist`, and starts only once they ran.
//
// - `mast_lacks` says which DLLs a program needs and hasn't got, which package has each, and which installer beside the game brings that.
// - `mast_lack_install` runs such an installer, one at a time in a container. Whether it did its work is told by the DLL, not by its exit
//   code: newer packages of Visual C++ say that they failed if a still newer one is there.
// - `mast_lack_fetch` downloads one from Microsoft where none is beside the game. It is used only if it is the package that it should be, with
//   Microsoft's good signature, so it is no matter of trust which way it came.
//
// One whose maker's signature is good works in the container of add-ons for every program, and shows no window if its maker documents how.
// Any other works in the program's own container, and always shows its windows. Nothing is run here without somebody having asked for it:
// whoever presses Play in Mast's app has, for the packages with their maker's good signature that the program can't start without.
//
// A container's file .mast.addons remembers, with tabs between: `began` and `ended`, the installer's digest, its exit code and its name;
// and `asked`, which program it was, and what the person said.

#import <Foundation/Foundation.h>
#include <CommonCrypto/CommonDigest.h>
#include <dirent.h>
#include <fcntl.h>
#include <sys/file.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <unistd.h>
#include "include/mast.h"

// From runtime/src/check.rt: the DLLs that are nowhere, see `lacking`.
extern mast_status mast_lacking(const char *path, const char *place, const char *more, char **to);
// From host/confine.c: how much of a program's path is its game's folder, and the folder over one, which is 0 where many programs lie.
extern size_t mast_game_folder(const char *program);
extern uint64_t mast_folder_find(const char *program, uint64_t *to, uint64_t size); // host/folders.c
extern size_t mast_folder_above(const char *path, size_t size);

// The packages.
enum { NOTHING, VC2005, VC2008, VC2010, VC2012, VC2013, VC14, DIRECTX, OPENAL, PHYSX };
static NSString *const names[] = {nil, @"Microsoft Visual C++ 2005", @"Microsoft Visual C++ 2008", @"Microsoft Visual C++ 2010", @"Microsoft Visual C++ 2012",
    @"Microsoft Visual C++ 2013", @"Microsoft Visual C++ 2015-2022", @"Microsoft DirectX End-User Runtime", @"OpenAL", @"NVIDIA PhysX System Software"};
static const char *machine_name(uint32_t machine) { return machine == 0x14C ? "x86" : machine == 0xAA64 ? "arm64" : "x64"; }

// The package that has a DLL, whose name is in small letters. Those of Visual C++ by "Determining which DLLs to redistribute" and
// "Visual C++ compiler and runtime versions" on learn.microsoft.com; those that end in `d` are for developers, and no package has them.
static int package_of(const char *dll) {
    static const char *const visual[] = {"msvcp", "msvcr", "vcruntime", "concrt", "vccorlib", "vcomp", "vcamp", "mfcm", "mfc", "atl"};
    for (size_t i = 0; i < sizeof visual / sizeof *visual; i++) {
        size_t n = strlen(visual[i]);
        if (strncmp(dll, visual[i], n) || dll[n] < '0' || dll[n] > '9') continue;
        char *rest;
        long version = strtol(dll + n, &rest, 10);
        size_t left = strcspn(rest, ".");
        if (left && rest[left - 1] == 'd' && (left == 1 || rest[left - 2] == 'u' || (rest[left - 2] >= '0' && rest[left - 2] <= '9'))) return NOTHING;
        return version == 80 ? VC2005 : version == 90 ? VC2008 : version == 100 ? VC2010 : version == 110 ? VC2012 : version == 120 ? VC2013 : version == 140 ? VC14 : NOTHING;
    }
    static const char *const direct[] = {"d3dx9_", "d3dx10", "d3dx11_", "d3dcompiler_3", "d3dcompiler_40", "d3dcompiler_41", "d3dcompiler_42", "d3dcompiler_43", "d3dcsx_", "xinput1_1.", "xinput1_2.", "xinput1_3.", "xaudio2_", "x3daudio1_", "xactengine", "xapofx1_"};
    for (size_t i = 0; i < sizeof direct / sizeof *direct; i++) if (!strncmp(dll, direct[i], strlen(direct[i]))) return DIRECTX;
    if (!strcmp(dll, "openal32.dll")) return OPENAL;
    if (!strncmp(dll, "physxloader", 11)) return PHYSX;
    return NOTHING;
}
enum { MOST = 256 << 20 };        // more than any of the downloads has
static BOOL has_kinds(int package) { return package >= VC2005 && package <= VC14; }

// Microsoft's own file for a package, or nil. Visual C++'s are of "Microsoft Visual C++ Redistributable latest supported downloads" on
// learn.microsoft.com, but for the one of 2005, which that page sends to details.aspx?id=26347 of microsoft.com/download. DirectX's web
// setup is id=35 there: it downloads what the Mac hasn't got, for programs of both widths.
static NSString *download_of(int package, uint32_t machine) {
    static const struct { int package; const char *x86, *x64, *arm64; } files[] = {
        {VC2005, "https://download.microsoft.com/download/8/b/4/8b42259f-5d70-43f4-ac2e-4b208fd8d66a/vcredist_x86.EXE", "https://download.microsoft.com/download/8/b/4/8b42259f-5d70-43f4-ac2e-4b208fd8d66a/vcredist_x64.EXE", NULL},
        {VC2008, "https://download.microsoft.com/download/5/D/8/5D8C65CB-C849-4025-8E95-C3966CAFD8AE/vcredist_x86.exe", "https://download.microsoft.com/download/5/D/8/5D8C65CB-C849-4025-8E95-C3966CAFD8AE/vcredist_x64.exe", NULL},
        {VC2010, "https://download.microsoft.com/download/1/6/5/165255E7-1014-4D0A-B094-B6A430A6BFFC/vcredist_x86.exe", "https://download.microsoft.com/download/1/6/5/165255E7-1014-4D0A-B094-B6A430A6BFFC/vcredist_x64.exe", NULL},
        {VC2012, "https://download.microsoft.com/download/1/6/B/16B06F60-3B20-4FF2-B699-5E9B7962F9AE/VSU_4/vcredist_x86.exe", "https://download.microsoft.com/download/1/6/B/16B06F60-3B20-4FF2-B699-5E9B7962F9AE/VSU_4/vcredist_x64.exe", NULL},
        {VC2013, "https://aka.ms/highdpimfc2013x86enu", "https://aka.ms/highdpimfc2013x64enu", NULL},
        {VC14, "https://aka.ms/vc14/vc_redist.x86.exe", "https://aka.ms/vc14/vc_redist.x64.exe", "https://aka.ms/vc14/vc_redist.arm64.exe"},
        {DIRECTX, "https://download.microsoft.com/download/1/7/1/1718ccc4-6315-4d8e-9543-8e28a4e18c4c/dxwebsetup.exe", "https://download.microsoft.com/download/1/7/1/1718ccc4-6315-4d8e-9543-8e28a4e18c4c/dxwebsetup.exe", NULL}};
    for (size_t i = 0; i < sizeof files / sizeof *files; i++) if (files[i].package == package) {
        const char *file = machine == 0x14C ? files[i].x86 : machine == 0xAA64 ? files[i].arm64 : files[i].x64;
        return file ? [NSString stringWithUTF8String:file] : nil;
    }
    return nil;
}

// The person's name for it. Those of Visual C++ are apart for each kind of processor.
static NSString *package_name(int package, uint32_t machine) {
    return has_kinds(package) ? [NSString stringWithFormat:@"%@ (%s)", names[package], machine_name(machine)] : names[package];
}

// Where a DLL is for a program of 64 or of 32 bits, as the loader looks: installed in the container at `place`, which may be NULL, or in
// the folder of an assembly beside the program, as Visual C++ of 2005 and 2008 may be. 1 with its path in `to`, of 1024 bytes, or 0.
int64_t mast_dll_at(const char *folder, const char *place, const char *dll, int64_t wide, char *to) {
    const char *dot = strrchr(dll, '.');
    BOOL assembly = dot && dot - dll > 2 && (!strncmp(dot - 2, "80", 2) || !strncmp(dot - 2, "90", 2));
    if (place && *place) {
        snprintf(to, 1024, "%s/Windows/%s/%s", place, wide ? "System32" : "SysWOW64", dll);
        if (!access(to, R_OK)) return 1;
    }
    if (!assembly) return 0;
    for (int i = 0; i < 2; i++) {
        char where[1024];
        if (i && !(place && *place)) break;
        if (i) snprintf(where, sizeof where, "%s/Windows/WinSxS", place); else snprintf(where, sizeof where, "%s", folder && *folder ? folder : ".");
        DIR *d = opendir(where);
        const char *starts = i ? wide ? "amd64_" : "x86_" : "Microsoft.VC";
        for (struct dirent *e; d && (e = readdir(d));) {
            if (strncasecmp(e->d_name, starts, strlen(starts))) continue;
            snprintf(to, 1024, "%s/%s/%s", where, e->d_name, dll);
            if (!access(to, R_OK)) { closedir(d); return 1; }
        }
        if (d) closedir(d);
    }
    return 0;
}

// The DLLs of packages that a program has the names of, a line for each. One that it loads by itself is in none of its lists of imports.
// A line of `effects` comes first if it names a target of Direct3D's effects, which Mast's own shader compilers don't do.
static NSString *named_in(NSString *program) {
    NSMutableOrderedSet *all = [NSMutableOrderedSet orderedSet];
    int f = open([program fileSystemRepresentation], O_RDONLY | O_CLOEXEC);
    struct stat st;
    if (f < 0) return @"";
    if (!fstat(f, &st) && st.st_size > 0 && st.st_size < 0x40000000) {
        size_t size = (size_t)st.st_size;
        const uint8_t *p = mmap(NULL, size, PROT_READ, MAP_PRIVATE, f, 0);
        if (p != MAP_FAILED) {
            // As text of one byte for each character, and of two.
            for (size_t wide = 1; wide <= 2; wide++) for (const uint8_t *at = p, *end = p + size; (at = memchr(at, '.', (size_t)(end - at)));) {
                const uint8_t *dot = at++;
                if ((size_t)(end - dot) < 5 * wide || (dot[wide] | 32) != 'd' || (dot[2 * wide] | 32) != 'l' || (dot[3 * wide] | 32) != 'l') continue;
                if (wide == 2 && (dot[1] || dot[3] || dot[5])) continue;
                char name[32];
                size_t n = 0;
                const uint8_t *from = dot;
                while (n < sizeof name - 5 && (size_t)(from - p) >= wide && (isalnum(from[-(ptrdiff_t)wide]) || from[-(ptrdiff_t)wide] == '_') && (wide == 1 || !from[-1])) { from -= wide; n++; }
                for (size_t i = 0; i < n; i++) name[i] = (char)tolower(from[i * wide]);
                memcpy(name + n, ".dll", 5);
                int package = n ? package_of(name) : NOTHING;
                // Visual C++'s own libraries have names of others in them, which they ask for only if they are there.
                if (package >= DIRECTX) [all addObject:[NSString stringWithUTF8String:name]];
            }
            BOOL compiles = NO;
            for (NSString *name in all) compiles = compiles || [name hasPrefix:@"d3dcompiler_"];
            static const char *const targets[] = {"fx_2_0", "fx_4_0", "fx_4_1", "fx_5_0"};
            for (size_t i = 0; compiles && i < 4; i++) if (memmem(p, size, targets[i], 7)) { [all insertObject:@"effects" atIndex:0]; break; }
            munmap((void *)p, size);
        }
    }
    close(f);
    return [[all array] componentsJoinedByString:@"\n"];
}

static NSString *digest_of(NSString *path) {
    NSData *data = [NSData dataWithContentsOfFile:path options:NSDataReadingMappedIfSafe error:nil];
    if (!data) return nil;
    uint8_t sum[CC_SHA256_DIGEST_LENGTH];
    CC_SHA256(data.bytes, (CC_LONG)data.length, sum);
    NSMutableString *text = [NSMutableString string];
    for (int i = 0; i < 16; i++) [text appendFormat:@"%02x", sum[i]];
    return text;
}

// An installer beside a game, or a downloaded one.
@interface MastInstaller : NSObject { @public NSString *path; int package; uint32_t machine; BOOL verified; NSString *product; }
@end
@implementation MastInstaller
- (void)dealloc { [path release]; [product release]; [super dealloc]; }
@end

// What an installer brings, by what the file says of itself: its name alone says nothing. Nil if it is none of the packages.
static MastInstaller *installer_at(NSString *path) {
    const char *file = [path fileSystemRepresentation];
    mast_image_info info = {sizeof info};
    if (mast_inspect(file, &info) != MAST_OK || info.is_library) return nil;
    NSString *product = [NSString stringWithUTF8String:info.product] ?: @"", *low = [product lowercaseString], *name = [[path lastPathComponent] lowercaseString];
    int package = NOTHING;
    uint32_t machine = 0;
    if ([low hasPrefix:@"microsoft visual c++ "]) {
        NSString *year = [[low substringFromIndex:21] stringByTrimmingCharactersInSet:[NSCharacterSet whitespaceCharacterSet]];
        static const struct { const char *year; int package; } years[] = {{"2005", VC2005}, {"2008", VC2008}, {"2010", VC2010}, {"2012", VC2012}, {"2013", VC2013},
            {"2015", VC14}, {"2017", VC14}, {"2019", VC14}, {"2022", VC14}, {"v14", VC14}};
        for (size_t i = 0; i < sizeof years / sizeof *years; i++) if ([year hasPrefix:[NSString stringWithUTF8String:years[i].year]]) package = years[i].package;
        // The oldest ones say it in the file's name alone.
        for (NSString *text in @[low, name]) if (!machine) machine = [text containsString:@"arm64"] ? 0xAA64 : [text containsString:@"x64"] ? 0x8664 : [text containsString:@"x86"] ? 0x14C : 0;
        if (!machine) return nil;
    } else if ([name isEqual:@"dxsetup.exe"] || [name isEqual:@"dxwebsetup.exe"]) package = DIRECTX;
    else if ([low hasPrefix:@"openal installer"]) package = OPENAL;
    else if (!strncmp(info.description, "NVIDIA PhysX", 12) || [name hasPrefix:@"physx"]) package = PHYSX;
    int is = package ? mast_is_addon(file) : 0;
    // The packages of 2005 say nothing of themselves, but that Microsoft signed them. The last ones are known by their digests.
    if (!package && [name hasPrefix:@"vcredist"]) {
        NSString *digest = digest_of(path);
        if ([digest isEqual:@"8648c5fc29c44b9112fe52f9a33f80e7"]) machine = 0x14C; else if ([digest isEqual:@"4487570bd86e2e1aac29db2a1d0a91eb"]) machine = 0x8664;
        char maker[256];
        if (machine && mast_signer(file, maker, sizeof maker) == 1) package = VC2005, is = 1;
    }
    if (!is) return nil;
    MastInstaller *one = [[[MastInstaller alloc] init] autorelease];
    one->path = [path copy], one->package = package, one->machine = machine, one->verified = is == 1, one->product = [product copy];
    return one;
}

// The folders beside a game that are named for installers: in the game's folder and in the two above it, but
// never where many programs lie, as in Downloads.
static NSArray<NSString *> *folders_beside(NSString *program) {
    static NSString *const folders[] = {@"_redist", @"redist", @"_commonredist", @"commonredist", @"redistributable", @"redistributables", @"_redistributables", @"support",
        @"directx", @"prerequisites", @"prereqs", @"vcredist", @"__installer", @"installers", @"runtimes", @"dependencies"};
    NSFileManager *files = [NSFileManager defaultManager];
    NSMutableArray *found = [NSMutableArray array];
    const char *path = [program fileSystemRepresentation];
    size_t added = path ? mast_folder_find(path, NULL, 0) : 0, size = added ? added + 1 : mast_game_folder(path);
    for (int up = 0; up < 3 && size; up++, size = mast_folder_above(path, size)) {
        NSString *base = [files stringWithFileSystemRepresentation:path length:size];
        for (NSString *name in [files contentsOfDirectoryAtPath:base error:nil]) {
            BOOL named = NO;
            for (size_t i = 0; i < sizeof folders / sizeof *folders; i++) named = named || ![name caseInsensitiveCompare:folders[i]];
            if (named) [found addObject:[base stringByAppendingPathComponent:name]];
        }
    }
    return found;
}
// The installers in them, and no others.
static NSArray<MastInstaller *> *installers_in(NSArray<NSString *> *places) {
    NSMutableArray *found = [NSMutableArray array];
    int looked = 0, read = 0;
    for (NSString *place in places) {
        NSDirectoryEnumerator *all = [[NSFileManager defaultManager] enumeratorAtPath:place];
        for (NSString *inside in all) {
            if (++looked > 500 || read > 60) break;
            if ([all level] >= 3) [all skipDescendants];
            if ([[inside pathExtension] caseInsensitiveCompare:@"exe"]) continue;
            read++;
            MastInstaller *one = installer_at([place stringByAppendingPathComponent:inside]);
            if (one) [found addObject:one];
        }
    }
    return found;
}
// The one to take of several: one whose signature is good, DirectX's that has all it needs with it, and the newest.
static MastInstaller *best(NSArray<MastInstaller *> *all, int package, uint32_t machine) {
    MastInstaller *it = nil;
    for (MastInstaller *one in all) {
        if (one->package != package || (one->machine && one->machine != machine)) continue;
        if (it) {
            BOOL whole = ![[one->path lastPathComponent] caseInsensitiveCompare:@"dxsetup.exe"], had = ![[it->path lastPathComponent] caseInsensitiveCompare:@"dxsetup.exe"];
            if (one->verified != it->verified) { if (!one->verified) continue; }
            else if (whole != had) { if (!whole) continue; }
            else if ([one->product compare:it->product options:NSNumericSearch] != NSOrderedDescending) continue;
        }
        it = one;
    }
    return it;
}

// The list of a container.
static NSString *list_of(const mast_container *c) { return [[NSString stringWithUTF8String:mast_container_path(c)] stringByAppendingPathComponent:@".mast.addons"]; }
static NSArray<NSArray *> *lines_of(NSString *list) {
    NSMutableArray *all = [NSMutableArray array];
    for (NSString *line in [[NSString stringWithContentsOfFile:list encoding:NSUTF8StringEncoding error:nil] componentsSeparatedByString:@"\n"]) if (line.length) [all addObject:[line componentsSeparatedByString:@"\t"]];
    return all;
}
static void add_line(NSString *list, NSString *line) {
    int f = open([list fileSystemRepresentation], O_WRONLY | O_APPEND | O_CREAT | O_CLOEXEC, 0600);
    const char *text = [[line stringByAppendingString:@"\n"] UTF8String];
    if (f >= 0) { (void)!write(f, text, strlen(text)); close(f); }
}
// How it went last: MAST_INSTALL_NEW, _BEGAN or _ENDED.
static uint32_t state_of(NSString *list, NSString *digest, int32_t *code) {
    uint32_t state = MAST_INSTALL_NEW;
    for (NSArray *line in lines_of(list)) if (line.count >= 3 && [line[1] isEqual:digest]) {
        if ([line[0] isEqual:@"began"]) state = MAST_INSTALL_BEGAN;
        if ([line[0] isEqual:@"ended"]) { state = MAST_INSTALL_ENDED; *code = (int32_t)[line[2] intValue]; }
    }
    return state;
}

// The program's file as it is now: an update may need something else.
static NSString *file_mark(NSString *program) {
    struct stat st;
    if (stat([program fileSystemRepresentation], &st)) return @"";
    return [NSString stringWithFormat:@"%@.%lld.%lld", [[program lastPathComponent] stringByReplacingOccurrencesOfString:@"\t" withString:@" "], (long long)st.st_size, (long long)st.st_mtimespec.tv_sec];
}

static char *kept(NSString *text) { return text ? strdup([text UTF8String]) : NULL; }
// A downloaded installer is in a folder of its own.
static void drop_file(const char *path) {
    char folder[PATH_MAX];
    snprintf(folder, sizeof folder, "%s", path);
    char *slash = strrchr(folder, '/');
    if (!slash) return;
    *slash = 0;
    unlink(path);
    rmdir(folder);
}
static void free_lack(mast_lack *l) {
    if (!l) return;
    if (l->fetched && l->installer) drop_file(l->installer);
    free((void *)l->dll); free((void *)l->package); free((void *)l->installer); free((void *)l->download); free(l);
}
void mast_lacks_free(mast_lack **list, size_t count) {
    if (list) for (size_t i = 0; i < count; i++) free_lack(list[i]);
    free(list);
}

mast_status mast_lacks(const char *exe_path, mast_container *container, uint32_t flags, mast_lack ***out, size_t *count) {
    if (!exe_path || !out || !count) return MAST_INVALID_ARGUMENT;
    *out = NULL, *count = 0;
    @autoreleasepool {
        char real[PATH_MAX];
        if (!realpath(exe_path, real)) return MAST_NOT_FOUND;
        NSString *program = [NSString stringWithUTF8String:real];
        mast_image_info info = {sizeof info};
        mast_status status = mast_inspect(real, &info);
        if (status != MAST_OK) return status;
        NSArray<NSString *> *places = folders_beside(program);
        if ((flags & MAST_LACKS_INSTALLABLE) && !places.count) return MAST_OK;
        char *text = NULL;
        status = mast_lacking(real, container ? mast_container_path(container) : NULL, [named_in(program) UTF8String], &text);
        if (status != MAST_OK) return status;
        NSArray *lines = [[NSString stringWithUTF8String:text] componentsSeparatedByString:@"\n"];
        free(text);
        // Each start of a game comes here. The installers' signatures take the longest, so they are read only if something is missing.
        BOOL known = NO;
        for (NSString *line in lines) known = known || package_of([([line hasPrefix:@"?"] ? [line substringFromIndex:1] : line) UTF8String]);
        NSArray<MastInstaller *> *beside = known ? installers_in(places) : @[];
        // One for each package, and one for each DLL that no package has. What it needs at its start comes first in the text.
        NSMutableDictionary<NSNumber *, NSValue *> *had = [NSMutableDictionary dictionary];
        mast_lack **list = calloc(lines.count + 1, sizeof *list);
        size_t n = 0;
        for (NSString *line in lines) {
            BOOL needed = ![line hasPrefix:@"?"];
            NSString *dll = needed ? line : [line substringFromIndex:1];
            if (!dll.length) continue;
            int package = package_of([dll UTF8String]);
            if (package && had[@(package)]) continue;
            MastInstaller *from = package ? best(beside, package, info.machine) : nil;
            // What it only has the name of is worth telling if there is something to be done about it.
            if (!from && (!needed || (flags & MAST_LACKS_INSTALLABLE))) continue;
            mast_lack *l = calloc(1, sizeof *l);
            *l = (mast_lack){.struct_size = sizeof *l, .needed = needed, .dll = kept(dll), .package = package ? kept(package_name(package, info.machine)) : NULL,
                .installer = kept(from ? from->path : nil), .verified = from && from->verified, .download = kept(download_of(package, info.machine))};
            if (from) {
                mast_container *shared = NULL;
                if (from->verified) mast_container_open("shared", &shared);
                mast_container *where = from->verified ? shared : container;
                if (where) l->state = state_of(list_of(where), digest_of(from->path), &l->exit_code);
                mast_container_free(shared);
            }
            if (package) had[@(package)] = [NSValue valueWithPointer:l];
            list[n++] = l;
        }
        *out = list, *count = n;
        return MAST_OK;
    }
}

int mast_lacks_answer(const char *exe_path, mast_container *container, const char *answer) {
    if (!exe_path || !container) return 0;
    @autoreleasepool {
        NSString *mark = file_mark([NSString stringWithUTF8String:exe_path]), *list = list_of(container);
        if (answer) { add_line(list, [NSString stringWithFormat:@"asked\t%@\t%s", mark, answer]); return 1; }
        for (NSArray *line in lines_of(list)) if (line.count >= 3 && [line[0] isEqual:@"asked"] && [line[1] isEqual:mark]) return 1;
        return 0;
    }
}

// Whether a DLL is still nowhere.
static BOOL still_lacks(const char *program, const mast_container *container, const char *dll) {
    char *text = NULL;
    if (mast_lacking(program, container ? mast_container_path(container) : NULL, dll, &text) != MAST_OK) return YES;
    BOOL lacks = NO;
    for (NSString *line in [[NSString stringWithUTF8String:text] componentsSeparatedByString:@"\n"])
        lacks = lacks || !strcmp([line hasPrefix:@"?"] ? [line UTF8String] + 1 : [line UTF8String], dll);
    free(text);
    return lacks;
}
// Whether a program still runs in a container: each holds a lock on its registry.
static BOOL in_use(const mast_container *c) {
    int f = open([[[NSString stringWithUTF8String:mast_container_path(c)] stringByAppendingPathComponent:@".mast.registry"] fileSystemRepresentation], O_RDONLY | O_CLOEXEC);
    if (f < 0) return NO;
    BOOL used = flock(f, LOCK_EX | LOCK_NB) != 0;
    close(f);
    return used;
}
// The words that keep an installer from asking. Visual C++'s of 2015 and later has them in "Redistributing Visual C++ Files", DXSETUP in
// "DirectX Installation for Game Developers", and the packages of 2010 in "How to perform a silent install of the Visual C++ 2010
// redistributable packages", all on learn.microsoft.com. Those of 2012 and 2013 take the same as the later ones. That those of 2005 and 2008
// and DirectX's web setup take `/q` was found by running them. The ones of 2008 and 2010 show a small window while they unpack.
static const char *const *quiet_words(NSString *path) {
    static const char *const visual[] = {"/install", "/quiet", "/norestart", NULL}, *const older[] = {"/q", "/norestart", NULL}, *const oldest[] = {"/q", NULL}, *const direct[] = {"/silent", NULL}, *const none[] = {NULL};
    MastInstaller *one = installer_at(path);
    if (!one || !one->verified) return none;
    if (one->package == VC2012 || one->package == VC2013 || one->package == VC14) return visual;
    if (one->package == VC2010) return older;
    if (one->package == VC2005 || one->package == VC2008) return oldest;
    if (one->package == DIRECTX) return [[path lastPathComponent] caseInsensitiveCompare:@"dxsetup.exe"] ? oldest : direct;
    return none;
}

mast_status mast_lack_install(const char *exe_path, mast_container *container, const mast_lack *lack, uint32_t flags, int *exit_code, int *there) {
    if (!exe_path || !container || !lack || !lack->installer || !lack->dll) return MAST_INVALID_ARGUMENT;
    if (exit_code) *exit_code = 0;
    if (there) *there = 0;
    @autoreleasepool {
        NSString *path = [NSString stringWithUTF8String:lack->installer];
        char real[PATH_MAX];
        if (!realpath(exe_path, real)) return MAST_NOT_FOUND;
        // Looked at again: the file may have been changed since the person said yes.
        MastInstaller *now = installer_at(path);
        if (!now || (lack->verified && !now->verified)) return MAST_NOT_A_PROGRAM;
        mast_container *shared = NULL;
        if (lack->verified) { mast_status status = mast_container_open("shared", &shared); if (status != MAST_OK) return status; }
        mast_container *where = lack->verified ? shared : container;
        NSString *list = list_of(where);
        // Two games that are started together want the same one.
        int lock = open([[list stringByAppendingString:@".lock"] fileSystemRepresentation], O_RDWR | O_CREAT | O_CLOEXEC, 0600);
        if (lock >= 0) while (flock(lock, LOCK_EX) && errno == EINTR) {}
        mast_status status = MAST_OK;
        BOOL lacks = still_lacks(real, container, lack->dll);
        if (lacks) {
            NSString *digest = digest_of(path), *name = [[path lastPathComponent] stringByReplacingOccurrencesOfString:@"\t" withString:@" "];
            add_line(list, [NSString stringWithFormat:@"began\t%@\t0\t%@", digest, name]);
            mast_options o = {sizeof o, .container = where, .stdio = MAST_STDIO_NULL};
            mast_process *process = NULL;
            int code = 0;
            // A program that ran there before may stay for hours, and says nothing about the installer.
            BOOL busy = in_use(where);
            const char *const none[] = {NULL};
            status = mast_launch([path fileSystemRepresentation], flags & MAST_INSTALL_SHOWN ? none : quiet_words(path), &o, &process);
            if (status == MAST_OK) { status = mast_wait(process, &code); mast_release(process); }
            // One that hands its work to another program ends before that does.
            for (int i = 0; status == MAST_OK && (lacks = still_lacks(real, container, lack->dll)) && (busy ? i < 10 : in_use(where) && i < 300); i++) sleep(1);
            add_line(list, [NSString stringWithFormat:@"ended\t%@\t%d\t%@", digest, status == MAST_OK ? code : -1, name]);
            if (exit_code) *exit_code = code;
        }
        if (there) *there = !lacks;
        if (lock >= 0) close(lock);
        mast_container_free(shared);
        return status;
    }
}

// Where a download may come from. What it is told apart by is its signature; this only keeps the Mac from asking anybody else. For the tests,
// MAST_DOWNLOADS is a server on this Mac that has all of the files.
static NSString *test_server(void) {
    const char *given = getenv("MAST_DOWNLOADS");
    return given && !strncmp(given, "http://127.0.0.1:", 17) ? [NSString stringWithUTF8String:given] : nil;
}
static BOOL may_ask(NSURL *url) {
    NSString *host = [[url host] lowercaseString];
    if (test_server()) return [host isEqual:@"127.0.0.1"];
    return [[[url scheme] lowercaseString] isEqual:@"https"] && ([host isEqual:@"aka.ms"] || [host hasSuffix:@".microsoft.com"]);
}

@interface MastFetch : NSObject <NSURLSessionDataDelegate> { @public int file; _Atomic uint64_t done, all; BOOL whole, full; dispatch_semaphore_t end; }
@end
@implementation MastFetch
- (void)URLSession:(NSURLSession *)s task:(NSURLSessionTask *)t willPerformHTTPRedirection:(NSHTTPURLResponse *)r newRequest:(NSURLRequest *)to completionHandler:(void (^)(NSURLRequest *))next {
    next(may_ask([to URL]) ? to : nil);
}
- (void)URLSession:(NSURLSession *)s dataTask:(NSURLSessionDataTask *)t didReceiveResponse:(NSURLResponse *)r completionHandler:(void (^)(NSURLSessionResponseDisposition))next {
    long long size = [r expectedContentLength];
    BOOL good = [r isKindOfClass:[NSHTTPURLResponse class]] && [(NSHTTPURLResponse *)r statusCode] == 200 && size <= MOST;
    if (size > 0) all = (uint64_t)size;
    next(good ? NSURLSessionResponseAllow : NSURLSessionResponseCancel);
}
- (void)URLSession:(NSURLSession *)s dataTask:(NSURLSessionDataTask *)t didReceiveData:(NSData *)data {
    [data enumerateByteRangesUsingBlock:^(const void *bytes, NSRange range, BOOL *stop) {
        for (size_t at = 0; at < range.length;) {
            ssize_t n = write(self->file, (const char *)bytes + at, range.length - at);
            if (n < 0 && errno == EINTR) continue;
            if (n <= 0) { self->full = YES; *stop = YES; [t cancel]; return; }
            at += (size_t)n;
        }
    }];
    done += data.length;
    if (done > MOST) [t cancel];
}
- (void)URLSession:(NSURLSession *)s task:(NSURLSessionTask *)t didCompleteWithError:(NSError *)error {
    whole = !error && !full && done && (!all || done == all);
    dispatch_semaphore_signal(end);
}
@end

mast_status mast_lack_fetch(mast_lack *lack, int (*heard)(uint64_t done, uint64_t all, void *ctx), void *ctx) {
    if (!lack || lack->struct_size < sizeof *lack || !lack->download || !lack->package || lack->fetched) return MAST_INVALID_ARGUMENT;
    @autoreleasepool {
        int package = NOTHING;
        for (int i = VC2005; i <= PHYSX; i++) if (!strncmp(lack->package, [names[i] UTF8String], strlen([names[i] UTF8String]))) package = i;
        const char *kind = strrchr(lack->package, '(');
        uint32_t machine = !has_kinds(package) || !kind ? 0 : !strcmp(kind, "(x86)") ? 0x14C : !strcmp(kind, "(arm64)") ? 0xAA64 : 0x8664;
        NSString *address = [NSString stringWithUTF8String:lack->download];
        // Its name, where the address has none: the setups look at their own.
        NSString *name = package == DIRECTX ? @"dxwebsetup.exe" : [NSString stringWithFormat:package == VC14 ? @"vc_redist.%s.exe" : @"vcredist_%s.exe", machine_name(machine)];
        if (test_server()) address = [NSString stringWithFormat:@"%@/%@", test_server(), [address lastPathComponent]];
        NSURL *url = [NSURL URLWithString:address];
        if (!url || !may_ask(url)) return MAST_INVALID_ARGUMENT;
        char folder[PATH_MAX];
        snprintf(folder, sizeof folder, "%s/mast-fetch.XXXXXX", [NSTemporaryDirectory() fileSystemRepresentation]);
        if (!mkdtemp(folder)) return MAST_SYSTEM_ERROR;
        NSString *path = [[NSString stringWithUTF8String:folder] stringByAppendingPathComponent:name];
        MastFetch *fetch = [[[MastFetch alloc] init] autorelease];
        fetch->file = open([path fileSystemRepresentation], O_WRONLY | O_CREAT | O_EXCL | O_CLOEXEC, 0600);
        if (fetch->file < 0) { rmdir(folder); return MAST_SYSTEM_ERROR; }
        fetch->end = dispatch_semaphore_create(0);
        NSURLSessionConfiguration *plan = [NSURLSessionConfiguration ephemeralSessionConfiguration];
        plan.timeoutIntervalForRequest = 30;
        plan.HTTPAdditionalHeaders = @{@"User-Agent": @"Mast", @"Accept-Encoding": @"identity"};
        NSURLSession *session = [NSURLSession sessionWithConfiguration:plan delegate:fetch delegateQueue:nil];
        NSURLSessionDataTask *task = [session dataTaskWithURL:url];
        [task resume];
        BOOL stopped = NO;
        while (dispatch_semaphore_wait(fetch->end, dispatch_time(DISPATCH_TIME_NOW, 200 * NSEC_PER_MSEC)))
            if (!stopped && heard && heard(fetch->done, fetch->all, ctx)) { stopped = YES; [task cancel]; }
        [session finishTasksAndInvalidate];
        BOOL closed = !close(fetch->file);
        dispatch_release(fetch->end);
        mast_status status = stopped ? MAST_ACCESS_DENIED : fetch->full || !closed ? MAST_SYSTEM_ERROR : !fetch->whole ? MAST_NOT_FOUND : MAST_OK;
        if (status == MAST_OK) {
            MastInstaller *one = installer_at(path);
            if (!one || !one->verified || one->package != package || (has_kinds(package) && one->machine != machine)) status = MAST_NOT_A_PROGRAM;
        }
        if (status != MAST_OK) { drop_file([path fileSystemRepresentation]); return status; }
        free((void *)lack->installer);
        lack->installer = kept(path), lack->verified = 1, lack->fetched = 1;
        mast_container *shared = NULL;
        if (mast_container_open("shared", &shared) == MAST_OK) lack->state = state_of(list_of(shared), digest_of(path), &lack->exit_code);
        mast_container_free(shared);
        return MAST_OK;
    }
}

const char *mast_addon_name(const char *dll, uint32_t machine) {
    static _Thread_local char name[128];
    if (!dll) return NULL;
    char low[128];
    snprintf(low, sizeof low, "%s", dll);
    for (char *p = low; *p; p++) *p = (char)tolower(*p);
    int package = package_of(low);
    if (!package) return NULL;
    @autoreleasepool { snprintf(name, sizeof name, "%s", [package_name(package, machine) UTF8String]); }
    return name;
}

// Gets what a program can't start without: by the installer beside it, or else by Microsoft's, downloaded. Only those with their maker's good
// signature, and without their windows. 1 if something came and no package is missing any more.
static BOOL get_all(const char *program, mast_container *container) {
    mast_lack **list = NULL;
    size_t count = 0, came = 0, left = 0;
    if (mast_lacks(program, container, 0, &list, &count) != MAST_OK) return NO;
    for (size_t i = 0; i < count; i++) {
        mast_lack *l = list[i];
        if (!l->needed || !l->package) continue;
        int there = 0, code = 0;
        // One that ran and didn't bring it is no better the second time.
        if (l->installer && l->verified && l->state != MAST_INSTALL_ENDED) {
            fprintf(stderr, "mast: installing %s from the program's folder\n", l->package);
            mast_lack_install(program, container, l, 0, &code, &there);
        }
        if (!there && l->download) {
            fprintf(stderr, "mast: downloading %s from Microsoft\n", l->package);
            mast_status status = mast_lack_fetch(l, NULL, NULL);
            if (status == MAST_OK) mast_lack_install(program, container, l, 0, &code, &there);
            else fprintf(stderr, "mast: it can't be downloaded now (%d)\n", (int)status);
        }
        if (there) came++; else left++;
    }
    mast_lacks_free(list, count);
    return came && !left;
}

static BOOL gets_runtimes(void) { const char *get = getenv("MAST_GET_RUNTIMES"); return get && !strcmp(get, "1"); }

// What ReShade's add-ons beside a program need, `.addon32` and `.addon64`: a program starts without them, so nothing would say that they lack a
// DLL. With MAST_GET_RUNTIMES=1 it comes before the program starts.
int64_t mast_lacks_before(const char *program, mast_container *chosen) {
    if (!gets_runtimes()) return 0;
    @autoreleasepool {
        char real[PATH_MAX];
        if (!realpath(program, real)) return 0;
        mast_image_info info = {sizeof info};
        if (mast_inspect(real, &info) != MAST_OK) return 0;
        NSString *kind = info.machine == 0x14C ? @"addon32" : @"addon64";
        NSFileManager *files = [NSFileManager defaultManager];
        NSString *folder = [[files stringWithFileSystemRepresentation:real length:strlen(real)] stringByDeletingLastPathComponent];
        mast_container *own = NULL;
        for (NSString *name in [[files contentsOfDirectoryAtPath:folder error:nil] sortedArrayUsingSelector:@selector(compare:)]) {
            if ([[name pathExtension] caseInsensitiveCompare:kind]) continue;
            if (!chosen && !own) mast_container_for(program, &own);
            get_all([[folder stringByAppendingPathComponent:name] fileSystemRepresentation], chosen ?: own);
        }
        mast_container_free(own);
    }
    return 0;
}

// For `mast run`, which asks nothing: what is missing, and what to do about it. With MAST_GET_RUNTIMES=1, as Mast's app starts it, it gets that
// by itself, and 1 says that the program may be started again.
int64_t mast_lacks_say(const char *program, mast_container *chosen) {
    mast_container *own = NULL;
    if (!chosen) mast_container_for(program, &own);
    if (gets_runtimes() && get_all(program, chosen ?: own)) { mast_container_free(own); return 1; }
    mast_lack **list = NULL;
    size_t count = 0;
    if (mast_lacks(program, chosen ?: own, 0, &list, &count) == MAST_OK) for (size_t i = 0; i < count; i++) {
        const mast_lack *l = list[i];
        if (!l->needed) continue;
        fprintf(stderr, "mast: %s is missing", l->dll);
        if (l->package) fprintf(stderr, ", which comes with %s", l->package);
        fputs("\n", stderr);
        if (l->installer) fprintf(stderr, "mast: its installer is beside the program: mast run %s%s%s'%s'\n", l->verified ? "" : "--container ", l->verified ? "" : mast_container_id(chosen ?: own), l->verified ? "" : " ", l->installer);
        else if (l->download) fprintf(stderr, "mast: Microsoft gives it out: download %s and run it with Mast, for all your programs\n", l->download);
    }
    mast_lacks_free(list, count);
    mast_container_free(own);
    return 0;
}
