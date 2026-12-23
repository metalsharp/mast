// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only

// Keeps the translation cache (runtime/src/translations.rt) within its limit: 1 GB, or as many MB as
// MAST_TRANSLATIONS_LIMIT says.
//
// The files of one image go together: KEY-vN, KEY-vN-used and KEY-vN-busy. Those of other versions of the translator
// go first, and then the ones that were used longest ago. What was used within the last hour stays, or a program
// whose translations don't all fit would lose at every start what it needs at the next: then nothing more is written.

#include <dirent.h>
#include <fcntl.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/file.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

enum { HASH = 64, ROOM = 96, MOST_NAME = 176 };
static const uint64_t RECENT = 3600;
struct image { char name[ROOM]; uint64_t size, used; int current; };

// The length of KEY-vN at the start of a file's name, 0 if it isn't one of the cache's.
static size_t key(const char *name) {
    size_t n = strspn(name, "0123456789abcdef");
    if (n != HASH || name[n] != '-' || name[n + 1] != 'v') return 0;
    size_t digits = strspn(name + n + 2, "0123456789");
    return digits && n + 2 + digits < ROOM ? n + 2 + digits : 0;
}
static int by_name(const void *a, const void *b) { return strcmp(((const struct image *)a)->name, ((const struct image *)b)->name); }
static int by_worth(const void *a, const void *b) {
    const struct image *x = a, *y = b;
    if (x->current != y->current) return x->current - y->current;
    return x->used < y->used ? -1 : x->used > y->used;
}
static uint64_t limit(void) {
    const char *said = getenv("MAST_TRANSLATIONS_LIMIT");
    uint64_t mb = said && *said ? strtoull(said, NULL, 10) : 1024;
    return (mb < 1 << 20 ? mb : 1 << 20) << 20;
}

// Makes room for `need` bytes more for the image `mine`. Gives whether there is room. The caller holds the folder's lock.
uint64_t mast_translations_room(uint64_t folder, const char *mine, uint64_t need) {
    size_t length = key(mine);
    if (!length) return 0;
    const char *version = mine + HASH;
    int own = openat((int)folder, ".", O_RDONLY | O_DIRECTORY | O_CLOEXEC);
    DIR *d = own < 0 ? NULL : fdopendir(own);
    if (!d) { if (own >= 0) close(own); return 0; }
    struct image *all = NULL;
    size_t count = 0, most = 0;
    uint64_t total = 0, now = (uint64_t)time(NULL);
    for (struct dirent *e; (e = readdir(d));) {
        size_t n = key(e->d_name);
        struct stat s;
        if (!n || fstatat((int)folder, e->d_name, &s, AT_SYMLINK_NOFOLLOW) || !S_ISREG(s.st_mode)) continue;
        // Half a file, of a process that ended while it wrote: no one writes while the lock is held.
        if (e->d_name[n] == '.') { unlinkat((int)folder, e->d_name, 0); continue; }
        if (count == most) {
            struct image *more = realloc(all, (most = most ? 2 * most : 1024) * sizeof *all);
            if (!more) { free(all); closedir(d); return 0; }
            all = more;
        }
        struct image *i = all + count++;
        memset(i, 0, sizeof *i);
        memcpy(i->name, e->d_name, n);
        i->size = (uint64_t)s.st_blocks * 512;
        i->used = (uint64_t)s.st_mtimespec.tv_sec;
        i->current = !strcmp(i->name + HASH, version);
        total += i->size;
    }
    closedir(d);
    // The files of an image become one entry.
    qsort(all, count, sizeof *all, by_name);
    size_t images = 0;
    for (size_t i = 0; i < count; i++) {
        if (images && !strcmp(all[images - 1].name, all[i].name)) {
            all[images - 1].size += all[i].size;
            if (all[i].used > all[images - 1].used) all[images - 1].used = all[i].used;
        } else all[images++] = all[i];
    }
    qsort(all, images, sizeof *all, by_worth);
    // A sixteenth is left for what running programs note meanwhile.
    uint64_t top = limit(), room = top - top / 16;
    for (size_t i = 0; i < images && total + need > room; i++) {
        if (!strcmp(all[i].name, mine) || (all[i].current && all[i].used + RECENT > now)) continue;
        char name[MOST_NAME];
        static const char *const ends[] = { "", "-used", "-busy" };
        for (size_t k = 0; k < 3; k++) { snprintf(name, sizeof name, "%s%s", all[i].name, ends[k]); unlinkat((int)folder, name, 0); }
        total -= all[i].size;
    }
    free(all);
    return total + need <= room;
}
