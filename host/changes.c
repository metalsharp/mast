// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only

// What changes in a folder, for ReadDirectoryChangesW and FindFirstChangeNotification: a stream of FSEvents for each folder
// that a program watches, on a queue of its own and never on the main thread. One call for all, by the numbers of
// runtime/src/changes.rt. Only WATCH, which lists the folder, and WAIT take long; the runtime's lock isn't held around them.
//
// FSEvents tells what happened to a name with flags that stay for a while, so an event of a file that was made a moment ago
// says "made" again when it is written. So the names that are there are kept, and a change is what differs from them.

#include <CoreServices/CoreServices.h>
#include <fcntl.h>
#include <fts.h>
#include <pthread.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <sys/attr.h>
#include <sys/stat.h>
#include <unistd.h>

#define P(x) ((void *)(uintptr_t)(x))
#define N(x) ((uint64_t)(uintptr_t)(x))
enum { WATCH = 1, WAIT, WAKE, NEXT, DROP, CLEAR, STOP };
enum { ADDED = 1, REMOVED, MODIFIED, OLD_NAME, NEW_NAME };
#define LOST 0xFF
#define MOST_KNOWN 50000
#define MOST_CHANGES 50000
#define PLACES 4096

typedef struct known { struct known *next; uint64_t id; char name[]; } known;
typedef struct change { struct change *next; uint32_t action; char name[]; } change;
typedef struct {
    pthread_mutex_t lock;
    pthread_cond_t more;
    uint64_t ticket;             // counts what a waiter may want to look at
    FSEventStreamRef stream;
    dispatch_queue_t queue;
    FSEventStreamEventId begin;
    char *root, *lower;          // the folder's real path, and its place in the system layer or NULL
    size_t root_size;
    int subtree, lost, whole;    // `whole`: every name that was there is known
    uint32_t filter;
    known *names[PLACES];
    size_t known_count, change_count;
    change *first, **end;
} watch;

static uint32_t place(const char *name) {
    uint32_t h = 2166136261u;
    while (*name) h = (h ^ (uint8_t)*name++) * 16777619u;
    return h % PLACES;
}
static known **find(watch *w, const char *name) {
    known **k = &w->names[place(name)];
    while (*k && strcmp((*k)->name, name)) k = &(*k)->next;
    return k;
}
static void learn(watch *w, const char *name, uint64_t id) {
    known **k = find(w, name);
    if (*k) { (*k)->id = id; return; }
    if (w->known_count >= MOST_KNOWN) { w->whole = 0; return; }
    size_t n = strlen(name) + 1;
    known *new = malloc(sizeof *new + n);
    if (!new) { w->whole = 0; return; }
    new->next = NULL;
    new->id = id;
    memcpy(new->name, name, n);
    *k = new;
    w->known_count++;
}
static void forget(watch *w, const char *name) {
    known **k = find(w, name), *old = *k;
    if (old) { *k = old->next; free(old); w->known_count--; }
}
static void clear(watch *w) {
    while (w->first) { change *c = w->first; w->first = c->next; free(c); }
    w->end = &w->first;
    w->change_count = 0;
}
static void tell(watch *w, uint32_t action, const char *name, int folder) {
    // FILE_NOTIFY_CHANGE_FILE_NAME 1 and _DIR_NAME 2; a file that was written differs in its size, 8, its date, 0x10, and
    // more, which FSEvents doesn't tell apart.
    if (!(w->filter & (action == MODIFIED ? 0x17C : folder ? 2 : 1))) return;
    if (w->change_count >= MOST_CHANGES) { clear(w); w->lost = 1; return; }
    size_t n = strlen(name) + 1;
    change *c = malloc(sizeof *c + n);
    if (!c) { w->lost = 1; return; }
    c->next = NULL;
    c->action = action;
    memcpy(c->name, name, n);
    *w->end = c;
    w->end = &c->next;
    w->change_count++;
}

// One event, as far as it is known before it is told.
typedef struct { char name[PATH_MAX]; const char *last; uint32_t flags; uint64_t id; int there, done; } event;

static int same_folder(const event *a, const event *b) {
    size_t n = (size_t)(a->last - a->name);
    return n == (size_t)(b->last - b->name) && !memcmp(a->name, b->name, n);
}
// Whether the folder spells the name so: where case makes no difference, the old name of a file is still found.
static int spelled(const char *path, const char *last) {
    struct { uint32_t size; attrreference_t name; char text[NAME_MAX * 3 + 1]; } __attribute__((aligned(4), packed)) b;
    struct attrlist l = { .bitmapcount = ATTR_BIT_MAP_COUNT, .commonattr = ATTR_CMN_NAME };
    if (getattrlist(path, &l, &b, sizeof b, FSOPT_NOFOLLOW)) return 1;
    return !strcmp((char *)&b.name + b.name.attr_dataoffset, last);
}
static int in_lower(watch *w, const char *name) {
    char path[PATH_MAX];
    struct stat st;
    return w->lower && snprintf(path, sizeof path, "%s/%s", w->lower, name) < (int)sizeof path && !lstat(path, &st);
}
static void rename_pair(watch *w, event *old, event *new) {
    int folder = (new->flags & kFSEventStreamEventFlagItemIsDir) != 0;
    // What had the new name before is gone.
    if (*find(w, new->name)) tell(w, REMOVED, new->name, folder);
    tell(w, OLD_NAME, old->name, folder);
    tell(w, NEW_NAME, new->name, folder);
    forget(w, old->name);
    learn(w, new->name, new->id);
    old->done = new->done = 1;
}
static void happened(watch *w, event *e, size_t count, size_t i) {
    event *x = &e[i];
    int folder = (x->flags & kFSEventStreamEventFlagItemIsDir) != 0;
    // A mark says that a name of the system layer is gone, see runtime/src/file.rt.
    if (!strncmp(x->last, ".wh.", 4)) {
        char name[PATH_MAX];
        size_t n = (size_t)(x->last - x->name);
        memcpy(name, x->name, n);
        strlcpy(name + n, x->last + 4, sizeof name - n);
        struct stat st;
        char path[PATH_MAX];
        if (!x->there || *find(w, x->name)) return;
        learn(w, x->name, x->id);
        // A file that was in both was told of when its own name went.
        for (change *c = w->first; c; c = c->next) if (c->action == REMOVED && !strcmp(c->name, name)) return;
        if (snprintf(path, sizeof path, "%s/%s", w->root, name) < (int)sizeof path && !lstat(path, &st)) return;
        tell(w, REMOVED, name, w->lower && snprintf(path, sizeof path, "%s/%s", w->lower, name) < (int)sizeof path && !lstat(path, &st) && S_ISDIR(st.st_mode));
        return;
    }
    if (!strncmp(x->last, ".mast.", 6)) return;
    known *k = *find(w, x->name);
    const uint32_t wrote = kFSEventStreamEventFlagItemModified | kFSEventStreamEventFlagItemInodeMetaMod | kFSEventStreamEventFlagItemChangeOwner
        | kFSEventStreamEventFlagItemXattrMod | kFSEventStreamEventFlagItemFinderInfoMod;
    if (x->flags & kFSEventStreamEventFlagItemRenamed && (!x->there || !k || k->id != x->id)) {
        // The other half comes in an event of its own, with the same file. Between two folders they are two changes.
        for (size_t j = 0; j < count; j++) {
            event *y = &e[j];
            if (j == i || y->done || !y->id || y->id != x->id || y->there == x->there || !(y->flags & kFSEventStreamEventFlagItemRenamed) || !same_folder(x, y)) continue;
            if (x->there) rename_pair(w, y, x); else rename_pair(w, x, y);
            return;
        }
    }
    if (!x->there) {
        // One that came and went between two events.
        if (!k && w->whole && !in_lower(w, x->name)) tell(w, ADDED, x->name, folder);
        if (k || w->whole || x->flags & (kFSEventStreamEventFlagItemRemoved | kFSEventStreamEventFlagItemRenamed)) tell(w, REMOVED, x->name, folder);
        forget(w, x->name);
        return;
    }
    if (!k) {
        int new = w->whole || x->flags & (kFSEventStreamEventFlagItemCreated | kFSEventStreamEventFlagItemRenamed);
        learn(w, x->name, x->id);
        // A file of the system layer comes up into the container before its first change.
        if (new && !in_lower(w, x->name)) tell(w, ADDED, x->name, folder);
        if (x->flags & wrote && !folder) tell(w, MODIFIED, x->name, folder);
        return;
    }
    if (k->id != x->id && x->id) {
        k->id = x->id;
        tell(w, REMOVED, x->name, folder);
        tell(w, ADDED, x->name, folder);
        return;
    }
    if (x->flags & wrote) tell(w, MODIFIED, x->name, folder);
}
static void changed(ConstFSEventStreamRef stream, void *given, size_t count, void *paths, const FSEventStreamEventFlags *flags, const FSEventStreamEventId *ids) {
    (void)stream;
    watch *w = given;
    event *e = calloc(count ? count : 1, sizeof *e);
    pthread_mutex_lock(&w->lock);
    if (!e) w->lost = 1;
    for (size_t i = 0; e && i < count; i++) {
        event *x = &e[i];
        x->done = 1;
        if (flags[i] & (kFSEventStreamEventFlagMustScanSubDirs | kFSEventStreamEventFlagUserDropped | kFSEventStreamEventFlagKernelDropped)) { w->lost = 1; w->whole = 0; continue; }
        if (flags[i] & (kFSEventStreamEventFlagHistoryDone | kFSEventStreamEventFlagRootChanged | kFSEventStreamEventFlagMount | kFSEventStreamEventFlagUnmount)) continue;
        if (ids[i] <= w->begin) continue;
        CFDictionaryRef d = CFArrayGetValueAtIndex(paths, (CFIndex)i);
        CFStringRef text = CFDictionaryGetValue(d, kFSEventStreamEventExtendedDataPathKey);
        CFNumberRef id = CFDictionaryGetValue(d, kFSEventStreamEventExtendedFileIDKey);
        char path[PATH_MAX];
        // As the folder spells it: CFString's own form for files takes accents apart.
        if (!text || !CFStringGetCString(text, path, sizeof path, kCFStringEncodingUTF8)) continue;
        const char *p = path;
        static const char data[] = "/System/Volumes/Data/";
        if (strncmp(w->root, data, sizeof data - 1) && !strncmp(p, data, sizeof data - 1)) p += sizeof data - 2;
        // The program may have named the folder in another case than the volume has it.
        if (strncasecmp(p, w->root, w->root_size) || p[w->root_size] != '/' || !p[w->root_size + 1]) continue;
        strlcpy(x->name, p + w->root_size + 1, sizeof x->name);
        const char *last = strrchr(x->name, '/');
        if (last && !w->subtree) continue;
        x->last = last ? last + 1 : x->name;
        x->flags = flags[i];
        if (id) CFNumberGetValue(id, kCFNumberSInt64Type, &x->id);
        struct stat st;
        x->there = !lstat(path, &st);
        if (x->there && x->flags & kFSEventStreamEventFlagItemRenamed && !spelled(path, x->last)) x->there = 0;
        if (x->there) x->id = st.st_ino;
        x->done = 0;
    }
    for (size_t i = 0; e && i < count; i++) if (!e[i].done) { happened(w, e, count, i); e[i].done = 1; }
    if (w->first || w->lost) { w->ticket++; pthread_cond_broadcast(&w->more); }
    pthread_mutex_unlock(&w->lock);
    free(e);
}

static void list(watch *w) {
    char *roots[] = { w->root, NULL };
    FTS *f = fts_open(roots, FTS_PHYSICAL | FTS_NOCHDIR | FTS_XDEV, NULL);
    w->whole = f != NULL;
    if (!f) return;
    for (FTSENT *x; (x = fts_read(f));) {
        if (x->fts_level == 0) continue;
        if (x->fts_info == FTS_DP) continue;
        if (x->fts_info == FTS_DNR || x->fts_info == FTS_ERR || x->fts_info == FTS_NS) w->whole = 0;
        else learn(w, x->fts_path + w->root_size + 1, x->fts_statp->st_ino);
        if (!w->subtree && x->fts_info == FTS_D) fts_set(f, x, FTS_SKIP);
        if (w->known_count >= MOST_KNOWN) { w->whole = 0; break; }
    }
    fts_close(f);
}
static void drop(watch *w) {
    if (w->stream) {
        FSEventStreamStop(w->stream);
        FSEventStreamInvalidate(w->stream);
        FSEventStreamRelease(w->stream);
        // A call of `changed` that has begun ends first.
        dispatch_sync(w->queue, ^{});
    }
    if (w->queue) dispatch_release(w->queue);
    clear(w);
    for (size_t i = 0; i < PLACES; i++) while (w->names[i]) { known *k = w->names[i]; w->names[i] = k->next; free(k); }
    pthread_cond_destroy(&w->more);
    pthread_mutex_destroy(&w->lock);
    free(w->root);
    free(w->lower);
    free(w);
}
static char *joined(int folder, const char *path) {
    char root[PATH_MAX], whole[PATH_MAX];
    if (fcntl(folder, F_GETPATH, root) == -1) return NULL;
    if (snprintf(whole, sizeof whole, *path ? "%s/%s" : "%s", root, path) >= (int)sizeof whole) return NULL;
    return realpath(whole, NULL);
}
// A folder by the host's folder it is in and the path there; the same in the system layer, or -1. `how` is whether folders in it
// count too, and the filter times two.
static watch *begin(int folder, const char *path, int lower, const char *lower_path, uint64_t how) {
    watch *w = calloc(1, sizeof *w);
    if (!w) return NULL;
    pthread_mutex_init(&w->lock, NULL);
    pthread_cond_init(&w->more, NULL);
    w->end = &w->first;
    w->subtree = how & 1;
    w->filter = (uint32_t)(how >> 1);
    w->root = joined(folder, path);
    if (!w->root) { drop(w); return NULL; }
    w->root_size = strlen(w->root);
    if (lower >= 0) w->lower = joined(lower, lower_path);
    list(w);
    w->begin = FSEventsGetCurrentEventId();
    w->queue = dispatch_queue_create("mast.changes", DISPATCH_QUEUE_SERIAL);
    CFStringRef text = CFStringCreateWithCString(NULL, w->root, kCFStringEncodingUTF8);
    CFArrayRef paths = text ? CFArrayCreate(NULL, (const void **)&text, 1, &kCFTypeArrayCallBacks) : NULL;
    FSEventStreamContext context = { .info = w };
    if (paths) w->stream = FSEventStreamCreate(NULL, changed, &context, paths, kFSEventStreamEventIdSinceNow, 0.01,
        kFSEventStreamCreateFlagFileEvents | kFSEventStreamCreateFlagNoDefer | kFSEventStreamCreateFlagUseCFTypes | kFSEventStreamCreateFlagUseExtendedData);
    if (paths) CFRelease(paths);
    if (text) CFRelease(text);
    if (!w->stream) { drop(w); return NULL; }
    FSEventStreamSetDispatchQueue(w->stream, w->queue);
    // The sandbox may refuse.
    if (!FSEventStreamStart(w->stream)) { drop(w); return NULL; }
    return w;
}

uint64_t mast_changes(uint64_t what, uint64_t a, uint64_t b, uint64_t c, uint64_t d, uint64_t e, uint64_t f) {
    (void)f;
    if (what == WATCH) return N(begin((int)a, P(b), (int)c, P(d), e));
    watch *w = P(a);
    if (what == STOP) { drop(w); return 0; }
    uint64_t r = 0;
    pthread_mutex_lock(&w->lock);
    switch (what) {
        // Until something happened after the ticket `b`; the new one.
        case WAIT: while (w->ticket == b) pthread_cond_wait(&w->more, &w->lock); r = w->ticket; break;
        case WAKE: w->ticket++; pthread_cond_broadcast(&w->more); break;
        // The oldest change: its action, and 256 times the size of its name, which goes to `b` with room for `c` bytes.
        case NEXT:
            if (w->lost) { w->lost = 0; clear(w); r = LOST; }
            else if (w->first) { size_t n = strlen(w->first->name); if (n <= c) memcpy(P(b), w->first->name, n); r = w->first->action | (uint64_t)n << 8; }
            break;
        case DROP: if (w->first) { change *x = w->first; w->first = x->next; if (!w->first) w->end = &w->first; free(x); w->change_count--; } break;
        // Forgets all changes. Whether there were any.
        case CLEAR: r = w->first || w->lost; w->lost = 0; clear(w); break;
    }
    pthread_mutex_unlock(&w->lock);
    return r;
}
